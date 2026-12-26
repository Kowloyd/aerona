#pragma once
#include "Components/Controls.h"

/** The pallet board seen from inside: 48 leather valves that lift when their reeds are sounding. */
struct PalletBoard final : juce::Component
{
    explicit PalletBoard (GuiContext& c) : ctx (c) { setInterceptsMouseClicks (false, false); }
    GuiContext& ctx; std::array<float, 48> lift {};
    void tick() { const std::uint64_t lo = ctx.proc.engine.telemetry.keysLow.load(), hi = ctx.proc.engine.telemetry.keysHigh.load(); for (int i = 0; i < 48; ++i) { bool on = false; for (int n = (i + 36) % 48; n < 128; n += 48) on = on || (((n < 64 ? lo : hi) >> (n & 63)) & 1); auto& l = lift[(size_t) i]; l += ((on ? 1.0f : 0.0f) - l) * (on ? .6f : .35f); } repaint(); }
    void paint (juce::Graphics& g) override
    {
        theme::drawTablet (g, getLocalBounds().toFloat(), theme::perf); const auto b = getLocalBounds().toFloat().reduced (18, 14); const float w = b.getWidth() / 24, h = b.getHeight() / 2, mid = b.getCentreY();
        g.setColour (juce::Colours::black.withAlpha (.6f)); g.fillRect (b.getX(), mid - 4, b.getWidth(), 8.0f); g.setColour (theme::ironHi); g.fillRect (b.getX(), mid - 2, b.getWidth(), 3.0f);
        for (int i = 0; i < 48; ++i)
        {
            const bool up = i < 24; const float x = b.getX() + w * (float) (i % 24), l = lift[(size_t) i]; const juce::Rectangle<float> hole (x + w * .22f, up ? b.getY() : mid + 12, w * .56f, h - 14); juce::Path p = theme::arch (hole, w * .5f); if (! up) p.applyTransform (juce::AffineTransform::verticalFlip (hole.getY() * 2 + hole.getHeight()));
            g.setColour (theme::night); g.fillPath (p); if (l > .02f) { g.setGradientFill ({ theme::candle.withAlpha (.9f * l), hole.getCentreX(), hole.getCentreY(), theme::reed.withAlpha (.5f * l), hole.getX(), up ? hole.getBottom() : hole.getY(), true }); g.fillPath (p); }
            g.setColour (theme::ironHi.withAlpha (.8f)); g.strokePath (p, juce::PathStrokeType (1.1f));
            // leather pad slides off the opening, its lever tilts from the rail
            const float off = (up ? -1.0f : 1.0f) * l * h * .34f, py = (up ? hole.getY() + hole.getHeight() * .52f : hole.getY() + hole.getHeight() * .48f) + off; const juce::Rectangle<float> pad (hole.getX() - 2, py - h * .15f, hole.getWidth() + 4, h * .30f); g.setColour (juce::Colour (0xff3b2b2e).brighter (.25f * l)); g.fillRoundedRectangle (pad, 3); g.setColour (theme::leather.brighter (.2f)); g.drawRoundedRectangle (pad, 3, 1); g.setColour (theme::silver); g.drawLine (hole.getCentreX(), pad.getCentreY(), hole.getCentreX() + l * 3, mid, 1.8f); g.fillEllipse (hole.getCentreX() - 2.5f + l * 3, mid - 3, 5, 5);
        }
    }
};

struct MechanicsView final : Page
{
    explicit MechanicsView (GuiContext& c) : Page (c)
    {
        using namespace aerona::P; using V = std::vector<Section::Item>; const auto G = theme::perf; board = &put<PalletBoard>();
        s[0] = &put<Section> ("Keys & Pallets", G, 3, V { { meKey, "Keys" }, { meButton, "Buttons" }, { mePerc, "Box Knock" }, { meValve, "Valve Pop" }, { mePad, "Pallet Slap" }, { meReed, "Reed Tick" } }, meOn);
        s[1] = &put<Section> ("Bellows & Case", theme::reed, 4, V { meCreak, { meBellows, "Folds" }, { meCorner, "Corners" }, { meGasp, "Gasp" }, meRattle, { meLeak, "Leakage" }, { meStop, "Register" }, { meBody, "Resonance" } });
        s[2] = &put<Section> ("Voice of the Mechanism", theme::candle, 5, V { { meLevel, "Level" }, { meTone, "Pitch" }, { meTrack, "Key Track" }, { meChar, "Character" }, { meRand, "Random" }, { meDens, "Density" }, { mePan, "Position" }, { meSend, "Send" }, { meOut, "Output" } });
        s[3] = &put<Section> ("Granulate the Mechanism", theme::morph, 4, V { { moSource, "Source" }, { moPos, "Position" }, { morphVol, "Volume" }, { grSize, "Size" }, { grDens, "Density" }, { grScat, "Scatter" }, { grPitch, "Pitch" } }, morphOn);
        for (auto* x : s) x->cellHeight = 92;
    }
    void resized() override { board->setBounds (14, 4, 1122, 196); s[0]->setBounds (14, 208, 440, 218); s[1]->setBounds (462, 208, 674, 218); s[2]->setBounds (14, 434, 620, 218); s[3]->setBounds (642, 434, 494, 218); }
    void tick() override { board->tick(); }
    PalletBoard* board; Section* s[4];
};
