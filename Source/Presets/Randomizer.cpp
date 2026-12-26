#include "Randomizer.h"

namespace aerona
{
bool isSessionParameter (int id) noexcept
{
    return id == P::masterGain || id == P::quality || id == P::clock || id == P::maxVoices || id == P::tuRef || id == P::bendRange
        || (id >= P::cc1num && id <= P::cc4amt) || id == P::arCC || id == P::arKey || id == P::arSwitch;
}

void Randomizer::apply (ParamArray& p, Mode mode, const ParamSet& locked, std::uint32_t seed)
{
    const auto& defs = ParameterManager::defs();
    const ParamArray before = p;
    Rng r; r.seed (seed);
    auto range = [&] (int id, float a, float b) { p[(size_t) id] = defs[(size_t) id].clampValue (lerp (a, b, r.uni())); };
    auto pick  = [&] (int id, std::initializer_list<int> v) { p[(size_t) id] = (float) *(v.begin() + (int) (r.uni() * 0.9999f * (float) v.size())); };
    auto chance = [&] (int id, float prob) { p[(size_t) id] = r.uni() < prob ? 1.0f : 0.0f; };
    auto nudge = [&] (float amount)
    {
        for (int i = 0; i < P::kCount; ++i)
        {
            const auto& d = defs[(size_t) i];
            const bool level = i == P::reedVol || i == P::airVol || i == P::morphVol || i == P::patchTrim || i == P::tune || i == P::tuStep || (d.group == Group::Perf && i >= P::kTuneBase);
            if (d.discrete() || level || d.group == Group::Register || d.group == Group::Seq) continue;
            const float v = p[(size_t) i];
            if (d.min >= 0 && v == d.min) continue;                       // leave unused features switched off
            if (d.mid > 0) p[(size_t) i] = d.clampValue (v * std::exp2 (r.bi() * amount * 3.0f));
            else           p[(size_t) i] = d.clampValue (v + r.bi() * amount * (d.max - d.min) * 0.5f);
        }
    };
    auto character = [&]
    {
        range (P::rdRich, .3f, .8f); range (P::rdUpper, .3f, .9f); range (P::rdTilt, -.4f, .25f); range (P::rdOddEven, -.5f, .7f); range (P::rdBalance, -.3f, .5f);
        range (P::rdMetal, 0, .7f); range (P::rdAge, 0, .6f); range (P::rdInteract, 0, .4f); range (P::rdCoupling, 0, .5f); range (P::rdSpread, .2f, 1);
        pick (P::reg, { 0, 1, 2, 3, 3, 4, 5, 6 }); pick (P::muTuning, { 0, 0, 1, 2, 3, 4 }); range (P::muWet, .3f, .85f);
        range (P::arFreq, 320, 1500); range (P::arAmount, .15f, .7f); range (P::arChar, 0, .5f); range (P::anLevel, .05f, .45f); range (P::anColor, .3f, .75f);
        range (P::blPressure, .5f, .9f); range (P::gsAccent, 0, .5f); range (P::dyContrast, .1f, .7f); range (P::dyHarm, .2f, .8f);
        if (r.uni() < .4f) range (P::gsVib, .15f, .5f); else p[P::gsVib] = 0;
        pick (P::rvMode, { 0, 1, 1, 2 }); range (P::rvMix, .1f, .32f); range (P::rvDecay, .7f, 4);
    };
    auto experimental = [&]
    {
        pick (P::routing, { 0, 1, 2 }); p[P::morphOn] = 1; pick (P::moSource, { 1, 3, 6, 7 }); pick (P::moA, { 0, 0, 2 }); pick (P::moB, { 2, 2, 3 });
        p[P::grOn] = 1; p[P::spOn] = p[P::moB] == 3 ? 1.0f : 0.0f; range (P::moPos, .25f, .85f); range (P::moDepth, 0, .6f); range (P::moRate, .05f, .6f);
        range (P::grSize, 15, 380); range (P::grDens, 8, 100); range (P::grScat, 0, 1); pick (P::grPitch, { 0, 0, 0, 12, -12, 7 }); range (P::grFeed, 0, .8f); range (P::grSpread, .3f, 1);
        pick (P::spShift, { 0, 0, 12, -12, 7, 19 }); range (P::spBlur, .1f, .9f); range (P::spMotion, 0, .8f); range (P::spReso, 0, .9f); range (P::spDens, .4f, 1);
        for (int g : { P::pgMetal, P::pgIrreg, P::pgReso, P::pgOrganic, P::pgReed, P::pgNonlin }) { range (g, .2f, .9f); if (r.uni() < .55f) p[(size_t) g] = 0; }
        range (P::pgChar, .1f, .8f); range (P::pgMotion, 0, .8f);
        if (r.uni() < .5f) { pick (P::exPrepType, { 0, 1, 2, 3 }); range (P::exPrep, .3f, 1); } else p[P::exPrep] = 0;
        if (r.uni() < .4f) range (P::exInst, .1f, .5f);
        if (r.uni() < .4f) range (P::exIrreg, .2f, .8f);
        // Strange, but made of reeds, air and wood: never distortion.
        p[P::saOn] = 0;
        auto maybe = [&] (int id, float prob, float lo, float hi) { if (r.uni() < prob) range (id, lo, hi); else p[(size_t) id] = 0; };
        pick (P::bdType, { 0, 1, 2, 3, 4, 5, 6 }); range (P::bdSize, -.5f, .5f); pick (P::acPlayers, { 1, 1, 2, 3 }); range (P::acLoose, .2f, 1);
        maybe (P::acHalf, .35f, .1f, .6f); maybe (P::acFall, .6f, .2f, 1); range (P::acScoop, .1f, 1); maybe (P::acCipher, .3f, .4f, .9f); maybe (P::acOver, .5f, .2f, .9f); range (P::acOverPos, .1f, .8f); maybe (P::meGasp, .5f, .2f, 1);
        maybe (P::exSwarm, .5f, .1f, .8f); maybe (P::exEvolve, .5f, .3f, 1); maybe (P::gsShake, .25f, .2f, .8f); maybe (P::riBone, .3f, .15f, .5f); maybe (P::riRepChance, .25f, .2f, .5f); p[P::riRepMode] = 6;
        maybe (P::rcAmt, .3f, .5f, 1); pick (P::rcMode, { 0, 0, 1, 3, 4, 5 }); maybe (P::meCreak, .5f, .2f, 1); range (P::meLevel, .3f, .9f); range (P::mePad, .2f, 1); range (P::meCorner, .2f, 1); range (P::rdLife, .3f, 1); range (P::bdMove, .2f, 1); pick (P::riBoneTune, { 0, 1, 2, 3 }); range (P::riBoneDecay, .4f, 6);
        const int s2 = P::slotP (P::kSlots - 2, 0); pick (s2, { 15, 16 }); pick (s2 + 1, { 2, 12, 22, 38, 39, 41, 43 }); range (s2 + 2, .2f, .7f); p[(size_t) s2 + 3] = 0;
        const int s = P::slotP (P::kSlots - 1, 0);
        pick (s, { 1, 2, 8, 13 }); pick (s + 1, { 2, 10, 12, 13, 22 }); range (s + 2, -.4f, .4f); p[(size_t) s + 3] = 1;
        chance (P::dlOn, .5f); range (P::dlMix, .1f, .35f); range (P::dlFeed, .2f, .7f); pick (P::rvMode, { 1, 2, 3 }); range (P::rvMix, .2f, .5f); range (P::rvDecay, 2, 12);
    };
    switch (mode)
    {
        case Subtle:       nudge (0.10f); break;
        case Character:    character(); nudge (0.03f); break;
        case Experimental: character(); experimental(); break;
        case Full:
        {
            // Recombine two factory sounds section by section, then vary: every part is known to work musically.
            const auto all = factoryPresets();
            ParamArray a = ParameterManager::defaults(), b = a;
            parsePresetValues (all[r.next() % all.size()].values, a);  parsePresetValues (all[r.next() % all.size()].values, b);
            std::array<bool, 16> fromB {}; for (auto& f : fromB) f = r.uni() < 0.4f;
            fromB[(size_t) Group::Global] = fromB[(size_t) Group::Morph];           // routing must match the MORPH set-up it was made for
            for (int i = 0; i < P::kCount; ++i) p[(size_t) i] = fromB[(size_t) defs[(size_t) i].group] ? b[(size_t) i] : a[(size_t) i];
            nudge (0.05f);
            break;
        }
    }
    // Guard rails: always audible, never runaway.
    p[P::grFeed] = std::min (p[P::grFeed], .9f);  p[P::dlFeed] = std::min (p[P::dlFeed], .85f);  p[P::patchTrim] = std::clamp (p[P::patchTrim], -14.0f, 4.0f);
    if (p[P::flOn] > .5f && p[P::flType] < .5f) p[P::flCut] = std::max (p[P::flCut], 350.0f);
    if (p[P::flOn] > .5f && p[P::flType] == 1.0f) p[P::flCut] = std::min (p[P::flCut], 500.0f);
    p[P::blPressure] = std::max (p[P::blPressure], .25f);
    if (p[P::reedOn] < .5f && p[P::airOn] < .5f && p[P::morphOn] < .5f) p[P::reedOn] = 1;
    for (int v : { P::reedVol, P::airVol, P::morphVol }) p[(size_t) v] = std::max (p[(size_t) v], -18.0f);

    for (int i = 0; i < P::kCount; ++i)
        p[(size_t) i] = locked[(size_t) i] || isSessionParameter (i) ? before[(size_t) i] : defs[(size_t) i].clampValue (p[(size_t) i]);
}
} // namespace aerona
