/*
  PluginClean - Scanner.h
  The model, the scan, the scoring and the sweep: a C++ port of au_plugin_cleanup.py (same rules, same safety),
  extended to Windows (VST3 / VST2 / AAX / CLAP folders, AppData, ProgramData) and to CLAP on the Mac.
  MIT licence (see LICENSE). (c) 2026 nrbessmer / Tully EDM Vibe
*/
#pragma once
#include <juce_core/juce_core.h>
#include <regex>
#include <set>
#include <map>
#include <functional>

namespace pc
{
    //==========================================================================
    struct SubBundle { juce::File path; juce::String fmt, name, rawName, bundleId, version; };

    struct Plugin
    {
        juce::String name, vendor, purpose;
        juce::Time modified;
        std::vector<SubBundle> bundles;
        bool checked = false;

        juce::String formats() const
        {
            static const juce::StringArray order { "AU", "VST", "VST3", "CLAP", "AAX" };
            std::set<int> idx; for (auto& b : bundles) idx.insert (juce::jmax (0, order.indexOf (b.fmt)));
            juce::StringArray f; for (int i : idx) f.add (order[i]);
            return f.joinIntoString ("/");
        }
        juce::String dateStr() const { return modified.toMilliseconds() > 0 ? modified.formatted ("%Y-%m-%d") : juce::String::fromUTF8 ("\xe2\x80\x94"); }
        juce::String key() const;
        bool weakName() const;
        std::set<juce::String> bundleIds() const { std::set<juce::String> s; for (auto& b : bundles) if (b.bundleId.isNotEmpty()) s.insert (b.bundleId); return s; }
        std::set<juce::String> matchForms() const;
        bool owns (const juce::File& f) const { for (auto& b : bundles) if (b.path == f) return true; return false; }
    };

    enum class Conf { None = 0, Shared = 1, Likely = 2, Exact = 3, Conflict = -1 };
    inline int rank (Conf c) { return (int) c; }
    inline juce::String confName (Conf c) { switch (c) { case Conf::Exact: return "exact"; case Conf::Likely: return "likely"; case Conf::Shared: return "shared"; case Conf::Conflict: return "conflict"; default: return "none"; } }

    struct Hit
    {
        juce::File path; juce::String kind, reason; Conf conf = Conf::None;
        juce::int64 size = 0; bool sizePartial = false; bool checked = false;
    };

    //==========================================================================
    inline juce::String norm (const juce::String& s)
    {
        juce::String o; for (auto c : s.toLowerCase()) if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) o += c; return o;
    }

    inline const std::set<juce::String>& stopwords()
    {
        static const std::set<juce::String> s { "audio", "plugin", "plug", "ins", "the", "pro", "vst", "vst3", "au", "aax", "component", "effects", "effect",
                                                "sound", "studio", "mac", "app", "support", "data", "free", "lite", "full", "and", "for", "inc", "llc",
                                                "gmbh", "ltd", "version", "bundle", "clap", "x64", "win", "windows" };
        return s;
    }

    // words of 3+ letters, split on camel case, without the stopwords
    inline std::set<juce::String> tokens (const juce::String& s)
    {
        std::set<juce::String> out;
        static const std::regex piece ("[A-Z]+(?![a-z])|[A-Z][a-z]+|[a-z]+|[0-9]+");
        for (auto part : juce::StringArray::fromTokens (s, " -_.()[]{},;:+&/\\'\"!", ""))
        {
            const std::string p = part.toStdString();
            for (auto it = std::sregex_iterator (p.begin(), p.end(), piece); it != std::sregex_iterator(); ++it)
            {
                juce::String w (it->str()); w = w.toLowerCase();
                if (w.length() >= 3 && stopwords().count (w) == 0 && ! w.containsOnly ("0123456789")) out.insert (w);
            }
        }
        return out;
    }

    inline juce::String Plugin::key() const { return norm (vendor) + "|" + norm (name); }
    inline bool Plugin::weakName() const { return norm (name).length() < 4 && tokens (name).empty(); }
    inline std::set<juce::String> Plugin::matchForms() const
    {
        std::set<juce::String> f;
        for (auto& b : bundles) for (auto& x : { norm (b.name), norm (b.rawName), norm (vendor + b.name), norm (vendor + b.rawName) }) f.insert (x);
        f.insert (norm (name)); f.insert (norm (vendor + name)); f.erase ("");
        return f;
    }

    // never a candidate: the OS, the DAW makers' own folders, shared licensing tools
    inline bool isProtected (const juce::String& label)
    {
        static const juce::StringArray prefixes { "comapple", "apple", "avid", "protools", "logicpro", "garageband", "coreaudio", "audiounits", "adobe",
                                                  "comadobe", "microsoft", "commicrosoft", "comgoogle", "google", "dropbox", "comdropbox", "mobiledevice",
                                                  "crashreporter", "appstore", "comdigidesign", "windows", "internetexplorer", "windowsapps", "packages",
                                                  "steinberg" /* host files; Steinberg plug-ins are still listed by their bundles */ , "nvidia", "intel", "amd" };
        static const juce::StringArray exact { "audio", "plugins", "plug-ins", "components", "vst", "vst3", "presets", "documentation", "shared",
                                               "library", "settings", "cache", "caches", "preferences", "support", "avid", "digidesign", "pace",
                                               "elicenser", "ilok", "common files", "program files", "programdata", "temp", "local", "roaming",
                                               "clap", "vstplugins", "documents", "desktop", "downloads", "music" };
        const auto stem = juce::File::createFileWithoutCheckingPath (label).getFileNameWithoutExtension().trim().toLowerCase();
        if (exact.contains (stem) || exact.contains (label.trim().toLowerCase())) return true;
        const auto n = norm (stem);
        for (auto& p : prefixes) if (n.startsWith (p)) return true;
        return false;
    }

    inline juce::String stripVendor (const juce::String& name, const juce::String& vendor)
    {
        if (name.isEmpty() || vendor.isEmpty()) return name;
        juce::String out = name;
        for (auto w : juce::StringArray::fromTokens (vendor, " -_.,:/", ""))
        {
            if (w.isEmpty()) continue;
            auto t = out.trimStart();
            if (! t.startsWithIgnoreCase (w)) break;
            t = t.substring (w.length());
            while (t.isNotEmpty() && ! juce::CharacterFunctions::isLetterOrDigit (t[0])) t = t.substring (1);
            out = t;
        }
        out = out.trim();
        return out.isEmpty() ? name : out;
    }

    //==========================================================================
    // where to look
    struct Root { juce::File dir; juce::String kind; int depth; };

    inline juce::File home() { return juce::File::getSpecialLocation (juce::File::userHomeDirectory); }

    inline std::vector<Root> formatRoots()
    {
       #if JUCE_MAC
        const auto H = home();
        return { { juce::File ("/Library/Audio/Plug-Ins/Components"), "AU", 1 }, { H.getChildFile ("Library/Audio/Plug-Ins/Components"), "AU", 1 },
                 { juce::File ("/Library/Audio/Plug-Ins/VST"), "VST", 2 },        { H.getChildFile ("Library/Audio/Plug-Ins/VST"), "VST", 2 },
                 { juce::File ("/Library/Audio/Plug-Ins/VST3"), "VST3", 2 },      { H.getChildFile ("Library/Audio/Plug-Ins/VST3"), "VST3", 2 },
                 { juce::File ("/Library/Audio/Plug-Ins/CLAP"), "CLAP", 2 },      { H.getChildFile ("Library/Audio/Plug-Ins/CLAP"), "CLAP", 2 },
                 { juce::File ("/Library/Application Support/Avid/Audio/Plug-Ins"), "AAX", 3 } };
       #else
        const juce::File pf ("C:\\Program Files"), pfx ("C:\\Program Files (x86)");
        const auto local = juce::File::getSpecialLocation (juce::File::windowsLocalAppData);
        return { { pf.getChildFile ("Common Files\\VST3"), "VST3", 3 },           { pfx.getChildFile ("Common Files\\VST3"), "VST3", 3 },
                 { local.getChildFile ("Programs\\Common\\VST3"), "VST3", 3 },
                 { pf.getChildFile ("Common Files\\CLAP"), "CLAP", 3 },           { local.getChildFile ("Programs\\Common\\CLAP"), "CLAP", 3 },
                 { pf.getChildFile ("VSTPlugins"), "VST", 3 },                    { pf.getChildFile ("Steinberg\\VSTPlugins"), "VST", 3 },
                 { pf.getChildFile ("Common Files\\VST2"), "VST", 3 },            { pfx.getChildFile ("VSTPlugins"), "VST", 3 },
                 { pfx.getChildFile ("Steinberg\\VSTPlugins"), "VST", 3 },
                 { pf.getChildFile ("Common Files\\Avid\\Audio\\Plug-Ins"), "AAX", 3 } };
       #endif
    }

    inline std::vector<Root> supportRoots()
    {
       #if JUCE_MAC
        const auto H = home();
        return { { juce::File ("/Library/Application Support"), "App Support", 1 }, { H.getChildFile ("Library/Application Support"), "App Support", 1 },
                 { juce::File ("/Library/Preferences"), "Preferences", 1 },         { H.getChildFile ("Library/Preferences"), "Preferences", 1 },
                 { H.getChildFile ("Library/Caches"), "Cache", 1 },
                 { juce::File ("/Library/Audio/Presets"), "Presets", 1 },           { H.getChildFile ("Library/Audio/Presets"), "Presets", 1 },
                 { H.getChildFile ("Music/Audio Music Apps/Plug-In Settings"), "Presets", 1 } };
       #else
        return { { juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory), "AppData", 1 },
                 { juce::File::getSpecialLocation (juce::File::windowsLocalAppData), "LocalAppData", 1 },
                 { juce::File::getSpecialLocation (juce::File::commonApplicationDataDirectory), "ProgramData", 1 },
                 { juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "Documents", 1 },
                 { juce::File ("C:\\Program Files"), "Program Files", 1 },
                 { juce::File ("C:\\Program Files (x86)"), "Program Files", 1 } };
       #endif
    }

    inline juce::String fmtOfExt (const juce::String& ext)
    {
        const auto e = ext.toLowerCase();
        if (e == ".component") return "AU";
        if (e == ".vst") return "VST";
        if (e == ".vst3") return "VST3";
        if (e == ".clap") return "CLAP";
        if (e == ".aaxplugin") return "AAX";
       #if JUCE_WINDOWS
        if (e == ".dll") return "VST";
       #endif
        return {};
    }

    // bundles (or single-file plug-ins) under root, to depth
    inline void iterBundles (const Root& r, const std::function<void (const juce::File&)>& fn)
    {
        if (! r.dir.isDirectory()) return;
        std::vector<std::pair<juce::File, int>> stack { { r.dir, 0 } };
        while (! stack.empty())
        {
            auto [cur, depth] = stack.back(); stack.pop_back();
            for (const auto& e : juce::RangedDirectoryIterator (cur, false, "*", juce::File::findFilesAndDirectories))
            {
                const auto f = e.getFile();
                if (f.getFileName().startsWithChar ('.')) continue;
                if (fmtOfExt (f.getFileExtension()).isNotEmpty()) { fn (f); continue; }
                if (e.isDirectory() && ! f.isSymbolicLink() && depth + 1 < r.depth) stack.push_back ({ f, depth + 1 });
            }
        }
    }

    //==========================================================================
    // metadata
    struct Meta { juce::String vendor = "Unknown", name, purpose = juce::String::fromUTF8 ("\xe2\x80\x94"), bundleId, version; };

    juce::var readPlist (const juce::File& bundle);                  // Platform.cpp (Mac: Info.plist via plutil-free XML or binary)
    Meta readWindowsMeta (const juce::File& pluginFile);             // Platform.cpp (Windows: moduleinfo.json / version resource)

    inline juce::String auTypeName (const juce::String& t)
    {
        static const std::map<juce::String, juce::String> m { { "aufx", "Effect" }, { "aumu", "Instrument" }, { "aumi", "MIDI Effect" },
            { "aumf", "MIDI-controlled Effect" }, { "augn", "Generator" }, { "auol", "Offline Effect" }, { "aufc", "Format Converter" },
            { "aumx", "Mixer" }, { "aupn", "Panner" }, { "auou", "Output" } };
        auto it = m.find (t); return it == m.end() ? juce::String() : it->second;
    }

    inline Meta metaFor (const juce::File& f, const juce::String& fmt, const Root& root)
    {
        Meta m;
       #if JUCE_MAC
        const auto pl = readPlist (f);
        if (auto* comps = pl.getProperty ("AudioComponents", {}).getArray())
        {
            juce::StringArray types, tags;
            for (auto& c : *comps)
            {
                const auto nm = c.getProperty ("name", "").toString();
                if (nm.containsChar (':'))
                {
                    if (m.vendor == "Unknown" && nm.upToFirstOccurrenceOf (":", false, false).trim().isNotEmpty()) m.vendor = nm.upToFirstOccurrenceOf (":", false, false).trim();
                    if (m.name.isEmpty()) m.name = nm.fromFirstOccurrenceOf (":", false, false).trim();
                }
                const auto t = auTypeName (c.getProperty ("type", "").toString()); if (t.isNotEmpty()) types.addIfNotAlreadyThere (t);
                if (auto* tg = c.getProperty ("tags", {}).getArray()) for (auto& x : *tg) if (x.toString() != "Effects" && x.toString() != "Effect") tags.addIfNotAlreadyThere (x.toString());
            }
            if (fmt == "AU")
            {
                m.purpose = types.isEmpty() ? juce::String ("Audio Unit") : types.joinIntoString (" / ");
                tags.removeRange (3, 100);
                if (! tags.isEmpty()) m.purpose << juce::String::fromUTF8 (" \xe2\x80\x94 ") << tags.joinIntoString (", ");
            }
        }
        m.bundleId = pl.getProperty ("CFBundleIdentifier", "").toString();
        m.version = pl.getProperty ("CFBundleShortVersionString", "").toString().trim();
        if (m.version.isEmpty()) m.version = pl.getProperty ("CFBundleVersion", "").toString().trim();
        if (m.vendor == "Unknown")
        {
            const auto parts = juce::StringArray::fromTokens (m.bundleId, ".", "");
            if (parts.size() >= 2 && juce::StringArray { "com", "net", "org", "de", "co", "uk", "io", "eu", "fr" }.contains (parts[0].toLowerCase()))
                m.vendor = parts[1].replaceCharacters ("-_", "  ");
        }
        if (m.name.isEmpty()) m.name = pl.getProperty ("CFBundleName", f.getFileNameWithoutExtension()).toString();
        if (fmt != "AU")
            for (auto* k : { "VST3Category", "Category", "AudioUnit Category" })
            {
                const auto v = pl.getProperty (k, "").toString().trim();
                if (v.isNotEmpty()) { m.purpose = v.containsIgnoreCase ("inst") ? "Instrument" : (v.containsIgnoreCase ("fx") || v.containsIgnoreCase ("effect")) ? "Effect" : v; break; }
            }
       #else
        m = readWindowsMeta (f);
        if (m.name.isEmpty()) m.name = f.getFileNameWithoutExtension();
       #endif
        if (m.name.trim().isEmpty()) m.name = f.getFileNameWithoutExtension();   // a blank CFBundleName (seen on CLAP bundles)
        if (m.vendor == "Unknown" || m.vendor.isEmpty())
        {
            // VST3 / AAX / CLAP often sit in a vendor folder under the root
            const auto rel = f.getParentDirectory().getRelativePathFrom (root.dir);
            if (rel.isNotEmpty() && rel != "." && ! rel.startsWith ("..")) m.vendor = juce::StringArray::fromTokens (rel, "/\\", "")[0];
            if (m.vendor.isEmpty()) m.vendor = "Unknown";
        }
        return m;
    }

    inline juce::Time newestMtime (const juce::File& b)
    {
        juce::Time t = b.getLastModificationTime();
        for (auto f : { b.getChildFile ("Contents/Info.plist"), b.getChildFile ("Contents/moduleinfo.json") }) if (f.exists()) t = juce::jmax (t, f.getLastModificationTime());
        const auto mac = b.getChildFile ("Contents/MacOS");
        if (mac.isDirectory()) for (const auto& e : juce::RangedDirectoryIterator (mac, false)) t = juce::jmax (t, e.getModificationTime());
        return t;
    }

    //==========================================================================
    // SCAN: every bundle grouped into one row per product (by bundle id, then vendor|name)
    inline std::vector<Plugin> scan (const std::function<void (const juce::String&)>& progress, const std::atomic<bool>& cancel)
    {
        struct S { SubBundle b; juce::String vendor, purpose; juce::Time t; };
        std::vector<S> subs; std::set<juce::String> seen;
        for (auto& r : formatRoots())
        {
            iterBundles (r, [&] (const juce::File& f)
            {
                if (cancel) return;
                const auto real = f.getLinkedTarget().getFullPathName();
                if (! seen.insert (real).second) return;
                if (progress) progress ("Reading " + f.getFileName());
                auto fmt = fmtOfExt (f.getFileExtension()); if (fmt.isEmpty()) fmt = r.kind;
                const auto m = metaFor (f, fmt, r);
                S s; s.b.path = f; s.b.fmt = fmt; s.b.rawName = m.name; s.b.name = stripVendor (m.name, m.vendor); s.b.bundleId = m.bundleId; s.b.version = m.version;
                s.vendor = m.vendor; s.purpose = m.purpose; s.t = newestMtime (f);
                subs.push_back (s);
            });
        }
        std::vector<Plugin> products; std::map<juce::String, size_t> byKey, byBid;
        for (auto& s : subs)
        {
            const auto nb = norm (s.b.bundleId), key = norm (s.vendor) + "|" + norm (s.b.name);
            size_t idx = SIZE_MAX;
            if (nb.isNotEmpty() && byBid.count (nb)) idx = byBid[nb];
            else if (byKey.count (key)) idx = byKey[key];
            if (idx == SIZE_MAX) { Plugin p; p.name = s.b.name; p.vendor = s.vendor; p.purpose = s.purpose; p.modified = s.t; products.push_back (p); idx = products.size() - 1; }
            if (! byKey.count (key)) byKey[key] = idx;
            if (nb.isNotEmpty() && ! byBid.count (nb)) byBid[nb] = idx;
            auto& p = products[idx];
            p.bundles.push_back (s.b);
            p.modified = juce::jmax (p.modified, s.t);
            const auto dash = juce::String::fromUTF8 ("\xe2\x80\x94");
            if ((p.purpose == dash || p.purpose.isEmpty()) && s.purpose != dash && s.purpose.isNotEmpty()) p.purpose = s.purpose;
            if (s.b.fmt == "AU") p.name = s.b.name;   // prefer the AU display name
        }
        return products;
    }

    //==========================================================================
    // SCORE: how sure are we that `candidate` belongs to `plugin`. `loose` = the match rests on one shared word or a short
    // name inside a longer one ("Room" in "Room EQ Wizard"): never ticked for removal automatically.
    struct Match { Conf first = Conf::None; juce::String second; bool loose = false; };
    inline Match score (const juce::String& candidate, const Plugin& plugin)
    {
        const auto f = juce::File::createFileWithoutCheckingPath (candidate);
        const auto stem = candidate.containsChar ('/') || candidate.containsChar ('\\') ? f.getFileNameWithoutExtension() : (candidate.lastIndexOfChar ('.') > 0 ? candidate.upToLastOccurrenceOf (".", false, false) : candidate);
        const auto candNorm = norm (stem), candFull = norm (candidate);
        const auto candTok = tokens (stem);
        std::set<juce::String> bids; for (auto& b : plugin.bundleIds()) bids.insert (norm (b));
        for (auto& b : bids) if (candNorm == b || candFull == b) return { Conf::Exact, "bundle id" };
        const auto forms = plugin.matchForms();
        for (auto& form : forms) if (form.length() >= 3 && candNorm == form) return { Conf::Exact, "name '" + plugin.name + "'" };
        for (auto& b : bids) if (b.length() >= 8 && candFull.contains (b)) return { Conf::Likely, "bundle id prefix" };
        std::vector<juce::String> sorted (forms.begin(), forms.end());
        std::sort (sorted.begin(), sorted.end(), [] (auto& a, auto& b) { return a.length() > b.length(); });
        const auto vnormAll = norm (plugin.vendor);
        for (auto& form : sorted)
            if (form.length() >= 4 && candNorm.contains (form))
                return { Conf::Likely, "contains '" + plugin.name + "'", ! (form.length() >= 8 || (vnormAll.length() >= 4 && candNorm.contains (vnormAll))) };
        {
            juce::StringArray ov; int longest = 0;
            for (auto& t : tokens (plugin.name)) if (candTok.count (t)) { ov.add (t); longest = juce::jmax (longest, t.length()); }
            if (! ov.isEmpty() && longest >= 4) { ov.sort (true); ov.removeRange (2, 100); return { Conf::Likely, "matches " + ov.joinIntoString (", "), true }; }
        }
        const auto v = plugin.vendor.trim().toLowerCase();
        if (v.isEmpty() || v == "unknown") return { Conf::None, {} };
        const auto vnorm = norm (plugin.vendor);
        if (vnorm.length() >= 4 && candNorm.contains (vnorm)) return { Conf::Shared, "vendor '" + plugin.vendor + "'" };
        int longest = 0; for (auto& t : tokens (plugin.vendor)) if (candTok.count (t)) longest = juce::jmax (longest, t.length());
        if (longest >= 4) return { Conf::Shared, "vendor '" + plugin.vendor + "'", true };
        return { Conf::None, {} };
    }

    inline std::pair<juce::int64, bool> dirSize (const juce::File& f, double budgetSec = 0.3)
    {
        if (! f.isDirectory() || f.isSymbolicLink()) return { f.getSize(), false };
        juce::int64 total = 0; const auto deadline = juce::Time::getMillisecondCounterHiRes() + budgetSec * 1000.0;
        for (const auto& e : juce::RangedDirectoryIterator (f, true, "*", juce::File::findFiles))
        {
            total += e.getFileSize();
            if (juce::Time::getMillisecondCounterHiRes() > deadline) return { total, true };
        }
        return { total, false };
    }

    //==========================================================================
    // SWEEP: everything belonging to the ticked plug-ins
    inline std::vector<Hit> findRelated (const std::vector<Plugin>& all, const std::function<void (const juce::String&)>& progress,
                                         const std::atomic<bool>* cancel = nullptr)
    {
        auto stopped = [cancel] { return cancel != nullptr && cancel->load(); };
        std::vector<const Plugin*> selected, keepers;
        for (auto& p : all) (p.checked ? selected : keepers).push_back (&p);
        std::set<juce::String> own; for (auto* p : selected) for (auto& b : p->bundles) own.insert (b.path.getFullPathName());
        std::set<juce::String> keeperVendors; for (auto* k : keepers) keeperVendors.insert (norm (k->vendor));
        std::set<juce::String> cleared;   // vendors being removed completely: their shared folders have nothing left to serve
        for (auto* p : selected) { const auto v = p->vendor.trim().toLowerCase(); if (v.isNotEmpty() && v != "unknown" && ! keeperVendors.count (norm (p->vendor))) cleared.insert (norm (p->vendor)); }

        std::map<juce::String, Hit> hits;
        auto add = [&] (const juce::File& path, const juce::String& kind, const juce::String& reason, Conf c)
        {
            const auto k = path.getFullPathName();
            if (auto it = hits.find (k); it != hits.end())
            {
                auto& cur = it->second;
                if (c == Conf::Conflict) { cur.conf = Conf::Conflict; cur.reason = reason; }
                else if (cur.conf != Conf::Conflict && rank (c) > rank (cur.conf)) { cur.conf = c; cur.reason = reason; }
                return;
            }
            Hit h; h.path = path; h.kind = kind; h.reason = reason; h.conf = c;
            std::tie (h.size, h.sizePartial) = dirSize (path);
            hits[k] = h;
        };
        auto bestKeeper = [&] (const juce::String& label) -> std::pair<int, const Plugin*>
        {
            int best = 0; const Plugin* who = nullptr;
            for (auto* k : keepers) { const auto r = rank (score (label, *k).first); if (r > best) { best = r; who = k; } }
            return { best, who };
        };

        if (progress) progress ("indexing plug-in folders");
        struct Cand { juce::File f; juce::String kind, label; };
        std::vector<Cand> catalog;
        for (auto& r : formatRoots()) iterBundles (r, [&] (const juce::File& f) { auto fmt = fmtOfExt (f.getFileExtension()); catalog.push_back ({ f, fmt.isEmpty() ? r.kind : fmt, f.getFileNameWithoutExtension() }); });
        for (auto& r : supportRoots())
        {
            if (! r.dir.isDirectory()) continue;
            for (const auto& e : juce::RangedDirectoryIterator (r.dir, false, "*", juce::File::findFilesAndDirectories))
                if (! e.getFile().getFileName().startsWithChar ('.')) catalog.push_back ({ e.getFile(), r.kind, e.getFile().getFileName() });
        }
       #if JUCE_MAC
        if (juce::File ("/var/db/receipts").isDirectory())
            for (const auto& e : juce::RangedDirectoryIterator (juce::File ("/var/db/receipts"), false))
                catalog.push_back ({ e.getFile(), "Receipt", e.getFile().getFileNameWithoutExtension() });
       #endif
        catalog.erase (std::remove_if (catalog.begin(), catalog.end(), [] (const Cand& c) { return isProtected (c.label); }), catalog.end());

        for (auto* p : selected)
        {
            if (stopped()) return {};
            if (progress) progress (p->name);
            for (auto& b : p->bundles) add (b.path, b.fmt, "selected plugin", Conf::Exact);
            for (auto& c : catalog)
            {
                if (stopped()) return {};
                if (own.count (c.f.getFullPathName())) continue;
                auto [conf, reason, loose] = score (c.label, *p);
                if (conf == Conf::None) continue;
                auto [kr, keeper] = bestKeeper (c.label);
                if (kr > rank (conf)) { add (c.f, c.kind, "belongs to '" + keeper->name + "', which you are keeping", Conf::Conflict); continue; }
                // every plug-in of this vendor is going: its own folders go too, but never on the strength of one shared word
                if ((conf == Conf::Shared || conf == Conf::Likely) && ! loose && cleared.count (norm (p->vendor))) { conf = Conf::Exact; reason << juce::String::fromUTF8 (" \xe2\x80\x94 removing every ") << p->vendor << " plugin"; }
                else if (conf == Conf::Shared && keeper != nullptr) reason << juce::String::fromUTF8 (" \xe2\x80\x94 '") << keeper->name << "' still installed";
                add (c.f, c.kind, reason, conf);
            }
        }
        std::vector<Hit> out; for (auto& [k, h] : hits) { h.checked = h.conf == Conf::Exact; out.push_back (h); }
        auto order = [] (Conf c) { return c == Conf::Exact ? 0 : c == Conf::Likely ? 1 : c == Conf::Shared ? 2 : 3; };
        std::sort (out.begin(), out.end(), [&] (auto& a, auto& b)
        { if (order (a.conf) != order (b.conf)) return order (a.conf) < order (b.conf);
          if (a.kind != b.kind) return a.kind < b.kind; return a.path.getFullPathName().compareIgnoreCase (b.path.getFullPathName()) < 0; });
        return out;
    }

    inline juce::String humanSize (juce::int64 n)
    {
        double v = (double) n; const char* u[] = { "B", "KB", "MB", "GB", "TB" };
        int i = 0; while (v >= 1024.0 && i < 4) { v /= 1024.0; ++i; }
        return i == 0 ? juce::String ((int) n) + " B" : juce::String (v, 1) + " " + u[i];
    }
}
