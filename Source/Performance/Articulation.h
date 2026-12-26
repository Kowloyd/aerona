#pragma once
#include "../Core/ParameterManager.h"

namespace aerona
{
/** What an articulation does to one note. Consumed by Voice; independent per voice. */
struct NoteShape
{
    float attack = 1, release = 1, accent = 0, accentTau = .12f, level = 1, gate = 0, overlap = 0, transient = 1, wait = 0;
    float speak = 1, prime = 0;            // rhythmic notes: faster reed response and pre-charged chamber
    int regSlot = 0;                       // 0 main register, 1 alternate, 2 left hand
};

/** Chooses the articulation for each note and translates it into a NoteShape. */
class ArticulationEngine
{
public:
    enum Type { AsPlayed, Legato, Staccato, Portato, Tenuto, Marcato, Accent, Sforzando, NonLegato, PhraseLegato, Count };

    void reset() noexcept { selected = -1; lastNote = -1; repeats = 0; clock = 0; lastTime = -10; }
    void advance (float dt) noexcept { clock += dt; }

    /** Returns true when the key is a keyswitch and must not sound. */
    bool keyswitch (const SmoothedParameters& p, int note) noexcept
    {
        if (p.asInt (P::arSwitch) != 3) return false;
        const int k = note - p.asInt (P::arKey);
        if (k < 0 || k >= Count) return false;
        selected = k; return true;
    }
    void controller (const SmoothedParameters& p, int cc, float v) noexcept
    {
        if (p.asInt (P::arSwitch) == 2 && cc == p.asInt (P::arCC)) selected = std::min ((int) Count - 1, (int) (v * (float) Count));
    }
    int current (const SmoothedParameters& p, float vel) const noexcept
    {
        switch (p.asInt (P::arSwitch))
        {
            case 1:  return vel < p[P::arSoftThr] ? p.asInt (P::arSoft) : vel > p[P::arHardThr] ? p.asInt (P::arHard) : p.asInt (P::arMode);
            case 2: case 3: return selected >= 0 ? selected : p.asInt (P::arMode);
            default: return p.asInt (P::arMode);
        }
    }
    NoteShape shape (const SmoothedParameters& p, int note, float vel, bool overlapping) noexcept
    {
        struct A { float att, rel, acc, tau, lvl, gate, ovl, tr; };
        static constexpr A t[Count] = {
            { 1.0f, 1.0f, 0.00f, .12f, 1.00f, 0.00f, 0, 1.0f },      // as played
            { 2.2f, 1.6f, 0.00f, .12f, 0.96f, 0.00f, 1, 0.3f },      // legato
            { 0.5f, 0.5f, 0.25f, .05f, 1.00f, 0.09f, 0, 1.4f },      // staccato
            { 1.3f, 0.9f, 0.10f, .15f, 0.95f, 0.26f, 0, 0.8f },      // portato
            { 1.0f, 1.2f, 0.08f, .30f, 1.03f, 0.00f, .4f, 0.9f },    // tenuto
            { 0.4f, 0.7f, 0.60f, .16f, 1.05f, 0.34f, 0, 1.7f },      // marcato
            { 0.5f, 1.0f, 0.50f, .11f, 1.05f, 0.00f, 0, 1.5f },      // accent
            { 0.3f, 1.0f, 1.10f, .09f, 0.90f, 0.00f, 0, 1.8f },      // sforzando
            { 0.9f, 0.6f, 0.05f, .10f, 1.00f, 0.00f, 0, 1.1f },      // non legato
            { 2.8f, 2.4f, 0.00f, .12f, 0.96f, 0.00f, 3, 0.2f } };    // phrase legato
        const int type = std::clamp (current (p, vel), 0, (int) Count - 1);
        const auto& a = t[type];
        const float w = p[P::arDepth];
        NoteShape s;
        s.attack = lerp (1.0f, a.att, w);  s.release = lerp (1.0f, a.rel, w);  s.accent = a.acc * w;  s.accentTau = a.tau;
        s.level = lerp (1.0f, a.lvl, w);   s.gate = w > 0.01f ? a.gate * p[P::arLength] : 0.0f;       s.overlap = a.ovl * w * p[P::arOverlap];
        s.transient = lerp (1.0f, a.tr, w) * p[P::arTrans] * 2.0f;
        // Slurred attacks only where notes really are connected.
        if ((type == Legato || type == PhraseLegato) && ! overlapping) { s.attack = 1.0f; s.transient = p[P::arTrans]; }

        // Repeated notes: alternating fingers differ slightly in weight and timing.
        if (note == lastNote && clock - lastTime < 0.6) ++repeats; else repeats = 0;
        if (repeats > 0)
        {
            const float f = p[P::arRepeat] * ((repeats & 1) ? 1.0f : -0.4f) * (0.7f + 0.6f * rng.uni());
            s.level *= 1.0f - 0.22f * f;  s.attack *= 1.0f + 0.6f * std::max (0.0f, f);  s.transient *= 1.0f - 0.5f * f;
        }
        lastNote = note; lastTime = clock;
        const float v = p[P::arVar];
        s.attack *= std::exp2 (0.9f * v * rng.bi());  s.release *= std::exp2 (0.7f * v * rng.bi());  s.level *= 1.0f + 0.12f * v * rng.bi();
        return s;
    }
    int lastSelected() const noexcept { return selected; }
private:
    int selected = -1, lastNote = -1, repeats = 0; double clock = 0, lastTime = -10; Rng rng;
};
} // namespace aerona
