// Added by SKUNK (not part of NeuralAmpModelerCore). See simd_kernels.h.
#include "simd_kernels.h"

#include <atomic>

#if defined(__x86_64__) || defined(_M_X64)
  #define NAM_KERNELS_AVX2 1
  #include <immintrin.h>
  #if defined(_MSC_VER)
    #include <intrin.h>
  #endif
#elif defined(__aarch64__) || defined(_M_ARM64)
  #define NAM_KERNELS_NEON 1
  #include <arm_neon.h>
#endif

// The file is compiled with the same flags as the rest; only these functions may use AVX2. (With
// a compiler flag for the whole file, inline functions of the standard library could end up as
// AVX2 code in the final binary and crash older processors.)
#if defined(_MSC_VER) && !defined(__clang__)
  #define NAM_TARGET
  #define NAM_INLINE static __forceinline
#elif NAM_KERNELS_AVX2
  #define NAM_TARGET __attribute__((target("avx2,fma")))
  #define NAM_INLINE static inline __attribute__((always_inline, target("avx2,fma")))
#else
  #define NAM_TARGET
  #define NAM_INLINE static inline __attribute__((always_inline))
#endif

namespace nam
{
namespace kernels
{
namespace
{
std::atomic<bool> g_enabled{true};

#if NAM_KERNELS_AVX2
bool detect()
{
  #if defined(_MSC_VER) && !defined(__clang__)
  int r[4];
  __cpuid(r, 0);
  if (r[0] < 7)
    return false;
  __cpuidex(r, 1, 0);
  const bool fma = (r[2] & (1 << 12)) != 0, osxsave = (r[2] & (1 << 27)) != 0, avx = (r[2] & (1 << 28)) != 0;
  if (!fma || !osxsave || !avx || (_xgetbv(0) & 6) != 6)
    return false;
  __cpuidex(r, 7, 0);
  return (r[1] & (1 << 5)) != 0;
  #else
  __builtin_cpu_init();
  return __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma");
  #endif
}

using V = __m256;
using Mask = __m256i;
constexpr int L = 8;

alignas(32) const int kMaskBits[16] = {-1, -1, -1, -1, -1, -1, -1, -1, 0, 0, 0, 0, 0, 0, 0, 0};
NAM_INLINE Mask first(int n) { return _mm256_loadu_si256(reinterpret_cast<const __m256i*>(kMaskBits + 8 - n)); }
NAM_INLINE V load(const float* p) { return _mm256_loadu_ps(p); }
NAM_INLINE V load(const float* p, Mask m) { return _mm256_maskload_ps(p, m); }
NAM_INLINE void store(float* p, V v) { _mm256_storeu_ps(p, v); }
NAM_INLINE void store(float* p, V v, Mask m) { _mm256_maskstore_ps(p, m, v); }
NAM_INLINE V all(const float* p) { return _mm256_broadcast_ss(p); }
NAM_INLINE V zero() { return _mm256_setzero_ps(); }
NAM_INLINE V add(V a, V b) { return _mm256_add_ps(a, b); }
NAM_INLINE V madd(V a, V b, V c) { return _mm256_fmadd_ps(a, b, c); } // a * b + c
NAM_INLINE void sum(float* out, V v)
{
  const __m128 q = _mm_add_ps(_mm256_castps256_ps128(v), _mm256_extractf128_ps(v, 1));
  const __m128 d = _mm_add_ps(q, _mm_movehl_ps(q, q));
  _mm_store_ss(out, _mm_add_ss(d, _mm_shuffle_ps(d, d, 1)));
}
NAM_INLINE void finish() { _mm256_zeroupper(); }
constexpr bool kPartial = true; // rows / columns that don't fill a register are covered
#elif NAM_KERNELS_NEON
bool detect()
{
  return true;
}

using V = float32x4_t;
struct Mask
{
};
constexpr int L = 4;

NAM_INLINE Mask first(int) { return {}; }
NAM_INLINE V load(const float* p) { return vld1q_f32(p); }
NAM_INLINE V load(const float* p, Mask) { return vld1q_f32(p); }
NAM_INLINE void store(float* p, V v) { vst1q_f32(p, v); }
NAM_INLINE void store(float* p, V v, Mask) { vst1q_f32(p, v); }
NAM_INLINE V all(const float* p) { return vld1q_dup_f32(p); }
NAM_INLINE V zero() { return vdupq_n_f32(0.0f); }
NAM_INLINE V add(V a, V b) { return vaddq_f32(a, b); }
NAM_INLINE V madd(V a, V b, V c) { return vfmaq_f32(c, a, b); }
NAM_INLINE void sum(float* out, V v) { *out = vaddvq_f32(v); }
NAM_INLINE void finish() {}
constexpr bool kPartial = false;
#endif

#if NAM_KERNELS_AVX2 || NAM_KERNELS_NEON

struct Job
{
  float* out;
  int out_ch, in_ch, taps, in_stride, frames;
  const float* const* w;
  const float* const* in;
  const float* bias;
  bool accumulate;
};

  #define NAM_REP1(X) X(0)
  #define NAM_REP2(X) NAM_REP1(X) X(1)
  #define NAM_REP4(X) NAM_REP2(X) X(2) X(3)
  #define NAM_REP6(X) NAM_REP4(X) X(4) X(5)
  #define NAM_REP8(X) NAM_REP6(X) X(6) X(7)

  // Every sum has a named variable (rather than an array) so that all compilers keep it in a register.

  // Two registers of rows, starting at row r; the second may be partly used (its first `used` rows).
  #define NAM_INIT2(n) \
    V a##n = bias_a, b##n = bias_b; \
    if (j.accumulate) \
    { \
      a##n = add(a##n, load(o + n * j.out_ch)); \
      b##n = Part ? add(b##n, load(o + n * j.out_ch + L, m)) : add(b##n, load(o + n * j.out_ch + L)); \
    }
  #define NAM_STEP2(n) \
    { \
      const V s = all(x + n * j.in_stride + c); \
      a##n = madd(wa, s, a##n); \
      b##n = madd(wb, s, b##n); \
    }
  #define NAM_DONE2(n) \
    store(o + n * j.out_ch, a##n); \
    if (Part) \
      store(o + n * j.out_ch + L, b##n, m); \
    else \
      store(o + n * j.out_ch + L, b##n);
  #define NAM_BLOCK2(COUNT) \
    for (; f + COUNT <= j.frames; f += COUNT) \
    { \
      float* o = j.out + f * j.out_ch + r; \
      NAM_REP##COUNT(NAM_INIT2) for (int k = 0; k < j.taps; k++) \
      { \
        const float* wk = j.w[k] + r; \
        const float* x = j.in[k] + f * j.in_stride; \
        for (int c = 0; c < j.in_ch; c++, wk += j.out_ch) \
        { \
          const V wa = load(wk), wb = Part ? load(wk + L, m) : load(wk + L); \
          NAM_REP##COUNT(NAM_STEP2) \
        } \
      } \
      NAM_REP##COUNT(NAM_DONE2) \
    }

template <bool Part>
NAM_TARGET void rows2(const Job& j, int r, int used)
{
  const Mask m = first(used);
  const V bias_a = j.bias ? load(j.bias + r) : zero();
  const V bias_b = j.bias ? (Part ? load(j.bias + r + L, m) : load(j.bias + r + L)) : zero();
  int f = 0;
  NAM_BLOCK2(6)
  NAM_BLOCK2(4)
  NAM_BLOCK2(2)
  NAM_BLOCK2(1)
  finish();
}

  // One register of rows, perhaps partly used.
  #define NAM_INIT1(n) \
    V a##n = bias_a; \
    if (j.accumulate) \
      a##n = Part ? add(a##n, load(o + n * j.out_ch, m)) : add(a##n, load(o + n * j.out_ch));
  #define NAM_STEP1(n) a##n = madd(wa, all(x + n * j.in_stride + c), a##n);
  #define NAM_DONE1(n) \
    if (Part) \
      store(o + n * j.out_ch, a##n, m); \
    else \
      store(o + n * j.out_ch, a##n);
  #define NAM_BLOCK1(COUNT) \
    for (; f + COUNT <= j.frames; f += COUNT) \
    { \
      float* o = j.out + f * j.out_ch + r; \
      NAM_REP##COUNT(NAM_INIT1) for (int k = 0; k < j.taps; k++) \
      { \
        const float* wk = j.w[k] + r; \
        const float* x = j.in[k] + f * j.in_stride; \
        for (int c = 0; c < j.in_ch; c++, wk += j.out_ch) \
        { \
          const V wa = Part ? load(wk, m) : load(wk); \
          NAM_REP##COUNT(NAM_STEP1) \
        } \
      } \
      NAM_REP##COUNT(NAM_DONE1) \
    }

template <bool Part>
NAM_TARGET void rows1(const Job& j, int r, int used)
{
  const Mask m = first(used);
  const V bias_a = j.bias ? (Part ? load(j.bias + r, m) : load(j.bias + r)) : zero();
  int f = 0;
  NAM_BLOCK1(8)
  NAM_BLOCK1(4)
  NAM_BLOCK1(2)
  NAM_BLOCK1(1)
  finish();
}

  // One output channel: dot products along the input channels.
  #define NAM_INIT0(n) V a##n = zero();
  #define NAM_STEP0(n) a##n = madd(wa, load(x + n * j.in_stride + c), a##n);
  #define NAM_REST0(n) a##n = madd(wa, load(x + n * j.in_stride + c, m), a##n);
  #define NAM_DONE0(n) sum(t + n, a##n);
  #define NAM_BLOCK0(COUNT) \
    for (; f + COUNT <= j.frames; f += COUNT) \
    { \
      NAM_REP##COUNT(NAM_INIT0) for (int k = 0; k < j.taps; k++) \
      { \
        const float* wk = j.w[k]; \
        const float* x = j.in[k] + f * j.in_stride; \
        int c = 0; \
        for (; c + L <= j.in_ch; c += L) \
        { \
          const V wa = load(wk + c); \
          NAM_REP##COUNT(NAM_STEP0) \
        } \
        if (c < j.in_ch) \
        { \
          const V wa = load(wk + c, m); \
          NAM_REP##COUNT(NAM_REST0) \
        } \
      } \
      float t[COUNT]; \
      NAM_REP##COUNT(NAM_DONE0) finish(); \
      for (int n = 0; n < COUNT; n++) \
        j.out[f + n] = t[n] + (j.bias ? j.bias[0] : 0.0f) + (j.accumulate ? j.out[f + n] : 0.0f); \
    }

NAM_TARGET void dot(const Job& j)
{
  const Mask m = first(j.in_ch % L);
  int f = 0;
  NAM_BLOCK0(8)
  NAM_BLOCK0(4)
  NAM_BLOCK0(1)
}

// Eigen 3.4's generic_fast_tanh_float (MPL2): tanh(x) = x * P(x^2) / Q(x^2) on [-7.9, 7.9].
NAM_TARGET void tanh_all(float* d, long n)
{
  #if NAM_KERNELS_AVX2
  const V lim = _mm256_set1_ps(7.90531110763549805f), nlim = _mm256_set1_ps(-7.90531110763549805f);
  const V tiny = _mm256_set1_ps(0.0004f), sign = _mm256_set1_ps(-0.0f);
  const V p1 = _mm256_set1_ps(4.89352455891786e-03f), p3 = _mm256_set1_ps(6.37261928875436e-04f),
          p5 = _mm256_set1_ps(1.48572235717979e-05f), p7 = _mm256_set1_ps(5.12229709037114e-08f),
          p9 = _mm256_set1_ps(-8.60467152213735e-11f), p11 = _mm256_set1_ps(2.00018790482477e-13f),
          p13 = _mm256_set1_ps(-2.76076847742355e-16f);
  const V q0 = _mm256_set1_ps(4.89352518554385e-03f), q2 = _mm256_set1_ps(2.26843463243900e-03f),
          q4 = _mm256_set1_ps(1.18534705686654e-04f), q6 = _mm256_set1_ps(1.19825839466702e-06f);
  for (long i = 0; i < n; i += L)
  {
    const Mask m = first(n - i >= L ? L : (int)(n - i));
    const V x0 = load(d + i, m);
    const V x = _mm256_max_ps(_mm256_min_ps(x0, lim), nlim);
    const V x2 = _mm256_mul_ps(x, x);
    V p = madd(x2, p13, p11);
    p = madd(x2, p, p9);
    p = madd(x2, p, p7);
    p = madd(x2, p, p5);
    p = madd(x2, p, p3);
    p = madd(x2, p, p1);
    p = _mm256_mul_ps(x, p);
    V q = madd(x2, q6, q4);
    q = madd(x2, q, q2);
    q = madd(x2, q, q0);
    const V small = _mm256_cmp_ps(_mm256_andnot_ps(sign, x), tiny, _CMP_LT_OQ);
    store(d + i, _mm256_blendv_ps(_mm256_div_ps(p, q), x, small), m);
  }
  finish();
  #else
  (void)d;
  (void)n;
  #endif
}

#endif
} // namespace

bool available()
{
#if NAM_KERNELS_AVX2 || NAM_KERNELS_NEON
  static const bool cpu = detect();
  return cpu && g_enabled.load(std::memory_order_relaxed);
#else
  return false;
#endif
}

void set_enabled(bool enabled)
{
  g_enabled.store(enabled);
}

bool conv(float* out, int out_ch, int in_ch, int taps, const float* const* w, const float* const* in, int in_stride,
          int frames, const float* bias, bool accumulate)
{
#if NAM_KERNELS_AVX2 || NAM_KERNELS_NEON
  if (!available())
    return false;
  if (!kPartial && (out_ch == 1 ? in_ch % L != 0 : out_ch % L != 0))
    return false;
  const Job j{out, out_ch, in_ch, taps, in_stride, frames, w, in, bias, accumulate};
  if (out_ch == 1 && in_ch > 1)
  {
    dot(j);
    return true;
  }
  int r = 0;
  for (; out_ch - r >= 2 * L; r += 2 * L)
    rows2<false>(j, r, L);
  const int left = out_ch - r;
  if (left > L)
    rows2<true>(j, r, left - L);
  else if (left == L)
    rows1<false>(j, r, L);
  else if (left > 0)
    rows1<true>(j, r, left);
  return true;
#else
  (void)out, (void)out_ch, (void)in_ch, (void)taps, (void)w, (void)in, (void)in_stride, (void)frames, (void)bias,
    (void)accumulate;
  return false;
#endif
}

bool tanh(float* data, long size)
{
#if NAM_KERNELS_AVX2
  if (!available())
    return false;
  tanh_all(data, size);
  return true;
#else
  (void)data, (void)size;
  return false;
#endif
}
} // namespace kernels
} // namespace nam
