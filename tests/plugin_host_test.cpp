// Headless check of the real plugin: every amp through the JUCE oversampling
// and parameter plumbing, live amp switching, custom IR loading, tuner + mute,
// bypass, user presets, last-session restore, and editor screenshots.
// Usage: skunk_host_test <in.f32> <outPrefix> [screenshotPrefix]
#include "../Source/PluginProcessor.h"
#include "../Source/dsp/TubeMath.h"
#include "../Source/PluginEditor.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

using namespace juce;

static std::vector<float> readF32 (const File& f)
{
    MemoryBlock mb; f.loadFileAsData (mb);
    std::vector<float> v (mb.getSize() / sizeof (float));
    std::memcpy (v.data(), mb.getData(), v.size() * sizeof (float));
    return v;
}

static void setParam (SkunkProcessor& p, const String& id, float value)
{
    if (auto* prm = p.apvts.getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

static float getParam (SkunkProcessor& p, const String& id) { return p.apvts.getRawParameterValue (id)->load(); }

static std::vector<float> lastRight; // right channel of the most recent render()

static std::vector<float> render (SkunkProcessor& proc, const std::vector<float>& input, int bs,
                                  std::function<void (size_t)> beforeBlock = {})
{
    std::vector<float> out;
    lastRight.clear();
    AudioBuffer<float> buf (2, bs); MidiBuffer midi;
    for (size_t s = 0; s < input.size(); s += (size_t) bs)
    {
        if (beforeBlock) beforeBlock (s);
        const int n = (int) std::min<size_t> ((size_t) bs, input.size() - s);
        buf.setSize (2, n, false, false, true);
        buf.clear();
        buf.copyFrom (0, 0, input.data() + s, n);
        proc.processBlock (buf, midi);
        for (int i = 0; i < n; ++i)
        {
            const float x = buf.getSample (0, i);
            if (! std::isfinite (x) || ! std::isfinite (buf.getSample (1, i))) { std::puts ("NaN!"); std::exit (2); }
            out.push_back (x);
            lastRight.push_back (buf.getSample (1, i));
        }
    }
    return out;
}

// Steady-state gain of a pedal for a quiet sine (dB).
struct PedalProbe
{
    static double gainDb (amp::Pedal& p, double sr, double hz)
    {
        p.reset();
        double ei = 0, eo = 0;
        const int n = (int) (sr * 0.3);
        for (int i = 0; i < n; ++i)
        {
            const float x = 0.01f * (float) std::sin (2.0 * amp::kPi * hz * i / sr);
            const float y = p.process (x);
            if (i > n / 2) { ei += (double) x * x; eo += (double) y * y; }
        }
        return 10.0 * std::log10 (eo / ei);
    }
};
static double pedalGainDb (amp::Pedal& p, double sr, double hz) { return PedalProbe::gainDb (p, sr, hz); }
static double rmsDb (const std::vector<float>& v) { double s = 0; for (auto x : v) s += x * x; return 10.0 * std::log10 (s / (double) v.size()); }

// Example settings per amp (the plugin itself ships without factory presets).
struct Setting { int amp; const char* name; std::vector<std::pair<const char*, float>> values; };
static const std::vector<Setting> kSettings {
    { 7, "Clean",        { { "jubilee.mode", 0 }, { "jubilee.gain", 4 }, { "jubilee.output", 6 }, { "jubilee.middle", 6 } } },
    { 7, "Crunch",       { { "jubilee.mode", 1 }, { "jubilee.gain", 6 }, { "jubilee.output", 5 }, { "jubilee.middle", 7 } } },
    { 7, "Lead",         { { "jubilee.mode", 2 }, { "jubilee.gain", 8 }, { "jubilee.output", 6 }, { "jubilee.lead", 6 },
                           { "jubilee.presence", 6 }, { "jubilee.treble", 7 }, { "jubilee.middle", 7 } } },
    { 5, "Classic",      { { "lead2203.preamp", 5 }, { "lead2203.master", 5 } } },
    { 5, "80s Lead",     { { "lead2203.preamp", 9 }, { "lead2203.master", 6 }, { "lead2203.bass", 4 }, { "lead2203.middle", 7 },
                           { "lead2203.treble", 7 }, { "lead2203.presence", 6 } } },
    { 2, "Jumped",       { { "super59.vol1", 6 }, { "super59.vol2", 7 }, { "super59.ch", 2 } } },
    { 2, "Dimed",        { { "super59.vol1", 10 }, { "super59.vol2", 10 }, { "super59.ch", 2 }, { "super59.bass", 4 },
                           { "super59.middle", 8 }, { "super59.treble", 5 }, { "super59.presence", 4 } } },
    { 0, "Clean Verb",   { { "cab", (float) amp::Cab::Open1x12 }, { "black65.volume", 3.5f }, { "black65.treble", 6 }, { "black65.bass", 4 }, { "black65.reverb", 4 } } },
    { 0, "Edge Trem",    { { "cab", (float) amp::Cab::Open1x12 }, { "black65.volume", 6.5f }, { "black65.reverb", 2.5f }, { "black65.speed", 5 }, { "black65.intensity", 5 } } },
    { 1, "Chime",        { { "cab", (float) amp::Cab::Open2x12 }, { "chime30.volume", 4.5f }, { "chime30.treble", 6 }, { "chime30.bass", 5 }, { "chime30.cut", 3 }, { "chime30.ch", 1 } } },
    { 1, "Cranked",      { { "cab", (float) amp::Cab::Open2x12 }, { "chime30.volume", 8.5f }, { "chime30.treble", 5 }, { "chime30.bass", 6 }, { "chime30.cut", 5 }, { "chime30.ch", 1 } } },
    { 8, "Clean",        { { "cab", (float) amp::Cab::Closed4x12 }, { "hot100.preamp", 4 }, { "hot100.ch", 0 }, { "hot100.master", 5 } } },
    { 8, "Crunch",       { { "cab", (float) amp::Cab::Closed4x12 }, { "hot100.preamp", 5 }, { "hot100.ch", 1 }, { "hot100.master", 5 } } },
    { 8, "Lead",         { { "cab", (float) amp::Cab::Closed4x12 }, { "hot100.preamp", 7 }, { "hot100.ch", 2 }, { "hot100.master", 5 }, { "hot100.middle", 7 }, { "hot100.presence", 6 } } },
    { 4, "Clean Chorus", { { "cab", (float) amp::Cab::Open2x12Clean }, { "crystal120.volume", 4.5f }, { "crystal120.effect", 1 }, { "crystal120.reverb", 3 }, { "crystal120.bright", 1 } } },
    { 4, "Vibrato",      { { "cab", (float) amp::Cab::Open2x12Clean }, { "crystal120.volume", 4.5f }, { "crystal120.effect", 2 }, { "crystal120.speed", 5 }, { "crystal120.depth", 6 } } },
    { 9, "Modern",       { { "cab", (float) amp::Cab::Closed4x12 }, { "dual100.gain", 7 }, { "dual100.mode", 1 } } },
    { 9, "Vintage Tube", { { "cab", (float) amp::Cab::Closed4x12 }, { "dual100.gain", 6 }, { "dual100.mode", 0 }, { "dual100.rect", 1 }, { "dual100.mid", 6 } } },
    { 11, "Bass Clean",   { { "cab", (float) amp::Cab::Bass8x10 }, { "bass300.gain", 3.5f } } },
    { 11, "Bass Grind",   { { "cab", (float) amp::Cab::Bass8x10 }, { "bass300.gain", 8 }, { "bass300.ultralo", 1 }, { "bass300.master", 4 } } },
    { 3, "Super Bass",   { { "cab", (float) amp::Cab::Bass4x12 }, { "superbass70.vol1", 6 }, { "superbass70.vol2", 7 } } },
    { 3, "Super Bass Dimed", { { "cab", (float) amp::Cab::Bass4x12 }, { "superbass70.vol1", 10 }, { "superbass70.vol2", 10 } } },
    { 6, "80s Bass",     { { "cab", (float) amp::Cab::Bass4x12 }, { "superbass80.volume", 5 } } },
    { 6, "80s Cranked",  { { "cab", (float) amp::Cab::Bass4x12 }, { "superbass80.volume", 9 }, { "superbass80.slope", 8 } } },
    { 12, "GK Clean",    { { "cab", (float) amp::Cab::Bass4x10Horn }, { "bass800.volume", 4 }, { "bass800.boost", 2 } } },
    { 12, "GK Growl",    { { "cab", (float) amp::Cab::Bass4x10Horn }, { "bass800.volume", 6 }, { "bass800.boost", 8 }, { "bass800.hiboost", 1 } } },
    { 13, "DI Clean",     { { "cab", (float) amp::Cab::LineOut }, { "rackdi.drive", 3 } } },
    { 13, "DI Grit",     { { "cab", (float) amp::Cab::LineOut }, { "rackdi.drive", 8 }, { "rackdi.presence", 6 }, { "rackdi.mid", 6 } } },
    { 10, "Block Rhythm", { { "cab", (float) amp::Cab::Closed4x12 }, { "block120.ch", 0 }, { "block120.crunch", 1 }, { "block120.rpre", 6 } } },
    { 10, "Block Lead",   { { "cab", (float) amp::Cab::Closed4x12 }, { "block120.ch", 1 }, { "block120.lpre", 7 } } },
    { 11, "1x15 Cab",     { { "cab", (float) amp::Cab::Bass1x15 }, { "bass300.gain", 3.5f } } },
    { 11, "1x18 Cab",     { { "cab", (float) amp::Cab::Bass1x18 }, { "bass300.gain", 3.5f } } },
    { 14, "Tweed Edge",   { { "cab", (float) amp::Cab::Open1x12Tweed }, { "tweed57.inst", 5.5f } } },
    { 14, "Tweed Dimed",  { { "cab", (float) amp::Cab::Open1x12Tweed }, { "tweed57.inst", 12 }, { "tweed57.mic", 6 } } },
    { 15, "C+ Lead",      { { "cab", (float) amp::Cab::Combo1x12 } } },
    { 15, "C+ Rhythm",    { { "cab", (float) amp::Cab::Combo1x12 }, { "calicplus.ch", 0 }, { "calicplus.volume", 8 } } },
    { 16, "MP Dist",      { { "cab", (float) amp::Cab::Closed4x12T75 } } },
    { 16, "MP Solid",     { { "cab", (float) amp::Cab::Closed4x12T75 }, { "rackmp.voicing", 2 } } },
    { 17, "Citrus Dirty", { { "cab", (float) amp::Cab::Closed4x12Birch } } },
    { 17, "Citrus Clean", { { "cab", (float) amp::Cab::Closed4x12Birch }, { "citrus50.ch", 0 } } },
    { 18, "Brown Crunch", { { "cab", (float) amp::Cab::Closed4x12 }, { "brown100.gain", 5 } } },
    { 18, "Brown Hot",    { { "cab", (float) amp::Cab::Closed4x12 }, { "brown100.gain", 7 }, { "brown100.mode", 1 }, { "brown100.sat", 1 } } },
};

static void apply (SkunkProcessor& p, const Setting& s)
{
    setParam (p, "amp", (float) s.amp);
    setParam (p, "cab", (float) amp::Cab::Closed4x12);
    for (auto& [id, v] : s.values) setParam (p, id, v);
}

static void snapshot (Component& c, const File& png)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f);
    png.deleteFile();
    FileOutputStream os (png);
    PNGImageFormat().writeImageToStream (img, os);
    std::printf ("screenshot -> %s\n", png.getFileName().toRawUTF8());
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    setenv ("SKUNK_LANG", "en", 1);   // the checks look for English button text; Japanese is checked below
    if (argc < 3) { std::puts ("usage: skunk_host_test in.f32 outPrefix [screenshotPrefix]"); return 1; }
    const auto cwd = File::getCurrentWorkingDirectory();
    auto input = readF32 (cwd.getChildFile (argv[1]));
    const double fs = 48000; const int bs = 512;
    int failures = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("  [%s] %s\n", ok ? "ok" : "FAIL", what); if (! ok) ++failures; };
    // update check: never touch the network in tests (a check "just happened"), keep the user's file
    const auto updFile = SkunkProcessor::getDataFolder().getChildFile ("Update.xml");
    const auto updBackup = updFile.existsAsFile() ? updFile.loadFileAsString() : String();
    auto writeUpd = [&] (const String& latest)
    {
        XmlElement x ("Update");
        x.setAttribute ("lastCheck", (double) Time::currentTimeMillis());
        x.setAttribute ("latest", latest);
        x.writeTo (updFile);
    };
    writeUpd ({});
    // quality setting: start from the default (High, 4x); the user's file is put back at the end
    const auto setFile = SkunkProcessor::getDataFolder().getChildFile ("Settings.xml");
    const auto setBackup = setFile.existsAsFile() ? setFile.loadFileAsString() : String();
    setFile.deleteFile();
    {
        using U = skunk::UpdateCheck;
        check (U::isNewer ("v1.7.0", "1.6.0") && U::isNewer ("v1.10.0", "1.9.9") && U::isNewer ("v2.0", "1.9.9")
               && ! U::isNewer ("v1.6.0", "1.6.0") && ! U::isNewer ("v1.5.9", "1.6.0") && ! U::isNewer ("nightly", "1.6.0"),
               "update check compares versions correctly");
    }
    {   // built-in cabinet IRs: finite, start at once, level-matched to the EQ-band voicing
        for (double irFs : { 44100.0, 48000.0, 96000.0 })
            for (int cab : { amp::Cab::Open1x12, amp::Cab::Open1x12Tweed, amp::Cab::Combo1x12, amp::Cab::Closed4x12T75, amp::Cab::Closed4x12Birch, amp::Cab::Open2x12, amp::Cab::Open2x12Clean, amp::Cab::Closed2x12, amp::Cab::Closed4x12, amp::Cab::Closed4x12Vintage, amp::Cab::Bass8x10, amp::Cab::Bass4x12, amp::Cab::Bass4x10Horn, amp::Cab::Bass1x15, amp::Cab::Bass1x18 })
            {
                const auto ir = amp::makeCabinetIR (cab, irFs);
                bool finite = true; double e = 0; int peakAt = 0; float pk = 0;
                for (size_t n = 0; n < ir.size(); ++n)
                {
                    finite = finite && std::isfinite (ir[n]);
                    e += (double) ir[n] * ir[n];
                    if (std::abs (ir[n]) > pk) { pk = std::abs (ir[n]); peakAt = (int) n; }
                }
                amp::Cabinet ref; ref.prepare (irFs); ref.setType (cab);
                double er = 0; for (int n = 0; n < (int) irFs; ++n) { const float y = ref.process (n == 0 ? 1.0f : 0.0f); er += (double) y * y; }
                std::printf ("cab IR %d @ %.0f: %d taps, peak at %d, energy %+.1f dB vs EQ voicing\n", cab, irFs, (int) ir.size(), peakAt, 10.0 * std::log10 (e / er));
                check (finite && e > 0.0, "cabinet IRs are finite");
                check (peakAt < (int) (irFs * 0.002), "cabinet IRs start at once (minimum phase)");
                check (std::abs (10.0 * std::log10 (e / er)) < 3.0, "cabinet IRs keep the voicing's level");
            }
    }

    {   // the closed 2x12 (60 W "Vintage 30" style): menu entry, and a more forward upper-mid bite than the other closed cabs
        const auto& names = amp::cabinetNames();
        check ((int) names.size() == amp::Cab::LineOut + 1 && names[(size_t) amp::Cab::Closed2x12] == "2x12 Closed Back (Vintage)"
                   && names[(size_t) amp::Cab::CustomIR] == "Custom IR" && names[(size_t) amp::Cab::LineOut] == "Line Out (No Cab)"
                   && names[(size_t) amp::Cab::Bass1x18] == "1x18 Bass (British)",
               "the cabinet menu lists the 2x12 closed back and keeps its order");
        auto tilt = [&] (int cab)
        {   // 2.5-3.5 kHz level minus 300-600 Hz level of the built-in IR (dB)
            const auto ir = amp::makeCabinetIR (cab, 48000.0);
            auto level = [&] (double f0, double f1)
            {
                double s = 0; int k = 0;
                for (double f = f0; f <= f1; f += (f1 - f0) / 8.0, ++k)
                {
                    double re = 0, im = 0;
                    for (size_t n = 0; n < ir.size(); ++n) { re += ir[n] * std::cos (2.0 * amp::kPi * f * (double) n / 48000.0); im -= ir[n] * std::sin (2.0 * amp::kPi * f * (double) n / 48000.0); }
                    s += re * re + im * im;
                }
                return 10.0 * std::log10 (s / (double) k);
            };
            return level (2500.0, 3500.0) - level (300.0, 600.0);
        };
        const double t2 = tilt (amp::Cab::Closed2x12), t4v = tilt (amp::Cab::Closed4x12Vintage), t4m = tilt (amp::Cab::Closed4x12);
        std::printf ("cab upper-mid tilt: 2x12 %+.1f dB, 4x12 modern %+.1f dB, 4x12 vintage %+.1f dB\n", t2, t4m, t4v);
        check (t2 > t4v + 1.0, "the 2x12 closed back is more forward in the upper mids than the vintage 4x12");
    }

    {   // amp families: guitar amps, bass amps (incl. both Super 92 heads) and captures; amp numbers unchanged
        SkunkProcessor probe;
        const auto& infos = probe.getAmpInfo();
        int guitar = 0, bass = 0, caps = 0;
        for (auto& a : infos) { guitar += a.family == 0; bass += a.family == 1; caps += a.family == 2; }
        auto fam = [&] (const char* id) { for (auto& a : infos) if (a.id == id) return a.family; return -1; };
        const bool ids = infos[(size_t) 3].id == "superbass70" && infos[(size_t) 6].id == "superbass80" && infos[(size_t) 11].id == "bass300";
        const bool added = infos[(size_t) 14].id == "tweed57" && infos[(size_t) 15].id == "calicplus" && infos[(size_t) 16].id == "rackmp"
                        && infos[(size_t) 17].id == "citrus50" && infos[(size_t) 18].id == "brown100"
                        && (infos.size() < 20 || infos[(size_t) 19].id == "nam");
        check (added && infos[(size_t) 14].year < infos[0].year && infos[(size_t) 17].year > infos[(size_t) 10].year,
               "2.0 and 2.2 amps are added before NAM and sorted into the menu by year");
        check (ids && guitar == 14 && bass == 5 && caps == 1 && fam ("superbass70") == 1 && fam ("superbass80") == 1 && fam ("bass300") == 1 && fam ("rackdi") == 1,
               "the amp menu groups guitar amps, bass amps (Super 92 70s/80s, Bass 300/800, Rack DI) and captures, without renumbering");
    }

    {   // power amp vs speaker impedance
        amp::SpeakerLoad soft, stiff, none;
        for (auto* l : { &soft, &stiff, &none }) l->prepare (48000.0);
        check (soft.configure (1.2f, amp::Cab::Open2x12) && stiff.configure (40.0f, amp::Cab::Open2x12) && ! none.configure (0.0f, amp::Cab::Open2x12),
               "speaker interaction is on for power amps and off for DI / captures");
        auto bump = [] (amp::SpeakerLoad& l)
        {   // level at the speaker's resonance vs the mids, from a sine at each
            auto at = [&] (double hz)
            {
                l.reset(); double e = 0;
                for (int n = 0; n < 48000; ++n)
                {
                    const float y = l.process ((float) std::sin (2.0 * 3.14159265358979 * hz * n / 48000.0));
                    if (n >= 24000) e += (double) y * y;
                }
                return 10.0 * std::log10 (e);
            };
            return at (80.0) - at (500.0);
        };
        const double bs = bump (soft), bt = bump (stiff);
        std::printf ("speaker resonance bump: soft output (no feedback) %+.1f dB, solid state %+.1f dB\n", bs, bt);
        check (bs > 2.5 && std::abs (bt) < 0.5, "a soft power amp follows the speaker's resonance, a solid-state one doesn't");
    }

    // Start from a clean data folder so the test doesn't depend on earlier runs.
    SkunkProcessor::getDataFolder().getChildFile ("LastSession.xml").deleteFile();
    SkunkProcessor::getDataFolder().getChildFile ("LastPreset.txt").deleteFile();
    SkunkProcessor::getPresetFolder().deleteRecursively();

    auto proc = std::make_unique<SkunkProcessor>();
    proc->setPlayConfigDetails (1, 2, fs, bs);
    proc->prepareToPlay (fs, bs);
    std::printf ("latency: %d samples\n", proc->getLatencySamples());

    // ---- every amp ----
    float maxNormalJump = 0;
    for (auto& s : kSettings)
    {
        apply (*proc, s);
        proc->prepareToPlay (fs, bs);
        auto out = render (*proc, input, bs);
        for (size_t i = 1; i < out.size(); ++i) maxNormalJump = jmax (maxNormalJump, std::abs (out[i] - out[i - 1]));
        float peak = 0; for (auto x : out) peak = jmax (peak, std::abs (x));
        const auto& info = proc->getAmpInfo()[(size_t) s.amp];
        const auto base = String (argv[2]) + info.id + "_" + String (s.name).removeCharacters (" ").toLowerCase();
        cwd.getChildFile (base + ".f32").replaceWithData (out.data(), out.size() * sizeof (float));
        cwd.getChildFile (base + "_R.f32").replaceWithData (lastRight.data(), lastRight.size() * sizeof (float));
        std::printf ("%-12s %-10s rms %6.1f dB  peak %.3f\n", info.name.toRawUTF8(), s.name, rmsDb (out), peak);
    }

    // ---- quality: Eco (2x) sounds close to High (4x), with less latency ----
    {
        apply (*proc, kSettings[14]); proc->prepareToPlay (fs, bs);
        const int latHigh = proc->getLatencySamples();
        const auto hi = render (*proc, input, bs);
        proc->setQuality (1, false);
        const int latEco = proc->getLatencySamples();
        const auto eco = render (*proc, input, bs);
        proc->setQuality (2, false);
        std::printf ("quality: High %.1f dB (latency %d), Eco %.1f dB (latency %d), back to %dx\n",
                     rmsDb (hi), latHigh, rmsDb (eco), latEco, 1 << proc->getQuality());
        check (proc->getQuality() == 2 && SkunkProcessor::loadQuality() == 2, "quality defaults to High (4x)");
        check (latEco < latHigh && std::abs (rmsDb (eco) - rmsDb (hi)) < 1.5, "Eco (2x) keeps the level and lowers latency");
    }

    // ---- Auto Gain: learns the input level, off = unchanged, saved with the session ----
    {
        std::vector<float> loop;                       // at least 6 s of playing
        while (loop.size() < (size_t) fs * 6) loop.insert (loop.end(), input.begin(), input.end());
        auto scaled = [&] (float g) { auto v = loop; for (auto& x : v) x *= g; return v; };
        auto fresh = [&]
        {
            auto p = std::make_unique<SkunkProcessor>();
            p->setPlayConfigDetails (1, 2, fs, bs);
            apply (*p, kSettings[14]);
            p->prepareToPlay (fs, bs);
            return p;
        };
        auto learn = [&] (SkunkProcessor& p, const std::vector<float>& sig)
        {
            p.startAutoGainLearn();
            render (p, sig, bs);
            return p.getAutoGainDb();
        };
        {
            auto a = fresh(), b = fresh();
            check (a->getAutoGainState() == SkunkProcessor::agOff, "Auto Gain is off by default");
            const auto o1 = render (*a, loop, bs), o2 = render (*b, loop, bs);
            check (o1 == o2, "Auto Gain off leaves the sound untouched");
        }
        auto quiet = fresh(), loud = fresh();
        const float dq = learn (*quiet, scaled (0.25f)), dl = learn (*loud, loop);
        std::printf ("auto gain: quiet DI %+.1f dB, normal DI %+.1f dB (difference %.2f dB)\n", dq, dl, dq - dl);
        check (quiet->getAutoGainState() == SkunkProcessor::agOn && loud->getAutoGainState() == SkunkProcessor::agOn,
               "Auto Gain learns from a few seconds of playing");
        check (std::abs ((dq - dl) - 12.04f) < 0.4f, "Auto Gain makes up a 12 dB quieter DI");
        const auto oq = render (*quiet, scaled (0.25f), bs), ol = render (*loud, loop, bs);
        check (std::abs (rmsDb (oq) - rmsDb (ol)) < 1.0, "after Auto Gain, quiet and normal DIs sound the same");
        {
            MemoryBlock mb; quiet->getStateInformation (mb);
            auto r = fresh(); r->setStateInformation (mb.getData(), (int) mb.getSize());
            check (r->getAutoGainState() == SkunkProcessor::agOn && std::abs (r->getAutoGainDb() - dq) < 0.01f
                   && ! r->apvts.state.hasProperty ("autoGain"), "Auto Gain is saved with the session, not in presets");
        }
        {
            auto s = fresh();
            s->startAutoGainLearn();
            render (*s, std::vector<float> ((size_t) fs * 16, 0.0f), bs);
            check (s->getAutoGainState() == SkunkProcessor::agOff && s->consumeAutoGainFailed(),
                   "Auto Gain gives up on silence and stays off");
            s->setAutoGainOff();
        }
    }

    // ---- the bass amp keeps the low E of a bass (41 Hz) ----
    {
        std::vector<float> lowE ((size_t) fs * 2);
        for (size_t i = 0; i < lowE.size(); ++i) lowE[i] = 0.15f * (float) std::sin (2.0 * MathConstants<double>::pi * 41.2 * (double) i / fs);
        apply (*proc, kSettings[18]); proc->prepareToPlay (fs, bs);
        const auto bassOut = render (*proc, lowE, bs);
        apply (*proc, kSettings[12]); proc->prepareToPlay (fs, bs);  // Hot 100 crunch on the 4x12
        const auto gtrOut = render (*proc, lowE, bs);
        std::printf ("41 Hz: Bass 300 %.1f dB, Hot 100 %.1f dB\n", rmsDb (bassOut), rmsDb (gtrOut));
        check (rmsDb (bassOut) > rmsDb (gtrOut) + 6.0, "Bass 300 on the 8x10 passes a bass's low E");
    }

    // ---- amp switching every 0.25 s ----
    {
        proc->prepareToPlay (fs, bs);
        int next = 0;
        auto out = render (*proc, input, bs, [&] (size_t s)
        {
            if (s % (size_t) (fs * 0.25) < (size_t) bs) setParam (*proc, "amp", (float) (next++ % (int) proc->getAmpInfo().size()));
        });
        float maxJump = 0;
        for (size_t i = 1; i < out.size(); ++i) maxJump = jmax (maxJump, std::abs (out[i] - out[i - 1]));
        std::printf ("switching: %d switches, max sample jump %.3f (normal playing: up to %.3f)\n", next, maxJump, maxNormalJump);
        check (maxJump <= maxNormalJump * 1.1f, "amp switching is click-free (no jump bigger than normal playing)");
    }

    // ---- stereo: mono amps give identical L/R, the Crystal 120 chorus is stereo ----
    {
        auto lrDiff = [] (const std::vector<float>& l, const std::vector<float>& r)
        { double d = 0; for (size_t i = 0; i < l.size(); ++i) d = jmax (d, (double) std::abs (l[i] - r[i])); return d; };
        auto corr = [] (const std::vector<float>& l, const std::vector<float>& r)
        { double a = 0, b = 0, c = 0; for (size_t i = 0; i < l.size(); ++i) { a += l[i] * r[i]; b += l[i] * l[i]; c += r[i] * r[i]; } return a / std::sqrt (b * c + 1e-20); };
        apply (*proc, kSettings[1]); proc->prepareToPlay (fs, bs);
        auto monoL = render (*proc, input, bs);
        check (lrDiff (monoL, lastRight) == 0.0, "mono amps output identical left and right");
        apply (*proc, kSettings[14]); proc->prepareToPlay (fs, bs);
        auto chL = render (*proc, input, bs);
        auto chR = lastRight;
        double el = 0, er = 0; for (size_t i = 0; i < chL.size(); ++i) { el += chL[i] * chL[i]; er += chR[i] * chR[i]; }
        // Balanced stereo chorus: both sides carry the dry signal (strongly related to each
        // other) but the two chorus voices sweep in opposite directions, so L and R differ.
        const double c = corr (std::vector<float> (chL.begin() + 24000, chL.end()), std::vector<float> (chR.begin() + 24000, chR.end()));
        std::printf ("Crystal 120 chorus: L/R level difference %.2f dB, L/R correlation %.2f, max L/R difference %.3f\n",
                     10.0 * std::log10 (er / el), c, lrDiff (chL, chR));
        check (lrDiff (chL, chR) > 0.02 && std::abs (10.0 * std::log10 (er / el)) < 0.5 && c > 0.6 && c < 0.995,
               "Crystal 120 chorus: balanced, wide stereo (dry on both sides, opposite chorus sweeps)");
        // Repeat render must be bit-identical (catches reads of uninitialised / out-of-range memory)
        apply (*proc, kSettings[1]); proc->prepareToPlay (fs, bs);   // same starting point as the first render
        render (*proc, input, bs);
        apply (*proc, kSettings[14]); proc->prepareToPlay (fs, bs);
        auto again = render (*proc, input, bs);
        auto againR = lastRight;
        std::printf ("Crystal 120 repeat render: max difference L %.3g, R %.3g\n", lrDiff (again, chL), lrDiff (againR, chR));
        check (lrDiff (again, chL) == 0.0 && lrDiff (againR, chR) == 0.0, "Crystal 120 renders identically on repeat (deterministic)");
        setParam (*proc, "crystal120.effect", 0.0f); proc->prepareToPlay (fs, bs);
        auto offL = render (*proc, input, bs);
        check (lrDiff (std::vector<float> (offL.begin() + 24000, offL.end()),
                       std::vector<float> (lastRight.begin() + 24000, lastRight.end())) < 1e-6,
               "Crystal 120 with the effect off is mono");
    }

    // ---- clip indicators ----
    {
        apply (*proc, kSettings[2]);
        proc->clipIn.store (false); proc->clipOut.store (false);
        render (*proc, input, bs);
        const bool quietIn = ! proc->clipIn.exchange (false), quietOut = ! proc->clipOut.exchange (false);
        std::vector<float> hot (input.size());
        for (size_t i = 0; i < hot.size(); ++i) hot[i] = jlimit (-1.0f, 1.0f, input[i] * 4.0f);  // interface clipping
        setParam (*proc, "limiter", 0.0f);
        setParam (*proc, "output", 6.0f);
        render (*proc, hot, bs);
        const bool hitIn = proc->clipIn.exchange (false), hitOut = proc->clipOut.exchange (false);
        setParam (*proc, "limiter", 1.0f);
        setParam (*proc, "output", -10.0f);
        check (quietIn && quietOut, "clip LEDs stay off at normal levels");
        check (hitIn && hitOut, "clip LEDs light when the input or output reaches full scale");
    }

    // ---- bypass: output must equal the input, delayed by the reported latency ----
    {
        apply (*proc, kSettings[2]);
        setParam (*proc, "bypass", 1.0f);
        proc->prepareToPlay (fs, bs);
        auto out = render (*proc, input, bs);
        const int lat = proc->getLatencySamples();
        double err = 0;
        for (size_t i = (size_t) fs; i < out.size(); ++i) err = jmax (err, (double) std::abs (out[i] - input[i - (size_t) lat]));
        std::printf ("bypass: max difference from dry input %.2e\n", err);
        check (err < 1e-6, "bypass outputs the untouched input (latency-aligned)");
        check (proc->getBypassParameter() != nullptr, "bypass is exposed to the host as its bypass switch");
        setParam (*proc, "bypass", 0.0f);
    }

    // ---- custom IR ----
    {
        File irWav = cwd.getChildFile ("test_4x12_ir.wav");
        {
            amp::Cabinet c; c.prepare (fs); c.setType (amp::Cab::Closed4x12);
            AudioBuffer<float> ir (1, 4096);
            for (int i = 0; i < 4096; ++i) ir.setSample (0, i, c.process (i == 0 ? 1.0f : 0.0f));
            irWav.deleteFile();
            WavAudioFormat wav;
            std::unique_ptr<OutputStream> stream = std::make_unique<FileOutputStream> (irWav);
            auto w = wav.createWriterFor (stream, AudioFormatWriterOptions().withSampleRate (fs).withNumChannels (1).withBitsPerSample (24));
            w->writeFromAudioSampleBuffer (ir, 0, ir.getNumSamples());
        }
        apply (*proc, kSettings[1]);
        setParam (*proc, "cab", (float) amp::Cab::Closed4x12);
        proc->prepareToPlay (fs, bs);
        auto builtIn = render (*proc, input, bs);
        proc->loadImpulseResponse (irWav);
        std::vector<float> warm (input.begin(), input.begin() + 48000);
        for (int k = 0; k < 20; ++k) { render (*proc, warm, bs); Thread::sleep (50); }
        proc->prepareToPlay (fs, bs);
        auto withIR = render (*proc, input, bs);
        std::printf ("IR: built-in %.2f dB vs loaded IR %.2f dB\n", rmsDb (builtIn), rmsDb (withIR));
        check (std::abs (rmsDb (builtIn) - rmsDb (withIR)) < 0.5, "loaded IR is level-matched");

        {   // the session carries the IR itself: it still opens when the file is gone
            const File tmp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skunk_embed_ir.wav");
            irWav.copyFileTo (tmp);
            check (proc->loadImpulseResponse (tmp), "IR loads from a copy");
            proc->prepareToPlay (fs, bs);
            for (int k = 0; k < 20; ++k) { render (*proc, warm, bs); Thread::sleep (50); }
            proc->prepareToPlay (fs, bs);
            auto ref = render (*proc, input, bs);
            MemoryBlock st;
            proc->getStateInformation (st);
            tmp.deleteFile();
            SkunkProcessor other;
            other.setPlayConfigDetails (1, 2, fs, bs);
            other.setStateInformation (st.getData(), (int) st.getSize());
            check (other.hasIR() && other.getIRName() == "skunk_embed_ir" && (int) getParam (other, "cab") == amp::Cab::CustomIR
                   && ! other.apvts.state.hasProperty ("irEmbed"), "a session keeps its custom IR when the IR file is gone");
            other.prepareToPlay (fs, bs);
            for (int k = 0; k < 20; ++k) { render (other, warm, bs); Thread::sleep (50); }
            other.prepareToPlay (fs, bs);
            auto again = render (other, input, bs);
            std::printf ("embedded IR: %.2f dB vs original %.2f dB (state %d KB)\n", rmsDb (again), rmsDb (ref), (int) (st.getSize() / 1024));
            check (std::abs (rmsDb (again) - rmsDb (ref)) < 0.1, "the embedded IR sounds the same");
            proc->loadImpulseResponse (irWav);
        }
        setParam (*proc, "cab", (float) amp::Cab::Closed4x12);
    }

    // ---- mic placement on the built-in cabinets ----
    {
        auto lrDiff = [] (const std::vector<float>& l, const std::vector<float>& r)
        { double d = 0; for (size_t i = 0; i < l.size(); ++i) d = jmax (d, (double) std::abs (l[i] - r[i])); return d; };
        auto band = [] (const std::vector<float>& x, bool high)
        {
            amp::Biquad f1, f2;
            f1.setup (high ? amp::Biquad::Type::HighPass : amp::Biquad::Type::LowPass, 48000, high ? 3000 : 200, -3.0);
            f2.setup (high ? amp::Biquad::Type::HighPass : amp::Biquad::Type::LowPass, 48000, high ? 3000 : 200, -3.0);
            double e = 0; for (size_t i = 24000; i < x.size(); ++i) { const float y = f2.process (f1.process (x[i])); e += (double) y * y; }
            return 10.0 * std::log10 (e / (double) (x.size() - 24000) + 1e-30);
        };
        auto micRender = [&] (std::initializer_list<std::pair<const char*, float>> mics, int cab = amp::Cab::Closed4x12)
        {
            apply (*proc, kSettings[1]);
            setParam (*proc, "cab", (float) cab);
            for (auto* id : { "micA.type", "micA.position", "micA.distance", "micB.type", "micB.position", "micB.distance", "mic.blend",
                              "micA.pan", "micB.pan", "micA.phase", "micB.phase", "micA.on", "micB.on" })
                if (auto* prm = proc->apvts.getParameter (id)) prm->setValueNotifyingHost (prm->getDefaultValue());
            for (auto& m : mics) setParam (*proc, m.first, m.second);
            proc->prepareToPlay (fs, bs);
            return render (*proc, input, bs);
        };
        auto ref = micRender ({});
        auto bIgnored = micRender ({ { "micB.type", 2.0f }, { "micB.position", 0.0f }, { "micB.distance", 1.0f } });
        check (lrDiff (ref, bIgnored) == 0.0, "mic defaults leave the cabinet unchanged (mic B ignored at blend 0)");
        auto cap  = micRender ({ { "micA.position", 0.0f } });
        auto edge = micRender ({ { "micA.position", 1.0f } });
        auto nearM = micRender ({ { "micA.distance", 0.0f } });
        auto farM  = micRender ({ { "micA.distance", 1.0f } });
        auto ribbon = micRender ({ { "micA.type", 1.0f } });
        auto bSame  = micRender ({ { "micB.type", 0.0f }, { "micB.position", 0.3f }, { "micB.distance", 0.1f }, { "mic.blend", 100.0f } });
        std::printf ("mics: highs cap %.1f / edge %.1f dB, lows close %.1f / far %.1f dB, highs dynamic %.1f / ribbon %.1f dB, level ref %.2f / edge %.2f dB\n",
                     band (cap, true), band (edge, true), band (nearM, false), band (farM, false), band (ref, true), band (ribbon, true), rmsDb (ref), rmsDb (edge));
        check (band (cap, true) - band (edge, true) > 5.0, "mic on the cap is brighter than at the cone edge");
        check (band (nearM, false) - band (farM, false) > 3.0, "close mic has more low end (proximity) than a distant one");
        // a 121-style ribbon has no 57-style presence peak and fuller lows, but its top stays flat to ~8 kHz
        std::printf ("ribbon vs dynamic, highs relative to level: %.2f dB darker\n", (band (ref, true) - rmsDb (ref)) - (band (ribbon, true) - rmsDb (ribbon)));
        check ((band (ref, true) - rmsDb (ref)) - (band (ribbon, true) - rmsDb (ribbon)) > 1.0, "ribbon mic is darker than the dynamic (relative to its level)");
        // The cone edge is quieter for real (the cone there moves less and beams past the mic):
        // with the physical cone model about 4-5 dB. The cap and another mic type stay level.
        check (std::abs (rmsDb (cap) - rmsDb (ref)) < 1.5 && std::abs (rmsDb (ribbon) - rmsDb (ref)) < 1.5,
               "moving to the cap or changing the mic keeps the level within 1.5 dB");
        check (rmsDb (edge) - rmsDb (ref) < 0.0 && rmsDb (edge) - rmsDb (ref) > -6.0,
               "the cone edge is somewhat quieter, but not more than 6 dB");
        check (lrDiff (ref, bSame) < 1e-4, "blend fully to mic B with the same settings sounds the same");
        {   // stereo mics: pan (as a balance), polarity and on / off
            auto refR = lastRight;   // placeholder, refreshed below
            auto c = micRender ({});              refR = lastRight;
            auto hardL = micRender ({ { "micA.pan", -100.0f } });   auto hardLR = lastRight;
            auto inv = micRender ({ { "micA.phase", 1.0f } });
            auto off = micRender ({ { "micA.on", 0.0f } });          auto offR = lastRight;
            double invErr = 0.0, rightRms = 0.0, offRms = 0.0;
            for (size_t i = 0; i < c.size(); ++i)
            {
                invErr = std::max (invErr, (double) std::abs (inv[i] + c[i]));
                rightRms += (double) hardLR[i] * hardLR[i];
                offRms += (double) off[i] * off[i] + (double) offR[i] * offR[i];
            }
            check (lrDiff (c, ref) == 0.0 && lrDiff (refR, c) == 0.0, "a centred mic plays the same on left and right as before");
            check (lrDiff (hardL, c) == 0.0 && rightRms == 0.0, "mic A panned hard left: full level on the left, nothing on the right");
            check (invErr < 1e-6, "the polarity switch flips mic A's signal");
            check (offRms == 0.0, "mic A switched off (blend at A) is silent");
            auto none = micRender ({ { "micA.on", 0.0f }, { "micB.on", 0.0f }, { "micA.position", 1.0f }, { "mic.blend", 50.0f } });
            check (lrDiff (none, ref) == 0.0, "both mics off: the cabinet without any mic colour");
        }
        auto lineRef = micRender ({}, amp::Cab::LineOut);
        auto lineMic = micRender ({ { "micA.position", 1.0f }, { "mic.blend", 50.0f } }, amp::Cab::LineOut);
        check (lrDiff (lineRef, lineMic) == 0.0, "mics have no effect on Line Out");

        // A preset saved before the mic feature loads with the default mics.
        micRender ({});
        proc->savePreset ("Mic Old");
        auto f = SkunkProcessor::getPresetFolder().getChildFile ("Mic Old.skunkpreset");
        if (auto xml = parseXML (f))
        {
            for (int i = xml->getNumChildElements(); --i >= 0;)
                if (xml->getChildElement (i)->getStringAttribute ("id").startsWith ("mic")) xml->removeChildElement (xml->getChildElement (i), true);
            xml->writeTo (f);
        }
        setParam (*proc, "micA.position", 0.9f);
        setParam (*proc, "mic.blend", 70.0f);
        proc->loadPreset ("Mic Old");
        const float posNow = proc->apvts.getRawParameterValue ("micA.position")->load();
        const float blendNow = proc->apvts.getRawParameterValue ("mic.blend")->load();
        check (std::abs (posNow - 0.3f) < 1e-4f && blendNow == 0.0f, "older presets load with the default mics");
        proc->deletePreset ("Mic Old");
        micRender ({});
    }

    // ---- tuner + mute ----
    std::vector<float> tone ((size_t) fs);
    {
        const double f = 110.0 * std::pow (2.0, 6.0 / 1200.0);
        for (size_t i = 0; i < tone.size(); ++i)
            for (int k = 1; k <= 8; ++k)
                tone[i] += (float) (0.25 / k * std::exp (-(1.5 + k) * (double) i / fs) * std::sin (2 * MathConstants<double>::pi * k * f * (double) i / fs));
        proc->tunerMute.store (true);
        auto muted = render (*proc, tone, bs);
        float mx = 0; for (auto x : muted) mx = jmax (mx, std::abs (x));
        proc->tunerMute.store (false);
        std::vector<float> tb (4096);
        proc->readTunerSamples (tb.data(), 4096);
        amp::PitchDetector det;
        auto r = det.detect (tb.data(), 4096, proc->getTunerRate());
        std::string n; int o; float c;
        amp::PitchDetector::noteFor (r.hz, 440.0f, n, o, c);
        std::printf ("tuner: played A2 +6.0c -> %s%d %+.1f cents\n", n.c_str(), o, c);
        check (n == "A" && o == 2 && std::abs (c - 6.0f) < 1.0f, "tuner reads the note within 1 cent");
        check (mx == 0.0f, "tuner mute silences the output");
    }

    // ---- noise gate LED state ----
    {
        setParam (*proc, "gate", -50.0f);
        render (*proc, tone, bs);                       // playing -> open
        const float open = proc->gateState.load();
        render (*proc, std::vector<float> ((size_t) fs / 2, 0.0f), bs); // silence -> closed
        const float closed = proc->gateState.load();
        setParam (*proc, "gate", -90.0f);
        render (*proc, tone, bs);
        const float off = proc->gateState.load();
        std::printf ("gate LED: playing %.2f, silent %.2f, gate off %.0f\n", open, closed, off);
        check (open > 0.9f && closed < 0.05f && off < 0.0f, "noise gate LED: green when open, red when closed, dark when off");
    }

    // ---- user presets ----
    {
        apply (*proc, kSettings[4]); // Lead 22/03, 80s lead
        check (proc->savePreset ("My 80s Lead"), "save preset");
        apply (*proc, kSettings[5]); // switch to Super 59
        setParam (*proc, "lead2203.preamp", 2.0f);
        check (proc->getPresetNames().contains ("My 80s Lead"), "preset appears in the list");
        check (proc->loadPreset ("My 80s Lead"), "load preset");
        check ((int) getParam (*proc, "amp") == 5 && std::abs (getParam (*proc, "lead2203.preamp") - 9.0f) < 0.01f,
               "preset restores amp choice and knob values");
        check (proc->getCurrentPresetName() == "My 80s Lead", "current preset name is shown");
        // a preset saved before the menus were re-sorted (no "layout" attribute):
        // amp 1 was Lead 22/03 and cab 3 was the 1x12 in the old order
        SkunkProcessor::getPresetFolder().getChildFile ("Old Order.skunkpreset").replaceWithText (
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Skunk><PARAM id=\"amp\" value=\"1.0\"/><PARAM id=\"cab\" value=\"3.0\"/>"
            "<PARAM id=\"lead2203.preamp\" value=\"7.0\"/></Skunk>");
        check (proc->loadPreset ("Old Order") && (int) getParam (*proc, "amp") == 5 && (int) getParam (*proc, "cab") == amp::Cab::Open1x12
                   && std::abs (getParam (*proc, "lead2203.preamp") - 7.0f) < 0.01f,
               "presets saved in the old menu order load the same amp and cab");
        proc->deletePreset ("Old Order");
        // a v1.2 preset (layout 3) with "Custom IR" (then cab 4) keeps Custom IR after the 8x10 was added
        SkunkProcessor::getPresetFolder().getChildFile ("Layout3.skunkpreset").replaceWithText (
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Skunk layout=\"3\"><PARAM id=\"amp\" value=\"6.0\"/><PARAM id=\"cab\" value=\"4.0\"/></Skunk>");
        check (proc->loadPreset ("Layout3") && (int) getParam (*proc, "amp") == 8 && (int) getParam (*proc, "cab") == amp::Cab::CustomIR,
               "v1.2 presets keep their cabinet after the 8x10 was added");
        proc->deletePreset ("Layout3");
        // a v1.4 / v1.5 preset (layout 4): the 8x10 (then cab 4) and Line Out (then cab 6) survive the vintage 4x12
        SkunkProcessor::getPresetFolder().getChildFile ("Layout4a.skunkpreset").replaceWithText (
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Skunk layout=\"4\"><PARAM id=\"amp\" value=\"8.0\"/><PARAM id=\"cab\" value=\"4.0\"/></Skunk>");
        SkunkProcessor::getPresetFolder().getChildFile ("Layout4b.skunkpreset").replaceWithText (
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Skunk layout=\"4\"><PARAM id=\"amp\" value=\"9.0\"/><PARAM id=\"cab\" value=\"6.0\"/></Skunk>");
        check (proc->loadPreset ("Layout4a") && (int) getParam (*proc, "cab") == amp::Cab::Bass8x10
                   && proc->loadPreset ("Layout4b") && (int) getParam (*proc, "cab") == amp::Cab::LineOut,
               "v1.5 presets keep their cabinet after the vintage 4x12 was added");
        proc->deletePreset ("Layout4a"); proc->deletePreset ("Layout4b");
        // a v1.5 preset (layout 5): amps keep their identity after the Super 92s and Bass 800 were inserted
        SkunkProcessor::getPresetFolder().getChildFile ("Layout5a.skunkpreset").replaceWithText (
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Skunk layout=\"5\"><PARAM id=\"amp\" value=\"8.0\"/><PARAM id=\"cab\" value=\"7.0\"/></Skunk>");
        SkunkProcessor::getPresetFolder().getChildFile ("Layout5b.skunkpreset").replaceWithText (
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Skunk layout=\"5\"><PARAM id=\"amp\" value=\"3.0\"/><PARAM id=\"cab\" value=\"6.0\"/></Skunk>");
        auto ampIdAfter = [&] (const char* preset) { proc->loadPreset (preset); return proc->getAmpInfo()[(size_t) getParam (*proc, "amp")].id; };
        check (ampIdAfter ("Layout5a") == "bass300" && (int) getParam (*proc, "cab") == amp::Cab::LineOut
                   && ampIdAfter ("Layout5b") == "crystal120" && (int) getParam (*proc, "cab") == amp::Cab::CustomIR,
               "v1.5 presets keep their amp after the Super 92s and Bass 800 were added");
        proc->deletePreset ("Layout5a"); proc->deletePreset ("Layout5b");
        // a v1.6 preset (layout 6): Bass 300 (amp 10) and Custom IR (cab 8) keep their identity
        SkunkProcessor::getPresetFolder().getChildFile ("Layout6a.skunkpreset").replaceWithText (
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Skunk layout=\"6\"><PARAM id=\"amp\" value=\"10.0\"/><PARAM id=\"cab\" value=\"8.0\"/></Skunk>");
        check (ampIdAfter ("Layout6a") == "bass300" && (int) getParam (*proc, "cab") == amp::Cab::CustomIR,
               "v1.6 presets keep their amp and cabinet after Block 120 and the 1x15 / 1x18 were added");
        proc->deletePreset ("Layout6a");
        // a v1.7 preset (layout 7): the closed 2x12 was inserted at cab 3; 4x12 Modern (was 3), Bass 1x18 (was 9), Custom IR (was 10), Line Out (was 11) keep their identity
        for (auto& pr : std::initializer_list<std::pair<const char*, int>> { { "Layout7a", 3 }, { "Layout7b", 9 }, { "Layout7c", 10 }, { "Layout7d", 11 }, { "Layout7e", 2 } })
            SkunkProcessor::getPresetFolder().getChildFile (String (pr.first) + ".skunkpreset").replaceWithText (
                "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Skunk layout=\"7\"><PARAM id=\"amp\" value=\"11.0\"/><PARAM id=\"cab\" value=\"" + String (pr.second) + ".0\"/></Skunk>");
        auto cabAfter = [&] (const char* preset) { proc->loadPreset (preset); return (int) getParam (*proc, "cab"); };
        check (cabAfter ("Layout7a") == amp::Cab::Closed4x12 && cabAfter ("Layout7b") == amp::Cab::Bass1x18 && cabAfter ("Layout7c") == amp::Cab::CustomIR
                   && cabAfter ("Layout7d") == amp::Cab::LineOut && cabAfter ("Layout7e") == amp::Cab::Open2x12Clean,
               "v1.7 presets keep their cabinet after the closed 2x12 was added");
        for (auto n : { "Layout7a", "Layout7b", "Layout7c", "Layout7d", "Layout7e" }) proc->deletePreset (n);
        // a v1.9 preset (layout 8): NAM Capture was amp 14, Rack DI 13 stays
        for (auto& pr : std::initializer_list<std::pair<const char*, int>> { { "Layout8a", 14 }, { "Layout8b", 13 } })
            SkunkProcessor::getPresetFolder().getChildFile (String (pr.first) + ".skunkpreset").replaceWithText (
                "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Skunk layout=\"8\"><PARAM id=\"amp\" value=\"" + String (pr.second) + ".0\"/><PARAM id=\"cab\" value=\"12.0\"/></Skunk>");
        check ((! proc->hasNamSupport() || ampIdAfter ("Layout8a") == "nam") && ampIdAfter ("Layout8b") == "rackdi"
                   && (int) getParam (*proc, "cab") == amp::Cab::LineOut,
               "v1.9 presets keep NAM Capture and their cabinet after the 2.0 amps and cabinets were added");
        SkunkProcessor::getPresetFolder().getChildFile ("Layout8c.skunkpreset").replaceWithText (
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Skunk layout=\"8\"><PARAM id=\"amp\" value=\"1.0\"/><PARAM id=\"cab\" value=\"1.0\"/></Skunk>");
        check (cabAfter ("Layout8c") == amp::Cab::Open2x12, "v1.9 presets keep the alnico 2x12 (cab 1 -> 3)");
        proc->deletePreset ("Layout8c");
        for (auto n : { "Layout8a", "Layout8b" }) proc->deletePreset (n);
        // a 2.0 / 2.1 preset (layout 9): NAM Capture was amp 18, Citrus 50 (17) stays
        for (auto& pr : std::initializer_list<std::pair<const char*, int>> { { "Layout9a", 18 }, { "Layout9b", 17 } })
            SkunkProcessor::getPresetFolder().getChildFile (String (pr.first) + ".skunkpreset").replaceWithText (
                "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Skunk layout=\"9\"><PARAM id=\"amp\" value=\"" + String (pr.second) + ".0\"/><PARAM id=\"cab\" value=\"6.0\"/></Skunk>");
        check ((! proc->hasNamSupport() || ampIdAfter ("Layout9a") == "nam") && ampIdAfter ("Layout9b") == "citrus50"
                   && (int) getParam (*proc, "cab") == amp::Cab::Closed4x12,
               "2.1 presets keep NAM Capture and their amp after Brown 100 was added");
        for (auto n : { "Layout9a", "Layout9b" }) proc->deletePreset (n);
        proc->savePreset ("Temp");
        check (proc->deletePreset ("Temp") && ! proc->getPresetNames().contains ("Temp"), "delete preset");
    }

    // ---- startup: opens the last loaded/saved preset, not the last tweaks ----
    {
        check (proc->loadPreset ("My 80s Lead"), "load preset before closing");
        setParam (*proc, "lead2203.preamp", 2.0f);   // unsaved tweaks...
        setParam (*proc, "output", -7.5f);
        setParam (*proc, "amp", 2.0f);
        proc->releaseResources();
        proc.reset();
        proc = std::make_unique<SkunkProcessor>();
        check ((int) getParam (*proc, "amp") == 5 && std::abs (getParam (*proc, "lead2203.preamp") - 9.0f) < 0.01f
                   && std::abs (getParam (*proc, "output") + 10.0f) < 0.05f && proc->getCurrentPresetName() == "My 80s Lead",
               "reopening loads the last preset (unsaved tweaks are not carried over)");

        SkunkProcessor::getDataFolder().getChildFile ("LastPreset.txt").deleteFile();
        proc.reset();
        proc = std::make_unique<SkunkProcessor>();
        check ((int) getParam (*proc, "amp") == 7 && (int) getParam (*proc, "cab") == amp::Cab::Closed4x12
                   && proc->getCurrentPresetName().isEmpty(),
               "with no last preset, SKUNK opens with default settings (Silver 25/55, 4x12)");
        proc->setPlayConfigDetails (1, 2, fs, bs);
        proc->prepareToPlay (fs, bs);
    }

    // ---- screenshots ----
    if (argc > 3)
    {
        const int shotSetting[] = { 7, 9, 5, 20, 14, 3, 22, 1, 13, 16, 29, 18, 24, 26, 32, 34, 36, 38, 41 }; // per amp index
        for (int a = 0; a < (int) proc->getAmpInfo().size() && a < (int) std::size (shotSetting); ++a)
        {
            apply (*proc, kSettings[(size_t) shotSetting[a]]);
            setParam (*proc, "gate", -60.0f);
            if (a == 5) proc->loadPreset ("My 80s Lead");
            std::unique_ptr<AudioProcessorEditor> ed (proc->createEditor());
            ed->setVisible (true);
            snapshot (*ed, cwd.getChildFile (String (argv[3]) + proc->getAmpInfo()[(size_t) a].id + ".png"));
        }
        // tuner page
        render (*proc, tone, bs);
        std::unique_ptr<AudioProcessorEditor> ed (proc->createEditor());
        ed->setVisible (true);
        for (auto* c : ed->getChildren())
            if (auto* b = dynamic_cast<TextButton*> (c); b != nullptr && b->getButtonText() == "TUNER")
            { b->setToggleState (true, sendNotificationSync); b->onClick(); }
        for (auto* c : ed->getChildren())
            if (auto* t = dynamic_cast<TunerView*> (c)) t->update();
        snapshot (*ed, cwd.getChildFile (String (argv[3]) + "tunerpage.png"));
        {   // resizable UI: 1.5x keeps the layout, just bigger
            std::unique_ptr<AudioProcessorEditor> big (proc->createEditor());
            big->setVisible (true);
            big->setSize (1650, 810);
            check (big->getWidth() == 1650 && big->getHeight() == 810, "the window can be resized");
            snapshot (*big, cwd.getChildFile (String (argv[3]) + "scaled150.png"));
            big->setSize (1100, 540);
        }
        proc->tunerMute.store (false);
        // cab page: dynamic on the cap edge + ribbon on the cone, blended
        setParam (*proc, "cab", (float) amp::Cab::Closed4x12);
        setParam (*proc, "micA.position", 0.22f);
        setParam (*proc, "micB.position", 0.68f);
        setParam (*proc, "mic.blend", 35.0f);
        std::unique_ptr<AudioProcessorEditor> ed2 (proc->createEditor());
        ed2->setVisible (true);
        for (auto* c : ed2->getChildren())
            if (auto* b = dynamic_cast<TextButton*> (c); b != nullptr && b->getButtonText() == "CAB")
            { b->setToggleState (true, sendNotificationSync); b->onClick(); }
        snapshot (*ed2, cwd.getChildFile (String (argv[3]) + "cabpage.png"));
        // stomp page: compressor -> 808 -> Silver Boost, last slot empty
        setParam (*proc, "slot1.type", (float) amp::PedalType::Comp);
        setParam (*proc, "slot2.type", (float) amp::PedalType::OD);
        setParam (*proc, "slot3.type", (float) amp::PedalType::Boost);
        setParam (*proc, "slot1.on", 0.0f);
        std::unique_ptr<AudioProcessorEditor> ed3 (proc->createEditor());
        ed3->setVisible (true);
        for (auto* c : ed3->getChildren())
            if (auto* b = dynamic_cast<TextButton*> (c); b != nullptr && b->getButtonText() == "STOMP")
            { b->setToggleState (true, sendNotificationSync); b->onClick(); }
        snapshot (*ed3, cwd.getChildFile (String (argv[3]) + "stomppage.png"));
        ed3.reset();
        setParam (*proc, "slot1.type", (float) amp::PedalType::Fuzz);
        setParam (*proc, "slot2.type", (float) amp::PedalType::Dist);
        setParam (*proc, "slot3.type", 0.0f);
        std::unique_ptr<AudioProcessorEditor> ed4 (proc->createEditor());
        ed4->setVisible (true);
        for (auto* c : ed4->getChildren())
            if (auto* b = dynamic_cast<TextButton*> (c); b != nullptr && b->getButtonText() == "STOMP")
            { b->setToggleState (true, sendNotificationSync); b->onClick(); }
        snapshot (*ed4, cwd.getChildFile (String (argv[3]) + "stomppage2.png"));
        ed4.reset();
        setParam (*proc, "slot1.type", (float) amp::PedalType::Fet);
        setParam (*proc, "slot1.on", 1.0f);
        setParam (*proc, "slot1.ratio", 4.0f);
        setParam (*proc, "slot2.type", (float) amp::PedalType::OD);
        std::unique_ptr<AudioProcessorEditor> ed5 (proc->createEditor());
        ed5->setVisible (true);
        for (auto* c : ed5->getChildren())
            if (auto* b = dynamic_cast<TextButton*> (c); b != nullptr && b->getButtonText() == "STOMP")
            { b->setToggleState (true, sendNotificationSync); b->onClick(); }
        snapshot (*ed5, cwd.getChildFile (String (argv[3]) + "stomppage3.png"));
        setParam (*proc, "slot1.ratio", 0.0f);
        ed5.reset();
        {   // the newer pedals
            const int t4[] { amp::PedalType::Klon, amp::PedalType::Muff, amp::PedalType::Delay, amp::PedalType::OD };
            for (int sl = 1; sl <= 4; ++sl)
            {
                const auto& d = pedalDefs()[(size_t) t4[sl - 1] - 1];
                for (int k = 0; k < SkunkProcessor::kPedalKnobs; ++k)
                    setParam (*proc, "slot" + String (sl) + ".k" + String (k + 1), k < (int) d.knobs.size() ? d.knobs[(size_t) k].def : 5.0f);
                setParam (*proc, "slot" + String (sl) + ".type", (float) t4[sl - 1]);
            }
            setParam (*proc, "slot4.on", 0.0f);
            std::unique_ptr<AudioProcessorEditor> ed6 (proc->createEditor());
            ed6->setVisible (true);
            for (auto* c : ed6->getChildren())
                if (auto* b = dynamic_cast<TextButton*> (c); b != nullptr && b->getButtonText() == "STOMP")
                { b->setToggleState (true, sendNotificationSync); b->onClick(); }
            snapshot (*ed6, cwd.getChildFile (String (argv[3]) + "stomppage4.png"));
        }
        {   // White Seven, Black Wah, Blue Octave
            const int t5[] { amp::PedalType::Wah, amp::PedalType::Geq, amp::PedalType::Octave, amp::PedalType::Delay };
            for (int sl = 1; sl <= 4; ++sl)
            {
                const auto& d = pedalDefs()[(size_t) t5[sl - 1] - 1];
                for (int k = 0; k < SkunkProcessor::kPedalKnobs; ++k)
                    setParam (*proc, "slot" + String (sl) + ".k" + String (k + 1), k < (int) d.knobs.size() ? d.knobs[(size_t) k].def : 5.0f);
                setParam (*proc, "slot" + String (sl) + ".type", (float) t5[sl - 1]);
                setParam (*proc, "slot" + String (sl) + ".on", 1.0f);
            }
            const float smile[] { 7.5f, 6.5f, 5.0f, 3.0f, 4.5f, 6.5f, 7.0f, 5.5f };   // a typical "smile" curve
            for (int k = 0; k < 8; ++k) setParam (*proc, "slot2.k" + String (k + 1), smile[k]);
            setParam (*proc, "slot1.k1", 7.0f);
            setParam (*proc, "slot3.on", 0.0f);
            std::unique_ptr<AudioProcessorEditor> ed7 (proc->createEditor());
            ed7->setVisible (true);
            for (auto* c : ed7->getChildren())
                if (auto* b = dynamic_cast<TextButton*> (c); b != nullptr && b->getButtonText() == "STOMP")
                { b->setToggleState (true, sendNotificationSync); b->onClick(); }
            snapshot (*ed7, cwd.getChildFile (String (argv[3]) + "stomppage5.png"));
        }
        for (int page = 0; page < 4; ++page)   // modulation, filter, gate, newer drives, bass pedals
        {
            const int t6[4][4] { { amp::PedalType::Chorus, amp::PedalType::Flanger, amp::PedalType::Phaser, amp::PedalType::NoiseSup },
                                 { amp::PedalType::Vibe, amp::PedalType::EnvFilter, amp::PedalType::OD250, amp::PedalType::Empty },
                                 { amp::PedalType::SD1, amp::PedalType::BD2, amp::PedalType::Rat, amp::PedalType::HM2 },
                                 { amp::PedalType::BassDI, amp::PedalType::B7K, amp::PedalType::Trem, amp::PedalType::Empty } };
            for (int sl = 1; sl <= 4; ++sl)
            {
                const int t = t6[page][sl - 1];
                if (t > 0)
                {
                    const auto& d = pedalDefs()[(size_t) t - 1];
                    for (int k = 0; k < SkunkProcessor::kPedalKnobs; ++k)
                        setParam (*proc, "slot" + String (sl) + ".k" + String (k + 1), k < (int) d.knobs.size() ? d.knobs[(size_t) k].def : 5.0f);
                }
                setParam (*proc, "slot" + String (sl) + ".type", (float) t);
                setParam (*proc, "slot" + String (sl) + ".on", 1.0f);
            }
            std::unique_ptr<AudioProcessorEditor> ed9 (proc->createEditor());
            ed9->setVisible (true);
            for (auto* c : ed9->getChildren())
                if (auto* b = dynamic_cast<TextButton*> (c); b != nullptr && b->getButtonText() == "STOMP")
                { b->setToggleState (true, sendNotificationSync); b->onClick(); }
            snapshot (*ed9, cwd.getChildFile (String (argv[3]) + "stomppage" + String (6 + page) + ".png"));
        }
        for (int sl = 1; sl <= 4; ++sl) setParam (*proc, "slot" + String (sl) + ".type", 0.0f);
        {   // more than 4 slots: a pedal in slot 6 opens the second group of four; scroll there
            setParam (*proc, "slot1.type", (float) amp::PedalType::SD1);
            setParam (*proc, "slot6.type", (float) amp::PedalType::Rat);
            setParam (*proc, "slot6.on", 1.0f);
            std::unique_ptr<AudioProcessorEditor> ed10 (proc->createEditor());
            ed10->setVisible (true);
            StompView* sv = nullptr;
            for (auto* c : ed10->getChildren())
            {
                if (auto* b = dynamic_cast<TextButton*> (c); b != nullptr && b->getButtonText() == "STOMP")
                { b->setToggleState (true, sendNotificationSync); b->onClick(); }
                if (auto* v = dynamic_cast<StompView*> (c)) sv = v;
            }
            check (sv != nullptr && sv->getShownSlots() == 8, "a pedal in slot 6 shows 8 slots");
            if (sv != nullptr)
            {
                snapshot (*ed10, cwd.getChildFile (String (argv[3]) + "stomppage10.png"));
                sv->scrollToSlot (4);
                snapshot (*ed10, cwd.getChildFile (String (argv[3]) + "stomppage11.png"));
                sv->addSlots();
                const bool added = sv->getShownSlots() == 12;
                sv->removeSlots();
                const bool removed = sv->getShownSlots() == 8;
                sv->removeSlots();   // slot 6 is in use: stays at 8
                check (added && removed && sv->getShownSlots() == 8, "+4 / -4 slots (never hides a pedal)");
            }
            ed10.reset();
            proc->apvts.state.setProperty ("stompSlots", 4, nullptr);
            setParam (*proc, "slot1.type", 0.0f);
            // slot 6 sounds, alone and with slots 1-5 empty
            apply (*proc, kSettings[1]); proc->prepareToPlay (fs, bs);
            setParam (*proc, "slot6.type", (float) amp::PedalType::Rat);
            const auto withRat = render (*proc, input, bs);
            setParam (*proc, "slot6.type", 0.0f);
            proc->prepareToPlay (fs, bs);
            const auto without = render (*proc, input, bs);
            float diff = 0; for (size_t i = 0; i < withRat.size() && i < without.size(); ++i) diff = jmax (diff, std::abs (withRat[i] - without[i]));
            check (diff > 0.02f, "a pedal in slot 6 is in the chain");
        }
        {   // Japanese UI
            skunk::lang::setForTests (1);
            check (skunk::tr ("Save") != "Save" && skunk::tr ("not in the table") == "not in the table", "Japanese text, English fallback");
            setParam (*proc, "slot1.type", (float) amp::PedalType::SD1);
            setParam (*proc, "slot2.type", (float) amp::PedalType::Wah);
            std::unique_ptr<AudioProcessorEditor> edj (proc->createEditor());
            edj->setVisible (true);
            for (auto* c : edj->getChildren())
                if (auto* b = dynamic_cast<TextButton*> (c); b != nullptr && b->getButtonText() == "STOMP")
                { b->setToggleState (true, sendNotificationSync); b->onClick(); }
            snapshot (*edj, cwd.getChildFile (String (argv[3]) + "japanese_stomp.png"));
            for (auto* c : edj->getChildren())
                if (auto* b = dynamic_cast<TextButton*> (c); b != nullptr && b->getButtonText() == "CAB")
                { b->setToggleState (true, sendNotificationSync); b->onClick(); }
            snapshot (*edj, cwd.getChildFile (String (argv[3]) + "japanese_cab.png"));
            edj.reset();
            setParam (*proc, "slot1.type", 0.0f);
            setParam (*proc, "slot2.type", 0.0f);
            skunk::lang::setForTests (-1);
            check (skunk::tr ("Save") == "Save", "back to English");
        }
        {   // the update banner (a newer release remembered from the last check)
            writeUpd ("v9.9.9");
            std::unique_ptr<AudioProcessorEditor> ed8 (proc->createEditor());
            ed8->setVisible (true);
            bool shown = false;
            for (auto* c : ed8->getChildren())
                if (dynamic_cast<UpdateBanner*> (c) != nullptr && c->isVisible()) shown = true;
            check (shown, "update banner appears when a newer release is out");
            snapshot (*ed8, cwd.getChildFile (String (argv[3]) + "update.png"));
            writeUpd ({});
        }
        for (int sl = 1; sl <= 4; ++sl) { setParam (*proc, "slot" + String (sl) + ".type", 0.0f); setParam (*proc, "slot" + String (sl) + ".on", 1.0f); }
    }

    // ---- stomp board (4 slots, left to right) ----
    {
        auto lrDiff = [] (const std::vector<float>& l, const std::vector<float>& r)
        { double d = 0; for (size_t i = 0; i < l.size(); ++i) d = jmax (d, (double) std::abs (l[i] - r[i])); return d; };
        auto maxStep = [] (const std::vector<float>& x) { float m = 0; for (size_t i = 1; i < x.size(); ++i) m = jmax (m, std::abs (x[i] - x[i - 1])); return m; };
        auto finite = [] (const std::vector<float>& x) { for (auto v : x) if (! std::isfinite (v)) return false; return true; };
        auto clearBoard = [&] { for (int sl = 1; sl <= 4; ++sl) { setParam (*proc, "slot" + String (sl) + ".type", 0.0f); setParam (*proc, "slot" + String (sl) + ".on", 1.0f); } };
        auto place = [&] (int sl, int type)
        {
            const auto& d = pedalDefs()[(size_t) type - 1];
            for (int k = 0; k < SkunkProcessor::kPedalKnobs; ++k) setParam (*proc, "slot" + String (sl) + ".k" + String (k + 1), k < (int) d.knobs.size() ? d.knobs[(size_t) k].def : 5.0f);
            setParam (*proc, "slot" + String (sl) + ".ratio", 0.0f);
            setParam (*proc, "slot" + String (sl) + ".type", (float) type);
        };
        auto boardRender = [&] (std::initializer_list<int> types)
        {
            apply (*proc, kSettings[7]);                      // Black 65 clean: pedals are easy to hear
            clearBoard();
            int sl = 1; for (int t : types) place (sl++, t);
            proc->prepareToPlay (fs, bs);
            return render (*proc, input, bs);
        };
        auto empty = boardRender ({});
        bool allChange = true, allFinite = true;
        for (int t = 1; t <= (int) pedalDefs().size(); ++t)
        {
            auto y = boardRender ({ t });
            std::printf ("pedal %-12s: level %+.1f dB vs empty board, max difference %.3f\n", pedalDefs()[(size_t) t - 1].name, rmsDb (y) - rmsDb (empty), lrDiff (y, empty));
            if (t != amp::PedalType::Geq && t != amp::PedalType::NoiseSup) allChange &= lrDiff (y, empty) > 0.01;   // flat EQ / gate open by default
            allFinite &= finite (y);
        }
        check (allChange && allFinite, "each pedal changes the sound (no NaN/inf)");
        {   // Mint Trem: peaks at unity, DEPTH 10 dips about 30 dB, the square wave without clicks
            auto swing = [&] (float wave, float depth, float& stepOut)
            {
                amp::MintTrem tr; tr.rate = 5.0f; tr.wave = wave; tr.depth = depth; tr.prepare (fs * 4);
                float lo = 1e9f, hi = 0.0f, prev = 0.0f; stepOut = 0.0f;
                for (int i = 0; i < (int) (fs * 4 * 2); ++i)
                {
                    const float y = tr.process (1.0f);
                    if (i > (int) (fs * 2)) { lo = jmin (lo, y); hi = jmax (hi, y); stepOut = jmax (stepOut, std::abs (y - prev)); }
                    prev = y;
                }
                return std::pair<float, float> { lo, hi };
            };
            float st0 = 0, st1 = 0, st2 = 0;
            const auto off = swing (3.0f, 0.0f, st0), deep = swing (0.0f, 10.0f, st1), square = swing (10.0f, 10.0f, st2);
            std::printf ("Mint Trem: depth 0 %.3f..%.3f, depth 10 %.1f dB, square step %.5f\n", off.first, off.second, 20.0 * std::log10 (deep.second / deep.first), st2);
            check (std::abs (off.first - 1.0f) < 1e-4f && deep.second > 0.99f && 20.0 * std::log10 (deep.second / deep.first) > 25.0 && st2 < 0.002f,
                   "Mint Trem: no change at DEPTH 0, deep dips at DEPTH 10, peaks at unity, square wave without clicks");
        }
        {   // White Seven: flat = untouched; Black Wah: toe brighter than heel; Blue Octave tracks an octave down
            auto flat = boardRender ({ amp::PedalType::Geq });
            check (lrDiff (flat, empty) < 1e-4, "White Seven with every slider at 0 dB leaves the sound untouched");
            amp::WhiteSeven ge; ge.prepare (fs * 4); ge.band[3] = 10.0f; ge.update();
            const double at800 = pedalGainDb (ge, fs * 4, 800.0), at100 = pedalGainDb (ge, fs * 4, 100.0), at6k = pedalGainDb (ge, fs * 4, 6400.0);
            std::printf ("White Seven 800 Hz +15: %.1f dB at 800 Hz, %.1f at 100 Hz, %.1f at 6.4k\n", at800, at100, at6k);
            check (std::abs (at800 - 15.0) < 0.6 && std::abs (at100) < 1.0 && std::abs (at6k) < 1.0, "White Seven band boosts its own frequency by 15 dB");
            amp::BlackWah wah; wah.prepare (fs * 4);
            wah.pedal = 0.0f; wah.update(); wah.reset(); const double heel400 = pedalGainDb (wah, fs * 4, 450.0), heel2k = pedalGainDb (wah, fs * 4, 2100.0);
            wah.pedal = 10.0f; wah.update(); wah.reset(); const double toe400 = pedalGainDb (wah, fs * 4, 450.0), toe2k = pedalGainDb (wah, fs * 4, 2100.0);
            std::printf ("Black Wah: heel %.1f dB @450 / %.1f @2.1k, toe %.1f @450 / %.1f @2.1k\n", heel400, heel2k, toe400, toe2k);
            check (heel400 - heel2k > 10.0 && toe2k - toe400 > 10.0, "Black Wah sweeps from the heel (450 Hz peak) to the toe (2.1 kHz peak)");
            amp::BlueOctave oc; oc.prepare (fs * 4);
            // energy at f / 2, f / 4 and f of the octave output for a 196 Hz tone
            auto bands = [&] (float o1, float o2)
            {
                oc.direct = 0.0f; oc.oct1 = o1; oc.oct2 = o2; oc.update(); oc.reset();
                const double f0 = 196.0, sr = fs * 4;
                std::vector<float> y;
                for (int i = 0; i < (int) sr; ++i) y.push_back (oc.process (0.25f * (float) std::sin (2.0 * amp::kPi * f0 * i / sr)));
                auto at = [&] (double hz)
                {
                    double re = 0, im = 0;
                    for (size_t i = y.size() / 4; i < y.size(); ++i) { re += y[i] * std::cos (2.0 * amp::kPi * hz * (double) i / sr); im += y[i] * std::sin (2.0 * amp::kPi * hz * (double) i / sr); }
                    return 10.0 * std::log10 (re * re + im * im + 1e-20);
                };
                return std::array<double, 3> { at (f0 / 4), at (f0 / 2), at (f0) };
            };
            const auto b1 = bands (10.0f, 0.0f), b2 = bands (0.0f, 10.0f);
            std::printf ("Blue Octave on a 196 Hz tone: OCT 1 -> 49 / 98 / 196 Hz %.0f / %.0f / %.0f dB, OCT 2 -> %.0f / %.0f / %.0f dB\n",
                         b1[0], b1[1], b1[2], b2[0], b2[1], b2[2]);
            check (b1[1] > b1[2] + 10.0 && b1[1] > b1[0] + 10.0 && b2[0] > b2[2] + 10.0, "Blue Octave plays one and two octaves down");
        }
        {   // modulation pedals move (output differs from the dry signal), the noise suppressor closes on silence
            const double sr = fs * 4;
            auto modDiff = [&] (amp::Pedal& ped)
            {
                ped.prepare (sr); ped.update(); ped.reset();
                double diff = 0, ref = 0;
                for (int i = 0; i < (int) sr; ++i)
                {
                    const float x = 0.2f * (float) std::sin (2.0 * amp::kPi * 440.0 * i / sr);
                    const float y = ped.process (x);
                    if (i > (int) sr / 4) { diff += (double) (y - x) * (y - x); ref += (double) x * x; }
                }
                return 10.0 * std::log10 (diff / ref);
            };
            amp::AquaChorus ch; amp::PurpleFlange fl; amp::OrangePhase ph; amp::SwirlVibe vb; amp::ChromeFilter ef;
            const double dc = modDiff (ch), df = modDiff (fl), dp = modDiff (ph), dv = modDiff (vb), de = modDiff (ef);
            std::printf ("modulation vs dry: chorus %.1f, flanger %.1f, phaser %.1f, vibe %.1f, env filter %.1f dB\n", dc, df, dp, dv, de);
            check (dc > -20 && df > -20 && dp > -20 && dv > -20 && de > -20, "modulation pedals and the envelope filter change the sound");
            amp::WhiteHush ns; ns.prepare (sr); ns.threshold = 4.0f; ns.decay = 2.0f; ns.update(); ns.reset();
            float loud = 0, quiet = 0;
            for (int i = 0; i < (int) sr; ++i)
            {
                const bool on = i < (int) sr / 2;
                const float x = (on ? 0.2f : 0.0005f) * (float) std::sin (2.0 * amp::kPi * 220.0 * i / sr);
                const float y = ns.process (x);
                if (on && i > (int) sr / 4) loud = std::max (loud, std::abs (y) / 0.2f);
                if (! on && i > (int) (sr * 0.9)) quiet = std::max (quiet, std::abs (y) / 0.0005f);
            }
            std::printf ("White Hush: open %.2f, closed %.4f\n", loud, quiet);
            check (loud > 0.95f && quiet < 0.1f, "White Hush passes playing and closes on hiss");
        }
        auto tsDs = boardRender ({ amp::PedalType::OD, amp::PedalType::Dist });
        auto dsTs = boardRender ({ amp::PedalType::Dist, amp::PedalType::OD });
        // FET 76: "ALL" compresses harder than 4:1 (smaller level swings), both stay near bypass level
        auto crest = [] (const std::vector<float>& x)
        {
            std::vector<double> blk; double e = 0; int c = 0;
            for (auto v : x) { e += (double) v * v; if (++c == 2400) { blk.push_back (10.0 * std::log10 (e / c + 1e-12)); e = 0; c = 0; } }
            // spread between loud (90th percentile) and soft (10th percentile) passages
            std::vector<double> act; for (auto b : blk) if (b > -60) act.push_back (b);
            if (act.size() < 10) return 0.0;
            std::sort (act.begin(), act.end());
            return act[act.size() * 9 / 10] - act[act.size() / 10];
        };
        auto fet4 = boardRender ({ amp::PedalType::Fet });
        setParam (*proc, "slot1.ratio", 4.0f); proc->prepareToPlay (fs, bs);
        auto fetAll = render (*proc, input, bs);
        std::printf ("FET 76: level 4:1 %+.1f dB, ALL %+.1f dB; swing %.1f / %.1f dB (empty %.1f)\n",
                     rmsDb (fet4) - rmsDb (empty), rmsDb (fetAll) - rmsDb (empty), crest (fet4), crest (fetAll), crest (empty));
        check (proc->getSlotGainReduction (0) >= 0.0f && proc->getSlotOutputDb (0) > -60.0f && proc->getSlotOutputDb (0) < 0.0f,
               "FET 76 meter readings (gain reduction, output level) are available");
        check (crest (fetAll) < crest (fet4) && crest (fet4) < crest (empty) && finite (fetAll), "FET 76 ratio ALL compresses harder than 4:1");
        check (std::abs (rmsDb (fet4) - rmsDb (empty)) < 3.0 && std::abs (rmsDb (fetAll) - rmsDb (empty)) < 6.0, "FET 76 at default knobs is near bypass level");
        check (lrDiff (tsDs, dsTs) > 0.01, "pedal order matters (808 -> Orange One differs from the reverse)");
        auto four = boardRender ({ amp::PedalType::Comp, amp::PedalType::OD, amp::PedalType::Boost, amp::PedalType::Dist });
        check (finite (four) && rmsDb (four) > -60.0, "four pedals in a row work");
        // footswitch off = like an empty slot (after the fade); switching on is click-free
        clearBoard(); place (1, amp::PedalType::OD); setParam (*proc, "slot1.on", 0.0f);
        proc->prepareToPlay (fs, bs);
        auto offRender = render (*proc, input, bs);
        check (lrDiff (offRender, empty) == 0.0, "a pedal switched off leaves the sound untouched");
        proc->prepareToPlay (fs, bs);
        std::vector<float> a1 (input.begin(), input.begin() + (long) input.size() / 2), a2 (input.begin() + (long) input.size() / 2, input.end());
        auto r1 = render (*proc, a1, bs);
        setParam (*proc, "slot1.on", 1.0f);
        auto r2 = render (*proc, a2, bs);
        r1.insert (r1.end(), r2.begin(), r2.end());
        std::printf ("pedal switch: max step %.3f (empty board %.3f)\n", maxStep (r1), maxStep (empty));
        check (maxStep (r1) < maxStep (empty) * 1.6f + 0.02f, "switching a pedal on is click-free");
        // presets saved before the stomp board load with an empty board
        clearBoard();
        proc->savePreset ("No Pedals");
        auto pf = SkunkProcessor::getPresetFolder().getChildFile ("No Pedals.skunkpreset");
        if (auto xml = parseXML (pf))
        {
            for (int i = xml->getNumChildElements(); --i >= 0;)
            {
                const auto id = xml->getChildElement (i)->getStringAttribute ("id");
                if (id.startsWith ("slot") || id == "boost.bright") xml->removeChildElement (xml->getChildElement (i), true);
            }
            xml->writeTo (pf);
        }
        place (2, amp::PedalType::Fuzz);
        proc->loadPreset ("No Pedals");
        bool anyPedal = false; for (int sl = 1; sl <= 4; ++sl) anyPedal |= proc->apvts.getRawParameterValue ("slot" + String (sl) + ".type")->load() > 0.5f;
        check (! anyPedal, "older presets load with an empty pedal board");
        proc->deletePreset ("No Pedals");
        clearBoard();
    }

    // ---- preamp sag: when the power section sags, the preamp tubes lose a little headroom ----
    {
        auto renderWith = [&] (int ampIdx, bool on)
        {
            amp::preampSagEnabled = on;
            SkunkProcessor p;
            p.setPlayConfigDetails (1, 2, fs, bs);
            setParam (p, "amp", (float) ampIdx);
            setParam (p, "limiter", 0.0f);
            p.prepareToPlay (fs, bs);
            auto out = render (p, input, bs);
            amp::preampSagEnabled = true;
            return out;
        };
        int jub = -1, black = -1;
        { SkunkProcessor probe; const auto& infos = probe.getAmpInfo();
          for (size_t i = 0; i < infos.size(); ++i) { if (infos[i].id == "jubilee") jub = (int) i; if (infos[i].id == "black65") black = (int) i; } }
        bool ok = jub >= 0 && black >= 0;
        for (int idx : { jub, black })
        {
            if (idx < 0) continue;
            auto a = renderWith (idx, false), b = renderWith (idx, true);
            bool finite = true; double dmax = 0.0;
            for (size_t i = 0; i < a.size(); ++i) { finite &= std::isfinite (b[i]); dmax = jmax (dmax, (double) std::abs (a[i] - b[i])); }
            const double dl = rmsDb (b) - rmsDb (a);
            std::printf ("preamp sag (%s): level %+.2f dB, max sample change %.3f\n", idx == jub ? "Silver 25/55" : "Black 65", dl, dmax);
            ok &= finite && dl <= 0.05 && dl > -1.5;
        }
        check (ok, "preamp sag only takes a little level when the power section sags (no level jump, no blow-up)");
    }

    // ---- Dual Mono: left and right each through their own gate, pedals and amp ----
    {
        auto stereoRender = [&] (SkunkProcessor& p, const std::vector<float>& l, const std::vector<float>& r,
                                 std::vector<float>& outL, std::vector<float>& outR)
        {
            outL.clear(); outR.clear();
            AudioBuffer<float> buf (2, bs); MidiBuffer midi;
            for (size_t s0 = 0; s0 < l.size(); s0 += (size_t) bs)
            {
                const int n = (int) std::min<size_t> ((size_t) bs, l.size() - s0);
                buf.setSize (2, n, false, false, true);
                buf.copyFrom (0, 0, l.data() + s0, n);
                buf.copyFrom (1, 0, r.data() + s0, n);
                p.processBlock (buf, midi);
                for (int i = 0; i < n; ++i) { outL.push_back (buf.getSample (0, i)); outR.push_back (buf.getSample (1, i)); }
            }
        };
        auto maxDiff = [] (const std::vector<float>& a, const std::vector<float>& b)
        { double d = 0; for (size_t i = 0; i < a.size(); ++i) d = jmax (d, (double) std::abs (a[i] - b[i])); return d; };
        // the "other take": the same phrase a little later and quieter
        std::vector<float> take2 (input.size(), 0.0f);
        for (size_t i = 2400; i < input.size(); ++i) take2[i] = 0.7f * input[i - 2400];
        std::vector<float> silence (input.size(), 0.0f);

        auto setup = [&] (SkunkProcessor& p, bool stereoIn, bool dualOn)
        {
            p.setPlayConfigDetails (stereoIn ? 2 : 1, 2, fs, bs);
            apply (p, kSettings[1]);
            setParam (p, "cab", (float) amp::Cab::Closed4x12);
            setParam (p, "limiter", 0.0f);
            setParam (p, "gate", -60.0f);
            setParam (p, "slot1.type", (float) amp::PedalType::Fuzz);   // a pedal in front
            setParam (p, "slot1.on", 1.0f);
            setParam (p, "dualmono", dualOn ? 1.0f : 0.0f);
            p.prepareToPlay (fs, bs);
        };
        SkunkProcessor dualP, monoP;
        setup (dualP, true, true);
        setup (monoP, false, false);
        std::vector<float> dl, dr, ml, mr, tl, tr;
        stereoRender (dualP, input, take2, dl, dr);
        monoP.prepareToPlay (fs, bs);
        ml = render (monoP, input, bs);
        monoP.prepareToPlay (fs, bs);
        tl = render (monoP, take2, bs);
        const double eL = maxDiff (dl, ml), eR = maxDiff (dr, tl);
        std::printf ("dual mono: left vs mono render %.2e, right vs mono render %.2e (out %.1f / %.1f dB)\n", eL, eR, rmsDb (dl), rmsDb (dr));
        check (eL < 1e-4 && eR < 1e-4 && rmsDb (dl) > -40.0, "Dual Mono: each side sounds exactly like its take through a mono SKUNK");
        dualP.prepareToPlay (fs, bs);
        stereoRender (dualP, input, silence, dl, dr);
        check (rmsDb (dl) > -40.0 && rmsDb (dr) < -80.0, "Dual Mono keeps the two sides apart (no bleed)");

        SkunkProcessor sumP;   // off: a stereo input is summed, as before
        setup (sumP, true, false);
        stereoRender (sumP, input, input, dl, dr);
        monoP.prepareToPlay (fs, bs);
        ml = render (monoP, input, bs);
        check (maxDiff (dl, ml) < 1e-4, "Dual Mono off: an identical stereo input sounds like the mono input");

        SkunkProcessor fresh;
        check (fresh.getTotalNumInputChannels() == 2 && ! (getParam (fresh, "dualmono") > 0.5f),
               "the plug-in opens with a stereo input and Dual Mono off");
    }

    // ---- NAM Capture (only when a test model is given: SKUNK_TEST_NAM=/path/to/model.nam) ----
    if (auto* namPath = std::getenv ("SKUNK_TEST_NAM"); namPath != nullptr && proc->hasNamSupport())
    {
        int namIdx = -1;
        for (int i = 0; i < (int) proc->getAmpInfo().size(); ++i) if (proc->getAmpInfo()[(size_t) i].id == "nam") namIdx = i;
        check (namIdx >= 0, "NAM Capture amp is in the list");
        setParam (*proc, "amp", (float) namIdx);
        setParam (*proc, "cab", (float) amp::Cab::Closed4x12);
        proc->prepareToPlay (fs, bs);
        auto silent = render (*proc, input, bs);
        check (rmsDb (silent) < -100.0, "NAM Capture without a model is silent");
        const auto err = proc->loadNamModel (File (String (namPath)));
        check (err.isEmpty(), "NAM model loads");
        check ((int) getParam (*proc, "cab") == amp::Cab::LineOut, "a capture with a cabinet selects Line Out");
        proc->prepareToPlay (fs, bs);
        auto namOut = render (*proc, input, bs);
        bool fin = true; for (auto v : namOut) fin &= std::isfinite (v);
        std::printf ("NAM: %s, rms %.1f dB\n", proc->getNamName().toRawUTF8(), rmsDb (namOut));
        check (fin && rmsDb (namOut) > -40.0 && rmsDb (namOut) < -8.0, "NAM capture renders at a sensible level");
        for (double rate : { 44100.0, 96000.0 })
        {
            proc->prepareToPlay (rate, bs);
            auto o = render (*proc, input, bs);
            bool ok = true; for (auto v : o) ok &= std::isfinite (v);
            std::printf ("NAM at %.0f Hz: rms %.1f dB\n", rate, rmsDb (o));
            check (ok && rmsDb (o) > -40.0, "NAM capture works at other sample rates (resampled)");
        }
        if (std::getenv ("SKUNK_BENCH") != nullptr) // where does the time go at small buffers?
        {
            std::vector<float> clip (input.begin(), input.begin() + 44100 * 3);
            auto bench = [&] (const char* what, int ampIdx, int cab)
            {
                setParam (*proc, "amp", (float) ampIdx); setParam (*proc, "cab", (float) cab);
                for (int b : { 16, 32, 64, 128 })
                {
                    proc->namGuardExtraLoad.store (-10.0);   // never pause while measuring
                    proc->prepareToPlay (44100.0, b);
                    const auto t0 = Time::getHighResolutionTicks();
                    render (*proc, clip, b);
                    const double secs = Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - t0);
                    std::printf ("BENCH %-22s %4d: %5.1f%% of real time\n", what, b, 100.0 * secs / 3.0);
                }
                proc->namGuardExtraLoad.store (0.0);
            };
            bench ("NAM + Line Out", namIdx, amp::Cab::LineOut);
            bench ("NAM + 4x12", namIdx, amp::Cab::Closed4x12);
            for (bool same : { true, false })   // the usual case (a mono guitar on a stereo track) and two takes
            {
                proc->setPlayConfigDetails (2, 2, 44100.0, 64);
                setParam (*proc, "amp", (float) namIdx); setParam (*proc, "cab", (float) amp::Cab::Closed4x12);
                setParam (*proc, "dualmono", 1.0f);
                for (int b : { 16, 32, 64, 128 })
                {
                    proc->namGuardExtraLoad.store (-10.0);
                    proc->prepareToPlay (44100.0, b);
                    AudioBuffer<float> buf (2, b); MidiBuffer midi;
                    double secs = 0.0;
                    for (int pass = 0; pass < 2; ++pass)   // the first pass settles
                    {
                        const auto t0 = Time::getHighResolutionTicks();
                        for (size_t i = 0; i + (size_t) b <= clip.size(); i += (size_t) b)
                        {
                            buf.copyFrom (0, 0, clip.data() + i, b);
                            buf.copyFrom (1, 0, clip.data() + (same ? i : clip.size() - (size_t) b - i), b);
                            proc->processBlock (buf, midi);
                        }
                        secs = Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - t0);
                    }
                    std::printf ("BENCH %-22s %4d: %5.1f%% of real time\n", same ? "NAM + 4x12, Dual Mono" : "  the same, two takes", b, 100.0 * secs / 3.0);
                }
                proc->namGuardExtraLoad.store (0.0);
                setParam (*proc, "dualmono", 0.0f);
            }
            proc->setPlayConfigDetails (1, 2, 44100.0, 64);
            bench ("Lead 22/03 + Line Out", 4, amp::Cab::LineOut);
            bench ("Lead 22/03 + 4x12", 4, amp::Cab::Closed4x12);
            setParam (*proc, "amp", (float) namIdx); setParam (*proc, "cab", (float) amp::Cab::LineOut);
        }
        {   // Dual Mono: one capture serves both sides while they are the same, and nobody can hear it
            auto setup = [&] (SkunkProcessor& p, bool stereoIn)
            {
                p.setPlayConfigDetails (stereoIn ? 2 : 1, 2, fs, bs);
                p.namGuardExtraLoad.store (-10.0);
                setParam (p, "amp", (float) namIdx);
                p.loadNamModel (File (String (namPath)));
                setParam (p, "cab", (float) amp::Cab::Closed4x12);
                setParam (p, "limiter", 0.0f);
                setParam (p, "gate", -60.0f);
                setParam (p, "slot1.type", (float) amp::PedalType::Fuzz);
                setParam (p, "slot1.on", 1.0f);
                p.prepareToPlay (fs, bs);
            };
            // sound = the same take on both sides, then from `split` on a different one on the right
            std::vector<float> take (input);
            while (take.size() < (size_t) (6 * fs)) take.insert (take.end(), input.begin(), input.end());
            take.resize ((size_t) (6 * fs));
            const size_t split = (size_t) (4.5 * fs) + 100;
            std::vector<float> right (take);
            for (size_t i = split; i < right.size(); ++i) right[i] = 0.7f * take[i - 2400];
            SkunkProcessor dualP, monoL, monoR;
            setup (dualP, true); setup (monoL, false); setup (monoR, false);
            setParam (dualP, "dualmono", 0.0f);
            bool sharedEarly = false, sharedLate = false, sharedAfter = false;
            double dL = 0.0, dR = 0.0, dRsplit = 0.0;
            AudioBuffer<float> d (2, bs), a (2, bs), b (2, bs); MidiBuffer midi;
            for (size_t s0 = 0; s0 + (size_t) bs <= take.size(); s0 += (size_t) bs)
            {
                const double t = (double) s0 / fs;
                if (t > 1.0) setParam (dualP, "dualmono", 1.0f);   // switched on while playing
                d.copyFrom (0, 0, take.data() + s0, bs); d.copyFrom (1, 0, right.data() + s0, bs);
                a.clear(); a.copyFrom (0, 0, take.data() + s0, bs);
                b.clear(); b.copyFrom (0, 0, right.data() + s0, bs);
                dualP.processBlock (d, midi); monoL.processBlock (a, midi); monoR.processBlock (b, midi);
                if (t > 1.05 && t < 1.9) sharedEarly |= dualP.isNamShared();
                if (t > 4.0 && t < 4.4) sharedLate = dualP.isNamShared();
                if (t > 4.6) sharedAfter |= dualP.isNamShared();
                for (int i = 0; i < bs; ++i)
                {
                    dL = jmax (dL, (double) std::abs (d.getSample (0, i) - a.getSample (0, i)));
                    const double e = std::abs (d.getSample (1, i) - b.getSample (1, i));
                    if (t > 3.0) dR = jmax (dR, e);
                    if (t > 4.45) dRsplit = jmax (dRsplit, e);
                }
            }
            std::printf ("NAM dual mono: shared %d / %d / %d, left %.1e, right %.1e, right from the split on %.1e\n",
                         (int) sharedEarly, (int) sharedLate, (int) sharedAfter, dL, dR, dRsplit);
            check (! sharedEarly && sharedLate && ! sharedAfter, "Dual Mono runs one capture while both sides are the same");
            check (dL < 1e-4 && dR < 1e-4, "Dual Mono with a capture: each side sounds exactly like a mono SKUNK, before and after the sides part");
        }
        // overload guard: tiny buffers on a fast CPU keep running; a starved audio thread pauses the capture
        for (int tiny : { 16, 32, 64 })
        {
            proc->prepareToPlay (44100.0, tiny);
            const auto t0 = Time::getHighResolutionTicks();
            auto o = render (*proc, input, tiny);
            const double secs = Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - t0);
            std::printf ("NAM, %d-sample blocks: %.0f%% of real time, paused %d\n", tiny, 100.0 * secs / ((double) input.size() / 44100.0), (int) proc->isNamPaused());
            check (rmsDb (o) > -40.0, "the overload guard leaves a capture alone when the CPU keeps up");   // (a stall of this shared test machine may pause it briefly; it retries)
        }
        proc->namGuardExtraLoad.store (1.2);
        proc->prepareToPlay (44100.0, 16);
        auto starved = render (*proc, input, 16);
        check (proc->isNamPaused(), "a starved audio thread pauses the capture");
        {   // it must react within a few blocks: some drivers drop the device after a handful of late ones
            proc->prepareToPlay (44100.0, 16);
            AudioBuffer<float> b (2, 16); MidiBuffer mb;
            int blocks = 0;
            while (! proc->isNamPaused() && blocks < 100) { b.clear(); proc->processBlock (b, mb); ++blocks; }
            std::printf ("NAM guard tripped after %d late blocks\n", blocks);
            check (blocks <= 4, "the overload guard reacts within a few late blocks");
        }
        check (rmsDb (std::vector<float> (starved.begin() + 4410, starved.begin() + 44100)) < -100.0, "a paused capture outputs silence");
        {   // it retries on its own: after 2 s, then (tripping again at once) 4 s, 8 s ...
            std::vector<double> resumes;
            proc->prepareToPlay (44100.0, 16);
            AudioBuffer<float> b (2, 16); MidiBuffer mb;
            bool was = false;
            for (int blk = 0; blk < 44100 * 16 / 16; ++blk)
            {
                b.clear(); b.setSample (0, 0, 0.1f); proc->processBlock (b, mb);
                const bool p = proc->isNamPaused();
                if (was && ! p) resumes.push_back (blk * 16 / 44100.0);
                was = p;
            }
            std::printf ("NAM guard retries at:"); for (auto t : resumes) std::printf (" %.1f s", t); std::printf ("\n");
            check (resumes.size() >= 2 && std::abs (resumes[0] - 2.0) < 0.1 && std::abs (resumes[1] - resumes[0] - 4.0) < 0.1,
                   "a paused capture retries after 2 s, then waits longer if it trips again");
        }
        if (argc > 3)
        {
            std::unique_ptr<AudioProcessorEditor> ed (proc->createEditor());
            ed->setVisible (true);
            snapshot (*ed, cwd.getChildFile (String (argv[3]) + "nampaused.png"));
        }
        proc->namGuardExtraLoad.store (0.0);
        proc->prepareToPlay (fs, bs);
        check (! proc->isNamPaused(), "a new buffer size resumes the capture");
        auto resumed = render (*proc, input, bs);
        check (rmsDb (resumed) > -40.0, "the resumed capture plays again");
        proc->namGuardExtraLoad.store (1.2);
        proc->prepareToPlay (fs, 16);
        render (*proc, input, 16);
        proc->namGuardExtraLoad.store (0.0);
        check (proc->loadNamModel (File (String (namPath))).isEmpty() && ! proc->isNamPaused(), "loading a model resumes a paused capture");
        proc->prepareToPlay (fs, bs);
        proc->savePreset ("NAM Test");
        setParam (*proc, "amp", 0.0f);
        check (proc->loadPreset ("NAM Test") && proc->getNamName() == File (String (namPath)).getFileNameWithoutExtension(), "presets remember the NAM model");
        {   // the session carries the model itself: it still opens when the .nam file is gone
            const File tmp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skunk_embed_test.nam");
            File (String (namPath)).copyFileTo (tmp);
            check (proc->loadNamModel (tmp, false).isEmpty(), "NAM model loads from a copy");
            proc->prepareToPlay (fs, bs);
            auto ref = render (*proc, input, bs);
            MemoryBlock st;
            proc->getStateInformation (st);
            tmp.deleteFile();
            SkunkProcessor other;
            other.setPlayConfigDetails (1, 2, fs, bs);
            other.setStateInformation (st.getData(), (int) st.getSize());
            check (other.getNamName() == "skunk_embed_test" && ! other.apvts.state.hasProperty ("namEmbed"),
                   "a session keeps its NAM model when the .nam file is gone");
            other.prepareToPlay (fs, bs);
            auto again = render (other, input, bs);
            std::printf ("embedded NAM: %.2f dB vs original %.2f dB (state %d KB, file %d KB)\n", rmsDb (again), rmsDb (ref),
                         (int) (st.getSize() / 1024), (int) (File (String (namPath)).getSize() / 1024));
            check (std::abs (rmsDb (again) - rmsDb (ref)) < 0.05, "the embedded NAM model sounds the same");
            check (proc->loadNamModel (File (String (namPath))).isEmpty(), "back to the original model");
        }
        if (argc > 3)
        {
            std::unique_ptr<AudioProcessorEditor> ed (proc->createEditor());
            ed->setVisible (true);
            snapshot (*ed, cwd.getChildFile (String (argv[3]) + "nam.png"));
        }
        proc->deletePreset ("NAM Test");
        setParam (*proc, "amp", 7.0f);
        setParam (*proc, "cab", (float) amp::Cab::Closed4x12);
    }

    // ---- MIDI footswitch control (standalone feature, tested directly) ----
    {
        SkunkProcessor::getDataFolder().getChildFile ("MidiSettings.xml").deleteFile();
        for (auto& f : SkunkProcessor::getPresetFolder().findChildFiles (File::findFiles, false, "*.skunkpreset")) f.deleteFile();
        setParam (*proc, "amp", 0.0f); proc->savePreset ("01 Clean");
        setParam (*proc, "amp", 9.0f); proc->savePreset ("02 Lead");
        setParam (*proc, "amp", 11.0f); proc->savePreset ("03 Bass");
        {
            MidiControl mc (*proc);
            auto cc = [&] (int n, int v) { mc.handleForTest (MidiMessage::controllerEvent (1, n, v)); };
            mc.handleForTest (MidiMessage::programChange (1, 1));
            check (proc->getCurrentPresetName() == "02 Lead" && (int) getParam (*proc, "amp") == 9, "MIDI Program Change 2 loads the second preset");
            cc (86, 127); cc (86, 0);
            check (proc->getCurrentPresetName() == "03 Bass", "MIDI next-preset footswitch (momentary: the release is ignored)");
            cc (86, 127); cc (86, 0);
            check (proc->getCurrentPresetName() == "01 Clean", "next preset wraps around to the first");
            cc (85, 127);
            check (proc->getCurrentPresetName() == "03 Bass", "MIDI previous-preset footswitch");
            const bool on0 = getParam (*proc, "slot2.on") > 0.5f;
            cc (81, 127); cc (81, 0);
            check ((getParam (*proc, "slot2.on") > 0.5f) != on0, "MIDI footswitch toggles pedal 2");
            const int t0 = mc.tunerPresses.load();
            cc (84, 127);
            check (mc.tunerPresses.load() == t0 + 1, "MIDI tuner footswitch");
            mc.startLearning (MidiControl::Tuner);
            cc (20, 127);
            check (mc.getCC (MidiControl::Tuner) == 20 && mc.learningAction() < 0, "MIDI learn assigns the pressed CC");
            mc.startLearning (MidiControl::Slot1);
            cc (20, 127);
            check (mc.getCC (MidiControl::Slot1) == 20 && mc.getCC (MidiControl::Tuner) == -1, "a learned CC moves from its old action");
        }
        {
            MidiControl again (*proc);
            check (again.getCC (MidiControl::Slot1) == 20, "MIDI assignments are remembered");
            if (argc > 3)
            {
                MidiSettingsView view (again);
                snapshot (view, cwd.getChildFile (String (argv[3]) + "midisettings.png"));
            }
        }
        SkunkProcessor::getDataFolder().getChildFile ("MidiSettings.xml").deleteFile();
        for (auto n : { "01 Clean", "02 Lead", "03 Bass" }) proc->deletePreset (n);
        setParam (*proc, "slot2.on", 1.0f);
    }

    // ---- Delete works when the only preset is picked from "No preset" ----
    {
        for (auto& f : SkunkProcessor::getPresetFolder().findChildFiles (File::findFiles, false, "*.skunkpreset")) f.deleteFile();
        proc->savePreset ("Only One");
        proc->apvts.state.setProperty ("presetName", "", nullptr);   // e.g. after a reset: nothing loaded
        std::unique_ptr<AudioProcessorEditor> ed (proc->createEditor());
        ComboBox* box = nullptr; TextButton* del = nullptr;
        for (auto* c : ed->getChildren())
        {
            if (auto* cb = dynamic_cast<ComboBox*> (c); cb != nullptr && cb->getTextWhenNothingSelected() == "No preset") box = cb;
            if (auto* b = dynamic_cast<TextButton*> (c); b != nullptr && b->getButtonText() == "Delete") del = b;
        }
        const bool disabledBefore = del != nullptr && ! del->isEnabled();
        if (box != nullptr) box->setSelectedId (1, sendNotificationSync);
        const bool enabledAfter = del != nullptr && del->isEnabled();
        check (box != nullptr && disabledBefore && enabledAfter, "Delete is available after picking the only preset");
        ed.reset();
        proc->deletePreset ("Only One");
    }

    // ---- standalone "Reset to default state": factory defaults, last preset forgotten ----
    {
        setParam (*proc, "micA.position", 0.85f);
        setParam (*proc, "mic.blend", 60.0f);
        setParam (*proc, "cab", (float) amp::Cab::Open1x12);
        proc->savePreset ("Reset Test");                     // also becomes the last preset
        AudioProcessor::setTypeOfNextNewPlugin (AudioProcessor::wrapperType_Standalone);
        auto launch = std::make_unique<SkunkProcessor>();     // app launch: opens the last preset
        const bool launchLoaded = std::abs (launch->apvts.getRawParameterValue ("micA.position")->load() - 0.85f) < 1e-4f;
        launch.reset();
        AudioProcessor::setTypeOfNextNewPlugin (AudioProcessor::wrapperType_Standalone);
        auto reset = std::make_unique<SkunkProcessor>();      // "Reset to default state"
        bool allDefault = true;
        for (auto* prm : reset->getParameters())
            if (auto* rp = dynamic_cast<RangedAudioParameter*> (prm))
                if (std::abs (rp->getValue() - rp->getDefaultValue()) > 1e-6f) { allDefault = false; std::printf ("  not default: %s\n", rp->getParameterID().toRawUTF8()); }
        const bool forgot = SkunkProcessor::getDataFolder().getChildFile ("LastPreset.txt").loadFileAsString().trim().isEmpty();
        reset.reset();
        AudioProcessor::setTypeOfNextNewPlugin (AudioProcessor::wrapperType_Undefined);
        check (launchLoaded && allDefault && forgot, "standalone reset restores every setting (incl. cabinet and mics) to the defaults");
        proc->deletePreset ("Reset Test");
    }


    {   // Room mics (2.2): off by default and silent when off; on, a stereo room is mixed in;
        // states saved before the room existed open with it off.
        auto make = [&] (std::function<void (SkunkProcessor&)> set)
        {
            auto p = std::make_unique<SkunkProcessor>();
            p->setPlayConfigDetails (1, 2, fs, bs);
            setParam (*p, "amp", 5.0f);                       // Lead 22/03
            setParam (*p, "cab", (float) amp::Cab::Closed4x12);
            if (set) set (*p);
            p->prepareToPlay (fs, bs);
            return p;
        };
        std::vector<float> clip (input.begin(), input.begin() + (long) std::min<size_t> (input.size(), (size_t) (fs * 4)));
        auto plain = make ({});
        check (getParam (*plain, "room.on") < 0.5f && std::abs (getParam (*plain, "room.level") - amp::kRoomSuggestedDb) < 1e-4f,
               "the room is off by default; switched on it starts at the level picked by ear");
        const auto o0 = render (*plain, clip, bs);
        auto moved = make ([] (SkunkProcessor& p) { setParam (p, "room.type", 4.0f); setParam (p, "room.cabx", 0.0f); setParam (p, "room.caby", 0.0f); });
        const auto o1 = render (*moved, clip, bs);
        check (o0 == o1 && plain->getTailLengthSeconds() == 0.0, "with the room off, room settings change nothing");
        auto on = make ([] (SkunkProcessor& p) { setParam (p, "room.on", 1.0f); setParam (p, "room.cabx", 0.0f); setParam (p, "room.caby", 0.0f); });
        const auto l = render (*on, clip, bs);
        const auto r = lastRight;
        double diff = 0, lr = 0;
        for (size_t i = 0; i < l.size(); ++i) { diff += (double) (l[i] - o0[i]) * (l[i] - o0[i]); lr += (double) (l[i] - r[i]) * (l[i] - r[i]); }
        const double roomDb = 10.0 * std::log10 (diff / l.size()) - rmsDb (o0);
        std::printf ("room on (Live Room, corner): room %.1f dB against the dry sound, L/R difference %.1f dB\n", roomDb, 10.0 * std::log10 (lr / l.size()) - rmsDb (o0));
        check (roomDb > -18.0 && roomDb < -4.0, "with the room on, it is mixed in at about the chosen level");
        check (lr > 0.0 && on->getTailLengthSeconds() > 0.1, "the room is stereo and reports its tail to the host");
        {   // a session saved before 2.2 (no room parameters) opens with the room off
            MemoryBlock st; on->getStateInformation (st);
            auto xml = AudioProcessor::getXmlFromBinary (st.getData(), (int) st.getSize());
            for (auto* e = xml->getFirstChildElement(); e != nullptr;)
            {
                auto* next = e->getNextElement();
                if (e->getStringAttribute ("id").startsWith ("room.")) xml->removeChildElement (e, true);
                e = next;
            }
            MemoryBlock old; AudioProcessor::copyXmlToBinary (*xml, old);
            auto restored = make ({});
            setParam (*restored, "room.on", 1.0f);
            restored->setStateInformation (old.getData(), (int) old.getSize());
            check (getParam (*restored, "room.on") < 0.5f, "a session from before the room opens with the room off");
        }
    }

    proc->releaseResources();
    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILURES", failures, failures == 1 ? "" : "s");
    if (updBackup.isNotEmpty()) updFile.replaceWithText (updBackup); else updFile.deleteFile();
    if (setBackup.isNotEmpty()) setFile.replaceWithText (setBackup); else setFile.deleteFile();
    return failures == 0 ? 0 : 1;
}
