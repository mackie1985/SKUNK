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
        AmpInfo info { s.model->id(), s.model->name(), s.model->description(), s.model->params(), s.model->theme(), s.model->preferredCabinet() };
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
    pBypass = apvts.getRawParameterValue ("bypass");

    // Open with the last preset the user loaded or saved (a DAW project restore overrides this).
    createdAt = Time::getMillisecondCounter();
    const auto last = lastPresetFile().loadFileAsString().trim();
    if (last.isNotEmpty() && ! loadPreset (last))
        lastPresetFile().deleteFile(); // that preset no longer exists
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

void SkunkProcessor::applyStateXml (const XmlElement& xml, bool keepBypass)
{
    ++stateLoads;
    const float bypassNow = pBypass->load();
    apvts.replaceState (ValueTree::fromXml (xml));
    if (keepBypass)
        if (auto* b = apvts.getParameter ("bypass")) b->setValueNotifyingHost (bypassNow > 0.5f ? 1.0f : 0.0f);

    const File ir (apvts.state.getProperty ("irPath").toString());
    if (ir.existsAsFile())
    {
        const auto cabChoice = apvts.getRawParameterValue ("cab")->load();
        loadImpulseResponse (ir);
        if (auto* prm = apvts.getParameter ("cab")) // keep the saved cabinet choice
            prm->setValueNotifyingHost (prm->convertTo0to1 (cabChoice));
    }
    else
    {
        irLoaded.store (false); // missing IR file: "Custom IR" falls back to the built-in 4x12
        irFile = File();
    }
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

    convolution.prepare ({ sampleRate, (uint32) maxChunk, 1 });
    irGain = amp::Cabinet::referenceEnergy (sampleRate) / 0.125f; // JUCE normalises IR energy to 0.125

    bypassMix.reset (sampleRate, 0.02);
    bypassMix.setCurrentAndTargetValue (pBypass->load() > 0.5f ? 1.0f : 0.0f);
    dryBuf.setSize (1, maxChunk);
    dryDelay.assign ((size_t) jmax (1, getLatencySamples()), 0.0f);
    dryPos = 0;

    tunerDecim = jmax (1, roundToInt (sampleRate / 24000.0));
    tunerRate.store (sampleRate / tunerDecim);
    tunerCount = 0; tunerAcc = 0.0f;
}

bool SkunkProcessor::loadImpulseResponse (const File& file)
{
    if (! file.existsAsFile()) return false;
    convolution.loadImpulseResponse (file, dsp::Convolution::Stereo::no, dsp::Convolution::Trim::yes, 0,
                                     dsp::Convolution::Normalise::yes);
    irFile = file;
    irLoaded.store (true);
    apvts.state.setProperty ("irPath", file.getFullPathName(), nullptr);
    if (auto* p = apvts.getParameter ("cab"))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (2.0f)); // "Custom IR"
        p->endChangeGesture();
    }
    return true;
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
    const int n = buffer.getNumSamples();
    const int nIn = getTotalNumInputChannels(), nOut = getTotalNumOutputChannels();

    inGain.setTargetValue (Decibels::decibelsToGain (pIn->load()));
    outGain.setTargetValue (Decibels::decibelsToGain (pOut->load()));
    gate.setThresholdDb (pGate->load());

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

            // tuner feed: raw input, decimated to ~24 kHz
            tunerAcc += m[i];
            if (++tunerCount >= tunerDecim)
            {
                const int w = tunerWrite.load (std::memory_order_relaxed);
                tunerBuf[(size_t) w].store (tunerAcc / (float) tunerDecim, std::memory_order_relaxed);
                tunerWrite.store ((w + 1) % tunerBufferSize, std::memory_order_release);
                tunerAcc = 0.0f; tunerCount = 0;
            }
        }

        float* dry = dryBuf.getWritePointer (0);
        FloatVectorOperations::copy (dry, m, len);

        processChunk (m, len);

        // Bypass: crossfade to the dry input, delayed to line up with the wet path.
        bypassMix.setTargetValue (pBypass->load() > 0.5f ? 1.0f : 0.0f);
        const bool delayDry = getLatencySamples() > 0;
        for (int i = 0; i < len; ++i)
        {
            float d = dry[i];
            if (delayDry)
            {
                const float delayed = dryDelay[(size_t) dryPos];
                dryDelay[(size_t) dryPos] = d;
                dryPos = (dryPos + 1) % (int) dryDelay.size();
                d = delayed;
            }
            const float b = bypassMix.getNextValue();
            if (b > 0.0f) m[i] = m[i] * (1.0f - b) + d * b;
        }

        for (int i = 0; i < len; ++i) peakOut = jmax (peakOut, std::abs (m[i]));
        for (int c = 0; c < nOut; ++c)
            FloatVectorOperations::copy (buffer.getWritePointer (c) + start, m, len);
    }
    if (tunerMute.load()) buffer.clear();
    meterIn.store (jmax (peakIn, meterIn.load() * 0.8f));
    meterOut.store (jmax (peakOut, meterOut.load() * 0.8f));
}

void SkunkProcessor::processChunk (float* m, int len)
{
    float gMin = 1.0f;
    for (int i = 0; i < len; ++i)
    {
        m[i] = gate.process (m[i] * inGain.getNextValue());
        gMin = jmin (gMin, gate.getGain());
    }
    gateState.store (gate.isEnabled() ? gMin : -1.0f);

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

    // Cabinet: built-in voicing, or the loaded IR when "Custom IR" is chosen.
    const int cabSel = (int) pCab->load();
    const bool useIR = cabSel == 2 && irLoaded.load();
    cab.setType (useIR ? 2 : (cabSel == 2 ? 0 : cabSel)); // no IR loaded yet -> 4x12
    for (int i = 0; i < len; ++i) m[i] = cab.process (m[i]);
    if (useIR)
    {
        dsp::ProcessContextReplacing<float> ctx (block);
        convolution.process (ctx);
        FloatVectorOperations::multiply (m, irGain, len);
    }

    const bool lim = pLim->load() > 0.5f;
    for (int i = 0; i < len; ++i)
    {
        const float x = m[i] * outGain.getNextValue();
        m[i] = lim ? limiter.process (x) : x;
    }
}

void SkunkProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void SkunkProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;

    // The standalone app tries to restore the previous run's settings right after
    // launch. SKUNK starts from the last preset instead, so skip that restore.
    if (wrapperType == wrapperType_Standalone && Time::getMillisecondCounter() - createdAt < 5000)
        return;

    applyStateXml (*xml, false);
}

AudioProcessorEditor* SkunkProcessor::createEditor() { return new SkunkEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SkunkProcessor(); }
