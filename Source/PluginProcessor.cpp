#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout SkunkProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    StringArray ampNames;
    for (auto& f : amp::ampFactories()) ampNames.add (f()->name());

    StringArray cabNames;
    for (auto& c : amp::cabinetNames()) cabNames.add (c);

    auto db = AudioParameterFloatAttributes().withLabel ("dB");
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "amp", 1 }, "Amp", ampNames, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "input", 1 }, "Input",
                    NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f, db));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "gate", 1 }, "Noise Gate",
                    NormalisableRange<float> (-90.0f, -30.0f, 0.5f), -90.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction (
                        [] (float v, int) { return v <= -89.5f ? String ("OFF") : String (v, 1) + " dB"; })));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "cab", 1 }, "Cabinet", cabNames, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output",
                    NormalisableRange<float> (-40.0f, 6.0f, 0.1f), -10.0f, db));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "limiter", 1 }, "Limiter", true));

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
    return layout;
}

SkunkProcessor::SkunkProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  AudioChannelSet::mono(),   true)
                        .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Skunk", createLayout())
{
    for (auto& f : amp::ampFactories())
    {
        Slot s; s.model = f();
        AmpInfo info { s.model->id(), s.model->name(), s.model->description(), s.model->params(), s.model->presets() };
        for (auto& spec : info.specs)
            s.values.push_back (apvts.getRawParameterValue (paramId (info.id, spec.id)));
        slots.push_back (std::move (s));
        ampInfo.push_back (std::move (info));
    }
    pAmp  = apvts.getRawParameterValue ("amp");
    pIn   = apvts.getRawParameterValue ("input");
    pGate = apvts.getRawParameterValue ("gate");
    pOut  = apvts.getRawParameterValue ("output");
    pCab  = apvts.getRawParameterValue ("cab");
    pLim  = apvts.getRawParameterValue ("limiter");
}

bool SkunkProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return in == AudioChannelSet::mono() || in == AudioChannelSet::stereo();
}

void SkunkProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    maxChunk = jmax (32, samplesPerBlock);
    oversampler = std::make_unique<dsp::Oversampling<float>> (
        1, osFactorLog2, dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampler->initProcessing ((size_t) maxChunk);
    setLatencySamples (roundToInt (oversampler->getLatencyInSamples()));

    osRate = sampleRate * (1 << osFactorLog2);
    const int osMax = maxChunk << osFactorLog2;
    for (auto& s : slots) s.model->prepare (osRate, osMax);

    monoBuf.setSize (1, maxChunk);
    fadeBuf.setSize (1, osMax);

    gate.prepare (sampleRate);
    cab.prepare (sampleRate);
    limiter.prepare (sampleRate);
    limiter.set (-3.0f, 0.0f, 20.0f, 0.002f, 0.1f);
    inGain.reset (sampleRate, 0.02);
    outGain.reset (sampleRate, 0.02);
    inGain.setCurrentAndTargetValue (Decibels::decibelsToGain (pIn->load()));
    outGain.setCurrentAndTargetValue (Decibels::decibelsToGain (pOut->load()));

    current = jlimit (0, (int) slots.size() - 1, (int) pAmp->load());
    previous = -1;
    fadeLen = (int) (0.03 * osRate);
}

void SkunkProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int nIn = getTotalNumInputChannels(), nOut = getTotalNumOutputChannels();

    inGain.setTargetValue (Decibels::decibelsToGain (pIn->load()));
    outGain.setTargetValue (Decibels::decibelsToGain (pOut->load()));
    gate.setThresholdDb (pGate->load());
    cab.setType ((int) pCab->load());

    float peakIn = 0.0f, peakOut = 0.0f;
    for (int start = 0; start < n; start += maxChunk)
    {
        const int len = jmin (maxChunk, n - start);
        float* m = monoBuf.getWritePointer (0);

        // Sum to mono.
        for (int i = 0; i < len; ++i)
        {
            float s = 0.0f;
            for (int c = 0; c < nIn; ++c) s += buffer.getReadPointer (c)[start + i];
            m[i] = nIn > 0 ? s / (float) nIn : 0.0f;
            peakIn = jmax (peakIn, std::abs (m[i]));
        }

        processChunk (m, len);

        for (int i = 0; i < len; ++i) peakOut = jmax (peakOut, std::abs (m[i]));
        for (int c = 0; c < nOut; ++c)
            FloatVectorOperations::copy (buffer.getWritePointer (c) + start, m, len);
    }
    meterIn.store (jmax (peakIn, meterIn.load() * 0.8f));
    meterOut.store (jmax (peakOut, meterOut.load() * 0.8f));
}

void SkunkProcessor::processChunk (float* m, int len)
{
    for (int i = 0; i < len; ++i)
        m[i] = gate.process (m[i] * inGain.getNextValue());

    // Amp selection with a 30 ms crossfade between models.
    const int sel = jlimit (0, (int) slots.size() - 1, (int) pAmp->load());
    if (sel != current)
    {
        previous = current; current = sel; fadePos = 0;
        slots[(size_t) current].model->reset();
    }
    auto push = [] (Slot& s) { for (size_t i = 0; i < s.values.size(); ++i) s.model->setParam ((int) i, s.values[i]->load()); };

    float* chans[] = { m };
    dsp::AudioBlock<float> block (chans, 1, (size_t) len);
    auto up = oversampler->processSamplesUp (block);
    float* u = up.getChannelPointer (0);
    const int un = (int) up.getNumSamples();

    auto& cur = slots[(size_t) current];
    push (cur);
    if (previous >= 0)
    {
        auto& prev = slots[(size_t) previous];
        push (prev);
        float* f = fadeBuf.getWritePointer (0);
        FloatVectorOperations::copy (f, u, un);
        prev.model->process (f, un);
        cur.model->process (u, un);
        for (int i = 0; i < un; ++i)
        {
            const float g = jmin (1.0f, (float) fadePos++ / (float) fadeLen);
            u[i] = u[i] * g + f[i] * (1.0f - g);
        }
        if (fadePos >= fadeLen) previous = -1;
    }
    else
    {
        cur.model->process (u, un);
    }

    oversampler->processSamplesDown (block);

    const bool lim = pLim->load() > 0.5f;
    for (int i = 0; i < len; ++i)
    {
        float x = cab.process (m[i]) * outGain.getNextValue();
        m[i] = lim ? limiter.process (x) : x;
    }
}

void SkunkProcessor::applyPreset (int ampIndex, int presetIndex)
{
    if (! isPositiveAndBelow (ampIndex, (int) ampInfo.size())) return;
    auto& info = ampInfo[(size_t) ampIndex];
    if (! isPositiveAndBelow (presetIndex, (int) info.presets.size())) return;
    for (auto& [id, v] : info.presets[(size_t) presetIndex].values)
        if (auto* p = apvts.getParameter (paramId (info.id, id)))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        }
}

void SkunkProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void SkunkProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* SkunkProcessor::createEditor() { return new SkunkEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SkunkProcessor(); }
