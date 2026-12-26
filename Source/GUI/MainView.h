#pragma once
#include "Components/BellowsView.h"
#include "Components/Displays.h"

/** Overview: three engines, routing, mixer and master around the bellows. */
struct MainView final : Page
{
    explicit MainView (GuiContext& c) : Page (c)
    {
        using namespace aerona::P; auto& t = c.proc.engine.telemetry;
        reed = &put<Section> ("Reed Engine", theme::reed, 4, std::vector<Section::Item> { { reg, "Register", 4 }, rdRich, { rdUpper, "Upper" }, { acPlayers, "Players" }, { bdSize, "Body Size" } }, reedOn);
        air = &put<Section> ("Air Engine", theme::air, 4, std::vector<Section::Item> { { apAmount, "Pressure" }, { afIntens, "Airflow" }, { anLevel, "Noise" }, { anColor, "Color" }, { arFreq, "Res Freq" }, { arAmount, "Resonance" }, { afTurb, "Turbulence" }, { exAir, "Unpitched" } }, airOn);
        morph = &put<Section> ("Morph Engine", theme::morph, 4, std::vector<Section::Item> { { moA, "Morph A" }, { moB, "Morph B" }, { moPos, "Position" }, { moDepth, "Depth" }, { grOn, "Granular" }, { spOn, "Spectral" } }, morphOn);
        rout = &put<Section> ("Routing & Voices", theme::silver, 4, std::vector<Section::Item> { routing, voiceMode, { hybReedAir, "Reed > Air" }, { hybReedMorph, "Reed > Mor" }, { hybAirMorph, "Air > Mor" }, { velSens, "Velocity" } });
        view = &put<BellowsView>();
        bell = &put<Section> ("Bellows", theme::reed, 8, std::vector<Section::Item> { { blMode, "Mode" }, { blCurve, "Movement" }, { blDir, "Direction" }, { arMode, "Articulation" }, { blInertia, "Inertia" }, { blRate, "Rate" }, { blDepth, "Depth" }, { gsShake, "Shake" }, { gsVib, "Vibrato" }, { blFlutter, "Flutter" }, { gsCresc, "Cresc/Dim" }, { gsAccent, "Accent" } });
        auto strip = [&] (const char* n, juce::Colour col, int vol, int pan, int mix, int send, int out, std::atomic<float>& lv) { auto& s = put<Section> (n, col, 4, std::vector<Section::Item> { { vol, "Volume" }, { pan, "Pan" }, { mix, "Mix" }, { send, "Send" }, { out, "Output", 4 } }); strips.push_back (&s); auto m = std::make_unique<Meter> (c, lv, nullptr, col); addAndMakeVisible (*m); meters.push_back (m.get()); owned.push_back (std::move (m)); };
        strip ("Reed", theme::reed, reedVol, reedPan, reedMix, reedSend, reedOut, t.reed); strip ("Air", theme::air, airVol, airPan, airMix, airSend, airOut, t.air); strip ("Morph", theme::morph, morphVol, morphPan, morphMix, morphSend, morphOut, t.morphLevel);
        master = &put<Section> ("Master", theme::candle, 3, std::vector<Section::Item> { masterGain, { patchTrim, "Patch" }, { rvMix, "Reverb" }, { quality, "Quality", 3 } });
        auto m = std::make_unique<Meter> (c, t.peakL, &t.peakR, theme::perf); addAndMakeVisible (*m); meters.push_back (m.get()); owned.push_back (std::move (m));
    }
    void resized() override
    {
        reed->setBounds (14, 4, 290, 208); morph->setBounds (846, 4, 290, 208); air->setBounds (14, 220, 290, 218); rout->setBounds (846, 220, 290, 218);
        view->setBounds (312, 4, 526, 274); bell->setBounds (312, 286, 526, 204);
        const int y = 498, h = 154; for (int i = 0; i < 3; ++i) { strips[(size_t) i]->setBounds (14 + i * 280, y, 272, h); meters[(size_t) i]->setBounds (14 + i * 280 + 252, y + 12, 10, 22); }
        air->setBounds (14, 220, 290, 270); rout->setBounds (846, 220, 290, 270);
        master->setBounds (854, y, 282, h); meters[3]->setBounds (854 + 226, y + 10, 40, 26);
    }
    void tick() override { view->tick(); for (auto* m : meters) m->repaint(); }
    Section *reed, *air, *morph, *rout, *bell, *master; BellowsView* view; std::vector<Section*> strips; std::vector<Meter*> meters;
};
