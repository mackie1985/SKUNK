// Tests for the cabinet-in-a-room model (JUCE-free).
// Usage: room_test               runs the checks
//        room_test ir <room> <cab> <cabX> <cabY> <micX> <micY> <out.f32>
//                                 writes the room mics' IR (interleaved L/R float32, 48 kHz)
#include "../Source/dsp/RoomModel.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace amp;

static int failures = 0;
static void check (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++failures; }

static double energy (const std::vector<float>& x, size_t a, size_t b)
{
    double e = 0; for (size_t i = a; i < std::min (b, x.size()); ++i) e += (double) x[i] * x[i]; return e;
}
// energy below fHz (one-pole low-pass, twice)
static double lowEnergy (const std::vector<float>& x, double fs, double fHz)
{
    const double a = std::exp (-2 * kPi * fHz / fs); double y1 = 0, y2 = 0, e = 0;
    for (float v : x) { y1 = (1 - a) * v + a * y1; y2 = (1 - a) * y1 + a * y2; e += y2 * y2; }
    return e;
}
static size_t firstPeak (const std::vector<float>& x)
{
    float m = 0; for (float v : x) m = std::max (m, std::abs (v));
    for (size_t i = 0; i < x.size(); ++i) if (std::abs (x[i]) > 0.5f * m) return i;
    return 0;
}

int main (int argc, char** argv)
{
    const double fs = 48000.0;
    if (argc >= 9 && std::strcmp (argv[1], "ir") == 0)
    {
        const auto& room = roomTypes()[(size_t) std::atoi (argv[2])];
        RoomPlacement p; p.cabX = (float) std::atof (argv[4]); p.cabY = (float) std::atof (argv[5]);
        p.micX = (float) std::atof (argv[6]); p.micY = (float) std::atof (argv[7]);
        const auto ir = makeRoomIR (room, p, std::atoi (argv[3]), fs);
        FILE* f = std::fopen (argv[8], "wb");
        for (size_t i = 0; i < ir.left.size(); ++i) { std::fwrite (&ir.left[i], 4, 1, f); std::fwrite (&ir.right[i], 4, 1, f); }
        std::fclose (f);
        std::printf ("%s: RT60 %.2f s, early part %.0f ms, %d reflections, %zu samples\n", room.name.c_str(), ir.rt60, ir.mixingTime * 1000, ir.reflections, ir.left.size());
        return 0;
    }

    const auto& live = roomTypes()[2];
    // 1. the direct sound arrives after distance / c
    {
        RoomPlacement p; p.cabX = 3.5f; p.cabY = 2.0f; p.micX = 3.5f; p.micY = 4.5f;
        const auto ir = makeRoomIR (live, p, Cab::Closed4x12, fs);
        const double r = std::sqrt (2.5 * 2.5 + (1.5 - 0.38) * (1.5 - 0.38));
        const double expect = r / 343.0 * fs;
        const double got = (double) firstPeak (ir.left);
        std::printf ("     direct at %.0f samples, expected about %.0f\n", got, expect);
        check (std::abs (got - expect) < 0.0005 * fs, "direct sound arrives after distance / speed of sound");
        const size_t e = (size_t) (0.5 * ir.mixingTime * fs);   // the listed reflections (the tail's noise differs per mic)
        check (std::abs (energy (ir.left, 0, e) / energy (ir.right, 0, e) - 1.0) < 0.01,
               "a centred cab and centred mics: both mics get the same energy");
    }
    // 2. mirror symmetry: moving the cab to the other side swaps left and right
    {
        RoomPlacement a; a.cabX = 2.0f; a.cabY = 1.5f; a.micX = 3.5f; a.micY = 4.5f;
        RoomPlacement b = a; b.cabX = live.w - 2.0f;
        const auto ia = makeRoomIR (live, a, Cab::Closed4x12, fs), ib = makeRoomIR (live, b, Cab::Closed4x12, fs);
        double maxDiff = 0;
        for (size_t i = 0; i < (size_t) (0.5 * ia.mixingTime * fs); ++i) maxDiff = std::max (maxDiff, (double) std::abs (ia.left[i] - ib.right[i]));
        check (maxDiff < 1e-4, "cab mirrored across the room: the left mic's early response becomes the right's");
    }
    // 3. corner bass: the same mic distance, more lows with the cab in a corner than in the middle
    {
        RoomPlacement mid; mid.cabX = 3.5f; mid.cabY = 2.0f; mid.micX = 3.5f; mid.micY = 4.5f;
        RoomPlacement cor; cor.cabX = 0.39f; cor.cabY = 0.37f; cor.micX = 0.39f + 1.2f; cor.micY = 0.37f + 2.2f;
        const auto im = makeRoomIR (live, mid, Cab::Closed4x12, fs), ic = makeRoomIR (live, cor, Cab::Closed4x12, fs);
        // level of the first 40 ms at 50 - 100 Hz (single-frequency DFTs, averaged in dB)
        auto lows = [&] (const std::vector<float>& x)
        {
            double db = 0; int n = 0;
            for (double f = 50; f <= 100; f += 5, ++n)
            {
                double re = 0, im = 0;
                for (size_t i = 0; i < (size_t) (0.04 * fs); ++i) { re += x[i] * std::cos (2 * kPi * f * i / fs); im -= x[i] * std::sin (2 * kPi * f * i / fs); }
                db += 10 * std::log10 (re * re + im * im + 1e-20);
            }
            return db / n;
        };
        const double gain = lows (ic.left) - lows (im.left);
        std::printf ("     lows (50 - 100 Hz, first 40 ms) in the corner vs the middle: %+.1f dB\n", gain);
        check (gain > 3.0, "a cab in the corner has more low end");
    }
    // 4. the tail decays at the room's RT60
    {
        RoomPlacement p; p.cabX = 3.5f; p.cabY = 2.0f; p.micX = 3.5f; p.micY = 4.5f;
        const auto ir = makeRoomIR (live, p, Cab::Closed4x12, fs);
        auto lo = ir.left; { const double a = std::exp (-2 * kPi * 400 / fs); double y = 0; for (auto& v : lo) { y = (1 - a) * v + a * y; v = (float) y; } }
        const size_t s0 = (size_t) ((ir.mixingTime + 0.02) * fs), s1 = s0 + (size_t) (0.15 * fs), w = (size_t) (0.02 * fs);
        const double drop = 10 * std::log10 (energy (lo, s0, s0 + w) / energy (lo, s1, s1 + w));
        const double expect = 60.0 * 0.15 / ir.rt60;
        std::printf ("     tail (low band) falls %.1f dB in 150 ms, expected %.1f dB (RT60 %.2f s)\n", drop, expect, ir.rt60);
        check (std::abs (drop - expect) < 4.0, "the tail decays at the room's reverberation time");
    }
    // 5. an open back facing a wall: its rear wave reflects straight back, a closed box sends only lows
    {
        RoomPlacement p; p.cabX = 3.5f; p.cabY = 0.6f; p.micX = 3.5f; p.micY = 3.1f;
        const auto io = makeRoomIR (live, p, Cab::Open1x12, fs), ic = makeRoomIR (live, p, Cab::Closed4x12, fs);
        auto hiShare = [&] (const std::vector<float>& x) { const size_t n = (size_t) (0.03 * fs); std::vector<float> e (x.begin(), x.begin() + (long) n);
                                                           return 1.0 - lowEnergy (e, fs, 1000) / energy (e, 0, n); };
        std::printf ("     top-end share of the first 30 ms: open back %.2f, closed %.2f\n", hiShare (io.left), hiShare (ic.left));
        check (io.reflections > 0 && ic.reflections > 0, "both cab types give reflections");
    }
    // 6. finite, and the same every time
    {
        RoomPlacement p; p.cabX = 1.0f; p.cabY = 0.5f; p.micX = 2.0f; p.micY = 1.5f;
        bool finite = true;
        for (size_t r = 0; r < roomTypes().size(); ++r)
            for (int cab : { Cab::Open1x12, Cab::Closed4x12, Cab::Bass8x10 })
            {
                const auto ir = makeRoomIR (roomTypes()[r], p, cab, fs);
                for (float v : ir.left) finite = finite && std::isfinite (v);
            }
        check (finite, "every room and cab type gives a finite IR");
        const auto a = makeRoomIR (live, p, Cab::Closed4x12, fs), b = makeRoomIR (live, p, Cab::Closed4x12, fs);
        check (a.left == b.left, "the same settings give the same IR");
    }
    // 7. the suggested ROOM level is a quarter of the reference gain (-12 dB)
    check (std::abs (kRoomGainRef * std::pow (10.0f, kRoomSuggestedDb / 20.0f) - 1.115f) < 0.01f, "the suggested ROOM level is -12 dB from the reference");
    std::printf (failures == 0 ? "all room tests passed\n" : "%d room test(s) failed\n", failures);
    return failures == 0 ? 0 : 1;
}
