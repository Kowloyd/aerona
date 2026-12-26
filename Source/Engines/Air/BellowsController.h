#pragma once
#include "../../Utilities/DSPUtilities.h"

namespace aerona
{
/** Pressure source for the whole instrument. Output is physical-style state
    (pressure, flow, direction) consumed by both the REED and AIR engines.

    Order of influence: base pressure (manual / MIDI / automatic curve) -> phrase dynamics ->
    gestures (shake, tremolo, pulse, flutter, accents) -> nonlinear hand response -> moving mass. */
class BellowsController
{
public:
    enum Mode { Manual, Midi, Automatic };
    enum Direction { Push, Pull, Alternate };
    struct Settings
    {
        int mode = 0, direction = 2, curve = 0;
        float pressure = .75f, flow = .5f, inertia = .35f, flutter = 0, noise = 0, instability = 0,
              response = 0, rate = .25f, depth = .6f, lfo = 0, midi = 1, midiFlow = 0;
        // gestures
        float shake = 0, shakeRate = 6.5f, vibrato = 0, vibRate = 5.2f, vibOnset = .4f, tremolo = 0, tremRate = 7,
              pulse = 0, pulsePhase = 0, cresc = 0, crescTime = 3, accent = 0, revAccent = 0, random = 0, sens = .5f, release = 2,
              phrase = 0, phraseTime = 4;
        float ricochet = 0, rcPhase = 0, rcGain = 1, tight = .5f; int rcStroke = 0;   // figure resolved by the engine from song position
        bool strokes = false;
        int subito = 0;
        bool notesActive = false;
    };
    struct State { float pressure = 0, flow = 0, direction = 1, vibratoCents = 0, speed = 0, opening = .4f, knock = 0; bool reversed = false; };

    void prepare() { drift.seed (11); gust.seed (23); human.seed (37); reset(); }
    void reset() noexcept
    {
        pos = vel = 0; phase = 0; flutterPhase = shakePhase = vibPhase = tremPhase = 0; sign = 1; dirSmooth = 1; wasActive = false;
        phraseClock = 0; accentEnv = 0; sinceFlip = 10; hold = 0; state = {}; lastSubito = 0; primed = false; opening = .4f; flip = false; lastStroke = -1;
    }

    /** Note-on gesture: an arm accent proportional to velocity. */
    void strike (float velocity, const Settings& s) noexcept
    {
        accentEnv = std::max (accentEnv, s.accent * lerp (1.0f, velocity * velocity * 1.6f, s.sens));
    }

    /** One deliberate change of direction, e.g. from an arpeggiator accent. */
    void turn() noexcept { flip = true; }

    const State& tick (const Settings& s, float dt) noexcept
    {
        state.reversed = false;  state.knock = 0;
        const float before = sign;
        if (s.notesActive && ! wasActive)
        {
            phase = 0; phraseClock = 0;
            if (s.direction == Alternate && s.mode != Automatic) sign = -sign;
        }
        wasActive = s.notesActive;
        if (s.notesActive) phraseClock += dt;
        const float jitter = 1.0f + 0.35f * s.random * human.tick (2.5f, dt);

        float target = s.pressure;
        if (s.mode == Midi) target *= s.midi;
        else if (s.mode == Automatic)
        {
            phase += s.rate * jitter * dt;
            if (phase >= 1.0) { phase -= std::floor (phase); if (s.direction == Alternate) sign = -sign; }
            target *= 1.0f - s.depth + s.depth * shape (s.curve, (float) phase);
        }
        target += s.lfo * 0.5f;

        // Phrase dynamics
        if (s.cresc != 0.0f)
        {
            const float t = std::min (1.0f, phraseClock / s.crescTime), e = t * t * (3.0f - 2.0f * t);
            target *= s.cresc > 0 ? 1.0f - s.cresc * 0.85f * (1.0f - e) : 1.0f + s.cresc * 0.85f * e;
        }
        if (s.phrase > 0.0f)
        {
            const float a = std::sin (kPi * std::min (1.0f, phraseClock / s.phraseTime));
            target *= 1.0f - 0.6f * s.phrase * (1.0f - a);
        }
        if (s.subito == 1) target *= 0.3f; else if (s.subito == 2) target = std::max (target * 1.5f, 0.95f);

        if (s.direction != Alternate && s.shake < 0.01f && s.ricochet < 0.01f && ! s.strokes) sign = s.direction == Pull ? -1.0f : 1.0f;

        // Shake: the arm reverses every half cycle; pressure collapses briefly at each turn.
        if (s.shake > 0.0f && s.notesActive)
        {
            shakePhase += s.shakeRate * jitter * dt;
            if (shakePhase >= 1.0f) { shakePhase -= std::floor (shakePhase); sign = -sign; }
            const float w = std::sin (kPi * shakePhase);
            target *= 1.0f - s.shake * 0.8f * (1.0f - std::sqrt (std::max (0.0f, w)));
        }
        else shakePhase = 0;

        // Ricochet: the closed bellows frames bounce against each other. Every bounce is a full stroke -
        // a new direction, a burst of pressure, and the corners knocking together.
        if (s.ricochet > 0.0f && s.notesActive)
        {
            if (s.rcStroke != lastStroke) { lastStroke = s.rcStroke; sign = -sign; state.knock = s.rcGain * s.ricochet; }
            const float a = 0.07f, body = s.rcPhase < a ? s.rcPhase / a : std::exp (-(s.rcPhase - a) * (0.8f + 5.5f * s.tight));
            target *= lerp (1.0f, 1.45f * s.rcGain * body, s.ricochet);
        }
        if (flip) { flip = false; if (s.notesActive) sign = -sign; }
        if (sign != before) { state.reversed = true; if (phraseClock > 0.05f && s.ricochet < 0.3f) sinceFlip = 0; }          // between phrases there is nothing to interrupt
        sinceFlip += dt;
        if (sinceFlip < 0.5f) target *= 1.0f - 0.35f * std::exp (-sinceFlip / 0.03f) + 0.7f * s.revAccent * std::exp (-sinceFlip / 0.09f) * std::min (1.0f, sinceFlip / 0.012f);

        tremPhase += s.tremRate * jitter * dt;  tremPhase -= std::floor (tremPhase);
        target *= 1.0f - s.tremolo * 0.75f * (0.5f - 0.5f * std::cos (kTwoPi * tremPhase));
        if (s.pulse > 0.0f) target *= 1.0f - s.pulse * 0.85f * (1.0f - std::exp (-3.5f * s.pulsePhase) * std::min (1.0f, s.pulsePhase * 30.0f));

        accentEnv *= std::exp (-dt / 0.11f);
        target *= 1.0f + 0.9f * accentEnv;

        const float vibIn = s.vibOnset <= 0.001f ? 1.0f : clamp01 (phraseClock / s.vibOnset);
        vibPhase += s.vibRate * jitter * dt;  vibPhase -= std::floor (vibPhase);
        const float vib = s.vibrato * vibIn * vibIn * std::sin (kTwoPi * vibPhase);
        target *= 1.0f + 0.22f * vib;
        state.vibratoCents = 14.0f * vib;

        // Nonlinear hand response: negative values open late, positive values open early.
        target = std::pow (std::clamp (target, 0.0f, 1.25f), std::exp2 (-1.6f * s.response));

        flutterPhase += (6.2f + 1.4f * drift.value) * dt;  flutterPhase -= std::floor (flutterPhase);
        target *= 1.0f + s.flutter * 0.38f * std::sin (kTwoPi * flutterPhase);
        target *= 1.0f + s.instability * 0.30f * drift.tick (0.7f, dt);
        target *= 1.0f + s.noise * 0.30f * gust.tick (23.0f, dt);

        if (! primed) { primed = true; pos = target; }                                    // the arm is already resting on the bellows
        // Critically damped mass: inertia moves the corner from ~28 Hz to ~0.5 Hz.
        double w = kTwoPi * 28.0 * std::pow (0.018, (double) s.inertia);
        if (s.subito != lastSubito) { lastSubito = s.subito; quick = 0.15f; }
        if (quick > 0) { quick -= dt; w = std::max (w, kTwoPi * 20.0); }                 // subito ignores inertia
        if (s.ricochet > 0.0f) w = std::max (w, (double) (kTwoPi * 34.0f * s.ricochet));
        const int steps = 1 + (int) (w * dt * 2.5);
        const double h = (double) dt / steps;
        for (int i = 0; i < steps; ++i)
        {
            vel += h * (w * w * (target - pos) - 2.0 * w * vel);
            pos += h * vel;
        }
        pos = std::clamp (pos, 0.0, 1.5);

        // Bellows release: pressure bleeds away after the last key, and is back at once for the next one.
        hold += s.notesActive ? (1.0f - hold) * std::min (1.0f, dt * 400.0f) : -hold * (1.0f - std::exp (-dt * 3.0f / s.release));

        dirSmooth += (sign - dirSmooth) * std::min (1.0f, dt * 45.0f);
        const float speed = std::min (4.0f, (float) std::abs (vel));
        state.pressure  = (float) pos * hold;
        state.flow      = clamp01 ((s.flow + s.midiFlow) * (0.75f * (float) pos + 0.12f * speed) * 1.6f) * hold;
        state.direction = dirSmooth;
        // Pushing empties the bellows, pulling fills them: the air volume behind the reeds keeps changing.
        opening += -dirSmooth * state.flow * dt * 0.28f;
        if (opening < 0.05f || opening > 0.95f) { opening = std::clamp (opening, 0.05f, 0.95f); if (s.direction == Alternate && s.notesActive && sinceFlip > 0.4f) flip = true; }
        state.opening = opening;
        state.speed     = (0.25f * speed + 0.4f * (float) pos) * hold;
        return state;
    }
    const State& get() const noexcept { return state; }

    /** Automatic movement curves, t in [0, 1). */
    static float shape (int curve, float t) noexcept
    {
        switch (curve)
        {
            case 1:  { const float e = std::min (t, 1.0f - t) * 14.0f; return e < 1.0f ? e * e * (3 - 2 * e) : 1.0f; }
            case 2:  return t < 0.85f ? std::pow (t / 0.85f, 2.2f) : (1.0f - t) / 0.15f;
            case 3:  return 0.5f - 0.5f * std::cos (kTwoPi * t * 8.0f);
            case 4:  return std::exp (-5.0f * t) + 0.35f * t;
            case 5:  return t < 0.92f ? t / 0.92f : (1.0f - t) / 0.08f;            // crescendo
            case 6:  return t < 0.06f ? t / 0.06f : 1.0f - (t - 0.06f) / 0.94f;    // diminuendo
            case 7:  return 0.5f + 0.5f * std::sin (kTwoPi * t) * std::cos (kTwoPi * 3.0f * t);   // uneven oscillation
            default: { const float x = std::sin (kPi * t); return x * x; }
        }
    }
private:
    double pos = 0, vel = 0, phase = 0;
    float flutterPhase = 0, shakePhase = 0, vibPhase = 0, tremPhase = 0, sign = 1, dirSmooth = 1, phraseClock = 0, accentEnv = 0, sinceFlip = 10, hold = 0, quick = 0, opening = .4f; bool flip = false; int lastStroke = -1;
    int lastSubito = 0; bool wasActive = false, primed = false;
    SlowNoise drift, gust, human; State state;
};
} // namespace aerona
