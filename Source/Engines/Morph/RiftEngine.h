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

/** Tempo-locked memory cuts (Relic) and tuned resonators (Bones). Linear: nothing here distorts. */
class RiftEngine
{
public:
    struct Settings
    {
        float chaos = .2f, chance = 0, bone = 0, boneDecay = 1.5f, boneHz = 220;
        int mode = 6, cuts = 4, tuning = 2; double gridBeats = .5, beat = 0, beatsPerSample = 0; float chaosX = 0, chaosY = 0;
    };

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
        w = 0; active = -1; gate = 0; cell = -1; boneG = 0;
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
            L[i] = l;  R[i] = r;
        }
    }
    bool cutting() const noexcept { return active >= 0; }
private:
    static constexpr int kBones = 6;
    std::vector<float> mem[2]; FracDelay comb[2][kBones]; float damp[2][kBones] {};
    float sr = 48000, gate = 0, t = 0, boneG = 0; long cell = -1;
    int mask = 0, w = 0, active = -1, next = -1, start = 0, pendingStart = 0, shuffle = 1, pendingShuffle = 1, cuts = 4, pendingCuts = 4; bool swap = false;
};
} // namespace aerona
