#pragma once
#include "../Utilities/DSPUtilities.h"

namespace aerona
{
/** Three-tap ensemble with two modulation speeds, after classic string-machine choruses. */
struct Chorus
{
    FracDelay d[2]; float sr = 48000, p1 = 0, p2 = 0, lp[2] {}, depthNow = .5f;
    void prepare (float r) { sr = r; for (auto& x : d) x.prepare ((int) (r * 0.05f)); reset(); }
    void reset() noexcept { for (auto& x : d) x.reset(); lp[0] = lp[1] = 0; }
    void process (float rate, float depth, float mix, float* L, float* R, int n) noexcept
    {
        const float w1 = rate / sr, w2 = rate * 6.3f / sr, ms = sr * 0.001f, damp = 1.0f - std::exp (-kTwoPi * 7500.0f / sr);
        for (int i = 0; i < n; ++i)
        {
            depthNow += 0.0008f * (depth - depthNow);
            p1 += w1; if (p1 >= 1) p1 -= 1;   p2 += w2; if (p2 >= 1) p2 -= 1;
            d[0].push (L[i]); d[1].push (R[i]);
            float wet[2] {};
            for (int t = 0; t < 3; ++t)
            {
                const float ph = (float) t / 3.0f;
                const float m = 4.2f * std::sin (kTwoPi * (p1 + ph)) + 0.35f * std::sin (kTwoPi * (p2 + ph));
                const float len = (9.0f + (float) t * 1.7f + depthNow * m) * ms;
                wet[0] += d[0].read (len) * (t == 2 ? 0.35f : 0.65f);
                wet[1] += d[1].read (len + 0.9f * ms) * (t == 0 ? 0.35f : 0.65f) ;
            }
            for (int k = 0; k < 2; ++k) lp[k] += damp * (wet[k] * 0.62f - lp[k]);
            const float dry = 1.0f - 0.5f * mix;
            L[i] = dry * L[i] + mix * lp[0];  R[i] = dry * R[i] + mix * lp[1];
        }
    }
};
} // namespace aerona
