#pragma once
#include "ParameterManager.h"

namespace aerona
{
/** Resolves the four routing modes to a handful of gains; the engine itself has a single signal path. */
struct RoutingMatrix
{
    enum Mode { Serial, Parallel, Hybrid, Independent };
    float reedToAir = 0, reedDirect = 1, reedToMorph = 0, airToMorph = 0, airDirect = 1, procToMorph = 1, extToMorph = 0, mechToMorph = 0, morphDry = 0;

    void resolve (const SmoothedParameters& p, bool airOn, bool morphOn) noexcept
    {
        const int mode = p.asInt (P::routing);
        extToMorph = 0; morphDry = 0; procToMorph = 1;
        const int src = p.asInt (P::moSource);                       // Procedural, Reed, Air, Reed+Air, All, External
        const float sReed = (src == 1 || src == 3 || src == 4 || src == 7) ? 1.0f : 0.0f, sAir = (src == 2 || src == 3 || src == 4) ? 1.0f : 0.0f;
        const float sProc = (src == 0 || src == 4) ? 1.0f : 0.0f;
        extToMorph = src == 5 ? 1.0f : 0.0f;
        mechToMorph = src >= 6 ? 1.0f : 0.0f;
        switch (mode)
        {
            case Serial:                                             // REED > AIR > MORPH, bypassed stages pass through
                reedToAir = airOn ? 1.0f : 0.0f;  reedToMorph = airOn ? 0.0f : 1.0f;  airToMorph = 1;
                reedDirect = (! airOn && ! morphOn) ? 1.0f : 0.0f;  airDirect = morphOn ? 0.0f : 1.0f;
                if (! morphOn) reedToMorph = 0;
                procToMorph = sProc;  morphDry = 1;
                break;
            case Parallel:
                reedToAir = 0;  reedDirect = airDirect = 1;  reedToMorph = sReed;  airToMorph = sAir;  procToMorph = sProc;
                break;
            case Hybrid:
            {
                const float ra = airOn ? p[P::hybReedAir] : 0.0f, rm = morphOn ? p[P::hybReedMorph] : 0.0f, am = morphOn ? p[P::hybAirMorph] : 0.0f;
                reedToAir = ra;  reedToMorph = rm;  airToMorph = am;  procToMorph = sProc;
                reedDirect = (1.0f - ra) * (1.0f - rm);  airDirect = 1.0f - am;
                break;
            }
            default:                                                 // INDEPENDENT: no cross-feed at all
                reedToAir = reedToMorph = airToMorph = 0;  reedDirect = airDirect = 1;
                break;
        }
    }
};
} // namespace aerona
