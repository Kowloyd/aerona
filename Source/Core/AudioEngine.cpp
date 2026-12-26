#include "AudioEngine.h"

namespace aerona
{
void AudioEngine::prepare (double sampleRate, int)
{
    sr = sampleRate;
    base.prepare();  p.prepare();  target = base.now;
    voices.prepare();  bellows.prepare();  air.prepare ((float) sr);  morph.prepare ((float) sr);  morphCtl.prepare();  mech.prepare ((float) sr);  rift.prepare ((float) sr);  body.prepare ((float) sr);  tape.prepare ((float) sr);  tuning.update (p);
    lfo[0].prepare (41);  lfo[1].prepare (42);
    filter.prepare ((float) sr); sat.prepare ((float) sr); chorus.prepare ((float) sr); delay.prepare ((float) sr); reverb.prepare ((float) sr); stereo.prepare ((float) sr);
    alignReed.prepare (morph.latency());  alignAir.prepare (morph.latency());

    // Structural switches are swapped under a few-millisecond fade: some before, some after the effects.
    busHard = { P::routing, P::moSource, P::moA, P::moB, P::spOn, P::grOn, P::spFreeze, P::voiceMode, P::bdType, P::reedOut, P::airOut, P::morphOut };
    outHard = { P::flType, P::rvMode, P::quality };
    hardMask.assign ((size_t) P::kCount, 0);
    for (int i : busHard) hardMask[(size_t) i] = 1;
    for (int i : outHard) hardMask[(size_t) i] = 2;
    reset();
    fresh = true;
}

void AudioEngine::reset() noexcept
{
    voices.reset(); bellows.reset(); air.reset(); morph.reset(); filter.reset(); sat.reset(); chorus.reset(); delay.reset(); reverb.reset(); stereo.reset();
    alignReed.reset(); alignAir.reset(); held.clear(); left.reset(); chords.reset(); mech.reset(); rift.reset(); chaos.reset(); body.reset(); tape.reset(); down.fill (false); droning.fill (false); physicalKeys = 0; lastHit = {}; artic.reset(); pedalKey = -1; offCount = 0; seq.stop(); arp.restart();
    cc.fill (0); ccSeen.fill (false); bend = channelAT = seqMod = 0; busDuck = outDuck = 1; busPending = outPending = false; beats = beatOrigin = 0; hostPlaying = false;
}

/** Four big hands on many small screws. Zero leaves the patch exactly as saved. */
void AudioEngine::applyMacros() noexcept
{
    p.now = base.now;
    auto up = [&] (int id, float amount) { auto& v = p.now[(size_t) id]; const float top = ParameterManager::defs()[(size_t) id].max; v += (top - v) * amount; };
    if (const float b = base[P::maBreath]; b > 0) { up (P::anLevel, .7f * b); up (P::meGasp, b); up (P::meLeak, .8f * b); up (P::exAir, .45f * b); up (P::afTurb, .6f * b); up (P::acFall, .4f * b); }
    if (const float m = base[P::maMech]; m > 0) { p.now[P::meOn] = 1; for (int id : { P::meKey, P::meButton, P::mePad, P::meValve, P::meBellows, P::meCorner }) up (id, m); up (P::meLevel, .85f * m); up (P::meCreak, .8f * m); up (P::meReed, .7f * m); up (P::meRattle, .5f * m); up (P::meSend, .3f * m); }
    if (const float x = base[P::maStrange]; x > 0) { up (P::acOver, .7f * x); up (P::exEvolve, x); up (P::exSwarm, .35f * x); up (P::acHalf, .3f * x); up (P::acCipher, .7f * x); up (P::exInst, .3f * x); up (P::riBone, .3f * x); up (P::acScoop, .6f * x); }
    if (const float d = base[P::maSpace]; d > 0) { p.now[P::rvOn] = 1; up (P::rvMix, .5f * d); up (P::rvDecay, .45f * d); up (P::rvSize, .8f * d); up (P::acLoose, .6f * d); up (P::stWidth, .5f * d); }
}

float AudioEngine::controller (int dst, float neutral, bool multiply) const noexcept
{
    float v = neutral;
    for (int i = 0; i < 4; ++i)
    {
        const int b = P::cc1num + i * 3, num = std::clamp (p.asInt (b), 0, 127);
        if (p.asInt (b + 1) != dst || ! ccSeen[(size_t) num]) continue;
        const float x = cc[(size_t) num], a = p[b + 2];
        v = multiply ? v * lerp (1.0f, x, a) : v + x * a;
    }
    return v;
}

void AudioEngine::loadVoiceSettings() noexcept
{
    voiceSettings = { p.asInt (P::voiceMode), p.asInt (P::maxVoices), p.asInt (P::priority), p.asInt (P::uniVoices), p.asInt (P::glideMode), p[P::uniDetune], p[P::uniSpread] };
    ctx.reeds[0].load (p, p.asInt (P::reg));
    ctx.reeds[1].load (p, p.asInt (P::dyRegAlt));
    ctx.reeds[2].load (p, p.asInt (P::lhReg));
}

bool AudioEngine::rightHandGenerated() const noexcept
{
    return p.on (P::arpOn) || (p.on (P::seqOn) && p.asInt (P::seqOut) != 1) || p.asInt (P::poRepeat) != 0;
}

/** Dynamic register switching happens at note starts, so a held reed never changes under the finger. */
int AudioEngine::registerSlot (float vel) noexcept
{
    const float thr = p[P::dyRegThr];
    switch (p.asInt (P::dyRegSrc))
    {
        case 1:  return vel >= thr;
        case 2:  return bellows.get().pressure >= thr;
        case 3:  return cc[1] >= thr;
        case 4:  return channelAT >= thr;
        case 5:  return (int) (noteCounter & 1u);
        default: return 0;
    }
}

void AudioEngine::stopNote (int note, int hand) noexcept
{
    voices.noteOff (note, hand, voiceSettings, tuning, ctx.reeds);
}

void AudioEngine::startNote (int note, float vel, int hand, float wait, float transient) noexcept
{
    auto shape = artic.shape (p, note, vel, voices.anyKeyDown());
    if (transient < 1.0f)                     // generated note: rhythm first, so the reed must speak on the grid
    { shape.speak = 9.0f;  shape.prime = 0.85f * bellows.get().pressure;  shape.attack = std::min (shape.attack, 1.0f);  shape.wait = 0; }
    shape.wait = wait;
    shape.regSlot = hand == 1 ? 2 : registerSlot (vel);
    voices.noteOn ({ note, vel, hand, shape }, voiceSettings, tuning, ctx.reeds);
    mech.keyDown (p, note, vel, hand == 1, shape.transient * transient);
}

void AudioEngine::releaseKey (int key) noexcept
{
    auto& e = chords.sounding[(size_t) key];
    for (int i = 0; i < e.n; ++i) stopNote (e.notes[(size_t) i], 0);
    e.n = 0;
}

/** A key is really let go: lifted, or switched off while droning. */
void AudioEngine::endKey (int key) noexcept
{
    physicalKeys = std::max (0, physicalKeys - 1);
    const bool wasLeft = [&] { for (int i = 0; i < left.held.count; ++i) if (left.held.n[(size_t) i].note == key) return true; return false; }();
    if (wasLeft) { left.held.remove (key); stopNote (key, 1); mech.keyUp (p, key, true); return; }
    bool lowest = held.count > 1;
    for (int i = 0; i < held.count; ++i) lowest = lowest && held.n[(size_t) i].note >= key;
    if (! (p.on (P::arpOn) && p.on (P::arpLatch))) held.remove (key);
    mech.keyUp (p, key, false);
    if (p.on (P::poPedal) && lowest && chords.sounding[(size_t) key].n > 0) { if (pedalKey >= 0) releaseKey (pedalKey); pedalKey = key; }
    else releaseKey (key);
    if (held.count == 0 && pedalKey >= 0) { releaseKey (pedalKey); pedalKey = -1; }
}

void AudioEngine::handle (const MidiEvent& e) noexcept
{
    const int key = std::clamp ((int) e.number, 0, 127);
    switch (e.type)
    {
        case MidiEvent::NoteOn:
        {
            if (artic.keyswitch (p, key)) break;
            down[(size_t) key] = true;
            if (p.on (P::poDrone))                    // drone: keys toggle
            {
                if (droning[(size_t) key]) { droning[(size_t) key] = false; endKey (key); break; }
                droning[(size_t) key] = true;
            }
            if (held.count == 0 && left.held.count == 0) beginPhrase();
            if (physicalKeys++ == 0 && p.on (P::arpOn) && p.on (P::arpLatch)) held.clear();
            bellows.strike (e.value, bellowsSettings);
            if (p.on (P::lhOn) && key < p.asInt (P::lhSplit))
            {
                left.held.add (key, e.value);
                if (p.asInt (P::lhPattern) == LeftHand::Direct) startNote (key, e.value * p[P::lhLevel], 1, 0.0f, 1.0f);
                break;
            }
            const int before = held.count;
            held.add (key, e.value);
            if (rightHandGenerated()) { joinLate (key, e.value); break; }
            chordIndex = seconds - lastOn < 0.03 ? chordIndex + 1 : 0;  lastOn = seconds;  ++noteCounter;
            if (pedalKey >= 0 && pedalKey != key && key <= pedalKey + 12) { releaseKey (pedalKey); pedalKey = -1; }
            releaseKey (key);
            const auto ex = chords.expand (p, key, before);
            for (int i = 0; i < ex.n; ++i)
                startNote (ex.notes[(size_t) i], e.value * (i ? 0.85f : 1.0f), 0, p[P::arStrum] * (float) (chordIndex + i), i ? 0.0f : 1.0f);
            break;
        }
        case MidiEvent::NoteOff:
            down[(size_t) key] = false;
            if (droning[(size_t) key]) { physicalKeys = std::max (0, physicalKeys - 1); break; }
            endKey (key);
            break;
        case MidiEvent::Controller:
            cc[(size_t) key] = e.value; ccSeen[(size_t) key] = true;
            artic.controller (p, key, e.value);
            if (key == 64) voices.sustain (e.value >= 0.5f);
            break;
        case MidiEvent::PitchBend:       bend = e.value; break;
        case MidiEvent::ChannelPressure: channelAT = e.value; break;
        case MidiEvent::PolyPressure:    voices.polyAftertouch (key, e.value); break;
        case MidiEvent::AllNotesOff:     held.clear(); physicalKeys = 0; left.reset(); chords.reset(); pedalKey = -1; offCount = 0; down.fill (false); droning.fill (false); voices.allNotesOff(); break;
    }
}

/** A phrase starts now. Free-running clocks restart; a running host keeps its bar lines. */
void AudioEngine::beginPhrase() noexcept
{
    if (! hostPlaying) beatOrigin = beats;
    arp.restart();  seq.late.arm();  lastHit.beat = -100;
}

/** Fingers never land together: keys arriving within 45 ms of a chordal hit still belong to it. */
void AudioEngine::joinLate (int note, float vel) noexcept
{
    const bool arpChord = p.on (P::arpOn) && p.asInt (P::arpMode) == Arpeggiator::Chord;
    if (p.on (P::arpOn) && ! arpChord) return;
    const double age = beats - beatOrigin - lastHit.beat;
    if (age < 0 || age * 60.0 / bpm > 0.045 || lastHit.gate - age < 0.02) return;
    const auto keep = lastHit;  generatedNote (note + keep.pitch, vel * keep.velocity, keep.gate - age);  lastHit = keep;
}

/** Slices end exactly on the next trigger, so timing does not depend on buffer or control-rate size. */
int AudioEngine::samplesToNextTrigger (int n) const noexcept
{
    double t = 1.0e18; const double b = beats - beatOrigin;
    if (held.count > 0)
    {
        if (p.on (P::arpOn)) t = std::min (t, arp.nextTrigger (p, b));
        else if (p.asInt (P::poRepeat) != 0) t = std::min (t, nextGridTime (b, divisionBeats (p.asInt (P::poRate)), p[P::swing]));
    }
    if (p.on (P::seqOn)) t = std::min (t, seq.nextTrigger (p, b));
    if (p.on (P::lhOn) && left.held.count > 0) t = std::min (t, nextGridTime (b, divisionBeats (p.asInt (P::lhRate)), p[P::swing]));
    if (t < 1.0e17) n = std::min (n, std::max (1, (int) std::min (1.0e6, std::floor ((t - b) / beatsPerSample))));
    for (int i = 0; i < offCount; ++i) n = std::min (n, std::max (1, (int) std::min (1.0e6, std::ceil (offs[(size_t) i].left))));
    return n;
}

void AudioEngine::generatedNote (int note, float vel, double gateBeats, int hand) noexcept
{
    note = std::clamp (note, 0, 127);
    for (int i = 0; i < offCount; ++i)
        if (offs[(size_t) i].note == note && offs[(size_t) i].hand == hand) { offs[(size_t) i] = offs[(size_t) --offCount]; break; }
    if (offCount >= (int) offs.size()) return;
    ++noteCounter;
    startNote (note, clamp01 (vel), hand, 0.0f, 0.6f);
    offs[(size_t) offCount++] = { note, hand, std::max (0.004, gateBeats * 60.0 / bpm) * sr };
}

void AudioEngine::advanceOffs (int n) noexcept
{
    for (int i = 0; i < offCount;)
    {
        auto& o = offs[(size_t) i];
        o.left -= n;
        if (o.left <= 0) { stopNote (o.note, o.hand); o = offs[(size_t) --offCount]; }
        else ++i;
    }
}

void AudioEngine::runGenerators (double b0, double b1) noexcept
{
    const bool arpOn = p.on (P::arpOn), seqOn = p.on (P::seqOn);
    const bool seqNotes = seqOn && p.asInt (P::seqOut) != 1 && ! arpOn;   // with both running, the sequencer modulates the arpeggio
    const bool gen = rightHandGenerated();
    if (gen != wasGenerating)
    {
        for (int i = 0; i < offCount; ++i) offs[(size_t) i].left = 0;
        if (gen) { for (int k = 0; k < 128; ++k) releaseKey (k); pedalKey = -1; }
        wasGenerating = gen;
    }
    if (p.on (P::lhOn))
        left.tick (p, b0, b1, [this] (int note, float vel, double gate) { generatedNote (note, vel, gate, 1); });
    auto play = [&] (int note, float vel, double gate) { generatedNote (note, vel, gate); lastHit = { b0, 0, 1.0f, gate }; };
    if (arpOn)
        arp.tick (p, held, b0, b1, [&] (int note, float vel, double gate)
        {
            if (p[P::arpStroke] > 0.01f && hash01 (++strokeCounter, 401) < p[P::arpStroke]) bellows.turn();
            play (note, vel, gate);
        }, [&] (int note, float vel) { if (hash01 (++strokeCounter, 409) < p[P::arpGhost]) mech.ghost (p, note, vel * (0.4f + 0.6f * p[P::arpGhost])); });
    else if (! seqNotes && p.asInt (P::poRepeat) != 0)
        chords.tick (p, held, b0, b1, play);
    if (seqOn)
        seq.tick (p, b0, b1, [&] (const StepSequencer::Hit& h)
        {
            if (seqNotes) lastHit = { b0, h.pitch, h.velocity, h.gateBeats };
            if (seqNotes) for (int i = 0; i < held.count; ++i) generatedNote (held.n[(size_t) i].note + h.pitch, h.velocity * (0.4f + 0.6f * held.n[(size_t) i].vel), h.gateBeats);
        });
    else seq.stop();
}

void AudioEngine::commitDiscrete (const ParamArray& in, int n) noexcept
{
    auto fade = [&] (float& duck, bool& pending, char kind)
    {
        const float dn = (float) n / (0.005f * (float) sr), up = (float) n / (0.010f * (float) sr);
        if (! pending) { duck = std::min (1.0f, duck + up); return; }
        duck = std::max (0.0f, duck - dn);
        if (duck > 0 && voices.activeCount() > 0) return;
        for (size_t i = 0; i < target.size(); ++i) if (hardMask[i] == kind) target[i] = in[i];
        pending = false;
    };
    fade (busDuck, busPending, 1);
    fade (outDuck, outPending, 2);
}

void AudioEngine::process (const ParamArray& params, const MidiEvent* ev, int numEv, const HostTime& host,
                           const float* ext, float* L, float* R, float* const (*aux)[2], int num) noexcept
{
    const ScopedFlushDenormals noDenormals;
    if (fresh) { fresh = false; target = params; base.snap (target); }          // first block: nothing to glide from
    for (size_t i = 0; i < target.size(); ++i)
    {
        if (! hardMask[i]) target[i] = params[i];
        else if (target[i] != params[i]) (hardMask[i] == 1 ? busPending : outPending) = true;
    }
    if (transition.exchange (false, std::memory_order_acq_rel)) busPending = outPending = true;

    base.advance (target, 0.0f);  applyMacros();                                               // switches apply before this block's notes do
    tuning.update (p);

    const bool useHost = p.asInt (P::clock) == 0 && host.valid;
    bpm = std::clamp (useHost ? host.bpm : (double) p[P::bpm], 20.0, 400.0);
    const bool nowPlaying = useHost && host.playing;
    beatsPerSample = bpm / (60.0 * sr);
    if (nowPlaying)
    {
        // Hosts round their position. Re-reading it every block would skip or double steps that sit on a block
        // edge, so while it runs smoothly keep our own counter and steer it to meet the host at the block's end.
        const double end = host.ppq + num * beatsPerSample, slope = (end - beats) / std::max (1, num);
        if (hostPlaying && std::abs (host.ppq - beats) < 0.03 && slope > 0.5 * beatsPerSample && slope < 2.0 * beatsPerSample) beatsPerSample = slope;
        else { const double line = std::round (host.ppq * 96.0) / 96.0; beats = std::abs (host.ppq - line) < 2.0e-4 ? line : host.ppq; arp.restart(); seq.late.arm(); }
        beatOrigin = 0;
    }
    if (hostPlaying && ! nowPlaying) { for (int i = 0; i < offCount; ++i) offs[(size_t) i].left = 0; beatOrigin = beats; }
    hostPlaying = nowPlaying;

    const int q = p.asInt (P::quality), rateMul = sr > 60000.0 ? 2 : 1;
    chunk = std::min (kMaxChunk, (q == 0 ? 64 : q == 1 ? 32 : 16) * rateMul);

    int pos = 0, e = 0;
    while (pos < num)
    {
        while (e < numEv && ev[e].offset <= pos) { loadVoiceSettings(); handle (ev[e++]); }
        int n = std::min (chunk, num - pos);
        if (e < numEv) n = std::min (n, std::max (1, ev[e].offset - pos));
        n = samplesToNextTrigger (n);
        commitDiscrete (params, n);
        slice (ext, L, R, aux, pos, n);
        pos += n;
    }
    while (e < numEv) handle (ev[e++]);
}

static void panGains (float db, float pan, float& l, float& r) noexcept
{
    const float g = dbToGain (db);
    l = g * std::min (1.0f, 1.0f - pan);  r = g * std::min (1.0f, 1.0f + pan);
}

void AudioEngine::slice (const float* ext, float* outL, float* outR, float* const (*aux)[2], int off, int n) noexcept
{
    const float fs = (float) sr, dt = (float) n / fs;
    base.advance (target, 1.0f - std::exp (-dt / 0.012f));  applyMacros();
    loadVoiceSettings();
    matrix.load (p);

    // --- time, generators -------------------------------------------------------------------
    const double next = beats + n * beatsPerSample, b0 = beats - beatOrigin, b1 = next - beatOrigin;   // shared edges: no gap, no overlap
    advanceOffs (n);
    runGenerators (b0, b1);
    beats = next;
    seqMod = seq.modulation (dt);
    chaos.tick (p[P::riChaosRate], dt);

    // --- global modulation sources -----------------------------------------------------------
    const float l1 = lfo[0].tick (p.asInt (P::lf1Wave), p[P::lf1Rate], p.on (P::lf1Sync) ? std::max (0.0, b0) : -1.0, divisionBeats (p.asInt (P::lf1Div)), p[P::lf1Phase], dt) * p[P::lf1Depth];
    const float l2 = lfo[1].tick (p.asInt (P::lf2Wave), p[P::lf2Rate], p.on (P::lf2Sync) ? std::max (0.0, b0) : -1.0, divisionBeats (p.asInt (P::lf2Div)), p[P::lf2Phase], dt) * p[P::lf2Depth];

    auto& bs = bellowsSettings;
    const auto& lead = voices.leader();
    const DestArray& prev = lastGlobal;                           // one slice old: breaks the bellows -> matrix -> bellows loop
    bs.mode = p.asInt (P::blMode); bs.direction = p.asInt (P::blDir); bs.curve = p.asInt (P::blCurve);
    bs.pressure = p[P::blPressure]; bs.flow = p[P::blFlow]; bs.inertia = p[P::blInertia];
    bs.flutter = clamp01 (p[P::blFlutter] + controller (3, 0.0f, false)); bs.noise = p[P::blNoise]; bs.instability = p[P::blInst];
    bs.response = p[P::blResponse]; bs.rate = p[P::blRate]; bs.depth = p[P::blDepth]; bs.lfo = p[P::blLfo] * l1;
    bs.midi = controller (1, 1.0f, true); bs.midiFlow = controller (2, 0.0f, false);
    bs.notesActive = voices.soundingKeys() > 0;
    bs.shake = clamp01 (p[P::gsShake] + controller (8, 0.0f, false) + prev % Dst::Shake); bs.shakeRate = p[P::gsShakeRate];
    bs.vibrato = clamp01 (p[P::gsVib] + controller (9, 0.0f, false) + prev % Dst::Vibrato); bs.vibRate = p[P::gsVibRate]; bs.vibOnset = p[P::gsVibDelay];
    bs.tremolo = p[P::gsTrem]; bs.tremRate = p[P::gsTremRate]; bs.pulse = clamp01 (p[P::gsPulse] + prev % Dst::Pulse);
    { const double q = std::max (0.0, b0) / divisionBeats (p.asInt (P::gsPulseDiv)); bs.pulsePhase = (float) (q - std::floor (q)); }
    bs.ricochet = clamp01 (p[P::rcAmt] + prev % Dst::Ricochet);  bs.tight = p[P::rcTight];  bs.strokes = p.on (P::arpOn) && p[P::arpStroke] > 0.01f;
    if (bs.ricochet > 0)
    {
        const double beat = std::max (0.0, b0) / divisionBeats (p.asInt (P::rcDiv)); const long bar = (long) std::floor (beat + 1.0e-9); const float u = std::min (0.99999f, (float) std::max (0.0, beat - (double) bar));
        int fig = p.asInt (P::rcMode), k = 0; float ph = 0, gain = 1;
        if (fig == 5) fig = (int) (hash01 ((std::uint32_t) bar, 307) * 4.99f);
        if (fig < 3) { const float q = u * (float) (fig + 3); k = (int) q; ph = q - (float) k; gain = k == 0 ? 1.0f : 1.0f - 0.55f * p[P::rcAccent]; }
        else
        {
            // A dropped frame: each bounce lasts 0.66 of the one before. Rising plays the same film backwards.
            const float x = fig == 3 ? u : 1.0f - u, ratio = 0.66f, span = 1.0f - 0.0357f;
            k = std::min (7, (int) (std::log (1.0f - x * span) / std::log (ratio))); const float t0 = (1.0f - std::pow (ratio, (float) k)) / span, t1 = (1.0f - std::pow (ratio, (float) k + 1)) / span;
            ph = clamp01 ((x - t0) / (t1 - t0)); if (fig == 4) ph = 1.0f - ph;
            gain = std::pow (1.0f - 0.22f * p[P::rcAccent], (float) k);
        }
        bs.rcStroke = (int) ((bar * 16 + k) & 0xffffff);  bs.rcPhase = ph;  bs.rcGain = gain;
    }
    bs.cresc = p[P::gsCresc]; bs.crescTime = p[P::gsCrescTime]; bs.accent = p[P::gsAccent]; bs.revAccent = p[P::gsRevAcc]; bs.random = p[P::gsRand]; bs.sens = p[P::gsSens]; bs.release = p[P::gsRelease];
    bs.phrase = p[P::dyPhrase]; bs.phraseTime = p[P::dyPhraseTime]; bs.subito = controller (10, 0.0f, false) >= 0.5f ? 1 : p.asInt (P::dySubito);
    const auto& bl = bellows.tick (bs, dt);
    if (bl.knock > 0) mech.corner (p, bl.knock * p[P::rcKnock] * 2.0f, bl.direction);
    else if (bl.reversed && bs.notesActive) mech.bellowsTurn (p, bl.pressure);
    if (const int rg = p.asInt (P::reg); rg != lastReg) { if (lastReg >= 0) mech.registerStop (p); lastReg = rg; }
    seconds += dt;  artic.advance (dt);

    auto& s = ctx.sources; s.fill (0);
    auto set = [&] (Src k, float v) { s[(size_t) k] = v; };
    set (Src::Lfo1, l1); set (Src::Lfo2, l2); set (Src::Aftertouch, channelAT); set (Src::ModWheel, cc[1]); set (Src::Expression, cc[11]); set (Src::Breath, cc[2]);
    set (Src::BellowsP, clamp01 (bl.pressure)); set (Src::BellowsF, bl.flow); set (Src::Sequencer, seqMod); set (Src::ChaosX, chaos.outX); set (Src::ChaosY, chaos.outY);

    SourceArray gs = s;  lead.fillSources (gs, lead.env1.v, lead.env2.v);
    DestArray g; matrix.eval (gs, g);  lastGlobal = g;                            // global destinations follow the newest voice

    if (const bool d = p.on (P::poDrone); d != droneWas)
    {
        droneWas = d;
        for (int k = 0; k < 128; ++k) if (droning[(size_t) k] && ! d) { droning[(size_t) k] = false; if (! down[(size_t) k]) endKey (k); }
    }
    const double mq = std::max (0.0, b0) / divisionBeats (p.asInt (P::mcDiv));
    ctx.step = (int) std::fmod (std::floor (mq + 1.0e-9), (double) std::max (3, p.asInt (P::mcSteps)));  ctx.stepPos = (float) (mq - std::floor (mq + 1.0e-9));
    ctx.swarm = p[P::exSwarm];  ctx.evolve = p[P::exEvolve];  ctx.machine = p[P::mcAmt];  ctx.life = p[P::rdLife];
    ctx.players = std::clamp (p.asInt (P::acPlayers), 1, p.asInt (P::quality) == 0 ? 2 : 4);  ctx.loose = p[P::acLoose];  ctx.half = p[P::acHalf];  ctx.fall = p[P::acFall];  ctx.cipher = p[P::acCipher];  ctx.over = p[P::acOver];  ctx.overPos = p[P::acOverPos];

    // --- voices --------------------------------------------------------------------------------
    tuning.update (p);  ctx.tuning = &tuning;  ctx.dynHarm = p[P::dyHarm];  ctx.contrast = p[P::dyContrast];  ctx.unpitched = p[P::exAir];
    ctx.sr = fs; ctx.matrix = &matrix; ctx.bellows = bl;
    ctx.press = { p[P::apAmount], p[P::apResponse], p[P::apCurve], p[P::apSens], p[P::apInst] };
    ctx.flow  = air.tickFlow ({ p[P::afSpeed], p[P::afIntens], p[P::afResp], p[P::afMod], p[P::afTurb] }, bl.flow, bl.pressure, 0.0f, dt);
    ctx.airOn = p.on (P::airOn) || onAir.v > 1.0e-4f;
    ctx.turb  = p.on (P::airOn) ? air.flow.turb : 0.0f;
    ctx.reedOn = p.on (P::reedOn) || onReed.v > 1.0e-4f;
    const bool morphLive = p.on (P::morphOn) || onMorph.v > 1.0e-4f;
    ctx.procOn = morphLive;
    ctx.noise.gain = p[P::anLevel]; ctx.noise.color = p[P::anColor]; ctx.noise.density = p[P::anDens]; ctx.noise.modulation = p[P::anMod]; ctx.noise.resonance = p[P::anReso];
    ctx.proc = { p[P::pgMetal], p[P::pgIrreg], p[P::pgReso], p[P::pgOrganic], p[P::pgReed], p[P::pgNonlin], p[P::pgChar], p[P::pgMotion] };
    ctx.env1 = { p[P::e1A], p[P::e1D], p[P::e1S], p[P::e1R] };  ctx.env2 = { p[P::e2A], p[P::e2D], p[P::e2S], p[P::e2R] };
    ctx.pitchOffset = bend * p[P::bendRange] + p[P::tune] * 0.01f + p[P::transpose] + 0.01f * bl.vibratoCents;
    ctx.glideTime = p.asInt (P::glideMode) == 0 ? 0.0f : p[P::glideTime];
    ctx.velSens = p[P::velSens];

    for (auto* b : { &bus.reed, &bus.noise, &bus.proc }) for (auto& c : *b) std::fill_n (c, n, 0.0f);
    for (auto& v : voices.voices) if (v.active) v.render (ctx, bus, n);

    // --- engine gains and routing ------------------------------------------------------------
    const bool airOn = p.on (P::airOn), morphOn = p.on (P::morphOn);
    routing.resolve (p, airOn, morphOn);
    onReed.to (p.on (P::reedOn) ? 1.0f : 0.0f, std::max (n, (int) (0.004f * fs)));
    onAir.to (airOn ? 1.0f : 0.0f, std::max (n, (int) (0.004f * fs)));
    onMorph.to (morphOn ? 1.0f : 0.0f, std::max (n, (int) (0.004f * fs)));
    float tl, tr;
    panGains (p[P::reedVol] + 12.0f * (g % Dst::ReedLevel), p[P::reedPan], tl, tr);   gReed[0].to (tl, n);  gReed[1].to (tr, n);
    panGains (p[P::airVol] + 12.0f * (g % Dst::AirLevel), p[P::airPan], tl, tr);      gAir[0].to (tl, n);   gAir[1].to (tr, n);
    panGains (p[P::morphVol] + 12.0f * (g % Dst::MorphLevel), p[P::morphPan], tl, tr); gMorph[0].to (tl, n); gMorph[1].to (tr, n);

    auto& reedB = bus.reed; auto& airB = bus.noise; auto& procB = bus.proc;
    for (int i = 0; i < n; ++i)
    {
        const float a = onReed.next();
        reedB[0][i] *= gReed[0].next() * a;  reedB[1][i] *= gReed[1].next() * a;
    }
    if (ctx.reedOn) body.process (p.asInt (P::bdType), p[P::bdAmt], std::clamp (p[P::bdSize] + g % Dst::BodySize + 0.5f * p[P::bdMove] * (bl.opening - 0.5f), -1.2f, 1.2f), reedB[0], reedB[1], n);
    for (int i = 0; i < n; ++i) { airB[0][i] += routing.reedToAir * reedB[0][i];  airB[1][i] += routing.reedToAir * reedB[1][i]; }
    float mechB[2][kMaxChunk] {};
    mech.render (p, 0.7f * (g % Dst::MechLevel) + controller (11, 0.0f, false), bs.notesActive ? 1.0f : 0.0f, bl.pressure, bl.speed, clamp01 (p[P::meCreak] + g % Dst::Creak), mechB[0], mechB[1], n);
    int mechOut = p.asInt (P::meOut);
    if (mechOut == 0 && ! airOn) mechOut = 1;
    if (mechOut == 0) for (int i = 0; i < n; ++i) { airB[0][i] += mechB[0][i]; airB[1][i] += mechB[1][i]; }
    if (ctx.airOn)
        air.process ({ p[P::arFreq] , p[P::arAmount], p[P::arWidth], p[P::arChar] }, p[P::airMix], airB[0], airB[1], n);
    for (int i = 0; i < n; ++i) { const float a = onAir.next(); airB[0][i] *= gAir[0].next() * a;  airB[1][i] *= gAir[1].next() * a; }

    const float duckNow = busDuck;
    float mix[2][kMaxChunk], direct[2][kMaxChunk] {}, send[2][kMaxChunk] {}, wet[2][kMaxChunk] {};
    for (auto& c : mix) std::fill_n (c, n, 0.0f);
    float pk[3] {};

    if (morphLive)
    {
        float in[2][kMaxChunk], dry[2][kMaxChunk];
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                in[c][i] = routing.reedToMorph * reedB[c][i] + routing.airToMorph * airB[c][i] + routing.procToMorph * procB[c][i]
                         + (ext != nullptr ? routing.extToMorph * ext[off + i] : 0.0f) + routing.mechToMorph * 1.6f * mechB[c][i];
                dry[c][i] = routing.morphDry * (in[c][i] - routing.procToMorph * procB[c][i]);
            }
        MorphEngine::Settings ms;
        const int qual = p.asInt (P::quality);
        ms.grain = { p[P::grSize] * std::exp2 (2.0f * (g % Dst::GrainSize)), std::clamp (p[P::grDens] * std::exp2 (3.0f * (g % Dst::GrainDens)), 0.5f, 200.0f),
                     clamp01 (p[P::grPos] + g % Dst::GrainPos), p[P::grScat], p[P::grPitch], p[P::grRand], p[P::grFeed], p[P::grSpread], p.asInt (P::grWin), qual == 0 ? 20 : qual == 1 ? 40 : 64 };
        ms.grain.sizeMs = std::clamp (ms.grain.sizeMs, 4.0f, 900.0f);
        ms.spectral = { p.on (P::spFreeze), p[P::spShift], p[P::spBlur], clamp01 (p[P::spMotion] + g % Dst::SpecMotion), p[P::spReso], p[P::spDens], p[P::spFreq] + 500.0f * (g % Dst::FreqShift) };
        ms.grainOn = p.on (P::grOn); ms.spectralOn = p.on (P::spOn); ms.a = p.asInt (P::moA); ms.b = p.asInt (P::moB);
        const float direct1 = gs[(size_t) std::clamp (p.asInt (P::moModSrc), 0, (int) Src::Count - 1)] * p[P::moMod];
        ms.position = morphCtl.tick ({ p[P::moPos], p[P::moRate], p[P::moCurve], p[P::moDepth], p[P::moRand], direct1 + g % Dst::MorphPos + controller (5, 0.0f, false) }, dt);
        if (ms.spectralOn) { if (! specWas) { alignReed.reset(); alignAir.reset(); } }
        morph.process (ms, in[0], in[1], procB[0], procB[1], wet[0], wet[1], n);
        const float mx = p[P::morphMix];
        for (int i = 0; i < n; ++i)
        {
            const float a = onMorph.next();
            wet[0][i] = (dry[0][i] * (1.0f - mx) + wet[0][i] * mx) * gMorph[0].next() * a;
            wet[1][i] = (dry[1][i] * (1.0f - mx) + wet[1][i] * mx) * gMorph[1].next() * a;
        }
    }
    else for (int i = 0; i < n; ++i) { onMorph.next(); gMorph[0].next(); gMorph[1].next(); }
    const bool aligned = morphLive && p.on (P::spOn);
    if (aligned)
    {
        alignReed.process (reedB[0], reedB[1], n, morph.latency());
        alignAir.process (airB[0], airB[1], n, morph.latency());
    }
    specWas = aligned;

    sendR.to (p[P::reedSend], n); sendA.to (p[P::airSend], n); sendM.to (p[P::morphSend], n);
    auto place = [&] (const float (&src)[2][kMaxChunk], float gain, int dest, int auxIndex, Ramp& snd, float& peak)
    {
        float* al = nullptr; float* ar = nullptr;
        if (dest == 2 && aux != nullptr) { al = aux[auxIndex][0]; ar = aux[auxIndex][1]; }
        for (int i = 0; i < n; ++i)
        {
            const float l = src[0][i] * gain * duckNow, r = src[1][i] * gain * duckNow, sd = snd.next();
            peak = std::max (peak, duckNow * std::max (std::abs (src[0][i]), std::abs (src[1][i])));      // engine level, whatever the routing
            send[0][i] += sd * l;  send[1][i] += sd * r;
            if (dest == 0)                     { mix[0][i] += l; mix[1][i] += r; }
            else if (al != nullptr && ar != nullptr) { al[off + i] += l; ar[off + i] += r; }
            else                               { direct[0][i] += l; direct[1][i] += r; }
        }
    };
    place (reedB, routing.reedDirect, p.asInt (P::reedOut), 0, sendR, pk[0]);
    place (airB, routing.airDirect, p.asInt (P::airOut), 1, sendA, pk[1]);
    place (wet, 1.0f, p.asInt (P::morphOut), 2, sendM, pk[2]);

    if (mechOut > 0) { float ignore = 0; sendX.to (p[P::meSend], n); place (mechB, 1.0f, mechOut - 1, 3, sendX, ignore); }

    // --- master effects, each cross-faded in and out ------------------------------------------
    float *L = mix[0], *R = mix[1];
    auto fx = [&] (int idx, int onParam, auto&& run)
    {
        const float to = p.on (onParam) ? 1.0f : 0.0f; float& gn = fxOn[idx].g;
        if (to == 0 && gn == 0) return;
        float dl[kMaxChunk], dr[kMaxChunk]; const bool fading = gn != to;
        if (fading) { std::copy_n (L, n, dl); std::copy_n (R, n, dr); }
        run();
        if (fading)
        {
            const float st = (to > gn ? 1.0f : -1.0f) * std::min (std::abs (to - gn), (float) n / (0.015f * fs)) / (float) n;
            for (int i = 0; i < n; ++i) { gn += st; L[i] = lerp (dl[i], L[i], gn); R[i] = lerp (dr[i], R[i], gn); }
            if (std::abs (gn - to) < 1.0e-4f) gn = to;
        }
    };
    {
        RiftEngine::Settings r;
        r.chaos = p[P::riChaos];  r.chaosX = chaos.outX;  r.chaosY = chaos.outY;
        r.chance = clamp01 (p[P::riRepChance] + g % Dst::Repeat);  r.mode = p.asInt (P::riRepMode);  r.cuts = p.asInt (P::riRepCuts);  r.gridBeats = divisionBeats (p.asInt (P::riRepDiv));  r.beat = b0;  r.beatsPerSample = beatsPerSample;
        const float root = lead.active || lead.note >= 0 ? noteToHz (lead.currentPitch()) : lastRoot;  lastRoot = root;
        r.bone = clamp01 (p[P::riBone] + g % Dst::Bones);  r.tuning = p.asInt (P::riBoneTune);  r.boneDecay = p[P::riBoneDecay];  r.boneHz = root * semis (p[P::riBoneShift]);
        rift.process (r, L, R, n);
    }
    tape.process ({ p.asInt (P::tpMode) == 1, p.on (P::stHold), p[P::tpMix], p[P::tpLen], p[P::tpWorn], p[P::stTime], p[P::stRush] }, L, R, n);
    fx (0, P::flOn, [&]
    {
        const float hz = p[P::flCut] * std::exp2 (6.0f * p[P::flEnv] * lead.env2.v + 5.0f * (g % Dst::Cutoff) + controller (6, 0.0f, false) * 4.0f);
        filter.hzNow += (std::clamp (hz, 20.0f, 20000.0f) - filter.hzNow) * std::min (1.0f, dt * 500.0f);
        filter.process (p.asInt (P::flType), filter.hzNow, clamp01 (p[P::flRes] + g % Dst::Resonance), p[P::flDrive], L, R, n);
    });
    fx (1, P::saOn, [&] { sat.process (p.asInt (P::quality), clamp01 (p[P::saDrive] + g % Dst::SatDrive), p[P::saTone], p[P::saMix], L, R, n); });
    fx (2, P::chOn, [&] { chorus.process (p[P::chRate], p[P::chDepth], clamp01 (p[P::chMix] + g % Dst::ChorusMix), L, R, n); });
    fx (3, P::dlOn, [&]
    {
        const float sec = p.on (P::dlSync) ? (float) (divisionBeats (p.asInt (P::dlDiv)) * 60.0 / bpm) : p[P::dlTime];
        delay.process (sec, std::clamp (p[P::dlFeed] + g % Dst::DelayFeed, 0.0f, .96f), clamp01 (p[P::dlMix] + g % Dst::DelayMix), p[P::dlMod], send[0], send[1], L, R, n);
    });
    fx (4, P::rvOn, [&]
    {
        reverb.process (p.asInt (P::rvMode), p[P::rvSize], p[P::rvDecay], p[P::rvDamp], clamp01 (p[P::rvMix] + g % Dst::ReverbMix + controller (7, 0.0f, false)), send[0], send[1], L, R, n);
    });
    fx (5, P::stOn, [&] { stereo.process (std::clamp (p[P::stWidth] + 2.0f * (g % Dst::Width), 0.0f, 2.0f), p[P::stBal], p[P::stSpread], L, R, n); });

    // --- output -----------------------------------------------------------------------------------
    gOut.to (dbToGain (p[P::masterGain]) * std::pow (10.0f, p[P::patchTrim] * 0.05f) * controller (4, 1.0f, true) * outDuck, n);
    auto protect = [] (float x) { const float a = std::abs (x); return a <= 0.8f ? x : std::copysign (0.8f + 0.2f * std::tanh ((a - 0.8f) * 5.0f), x); };
    float peakL = 0, peakR = 0; bool bad = false;
    for (int i = 0; i < n; ++i)
    {
        const float gn = gOut.next();
        const float l = protect ((L[i] + direct[0][i]) * gn), r = protect ((R[i] + direct[1][i]) * gn);
        if (! (std::isfinite (l) && std::isfinite (r))) { bad = true; break; }
        outL[off + i] = l;  outR[off + i] = r;
        peakL = std::max (peakL, std::abs (l));  peakR = std::max (peakR, std::abs (r));
    }
    if (bad)                                                        // last-resort recovery; never let NaN reach the host
    {
        std::fill_n (outL + off, n, 0.0f);  std::fill_n (outR + off, n, 0.0f);
        reset();  base.snap (target);  applyMacros();
    }

    auto decay = [&] (std::atomic<float>& a, float x) { const float o = a.load (std::memory_order_relaxed); a.store (std::max (x, o * (1.0f - std::min (1.0f, dt * 6.0f))), std::memory_order_relaxed); };
    decay (telemetry.peakL, peakL); decay (telemetry.peakR, peakR); decay (telemetry.reed, pk[0]); decay (telemetry.air, pk[1]); decay (telemetry.morphLevel, pk[2]);
    constexpr auto rl = std::memory_order_relaxed;
    telemetry.pressure.store (bl.pressure, rl); telemetry.flow.store (bl.flow, rl); telemetry.direction.store (bl.direction, rl);
    telemetry.morph.store (morphCtl.value, rl); telemetry.lfo1.store (l1, rl); telemetry.lfo2.store (l2, rl); telemetry.chaosX.store (chaos.outX, rl); telemetry.chaosY.store (chaos.outY, rl); telemetry.cutting.store (rift.cutting(), rl);
    telemetry.articulation.store (artic.current (p, lead.velocity), rl);
    telemetry.arpStep.store (p.on (P::arpOn) && held.count > 0 ? (int) std::fmod (std::floor (std::max (0.0, b0) / divisionBeats (p.asInt (P::arpRate))), (double) std::max (1, p.asInt (P::arpLength))) : -1, rl);
    telemetry.opening.store (bl.opening, rl); telemetry.stroke.store (bs.ricochet > 0 ? bs.rcPhase : 0.0f, rl);
    { std::uint64_t lo = 0, hi = 0; for (auto& v : voices.voices) if (v.keyActive() && v.note >= 0) (v.note < 64 ? lo : hi) |= 1ull << (v.note & 63); telemetry.keysLow.store (lo, rl); telemetry.keysHigh.store (hi, rl); }
    telemetry.voices.store (voices.activeCount(), rl); telemetry.step16.store (ctx.step, rl); telemetry.step.store (p.on (P::seqOn) ? seq.currentStep() : -1, rl);
}
} // namespace aerona
