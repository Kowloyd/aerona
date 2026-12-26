#pragma once
#include "../../Utilities/DSPUtilities.h"

namespace aerona
{
/** Maps the musical harmonic controls onto reed geometry.

    The reed tip moves almost sinusoidally (y = a sin p + b); what we hear is the flow through the
    slot it opens and closes. `bias` is the rest offset above the reed plate and `soft` the leakage
    around the tip: together they set how abruptly the flow is chopped, i.e. the spectrum.
    Partials decay like exp(-n * soft / a), so limiting `soft` from below also limits aliasing. */
struct ReedHarmonics
{
    float rich = .55f, balance = 0, oddEven = 0, upper = .6f, tilt = 0, instability = .1f;

    struct Shape { float bias, soft, odd, even, fund; };
    Shape shape (float wobble) const noexcept
    {
        Shape s;
        const float r = clamp01 (rich + 0.35f * instability * wobble);
        s.bias = lerp (0.88f, 0.30f, r);
        s.soft = 0.30f * std::pow (0.022f, clamp01 (upper + 0.3f * instability * wobble));
        const float body = lerp (0.25f, 1.0f, r) * std::exp2 (0.9f * balance);
        s.odd  = body * (oddEven < 0 ? 1.0f + 0.92f * oddEven : 1.0f);
        s.even = body * (oddEven > 0 ? 1.0f - 0.96f * oddEven : 1.0f);
        s.fund = lerp (0.60f, 0.05f, r) * std::exp2 (-1.3f * balance);
        return s;
    }
};

/** Gentle first-order tilt around 1.1 kHz, applied per voice. */
struct SpectralTilt
{
    float z[2] {};
    void reset() noexcept { z[0] = z[1] = 0; }
    void process (float tilt, float* L, float* R, int n, float sr) noexcept
    {
        const float c = 1.0f - std::exp (-kTwoPi * 1100.0f / sr), hi = std::exp2 (2.6f * tilt), lo = std::exp2 (-0.7f * tilt);
        for (int i = 0; i < n; ++i)
        {
            z[0] += c * (L[i] - z[0]);  z[1] += c * (R[i] - z[1]);
            L[i] = lo * z[0] + hi * (L[i] - z[0]);  R[i] = lo * z[1] + hi * (R[i] - z[1]);
        }
    }
};
} // namespace aerona
