#pragma once
#include "../Sequencer/Arpeggiator.h"

namespace aerona
{
/** Right-hand note expansion (clusters, doublings, voice leading) and chord repetition / tremolo. */
class ChordTechniques
{
public:
    struct Expansion { std::array<std::int8_t, 12> notes {}; int n = 0; };
    std::array<Expansion, 128> sounding {};                 // remembers what each key started, so release always matches

    void reset() noexcept { for (auto& s : sounding) s.n = 0; centre = -1; index = 0; }

    const Expansion& expand (const SmoothedParameters& p, int key, int heldBefore) noexcept
    {
        Expansion e;
        int base = key;
        if (p.on (P::poLead))
        {
            // Voice leading: a new chord moves by the smallest octave shift from the previous register centre.
            if (centre >= 0)
                while (std::abs (base + 12 - centre) < std::abs ((float) base - centre) - 0.5f) base += 12;
            if (centre >= 0)
                while (std::abs (base - 12 - centre) < std::abs ((float) base - centre) - 0.5f) base -= 12;
            centre = centre < 0 ? (float) base : centre + ((float) base - centre) * (heldBefore == 0 ? 0.25f : 0.12f);
        }
        else centre = -1;
        auto add = [&] (int n) { if (n < 0 || n > 127 || e.n >= 12) return; for (int i = 0; i < e.n; ++i) if (e.notes[(size_t) i] == n) return; e.notes[(size_t) e.n++] = (std::int8_t) n; };
        add (base);
        const int step = p.asInt (P::poWidth);
        for (int i = 1; i <= p.asInt (P::poCluster); ++i) add (base + ((i & 1) ? 1 : -1) * ((i + 1) / 2) * step);
        if (const int d = p.asInt (P::poDouble); d != 0) add (base + d);
        const int o = p.asInt (P::poOctave);
        if (o == 1 || o == 3) add (base - 12);
        if (o == 2 || o == 3) add (base + 12);
        return sounding[(size_t) key] = e;
    }

    /** fire (key, velocity, gateBeats) for repeated and tremolo chords. */
    template <typename Fn>
    void tick (const SmoothedParameters& p, const HeldNotes& held, double b0, double b1, Fn&& fire) noexcept
    {
        if (held.count == 0) { index = 0; grid.arm(); return; }
        const double len = divisionBeats (p.asInt (P::poRate)); 
        grid.run (b0, b1, len, p[P::swing], [&] (long, double)
        {
            const bool trem = p.asInt (P::poRepeat) == 2;
            auto s = held.n; std::sort (s.begin(), s.begin() + held.count, [] (auto& a, auto& b) { return a.note < b.note; });
            const int half = (held.count + 1) / 2, odd = (int) (index & 1u);
            for (int i = 0; i < held.count; ++i)
            {
                if (trem && held.count > 1 && (i < half) != (odd == 0)) continue;
                const int shift = trem && held.count == 1 && odd ? 12 : 0;           // single note: octave tremolo
                fire (std::min (127, s[(size_t) i].note + shift), s[(size_t) i].vel * (odd ? 0.88f : 1.0f), len * (trem ? 0.95 : 0.6));
            }
            ++index;
        });
    }
private:
    GridTrigger grid; float centre = -1; unsigned index = 0;
};
} // namespace aerona
