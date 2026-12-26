#pragma once
#include "Components/Controls.h"

/** Two leaves: playing technique, and hands / chords / tuning. Split so neither becomes crowded. */
struct PerformanceView final : Page
{
    explicit PerformanceView (GuiContext& c) : Page (c)
    {
        using namespace aerona::P; using V = std::vector<Section::Item>; const auto G = theme::perf, R = theme::reed, A = theme::air, M = theme::morph;
        for (int i = 0; i < 2; ++i) { auto* b = &tab[i]; b->setButtonText (i ? "Hands & Tuning" : "Technique"); b->setClickingTogglesState (false); b->onClick = [this, i] { show (i); }; addAndMakeVisible (b); }
        add (0, "Bellows Gestures", R, 9, V { { blPressure, "Pressure" }, { blFlow, "Flow" }, { gsShake, "Shake" }, { gsShakeRate, "Shake Rate" }, { blFlutter, "Flutter" }, { gsVib, "Vibrato" }, { gsVibRate, "Vib Rate" }, { gsVibDelay, "Vib Onset" }, { blDir, "Direction" , 1 }, { gsPulse, "Pulse" }, { gsTrem, "Tremolo" }, { gsTremRate, "Trem Rate" }, { gsAccent, "Accent" }, { gsRevAcc, "Reversal" }, { gsRand, "Random" }, { gsSens, "Sensitivity" }, { gsRelease, "Release" }, { gsPulseDiv, "Pulse Div", 1 } }, { 14, 40, 740, 206 });
        add (0, "Dynamics", R, 4, V { { gsCresc, "Cresc/Dim" }, { gsCrescTime, "Time" }, { dyPhrase, "Phrase" }, { dyPhraseTime, "Length" }, { dyContrast, "Contrast" }, { dyHarm, "Harmonics" }, { dySubito, "Subito" } }, { 762, 40, 374, 206 });
        add (0, "Articulation", G, 9, V { { arMode, "Articulation", 3 }, { arDepth, "Amount" }, { arLength, "Length" }, { arOverlap, "Overlap" }, { arTrans, "Transient" }, { arRepeat, "Fingers" }, { arStrum, "Strum" }, { arSwitch, "Switch by", 2 }, { arSoft, "Soft", 2 }, { arHard, "Hard", 2 }, { arSoftThr, "Below" }, { arHardThr, "Above" }, { arVar, "Variation" } }, { 14, 254, 740, 196 });
        add (0, "Register Switching", R, 4, V { { dyRegSrc, "Switch by" }, { dyRegAlt, "Alternate" }, { dyRegThr, "Threshold", 2 }, { arCC, "Artic CC" }, { arKey, "Keyswitch" } }, { 762, 254, 374, 196 });
        add (0, "Musette", R, 5, V { { muTuning, "Tuning" }, { muDouble, "Doubling" }, { muWet, "Dry/Wet" }, { muSpread, "Spread" }, { muBeat, "Beat Rate" }, { muDepth, "Beat Depth" }, { muBal, "Balance" }, { muRegBal, "Reg Bal" } }, { 14, 458, 374, 194 });
        add (0, "Mechanical", G, 3, V { meKey, { meButton, "Button" }, { meBellows, "Bellows" }, meRattle, { mePerc, "Percussive" }, { meLevel, "Level" } }, { 396, 458, 358, 194 }, meOn);
        add (0, "Extended", M, 4, V { { exPrepType, "Preparation" }, { exPrep, "Amount" }, { poCluster, "Clusters" }, { exAir, "Unpitched" }, { exInst, "Instability" }, { exIrreg, "Irregular" }, { tuStep, "Microtone" } }, { 762, 458, 374, 194 });
        add (1, "Left Hand", A, 6, V { { lhPattern, "Pattern" }, { lhMap, "Chord Mapping" }, { lhQual, "Quality" }, { lhKey, "Key" }, { lhReg, "Register" }, { lhRate, "Rate" }, { lhMinor, "Minor" }, { lhSplit, "Split Note" }, { lhGate, "Gate" }, { lhBassOct, "Bass Oct" }, { lhChordOct, "Chord Oct" }, { lhLevel, "Level" } }, { 14, 40, 556, 300 }, lhOn);
        add (1, "Chord Techniques", G, 5, V { { poOctave, "Octave Doubling" }, { poRepeat, "Motion" }, { poPedal, "Bass Pedal" }, { poRate, "Motion Rate" }, { poLead, "Voice Lead" }, { poCluster, "Cluster" }, { poWidth, "Step" }, { poDouble, "Double Note" , 2 }, { arStrum, "Strum" }, { muChar, "Tuning Chr", 2 }, { arVar, "Variation", 2 } }, { 578, 40, 558, 300 });
        V t { { tuScale, "Scale" }, { tuRoot, "Root" }, { tuAmt, "Amount" }, { tuRef, "A4" }, { tuStep, "Interval" }, { tune, "Fine" }, { bendRange, "Bend" } }; static const char* k[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" }; for (int i = 0; i < 12; ++i) t.push_back ({ aerona::P::kTuneBase + i, k[i] });
        add (1, "Tuning", M, 12, t, { 14, 348, 1122, 304 }); show (0);
    }
    void add (int leaf, const char* n, juce::Colour c, int cols, std::vector<Section::Item> v, juce::Rectangle<int> r, int head = -1) { auto& s = put<Section> (n, c, cols, std::move (v), head); s.setBounds (r); leaves[leaf].push_back (&s); }
    void show (int i) { for (int k = 0; k < 2; ++k) { tab[k].setToggleState (k == i, juce::dontSendNotification); for (auto* s : leaves[k]) s->setVisible (k == i); } }
    void resized() override { tab[0].setBounds (14, 4, 150, 30); tab[1].setBounds (170, 4, 170, 30); }
    juce::TextButton tab[2]; std::vector<Section*> leaves[2];
};
