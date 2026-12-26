#pragma once
// Tape family from TROMBOZA and VINOVALOZA: reverse / half-speed heads, a held stutter that accelerates, and a worn machine.
#include "../Utilities/DSPUtilities.h"

namespace aerona
{
class WornTape
{
public:
    struct Settings { bool half = false, stutter = false; float mix = 0, seconds = .9f, worn = 0, stutterSeconds = .2f, rush = .5f; };
    void prepare (float r)
    {
        sr = r; for (int c = 0; c < 2; ++c) { mem[c].prepare ((int) (4.4f * r)); line[c].prepare ((int) (0.05f * r)); loop[c].assign ((size_t) (0.55f * r), 0.0f); }
        rng.seed (4242); reset();
    }
    void reset() noexcept
    {
        for (int c = 0; c < 2; ++c) { mem[c].reset(); line[c].reset(); }
        amt = tm = sm = env = wander = age = 0; drop = dropGoal = 1; dropT = 1; del = 2; looping = false; pos = 0; len = 1; for (auto& x : lp) x = 0;
    }
    void process (const Settings& s, float* L, float* R, int n) noexcept
    {
        const float dt = (float) n / sr;
        amt += (s.worn - amt) * (1 - std::exp (-dt / 0.05f));  if (s.worn <= 0 && amt < 1.0e-3f) amt = 0;
        wow += 0.55f * dt; wow -= std::floor (wow); flut += 7.3f * dt; flut -= std::floor (flut);
        wander += (rng.bi() * 14 - wander) * (1 - std::exp (-dt / 0.6f));
        if ((dropT -= dt) <= 0) { const bool dip = dropGoal > 0.99f; dropGoal = dip ? 1 - 0.75f * rng.uni() : 1.0f; dropT = dip ? lerp (0.03f, 0.12f, rng.uni()) : lerp (0.5f, 3.5f, rng.uni()); }
        const float ms = amt * amt * (9 + 3.2f * std::sin (kTwoPi * wow) + 0.11f * std::sin (kTwoPi * flut) + std::clamp (wander, -2.0f, 2.0f));
        const float step = (std::clamp (2 + ms * 0.001f * sr, 2.0f, 0.045f * sr) - del) / (float) n, drive = 1 + 3.5f * amt, make = 1 / std::pow (drive, 0.72f);
        const float a = 1 - std::exp (-kTwoPi * std::clamp (19000 * std::pow (0.2f, amt), 1000.0f, sr * 0.45f) / sr), dropA = 1 - std::exp (-1 / (0.012f * sr)), wet = clamp01 (amt * 20), sl = 1 - std::exp (-1 / (0.012f * sr));
        if (s.stutter && ! looping)
        {
            len = std::clamp ((int) (s.stutterSeconds * sr), (int) (0.012f * sr), (int) loop[0].size() - 1);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < len; ++i) loop[c][(size_t) i] = mem[c].read ((float) (len - i));
            pos = 0;
        }
        looping = s.stutter;
        const float window = std::max (0.08f, s.seconds) * sr, speed = s.half ? 0.5f : -1.0f;
        for (int i = 0; i < n; ++i)
        {
            float* io[2] = { L + i, R + i };
            for (int c = 0; c < 2; ++c) mem[c].push (*io[c]);
            tm += sl * (s.mix - tm);  sm += sl * ((s.stutter ? 1.0f : 0.0f) - sm);
            age += 1; if (age >= window) age -= window;
            if (tm > 1.0e-4f)
                for (int c = 0; c < 2; ++c)
                {
                    float y = 0;
                    for (int h = 0; h < 2; ++h) { float q = age + (float) h * window * 0.5f; if (q >= window) q -= window; const float w = std::sin (kPi * q / window); y += mem[c].read (2 + q * (1 - speed)) * w * w; }
                    *io[c] += tm * (1.15f * y - *io[c]);
                }
            if (sm > 1.0e-4f)
            {
                const float e = clamp01 ((float) std::min (pos, len - 1 - pos) / (0.002f * sr));
                for (int c = 0; c < 2; ++c) *io[c] = *io[c] * (1 - 0.85f * sm) + loop[c][(size_t) pos] * e * sm * 1.1f;
                if (++pos >= len) { pos = 0; len = std::max ((int) (0.012f * sr), (int) ((float) len * (1 - 0.3f * s.rush))); }
            }
            del += step;  drop += (lerp (1, dropGoal, amt) - drop) * dropA;  env = std::max (env * 0.9998f, std::max (std::abs (L[i]), std::abs (R[i])));
            for (int c = 0; c < 2; ++c)
            {
                line[c].push (*io[c]);
                if (amt <= 0) continue;
                const float in = line[c].read (del) + rng.bi() * 0.012f * amt * std::min (env, 0.3f), sat = std::tanh (in * drive + 0.12f * amt) - std::tanh (0.12f * amt);
                lp[c] += a * (sat - lp[c]);  lp[c + 2] += a * (lp[c] - lp[c + 2]);  *io[c] = lerp (*io[c], lp[c + 2] * make * drop, wet);
            }
        }
    }
private:
    FracDelay mem[2], line[2]; std::vector<float> loop[2]; Rng rng; float sr = 48000, amt = 0, tm = 0, sm = 0, wow = 0, flut = 0, wander = 0, del = 2, drop = 1, dropGoal = 1, dropT = 1, env = 0, age = 0, lp[4] {}; int pos = 0, len = 1; bool looping = false;
};
} // namespace aerona
