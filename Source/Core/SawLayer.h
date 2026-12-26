#pragma once
// MONOLITH supersaw (ThirdParty/Monolith, unchanged) as a second layer that breathes with the bellows.
#include "../Effects/Dirt.h"
#include "../Performance/Tuning.h"
#include "monolith/supersaw/SuperSawEngine.h"

namespace aerona
{
class SawLayer
{
public:
    void prepare (float r)
    {
        sr = r; saw.prepare (r); dirt.prepare (r);
        // MONOLITH builds its shared tables on first use: do that here, never on the audio thread.
        float a[32] {}, b[32] {}; saw.noteOn (72, 0.5f, 1);
        for (int i = 0; i < 64; ++i) saw.process ({ a, b, 32 });
        reset();
    }
    void reset() noexcept { saw.reset(); dirt.reset(); gain = 0; follow = 1; tail = 0; for (auto& o : offs) o.left = 0; }
    void noteOn (int n, float v, float gateSeconds, const Tuning& t) noexcept
    {
        const int g = group (n); saw.setGroupBend (g, t.pitch[(size_t) n] - (float) n); saw.noteOn (n, v, g);
        for (auto& o : offs) if (o.note == n) o.left = 0;
        if (gateSeconds > 0) for (auto& o : offs) if (o.left <= 0) { o = { n, gateSeconds }; break; }
    }
    void noteOff (int n) noexcept    { saw.noteOff (n, group (n)); }
    void sustain (bool b) noexcept   { saw.setSustain (b); }
    void allNotesOff() noexcept      { saw.allNotesOff(); }
    int  activeVoices() const noexcept { return saw.activeVoiceCount(); }

    struct Motion { float bellows = .7f, gate = 1, swarm = 0, pitch = 0, dirtPush = 1; };
    void render (const SmoothedParameters& p, const Motion& m, float* L, float* R, int n) noexcept
    {
        const float dt = (float) n / sr, to = p.on (P::sawOn) ? dbToGain (p[P::sawLevel]) : 0.0f;
        for (auto& o : offs) if (o.left > 0 && (o.left -= dt) <= 0) noteOff (o.note);
        if (to <= 0 && gain < 1.0e-5f) { gain = 0; if (saw.activeVoiceCount() > 0) saw.allNotesOff(); if (tail <= 0) return; }
        if (saw.activeVoiceCount() == 0 && (tail -= n) <= 0) { tail = 0; return; }
        if (saw.activeVoiceCount() > 0) tail = (int) (0.05f * sr);

        using namespace monolith::supersaw;
        SawParams s;
        s.config = (SawConfig) p.asInt (P::sawLayout); s.density = p[P::sawDens]; s.detune = p[P::sawDetune]; s.mix = p[P::sawMix]; s.width = p[P::sawWidth]; s.octave = p.asInt (P::sawOct); s.subLevel = p[P::sawSub];
        s.cutoffHz = 40.0f * std::pow (450.0f, p[P::sawCut]); s.resonance = p[P::sawRes]; s.drive = p[P::sawDrive]; s.ampEnv = { p[P::sawAtt], 0.4f, 1.0f, p[P::sawRel] }; s.glide = p[P::sawGlide];
        s.voiceMode = (VoiceMode) p.asInt (P::sawMode); s.velocity = 0.5f; s.drift = 0.15f + 0.85f * m.swarm; s.modDetune = 0.4f * m.swarm * m.swarm; s.modPitchSemis = m.pitch;
        const float breath = clamp01 (m.bellows / 0.8f), f = p[P::sawFollow]; s.modCutoffSemis = -30.0f * f * (1 - breath);
        saw.setParams (s);  saw.process ({ L, R, n });
        Dirt::Settings d { p.on (P::sawDirt), p[P::sdFuzz] * m.dirtPush, p[P::sdFold] * m.dirtPush, p[P::sdCrush], p[P::sdRing], p[P::dtRingHz], 20000, 0 };
        dirt.process (d, L, R, n);
        const float fTo = dbToGain (-30.0f * f * (1 - breath)) * m.gate, gi = (to - gain) * std::min (1.0f, dt / 0.008f) / (float) n, fi = (fTo - follow) * std::min (1.0f, dt / 0.005f) / (float) n;
        for (int i = 0; i < n; ++i) { gain += gi; follow += fi; const float g = gain * follow * 0.55f; L[i] *= g; R[i] *= g; }
    }
private:
    static int group (int n) noexcept { return 1 + ((n % 12) + 12) % 12; }
    struct Off { int note = -1; float left = 0; }; std::array<Off, 24> offs {};
    monolith::supersaw::SuperSawEngine saw; Dirt dirt; float sr = 48000, gain = 0, follow = 1; int tail = 0;
};
} // namespace aerona
