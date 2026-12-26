#pragma once
#include "Controls.h"

struct Meter final : juce::Component
{
    explicit Meter (GuiContext& c, std::atomic<float>& a, std::atomic<float>* b, juce::Colour col) : l (a), r (b), colour (col) { juce::ignoreUnused (c); setInterceptsMouseClicks (false, false); }
    std::atomic<float>& l; std::atomic<float>* r; juce::Colour colour;
    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat(); const int n = r ? 2 : 1; const float w = (b.getWidth() - (n - 1) * 3) / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const juce::Rectangle<float> q (b.getX() + (float) i * (w + 3), b.getY(), w, b.getHeight()); const auto p = theme::arch (q); g.setColour (theme::night); g.fillPath (p);
            const float db = juce::Decibels::gainToDecibels ((i ? r : &l)->load(), -60.0f), v = juce::jlimit (0.0f, 1.0f, (db + 48) / 48);
            { juce::Graphics::ScopedSaveState s (g); g.reduceClipRegion (p); g.setGradientFill ({ colour, 0, q.getBottom(), theme::candle, 0, q.getY() + 6, false }); g.fillRect (q.withTrimmedTop (q.getHeight() * (1 - v))); }
            g.setColour (theme::iron); g.strokePath (p, juce::PathStrokeType (1));
        }
    }
};

/** One period of the reed's slot flow and its first partials, computed from the same equations as the engine. */
struct ReedScope final : juce::Component
{
    explicit ReedScope (Page& p) : page (p) { setInterceptsMouseClicks (false, false); }
    Page& page;
    void paint (juce::Graphics& g) override
    {
        using namespace aerona; theme::drawTablet (g, getLocalBounds().toFloat(), theme::reed);
        ReedHarmonics h { page.value (P::rdRich), page.value (P::rdBalance), page.value (P::rdOddEven), page.value (P::rdUpper), 0, 0 }; const auto s = h.shape (0); const float a = std::sqrt (juce::jmax (0.0f, page.value (P::blPressure) - .035f)) * 1.02f;
        std::array<float, 256> y; for (size_t i = 0; i < 256; ++i) { const float t = kTwoPi * (float) i / 256, S = std::sin (t), C = std::cos (t), u = a * S + s.bias, v = s.bias - a * S, gp = u / std::sqrt (u * u + s.soft * s.soft), gm = v / std::sqrt (v * v + s.soft * s.soft); y[i] = a * C * (.5f * s.odd * (gp + gm) + .5f * s.even * (gp - gm) + s.fund); }
        auto r = getLocalBounds().toFloat().reduced (14, 10); g.setFont (theme::gothic (25)); g.setColour (theme::bone); g.drawText ("Reed Flow", r.removeFromTop (24), juce::Justification::left);
        auto bars = r.removeFromRight (r.getWidth() * .46f).reduced (6, 4); r.reduce (0, 4);
        juce::Path p; for (size_t i = 0; i < 256; ++i) { const juce::Point<float> q (r.getX() + r.getWidth() * (float) i / 255, r.getCentreY() - y[i] * r.getHeight() * .30f); if (i) p.lineTo (q); else p.startNewSubPath (q); }
        g.setColour (theme::iron); g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight()); g.setColour (theme::reed.brighter (.4f)); g.strokePath (p, juce::PathStrokeType (2));
        const float bw = bars.getWidth() / 20; for (int k = 1; k <= 20; ++k) { float x = 0, z = 0; for (size_t i = 0; i < 256; ++i) { const float t = kTwoPi * (float) (k * (int) i % 256) / 256; x += y[i] * std::cos (t); z += y[i] * std::sin (t); } const float db = juce::Decibels::gainToDecibels (std::sqrt (x * x + z * z) / 128, -54.0f), v = juce::jlimit (.02f, 1.0f, (db + 54) / 54); const juce::Rectangle<float> q (bars.getX() + bw * (float) (k - 1) + 1, bars.getBottom() - bars.getHeight() * v, bw - 2, bars.getHeight() * v); g.setColour ((k & 1) ? theme::reed.brighter (.25f) : theme::candle.withMultipliedBrightness (.75f)); g.fillPath (theme::arch (q, juce::jmin (q.getHeight(), bw))); }
    }
};

struct EnvelopeView final : juce::Component
{
    EnvelopeView (Page& p, int firstId, juce::Colour c) : page (p), id (firstId), col (c) { setInterceptsMouseClicks (false, false); }
    Page& page; int id; juce::Colour col;
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat(); g.setColour (theme::night.withAlpha (.8f)); g.fillRoundedRectangle (b, 3); const auto r = b.reduced (8, 7);
        auto w = [] (float s) { return std::pow (s, .4f); }; const float a = w (page.value (id)), d = w (page.value (id + 1)), s = page.value (id + 2), q = w (page.value (id + 3)), tot = a + d + q + 1.0f; auto X = [&] (float t) { return r.getX() + r.getWidth() * t / tot; }; auto Y = [&] (float v) { return r.getBottom() - r.getHeight() * v; };
        juce::Path p; p.startNewSubPath (X (0), Y (0)); p.quadraticTo (X (a * .4f), Y (.85f), X (a), Y (1)); p.quadraticTo (X (a + d * .3f), Y (s + (1 - s) * .15f), X (a + d), Y (s)); p.lineTo (X (a + d + 1), Y (s)); p.quadraticTo (X (a + d + 1 + q * .3f), Y (s * .15f), X (tot), Y (0)); auto f = p; f.closeSubPath(); g.setColour (col.withAlpha (.28f)); g.fillPath (f); g.setColour (col.brighter (.4f)); g.strokePath (p, juce::PathStrokeType (1.8f));
    }
};

struct LfoView final : juce::Component
{
    LfoView (Page& p, int firstId, std::atomic<float>& v, juce::Colour c) : page (p), id (firstId), live (v), col (c) { setInterceptsMouseClicks (false, false); }
    Page& page; int id; std::atomic<float>& live; juce::Colour col;
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat(); g.setColour (theme::night.withAlpha (.8f)); g.fillRoundedRectangle (b, 3); const auto r = b.reduced (8, 7).withTrimmedRight (14); const int wave = (int) page.value (id);
        aerona::LFO l; l.prepare (4); juce::Path p; for (int i = 0; i < 160; ++i) { const float v = l.tick (wave, 1, -1, 1, page.value (id + 5), 2.0f / 160) ; const juce::Point<float> q (r.getX() + r.getWidth() * (float) i / 159, r.getCentreY() - v * r.getHeight() * .46f * page.value (id + 4)); if (i) p.lineTo (q); else p.startNewSubPath (q); }
        g.setColour (col.brighter (.4f)); g.strokePath (p, juce::PathStrokeType (1.8f)); g.setColour (theme::candle); g.fillEllipse (b.getRight() - 15, r.getCentreY() - live.load() * r.getHeight() * .46f - 4, 8, 8);
    }
};
