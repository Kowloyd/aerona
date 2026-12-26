#pragma once
#include "../Utilities/ParameterIDs.h"
#include <string>

namespace aerona
{
struct ParamDef
{
    std::string id, name, unit;
    std::vector<std::string> choices;
    Kind kind = Kind::Float; Group group = Group::Global;
    float min = 0, max = 1, def = 0, mid = 0;
    bool discrete() const noexcept { return kind != Kind::Float; }
    float clampValue (float v) const noexcept;
};

/** Immutable description of all parameters, shared by engine, host layer, presets and tests. */
class ParameterManager
{
public:
    static const std::vector<ParamDef>& defs();
    static int find (const std::string& id);            // -1 when unknown (message thread only)
    static ParamArray defaults();
};

/** Control-rate smoothing of the whole parameter set (audio thread). */
class SmoothedParameters
{
public:
    void prepare();
    void snap (const ParamArray& t) noexcept { now = t; }
    void advance (const ParamArray& target, float coeff) noexcept
    {
        for (size_t i = 0; i < now.size(); ++i)
            now[i] += (target[i] - now[i]) * std::max (coeff, snapMask[i]);
    }
    float operator[] (int i) const noexcept { return now[(size_t) i]; }
    int   asInt (int i) const noexcept      { return (int) std::lround (now[(size_t) i]); }
    bool  on (int i) const noexcept         { return now[(size_t) i] > 0.5f; }
    ParamArray now {};
private:
    std::array<float, (size_t) P::kCount> snapMask {};
};
} // namespace aerona
