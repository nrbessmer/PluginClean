/*
  PluginClean - Updates.h
  "Check for updates": for each plug-in, find the newest version on the web and say what to do about it.
    1. Tully EDM Vibe products: the versions.json the download site publishes (exact).
    2. Everything else: a web search (two search engines, alternated so neither is hammered). A version number is taken only when it sits right next to
       the plug-in's name in a result title or snippet, so the answer is "probably", and every row links to where it was found.
  Results are cached for a week so a second check is instant and the search engine is not hammered.
  MIT licence. (c) 2026 nrbessmer / Tully EDM Vibe
*/
#pragma once
#include "Scanner.h"
#include <regex>
#include <thread>

namespace pc
{
    enum class UpState { Unknown, Current, Update, Check, Blocked };

    struct UpdateInfo
    {
        juce::String name, vendor, installed, latest, link, source, todo;
        UpState state = UpState::Unknown;
        bool exact = false;   // from the vendor's own feed, not a web search
        juce::String manager; // the vendor's updater app, when it is installed on this computer (Update opens it)
    };

    inline juce::String upStateName (UpState s)
    {
        switch (s) { case UpState::Current: return "Up to date"; case UpState::Update: return "Update available";
                     case UpState::Check: return "Check the link"; case UpState::Blocked: return "Try again later"; default: return "No version found"; }
    }

    //==========================================================================
    // versions: "1.2.10" > "1.2.9"; non-numeric parts are ignored
    inline std::vector<int> verParts (const juce::String& v)
    {
        std::vector<int> out;
        for (auto p : juce::StringArray::fromTokens (v.trim().trimCharactersAtStart ("vV"), ".", ""))
        {
            const auto d = p.initialSectionContainingOnly ("0123456789");
            if (d.isEmpty()) break;
            out.push_back (d.getIntValue());
        }
        while (out.size() > 1 && out.back() == 0) out.pop_back();
        return out;
    }
    inline int verCompare (const juce::String& a, const juce::String& b)
    {
        auto x = verParts (a), y = verParts (b);
        for (size_t i = 0; i < std::max (x.size(), y.size()); ++i)
        {
            const int p = i < x.size() ? x[i] : 0, q = i < y.size() ? y[i] : 0;
            if (p != q) return p < q ? -1 : 1;
        }
        return 0;
    }
    // a version a person would recognise: 1 to 4 numeric parts, a sane major
    inline bool plausibleVersion (const juce::String& v)
    {
        const auto p = verParts (v);
        // real versions: major < 100, minor < 100, patch < 1000 (a 4th part may be a long build number)
        return ! p.empty() && p.size() <= 4 && p[0] < 100 && (p.size() < 2 || p[1] < 100) && (p.size() < 3 || p[2] < 1000) && v.trim().isNotEmpty();
    }

    //==========================================================================
    // what to do: the vendor's own manager app when there is one, else the installer from the link
    struct Manager { const char* key; const char* what; const char* app; };
    inline const Manager* managerFor (const juce::String& vendor)
    {
        static const Manager managers[] = {
            { "nativeinstruments", "Open Native Access and click Update", "Native Access" },
            { "izotope", "Open Native Access (iZotope is part of Native Instruments) and click Update", "Native Access" },
            { "arturia", "Open Arturia Software Center and click Update", "Arturia Software Center" },
            { "pluginalliance", "Open the Plugin Alliance Installation Manager and install the update", "Plugin Alliance Installation Manager" },
            { "brainworx", "Open the Plugin Alliance Installation Manager and install the update", "Plugin Alliance Installation Manager" },
            { "waves", "Open Waves Central and update the plug-in", "Waves Central" },
            { "slatedigital", "Open Slate Digital Connect and update", "Slate Digital Connect" },
            { "universalaudio", "Open UA Connect and update", "UA Connect" },
            { "uaudio", "Open UA Connect and update", "UA Connect" },
            { "spitfire", "Open the Spitfire Audio app and update", "Spitfire Audio" },
            { "output", "Open Output Hub and update", "Output Hub" },
            { "softube", "Open Softube Central and update", "Softube Central" },
            { "antares", "Open Antares Central and update", "Antares Central" },
            { "cymatics", "Open Cymatics Hub and update", "Cymatics Hub" },
            { "minimal", "Open Minimal Hub and update", "Minimal Hub" },
            { "roli", "Open ROLI Connect and update", "ROLI Connect" },
            { "landr", "Open the LANDR app and update", "" },
            { "kilohearts", "Run the latest Kilohearts Installer", "Kilohearts Installer" },
            { "elektron", "Download and run the latest Overbridge installer", "" },
            { "eventide", "Update with the Eventide installer from your account", "" },
            { "sonible", "Download the update from your sonible account", "" },
            { "babyaudio", "Download the new installer from your Baby Audio account", "" },
            { "fabfilter", "Download the installer from fabfilter.com/download and run it", "" },
            { "tullyedmvibe", "Use your private download link (from your purchase email) to get the new installer, then run it", "" },
        };
        const auto v = norm (vendor);
        for (auto& m : managers) if (v.contains (m.key)) return &m;
        return nullptr;
    }
    // where the vendor's updater app is installed, if it is
    inline juce::File managerApp (const juce::String& vendor)
    {
        const auto* m = managerFor (vendor);
        if (m == nullptr || juce::String (m->app).isEmpty()) return {};
       #if JUCE_MAC
        for (auto dir : { juce::File ("/Applications"), juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Applications") })
        {
            const auto f = dir.getChildFile (juce::String (m->app) + ".app");
            if (f.isDirectory()) return f;
        }
       #elif JUCE_WINDOWS
        // Start-menu shortcuts are where Windows installers register their apps
        for (auto dir : { juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory).getParentDirectory().getChildFile ("ProgramData\\Microsoft\\Windows\\Start Menu\\Programs"),
                          juce::File ("C:\\ProgramData\\Microsoft\\Windows\\Start Menu\\Programs"),
                          juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Microsoft\\Windows\\Start Menu\\Programs") })
            if (dir.isDirectory())
                for (const auto& e : juce::RangedDirectoryIterator (dir, true, juce::String (m->app) + ".lnk"))
                    return e.getFile();
       #endif
        return {};
    }
    inline juce::String howToUpdate (const juce::String& vendor, bool hasLink)
    {
        const auto* m = managerFor (vendor);
        juce::String what = m ? juce::String (m->what) : juce::String();
        if (what.isEmpty())
            what = hasLink ? "Download the latest installer from the link and run it" : "Look for the update on the vendor's website";
        if (managerApp (vendor) != juce::File()) what = "Press Update to open " + juce::String (m->app) + " (it is installed), then update the plug-in there";
        return "Quit your DAW. " + what + ", then reopen the DAW and let it rescan plug-ins.";
    }

    //==========================================================================
    // `cancel` (optional): stop reading as soon as it is set (Stop / quitting must not wait for a slow page)
    inline juce::String fetchText (const juce::String& url, int timeoutMs, int* statusOut = nullptr, const std::atomic<bool>* cancel = nullptr)
    {
        int status = 0;
        auto opts = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                        .withConnectionTimeoutMs (timeoutMs).withStatusCode (&status).withNumRedirectsToFollow (5)
                        .withExtraHeaders ("User-Agent: Mozilla/5.0 (Macintosh; Intel Mac OS X 14_0) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/17.0 Safari/605.1.15\r\nAccept-Language: en\r\n");
        std::unique_ptr<juce::InputStream> in (juce::URL (url).createInputStream (opts));
        if (statusOut) *statusOut = status;
        if (in == nullptr) return {};
        juce::MemoryOutputStream mo;
        char buf[16384];
        const auto deadline = juce::Time::getMillisecondCounterHiRes() + timeoutMs * 2.0;   // a page that trickles in is given up too
        while (! in->isExhausted())
        {
            if ((cancel != nullptr && cancel->load()) || juce::Time::getMillisecondCounterHiRes() > deadline || mo.getDataSize() > 4 * 1024 * 1024) break;
            const int n = in->read (buf, (int) sizeof (buf));
            if (n <= 0) break;
            mo.write (buf, (size_t) n);
        }
        return mo.toUTF8();
    }

    inline juce::String htmlText (juce::String s)
    {
        juce::String out; bool tag = false;
        for (auto c : s) { if (c == '<') tag = true; else if (c == '>') tag = false; else if (! tag) out += c; }
        return out.replace ("&amp;", "&").replace ("&#x27;", "'").replace ("&#39;", "'").replace ("&quot;", "\"").replace ("&lt;", "<")
                  .replace ("&gt;", ">").replace ("&nbsp;", " ").replace ("&#x2F;", "/").trim();
    }

    struct WebResult { juce::String title, snippet, url, host, path; };

    inline juce::String hostOf (const juce::String& url) { return url.fromFirstOccurrenceOf ("://", false, false).upToFirstOccurrenceOf ("/", false, false).replace ("www.", ""); }

    // music-production sites: only these (and the vendor's own site) are used for versions and links
    inline bool isMusicSite (const juce::String& host)
    {
        static const juce::StringArray sites { "kvraudio.com", "pluginboutique.com", "splice.com", "gearspace.com", "gearnews.com", "musicradar.com",
            "synthanatomy.com", "rekkerd.org", "bedroomproducersblog.com", "audioplugin.deals", "vstbuzz.com", "bestservice.com", "sweetwater.com",
            "thomann.de", "thomann.co.uk", "thomannmusic.com", "plugins4free.com", "audiopluginsforfree.com", "soundonsound.com", "attackmagazine.com",
            "musictech.com", "loopmasters.com", "adsrsounds.com", "producerspot.com", "audiodeluxe.com", "jrrshop.com", "pluginfox.com",
            "plugin-alliance.com", "native-instruments.com", "waves.com", "izotope.com", "arturia.com", "uaudio.com", "softube.com", "fabfilter.com",
            "valhalladsp.com", "u-he.com", "kilohearts.com", "xferrecords.com", "babyaud.io", "slatedigital.com", "output.com", "spitfireaudio.com",
            "edmprod.com", "tullyedmvibe.com" };
        const auto h = host.toLowerCase().replace ("www.", "");
        for (auto& s : sites) if (h == s || h.endsWith ("." + s)) return true;
        return false;
    }

    // Brave Search's results page. Returns false when it refused (rate limit / robot check).
    inline bool braveSearch (const juce::String& query, std::vector<WebResult>& out, const std::atomic<bool>* cancel = nullptr)
    {
        int status = 0;
        const auto page = fetchText ("https://search.brave.com/search?q=" + juce::URL::addEscapeChars (query, true) + "&source=web", 15000, &status, cancel);
        if (page.isEmpty() || (status != 0 && status != 200) || ! page.contains ("search-snippet-title")) return false;
        for (int pos = page.indexOf ("data-type=\"web\""); pos >= 0; )
        {
            const int next = page.indexOf (pos + 10, "data-type=\"web\"");
            const auto block = page.substring (pos, next < 0 ? page.length() : next);
            pos = next;
            WebResult r;
            const int h = block.indexOf ("href=\""); if (h < 0) continue;
            auto href = block.substring (h + 6, block.indexOf (h + 6, "\""));
            const int c = block.indexOf ("<cite");
            const auto cite = c >= 0 ? htmlText (block.substring (block.indexOf (c, ">") + 1, block.indexOf (c, "</cite>"))) : juce::String();
            if (href.startsWith ("http")) r.url = href;
            else if (href.startsWith ("/")) r.url = "https://search.brave.com" + href;   // Brave's redirect to the page
            else continue;
            // the real address, as Brave prints it: "https://babyaud.io > transit"
            r.host = (cite.isNotEmpty() ? cite : r.url).fromFirstOccurrenceOf ("://", false, false).upToFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf ("/", false, false).replace ("www.", "").trim();
            if (r.host.isEmpty()) r.host = hostOf (r.url);
            if (cite.containsChar (0x203a))
            {
                juce::StringArray parts; parts.addTokens (cite.fromFirstOccurrenceOf (juce::String::charToString (0x203a), false, false), juce::String::charToString (0x203a), "");
                parts.trim(); parts.removeEmptyStrings();
                r.path = parts.joinIntoString ("/");
            }
            const int t = block.indexOf ("search-snippet-title");
            if (t >= 0) r.title = htmlText (block.substring (block.indexOf (t, ">") + 1, block.indexOf (t, "</div>")));
            const int sn = block.indexOf ("class=\"content ");
            if (sn >= 0) r.snippet = htmlText (block.substring (block.indexOf (sn, ">") + 1, block.indexOf (sn, "</div>")));
            if (r.title.isNotEmpty()) out.push_back (r);
        }
        return ! out.empty();
    }

    // DuckDuckGo's plain HTML results page. Returns false when the search engine refused (rate limit / robot check).
    inline bool ddgSearch (const juce::String& query, std::vector<WebResult>& out, const std::atomic<bool>* cancel = nullptr)
    {
        int status = 0;
        const auto page = fetchText ("https://html.duckduckgo.com/html/?q=" + juce::URL::addEscapeChars (query, true), 15000, &status, cancel);
        if (page.isEmpty() || (status != 0 && status != 200)) return false;
        int pos = 0;
        while ((pos = page.indexOf (pos, "class=\"result__a\"")) >= 0)
        {
            WebResult r;
            // a page cut short (slow connection) can end mid-result: stop there, never search from the start again
            const int h = page.indexOf (pos, "href=\""); if (h < 0) break;
            const int he = page.indexOf (h + 6, "\""); if (he < 0) break;
            r.url = page.substring (h + 6, he);
            if (r.url.contains ("uddg=")) r.url = juce::URL::removeEscapeChars (r.url.fromFirstOccurrenceOf ("uddg=", false, false).upToFirstOccurrenceOf ("&", false, false));
            if (r.url.startsWith ("//")) r.url = "https:" + r.url;
            const int te = page.indexOf (he, "</a>"); if (te <= pos) break;
            r.title = htmlText (page.substring (page.indexOf (he, ">") + 1, te));
            const int next = page.indexOf (te, "class=\"result__a\"");
            const int sn = page.indexOf (te, "class=\"result__snippet\"");
            if (sn >= 0 && (next < 0 || sn < next)) r.snippet = htmlText (page.substring (page.indexOf (sn, ">") + 1, page.indexOf (sn, "</a>")));
            pos = te;
            if (r.url.contains ("duckduckgo.com/y.js") || ! r.url.startsWith ("http")) continue;   // ads
            r.host = hostOf (r.url);
            r.path = r.url.fromFirstOccurrenceOf ("://", false, false).fromFirstOccurrenceOf ("/", false, false).upToFirstOccurrenceOf ("?", false, false);
            out.push_back (r);
        }
        return ! out.empty();
    }

    // version numbers written right after (or just before) the plug-in's name, e.g. "Supermassive v6.0", "version 6.0 of Supermassive"
    inline juce::StringArray versionsNear (const juce::String& text, const juce::String& name)
    {
        juce::StringArray found;
        const auto want = norm (name);
        if (want.length() < 3) return found;
        // squeeze the text to letters/digits, keeping where each one came from
        juce::String sq; std::vector<int> from;
        for (int i = 0; i < text.length(); ++i)
        {
            const auto c = juce::CharacterFunctions::toLowerCase (text[i]);
            if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) { sq += c; from.push_back (i); }
        }
        static const std::regex after (R"(^[\s:\-–—,'"()]*(?:(?:v|ver\.?|version)\s*)?(\d{1,2}(?:\.\d{1,4}){0,3})(?![\d.]*\s*(?:%|gb\b|mb\b|khz\b|hz\b|db\b|ms\b|x\b|bit\b)))", std::regex::icase);
        static const std::regex before (R"((?:v|ver\.?|version)\s*(\d{1,2}(?:\.\d{1,4}){1,3})\s*(?:of|for)?\s*(?:the\s*)?[^.\d]{0,20}$)", std::regex::icase);
        static const std::regex otherThing (R"((macos|os x|windows|win|ios|logic pro|ableton live|live|pro tools|cubase|fl studio|vst|aax|au|clap|mpe|ram|cpu)\s*$)", std::regex::icase);
        for (int at = sq.indexOf (want); at >= 0; at = sq.indexOf (at + 1, want))
        {
            const int endOrig = from[(size_t) (at + want.length() - 1)] + 1, startOrig = from[(size_t) at];
            // the name itself must not run on into more letters ("Supermassive" inside "SupermassiveX")
            if (endOrig < text.length() && juce::CharacterFunctions::isLetter (text[endOrig])) continue;
            if (startOrig > 0 && juce::CharacterFunctions::isLetter (text[startOrig - 1])) continue;
            const std::string tail = text.substring (endOrig, endOrig + 40).toStdString();
            std::smatch m;
            if (std::regex_search (tail, m, after))
            {
                const juce::String v (m[1].str());
                // a bare "2" after the name is only a version when written "v2" / "version 2" (otherwise "Transit 2" is a product)
                const bool marked = juce::String (m[0].str()).containsIgnoreCase ("v");
                if ((v.containsChar ('.') || marked) && plausibleVersion (v)) found.addIfNotAlreadyThere (v);
            }
            const std::string head = text.substring (juce::jmax (0, startOrig - 40), startOrig).toStdString();
            if (std::regex_search (head, m, before) && ! std::regex_search (head.substr (0, (size_t) m.position (0)), otherThing))
                if (plausibleVersion (m[1].str())) found.addIfNotAlreadyThere (juce::String (m[1].str()));
        }
        return found;
    }

    // changelog lines on the vendor's own page: "v2.1 - Released ...", "Version 2.1.3"
    inline juce::StringArray changelogVersions (const juce::String& text)
    {
        juce::StringArray found;
        static const std::regex re (R"((?:^|[^a-z0-9])(?:v|version\s*)(\d{1,2}(?:\.\d{1,4}){1,3})\b)", std::regex::icase);
        const std::string t = text.toStdString();
        for (auto it = std::sregex_iterator (t.begin(), t.end(), re); it != std::sregex_iterator(); ++it)
            if (plausibleVersion ((*it)[1].str())) found.addIfNotAlreadyThere ((*it)[1].str());
        return found;
    }

    //==========================================================================
    class UpdateChecker
    {
    public:
        static constexpr const char* tullyFeed = "https://nrbessmer.github.io/tullyedmvibe-downloads/versions.json";

        UpdateChecker()
        {
            cacheFile = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                       #if JUCE_MAC
                        .getChildFile ("Application Support")
                       #endif
                        .getChildFile ("PluginClean").getChildFile ("updates.json");
            if (auto j = juce::JSON::parse (cacheFile); j.isObject()) cache = j;
            else cache = juce::var (new juce::DynamicObject());
        }

        // check `plugins` one by one; progress(i, n, name) after each; stops early when cancel is set
        std::vector<UpdateInfo> run (const std::vector<Plugin>& plugins, const std::function<void (int, int, const juce::String&)>& progress,
                                     const std::function<void (const UpdateInfo&)>& onResult, const std::atomic<bool>& cancel)
        {
            std::vector<UpdateInfo> out;
            loadTullyFeed();
            bool blocked = false;
            const auto now = juce::Time::currentTimeMillis();
            for (size_t i = 0; i < plugins.size() && ! cancel; ++i)
            {
                const auto& p = plugins[i];
                if (progress) progress ((int) i, (int) plugins.size(), p.name);
                UpdateInfo u; u.name = p.name; u.vendor = p.vendor; u.installed = installedVersion (p);
                const auto key = p.key() + "|" + u.installed + "|v2";   // v2: product-page links
                // Tully products: always the live feed (exact, and a new release must show at once - never a week-old cached answer)
                if (checkTully (p, u)) {}
                else if (auto c = cache.getProperty (juce::Identifier (key), {}); c.isObject() && now - (juce::int64) c.getProperty ("t", 0) < 7LL * 24 * 3600 * 1000)
                    fromVar (c, u);
                else
                {
                    if (blocked || cancel) u.state = UpState::Blocked;
                    else if (! checkWeb (p, u, cancel)) { blocked = ! cancel; u.state = UpState::Blocked; }
                }
                if (u.link.isEmpty()) { u.link = "https://search.brave.com/search?q=" + juce::URL::addEscapeChars (query (p), true); u.source = "web search"; }
                if (auto app = managerApp (p.vendor); app != juce::File()) u.manager = app.getFullPathName();
                if (u.todo.isEmpty())
                    u.todo = u.state == UpState::Update ? howToUpdate (p.vendor, true)
                           : u.state == UpState::Current ? juce::String ("Nothing to do.")
                           : u.state == UpState::Blocked ? juce::String ("Not checked yet: too many searches in a row. Check again later (finished rows are remembered), or open the link.")
                           : juce::String ("Open the link and compare with the installed version.");
                if (u.state != UpState::Blocked && ! u.exact) cache.getDynamicObject()->setProperty (juce::Identifier (key), toVar (u, now));
                out.push_back (u);
                if (onResult) onResult (u);
            }
            cacheFile.getParentDirectory().createDirectory();
            cacheFile.replaceWithText (juce::JSON::toString (cache));
            return out;
        }

        std::function<void (const juce::String&)> note;   // "waiting..." messages for the status line

        static juce::String installedVersion (const Plugin& p)
        {
            juce::String best;
            for (auto& b : p.bundles) if (b.version.isNotEmpty() && plausibleVersion (b.version) && (best.isEmpty() || verCompare (b.version, best) > 0)) best = b.version;
            if (best.isEmpty()) for (auto& b : p.bundles) if (b.version.isNotEmpty()) { best = b.version; break; }
            return best;
        }

    private:
        // the vendor without "LLC", "Inc." and the like
        static juce::String cleanVendor (const juce::String& vendor)
        {
            juce::StringArray w; w.addTokens (vendor.replaceCharacters (",.", "  "), " ", "");
            w.removeEmptyStrings();
            for (auto* x : { "llc", "inc", "ltd", "gmbh", "ab", "sas", "sarl", "bv", "co", "corp", "limited", "srl", "oy", "as", "aps", "kg" })
                for (int i = w.size(); --i >= 1;) if (w[i].equalsIgnoreCase (x)) w.remove (i);
            const auto out = w.joinIntoString (" ");
            return out.equalsIgnoreCase ("unknown") ? juce::String() : out;
        }
        // the product's own full name: the bundle name ("ValhallaFreqEcho") when the display name is a shortened form of it
        static juce::String productName (const Plugin& p)
        {
            juce::String best = p.name;
            for (auto& b : p.bundles)
                if (b.rawName.length() > best.length() && norm (b.rawName).contains (norm (p.name)) && b.rawName.length() <= 40) best = b.rawName;
            return best;
        }
        static juce::String query (const Plugin& p)
        {
            const auto v = cleanVendor (p.vendor), n = productName (p);
            return "\"" + n + "\" " + (v.isEmpty() || norm (n).contains (norm (v)) ? juce::String() : v + " ") + "audio plugin latest version";
        }

        void loadTullyFeed()
        {
            if (tullyLoaded) return;
            tullyLoaded = true;
            tully = juce::JSON::parse (fetchText (tullyFeed, 8000));
        }

        bool checkTully (const Plugin& p, UpdateInfo& u)
        {
            if (! norm (p.vendor).contains ("tully")) return false;
            const auto e = tully.getProperty ("products", {}).getProperty (juce::Identifier (p.name), {});
            if (! e.isObject()) return false;
            u.latest = e.getProperty ("version", "").toString();
            u.link = e.getProperty ("page", "").toString();
            u.source = "tullyedmvibe.com";
            if (u.latest.isEmpty()) { u.link = u.source = u.latest = {}; return false; }
            u.exact = true;
            u.state = u.installed.isEmpty() ? UpState::Check : verCompare (u.latest, u.installed) > 0 ? UpState::Update : UpState::Current;
            if (u.state == UpState::Update) u.todo = howToUpdate (p.vendor, true) + (e.hasProperty ("notes") ? "  New: " + e.getProperty ("notes", "").toString() : juce::String());
            return true;
        }

        // one search, alternating engines, at most one every 16 s per engine (one every 8 s overall). When an engine refuses it rests; when both are
        // resting we wait for them (1, 2, then 4 minutes) instead of giving up, saying so on the status line.
        bool search (const juce::String& q, std::vector<WebResult>& rs, const std::atomic<bool>& cancel)
        {
            for (int attempt = 0; attempt < 8 && ! cancel; ++attempt)
            {
                const auto now = juce::Time::getMillisecondCounterHiRes();
                int e = engine;
                if (now < restUntil[e]) e = 1 - e;
                if (now < restUntil[e])
                {
                    if (backoffs >= 3) return false;                              // waited 7 minutes in all: give up for this run
                    const int secs = 60 << backoffs++;
                    for (int i = secs; i > 0 && ! cancel; --i)
                    {
                        if (note) note ("Pausing between searches - carrying on in " + juce::String (i) + " s (results so far are kept)...");
                        std::this_thread::sleep_for (std::chrono::seconds (1));
                    }
                    restUntil[0] = restUntil[1] = 0;
                    continue;
                }
                while (! cancel && juce::Time::getMillisecondCounterHiRes() < lastAt[e] + 16000.0)   // pacing, in small steps so Stop answers at once
                    std::this_thread::sleep_for (std::chrono::milliseconds (100));
                if (cancel) return false;
                lastAt[e] = juce::Time::getMillisecondCounterHiRes();
                rs.clear();
                if (e == 0 ? ddgSearch (q, rs, &cancel) : braveSearch (q, rs, &cancel)) { engine = 1 - e; backoffs = juce::jmax (0, backoffs - 1); return true; }
                restUntil[e] = juce::Time::getMillisecondCounterHiRes() + 120000.0;
                engine = 1 - e;
            }
            return false;
        }

        bool checkWeb (const Plugin& p, UpdateInfo& u, const std::atomic<bool>& cancel)
        {
            std::vector<WebResult> rs;
            if (! search (query (p), rs, cancel)) return false;
            // the names this plug-in goes by: the display name, and the raw bundle names ("ValhallaSupermassive")
            juce::StringArray names { p.name };
            for (auto& b : p.bundles) { names.addIfNotAlreadyThere (b.rawName); names.addIfNotAlreadyThere (b.name); }
            names.removeEmptyStrings();
            juce::String bestV, bestUrl, bestHost;
            const auto vendorKey = norm (cleanVendor (p.vendor)).substring (0, 8);
            // a page that is not the vendor's own must mention the vendor too ("Halo" alone matches other products called Halo)
            const auto vendorToks = tokens (cleanVendor (p.vendor));
            auto aboutVendor = [&] (const WebResult& r)
            {
                if (! isMusicSite (r.host))
                {
                    const auto hv = norm (r.host);
                    if (! (vendorKey.length() >= 4 && hv.contains (vendorKey.substring (0, juce::jmin (6, vendorKey.length()))))) return false;   // not music, not the vendor
                }
                if (vendorToks.empty()) return true;
                const auto h = norm (r.host);
                if (vendorKey.length() >= 4 && h.contains (vendorKey.substring (0, juce::jmin (6, vendorKey.length())))) return true;
                const auto t = norm (r.title + " " + r.snippet);
                for (auto& v : vendorToks) if (t.contains (v)) return true;
                return false;
            };
            for (auto& r : rs)
                if (aboutVendor (r))
                for (auto& nm : names)
                    for (auto& v : versionsNear (r.title + " . " + r.snippet, nm))
                    {
                        // ignore versions that are implausibly far ahead of what is installed (a different product, a year)
                        const auto inst = verParts (u.installed);
                        if (! inst.empty() && verParts (v)[0] > inst[0] + 12) continue;
                        if (bestV.isEmpty() || verCompare (v, bestV) > 0) { bestV = v; bestUrl = r.url; bestHost = r.host; }
                    }
            // the vendor's own page about this plug-in: its changelog lines count too
            for (auto& r : rs)
            {
                const auto h = norm (r.host);
                bool named = false; for (auto& nm : names) if (norm (nm).length() >= 4 && norm (r.title).contains (norm (nm))) named = true;
                if (! named || vendorKey.length() < 4 || ! h.contains (vendorKey.substring (0, juce::jmin (6, vendorKey.length())))) continue;
                for (auto& v : changelogVersions (r.snippet))
                {
                    const auto inst = verParts (u.installed);
                    if (! inst.empty() && verParts (v)[0] > inst[0] + 12) continue;
                    if (bestV.isEmpty() || verCompare (v, bestV) > 0) { bestV = v; bestUrl = r.url; bestHost = r.host; }
                }
            }
            // link: the plug-in's OWN page - on the vendor's site, with the product named in the address or title; then a
            // music-production site's page about it; never a home page or an unrelated site when something better is there
            auto namedIn = [&] (const juce::String& text) { const auto t = norm (text); for (auto& nm : names) { const auto n = norm (nm); if (n.length() >= 3 && t.contains (n)) return true; } return false; };
            auto isVendorHost = [&] (const WebResult& r) { const auto h = norm (r.host); return vendorKey.length() >= 4 && h.contains (vendorKey.substring (0, juce::jmin (6, vendorKey.length()))); };
            auto score = [&] (const WebResult& r) -> int
            {
                int sc = 0;
                if (isVendorHost (r)) sc += 4; else if (isMusicSite (r.host) && aboutVendor (r)) sc += 1; else return -1;
                if (namedIn (r.path)) sc += 4;
                if (namedIn (r.title)) sc += 2;
                if (r.path.trim().isEmpty()) sc -= 3;   // a home page
                return sc;
            };
            const WebResult* page = nullptr; int bestScore = 0;
            for (auto& r : rs) { const int sc = score (r); if (sc > bestScore) { bestScore = sc; page = &r; } }
            // dig: read that page itself for the version - structured data, "Version 2.1.3", the name followed by a version
            if (page != nullptr && bestScore >= 5 && ! cancel)
            {
                juce::String url = page->url;
                if (url.contains ("search.brave.com") && page->path.isNotEmpty() && ! page->path.containsChar (0x2026))
                    url = "https://" + page->host + "/" + page->path;   // the real address Brave printed
                auto html = fetchText (url, 12000, nullptr, &cancel);
                if (html.isNotEmpty())
                {
                    juce::StringArray found;
                    const std::string hs = html.substring (0, 600000).toStdString();
                    static const std::regex ld (R"rx("softwareVersion"\s*:\s*"v?(\d{1,2}(?:\.\d{1,4}){1,3})")rx");
                    for (auto it = std::sregex_iterator (hs.begin(), hs.end(), ld); it != std::sregex_iterator(); ++it) found.add ((*it)[1].str());
                    const auto text = htmlText (html.replace ("<br", " <br").replace ("</p>", " . </p>").replace ("</li>", " . </li>"));
                    for (auto& nm : names) found.addArray (versionsNear (text, nm));
                    found.addArray (changelogVersions (text));
                    const auto inst = verParts (u.installed);
                    for (auto& v : found)
                    {
                        if (! plausibleVersion (v) || (! inst.empty() && verParts (v)[0] > inst[0] + 12)) continue;
                        if (bestV.isEmpty() || verCompare (v, bestV) > 0) { bestV = v; bestUrl = url; bestHost = page->host; }
                    }
                }
                u.link = url; u.source = page->host;
            }
            else
            {
                juce::String musicUrl, musicHost;
                for (auto& r : rs) if (isMusicSite (r.host) && aboutVendor (r) && namedIn (r.title)) { musicUrl = r.url; musicHost = r.host; break; }
                u.link = page != nullptr ? page->url : bestUrl.isNotEmpty() ? bestUrl : musicUrl;
                u.source = page != nullptr ? page->host : bestUrl.isNotEmpty() ? bestHost : musicHost;
            }
            u.latest = bestV;
            if (bestV.isEmpty()) u.state = UpState::Unknown;
            else if (u.installed.isEmpty() || ! plausibleVersion (u.installed)) u.state = UpState::Check;
            else u.state = verCompare (bestV, u.installed) > 0 ? UpState::Update : UpState::Current;
            if (u.state == UpState::Update && bestUrl.isNotEmpty() && bestUrl != u.link) u.todo = howToUpdate (p.vendor, true) + "  (Version " + bestV + " was mentioned on " + bestHost + ".)";
            return true;
        }

        static juce::var toVar (const UpdateInfo& u, juce::int64 t)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("latest", u.latest); o->setProperty ("link", u.link); o->setProperty ("source", u.source);
            o->setProperty ("todo", u.todo); o->setProperty ("state", (int) u.state); o->setProperty ("exact", u.exact); o->setProperty ("t", t);
            return juce::var (o);
        }
        static void fromVar (const juce::var& c, UpdateInfo& u)
        {
            u.latest = c.getProperty ("latest", "").toString(); u.link = c.getProperty ("link", "").toString(); u.source = c.getProperty ("source", "").toString();
            u.todo = c.getProperty ("todo", "").toString(); u.state = (UpState) (int) c.getProperty ("state", 0); u.exact = (bool) c.getProperty ("exact", false);
        }

        juce::File cacheFile;
        juce::var cache, tully;
        bool tullyLoaded = false;
        int engine = 1;                       // start with Brave
        double lastAt[2] {}, restUntil[2] {};
        int backoffs = 0;
    };
}
