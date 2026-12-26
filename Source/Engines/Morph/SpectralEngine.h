#pragma once
#include "../../Utilities/DSPUtilities.h"
#include <complex>

namespace aerona
{
/** Radix-2 FFT with precomputed twiddles; two real channels are packed into one complex frame. */
class Fft
{
public:
    using Cx = std::complex<float>;
    void prepare (int size)
    {
        n = size; tw.resize ((size_t) n / 2); rev.resize ((size_t) n);
        for (int i = 0; i < n / 2; ++i) tw[(size_t) i] = { (float) std::cos (2.0 * 3.141592653589793 * i / n), (float) -std::sin (2.0 * 3.141592653589793 * i / n) };
        int bits = 0; while ((1 << bits) < n) ++bits;
        for (int i = 0; i < n; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b); rev[(size_t) i] = r; }
    }
    void run (Cx* x, bool inverse) const noexcept
    {
        for (int i = 0; i < n; ++i) if (rev[(size_t) i] > i) std::swap (x[i], x[rev[(size_t) i]]);
        const float sgn = inverse ? -1.0f : 1.0f;
        for (int len = 2; len <= n; len <<= 1)
            for (int i = 0, h = len / 2, step = n / len; i < n; i += len)
                for (int k = 0; k < h; ++k)
                {
                    const auto t = tw[(size_t) (k * step)];
                    const float wr = t.real(), wi = t.imag() * sgn, br = x[i + k + h].real(), bi = x[i + k + h].imag();
                    const float vr = br * wr - bi * wi, vi = br * wi + bi * wr;
                    const auto u = x[i + k];
                    x[i + k] = { u.real() + vr, u.imag() + vi };  x[i + k + h] = { u.real() - vr, u.imag() - vi };
                }
    }
private:
    int n = 0; std::vector<Cx> tw; std::vector<int> rev;
};

/** Phase-vocoder based spectral processor. 75 % overlap, Hann analysis and synthesis windows.
    Latency is exactly one FFT frame and is reported to the host by the plugin layer. */
class SpectralEngine
{
public:
    struct Settings { bool freeze = false; float shift = 0, blur = 0, motion = 0, reso = 0, density = 1, freqShift = 0; };

    static int sizeFor (double sr) noexcept { return sr > 100000.0 ? 4096 : sr > 50000.0 ? 2048 : 1024; }
    int latency() const noexcept { return N; }

    void prepare (float r)
    {
        sr = r; N = sizeFor (r); hop = N / 4; bins = N / 2 + 1; fft.prepare (N);
        win.resize ((size_t) N); frame.resize ((size_t) N); tmp.resize ((size_t) bins); gate.resize ((size_t) bins); outMag.resize ((size_t) bins); outFreq.resize ((size_t) bins);
        for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (kTwoPi * (float) i / (float) N);
        for (int ch = 0; ch < 2; ++ch)
        {
            for (auto* v : { &in[ch], &out[ch] }) v->assign ((size_t) N, 0);
            for (auto* v : { &lastPhase[ch], &synPhase[ch], &mag[ch], &freq[ch] }) v->assign ((size_t) bins, 0);
        }
        rng.seed (5); reset();
    }
    void reset() noexcept
    {
        for (int ch = 0; ch < 2; ++ch) for (auto* v : { &in[ch], &out[ch], &lastPhase[ch], &synPhase[ch], &mag[ch], &freq[ch] }) std::fill (v->begin(), v->end(), 0.0f);
        pos = 0; count = 0; motionPhase = 0;
    }

    void process (const Settings& s, const float* L, const float* R, float* oL, float* oR, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const auto p = (size_t) pos;
            in[0][p] = L[i]; in[1][p] = R[i];
            oL[i] = out[0][p]; oR[i] = out[1][p];
            out[0][p] = out[1][p] = 0;
            pos = (pos + 1) & (N - 1);
            if (++count >= hop) { count = 0; transform (s); }
        }
    }

private:
    void transform (const Settings& s) noexcept
    {
        for (int i = 0; i < N; ++i)
        {
            const auto k = (size_t) ((pos + i) & (N - 1));
            frame[(size_t) i] = { in[0][k] * win[(size_t) i], in[1][k] * win[(size_t) i] };
        }
        fft.run (frame.data(), false);
        const float dt = (float) hop / sr;
        motionPhase += dt * (0.05f + 1.6f * s.motion);
        const float expct = kTwoPi * (float) hop / (float) N;

        // Unpack both real spectra, process each, repack.
        for (int k = 0; k < bins; ++k)
        {
            const auto a = frame[(size_t) k], b = std::conj (frame[(size_t) ((N - k) & (N - 1))]);
            specL (k) = 0.5f * (a + b);
            const auto d = 0.5f * (a - b);  tmp[(size_t) k] = { d.imag(), -d.real() };
        }
        processChannel (0, s, &frame[0], expct, dt);
        processChannel (1, s, tmp.data(), expct, dt);
        for (int k = bins - 1; k >= 0; --k)
        {
            const auto a = frame[(size_t) k], b = tmp[(size_t) k];
            const Fft::Cx pos1 { a.real() - b.imag(), a.imag() + b.real() }, neg { a.real() + b.imag(), -a.imag() + b.real() };
            frame[(size_t) k] = pos1;
            if (k > 0 && k < N / 2) frame[(size_t) (N - k)] = neg;
        }
        fft.run (frame.data(), true);
        const float g = 1.0f / (1.5f * (float) N);
        for (int i = 0; i < N; ++i)
        {
            const auto k = (size_t) ((pos + i) & (N - 1));
            out[0][k] += frame[(size_t) i].real() * win[(size_t) i] * g;
            out[1][k] += frame[(size_t) i].imag() * win[(size_t) i] * g;
        }
    }
    Fft::Cx& specL (int k) noexcept { return frame[(size_t) k]; }

    void processChannel (int ch, const Settings& s, Fft::Cx* X, float expct, float dt) noexcept
    {
        auto& M = mag[ch]; auto& Fq = freq[ch]; auto& lp = lastPhase[ch]; auto& sp = synPhase[ch];
        const bool neutral = ! s.freeze && s.blur < 0.002f && std::abs (s.shift) < 0.01f && std::abs (s.freqShift) < 0.5f;
        const float hold = std::exp (-dt / (0.004f + 3.0f * s.blur * s.blur));
        float peak = 1.0e-9f;
        for (int k = 0; k < bins; ++k)
        {
            const float re = X[k].real(), im = X[k].imag(), m = std::sqrt (re * re + im * im), ph = std::atan2 (im, re);
            float d = ph - lp[(size_t) k] - (float) k * expct;
            d -= kTwoPi * std::round (d / kTwoPi);
            lp[(size_t) k] = ph;
            if (! s.freeze)
            {
                Fq[(size_t) k] = (float) k + d / expct;
                M[(size_t) k] = m > M[(size_t) k] ? lerp (m, M[(size_t) k], hold * 0.7f) : lerp (m, M[(size_t) k], hold);
            }
            if (neutral) M[(size_t) k] = m;
            peak = std::max (peak, M[(size_t) k]);
        }
        const float exponent = 1.0f + 1.4f * s.reso, ip = 1.0f / peak;
        for (int k = 0; k < bins; ++k)
        {
            float g = 1.0f;
            if (s.reso > 0.001f)    g *= std::pow (std::max (1.0e-6f, M[(size_t) k] * ip), exponent - 1.0f);
            if (s.density < 0.999f) { const float want = hash01 ((std::uint32_t) k, 9) < s.density * s.density + 0.02f ? 1.0f : 0.0f; g *= want; }
            if (s.motion > 0.001f)
            {
                const float r = hash01 ((std::uint32_t) k, 3);
                g *= 1.0f - s.motion * (0.5f + 0.5f * std::sin (kTwoPi * ((0.5f + r) * motionPhase + r * 7.0f + (ch ? 0.15f : 0.0f))));
            }
            gate[(size_t) k] = g;
        }
        if (neutral)
        {
            for (int k = 0; k < bins; ++k) { sp[(size_t) k] = lp[(size_t) k]; X[k] *= gate[(size_t) k]; }
            return;
        }
        std::fill (outMag.begin(), outMag.end(), 0.0f);  std::fill (outFreq.begin(), outFreq.end(), 0.0f);
        const float ratio = semis (s.shift), off = s.freqShift * (float) N / sr;
        for (int k = 1; k < bins; ++k)
        {
            const float f = Fq[(size_t) k] * ratio + off;
            const int t = (int) std::lround ((float) k * ratio + off);
            if (t < 1 || t >= bins) continue;
            const float m = M[(size_t) k] * gate[(size_t) k];
            if (m > outMag[(size_t) t]) outFreq[(size_t) t] = f;
            outMag[(size_t) t] += m;
        }
        const float smear = 0.6f * s.blur + (s.freeze ? 0.15f : 0.0f);
        X[0] = 0;
        for (int k = 1; k < bins; ++k)
        {
            float ph = sp[(size_t) k] + expct * outFreq[(size_t) k] + smear * rng.bi();
            ph -= kTwoPi * std::round (ph / kTwoPi);
            sp[(size_t) k] = ph;
            X[k] = { outMag[(size_t) k] * std::cos (ph), outMag[(size_t) k] * std::sin (ph) };
        }
        X[bins - 1] = 0;
    }

    Fft fft; Rng rng; float sr = 48000, motionPhase = 0; int N = 1024, hop = 256, bins = 513, pos = 0, count = 0;
    std::vector<float> win, in[2], out[2], lastPhase[2], synPhase[2], mag[2], freq[2], gate, outMag, outFreq;
    std::vector<Fft::Cx> frame, tmp;
};
} // namespace aerona
