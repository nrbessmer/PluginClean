/*
  PluginClean - PlatformWin.cpp: plug-in metadata and the Recycle Bin on Windows.
  MIT licence. (c) 2026 nrbessmer / Tully EDM Vibe
*/
#include "Scanner.h"
#include "Trash.h"
#if JUCE_WINDOWS
#include <windows.h>
#include <shellapi.h>
#pragma comment (lib, "version.lib")
#pragma comment (lib, "shell32.lib")
#pragma comment (lib, "advapi32.lib")

namespace pc
{
    juce::var readPlist (const juce::File&) { return {}; }

    static juce::String versionString (const juce::File& f, const wchar_t* key)
    {
        DWORD h = 0; const auto full = f.getFullPathName(); const wchar_t* path = full.toWideCharPointer();   // `full` keeps the buffer alive
        const DWORD sz = GetFileVersionInfoSizeW (path, &h);
        if (sz == 0) return {};
        std::vector<char> buf (sz);
        if (! GetFileVersionInfoW (path, 0, sz, buf.data())) return {};
        struct Lang { WORD lang, cp; }* langs = nullptr; UINT len = 0;
        if (! VerQueryValueW (buf.data(), L"\\VarFileInfo\\Translation", (LPVOID*) &langs, &len) || len < sizeof (Lang)) return {};
        wchar_t q[128]; swprintf_s (q, L"\\StringFileInfo\\%04x%04x\\%s", langs[0].lang, langs[0].cp, key);
        wchar_t* val = nullptr; UINT vlen = 0;
        if (VerQueryValueW (buf.data(), q, (LPVOID*) &val, &vlen) && vlen > 1) return juce::String (val).trim();
        return {};
    }

    Meta readWindowsMeta (const juce::File& f)
    {
        Meta m;
        // a VST3 bundle (folder) carries moduleinfo.json (VST3 SDK 3.7.5+)
        const auto mi = f.getChildFile ("Contents\\moduleinfo.json");
        if (f.isDirectory() && mi.existsAsFile())
        {
            const auto j = juce::JSON::parse (mi.loadFileAsString());
            m.name = j.getProperty ("Name", "").toString();
            m.vendor = j.getProperty ("Factory Info", {}).getProperty ("Vendor", "Unknown").toString();
            if (auto* classes = j.getProperty ("Classes", {}).getArray())
                for (auto& c : *classes)
                    if (c.getProperty ("Category", "").toString() == "Audio Module Class")
                    {
                        if (auto* sub = c.getProperty ("Sub Categories", {}).getArray(); sub != nullptr && ! sub->isEmpty())
                            m.purpose = (*sub)[0].toString().containsIgnoreCase ("instrument") ? "Instrument" : "Effect";
                        if (m.name.isEmpty()) m.name = c.getProperty ("Name", "").toString();
                        break;
                    }
            m.bundleId = j.getProperty ("Factory Info", {}).getProperty ("URL", "").toString();
            m.bundleId = {};   // a URL is not an identity: keep grouping by vendor|name
            m.version = j.getProperty ("Version", "").toString().trim();
        }
        // the binary's version resource: CompanyName / ProductName
        juce::File bin = f;
        if (f.isDirectory())
        {
            // VST3: x86_64-win (arm64ec-win / arm64-win on ARM), AAX: x64
            for (auto sub : { "x86_64-win", "x64", "arm64ec-win", "arm64x-win", "arm64-win" })
            {
                const auto dir = f.getChildFile ("Contents").getChildFile (sub);
                if (dir.isDirectory()) for (const auto& e : juce::RangedDirectoryIterator (dir, false, "*.vst3;*.dll;*.clap;*.aaxplugin")) { bin = e.getFile(); break; }
                if (bin != f) break;
            }
        }
        if (bin.existsAsFile())
        {
            if (m.vendor.isEmpty() || m.vendor == "Unknown") { const auto c = versionString (bin, L"CompanyName"); if (c.isNotEmpty()) m.vendor = c; }
            if (m.name.isEmpty()) m.name = versionString (bin, L"ProductName");
            if (m.version.isEmpty()) m.version = versionString (bin, L"ProductVersion").replaceCharacter (',', '.').removeCharacters (" ");
            if (m.version.isEmpty()) m.version = versionString (bin, L"FileVersion").replaceCharacter (',', '.').removeCharacters (" ");
        }
        if (m.vendor.isEmpty()) m.vendor = "Unknown";
        return m;
    }

    bool parentNeedsAdmin (const juce::File& f)
    {
        const auto probe = f.getParentDirectory().getChildFile ("pluginclean-write-test.tmp");
        if (probe.replaceWithText ("x")) { probe.deleteFile(); return false; }
        return true;
    }

    bool isElevated()
    {
        HANDLE tok = nullptr; TOKEN_ELEVATION e {}; DWORD sz = 0;
        if (! OpenProcessToken (GetCurrentProcess(), TOKEN_QUERY, &tok)) return false;
        const bool ok = GetTokenInformation (tok, TokenElevation, &e, sizeof (e), &sz) && e.TokenIsElevated;
        CloseHandle (tok);
        return ok;
    }

    bool relaunchElevated()
    {
        const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName();
        // --elevated: the new copy starts while this one is still closing, so it must not stop at the one-copy-only check
        return (INT_PTR) ShellExecuteW (nullptr, L"runas", exe.toWideCharPointer(), L"--elevated", nullptr, SW_SHOWNORMAL) > 32;
    }

    TrashResult platformTrash (const juce::Array<juce::File>& paths)
    {
        TrashResult r;
        for (auto& p : paths)
        {
            if (! p.exists()) { r.failed.add (p.getFullPathName() + "  -  no longer exists"); r.failedFiles.add (p); continue; }
            p.moveToTrash();   // the Recycle Bin (SHFileOperation, undo allowed)
            if (p.exists())
            {
                r.failed.add (p.getFullPathName() + (isElevated() ? "  -  Windows refused to move it" : "  -  needs administrator rights: use RUN AS ADMINISTRATOR"));
                r.failedFiles.add (p);
            }
            else r.moved.add (p);
        }
        return r;
    }
}
#endif
