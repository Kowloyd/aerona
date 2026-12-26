#pragma once
#include "FactoryPresets.h"
#include <bitset>

namespace aerona
{
using ParamSet = std::bitset<(size_t) P::kCount>;

/** Settings that belong to the session or the player's rig, never to a sound. */
bool isSessionParameter (int id) noexcept;

/** Musical randomisation. Works on plain values, so the result is always inside every parameter's range. */
class Randomizer
{
public:
    enum Mode { Subtle, Character, Experimental, Full };
    static void apply (ParamArray& p, Mode mode, const ParamSet& locked, std::uint32_t seed);
};
} // namespace aerona
