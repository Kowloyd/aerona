#pragma once
#include "../Engines/Air/AirEngine.h"
#include "../Engines/Air/BellowsController.h"
#include "../Engines/Morph/ProceduralEngine.h"
#include "../Engines/Reed/ReedEngine.h"
#include "../Modulation/Envelope.h"
#include "../Modulation/ModulationMatrix.h"
#include "../Performance/Articulation.h"
#include "../Performance/Tuning.h"

namespace aerona
{
struct Buses { float reed[2][kMaxChunk], noise[2][kMaxChunk], proc[2][kMaxChunk]; };

/** Everything voices read but never write; built once per control slice. */
struct VoiceContext
{
    std::array<ReedSettings, 3> reeds; const Tuning* tuning = nullptr; AirPressure::Settings press; AirNoise::Frame noise; ProceduralSettings proc;
    Envelope::Settings env1 {}, env2 {}; const ModulationMatrix* matrix = nullptr; SourceArray sources {};
    BellowsController::State bellows; float flow = 0, turb = 0, pitchOffset = 0, glideTime = 0, velSens = .35f, sr = 48000, dynHarm = .3f, contrast = .3f, unpitched = 0, breed = 0, swarm = 0, evolve = 0, machine = 0, stepPos = 0, loose = .35f, half = 0, fall = 0, cipher = 0, over = 0, overPos = 0; int step = 0, players = 1; const float* cross = nullptr;
    bool airOn = true, reedOn = true, procOn = false;
};

class Voice
{
public:
    int note = -1; float velocity = 0, pressureAT = 0; bool active = false, held = false, sustained = false; std::uint32_t age = 0;
    Envelope env1, env2; NoteShape shape; int hand = 0; float uniDetune = 0, uniPan = 0, uniGain = 1;

    void prepare (int index) noexcept
    {
        const auto s = (std::uint32_t) index * 31u + 7u;
        for (int i = 0; i < kPlayers; ++i) { reeds[i].seed (s + 1000u * (std::uint32_t) i); pBreath[i].seed (s + 400u + (std::uint32_t) i); } press.seed (s + 1); noise.seed (s + 2); proc.seed (s + 3); rng.seed (s + 4); reset();
    }
    void reset() noexcept { active = held = sustained = false; note = -1; env1.kill(); env2.kill(); press.reset(); noise.reset(); for (auto& r : reeds) r.reset(); level = 0; stuck = false; releaseIn = -1; gateLeft = wait = 0; }

    void start (int n, float vel, float fromPitch, float tunedPitch, const NoteShape& ns, int handIndex, const ReedSettings& rs, bool retrigger) noexcept
    {
        const bool silent = ! active;
        shape = ns; hand = handIndex; gateLeft = ns.gate; releaseIn = -1; clock = 0; wait = silent ? ns.wait : 0.0f;
        note = n; velocity = vel; held = true; wasReleased = false; sustained = false; pressureAT = 0;
        pitch = fromPitch >= 0 ? fromPitch : tunedPitch;
        if (silent || retrigger)
        {
            random = rng.bi();
            if (silent) { env1.kill(); env2.kill(); press.reset(); noise.reset(); level = 0; }
            env1.on(); env2.on();
            for (int i = 0; i < kPlayers; ++i) { reeds[i].start (n, rs, silent, ns.speak); pWait[i] = i == 0 || ns.speak > 1 ? 0.0f : 0.045f * rng.uni(); pGain[i] = silent ? 0.0f : pGain[i]; }
            proc.start (silent); stuck = false; fallNow = 0;
            if (ns.prime > 0) press.value = std::max (press.value, ns.prime);
        }
        active = true;
    }
    /** Honours the articulation's overlap: slurred notes let go slightly late. */
    void release() noexcept
    {
        held = sustained = false;
        if (shape.overlap > 0.001f && releaseIn < 0 && gateLeft <= 0) { releaseIn = shape.overlap; return; }
        env1.off(); env2.off();
    }
    bool keyActive() const noexcept { return active && (held || sustained || releaseIn > 0); }

    void render (const VoiceContext& c, Buses& out, int n) noexcept
    {
        const float dt = (float) n / c.sr;
        if (wait > 0) { wait -= dt; if (! held && ! sustained) reset(); return; }
        clock += dt;
        if (gateLeft > 0 && (gateLeft -= dt) <= 0) { gateLeft = 0; env1.off(); env2.off(); held = sustained = false; }
        if (env1.stage == Envelope::Release && ! wasReleased)
        {
            stuck = rng.uni() < c.cipher * c.cipher * 0.9f;                      // cipher: one rank keeps sounding
            if (stuck) { const int r = std::min (kLayers - 1, (int) (rng.uni() * 3.0f)); for (auto& q : reeds) q.stick (rs0 (c).reg.level[r] > 0.05f ? r : 0); }
        }
        wasReleased = env1.stage == Envelope::Release;
        if (releaseIn > 0 && (releaseIn -= dt) <= 0) { env1.off(); env2.off(); }
        auto s1 = c.env1;  s1.a *= shape.attack;  s1.r *= shape.release;  if (stuck) s1.r = std::max (s1.r, 5.0f + 9.0f * hash01 ((std::uint32_t) age, 3));
        const float e1 = env1.tick (s1, dt), e2 = env2.tick (c.env2, dt);
        const auto& rs = c.reeds[(size_t) shape.regSlot];
        pitch += (c.tuning->pitch[(size_t) std::clamp (note, 0, 127)] - pitch) * (c.glideTime > 0.0055f ? 1.0f - std::exp (-dt * 3.0f / c.glideTime) : 1.0f);

        auto src = c.sources;
        fillSources (src, e1, e2);
        DestArray m; c.matrix->eval (src, m);

        // Swarm: every reed bank flies its own path around the note. Evolve: colour drifts on three unrelated slow cycles.
        const float sw = clamp01 (c.swarm + m % Dst::Swarm), ev = clamp01 (c.evolve + m % Dst::Evolve), mc = clamp01 (c.machine + m % Dst::Machine);
        if ((swarmT -= dt) <= 0) { swarmT = lerp (0.12f, 1.3f, rng.uni()); swarmTau = lerp (0.04f, 0.45f, rng.uni()); swarmGoal = rng.bi() * 9.0f; }
        swarmNow += (swarmGoal - swarmNow) * (1.0f - std::exp (-dt / swarmTau));
        float e3[3]; for (int i = 0; i < 3; ++i) { evPhase[i] += (0.037f + 0.029f * (float) i + 0.02f * (float) (age % 5)) * dt; evPhase[i] -= std::floor (evPhase[i]); e3[i] = ev * std::sin (kTwoPi * evPhase[i]); }
        // Machine: three interlocking groups of voices share one 16-step mechanism.
        gateNow += ((machineHit ((int) (age % 3u), c.step) && c.stepPos < 0.6f ? (c.step % 4 == 0 ? 1.25f : 0.85f) : 0.0f) - gateNow) * (1.0f - std::exp (-dt / 0.003f));

        const float hz = noteToHz (pitch + sw * sw * swarmNow + c.pitchOffset + uniDetune + 12.0f * (m % Dst::Pitch));
        // Dynamic contrast stretches pressure around mezzo-forte; accents are extra air, not extra gain.
        const float push = 0.7f * std::pow (std::max (0.0f, c.bellows.pressure) / 0.7f, 1.0f + c.contrast) * (1.0f + shape.accent * std::exp (-clock / shape.accentTau));
        const float p = press.tick (c.press, push, velocity, 0.8f * (m % Dst::AirPressure), dt);
        const float g1 = e1 * lerp (1.0f, std::pow (velocity, 1.5f + c.contrast), c.velSens) * uniGain * shape.level * lerp (1.0f, gateNow, mc) * (1.0f - 0.4f * (ev + e3[2]) * 0.5f), g0 = level;
        level = g1;

        float reedB[2][kMaxChunk] {}, noiseB[2][kMaxChunk] {}, procB[2][kMaxChunk] {}, opening[kMaxChunk] {};
        if (c.reedOn || c.airOn)
        {
            const bool closing = env1.stage == Envelope::Release && ! stuck;
            const float shut = closing ? 0.0f : 1.0f;                                       // pallet closes on release
            fallNow += ((closing ? c.fall : 0.0f) - fallNow) * std::min (1.0f, dt * 14.0f);
            const float seat = std::clamp (((float) note - 64.0f) / 60.0f, -.5f, .5f);      // where the key sits on the instrument
            ReedVoice::Mods rm { clamp01 (c.half + m % Dst::HalfKey), fallNow, clamp01 (c.overPos + m % Dst::OverPos), clamp01 (c.over + m % Dst::OverAmt), seat, m % Dst::ReedChar, m % Dst::Richness + c.dynHarm * (0.7f * (p - 0.7f) + 0.35f * (velocity - 0.7f)) + 0.45f * e3[0], m % Dst::Detune + 0.5f * sw, m % Dst::OddEven + 0.9f * e3[1], m % Dst::Beating, m % Dst::Instability, clamp01 (c.breed + m % Dst::Breed), c.cross };
            const float open = shut * (1.0f - 0.55f * rm.halfKey);
            const float share = 1.0f / std::sqrt ((float) c.players);
            for (int i = 0; i < kPlayers; ++i)
            {
                const bool in = i < c.players && clock >= pWait[i];
                const float to = in ? share : 0.0f, pg0 = pGain[i];
                if (! in && pg0 < 1.0e-4f) { pGain[i] = 0; continue; }
                pGain[i] += (to - pGain[i]) * std::min (1.0f, dt * 90.0f);
                float scratch[kMaxChunk]; auto pm = rm; float phz = hz, pp = p * open;
                if (c.players > 1)
                {
                    // Every player owns a bellows, a tuning and an opinion about the beat.
                    static constexpr float place[kPlayers] = { -.25f, .6f, -.65f, .3f }, cents[kPlayers] = { 0, 7, -6, 3 };
                    const float b = pBreath[i].tick (0.35f + 0.13f * (float) i, dt);
                    pp *= 1.0f + 0.45f * c.loose * b;  phz *= std::exp2 ((c.loose * (cents[i] * 1.6f + 5.0f * b)) / 1200.0f + sw * sw * (float) i * 0.12f * swarmNow * ((i & 1) ? -1.0f : 1.0f) / 12.0f);
                    pm.seat = std::clamp (place[i] + 0.4f * seat, -1.0f, 1.0f);
                }
                reeds[i].render (rs, pm, phz, pp, c.turb, c.bellows.direction * (i & 1 ? -1.0f : 1.0f), g0 * pg0, g1 * pGain[i], reedB[0], reedB[1], i == 0 ? opening : scratch, n, c.sr);
            }
        }
        if (c.airOn)
        {
            auto f = c.noise; f.noteHz = hz;
            const float un = clamp01 (c.unpitched + m % Dst::Unpitched);
            f.resonance *= 1.0f - un;  f.modulation *= 1.0f - un;
            const float flow = clamp01 (c.flow + 0.6f * (m % Dst::Airflow));
            f.gain = 1.5f * clamp01 (f.gain + 0.6f * (m % Dst::AirNoise) + 0.7f * un) * flow * std::sqrt (flow) * (0.3f + p) * g1 * (1.0f + 1.6f * std::exp (-clock / 0.022f));      // pallet opening puffs
            noise.render (f, opening, noiseB[0], noiseB[1], n, c.sr);
        }
        if (c.procOn) proc.render (c.proc, hz, g0 * 0.8f, g1 * 0.8f, procB[0], procB[1], n, c.sr);

        const float gl = std::sqrt (1.0f - uniPan), gr = std::sqrt (1.0f + uniPan);
        const float voiced = 1.0f - clamp01 (c.unpitched + m % Dst::Unpitched);
        if (c.reedOn) add (reedB, out.reed, gl * voiced * voiced, gr * voiced * voiced, n);
        if (c.airOn)  add (noiseB, out.noise, gl, gr, n);
        if (c.procOn) add (procB, out.proc, gl, gr, n);
        if (env1.stage == Envelope::Idle) { releaseIn = -1; active = held = sustained = false; note = -1; level = 0; stuck = false; for (auto& r : reeds) r.reset(); }
    }
    void fillSources (SourceArray& s, float e1, float e2) const noexcept
    {
        s[(size_t) Src::Env1] = e1;  s[(size_t) Src::Env2] = e2;  s[(size_t) Src::Velocity] = velocity;
        s[(size_t) Src::Aftertouch] = std::max (s[(size_t) Src::Aftertouch], pressureAT);
        s[(size_t) Src::Random] = random;  s[(size_t) Src::KeyTrack] = std::clamp (((float) note - 60.0f) / 48.0f, -1.0f, 1.0f);
    }
    static bool machineHit (int group, int step) noexcept
    {
        static constexpr std::uint16_t t[4] = { 0b1001001010010010, 0b1010101010101010, 0b1000100010011000, 0b1011011010110110 };
        return (t[group & 3] >> (15 - (step & 15))) & 1;
    }
    float currentPitch() const noexcept { return pitch; }
private:
    static void add (const float (&a)[2][kMaxChunk], float (&b)[2][kMaxChunk], float gl, float gr, int n) noexcept
    {
        for (int i = 0; i < n; ++i) { b[0][i] += a[0][i] * gl; b[1][i] += a[1][i] * gr; }
    }
    static constexpr int kPlayers = 4;
    static const ReedSettings& rs0 (const VoiceContext& c) noexcept { return c.reeds[0]; }
    ReedVoice reeds[kPlayers]; SlowNoise pBreath[kPlayers]; float pWait[kPlayers] {}, pGain[kPlayers] {}, fallNow = 0; bool stuck = false, wasReleased = false;
    AirPressure press; AirNoise noise; ProceduralVoice proc; Rng rng; float pitch = 60, random = 0, level = 0, gateLeft = 0, releaseIn = -1, clock = 0, wait = 0, swarmT = 0, swarmTau = .3f, swarmGoal = 0, swarmNow = 0, evPhase[3] {}, gateNow = 1;
};
} // namespace aerona
