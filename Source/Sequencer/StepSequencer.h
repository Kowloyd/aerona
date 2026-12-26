#pragma once
#include "../Core/ParameterManager.h"
#include "../Modulation/LFO.h"

namespace aerona
{
/** Start of grid step `s` in beats; swing delays every odd step by up to half a step. */
inline double gridTime (long s, double len, float swing) noexcept { return ((double) s + ((s & 1) ? 0.5 * swing : 0.0)) * len; }

/** First grid line strictly after beat `b`; lets the engine cut its slices so that triggers are sample accurate. */
inline double nextGridTime (double b, double len, float swing) noexcept
{
    const long s = (long) std::floor (b / len);
    for (long g = s - 1; g <= s + 2; ++g) if (const double t = gridTime (g, len, swing); t > b + 1.0e-9) return t;
    return b + len;
}

/** Fires once per grid line in [b0, b1). When a phrase begins just after a line - a chord played or
    recorded a few milliseconds late - that line is honoured immediately instead of being skipped. */
struct GridTrigger
{
    bool armed = true;
    void arm() noexcept { armed = true; }

    /** fire (gridIndex, beatsUntilNextLine) */
    template <typename Fn>
    void run (double b0, double b1, double len, float swing, Fn&& fire) noexcept
    {
        const long now = (long) std::floor (b0 / len);
        if (armed)
        {
            armed = false;
            for (long g = now + 1; g >= now - 1; --g)
            {
                const double t = gridTime (g, len, swing);
                if (t >= b1) continue;
                if (t < b0 && b0 - t < 0.35 * len) fire (g, gridTime (g + 1, len, swing) - b0);
                break;
            }
        }
        for (long g = now - 1; g <= now + 1; ++g)
            if (const double t = gridTime (g, len, swing); t >= b0 && t < b1) fire (g, gridTime (g + 1, len, swing) - t);
    }
};

/** Sixteen steps driven by song position. Stateless apart from the last mod value, so host loops
    and transport jumps cannot leave it out of sync. */
class StepSequencer
{
public:
    struct Hit { int step, pitch; float velocity; double gateBeats; };

    /** Calls fire(Hit) for each trigger falling inside [b0, b1). */
    template <typename Fn>
    void tick (const SmoothedParameters& p, double b0, double b1, Fn&& fire) noexcept
    {
        const double len = divisionBeats (p.asInt (P::seqRate));
        const float sw = p[P::swing];
        const int n = std::clamp (p.asInt (P::seqLen), 1, P::kSteps), dir = p.asInt (P::seqDir);
        const long now = (long) std::floor (b0 / len);
        for (long g = now - 1; g <= now + 1; ++g)
        {
            const double t0 = gridTime (g, len, sw), t1 = gridTime (g + 1, len, sw);
            if (t1 <= b0 || t0 >= b1) continue;
            const int st = map (g, n, dir);
            if (t0 >= b0 || current < 0) { current = st; }
            else if (g == now || b0 >= t0) current = st;
            const bool on = p.on (P::stepP (st, P::StOn));
            modTarget = on ? p[P::stepP (st, P::StMod)] : 0.0f;
            if (! on) continue;
            if (hash01 ((std::uint32_t) g, 51) >= p[P::stepP (st, P::StProb)] && p[P::stepP (st, P::StProb)] < 0.999f) continue;
            const int r = std::clamp (p.asInt (P::stepP (st, P::StRatchet)), 1, 4);
            const double sub = (t1 - t0) / r;
            if (late.armed && t0 < b0 && b0 - t0 < 0.35 * len) fire (Hit { st, p.asInt (P::stepP (st, P::StPitch)), p[P::stepP (st, P::StVel)], (std::min (t0 + sub, t1) - b0) * p[P::stepP (st, P::StGate)] });
            for (int k = 0; k < r; ++k)
            {
                const double t = t0 + k * sub;
                if (t >= b0 && t < b1)
                    fire (Hit { st, p.asInt (P::stepP (st, P::StPitch)), p[P::stepP (st, P::StVel)] * (k ? 0.85f : 1.0f), sub * p[P::stepP (st, P::StGate)] });
            }
        }
        late.armed = false;
    }
    /** Next step or ratchet start after b. */
    double nextTrigger (const SmoothedParameters& p, double b) const noexcept
    {
        const double len = divisionBeats (p.asInt (P::seqRate)); const float sw = p[P::swing];
        double best = nextGridTime (b, len, sw);
        const int n = std::clamp (p.asInt (P::seqLen), 1, P::kSteps); const long now = (long) std::floor (b / len);
        for (long g = now - 1; g <= now; ++g)
        {
            const double t0 = gridTime (g, len, sw), t1 = gridTime (g + 1, len, sw); const int r = std::clamp (p.asInt (P::stepP (map (g, n, p.asInt (P::seqDir)), P::StRatchet)), 1, 4);
            for (int k = 1; k < r; ++k) if (const double t = t0 + k * (t1 - t0) / r; t > b + 1.0e-9) best = std::min (best, t);
        }
        return best;
    }
    float modulation (float dt) noexcept { return mod += (modTarget - mod) * std::min (1.0f, dt * 220.0f); }
    void  stop() noexcept { current = -1; modTarget = 0; late.arm(); }
    GridTrigger late;                      // armed by the engine at the start of a phrase
    int   currentStep() const noexcept { return current; }

    static int map (long g, int n, int dir) noexcept
    {
        auto wrap = [] (long a, long m) { return (int) (((a % m) + m) % m); };
        switch (dir)
        {
            case 1:  return n - 1 - wrap (g, n);
            case 2:  { if (n < 2) return 0; const int k = wrap (g, 2 * n - 2); return k < n ? k : 2 * n - 2 - k; }
            case 3:  return std::min (n - 1, (int) (hash01 ((std::uint32_t) g, 17) * (float) n));
            default: return wrap (g, n);
        }
    }
private:
    int current = -1; float mod = 0, modTarget = 0;
};
} // namespace aerona
