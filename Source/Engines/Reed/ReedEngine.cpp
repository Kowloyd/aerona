#include "ReedEngine.h"

namespace aerona
{
void ReedSettings::load (const SmoothedParameters& p, int registerIndex) noexcept
{
    harmonics = { p[P::rdRich], p[P::rdBalance], p[P::rdOddEven], p[P::rdUpper], p[P::rdTilt], p[P::rdHarmInst] };
    coupling  = { p[P::rdCoupling], p[P::rdCoupFreq], p[P::rdInteract] };
    reg.load (p, registerIndex);  musette.load (p);
    chaos = p[P::exInst]; irregular = p[P::exIrreg]; prepared = p[P::exPrep]; preparation = p.asInt (P::exPrepType);
    detune = p[P::rdDetune]; phase = p[P::rdPhase]; mech = p[P::rdMech]; age = p[P::rdAge]; metal = p[P::rdMetal];
    pitchVar = p[P::rdPitchVar]; attIrr = p[P::rdAttIrr]; release = p[P::rdRelease]; spread = p[P::rdSpread]; scoop = p[P::acScoop]; mix = p[P::reedMix];
}

void ReedVoice::seed (std::uint32_t s) noexcept
{
    rng.seed (s); wobble.seed (s + 100);
    for (int l = 0; l < kLayers; ++l) { drift[l].seed (s * 7 + (std::uint32_t) l); flick[l].seed (s * 11 + 90u + (std::uint32_t) l); }
}

void ReedVoice::start (int note, const ReedSettings& s, bool fromSilence, float quick) noexcept
{
    // Every physical reed has its own fixed error, so the same key always sounds the same way.
    // There are two of them per rank: one speaks on push, the other on pull.
    for (int l = 0; l < kLayers; ++l)
    {
        errPush[l] = hash01 ((std::uint32_t) note, (std::uint32_t) l + 1) * 2.0f - 1.0f;
        errPull[l] = hash01 ((std::uint32_t) note, (std::uint32_t) l + 57) * 2.0f - 1.0f;
    }
    solo = -1; soloNow = 0;
    if (fromSilence) { doubled = -1; std::memset (hb, 0, sizeof hb); }
    noteErr = rng.bi();  age = 0;
    speak = quick > 1.0f ? quick : std::exp2 (-1.8f * s.attIrr * rng.uni());
    if (fromSilence) tilt.reset();
    osc.start (s.phase, rng, fromSilence, quick > 1.0f ? 0.4f : 0.03f);
}

void ReedVoice::render (const ReedSettings& s, const Mods& m, float hz, float pressure, float turb, float direction,
                        float gain0, float gain1, float* L, float* R, float* opening, int n, float sr) noexcept
{
    const float dt = (float) n / sr;  age += dt;
    const float chaos = clamp01 (s.chaos + m.chaos), prep = s.prepared;
    ReedOscillator::Frame f;
    const float dirMix = 0.5f + 0.5f * direction;
    for (int l = 0; l < kLayers; ++l) reedErr[l] = lerp (errPull[l], errPush[l], dirMix);
    if (solo >= 0) soloNow += (1.0f - soloNow) * std::min (1.0f, dt * 6.0f);
    auto h = s.harmonics;
    h.rich = clamp01 (h.rich + 0.07f * reedErr[0]);  h.upper = clamp01 (h.upper + 0.10f * reedErr[1] - 0.55f * m.halfKey);
    h.rich = clamp01 (h.rich + m.richness + 0.6f * s.irregular * drift[0].value);
    h.upper = clamp01 (h.upper + 0.5f * m.character - 0.35f * s.age + 0.04f * direction);
    h.oddEven = std::clamp (h.oddEven + m.oddEven + 1.4f * s.irregular * drift[1].value, -1.0f, 1.0f);
    f.shape = h.shape (wobble.tick (5.0f + 9.0f * s.irregular, dt));
    f.shape.bias *= 1.0f + 0.8f * chaos * wobble.value;

    static constexpr float pattern[kLayers] = { 0.0f, 1.0f, -1.0f, 0.5f };
    static constexpr float panPos[kLayers]  = { -0.15f, 0.8f, -0.8f, 0.3f };
    const float sag = -5.0f * (pressure - 0.7f) - 1.2f * direction;      // cents: free reeds flatten under load
    float total = 0;
    const auto tuned = s.musette.resolve (s.reg, hz, reedErr, m.beating);
    for (int l = 0; l < kLayers; ++l)
    {
        const float d = drift[l].tick ((1.3f + 0.4f * (float) l) * (1.0f + 5.0f * chaos + 2.0f * s.irregular), dt);
        const float fl = flick[l].tick (17.0f + 9.0f * (float) l, dt);              // turbulence in the slot: never the same cycle twice
        float cents = 7.0f * m.life * fl + tuned.cents[l] + pattern[l] * (s.detune + 40.0f * m.detune) + sag
                          + 7.0f * s.age * reedErr[l] + 6.0f * s.pitchVar * noteErr + 7.0f * s.mech * d + 5.0f * turb - 38.0f * s.scoop * std::exp (-age / (0.018f + 0.012f * (float) l)) - 115.0f * m.halfKey * (0.75f + 0.25f * reedErr[l]) - 90.0f * m.fall + 130.0f * chaos * chaos * d;
        if (s.preparation == 3) cents += 70.0f * prep * reedErr[l] + 25.0f * prep * d;                       // loose pins
        f.hz[l] = hz * s.reg.ratio[l] * std::exp2 (cents / 1200.0f) + tuned.hz[l];
        f.level[l] = tuned.level[l] * std::max (0.0f, 1.0f + (0.25f * s.mech + 0.9f * chaos) * d) * (1.0f + 0.2f * s.age * reedErr[l]);
        if (solo >= 0 && l != solo) f.level[l] *= 1.0f - soloNow;
        f.level[l] *= 1.0f + 0.16f * reedErr[l];
        f.level[l] *= 1.0f + 0.30f * m.life * fl;
        f.pan[l] = std::clamp (panPos[l] * s.spread + m.seat, -1.0f, 1.0f);
        total += f.level[l] * f.level[l];
    }
    s.coupling.apply (osc.sines(), osc.cosines(), f.level, f.hz);
    const float norm = 0.25f / std::sqrt (std::max (0.6f, total));
    for (auto& v : f.level) v *= norm;

    f.pressure = pressure; f.ringSeconds = std::max (0.004f, s.release * 0.5f);
    f.interaction = s.coupling.interaction * 2.2f; f.speak = speak; f.mix = s.mix;
    f.metal = norm * (clamp01 (s.metal + 0.6f * std::max (0.0f, m.character)) + (s.preparation == 2 ? 2.2f * prep : 0.0f));

    float tl[kMaxChunk] {}, tr[kMaxChunk] {};
    // Bright high reeds need headroom above the audio band: they run at 2x and are halved with a polyphase
    // allpass pair. Low reeds are already band-limited by their own leakage. Decided once per note.
    if (doubled < 0) { float top = 0; for (int l = 0; l < kLayers; ++l) if (f.level[l] > 0.001f) top = std::max (top, f.hz[l]); doubled = sr < 60000.0f && 5.6f * top / (0.5f * sr) > 0.8f * f.shape.soft; }
    if (doubled > 0)
    {
        float a[2][2 * kMaxChunk] {}, op[2 * kMaxChunk] {};
        osc.render (f, a[0], a[1], op, 2 * n, 2.0f * sr);
        static constexpr float k[2][2] = { { 0.07986642623635751f, 0.5453536510711322f }, { 0.28382934487410993f, 0.8344118914807379f } };
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                float v[2] = { a[c][2 * i + 1], a[c][2 * i] };
                for (int b = 0; b < 2; ++b) for (int st = 0; st < 2; ++st) { auto* z = hb[c][b][st]; const float o = z[0] + k[b][st] * (v[b] - z[1]); z[0] = v[b]; z[1] = o; v[b] = o; }
                (c ? tr : tl)[i] = 0.5f * (v[0] + v[1]);
            }
        for (int i = 0; i < n; ++i) opening[i] = op[2 * i];
    }
    else osc.render (f, tl, tr, opening, n, sr);

    // Overtone singing: a narrow resonance glides across the reed's own partials, like a throat behind it.
    if (m.overAmt > 0.001f)
    {
        const float target = hz * s.reg.ratio[0] * (1.5f + 13.0f * clamp01 (m.overPos) * clamp01 (m.overPos) + 2.0f * clamp01 (m.overPos));
        overHz = overHz <= 0 ? target : overHz + (target - overHz) * std::min (1.0f, dt * 40.0f);
        for (auto& o : over) o.set (std::min (overHz, sr * 0.4f), 16.0f, sr);
        const float dry = 1.0f - 0.75f * m.overAmt, wet = 0.55f * m.overAmt;
        for (int i = 0; i < n; ++i) { tl[i] = dry * tl[i] + wet * over[0].tick (tl[i]).bp; tr[i] = dry * tr[i] + wet * over[1].tick (tr[i]).bp; }
    }
    tilt.process (std::clamp (h.tilt - 0.25f * s.age + 0.3f * m.character - (s.preparation == 1 ? 0.9f * prep : 0.0f), -1.8f, 1.2f), tl, tr, n, sr);
    if (prep > 0.001f)
    {
        if (s.preparation == 0)          // paper over the reed plate: rattles only while the swing is wide enough
            for (int i = 0; i < n; ++i)
            {
                const float x = tl[i] + tr[i], over = std::max (0.0f, std::abs (x) - 0.10f);
                buzz += 0.35f * (over * rng.bi() * 5.0f - buzz);
                const float b = prep * (buzz + 0.35f * softClip (9.0f * over) * (x > 0 ? 0.5f : -0.3f) * std::abs (x));
                tl[i] += b;  tr[i] += 0.8f * b;
            }
        else if (s.preparation == 1)     // felt: quick damping after the attack
        {
            const float g = lerp (1.0f, 0.12f + 0.88f * std::exp (-age * 7.0f), prep);
            for (int i = 0; i < n; ++i) { tl[i] *= g; tr[i] *= g; }
        }
        else if (s.preparation == 2)     // rods clamped to the tongue: inharmonic amplitude interference
        {
            const float w = kTwoPi * std::min (hz * 1.4142f * (1.0f + 0.2f * reedErr[0]), sr * 0.4f) / sr, cw = std::cos (w), sw = std::sin (w);
            for (int i = 0; i < n; ++i)
            {
                const float ns = ringS * cw + ringC * sw;  ringC = ringC * cw - ringS * sw;  ringS = ns;
                const float g = 1.0f - 0.65f * prep * (0.5f - 0.5f * ns) + 0.5f * prep * ns;
                tl[i] *= g;  tr[i] *= g;
            }
            const float k = 1.5f - 0.5f * (ringS * ringS + ringC * ringC);  ringS *= k;  ringC *= k;
        }
    }
    const float gi = (gain1 - gain0) / (float) n; float g = gain0;
    for (int i = 0; i < n; ++i) { g += gi; L[i] += tl[i] * g; R[i] += tr[i] * g; }
}
} // namespace aerona
