#pragma once
#include "../Utilities/DSPUtilities.h"

namespace aerona
{
/** Mid/side width, balance and an allpass-decorrelated spread that stays mono compatible. */
struct StereoProcessor
{
    FracDelay a[2]; float sr = 48000, w = 1, b = 0, sp = 0;
    void prepare (float r) { sr = r; for (auto& x : a) x.prepare ((int) (r * 0.03f)); reset(); }
    void reset() noexcept { for (auto& x : a) x.reset(); }
    void process (float width, float balance, float spread, float* L, float* R, int n) noexcept
    {
        const float iw = (width - w) / (float) n, ib = (balance - b) / (float) n, is = (spread - sp) / (float) n;
        for (int i = 0; i < n; ++i)
        {
            w += iw; b += ib; sp += is;
            const float m = 0.5f * (L[i] + R[i]);  float s = 0.5f * (L[i] - R[i]) * w;
            float x = m;
            for (int k = 0; k < 2; ++k)
            {
                const float z = a[k].read ((k ? 0.0113f : 0.0071f) * sr), v = x - 0.6f * z;
                a[k].push (v);  x = z + 0.6f * v;
            }
            s += 0.55f * sp * x;                      // cancels when summed to mono
            L[i] = (m + s) * std::min (1.0f, 1.0f - b);  R[i] = (m - s) * std::min (1.0f, 1.0f + b);
        }
    }
};
} // namespace aerona
