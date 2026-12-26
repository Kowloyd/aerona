#include "TestKit.h"
#include "../Source/Presets/Randomizer.h"
#include <set>
using namespace testkit;
int main()
{
    section ("parameter table");
    const auto& d = ParameterManager::defs();
    check ((int) d.size() == P::kCount, "table size " + std::to_string (d.size()) + " matches enum " + std::to_string ((int) P::kCount));
    std::set<std::string> ids; for (auto& x : d) { check (ids.insert (x.id).second, "unique id " + x.id); check (x.min < x.max && x.clampValue (x.def) == x.def && ! x.name.empty(), "sane definition " + x.id); if (x.mid > 0) check (x.mid > x.min && x.mid < x.max, "midpoint " + x.id); }
    check (ParameterManager::find ("reedVol") == P::reedVol && ParameterManager::find ("st16_mod") == P::stepP (15, 6) && ParameterManager::find ("mm12_bip") == P::slotP (11, 3) && ParameterManager::find ("reg8_l4_tune") == P::regP (7, 3, 2) && ParameterManager::find ("tu_off12") == P::kCount - 1, "block addressing");
    check (d[P::reg].clampValue (NAN) == d[P::reg].def, "NaN is rejected");

    section ("factory content");
    check (factoryPresets().size() == 240, "240 presets"); const int want[] = { 40, 35, 25, 25, 30, 30, 35, 20 };
    for (int c = 0; c < 8; ++c) { int n = 0; for (auto& p : factoryPresets()) n += std::string (p.category) == kPresetCategories[c]; check (n == want[c], std::string (kPresetCategories[c]) + " count " + std::to_string (n)); }
    std::set<std::string> names; std::vector<ParamArray> all;
    for (auto& p : factoryPresets()) { check (names.insert (p.name).second, std::string ("unique name ") + p.name); auto a = ParameterManager::defaults(); check (parsePresetValues (p.values, a), std::string ("parses ") + p.name); all.push_back (a); for (int i = 0; i < P::kCount; ++i) if (isSessionParameter (i) && i != P::maxVoices) check (a[(size_t) i] == d[(size_t) i].def, std::string ("no session settings in ") + p.name); }
    check (factoryPerformances().size() == 24, "24 performance configurations");
    for (auto& p : factoryPerformances()) { auto a = ParameterManager::defaults(); check (parsePresetValues (p.values, a), std::string ("parses ") + p.name); }

    section ("every preset renders");
    int k = 0; for (auto& a : all) { Rig r; r.p = a; for (int n : { 48, 60, 64, 67 }) r.on (n); r.run (2.5); check (r.finite() && r.rms() > .002f && r.peak() <= 1, std::string ("renders ") + factoryPresets()[(size_t) k++].name); }

    section ("randomiser");
    for (int m = 0; m < 4; ++m) for (std::uint32_t s = 0; s < 30; ++s)
    {
        auto p = all[(s * 7 + (size_t) m) % all.size()]; const auto was = p; ParamSet lock; lock[P::rdRich] = lock[P::reg] = lock[P::flCut] = true; p[P::masterGain] = -7; Randomizer::apply (p, (Randomizer::Mode) m, lock, s * 977 + 3);
        bool ok = p[P::rdRich] == was[P::rdRich] && p[P::reg] == was[P::reg] && p[P::flCut] == was[P::flCut] && p[P::masterGain] == -7 && p != was; for (int i = 0; i < P::kCount; ++i) ok = ok && d[(size_t) i].clampValue (p[(size_t) i]) == p[(size_t) i];
        check (ok, "locks, session and ranges respected"); Rig r; r.p = p; r.p[P::masterGain] = 0; for (int n : { 48, 60, 64 }) r.on (n); r.run (2.5); check (r.finite() && r.rms() > .0008f, "random mode " + std::to_string (m) + " seed " + std::to_string (s) + " audible " + std::to_string (r.rms()));
    }
    return finish();
}
