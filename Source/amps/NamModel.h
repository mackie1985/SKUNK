#pragma once
// "NAM Capture" - plays a Neural Amp Modeler (.nam) capture of a real amp, pedal or rig,
// using NeuralAmpModelerCore (MIT). Only built into the plug-in (SKUNK_WITH_NAM).
//
// SKUNK's amps run at the oversampled rate; NAM models expect their own rate (usually
// 48 kHz). This model band-limits the oversampled signal, resamples it to the model's
// rate, runs the capture, applies INPUT / OUTPUT and a 3-band EQ, then resamples back.
// The captured loudness (from the file's metadata) is normalised so captures sit near
// SKUNK's other amps. Without a model the output is silent.
#include "AmpModel.h"
#include "../dsp/Filters.h"
#include <atomic>
#include <memory>
#include <vector>

namespace nam { class DSP; }

namespace amp {

// Streaming 4-point Lagrange resampler (any ratio, continuous across blocks).
class StreamResampler
{
public:
    void setRatio (double inRate, double outRate) { step = inRate / outRate; reset(); }
    void reset() { h[0] = h[1] = h[2] = h[3] = 0.0f; pos = 0.0; }
    // Feeds n input samples, appends the produced output samples to out.
    template <typename Emit>
    void process (const float* in, int n, Emit&& emit) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            h[0] = h[1]; h[1] = h[2]; h[2] = h[3]; h[3] = in[i];
            while (pos < 1.0)
            {
                const float t = (float) pos;   // between h[1] (t = 0) and h[2] (t = 1)
                const float c0 = -t * (t - 1.0f) * (t - 2.0f) / 6.0f;
                const float c1 = (t + 1.0f) * (t - 1.0f) * (t - 2.0f) / 2.0f;
                const float c2 = -(t + 1.0f) * t * (t - 2.0f) / 2.0f;
                const float c3 = (t + 1.0f) * t * (t - 1.0f) / 6.0f;
                emit (c0 * h[0] + c1 * h[1] + c2 * h[2] + c3 * h[3]);
                pos += step;
            }
            pos -= 1.0;
        }
    }
private:
    double step = 1.0, pos = 0.0;
    float h[4] {};
};

class NamModel : public AmpModel
{
public:
    enum Param { InputP, BassP, MidP, TrebleP, OutputP, NumParams };

    NamModel();
    ~NamModel() override;

    std::string id() const override          { return "nam"; }
    std::string name() const override        { return "NAM Capture"; }
    std::string description() const override { return "Neural Amp Modeler: load a .nam capture of a real amp, pedal or rig"; }
    std::vector<ParamSpec> params() const override;
    PanelTheme theme() const override;
    int preferredCabinet() const override { return Cab::LineOut; }
    AmpFamily family() const override { return AmpFamily::Capture; }

    void prepare (double fs, int maxBlockSize) override;
    void reset() override;
    void setParam (int index, float value) override;
    void process (float* samples, int numSamples) noexcept override;

    // Message thread: install a loaded model (nullptr removes it). loudnessDb = the capture's
    // loudness from its metadata (NaN if unknown). Waits until the audio thread is done
    // with the previous model before deleting it.
    void setModel (std::unique_ptr<nam::DSP> model, double loudnessDb);
    // The same for both sides of Dual Mono: two instances made from one file. Only models
    // installed this way can share their work (see processPair).
    static void setModelPair (NamModel& left, NamModel& right, std::unique_ptr<nam::DSP> leftModel,
                              std::unique_ptr<nam::DSP> rightModel, double loudnessDb);

    // Dual Mono: each side through its own capture. While both sides carry the same signal (a mono
    // guitar on a stereo track) the left one's work serves both, for half the CPU. The moment they
    // part, the right side takes over the left one's complete state, so it goes on exactly as if
    // it had been running all along. Real-time safe.
    static void processPair (NamModel& left, NamModel& right, float* l, float* r, int numSamples) noexcept;
    bool isFollowing() const { return following; }   // right side: the left one is doing its work

    bool hasModel() const { return active.load() != nullptr; }
    // Overload guard: while paused the capture is not run (silence), so the host's
    // audio driver is not starved when the buffer is too small for this CPU.
    void setPaused (bool shouldPause) { paused.store (shouldPause); }
    bool isPaused() const { return paused.load(); }
    double modelRate() const { return namRate; }

    // Largest block handed to the capture per call. NAM sizes its internal buffers to this and
    // part of its per-call work scales with it, so keep it small (4096 cost ~10x at 16-sample buffers).
    static constexpr int kMaxModelBlock = 256;

private:
    struct Loaded
    {
        std::unique_ptr<nam::DSP> dsp;
        unsigned pair = 0;   // same number (not 0) = made from the same file for Dual Mono
    };
    void install (Loaded* loaded, double loudnessDb);
    void updateTargets();
    void configureRate (double rate);
    bool copyStateFrom (NamModel& other) noexcept;

    double fs = 192000.0, namRate = 48000.0;
    float p[NumParams] {};
    bool dirty = true;

    std::atomic<Loaded*> active { nullptr };
    std::atomic<bool> inUse { false };
    std::atomic<bool> paused { false };
    std::atomic<float> normGain { 1.0f };

    Biquad aaLp1, aaLp2, imLp1, imLp2;             // anti-alias before / anti-image after resampling
    Biquad bass, mid, treble, dcBlock;
    StreamResampler down, up;
    std::vector<float> modelIn, modelOut, fifo;     // model-rate buffers; oversampled-rate output FIFO
    int fifoRead = 0, fifoWrite = 0, fifoSize = 0;
    Smoother inGain, outGain, bassDb, midDb, trebDb;

    // Dual Mono, right side
    bool following = false;   // the left side's output is used
    int alikeFor = 0;         // samples since the two sides last differed
};

} // namespace amp
