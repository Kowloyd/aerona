#pragma once
#include "../Core/ParameterManager.h"
#include <span>
#include <string_view>

namespace aerona
{
struct FactoryPreset { const char* name; const char* category; const char* values; };

inline constexpr const char* kPresetCategories[] = { "Textures", "Cinematic", "Mechanics & Bellows", "Rhythm", "Extended", "Accordions" };

std::span<const FactoryPreset> factoryPresets();
std::span<const FactoryPreset> factoryPerformances();

/** Applies "id=value id=value" onto `out`. Returns false on an unknown id or out-of-range value. */
bool parsePresetValues (std::string_view text, ParamArray& out);
} // namespace aerona
