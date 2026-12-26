#pragma once
#include "../../Utilities/DSPUtilities.h"

namespace aerona
{
/** Mutual pull between ranks tuned to nearly the same pitch (Kuramoto model). Below the locking
    range the beating becomes asymmetric; inside it the reeds synchronise, as real ones do. */
struct ReedCoupling
{
    float amount = 0, rangeHz = 2, interaction = 0;

    /** Adds the pull, in Hz, to each layer. sin/cos are the current reed phases. */
    void apply (const float* s, const float* c, const float* level, float* hz) const noexcept
    {
        if (amount <= 0.0f) return;
        float pull[kLayers] {};
        for (int i = 0; i < kLayers; ++i)
            for (int j = 0; j < kLayers; ++j)
                if (i != j && level[j] > 0.001f && std::abs (hz[i] - hz[j]) < 0.04f * hz[i])
                    pull[i] += level[j] * (s[j] * c[i] - c[j] * s[i]);
        for (int i = 0; i < kLayers; ++i) hz[i] += 0.5f * amount * rangeHz * pull[i];
    }
};
} // namespace aerona
