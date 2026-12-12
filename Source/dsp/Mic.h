#pragma once
// Microphone placement on the built-in speaker cabinets.
//
// The cabinet voicings already sound like a dynamic mic close to the speaker,
// a little off the dust cap. That is the reference: a Dynamic mic at position 0.3,
// distance 0.1 changes nothing. Other settings are expressed as tone changes
// relative to it:
//   position  0 = centre of the dust cap (brightest) ... 1 = edge of the cone (darkest, warmer)
//   distance  0 = touching the grille (proximity bass) ... 1 = about 30 cm back (less bass, softer top)
//   type      Dynamic (57-style, the reference), Ribbon (121-style: smooth top, full lows), Condenser (87-style: flat, full lows, airy top)
#include "Filters.h"
#include "ConeModel.h"
#include "Cabinet.h"
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <algorithm>
#include <complex>
#include <vector>

namespace amp {

namespace MicType { constexpr int Dynamic = 0, Ribbon = 1, Condenser = 2; }

inline bool physicalMicEnabled = true;
inline int coneInchesForCab (int cab)
{
    switch (cab)
    {
        case Cab::Bass8x10: case Cab::Bass4x10Horn: return 10;
        case Cab::Bass1x15: return 15;
        case Cab::Bass1x18: return 18;
        default: return 12;
    }
}   // before/after: the 1.9 EQ approximation of position and distance

struct MicSettings
{
    int type = MicType::Dynamic;
    float position = 0.3f;
    float distance = 0.1f;
    int cone = 12;   // speaker size in inches (set from the cabinet)

    static constexpr float kRefPosition = 0.3f, kRefDistance = 0.1f;
    bool isReference() const
    {
        return type == MicType::Dynamic && std::abs (position - kRefPosition) < 1e-4f
                                        && std::abs (distance - kRefDistance) < 1e-4f;
    }
    bool operator== (const MicSettings& o) const { return type == o.type && position == o.position && distance == o.distance && cone == o.cone; }
    bool operator!= (const MicSettings& o) const { return ! (*this == o); }

    // Distance in centimetres and a plain-language name for the position (for the UI).
    static float distanceCm (float d) { return 1.0f + 29.0f * d; }
    static const char* positionName (float p)
    {
        return p < 0.12f ? "Centre of cap" : p < 0.4f ? "Cap edge" : p < 0.75f ? "Cone" : "Cone edge";
    }
};

class MicFilter
{
public:
    void prepare (double fs)
    {
        sampleRate = fs;
        firLen = fs > 60000.0 ? 256 : 128;                  // about 2.7 ms
        fftOrder = firLen == 256 ? 10 : 9;                  // 4x the FIR length for the cepstrum
        fft = std::make_unique<juce::dsp::FFT> (fftOrder);
        const int N = 1 << fftOrder;
        spec.assign ((size_t) N, {}); work.assign ((size_t) N, {}); scratch.assign ((size_t) N, {});
        freqs.assign ((size_t) N / 2 + 1, 0.0f); pCur.assign (freqs.size(), {}); pRef.assign (freqs.size(), {});
        magDb.assign (freqs.size(), 0.0f); smooth.assign (freqs.size(), 0.0f);
        for (size_t k = 0; k < freqs.size(); ++k) freqs[k] = std::max (1.0f, (float) (k * fs / N));
        refKey = -1;
        minInterval = (int) (fs * 0.03);
        configure (settings, true);
        // start clean: no cone FIR until the next settings arrive, and those apply at once
        std::fill (&h[0][0], &h[0][0] + 2 * kMaxFir, 0.0f);
        h[0][0] = h[1][0] = 1.0f;
        firOn = false; fadeLeft = 0; firDirty = false;
        sinceDesign = minInterval;
        pendingForce = true;
        reset();
    }
    void reset()
    {
        for (auto& b : bands) b.reset();
        std::fill (std::begin (hist), std::end (hist), 0.0f);
        histPos = 0;
    }

    // leader: another MicFilter with the same settings (the other channel) to copy the cone
    // design from instead of working it out again. New designs at most every 30 ms.
    void configure (const MicSettings& s, bool force = false, const MicFilter* leader = nullptr)
    {
        if (pendingForce) { force = true; pendingForce = false; }
        if (! force && s == settings)
        {   // only a cone design still to catch up with
            if (firDirty) updateFir (leader);
            return;
        }
        settings = s;
        using T = Biquad::Type;
        const double p = s.position, d = s.distance;
        const double pr = MicSettings::kRefPosition, dr = MicSettings::kRefDistance;

        // Position: on-axis at the cap is brighter, towards the cone edge darker and warmer.
        const double toCap  = p < pr ? (pr - p) / pr : 0.0;          // 0..1
        const double toEdge = p > pr ? (p - pr) / (1.0 - pr) : 0.0;  // 0..1
        const double presDb  = 2.0 * toCap - 3.0 * toEdge;            // 4.5 kHz "bite"
        const double shelfDb = 3.5 * toCap - 6.0 * toEdge;            // 3.5 kHz and up
        const double bodyDb  = 1.5 * toEdge;                          // 300 Hz warmth off-axis
        double lpHz = toEdge > 0.0 ? 18000.0 * std::pow (5000.0 / 18000.0, toEdge) : 20000.0;

        // Distance: proximity effect up close, thinner and softer further back.
        const double closer  = d < dr ? (dr - d) / dr : 0.0;
        const double further = d > dr ? (d - dr) / (1.0 - dr) : 0.0;
        const double proxDb  = 2.5 * closer - 5.0 * further;          // 180 Hz shelf
        const double airDb   = -3.0 * further;                        // 7 kHz shelf

        // Mic type, relative to the dynamic reference. The cabinets are voiced as a close-miked
        // 57-style dynamic (presence peak around 6 kHz, bass rolling off below ~200 Hz, steep top
        // above 10 kHz); the other two are its difference to their published response shapes:
        //   Condenser: an 87-style large-diaphragm cardioid, flat mids with a gentle, wide lift up
        //              top: full lows, no 6 kHz peak, open air above 10 kHz.
        //   Ribbon:    a 121-style figure-8 ribbon, flat from the lows to ~8 kHz then a smooth
        //              roll-off: no presence peak, full lows, a stronger proximity effect up close.
        // (Fitted to those shapes from 40 Hz to 15 kHz, within about 1 dB.)
        double loF = 100.0, loDb = 0.0, pkF = 6000.0, pkQ = 1.0, pkDb = 0.0, pk2F = 4000.0, pk2Q = 1.0, pk2Db = 0.0, hiF = 14000.0, hiDb = 0.0;
        if (s.type == MicType::Condenser) { loF = 90.0; loDb = 5.8; pkF = 6280.0; pkQ = 3.0; pkDb = -3.4; pk2F = 4000.0; pk2Q = 0.84; pk2Db = -2.5; hiDb = 10.0; }
        if (s.type == MicType::Ribbon)    { loF = 63.0; loDb = 8.5; pkF = 7080.0; pkQ = 0.51; pkDb = -5.6; pk2F = 3580.0; pk2Q = 3.0; pk2Db = 0.7; hiDb = 8.2; }
        const double prox = s.type == MicType::Ribbon ? 1.6 : 1.0;   // figure-8: more bass tip-up close in

        bands[0].setup (T::LowShelf,  sampleRate, 180.0,  0.0, proxDb * (proxDb > 0.0 ? prox : 1.0));
        bands[1].setup (T::Peaking,   sampleRate, 300.0,  0.8, bodyDb);
        bands[2].setup (T::Peaking,   sampleRate, 4500.0, 1.2, presDb);
        bands[3].setup (T::HighShelf, sampleRate, 3500.0, 0.0, shelfDb);
        bands[4].setup (T::HighShelf, sampleRate, 7000.0, 0.0, airDb);
        bands[5].setup (T::HighShelf, sampleRate, hiF,    0.0, hiDb);
        bands[6].setup (T::Peaking,   sampleRate, pkF,    pkQ, pkDb);
        bands[8].setup (T::Peaking,   sampleRate, pk2F,   pk2Q, pk2Db);
        bands[9].setup (T::LowShelf,  sampleRate, loF,    0.0, loDb);
        bands[7].setup (T::LowPass,   sampleRate, lpHz,   -3.0);      // Q in dB: -3 = Butterworth
        useLowPass = lpHz < 19000.0;

        physical = physicalMicEnabled && fft != nullptr;
        if (physical)
        {   // position and distance from the cone model instead of the EQ approximation above
            const float pattern = s.type == MicType::Ribbon ? 1.0f : 0.5f;   // figure-8 or cardioid
            bands[0].setup (T::LowShelf,  sampleRate, 250.0,  0.0, proximityDb (s, pattern));
            bands[1].setup (T::Peaking,   sampleRate, 300.0,  0.8, 0.0);
            bands[2].setup (T::Peaking,   sampleRate, 4500.0, 1.2, 0.0);
            bands[3].setup (T::HighShelf, sampleRate, 3500.0, 0.0, 0.0);
            bands[4].setup (T::HighShelf, sampleRate, 7000.0, 0.0, 0.0);
            useLowPass = false;
            const bool atRef = std::abs (s.position - MicSettings::kRefPosition) < 1e-4f
                            && std::abs (s.distance - MicSettings::kRefDistance) < 1e-4f;
            (void) atRef;
            firDirty = true;
            if (force) sinceDesign = minInterval;
            updateFir (leader);
        }

        // Level trim: moving the mic mostly changes the tone, not the volume. About 80 % of
        // the measured level change is made up (the cap is a bit louder, the edge and a
        // ribbon a bit quieter), so it still feels natural. Exactly 0 dB at the reference.
        const double typeLevelDb = s.type == MicType::Ribbon ? -1.3 : s.type == MicType::Condenser ? -0.9 : 0.0;
        const double levelDb = physical ? typeLevelDb : 2.3 * toCap - 2.7 * toEdge + typeLevelDb - 0.4 * further;
        trim = (float) std::pow (10.0, -0.8 * levelDb / 20.0);
    }

    inline float process (float x) noexcept
    {
        if (sinceDesign < minInterval) ++sinceDesign;
        if (physical && (firOn || fadeLeft > 0)) x = fir (x);
        for (int i = 0; i < 7; ++i) x = bands[(size_t) i].process (x);
        x = bands[8].process (x);
        x = bands[9].process (x);
        return (useLowPass ? bands[7].process (x) : x) * trim;
    }

private:
    static constexpr float kGrilleM = 0.012f;   // grille cloth in front of the rim plane

    static float micX (const MicSettings& m, const ConeSpec& c) { return m.position * c.a; }
    static float micZ (const MicSettings& m) { return kGrilleM + MicSettings::distanceCm (m.distance) * 0.01f; }

    // proximity bass, relative to the reference distance, for the mic's pattern
    static double proximityDb (const MicSettings& m, float pattern)
    {
        const ConeSpec c = coneSpecFor (m.cone);
        MicSettings r = m; r.position = MicSettings::kRefPosition; r.distance = MicSettings::kRefDistance;
        auto dist = [&] (const MicSettings& q) { const float x = micX (q, c), z = micZ (q) + 0.5f * c.depth; return std::sqrt (x * x + z * z); };
        auto tilt = [&] (float R) { return 20.0 * std::log10 (proximityGain (100.0f, R, pattern) / proximityGain (1000.0f, R, pattern)); };
        return tilt (dist (m)) - tilt (dist (r));
    }

    // The cone at this mic spot relative to the reference spot, as a short minimum-phase FIR.
    void designFir (const MicSettings& m, float pattern, bool atRef)
    {
        using C = std::complex<float>;
        const int N = 1 << fftOrder, K = N / 2 + 1;
        float* next = h[1 - cur];
        if (atRef)
        {
            std::fill (next, next + kMaxFir, 0.0f);
            next[0] = 1.0f;
        }
        else
        {
            const ConeSpec c = coneSpecFor (m.cone);
            const int key = m.cone * 10 + (pattern > 0.75f ? 1 : 0);
            if (key != refKey)
            {
                conePressure (c, MicSettings::kRefPosition * c.a, kGrilleM + MicSettings::distanceCm (MicSettings::kRefDistance) * 0.01f,
                              pattern, freqs.data(), K, pRef.data());
                refKey = key;
            }
            conePressure (c, micX (m, c), micZ (m), pattern, freqs.data(), K, pCur.data());
            for (int k = 0; k < K; ++k)
                magDb[(size_t) k] = 20.0f * std::log10 (std::max (1e-9f, std::abs (pCur[(size_t) k])) / std::max (1e-9f, std::abs (pRef[(size_t) k])));
            // light smoothing (about 1/12 octave) and limits, so a deep comb notch stays musical
            for (int k = 0; k < K; ++k)
            {
                const int w = std::max (0, (int) (0.03f * (float) k));
                float acc = 0.0f; int n = 0;
                for (int j = std::max (0, k - w); j <= std::min (K - 1, k + w); ++j) { acc += magDb[(size_t) j]; ++n; }
                smooth[(size_t) k] = std::clamp (acc / (float) n, -20.0f, 12.0f);
            }
            // moving the mic changes the tone more than the level: the same loudness for what a
            // guitar cabinet puts out (pink, rolled off below 100 Hz and above 5 kHz, with the
            // usual presence hump around 2.5 kHz)
            double num = 0.0, den = 0.0;
            for (int k = 1; k < K; ++k)
            {
                const double f = freqs[(size_t) k];
                const double oct = std::log2 (f / 2500.0);
                const double w = (1.0 / f) * (f * f / (f * f + 1e4)) / (1.0 + std::pow (f / 5000.0, 4.0))
                               * (1.0 + 3.0 * std::exp (-oct * oct / 0.5));
                num += std::pow (10.0, smooth[(size_t) k] / 10.0) * w;
                den += w;
            }
            const float mean = den > 0.0 ? (float) (10.0 * std::log10 (num / den)) : 0.0f;
            // minimum phase from the magnitude (real cepstrum)
            for (int k = 0; k < K; ++k) spec[(size_t) k] = C ((smooth[(size_t) k] - mean) * 0.11512925f, 0.0f);   // ln(10)/20
            for (int k = K; k < N; ++k) spec[(size_t) k] = spec[(size_t) (N - k)];
            fft->perform (spec.data(), work.data(), true);            // cepstrum
            for (int n = 1; n < N / 2; ++n) work[(size_t) n] *= 2.0f;
            for (int n = N / 2 + 1; n < N; ++n) work[(size_t) n] = 0.0f;
            fft->perform (work.data(), scratch.data(), false);
            for (auto& v : scratch) v = std::exp (v);
            fft->perform (scratch.data(), work.data(), true);
            std::fill (next, next + kMaxFir, 0.0f);
            const int fade = firLen / 4;
            for (int n = 0; n < firLen; ++n)
            {
                float g = 1.0f;
                if (n >= firLen - fade) g = 0.5f * (1.0f + std::cos (3.14159265f * (float) (n - (firLen - fade)) / (float) fade));
                next[n] = work[(size_t) n].real() * g;
            }
        }
        if (! firOn)
        {   // the FIR was off: fade in from a plain pass-through
            std::fill (h[cur], h[cur] + kMaxFir, 0.0f);
            h[cur][0] = 1.0f;
        }
        cur = 1 - cur;
        fadeLeft = firOn || ! atRef ? 2 * firLen : 0;
        firOn = ! atRef;
    }

    // the cone design for the current settings: copied from the leader once it has it, or
    // worked out here (at most every 30 ms: a knob being turned doesn't redo it every block)
    void updateFir (const MicFilter* leader)
    {
        if (! physical) { firDirty = false; return; }
        if (leader != nullptr)
        {
            if (! leader->firDirty && leader->settings == settings) { copyFir (*leader); firDirty = false; }
            return;
        }
        if (sinceDesign < minInterval) return;
        const float pattern = settings.type == MicType::Ribbon ? 1.0f : 0.5f;
        const bool atRef = std::abs (settings.position - MicSettings::kRefPosition) < 1e-4f
                        && std::abs (settings.distance - MicSettings::kRefDistance) < 1e-4f;
        designFir (settings, pattern, atRef);
        sinceDesign = 0;
        firDirty = false;
    }

    void copyFir (const MicFilter& o)
    {
        std::copy (&o.h[0][0], &o.h[0][0] + 2 * kMaxFir, &h[0][0]);
        cur = o.cur; fadeLeft = o.fadeLeft; firOn = o.firOn; firLen = o.firLen;
    }

    inline float fir (float x) noexcept
    {
        hist[histPos] = x;
        hist[histPos + kMaxFir] = x;
        const float* xs = hist + histPos + kMaxFir;      // xs[-n] = x[n samples ago]
        auto dot = [&] (const float* c) { float acc = 0.0f; for (int n = 0; n < firLen; ++n) acc += c[n] * xs[-n]; return acc; };
        float y = dot (h[cur]);
        if (fadeLeft > 0)
        {
            const float g = (float) fadeLeft / (float) (2 * firLen);
            y = y * (1.0f - g) + dot (h[1 - cur]) * g;
            --fadeLeft;
        }
        histPos = (histPos + 1) % kMaxFir;
        return y;
    }

    static constexpr int kMaxFir = 256;
    int firLen = 128, fftOrder = 9;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<std::complex<float>> spec, work, scratch, pCur, pRef;
    std::vector<float> freqs, magDb, smooth;
    int refKey = -1;
    float h[2][kMaxFir] {};
    int cur = 0, fadeLeft = 0;
    bool firOn = false, physical = false;
    float hist[2 * kMaxFir + 1] {};
    int histPos = 0;
    int sinceDesign = 0, minInterval = 1440;
    bool firDirty = false, pendingForce = false;

    double sampleRate = 48000;
    MicSettings settings;
    Biquad bands[10];
    bool useLowPass = false;
    float trim = 1.0f;
};

} // namespace amp
