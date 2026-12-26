#pragma once
#include "../Utilities/DSPUtilities.h"

namespace aerona
{
struct Filter
{
    Svf f[2]; float sr = 48000, hzNow = 1000;
    void prepare (float r) { sr = r; reset(); }
    void reset() noexcept { f[0].reset(); f[1].reset(); }
    void process (int type, float hz, float res, float drive, float* L, float* R, int n) noexcept
    {
        const float q = 0.6f + 11.0f * res * res;
        const float pre = 1.0f + 5.0f * drive, post = 1.0f / std::sqrt (pre);
        const float dw = std::min (1.0f, drive * 4.0f);
        float* ch[2] = { L, R };
        for (int c = 0; c < 2; ++c)
        {
            f[c].set (hz, q, sr);
            for (int i = 0; i < n; ++i)
            {
                float x = ch[c][i];
                x = lerp (x, softClip (x * pre) * post, dw);
                const auto o = f[c].tick (x);
                ch[c][i] = type == 0 ? o.lp : type == 1 ? o.hp : o.bp * f[c].k * 1.4f;
            }
        }
    }
};
} // namespace aerona
