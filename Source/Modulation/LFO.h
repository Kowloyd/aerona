#pragma once
#include "../Utilities/DSPUtilities.h"

namespace aerona
{
/** Note-division length in quarter notes; index matches AERONA_DIV. */
inline double divisionBeats (int i) noexcept
{
    static constexpr double b[] = { 16, 8, 4, 2, 4.0 / 3, 1.5, 1, 2.0 / 3, .75, .5, 1.0 / 3, .25, 1.0 / 6, .125 };
    return b[std::clamp (i, 0, 13)];
}

struct LFO
{
    double phase = 0; long cycle = 0; Rng rng; float a = 0, b = 0, value = 0;
    void prepare (std::uint32_t seed) { rng.seed (seed); a = rng.bi(); b = rng.bi(); phase = 0; cycle = 0; }

    /** Free-running when `beats` < 0, otherwise locked to song position. */
    float tick (int wave, float hz, double beats, double beatLen, float offset, float dt) noexcept
    {
        long c = cycle;
        if (beats >= 0) { const double p = beats / beatLen; c = (long) std::floor (p); phase = p - std::floor (p); }
        else            { phase += hz * dt; if (phase >= 1.0) { phase -= std::floor (phase); ++c; } }
        if (c != cycle) { cycle = c; a = b; b = rng.bi(); }
        double q = phase + offset; q -= std::floor (q);
        const float t = (float) q;
        float v = 0;
        switch (wave)
        {
            case 0: v = std::sin (kTwoPi * t); break;
            case 1: v = 1.0f - 4.0f * std::abs (t - 0.5f); break;
            case 2: v = 2.0f * t - 1.0f; break;
            case 3: v = 1.0f - 2.0f * t; break;
            case 4: v = t < 0.5f ? 1.0f : -1.0f; break;
            case 5: { const float x = (float) phase; v = lerp (a, b, x * x * (3.0f - 2.0f * x)); break; }
            default: v = a; break;
        }
        value += (v - value) * std::min (1.0f, dt * 900.0f);       // de-click hard edges
        return value;
    }
};
} // namespace aerona
