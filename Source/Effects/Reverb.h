#pragma once
#include "../Utilities/DSPUtilities.h"

namespace aerona
{
/** Eight-line modulated feedback delay network with Hadamard mixing and allpass diffusion. */
struct Reverb
{
    FracDelay line[8], ap[2][3], pre[2]; float sr = 48000, damp[8] {}, len[8] {}, ph = 0; Svf hp[2]; float dcz[2] {};
    void prepare (float r)
    {
        sr = r;
        for (auto& l : line) l.prepare ((int) (r * 0.36f));
        for (auto& c : ap) for (auto& a : c) a.prepare ((int) (r * 0.04f));
        for (auto& p : pre) p.prepare ((int) (r * 0.12f));
        for (int i = 0; i < 8; ++i) len[i] = r * 0.05f;
        reset();
    }
    void reset() noexcept
    {
        for (auto& l : line) l.reset();
        for (auto& c : ap) for (auto& a : c) a.reset();
        for (auto& p : pre) p.reset();
        for (auto& d : damp) d = 0;
        hp[0].reset(); hp[1].reset();
    }
    void process (int mode, float size, float decay, float damping, float mix, const float* sendL, const float* sendR, float* L, float* R, int n) noexcept
    {
        struct M { float scale, preMs, diff, bright, mod; };
        static constexpr M modes[4] = { { .34f, 3, .55f, 9000, .3f }, { 1.0f, 22, .68f, 7000, .7f }, { .6f, 9, .72f, 11000, .4f }, { 1.55f, 38, .74f, 5200, 1.6f } };
        static constexpr float base[8] = { .0311f, .0373f, .0431f, .0487f, .0563f, .0617f, .0697f, .0787f };
        static constexpr float apMs[2][3] = { { 4.77f, 7.13f, 11.9f }, { 5.21f, 6.67f, 12.7f } };
        const auto& m = modes[std::clamp (mode, 0, 3)];
        const float sc = m.scale * lerp (0.55f, 1.6f, size);
        const float dc = 1.0f - std::exp (-kTwoPi * std::min (sr * 0.4f, m.bright * std::exp2 (-3.2f * damping + 0.6f)) / sr);
        float target[8], g[8];
        for (int k = 0; k < 8; ++k) { target[k] = base[k] * sc * sr; g[k] = std::pow (10.0f, -3.0f * base[k] * sc / decay); }
        hp[0].set (70, .7f, sr); hp[1].set (70, .7f, sr);
        const float slew = 1.0f - std::exp (-1.0f / (0.25f * sr)), dry = 1.0f - 0.45f * mix * mix, wetG = 0.42f;
        for (int i = 0; i < n; ++i)
        {
            pre[0].push (L[i] * mix + sendL[i]);  pre[1].push (R[i] * mix + sendR[i]);
            float in[2] = { pre[0].read (m.preMs * 0.001f * sr), pre[1].read (m.preMs * 0.001f * sr) };
            for (int c = 0; c < 2; ++c)
            {
                in[c] = hp[c].tick (in[c]).hp;
                for (int k = 0; k < 3; ++k)
                {
                    const float z = ap[c][k].read (apMs[c][k] * 0.001f * sr * (0.6f + 0.4f * m.scale)), v = in[c] - m.diff * z;
                    ap[c][k].push (v);  in[c] = z + m.diff * v;
                }
            }
            ph += 0.37f / sr; if (ph >= 1) ph -= 1;
            const float lfo = std::sin (kTwoPi * ph), lfo2 = std::cos (kTwoPi * ph);
            float y[8];
            for (int k = 0; k < 8; ++k)
            {
                len[k] += (target[k] - len[k]) * slew;
                const float o = line[k].read (len[k] + 0.00022f * sr * m.mod * (1.0f + ((k & 1) ? lfo : lfo2) * ((k & 2) ? 1.0f : -1.0f)));
                damp[k] += dc * (o * g[k] - damp[k]);
                y[k] = damp[k];
            }
            const float wl = y[0] - y[2] + y[4] - y[6], wr = y[1] - y[3] + y[5] - y[7];
            for (int s = 1; s < 8; s <<= 1)
                for (int a = 0; a < 8; a += 2 * s)
                    for (int b = a; b < a + s; ++b) { const float p = y[b], q = y[b + s]; y[b] = p + q; y[b + s] = p - q; }
            for (int k = 0; k < 8; ++k) line[k].push (0.35355339f * y[k] + 0.5f * in[k & 1]);
            L[i] = dry * L[i] + wetG * wl;  R[i] = dry * R[i] + wetG * wr;
        }
    }
};
} // namespace aerona
