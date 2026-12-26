#pragma once
#include "Controls.h"

/** The bellows drawn as a fan vault. It opens with the real engine pressure; drag up/down for pressure, sideways for flow. */
class BellowsView final : public juce::Component
{
public:
    explicit BellowsView (GuiContext& c) : ctx (c) { setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor); setTitle ("Bellows"); }
    void tick()
    {
        auto& t = ctx.proc.engine.telemetry; const float set = ctx.proc.param (aerona::P::blPressure).getValue();
        const float target = juce::jmax (t.pressure.load(), 0.62f * set * (t.voices.load() > 0 ? 0.0f : 1.0f));       // at rest, show where the control stands
        shown += (target - shown) * .35f; flow += (t.flow.load() - flow) * .3f; dir = t.direction.load(); live += ((t.voices.load() > 0 ? 1.0f : 0.0f) - live) * .2f; drift += .01f + .05f * flow; repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat(); theme::drawTablet (g, b, theme::reed);
        const auto win = b.reduced (12, 8); const auto frame = theme::arch (win, win.getHeight() * .74f);
        { juce::Graphics::ScopedSaveState s (g); g.reduceClipRegion (frame);
          g.setGradientFill ({ juce::Colour (0xff1b1424), win.getCentreX(), win.getY(), theme::night, win.getCentreX(), win.getBottom(), false }); g.fillRect (win); vault (g, win); }
        g.setColour (juce::Colours::black); g.strokePath (frame, juce::PathStrokeType (5)); g.setColour (theme::ironHi); g.strokePath (frame, juce::PathStrokeType (2));
        g.setColour (theme::iron); g.strokePath (theme::arch (win.reduced (7, 0).withTrimmedTop (9), (win.getHeight() - 9) * .74f), juce::PathStrokeType (1));
        // Readouts sit in the spandrels, outside the glass.
        auto corner = [&] (juce::Rectangle<float> r, juce::Justification j, const juce::String& k, const juce::String& v) { g.setFont (theme::body (17)); g.setColour (theme::silver); g.drawText (k, r.removeFromTop (19), j); g.setFont (theme::gothic (25)); g.setColour (theme::bone); g.drawText (v, r.removeFromTop (26), j); };
        corner (b.reduced (16, 12).removeFromLeft (120), juce::Justification::left, "Pressure", ctx.proc.param (aerona::P::blPressure).getCurrentValueAsText());
        corner (b.reduced (16, 12).removeFromRight (120), juce::Justification::right, "Flow", ctx.proc.param (aerona::P::blFlow).getCurrentValueAsText());
    }
    void mouseDown (const juce::MouseEvent&) override { p0 = ctx.proc.param (aerona::P::blPressure).getValue(); f0 = ctx.proc.param (aerona::P::blFlow).getValue(); for (int i : { aerona::P::blPressure, aerona::P::blFlow }) ctx.proc.param (i).beginChangeGesture(); }
    void mouseDrag (const juce::MouseEvent& e) override { ctx.proc.param (aerona::P::blPressure).setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, p0 - (float) e.getDistanceFromDragStartY() / 260.0f)); ctx.proc.param (aerona::P::blFlow).setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, f0 + (float) e.getDistanceFromDragStartX() / 320.0f)); }
    void mouseUp (const juce::MouseEvent&) override { for (int i : { aerona::P::blPressure, aerona::P::blFlow }) ctx.proc.param (i).endChangeGesture(); }
    void mouseEnter (const juce::MouseEvent&) override { ctx.status ("Bellows   drag up and down for pressure, sideways for flow"); }
    void mouseExit (const juce::MouseEvent&) override  { ctx.status ({}); }
private:
    void vault (juce::Graphics& g, juce::Rectangle<float> w) const
    {
        const juce::Point<float> c (w.getCentreX(), w.getBottom() + 26); const float R = w.getHeight() * 1.0f, r0 = 62; constexpr int N = 15;
        const float half = juce::degreesToRadians (13.0f + 56.0f * juce::jmin (1.15f, shown));
        auto at = [&] (float a, float r) { return juce::Point<float> (c.x + r * std::sin (a), c.y - r * std::cos (a)); };
        const auto silk = theme::leather.interpolatedWith (theme::reed, .25f * live + .35f * juce::jmin (1.0f, shown) * live);
        for (int i = 0; i < N; ++i)
        {
            const float a = -half + 2 * half * (float) i / N, b = -half + 2 * half * (float) (i + 1) / N, m = (a + b) * .5f, tip = R * .97f, valley = R * (.90f - .03f * (float) (i % 2));
            const float lit = .55f + .45f * std::cos (m * 1.15f);
            for (int side = 0; side < 2; ++side)
            {
                const float e = side ? b : a; juce::Path f; f.startNewSubPath (at (e, r0)); f.lineTo (at (e, tip)); f.quadraticTo (at ((e * 2 + m) / 3, valley + (tip - valley) * .15f), at (m, valley)); f.lineTo (at (m, r0 + 5)); f.closeSubPath();
                const auto base = silk.withMultipliedBrightness (lit * (side ? .62f : 1.12f)); g.setGradientFill ({ base.darker (.9f), c.x, c.y - r0, base, c.x, c.y - R * .75f, false }); g.fillPath (f);
            }
            // blind tracery in every fold
            juce::Path t; t.startNewSubPath (at (juce::jmap (.18f, a, b), R * .60f)); t.quadraticTo (at (juce::jmap (.2f, a, b), R * .76f), at (m, R * .845f)); t.quadraticTo (at (juce::jmap (.8f, a, b), R * .76f), at (juce::jmap (.82f, a, b), R * .60f)); g.setColour (theme::candle.withAlpha (.16f + .24f * live * lit)); g.strokePath (t, juce::PathStrokeType (1));
        }
        for (int i = 0; i <= N; ++i)
        {
            const float a = -half + 2 * half * (float) i / N; const bool end = i == 0 || i == N; const juce::Line<float> l (at (a, r0 - 4), at (a, R * .985f));
            g.setColour (juce::Colours::black.withAlpha (.75f)); g.drawLine (l, end ? 10.0f : 3.2f); g.setColour (end ? theme::ironHi : theme::silver.withAlpha (.55f)); g.drawLine (l, end ? 6.0f : 1.1f);
            if (! end && flow * live > .02f) { const float q = std::fmod (drift + (float) (i * 7 % 11) / 11.0f, 1.0f), s = r0 + (R - r0) * (dir >= 0 ? q : 1 - q); g.setColour (theme::air.brighter (.7f).withAlpha (.8f * flow * live * std::sin (q * juce::MathConstants<float>::pi))); g.drawLine (juce::Line<float> (at (a + half / N, s), at (a + half / N, s + 26)), 1.8f); }
        }
        // light behind the springer grows with pressure
        const float gl = live * juce::jmin (1.0f, shown); g.setGradientFill ({ theme::candle.withAlpha (.10f + .60f * gl), c.x, c.y - 40, theme::candle.withAlpha (0.0f), c.x, c.y - 40 - R * (.35f + .25f * gl), true }); g.fillRect (w);
        const auto door = theme::arch ({ c.x - 34, w.getBottom() - 74, 68, 90 }); g.setColour (theme::night); g.fillPath (door); g.setColour (theme::ironHi); g.strokePath (door, juce::PathStrokeType (2));
        const float h = 13 + 27 * gl; juce::Path fl; const float fy = w.getBottom() - 9; fl.startNewSubPath (c.x, fy - h); fl.quadraticTo (c.x + h * .40f, fy - h * .3f, c.x, fy); fl.quadraticTo (c.x - h * .40f, fy - h * .3f, c.x, fy - h); g.setColour (theme::candle.withAlpha (.45f + .55f * live)); g.fillPath (fl); g.setColour (juce::Colours::white.withAlpha (.5f * live)); g.fillPath (fl, juce::AffineTransform::scale (.42f, .5f, c.x, fy));
        for (int s : { -1, 1 }) { juce::Path ar; const float x = c.x + (float) s * 52, y = w.getBottom() - 16; ar.addTriangle (x, y - 6, x, y + 6, x + (float) s * 10, y); g.setColour (((s > 0) == (dir >= 0)) && live > .3f ? theme::candle : theme::iron); g.fillPath (ar); }
    }
    GuiContext& ctx; float shown = .3f, flow = 0, dir = 1, live = 0, drift = 0, p0 = 0, f0 = 0;
};
