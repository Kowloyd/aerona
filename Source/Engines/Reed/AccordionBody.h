#pragma once
#include "../../Utilities/DSPUtilities.h"

namespace aerona
{
/** The box around the reeds. Radiation through the pallet holes lifts everything above a few hundred
    hertz, and the case adds fixed formants, so partials rise and fall as pitch moves under them.
    Left and right pickups see the same modes with different signs: natural, mono-safe width. */
class AccordionBody
{
public:
    enum Type { Treble, Cassotto, Bayan, Bandoneon, Harmonium, Concertina, Tin, TypeCount };
    void prepare (float r) { sr = r; reset(); }
    void reset() noexcept { for (auto& a : m) for (auto& b : a) b.reset(); z[0] = z[1] = y[0] = y[1] = 0; lastType = -1; }

    void process (int type, float amount, float size, float* L, float* R, int n) noexcept
    {
        if (amount < 0.001f && now < 0.001f) { now = 0; return; }
        struct F { float hz, gain, q; };
        struct B { F f[4]; float lift, corner, top; };
        static constexpr B bodies[TypeCount] = {
            { { { 430, .7f, 2.2f }, { 1750, 1.5f, 2.0f }, { 3900, 1.3f, 2.4f }, { 920, -.35f, 2.5f } }, 5.2f, 620, 9000 },    // open treble grille
            { { { 380, 1.2f, 2.4f }, { 820, 1.0f, 2.2f }, { 1900, .6f, 2.5f }, { 3200, -.2f, 2.0f } }, 3.0f, 520, 5200 },     // tone chamber
            { { { 300, .8f, 2.0f }, { 1150, 1.4f, 1.9f }, { 2700, 1.5f, 2.2f }, { 5000, .8f, 2.5f } }, 5.6f, 560, 10500 },    // bayan
            { { { 520, 1.0f, 2.6f }, { 1350, 1.7f, 2.6f }, { 2350, 1.2f, 3.0f }, { 760, -.4f, 3.0f } }, 4.4f, 600, 7000 },    // bandoneon
            { { { 240, 1.1f, 2.0f }, { 640, 1.1f, 2.0f }, { 1500, .5f, 2.0f }, { 2600, .2f, 2.0f } }, 2.2f, 450, 4200 },      // harmonium case
            { { { 700, .9f, 2.6f }, { 2300, 1.9f, 2.4f }, { 4700, 1.6f, 2.6f }, { 1300, -.3f, 2.5f } }, 5.8f, 850, 11000 },   // concertina
            { { { 1100, 2.0f, 6.0f }, { 2050, 1.8f, 7.0f }, { 3450, 1.8f, 8.0f }, { 600, -.6f, 2.0f } }, 4.0f, 900, 8000 } }; // tin box
        type = std::clamp (type, 0, (int) TypeCount - 1);
        if (type != lastType || size != lastSize)
        {
            lastType = type; lastSize = size; const auto& b = bodies[type]; const float k = std::exp2 (size);
            for (int i = 0; i < 4; ++i) for (int c = 0; c < 2; ++c) { m[i][c].set (b.f[i].hz * k * (c ? 1.02f : 1.0f), b.f[i].q, sr); g[i][c] = b.f[i].gain; }
            // Small irregular modes of wood, celluloid and reed blocks between the broad formants.
            for (int i = 4; i < kModes; ++i)
            {
                const float u = ((float) (i - 4) + hash01 ((std::uint32_t) i, (std::uint32_t) type + 5)) / (float) (kModes - 4);
                for (int c = 0; c < 2; ++c)
                {
                    m[i][c].set (210.0f * std::pow (30.0f, u) * k * (c ? 1.015f : 1.0f), 7.0f + 9.0f * hash01 ((std::uint32_t) i, 77), sr);
                    g[i][c] = 0.085f * (hash01 ((std::uint32_t) i * 2u + (std::uint32_t) c, (std::uint32_t) type + 31) < 0.5f ? -1.0f : 1.0f) * (0.5f + hash01 ((std::uint32_t) i, 13));
                }
            }
            lift = b.lift; cLift = 1.0f - std::exp (-kTwoPi * b.corner * k / sr); cTop = 1.0f - std::exp (-kTwoPi * std::min (sr * .4f, b.top) / sr);
        }
        const float inc = (amount - now) / (float) n; float* ch[2] = { L, R };
        const float n0 = now;
        for (int c = 0; c < 2; ++c)
        {
            float a = n0;
            for (int i = 0; i < n; ++i)
            {
                a += inc;
                const float x = ch[c][i];
                z[c] += cLift * (x - z[c]);
                const float e = z[c] + lift * (x - z[c]);                       // radiation
                float o = 0.55f * e;
                for (int k = 0; k < kModes; ++k) o += g[k][c] * m[k][c].tick (e).bp * m[k][c].k;
                y[c] += cTop * (o - y[c]);
                ch[c][i] = x + a * (0.62f * y[c] - x);
            }
        }
        now = amount;
    }
private:
    static constexpr int kModes = 18;
    Svf m[kModes][2]; float g[kModes][2] {}, z[2] {}, y[2] {}, sr = 48000, now = 0, lift = 4, cLift = .1f, cTop = .5f, lastSize = -99; int lastType = -1;
};
} // namespace aerona
