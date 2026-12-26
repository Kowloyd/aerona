#pragma once
#include "../Source/Core/AudioEngine.h"
#include <cstdio>
#include <functional>
#include <string>

namespace testkit
{
using namespace aerona;
inline int failures = 0, checks = 0;
inline void check (bool ok, const std::string& what) { ++checks; if (! ok) { ++failures; std::printf ("  FAIL  %s\n", what.c_str()); } }
inline void section (const char* n) { std::printf ("[%s]\n", n); }
inline int  finish() { std::printf ("%d checks, %d failures\n", checks, failures); return failures ? 1 : 0; }

/** Drives an engine the way a host does: arbitrary block sizes, sample-accurate events. */
struct Rig
{
    AudioEngine eng; ParamArray p = ParameterManager::defaults(); std::vector<MidiEvent> queue; double sr; int block; HostTime host;
    std::vector<float> L, R, ext; std::vector<float> aux[4][2];
    explicit Rig (double rate = 48000, int blk = 256) : sr (rate), block (blk) { eng.prepare (rate, blk); }
    void set (const std::string& id, float v) { const int i = ParameterManager::find (id); if (i < 0) { check (false, "unknown parameter " + id); return; } p[(size_t) i] = ParameterManager::defs()[(size_t) i].clampValue (v); }
    void on (int n, float v = .8f, int off = 0)  { queue.push_back ({ off, MidiEvent::NoteOn, (std::uint8_t) n, v }); }
    void off (int n, int o = 0)                  { queue.push_back ({ o, MidiEvent::NoteOff, (std::uint8_t) n, 0 }); }
    void cc (int n, float v)                     { queue.push_back ({ 0, MidiEvent::Controller, (std::uint8_t) n, v }); }
    /** Renders and returns only the new audio (also left in L/R). */
    void run (double seconds)
    {
        const int n = (int) (seconds * sr); L.assign ((size_t) n, 0); R = L;
        for (auto& a : aux) for (auto& c : a) c.assign ((size_t) n, 0);
        for (int i = 0; i < n; i += block)
        {
            const int m = std::min (block, n - i);
            float* ab[4][2]; for (int k = 0; k < 4; ++k) for (int c = 0; c < 2; ++c) ab[k][c] = aux[k][c].data() + i;
            eng.process (p, queue.data(), (int) queue.size(), host, ext.empty() ? nullptr : ext.data() + i, L.data() + i, R.data() + i, ab, m);
            queue.clear();
            if (host.playing) host.ppq += m * host.bpm / (60.0 * sr);
        }
    }
    float rms (double from = 0, double to = 1e9) const { double s = 0; long c = 0; for (size_t i = (size_t) (from * sr); i < L.size() && (double) i < to * sr; ++i) { s += L[i] * L[i] + R[i] * R[i]; c += 2; } return c ? (float) std::sqrt (s / (double) c) : 0; }
    float peak() const { float m = 0; for (size_t i = 0; i < L.size(); ++i) m = std::max (m, std::max (std::abs (L[i]), std::abs (R[i]))); return m; }
    bool finite() const { for (size_t i = 0; i < L.size(); ++i) if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) return false; return true; }
    float maxStep() const { float m = 0; for (size_t i = 1; i < L.size(); ++i) m = std::max (m, std::abs (L[i] - L[i - 1])); return m; }
    /** Largest second difference relative to its running level: isolates clicks from bright tone. */
    float clickiness() const
    {
        float worst = 0; double avg = 1.0e-4;
        for (size_t i = 2; i < L.size(); ++i) { const float d = std::abs (L[i] - 2 * L[i - 1] + L[i - 2]); if (i > 4000) worst = std::max (worst, (float) (d / (avg + 0.002))); avg += 0.0005 * (d - avg); }
        return worst;
    }
};

/** Goertzel magnitude at one frequency. */
inline float tone (const std::vector<float>& x, double sr, double hz, size_t from, size_t n)
{
    const double w = 2 * 3.141592653589793 * hz / sr, c = 2 * std::cos (w); double a = 0, b = 0;
    for (size_t i = 0; i < n && from + i < x.size(); ++i) { const double win = 0.5 - 0.5 * std::cos (2 * 3.141592653589793 * (double) i / (double) n); const double t = x[from + i] * win + c * a - b; b = a; a = t; }
    return (float) (2.0 * std::sqrt (std::max (0.0, a * a + b * b - c * a * b)) / (double) n * 2.0);
}
/** Strongest partial near `guess`, found by scanning in cents. */
inline double pitchNear (const std::vector<float>& x, double sr, double guess, size_t from, size_t n, double range = 60)
{
    double best = guess; float bm = -1;
    for (double c = -range; c <= range; c += 0.5) { const double f = guess * std::exp2 (c / 1200); const float m = tone (x, sr, f, from, n); if (m > bm) { bm = m; best = f; } }
    return best;
}
/** Spectral centroid from a coarse log-spaced scan. */
inline float centroid (const std::vector<float>& x, double sr, size_t from, size_t n)
{
    double a = 0, b = 0; for (double f = 60; f < std::min (15000.0, sr * .45); f *= 1.03) { const double m = tone (x, sr, f, from, n); a += m * f; b += m; } return (float) (a / std::max (1e-12, b));
}
/** Neutral, dry patch so tests see the engine and not the ambience. */
inline void dry (Rig& r) { r.set ("rvOn", 0); r.set ("meOn", 0); r.set ("rdPitchVar", 0); r.set ("rdMech", 0); r.set ("rdLife", 0); r.set ("bdMove", 0); r.set ("rdAge", 0); r.set ("arVar", 0); r.set ("blInst", 0); r.set ("blNoise", 0); r.set ("afTurb", 0); }
} // namespace testkit
