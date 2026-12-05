#include "MidiControl.h"
#include "PluginProcessor.h"
#include "Lang.h"

using namespace juce;

String MidiControl::actionName (int a)
{
    switch (a)
    {
        case PresetNext: return skunk::tr ("Next preset");
        case PresetPrev: return skunk::tr ("Previous preset");
        case Slot1:      return skunk::trf ("Pedal %1 on/off", "1");
        case Slot2:      return skunk::trf ("Pedal %1 on/off", "2");
        case Slot3:      return skunk::trf ("Pedal %1 on/off", "3");
        case Slot4:      return skunk::trf ("Pedal %1 on/off", "4");
        case Tuner:      return skunk::tr ("Tuner");
        case WahPedal:   return skunk::tr ("Wah pedal (expression)");
        default:         return {};
    }
}

MidiControl::MidiControl (SkunkProcessor& p) : proc (p)
{
    // Defaults: pedal 1-4 = CC 80-83, tuner = CC 84, previous / next preset = CC 85 / 86,
    // wah = CC 11 (expression).
    static const int defaults[NumActions] { 86, 85, 80, 81, 82, 83, 84, 11 };
    for (int i = 0; i < NumActions; ++i) cc[i] = defaults[i];
    for (auto& v : lastValue) v = -1;
    load();
    rescanDevices();
    startTimer (20);
}

MidiControl::~MidiControl()
{
    stopTimer();
    for (auto& in : inputs) in->stop();
    inputs.clear();
}

void MidiControl::setCC (int action, int number)
{
    if (! isPositiveAndBelow (action, (int) NumActions)) return;
    if (number >= 0)
        for (auto& c : cc) if (c == number) c = -1;   // one action per CC
    cc[action] = number;
    save();
}

void MidiControl::handleIncomingMidiMessage (MidiInput*, const MidiMessage& m)
{
    if (! (m.isController() || m.isProgramChange())) return;
    const auto* d = m.getRawData();
    const uint32 packed = (uint32) d[0] | ((uint32) (m.getRawDataSize() > 1 ? d[1] : 0) << 8)
                        | ((uint32) (m.getRawDataSize() > 2 ? d[2] : 0) << 16);
    const auto w = fifo.write (1);
    if (w.blockSize1 > 0) queue[w.startIndex1] = packed;   // a full queue drops the message
}

void MidiControl::timerCallback()
{
    const auto r = fifo.read (fifo.getNumReady());
    auto take = [this] (int start, int n)
    {
        for (int i = start; i < start + n; ++i)
        {
            const uint32 v = queue[i];
            const auto status = (uint8) (v & 0xff);
            const bool twoBytes = (status & 0xf0) == 0xc0;
            const MidiMessage m = twoBytes ? MidiMessage (status, (int) ((v >> 8) & 0x7f))
                                           : MidiMessage (status, (int) ((v >> 8) & 0x7f), (int) ((v >> 16) & 0x7f));
            handle (m);
        }
    };
    take (r.startIndex1, r.blockSize1);
    take (r.startIndex2, r.blockSize2);
    if (++scanTick >= 100) { scanTick = 0; rescanDevices(); }   // every 2 s
}

void MidiControl::handle (const MidiMessage& m)
{
    if (m.isProgramChange())
    {
        lastText = "Program Change " + String (m.getProgramChangeNumber() + 1) + " (ch " + String (m.getChannel()) + ")";
        loadPresetAt (m.getProgramChangeNumber());
        return;
    }
    if (! m.isController()) return;
    const int number = m.getControllerNumber(), value = m.getControllerValue();
    lastText = "CC " + String (number) + " = " + String (value) + " (ch " + String (m.getChannel()) + ")";

    if (learning >= 0)
    {
        // an expression pedal is learnt from any movement, a footswitch from its press
        if (value >= 64 || toggleMode || isContinuous (learning)) { setCC (learning, number); learning = -1; }
        return;
    }
    for (int a = 0; a < NumActions; ++a)
        if (isContinuous (a) && cc[a] == number) { run (a, value); return; }
    const int prev = lastValue[number];
    lastValue[number] = value;
    // momentary switches: act on each press (value >= 64; the release is ignored, and
    // switches that only send 127 work too); toggle switches: on every change of value
    const bool press = toggleMode ? (prev != value || prev < 0) : value >= 64;
    if (! press) return;
    for (int a = 0; a < NumActions; ++a)
        if (cc[a] == number) run (a, value);
}

void MidiControl::run (int action, int value)
{
    switch (action)
    {
        case PresetNext: stepPreset (1); break;
        case PresetPrev: stepPreset (-1); break;
        case Slot1: case Slot2: case Slot3: case Slot4:
            if (auto* p = proc.apvts.getParameter ("slot" + String (action - Slot1 + 1) + ".on"))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
                p->endChangeGesture();
            }
            break;
        case Tuner: ++tunerPresses; break;
        case WahPedal:   // every Black Wah on the board follows the expression pedal
            for (int sl = 1; sl <= amp::PedalBoard::kSlots; ++sl)
                if (roundToInt (proc.apvts.getRawParameterValue ("slot" + String (sl) + ".type")->load()) == amp::PedalType::Wah)
                    if (auto* p = proc.apvts.getParameter ("slot" + String (sl) + ".k1"))
                        p->setValueNotifyingHost ((float) value / 127.0f);
            break;
        default: break;
    }
}

void MidiControl::loadPresetAt (int index)
{
    const auto names = proc.getPresetNames();
    if (isPositiveAndBelow (index, names.size())) proc.loadPreset (names[index]);
}

void MidiControl::stepPreset (int delta)
{
    const auto names = proc.getPresetNames();
    if (names.isEmpty()) return;
    const int cur = names.indexOf (proc.getCurrentPresetName());
    const int n = names.size();
    const int next = cur < 0 ? (delta > 0 ? 0 : n - 1) : ((cur + delta) % n + n) % n;
    proc.loadPreset (names[next]);
}

void MidiControl::rescanDevices()
{
    const auto devices = MidiInput::getAvailableDevices();
    StringArray ids;
    for (auto& d : devices) ids.add (d.identifier);
    StringArray open;
    for (auto& in : inputs) open.add (in->getIdentifier());
    if (ids == open) return;

    for (auto& in : inputs) in->stop();
    inputs.clear();
    deviceNames.clear();
    for (auto& d : devices)
        if (auto in = MidiInput::openDevice (d.identifier, this))
        {
            in->start();
            deviceNames.add (d.name);
            inputs.push_back (std::move (in));
        }
}

void MidiControl::load()
{
    auto xml = parseXML (SkunkProcessor::getDataFolder().getChildFile ("MidiSettings.xml"));
    if (xml == nullptr || ! xml->hasTagName ("MidiSettings")) return;
    toggleMode = xml->getBoolAttribute ("toggleMode", false);
    for (int a = 0; a < NumActions; ++a)
        cc[a] = jlimit (-1, 127, xml->getIntAttribute ("cc" + String (a), cc[a]));
}

void MidiControl::save() const
{
    XmlElement xml ("MidiSettings");
    xml.setAttribute ("toggleMode", toggleMode);
    for (int a = 0; a < NumActions; ++a) xml.setAttribute ("cc" + String (a), cc[a]);
    xml.writeTo (SkunkProcessor::getDataFolder().getChildFile ("MidiSettings.xml"));
}
