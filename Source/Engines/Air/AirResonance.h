#pragma once
#include "../../Utilities/DSPUtilities.h"

namespace aerona
{
/** Three coupled modes of the cassotto / tone chamber. */
struct AirResonance
{
    struct Settings { float freq = 620, amount = .3f, width = .5f, character = .3f; };
    Svf m[3][2]; float sr = 48000;
    void prepare (float r) { sr = r; reset(); }
    void reset() noexcept { for (auto& a : m) for (auto& b : a) b.reset(); }
    void process (const Settings& s, float* L, float* R, int n) noexcept
    {
        // character: 0 = wooden box (near-harmonic, damped) ... 1 = metal pipe (stretched, ringing)
        const float ratio[3] = { 1.0f, lerp (2.1f, 2.76f, s.character), lerp (3.3f, 5.4f, s.character) };
        const float q = lerp (14.0f, 0.9f, std::sqrt (s.width)) * lerp (0.7f, 1.6f, s.character);
        const float g[3] = { 1.0f, lerp (0.45f, 0.8f, s.character), lerp (0.22f, 0.6f, s.character) };
        for (int k = 0; k < 3; ++k) { m[k][0].set (s.freq * ratio[k], q, sr); m[k][1].set (s.freq * ratio[k] * 1.013f, q, sr); }
        const float dry = 1.0f - 0.55f * s.amount, wet = s.amount * 1.5f / std::sqrt (1.0f + 0.25f * q);
        for (int i = 0; i < n; ++i)
        {
            float a = 0, b = 0;
            for (int k = 0; k < 3; ++k) { a += g[k] * m[k][0].tick (L[i]).bp;  b += g[k] * m[k][1].tick (R[i]).bp; }
            L[i] = dry * L[i] + wet * a;  R[i] = dry * R[i] + wet * b;
        }
    }
};
} // namespace aerona
