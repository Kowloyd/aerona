#pragma once
#include "Components/Displays.h"

/** Twelve slots: source, amount, destination, polarity. */
struct MatrixView final : juce::Component
{
    struct Amount final : juce::Slider, ParamUi
    {
        Amount (GuiContext& c, int i) : ParamUi { c, i } { setSliderStyle (juce::Slider::LinearBar); setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0); at = std::make_unique<juce::SliderParameterAttachment> (par(), *this); setDoubleClickReturnValue (true, 0); }
        void paint (juce::Graphics& g) override { const auto r = getLocalBounds().toFloat().reduced (1, 3); g.setColour (theme::night); g.fillRoundedRectangle (r, 2); const float z = r.getCentreX(), x = z + r.getWidth() * .5f * (float) getValue(); g.setColour (getValue() >= 0 ? theme::perf : theme::reed); g.fillRect (juce::jmin (z, x), r.getY(), std::abs (x - z), r.getHeight()); g.setColour (isMouseOver() ? theme::candle : theme::iron); g.drawRoundedRectangle (r, 2, 1); g.setFont (theme::body (17)); g.setColour (theme::bone); g.drawText (par().getCurrentValueAsText(), r, juce::Justification::centred); }
        void mouseEnter (const juce::MouseEvent&) override { hover (true); repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hover (false); repaint(); }
        std::unique_ptr<juce::SliderParameterAttachment> at;
    };
    explicit MatrixView (GuiContext& c) { using namespace aerona; for (int i = 0; i < 12; ++i) { Row r { std::make_unique<Choice> (c, P::slotP (i, 0), "-"), std::make_unique<Amount> (c, P::slotP (i, 2)), std::make_unique<Choice> (c, P::slotP (i, 1), "-"), std::make_unique<Lamp> (c, P::slotP (i, 3), theme::air, "+/-", true) }; addAndMakeVisible (*r.src); addAndMakeVisible (*r.amt); addAndMakeVisible (*r.dst); addAndMakeVisible (*r.bi); rows.push_back (std::move (r)); } }
    void paint (juce::Graphics& g) override { theme::drawTablet (g, getLocalBounds().toFloat(), theme::perf); g.setFont (theme::gothic (25)); g.setColour (theme::bone); g.drawText ("Modulation Matrix", 14, 5, 300, 26, juce::Justification::left); g.setFont (theme::body (18)); g.setColour (theme::silver); for (int i = 0; i < 12; ++i) g.drawText (juce::String (i + 1), cell (i).removeFromLeft (20), juce::Justification::centred); }
    juce::Rectangle<int> cell (int i) const { const int w = (getWidth() - 32) / 2, h = (getHeight() - 44) / 6; return { 12 + (i / 6) * (w + 8), 36 + (i % 6) * h, w, h }; }
    void resized() override { for (int i = 0; i < 12; ++i) { auto r = cell (i); r = r.withSizeKeepingCentre (r.getWidth(), 34); r.removeFromLeft (24); auto& q = rows[(size_t) i]; q.bi->setBounds (r.removeFromRight (52)); r.removeFromRight (6); const int w = (r.getWidth() - 12) / 10; q.src->setBounds (r.removeFromLeft (w * 4)); r.removeFromLeft (6); q.dst->setBounds (r.removeFromRight (w * 4)); r.removeFromRight (6); q.amt->setBounds (r); } }
    struct Row { std::unique_ptr<Choice> src; std::unique_ptr<Amount> amt; std::unique_ptr<Choice> dst; std::unique_ptr<Lamp> bi; }; std::vector<Row> rows;
};

struct ModulationView final : Page
{
    explicit ModulationView (GuiContext& c) : Page (c)
    {
        using namespace aerona::P; using V = std::vector<Section::Item>; auto lfo = [&] (const char* n, int b) { return &put<Section> (n, theme::air, 6, V { { b, "Wave" }, { b + 3, "Division" }, { b + 2, "Sync", 2 }, { b + 1, "Rate", 2 }, { b + 4, "Depth", 2 }, { b + 5, "Phase", 2 } }); };
        s[0] = lfo ("LFO 1", lf1Wave); s[1] = lfo ("LFO 2", lf2Wave); auto env = [&] (const char* n, int b) { return &put<Section> (n, theme::perf, 4, V { { b, "Attack" }, { b + 1, "Decay" }, { b + 2, "Sustain" }, { b + 3, "Release" } }); }; s[2] = env ("Envelope 1  Amplitude", e1A); s[3] = env ("Envelope 2  Modulation", e2A); m = &put<MatrixView>();
        auto& t = c.proc.engine.telemetry; l[0] = new LfoView (*this, lf1Wave, t.lfo1, theme::air); l[1] = new LfoView (*this, lf2Wave, t.lfo2, theme::air); e[0] = new EnvelopeView (*this, e1A, theme::perf); e[1] = new EnvelopeView (*this, e2A, theme::perf); for (juce::Component* x : { (juce::Component*) l[0], (juce::Component*) l[1], (juce::Component*) e[0], (juce::Component*) e[1] }) { addAndMakeVisible (x); owned.emplace_back (x); }
    }
    void resized() override { const int w = 274; for (int i = 0; i < 4; ++i) { const int x = 14 + i * (w + 9); s[i]->setBounds (x, 72, w, i < 2 ? 212 : 212); (i < 2 ? (juce::Component*) l[i] : e[i - 2])->setBounds (x, 4, w, 62); } m->setBounds (14, 292, 1122, 360); }
    void tick() override { for (auto* x : l) x->repaint(); if (++frame % 3 == 0) for (auto* x : e) x->repaint(); }
    Section* s[4]; MatrixView* m; LfoView* l[2]; EnvelopeView* e[2]; int frame = 0;
};
