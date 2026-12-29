#include "NamModel.h"
#include "dsp.h"            // NeuralAmpModelerCore
#include <cmath>
#include <algorithm>
#include <thread>
#include <cstdio>
#include <cstdlib>

namespace amp {

// Normalised output loudness for captures (dB, NAM's loudness measure), chosen so a capture
// at the default settings plays about as loud as SKUNK's other amps (measured).
static constexpr double kTargetLoudnessDb = -7.0;
static constexpr int kFifoDelay = 32;   // oversampled samples kept in hand (absorbs block-size jitter)

// Dual Mono: the sides count as the same signal while they differ by less than this. A gate or
// pedal in front of the amp that started at another time can stay a few rounding steps apart
// forever, so it isn't zero: 100 dB below the signal, or two steps of 24-bit audio (-132 dBFS).
// The output limits (80 dB below the signal, or -100 dBFS) apply when the right side starts to
// follow, so that can't be heard (a high-gain capture makes more of the same few rounding steps). Both must
// hold for a second first, longer than any capture remembers.
struct SameLimit { float floor, relative; };
static constexpr SameLimit kSameInput { 2.4e-7f, 1.0e-5f }, kSameOutput { 1.0e-5f, 1.0e-4f };
static constexpr double kSameSeconds = 1.0;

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
    following = false; alikeFor = 0;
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

void NamModel::install (Loaded* loaded, double loudnessDb)
{
    normGain.store (std::isfinite (loudnessDb) ? (float) dbToGain ((float) (kTargetLoudnessDb - loudnessDb)) : 1.0f);
    Loaded* old = active.exchange (loaded);
    while (inUse.load()) std::this_thread::yield();   // the audio thread finishes its block
    delete old;
}

void NamModel::setModel (std::unique_ptr<nam::DSP> model, double loudnessDb)
{
    install (model != nullptr ? new Loaded { std::move (model), 0 } : nullptr, loudnessDb);
}

void NamModel::setModelPair (NamModel& left, NamModel& right, std::unique_ptr<nam::DSP> leftModel,
                             std::unique_ptr<nam::DSP> rightModel, double loudnessDb)
{
    static std::atomic<unsigned> counter { 0 };
    unsigned pair = ++counter;
    if (pair == 0) pair = ++counter;
    right.install (new Loaded { std::move (rightModel), pair }, loudnessDb);
    left.install (new Loaded { std::move (leftModel), pair }, loudnessDb);
}

bool NamModel::copyStateFrom (NamModel& other) noexcept
{
    if (fifo.size() != other.fifo.size() || fs != other.fs) return false;
    inUse.store (true);
    other.inUse.store (true);
    Loaded* mine = active.load();
    Loaded* theirs = other.active.load();
    const bool ok = mine != nullptr && theirs != nullptr && mine->pair != 0 && mine->pair == theirs->pair
                    && mine->dsp->CopyStateFrom (*theirs->dsp);
    other.inUse.store (false);
    inUse.store (false);
    if (! ok) return false;

    namRate = other.namRate;
    std::copy (std::begin (other.p), std::end (other.p), std::begin (p));
    dirty = other.dirty;
    aaLp1 = other.aaLp1; aaLp2 = other.aaLp2; imLp1 = other.imLp1; imLp2 = other.imLp2;
    bass = other.bass; mid = other.mid; treble = other.treble; dcBlock = other.dcBlock;
    down = other.down; up = other.up;
    std::copy (other.fifo.begin(), other.fifo.end(), fifo.begin());
    fifoRead = other.fifoRead; fifoWrite = other.fifoWrite;
    inGain = other.inGain; outGain = other.outGain; bassDb = other.bassDb; midDb = other.midDb; trebDb = other.trebDb;
    return true;
}

static bool alike (const float* a, const float* b, int n, SameLimit limit) noexcept
{
    float d = 0.0f, peak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        d = std::max (d, std::abs (a[i] - b[i]));
        peak = std::max (peak, std::abs (a[i]));
    }
    return d <= std::max (limit.floor, limit.relative * peak);
}

void NamModel::processPair (NamModel& left, NamModel& right, float* l, float* r, int n) noexcept
{
    const bool same = alike (l, r, n, kSameInput);
    if (right.following)
    {
        if (same)
        {
            left.process (l, n);
            std::copy (l, l + n, r);
            return;
        }
        right.following = false;
        right.alikeFor = 0;
        right.copyStateFrom (left);   // as of the end of the last block, before the left side moves on
    }
    const std::vector<float> dl (l, l + n), dr (r, r + n);
    left.process (l, n);
    right.process (r, n);
    if (std::getenv ("PAIR_DEBUG"))
    {
        auto show = [n] (const float* a, const float* b) { float d = 0, p = 0; for (int i = 0; i < n; ++i) { d = std::max (d, std::abs (a[i] - b[i])); p = std::max (p, std::abs (a[i])); } std::printf (" d %.1e p %.1e rel %.1e", d, p, d / (p + 1e-12f)); };
        static int c = 0; if (++c % 7 == 0) { std::printf ("PAIR in"); show (dl.data(), dr.data()); std::printf (" out"); show (l, r); std::printf (" for %d\n", right.alikeFor); }
    }
    if (! same || ! alike (l, r, n, kSameOutput)) { right.alikeFor = 0; return; }
    right.alikeFor += n;
    if (right.alikeFor >= (int) (kSameSeconds * right.fs))
    {
        right.alikeFor = 0;
        right.following = right.copyStateFrom (left);   // stays false for the few model types that can't copy
    }
}

void NamModel::process (float* s, int n) noexcept
{
    updateTargets();
    if (paused.load()) { std::fill (s, s + n, 0.0f); return; }
    inUse.store (true);
    Loaded* loaded = active.load();
    if (loaded == nullptr)
    {
        inUse.store (false);
        std::fill (s, s + n, 0.0f);
        return;
    }
    nam::DSP* dsp = loaded->dsp.get();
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
        for (auto* k : { &inGain, &outGain, &bassDb, &midDb, &trebDb }) k->settle (1.0e-4f);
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
