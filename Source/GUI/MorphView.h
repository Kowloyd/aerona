#pragma once
#include "Components/Controls.h"

/** Two panes of glass meeting at the live morph position. Drag to move. */
struct MorphGlass final : juce::Component
{
    explicit MorphGlass (Page& p) : page (p) { setTitle ("Morph position"); setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); }
    Page& page; float shown = .5f;
    void tick() { shown += (page.ctx.proc.engine.telemetry.morph.load() - shown) * .4f; repaint(); }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2); const float w = b.getWidth() / 5; const auto& names = aerona::ParameterManager::defs()[aerona::P::moA].choices; const float x = b.getX() + b.getWidth() * (1 - shown);
        for (int i = 0; i < 5; ++i)
        {
            const auto r = juce::Rectangle<float> (b.getX() + w * (float) i, b.getY() + (float) std::abs (i - 2) * 11, w, b.getHeight() - (float) std::abs (i - 2) * 11).reduced (3, 0); const auto p = theme::arch (r); juce::Graphics::ScopedSaveState s (g); g.reduceClipRegion (p);
            g.setGradientFill ({ theme::morph.brighter (.2f), 0, b.getY(), theme::morph.darker (.9f), 0, b.getBottom(), false }); g.fillRect (r.withRight (juce::jmax (r.getX(), juce::jmin (r.getRight(), x)))); g.setGradientFill ({ theme::air.brighter (.2f), 0, b.getY(), theme::air.darker (.9f), 0, b.getBottom(), false }); g.fillRect (r.withLeft (juce::jmin (r.getRight(), juce::jmax (r.getX(), x)))); g.setColour (theme::candle); g.drawLine (x, b.getY(), x, b.getBottom(), 3); g.setColour (juce::Colours::black.withAlpha (.8f)); g.strokePath (p, juce::PathStrokeType (4)); g.setColour (theme::ironHi); g.strokePath (p, juce::PathStrokeType (1.6f));
        }
        g.setFont (theme::gothic (27)); g.setColour (theme::bone); auto t = b.toNearestInt().reduced (16, 10).removeFromBottom (30); g.drawText (juce::String (names[(size_t) page.value (aerona::P::moA)]), t, juce::Justification::left); g.drawText (juce::String (names[(size_t) page.value (aerona::P::moB)]), t, juce::Justification::right);
    }
    juce::RangedAudioParameter& par() { return page.ctx.proc.param (aerona::P::moPos); }
    void mouseDown (const juce::MouseEvent& e) override { par().beginChangeGesture(); mouseDrag (e); }
    void mouseDrag (const juce::MouseEvent& e) override { par().setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, 1 - e.position.x / (float) getWidth())); page.ctx.status ("Morph Position   " + par().getCurrentValueAsText()); }
    void mouseUp (const juce::MouseEvent&) override { par().endChangeGesture(); }
};

struct MorphView final : Page
{
    explicit MorphView (GuiContext& c) : Page (c)
    {
        using namespace aerona::P; const auto M = theme::morph; using V = std::vector<Section::Item>; auto gl = std::make_unique<MorphGlass> (*this); glass = gl.get(); addAndMakeVisible (*gl); owned.push_back (std::move (gl));
        s[0] = &put<Section> ("Morph Engine", M, 6, V { { moSource, "Source" }, { moA, "Slot A" }, { moB, "Slot B" }, { moPos, "Position" }, { moRate, "Rate" }, { moCurve, "Curve" }, { moDepth, "Depth" }, { moRand, "Random" }, { morphMix, "Mix" }, { moModSrc, "Mod Source", 3 }, { moMod, "Mod Amount", 2 } }, morphOn);
        s[1] = &put<Section> ("Granular", M, 5, V { { grSize, "Size" }, { grDens, "Density" }, { grPos, "Position" }, { grScat, "Scatter" }, { grPitch, "Pitch" }, { grRand, "Pitch Rand" }, { grFeed, "Feedback" }, { grSpread, "Spread" }, { grWin, "Window" } }, grOn);
        s[2] = &put<Section> ("Spectral", M, 4, V { { spShift, "Harm Shift" }, { spFreq, "Freq Shift" }, { spBlur, "Blur" }, { spMotion, "Motion" }, { spReso, "Partial Res" }, { spDens, "Density" }, { spFreeze, "Freeze" } }, spOn);
        s[4] = &put<Section> ("Routing", theme::silver, 4, V { { routing, "Mode", 4 }, { hybReedAir, "Reed > Air" }, { hybReedMorph, "Reed > Mor" }, { hybAirMorph, "Air > Mor" }, { morphMix, "Morph Mix" } });
        s[3] = &put<Section> ("Procedural Generators", M, 8, V { { pgMetal, "Metallic" }, { pgIrreg, "Irregular" }, { pgReso, "Resonance" }, { pgOrganic, "Organic" }, { pgReed, "Synth Reed" }, { pgNonlin, "Nonlinear" }, { pgChar, "Character" }, { pgMotion, "Motion" } });
    }
    void resized() override { glass->setBounds (14, 4, 506, 274); s[0]->setBounds (528, 4, 608, 274); s[1]->setBounds (14, 286, 560, 218); s[2]->setBounds (582, 286, 554, 218); s[3]->setBounds (14, 512, 740, 140); s[4]->setBounds (762, 484, 374, 168); s[2]->setBounds (582, 286, 554, 190); s[1]->setBounds (14, 286, 560, 218); }
    void tick() override { glass->tick(); }
    MorphGlass* glass; Section* s[5];
};
