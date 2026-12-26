#pragma once
#include "../Core/ParameterManager.h"

namespace aerona
{
/** The mechanism as an instrument: keys, levers, pallets, springs, register slides, bellows folds,
    metal corners and the wooden box. Every event is a short chain of modal impacts in different
    materials; creaking is a stick-slip process driven by bellows movement. Nothing sounds by itself. */
class MechanicalNoise
{
public:
    void prepare (float r) { sr = r; rng.seed (1234); slow.seed (99); walk.seed (177); reset(); }
    void reset() noexcept
    {
        for (auto& h : hits) h.amp = 0;
        for (auto& b : body) for (auto& f : b) f.reset();
        for (auto& c : creak) c.reset();
        leakF[0].reset(); leakF[1].reset(); leakG = rubG = creakG = creakBurst = 0; creakPh = 0; tail = 0;
    }

    void keyDown (const SmoothedParameters& p, int note, float vel, bool left, float transient) noexcept
    {
        const float pan = seat (note), v = (0.25f + 0.75f * vel) * transient, t = tone (p, note), travel = lerp (.011f, .003f, vel);
        strike (p, left ? Bakelite : Celluloid, (left ? p[P::meButton] : p[P::meKey]) * v * .55f, t, pan, 0);
        strike (p, Lever, (left ? p[P::meButton] : p[P::meKey]) * v * .16f, t, pan, travel);
        strike (p, Pop, p[P::meValve] * v * .40f, t, pan, travel + .001f);
        strike (p, Tick, p[P::meReed] * v * .30f, t * std::exp2 (((float) note - 60.0f) / 24.0f), pan, travel + .004f);
        strike (p, Box, p[P::mePerc] * v * 1.1f, t * std::exp2 (((float) note - 60.0f) / 18.0f), pan * .5f, 0);
    }
    /** Spring, leather landing on wood, and two rebounds. */
    void keyUp (const SmoothedParameters& p, int note, bool left) noexcept
    {
        const float pan = seat (note), t = tone (p, note), a = p[P::mePad];
        strike (p, Spring, a * .12f, t, pan, 0);
        const float land = .007f + .006f * rng.uni();
        strike (p, Leather, a * .55f, t, pan, land);
        strike (p, Leather, a * .22f, t * 1.1f, pan, land + .017f + .006f * rng.uni());
        strike (p, Leather, a * .09f, t * 1.2f, pan, land + .029f + .010f * rng.uni());
        strike (p, left ? Bakelite : Celluloid, (left ? p[P::meButton] : p[P::meKey]) * .16f, t * .8f, pan, land * .5f);
    }
    /** Fingers that move without opening the reeds. */
    void ghost (const SmoothedParameters& p, int note, float vel) noexcept
    {
        const float pan = seat (note), t = tone (p, note);
        strike (p, Celluloid, .40f * vel, t, pan, 0);  strike (p, Leather, .30f * vel, t, pan, .035f + .02f * rng.uni());
        strike (p, Pop, .25f * vel, t, pan, .004f);    strike (p, Box, p[P::mePerc] * .6f * vel, t * std::exp2 (((float) note - 60.0f) / 18.0f), pan * .5f, 0);
    }
    void corner (const SmoothedParameters& p, float amount, float side) noexcept
    {
        strike (p, Corner, amount * .42f, tone (p, 60), .35f * side, 0);
        strike (p, Fold, amount * p[P::meBellows] * .5f, tone (p, 60), -.35f * side, .004f);
        strike (p, Gasp, amount * p[P::meGasp] * .30f, 1.6f, -.2f * side, .006f);
    }
    void bellowsTurn (const SmoothedParameters& p, float pressure) noexcept
    {
        const float q = std::min (1.0f, pressure), gs = p[P::meGasp] * (0.35f + 0.65f * q), t = tone (p, 60);
        strike (p, Gasp, gs * .75f, 1.0f, -.35f, 0);  strike (p, Gasp, gs * .55f, 2.1f, .35f, .02f);
        strike (p, Fold, p[P::meBellows] * q * .6f, t, 0, 0);
        for (int i = 0; i < 4; ++i) strike (p, Fold, p[P::meBellows] * q * .22f * rng.uni(), t * (1.2f + 1.5f * rng.uni()), rng.bi() * .6f, .02f + .12f * rng.uni());
        strike (p, Corner, p[P::meCorner] * q * .5f, t, rng.bi() * .3f, .003f);
        creakBurst = std::max (creakBurst, .8f * q);
    }
    void registerStop (const SmoothedParameters& p) noexcept
    {
        const float a = p[P::meStop], t = tone (p, 60);
        strike (p, Lever, a * .5f, t * .8f, -.2f, 0);  strike (p, Box, a * .7f, t * 1.3f, -.2f, .012f);  strike (p, Bakelite, a * .6f, t * .7f, -.1f, .014f);  strike (p, Lever, a * .2f, t, -.2f, .041f);
    }

    /** `sounding` 0/1 whether any key is down; adds to L/R. */
    void render (const SmoothedParameters& p, float levelMod, float sounding, float pressure, float bellowsSpeed, float creakAmt, float* L, float* R, int n) noexcept
    {
        const float dt = (float) n / sr, level = p.on (P::meOn) ? 1.25f * clamp01 (p[P::meLevel] + levelMod) : 0.0f;
        const float dens = p[P::meDens], act = std::min (1.0f, sounding * pressure + (pressure > 0.03f ? 0.35f * pressure : 0.0f)), t = tone (p, 60);
        if (act > 0.02f && level > 0)
        {
            if (rng.uni() < dt * 50.0f * dens * p[P::meRattle] * act) strike (p, rng.uni() < .5f ? Tick : Lever, p[P::meRattle] * act * (0.1f + 0.35f * rng.uni()), t * (.7f + .9f * rng.uni()), rng.bi() * .8f, 0);
            if (rng.uni() < dt * 16.0f * dens * p[P::meBellows] * bellowsSpeed) strike (p, Fold, p[P::meBellows] * .25f * rng.uni(), t * (.8f + 1.8f * rng.uni()), rng.bi() * .7f, 0);
            if (creakAmt > 0.01f && rng.uni() < dt * (0.35f + 1.6f * dens) * (0.3f + bellowsSpeed)) creakBurst = 0.35f + 0.65f * rng.uni();
        }
        creakBurst *= std::exp (-dt / 0.38f);
        const float leakT = p[P::meLeak] * act * 0.15f, rubT = p[P::meBellows] * act * bellowsSpeed * 0.10f * (0.6f + 0.4f * slow.tick (6.0f, dt)), creakT = creakAmt * act * creakBurst;
        const float k = 1.0f - std::exp (-dt / 0.03f), l0 = leakG, r0 = rubG, c0 = creakG;
        auto to = [k] (float& g, float x) { g += (x - g) * k; if (g < 1.0e-6f) g = 0; };
        to (leakG, leakT); to (rubG, rubT); to (creakG, creakT);

        bool any = leakG + rubG + creakG + l0 + r0 + c0 > 0;
        for (auto& h : hits) any = any || h.amp > 1.0e-5f;
        if (any) tail = (int) (0.5f * sr); else if ((tail -= n) <= 0) { tail = 0; return; }

        float a[kMaxChunk] {}, b[kMaxChunk] {};
        if (leakG + l0 + rubG + r0 > 0)
        {
            leakF[0].set (3800, .7f, sr);  leakF[1].set (260 * t, .9f, sr);
            for (int i = 0; i < n; ++i)
            {
                const float u = (float) i / (float) n, hiss = leakF[0].tick (rng.bi()).hp * lerp (l0, leakG, u), rub = leakF[1].tick (rng.bi()).bp * lerp (r0, rubG, u) * 3.0f;
                a[i] += hiss + rub;  b[i] += hiss * 0.8f + rub * 0.9f;
            }
        }
        if (creakG + c0 > 0)
        {
            // Stick-slip: folds cling and let go. The slip rate wanders with bellows speed; wood and cardboard ring to each slip.
            const float w = walk.tick (2.2f, dt), rate = (26.0f + 90.0f * std::min (1.0f, bellowsSpeed)) * std::exp2 (1.1f * w) * std::sqrt (t), pitch = std::exp2 (0.45f * w) * t;
            creak[0].set (430 * pitch, 16, sr);  creak[1].set (1010 * pitch, 19, sr);  creak[2].set (1870 * pitch, 15, sr);  creak[3].set (2950 * pitch, 13, sr);
            for (int i = 0; i < n; ++i)
            {
                creakPh += rate * jitter / sr;  float x = 0;
                if (creakPh >= 1.0f) { creakPh -= 1.0f; jitter = 0.6f + 0.8f * rng.uni(); x = 9.0f * (0.5f + rng.uni()); }
                const float g = lerp (c0, creakG, (float) i / (float) n), q0 = creak[0].tick (x).bp, q1 = creak[1].tick (x).bp, q2 = creak[2].tick (x).bp, q3 = creak[3].tick (x).bp;
                a[i] += g * (q0 + .8f * q1 + .35f * q2 + .3f * q3);  b[i] += g * (.7f * q0 + .5f * q1 + .7f * q2 + .2f * q3);
            }
        }
        for (auto& h : hits)
        {
            if (h.amp <= 1.0e-5f) { h.amp = 0; continue; }
            int i = 0;
            if (h.delay > 0) { const int d = std::min (n, h.delay); h.delay -= d; i = d; }
            for (; i < n; ++i)
            {
                h.rise = std::min (1.0f, h.rise + h.up);
                const float x = h.amp * h.rise * (h.noise > 0 ? h.noise * 2.0f * h.f.tick (rng.bi()).bp + (1.0f - h.noise) * h.s : h.s);
                const float ns = h.s * h.cw + h.c * h.sw;  h.c = h.c * h.cw - h.s * h.sw;  h.s = ns;
                h.amp *= h.decay;
                a[i] += x * h.gl;  b[i] += x * h.gr;
            }
        }
        const float bodyAmt = p[P::meBody], shift = std::exp2 (0.8f * (p[P::meChar] - 0.4f)) * std::sqrt (t), pan = p[P::mePan];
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
    enum Material { Celluloid, Bakelite, Lever, Pop, Tick, Box, Spring, Leather, Corner, Fold, Gasp };
    struct Mode { float hz, seconds, amp, noise; };
    static float seat (int note) noexcept { return std::clamp (((float) note - 64.0f) / 50.0f, -.8f, .8f); }
    static float tone (const SmoothedParameters& p, int note) noexcept { return std::exp2 (1.6f * p[P::meTone] + p[P::meTrack] * ((float) note - 60.0f) / 12.0f + 0.7f * (p[P::meChar] - 0.4f)); }

    void strike (const SmoothedParameters& p, Material m, float amp, float pitch, float pan, float delay) noexcept
    {
        static constexpr Mode modes[11][4] = {
            { { 1850, .007f, .9f, .3f }, { 3120, .005f, .6f, .3f }, { 5300, .003f, .4f, .6f }, { 240, .016f, .5f, .2f } },
            { { 980, .010f, .9f, .2f }, { 1740, .008f, .6f, .2f }, { 3600, .004f, .4f, .5f }, { 310, .020f, .6f, .1f } },
            { { 2650, .055f, .5f, 0 }, { 4310, .038f, .4f, 0 }, { 6870, .022f, .3f, 0 }, { 3390, .047f, .35f, 0 } },
            { { 760, .013f, 1.f, 1.f }, { 1500, .008f, .5f, 1.f }, { 190, .018f, .6f, .1f }, { 0, 0, 0, 0 } },
            { { 3500, .018f, .7f, .05f }, { 5900, .010f, .5f, .05f }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
            { { 112, .095f, 1.f, .03f }, { 236, .060f, .7f, .05f }, { 548, .030f, .4f, .15f }, { 1320, .010f, .3f, .5f } },
            { { 1420, .090f, .5f, 0 }, { 2230, .070f, .4f, 0 }, { 3870, .040f, .3f, 0 }, { 0, 0, 0, 0 } },
            { { 330, .022f, .9f, .8f }, { 128, .034f, .9f, .1f }, { 1150, .007f, .3f, 1.f }, { 0, 0, 0, 0 } },
            { { 84, .110f, 1.f, .02f }, { 143, .080f, .8f, .05f }, { 517, .035f, .5f, .3f }, { 1730, .014f, .5f, .4f } },
            { { 240, .040f, .8f, .7f }, { 690, .024f, .6f, .9f }, { 1650, .012f, .3f, 1.f }, { 0, 0, 0, 0 } },
            { { 620, .190f, .8f, 1.f }, { 1450, .120f, .5f, 1.f }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } } };
        if (amp < 0.0015f || ! p.on (P::meOn)) return;
        const float r = p[P::meRand];
        amp *= 1.0f + 0.5f * r * rng.bi();  pitch *= std::exp2 (0.22f * r * rng.bi());
        const float stretch = std::exp2 (0.5f * r * rng.bi());
        for (const auto& q : modes[m])
        {
            if (q.amp <= 0) break;
            Hit* h = &hits[0];
            for (auto& x : hits) if (x.amp < h->amp) h = &x;                                   // quietest slot
            const float hz = std::clamp (q.hz * pitch * (1.0f + 0.05f * r * rng.bi()), 25.0f, sr * 0.4f);
            h->amp = amp * q.amp * (1.0f + 0.3f * r * rng.bi());  h->decay = std::exp (-1.0f / (q.seconds * stretch * sr));  h->noise = q.noise;  h->s = 0;  h->c = 1;  h->rise = 0;
            h->up = 1.0f / ((m == Gasp ? 0.045f : 0.0004f) * sr);  h->delay = (int) (delay * sr);  h->cw = std::cos (kTwoPi * hz / sr);  h->sw = std::sin (kTwoPi * hz / sr);
            h->gl = std::sqrt (1.0f - pan);  h->gr = std::sqrt (1.0f + pan);
            if (q.noise > 0) { h->f.reset(); h->f.set (hz, 1.5f, sr); }
        }
    }
    struct Hit { float amp = 0, decay = 0, noise = 0, s = 0, c = 1, cw = 1, sw = 0, gl = 1, gr = 1, rise = 0, up = 1; int delay = 0; Svf f; };
    std::array<Hit, 96> hits; Svf body[2][3], leakF[2], creak[4]; Rng rng; SlowNoise slow, walk;
    float sr = 48000, leakG = 0, rubG = 0, creakG = 0, creakBurst = 0, creakPh = 0, jitter = 1; int tail = 0;
};
} // namespace aerona
