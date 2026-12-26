#pragma once
#include "../Utilities/DSPUtilities.h"

namespace aerona
{
/** ADSR evaluated at control rate; the voice ramps linearly between results. */
struct Envelope
{
    enum Stage { Idle, Attack, Decay, Release };
    struct Settings { float a, d, s, r; };
    Stage stage = Idle; float v = 0;
    void on() noexcept      { stage = Attack; }
    void off() noexcept     { if (stage != Idle) stage = Release; }
    void kill() noexcept    { stage = Idle; v = 0; }
    float tick (const Settings& p, float dt) noexcept
    {
        switch (stage)
        {
            case Attack:  v += (1.25f - v) * (1.0f - std::exp (-dt * 1.609f / p.a)); if (v >= 1.0f) { v = 1.0f; stage = Decay; } break;
            case Decay:   v += (p.s - v) * (1.0f - std::exp (-dt * 4.0f / p.d)); break;
            case Release: v += (-0.004f - v) * (1.0f - std::exp (-dt * 5.0f / p.r)); if (v <= 0.0f) { v = 0; stage = Idle; } break;
            case Idle: default: break;
        }
        return v;
    }
};
} // namespace aerona
