// Headless check of the real plugin (JUCE oversampling, parameter plumbing,
// presets, amp switching) and an editor screenshot.
// Usage: skunk_host_test <in.f32> <outPrefix> [editor.png]
#include "../Source/PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>

using namespace juce;

static std::vector<float> readF32 (const File& f)
{
    MemoryBlock mb; f.loadFileAsData (mb);
    std::vector<float> v (mb.getSize() / sizeof (float));
    std::memcpy (v.data(), mb.getData(), v.size() * sizeof (float));
    return v;
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    if (argc < 3) { std::puts ("usage: skunk_host_test in.f32 outPrefix [editor.png]"); return 1; }
    auto input = readF32 (File::getCurrentWorkingDirectory().getChildFile (argv[1]));

    const double fs = 48000; const int bs = 512;
    SkunkProcessor proc;
    proc.setPlayConfigDetails (1, 2, fs, bs);
    proc.prepareToPlay (fs, bs);
    std::printf ("latency: %d samples\n", proc.getLatencySamples());

    const auto& presets = proc.getAmpInfo()[0].presets;
    for (int pi = 0; pi < (int) presets.size(); ++pi)
    {
        proc.applyPreset (0, pi);
        proc.prepareToPlay (fs, bs); // fresh state
        std::vector<float> out;
        AudioBuffer<float> buf (2, bs); MidiBuffer midi;
        float peak = 0;
        for (size_t s = 0; s < input.size(); s += bs)
        {
            const int n = (int) std::min<size_t> (bs, input.size() - s);
            buf.setSize (2, n, false, false, true);
            buf.clear();
            buf.copyFrom (0, 0, input.data() + s, n);
            proc.processBlock (buf, midi);
            for (int i = 0; i < n; ++i)
            {
                const float x = buf.getSample (0, i);
                if (! std::isfinite (x)) { std::puts ("NaN!"); return 2; }
                if (x != buf.getSample (1, i)) { std::puts ("L/R mismatch"); return 3; }
                peak = jmax (peak, std::abs (x));
                out.push_back (x);
            }
        }
        auto name = String (presets[(size_t) pi].name).removeCharacters (" ").toLowerCase();
        File f = File::getCurrentWorkingDirectory().getChildFile (String (argv[2]) + name + ".f32");
        f.replaceWithData (out.data(), out.size() * sizeof (float));
        std::printf ("%-14s peak %.3f -> %s\n", presets[(size_t) pi].name.c_str(), peak, f.getFileName().toRawUTF8());
    }

    // State round-trip
    MemoryBlock state; proc.getStateInformation (state);
    proc.setStateInformation (state.getData(), (int) state.getSize());
    std::printf ("state: %d bytes OK\n", (int) state.getSize());

    if (argc > 3)
    {
        proc.applyPreset (0, 2);
        std::unique_ptr<AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        File png = File::getCurrentWorkingDirectory().getChildFile (argv[3]);
        png.deleteFile();
        FileOutputStream os (png);
        PNGImageFormat().writeImageToStream (img, os);
        std::printf ("editor %dx%d -> %s\n", ed->getWidth(), ed->getHeight(), argv[3]);
        ed.reset();
    }
    proc.releaseResources();
    return 0;
}
