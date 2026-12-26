#pragma once
// AERONA - shared DSP helpers. No JUCE, no platform headers: plain C++20.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#if defined(__SSE__) || defined(_M_X64)
 #include <xmmintrin.h>
 #define AERONA_SSE 1
#endif

namespace aerona
{
inline constexpr float  kPi     = 3.14159265358979323846f;
inline constexpr float  kTwoPi  = 2.0f * kPi;
inline constexpr int    kMaxVoices = 16;
inline constexpr int    kLayers    = 4;     // reed generators per voice
inline constexpr int    kMaxChunk  = 64;    // largest control-rate slice

inline float clamp01 (float x) noexcept                    { return std::clamp (x, 0.0f, 1.0f); }
inline float lerp    (float a, float b, float t) noexcept  { return a + (b - a) * t; }
inline float dbToGain (float db) noexcept                  { return db <= -59.9f ? 0.0f : std::pow (10.0f, db * 0.05f); }
inline float semis   (float st) noexcept                   { return std::exp2 (st / 12.0f); }
inline float noteToHz (float n) noexcept                   { return 440.0f * std::exp2 ((n - 69.0f) / 12.0f); }

/** One-pole coefficient reaching 63 % of the target after `seconds`. */
inline float poleCoeff (float seconds, float rate) noexcept
{
    return seconds <= 1.0e-5f ? 1.0f : 1.0f - std::exp (-1.0f / (seconds * rate));
}

/** Bounded rational tanh; monotonic and always inside [-1, 1]. */
inline float softClip (float x) noexcept
{
    x = std::clamp (x, -3.0f, 3.0f);
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}

/** Flush-to-zero for the lifetime of the object (x86 and ARM64). */
class ScopedFlushDenormals
{
public:
    ScopedFlushDenormals() noexcept
    {
       #if AERONA_SSE
        saved = _mm_getcsr();  _mm_setcsr (saved | 0x8040u);
       #elif defined(__aarch64__)
        asm volatile ("mrs %0, fpcr" : "=r" (saved));
        const std::uint64_t v = saved | (1ull << 24);
        asm volatile ("msr fpcr, %0" : : "r" (v));
       #endif
    }
    ~ScopedFlushDenormals() noexcept
    {
       #if AERONA_SSE
        _mm_setcsr (saved);
       #elif defined(__aarch64__)
        asm volatile ("msr fpcr, %0" : : "r" (saved));
       #endif
    }
    ScopedFlushDenormals (const ScopedFlushDenormals&) = delete;
    ScopedFlushDenormals& operator= (const ScopedFlushDenormals&) = delete;
private:
   #if AERONA_SSE
    unsigned int saved = 0;
   #elif defined(__aarch64__)
    std::uint64_t saved = 0;
   #endif
};

/** Small, fast, deterministic generator; every consumer owns one. */
struct Rng
{
    std::uint32_t s = 0x9E3779B9u;
    void seed (std::uint32_t v) noexcept      { s = v * 2654435761u + 0x9E3779B9u; if (s == 0) s = 1; next(); next(); }
    std::uint32_t next() noexcept             { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() noexcept                      { return (float) (next() >> 8) * (1.0f / 16777216.0f); }
    float bi() noexcept                       { return uni() * 2.0f - 1.0f; }
};

inline float hash01 (std::uint32_t a, std::uint32_t b = 0) noexcept
{
    std::uint32_t h = a * 374761393u + b * 668265263u + 1274126177u;
    h = (h ^ (h >> 13)) * 1274126177u;  h ^= h >> 16;
    return (float) (h >> 8) * (1.0f / 16777216.0f);
}

/** Band-limited random walk used for drift, instability and turbulence. */
struct SlowNoise
{
    Rng rng; float target = 0, value = 0, phase = 1;
    void seed (std::uint32_t v) noexcept { rng.seed (v); target = rng.bi(); }
    float tick (float rateHz, float dt) noexcept
    {
        phase += rateHz * dt;
        if (phase >= 1.0f) { phase -= std::floor (phase); target = rng.bi(); }
        value += (target - value) * std::min (1.0f, rateHz * dt * 3.0f);
        return value;
    }
};

/** Topology-preserving state-variable filter (low/band/high available together). */
struct Svf
{
    float g = 0.1f, k = 1.0f, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
    void set (float hz, float q, float sr) noexcept
    {
        g = std::tan (kPi * std::clamp (hz, 10.0f, sr * 0.45f) / sr);
        k = 1.0f / std::max (0.3f, q);
        a1 = 1.0f / (1.0f + g * (g + k));  a2 = g * a1;  a3 = g * a2;
    }
    void reset() noexcept { ic1 = ic2 = 0; }
    struct Out { float lp, bp, hp; };
    Out tick (float x) noexcept
    {
        const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;  ic2 = 2.0f * v2 - ic2;
        return { v2, v1, x - k * v1 - v2 };
    }
};

/** Integer-length stereo delay used for latency alignment. */
struct AlignDelay
{
    std::vector<float> l, r; int w = 0, mask = 0;
    void prepare (int maxLen) { int n = 1; while (n < maxLen + 1) n <<= 1; l.assign ((size_t) n, 0); r = l; mask = n - 1; w = 0; }
    void reset() noexcept     { std::fill (l.begin(), l.end(), 0.0f); std::fill (r.begin(), r.end(), 0.0f); }
    void process (float* L, float* R, int n, int delay) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            l[(size_t) w] = L[i];  r[(size_t) w] = R[i];
            const auto rd = (size_t) ((w - delay) & mask);
            L[i] = l[rd];  R[i] = r[rd];
            w = (w + 1) & mask;
        }
    }
};

/** Fractional delay line, linear interpolation. */
struct FracDelay
{
    std::vector<float> b; int w = 0, mask = 0;
    void prepare (int maxLen) { int n = 1; while (n < maxLen + 4) n <<= 1; b.assign ((size_t) n, 0); mask = n - 1; w = 0; }
    void reset() noexcept     { std::fill (b.begin(), b.end(), 0.0f); }
    void push (float x) noexcept { b[(size_t) w] = x; w = (w + 1) & mask; }
    float read (float d) const noexcept
    {
        d = std::clamp (d, 1.0f, (float) (mask - 2));
        const int i = (int) d;  const float f = d - (float) i;
        const float a = b[(size_t) ((w - i) & mask)], c = b[(size_t) ((w - i - 1) & mask)];
        return a + (c - a) * f;
    }
};
} // namespace aerona
