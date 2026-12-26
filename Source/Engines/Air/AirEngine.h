#pragma once
#include "AirPressure.h"
#include "Airflow.h"
#include "AirNoise.h"
#include "AirResonance.h"

namespace aerona
{
/** Global half of the AIR engine. The per-voice half (AirPressure, AirNoise) lives in Voice. */
class AirEngine
{
public:
    void prepare (float sampleRate);
    void reset() noexcept;
    float tickFlow (const Airflow::Settings& s, float bellowsFlow, float pressure, float mod, float dt) noexcept;

    /** bus: in = reed material sent through the chamber plus raw leak noise, out = AIR output. */
    void process (const AirResonance::Settings& s, float mix, float* L, float* R, int n) noexcept;

    Airflow flow;
private:
    AirResonance chamber;
};
} // namespace aerona
