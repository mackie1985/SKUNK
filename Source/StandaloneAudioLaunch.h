#pragma once

namespace skunk
{
// Standalone app, macOS: called while the app starts, before it opens the audio device.
// If another app (a browser playing a video, a music player) is using the saved interface at a
// different sample rate, open the interface at the rate it already runs at instead of switching
// it to the saved rate. Switching a shared device's rate stops the other app's sound. The rate
// can still be changed by hand in Options > Audio/MIDI Settings. Does nothing in the plug-ins
// and on Windows and Linux.
void keepSharedDeviceRateAtLaunch();
}
