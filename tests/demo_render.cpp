// Renders demo audio through the real plugin and saves a screenshot per setting.
// Usage: skunk_demo_render <spec.txt> <in.f32> <outPrefix>
// spec.txt: one setting per line: "<name> <paramId>=<value> ..." (amp and cab are parameters too;
// nam=/path/to/model.nam loads a NAM capture).
// Writes <outPrefix><name>_L.f32, _R.f32 and <outPrefix><name>.png.
#include <cstdlib>
#include "../Source/PluginProcessor.h"
#include "../Source/dsp/TubeMath.h"
#include "../Source/dsp/PowerAmp.h"
#include "../Source/dsp/Modulation.h"
#include "../Source/PluginEditor.h"
#include <juce_gui_basics/juce_gui_basics.h>

using namespace juce;

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    if (argc < 4) { std::puts ("usage: skunk_demo_render spec.txt in.f32 outPrefix"); return 1; }
    const auto cwd = File::getCurrentWorkingDirectory();
    MemoryBlock mb; cwd.getChildFile (argv[2]).loadFileAsData (mb);
    std::vector<float> input (mb.getSize() / sizeof (float));
    std::memcpy (input.data(), mb.getData(), input.size() * sizeof (float));
    const double fs = 48000; const int bs = 512;
    if (std::getenv ("SKUNK_NO_BIAS_SHIFT") != nullptr) amp::biasShiftEnabled = false;   // before/after demos
    if (std::getenv ("SKUNK_LEGACY_SOUND") != nullptr)   // v1.4 sound: no bias shift, EQ-band cabinets, no speaker load
    {
        amp::biasShiftEnabled = false; amp::legacyCabinets = true; amp::speakerLoadEnabled = false;
        amp::pushPullEnabled = false; amp::speakerDriveEnabled = false;
    }
    if (std::getenv ("SKUNK_NO_PUSH_PULL") != nullptr) amp::pushPullEnabled = false;
    if (std::getenv ("SKUNK_NO_PREAMP_SAG") != nullptr) amp::preampSagEnabled = false;
    if (std::getenv ("SKUNK_OLD_TRIODE") != nullptr) amp::realTriodeEnabled = false;   // the old tanh curve
    if (std::getenv ("SKUNK_GENERIC_TRIODE") != nullptr) amp::perStageTriodeEnabled = false;   // the 1.9 one-for-all curve
    if (std::getenv ("SKUNK_GENERIC_POWER") != nullptr) amp::powerTubeModelEnabled = false;   // the 1.9 power tube curve
    if (std::getenv ("SKUNK_OLD_CAB_DETAIL") != nullptr) amp::physicalCabEnabled = false;   // the 1.9 box reflection / neighbours
    if (std::getenv ("SKUNK_OLD_MIC") != nullptr) amp::physicalMicEnabled = false;   // the 1.9 EQ mic placement
    if (std::getenv ("SKUNK_OLD_CAB20") != nullptr) { amp::cab21Enabled = false; amp::speakerMotorEnabled = false; }   // the 2.0 cabinets and speaker drive
    if (std::getenv ("SKUNK_NO_MOTOR") != nullptr) amp::speakerMotorEnabled = false;
    if (std::getenv ("SKUNK_OLD_SPRING") != nullptr) amp::physicalSpringEnabled = false;   // the 2.0 spring tank
    if (std::getenv ("SKUNK_OLD_TREM") != nullptr) amp::opticalTremEnabled = false;   // the 2.0 LFO tremolo
    if (std::getenv ("SKUNK_NO_COUPLING") != nullptr) amp::speakerCouplingEnabled = false;   // the fixed speaker load after the power amp
    if (auto* m = std::getenv ("SKUNK_MOTOR_SCALE")) amp::speakerMotorScale = (float) std::atof (m);
    if (std::getenv ("SKUNK_NO_SPEAKER_DRIVE") != nullptr) amp::speakerDriveEnabled = false;

    SkunkProcessor::getDataFolder().getChildFile ("LastPreset.txt").deleteFile();
    StringArray lines; lines.addLines (cwd.getChildFile (argv[1]).loadFileAsString());
    for (auto line : lines)
    {
        auto tok = StringArray::fromTokens (line.trim(), " ", "");
        tok.removeEmptyStrings();
        if (tok.isEmpty() || tok[0].startsWith ("#")) continue;

        auto proc = std::make_unique<SkunkProcessor>();
        proc->setPlayConfigDetails (1, 2, fs, bs);
        auto set = [&] (const String& id, float v)
        {
            if (auto* p = proc->apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
            else std::printf ("  unknown parameter %s\n", id.toRawUTF8());
        };
        // amp first, so the editor/cab logic sees the right amp
        for (int i = 1; i < tok.size(); ++i) if (tok[i].upToFirstOccurrenceOf ("=", false, false) == "amp") set ("amp", tok[i].fromFirstOccurrenceOf ("=", false, false).getFloatValue());
        String page; // page=STOMP / CAB / TUNER: screenshot that page instead of the amp
        for (int i = 1; i < tok.size(); ++i)
        {
            const auto id = tok[i].upToFirstOccurrenceOf ("=", false, false);
            if (id == "page") { page = tok[i].fromFirstOccurrenceOf ("=", false, false).toUpperCase(); continue; }
            if (id == "nam")  { proc->loadNamModel (File (tok[i].fromFirstOccurrenceOf ("=", false, false).replace ("%20", " "))); continue; } // nam=/path/model.nam (spaces as %20)
            set (id, tok[i].fromFirstOccurrenceOf ("=", false, false).getFloatValue());
        }
        proc->prepareToPlay (fs, bs);

        std::vector<float> L, R;
        AudioBuffer<float> buf (2, bs); MidiBuffer midi;
        for (size_t s = 0; s < input.size(); s += (size_t) bs)
        {
            const int n = (int) std::min<size_t> ((size_t) bs, input.size() - s);
            buf.setSize (2, n, false, false, true); buf.clear();
            buf.copyFrom (0, 0, input.data() + s, n);
            proc->processBlock (buf, midi);
            for (int i = 0; i < n; ++i) { L.push_back (buf.getSample (0, i)); R.push_back (buf.getSample (1, i)); }
        }
        const String base = String (argv[3]) + tok[0];
        cwd.getChildFile (base + "_L.f32").replaceWithData (L.data(), L.size() * sizeof (float));
        cwd.getChildFile (base + "_R.f32").replaceWithData (R.data(), R.size() * sizeof (float));

        std::unique_ptr<AudioProcessorEditor> ed (proc->createEditor());
        ed->setVisible (true);
        if (page.isNotEmpty())
            for (auto* c : ed->getChildren())
                if (auto* b = dynamic_cast<TextButton*> (c); b != nullptr && b->getButtonText() == page)
                { b->setToggleState (true, sendNotificationSync); b->onClick(); }
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto png = cwd.getChildFile (base + ".png"); png.deleteFile();
        FileOutputStream os (png); PNGImageFormat().writeImageToStream (img, os);
        double sum = 0; float pk = 0; for (auto x : L) { sum += x * x; pk = jmax (pk, std::abs (x)); }
        std::printf ("%-14s rms %6.1f dB peak %.3f\n", tok[0].toRawUTF8(), 10 * std::log10 (sum / (double) L.size()), pk);
    }
    return 0;
}
