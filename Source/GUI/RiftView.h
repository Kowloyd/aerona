#pragma once
#include "Components/Controls.h"

/** The live Lorenz attractor behind the Chaos X / Y sources, seen through a rose window. */
struct ChaosEye final : juce::Component
{
    explicit ChaosEye (GuiContext& c) : ctx (c) { setInterceptsMouseClicks (false, false); auto& t = c.proc.engine.telemetry; trail.fill ({ t.chaosX.load(), t.chaosY.load() }); }
    GuiContext& ctx; std::array<juce::Point<float>, 260> trail; int head = 0; float flash = 0;
    void tick() { auto& t = ctx.proc.engine.telemetry; trail[(size_t) head] = { t.chaosX.load(), t.chaosY.load() }; head = (head + 1) % (int) trail.size(); flash = t.cutting.load() ? 1.0f : flash * .8f; repaint(); }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat(); theme::drawTablet (g, b, theme::morph); const auto c = b.getCentre(); const float R = juce::jmin (b.getWidth(), b.getHeight()) * .5f - 12;
        g.setGradientFill ({ theme::leather.withAlpha (.35f + .5f * flash), c.x, c.y, theme::night, c.x + R, c.y, true }); g.fillEllipse (c.x - R, c.y - R, R * 2, R * 2);
        const int n = (int) trail.size(); juce::Point<float> prev; for (int i = 0; i < n; ++i) { const auto q = trail[(size_t) ((head + i) % n)]; const juce::Point<float> p (c.x + q.x * R * .80f, c.y - q.y * R * .74f); const float a = (float) i / (float) n; if (i > 0) { g.setColour (theme::reed.interpolatedWith (theme::candle, a).withAlpha (a * a)); g.drawLine ({ prev, p }, .8f + 1.8f * a); } prev = p; }
        g.setColour (theme::candle.brighter (.4f)); g.fillEllipse (prev.x - 4, prev.y - 4, 8, 8);
        for (int i = 0; i < 12; ++i) { juce::Path p; p.startNewSubPath (-R * .2588f, -R * .9659f); p.quadraticTo (0, -R * .76f, R * .2588f, -R * .9659f); g.setColour (theme::ironHi); g.strokePath (p, juce::PathStrokeType (1.5f), juce::AffineTransform::rotation ((float) i * juce::MathConstants<float>::twoPi / 12).translated (c.x, c.y)); g.setColour (theme::ironHi.withAlpha (.25f)); const float t = (float) i * juce::MathConstants<float>::twoPi / 12; g.drawLine (c.x + R * .86f * std::sin (t), c.y - R * .86f * std::cos (t), c.x + R * std::sin (t), c.y - R * std::cos (t), 1.2f); }
        g.setColour (theme::ironHi); g.drawEllipse (c.x - R, c.y - R, R * 2, R * 2, 2.6f);
    }
};

struct RiftView final : Page
{
    explicit RiftView (GuiContext& c) : Page (c)
    {
        using namespace aerona::P; using V = std::vector<Section::Item>; const juce::Colour saw (0xffb07a2c); eye = &put<ChaosEye>();
        s[0] = &put<Section> ("Accordion Techniques", theme::reed, 9, V { { bdType, "Body" }, { bdSize, "Size" }, { bdAmt, "Body Amt" }, { acPlayers, "Players" }, { acLoose, "Loose" }, exSwarm, exEvolve, { exInst, "Unstable" }, { acHalf, "Half Key" }, { acFall, "Key Fall" }, { acScoop, "Scoop" }, { acCipher, "Stuck" }, { acOver, "Overtones" }, { acOverPos, "Sweep" }, { meGasp, "Gasp" }, { exAir, "Air Only" }, { exIrreg, "Irregular" } });
        s[1] = &put<Section> ("Machine & Drone", theme::perf, 5, V { { mcAmt, "Machine" }, { mcDiv, "Grid" }, { mcSteps, "Steps" }, poDrone });
        s[2] = &put<Section> ("Bones", theme::air, 5, V { { riBone, "Amount" }, { riBoneTune, "Tuning" }, { riBoneDecay, "Decay" }, { riBoneShift, "Shift" } });
        s[3] = &put<Section> ("Relic", theme::morph, 6, V { { riRepMode, "Mode" }, { riRepDiv, "Grid" }, { riRepChance, "Chance" }, { riRepCuts, "Cuts" } });
        s[4] = &put<Section> ("Tape", theme::reed, 8, V { { tpMode, "Mode" }, { tpMix, "Mix" }, { tpLen, "Length" }, { tpWorn, "Worn" }, stHold, { stTime, "Time" }, stRush });
        s[5] = &put<Section> ("Rift", theme::morph, 4, V { riBreed, riChaos, { riChaosRate, "Rate" }, { riMix, "Mix" }, riFold, riCrush, riRing, { riRingRatio, "Ratio" } }, riOn);
        s[6] = &put<Section> ("Supersaw", saw, 9, V { { sawLayout, "Layout" }, { sawMode, "Voices" }, { sawLevel, "Level" }, { sawOct, "Octave" }, { sawDens, "Density" }, { sawDetune, "Detune" }, { sawMix, "Sides" }, { sawWidth, "Width" }, { sawSub, "Sub" }, { sawCut, "Cutoff" }, { sawRes, "Reso" }, { sawDrive, "Drive" }, { sawAtt, "Attack" }, { sawRel, "Release" }, { sawGlide, "Glide" }, { sawFollow, "Follow" } }, sawOn);
        s[7] = &put<Section> ("Reed Dirt", theme::reed, 4, V { dtFuzz, { dtFold, "Fold" }, { dtCrush, "Crush" }, { dtRing, "Ring" }, { dtRingHz, "Pitch" }, { dtTone, "Tone" }, { dtClean, "Clean" }, { dtFollow, "Bellows" } }, rdDirt);
        s[8] = &put<Section> ("Saw Dirt", saw, 2, V { { sdFuzz, "Fuzz" }, { sdFold, "Fold" }, { sdCrush, "Crush" }, { sdRing, "Ring" } }, sawDirt);
    }
    void resized() override
    {
        eye->setBounds (14, 4, 252, 318); s[0]->setBounds (274, 4, 862, 186); s[1]->setBounds (274, 198, 426, 124); s[2]->setBounds (708, 198, 428, 124);
        s[3]->setBounds (14, 330, 440, 124); s[4]->setBounds (462, 330, 674, 124);
        s[5]->setBounds (14, 462, 246, 190); s[6]->setBounds (268, 462, 494, 190); s[7]->setBounds (770, 462, 228, 190); s[8]->setBounds (1006, 462, 130, 190);
    }
    void tick() override { eye->tick(); }
    ChaosEye* eye; Section* s[9];
};
