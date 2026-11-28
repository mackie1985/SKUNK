// Offline renderer for the JUCE-free DSP core.
// Mirrors the plugin signal chain:
//   input gain -> gate -> 4x up -> AmpModel -> 4x down -> cabinet -> output gain -> limiter
//
// Usage: amp_render_test <in.f32> <out.f32> <amp-index> <id=value>... [cab=N] [out=-10] [in=0] [gate=-90] [lim=1]
// in/out are raw mono float32 at 48 kHz.
#include "../Source/amps/AmpRegistry.h"
#include "../Source/dsp/Cabinet.h"
#include "../Source/dsp/Dynamics.h"
#include <cstdio>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>

using namespace amp;

static std::vector<float> lowpassKernel (int taps, double cutoff) // cutoff as fraction of fs
{
    std::vector<float> h ((size_t) taps);
    const int M = taps - 1;
    double sum = 0;
    for (int n = 0; n < taps; ++n)
    {
        const double x = n - M / 2.0;
        const double sinc = x == 0 ? 2 * cutoff : std::sin (2 * kPi * cutoff * x) / (kPi * x);
        const double w = 0.42 - 0.5 * std::cos (2 * kPi * n / M) + 0.08 * std::cos (4 * kPi * n / M);
        h[(size_t) n] = (float) (sinc * w); sum += sinc * w;
    }
    for (auto& v : h) v = (float) (v / sum);
    return h;
}

static std::vector<float> convolve (const std::vector<float>& x, const std::vector<float>& h)
{
    std::vector<float> y (x.size(), 0.0f);
    const size_t d = h.size() / 2;
    for (size_t i = 0; i < x.size(); ++i)
    {
        double acc = 0;
        for (size_t k = 0; k < h.size(); ++k)
        {
            const long j = (long) i + (long) d - (long) k;
            if (j >= 0 && j < (long) x.size()) acc += h[k] * x[(size_t) j];
        }
        y[i] = (float) acc;
    }
    return y;
}

int main (int argc, char** argv)
{
    if (argc < 4) { std::fprintf (stderr, "usage: %s in.f32 out.f32 ampIndex [id=v ...]\n", argv[0]); return 1; }
    FILE* f = std::fopen (argv[1], "rb");
    if (! f) { std::perror ("in"); return 1; }
    std::vector<float> in;
    float buf[4096]; size_t r;
    while ((r = std::fread (buf, sizeof (float), 4096, f)) > 0) in.insert (in.end(), buf, buf + r);
    std::fclose (f);

    const double fs = 48000.0; const int OS = 4;
    auto model = ampFactories().at ((size_t) std::atoi (argv[3]))();
    auto specs = model->params();
    model->prepare (fs * OS, 512);

    int cabType = Cab::Closed4x12; bool useLimiter = true; float outDb = -10.0f, inDb = 0.0f, gateDb = -90.0f;
    for (int a = 4; a < argc; ++a)
    {
        std::string s = argv[a]; auto eq = s.find ('=');
        if (eq == std::string::npos) continue;
        std::string k = s.substr (0, eq); float v = std::stof (s.substr (eq + 1));
        if (k == "cab") cabType = (int) v;
        else if (k == "out") outDb = v;
        else if (k == "in") inDb = v;
        else if (k == "gate") gateDb = v;
        else if (k == "lim") useLimiter = v > 0.5f;
        else for (size_t i = 0; i < specs.size(); ++i) if (specs[i].id == k) model->setParam ((int) i, v);
    }
    model->reset();

    NoiseGate gate; gate.prepare (fs); gate.setThresholdDb (gateDb);
    for (auto& x : in) x = gate.process (x * dbToGain (inDb));

    // 4x up (zero-stuff + FIR), amp, 4x down
    auto h = lowpassKernel (255, 0.5 / OS * 0.92);
    std::vector<float> up (in.size() * OS, 0.0f);
    for (size_t i = 0; i < in.size(); ++i) up[i * OS] = in[i] * OS;
    up = convolve (up, h);
    for (size_t s = 0; s < up.size(); s += 512)
        model->process (up.data() + s, (int) std::min<size_t> (512, up.size() - s));
    up = convolve (up, h);
    std::vector<float> out (in.size());
    for (size_t i = 0; i < out.size(); ++i) out[i] = up[i * OS];

    Cabinet cab; cab.prepare (fs); cab.setType (cabType);
    Compressor lim; lim.prepare (fs); lim.set (-3.0f, 0.0f, 20.0f, 0.002f, 0.1f);
    const float og = dbToGain (outDb);
    float peak = 0;
    for (auto& x : out)
    {
        x = cab.process (x) * og;
        if (useLimiter) x = lim.process (x);
        if (! std::isfinite (x)) { std::fprintf (stderr, "non-finite sample!\n"); return 2; }
        peak = std::max (peak, std::abs (x));
    }

    FILE* o = std::fopen (argv[2], "wb");
    std::fwrite (out.data(), sizeof (float), out.size(), o);
    std::fclose (o);
    std::printf ("%s: %zu samples, peak %.3f\n", model->name().c_str(), out.size(), peak);
    return 0;
}
