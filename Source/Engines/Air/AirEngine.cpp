#include "AirEngine.h"

namespace aerona
{
void AirEngine::prepare (float sr)      { flow.prepare(); chamber.prepare (sr); }
void AirEngine::reset() noexcept        { flow.reset(); chamber.reset(); }

float AirEngine::tickFlow (const Airflow::Settings& s, float bf, float p, float mod, float dt) noexcept
{
    return flow.tick (s, bf, p, mod, dt);
}

void AirEngine::process (const AirResonance::Settings& s, float mix, float* L, float* R, int n) noexcept
{
    float wl[kMaxChunk], wr[kMaxChunk];
    std::copy_n (L, n, wl);  std::copy_n (R, n, wr);
    chamber.process (s, wl, wr, n);
    for (int i = 0; i < n; ++i) { L[i] += (wl[i] - L[i]) * mix; R[i] += (wr[i] - R[i]) * mix; }
}
} // namespace aerona
