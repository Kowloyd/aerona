#pragma once
#include "../../Utilities/DSPUtilities.h"

namespace aerona
{
/** Per-voice pallet/air-channel model: turns global bellows pressure into the
    pressure seen by one reed chamber. */
struct AirPressure
{
    struct Settings { float amount = 1, response = .75f, curve = 0, sensitivity = .4f, instability = .1f; };
    float value = 0; SlowNoise noise;
    void seed (std::uint32_t s) noexcept { noise.seed (s); }
    void reset() noexcept { value = 0; }
    float tick (const Settings& s, float bellows, float velocity, float mod, float dt) noexcept
    {
        float p = bellows * lerp (1.0f, 0.35f + 0.85f * velocity, s.sensitivity);
        p = std::pow (clamp01 (p), std::exp2 (-1.5f * s.curve)) * s.amount + mod;
        p *= 1.0f + 0.35f * s.instability * noise.tick (3.5f, dt);
        const float tau = 0.18f * std::pow (0.02f, s.response);
        value += (std::clamp (p, 0.0f, 1.6f) - value) * poleCoeff (tau, 1.0f / dt);
        return value;
    }
};
} // namespace aerona
