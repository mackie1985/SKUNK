// NAM Capture checks and speed measurement, without JUCE.
//   nam_test                      checks (exit code 1 on failure)
//   nam_test bench [model.nam..]  processing time, as a share of one CPU core's real time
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

// lets the bench go back to the math library's tanh
struct Act : nam::activations::Activation
{
    void apply (float*, long) override {}
    static Ptr swapTanh (Ptr p) { std::swap (_activations["Tanh"], p); return p; }
};
struct LibTanh : nam::activations::Activation
{
    void apply (float* d, long n) override { for (long i = 0; i < n; ++i) d[i] = std::tanh (d[i]); }
};
struct EigenTanh : nam::activations::Activation
{
    void apply (float* d, long n) override { Eigen::Map<Eigen::ArrayXf> a (d, n); a = a.tanh(); }
};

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

static void diffDb (const char* what, const std::vector<float>& a, const std::vector<float>& b)
{
    double e = 0, s = 0, pk = 0;
    for (size_t i = 0; i < a.size(); ++i) { const double d = (double) a[i] - b[i]; e += d * d; s += (double) a[i] * a[i]; pk = std::max (pk, std::abs (d)); }
    std::printf ("  difference %-22s %7.1f dB relative to the sound, peak %.2e (level %.1f dB)\n", what, 10.0 * std::log10 ((e + 1e-30) / (s + 1e-30)), pk,
                 10.0 * std::log10 (s / (double) a.size() + 1e-30));
}

static int bench (int argc, char** argv)
{
    std::vector<std::pair<std::string, json>> models { { "A1 standard (random)", a1Standard() }, { "A1 lite (random)", a1Lite() }, { "A1 nano (random)", a1Nano() },
                                                       { "A2 full (random)", a2Model (8) }, { "LSTM 1x16 (random)", lstmModel (16) } };
    for (int i = 0; i < argc; ++i)
    {
        std::ifstream f (argv[i]);
        models.emplace_back (argv[i], json::parse (f));
    }
    const double secs = 2.0;
    const auto in = guitar (48000.0, secs);
    auto lib = std::make_shared<LibTanh>(); auto eig = std::make_shared<EigenTanh>();
    for (auto& [name, j] : models)
    {
        std::printf ("%s\n", name.c_str());
        std::vector<float> ref;
        struct V { const char* n; std::shared_ptr<nam::activations::Activation> t; bool fast; };
        for (const V& v : { V { "library tanh (now)", lib, false }, V { "fast_tanh", nullptr, true }, V { "Eigen tanh", eig, false } })
        {
            nam::activations::Activation::Ptr old;
            if (v.fast) nam::activations::Activation::enable_fast_tanh();
            else old = Act::swapTanh (v.t);
            auto d = load (j);
            std::printf ("  network, %-20s", v.n);
            for (int b : { 16, 32, 64, 128, 256 })
                std::printf (" %4d: %5.2f%%", b, share ([&] { renderNet (*d, in, b); }, secs));
            std::printf ("\n");
            auto d2 = load (j);
            const auto o = renderNet (*d2, in, 64);
            if (ref.empty()) ref = o; else diffDb (v.n, ref, o);
            if (v.fast) nam::activations::Activation::disable_fast_tanh(); else Act::swapTanh (old);
        }
        // the whole amp slot: resampling, EQ
        const auto os = guitar (192000.0, secs);
        NamModel m; m.prepare (192000.0, 2048); m.setModel (load (j), -18.0);
        std::printf ("  amp slot at 4x oversampling   ");
        for (int b : { 16, 32, 64, 128, 256 })
            std::printf (" %4d: %5.2f%%", b, share ([&] { auto x = os; for (size_t i = 0; i + (size_t) b * 4 <= x.size(); i += (size_t) b * 4) m.process (x.data() + i, b * 4); }, secs));
        std::printf ("\n");
    }
    return 0;
}

int main (int argc, char** argv)
{
    if (argc > 1 && std::string (argv[1]) == "bench") return bench (argc - 2, argv + 2);
    return 0;
}
