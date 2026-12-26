#pragma once
#include "../Utilities/DSPUtilities.h"

namespace aerona
{
/** Cross-fed stereo delay with damped, saturating feedback and tape-style drift. */
struct Delay
{
    static constexpr float kMaxSeconds = 4.0f;
    FracDelay d[2]; float sr = 48000, len = 10000, ph = 0, lp[2] {}, hp[2] {};
    void prepare (float r) { sr = r; for (auto& x : d) x.prepare ((int) (r * kMaxSeconds) + 512); len = 0.3f * r; reset(); }
    void reset() noexcept { for (auto& x : d) x.reset(); lp[0] = lp[1] = hp[0] = hp[1] = 0; }
    void process (float seconds, float fb, float mix, float mod, const float* sendL, const float* sendR, float* L, float* R, int n) noexcept
    {
        const float target = std::clamp (seconds, 0.005f, kMaxSeconds - 0.02f) * sr;
        const float slew = 1.0f - std::exp (-1.0f / (0.12f * sr)), damp = 1.0f - std::exp (-kTwoPi * 5200.0f / sr), cut = 1.0f - std::exp (-kTwoPi * 90.0f / sr);
        for (int i = 0; i < n; ++i)
        {
            len += (target - len) * slew;
            ph += 0.63f / sr; if (ph >= 1) ph -= 1;
            const float m = mod * 0.0035f * sr;
            const float a = d[0].read (len + m * (1.0f + std::sin (kTwoPi * ph))), b = d[1].read (len * 1.0f + m * (1.0f + std::cos (kTwoPi * ph)));
            lp[0] += damp * (a - lp[0]);  lp[1] += damp * (b - lp[1]);
            hp[0] += cut * (lp[0] - hp[0]);  hp[1] += cut * (lp[1] - hp[1]);
            const float fa = softClip (fb * (lp[0] - hp[0])), fb2 = softClip (fb * (lp[1] - hp[1]));
            const float inL = L[i] * mix + sendL[i], inR = R[i] * mix + sendR[i];
            d[0].push (0.75f * inL + 0.25f * inR + 0.3f * fa + 0.7f * fb2);
            d[1].push (0.45f * inR + 0.15f * inL + 0.7f * fa + 0.3f * fb2);
            L[i] += a;  R[i] += b;
        }
    }
};
} // namespace aerona
