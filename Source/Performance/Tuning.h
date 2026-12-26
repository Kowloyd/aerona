#pragma once
#include "../Core/ParameterManager.h"

namespace aerona
{
/** Key -> pitch map: reference, key interval size, historical and microtonal scales, per-note offsets. */
struct Tuning
{
    std::array<float, 128> pitch {};       // fractional MIDI pitch relative to A4 = 440 Hz

    void update (const SmoothedParameters& p) noexcept
    {
        static constexpr float scales[11][12] = {   // cents away from equal temperament, from the root
            { 0,0,0,0,0,0,0,0,0,0,0,0 },
            { 0,11.7f,3.9f,15.6f,-13.7f,-2.0f,-9.8f,2.0f,13.7f,-15.6f,17.6f,-11.7f },
            { 0,-9.8f,3.9f,-5.9f,7.8f,-2.0f,11.7f,2.0f,-7.8f,5.9f,-3.9f,9.8f },
            { 0,-24.0f,-6.8f,10.3f,-13.7f,3.4f,-20.5f,-3.4f,-27.4f,-10.3f,6.8f,-17.1f },
            { 0,-9.8f,-7.8f,-5.9f,-9.8f,-2.0f,-11.7f,-3.9f,-7.8f,-11.7f,-3.9f,-7.8f },
            { 0,-50,0,-50,0,0,-50,0,-50,0,-50,0 },
            { 0,0,0,0,-50,0,0,0,0,0,0,-50 },
            { 0,0,-50,0,0,0,0,0,0,0,0,0 },
            { 0,-100,40,-60,-20,20,-80,20,-80,60,-40,40 },
            { 0,20,-80,-30,-100,40,-20,-25,-15,-60,-60,-50 },
            { 0,5,4,-2,-14,-49,-49,2,41,-31,-31,-12 } };
        const int sc = std::clamp (p.asInt (P::tuScale), 0, 10), root = p.asInt (P::tuRoot);
        const float ref = 12.0f * std::log2 (p[P::tuRef] / 440.0f), step = p[P::tuStep] * 0.01f, amt = p[P::tuAmt];
        for (int n = 0; n < 128; ++n)
            pitch[(size_t) n] = 69.0f + (float) (n - 69) * step + ref
                              + 0.01f * (amt * scales[sc][(n - root + 120) % 12] + p[P::kTuneBase + n % 12]);
    }
};
} // namespace aerona
