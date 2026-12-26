#pragma once
#include "Components/Controls.h"

struct EffectsView final : Page
{
    explicit EffectsView (GuiContext& c) : Page (c)
    {
        using namespace aerona::P; using V = std::vector<Section::Item>;
        s[0] = &put<Section> ("Filter", theme::air, 4, V { { flType, "Type", 4 }, flCut, { flRes, "Resonance" }, { flDrive, "Drive" }, { flEnv, "Envelope 2" } }, flOn);
        s[1] = &put<Section> ("Saturation", theme::reed, 3, V { saDrive, saTone, { saMix, "Mix" } }, saOn); s[2] = &put<Section> ("Chorus", theme::perf, 3, V { { chRate, "Rate" }, { chDepth, "Depth" }, { chMix, "Mix" } }, chOn);
        s[3] = &put<Section> ("Delay", theme::morph, 4, V { { dlTime, "Time" }, { dlSync, "Sync" }, { dlDiv, "Division" }, { dlFeed, "Feedback" }, { dlMix, "Mix" }, { dlMod, "Modulation" } }, dlOn);
        s[4] = &put<Section> ("Reverb", theme::air, 4, V { { rvMode, "Mode", 4 }, { rvSize, "Size" }, { rvDecay, "Decay" }, rvDamp, { rvMix, "Mix" } }, rvOn); s[5] = &put<Section> ("Stereo", theme::candle, 3, V { { stWidth, "Width" }, { stBal, "Balance" }, { stSpread, "Spread" } }, stOn);
        for (auto* x : s) x->cellHeight = 124;
    }
    void resized() override { const int w = 369; for (int i = 0; i < 6; ++i) s[i]->setBounds (14 + (i % 3) * (w + 8), 4 + (i / 3) * 328, w, 320); }
    Section* s[6];
};
