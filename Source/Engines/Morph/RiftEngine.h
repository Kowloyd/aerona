#pragma once
#include "../../Utilities/DSPUtilities.h"

namespace aerona
{
/** Lorenz attractor: never repeats, never leaves its bounds. */
struct ChaosSource
{
    double x = .1, y = 0, z = 20; float outX = 0, outY = 0;
    void reset() noexcept { x = .1; y = 0; z = 20; }
    void tick (float rateHz, float dt) noexcept
    {
        double left = std::min (0.4, (double) rateHz * dt * 1.4);
        while (left > 0)
        {
            const double h = std::min (left, 0.006); left -= h;
            const double dx = 10 * (y - x), dy = x * (28 - z) - y, dz = x * y - 8.0 / 3.0 * z;
            x += h * dx; y += h * dy; z += h * dz;
        }
        if (! std::isfinite (x + y + z)) reset();
        outX = std::clamp ((float) x / 19.0f, -1.0f, 1.0f);  outY = std::clamp (((float) z - 24.0f) / 21.0f, -1.0f, 1.0f);
    }
};

/** RIFT: the destructive part of MORPH. Tempo-locked memory cuts, tuned resonant bones, wavefolding,
    ring modulation, decimation - and a feedback tap that lets the result modulate the reeds. */
class RiftEngine
{
public:
    struct Settings
    {
        float mix = 1, chaos = .2f, chance = 0, bone = 0, boneDecay = 1.5f, boneHz = 220, fold = 0, crush = 0, ring = 0, ringHz = 311;
        int mode = 6, cuts = 4, tuning = 2; double gridBeats = .5, beat = 0, beatsPerSample = 0; float chaosX = 0, chaosY = 0;
    };
    static constexpr int kCrossDelay = 2 * kMaxChunk;

    void prepare (float r)
    {
        sr = r; int n = 1; while (n < (int) (r * 9.0f)) n <<= 1;
        for (auto& m : mem) m.assign ((size_t) n, 0.0f);
        mask = n - 1;
        for (auto& c : comb) for (auto& d : c) d.prepare ((int) (r / 24.0f));
        reset();
    }
    void reset() noexcept
    {
        for (auto& m : mem) std::fill (m.begin(), m.end(), 0.0f);
        for (auto& c : comb) for (auto& d : c) d.reset();
        for (auto& a : damp) for (auto& d : a) d = 0;
        w = 0; active = -1; gate = 0; cell = -1; hold[0] = hold[1] = 0; count = 0; rs = 0; rc = 1; fz[0] = fz[1] = 0; cross.fill (0); cw = 0; dc = 0; boneG = 0;
    }

    /** Fixed-latency copy of the last output, used as audio-rate modulation by the reeds. */
    void readCross (float* out, int n) const noexcept { for (int i = 0; i < n; ++i) out[i] = cross[(size_t) ((cw + i - kCrossDelay) & (kCross - 1))]; }
    void pushCross (const float* L, const float* R, int n) noexcept
    {
        for (int i = 0; i < n; ++i) { const float x = 0.5f * (L[i] + R[i]); dc += 0.002f * (x - dc); cross[(size_t) cw] = softClip (3.0f * (x - dc)); cw = (cw + 1) & (kCross - 1); }
    }

    void process (const Settings& s, float* L, float* R, int n) noexcept
    {
        const float wob = s.chaos;
        // --- comb tuning
        static constexpr float ratios[6][kBones] = { { 1, 2, 3, 4, 5, 7 }, { 1, 1.1892f, 1.4983f, 2, 2.3784f, 2.9966f }, { 1, 1.183f, 1.506f, 2, 2.514f, 2.662f }, { 1, 1.1866f, 1.4021f, 1.6638f, 2.0986f, 3 }, { 1, 1.571f, 1.857f, 2.429f, 2.714f, 3.286f }, { 1, 1.0595f, 1.1225f, 1.1892f, 1.2599f, 1.3348f } };
        float len[2][kBones], fb[kBones];
        for (int k = 0; k < kBones; ++k)
        {
            const float hz = std::clamp (s.boneHz * ratios[std::clamp (s.tuning, 0, 5)][k] * std::exp2 (wob * 0.10f * ((k & 1) ? s.chaosX : s.chaosY)), 28.0f, sr * 0.2f);
            len[0][k] = sr / hz;  len[1][k] = sr / (hz * 1.0031f);
            fb[k] = std::pow (10.0f, -3.0f / (hz * std::max (0.03f, s.boneDecay)));
        }
        const float boneInc = (s.bone - boneG) / (float) n, dampC = 1.0f - std::exp (-kTwoPi * 6500.0f / sr);
        const float drive = std::max (0.0f, s.fold * (1.0f + 0.7f * wob * s.chaosX)), fg = 1.0f + 13.0f * drive * drive, fw = std::min (1.0f, s.fold * 6.0f);
        const float rw = kTwoPi * std::clamp (s.ringHz * std::exp2 (1.2f * wob * s.chaosY), 0.5f, sr * 0.4f) / sr, cr = std::cos (rw), sn = std::sin (rw);
        const float stepLen = 1.0f + 46.0f * s.crush * s.crush * (sr / 48000.0f), q = std::exp2 (15.0f - 11.5f * std::sqrt (s.crush));
        const double grid = std::max (1.0e-3, s.gridBeats); const auto cellLen = (float) std::min (grid / std::max (1.0e-9, s.beatsPerSample), (double) mask * 0.22);

        for (int i = 0; i < n; ++i)
        {
            mem[0][(size_t) w] = L[i];  mem[1][(size_t) w] = R[i];
            // --- relic: decided once per grid cell, from the position itself, so playback is repeatable
            const double b = s.beat + i * s.beatsPerSample;
            if (const long c = (long) std::floor (b / grid + 1.0e-7); c != cell)
            {
                cell = c;
                const bool go = hash01 ((std::uint32_t) c, 211) < s.chance;
                next = go ? (s.mode == 6 ? std::min (5, (int) (hash01 ((std::uint32_t) c, 223) * 6.0f)) : s.mode) : -1;
                pendingStart = w; pendingShuffle = 1 + (int) (hash01 ((std::uint32_t) c, 227) * 3.99f);
                pendingCuts = s.mode == 6 ? 1 << (int) (hash01 ((std::uint32_t) c, 229) * 4.0f) : std::max (1, s.cuts);
                swap = true;
            }
            const float fade = 1.0f / (0.0025f * sr);
            if (swap) { gate = std::max (0.0f, gate - fade); if (gate <= 0.0f || active < 0) { active = next; start = pendingStart; shuffle = pendingShuffle; cuts = pendingCuts; t = (float) ((w - start) & mask); swap = false; } }
            else gate = active >= 0 ? std::min (1.0f, gate + fade) : 0.0f;
            float l = L[i], r = R[i];
            if (active >= 0 || gate > 0)
            {
                const float T = cellLen, slice = std::max (0.004f * sr, T / (float) cuts); double pos = start; float win = 1;
                auto edges = [&] (float phase, float length) { return std::min (1.0f, std::min (phase, length - phase) * fade); };
                switch (active)
                {
                    case 0:  { const float u = std::fmod (t, slice); pos = start - slice + u; win = edges (u, slice); break; }
                    case 1:  { const float u = std::fmod (t, T); pos = start - u - 1; win = edges (u, T); break; }
                    case 2:  pos = start - 0.5 * T + 0.5 * t; break;
                    case 3:  { const float u = std::fmod (t, T * .5f); pos = start - T + 2.0 * u; win = edges (u, T * .5f); break; }
                    case 4:  { const float u = std::min (t, T); pos = start + u - 0.5 * u * u / T; win = std::min (1.0f, (T - u) / T * 5.0f); break; }
                    default: { const float u = std::fmod (t, T); pos = start - (double) shuffle * T + u; win = edges (u, T); break; }
                }
                pos += mask + 1; const int ip = (int) pos; const float f = (float) (pos - ip); const auto a0 = (size_t) (ip & mask), a1 = (size_t) ((ip + 1) & mask);
                const float g = gate;
                l = lerp (l, win * lerp (mem[0][a0], mem[0][a1], f), g);  r = lerp (r, win * lerp (mem[1][a0], mem[1][a1], f), g);
                t += 1;
            }
            w = (w + 1) & mask;

            // --- ring
            { const float ns = rs * cr + rc * sn; rc = rc * cr - rs * sn; rs = ns; const float m = lerp (1.0f, 1.5f * ns, s.ring); l *= m; r *= lerp (1.0f, 1.5f * rc, s.ring); }
            // --- bones
            boneG += boneInc;
            if (boneG > 0.0005f)
            {
                const float in[2] = { l, r }; float o[2] {};
                for (int c = 0; c < 2; ++c)
                    for (int k = 0; k < kBones; ++k)
                    {
                        const float y = comb[c][k].read (len[c][k]);
                        damp[c][k] += dampC * (y - damp[c][k]);
                        comb[c][k].push (in[c] * 0.35f + softClip (damp[c][k] * fb[k] * 0.5f) * 2.0f);
                        o[c] += y * (k == c || k == 2 + c ? 1.0f : 0.6f);
                    }
                l = l * (1.0f - 0.6f * boneG) + 0.42f * boneG * o[0];  r = r * (1.0f - 0.6f * boneG) + 0.42f * boneG * o[1];
            }
            // --- fold, with first-order antiderivative anti-aliasing
            if (fw > 0)
            {
                float* io[2] = { &l, &r };
                for (int c = 0; c < 2; ++c)
                {
                    const float u = *io[c] * fg * 2.2f, d = u - fz[c]; const float y = std::abs (d) > 1.0e-2f ? (std::cos (fz[c]) - std::cos (u)) / d : std::sin (0.5f * (u + fz[c]));
                    fz[c] = u;  *io[c] = lerp (*io[c], y * lerp (0.45f, 0.24f, drive), fw);
                }
            }
            // --- crush: aliasing is the point here
            if (s.crush > 0.001f)
            {
                count += 1; if (count >= stepLen) { count -= stepLen; hold[0] = std::round (l * q) / q; hold[1] = std::round (r * q) / q; }
                const float m = std::min (1.0f, s.crush * 8.0f); l = lerp (l, hold[0], m); r = lerp (r, hold[1], m);
            }
            L[i] = lerp (L[i], l, s.mix);  R[i] = lerp (R[i], r, s.mix);
        }
        const float k = 1.5f - 0.5f * (rs * rs + rc * rc); rs *= k; rc *= k;
    }
    bool cutting() const noexcept { return active >= 0; }
private:
    static constexpr int kBones = 6, kCross = 1024;
    std::vector<float> mem[2]; FracDelay comb[2][kBones]; float damp[2][kBones] {}; std::array<float, kCross> cross {};
    float sr = 48000, gate = 0, t = 0, hold[2] {}, count = 0, rs = 0, rc = 1, fz[2] {}, dc = 0, boneG = 0; long cell = -1;
    int mask = 0, w = 0, active = -1, next = -1, start = 0, pendingStart = 0, shuffle = 1, pendingShuffle = 1, cuts = 4, pendingCuts = 4, cw = 0; bool swap = false;
};
} // namespace aerona
