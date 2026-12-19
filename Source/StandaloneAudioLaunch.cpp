#include "StandaloneAudioLaunch.h"
#include "MacAudioDevices.h"
#include <juce_audio_utils/juce_audio_utils.h>

#if JucePlugin_Build_Standalone && JUCE_MAC
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

namespace skunk
{
void keepSharedDeviceRateAtLaunch()
{
   #if JucePlugin_Build_Standalone && JUCE_MAC
    using namespace juce;
    // The standalone app creates this processor before it reads its saved audio settings
    // ("audioSetup") and opens the device, so a change made here is what it opens with.
    auto* holder = StandalonePluginHolder::getInstance();
    if (holder == nullptr || holder->settings == nullptr) return;
    auto xml = holder->settings->getXmlValue ("audioSetup");
    if (xml == nullptr || xml->getStringAttribute ("deviceType") != "CoreAudio") return;
    const double saved = xml->getDoubleAttribute ("audioDeviceRate", 0.0);
    if (saved <= 0.0) return;

    for (const auto& name : { xml->getStringAttribute ("audioOutputDeviceName"),
                              xml->getStringAttribute ("audioInputDeviceName") })
    {
        double current = 0.0;
        if (mac::deviceRunningElsewhere (name.toStdString(), current) && std::abs (current - saved) > 0.5)
        {
            // No rate in the setup: JUCE then opens the device at its current rate.
            xml->removeAttribute ("audioDeviceRate");
            holder->settings->setValue ("audioSetup", xml.get());
            return;
        }
    }
   #endif
}
}
