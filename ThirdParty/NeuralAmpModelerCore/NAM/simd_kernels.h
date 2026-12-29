#pragma once
// Added by SKUNK (not part of NeuralAmpModelerCore).
//
// Hand-written kernels for the small matrix products and the tanh that take nearly all of a
// capture's time. On x86 they use AVX2 + FMA, chosen when the program runs, so the plug-in still
// starts (and sounds the same) on processors without them: there these functions return false and
// the caller goes on with Eigen. On Apple Silicon / ARM they use NEON, which is always present.

namespace nam
{
namespace kernels
{
/// \brief True when this processor can run the kernels (and they have not been switched off)
bool available();

/// \brief For tests and measurements: false makes every kernel decline its work
void set_enabled(bool enabled);

static constexpr int kMaxTaps = 64;

/// \brief out = bias + sum over taps of w[tap] * in[tap]   (added to out when accumulate is true)
///
/// All matrices are column-major. w[tap] is out_ch x in_ch; in[tap] is in_ch x frames with in_stride
/// floats between frames; out is out_ch x frames without gaps. bias (out_ch floats) may be nullptr.
/// \return false if nothing was done (kernels unavailable, or a size they don't cover)
bool conv(float* out, int out_ch, int in_ch, int taps, const float* const* w, const float* const* in, int in_stride,
          int frames, const float* bias, bool accumulate);

/// \brief data = tanh(data), accurate to about 1e-7 (the same rational function as Eigen's)
/// \return false if nothing was done
bool tanh(float* data, long size);
} // namespace kernels
} // namespace nam
