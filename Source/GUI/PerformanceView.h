#pragma once
#include "Components/Controls.h"

/** Two leaves: playing technique, and hands / chords / tuning. Split so neither becomes crowded. */
struct PerformanceView final : Page
{
    explicit PerformanceView (GuiContext& c) : Page (c)
    {
        using namespace aerona::P; using V = std::vector<Section::Item>; const auto G = theme::perf, R = theme::reed, A = theme::air, M = theme::morph;
        for (int i = 0; i < 2; ++i) { auto* b = &tab[i]; b->setButtonText (i ? "Hands & Tuning" : "Technique"); b->setClickingTogglesState (false); b->onClick = [this, i] { show (i); }; addAndMakeVisible (b); }
        add (0, "Articulation", G, 6, V { { arMode, "Articulation" }, { arSwitch, "Switch by" }, { arDepth, "Amount" }, { arLength, "Length" }, { arSoft, "Soft" }, { arHard, "Hard" }, { arSoftThr, "Soft Below" }, { arHardThr, "Hard Above" }, { arOverlap, "Overlap" }, { arTrans, "Transient" }, { arRepeat, "Fingers" }, { arStrum, "Strum" }, { arVar, "Variation" }, { arKey, "Keyswitch" } }, { 14, 40, 660, 304 });
        add (0, "Register Switching", R, 3, V { { dyRegSrc, "Switch by", 3 }, { dyRegAlt, "Alternate", 3 }, { dyRegThr, "Threshold" }, { arCC, "Artic CC" }, { meStop, "Clunk" } }, { 682, 40, 454, 304 });
        add (0, "Musette", R, 6, V { { muTuning, "Tuning", 3 }, { muDouble, "Doubling", 3 }, { muWet, "Dry / Wet" }, { muSpread, "Spread" }, { muBeat, "Beat Rate" }, { muDepth, "Beat Depth" }, { muBal, "Reed Balance" }, { muRegBal, "Reg Balance" } }, { 14, 352, 660, 300 });
        add (0, "Living Reeds", M, 3, V { { rdLife, "Life" }, { muChar, "Tuner" }, { rdAge, "Age" }, { acScoop, "Scoop" }, { acFall, "Fall" }, { acCipher, "Stuck" } }, { 682, 352, 454, 300 });
        add (1, "Left Hand", A, 6, V { { lhPattern, "Pattern" }, { lhMap, "Chord Mapping" }, { lhQual, "Quality" }, { lhKey, "Key" }, { lhReg, "Register" }, { lhRate, "Rate" }, { lhMinor, "Minor" }, { lhSplit, "Split Note" }, { lhGate, "Gate" }, { lhBassOct, "Bass Oct" }, { lhChordOct, "Chord Oct" }, { lhLevel, "Level" } }, { 14, 40, 556, 300 }, lhOn);
        add (1, "Chord Techniques", G, 5, V { { poOctave, "Octave Doubling" }, { poRepeat, "Motion" }, { poPedal, "Bass Pedal" }, { poRate, "Motion Rate" }, { poLead, "Voice Lead" }, { poCluster, "Cluster" }, { poWidth, "Step" }, { poDouble, "Double Note" , 2 }, { arStrum, "Strum" }, { muChar, "Tuning Chr", 2 }, { arVar, "Variation", 2 } }, { 578, 40, 558, 300 });
        V t { { tuScale, "Scale" }, { tuRoot, "Root" }, { tuAmt, "Amount" }, { tuRef, "A4" }, { tuStep, "Interval" }, { tune, "Fine" }, { bendRange, "Bend" } }; static const char* k[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" }; for (int i = 0; i < 12; ++i) t.push_back ({ aerona::P::kTuneBase + i, k[i] });
        add (1, "Tuning", M, 12, t, { 14, 348, 1122, 304 }); show (0);
    }
    void add (int leaf, const char* n, juce::Colour c, int cols, std::vector<Section::Item> v, juce::Rectangle<int> r, int head = -1) { auto& s = put<Section> (n, c, cols, std::move (v), head); s.setBounds (r); s.cellHeight = 96; leaves[leaf].push_back (&s); }
    void show (int i) { for (int k = 0; k < 2; ++k) { tab[k].setToggleState (k == i, juce::dontSendNotification); for (auto* s : leaves[k]) s->setVisible (k == i); } }
    void resized() override { tab[0].setBounds (14, 4, 150, 30); tab[1].setBounds (170, 4, 170, 30); }
    juce::TextButton tab[2]; std::vector<Section*> leaves[2];
};
