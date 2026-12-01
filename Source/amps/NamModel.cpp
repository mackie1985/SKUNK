#include "NamModel.h"
#include "dsp.h"            // NeuralAmpModelerCore
#include <cmath>
#include <algorithm>
#include <thread>

namespace amp {

// Normalised output loudness for captures (dB, NAM's loudness measure), chosen so a capture
// at the default settings plays about as loud as SKUNK's other amps (measured).
static constexpr double kTargetLoudnessDb = -7.0;
static constexpr int kFifoDelay = 32;   // oversampled samples kept in hand (absorbs block-size jitter)

NamModel::NamModel() = default;

NamModel::~NamModel()
{
    delete active.exchange (nullptr);
}

std::vector<ParamSpec> NamModel::params() const
{
    return {
        ParamSpec::knob ("input",  "INPUT",  0.0f, -12.0f, 12.0f),
        ParamSpec::knob ("bass",   "BASS",   5.0f).centred(),
        ParamSpec::knob ("mid",    "MID",    5.0f).centred(),
        ParamSpec::knob ("treble", "TREBLE", 5.0f).centred(),
        ParamSpec::knob ("output", "OUTPUT", 0.0f, -12.0f, 12.0f),
    };
}

PanelTheme NamModel::theme() const
{
    PanelTheme t;
    t.tolexTop = 0xff23262b; t.tolexBottom = 0xff121418;  // modern dark chassis
    t.faceTop  = 0xff2c3036; t.faceBottom  = 0xff1a1d21;
    t.faceInk  = 0xffe8ecef;
    t.plateInk = 0xffe8ecef;
    t.knobCap  = 0xff3fb7a8;                              // teal inserts
    t.piping   = 0x603fb7a8;
    t.knob     = KnobStyle::Fluted;
    return t;
}

void NamModel::prepare (double sampleRate, int maxBlockSize)
{
    fs = sampleRate;
    using T = Biquad::Type;
    // 4th-order Butterworth at 20 kHz around the resamplers
    for (auto* b : { &aaLp1, &imLp1 }) b->setup (T::LowPass, fs, 20000.0, -5.33);   // Q 0.541
    for (auto* b : { &aaLp2, &imLp2 }) b->setup (T::LowPass, fs, 20000.0, 2.32);    // Q 1.307
    configureRate (namRate);

    const int maxModel = (int) std::ceil (maxBlockSize * 96000.0 / fs) + 8;   // room for models up to 96 kHz
    modelIn.assign ((size_t) std::max (maxModel, 64), 0.0f);
    modelOut.assign (modelIn.size(), 0.0f);
    fifoSize = maxBlockSize * 2 + kFifoDelay * 4 + 64;
    fifo.assign ((size_t) fifoSize, 0.0f);

    for (auto* s : { &inGain, &outGain, &bassDb, &midDb, &trebDb }) s->prepare (namRate, 0.02);
    dirty = true;
    reset();
}

void NamModel::configureRate (double rate)
{
    using T = Biquad::Type;
    namRate = rate;
    bass.setup    (T::LowShelf,  namRate, 100.0,  0.0, bassDb.get());
    mid.setup     (T::Peaking,   namRate, 700.0,  0.7, midDb.get());
    treble.setup  (T::HighShelf, namRate, 3000.0, 0.0, trebDb.get());
    dcBlock.setup (T::HighPass,  namRate, 10.0,   -3.0);
    down.setRatio (fs, namRate);
    up.setRatio (namRate, fs);
}

void NamModel::reset()
{
    for (auto* b : { &aaLp1, &aaLp2, &imLp1, &imLp2, &bass, &mid, &treble, &dcBlock }) b->reset();
    down.reset(); up.reset();
    std::fill (fifo.begin(), fifo.end(), 0.0f);
    fifoRead = 0; fifoWrite = kFifoDelay;              // start with a little latency in the FIFO
    dirty = true;
    updateTargets();
    for (auto* s : { &inGain, &outGain, &bassDb, &midDb, &trebDb }) s->advance (1 << 30);
    bass.setGainDb (bassDb.get()); mid.setGainDb (midDb.get()); treble.setGainDb (trebDb.get());
}

void NamModel::setParam (int index, float value)
{
    if (index < 0 || index >= NumParams) return;
    if (p[index] != value) { p[index] = value; dirty = true; }
}

void NamModel::updateTargets()
{
    if (! dirty) return;
    dirty = false;
    inGain.setTarget (dbToGain (p[InputP]));
    outGain.setTarget (dbToGain (p[OutputP]));
    bassDb.setTarget ((p[BassP] - 5.0f) * 2.0f);      // +/-10 dB
    midDb.setTarget ((p[MidP] - 5.0f) * 2.0f);
    trebDb.setTarget ((p[TrebleP] - 5.0f) * 2.0f);
}

void NamModel::setModel (std::unique_ptr<nam::DSP> model, double loudnessDb)
{
    normGain.store (std::isfinite (loudnessDb) ? (float) dbToGain ((float) (kTargetLoudnessDb - loudnessDb)) : 1.0f);
    nam::DSP* old = active.exchange (model.release());
    while (inUse.load()) std::this_thread::yield();   // the audio thread finishes its block
    delete old;
}

void NamModel::process (float* s, int n) noexcept
{
    updateTargets();
    if (paused.load()) { std::fill (s, s + n, 0.0f); return; }
    inUse.store (true);
    nam::DSP* dsp = active.load();
    if (dsp == nullptr)
    {
        inUse.store (false);
        std::fill (s, s + n, 0.0f);
        return;
    }
    {   // follow the model's own sample rate (48 kHz for almost all captures)
        const double r = dsp->GetExpectedSampleRate();
        const double want = (r >= 8000.0 && r <= 96000.0) ? r : 48000.0;
        if (want != namRate) configureRate (want);
    }

    // 1. band-limit and resample down to the model's rate
    int m = 0;
    const int cap = (int) modelIn.size();
    for (int i = 0; i < n; ++i)
    {
        const float x = aaLp2.process (aaLp1.process (s[i]));
        down.process (&x, 1, [&] (float y) { if (m < cap) modelIn[(size_t) m++] = y; });
    }

    // 2. the capture, then INPUT / EQ / OUTPUT at the model's rate
    if (m > 0)
    {
        const float g = normGain.load();
        bass.setGainDb (bassDb.advance (m)); mid.setGainDb (midDb.advance (m)); treble.setGainDb (trebDb.advance (m));
        for (int i = 0; i < m; ++i) modelIn[(size_t) i] *= inGain.next();
        for (int start = 0; start < m; start += kMaxModelBlock)
        {
            const int len = std::min (kMaxModelBlock, m - start);
            float* ip = modelIn.data() + start;
            float* op = modelOut.data() + start;
            dsp->process (&ip, &op, len);
        }
        for (int i = 0; i < m; ++i)
        {
            float y = modelOut[(size_t) i] * g;
            y = treble.process (mid.process (bass.process (dcBlock.process (y))));
            modelOut[(size_t) i] = y * outGain.next();
        }
    }
    inUse.store (false);

    // 3. back up to the oversampled rate through the FIFO
    up.process (modelOut.data(), m, [&] (float y)
    {
        fifo[(size_t) fifoWrite] = y;
        fifoWrite = (fifoWrite + 1) % fifoSize;
    });
    for (int i = 0; i < n; ++i)
    {
        float y = 0.0f;
        if (fifoRead != fifoWrite) { y = fifo[(size_t) fifoRead]; fifoRead = (fifoRead + 1) % fifoSize; }
        s[i] = imLp2.process (imLp1.process (y));
    }
}

} // namespace amp
