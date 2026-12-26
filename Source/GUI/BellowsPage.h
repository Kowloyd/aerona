#pragma once
#include "Components/BellowsView.h"

/** One beat of the ricochet figure: each lancet is a stroke, its height the force, its place the time. */
struct StrokeView final : juce::Component
{
    explicit StrokeView (Page& p) : page (p) { setInterceptsMouseClicks (false, false); }
    Page& page;
    void paint (juce::Graphics& g) override
    {
        using namespace aerona; theme::drawTablet (g, getLocalBounds().toFloat(), theme::reed); const auto r = getLocalBounds().toFloat().reduced (16, 12);
        const int fig = (int) page.value (P::rcMode); const float amt = page.value (P::rcAmt), acc = page.value (P::rcAccent), tight = page.value (P::rcTight); std::vector<std::pair<float, float>> st;       // start, force
        if (fig < 3 || fig == 5) { const int n = fig == 5 ? 4 : fig + 3; for (int k = 0; k < n; ++k) st.push_back ({ (float) k / (float) n, k ? 1 - .55f * acc : 1.0f }); }
        else { const float q = .66f, span = 1 - .0357f; for (int k = 0; k < 8; ++k) { const float t0 = (1 - std::pow (q, (float) k)) / span, t1 = (1 - std::pow (q, (float) k + 1)) / span; st.push_back ({ fig == 3 ? t0 : 1 - t1, std::pow (1 - .22f * acc, (float) k) }); } std::sort (st.begin(), st.end()); }
        for (size_t i = 0; i < st.size(); ++i) { const float end = i + 1 < st.size() ? st[i + 1].first : 1.0f, x = r.getX() + r.getWidth() * st[i].first, w = juce::jmax (4.0f, r.getWidth() * (end - st[i].first) - 5), h = r.getHeight() * st[i].second * (.25f + .75f * amt); const juce::Rectangle<float> q (x, r.getBottom() - h, w, h); const auto a = theme::arch (q, juce::jmin (h, juce::jmin (w * .8f, 34.0f))); const auto col = (i & 1 ? theme::air : theme::reed).withAlpha (.25f + .75f * amt); g.setGradientFill ({ col.brighter (.3f), x, 0, col.withMultipliedAlpha (1 - .8f * tight), x + w, 0, false }); g.fillPath (a); g.setColour (theme::ironHi); g.strokePath (a, juce::PathStrokeType (1.3f)); }
    }
};

struct BellowsPage final : Page
{
    explicit BellowsPage (GuiContext& c) : Page (c)
    {
        using namespace aerona::P; using V = std::vector<Section::Item>; const auto R = theme::reed; view = &put<BellowsView>(); auto st = std::make_unique<StrokeView> (*this); stroke = st.get(); addAndMakeVisible (*st); owned.push_back (std::move (st));
        s[0] = &put<Section> ("Ricochet & Shake", R, 6, V { { rcMode, "Figure" }, { rcDiv, "Beat" }, { rcAmt, "Ricochet" }, { rcKnock, "Knock" }, { rcTight, "Tightness" }, { rcAccent, "First Stroke" }, { gsShake, "Shake" }, { gsShakeRate, "Shake Rate" }, { gsRevAcc, "Reversal" }, { gsAccent, "Accent" } });
        s[1] = &put<Section> ("Movement", R, 8, V { { blMode, "Mode" }, { blCurve, "Curve" }, { blDir, "Direction" }, { blRate, "Rate" }, { blDepth, "Depth" }, { blPressure, "Pressure" }, { blFlow, "Flow" }, blInertia, { blResponse, "Response" }, blFlutter, { blNoise, "Noise" }, { blInst, "Instability" }, { blLfo, "LFO 1" } });
        s[2] = &put<Section> ("Vibrato & Pulse", theme::perf, 6, V { { gsVib, "Vibrato" }, { gsVibRate, "Rate" }, { gsVibDelay, "Onset" }, { gsTrem, "Tremolo" }, { gsTremRate, "Trem Rate" }, { gsRand, "Random" }, { gsPulse, "Pulse" }, { gsPulseDiv, "Pulse Grid" }, { gsSens, "Sensitivity" }, { gsRelease, "Release" }, { bdMove, "Volume" } });
        s[3] = &put<Section> ("Phrase", theme::candle, 9, V { { gsCresc, "Cresc / Dim" }, { gsCrescTime, "Time" }, { dyPhrase, "Arch" }, { dyPhraseTime, "Length" }, { dyContrast, "Contrast" }, { dyHarm, "Harmonics" }, { velSens, "Velocity" }, { dySubito, "Subito" } });
    }
    void resized() override { view->setBounds (14, 4, 526, 330); stroke->setBounds (548, 4, 588, 116); s[0]->setBounds (548, 128, 588, 206); s[1]->setBounds (14, 342, 620, 182); s[2]->setBounds (642, 342, 494, 182); s[3]->setBounds (14, 532, 1122, 120); }
    void tick() override { view->tick(); if (++frame % 4 == 0) stroke->repaint(); }
    BellowsView* view; StrokeView* stroke; Section* s[4]; int frame = 0;
};
