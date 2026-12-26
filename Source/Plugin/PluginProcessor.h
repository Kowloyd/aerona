#pragma once
#include "../Core/AudioEngine.h"
#include "../Presets/PresetManager.h"
#include <juce_audio_utils/juce_audio_utils.h>

/** Host layer only: buses, MIDI translation, parameters and state. All sound lives in aerona::AudioEngine. */
class AeronaProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    AeronaProcessor();
    ~AeronaProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                          { return true; }
    const juce::String getName() const override              { return "AERONA"; }
    bool acceptsMidi() const override                        { return true; }
    bool producesMidi() const override                       { return false; }
    double getTailLengthSeconds() const override             { return 12.0; }

    int getNumPrograms() override                            { return 1; }    // presets live in the browser, not in host programs
    int getCurrentProgram() override                         { return 0; }
    void setCurrentProgram (int) override                    {}
    const juce::String getProgramName (int) override         { return presets.currentName(); }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::RangedAudioParameter& param (int id) const         { return *params[(size_t) id]; }

    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets;
    aerona::AudioEngine engine;
    std::atomic<bool> audition { false };                     // editor's Audition button
    std::atomic<int>  midiActivity { 0 };
    // MIDI learn: the audio thread records, the message thread moves the parameter.
    void learn (int id) noexcept                             { learning.store (id); }
    int  learningParam() const noexcept                      { return learning.load(); }
    int  ccFor (int id) const noexcept                       { for (int i = 0; i < 128; ++i) if (ccMap[(size_t) i].load() == id) return i; return -1; }
    void forget (int id) noexcept                            { for (auto& m : ccMap) if (m.load() == id) m.store (-1); }
    std::atomic<float> cpuLoad { 0 };
    float editorScale = 1.0f;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    static BusesProperties buses();
    void timerCallback() override;

    std::array<std::atomic<float>*, (size_t) aerona::P::kCount> raw {};
    std::array<juce::RangedAudioParameter*, (size_t) aerona::P::kCount> params {};
    aerona::ParamArray snapshot {};
    std::array<aerona::MidiEvent, 1024> events;
    std::vector<float> external;
    bool auditioning = false; int timerCount = 0;
    std::atomic<int> learning { -1 }; std::array<std::atomic<int>, 128> ccMap; std::array<std::atomic<float>, 128> ccMoved;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AeronaProcessor)
};
