#pragma once
// Per-layer distortion carried over from TROMBOZA: fuzz > wavefolder (4x oversampled) > crusher > ring > tone, plus clean low end.
#include "../Utilities/DSPUtilities.h"
#include "monolith/core/Oversampling.h"

namespace aerona
{
class Dirt
{
public:
    struct Settings { bool on = false; float fuzz = 0, fold = 0, crush = 0, ring = 0, ringHz = 60, toneHz = 20000, cleanLow = 0; };
    void prepare (float r) { sr = r; reset(); }
    void reset() noexcept { ch[0] = {}; ch[1] = {}; phase = hold = 0; now = {}; wet = 0; }

    void process (const Settings& s, float* L, float* R, int n) noexcept
    {
        const bool used = s.on && (s.fuzz > 0 || s.fold > 0 || s.crush > 0 || s.ring > 0);
        if (! used && wet < 1.0e-4f) { wet = 0; return; }
        const float k = 1.0f - std::exp (-(float) n / (0.012f * sr));
        for (auto [a, b] : { std::pair<float*, float> { &now.fuzz, s.fuzz }, { &now.fold, s.fold }, { &now.crush, s.crush }, { &now.ring, s.ring }, { &now.cleanLow, s.cleanLow } }) *a += (b - *a) * k;
        const float gz = std::pow (60.0f, now.fuzz), sz = std::pow (gz, -0.4f), mz = std::min (1.0f, now.fuzz * 20), gd = std::pow (30.0f, now.fold), sd = std::pow (gd, -0.42f), md = std::min (1.0f, now.fold * 20);
        const float step = 1 + now.crush * now.crush * 40 * sr / 48000, q = std::exp2 (12 - 8.5f * now.crush), mc = std::min (1.0f, now.crush * 20);
        auto pole = [this] (float hz) { return 1.0f - std::exp (-kTwoPi * std::min (hz, 0.45f * sr) / sr); };
        const float lowK = pole (150), toneK = pole (s.toneHz), dcK = pole (18), inc = s.ringHz / sr, wTo = used ? 1.0f : 0.0f, wInc = 1.0f / (0.012f * sr);
        for (int i = 0; i < n; ++i)
        {
            wet += std::clamp (wTo - wet, -wInc, wInc);
            phase += inc; phase -= std::floor (phase);
            const float carrier = std::sin (kTwoPi * phase);
            hold += 1; const bool sample = hold >= step; if (sample) hold -= step;
            for (int c = 0; c < 2; ++c)
            {
                auto& z = ch[c]; float& io = c ? R[i] : L[i]; const float dry = io;
                float y = z.os.process (dry * 1.6f, [&] (float x) noexcept
                {
                    if (mz > 0) { const float a = gz * x; x += mz * (std::tanh (a + 0.15f * std::min (1.0f, std::abs (a) * 8)) * sz - x); }
                    if (md > 0) x += md * (std::sin (gd * x) * sd - x);
                    return x;
                });
                z.dc += dcK * (y - z.dc);  y -= z.dc;
                if (sample) z.held = std::round (y * q) / q;
                y += mc * (z.held - y);
                y += now.ring * (1.25f * y * carrier - y);
                z.t1 += toneK * (y - z.t1);  z.t2 += toneK * (z.t1 - z.t2);  y = z.t2;
                z.l1 += lowK * (dry - z.l1); z.l2 += lowK * (z.l1 - z.l2);  y += now.cleanLow * 1.3f * z.l2;
                io = dry + wet * (y - dry);
            }
        }
    }
private:
    struct Channel { monolith::Oversampler4x os; float dc = 0, t1 = 0, t2 = 0, l1 = 0, l2 = 0, held = 0; } ch[2];
    Settings now; float sr = 48000, phase = 0, hold = 0, wet = 0;
};
} // namespace aerona
