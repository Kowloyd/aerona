#pragma once
#include "../Core/ParameterManager.h"

namespace aerona
{
using SourceArray = std::array<float, (size_t) Src::Count>;
using DestArray   = std::array<float, (size_t) Dst::Count>;

/** Twelve slots. Loaded once per control slice, then evaluated per voice with that voice's sources. */
class ModulationMatrix
{
public:
    void load (const SmoothedParameters& p) noexcept
    {
        count = 0;
        for (int i = 0; i < P::kSlots; ++i)
        {
            Slot s { p.asInt (P::slotP (i, P::SlSrc)), p.asInt (P::slotP (i, P::SlDst)), p[P::slotP (i, P::SlAmt)], p.on (P::slotP (i, P::SlBipolar)) };
            if (s.src > 0 && s.dst > 0 && s.src < (int) Src::Count && s.dst < (int) Dst::Count && std::abs (s.amt) > 1.0e-4f) slots[(size_t) count++] = s;
        }
    }
    void eval (const SourceArray& src, DestArray& d) const noexcept
    {
        d.fill (0.0f);
        for (int i = 0; i < count; ++i)
        {
            const auto& s = slots[(size_t) i];
            float v = src[(size_t) s.src];
            const bool native = s.src == (int) Src::Lfo1 || s.src == (int) Src::Lfo2 || s.src == (int) Src::Random || s.src >= (int) Src::Random;
            if (native && ! s.bip) v = 0.5f * (v + 1.0f);           // unipolar view of a bipolar source
            else if (! native && s.bip) v = 2.0f * v - 1.0f;        // and the reverse
            d[(size_t) s.dst] += v * s.amt;
        }
    }
    int active() const noexcept { return count; }
private:
    struct Slot { int src = 0, dst = 0; float amt = 0; bool bip = false; };
    std::array<Slot, P::kSlots> slots; int count = 0;
};
inline float operator% (const DestArray& d, Dst x) noexcept { return d[(size_t) x]; }
} // namespace aerona
