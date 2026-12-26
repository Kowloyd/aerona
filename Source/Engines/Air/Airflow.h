#pragma once
#include "../../Utilities/DSPUtilities.h"

namespace aerona
{
/** Volume flow through the open pallets, with a turbulent component. */
struct Airflow
{
    struct Settings { float speed = 3, intensity = .5f, response = .6f, modulation = 0, turbulence = .2f; };
    float value = 0, turb = 0; SlowNoise slow, fast; float phase = 0;
    void prepare() { slow.seed (71); fast.seed (72); reset(); }
    void reset() noexcept { value = turb = phase = 0; }
    float tick (const Settings& s, float bellowsFlow, float pressure, float mod, float dt) noexcept
    {
        phase += s.speed * dt; phase -= std::floor (phase);
        turb = s.turbulence * (0.6f * slow.tick (s.speed, dt) + 0.4f * fast.tick (s.speed * 6.0f, dt));
        float q = s.intensity * (0.35f * pressure + 1.1f * bellowsFlow) + mod;
        q *= 1.0f - s.modulation * (0.5f + 0.5f * std::sin (kTwoPi * phase));
        q *= 1.0f + 1.2f * turb;
        value += (clamp01 (q) - value) * poleCoeff (0.4f * std::pow (0.015f, s.response), 1.0f / dt);
        return value;
    }
};
} // namespace aerona
