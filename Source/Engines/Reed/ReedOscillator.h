#pragma once
#include "ReedCoupling.h"
#include "ReedHarmonics.h"

namespace aerona
{
/** Four free reeds sharing one tone chamber.

    Slow state (control rate): self-oscillation amplitude per reed, growing logistically above a
    pressure threshold and ringing down below it - this gives speaking time, softer/darker low
    pressure and a natural release. Fast state (audio rate): reed phase and the nonlinear slot flow.
    A physically inspired approximation, not a full fluid-structure solver. */
class ReedOscillator
{
public:
    struct Frame
    {
        float hz[kLayers], level[kLayers], pan[kLayers];
        ReedHarmonics::Shape shape;
        float pressure = 0, ringSeconds = .06f, interaction = 0, metal = 0, speak = 1, mix = 1, breed = 0; const float* cross = nullptr;
    };

    void start (float phaseRelation, Rng& rng, bool fromSilence, float startAmp) noexcept
    {
        burst = 1.0f;
        if (! fromSilence) return;
        for (int l = 0; l < kLayers; ++l)
        {
            const float p = kTwoPi * (phaseRelation * (float) l + 0.04f * rng.uni());
            s[l] = std::sin (p);  c[l] = std::cos (p);  amp[l] = startAmp;
        }
        ms = 0; mc = 1; chamber = 0; for (auto& a : ampNow) a = 0;
    }
    void kill() noexcept { for (int l = 0; l < kLayers; ++l) amp[l] = ampNow[l] = 0; chamber = 0; }

    const float* sines()   const noexcept { return s; }
    const float* cosines() const noexcept { return c; }

    /** Adds stereo output; writes the first rank's aperture for the noise model. */
    void render (const Frame& f, float* L, float* R, float* opening, int n, float sr) noexcept
    {
        const float dt = (float) n / sr;
        alignas (16) float cr[kLayers], sr_[kLayers], inc[kLayers], so2[kLayers], gL[kLayers], gR[kLayers];
        const float drive = std::max (0.0f, f.pressure - 0.035f);
        const float target = std::sqrt (std::min (1.6f, drive)) * 1.02f;

        for (int l = 0; l < kLayers; ++l)
        {
            const float hz = std::clamp (f.hz[l], 8.0f, sr * 0.45f), w = kTwoPi * hz / sr;
            cr[l] = std::cos (w);  sr_[l] = std::sin (w);
            // Low reeds are heavy and speak slowly.
            const float grow = f.speak * 62.0f * std::pow (hz / 220.0f, 0.42f) * (0.35f + f.pressure);
            float a = std::max (amp[l], 0.004f);
            if (target > a) a += a * (1.0f - (a / target) * (a / target)) * std::min (0.9f, dt * grow * 4.5f);
            else            a += (target - a) * (1.0f - std::exp (-dt / f.ringSeconds));
            amp[l] = std::min (a, 1.35f);
            inc[l] = (amp[l] - ampNow[l]) / (float) n;
            // Anti-alias floor: keep partials near Nyquist about 55 dB down.
            const float soft = std::max (f.shape.soft, 5.6f * hz / (0.5f * sr));
            so2[l] = soft * soft;
            const float hiFade = clamp01 ((0.42f * sr - hz) / (0.08f * sr));
            gL[l] = f.level[l] * hiFade * std::sqrt (0.5f * (1.0f - f.pan[l]));
            gR[l] = f.level[l] * hiFade * std::sqrt (0.5f * (1.0f + f.pan[l]));
        }

        const float mhz = f.hz[0] * 6.267f;                      // second clamped-bar mode of a reed tongue
        const float mw = kTwoPi * std::min (mhz, sr * 0.45f) / sr, mcr = std::cos (mw), msr = std::sin (mw);
        const float mg = mhz < sr * 0.4f ? f.metal : 0.0f;
        const float burstMul = std::exp (-1.0f / (0.11f * sr));
        const float odd = f.shape.odd * f.mix, even = f.shape.even * f.mix, fund = lerp (1.0f, f.shape.fund, f.mix);
        const float b0 = f.shape.bias, inter = 0.55f * f.interaction;

        for (int i = 0; i < n; ++i)
        {
            // Breeding: the finished sound bends the reeds that make it. Bounded, so it can only sing, not explode.
            const float x0 = f.breed > 0.0f ? 2.6f * f.breed * f.cross[i] : 0.0f, warp = x0 * (1.0f - 0.10f * x0 * x0), hold = 1.0f - 0.5f * x0 * x0 * (1.0f - 0.0833f * x0 * x0);
            const float bias = b0 + inter * chamber + 0.5f * x0;
            float outL = 0, outR = 0, sum = 0;
            for (int l = 0; l < kLayers; ++l)
            {
                const float ns = s[l] * cr[l] + c[l] * sr_[l];
                c[l] = c[l] * cr[l] - s[l] * sr_[l];  s[l] = ns;
                const float a = (ampNow[l] += inc[l]);
                const float sw = ns * hold + c[l] * warp, cw = c[l] * hold - ns * warp;
                const float yp = a * sw + bias, ym = bias - a * sw;
                const float gp = yp / std::sqrt (yp * yp + so2[l]), gm = ym / std::sqrt (ym * ym + so2[l]);
                const float x = a * cw * (0.5f * odd * (gp + gm) + 0.5f * even * (gp - gm) + fund);
                outL += gL[l] * x;  outR += gR[l] * x;  sum += f.level[l] * x;
            }
            const float mn = ms * mcr + mc * msr;  mc = mc * mcr - ms * msr;  ms = mn;
            burst *= burstMul;
            const float m = mn * mg * ampNow[0] * (0.035f + 0.22f * burst);
            chamber += 0.12f * (std::clamp (sum, -1.5f, 1.5f) - chamber);
            opening[i] = s[0] * std::min (1.0f, ampNow[0]);
            L[i] += outL + m;  R[i] += outR + m;
        }
        for (int l = 0; l < kLayers; ++l)                          // keep the rotators on the unit circle
        {
            const float k = 1.5f - 0.5f * (s[l] * s[l] + c[l] * c[l]);  s[l] *= k;  c[l] *= k;
        }
        const float k = 1.5f - 0.5f * (ms * ms + mc * mc);  ms *= k;  mc *= k;
    }
private:
    alignas (16) float s[kLayers] {}, c[kLayers] { 1, 1, 1, 1 }, ampNow[kLayers] {};
    float amp[kLayers] {}, ms = 0, mc = 1, burst = 0, chamber = 0;
};
} // namespace aerona
