// Host-layer tests: plugin start-up, state restoration, preset files, MIDI translation.
#include "../Source/Plugin/PluginProcessor.h"
#include "TestKit.h"
using namespace testkit;

static float render (AeronaProcessor& p, juce::MidiBuffer midi, int blocks, bool* finite = nullptr)
{
    juce::AudioBuffer<float> b (std::max (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), 256); double e = 0;
    for (int i = 0; i < blocks; ++i) { b.clear(); p.processBlock (b, midi); midi.clear(); for (int c = 0; c < 2; ++c) for (int s = 0; s < 256; ++s) { const float x = b.getSample (c, s); if (finite && ! std::isfinite (x)) *finite = false; e += x * x; } }
    return (float) std::sqrt (e / (blocks * 512.0));
}
int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    section ("start-up");
    auto a = std::make_unique<AeronaProcessor>(); a->setPlayConfigDetails (0, 2, 48000, 256); a->prepareToPlay (48000, 256);
    check (a->getParameters().size() == P::kCount, "all parameters exposed: " + std::to_string (a->getParameters().size()));
    check (a->presets.all().size() >= 240 && a->presets.currentName().isNotEmpty(), "factory bank present");
    juce::MidiBuffer on; on.addEvent (juce::MidiMessage::noteOn (1, 60, .8f), 10); bool ok = true;
    check (render (*a, on, 200, &ok) > .01f && ok, "note on produces sound"); juce::MidiBuffer off; off.addEvent (juce::MidiMessage::noteOff (1, 60), 0); render (*a, off, 2000); check (render (*a, {}, 20) < 1e-4f, "note off ends it");

    section ("state restoration");
    Rng r; const auto& defs = ParameterManager::defs();
    for (int i = 0; i < P::kCount; ++i) a->param (i).setValueNotifyingHost (r.uni());
    a->presets.setLocked (P::rdRich, true); a->editorScale = 1.25f; const auto before = a->presets.capture(); juce::MemoryBlock m; a->getStateInformation (m);
    auto b = std::make_unique<AeronaProcessor>(); b->setStateInformation (m.getData(), (int) m.getSize()); const auto after = b->presets.capture(); int wrong = 0;
    for (int i = 0; i < P::kCount; ++i) if (std::abs (before[(size_t) i] - after[(size_t) i]) > 1e-3f * (defs[(size_t) i].max - defs[(size_t) i].min)) { ++wrong; std::printf ("  %s %f %f\n", defs[(size_t) i].id.c_str(), before[(size_t) i], after[(size_t) i]); }
    check (wrong == 0, "every parameter survives save and reopen"); check (b->presets.isLocked (P::rdRich) && b->editorScale == 1.25f, "locks and scale restored"); check (b->presets.currentName() == a->presets.currentName(), "preset name restored");
    b->setStateInformation ("garbage", 7); check (b->presets.capture() == after, "damaged state is ignored");

    section ("MIDI learn");
    { a->learn (P::riFold); juce::MidiBuffer c; c.addEvent (juce::MidiMessage::controllerEvent (1, 21, 96), 0); render (*a, c, 2); juce::MessageManager::getInstance()->runDispatchLoopUntil (120); check (a->ccFor (P::riFold) == 21 && std::abs (a->param (P::riFold).getValue() - 96.0f / 127) < .01f, "controller 21 takes over Fold"); juce::MemoryBlock x; a->getStateInformation (x); auto e = std::make_unique<AeronaProcessor>(); e->setStateInformation (x.getData(), (int) x.getSize()); check (e->ccFor (P::riFold) == 21, "assignment survives reopening"); }

    section ("preset files");
    const auto json = juce::JSON::toString (PresetManager::toJson (before, "X", "User", false)); auto back = ParameterManager::defaults(); juce::String nm; check (PresetManager::fromJson (json, back, nm).wasOk() && nm == "X", "round trip parses"); int diff = 0; for (int i = 0; i < P::kCount; ++i) if (! isSessionParameter (i) && std::abs (back[(size_t) i] - before[(size_t) i]) > 1e-3f * (defs[(size_t) i].max - defs[(size_t) i].min)) ++diff; check (diff == 0, "round trip values");
    auto fwd = ParameterManager::defaults(); check (PresetManager::fromJson (R"({"format":"AERONA preset","version":99,"name":"Future","values":{"rdRich":0.9,"notInventedYet":3,"flCut":1e9}})", fwd, nm).wasOk() && std::abs (fwd[P::rdRich] - .9f) < 1e-6f && fwd[P::flCut] == 20000 && fwd[P::rdUpper] == defs[P::rdUpper].def, "newer files load, missing values default, wild values clamp");
    check (PresetManager::fromJson ("{\"a\":1}", fwd, nm).failed() && PresetManager::fromJson ("nonsense{", fwd, nm).failed(), "foreign files are refused");
    const juce::String temp = "aerona unit test preset"; const auto n0 = b->presets.all().size(); b->param (P::masterGain).setValueNotifyingHost (b->param (P::masterGain).convertTo0to1 (-9)); check (b->presets.saveUser (temp).wasOk() && b->presets.all().size() == n0 + 1, "save user preset"); const int at = b->presets.currentIndex(); const auto saved = b->presets.capture(); b->presets.loadFactory (30); check (b->presets.load (at), "reload user preset"); int d2 = 0; const auto now = b->presets.capture(); for (int i = 0; i < P::kCount; ++i) d2 += std::abs (now[(size_t) i] - saved[(size_t) i]) > 1e-2f * (defs[(size_t) i].max - defs[(size_t) i].min); check (d2 == 0, "user preset restores"); b->presets.loadFactory (3); check (std::abs (b->presets.capture()[P::masterGain] + 9) < .01f, "presets leave the master level alone");
    const auto tmp = juce::File::createTempFile (".aerona"); check (b->presets.exportFile (tmp).wasOk() && tmp.existsAsFile() && b->presets.importFile (tmp).wasOk(), "export and import"); tmp.deleteFile(); b->presets.removeUser (b->presets.currentIndex());
    for (int i = (int) b->presets.all().size(); --i >= 0;) if (b->presets.all()[(size_t) i].name == temp) check (b->presets.removeUser (i), "delete user preset"); check (b->presets.all().size() == n0, "bank back to its size");
    check (b->presets.filter ("Cinematic", "").size() == 30 && b->presets.filter ("", "musette").size() >= 25 && b->presets.filter ("", "zzz").empty(), "category and search");
    { const auto pre = b->presets.capture(); b->presets.loadPerformance (2); const auto post = b->presets.capture(); bool only = pre != post; for (int i = 0; i < P::kCount; ++i) if (defs[(size_t) i].group != Group::Perf) only = only && std::abs (pre[(size_t) i] - post[(size_t) i]) < 1e-6f; check (only, "performance configuration touches only the performance layer"); }

    section ("latency, buses, program change while playing");
    b->setPlayConfigDetails (0, 2, 48000, 256); b->prepareToPlay (48000, 256); b->presets.loadFactory (0); render (*b, on, 50); ok = true; for (int i = 0; i < 240; ++i) { b->presets.loadFactory (i); render (*b, {}, 6, &ok); } check (ok, "240 preset changes under a held note stay finite");
    b->param (P::morphOn).setValueNotifyingHost (1); b->param (P::spOn).setValueNotifyingHost (1); b->prepareToPlay (48000, 256); check (b->getLatencySamples() == 1024, "spectral latency reported"); b->param (P::spOn).setValueNotifyingHost (0); b->prepareToPlay (48000, 256); check (b->getLatencySamples() == 0, "no latency otherwise");
    a.reset(); b.reset();
    return finish();
}
