#pragma once
// Update check: once a day, in the background, ask GitHub for the latest SKUNK release and
// tell the editor if it is newer than this build. Nothing about the user is sent: it is a plain
// request for public release information. Turn it off in the About box (click the logo).
// Settings live in <data folder>/Update.xml: enabled, last check time, latest tag seen, and a
// tag the user chose to skip.
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <functional>

namespace skunk {

class UpdateCheck : private juce::Thread
{
public:
    static constexpr const char* kApi = "https://api.github.com/repos/mackie1985/SKUNK/releases/latest";
    static constexpr const char* kReleases = "https://github.com/mackie1985/SKUNK/releases/latest";

    explicit UpdateCheck (juce::File settingsFile) : juce::Thread ("SKUNK update check"), file (std::move (settingsFile)) {}
    ~UpdateCheck() override { stopThread (6000); }

    // "v1.10.2" > "v1.9.9"; anything that does not parse is never newer.
    static bool isNewer (const juce::String& tag, const juce::String& current)
    {
        auto parts = [] (juce::String s)
        {
            s = s.trim().trimCharactersAtStart ("vV");
            juce::StringArray a; a.addTokens (s, ".", {});
            std::array<int, 3> v { -1, 0, 0 };
            for (int i = 0; i < 3 && i < a.size(); ++i)
                if (a[i].containsOnly ("0123456789") && a[i].isNotEmpty()) v[(size_t) i] = a[i].getIntValue();
                else if (i == 0) return std::array<int, 3> { -1, 0, 0 };
            return v;
        };
        const auto a = parts (tag), b = parts (current);
        return a[0] >= 0 && b[0] >= 0 && a > b;
    }

    bool isEnabled() const { auto x = read(); return x == nullptr || x->getBoolAttribute ("enabled", true); }
    void setEnabled (bool on) { auto x = readOrNew(); x->setAttribute ("enabled", on); write (*x); }
    void skip (const juce::String& tag) { auto x = readOrNew(); x->setAttribute ("skip", tag); write (*x); }

    // Calls onNewer (tag) on the message thread if a newer release is known or found.
    void start (const juce::String& currentVersion, std::function<void (juce::String)> onNewer)
    {
        current = currentVersion; callback = std::move (onNewer);
        if (! isEnabled() || juce::SystemStats::getEnvironmentVariable ("SKUNK_NO_UPDATE_CHECK", {}).isNotEmpty()) return;
        auto x = readOrNew();
        report (x->getStringAttribute ("latest"), x->getStringAttribute ("skip"));    // remembered from the last check
        const auto last = (juce::int64) x->getDoubleAttribute ("lastCheck", 0.0);
        if (juce::Time::currentTimeMillis() - last > 24LL * 3600 * 1000) startThread (juce::Thread::Priority::low);
    }

private:
    void run() override
    {
        if (wait (3000) || threadShouldExit()) return;   // let the plugin finish loading first
        juce::URL url (kApi);
        int status = 0;
        auto stream = url.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                                 .withConnectionTimeoutMs (6000)
                                                 .withStatusCode (&status)
                                                 .withExtraHeaders ("User-Agent: SKUNK-update-check\r\nAccept: application/vnd.github+json"));
        if (stream == nullptr || threadShouldExit()) return;
        const auto body = stream->readEntireStreamAsString();
        if (status != 200 || threadShouldExit()) return;
        const auto tag = juce::JSON::parse (body).getProperty ("tag_name", {}).toString();
        if (tag.isEmpty()) return;
        auto x = readOrNew();
        x->setAttribute ("lastCheck", (double) juce::Time::currentTimeMillis());
        x->setAttribute ("latest", tag);
        write (*x);
        report (tag, x->getStringAttribute ("skip"));
    }

    void report (const juce::String& tag, const juce::String& skipped)
    {
        if (tag.isEmpty() || tag == skipped || ! isNewer (tag, current) || callback == nullptr) return;
        auto cb = callback;
        if (juce::MessageManager::existsAndIsCurrentThread()) cb (tag);   // remembered result, at start-up
        else juce::MessageManager::callAsync ([cb, tag] { cb (tag); });
    }

    std::unique_ptr<juce::XmlElement> read() const { return juce::parseXML (file); }
    std::unique_ptr<juce::XmlElement> readOrNew() const
    {
        auto x = read();
        return x != nullptr ? std::move (x) : std::make_unique<juce::XmlElement> ("Update");
    }
    void write (const juce::XmlElement& x) const { const juce::ScopedLock sl (lock); x.writeTo (file); }

    juce::File file;
    juce::String current;
    std::function<void (juce::String)> callback;
    juce::CriticalSection lock;
};

} // namespace skunk
