#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "StandaloneAudioLaunch.h"
#include <tuple>
#include <juce_audio_formats/juce_audio_formats.h>
#if SKUNK_WITH_NAM
 #include "amps/NamModel.h"
 #include "get_dsp.h"
 #include "json.hpp"
 #include <fstream>
#endif

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout SkunkProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    StringArray ampNames;
    int defaultAmp = 0;
    for (auto& f : amp::ampFactories())
    {
        auto m = f();
        if (m->id() == "jubilee") defaultAmp = ampNames.size(); // SKUNK's first amp stays the default
        ampNames.add (m->name());
    }

    StringArray cabNames;
    for (auto& c : amp::cabinetNames()) cabNames.add (c);

    auto db = AudioParameterFloatAttributes().withLabel ("dB");
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "amp", 1 }, "Amp", ampNames, defaultAmp));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "input", 1 }, "Input",
                    NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f, db));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "gate", 1 }, "Noise Gate",
                    NormalisableRange<float> (-90.0f, -30.0f, 0.5f), -90.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction (
                        [] (float v, int) { return v <= -89.5f ? String ("OFF") : String (v, 1) + " dB"; })));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "cab", 1 }, "Cabinet", cabNames, amp::Cab::Closed4x12));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output",
                    NormalisableRange<float> (-40.0f, 6.0f, 0.1f), -10.0f, db));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "limiter", 1 }, "Limiter", true));
    // Dual mono: with a stereo input, left and right each run through their own gate, pedals and
    // amp (same settings), e.g. two double-tracked takes. Off: the input is summed to mono.
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "dualmono", 1 }, "Dual Mono", false));

    // Mic placement on the built-in cabinets (no effect with Custom IR or Line Out).
    // The defaults (dynamic mic A only, off the cap edge, close) leave the cabinet sound unchanged.
    {
        const StringArray micTypes { "Dynamic", "Ribbon", "Condenser" };
        auto posText  = [] (float v, int) { return String (amp::MicSettings::positionName (v)); };
        auto distText = [] (float v, int) { return String (roundToInt (amp::MicSettings::distanceCm (v))) + " cm"; };
        for (auto [pre, nm, type, pos, dist] : { std::tuple<const char*, const char*, int, float, float> { "micA", "Mic A", amp::MicType::Dynamic, 0.3f, 0.1f },
                                                 std::tuple<const char*, const char*, int, float, float> { "micB", "Mic B", amp::MicType::Ribbon, 0.6f, 0.25f } })
        {
            const String p (pre), n (nm);
            layout.add (std::make_unique<AudioParameterChoice> (ParameterID { p + ".type", 1 }, n + " Type", micTypes, type));
            layout.add (std::make_unique<AudioParameterFloat> (ParameterID { p + ".position", 1 }, n + " Position",
                            NormalisableRange<float> (0.0f, 1.0f, 0.001f), pos, AudioParameterFloatAttributes().withStringFromValueFunction (posText)));
            layout.add (std::make_unique<AudioParameterFloat> (ParameterID { p + ".distance", 1 }, n + " Distance",
                            NormalisableRange<float> (0.0f, 1.0f, 0.001f), dist, AudioParameterFloatAttributes().withStringFromValueFunction (distText)));
            // stereo: where the mic sits left to right, and its polarity (both default to the old mono sound)
            layout.add (std::make_unique<AudioParameterFloat> (ParameterID { p + ".pan", 1 }, n + " Pan",
                            NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f,
                            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                                { const int i = roundToInt (v); return i == 0 ? String ("C") : (i < 0 ? "L" + String (-i) : "R" + String (i)); })));
            layout.add (std::make_unique<AudioParameterBool> (ParameterID { p + ".phase", 1 }, n + " Phase Invert", false));
            layout.add (std::make_unique<AudioParameterBool> (ParameterID { p + ".on", 1 }, n + " On", true));
        }
        // Stomp board: 4 slots wired left to right, all empty by default (so the sound and
        // older presets are unchanged). Per slot: pedal type, footswitch and three knobs whose
        // meaning depends on the type (see pedalDefs), plus the FET 76 ratio and meter buttons.
        // One "Bright" switch for Silver Boost pedals.
        StringArray types { "Empty" };
        for (auto& d : pedalDefs()) types.add (d.name);
        for (int sIdx = 1; sIdx <= amp::PedalBoard::kSlots; ++sIdx)
        {
            const String pre = "slot" + String (sIdx), nm = "Pedal " + String (sIdx);
            layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pre + ".type", 1 }, nm + " Type", types, 0));
            layout.add (std::make_unique<AudioParameterBool> (ParameterID { pre + ".on", 1 }, nm + " On", true));
            for (int k = 1; k <= kPedalKnobs; ++k)
                layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pre + ".k" + String (k), 1 }, nm + " Knob " + String (k),
                                NormalisableRange<float> (0.0f, 10.0f, 0.01f), 5.0f,
                                AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1); })));
            layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pre + ".ratio", 1 }, nm + " Ratio",
                            StringArray { "4", "8", "12", "20", "ALL" }, 0));
            layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pre + ".meter", 1 }, nm + " Meter",
                            StringArray { "GR", "+4", "+8" }, 0));
        }
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "boost.bright", 1 }, "Silver Boost Bright", StringArray { "OFF", "ON" }, 0));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "mic.blend", 1 }, "Mic Blend",
                        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
                        AudioParameterFloatAttributes().withStringFromValueFunction (
                            [] (float v, int) { return "A " + String (roundToInt (100.0f - v)) + " / B " + String (roundToInt (v)); })));
    }
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));

    // One parameter group per amp, ids prefixed with the amp id ("jubilee.gain").
    for (auto& f : amp::ampFactories())
    {
        auto m = f();
        const String aid (m->id());
        auto group = std::make_unique<AudioProcessorParameterGroup> (aid, String (m->name()), "|");
        for (auto& s : m->params())
        {
            const String pid = paramId (aid, s.id);
            const String nm  = String (m->name()) + " " + String (s.name);
            if (s.isChoice())
            {
                StringArray ch; for (auto& c : s.choices) ch.add (c);
                group->addChild (std::make_unique<AudioParameterChoice> (ParameterID { pid, 1 }, nm, ch, (int) s.defaultValue));
            }
            else
            {
                group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { pid, 1 }, nm,
                                    NormalisableRange<float> (s.minValue, s.maxValue, 0.01f), s.defaultValue,
                                    AudioParameterFloatAttributes().withStringFromValueFunction (
                                        [] (float v, int) { return String (v, 1); })));
            }
        }
        layout.add (std::move (group));
    }

    // Room mics (the cabinet placed in a room). Added in 2.2: version hint 2. Off by default, so
    // sessions and presets saved before keep their sound (missing parameters load as defaults).
    // Positions are fractions of the room: 0 = left wall / back wall, 1 = right wall / front.
    {
        StringArray rooms;
        for (auto& r : amp::roomTypes()) rooms.add (String (r.name));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { "room.on", 2 }, "Room", false));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "room.level", 2 }, "Room Level",
                        NormalisableRange<float> (-36.0f, 0.0f, 0.1f), amp::kRoomSuggestedDb,
                        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (
                            [] (float v, int) { return String (v, 1) + " dB"; })));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "room.type", 2 }, "Room Type", rooms, 2));   // Live Room
        const std::tuple<const char*, const char*, float> pos[] { { "room.cabx", "Room Cab X", 0.5f }, { "room.caby", "Room Cab Y", 0.35f },
                                                                  { "room.micx", "Room Mics X", 0.5f }, { "room.micy", "Room Mics Y", 0.9f } };
        for (auto [id, nm, def] : pos)
            layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 2 }, nm, NormalisableRange<float> (0.0f, 1.0f, 0.001f), def));
    }
    return layout;
}

// Plug-ins open with a stereo input (a mono or identical L/R signal sounds the same; Dual Mono
// needs two channels). The standalone app keeps a mono input: a guitar is on one input jack.
AudioProcessor::BusesProperties SkunkProcessor::makeBuses()
{
    const bool standalone = PluginHostType::getPluginLoadedAs() == AudioProcessor::wrapperType_Standalone;
    return BusesProperties()
             .withInput  ("Input",  standalone ? AudioChannelSet::mono() : AudioChannelSet::stereo(), true)
             .withOutput ("Output", AudioChannelSet::stereo(), true);
}

SkunkProcessor::SkunkProcessor()
    : AudioProcessor (makeBuses()),
      apvts (*this, nullptr, "Skunk", createLayout())
{
    for (auto& f : amp::ampFactories())
    {
        Slot s; s.model = f();
        s.fullRig = s.model->id() == "nam";
        AmpInfo info { s.model->id(), s.model->name(), s.model->description(), s.model->params(), s.model->theme(), s.model->preferredCabinet(), (int) s.model->family(), s.model->year() };
        for (auto& spec : info.specs)
            s.values.push_back (apvts.getRawParameterValue (paramId (info.id, spec.id)));
        slots.push_back (std::move (s));
        ampInfo.push_back (std::move (info));
        modelsR.push_back (f());   // right side for Dual Mono
    }
    pAmp  = apvts.getRawParameterValue ("amp");
    pIn   = apvts.getRawParameterValue ("input");
    pGate = apvts.getRawParameterValue ("gate");
    pOut  = apvts.getRawParameterValue ("output");
    pCab  = apvts.getRawParameterValue ("cab");
    pLim  = apvts.getRawParameterValue ("limiter");
    pBypass = apvts.getRawParameterValue ("bypass");
    pDual = apvts.getRawParameterValue ("dualmono");
    {
        bool on = false; float db = 0.0f;
        loadAutoGainDefault (on, db);
        agDb = db; agState = on ? agOn : agOff;
    }
    for (int i = 0; i < 3; ++i)
    {
        static const char* suffix[] = { ".type", ".position", ".distance" };
        pMicA[i] = apvts.getRawParameterValue (String ("micA") + suffix[i]);
        pMicB[i] = apvts.getRawParameterValue (String ("micB") + suffix[i]);
    }
    pMicBlend = apvts.getRawParameterValue ("mic.blend");
    for (int m = 0; m < 2; ++m)
    {
        const String pre (m == 0 ? "micA" : "micB");
        pMicPan[m]   = apvts.getRawParameterValue (pre + ".pan");
        pMicPhase[m] = apvts.getRawParameterValue (pre + ".phase");
        pMicOn[m]    = apvts.getRawParameterValue (pre + ".on");
    }
    for (int i = 0; i < amp::PedalBoard::kSlots; ++i)
    {
        const String pre = "slot" + String (i + 1);
        auto& sp = slotParams[i];
        sp.type = apvts.getRawParameterValue (pre + ".type");
        sp.on   = apvts.getRawParameterValue (pre + ".on");
        for (int k = 0; k < kPedalKnobs; ++k) sp.k[k] = apvts.getRawParameterValue (pre + ".k" + String (k + 1));
        sp.ratio = apvts.getRawParameterValue (pre + ".ratio");
    }
    pBright = apvts.getRawParameterValue ("boost.bright");
    pRoomOn    = apvts.getRawParameterValue ("room.on");
    pRoomLevel = apvts.getRawParameterValue ("room.level");
    pRoomType  = apvts.getRawParameterValue ("room.type");
    {
        static const char* ids[] { "room.cabx", "room.caby", "room.micx", "room.micy" };
        for (int i = 0; i < 4; ++i) pRoomPos[i] = apvts.getRawParameterValue (ids[i]);
    }
    startTimerHz (20);

    apvts.state.setProperty ("layout", kStateLayout, nullptr);

    // Open with the last preset the user loaded or saved (a DAW project restore overrides this).
    createdAt = Time::getMillisecondCounter();

    // The standalone app's "Reset to default state" deletes this processor and creates a
    // new one in the same process. That second (or later) standalone instance is a reset:
    // start from the factory defaults (amp, cabinet, mics...) and forget the last preset,
    // so the next launch also starts clean. A normal launch is the first instance.
    // Footswitch control over MIDI: standalone only (in a DAW the host routes MIDI).
    if (wrapperType == wrapperType_Standalone)
        midiControl = std::make_unique<MidiControl> (*this);

    static std::atomic<int> standaloneInstances { 0 };
    if (wrapperType == wrapperType_Standalone && standaloneInstances.fetch_add (1) > 0)
    {
        rememberLastPreset ({});
        return;
    }
    if (wrapperType == wrapperType_Standalone)
        skunk::keepSharedDeviceRateAtLaunch();   // macOS: don't switch the rate under another app's sound

    const auto last = lastPresetFile().loadFileAsString().trim();
    if (last.isNotEmpty() && ! loadPreset (last))
        lastPresetFile().deleteFile(); // that preset no longer exists
}

void SkunkProcessor::pushPedals()
{
    for (int i = 0; i < amp::PedalBoard::kSlots; ++i)
    {
        const auto& sp = slotParams[i];
        float k[kPedalKnobs];
        for (int j = 0; j < kPedalKnobs; ++j) k[j] = sp.k[j]->load();
        board.slot[i].set ((int) sp.type->load(), sp.on->load() > 0.5f, k, (int) pBright->load(), (int) sp.ratio->load());
        boardR.slot[i].set ((int) sp.type->load(), sp.on->load() > 0.5f, k, (int) pBright->load(), (int) sp.ratio->load());
    }
}

File SkunkProcessor::getDataFolder()
{
    auto base = File::getSpecialLocation (File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    auto f = base.getChildFile ("SKUNK");
    f.createDirectory();
    return f;
}

void SkunkProcessor::rememberLastPreset (const String& name)
{
    if (name.isEmpty()) lastPresetFile().deleteFile();
    else lastPresetFile().replaceWithText (name);
}

StringArray SkunkProcessor::getPresetNames() const
{
    StringArray names;
    for (auto& f : getPresetFolder().findChildFiles (File::findFiles, false, "*.skunkpreset"))
        names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

bool SkunkProcessor::savePreset (const String& rawName)
{
    const auto name = File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;
    apvts.state.setProperty ("presetName", name, nullptr);
    auto folder = getPresetFolder();
    folder.createDirectory();
    auto xml = apvts.copyState().createXml();
    const bool ok = xml != nullptr && xml->writeTo (folder.getChildFile (name + ".skunkpreset"));
    if (ok) rememberLastPreset (name);
    return ok;
}

bool SkunkProcessor::loadPreset (const String& name)
{
    auto xml = parseXML (getPresetFolder().getChildFile (name + ".skunkpreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    applyStateXml (*xml, true);
    apvts.state.setProperty ("presetName", name, nullptr);
    rememberLastPreset (name);
    return true;
}

bool SkunkProcessor::deletePreset (const String& name)
{
    const bool ok = getPresetFolder().getChildFile (name + ".skunkpreset").deleteFile();
    if (ok && getCurrentPresetName() == name) apvts.state.setProperty ("presetName", "", nullptr);
    if (ok && lastPresetFile().loadFileAsString().trim() == name) rememberLastPreset ({});
    return ok;
}

// Layout 1 (before the menus were re-sorted):
//   amps  0 Silver 25/55, 1 Lead 22/03, 2 Super 59, 3 Black 65, 4 Chime 30, 5 Hot 100
//   cabs  0 4x12, 1 Line Out, 2 Custom IR, 3 1x12, 4 2x12
// Layout 2: amps Black 65, Chime 30, Super 59, Lead 22/03, Silver 25/55, Hot 100
//           cabs 1x12, 2x12 Alnico, 4x12, Custom IR, Line Out
static void remapParams (XmlElement& xml, std::function<int (int)> ampMap, std::function<int (int)> cabMap)
{
    for (auto* e : xml.getChildIterator())
    {
        const auto id = e->getStringAttribute ("id");
        const int v = roundToInt (e->getDoubleAttribute ("value"));
        if (id == "amp") e->setAttribute ("value", ampMap (v));
        if (id == "cab") e->setAttribute ("value", cabMap (v));
    }
}

static void migrateFromLayout1 (XmlElement& xml) // -> layout 2
{
    static const int ampMap[] = { 4, 3, 2, 0, 1, 5 };
    static const int cabMap[] = { 2, 4, 3, 0, 1 };   // 4x12, Line, IR, 1x12, 2x12 in layout 2 numbering
    remapParams (xml, [] (int v) { return isPositiveAndBelow (v, 6) ? ampMap[v] : v; },
                      [] (int v) { return isPositiveAndBelow (v, 5) ? cabMap[v] : v; });
}

// Layout 2 -> 3: Crystal 120 inserted at amp 3, "2x12 Open Back (Clean)" at cab 2.
static void migrateFromLayout2 (XmlElement& xml)
{
    remapParams (xml, [] (int v) { return v >= 3 ? v + 1 : v; },
                      [] (int v) { return v >= 2 ? v + 1 : v; });
}

// Layout 3 -> 4: "8x10 Bass" inserted at cab 4 (amps were appended, no change).
static void migrateFromLayout3 (XmlElement& xml)
{
    remapParams (xml, [] (int v) { return v; },
                      [] (int v) { return v >= 4 ? v + 1 : v; });
}

// Layout 4 -> 5: the 25 W "green" 4x12 (then "Vintage", now "Old Green") inserted at cab 4.
static void migrateFromLayout4 (XmlElement& xml)
{
    remapParams (xml, [] (int v) { return v; },
                      [] (int v) { return v >= 4 ? v + 1 : v; });
}

// Layout 5 -> 6: Super 92 70's inserted at amp 3, Super 92 80's after Lead 22/03, Bass 800
// after Bass 300; "4x12 Bass (British)" and "4x10 Bass + Horn" inserted at cab 6.
static void migrateFromLayout5 (XmlElement& xml)
{
    remapParams (xml, [] (int v) { return v < 3 ? v : v <= 4 ? v + 1 : v <= 8 ? v + 2 : v + 3; },
                      [] (int v) { return v >= 6 ? v + 2 : v; });
}

// Layout 6 -> 7: Block 120 inserted after Dual 100 (amp 10); "1x15 Bass (Vintage)" and
// "1x18 Bass (British)" inserted at cab 8.
static void migrateFromLayout6 (XmlElement& xml)
{
    remapParams (xml, [] (int v) { return v >= 10 ? v + 1 : v; },
                      [] (int v) { return v >= 8 ? v + 2 : v; });
}

// Layout 7 -> 8: the closed 2x12 (then "British", now "Vintage") inserted at cab 3.
static void migrateFromLayout7 (XmlElement& xml)
{
    remapParams (xml, [] (int v) { return v; },
                      [] (int v) { return v >= 3 ? v + 1 : v; });
}

// Layout 8 -> 9: four guitar amps added before NAM Capture (amp 14 -> 18); their cabinets
// inserted: two 1x12s after the 1x12 open back, two 4x12s after the vintage 4x12.
static void migrateFromLayout8 (XmlElement& xml)
{
    remapParams (xml, [] (int v) { return v >= 14 ? v + 4 : v; },
                      [] (int v) { return v == 0 ? 0 : v <= 5 ? v + 2 : v + 4; });
}

// Layout 9 -> 10: Brown 100 added before NAM Capture (amp 18 -> 19).
static void migrateFromLayout9 (XmlElement& xml)
{
    remapParams (xml, [] (int v) { return v >= 18 ? v + 1 : v; },
                      [] (int v) { return v; });
}

void SkunkProcessor::applyStateXml (const XmlElement& xmlIn, bool keepBypass)
{
    ++stateLoads;
    const float bypassNow = pBypass->load();
    XmlElement xml (xmlIn);
    const int layout = xml.getIntAttribute ("layout", 1);
    if (layout < 2) migrateFromLayout1 (xml);
    if (layout < 3) migrateFromLayout2 (xml);
    if (layout < 4) migrateFromLayout3 (xml);
    if (layout < 5) migrateFromLayout4 (xml);
    if (layout < 6) migrateFromLayout5 (xml);
    if (layout < 7) migrateFromLayout6 (xml);
    if (layout < 8) migrateFromLayout7 (xml);
    if (layout < 9) migrateFromLayout8 (xml);
    if (layout < 10) migrateFromLayout9 (xml);

    // Parameters added after the state was saved (e.g. mic placement) get their
    // defaults, not whatever value is currently set.
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (p))
        {
            bool found = false;
            for (auto* e : xml.getChildIterator())
                if (e->getStringAttribute ("id") == rp->getParameterID()) { found = true; break; }
            if (! found)
            {
                auto* e = xml.createNewChildElement ("PARAM");
                e->setAttribute ("id", rp->getParameterID());
                e->setAttribute ("value", rp->convertFrom0to1 (rp->getDefaultValue()));
            }
        }
    apvts.replaceState (ValueTree::fromXml (xml));
    apvts.state.setProperty ("layout", kStateLayout, nullptr);
    if (keepBypass)
        if (auto* b = apvts.getParameter ("bypass")) b->setValueNotifyingHost (bypassNow > 0.5f ? 1.0f : 0.0f);

    {   // NAM capture saved with the state: reload it (keep the saved cabinet choice).
        // A session's embedded copy wins, so it sounds the same even if the file changed or is gone.
        const String path = apvts.state.getProperty ("namPath").toString();
        const File nf (path);
        bool done = false;
        if (hasPendingNam && path.isNotEmpty())
            done = (pendingNam == namJson && path == loadedNamPath) || loadNamFromText (pendingNam, nf, false).isEmpty();
        if (! done)
        {
            if (nf.existsAsFile() && nf.getFullPathName() != loadedNamPath)
            {
                if (loadNamModel (nf, false).isEmpty()) loadedNamPath = nf.getFullPathName();
            }
            else if (! nf.existsAsFile() && path.isNotEmpty())
                namName = nf.getFileNameWithoutExtension() + " (missing)";
        }
        hasPendingNam = false;
        pendingNam.clear();
    }
    {
        const String irPath = apvts.state.getProperty ("irPath").toString();
        const File ir (irPath);
        bool done = false;
        if (hasPendingIr && irPath.isNotEmpty())
            done = loadImpulseResponseData (pendingIr, ir, false);
        if (! done && ir.existsAsFile())
        {
            const auto cabChoice = apvts.getRawParameterValue ("cab")->load();
            loadImpulseResponse (ir);
            if (auto* prm = apvts.getParameter ("cab")) // keep the saved cabinet choice
                prm->setValueNotifyingHost (prm->convertTo0to1 (cabChoice));
        }
        else if (! done)
        {
            irLoaded.store (false); // missing IR file: "Custom IR" falls back to the built-in 4x12
            irFile = File();
            irName.clear();
            irData.reset();
        }
        hasPendingIr = false;
        pendingIr.reset();
    }
}

bool SkunkProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return in == AudioChannelSet::mono() || in == AudioChannelSet::stereo();
}

int SkunkProcessor::loadQuality()
{
    auto xml = parseXML (getDataFolder().getChildFile ("Settings.xml"));
    return xml != nullptr ? jlimit (1, 2, xml->getIntAttribute ("quality", 2)) : 2;
}

void SkunkProcessor::saveQuality (int log2)
{
    const auto f = getDataFolder().getChildFile ("Settings.xml");
    auto xml = parseXML (f);
    if (xml == nullptr) xml = std::make_unique<XmlElement> ("SkunkSettings");
    xml->setAttribute ("quality", jlimit (1, 2, log2));
    xml->writeTo (f);
}

void SkunkProcessor::setQuality (int log2, bool persist)
{
    log2 = jlimit (1, 2, log2);
    if (persist) saveQuality (log2);
    if (log2 == osFactorLog2) return;
    suspendProcessing (true);          // waits for the block in progress to finish
    osFactorLog2 = log2;
    if (lastBlockSize > 0) prepareToPlay (hostRate, lastBlockSize);
    suspendProcessing (false);
}

void SkunkProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    lastBlockSize = samplesPerBlock;
    maxChunk = jmax (32, samplesPerBlock);
    // Two channels: mono amps fill both identically, stereo amps (e.g. the
    // Crystal 120's chorus) produce a real left/right pair.
    oversampler = std::make_unique<dsp::Oversampling<float>> (
        2, osFactorLog2, dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampler->initProcessing ((size_t) maxChunk);
    setLatencySamples (roundToInt (oversampler->getLatencyInSamples()));

    hostRate = sampleRate;
    osRate = sampleRate * (1 << osFactorLog2);
    const int osMax = maxChunk << osFactorLog2;
    for (auto& s : slots) s.model->prepare (osRate, osMax);
    for (auto& m : modelsR) m->prepare (osRate, osMax);
    resetNamGuard();   // new buffer size / rate: give the capture another try
    pushPedals();
    board.prepare (osRate);
    boardR.prepare (osRate);

    workBuf.setSize (2, maxChunk);
    fadeBuf.setSize (2, osMax);

    gate.prepare (sampleRate);
    gateR.prepare (sampleRate);
    dualWasOn = false;
    for (auto* c : { &cabL, &cabR }) c->prepare (sampleRate);
    for (auto* m : { &micAL, &micAR, &micBL, &micBR }) m->prepare (sampleRate);
    micBlendNow = pMicBlend->load() * 0.01f;
    micTargets (micBlendNow, micGainNow);
    if (pMicOn[0]->load() < 0.5f && pMicOn[1]->load() < 0.5f) { micGainNow[0] = micGainNow[1] = 1.0f; micGainNow[2] = micGainNow[3] = 0.0f; }
    limiter.prepare (sampleRate);
    limiter.set (-3.0f, 0.0f, 20.0f, 0.002f, 0.1f);
    inGain.reset (sampleRate, 0.02);
    outGain.reset (sampleRate, 0.02);
    inGain.setCurrentAndTargetValue (Decibels::decibelsToGain (effectiveInputDb()));
    agWinLen = jmax (1, roundToInt (sampleRate * 0.01));
    outGain.setCurrentAndTargetValue (Decibels::decibelsToGain (pOut->load()));

    current = jlimit (0, (int) slots.size() - 1, (int) pAmp->load());
    previous = -1;
    fadeLen = (int) (0.03 * osRate);

    convolution.prepare ({ sampleRate, (uint32) maxChunk, 2 });
    for (int t = 0; t < (int) cabConv.size(); ++t)
    {
        if (cabConv[(size_t) t] == nullptr) cabConv[(size_t) t] = std::make_unique<dsp::Convolution> (dsp::Convolution::NonUniform { 256 });
        const auto ir = amp::makeCabinetIR (t, sampleRate);
        if (t == amp::Cab::Closed4x12)
        {   // loaded IRs are level-matched to the built-in 4x12 (JUCE normalises IR energy to 0.125)
            double e = 0; for (auto v : ir) e += (double) v * v;
            irGain = (float) std::sqrt (e) / 0.125f;
        }
        AudioBuffer<float> b (1, (int) ir.size());
        b.copyFrom (0, 0, ir.data(), (int) ir.size());
        // load before prepare: prepare makes sure it is active from the first block
        cabConv[(size_t) t]->loadImpulseResponse (std::move (b), sampleRate, dsp::Convolution::Stereo::no,
                                                  dsp::Convolution::Trim::no, dsp::Convolution::Normalise::no);
        cabConv[(size_t) t]->prepare ({ sampleRate, (uint32) maxChunk, 2 });
    }
    cabScratch.setSize (2, maxChunk);
    roomBuf.setSize (2, maxChunk);
    updateRoomIR (true);   // load before prepare, as for the cabinets
    roomConv.prepare ({ sampleRate, (uint32) maxChunk, 2 });
    roomGain.reset (sampleRate, 0.05);
    roomGain.setCurrentAndTargetValue (0.0f);
    roomActive = false;
    speakerL.prepare (sampleRate); speakerR.prepare (sampleRate);
    activeCabIR = prevCabIR = -1;
    cabFadeLeft = 0;
    cabFadeLen = jmax (1, (int) (0.02 * sampleRate));
    cabUsed = -1; dipState = 0; dipGain = 1.0f;
    dipLen = jmax (1, (int) (0.005 * sampleRate));

    bypassMix.reset (sampleRate, 0.02);
    bypassMix.setCurrentAndTargetValue (pBypass->load() > 0.5f ? 1.0f : 0.0f);
    dryBuf.setSize (2, maxChunk);
    dryDelay.assign ((size_t) jmax (1, getLatencySamples()), 0.0f);
    dryDelayR.assign (dryDelay.size(), 0.0f);
    dryPos = 0;

    tunerDecim = jmax (1, roundToInt (sampleRate / 24000.0));
    tunerRate.store (sampleRate / tunerDecim);
    tunerCount = 0; tunerAcc = 0.0f;
}

bool SkunkProcessor::loadImpulseResponse (const File& file)
{
    if (! file.existsAsFile()) return false;
    MemoryBlock data;
    if (! file.loadFileAsData (data)) return false;
    return loadImpulseResponseData (data, file, true);
}

bool SkunkProcessor::loadImpulseResponseData (const MemoryBlock& data, const File& source, bool selectCab)
{
    if (data.isEmpty()) return false;
    // Decode here and hand JUCE the samples (its from-memory loader keeps only a pointer to the data).
    AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (std::make_unique<MemoryInputStream> (data, false)));
    if (r == nullptr || r->lengthInSamples <= 0 || r->lengthInSamples > (int64) 1 << 24 || r->sampleRate <= 0.0) return false;
    AudioBuffer<float> ir (jlimit (1, 2, (int) r->numChannels), (int) r->lengthInSamples);
    if (! r->read (&ir, 0, ir.getNumSamples(), 0, true, ir.getNumChannels() > 1)) return false;
    convolution.loadImpulseResponse (std::move (ir), r->sampleRate, dsp::Convolution::Stereo::no, dsp::Convolution::Trim::yes,
                                     dsp::Convolution::Normalise::yes);
    irData = data;
    irFile = source;
    irName = source.getFileNameWithoutExtension();
    irLoaded.store (true);
    apvts.state.setProperty ("irPath", source.getFullPathName(), nullptr);
    if (selectCab)
        if (auto* p = apvts.getParameter ("cab"))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 ((float) amp::Cab::CustomIR));
            p->endChangeGesture();
        }
    return true;
}

void SkunkProcessor::resetNamGuard()
{
    namLoadAvg = 0.0;
    namLoadBlocks = 0;
    namLateRun = 0;
    namPausedSamples = namStableSamples = 0;
    namRetrySeconds = kNamFirstRetry;
    namRetried = false;
    namPaused.store (false);
   #if SKUNK_WITH_NAM
    if (auto* nam = dynamic_cast<amp::NamModel*> (findAmp ("nam"))) nam->setPaused (false);
    if (auto* namR = namRight()) namR->setPaused (false);
   #endif
}

// Measures how much of each block's time the audio thread uses while a capture runs. If it
// stays near or above 100% the host's driver is being starved (on some interfaces the driver
// then drops out entirely), so the capture is paused. It tries again on its own after 2 s
// (a momentary stall of the computer is not a reason to stay off); every pause that follows
// a retry at once doubles the wait, up to 30 s, so a real overload only costs a few blocks
// now and then. A new buffer size, sample rate or model starts over.
void SkunkProcessor::updateNamGuard (int64 startTicks, int numSamples)
{
   #if SKUNK_WITH_NAM
    auto* nam = dynamic_cast<amp::NamModel*> (slots[(size_t) current].model.get());
    const double sr = hostRate;
    if (nam == nullptr || ! nam->hasModel() || sr <= 0.0 || numSamples <= 0)
    {
        namLoadAvg = 0.0;
        namLoadBlocks = 0;
        namLateRun = 0;
        return;
    }
    if (namPaused.load())
    {
        namLoadAvg = 0.0;
        namLoadBlocks = 0;
        namLateRun = 0;
        namPausedSamples += numSamples;
        if ((double) namPausedSamples >= namRetrySeconds * sr)
        {   // try again
            namPausedSamples = namStableSamples = 0;
            namRetried = true;
            namPaused.store (false);
            nam->setPaused (false);
            if (auto* namR = namRight()) namR->setPaused (false);
        }
        return;
    }
    const double used = Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - startTicks);
    const double load = jmin (1.5, used * sr / numSamples + namGuardExtraLoad.load());   // capped: one late block (preemption) is not an overload
    // Two ways to trip: a few late blocks in a row (some drivers, e.g. Avid HD, drop the device
    // after only a handful), or a sustained load just under the limit. A single late block (the OS
    // preempting the audio thread) resets the run and is absorbed by the average.
    namLateRun = load > 0.95 ? namLateRun + 1 : 0;
    namLoadAvg += 0.1 * (load - namLoadAvg);
    if (namLateRun >= 3 || (++namLoadBlocks > 32 && namLoadAvg > 0.9))
    {
        // tripped again soon after a retry: wait longer next time; otherwise the short wait
        namRetrySeconds = namRetried ? jmin (kNamMaxRetry, namRetrySeconds * 2.0) : kNamFirstRetry;
        namPausedSamples = 0;
        namPaused.store (true);
        nam->setPaused (true);
        if (auto* namR = namRight()) namR->setPaused (true);
        return;
    }
    namStableSamples += numSamples;
    if (namRetried && (double) namStableSamples >= kNamStableSeconds * sr) namRetried = false;   // the retry held
   #else
    ignoreUnused (startTicks, numSamples);
   #endif
}

#if SKUNK_WITH_NAM
amp::NamModel* SkunkProcessor::namRight() const
{
    for (auto& m : modelsR) if (m->id() == "nam") return dynamic_cast<amp::NamModel*> (m.get());
    return nullptr;
}
#endif

bool SkunkProcessor::isNamShared() const
{
   #if SKUNK_WITH_NAM
    if (auto* namR = namRight()) return dualWasOn && namR->isFollowing();
   #endif
    return false;
}

amp::AmpModel* SkunkProcessor::findAmp (const String& id) const
{
    for (auto& s : slots) if (String (s.model->id()) == id) return s.model.get();
    return nullptr;
}

bool SkunkProcessor::hasNamSupport() const
{
   #if SKUNK_WITH_NAM
    return true;
   #else
    return false;
   #endif
}

String SkunkProcessor::loadNamModel (const File& file, bool chooseCabinet)
{
    if (! file.existsAsFile()) return "File not found: " + file.getFullPathName();
    return loadNamFromText (file.loadFileAsString(), file, chooseCabinet);
}

String SkunkProcessor::loadNamFromText (const String& text, const File& source, bool chooseCabinet)
{
   #if SKUNK_WITH_NAM
    auto* namAmp = dynamic_cast<amp::NamModel*> (findAmp ("nam"));
    if (namAmp == nullptr) return "NAM is not available in this build.";
    try
    {
        const auto j = nlohmann::json::parse (text.toStdString(), nullptr, false);
        if (j.is_discarded() || ! j.is_object()) return "Could not read this model.";
        auto dsp = nam::get_dsp (j);
        if (dsp == nullptr) return "Could not read this model.";
        double rate = dsp->GetExpectedSampleRate();
        if (rate < 8000.0 || rate > 96000.0) rate = 48000.0;
        dsp->ResetAndPrewarm (rate, amp::NamModel::kMaxModelBlock);
        const double loudness = dsp->HasLoudness() ? dsp->GetLoudness() : std::numeric_limits<double>::quiet_NaN();

        // capture with or without a cabinet? (metadata "gear_type": amp, amp_cab, pedal, ...)
        String gear;
        if (j.contains ("metadata") && j["metadata"].is_object()
            && j["metadata"].contains ("gear_type") && j["metadata"]["gear_type"].is_string())
            gear = String (j["metadata"]["gear_type"].get<std::string>());

        auto* namR = namRight();   // Dual Mono's right side needs its own instance
        if (auto dspR = namR != nullptr ? nam::get_dsp (j) : nullptr)
        {
            dspR->ResetAndPrewarm (rate, amp::NamModel::kMaxModelBlock);
            amp::NamModel::setModelPair (*namAmp, *namR, std::move (dsp), std::move (dspR), loudness);
            namR->setPaused (false);
        }
        else
            namAmp->setModel (std::move (dsp), loudness);
        namPaused.store (false);   // give it another try (the audio thread resets its own averages)
        namAmp->setPaused (false);
        namName = source.getFileNameWithoutExtension();
        loadedNamPath = source.getFullPathName();
        namJson = text;
        apvts.state.setProperty ("namPath", source.getFullPathName(), nullptr);

        if (chooseCabinet && gear.isNotEmpty())
            if (auto* cab = apvts.getParameter ("cab"))
                if ((int) apvts.getRawParameterValue ("cab")->load() != amp::Cab::CustomIR)
                {
                    const int want = gear.containsIgnoreCase ("cab") ? amp::Cab::LineOut : amp::Cab::Closed4x12;
                    cab->beginChangeGesture();
                    cab->setValueNotifyingHost (cab->convertTo0to1 ((float) want));
                    cab->endChangeGesture();
                }
        return {};
    }
    catch (const std::exception& e)
    {
        return "Could not load this model: " + String (e.what());
    }
   #else
    ignoreUnused (text, source, chooseCabinet);
    return "NAM is not available in this build.";
   #endif
}

void SkunkProcessor::readTunerSamples (float* dest, int n) const
{
    n = jmin (n, tunerBufferSize);
    const int w = tunerWrite.load (std::memory_order_acquire);
    for (int i = 0; i < n; ++i)
        dest[i] = tunerBuf[(size_t) ((w - n + i + tunerBufferSize) % tunerBufferSize)].load (std::memory_order_relaxed);
}

void SkunkProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const auto startTicks = Time::getHighResolutionTicks();
    const int n = buffer.getNumSamples();
    const int nIn = getTotalNumInputChannels(), nOut = getTotalNumOutputChannels();

    inGain.setTargetValue (Decibels::decibelsToGain (effectiveInputDb()));
    outGain.setTargetValue (Decibels::decibelsToGain (pOut->load()));
    gate.setThresholdDb (pGate->load());
    gateR.setThresholdDb (pGate->load());
    const bool dual = pDual->load() > 0.5f && nIn >= 2;
    if (dual && ! dualWasOn)
    {   // the right side starts fresh
        gateR.reset();
        boardR.reset();
        for (auto& m : modelsR) m->reset();
    }
    dualWasOn = dual;

    float peakIn = 0.0f, peakOut = 0.0f;
    bool clippedIn = false, clippedOut = false;
    if (agRestart.exchange (false)) { agCount = 0; agWindows = 0; agWinPos = 0; agWinPeak = 0.0f; }
    const bool learning = agState.load() == agLearning;
    for (int start = 0; start < n;)
    {
        // short chunks while the output dips for a change to or from Line Out / Custom IR
        // (see processChunk), so the dip is 5 ms down and 5 ms up whatever the block size
        const int len = jmin (cabDipNeeded() ? 64 : maxChunk, n - start);
        float* L = workBuf.getWritePointer (0);
        float* R = workBuf.getWritePointer (1);

        // Sum to mono, or keep left and right apart (Dual Mono).
        for (int i = 0; i < len; ++i)
        {
            float mono;
            if (dual)
            {
                const float a = buffer.getReadPointer (0)[start + i], b = buffer.getReadPointer (1)[start + i];
                clippedIn |= std::abs (a) >= kClipLevel || std::abs (b) >= kClipLevel;
                L[i] = a; R[i] = b;
                mono = 0.5f * (a + b);
                peakIn = jmax (peakIn, std::abs (a), std::abs (b));
            }
            else
            {
                float sum = 0.0f;
                for (int c = 0; c < nIn; ++c)
                {
                    const float v = buffer.getReadPointer (c)[start + i];
                    clippedIn |= std::abs (v) >= kClipLevel;
                    sum += v;
                }
                L[i] = mono = nIn > 0 ? sum / (float) nIn : 0.0f;
                peakIn = jmax (peakIn, std::abs (L[i]));
            }
            const float level = dual ? jmax (std::abs (L[i]), std::abs (R[i])) : std::abs (mono);

            if (learning)
            {
                agWinPeak = jmax (agWinPeak, level);
                if (++agWinPos >= agWinLen) { autoGainWindow (agWinPeak); agWinPos = 0; agWinPeak = 0.0f; }
            }

            // tuner feed: raw input, decimated to ~24 kHz
            tunerAcc += mono;
            if (++tunerCount >= tunerDecim)
            {
                const int w = tunerWrite.load (std::memory_order_relaxed);
                tunerBuf[(size_t) w].store (tunerAcc / (float) tunerDecim, std::memory_order_relaxed);
                tunerWrite.store ((w + 1) % tunerBufferSize, std::memory_order_release);
                tunerAcc = 0.0f; tunerCount = 0;
            }
        }

        float* dry = dryBuf.getWritePointer (0);
        float* dryR = dryBuf.getWritePointer (1);
        FloatVectorOperations::copy (dry, L, len);
        FloatVectorOperations::copy (dryR, dual ? R : L, len);

        processChunk (L, R, len, dual);

        // Bypass: crossfade to the dry input, delayed to line up with the wet path.
        bypassMix.setTargetValue (pBypass->load() > 0.5f ? 1.0f : 0.0f);
        const bool delayDry = getLatencySamples() > 0;
        for (int i = 0; i < len; ++i)
        {
            float d = dry[i], dr = dryR[i];
            if (delayDry)
            {
                const float delayed = dryDelay[(size_t) dryPos], delayedR = dryDelayR[(size_t) dryPos];
                dryDelay[(size_t) dryPos] = d;
                dryDelayR[(size_t) dryPos] = dr;
                dryPos = (dryPos + 1) % (int) dryDelay.size();
                d = delayed; dr = delayedR;
            }
            const float b = bypassMix.getNextValue();
            if (b > 0.0f)
            {
                L[i] = L[i] * (1.0f - b) + d * b;
                R[i] = R[i] * (1.0f - b) + dr * b;
            }
        }

        for (int i = 0; i < len; ++i)
        {
            const float pk = jmax (std::abs (L[i]), std::abs (R[i]));
            peakOut = jmax (peakOut, pk);
            clippedOut |= pk >= kClipLevel;
        }
        if (nOut >= 2)
        {
            FloatVectorOperations::copy (buffer.getWritePointer (0) + start, L, len);
            FloatVectorOperations::copy (buffer.getWritePointer (1) + start, R, len);
        }
        else if (nOut == 1)
        {
            float* o = buffer.getWritePointer (0) + start;
            for (int i = 0; i < len; ++i) o[i] = 0.5f * (L[i] + R[i]);
        }
        start += len;
    }
    if (tunerMute.load()) buffer.clear();
    meterIn.store (jmax (peakIn, meterIn.load() * 0.8f));
    meterOut.store (jmax (peakOut, meterOut.load() * 0.8f));
    if (clippedIn)  clipIn.store (true);
    if (clippedOut) clipOut.store (true);
    updateNamGuard (startTicks, n);
    if (hostRate > 0.0 && n > 0)
    {   // CPU meter: this instance's processing time as a share of the block's real time, smoothed
        const double used = Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - startTicks);
        cpuLoadAvg += 0.05 * (used * hostRate / n - cpuLoadAvg);
        cpuLoad.store ((float) cpuLoadAvg);
    }
}

// Each mic's gain into the left and right outputs: its share of the blend, on / off, polarity,
// and pan as a balance (centre = both sides at full level, so the centred default is exactly
// the old mono sound; turning right turns its left side down).
void SkunkProcessor::micTargets (float blend, float* out) const
{
    for (int m = 0; m < 2; ++m)
    {
        const float share = m == 0 ? 1.0f - blend : blend;
        const float w = share * (pMicOn[m]->load() >= 0.5f ? 1.0f : 0.0f) * (pMicPhase[m]->load() >= 0.5f ? -1.0f : 1.0f);
        const float pan = jlimit (-1.0f, 1.0f, pMicPan[m]->load() * 0.01f);
        out[m * 2]     = w * (pan > 0.0f ? 1.0f - pan : 1.0f);
        out[m * 2 + 1] = w * (pan < 0.0f ? 1.0f + pan : 1.0f);
    }
    // Keep each side's level when the mics are split apart: with A on the left and B on the
    // right at a 50 / 50 blend each side would only get half of its mic. Each side is brought
    // back up by its missing share, at most 6 dB (so the blend still sets how loud a mic is,
    // and switching one mic off lets the other play at full level). Centred: unchanged.
    for (int ch = 0; ch < 2; ++ch)
    {
        const float tot = std::abs (out[ch]) + std::abs (out[2 + ch]);
        if (tot > 1.0e-6f && tot < 1.0f)
        {
            const float k = std::min (2.0f, 1.0f / tot);
            out[ch] *= k; out[2 + ch] *= k;
        }
    }
}

void SkunkProcessor::processChunk (float* L, float* R, int len, bool dual)
{
    float gMin = 1.0f;
    for (int i = 0; i < len; ++i)
    {
        const float g = inGain.getNextValue();
        L[i] = gate.process (L[i] * g);
        gMin = jmin (gMin, gate.getGain());
        if (dual)
        {
            R[i] = gateR.process (R[i] * g);
            gMin = jmin (gMin, gateR.getGain());
        }
    }
    gateState.store (gate.isEnabled() ? gMin : -1.0f);
    if (! dual) FloatVectorOperations::copy (R, L, len);

    // Amp selection with a 30 ms crossfade between models.
    const int sel = jlimit (0, (int) slots.size() - 1, (int) pAmp->load());
    if (sel != current)
    {
        previous = current; current = sel; fadePos = 0;
        slots[(size_t) current].model->reset();
        modelsR[(size_t) current]->reset();
    }
    auto push = [] (Slot& s) { for (size_t i = 0; i < s.values.size(); ++i) s.model->setParam ((int) i, s.values[i]->load()); };
    // The cabinet: from one speaker cabinet to another the change happens at once (the amps'
    // speakers glide, the cabinet IRs crossfade). To or from Line Out or a loaded IR the sound
    // changes in kind: the output dips for 5 ms on the old cabinet and comes back up on the new
    // one (see below), instead of jumping.
    const int cabWant = wantedCab();
    if (cabUsed < 0) cabUsed = cabWant;
    if (cabWant != cabUsed && dipState == 0)
    {
        if (amp::cabHasIR (cabWant) && amp::cabHasIR (cabUsed)) cabUsed = cabWant;
        else dipState = 1;   // down first
    }
    {   // the speaker the amps play into (the loaded IR counts as a 4x12; Line Out = none)
        const int spk = cabUsed == amp::Cab::CustomIR ? amp::Cab::Closed4x12 : cabUsed;
        for (auto& sl : slots) sl.model->setSpeaker (spk);
        for (auto& m : modelsR) m->setSpeaker (spk);
    }
    auto pushR = [this] (int idx)
    {
        auto& s = slots[(size_t) idx];
        for (size_t i = 0; i < s.values.size(); ++i) modelsR[(size_t) idx]->setParam ((int) i, s.values[i]->load());
    };
    // Dual Mono: each side through its own copy of the amp (stereo amps run as mono there).
    auto run = [this, dual] (int idx, float* l, float* r, int num)
    {
        auto& s = slots[(size_t) idx];
       #if SKUNK_WITH_NAM
        if (dual)
            if (auto* namL = dynamic_cast<amp::NamModel*> (s.model.get()))
                if (auto* namR = dynamic_cast<amp::NamModel*> (modelsR[(size_t) idx].get()))
                {   // one capture serves both sides while they carry the same signal
                    amp::NamModel::processPair (*namL, *namR, l, r, num);
                    return;
                }
       #endif
        if (dual) { s.model->process (l, num); modelsR[(size_t) idx]->process (r, num); }
        else if (s.model->isStereo()) s.model->processStereo (l, r, num);
        else { s.model->process (l, num); FloatVectorOperations::copy (r, l, num); }
    };

    float* chans[] = { L, R };
    dsp::AudioBlock<float> block (chans, 2, (size_t) len);
    auto up = oversampler->processSamplesUp (block);
    float* uL = up.getChannelPointer (0);
    float* uR = up.getChannelPointer (1);
    const int un = (int) up.getNumSamples();

    // Stomp boxes: mono, in front of the amp (both channels are still the same here).
    pushPedals();
    if (dual)
    {
        if (! board.idle())  board.process (uL, un);
        if (! boardR.idle()) boardR.process (uR, un);
    }
    else if (! board.idle())
    {
        board.process (uL, un);
        FloatVectorOperations::copy (uR, uL, un);
    }
    for (int i = 0; i < amp::PedalBoard::kSlots; ++i)
    {
        slotGr[i].store (board.slot[i].gainReductionDb(), std::memory_order_relaxed);
        slotOut[i].store (board.slot[i].outputRmsDb(), std::memory_order_relaxed);
    }

    auto& cur = slots[(size_t) current];
    push (cur);
    if (dual) pushR (current);
    if (previous >= 0)
    {
        auto& prev = slots[(size_t) previous];
        push (prev);
        if (dual) pushR (previous);
        float* fL = fadeBuf.getWritePointer (0);
        float* fR = fadeBuf.getWritePointer (1);
        FloatVectorOperations::copy (fL, uL, un);
        FloatVectorOperations::copy (fR, uR, un);
        run (previous, fL, fR, un);
        run (current, uL, uR, un);
        for (int i = 0; i < un; ++i)
        {
            const float g = jmin (1.0f, (float) fadePos++ / (float) fadeLen);
            uL[i] = uL[i] * g + fL[i] * (1.0f - g);
            uR[i] = uR[i] * g + fR[i] * (1.0f - g);
        }
        if (fadePos >= fadeLen) previous = -1;
    }
    else
    {
        run (current, uL, uR, un);
    }

    oversampler->processSamplesDown (block);

    // Cabinet: built-in voicing, or the loaded IR when "Custom IR" is chosen (cabUsed, above).
    const int cabType = cabUsed;
    const bool useIR = cabType == amp::Cab::CustomIR;
    cabL.setType (cabType);
    cabR.setType (cabType);

    // The power amp's output follows the speaker's impedance (resonance thump, treble rise).
    // Not for Line Out (no speaker), DI amps or captures (outputDamping 0).
    if (cabType != amp::Cab::LineOut)
    {
        const float damping = slots[(size_t) current].model->outputDamping();
        // amps that drive the speaker's impedance themselves (before their power tubes) skip this
        const bool inside = slots[(size_t) current].model->drivesSpeakerLoad();
        if (! inside && speakerL.configure (damping, cabType) && speakerR.configure (damping, cabType))
            for (int i = 0; i < len; ++i) { L[i] = speakerL.process (L[i]); R[i] = speakerR.process (R[i]); }
    }
    if (cabType == amp::Cab::LineOut && slots[(size_t) current].fullRig)
    {   // NAM capture: same level as Line Out, without its filter
        FloatVectorOperations::multiply (L, 0.5f, len);
        FloatVectorOperations::multiply (R, 0.5f, len);
    }
    else if (amp::cabHasIR (cabType))
    {
        if (cabType != activeCabIR)
        {
            prevCabIR = activeCabIR;
            activeCabIR = cabType;
            cabConv[(size_t) activeCabIR]->reset();
            cabFadeLeft = prevCabIR >= 0 ? cabFadeLen : 0;
        }
        if (cabFadeLeft > 0 && prevCabIR >= 0)
        {   // crossfade from the previous cabinet
            for (int ch = 0; ch < 2; ++ch) cabScratch.copyFrom (ch, 0, ch == 0 ? L : R, len);
            dsp::AudioBlock<float> old (cabScratch);
            auto oldBlock = old.getSubBlock (0, (size_t) len);
            dsp::ProcessContextReplacing<float> oldCtx (oldBlock);
            cabConv[(size_t) prevCabIR]->process (oldCtx);
            dsp::ProcessContextReplacing<float> ctx (block);
            cabConv[(size_t) activeCabIR]->process (ctx);
            const float* oL = cabScratch.getReadPointer (0);
            const float* oR = cabScratch.getReadPointer (1);
            for (int i = 0; i < len; ++i)
            {
                const float t = jlimit (0.0f, 1.0f, 1.0f - (float) (cabFadeLeft - i) / (float) cabFadeLen);
                L[i] = L[i] * t + oL[i] * (1.0f - t);
                R[i] = R[i] * t + oR[i] * (1.0f - t);
            }
            cabFadeLeft -= len;
            if (cabFadeLeft <= 0) prevCabIR = -1;
        }
        else
        {
            dsp::ProcessContextReplacing<float> ctx (block);
            cabConv[(size_t) activeCabIR]->process (ctx);
        }
    }
    else
    {
        activeCabIR = prevCabIR = -1;   // coming back to a speaker cab starts it fresh
        for (int i = 0; i < len; ++i) { L[i] = cabL.process (L[i]); R[i] = cabR.process (R[i]); }
    }

    // Mic placement (built-in speaker cabinets only). Skipped entirely at the
    // defaults, so the cabinet sound is exactly as before.
    {
        const int cone = amp::coneInchesForCab (cabType);
        const amp::MicSettings a { (int) pMicA[0]->load(), pMicA[1]->load(), pMicA[2]->load(), cone };
        const amp::MicSettings bset { (int) pMicB[0]->load(), pMicB[1]->load(), pMicB[2]->load(), cone };
        const float blendTarget = pMicBlend->load() * 0.01f;
        const bool speakerCab = cabType != amp::Cab::CustomIR && cabType != amp::Cab::LineOut;
        float target[4];
        micTargets (blendTarget, target);
        auto isDefault = [] (const float* g) { return g[0] == 1.0f && g[1] == 1.0f && g[2] == 0.0f && g[3] == 0.0f; };
        // both mics off: no mic at all, the cabinet as it is (no mic placement or mic colour)
        const bool noMics = pMicOn[0]->load() < 0.5f && pMicOn[1]->load() < 0.5f;
        if (noMics) { target[0] = target[1] = 1.0f; target[2] = target[3] = 0.0f; }
        if (speakerCab && ! noMics && ! (a.isReference() && isDefault (target) && isDefault (micGainNow)))
        {
            micAL.configure (a);    micAR.configure (a, false, &micAL);      // right copies the left's design
            micBL.configure (bset); micBR.configure (bset, false, &micBL);
            float step[4];
            for (int k = 0; k < 4; ++k) step[k] = (target[k] - micGainNow[k]) / (float) len;
            for (int i = 0; i < len; ++i)
            {
                const float t = (float) (i + 1);
                const float aL = micAL.process (L[i]), aR = micAR.process (R[i]);
                const float bL = micBL.process (L[i]), bR = micBR.process (R[i]);
                L[i] = aL * (micGainNow[0] + step[0] * t) + bL * (micGainNow[2] + step[2] * t);
                R[i] = aR * (micGainNow[1] + step[1] * t) + bR * (micGainNow[3] + step[3] * t);
            }
            for (int k = 0; k < 4; ++k) micGainNow[k] = target[k];
            micBlendNow = blendTarget;
        }
        else
        {
            micBlendNow = blendTarget;
            for (int k = 0; k < 4; ++k) micGainNow[k] = target[k];
            for (auto* m : { &micAL, &micAR, &micBL, &micBR }) m->reset();
        }
    }
    if (useIR)
    {
        dsp::ProcessContextReplacing<float> ctx (block);
        convolution.process (ctx);
        FloatVectorOperations::multiply (L, irGain, len);
        FloatVectorOperations::multiply (R, irGain, len);
    }
    if (dipState != 0)
    {
        const float stepDip = 1.0f / (float) dipLen;
        for (int i = 0; i < len; ++i)
        {
            dipGain = dipState == 1 ? jmax (0.0f, dipGain - stepDip) : jmin (1.0f, dipGain + stepDip);
            L[i] *= dipGain; R[i] *= dipGain;
        }
        if (dipState == 1 && dipGain <= 0.0f) { cabUsed = wantedCab(); dipState = 2; }   // silent: on to the new cabinet
        else if (dipState == 2 && dipGain >= 1.0f) dipState = 0;
    }

    {   // Room mics: the cab's sound (summed to mono) through the room's stereo IR, mixed in.
        // Nothing runs while the room is off (and has faded out).
        const bool on = pRoomOn->load() >= 0.5f && cabType != amp::Cab::LineOut;
        roomGain.setTargetValue (on ? amp::kRoomGainRef * Decibels::decibelsToGain (pRoomLevel->load()) : 0.0f);
        if (on || roomGain.isSmoothing())
        {
            float* rL = roomBuf.getWritePointer (0);
            float* rR = roomBuf.getWritePointer (1);
            for (int i = 0; i < len; ++i) rL[i] = rR[i] = 0.5f * (L[i] + R[i]);
            dsp::AudioBlock<float> rb (roomBuf);
            auto sub = rb.getSubBlock (0, (size_t) len);
            dsp::ProcessContextReplacing<float> rctx (sub);
            roomConv.process (rctx);
            for (int i = 0; i < len; ++i)
            {
                const float g = roomGain.getNextValue();
                L[i] += g * rL[i];
                R[i] += g * rR[i];
            }
            roomActive = true;
        }
        else if (roomActive)
        {
            roomConv.reset();   // switched back on later, it starts without the old tail
            roomActive = false;
        }
    }

    const bool lim = pLim->load() > 0.5f;
    for (int i = 0; i < len; ++i)
    {
        const float g = outGain.getNextValue();
        L[i] *= g; R[i] *= g;
        if (lim) limiter.processLinked (L[i], R[i]);
    }
}

static String packEmbedded (const MemoryBlock& data)
{
    MemoryOutputStream out;
    {
        GZIPCompressorOutputStream z (out, 9);
        z.write (data.getData(), data.getSize());
    }
    return out.getMemoryBlock().toBase64Encoding();
}

static bool unpackEmbedded (const String& text, MemoryBlock& result)
{
    result.reset();
    if (text.isEmpty()) return false;
    MemoryBlock packed;
    if (! packed.fromBase64Encoding (text)) return false;
    GZIPDecompressorInputStream z (new MemoryInputStream (packed, false), true);
    MemoryOutputStream out (result, false);
    out.writeFromInputStream (z, -1);
    out.flush();
    return result.getSize() > 0;
}

void SkunkProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
    {
        // Auto Gain belongs to the session (this track's guitar), not to presets.
        const int st = agState.load() == agLearning ? agPrevState.load() : agState.load();
        xml->setAttribute ("autoGain", st == agOn ? 1 : 0);
        xml->setAttribute ("autoGainDb", (double) agDb.load());

        // Embedded copies of the NAM model and custom IR (zlib + base64), so the session
        // doesn't depend on the files. Presets don't get them.
        const String namPath = apvts.state.getProperty ("namPath").toString();
        if (namPath.isNotEmpty() && namPath == loadedNamPath && namJson.isNotEmpty()
            && (size_t) namJson.getNumBytesAsUTF8() <= kMaxEmbedBytes)
            xml->setAttribute ("namEmbed", packEmbedded (MemoryBlock (namJson.toRawUTF8(), namJson.getNumBytesAsUTF8())));
        if (apvts.state.getProperty ("irPath").toString().isNotEmpty() && irLoaded.load()
            && ! irData.isEmpty() && irData.getSize() <= kMaxEmbedBytes)
            xml->setAttribute ("irEmbed", packEmbedded (irData));
        copyXmlToBinary (*xml, dest);
    }
}

void SkunkProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;

    // The standalone app tries to restore the previous run's settings right after
    // launch. SKUNK starts from the last preset instead, so skip that restore.
    if (wrapperType == wrapperType_Standalone && Time::getMillisecondCounter() - createdAt < 5000)
        return;

    if (xml->hasAttribute ("autoGain"))
    {
        agDb = jlimit (-24.0f, 24.0f, (float) xml->getDoubleAttribute ("autoGainDb", 0.0));
        agState = xml->getIntAttribute ("autoGain") != 0 ? agOn : agOff;
    }
    xml->removeAttribute ("autoGain");      // keep them out of apvts.state (and so out of presets)
    xml->removeAttribute ("autoGainDb");

    {   // embedded NAM model / IR: handed to applyStateXml, never stored in apvts.state
        MemoryBlock nam, ir;
        hasPendingNam = unpackEmbedded (xml->getStringAttribute ("namEmbed"), nam) && ! nam.isEmpty();
        pendingNam = hasPendingNam ? String::fromUTF8 ((const char*) nam.getData(), (int) nam.getSize()) : String();
        hasPendingIr = unpackEmbedded (xml->getStringAttribute ("irEmbed"), ir) && ! ir.isEmpty();
        pendingIr = hasPendingIr ? ir : MemoryBlock();
        xml->removeAttribute ("namEmbed");
        xml->removeAttribute ("irEmbed");
    }
    applyStateXml (*xml, false);
}

// ---- Auto Gain ----
float SkunkProcessor::effectiveInputDb() const
{
    const int st = agState.load();
    const bool on = st == agOn || (st == agLearning && agPrevState.load() == agOn); // keep the old gain while re-learning
    return pIn->load() + (on ? agDb.load() : 0.0f);
}

void SkunkProcessor::startAutoGainLearn()
{
    if (agState.load() != agLearning) agPrevState = agState.load();
    agFailed = false;
    agProgress = 0.0f;
    agRestart = true;
    agState = agLearning;
}

void SkunkProcessor::cancelAutoGainLearn()
{
    if (agState.load() == agLearning) agState = agPrevState.load();
    agProgress = 0.0f;
}

void SkunkProcessor::setAutoGainOff()
{
    agState = agOff;
    agProgress = 0.0f;
    saveAutoGainDefault (false, agDb.load());
}

// One 10 ms window of input (before any gain). Windows with playing in them count; after
// 3 s of playing (or 15 s in all) the gain is set from the 95th percentile of the window
// peaks, i.e. the player's strong attacks, not a single stray spike.
void SkunkProcessor::autoGainWindow (float windowPeak)
{
    constexpr float kPlaying = 0.002f;           // about -54 dBFS
    constexpr int kWanted = 300, kMinimum = 100, kTimeout = 1500;
    if (agState.load() != agLearning) return;   // finished earlier in this block
    ++agWindows;
    if (windowPeak > kPlaying && agCount < (int) agPeaks.size()) agPeaks[(size_t) agCount++] = windowPeak;
    agProgress.store (jmin (1.0f, (float) agCount / (float) kWanted), std::memory_order_relaxed);
    if (agCount < kWanted && agWindows < kTimeout) return;

    if (agCount < kMinimum)
    {
        agFailed = true;
        agState = agPrevState.load();
        agProgress = 0.0f;
        return;
    }
    const auto k = (size_t) jlimit (0, agCount - 1, (int) std::floor (0.95 * (agCount - 1)));
    std::nth_element (agPeaks.begin(), agPeaks.begin() + (long) k, agPeaks.begin() + agCount);
    const float peakDb = Decibels::gainToDecibels (agPeaks[k]);
    agDb = jlimit (-24.0f, 24.0f, std::round ((kAutoGainTargetDb - peakDb) * 10.0f) / 10.0f);
    agState = agOn;
    agProgress = 1.0f;
    triggerAsyncUpdate();
}

void SkunkProcessor::handleAsyncUpdate()
{
    saveAutoGainDefault (agState.load() == agOn, agDb.load());
}

void SkunkProcessor::loadAutoGainDefault (bool& on, float& db)
{
    auto xml = parseXML (getDataFolder().getChildFile ("Settings.xml"));
    on = xml != nullptr && xml->getIntAttribute ("autoGain", 0) != 0;
    db = xml != nullptr ? jlimit (-24.0f, 24.0f, (float) xml->getDoubleAttribute ("autoGainDb", 0.0)) : 0.0f;
}

void SkunkProcessor::saveAutoGainDefault (bool on, float db)
{
    const auto f = getDataFolder().getChildFile ("Settings.xml");
    auto xml = parseXML (f);
    if (xml == nullptr) xml = std::make_unique<XmlElement> ("SkunkSettings");
    xml->setAttribute ("autoGain", on ? 1 : 0);
    xml->setAttribute ("autoGainDb", (double) db);
    xml->writeTo (f);
}

AudioProcessorEditor* SkunkProcessor::createEditor() { return new SkunkEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SkunkProcessor(); }

//==============================================================================
int SkunkProcessor::getRoomCab() const
{
    const int sel = (int) pCab->load();
    return sel == amp::Cab::CustomIR || sel == amp::Cab::LineOut ? amp::Cab::Closed4x12 : sel;
}

// Builds the room IR for the current room, positions and cab, and hands it to the convolver
// (which crossfades to it). Message thread only.
void SkunkProcessor::updateRoomIR (bool force)
{
    if (hostRate <= 0.0) return;
    const auto& rooms = amp::roomTypes();
    const int type = jlimit (0, (int) rooms.size() - 1, (int) pRoomType->load());
    const int cab = getRoomCab();
    float pos[4];
    for (int i = 0; i < 4; ++i) pos[i] = jlimit (0.0f, 1.0f, pRoomPos[i]->load());
    const String key = String (type) + "|" + String (cab) + "|" + String (hostRate) + "|"
                     + String (pos[0], 3) + "|" + String (pos[1], 3) + "|" + String (pos[2], 3) + "|" + String (pos[3], 3);
    if (! force && key == roomKey) return;
    roomKey = key;

    const auto& room = rooms[(size_t) type];
    const auto rad = amp::cabRadiationFor (cab);
    const auto p = amp::placementFromNormalised (room, rad, pos);
    const auto ir = amp::makeRoomIR (room, p, cab, hostRate);
    AudioBuffer<float> b (2, (int) ir.left.size());
    b.copyFrom (0, 0, ir.left.data(), (int) ir.left.size());
    b.copyFrom (1, 0, ir.right.data(), (int) ir.right.size());
    roomConv.loadImpulseResponse (std::move (b), hostRate, dsp::Convolution::Stereo::yes,
                                  dsp::Convolution::Trim::no, dsp::Convolution::Normalise::no);
    roomTail.store ((float) ir.left.size() / (float) hostRate);
}

void SkunkProcessor::timerCallback()
{
    // only while the room is in use: nothing to build for a room nobody hears
    if (pRoomOn->load() >= 0.5f) updateRoomIR (false);
}

// The cabinet the parameters ask for (a "Custom IR" with no IR loaded plays the 4x12).
int SkunkProcessor::wantedCab() const
{
    const int cabSel = (int) pCab->load();
    if (cabSel == amp::Cab::CustomIR) return irLoaded.load() ? amp::Cab::CustomIR : amp::Cab::Closed4x12;
    return cabSel;
}

bool SkunkProcessor::cabDipNeeded() const
{
    if (dipState != 0) return true;
    const int want = wantedCab();
    return cabUsed >= 0 && want != cabUsed && ! (amp::cabHasIR (want) && amp::cabHasIR (cabUsed));
}
