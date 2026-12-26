#pragma once
#include "../Sequencer/Arpeggiator.h"

namespace aerona
{
/** Accordion bass and chord accompaniment driven by keys below the split point.
    No Stradella layout is assumed: roots come from ordinary MIDI notes and chord quality from a mapping. */
class LeftHand
{
public:
    enum Pattern { Direct, SingleBass, RootFifth, Alternating, Walking, Stride, BassChord, Arpeggiated, Ostinato, Rhythmic, ChordTremolo, BrokenChord, BlockChords };
    HeldNotes held;
    void reset() noexcept { held.clear(); index = 0; }

    struct Chord { int root = 48, n = 0; std::array<int, 6> notes {}; };

    static void quality (int q, Chord& c) noexcept
    {
        static constexpr int iv[4][4] = { { 0, 4, 7, -1 }, { 0, 3, 7, -1 }, { 0, 4, 7, 10 }, { 0, 3, 6, 9 } };
        c.n = 0;
        for (int i : iv[std::clamp (q, 0, 3)]) if (i >= 0) c.notes[(size_t) c.n++] = i;
    }
    Chord resolve (const SmoothedParameters& p) const noexcept
    {
        Chord c;
        if (held.count == 0) return c;
        const int last = held.n[(size_t) held.count - 1].note;
        c.root = last;
        switch (p.asInt (P::lhMap))
        {
            case 1:
            {
                static constexpr int maj[12] = { 0, 3, 1, 3, 1, 0, 3, 0, 3, 1, 0, 3 }, mnr[12] = { 1, 3, 3, 0, 3, 1, 3, 2, 0, 3, 0, 3 };
                const int deg = (last - p.asInt (P::lhKey) + 120) % 12;
                quality (p.on (P::lhMinor) ? mnr[deg] : maj[deg], c); break;
            }
            case 2: quality ((last / 12) % 4, c); break;                       // successive octaves: major, minor, 7th, dim
            case 3:
            {
                int lo = 127; for (int i = 0; i < held.count; ++i) lo = std::min (lo, held.n[(size_t) i].note);
                c.root = lo; c.n = 0;
                for (int i = 0; i < held.count && c.n < 6; ++i) c.notes[(size_t) c.n++] = held.n[(size_t) i].note - lo;
                std::sort (c.notes.begin(), c.notes.begin() + std::min (c.n, 6)); break;
            }
            default: quality (p.asInt (P::lhQual), c); break;
        }
        return c;
    }

    /** fire (note, velocity, gateBeats) */
    template <typename Fn>
    void tick (const SmoothedParameters& p, double b0, double b1, Fn&& fire) noexcept
    {
        const int pat = p.asInt (P::lhPattern);
        if (held.count == 0 || pat == Direct) { index = 0; grid.arm(); return; }
        const double len = divisionBeats (p.asInt (P::lhRate)); const float sw = p[P::swing];
        grid.run (b0, b1, len, sw, [&] (long, double)
        {
            const auto c = resolve (p);
            const int k = (int) (index++ & 0xffff), s8 = k & 7, s4 = k & 3;
            const float v = held.n[(size_t) held.count - 1].vel * p[P::lhLevel]; const double gate = len * p[P::lhGate];
            const int bass = c.root + 12 * p.asInt (P::lhBassOct), chordBase = c.root + 12 * p.asInt (P::lhChordOct);
            const int third = c.n > 1 ? c.notes[1] : 4, fifth = c.n > 2 ? c.notes[2] : 7;
            auto B = [&] (int iv, float a = 1.0f, double gm = 1.0) { fire (bass + iv, v * a, gate * gm); };
            auto Ch = [&] (float a = 0.8f, double gm = 1.0) { for (int i = 0; i < c.n; ++i) fire (chordBase + c.notes[(size_t) i], v * a, gate * gm); };
            switch (pat)
            {
                case SingleBass:   B (0, s4 ? .85f : 1.0f); break;
                case RootFifth:    B ((k & 1) ? fifth : 0); break;
                case Alternating:  { static constexpr int o[4] = { 0, 2, 0, 1 }; const int q = o[s4]; B (q == 2 ? fifth - 12 : q == 1 ? third : 0, s4 ? .85f : 1.0f); break; }
                case Walking:      { const int w[8] = { 0, 2, third, 5, fifth, 9, c.n > 3 ? c.notes[3] : 10, 11 }; B (s8 < 7 ? w[s8] : fifth, (s8 & 3) ? .88f : 1.0f, 1.5); break; }
                case Stride:       if (k & 1) Ch (.72f, .7); else B (s4 ? fifth - 12 : 0); break;
                case BassChord:    if (s4 == 0) B (0, 1.0f, 1.2); else if (s4 == 2) B (fifth - 12, .9f, 1.2); else Ch (.7f, .6); break;
                case Arpeggiated:  { const int seqn[8] = { 0, fifth, 12, 12 + third, 12 + fifth, 12 + third, 12, fifth }; B (seqn[s8], s4 ? .82f : 1.0f, 1.3); break; }
                case Ostinato:     { const int o[8] = { 0, 0, 12, 0, fifth, 0, 10, 12 }; B (o[s8], s4 ? .85f : 1.0f); break; }
                case Rhythmic:     { static constexpr float r[8] = { 1, 0, .6f, .9f, 0, .8f, .6f, 0 }; if (r[s8] > 0) B (s8 == 5 ? fifth : 0, r[s8]); break; }   // 3-3-2 family
                case ChordTremolo: if (k & 1) { for (int i = 1; i < c.n; ++i) fire (chordBase + c.notes[(size_t) i], v * .75f, gate); } else fire (chordBase, v * .8f, gate); break;
                case BrokenChord:  { static constexpr int o[4] = { 0, 2, 1, 2 }; fire (chordBase + c.notes[(size_t) std::min (o[s4], std::max (0, c.n - 1))], v * (s4 ? .78f : .95f), gate * 1.2); break; }
                default:           Ch (s4 ? .8f : 1.0f); break;
            }
        });
    }
private:
    GridTrigger grid; unsigned index = 0;
};
} // namespace aerona
