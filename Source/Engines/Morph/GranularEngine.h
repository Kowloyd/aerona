#pragma once
#include "../../Utilities/DSPUtilities.h"

namespace aerona
{
/** Live granulator over a rolling capture of internally generated audio. No samples involved. */
class GranularEngine
{
public:
    static constexpr int kMaxGrains = 64;
    struct Settings { float sizeMs = 90, density = 28, position = .15f, scatter = .25f, pitch = 0, pitchRand = 0, feedback = .2f, spread = .6f; int window = 0, maxGrains = 48; };

    void prepare (float r)
    {
        sr = r; int n = 1; while (n < (int) (r * 4.0f)) n <<= 1;
        buf[0].assign ((size_t) n, 0); buf[1] = buf[0]; mask = n - 1; rng.seed (77); reset();
    }
    void reset() noexcept
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f);
        live = 0;
        w = 0; next = 0; fb[0] = fb[1] = 0; norm = 1; dc[0] = dc[1] = 0;
    }

    void process (const Settings& s, const float* inL, const float* inR, float* L, float* R, int n) noexcept
    {
        const float targetNorm = 0.95f / std::sqrt (std::max (1.0f, s.density * s.sizeMs * 0.001f * 0.6f));
        for (int i = 0; i < n; ++i)
        {
            norm += 0.0005f * (targetNorm - norm);
            buf[0][(size_t) w] = inL[i] + softClip (fb[0] * s.feedback);
            buf[1][(size_t) w] = inR[i] + softClip (fb[1] * s.feedback);
            next -= 1.0f;
            if (next <= 0.0f) { spawn (s); next += sr / std::max (0.5f, s.density) * (1.0f + 0.7f * s.scatter * rng.bi()); next = std::max (1.0f, next); }

            float oL = 0, oR = 0;
            for (int k = 0; k < live; )
            {
                auto& g = grains[(size_t) k];
                const int ip = (int) g.pos;  const float f = (float) (g.pos - ip);
                const auto a = (size_t) (ip & mask), b = (size_t) ((ip + 1) & mask);
                const float win = window (g.win, g.t);
                oL += win * g.gl * lerp (buf[0][a], buf[0][b], f);
                oR += win * g.gr * lerp (buf[1][a], buf[1][b], f);
                g.pos += g.inc;  g.t += g.dt;
                if (--g.left <= 0) g = grains[(size_t) --live]; else ++k;
            }
            oL *= norm; oR *= norm;
            for (int ch = 0; ch < 2; ++ch) { const float o = ch ? oR : oL; dc[ch] += 0.002f * (o - dc[ch]); fb[ch] = o - dc[ch]; }
            L[i] = oL; R[i] = oR;
            w = (w + 1) & mask;
        }
    }
    int activeGrains() const noexcept { return live; }

private:
    struct Grain { double pos = 0, inc = 1; float t = 0, dt = 0, gl = 0, gr = 0; int left = 0, win = 0; };

    static float window (int type, float t) noexcept
    {
        switch (type)
        {
            case 1:  return t < 0.5f ? 2.0f * t : 2.0f - 2.0f * t;
            case 2:  { const float e = std::min (t, 1.0f - t) * 5.0f; return e < 1.0f ? e * e * (3.0f - 2.0f * e) : 1.0f; }
            case 3:  return t < 0.04f ? t * 25.0f : (1.0f - (t - 0.04f) / 0.96f) * (1.0f - (t - 0.04f) / 0.96f);
            case 4:  return window (3, 1.0f - t);
            default: { const float x = 4.0f * t * (1.0f - t); return x * x * (1.5f - 0.5f * x); }   // smooth bell, zero ends
        }
    }
    void spawn (const Settings& s) noexcept
    {
        if (live >= std::min (s.maxGrains, kMaxGrains)) return;
        const float len = std::max (32.0f, s.sizeMs * 0.001f * sr * (1.0f + 0.3f * s.scatter * rng.bi()));
        const double inc = semis (s.pitch + s.pitchRand * rng.bi());
        const float span = (float) mask * 0.45f;
        float delay = s.position * span + s.scatter * rng.uni() * 0.25f * sr + 4.0f;
        delay = std::max (delay, len * (float) std::max (0.0, inc - 1.0) + 8.0f);           // never read ahead of the writer
        delay = std::min (delay, (float) mask - len * (float) std::max (0.0, 1.0 - inc) - 8.0f); // nor be lapped by it
        const float pan = s.spread * rng.bi();
        auto& g = grains[(size_t) live++];
        g.pos = (double) (w - (int) delay + mask + 1);
        g.inc = inc; g.t = 0; g.dt = 1.0f / len; g.left = (int) len; g.win = s.window;
        g.gl = std::sqrt (1.0f - pan) * (rng.uni() < 0.5f * s.spread ? 0.8f : 1.0f);
        g.gr = std::sqrt (1.0f + pan);
    }
    std::vector<float> buf[2]; std::array<Grain, kMaxGrains> grains; Rng rng;
    float sr = 48000, next = 0, fb[2] {}, dc[2] {}, norm = 1; int mask = 0, w = 0, live = 0;
};
} // namespace aerona
