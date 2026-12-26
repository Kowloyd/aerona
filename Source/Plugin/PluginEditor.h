#pragma once
#include "../GUI/AirView.h"
#include "../GUI/BellowsPage.h"
#include "../GUI/MechanicsView.h"
#include "../GUI/EffectsView.h"
#include "../GUI/MainView.h"
#include "../GUI/ModulationView.h"
#include "../GUI/MorphView.h"
#include "../GUI/PerformanceView.h"
#include "../GUI/PresetView.h"
#include "../GUI/ReedView.h"
#include "../GUI/RiftView.h"
#include "../GUI/SequencerView.h"

/** Fixed 1150 x 780 canvas; the editor scales it between 75 % and 150 %. */
class AeronaCanvas final : public juce::Component, private juce::Timer, private juce::ChangeListener
{
public:
    static constexpr int W = 1150, H = 780, N = 12;
    explicit AeronaCanvas (AeronaProcessor&);
    ~AeronaCanvas() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void showPage (int);
    std::function<void (float)> onScale;
private:
    struct Tabs; struct Bell;
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint (0, 0, W, 62); }
    AeronaProcessor& proc; GuiContext ctx; juce::Image wall; std::array<std::unique_ptr<Page>, N> pages; int page = -1; juce::String status; int lastMidi = 0, midiGlow = 0;
    std::unique_ptr<Tabs> tabs; std::unique_ptr<Bell> bell; juce::TextButton prev { "<" }, next { ">" }, scale { "100 %" };
};

class AeronaEditor final : public juce::AudioProcessorEditor
{
public:
    explicit AeronaEditor (AeronaProcessor&);
    ~AeronaEditor() override;
    void paint (juce::Graphics& g) override { g.fillAll (theme::night); }
    void resized() override;
    AeronaCanvas canvas;
private:
    AeronaProcessor& proc; theme::Look look; juce::ComponentBoundsConstrainer limits;
};
