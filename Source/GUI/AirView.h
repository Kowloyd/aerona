#pragma once
#include "Components/BellowsView.h"

struct AirView final : Page
{
    explicit AirView (GuiContext& c) : Page (c)
    {
        using namespace aerona::P; const auto A = theme::air; using V = std::vector<Section::Item>;
        s[0] = &put<Section> ("Air Pressure", A, 5, V { { apAmount, "Amount" }, apResponse, apCurve, apSens, apInst });
        s[1] = &put<Section> ("Airflow", A, 5, V { { afSpeed, "Speed" }, { afIntens, "Intensity" }, { afResp, "Response" }, { afMod, "Modulation" }, afTurb });
        s[2] = &put<Section> ("Air Noise", A, 5, V { { anLevel, "Level" }, { anColor, "Color" }, { anDens, "Density" }, { anMod, "Modulation" }, { anReso, "Resonance" } });
        s[3] = &put<Section> ("Air Resonance", A, 4, V { { arFreq, "Frequency" }, { arAmount, "Amount" }, arWidth, arChar });
        s[4] = &put<Section> ("Bellows Control", theme::reed, 8, V { { blMode, "Mode" }, { blCurve, "Movement" }, { blDir, "Direction" }, { blRate, "Rate" }, { blDepth, "Depth" }, { blPressure, "Pressure" }, { blFlow, "Flow" }, blInertia, blFlutter, { blNoise, "Noise" }, { blInst, "Instability" }, { blResponse, "Response" }, { blLfo, "LFO 1" } });
        s[5] = &put<Section> ("Mechanics", theme::perf, 8, V { { meLevel, "Level" }, meKey, { meButton, "Button Click" }, { meBellows, "Bellows" }, { meValve, "Valves" }, { meReed, "Reed Mech" }, meRattle, { meLeak, "Leakage" }, { mePerc, "Percussive" }, { meBody, "Body" }, { meRand, "Random" }, { meDens, "Density" }, { meChar, "Character" }, { mePan, "Position" }, { meOut, "Output" } }, meOn);
        s[6] = &put<Section> ("MIDI Controllers", theme::silver, 8, V { { cc1num, "CC A" }, { cc1dst, "Target A" }, { cc1amt, "Amount" }, { cc2num, "CC B" }, { cc2dst, "Target B" }, { cc2amt, "Amount" }, { cc3num, "CC C" }, { cc3dst, "Target C" }, { cc3amt, "Amount" }, { cc4num, "CC D" }, { cc4dst, "Target D" }, { cc4amt, "Amount" } });
    }
    void resized() override
    {
        s[0]->setBounds (14, 4, 366, 124); s[1]->setBounds (388, 4, 366, 124); s[2]->setBounds (762, 4, 374, 124); s[3]->setBounds (14, 136, 366, 124); s[4]->setBounds (388, 136, 748, 206); s[5]->setBounds (14, 350, 594, 302); s[6]->setBounds (616, 350, 520, 302);
        s[3]->setBounds (14, 136, 366, 206);
    }
    Section* s[7];
};
