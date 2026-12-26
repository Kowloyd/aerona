#pragma once
#include "GranularEngine.h"
#include "MorphController.h"
#include "SpectralEngine.h"

namespace aerona
{
/** Global half of MORPH: granular and spectral transformation plus the A/B morph. */
class MorphEngine
{
public:
    enum Source { Input, Procedural, Granular, Spectral };
    struct Settings
    {
        GranularEngine::Settings grain; SpectralEngine::Settings spectral;
        bool grainOn = true, spectralOn = false; int a = 1, b = 2; float position = .5f;
    };
    void prepare (float sr);
    void reset() noexcept;
    int  latency() const noexcept { return spectral.latency(); }

    /** in = material to transform, proc = procedural voices, out = wet signal.
        With the spectral module on, every other path is delayed to stay phase-aligned. */
    void process (const Settings& s, float* inL, float* inR, float* procL, float* procR, float* outL, float* outR, int n) noexcept;
private:
    GranularEngine granular; SpectralEngine spectral; AlignDelay dIn, dProc; float posNow = .5f;
    bool specWas = false;
};
} // namespace aerona
