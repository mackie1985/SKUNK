#include "Lang.h"
#include "PluginProcessor.h"
#include <atomic>
#include <unordered_map>

using namespace juce;

namespace skunk
{
namespace
{
    struct Entry { const char* en; const char* ja; };
    const Entry kJapanese[] = {
#include "LangTable.inc"
    };

    const std::unordered_map<std::string, String>& table()
    {
        static const auto m = []
        {
            std::unordered_map<std::string, String> t;
            for (const auto& e : kJapanese) t.emplace (e.en, String (CharPointer_UTF8 (e.ja)));
            return t;
        }();
        return m;
    }

    std::atomic<int> cached { -1 }, testOverride { -1 };

    File settingsFile() { return SkunkProcessor::getDataFolder().getChildFile ("Settings.xml"); }

    bool systemIsJapanese()
    {
        const auto env = SystemStats::getEnvironmentVariable ("SKUNK_LANG", {});
        if (env.isNotEmpty()) return env.startsWithIgnoreCase ("ja");
        auto l = SystemStats::getDisplayLanguage();
        if (l.isEmpty()) l = SystemStats::getUserLanguage();
        return l.startsWithIgnoreCase ("ja");
    }
}

namespace lang
{
    Mode getMode()
    {
        auto xml = parseXML (settingsFile());
        const int m = xml != nullptr ? xml->getIntAttribute ("language", 0) : 0;
        return (Mode) jlimit (0, 2, m);
    }

    void setMode (Mode m)
    {
        const auto f = settingsFile();
        auto xml = parseXML (f);
        if (xml == nullptr) xml = std::make_unique<XmlElement> ("SkunkSettings");
        xml->setAttribute ("language", (int) m);
        xml->writeTo (f);
        cached = -1;
    }

    bool isJapanese()
    {
        if (testOverride >= 0) return testOverride == 1;
        int c = cached.load();
        if (c < 0)
        {
            const auto m = getMode();
            c = (m == Mode::Japanese || (m == Mode::Automatic && systemIsJapanese())) ? 1 : 0;
            cached = c;
        }
        return c == 1;
    }

    void setForTests (int japanese) { testOverride = japanese; }
}

String tr (const char* english)
{
    if (lang::isJapanese())
    {
        const auto& t = table();
        if (auto it = t.find (english); it != t.end()) return it->second;
    }
    return String (english);
}

String tr (const String& english) { return tr (english.toRawUTF8()); }

String trf (const char* english, const String& a1, const String& a2)
{
    return tr (english).replace ("%1", a1).replace ("%2", a2);
}
}
