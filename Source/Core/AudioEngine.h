#pragma once
#include "../Effects/Chorus.h"
#include "../Effects/Delay.h"
#include "../Effects/Filter.h"
#include "../Effects/Reverb.h"
#include "../Effects/Saturation.h"
#include "../Effects/StereoProcessor.h"
#include "../Engines/Morph/MorphEngine.h"
#include "../Engines/Morph/RiftEngine.h"
#include "../Modulation/LFO.h"
#include "../Performance/ChordTechniques.h"
#include "../Performance/LeftHand.h"
#include "../Performance/MechanicalNoise.h"
#include "../Utilities/Smoothing.h"
#include "../Effects/WornTape.h"
#include "../Engines/Reed/AccordionBody.h"
#include "RoutingMatrix.h"
#include "VoiceManager.h"
#include <atomic>

namespace aerona
{
struct MidiEvent
{
    enum Type : std::uint8_t { NoteOn, NoteOff, Controller, PitchBend, ChannelPressure, PolyPressure, AllNotesOff };
    int offset = 0; Type type = NoteOn; std::uint8_t number = 0; float value = 0;    // value: 0..1, bend: -1..1
};
struct HostTime { bool valid = false, playing = false; double ppq = 0, bpm = 120; };

/** Lock-free read-outs for the editor. */
struct Telemetry
{
    std::atomic<float> pressure { 0 }, flow { 0 }, direction { 1 }, morph { .5f }, peakL { 0 }, peakR { 0 }, reed { 0 }, air { 0 }, morphLevel { 0 }, lfo1 { 0 }, lfo2 { 0 }, chaosX { 0 }, chaosY { 0 }, opening { .4f }, stroke { 0 };
    std::atomic<std::uint64_t> keysLow { 0 }, keysHigh { 0 };
    std::atomic<int> voices { 0 }, step { -1 }, articulation { 0 }, arpStep { -1 }, cutting { 0 }, step16 { 0 };
};

/** Complete instrument without any plugin framework. process() is allocation-, lock- and syscall-free. */
class AudioEngine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset() noexcept;

    /** Real-time entry point. `aux` may hold null pointers for buses the host has not enabled.
        `ext` is an optional mono input for the MORPH engine. */
    void process (const ParamArray& params, const MidiEvent* events, int numEvents, const HostTime& host,
                  const float* ext, float* outL, float* outR, float* const (*aux)[2], int numSamples) noexcept;

    /** Any thread: fade briefly around a wholesale parameter change such as a preset load. */
    void requestTransition() noexcept { transition.store (true, std::memory_order_release); }

    int latencySamples (bool spectralOn) const noexcept { return spectralOn ? morph.latency() : 0; }
    Telemetry telemetry;
    const VoiceManager& voiceManager() const noexcept { return voices; }

private:
    void handle (const MidiEvent& e) noexcept;
    void slice (const float* ext, float* L, float* R, float* const (*aux)[2], int offset, int n) noexcept;
    void runGenerators (double b0, double b1) noexcept;
    void generatedNote (int note, float vel, double gateBeats, int hand = 0) noexcept;
    void startNote (int note, float vel, int hand, float wait, float transient) noexcept;
    void releaseKey (int key) noexcept;
    bool rightHandGenerated() const noexcept;
    int  registerSlot (float vel) noexcept;
    void advanceOffs (int n) noexcept;
    void beginPhrase() noexcept;
    void stopNote (int note, int hand) noexcept;
    void endKey (int key) noexcept;
    void joinLate (int note, float vel) noexcept;
    int  samplesToNextTrigger (int n) const noexcept;
    void commitDiscrete (const ParamArray& in, int n) noexcept;
    float controller (int target, float neutral, bool multiply) const noexcept;
    void loadVoiceSettings() noexcept;

    double sr = 48000; int chunk = 32;
    SmoothedParameters p, base;                              // base: smoothed host values; p: base with the four macros applied
    void applyMacros() noexcept; ParamArray target {}; std::vector<int> busHard, outHard; std::vector<char> hardMask;
    VoiceManager voices; VoiceManager::Settings voiceSettings; VoiceContext ctx; ModulationMatrix matrix;
    BellowsController bellows; BellowsController::Settings bellowsSettings; DestArray lastGlobal {}; AirEngine air; MorphEngine morph; MorphController morphCtl; RoutingMatrix routing;
    LFO lfo[2]; StepSequencer seq; Arpeggiator arp; HeldNotes held;
    ArticulationEngine artic; Tuning tuning; MechanicalNoise mech; LeftHand left; ChordTechniques chords;
    int pedalKey = -1, chordIndex = 0; unsigned noteCounter = 0, strokeCounter = 0; double seconds = 0, lastOn = -1;
    Filter filter; Saturation sat; Chorus chorus; Delay delay; Reverb reverb; StereoProcessor stereo;
    AlignDelay alignReed, alignAir; Buses bus;

    struct Off { int note, hand; double left; }; std::array<Off, 64> offs {}; int offCount = 0;
    std::array<float, 128> cc {}; std::array<bool, 128> ccSeen {};
    float bend = 0, channelAT = 0, busDuck = 1, outDuck = 1, seqMod = 0;
    double beats = 0, beatOrigin = 0, bpm = 120, beatsPerSample = 0;
    struct ChordHit { double beat = -100; int pitch = 0; float velocity = 1; double gate = 0; } lastHit; int physicalKeys = 0;
    ChaosSource chaos; RiftEngine rift; float lastRoot = 220; int lastReg = -1; AccordionBody body; WornTape tape; std::array<bool, 128> down {}, droning {}; bool droneWas = false; bool fresh = true, hostPlaying = false, busPending = false, outPending = false, wasGenerating = false, specWas = false;
    Ramp gReed[2], gAir[2], gMorph[2], onReed, onAir, onMorph, gOut, sendR, sendA, sendM, sendX;
    struct FxFade { float g = 0; } fxOn[6];
    std::atomic<bool> transition { false };
};
} // namespace aerona
