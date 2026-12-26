#pragma once
#include "../Sequencer/Arpeggiator.h"
#include "Voice.h"

namespace aerona
{
/** Owns the sixteen voices: allocation, stealing, priority, mono/unison, sustain and glide. */
class VoiceManager
{
public:
    enum Mode { Poly, Mono, Unison };
    struct Settings { int mode = 0, maxVoices = 16, priority = 0, uniVoices = 4, glideMode = 0; float uniDetune = 12, uniSpread = .7f; };
    struct Note { int note; float vel; int hand = 0; NoteShape shape {}; };
    using Reeds = std::array<ReedSettings, 3>;

    void prepare() noexcept { for (int i = 0; i < kMaxVoices; ++i) voices[(size_t) i].prepare (i); stack.clear(); pedal = false; lastPitch = -1; newest = 0; }
    void reset() noexcept { for (auto& v : voices) v.reset(); stack.clear(); pedal = false; lastPitch = -1; }

    bool anyKeyDown() const noexcept { return stack.count > 0; }

    void noteOn (const Note& k, const Settings& s, const Tuning& tu, const Reeds& rs) noexcept
    {
        const int note = k.note;
        if (k.hand == 1) { startOne (pick (note, 1, s), k, -1.0f, tu, rs, true); return; }
        const bool legato = stack.count > 0;
        stack.add (note, k.vel);
        if (s.mode == Poly) { startOne (pick (note, 0, s), k, glideFrom (s, legato), tu, rs, true); return; }
        const int target = s.mode == Mono || s.mode == Unison ? priorityNote (s.priority) : note;
        if (target != note) return;
        lastShape = k.shape;
        playMono (k, s, tu, rs, legato);
    }
    void noteOff (int note, int hand, const Settings& s, const Tuning& tu, const Reeds& rs) noexcept
    {
        if (hand == 1)
        {
            for (auto& v : voices) if (v.active && v.held && v.hand == 1 && v.note == note) v.release();
            return;
        }
        stack.remove (note);
        if (s.mode != Poly)
        {
            if (stack.count > 0)
            {
                const int t = priorityNote (s.priority);
                if (voices[0].active && voices[0].note != t) playMono ({ t, velocityOf (t), 0, lastShape }, s, tu, rs, true);
                return;
            }
        }
        for (auto& v : voices)
            if (v.active && v.held && v.hand == 0 && (v.note == note || s.mode != Poly)) { if (pedal) { v.held = false; v.sustained = true; } else v.release(); }
    }
    void sustain (bool down) noexcept
    {
        pedal = down;
        if (! down) for (auto& v : voices) if (v.active && v.sustained) v.release();
    }
    void allNotesOff() noexcept { stack.clear(); pedal = false; for (auto& v : voices) if (v.active) v.release(); }
    void polyAftertouch (int note, float x) noexcept { for (auto& v : voices) if (v.active && v.note == note) v.pressureAT = x; }

    int activeCount() const noexcept { int c = 0; for (auto& v : voices) c += v.active; return c; }
    int soundingKeys() const noexcept { int c = 0; for (auto& v : voices) c += v.keyActive(); return c; }
    const Voice& leader() const noexcept { return voices[(size_t) newest]; }
    std::array<Voice, kMaxVoices> voices;

private:
    float glideFrom (const Settings& s, bool legato) const noexcept
    {
        return lastPitch >= 0 && (s.glideMode == 2 || (s.glideMode == 1 && legato)) ? lastPitch : -1.0f;
    }
    void startOne (int i, const Note& k, float from, const Tuning& tu, const Reeds& rs, bool retrig) noexcept
    {
        auto& v = voices[(size_t) i];
        v.uniDetune = 0; v.uniPan = 0; v.uniGain = 1;
        const float tuned = tu.pitch[(size_t) std::clamp (k.note, 0, 127)];
        v.start (k.note, k.vel, from, tuned, k.shape, k.hand, rs[(size_t) k.shape.regSlot], retrig);  v.age = ++clock;
        if (k.hand == 0) { newest = i;  lastPitch = tuned; }
    }
    void playMono (const Note& k, const Settings& s, const Tuning& tu, const Reeds& rs, bool legato) noexcept
    {
        const int n = s.mode == Unison ? std::clamp (s.uniVoices, 2, std::max (2, std::min (8, s.maxVoices))) : 1;
        const bool retrig = ! (legato && s.glideMode == 1);
        const float from = glideFrom (s, legato);
        for (int i = 0; i < kMaxVoices; ++i)
        {
            auto& v = voices[(size_t) i];
            if (i >= n) { if (v.active && v.hand == 0 && (v.held || v.sustained)) v.release(); continue; }
            startOne (i, k, from, tu, rs, retrig);
            if (n > 1)
            {
                const float x = 2.0f * (float) i / (float) (n - 1) - 1.0f;
                v.uniDetune = x * s.uniDetune * 0.01f;  v.uniPan = 0.9f * s.uniSpread * ((i & 1) ? x : -x);  v.uniGain = 1.25f / std::sqrt ((float) n);
            }
        }
        newest = 0;
    }
    /** Free voice, else same note, else released voices, else by priority. */
    int pick (int note, int hand, const Settings& s) const noexcept
    {
        const int lo = s.mode == Poly ? 0 : s.mode == Mono ? 1 : 8;             // mono/unison keep their fixed voices
        const int n = s.mode == Poly ? std::clamp (s.maxVoices, 1, kMaxVoices) : kMaxVoices;
        for (int i = lo; i < n; ++i) if (voices[(size_t) i].active && voices[(size_t) i].note == note && voices[(size_t) i].hand == hand) return i;
        for (int i = lo; i < n; ++i) if (! voices[(size_t) i].active) return i;
        int best = lo; float bestScore = 1.0e9f;
        for (int i = lo; i < n; ++i)
        {
            const auto& v = voices[(size_t) i];
            float score = s.priority == 1 ? 200.0f - (float) v.note : s.priority == 2 ? 200.0f + (float) v.note : 200.0f + (float) (v.age - (clock > 100000 ? clock - 100000 : 0));
            if (! v.held) score = (v.sustained ? -500.0f : -1000.0f) + v.env1.v * 100.0f;
            if (score < bestScore) { bestScore = score; best = i; }
        }
        return best;
    }
    int priorityNote (int pr) const noexcept
    {
        int r = stack.n[(size_t) std::max (0, stack.count - 1)].note;
        for (int i = 0; i < stack.count; ++i) { const int k = stack.n[(size_t) i].note; if (pr == 1) r = std::min (r, k); if (pr == 2) r = std::max (r, k); }
        return r;
    }
    float velocityOf (int note) const noexcept { for (int i = 0; i < stack.count; ++i) if (stack.n[(size_t) i].note == note) return stack.n[(size_t) i].vel; return .8f; }

    HeldNotes stack; NoteShape lastShape; bool pedal = false; float lastPitch = -1; int newest = 0; std::uint32_t clock = 0;
};
} // namespace aerona
