#include "MacAudioDevices.h"

#if defined (__APPLE__)
#include <CoreAudio/CoreAudio.h>
#include <vector>

namespace skunk::mac
{
static AudioObjectPropertyAddress address (AudioObjectPropertySelector selector)
{
    return { selector, kAudioObjectPropertyScopeGlobal, 0 /* main element */ };
}

static std::string deviceName (AudioObjectID device)
{
    auto addr = address (kAudioDevicePropertyDeviceNameCFString);
    CFStringRef name = nullptr;
    UInt32 size = sizeof (name);
    if (AudioObjectGetPropertyData (device, &addr, 0, nullptr, &size, &name) != noErr || name == nullptr)
        return {};
    std::string result;
    const auto length = CFStringGetMaximumSizeForEncoding (CFStringGetLength (name), kCFStringEncodingUTF8) + 1;
    std::vector<char> buffer ((size_t) length, 0);
    if (CFStringGetCString (name, buffer.data(), length, kCFStringEncodingUTF8))
        result = buffer.data();
    CFRelease (name);
    return result;
}

bool deviceRunningElsewhere (const std::string& utf8Name, double& rate)
{
    if (utf8Name.empty()) return false;
    auto addr = address (kAudioHardwarePropertyDevices);
    UInt32 size = 0;
    if (AudioObjectGetPropertyDataSize (kAudioObjectSystemObject, &addr, 0, nullptr, &size) != noErr || size == 0)
        return false;
    std::vector<AudioObjectID> devices (size / sizeof (AudioObjectID));
    if (AudioObjectGetPropertyData (kAudioObjectSystemObject, &addr, 0, nullptr, &size, devices.data()) != noErr)
        return false;
    devices.resize (size / sizeof (AudioObjectID));

    for (auto device : devices)
    {
        if (deviceName (device) != utf8Name) continue;
        // This app hasn't opened any audio device yet, so "running somewhere" means another app.
        UInt32 running = 0, runningSize = sizeof (running);
        auto runningAddr = address (kAudioDevicePropertyDeviceIsRunningSomewhere);
        if (AudioObjectGetPropertyData (device, &runningAddr, 0, nullptr, &runningSize, &running) != noErr || running == 0)
            continue;
        Float64 nominal = 0.0;
        UInt32 rateSize = sizeof (nominal);
        auto rateAddr = address (kAudioDevicePropertyNominalSampleRate);
        if (AudioObjectGetPropertyData (device, &rateAddr, 0, nullptr, &rateSize, &nominal) != noErr || nominal <= 0.0)
            continue;
        rate = nominal;
        return true;
    }
    return false;
}
}

#else

namespace skunk::mac
{
bool deviceRunningElsewhere (const std::string&, double&) { return false; }
}

#endif
