#pragma once
#include "Components/RoseWindow.h"

struct SequencerView final : Page
{
    explicit SequencerView (GuiContext& c) : Page (c)
    {
        using namespace aerona::P; using V = std::vector<Section::Item>; rose = &put<RoseWindow>(); lanes = &put<StepLanes>();
        s[0] = &put<Section> ("Sequencer", theme::morph, 4, V { { seqOut, "Target" }, { seqDir, "Direction" }, { seqRate, "Rate" }, { seqLen, "Steps" }, { swing, "Swing" } }, seqOn);
        s[1] = &put<Section> ("Arpeggiator", theme::perf, 7, V { { arpMode, "Mode" }, { arpRate, "Rate" }, { arpOct, "Octaves" }, { arpGate, "Gate" }, { arpLatch, "Latch" }, { arpPulses, "Pulses" }, { arpLength, "Cycle" }, { arpRotate, "Rotate" }, { arpChance, "Chance" }, { arpRatchet, "Ratchet" }, { arpMutate, "Mutate" }, { arpAccent, "Accent" } }, arpOn); s[2] = &put<Section> ("Clock", theme::silver, 2, V { { aerona::P::clock, "Source" }, { bpm, "Tempo", 2 } });
    }
    void resized() override { rose->setBounds (14, 4, 440, 440); lanes->setBounds (462, 4, 674, 440); s[0]->setBounds (14, 452, 340, 200); s[1]->setBounds (362, 452, 592, 200); s[2]->setBounds (962, 452, 174, 200); }
    void tick() override { rose->tick(); lanes->tick(); }
    RoseWindow* rose; StepLanes* lanes; Section* s[3];
};
