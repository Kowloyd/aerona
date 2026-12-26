#pragma once
#include "Controls.h"

/** The sixteen steps as the petals of a rose window: click to light a step, drag outward for velocity. */
class RoseWindow final : public juce::Component
{
public:
    explicit RoseWindow (GuiContext& c) : ctx (c) { setTitle ("Sequencer steps"); }
    void tick() { repaint(); }
    void paint (juce::Graphics& g) override
    {
        theme::drawTablet (g, getLocalBounds().toFloat(), theme::morph); const auto c = getLocalBounds().toFloat().getCentre(); const float R = radius(); const int now = ctx.proc.engine.telemetry.step.load(), len = (int) std::lround (val (aerona::P::seqLen));
        g.setColour (theme::night); g.fillEllipse (c.x - R, c.y - R, R * 2, R * 2); static const juce::Colour glass[4] = { theme::reed, theme::air, theme::morph, juce::Colour (0xffb07a2c) };
        for (int i = 0; i < 16; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / 16; const bool on = val (aerona::P::stepP (i, aerona::P::StOn)) > .5f, used = i < len; const float v = val (aerona::P::stepP (i, aerona::P::StVel));
            const auto rot = juce::AffineTransform::rotation (a).translated (c.x, c.y); const auto pane = petal (R * .30f, R * .93f), lit = petal (R * .30f, R * (.38f + .55f * v));
            g.setColour (theme::stone.withAlpha (used ? 1.0f : .4f)); g.fillPath (pane, rot);
            if (on && used) { const auto k = glass[i % 4]; if (i == now) { g.setColour (theme::candle.withAlpha (.35f)); g.fillPath (petal (R * .27f, R * .99f), rot); } g.setGradientFill ({ i == now ? theme::candle.brighter (.6f) : k.brighter (.35f), c.x, c.y, i == now ? theme::candle : k.darker (.25f), c.x + R, c.y, true }); g.fillPath (lit, rot); }
            g.setColour (i == now ? theme::candle : i == hover ? theme::bone : theme::ironHi.withAlpha (used ? 1.0f : .4f)); g.strokePath (pane, juce::PathStrokeType (i == now || i == hover ? 2.0f : 1.3f), rot);
            const float t = a; g.setFont (theme::body (17)); g.setColour (used ? theme::silver : theme::iron); const float q = R * 1.07f; g.drawText (juce::String (i + 1), juce::Rectangle<float> (c.x + q * std::sin (t) - 12, c.y - q * std::cos (t) - 9, 24, 18), juce::Justification::centred);
        }
        g.setColour (theme::ironHi); g.drawEllipse (c.x - R, c.y - R, R * 2, R * 2, 2.5f); const float r = R * .24f; g.setColour (theme::stone); g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2); g.setColour (theme::ironHi); g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 1.6f);
        const int s = hover >= 0 ? hover : now; if (s >= 0) { const int p = (int) std::lround (val (aerona::P::stepP (s, aerona::P::StPitch))); g.setFont (theme::gothic (r * .85f)); g.setColour (theme::bone); g.drawText ((p > 0 ? "+" : "") + juce::String (p), juce::Rectangle<float> (c.x - r, c.y - r, r * 2, r * 2), juce::Justification::centred); }
    }
    void mouseMove (const juce::MouseEvent& e) override { const int h = hit (e.position); if (h != hover) { hover = h; ctx.status (h < 0 ? juce::String() : "Step " + juce::String (h + 1) + "   click to switch, drag outward for velocity"); repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; ctx.status ({}); }
    void mouseDown (const juce::MouseEvent& e) override { grabbed = hit (e.position); moved = false; if (grabbed >= 0) vel().beginChangeGesture(); }
    void mouseDrag (const juce::MouseEvent& e) override { if (grabbed < 0 || e.getDistanceFromDragStart() < 4) return; moved = true; const float R = radius(), d = e.position.getDistanceFrom (getLocalBounds().toFloat().getCentre()); vel().setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (d / R - .38f) / .55f)); }
    void mouseUp (const juce::MouseEvent&) override { if (grabbed < 0) return; vel().endChangeGesture(); if (! moved) { auto& p = ctx.proc.param (aerona::P::stepP (grabbed, aerona::P::StOn)); p.beginChangeGesture(); p.setValueNotifyingHost (p.getValue() > .5f ? 0.0f : 1.0f); p.endChangeGesture(); } grabbed = -1; }
private:
    juce::RangedAudioParameter& vel() { return ctx.proc.param (aerona::P::stepP (grabbed, aerona::P::StVel)); }
    float val (int id) const { auto& p = ctx.proc.param (id); return p.convertFrom0to1 (p.getValue()); }
    float radius() const { return (float) juce::jmin (getWidth(), getHeight()) * .5f - 34; }
    int hit (juce::Point<float> p) const { const auto d = p - getLocalBounds().toFloat().getCentre(); const float r = d.getDistanceFromOrigin(), R = radius(); if (r < R * .27f || r > R * 1.02f) return -1; float a = std::atan2 (d.x, -d.y); if (a < 0) a += juce::MathConstants<float>::twoPi; return ((int) std::lround (a / juce::MathConstants<float>::twoPi * 16)) % 16; }
    static juce::Path petal (float r0, float r1) { const float w = std::tan (juce::MathConstants<float>::pi / 16) * .92f; const float s = r1 - (r1 - r0) * .30f; juce::Path p; p.startNewSubPath (0, -r0 * .94f); p.lineTo (r0 * w, -r0); p.lineTo (s * w, -s); p.quadraticTo (s * w * .92f, -(s + r1) * .52f, 0, -r1); p.quadraticTo (-s * w * .92f, -(s + r1) * .52f, -s * w, -s); p.lineTo (-r0 * w, -r0); p.closeSubPath(); return p; }
    GuiContext& ctx; int hover = -1, grabbed = -1; bool moved = false;
};

/** Per-step lanes; drag across to draw. */
class StepLanes final : public juce::Component
{
public:
    explicit StepLanes (GuiContext& c) : ctx (c) { setTitle ("Step lanes"); }
    void tick() { repaint(); }
    void paint (juce::Graphics& g) override
    {
        theme::drawTablet (g, getLocalBounds().toFloat(), theme::morph); const int now = ctx.proc.engine.telemetry.step.load();
        for (int l = 0; l < 6; ++l)
        {
            const auto r = lane (l); g.setFont (theme::body (18)); g.setColour (theme::silver.brighter (.15f)); g.drawText (names[l], 14, (int) r.getY(), 84, (int) r.getHeight(), juce::Justification::centredLeft); const float w = r.getWidth() / 16;
            for (int i = 0; i < 16; ++i)
            {
                const juce::Rectangle<float> q (r.getX() + w * (float) i + 1.5f, r.getY(), w - 3, r.getHeight()); auto& p = ctx.proc.param (id (l, i)); const float v = p.getValue(); g.setColour (theme::night.withAlpha (.85f)); g.fillRect (q); if (i == now) { g.setColour (theme::candle.withAlpha (.16f)); g.fillRect (q); }
                const bool on = ctx.proc.param (aerona::P::stepP (i, aerona::P::StOn)).getValue() > .5f; g.setColour ((i == now && on ? theme::candle : cols[l]).withAlpha (on ? .95f : .3f)); const bool bi = field[l] == aerona::P::StPitch;
                if (bi) { const float z = q.getCentreY(), y = q.getBottom() - q.getHeight() * v; g.fillRect (q.getX(), juce::jmin (z, y), q.getWidth(), juce::jmax (1.5f, std::abs (y - z))); } else g.fillRect (q.withTrimmedTop (q.getHeight() * (1 - v)));
                if (bi || field[l] == aerona::P::StRatchet) { g.setColour (theme::bone); g.setFont (theme::body (16)); g.drawText (juce::String ((int) std::lround (p.convertFrom0to1 (v))), q, juce::Justification::centred); }
            }
        }
    }
    void mouseDown (const juce::MouseEvent& e) override { active = -1; for (int l = 0; l < 6; ++l) if (lane (l).contains (e.position)) active = l; set (e); }
    void mouseDrag (const juce::MouseEvent& e) override { set (e); }
    void mouseEnter (const juce::MouseEvent&) override { ctx.status ("Steps   drag across a lane to draw"); }
    void mouseExit (const juce::MouseEvent&) override  { ctx.status ({}); }
private:
    static constexpr const char* names[6] = { "Velocity", "Gate", "Pitch", "Probability", "Ratchet", "Modulation" };
    static constexpr int field[6] = { aerona::P::StVel, aerona::P::StGate, aerona::P::StPitch, aerona::P::StProb, aerona::P::StRatchet, aerona::P::StMod };
    const juce::Colour cols[6] = { theme::reed.brighter (.15f), theme::air, theme::morph, theme::perf, juce::Colour (0xffb07a2c), theme::air.interpolatedWith (theme::morph, .5f) };
    int id (int l, int s) const { return aerona::P::stepP (s, field[l]); }
    juce::Rectangle<float> lane (int l) const { const float h = ((float) getHeight() - 22) / 6; return { 100, 11 + h * (float) l + 3, (float) getWidth() - 114, h - 6 }; }
    void set (const juce::MouseEvent& e) { if (active < 0) return; const auto r = lane (active); const int s = juce::jlimit (0, 15, (int) ((e.position.x - r.getX()) / r.getWidth() * 16)); auto& p = ctx.proc.param (id (active, s)); p.beginChangeGesture(); p.setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight())); p.endChangeGesture(); ctx.status ("Step " + juce::String (s + 1) + " " + names[active] + "   " + p.getCurrentValueAsText()); }
    GuiContext& ctx; int active = -1;
};
