#pragma once
#include "DSPUtilities.h"

namespace aerona
{
/** Per-sample linear ramp between control-rate values; keeps gains click-free. */
struct Ramp
{
    float v = 0, inc = 0;
    void snap (float x) noexcept               { v = x; inc = 0; }
    void to (float target, int n) noexcept     { inc = (target - v) / (float) n; }
    float next() noexcept                      { return v += inc; }
};
} // namespace aerona
