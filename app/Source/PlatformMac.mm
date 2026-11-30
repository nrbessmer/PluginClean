/*
  PluginClean - PlatformMac.mm: Info.plist reading and the Trash on the Mac.
  MIT licence. (c) 2026 nrbessmer / Tully EDM Vibe
*/
#include "Scanner.h"
#include "Trash.h"
#import <Foundation/Foundation.h>
#include <unistd.h>

namespace pc
{
    static juce::var toVar (id o)
    {
        if (o == nil) return {};
        if ([o isKindOfClass: [NSString class]]) return juce::String::fromUTF8 ([(NSString*) o UTF8String]);
        if ([o isKindOfClass: [NSNumber class]]) return [(NSNumber*) o doubleValue];
        if ([o isKindOfClass: [NSArray class]]) { juce::Array<juce::var> a; for (id x in (NSArray*) o) a.add (toVar (x)); return a; }
        if ([o isKindOfClass: [NSDictionary class]])
        {
            auto* obj = new juce::DynamicObject();
            NSDictionary* d = (NSDictionary*) o;
            for (id k in d) if ([k isKindOfClass: [NSString class]]) obj->setProperty (juce::Identifier (juce::String::fromUTF8 ([(NSString*) k UTF8String])), toVar (d[k]));
            return juce::var (obj);
        }
        return {};
    }

    juce::var readPlist (const juce::File& bundle)
    {
        @autoreleasepool
        {
            const auto f = bundle.getChildFile ("Contents/Info.plist");
            if (! f.existsAsFile()) return {};
            NSDictionary* d = [NSDictionary dictionaryWithContentsOfFile: [NSString stringWithUTF8String: f.getFullPathName().toRawUTF8()]];   // XML or binary
            return toVar (d);
        }
    }
    Meta readWindowsMeta (const juce::File&) { return {}; }

    bool parentNeedsAdmin (const juce::File& f) { return access (f.getParentDirectory().getFullPathName().toRawUTF8(), W_OK) != 0; }
    bool isElevated() { return geteuid() == 0; }
    bool relaunchElevated() { return false; }

    static juce::String shQuote (const juce::String& s) { return "'" + s.replace ("'", "'\\''") + "'"; }
    static juce::String asQuote (const juce::String& s) { return s.replace ("\\", "\\\\").replace ("\"", "\\\""); }

    TrashResult platformTrash (const juce::Array<juce::File>& paths)
    {
        TrashResult r;
        juce::Array<juce::File> elevated;
        for (auto& p : paths)
        {
            if (! p.exists() && ! p.isSymbolicLink()) { r.failed.add (p.getFullPathName() + "  -  no longer exists"); r.failedFiles.add (p); continue; }
            if (parentNeedsAdmin (p)) { elevated.add (p); continue; }
            if (p.moveToTrash() || ! p.exists()) r.moved.add (p);   // NSFileManager: Put Back keeps working
            else elevated.add (p);
        }
        if (elevated.isEmpty()) return r;
        // ONE password prompt for the whole list: every mv in one script, run once with administrator privileges
        const auto trash = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".Trash");
        trash.createDirectory();
        // The unique Trash name is picked by the script itself, as root, right before each move: this app may not be able to
        // see inside ~/.Trash (privacy protection), so a check from here could miss an item already there and overwrite it.
        juce::StringArray lines { "#!/bin/sh" };
        for (auto& p : elevated)
        {
            const auto base = trash.getChildFile (p.getFileNameWithoutExtension()).getFullPathName();
            lines.add ("base=" + shQuote (base) + "; ext=" + shQuote (p.getFileExtension()) + "; d=\"$base$ext\"; n=1; "
                       "while [ -e \"$d\" ] || [ -L \"$d\" ]; do d=\"$base $n$ext\"; n=$((n+1)); done; "
                       "/bin/mv " + shQuote (p.getFullPathName()) + " \"$d\"");
        }
        auto script = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("pluginclean-move-" + juce::String (juce::Time::currentTimeMillis()) + ".sh");
        script.replaceWithText (lines.joinIntoString ("\n") + "\n");
        script.setExecutePermission (true);
        juce::ChildProcess cp;
        juce::String err;
        if (cp.start (juce::StringArray { "/usr/bin/osascript", "-e", "do shell script \"/bin/sh " + asQuote (script.getFullPathName()) + "\" with administrator privileges" },
                      juce::ChildProcess::wantStdErr | juce::ChildProcess::wantStdOut))
        {
            err = cp.readAllProcessOutput().trim();
            cp.waitForProcessToFinish (30 * 60 * 1000);
            if (cp.getExitCode() != 0 && err.isEmpty()) err = "authentication failed or was cancelled";
        }
        else err = "could not start osascript";
        script.deleteFile();
        for (auto& p : elevated)
        {
            if (p.exists() || p.isSymbolicLink()) { r.failed.add (p.getFullPathName() + "  -  " + (err.isEmpty() ? juce::String ("not moved") : err.substring (0, 200))); r.failedFiles.add (p); }
            else r.moved.add (p);
        }
        return r;
    }
}
