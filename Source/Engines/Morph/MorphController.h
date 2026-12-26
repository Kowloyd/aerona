#pragma once
#include "../../Utilities/DSPUtilities.h"

namespace aerona
{
/** Produces the continuous A/B position. */
struct MorphController
{
    struct Settings { float position = .5f, rate = .2f, curve = 0, depth = 0, random = 0, modulation = 0; };
    float phase = 0, value = .5f; SlowNoise walk;
    void prepare() { walk.seed (909); phase = 0; value = .5f; }
    /** Returns the crossfade amount in [0, 1], slewed so that no source can make it jump. */
    float tick (const Settings& s, float dt) noexcept
    {
        phase += s.rate * dt; phase -= std::floor (phase);
        float x = s.position + 0.5f * s.depth * std::sin (kTwoPi * phase) + 0.6f * s.random * walk.tick (s.rate * 2.0f + 0.1f, dt) + s.modulation;
        x = clamp01 (x);
        const float e = std::exp2 (2.0f * s.curve);
        x = x < 0.5f ? 0.5f * std::pow (2.0f * x, e) : 1.0f - 0.5f * std::pow (2.0f - 2.0f * x, e);
        value += (x - value) * std::min (1.0f, dt * 80.0f);
        return value;
    }
};
} // namespace aerona
