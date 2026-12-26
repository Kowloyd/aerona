#include "TestKit.h"
using namespace testkit;
static int voices (Rig& r) { return r.eng.telemetry.voices.load(); }
static bool sounding (const Rig& r, int note) { for (auto& v : r.eng.voiceManager().voices) if (v.active && v.held && v.note == note) return true; return false; }

static void allocation()
{
    section ("allocation, stealing, sustain");
    Rig r; dry (r); for (int i = 0; i < 24; ++i) r.on (40 + i); r.run (.2); check (voices (r) == 16, "never more than 16 voices"); check (sounding (r, 63) && ! sounding (r, 40), "last priority steals the oldest");
    for (int i = 0; i < 24; ++i) r.off (40 + i); r.run (3); check (voices (r) == 0, "all voices terminate");
    { Rig q; dry (q); q.set ("priority", 1); q.set ("maxVoices", 4); for (int n : { 70, 60, 50, 40, 45 }) q.on (n); q.run (.1); check (sounding (q, 40) && ! sounding (q, 70), "lowest priority keeps low notes"); }
    { Rig q; dry (q); q.cc (64, 1); q.on (60); q.run (.2); q.off (60); q.run (.5); check (voices (q) == 1, "sustain holds"); q.cc (64, 0); q.run (2); check (voices (q) == 0, "sustain releases"); }
    { Rig q; dry (q); q.on (60); q.off (60, 0); q.run (2); check (voices (q) == 0, "zero-length note cannot hang"); }
    { Rig q; dry (q); Rng g; for (int i = 0; i < 4000; ++i) { const int n = 30 + (int) (g.uni() * 60); if (g.uni() < .5f) q.on (n, g.uni() * .9f + .1f, (int) (g.uni() * 60)); else q.off (n, 0); std::sort (q.queue.begin(), q.queue.end(), [] (auto& a, auto& b) { return a.offset < b.offset; }); q.run (.003); if (! q.finite()) break; } check (q.finite(), "rapid MIDI storm"); q.queue.push_back ({ 0, MidiEvent::AllNotesOff, 0, 0 }); q.run (3); check (voices (q) == 0, "no stuck notes after storm"); }
}
static void modes()
{
    section ("mono, unison, glide, bend");
    { Rig q; dry (q); q.set ("voiceMode", 1); q.on (60); q.run (.2); q.on (64); q.run (.2); check (voices (q) == 1 && sounding (q, 64), "mono plays one"); q.off (64); q.run (.2); check (sounding (q, 60), "mono returns to held note"); q.off (60); q.run (2); check (voices (q) == 0, "mono ends"); }
    { Rig q; dry (q); q.set ("voiceMode", 2); q.set ("uniVoices", 6); q.on (60); q.run (.2); check (voices (q) == 6, "unison stacks"); q.off (60); q.run (2); check (voices (q) == 0, "unison ends"); }
    { Rig q; dry (q); q.set ("reg", 1); q.set ("voiceMode", 1); q.set ("glideMode", 2); q.set ("glideTime", 1); q.on (57); q.run (.5); q.off (57); q.on (69); q.run (3); const double early = tone (q.L, 48000, 440, 0, 4800), late = tone (q.L, 48000, 440, 120000, 4800); check (late > early * 1.5, "portamento arrives later"); }
    { Rig q; dry (q); q.set ("reg", 1); q.on (69); q.queue.push_back ({ 0, MidiEvent::PitchBend, 0, 1 }); q.run (2); check (std::abs (pitchNear (q.L, 48000, 493.88, 40000, 32768) - 493.88) < 1.5, "bend +2 semitones"); }
    { Rig q; dry (q); q.set ("velSens", 1); q.on (60, .2f); q.run (1); const float a = q.rms (.5); Rig w; dry (w); w.set ("velSens", 1); w.on (60, 1); w.run (1); check (w.rms (.5) > 2 * a, "velocity sensitivity"); }
}
static void modulation()
{
    section ("modulation matrix: all sources, all destinations");
    const auto& def = ParameterManager::defs(); const auto nSrc = def[(size_t) P::slotP (0, 0)].choices.size(), nDst = def[(size_t) P::slotP (0, 1)].choices.size();
    check (nSrc == (size_t) Src::Count && nDst == (size_t) Dst::Count, "names match enums");
    auto render = [] (int s, int d, float amt)
    {
        Rig r; dry (r); r.set ("morphOn", 1); r.set ("spOn", 1); r.set ("routing", 1); r.set ("moA", 2); r.set ("moB", 3); r.set ("moPos", .4f); r.set ("flOn", 1); r.set ("flCut", 1500); r.set ("saOn", 1); r.set ("chOn", 1); r.set ("dlOn", 1); r.set ("dlTime", .12f); r.set ("rvOn", 1); r.set ("meOn", 1); r.set ("reg", 3); r.set ("anLevel", .5f);
        r.set ("acOver", .3f); r.set ("riOn", 1); r.set ("riMix", .5f); r.set ("riFold", .1f); r.set ("riRepDiv", 11); r.set ("rdDirt", 1); r.set ("dtFuzz", .1f); r.set ("sawOn", 1); r.set ("sawLevel", -12);
        r.set ("seqOn", 1); r.set ("seqOut", 1); for (int i = 1; i <= 16; ++i) r.set ("st" + std::to_string (i) + "_mod", i % 2 ? 1.0f : .3f);
        r.p[(size_t) P::slotP (0, 0)] = (float) s; r.p[(size_t) P::slotP (0, 1)] = (float) d; r.p[(size_t) P::slotP (0, 2)] = amt;
        r.cc (1, .8f); r.cc (11, .7f); r.cc (2, .9f); r.queue.push_back ({ 0, MidiEvent::ChannelPressure, 0, .8f }); r.on (50, .9f); r.on (57, .9f); r.run (1); return r.L;
    };
    auto diff = [] (const std::vector<float>& a, const std::vector<float>& b) { double e = 0, p = 1e-12; for (size_t i = 0; i < a.size(); ++i) { e += (a[i] - b[i]) * (a[i] - b[i]); p += a[i] * a[i]; } return e / p; };
    const auto ref = render (0, 0, 0);
    for (int d = 1; d < (int) Dst::Count; ++d) check (diff (ref, render ((int) Src::Velocity, d, .8f)) > 1e-5, "destination " + def[(size_t) P::slotP (0, 1)].choices[(size_t) d]);
    for (int s = 1; s < (int) Src::Count; ++s) check (diff (ref, render (s, (int) Dst::Cutoff, .8f)) > 1e-5, "source " + def[(size_t) P::slotP (0, 0)].choices[(size_t) s]);
    for (int w = 0; w < 7; ++w) { LFO l; l.prepare (3); float lo = 9, hi = -9, st = 0, last = 0; for (int i = 0; i < 40000; ++i) { const float v = l.tick (w, 1, -1, 1, 0, .001f); lo = std::min (lo, v); hi = std::max (hi, v); if (i) st = std::max (st, std::abs (v - last)); last = v; } check (lo < -.7f && hi > .7f && lo >= -1.01f && hi <= 1.01f, "LFO wave " + std::to_string (w)); }
}
static void sequencing()
{
    section ("arpeggiator, sequencer, left hand");
    check (StepSequencer::map (5, 4, 0) == 1 && StepSequencer::map (0, 4, 1) == 3 && StepSequencer::map (4, 4, 2) == 2, "direction maps");
    auto onsets = [] (std::function<void (Rig&)> f, double secs, std::vector<int>* notes = nullptr)
    {
        Rig r (48000, 48); dry (r); r.set ("clock", 1); r.set ("bpm", 120); f (r); r.on (60); r.on (64); r.on (67); int c = 0; std::array<std::uint32_t, 16> age {};
        for (int i = 0; i < (int) (secs * 1000); ++i) { r.run (.001); int k = 0; for (auto& v : r.eng.voiceManager().voices) { if (v.active && v.age != age[(size_t) k]) { age[(size_t) k] = v.age; ++c; if (notes) notes->push_back (v.note); } ++k; } } return c;
    };
    std::vector<int> n; int c = onsets ([] (Rig& r) { r.set ("arpOn", 1); r.set ("arpRate", 9); }, 1.99, &n); check (c == 8 && n[0] == 60 && n[1] == 64 && n[2] == 67 && n[3] == 60, "arp up, eighths at 120, got " + std::to_string (c));
    n.clear(); onsets ([] (Rig& r) { r.set ("arpOn", 1); r.set ("arpMode", 1); r.set ("arpOct", 2); }, .9, &n); check (n.size() > 2 && n[0] == 79 && n[1] == 76, "arp down over two octaves");
    n.clear(); onsets ([] (Rig& r) { r.set ("arpOn", 1); r.set ("arpMode", 2); }, 1.4, &n); check (n.size() > 4 && n[2] == 67 && n[3] == 64 && n[4] == 60, "arp up/down");
    c = onsets ([] (Rig& r) { r.set ("arpOn", 1); r.set ("arpMode", 4); }, .99); check (c == 12, "arp chord, got " + std::to_string (c));
    c = onsets ([] (Rig& r) { r.set ("seqOn", 1); r.set ("seqRate", 9); }, .99); check (c == 12, "sequencer eighths, got " + std::to_string (c));
    c = onsets ([] (Rig& r) { r.set ("seqOn", 1); r.set ("seqRate", 9); for (int i = 1; i <= 16; ++i) r.set ("st" + std::to_string (i) + "_rat", 2); }, .99); check (c == 24, "ratchet doubles, got " + std::to_string (c));
    c = onsets ([] (Rig& r) { r.set ("seqOn", 1); r.set ("seqRate", 9); for (int i = 1; i <= 16; ++i) r.set ("st" + std::to_string (i) + "_prob", 0); }, .9); check (c == 0, "probability 0 is silent");
    c = onsets ([] (Rig& r) { r.set ("poRepeat", 1); r.set ("poRate", 11); }, .99); check (c == 24, "chord repetition, got " + std::to_string (c));
    { Rig r; dry (r); r.host = { true, true, 7.5, 90 }; r.set ("arpOn", 1); r.on (60); r.run (1); r.host.ppq = 0; r.run (1); r.host.playing = false; r.off (60); r.run (3); check (r.finite() && voices (r) == 0, "host loop and stop leave nothing hanging"); }
    for (int pat = 0; pat <= 12; ++pat) for (int map = 0; map < 4; ++map) { Rig r; dry (r); r.set ("lhOn", 1); r.set ("lhPattern", (float) pat); r.set ("lhMap", (float) map); r.on (43); r.on (72); r.run (2); check (r.finite() && r.rms() > .005f && voices (r) <= 16, "left hand pattern"); r.off (43); r.off (72); r.run (3); check (voices (r) == 0, "left hand pattern " + std::to_string (pat) + " stops"); }
}
/** Onsets measured in the rendered audio, driven the way real hosts drive plugins. */
static void hostSync()
{
    section ("host sync: every step once, on time");
    struct Case { const char* name; double noise; int block; double drift; };
    for (auto c : { Case { "clean", 0, 512, 0 }, Case { "tiny blocks", 0, 32, 0 }, Case { "irregular blocks", 0, 0, 0 }, Case { "rounded position", 1e-6, 0, 0 }, Case { "coarse position", 1e-4, 64, 0 }, Case { "tempo ramp", 1e-7, 0, .05 } })
    {
        AudioEngine e; e.prepare (48000, 1024); auto p = ParameterManager::defaults(); p[P::arpOn] = 1; p[P::arpRate] = 11; p[P::arpGate] = .4f; p[P::meOn] = 0; p[P::rvOn] = 0; p[P::airOn] = 0; p[P::reg] = 1; p[P::e1A] = .002f; p[P::e1R] = .02f; p[P::rdRelease] = .01f;
        std::vector<float> l (1024), r (1024); std::vector<double> grid, hits; Rng g; double ppq = 0, bpm = 120; long n = 0; std::uint32_t age = 0; double last = -1;
        std::vector<MidiEvent> ev { { 0, MidiEvent::NoteOn, 60, .9f }, { 0, MidiEvent::NoteOn, 64, .9f }, { 0, MidiEvent::NoteOn, 67, .9f } };
        while (n < 48000 * 12)
        {
            const int m = c.block ? c.block : 24 + (int) (g.next() % 900); const double step = m * bpm / (60 * 48000.0);
            e.process (p, ev.data(), (int) ev.size(), { true, true, std::max (0.0, ppq + c.noise * g.bi()), bpm }, nullptr, l.data(), r.data(), nullptr, m); ev.clear();
            std::uint32_t mx = 0; for (auto& v : e.voiceManager().voices) mx = std::max (mx, v.age); for (; age < mx; ++age) hits.push_back (ppq + step);
            for (double q = std::ceil ((ppq - 1e-9) * 4) / 4; q < ppq + step - 1e-9; q += .25) if (q > last + .01) { grid.push_back (q); last = q; }
            ppq += step; bpm += c.drift * m / 480.0; n += m;
        }
        check (std::abs ((int) hits.size() - (int) grid.size()) <= 1, std::string (c.name) + ": " + std::to_string (hits.size()) + " notes for " + std::to_string (grid.size()) + " steps");
        bool steady = true; for (size_t i = 0; i < std::min (hits.size(), grid.size()); ++i) steady = steady && hits[i] >= grid[i] - .02 && hits[i] - grid[i] < .06; check (steady, std::string (c.name) + ": no step early, late or doubled");
    }
    {   // sample accuracy and reed speech, measured on the waveform
        Rig r (48000, 480); dry (r); r.set ("airOn", 0); r.set ("reg", 1); r.set ("arpOn", 1); r.set ("arpRate", 9); r.set ("arpGate", .3f); r.set ("e1A", .001f); r.set ("e1R", .01f); r.set ("rdRelease", .005f); r.set ("rdAttIrr", 1); r.host = { true, true, 0, 120 }; for (int n : { 60, 64, 67 }) r.on (n); r.run (6);
        double worst = 0, first = -1; for (int s = 1; s < 23; ++s) { const auto at = (size_t) (s * 12000); float full = 0; for (size_t i = at + 1500; i < at + 3000; ++i) full = std::max (full, std::abs (r.L[i])); size_t k = at; while (k < at + 4000 && std::abs (r.L[k]) < .35f * full) ++k; const double ms = (double) (k - at) / 48; if (first < 0) first = ms; worst = std::max (worst, ms); }
        check (worst < 14, "arpeggio notes speak within 14 ms of the grid, worst " + std::to_string (worst));
    }
    {   // played 20 ms after the bar line: the first step must still sound
        Rig r; dry (r); r.set ("arpOn", 1); r.set ("arpRate", 6); r.host = { true, true, 4.04, 120 }; r.on (60); r.run (.3); check (r.rms() > .01f, "late chord still gets its first step");
        Rig q; dry (q); q.set ("arpOn", 1); q.set ("arpMode", 4); q.set ("clock", 1); q.on (60); q.run (.012); q.on (64); q.run (.010); q.on (67); q.run (.05); check (voices (q) == 3, "fingers landing 22 ms apart form one chord");
    }
    check (Arpeggiator::euclid (0, 3, 8, 0) && Arpeggiator::euclid (3, 3, 8, 0) && Arpeggiator::euclid (6, 3, 8, 0) && ! Arpeggiator::euclid (1, 3, 8, 0) && ! Arpeggiator::euclid (4, 3, 8, 0), "euclid 3 of 8 is the tresillo");
    for (int m = 0; m < 9; ++m) { Rig r; dry (r); r.set ("arpOn", 1); r.set ("arpMode", (float) m); r.set ("arpOct", 4); r.set ("arpRatchet", 1); r.set ("arpMutate", 1); r.on (60); r.on (64); r.on (67); r.run (2); check (r.finite() && r.rms() > .01f, "arp mode " + std::to_string (m)); r.off (60); r.off (64); r.off (67); r.run (2); check (voices (r) == 0, "arp mode stops"); }
    { Rig r; dry (r); r.set ("arpOn", 1); r.set ("arpLatch", 1); r.on (60); r.run (.2); r.off (60); r.run (1); check (r.rms (.5) > .005f, "latch keeps playing"); r.on (72); r.run (.2); r.off (72); r.run (1); bool old = false; for (auto& v : r.eng.voiceManager().voices) old = old || (v.active && v.held && v.note == 60); check (! old, "new chord replaces the latched one"); }
    { Rig r; dry (r); r.set ("poDrone", 1); r.on (50); r.run (.1); r.off (50); r.run (1); check (sounding (r, 50), "drone holds"); r.on (50); r.off (50, 1); r.run (3); check (voices (r) == 0, "same key ends the drone"); r.on (50); r.off (50, 1); r.run (.2); r.set ("poDrone", 0); r.run (3); check (voices (r) == 0, "switching drone off releases"); }
}
static void performance()
{
    section ("articulation, mechanics, extended techniques");
    auto len = [] (int a) { Rig r; dry (r); r.set ("arMode", (float) a); r.on (60); r.run (1); return r.rms (.6); };
    check (len (2) < .05f * len (0), "staccato shortens a held key"); check (len (5) < .05f * len (0), "marcato is detached"); check (len (4) > .7f * len (0), "tenuto holds");
    { Rig a, b; dry (a); dry (b); b.set ("arMode", 7); a.on (60); b.on (60); a.run (1); b.run (1); check (b.rms (.03, .12) / b.rms (.6) > 1.15f * a.rms (.03, .12) / a.rms (.6), "sforzando has a front"); }
    { Rig r; dry (r); r.set ("arSwitch", 3); r.set ("arKey", 12); r.on (14); r.run (.3); check (r.peak() == 0, "keyswitch is silent"); r.on (60); r.run (1); check (r.rms (.6) < .02f, "keyswitch selects staccato"); }
    { Rig r; dry (r); r.set ("arSwitch", 1); r.set ("arHard", 2); r.on (60, 1); r.run (1); check (r.rms (.6) < .02f, "velocity switching"); }
    for (auto id : { "meKey", "meValve", "meReed", "mePerc" }) { Rig r; dry (r); r.set ("meOn", 1); r.set ("meLevel", 1); for (auto z : { "meKey", "meButton", "meBellows", "meValve", "meReed", "meRattle", "meLeak", "mePerc" }) r.set (z, 0); r.set (id, 1); r.set ("reedOn", 0); r.set ("airOn", 0); r.on (60); r.run (.3); check (r.peak() > .003f, std::string (id) + " sounds on a key"); }
    { Rig r; dry (r); r.set ("meOn", 1); r.set ("meLevel", 1); for (auto z : { "meKey", "meButton", "meBellows", "meRattle", "meLeak", "mePerc" }) r.set (z, 1); r.run (2); check (r.peak() == 0, "mechanics silent when idle"); r.on (60); r.run (1); r.off (60); r.run (6); check (r.rms (5.5) == 0, "mechanics return to exact silence"); }
    { Rig r; dry (r); r.set ("poCluster", 4); r.on (60); r.run (.2); check (voices (r) == 5, "cluster of five"); r.off (60); r.run (2); check (voices (r) == 0, "cluster releases"); }
    { Rig r; dry (r); r.set ("poPedal", 1); r.on (40); r.on (60); r.run (.2); r.off (40); r.run (.5); check (sounding (r, 40), "bass pedal keeps sounding"); r.off (60); r.run (3); check (voices (r) == 0, "bass pedal ends with the phrase"); }
    { Rig r; dry (r); r.set ("reg", 1); r.set ("tuScale", 5); r.on (61); r.run (2); check (std::abs (1200 * std::log2 (pitchNear (r.L, 48000, 269.3, 40000, 40000) / 261.63) - 50) < 5, "quarter-tone key"); }
    { Rig r; dry (r); r.set ("reg", 1); r.set ("tuRef", 415); r.on (69); r.run (2); check (std::abs (pitchNear (r.L, 48000, 415, 40000, 40000) - 415) < 1.2, "reference pitch 415"); }
    for (int t = 0; t < 4; ++t) { Rig a, b; dry (a); dry (b); b.set ("exPrepType", (float) t); b.set ("exPrep", 1); a.on (52); b.on (52); a.run (1); b.run (1); double e = 0, p = 0; for (size_t i = 0; i < a.L.size(); ++i) { e += std::pow (a.L[i] - b.L[i], 2); p += a.L[i] * a.L[i]; } check (b.finite() && e > .02 * p, "preparation " + std::to_string (t)); }
    { Rig r; dry (r); r.set ("dyRegSrc", 1); r.set ("dyRegThr", .6f); r.set ("reg", 1); r.set ("dyRegAlt", 0); r.on (69, .9f); r.run (1.5); check (tone (r.L, 48000, 220, 30000, 16384) > .02f, "velocity switches register"); }
}
int main() { allocation(); modes(); modulation(); sequencing(); hostSync(); performance(); return finish(); }
