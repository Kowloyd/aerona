#pragma once
#include "../../Core/ParameterManager.h"

namespace aerona
{
/** Resolves the active register into frequency ratios and levels for the four ranks. */
struct ReedRegister
{
    float ratio[kLayers] {}, level[kLayers] {}, tune[kLayers] {};
    static float footRatio (int foot) noexcept
    {
        static constexpr float r[] = { .25f, .5f, 1.f, 1.5f, 2.f, 3.f, 4.f, 5.f, 2.756f, 5.404f };
        return r[std::clamp (foot, 0, 9)];
    }
    void load (const SmoothedParameters& p, int registerIndex) noexcept
    {
        const int r = std::clamp (registerIndex, 0, P::kRegisters - 1);
        for (int l = 0; l < kLayers; ++l)
        {
            ratio[l] = footRatio (p.asInt (P::regP (r, l, P::Foot)));
            level[l] = p[P::regP (r, l, P::Level)];
            tune[l]  = p[P::regP (r, l, P::Tune)];
        }
        // Reed doubling borrows the quietest rank.
        if (const int d = p.asInt (P::muDouble); d > 0)
        {
            int q = 1; for (int l = 2; l < kLayers; ++l) if (level[l] < level[q]) q = l;
            ratio[q] = ratio[0] * (d == 2 ? 2.0f : d == 3 ? 0.5f : 1.0f);  level[q] = 0.8f * level[0];  tune[q] = d == 1 ? 12.0f : 0.0f;
        }
    }
};
} // namespace aerona
