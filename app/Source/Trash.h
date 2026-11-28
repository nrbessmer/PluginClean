/*
  PluginClean - Trash.h
  Moving things to the Trash / Recycle Bin, VERIFIED: a path only counts as moved once it is gone from where it was
  (an early Python version trusted the call's return value and reported 107 removals that never happened).
  MIT licence. (c) 2026 nrbessmer / Tully EDM Vibe
*/
#pragma once
#include <juce_core/juce_core.h>

namespace pc
{
    struct TrashResult { juce::Array<juce::File> moved; juce::StringArray failed; juce::Array<juce::File> failedFiles; };

    bool parentNeedsAdmin (const juce::File& f);
    // the platform move: user-writable items one by one (Finder's Put Back keeps working); the rest in ONE
    // authenticated step on the Mac (one password prompt for the whole list). Windows: the Recycle Bin.
    TrashResult platformTrash (const juce::Array<juce::File>& paths);
    bool isElevated();                 // Windows: running as administrator
    bool relaunchElevated();           // Windows: start again as administrator (UAC)

    inline TrashResult moveToTrash (const juce::Array<juce::File>& paths)
    {
        auto r = platformTrash (paths);
        TrashResult out;
        for (auto& f : r.moved)
        {
            if (f.exists() || f.isSymbolicLink()) { out.failedFiles.add (f); out.failed.add (f.getFullPathName() + "  -  the trash call reported success but it is still there (permissions?)"); }
            else out.moved.add (f);
        }
        out.failed.addArray (r.failed); out.failedFiles.addArray (r.failedFiles);
        return out;
    }

    // Preflight on a throwaway file, so a broken trash path is caught before it touches anything of yours.
    inline std::pair<bool, juce::String> trashWorks()
    {
        auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("pluginclean-preflight-" + juce::String (juce::Time::currentTimeMillis()));
        dir.createDirectory();
        auto probe = dir.getChildFile ("preflight.txt");
        probe.replaceWithText ("disposable preflight file\n");
        auto r = moveToTrash ({ probe });
        const bool ok = r.moved.size() == 1 && ! probe.exists();
        juce::String detail = ok ? juce::String() : (r.failed.isEmpty() ? juce::String ("the file did not move") : r.failed[0]);
        probe.deleteFile(); dir.deleteRecursively();
        return { ok, detail };
    }

    inline juce::File writeLog (const juce::Array<juce::File>& moved, const juce::StringArray& failed, const juce::Array<juce::File>& kept)
    {
        auto log = juce::File::getSpecialLocation (juce::File::userDesktopDirectory)
                       .getChildFile ("plugin-removal-" + juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S") + ".txt");
        juce::String s;
        s << "Plugin removal " << juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H:%M:%S") << "\n\n";
        s << "MOVED TO TRASH (" << moved.size() << "):\n"; for (auto& f : moved) s << "  " << f.getFullPathName() << "\n";
        s << "\nFAILED (" << failed.size() << "):\n"; for (auto& f : failed) s << "  " << f << "\n";
        s << "\nLEFT ALONE (" << kept.size() << "):\n"; for (auto& f : kept) s << "  " << f.getFullPathName() << "\n";
        return log.replaceWithText (s) ? log : juce::File();
    }
}
