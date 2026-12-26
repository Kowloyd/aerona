#include "MorphEngine.h"

namespace aerona
{
void MorphEngine::prepare (float sr)
{
    granular.prepare (sr);  spectral.prepare (sr);
    dIn.prepare (spectral.latency());  dProc.prepare (spectral.latency());
}
void MorphEngine::reset() noexcept { granular.reset(); spectral.reset(); dIn.reset(); dProc.reset(); }

void MorphEngine::process (const Settings& s, float* iL, float* iR, float* pL, float* pR, float* oL, float* oR, int n) noexcept
{
    float sL[kMaxChunk] {}, sR[kMaxChunk] {}, gL[kMaxChunk] {}, gR[kMaxChunk] {};
    if (s.spectralOn)
    {
        if (! specWas) { spectral.reset(); dIn.reset(); dProc.reset(); }
        spectral.process (s.spectral, iL, iR, sL, sR, n);
        dIn.process (iL, iR, n, spectral.latency());
        dProc.process (pL, pR, n, spectral.latency());
    }
    specWas = s.spectralOn;
    if (s.grainOn) granular.process (s.grain, iL, iR, gL, gR, n);

    // A disabled module falls back to its input so a morph slot never goes silent by surprise.
    auto pick = [&] (int src, const float*& l, const float*& r)
    {
        if (src == Procedural)                    { l = pL; r = pR; }
        else if (src == Granular && s.grainOn)    { l = gL; r = gR; }
        else if (src == Spectral && s.spectralOn) { l = sL; r = sR; }
        else                                      { l = iL; r = iR; }
    };
    const float *aL, *aR, *bL, *bR;
    pick (s.a, aL, aR);  pick (s.b, bL, bR);
    const float inc = (s.position - posNow) / (float) n;
    for (int i = 0; i < n; ++i)
    {
        posNow += inc;
        const float gb = std::sqrt (clamp01 (posNow)), ga = std::sqrt (clamp01 (1.0f - posNow));   // equal power
        oL[i] = ga * aL[i] + gb * bL[i];  oR[i] = ga * aR[i] + gb * bR[i];
    }
}
} // namespace aerona
