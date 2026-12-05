#pragma once
#include <juce_core/juce_core.h>

// The UI language. The code is written in English; skunk::tr() returns the Japanese text when
// the UI is Japanese, and the English otherwise (also for anything not in the table).
// Settings menu: Automatic (the system's display language), English or Japanese, stored in
// Settings.xml and shared by every SKUNK instance. SKUNK_LANG=en / ja overrides Automatic.
namespace skunk
{
    namespace lang
    {
        enum class Mode { Automatic = 0, English = 1, Japanese = 2 };
        Mode getMode();
        void setMode (Mode);           // saved; windows opened after this use it
        bool isJapanese();             // what the UI shows now
        void setForTests (int japanese);   // -1: back to the setting
    }

    juce::String tr (const char* english);
    juce::String tr (const juce::String& english);
    // tr() with %1 / %2 filled in
    juce::String trf (const char* english, const juce::String& a1, const juce::String& a2 = {});
}
