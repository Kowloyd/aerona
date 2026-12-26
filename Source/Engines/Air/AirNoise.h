#pragma once
#include "../../Utilities/DSPUtilities.h"

namespace aerona
{
/** Per-voice procedural leak noise: density-controlled source, colour and key-tracked resonance. */
struct AirNoise
{
    struct Frame { float gain = 0, color = .5f, density = 1, modulation = .4f, resonance = .15f, noteHz = 220; };
    Rng rng; Svf colL, colR, resL, resR; float gainNow = 0;
    void seed (std::uint32_t s) noexcept { rng.seed (s); }
    void reset() noexcept { colL.reset(); colR.reset(); resL.reset(); resR.reset(); gainNow = 0; }

    /** `opening` is the reed aperture in [-1, 1]; noise pulses with it as in a real slot. */
    void render (const Frame& f, const float* opening, float* L, float* R, int n, float sr) noexcept
    {
        const float hz = 180.0f * std::exp2 (6.4f * f.color);
        colL.set (hz, 0.6f, sr);  colR.set (hz * 1.04f, 0.6f, sr);
        const float q = 1.0f + 22.0f * f.resonance * f.resonance;
        resL.set (f.noteHz * 2.0f, q, sr);  resR.set (f.noteHz * 3.0f, q, sr);
        const float prob = f.density * f.density * f.density + 0.0008f, comp = std::min (9.0f, 1.0f / std::sqrt (prob));
        const float inc = (f.gain - gainNow) / (float) n, rs = f.resonance, hiMix = f.color;
        for (int i = 0; i < n; ++i)
        {
            gainNow += inc;
            float a = 0, b = 0;
            if (rng.uni() < prob) { a = rng.bi() * comp; b = rng.bi() * comp; }
            const auto ca = colL.tick (a), cb = colR.tick (b);
            float x = lerp (ca.lp * 1.6f, ca.bp + 0.5f * ca.hp, hiMix), y = lerp (cb.lp * 1.6f, cb.bp + 0.5f * cb.hp, hiMix);
            x = lerp (x, resL.tick (x).bp * 2.2f, rs);  y = lerp (y, resR.tick (y).bp * 2.2f, rs);
            const float g = gainNow * (1.0f - f.modulation * (0.5f - 0.5f * opening[i]));
            L[i] += x * g;  R[i] += y * g;
        }
    }
};
} // namespace aerona
