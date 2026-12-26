#pragma once
#include "Components/Controls.h"

struct AirView final : Page
{
    explicit AirView (GuiContext& c) : Page (c)
    {
        using namespace aerona::P; const auto A = theme::air; using V = std::vector<Section::Item>;
        s[0] = &put<Section> ("Air Pressure", A, 5, V { { apAmount, "Amount" }, apResponse, apCurve, apSens, apInst });
        s[1] = &put<Section> ("Airflow", A, 5, V { { afSpeed, "Speed" }, { afIntens, "Intensity" }, { afResp, "Response" }, { afMod, "Modulation" }, afTurb });
        s[2] = &put<Section> ("Air Noise", A, 5, V { { anLevel, "Level" }, { anColor, "Color" }, { anDens, "Density" }, { anMod, "Modulation" }, { anReso, "Resonance" } });
        s[3] = &put<Section> ("Air Resonance", A, 4, V { { arFreq, "Frequency" }, { arAmount, "Amount" }, arWidth, arChar });
        s[4] = &put<Section> ("Breath", theme::perf, 4, V { { exAir, "Air Only" }, { meGasp, "Gasp" }, { meLeak, "Leakage" }, { gsRelease, "Bellows Rel." } });
        s[5] = &put<Section> ("MIDI Controllers", theme::silver, 16, V { { cc1num, "CC A" }, { cc1dst, "Target A" }, { cc1amt, "Amount" }, { cc2num, "CC B" }, { cc2dst, "Target B" }, { cc2amt, "Amount" }, { cc3num, "CC C" }, { cc3dst, "Target C" }, { cc3amt, "Amount" }, { cc4num, "CC D" }, { cc4dst, "Target D" }, { cc4amt, "Amount" } });
        for (auto* x : s) x->cellHeight = 108;
    }
    void resized() override { for (int i = 0; i < 3; ++i) s[i]->setBounds (14 + i * 377, 4, 368, 210); s[3]->setBounds (14, 222, 557, 210); s[4]->setBounds (579, 222, 557, 210); s[5]->setBounds (14, 440, 1122, 212); }
    Section* s[6];
};
