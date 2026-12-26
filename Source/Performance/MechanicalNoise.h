#pragma once
#include "../Core/ParameterManager.h"

namespace aerona
{
/** Event-driven procedural mechanics. Every sound is caused by a key, a bellows movement or a
    sounding reed; with no activity the output decays to exact silence. */
class MechanicalNoise
{
public:
    void prepare (float r) { sr = r; rng.seed (1234); slow.seed (99); reset(); }
    void reset() noexcept { for (auto& h : hits) h.amp = 0; leakG = creakG = 0; for (auto& b : body) for (auto& f : b) f.reset(); leakF[0].reset(); leakF[1].reset(); tail = 0; }

    void keyDown (const SmoothedParameters& p, int note, float vel, bool left, float transient) noexcept
    {
        const float c = p[P::meChar], pan = std::clamp (((float) note - 64.0f) / 50.0f, -.8f, .8f), v = (0.3f + 0.7f * vel) * transient;
        const float click = left ? p[P::meButton] : p[P::meKey];
        const float hz = left ? 1500.0f : 2300.0f;
        hit (click * v * 0.55f, hz * std::exp2 (1.2f * (c - 0.4f)), left ? .007f : .005f, 0.55f, pan, p);
        hit (click * v * 0.45f, left ? 310.0f : 190.0f, .018f, 0.25f, pan, p);
        hit (p[P::meValve] * v * 0.3f, 900.0f, .030f, 1.0f, pan, p);
        hit (p[P::meReed] * v * 0.35f, 3400.0f + 25.0f * (float) note, .022f, 0.12f, pan, p);
        hit (p[P::mePerc] * v * 1.5f, 95.0f + 1.3f * (float) note, .060f, 0.10f, pan * .5f, p);
        hit (p[P::mePerc] * v * 0.9f, 520.0f + 9.0f * (float) note, .035f, 0.35f, pan, p);
    }
    void keyUp (const SmoothedParameters& p, int note, bool left) noexcept
    {
        const float pan = std::clamp (((float) note - 64.0f) / 50.0f, -.8f, .8f), click = left ? p[P::meButton] : p[P::meKey];
        hit (click * 0.22f, (left ? 1100.0f : 1500.0f) * std::exp2 (p[P::meChar] - 0.4f), .006f, 0.6f, pan, p);
        hit (p[P::meValve] * 0.22f, 420.0f, .020f, 0.6f, pan, p);
    }
    void bellowsTurn (const SmoothedParameters& p, float pressure) noexcept
    {
        // The gasp of a bellows changing its mind: slow, breathy, wide.
        const float gs = p[P::meGasp] * (0.35f + 0.65f * std::min (1.0f, pressure));
        hit (gs * 0.55f, 620.0f, .16f, 1.0f, -.35f, p);  hit (gs * 0.45f, 1450.0f, .11f, 1.0f, .35f, p);
        if (gs > 0.002f) for (auto& h : hits) if (h.noise > .99f && h.rise <= 0) h.up = 1.0f / (0.035f * sr);
        const float g = p[P::meBellows] * std::min (1.0f, pressure);
        hit (g * 0.6f, 120.0f, .070f, 0.5f, 0, p);
        for (int i = 0; i < 3; ++i) hit (g * 0.2f * rng.uni(), 700.0f + 900.0f * rng.uni(), .012f + .03f * rng.uni(), 0.4f, rng.bi() * .5f, p);
    }

    /** `sounding` 0/1 whether any key is down; adds to L/R. */
    void render (const SmoothedParameters& p, float levelMod, float sounding, float pressure, float bellowsSpeed, float* L, float* R, int n) noexcept
    {
        const float dt = (float) n / sr;
        const float level = p.on (P::meOn) ? 1.3f * clamp01 (p[P::meLevel] + levelMod) : 0.0f;
        const float dens = p[P::meDens], act = sounding * pressure;
        if (act > 0.02f)
        {
            if (rng.uni() < dt * 45.0f * dens * p[P::meRattle] * act + 0.0f)
                for (int k = 0; k < 2; ++k) hit (p[P::meRattle] * act * (0.2f + 0.5f * rng.uni()), 1300.0f + 2600.0f * p[P::meChar] * rng.uni(), .004f + .012f * rng.uni(), .3f, rng.bi() * .7f, p);
            if (rng.uni() < dt * 14.0f * dens * p[P::meBellows] * bellowsSpeed)
                hit (p[P::meBellows] * 0.16f * rng.uni(), 380.0f + 900.0f * rng.uni(), .01f + .03f * rng.uni(), .5f, rng.bi() * .5f, p);
        }
        const float leakT = p[P::meLeak] * act * 0.16f, creakT = p[P::meBellows] * sounding * bellowsSpeed * 0.10f * (0.6f + 0.4f * slow.tick (6.0f, dt));
        const float k = 1.0f - std::exp (-dt / 0.03f);
        const float l0 = leakG, c0 = creakG;
        leakG += (leakT - leakG) * k;  creakG += (creakT - creakG) * k;
        if (leakG < 1.0e-6f) leakG = 0;
        if (creakG < 1.0e-6f) creakG = 0;

        bool any = leakG > 0 || creakG > 0 || l0 > 0 || c0 > 0;
        for (auto& h : hits) any = any || h.amp > 1.0e-5f;
        if (any) tail = (int) (0.4f * sr); else if ((tail -= n) <= 0) { tail = 0; return; }

        float a[kMaxChunk] {}, b[kMaxChunk] {};
        if (leakG > 0 || l0 > 0 || creakG > 0 || c0 > 0)
        {
            leakF[0].set (3800, .7f, sr);  leakF[1].set (240, .9f, sr);
            for (int i = 0; i < n; ++i)
            {
                const float t = (float) i / (float) n, x = rng.bi(), y = rng.bi();
                const float hiss = leakF[0].tick (x).hp * lerp (l0, leakG, t), rub = leakF[1].tick (y).bp * lerp (c0, creakG, t) * 3.0f;
                a[i] += hiss + rub;  b[i] += hiss * 0.8f + rub * 0.9f;
            }
        }
        for (auto& h : hits)
        {
            if (h.amp <= 1.0e-5f) { h.amp = 0; continue; }
            for (int i = 0; i < n; ++i)
            {
                h.rise = std::min (1.0f, h.rise + h.up);
                const float x = h.amp * h.rise * (h.noise * 2.0f * h.f.tick (rng.bi()).bp + (1.0f - h.noise) * h.s);
                const float ns = h.s * h.cw + h.c * h.sw;  h.c = h.c * h.cw - h.s * h.sw;  h.s = ns;
                h.amp *= h.decay;
                a[i] += x * h.gl;  b[i] += x * h.gr;
            }
        }
        // Body: three wooden modes excited by everything above.
        const float bodyAmt = p[P::meBody], shift = std::exp2 (0.8f * (p[P::meChar] - 0.4f)), pan = p[P::mePan];
        // Band outputs peak at Q (7), so these gains already include the 1/Q normalisation.
        static constexpr float modeHz[3] = { 172, 391, 868 }, modeG[3] = { .30f, .20f, .12f };
        for (int m = 0; m < 3; ++m) { body[0][m].set (modeHz[m] * shift, 7, sr); body[1][m].set (modeHz[m] * shift * 1.02f, 7, sr); }
        const float gl = level * std::min (1.0f, 1.0f - pan), gr = level * std::min (1.0f, 1.0f + pan);
        for (int i = 0; i < n; ++i)
        {
            float x = a[i], y = b[i];
            for (int m = 0; m < 3; ++m) { x += bodyAmt * modeG[m] * body[0][m].tick (a[i]).bp; y += bodyAmt * modeG[m] * body[1][m].tick (b[i]).bp; }
            L[i] += x * gl;  R[i] += y * gr;
        }
    }
private:
    struct Hit { float amp = 0, decay = 0, noise = 0, s = 0, c = 1, cw = 1, sw = 0, gl = 1, gr = 1, rise = 0, up = 1; Svf f; };
    void hit (float amp, float hz, float seconds, float noise, float pan, const SmoothedParameters& p) noexcept
    {
        if (amp < 0.002f || ! p.on (P::meOn)) return;
        const float r = p[P::meRand];
        amp *= 1.0f + 0.6f * r * rng.bi();  hz = std::min (hz * std::exp2 (0.35f * r * rng.bi()), sr * 0.4f);  seconds *= std::exp2 (0.6f * r * rng.bi());
        Hit* h = &hits[0];
        for (auto& x : hits) if (x.amp < h->amp) h = &x;                     // quietest slot
        h->amp = amp; h->decay = std::exp (-1.0f / (seconds * sr)); h->noise = noise; h->s = 0; h->c = 1; h->rise = 0; h->up = 1.0f / (0.0004f * sr);
        h->cw = std::cos (kTwoPi * hz / sr); h->sw = std::sin (kTwoPi * hz / sr);
        h->gl = std::sqrt (1.0f - pan); h->gr = std::sqrt (1.0f + pan); h->f.reset(); h->f.set (hz, 1.6f, sr);
    }
    std::array<Hit, 24> hits; Svf body[2][3], leakF[2]; Rng rng; SlowNoise slow; float sr = 48000, leakG = 0, creakG = 0; int tail = 0;
};
} // namespace aerona
