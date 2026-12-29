// NAM Capture checks and speed measurement, without JUCE.
//   nam_test                               checks (exit code 1 on failure)
//   nam_test bench <prefix> [model.nam..]   processing time as a share of one CPU core's real time;
//                                          renders each network to <prefix><model>.f32 for comparisons
#include "../Source/amps/NamModel.h"
#include "dsp.h"
#include "get_dsp.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <functional>
#include <random>
#include <string>
#include <vector>
#include <limits>

using nlohmann::json;
using amp::NamModel;

// ---- test models: random weights, the shapes of real captures ----
static json withRandomWeights (json j, size_t count, float scale, float headScale)
{
    std::mt19937 rng (7);
    std::vector<float> w (count);
    for (auto& v : w) v = scale * ((float) (rng() % 200001) / 100000.0f - 1.0f);
    w.back() = headScale;
    j["weights"] = w;
    j["version"] = "0.5.4";
    j["sample_rate"] = 48000;
    return j;
}

// "Standard" / "Lite" / "Nano" captures from NAM's first generation (Tanh)
static json a1Model (int ch1, int ch2, std::vector<int> d1, std::vector<int> d2, const char* act = "Tanh")
{
    auto layer = [&] (int in, int ch, int head, const std::vector<int>& d, bool bias)
    {
        return json { { "input_size", in }, { "condition_size", 1 }, { "head_size", head }, { "channels", ch }, { "kernel_size", 3 },
                      { "dilations", d }, { "activation", act }, { "gated", false }, { "head_bias", bias } };
    };
    json j { { "architecture", "WaveNet" },
             { "config", { { "layers", json::array ({ layer (1, ch1, ch2, d1, false), layer (ch1, ch2, 1, d2, true) }) },
                           { "head", nullptr }, { "head_scale", 0.02 } } } };
    auto count = [] (int in, int ch, int head, size_t layers, bool bias)
    { return (size_t) (in * ch) + layers * (size_t) (3 * ch * ch + ch + ch + ch * ch + ch) + (size_t) (ch * head + (bias ? head : 0)); };
    return withRandomWeights (j, count (1, ch1, ch2, d1.size(), false) + count (ch1, ch2, 1, d2.size(), true) + 1, 0.35f, 0.05f);
}
static json a1Standard() { const std::vector<int> d { 1, 2, 4, 8, 16, 32, 64, 128, 256, 512 }; return a1Model (16, 8, d, d); }
static json a1Lite()     { return a1Model (12, 6, { 1, 2, 4, 8, 16, 32, 64 }, { 128, 256, 512, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512 }); }
static json a1Nano()     { return a1Model (4, 2, { 1, 2, 4, 8, 16, 32, 64 }, { 128, 256, 512, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512 }); }

// second generation (LeakyReLU, 23 layers)
static json a2Model (int ch)
{
    const std::vector<int> k { 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 15, 15, 6, 6, 6, 6, 6, 6, 6 };
    const std::vector<int> d { 1, 3, 7, 17, 41, 101, 239, 1, 3, 7, 17, 41, 101, 239, 1, 13, 1, 3, 7, 17, 41, 101, 239 };
    json act = json::array();
    size_t n = (size_t) ch;
    for (int ks : k) { act.push_back ({ { "type", "LeakyReLU" }, { "negative_slope", 0.01 } }); n += (size_t) (ks * ch * ch + ch + ch + ch * ch + ch); }
    json layer { { "input_size", 1 }, { "condition_size", 1 }, { "channels", ch }, { "bottleneck", ch }, { "kernel_sizes", k }, { "dilations", d },
                 { "activation", act }, { "head", { { "out_channels", 1 }, { "kernel_size", 16 }, { "bias", true } } },
                 { "layer1x1", { { "active", true }, { "groups", 1 } } } };
    json j { { "architecture", "WaveNet" }, { "config", { { "layers", json::array ({ layer }) }, { "head", nullptr }, { "head_scale", 0.02 } } } };
    j = withRandomWeights (j, n + (size_t) (16 * ch + 1) + 1, 0.12f, 0.05f);
    j["version"] = "0.7.0";
    return j;
}

static json lstmModel (int hidden)
{
    json j { { "architecture", "LSTM" }, { "config", { { "input_size", 1 }, { "hidden_size", hidden }, { "num_layers", 1 } } } };
    return withRandomWeights (j, (size_t) (4 * hidden * (1 + hidden) + 4 * hidden + 2 * hidden + hidden + 1), 0.6f, 0.0f);
}

static std::unique_ptr<nam::DSP> load (const json& j)
{
    auto dsp = nam::get_dsp (j);
    dsp->ResetAndPrewarm (48000.0, NamModel::kMaxModelBlock);
    return dsp;
}

// plucked-string-like test signal, about as hot as a guitar DI
static std::vector<float> guitar (double fs, double seconds, double hz = 110.0, double start = 0.0)
{
    std::vector<float> v ((size_t) (fs * seconds), 0.0f);
    for (size_t i = (size_t) (start * fs); i < v.size(); ++i)
    {
        const double t = std::fmod ((double) i / fs - start, 0.5);
        double s = 0.0;
        for (int h = 1; h <= 12; ++h) s += std::sin (2.0 * 3.14159265358979 * hz * h * t) / h * std::exp (-t * (2.0 + h));
        v[i] = (float) (0.25 * s);
    }
    return v;
}

static double share (const std::function<void()>& f, double seconds)
{
    double best = 1e9;
    for (int r = 0; r < 5; ++r)
    {
        const auto t0 = std::chrono::steady_clock::now();
        f();
        best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count());
    }
    return 100.0 * best / seconds;
}

static std::vector<float> renderNet (nam::DSP& d, const std::vector<float>& in, int block)
{
    std::vector<float> out (in.size()), x = in;
    for (size_t i = 0; i < in.size(); i += (size_t) block)
    {
        float* ip = x.data() + i; float* op = out.data() + i;
        d.process (&ip, &op, (int) std::min<size_t> ((size_t) block, in.size() - i));
    }
    return out;
}

// ---- before / after comparison: with NAM_TEST_BASELINE this file also builds against v2.2.2 ----
static int bench (int argc, char** argv)
{
    std::vector<std::pair<std::string, json>> models { { "A1-standard-random", a1Standard() }, { "A1-lite-random", a1Lite() }, { "A1-nano-random", a1Nano() },
                                                       { "A2-random", a2Model (8) }, { "LSTM-1x16-random", lstmModel (16) } };
    const std::string prefix = argv[0];   // renders go to <prefix><model>.f32
    for (int i = 1; i < argc; ++i)
    {
        std::ifstream f (argv[i]);
        const std::string path = argv[i], file = path.substr (path.find_last_of ("/\\") + 1);
        models.emplace_back (file, json::parse (f));
    }
    const double secs = 2.0, fs = 192000.0;   // 48 kHz with SKUNK's 4x oversampling
    const auto dry = guitar (48000.0, secs);
    const auto l = guitar (fs, secs), other = guitar (fs, secs, 165.0, 0.1);
    for (auto& [name, j] : models)
    {
        {
            auto d = load (j);
            const auto o = renderNet (*d, dry, 64);
            std::ofstream (prefix + name + ".f32", std::ios::binary).write ((const char*) o.data(), (std::streamsize) (o.size() * sizeof (float)));
        }
        NamModel a, b;
        for (auto* m : { &a, &b }) m->prepare (fs, 2048);
       #if NAM_TEST_BASELINE
        a.setModel (load (j), -18.0); b.setModel (load (j), -18.0);
        auto pair = [&] (float* x, float* y, int n) { a.process (x, n); b.process (y, n); };
       #else
        NamModel::setModelPair (a, b, load (j), load (j), -18.0);
        auto pair = [&] (float* x, float* y, int n) { NamModel::processPair (a, b, x, y, n); };
       #endif
        auto run = [&] (int block, const std::vector<float>* right)
        {
            auto x = l, y = right != nullptr ? *right : l;
            const int n = block * 4;
            for (size_t i = 0; i + (size_t) n <= x.size(); i += (size_t) n)
                if (right != nullptr) pair (x.data() + i, y.data() + i, n); else a.process (x.data() + i, n);
        };
        struct Case { const char* what; const std::vector<float>* right; };
        for (const Case& c : { Case { "mono", nullptr }, Case { "dual, same on both sides", &l }, Case { "dual, true stereo", &other } })
        {
            std::printf ("%-28s %-26s", name.c_str(), c.what);
            for (int block : { 16, 32, 64, 128, 256 })
            {
                run (block, c.right);   // settle
                std::printf ("  %4d: %6.2f%%", block, share ([&] { run (block, c.right); }, secs));
            }
            std::printf ("\n");
        }
    }
    return 0;
}

#if ! NAM_TEST_BASELINE
#include "simd_kernels.h"

static int failures = 0;
static void check (bool ok, const std::string& what)
{
    std::printf ("  [%s] %s\n", ok ? "ok" : "FAIL", what.c_str());
    if (! ok) ++failures;
}

static double maxDiff (const std::vector<float>& a, const std::vector<float>& b, size_t from = 0, size_t to = (size_t) -1)
{
    double d = 0.0;
    for (size_t i = from; i < std::min (to, a.size()); ++i) d = std::max (d, std::abs ((double) a[i] - b[i]));
    return d;
}
static double relativeDb (const std::vector<float>& a, const std::vector<float>& b)
{
    double e = 0.0, s = 0.0;
    for (size_t i = 0; i < a.size(); ++i) { const double d = (double) a[i] - b[i]; e += d * d; s += (double) a[i] * a[i]; }
    return 10.0 * std::log10 ((e + 1e-30) / (s + 1e-30));
}

// first-generation ConvNet: a kind of model that can't hand its state over
static json convNetModel()
{
    json j { { "architecture", "ConvNet" }, { "config", { { "channels", 8 }, { "dilations", { 1, 2, 4, 8 } }, { "batchnorm", false }, { "activation", "Tanh" } } } };
    return withRandomWeights (j, (size_t) ((2 * 8 + 8) + 3 * (2 * 64 + 8) + 9), 0.4f, 0.0f);
}

static const std::vector<std::pair<std::string, json>>& testModels()
{
    static const std::vector<std::pair<std::string, json>> m { { "A1 standard", a1Standard() }, { "A1 lite", a1Lite() }, { "A1 nano", a1Nano() },
                                                               { "A2", a2Model (8) }, { "A2 lite", a2Model (3) }, { "LSTM", lstmModel (16) }, { "ConvNet", convNetModel() } };
    return m;
}

// The fast kernels (where this processor has them) sound like the plain code, at any block size.
static void checkKernels()
{
    std::printf ("kernels: %s\n", nam::kernels::available() ? "in use" : "not on this processor");
    const auto in = guitar (48000.0, 1.0);
    for (auto& [name, j] : testModels())
    {
        nam::kernels::set_enabled (false);
        const auto plain = renderNet (*load (j), in, 64);
        nam::kernels::set_enabled (true);
        double worst = -400.0;
        for (int block : { 1, 7, 16, 64, 250, 256 }) worst = std::max (worst, relativeDb (plain, renderNet (*load (j), in, block)));
        bool finite = true; double peak = 0.0;
        for (float v : plain) { finite &= std::isfinite (v); peak = std::max (peak, (double) std::abs (v)); }
        std::printf ("%-12s largest difference %.1f dB relative to the sound (peak %.3f)\n", name.c_str(), worst, peak);
        check (finite && peak > 1e-4 && worst < -90.0, name + ": same sound with and without the fast kernels, at every block size");
    }
}

// Dual Mono against two captures that never share anything.
static void checkDualMono()
{
    const double fs = 192000.0;
    const auto a = guitar (fs, 7.0), b = guitar (fs, 7.0, 165.0, 0.07);
    auto at = [&] (double s) { return (size_t) (s * fs) + 5; };   // + 5: never on a block boundary
    for (auto& [name, j] : testModels())
    {
        const bool canShare = name != "ConvNet";
        NamModel l, r, refL, refR;
        for (auto* m : { &l, &r, &refL, &refR })
        {
            m->prepare (fs, 2048);
            m->setParam (NamModel::InputP, 3.0f); m->setParam (NamModel::TrebleP, 7.0f);
        }
        NamModel::setModelPair (l, r, load (j), load (j), -18.0);
        refL.setModel (load (j), -18.0); refR.setModel (load (j), -18.0);

        // 0-2 s the same on both sides, 2-3 s different, 3-5.5 s the same again, then different
        std::vector<float> x = a, y = a;
        for (size_t i = at (2.0); i < at (3.0); ++i) y[i] = b[i];
        for (size_t i = at (5.5); i < y.size(); ++i) y[i] = b[i];
        auto rx = x, ry = y;
        std::mt19937 rng (3);
        bool shared1 = false, apart = false, shared2 = false, apart2 = false;
        for (size_t i = 0; i < x.size();)
        {
            const int n = (int) std::min<size_t> (x.size() - i, 4 * (1 + rng() % 500));   // any block size
            NamModel::processPair (l, r, x.data() + i, y.data() + i, n);
            refL.process (rx.data() + i, n); refR.process (ry.data() + i, n);
            i += (size_t) n;
            const double t = (double) i / fs;
            if (t > 1.5 && t < 1.9) shared1 = r.isFollowing();
            if (t > 2.1 && t < 2.9) apart = ! r.isFollowing();
            if (t > 5.0 && t < 5.4) shared2 = r.isFollowing();
            if (t > 5.6) apart2 = ! r.isFollowing();
        }
        const double left = maxDiff (rx, x), first = maxDiff (ry, y, 0, at (4.0)), all = maxDiff (ry, y);
        std::printf ("%-12s left %.1e, right up to the second sharing %.1e, right in all %.1e\n", name.c_str(), left, first, all);
        check (shared1 == canShare && shared2 == canShare && apart && apart2, name + ": shares one capture exactly while the sides are the same");
        check (left == 0.0 && first == 0.0, name + ": when the sides part, the right side goes on bit for bit as if it had always run");
        check (relativeDb (ry, y) < -90.0, name + ": sharing again changes nothing audible");

        // Dual Mono switched on while playing: the left side has history, the right side starts fresh
        for (auto* m : { &r, &refR })
        {   // the right side's knobs are only set once it runs
            m->setParam (NamModel::InputP, 0.0f); m->setParam (NamModel::TrebleP, 5.0f);
            m->reset();
            m->setParam (NamModel::InputP, 3.0f); m->setParam (NamModel::TrebleP, 7.0f);
        }
        x = a; y = a; rx = x; ry = y;
        for (auto& v : y) v *= 1.000004f;   // a gate that opened at another time: its gain stops this far apart
        for (size_t i = at (4.0); i < y.size(); ++i) y[i] = b[i];
        ry = y;
        bool shared = false, early = false;
        for (size_t i = 0; i + 512 <= x.size(); i += 512)
        {
            NamModel::processPair (l, r, x.data() + i, y.data() + i, 512);
            refL.process (rx.data() + i, 512); refR.process (ry.data() + i, 512);
            if ((double) i / fs < 0.9) early |= r.isFollowing();
            if ((double) i / fs > 3.0 && (double) i / fs < 3.9) shared = r.isFollowing();
        }
        std::printf ("%-12s switched on while playing: right %.1e (%.1f dB relative to the sound)\n", name.c_str(), maxDiff (ry, y), relativeDb (ry, y));
        // (an LSTM may never quite forget where it started; then both sides rightly go on by themselves)
        check (! early && (shared == canShare || name == "LSTM") && relativeDb (ry, y) < -90.0 && maxDiff (rx, x) == 0.0, name + ": switching Dual Mono on while playing");
    }

    {   // silence, then a stereo recording starts: nothing of the left side may leak to the right
        NamModel l, r, refR;
        for (auto* m : { &l, &r, &refR }) m->prepare (fs, 2048);
        NamModel::setModelPair (l, r, load (a1Standard()), load (a1Standard()), -18.0);
        refR.setModel (load (a1Standard()), -18.0);
        auto x = guitar (fs, 4.0, 110.0, 2.0), y = guitar (fs, 4.0, 165.0, 2.0), ry = y;
        bool shared = false;
        for (size_t i = 0; i + 1024 <= x.size(); i += 1024)
        {
            NamModel::processPair (l, r, x.data() + i, y.data() + i, 1024);
            refR.process (ry.data() + i, 1024);
            if ((double) i / fs < 1.9) shared = r.isFollowing();
        }
        check (shared && ! r.isFollowing() && maxDiff (ry, y) == 0.0, "a stereo take after silence: the right side is right from its first sample");

        // another capture is loaded while one serves both sides
        x = guitar (fs, 6.0); y = x;
        double apart = 0.0; bool followed = false;
        const auto other = guitar (fs, 6.0, 165.0);
        for (size_t i = (size_t) (fs * 4.0); i < y.size(); ++i) y[i] = other[i];
        refR.reset();
        for (size_t i = 0; i + 1024 <= x.size(); i += 1024)
        {
            if (i == 1024 * 375)
            {
                followed = r.isFollowing();
                NamModel::setModelPair (l, r, load (a2Model (8)), load (a2Model (8)), -18.0);
            }
            NamModel::processPair (l, r, x.data() + i, y.data() + i, 1024);
            for (int k = 0; k < 1024; ++k)
            {
                if (! std::isfinite (y[i + (size_t) k])) apart = 1.0;
                if ((double) i / fs > 1.9 && (double) i / fs < 3.9) apart = std::max (apart, (double) std::abs (x[i + (size_t) k] - y[i + (size_t) k]));
            }
        }
        check (followed && apart < 2.0e-5 && ! r.isFollowing(), "loading another capture while sharing");
    }
}

static void timeHandover()
{
    for (auto& [name, j] : testModels())
    {
        auto x = load (j), y = load (j);
        double worst = 0.0, sum = 0.0; int n = 0; bool ok = true;
        std::vector<float> buf (64, 0.1f);
        for (int i = 0; i < 400; ++i)
        {
            float* ip = buf.data(); std::vector<float> out (64); float* op = out.data();
            x->process (&ip, &op, 64);
            const auto t0 = std::chrono::steady_clock::now();
            ok &= y->CopyStateFrom (*x);
            const double us = std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count();
            if (i >= 100) { sum += us; ++n; worst = std::max (worst, us); }
        }
        std::printf ("%-12s handing the state over: %s, %.0f us (longest %.0f us)\n", name.c_str(), ok ? "yes" : "not supported", sum / n, worst);
    }
}
#endif

int main (int argc, char** argv)
{
    if (argc > 2 && std::string (argv[1]) == "bench") return bench (argc - 2, argv + 2);
   #if ! NAM_TEST_BASELINE
    checkKernels();
    checkDualMono();
    timeHandover();
    std::printf (failures == 0 ? "all checks passed\n" : "%d checks FAILED\n", failures);
    return failures == 0 ? 0 : 1;
   #else
    return 0;
   #endif
}
