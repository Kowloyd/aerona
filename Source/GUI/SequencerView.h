#pragma once
#include "Components/RoseWindow.h"

/** The arpeggio's rhythm as a wheel: lit openings are notes, dark ones are rests or ghost keys. */
struct RhythmWheel final : juce::Component
{
    explicit RhythmWheel (Page& p) : page (p) { setInterceptsMouseClicks (false, false); }
    Page& page;
    void paint (juce::Graphics& g) override
    {
        using namespace aerona; const auto b = getLocalBounds().toFloat(); theme::drawTablet (g, b, theme::perf); const auto c = b.getCentre(); const float R = juce::jmin (b.getWidth(), b.getHeight()) * .5f - 16; const int n = (int) page.value (P::arpLength), k = (int) page.value (P::arpPulses), rot = (int) page.value (P::arpRotate), now = page.ctx.proc.engine.telemetry.arpStep.load(); const bool ghost = page.value (P::arpGhost) > .01f;
        g.setColour (theme::iron); g.drawEllipse (c.x - R, c.y - R, 2 * R, 2 * R, 1.5f); juce::Path poly; bool first = true;
        for (int i = 0; i < n; ++i) if (Arpeggiator::euclid (i, k, n, rot)) { const float a = juce::MathConstants<float>::twoPi * (float) i / (float) n; const juce::Point<float> p (c.x + R * std::sin (a), c.y - R * std::cos (a)); if (first) poly.startNewSubPath (p); else poly.lineTo (p); first = false; }
        if (! first) { poly.closeSubPath(); g.setColour (theme::perf.withAlpha (.22f)); g.fillPath (poly); g.setColour (theme::perf); g.strokePath (poly, juce::PathStrokeType (1.4f)); }
        for (int i = 0; i < n; ++i) { const float a = juce::MathConstants<float>::twoPi * (float) i / (float) n, d = i == now ? 9.0f : 6.0f; const juce::Point<float> p (c.x + R * std::sin (a), c.y - R * std::cos (a)); const bool on = Arpeggiator::euclid (i, k, n, rot); g.setColour (i == now ? theme::candle : on ? theme::perf.brighter (.5f) : ghost ? theme::leather.brighter (.3f) : theme::night); g.fillEllipse (p.x - d, p.y - d, 2 * d, 2 * d); g.setColour (theme::ironHi); g.drawEllipse (p.x - d, p.y - d, 2 * d, 2 * d, 1.2f); }
    }
};

struct SequencerView final : Page
{
    explicit SequencerView (GuiContext& c) : Page (c)
    {
        using namespace aerona::P; using V = std::vector<Section::Item>; rose = &put<RoseWindow>(); lanes = &put<StepLanes>();
        s[0] = &put<Section> ("Sequencer", theme::morph, 4, V { { seqOut, "Target" }, { seqDir, "Direction" }, { seqRate, "Rate" }, { seqLen, "Steps" }, { swing, "Swing" } }, seqOn);
        s[1] = &put<Section> ("Arpeggiator", theme::perf, 8, V { { arpMode, "Mode" }, { arpRate, "Rate" }, { arpOct, "Octaves" }, { arpGate, "Gate" }, { arpLatch, "Latch" }, { arpPulses, "Pulses" }, { arpLength, "Cycle" }, { arpRotate, "Rotate" }, { arpChance, "Chance" }, { arpRatchet, "Ratchet" }, { arpMutate, "Mutate" }, { arpAccent, "Accent" }, { arpGhost, "Ghosts" }, { arpStroke, "Strokes" } }, arpOn); s[2] = &put<Section> ("Clock", theme::silver, 2, V { { aerona::P::clock, "Source" }, { bpm, "Tempo", 2 } }); auto w = std::make_unique<RhythmWheel> (*this); wheel = w.get(); addAndMakeVisible (*w); owned.push_back (std::move (w));
    }
    void resized() override { rose->setBounds (14, 4, 440, 440); lanes->setBounds (462, 4, 674, 440); s[0]->setBounds (14, 452, 268, 200); s[1]->setBounds (290, 452, 520, 200); wheel->setBounds (818, 452, 200, 200); s[2]->setBounds (1026, 452, 110, 200); }
    void tick() override { rose->tick(); lanes->tick(); wheel->repaint(); }
    RoseWindow* rose; StepLanes* lanes; RhythmWheel* wheel; Section* s[3];
};
