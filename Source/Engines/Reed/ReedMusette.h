#pragma once
#include "ReedRegisters.h"

namespace aerona
{
/** Musette tuning and rank interaction. Ranks sharing a foot length form a beating group:
    the first is the centre reed, the second is tuned sharp, the third flat. */
struct ReedMusette
{
    int style = 0; float wet = .6f, spread = .5f, beatHz = 0, depth = 1, balance = 0, registerBalance = 0, character = .2f;

    void load (const SmoothedParameters& p) noexcept
    {
        style = p.asInt (P::muTuning); wet = p[P::muWet]; spread = p[P::muSpread]; beatHz = p[P::muBeat]; depth = p[P::muDepth];
        balance = p[P::muBal]; registerBalance = p[P::muRegBal]; character = p[P::muChar];
    }
    struct Result { float cents[kLayers], hz[kLayers], level[kLayers]; };

    Result resolve (const ReedRegister& r, float noteHz, const float* reedError, float beatMod) const noexcept
    {
        static constexpr float styleCents[5] = { 0, 1.2f, 6.0f, 21.0f, 14.0f };
        const float amount = wet / 0.6f, beat = std::max (0.0f, beatHz + 8.0f * beatMod);
        // Tuners reduce the offset in cents towards the treble so that beating does not run away.
        const float c = styleCents[style] * std::pow (440.0f / std::max (30.0f, noteHz), 0.35f);
        Result o;
        for (int l = 0; l < kLayers; ++l)
        {
            int rank = 0, group = 0;
            for (int k = 0; k < kLayers; ++k) if (r.level[k] > 0.001f && r.ratio[k] == r.ratio[l]) { ++group; if (k < l) ++rank; }
            const float side = rank == 0 ? 0.0f : (rank & 1) ? 1.0f : -(0.35f + 1.1f * spread);
            const float sharp = rank == 0 ? 0.0f : (rank & 1) ? 0.5f + spread : 1.0f;
            o.cents[l] = amount * (style == 0 ? r.tune[l] : c * side * sharp) + (rank ? 6.0f * character * reedError[l] : 0.0f);
            o.hz[l] = rank ? beat * side * sharp : 0.0f;
            float lv = r.level[l];
            if (rank) lv *= depth * (balance < 0 ? 1.0f + balance : 1.0f);
            else if (group > 1) lv *= balance > 0 ? 1.0f - 0.85f * balance : 1.0f;
            lv *= std::min (2.0f, std::pow (std::max (0.1f, r.ratio[l]), 1.6f * registerBalance));
            o.level[l] = lv;
        }
        return o;
    }
};
} // namespace aerona
