// Minimal DAW: scans, instantiates, automates, renders, saves and restores the built VST3.
#include <juce_audio_utils/juce_audio_utils.h>
#include <cstdio>
static int failed = 0; static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what); failed += ! ok; }
struct Head final : juce::AudioPlayHead { double ppq = 0; juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setBpm (120.0); p.setIsPlaying (true); p.setPpqPosition (ppq); return p; } };
static float render (juce::AudioPluginInstance& p, juce::MidiBuffer m, int blocks, int size, Head* h = nullptr)
{
    juce::AudioBuffer<float> b (std::max (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), size); double e = 0;
    for (int i = 0; i < blocks; ++i) { b.clear(); p.processBlock (b, m); m.clear(); if (h) h->ppq += size / 24000.0; for (int s = 0; s < size; ++s) { const float x = b.getSample (0, s); if (! std::isfinite (x) || std::abs (x) > 1.001f) return -1; e += x * x; } }
    return (float) std::sqrt (e / (blocks * size));
}
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; if (argc < 2) return 2;
    juce::VST3PluginFormat fmt; juce::OwnedArray<juce::PluginDescription> found; fmt.findAllTypesForFile (found, juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[1])).getFullPathName()); check (found.size() == 1, "one plugin found by the scanner"); if (found.isEmpty()) return 1;
    check (found[0]->isInstrument && found[0]->name == "AERONA", "announced as instrument AERONA"); juce::String err; auto p = fmt.createInstanceFromDescription (*found[0], 48000, 512, err); check (p != nullptr, "instantiates"); if (! p) { std::printf ("%s\n", err.toRawUTF8()); return 1; }
    juce::MidiBuffer on, off; for (int n : { 48, 60, 67 }) { on.addEvent (juce::MidiMessage::noteOn (1, n, .8f), 5); off.addEvent (juce::MidiMessage::noteOff (1, n), 5); }
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (int size : { 32, 441, 2048 }) { p->releaseResources(); p->setRateAndBufferSizeDetails (sr, size); p->prepareToPlay (sr, size); const float a = render (*p, on, (int) (sr / size), size); check (a > .005f, "renders notes at this sample rate and block size"); render (*p, off, (int) (3 * sr / size), size); }
    p->prepareToPlay (48000, 512); auto find = [&] (const char* n) -> juce::AudioProcessorParameter* { for (auto* q : p->getParameters()) if (q->getName (64) == n) return q; return nullptr; };
    std::printf ("      %d parameters visible to the host\n", p->getParameters().size()); check (p->getParameters().size() > 500, "parameters exposed");
    auto* rich = find ("Richness"); auto* arp = find ("Arpeggiator"); check (rich && arp, "parameters found by name"); rich->setValue (.23f); arp->setValue (1); Head h; p->setPlayHead (&h); check (render (*p, on, 200, 512, &h) > .003f, "host-synced arpeggiator plays"); render (*p, off, 300, 512, &h);
    juce::MemoryBlock st; p->getStateInformation (st); auto q = fmt.createInstanceFromDescription (*found[0], 48000, 512, err); q->setStateInformation (st.getData(), (int) st.getSize()); q->prepareToPlay (48000, 512); render (*q, {}, 4, 512); juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
    for (auto* z : q->getParameters()) if (z->getName (64) == "Richness") { std::printf ("      restored Richness %.3f\n", z->getValue()); check (std::abs (z->getValue() - .23f) < .01f, "project state restores"); }
    std::unique_ptr<juce::AudioProcessorEditor> ed (q->createEditorIfNeeded()); check (ed != nullptr && ed->getWidth() == 1150 && ed->getHeight() == 780, "editor opens at 1150 x 780"); ed.reset(); p->setPlayHead (nullptr); q.reset(); p.reset(); std::printf ("%d failures\n", failed); return failed ? 1 : 0;
}
