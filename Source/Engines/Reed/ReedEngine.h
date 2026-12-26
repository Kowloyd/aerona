#pragma once
#include "ReedOscillator.h"
#include "ReedMusette.h"

namespace aerona
{
/** Settings shared by all voices for one control slice. */
struct ReedSettings
{
    ReedHarmonics harmonics; ReedCoupling coupling; ReedRegister reg; ReedMusette musette;
    float detune = 0, phase = .25f, scoop = .25f, mech = .15f, age = .15f, metal = .2f, pitchVar = .12f, attIrr = .2f, release = .06f, spread = .5f, mix = 1;
    float chaos = 0, irregular = 0, prepared = 0; int preparation = 0;
    void load (const SmoothedParameters& p, int registerIndex) noexcept;
};

/** REED engine, one voice: turns settings, pressure and pitch into four coupled reeds. */
class ReedVoice
{
public:
    void seed (std::uint32_t s) noexcept;
    void start (int note, const ReedSettings& s, bool fromSilence, float quick = 1) noexcept;
    void reset() noexcept { osc.kill(); tilt.reset(); over[0].reset(); over[1].reset(); overHz = 0; solo = -1; soloNow = 0; }
    void stick (int rank) noexcept { solo = rank; }          // a reed that refuses to close
    struct Mods { float halfKey = 0, fall = 0, overPos = 0, overAmt = 0, seat = 0, character = 0, richness = 0, detune = 0, oddEven = 0, beating = 0, chaos = 0, breed = 0; const float* cross = nullptr; };
    /** `turb` is airflow turbulence, `direction` the bellows direction (-1..1). */
    void render (const ReedSettings& s, const Mods& m, float hz, float pressure, float turb, float direction,
                 float gain0, float gain1, float* L, float* R, float* opening, int n, float sr) noexcept;
private:
    ReedOscillator osc; SpectralTilt tilt; Rng rng;
    SlowNoise drift[kLayers], wobble; float reedErr[kLayers] {}, errPush[kLayers] {}, errPull[kLayers] {}, hb[2][2][2][2] {}, hbPrev[2] {}, overHz = 0; Svf over[2]; int solo = -1, doubled = -1; float soloNow = 0;
    float noteErr = 0, speak = 1, age = 0, ringS = 0, ringC = 1, buzz = 0;
};
} // namespace aerona
