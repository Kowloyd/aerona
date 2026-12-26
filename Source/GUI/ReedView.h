#pragma once
#include "Components/Displays.h"

/** Drawstops for the eight registers, as on an organ console. */
struct Drawstops final : juce::Component
{
    explicit Drawstops (GuiContext& c) : ctx (c) { setTitle ("Registers"); }
    GuiContext& ctx; int hover = -1;
    int current() const { auto& p = ctx.proc.param (aerona::P::reg); return (int) std::lround (p.convertFrom0to1 (p.getValue())); }
    juce::Rectangle<float> stop (int i) const { const float w = (float) (getWidth() - 20) / 8; return juce::Rectangle<float> (10 + w * (float) i, 6, w, (float) getHeight() - 12).reduced (5, 0); }
    void paint (juce::Graphics& g) override
    {
        theme::drawTablet (g, getLocalBounds().toFloat(), theme::reed); const auto& names = aerona::ParameterManager::defs()[aerona::P::reg].choices;
        for (int i = 0; i < 8; ++i)
        {
            const auto r = stop (i); const bool on = i == current(); const float d = juce::jmin (r.getWidth(), r.getHeight()) - (on ? 0.0f : 8.0f); const auto k = r.withSizeKeepingCentre (d, d); g.setColour (juce::Colours::black.withAlpha (.6f)); g.fillEllipse (k.translated (0, on ? 4.0f : 2.0f));
            g.setGradientFill ({ on ? theme::bone : juce::Colour (0xff4a4455), k.getX(), k.getY(), on ? juce::Colour (0xffa99b84) : juce::Colour (0xff17141c), k.getRight(), k.getBottom(), false }); g.fillEllipse (k); g.setColour (on ? theme::reed : i == hover ? theme::candle : theme::ironHi); g.drawEllipse (k.reduced (3), on ? 2.4f : 1.2f);
            g.setColour (on ? theme::night : theme::bone); g.setFont (theme::bold (19)); g.drawFittedText (juce::String (names[(size_t) i]).replaceFirstOccurrenceOf (" ", "\n"), k.reduced (d * .13f).toNearestInt(), juce::Justification::centred, 3, .7f);
        }
    }
    void mouseMove (const juce::MouseEvent& e) override { hover = -1; for (int i = 0; i < 8; ++i) if (stop (i).contains (e.position)) hover = i; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override { for (int i = 0; i < 8; ++i) if (stop (i).contains (e.position)) { auto& p = ctx.proc.param (aerona::P::reg); p.beginChangeGesture(); p.setValueNotifyingHost (p.convertTo0to1 ((float) i)); p.endChangeGesture(); } }
};

struct ReedView final : Page
{
    explicit ReedView (GuiContext& c) : Page (c)
    {
        using namespace aerona::P; stops = &put<Drawstops>(); ranks = &put<Section> ("Ranks", theme::reed, 16, std::vector<Section::Item>());
        harm = &put<Section> ("Harmonics", theme::reed, 3, std::vector<Section::Item> { rdRich, rdBalance, rdOddEven, rdUpper, { rdTilt, "Tilt" }, { rdHarmInst, "Instability" } });
        coup = &put<Section> ("Coupling", theme::reed, 3, std::vector<Section::Item> { rdCoupling, { rdCoupFreq, "Frequency" }, rdDetune, { rdPhase, "Phase" }, rdInteract, { rdSpread, "Spread" } });
        chr = &put<Section> ("Character", theme::reed, 4, std::vector<Section::Item> { { rdMech, "Mechanical" }, { rdAge, "Aging" }, rdMetal, { rdPitchVar, "Pitch Var" }, { rdAttIrr, "Attack Irr" }, { rdRelease, "Release" }, { tune, "Fine Tune" }, transpose });
        bodyS = &put<Section> ("Body", theme::air, 4, std::vector<Section::Item> { { bdType, "Body", 4 }, { bdAmt, "Amount" }, { bdSize, "Size" }, { bdMove, "Bellows" }, { rdLife, "Life" } });
        voice = &put<Section> ("Voices", theme::silver, 8, std::vector<Section::Item> { { voiceMode, "Mode" }, { priority, "Priority" }, { glideMode, "Glide" }, { glideTime, "Time" }, { bendRange, "Bend" }, { maxVoices, "Voices" }, { uniVoices, "Unison" }, { uniDetune, "Uni Detune" }, { uniSpread, "Uni Spread" } });
        auto s = std::make_unique<ReedScope> (*this); scope = s.get(); addAndMakeVisible (*s); owned.push_back (std::move (s)); tick();
    }
    void resized() override
    {
        stops->setBounds (14, 4, 1122, 112); ranks->setBounds (14, 124, 1122, 126); harm->setBounds (14, 258, 330, 210); coup->setBounds (352, 258, 330, 210); chr->setBounds (690, 258, 446, 210); scope->setBounds (14, 476, 330, 176); bodyS->setBounds (352, 476, 250, 176); voice->setBounds (610, 476, 526, 176);
    }
    void tick() override
    {
        const int r = stops->current(); if (r != shown) { shown = r; std::vector<Section::Item> it; for (int l = 0; l < 4; ++l) { const auto rank = "Rank " + juce::String (l + 1); it.push_back ({ aerona::P::regP (r, l, 0), rank, 2 }); it.push_back ({ aerona::P::regP (r, l, 1), "Level" }); it.push_back ({ aerona::P::regP (r, l, 2), "Tune" }); } ranks->setItems (std::move (it)); stops->repaint(); }
        if (++frame % 4 == 0) scope->repaint();
    }
    Drawstops* stops; Section *ranks, *harm, *coup, *chr, *voice, *bodyS; ReedScope* scope; int shown = -1, frame = 0;
};
