#pragma once
#include "StepSequencer.h"

namespace aerona
{
struct HeldNotes
{
    struct N { int note; float vel; };
    std::array<N, 32> n {}; int count = 0;
    void add (int note, float vel) noexcept { remove (note); if (count < 32) n[(size_t) count++] = { note, vel }; }
    void remove (int note) noexcept
    {
        for (int i = 0; i < count; ++i) if (n[(size_t) i].note == note) { for (int k = i; k + 1 < count; ++k) n[(size_t) k] = n[(size_t) k + 1]; --count; return; }
    }
    void clear() noexcept { count = 0; }
};

class Arpeggiator
{
public:
    enum Mode { Up, Down, UpDown, Random, Chord, Converge, Drunk, Shards, Spiral };
    void restart() noexcept { index = 0; walk = 0; grid.arm(); }

    /** Euclidean rhythm: `pulses` spread as evenly as possible over `length` steps. */
    static bool euclid (long step, int pulses, int length, int rotate) noexcept
    {
        const long s = (((step + rotate) % length) + length) % length;
        return pulses >= length || (s * pulses) % length < pulses;
    }
    double nextTrigger (const SmoothedParameters& p, double b) const noexcept
    {
        const double len = divisionBeats (p.asInt (P::arpRate)), main = nextGridTime (b, len, p[P::swing]);
        return subLeft > 0 && subBeat > b ? std::min (main, subBeat) : main;
    }

    /** fire (note, velocity, gateBeats), ghost (note, velocity) on steps that stay silent. Rhythm follows song position; the note order follows the phrase. */
    template <typename Fn, typename Gh>
    void tick (const SmoothedParameters& p, const HeldNotes& held, double b0, double b1, Fn&& fire, Gh&& ghost) noexcept
    {
        if (held.count == 0) { restart(); subLeft = 0; return; }
        const double len = divisionBeats (p.asInt (P::arpRate));
        while (subLeft > 0 && subBeat < b1)
        {
            if (subBeat >= b0 - 1.0e-6) play (p, held, len, subGate, 0.8f, fire);
            subBeat += subStep; --subLeft;
        }
        grid.run (b0, b1, len, p[P::swing], [&] (long g, double room)
        {
            subLeft = 0;
            const int cycle = std::clamp (p.asInt (P::arpLength), 1, 16);
            if (! euclid (g, p.asInt (P::arpPulses), cycle, p.asInt (P::arpRotate))) { ghost (held.n[(size_t) ((unsigned) g % (unsigned) held.count)].note, held.n[0].vel); return; }
            if (const float c = p[P::arpChance]; c < 0.999f && hash01 ((std::uint32_t) g, 71) >= c) { ghost (held.n[(size_t) ((unsigned) g % (unsigned) held.count)].note, held.n[0].vel); return; }
            seed = (std::uint32_t) g;
            advance (p, held);
            const float vel = ((((g % cycle) + cycle) % cycle) % 4 == 0) ? 1.0f : 1.0f - 0.55f * p[P::arpAccent];
            const double step = std::min (len, room), gate = step * p[P::arpGate];
            if (hash01 (seed, 73) < p[P::arpRatchet])
            {
                const int r = 2 + (int) (hash01 (seed, 79) * 2.99f);
                subStep = step / r;  subLeft = r - 1;  subGate = subStep * p[P::arpGate];  subBeat = std::max (b0, gridTime (g, len, p[P::swing])) + subStep;
                play (p, held, len, subGate, vel, fire);
            }
            else play (p, held, len, gate, vel, fire);
        });
    }
private:
    void advance (const SmoothedParameters& p, const HeldNotes& held) noexcept
    {
        const int total = held.count * std::clamp (p.asInt (P::arpOct), 1, 4), k = (int) (index & 0x3fffffffu);
        switch (p.asInt (P::arpMode))
        {
            case Down:     pos = total - 1 - k % total; break;
            case UpDown:   { const int c = total > 1 ? 2 * total - 2 : 1, q = k % c; pos = q < total ? q : c - q; break; }
            case Random:   pos = std::min (total - 1, (int) (hash01 (index, 33) * (float) total)); break;
            case Converge: { const int q = k % total; pos = (q & 1) ? total - 1 - q / 2 : q / 2; break; }
            case Drunk:    walk += hash01 (seed, 83) < 0.5f ? -1 : hash01 (seed, 89) < 0.25f ? 2 : 1; pos = walk = std::clamp (walk, 0, total - 1); break;
            case Shards:   { const int cell = k / 3; pos = (std::min (total - 1, (int) (hash01 ((std::uint32_t) cell, 97) * (float) total)) + k % 3) % total; break; }   // three-note splinters
            case Spiral:   pos = (int) (((long) k * (k + 1) / 2) % total); break;                                                                                         // ever wider leaps
            case Chord:    pos = k; break;
            default:       pos = k % total; break;
        }
        ++index;
    }
    template <typename Fn>
    void play (const SmoothedParameters& p, const HeldNotes& held, double, double gate, float vel, Fn&& fire) noexcept
    {
        auto s = held.n;
        std::sort (s.begin(), s.begin() + held.count, [] (auto& a, auto& b) { return a.note < b.note; });
        const int oct = std::clamp (p.asInt (P::arpOct), 1, 4);
        int bend = 0;
        if (hash01 (seed, 101) < p[P::arpMutate]) { static constexpr int leap[6] = { 12, 7, -12, 19, 5, 24 }; bend = leap[std::min (5, (int) (hash01 (seed, 103) * 6.0f))]; }
        if (p.asInt (P::arpMode) == Chord)
            for (int i = 0; i < held.count; ++i) fire (s[(size_t) i].note + 12 * (pos % oct) + bend, s[(size_t) i].vel * vel, gate);
        else
        {
            const int i = std::clamp (pos, 0, held.count * oct - 1); const auto& x = s[(size_t) (i % held.count)];
            fire (x.note + 12 * (i / held.count) + bend, x.vel * vel, gate);
        }
    }
    GridTrigger grid; unsigned index = 0; std::uint32_t seed = 0; int pos = 0, walk = 0, subLeft = 0; double subBeat = 0, subStep = 0, subGate = 0;
};
} // namespace aerona
