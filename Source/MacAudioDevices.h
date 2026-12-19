#pragma once
// Small CoreAudio queries for the standalone app (macOS only; elsewhere they find nothing).
// Kept apart from JUCE's headers: CoreAudio's C headers and JUCE don't mix well in one file.
#include <string>

namespace skunk::mac
{
// True if an audio device with this name (CoreAudio's device name, as JUCE shows it) is running
// in another app right now, e.g. a browser playing a video. Its nominal sample rate goes to rate.
bool deviceRunningElsewhere (const std::string& utf8Name, double& rate);
}
