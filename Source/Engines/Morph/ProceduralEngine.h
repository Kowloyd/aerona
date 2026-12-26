#pragma once
#include "../../Utilities/DSPUtilities.h"

namespace aerona
{
struct ProceduralSettings { float metal = .5f, irregular = .2f, resonance = 0, organic = 0, reed = 0, nonlinear = 0, character = .4f, motion = .3f; };

/** One voice of the six sample-free generators. */
class ProceduralVoice
{
public:
    void seed (std::uint32_t id) noexcept { rng.seed (id); for (int i = 0; i < kBank; ++i) walk[i].seed (id * 13 + (std::uint32_t) i); }
    void start (bool fromSilence) noexcept
    {
        age = 0;
        if (! fromSilence) return;
        for (int i = 0; i < kBank; ++i) { const float p = kTwoPi * rng.uni(); s[i] = std::sin (p); c[i] = std::cos (p); gain[i] = 0; }
        phase = rng.uni(); phase2 = rng.uni(); fbk = 0; body[0].reset(); body[1].reset(); org[0].reset(); org[1].reset(); lfo = rng.uni();
    }

    void render (const ProceduralSettings& p, float hz, float g0, float g1, float* L, float* R, int n, float sr) noexcept
    {
        const float dt = (float) n / sr;
        lfo += dt * (0.05f + 2.5f * p.motion * p.motion); lfo -= std::floor (lfo);
        age += dt;
        const float lf = std::sin (kTwoPi * lfo);
        const float gi = (g1 - g0) / (float) n;

        const bool bank = p.metal > 0.001f || p.irregular > 0.001f;
        float cr[kBank], sn[kBank], inc[kBank];
        if (bank)
            for (int i = 0; i < kBank; ++i)
            {
                const float wv = walk[i].tick (0.3f + 5.0f * p.motion, dt);
                float ratio, target;
                if (i < 6)      // metallic: free-bar / plate ratios, stretched by character
                {
                    static constexpr float bar[6] = { 1.0f, 2.756f, 5.404f, 8.933f, 1.483f, 3.914f };
                    ratio = std::pow (bar[i], 0.82f + 0.36f * p.character) * (1.0f + 0.004f * wv);
                    const float ring = std::exp (-age * (0.10f + 0.9f * (float) (i % 4)) * (1.0f - 0.8f * p.motion));
                    target = p.metal * 0.36f / (1.0f + 0.45f * (float) i) * (0.18f + 0.82f * ring) * (1.0f + 0.7f * p.motion * wv);
                }
                else            // irregular harmonics: partials that wander around the series
                {
                    const float h = (float) (i - 5);
                    ratio = h * (1.0f + 0.09f * p.character * (hash01 ((std::uint32_t) i, 4) - 0.5f) + 0.012f * p.motion * wv);
                    target = p.irregular * 0.34f / std::pow (h, 0.7f) * clamp01 (0.55f + 0.9f * wv * (0.3f + 0.7f * p.motion));
                }
                const float f = hz * ratio, w = kTwoPi * std::min (f, sr * 0.45f) / sr;
                if (f > sr * 0.42f) target = 0;
                cr[i] = std::cos (w); sn[i] = std::sin (w); inc[i] = (target - gain[i]) / (float) n;
            }

        // Resonance and organic generators are exciter + moving filter.
        const float mv = std::exp2 (lerp (0.3f, 2.4f, p.character) * (0.5f + 0.5f * lf) + p.character * 1.5f);
        if (p.resonance > 0.001f) for (int k = 0; k < 2; ++k) body[k].set (hz * mv * (k ? 1.006f : 1.0f), 10.0f + 40.0f * p.character, sr);
        if (p.organic > 0.001f)   for (int k = 0; k < 2; ++k) org[k].set (hz * std::exp2 (1.0f + 2.0f * p.character + 0.8f * walk[k].value), 2.0f + 7.0f * p.character, sr);

        const float w = hz / sr, formant = 1.5f + 7.0f * p.character + 2.0f * p.motion * lf;
        const float fSafe = std::min (formant, 0.30f / std::max (w, 1.0e-6f));
        const float index = std::min ((0.4f + 5.0f * p.character) * (1.0f + 0.5f * p.motion * lf), 0.22f / std::max (w, 1.0e-6f));
        const float grain = 0.002f + 0.12f * p.character;

        for (int i = 0; i < n; ++i)
        {
            float l = 0, r = 0;
            if (bank)
                for (int k = 0; k < kBank; ++k)
                {
                    const float ns = s[k] * cr[k] + c[k] * sn[k];  c[k] = c[k] * cr[k] - s[k] * sn[k];  s[k] = ns;
                    gain[k] += inc[k];
                    const float x = ns * gain[k];
                    if (k & 1) { l += x; r += 0.55f * x; } else { r += x; l += 0.55f * x; }
                }
            phase += w;        if (phase >= 1.0f)  phase -= 1.0f;
            phase2 += w * 1.003f; if (phase2 >= 1.0f) phase2 -= 1.0f;
            if (p.resonance > 0.001f)
            {
                const float ex = (phase < w ? 14.0f : 0.0f) + 0.12f * rng.bi();
                l += p.resonance * 0.42f * softClip (body[0].tick (ex).bp);  r += p.resonance * 0.42f * softClip (body[1].tick (ex).bp);
            }
            if (p.organic > 0.001f)
            {
                const float ex = rng.uni() < grain ? rng.bi() * 3.0f : 0.05f * rng.bi();
                l += p.organic * 0.8f * softClip (org[0].tick (ex).bp);  r += p.organic * 0.8f * softClip (org[1].tick (ex).bp);
            }
            if (p.reed > 0.001f)
            {
                // Windowed formant burst per period: a reed whose tongue rings at its own frequency.
                auto burst = [&] (float ph) { const float e = 1.0f - ph; return std::sin (kTwoPi * ph * fSafe) * e * e * std::min (1.0f, ph * 24.0f); };
                l += p.reed * 0.55f * burst (phase);  r += p.reed * 0.55f * burst (phase2);
            }
            if (p.nonlinear > 0.001f)
            {
                const float car = std::sin (kTwoPi * phase + 0.45f * p.character * fbk);
                fbk = 0.5f * (fbk + car);
                l += p.nonlinear * 0.34f * std::sin (index * car + 0.6f * lf);
                r += p.nonlinear * 0.34f * std::sin (index * car * 0.97f - 0.6f * lf);
            }
            g0 += gi;
            L[i] += l * g0;  R[i] += r * g0;
        }
        if (bank)
            for (int k = 0; k < kBank; ++k) { const float q = 1.5f - 0.5f * (s[k] * s[k] + c[k] * c[k]); s[k] *= q; c[k] *= q; }
    }
private:
    static constexpr int kBank = 12;
    float s[kBank] {}, c[kBank] {}, gain[kBank] {}; SlowNoise walk[kBank]; Svf body[2], org[2]; Rng rng;
    float phase = 0, phase2 = 0, fbk = 0, lfo = 0, age = 0;
};
} // namespace aerona
