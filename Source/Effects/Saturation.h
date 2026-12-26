#pragma once
#include "../Utilities/DSPUtilities.h"

namespace aerona
{
/** Asymmetric tanh stage. Eco: direct. Normal: first-order antiderivative anti-aliasing.
    High: ADAA inside a 2x polyphase half-band oversampler (minimum phase, no reported latency). */
struct Saturation
{
    struct Channel
    {
        float x1 = 0, dc = 0, tone = 0; double F1 = 0;
        struct Ap { float x = 0, y = 0; float tick (float in, float a) noexcept { const float o = x + a * (in - y); x = in; y = o; return o; } };
        Ap up[2][2], dn[2][2]; float dnPrev = 0;
    } ch[2];
    float sr = 48000;
    void prepare (float r) { sr = r; reset(); }
    void reset() noexcept { ch[0] = {}; ch[1] = {}; }

    static double logCosh (double x) noexcept { const double a = std::abs (x); return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453; }
    static float shape (Channel& c, float x, bool adaa) noexcept
    {
        if (! adaa) return std::tanh (x);
        const double F = logCosh (x), d = (double) x - c.x1;
        const float y = std::abs (d) > 1.0e-3 ? (float) ((F - c.F1) / d) : std::tanh (0.5f * (x + c.x1));
        c.F1 = F; c.x1 = x;
        return y;
    }
    void process (int quality, float drive, float tone, float mix, float* L, float* R, int n) noexcept
    {
        const float g = std::exp2 (drive * 5.0f), bias = 0.18f * drive, comp = std::exp2 (-drive * 2.4f) * 1.05f;
        const float tc = 1.0f - std::exp (-kTwoPi * (900.0f * std::exp2 (4.4f * tone)) / sr);
        static constexpr float k0[2] = { 0.07986642623635751f, 0.5453536510711322f }, k1[2] = { 0.28382934487410993f, 0.8344118914807379f };
        float* io[2] = { L, R };
        for (int k = 0; k < 2; ++k)
        {
            auto& c = ch[k];
            for (int i = 0; i < n; ++i)
            {
                const float x = io[k][i], in = x * g + bias;
                float y;
                if (quality < 2) y = shape (c, in, quality == 1);
                else
                {
                    const float a = c.up[0][1].tick (c.up[0][0].tick (in, k0[0]), k0[1]);
                    const float b = c.up[1][1].tick (c.up[1][0].tick (in, k1[0]), k1[1]);
                    const float ya = shape (c, a, true), yb = shape (c, b, true);
                    const float p = c.dn[0][1].tick (c.dn[0][0].tick (yb, k0[0]), k0[1]);
                    const float q = c.dn[1][1].tick (c.dn[1][0].tick (ya, k1[0]), k1[1]);
                    y = 0.5f * (p + q);
                }
                c.dc += 0.0006f * (y - c.dc);
                y = (y - c.dc) * comp;
                c.tone += tc * (y - c.tone);
                io[k][i] = lerp (x, c.tone, mix);
            }
        }
    }
};
} // namespace aerona
