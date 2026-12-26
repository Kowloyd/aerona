#include "TestKit.h"
#include <cstdlib>
#include <memory>
#include <new>
using namespace testkit;

// Counts heap use while armed: process() must never allocate.
static bool armed = false; static int allocations = 0;
void* operator new (std::size_t n) { if (armed) ++allocations; if (void* q = std::malloc (n ? n : 1)) return q; throw std::bad_alloc(); }
void operator delete (void* q) noexcept { if (armed && q) ++allocations; std::free (q); }
void operator delete (void* q, std::size_t) noexcept { if (armed && q) ++allocations; std::free (q); }

static void realtime()
{
    section ("no allocation on the audio thread");
    auto e = std::make_unique<AudioEngine>(); e->prepare (48000, 512); ParamArray p = ParameterManager::defaults(); std::vector<float> l (512), r (512); Rng g;
    for (int i : { P::morphOn, P::spOn, P::flOn, P::saOn, P::chOn, P::dlOn, P::lhOn, P::seqOn }) p[(size_t) i] = 1;
    p[P::lhPattern] = 6; p[P::riRepChance] = p[P::riBone] = p[P::rcAmt] = p[P::meCreak] = p[P::tpWorn] = p[P::exSwarm] = .6f; armed = true;
    for (int b = 0; b < 600; ++b)
    {
        MidiEvent ev[3] = { { 0, MidiEvent::NoteOn, (std::uint8_t) (36 + g.next() % 50), .8f }, { 100, MidiEvent::NoteOff, (std::uint8_t) (36 + g.next() % 50), 0 }, { 200, MidiEvent::Controller, 1, g.uni() } };
        if (b % 40 == 0) { p[P::arpOn] = (float) (g.next() & 1); p[P::reg] = (float) (g.next() % 8); p[P::routing] = (float) (g.next() % 4); e->requestTransition(); }
        e->process (p, ev, 3, { true, true, b * .02, 120 }, nullptr, l.data(), r.data(), nullptr, 512);
    }
    armed = false; check (allocations == 0, "heap operations in process(): " + std::to_string (allocations));
}

static void engines()
{
    section ("engines alone and together");
    for (int e = 0; e < 3; ++e)
    {
        Rig r; dry (r); r.set ("reedOn", e == 0); r.set ("airOn", e == 1); r.set ("morphOn", e == 2); r.set ("anLevel", .8f); r.set ("routing", 1); r.set ("moSource", 0);
        r.on (57); r.run (1.5);
        check (r.rms (.5) > .003f && r.finite(), "engine " + std::to_string (e) + " sounds alone");
        r.off (57); r.run (4); check (r.rms (3) < 1e-4f, "engine " + std::to_string (e) + " falls silent");
    }
    Rig r; r.set ("reedOn", 0); r.set ("airOn", 0); r.set ("meOn", 0); r.on (60); r.run (1); check (r.peak() == 0, "all engines off is silence");
    for (int mode = 0; mode < 4; ++mode)
        for (int mask = 1; mask < 8; ++mask)
        {
            Rig q; dry (q); q.set ("routing", (float) mode); q.set ("reedOn", mask & 1); q.set ("airOn", (mask >> 1) & 1); q.set ("morphOn", (mask >> 2) & 1); q.set ("anLevel", .6f);
            q.on (55); q.on (62); q.run (1);
            check (q.finite() && q.rms (.4) > .001f, "routing " + std::to_string (mode) + " engines " + std::to_string (mask) + " audible");
        }
    // The modes must be audibly different signal paths.
    std::vector<float> out[4]; for (int m = 0; m < 4; ++m) { Rig q; dry (q); q.set ("routing", (float) m); q.set ("morphOn", 1); q.set ("moA", 1); q.set ("moB", 1); q.set ("arAmount", 1); q.on (55); q.run (1); out[m] = q.L; }
    for (int m = 0; m < 4; ++m) for (int k = 0; k < m; ++k)
    {
        double e = 0, pw = 1e-12; for (size_t i = 20000; i < out[m].size(); ++i) { e += std::pow (out[m][i] - out[k][i], 2); pw += out[k][i] * out[k][i]; }
        // PARALLEL and INDEPENDENT coincide here by design: the morph slots only use the procedural voices.
        if (! (m == 3 && k == 1)) check (e > .01 * pw, "routing " + std::to_string (k) + " and " + std::to_string (m) + " are different paths");
    }
}

static void reed()
{
    section ("reed model");
    for (int n : { 33, 45, 57, 69, 81, 93 })
    {
        Rig r; dry (r); r.set ("reg", 1); r.set ("blPressure", .7f); r.set ("airOn", 0); r.on (n); r.run (2);
        const double want = 440 * std::exp2 ((n - 69) / 12.0), got = pitchNear (r.L, 48000, want, 40000, 40000);
        check (std::abs (1200 * std::log2 (got / want)) < 4, "note " + std::to_string (n) + " in tune, off by " + std::to_string (1200 * std::log2 (got / want)) + " ct");
    }
    // Harmonic content must follow pressure, not only level.
    float c[2]; int k = 0; for (float p : { .25f, 1.0f }) { Rig r; dry (r); r.set ("reg", 1); r.set ("dyContrast", 0); r.set ("blPressure", p); r.on (48); r.run (2); c[k++] = centroid (r.L, 48000, 40000, 16384); }
    check (c[1] > c[0] * 1.25f, "pressure brightens the reed");
    // Even harmonics vanish at full odd setting.
    Rig o; dry (o); o.set ("reg", 1); o.set ("rdOddEven", 1); o.set ("airOn", 0); o.on (48); o.run (2); const double f = 130.81;
    check (tone (o.L, 48000, f * 2, 40000, 16384) < .08f * tone (o.L, 48000, f * 3, 40000, 16384) + .002f, "odd/even control removes even partials");
    // Aliasing: a high note may only contain multiples of its fundamental.
    Rig a; dry (a); a.set ("reg", 1); a.set ("rdUpper", 1); a.set ("rdRich", 1); a.set ("airOn", 0); a.set ("rdMetal", 0); a.on (100); a.run (2);
    const double hf = pitchNear (a.L, 48000, 2637, 40000, 32768); float worst = 0; const float fund = tone (a.L, 48000, hf, 40000, 16384);
    for (double g = 200; g < 20000; g += 97) { const double m = std::fmod (g, hf); if (m > 60 && m < hf - 60) worst = std::max (worst, tone (a.L, 48000, g, 40000, 16384)); }
    check (worst < fund * .006f, "alias products below -44 dB, got " + std::to_string (20 * std::log10 (worst / fund)));
    // Constant-beat musette really beats at the requested rate.
    Rig b; dry (b); b.set ("reg", 3); b.set ("muTuning", 1); b.set ("muWet", 0); b.set ("muBeat", 5); b.set ("rdCoupling", 0); b.set ("rdInteract", 0); b.set ("muChar", 0); b.set ("airOn", 0); b.set ("rdSpread", 0); b.set ("muSpread", .5f); b.on (69); b.run (4);
    std::vector<float> env; for (size_t i = 0; i + 480 < b.L.size(); i += 480) { float s = 0; for (size_t j = 0; j < 480; ++j) s += std::abs (b.L[i + j]); env.push_back (s / 480); }
    float mean = 0; for (float x : env) mean += x / (float) env.size(); for (float& x : env) x -= mean;
    double bf = 0; float bm = 0; for (double h = 1; h < 12; h += .1) { const float m = tone (env, 100, h, 80, 300); if (m > bm) { bm = m; bf = h; } }
    check (std::abs (bf - 5) < .4, "beating at 5 Hz, got " + std::to_string (bf));
}

static void bellows()
{
    section ("bellows");
    auto level = [] (std::function<void (Rig&)> f, double from = .8) { Rig r; dry (r); f (r); r.on (57); r.run (2); return r.rms (from); };
    check (level ([] (Rig& r) { r.set ("blPressure", .9f); }) > 1.4f * level ([] (Rig& r) { r.set ("blPressure", .4f); }), "pressure drives level");
    check (level ([] (Rig& r) { r.set ("blMode", 1); r.cc (2, .2f); }) < .6f * level ([] (Rig& r) { r.set ("blMode", 1); r.cc (2, 1); }), "CC2 drives MIDI bellows");
    check (level ([] (Rig& r) { r.set ("blMode", 1); r.cc (11, .2f); }) < .6f * level ([] (Rig& r) { r.set ("blMode", 1); }), "CC11 drives MIDI bellows");
    check (std::abs (level ([] (Rig& r) { r.set ("blMode", 1); r.set ("cc2dst", 0); r.cc (11, .1f); }) - level ([] (Rig& r) { r.set ("blMode", 1); })) < .01f, "CC11 can be unassigned on its own");
    for (int c = 0; c < 8; ++c)
    {
        Rig r; dry (r); r.set ("blMode", 2); r.set ("blCurve", (float) c); r.set ("blRate", 2); r.set ("blDepth", 1); r.on (57); r.run (3);
        float lo = 9, hi = 0; for (double t = 1; t < 2.9; t += .03) { const float x = r.rms (t, t + .03); lo = std::min (lo, x); hi = std::max (hi, x); }
        check (hi > lo * 1.5f && r.clickiness() < 40, "automatic curve " + std::to_string (c) + " moves without clicks");
    }
    auto wobble = [] (const char* id, float v, const char* id2 = nullptr, float v2 = 0) { Rig r; dry (r); r.set ("blInertia", .1f); r.set (id, v); if (id2) r.set (id2, v2); r.on (57); r.run (2.5); float lo = 9, hi = 0; for (double t = 1; t < 2.4; t += .015) { const float x = r.rms (t, t + .015); lo = std::min (lo, x); hi = std::max (hi, x); } return hi / std::max (lo, 1e-6f); };
    const float base = wobble ("gsShake", 0);
    for (auto g : { "gsShake", "gsVib", "gsTrem", "gsPulse", "blFlutter" }) check (wobble (g, 1) > base * 1.12f, std::string (g) + " modulates the reed");
    Rig cr; dry (cr); cr.set ("gsCresc", 1); cr.set ("gsCrescTime", 2); cr.on (57); cr.run (3); check (cr.rms (2.4, 3) > 1.8f * cr.rms (.3, .7), "crescendo grows");
    Rig di; dry (di); di.set ("gsCresc", -1); di.set ("gsCrescTime", 2); di.on (57); di.run (3); check (di.rms (2.4, 3) < .6f * di.rms (.3, .7), "diminuendo falls");
    Rig su; dry (su); su.on (57); su.run (1); const float f0 = su.rms (.6); su.set ("dySubito", 1); su.run (.6); check (su.rms (.3) < .6f * f0, "subito piano");
}

static void morph()
{
    section ("morph: granular, spectral, procedural");
    for (int w = 0; w < 5; ++w) { Rig r; dry (r); r.set ("morphOn", 1); r.set ("moA", 2); r.set ("moB", 2); r.set ("grWin", (float) w); r.set ("grFeed", .9f); r.set ("grRand", 6); r.on (60); r.run (3); check (r.finite() && r.rms (1) > .005f && r.peak() <= 1, "grain window " + std::to_string (w)); }
    // Spectral engine in neutral reconstructs its input exactly one frame late.
    {
        SpectralEngine s; s.prepare (48000); std::vector<float> x (48000), l (48000), q (48000); Rng rg; for (size_t i = 0; i < x.size(); ++i) x[i] = .3f * std::sin (.05f * (float) i) + .1f * rg.bi();
        SpectralEngine::Settings st; for (size_t i = 0; i + 32 <= x.size(); i += 32) s.process (st, &x[i], &x[i], &l[i], &q[i], 32);
        double e = 0, p = 0; const auto d = (size_t) s.latency(); for (size_t i = 8000; i < 40000; ++i) { e += std::pow (l[i] - x[i - d], 2); p += x[i - d] * x[i - d]; }
        check (e / p < 1e-6, "overlap-add reconstruction error " + std::to_string (10 * std::log10 (e / p)) + " dB");
    }
    {
        Rig r; dry (r); r.set ("morphOn", 1); r.set ("spOn", 1); r.set ("moA", 3); r.set ("moB", 3); r.set ("spBlur", 0); r.set ("spMotion", 0); r.set ("spReso", 0); r.set ("reg", 1); r.set ("spShift", 12); r.set ("airOn", 0); r.on (57); r.run (2);
        check (tone (r.L, 48000, 440, 48000, 16384) > 4 * tone (r.L, 48000, 220, 48000, 16384), "harmonic shift +12 moves the fundamental");
        r.set ("spFreeze", 1); r.run (.3); r.off (57); r.set ("e1R", .05f); r.run (2); check (r.rms (1.5) > .01f, "freeze sustains after note-off"); check (r.finite(), "freeze finite");
    }
    for (auto g : { "pgMetal", "pgIrreg", "pgReso", "pgOrganic", "pgReed", "pgNonlin" })
    {
        Rig r; dry (r); r.set ("routing", 1); r.set ("reedOn", 0); r.set ("airOn", 0); r.set ("morphOn", 1); r.set ("moSource", 0); r.set ("moA", 1); r.set ("moB", 1); r.set ("pgMetal", 0); r.set ("pgIrreg", 0); r.set (g, 1);
        r.on (50); r.on (57); r.run (2); check (r.finite() && r.rms (.5) > .003f, std::string (g) + " generates sound");
    }
    Rig m; dry (m); m.set ("morphOn", 1); m.set ("pgMetal", 0); m.set ("pgIrreg", 0); m.set ("pgNonlin", 1); m.set ("moA", 0); m.set ("moB", 2); m.set ("moDepth", 1); m.set ("moRate", 4); m.on (57); m.run (3); check (m.clickiness() < 45, "fast morphing stays continuous");
    Rig x; dry (x); x.set ("reedOn", 0); x.set ("airOn", 0); x.set ("morphOn", 1); x.set ("routing", 1); x.set ("moSource", 5); x.set ("moA", 0); x.set ("moB", 0); x.ext.assign (96000, 0); for (size_t i = 0; i < 96000; ++i) x.ext[i] = .2f * std::sin (.06f * (float) i); x.run (1); check (x.rms (.3) > .05f, "mono input reaches MORPH");
}

static void rift()
{
    section ("relic, bones, tape, swarm, machine");
    auto render = [] (std::function<void (Rig&)> f, double secs = 2) { Rig r; dry (r); r.set ("reg", 1); r.set ("riChaos", 0); f (r); r.on (45); r.on (52); r.run (secs); check (r.finite() && r.peak() <= 1, "bounded"); return r.L; };
    auto diff = [] (const std::vector<float>& a, const std::vector<float>& b) { double e = 0, p = 1e-12; for (size_t i = 0; i < a.size(); ++i) { e += std::pow (a[i] - b[i], 2); p += a[i] * a[i]; } return e / p; };
    const auto ref = render ([] (Rig&) {});
    for (auto id : { "riBone", "riRepChance", "exSwarm", "exEvolve", "mcAmt", "tpWorn", "tpMix", "rcAmt", "rdLife", "maStrange", "maSpace", "maBreath" }) check (diff (ref, render ([id] (Rig& r) { r.set (id, 1); })) > .01, std::string (id) + " is audible");
    for (int m = 0; m < 7; ++m) { const auto x = render ([m] (Rig& r) { r.set ("riRepChance", .6f); r.set ("riRepMode", (float) m); }, 4); double e = 0; for (float s : x) e += s * s; check (e > 10, "relic mode " + std::to_string (m) + " sounds"); }
    for (int t = 0; t < 6; ++t) render ([t] (Rig& r) { r.set ("riBone", 1); r.set ("riBoneTune", (float) t); r.set ("riBoneDecay", 12); r.set ("riChaos", 1); }, 4);
    { Rig r; dry (r); r.on (57); r.run (1); r.set ("stHold", 1); r.run (1); const float a = r.rms (.3); r.set ("stHold", 0); r.run (.5); check (a > .01f && r.rms (.3) > .01f && r.finite(), "stutter holds and lets go"); }
    { Rig r; r.set ("riBone", 1); r.set ("riBoneDecay", 2); r.set ("tpWorn", 1); r.on (57); r.run (1); r.off (57); r.run (30); check (r.rms (29) < 1e-4f, "falls silent"); }
}
static void ricochet()
{
    section ("ricochet and mechanism");
    const int want[] = { 3, 4, 5, 8, 8 };
    for (int m = 0; m < 5; ++m)
    {
        Rig r; dry (r); r.set ("meOn", 1); r.set ("meLevel", 1); for (auto z : { "meKey", "meValve", "meReed", "mePad", "meBellows", "meRattle", "meLeak", "meGasp", "meCreak" }) r.set (z, 0); r.set ("rcAmt", 1); r.set ("rcKnock", 1); r.set ("rcMode", (float) m); r.set ("rcDiv", 3); r.set ("clock", 1); r.set ("bpm", 60); r.on (50); r.run (4);
        const auto wet = r.L; std::vector<float> env; for (size_t i = 0; i + 960 < wet.size(); i += 960) { double e = 0; for (size_t j = 0; j < 960; ++j) e += wet[i + j] * wet[i + j]; env.push_back ((float) std::sqrt (e / 960)); }
        int strokes = 0; float low = 0; bool up = false; for (size_t i = 99; i < 199 && i < env.size(); ++i) { if (! up && env[i] > low * 1.5f + .004f) { ++strokes; up = true; low = env[i]; } else if (env[i] < low) { low = env[i]; up = false; } else if (up) low = std::max (low, env[i]); }
        check (strokes >= want[m] - (m > 2 ? 4 : 1) && strokes <= want[m] + 2, "figure " + std::to_string (m) + ": " + std::to_string (strokes) + " strokes per beat");
        check (r.finite() && r.peak() <= 1, "bounded");
    }
    for (auto id : { "meKey", "meValve", "meReed", "mePerc", "meBellows", "meCreak", "meRattle", "meLeak" }) { Rig r; dry (r); r.set ("meOn", 1); r.set ("meLevel", 1); r.set ("reedOn", 0); r.set ("airOn", 0); r.set ("meDens", 1); for (auto z : { "meKey", "meButton", "meBellows", "meValve", "meReed", "meRattle", "meLeak", "mePerc", "mePad", "meGasp", "meCorner", "meCreak" }) r.set (z, 0); r.set (id, 1); r.set ("gsShake", .5f); r.on (60); r.run (3); check (r.peak() > .003f, std::string (id) + " is audible"); }
    { Rig r; dry (r); r.set ("meOn", 1); r.set ("meLevel", 1); r.set ("reedOn", 0); r.set ("airOn", 0); r.set ("mePad", 1); r.on (60); r.run (.5); r.off (60); r.run (.3); check (r.peak() > .005f, "pallet slaps on release"); r.run (1); r.set ("reg", 1); r.run (.2); check (r.peak() > .005f, "changing register clunks"); r.run (3); check (r.rms (2.5) == 0, "then exact silence"); }
    { Rig a, b; for (auto* r : { &a, &b }) { dry (*r); r->set ("meOn", 1); r->set ("meLevel", 1); r->set ("reedOn", 0); r->set ("airOn", 0); r->set ("morphOn", 1); r->set ("routing", 1); r->set ("moA", 2); r->set ("moB", 2); r->set ("meOut", 2); } a.set ("moSource", 6); b.set ("moSource", 1); a.on (60); b.on (60); a.run (1); b.run (1); check (std::abs (a.rms (.2) - b.rms (.2)) > 1e-4f, "mechanism feeds the granulator"); }
    { Rig r; dry (r); r.set ("meOn", 1); r.set ("meLevel", 1); r.set ("arpOn", 1); r.set ("arpPulses", 1); r.set ("arpGhost", 1); r.set ("reedOn", 0); r.set ("airOn", 0); r.on (60); r.run (3); int events = 0; float last = 0; for (double t = 0; t < 3; t += .02) { const float x = r.rms (t, t + .02); events += x > last * 3 + .003f; last = x; } check (events >= 6, "ghost keys fill the rests"); }
}
static void accordion()
{
    section ("accordion: body, players, half key, stuck reeds, overtones");
    struct Take { std::vector<float> L, R; float rms (double a, double b = 1e9) const { double e = 0; long c = 0; for (size_t i = (size_t) (a * 48000); i < L.size() && (double) i < b * 48000; ++i) { e += L[i] * L[i] + R[i] * R[i]; c += 2; } return (float) std::sqrt (e / (double) std::max (1L, c)); } };
    auto r1 = [] (std::function<void (Rig&)> f) { Rig r; dry (r); r.set ("reg", 1); f (r); r.on (57); r.run (1.5); check (r.finite() && r.peak() < 1, "bounded"); return Take { r.L, r.R }; };
    { auto r = r1 ([] (Rig&) {}); float top = 0, mid = 0; for (int h = 1; h <= 4; ++h) top = std::max (top, tone (r.L, 48000, 220 * h, 30000, 24000)); for (int h = 5; h <= 9; ++h) for (double c = -6; c <= 6; c += 1) mid = std::max (mid, tone (r.L, 48000, 220 * h + c, 30000, 24000)); check (mid > top * .16f, "partials 5 to 9 stay within 16 dB, as in recorded accordions: " + std::to_string (20 * std::log10 (mid / top))); const float full = r.rms (.8); check (r.rms (.02, .032) > .5f * full, "the reed speaks within 20 ms"); }
    float cen[7]; for (int b = 0; b < 7; ++b) { auto r = r1 ([b] (Rig& q) { q.set ("bdType", (float) b); }); cen[b] = centroid (r.L, 48000, 30000, 16384); } check (cen[5] > cen[4] * 1.3f && cen[0] > cen[1], "bodies differ in colour");
    { auto r = r1 ([] (Rig& q) { q.set ("acHalf", 1); }); const double p = pitchNear (r.L, 48000, 210, 30000, 40000, 120); check (p < 216 && p > 200, "half-pressed key bends down: " + std::to_string (p)); }
    { int stuck = 0; for (int i = 0; i < 12; ++i) { Rig q; dry (q); q.set ("acCipher", 1); q.set ("gsRelease", 12); q.on (50 + i); q.run (.4); q.off (50 + i); q.run (1.5); stuck += q.rms (1.2) > .002f; q.run (22); check (q.eng.telemetry.voices.load() == 0, "stuck reed lets go in the end"); } check (stuck >= 6, "reeds stick: " + std::to_string (stuck) + " of 12"); }
    { auto a = r1 ([] (Rig&) {}), b = r1 ([] (Rig& q) { q.set ("acPlayers", 4); q.set ("acLoose", 1); }); double e = 0; for (size_t i = 0; i < b.L.size(); ++i) e += std::abs (b.L[i] - b.R[i]); check (e > 50 && b.rms (.5) < 1.6f * a.rms (.5), "ensemble is wide, not loud"); }
    { auto lo = r1 ([] (Rig& q) { q.set ("acOver", 1); q.set ("acOverPos", .1f); }), hi = r1 ([] (Rig& q) { q.set ("acOver", 1); q.set ("acOverPos", .8f); }); check (centroid (hi.L, 48000, 30000, 16384) > centroid (lo.L, 48000, 30000, 16384) * 1.2f, "overtone sweep climbs"); }
}
static void effects()
{
    section ("filter and master effects");
    auto cen = [] (std::function<void (Rig&)> f) { Rig r; dry (r); r.set ("rdUpper", .9f); f (r); r.on (48); r.run (2); check (r.finite(), "fx finite"); return centroid (r.L, 48000, 40000, 8192); };
    const float c0 = cen ([] (Rig&) {});
    check (cen ([] (Rig& r) { r.set ("flOn", 1); r.set ("flCut", 300); }) < .75f * c0, "low pass darkens");
    check (cen ([] (Rig& r) { r.set ("flOn", 1); r.set ("flType", 1); r.set ("flCut", 1500); }) > 1.4f * c0, "high pass thins");
    for (int q = 0; q < 3; ++q) { Rig a, b; for (auto* r : { &a, &b }) { dry (*r); r->set ("reedOn", 0); r->set ("airOn", 0); r->set ("morphOn", 1); r->set ("routing", 1); r->set ("moSource", 5); r->set ("moA", 0); r->set ("moB", 0); r->set ("quality", (float) q); r->ext.assign (48000, 0); for (size_t i = 0; i < 48000; ++i) r->ext[i] = .3f * std::sin (kTwoPi * 200.0f * (float) i / 48000); } b.set ("saOn", 1); b.set ("saDrive", 1); b.set ("saTone", 1); a.run (1); b.run (1); check (tone (b.L, 48000, 600, 20000, 16384) > 20 * tone (a.L, 48000, 600, 20000, 16384), "saturation adds harmonics, quality " + std::to_string (q)); }
    for (int m = 0; m < 4; ++m) { Rig r; dry (r); r.set ("rvOn", 1); r.set ("rvMode", (float) m); r.set ("rvMix", .6f); r.set ("rvDecay", 3); r.on (60); r.run (1); r.off (60); r.run (2); check (r.rms (.7, 1) > .0015f && r.rms (1.7, 2) < r.rms (.3, .6), "reverb mode " + std::to_string (m) + " rings and decays"); }
    { Rig r; dry (r); r.set ("dlOn", 1); r.set ("dlMix", 1); r.set ("dlFeed", .95f); r.set ("dlTime", .1f); r.on (60); r.run (4); r.off (60); r.run (20); check (r.finite() && r.peak() <= 1, "delay feedback bounded"); }
    { Rig r; dry (r); r.set ("chOn", 1); r.set ("chMix", 1); r.on (60); r.run (2); float d = 0; for (size_t i = 48000; i < r.L.size(); ++i) d += std::abs (r.L[i] - r.R[i]); check (d > 10, "chorus is stereo"); }
    { Rig r; dry (r); r.set ("stWidth", 0); r.on (60); r.run (1.5); float d = 0; for (size_t i = 30000; i < r.L.size(); ++i) d = std::max (d, std::abs (r.L[i] - r.R[i])); check (d < 1e-5f, "width 0 is mono"); }
    { Rig r; dry (r); r.set ("reedOut", 2); r.set ("airOn", 0); r.on (60); r.run (1); float a = 0; for (float s : r.aux[0][0]) a = std::max (a, std::abs (s)); check (a > .02f && r.peak() < 1e-4f, "aux output carries the reed engine alone"); }
}

static void stability()
{
    section ("stability at every sample rate");
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
    {
        Rig r (sr, 333); r.set ("morphOn", 1); r.set ("spOn", 1); r.set ("flOn", 1); r.set ("flRes", 1); r.set ("saOn", 1); r.set ("saDrive", 1); r.set ("chOn", 1); r.set ("dlOn", 1); r.set ("dlFeed", .95f); r.set ("grFeed", .95f); r.set ("exInst", 1); r.set ("meRattle", 1); r.set ("poCluster", 3);
        for (int i = 0; i < 16; ++i) r.on (24 + 6 * i); r.run (1.5);
        check (r.finite() && r.peak() <= 1.0f && r.rms (.5) > .01f, "extreme patch at " + std::to_string ((int) sr));
        check (r.eng.telemetry.voices.load() <= 16, "voice limit");
    }
    // Every parameter at both ends, one at a time, while playing.
    Rig base (48000, 128); int bad = 0; const auto& d = ParameterManager::defs(); base.set ("morphOn", 1);
    for (int i = 0; i < P::kCount; ++i) for (float v : { d[(size_t) i].min, d[(size_t) i].max }) { const float keep = base.p[(size_t) i]; base.p[(size_t) i] = v; base.on (40 + i % 40); base.run (.02); base.off (40 + i % 40); if (! base.finite() || base.peak() > 1) { ++bad; std::printf ("  parameter %s\n", d[(size_t) i].id.c_str()); } base.p[(size_t) i] = keep; }
    check (bad == 0, "no parameter extreme breaks the engine");
    // Block-size independence.
    Rig a (48000, 64), b (48000, 777); for (auto* r : { &a, &b }) { dry (*r); r->on (60); r->run (1); } check (std::abs (a.rms (.3) - b.rms (.3)) < .01f * a.rms (.3) + 1e-4f, "block size does not change level");
    // Switching sections and presets while sounding.
    section ("click-free switching");
    for (auto id : { "reedOn", "airOn", "morphOn", "routing", "flOn", "chOn", "dlOn", "rvOn", "saOn", "stOn", "spOn", "quality", "reg" })
    {
        Rig r; dry (r); r.set ("anLevel", 0); r.set ("reg", 1); r.set ("morphOn", 1); r.on (45); r.run (1.5); const float before = r.clickiness(); const int i = ParameterManager::find (id); r.p[(size_t) i] = r.p[(size_t) i] > .5f ? 0.0f : 1.0f; r.run (.5);
        check (r.clickiness() < std::max (30.0f, 3 * before), std::string ("toggling ") + id + " (" + std::to_string (r.clickiness()) + ")");
    }
    section ("denormals and idle");
    Rig z; z.set ("morphOn", 1); z.set ("dlOn", 1); z.on (60); z.run (.5); z.off (60); z.run (30); check (z.rms (29) < 1e-5f, "decays to silence");
}

int main() { realtime(); engines(); reed(); bellows(); morph(); rift(); ricochet(); accordion(); effects(); stability(); return finish(); }
