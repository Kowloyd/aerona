#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace aerona;

juce::AudioProcessor::BusesProperties AeronaProcessor::buses()
{
    const auto st = juce::AudioChannelSet::stereo();
    return BusesProperties().withInput ("Morph Input", juce::AudioChannelSet::mono(), false)
                            .withOutput ("Main", st, true).withOutput ("Reed", st, false).withOutput ("Air", st, false)
                            .withOutput ("Morph", st, false).withOutput ("Mechanics", st, false);
}

juce::AudioProcessorValueTreeState::ParameterLayout AeronaProcessor::layout()
{
    static constexpr const char* groupNames[] = { "Master & Routing", "Voices", "Reed", "Air", "Bellows", "MIDI", "Morph", "Modulation", "Sequencer", "Effects", "Registers", "Performance", "Rift" };
    std::vector<std::unique_ptr<juce::AudioProcessorParameterGroup>> groups;
    for (int i = 0; i < (int) std::size (groupNames); ++i)
        groups.push_back (std::make_unique<juce::AudioProcessorParameterGroup> ("grp" + juce::String (i), groupNames[i], " | "));

    for (const auto& d : ParameterManager::defs())
    {
        const juce::ParameterID id { d.id, 1 };
        std::unique_ptr<juce::RangedAudioParameter> p;
        switch (d.kind)
        {
            case Kind::Bool: p = std::make_unique<juce::AudioParameterBool> (id, d.name, d.def > 0.5f); break;
            case Kind::Int:  p = std::make_unique<juce::AudioParameterInt> (id, d.name, (int) d.min, (int) d.max, (int) d.def); break;
            case Kind::Choice:
            {
                juce::StringArray c; for (auto& s : d.choices) c.add (juce::String::fromUTF8 (s.c_str()));
                p = std::make_unique<juce::AudioParameterChoice> (id, d.name, c, (int) d.def); break;
            }
            case Kind::Float:
            {
                juce::NormalisableRange<float> r (d.min, d.max);
                if (d.mid > d.min) r.setSkewForCentre (d.mid);
                const juce::String unit (d.unit);
                const float span = d.max - d.min;
                p = std::make_unique<juce::AudioParameterFloat> (id, d.name, r, d.def, juce::AudioParameterFloatAttributes().withLabel (unit)
                        .withStringFromValueFunction ([unit, span] (float v, int) { return unit.isEmpty() ? juce::String (juce::roundToInt (v * 100.0f)) + " %" : juce::String (v, span > 200 ? 0 : span > 20 ? 1 : 2) + " " + unit; })
                        .withValueFromStringFunction ([unit] (const juce::String& t) { return unit.isEmpty() ? t.getFloatValue() * 0.01f : t.getFloatValue(); }));
                break;
            }
        }
        groups[(size_t) d.group]->addChild (std::move (p));
    }
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (auto& g : groups) l.add (std::move (g));
    return l;
}

AeronaProcessor::AeronaProcessor()
    : AudioProcessor (buses()), apvts (*this, nullptr, "AERONA", layout()), presets (apvts, [this] { engine.requestTransition(); })
{
    for (auto& m : ccMap) m.store (-1);
    for (auto& m : ccMoved) m.store (-1.0f);
    int i = 0;
    for (const auto& d : ParameterManager::defs()) { raw[(size_t) i] = apvts.getRawParameterValue (d.id); params[(size_t) i] = apvts.getParameter (d.id); ++i; }
    presets.loadFactory (0);
    startTimerHz (60);
}
AeronaProcessor::~AeronaProcessor() { stopTimer(); }

void AeronaProcessor::prepareToPlay (double sr, int block)
{
    for (size_t i = 0; i < raw.size(); ++i) snapshot[i] = raw[i]->load();
    external.assign ((size_t) std::max (block, 1), 0.0f);
    engine.prepare (sr, block);
    setLatencySamples (engine.latencySamples (snapshot[P::spOn] > 0.5f && snapshot[P::morphOn] > 0.5f));
}

bool AeronaProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    for (int i = 1; i < l.outputBuses.size(); ++i) if (! l.outputBuses[i].isDisabled() && l.outputBuses[i] != juce::AudioChannelSet::stereo()) return false;
    const auto in = l.getMainInputChannelSet();
    return in.isDisabled() || in == juce::AudioChannelSet::mono();
}

/** Latency only exists while the spectral module runs; reported from the message thread. */
void AeronaProcessor::timerCallback()
{
    for (size_t c = 0; c < 128; ++c)
        if (const float v = ccMoved[c].exchange (-1.0f); v >= 0.0f)
            if (const int id = ccMap[c].load(); id >= 0) param (id).setValueNotifyingHost (v);
    if (++timerCount % 6 != 0) return;
    const int want = engine.latencySamples (raw[P::spOn]->load() > 0.5f && raw[P::morphOn]->load() > 0.5f);
    if (getSampleRate() > 0 && want != getLatencySamples()) setLatencySamples (want);
}

void AeronaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const auto started = juce::Time::getHighResolutionTicks();
    const int n = buffer.getNumSamples();
    if (n == 0) return;

    // While a preset is being written parameter by parameter, keep playing the last complete set.
    if (! presets.isLoading()) for (size_t i = 0; i < raw.size(); ++i) snapshot[i] = raw[i]->load (std::memory_order_relaxed);

    const float* ext = nullptr;
    if (auto* bus = getBus (true, 0); bus != nullptr && bus->isEnabled() && n <= (int) external.size())
    {
        juce::FloatVectorOperations::copy (external.data(), getBusBuffer (buffer, true, 0).getReadPointer (0), n);   // input shares memory with the main output
        ext = external.data();
    }
    buffer.clear();

    int count = 0;
    auto push = [&] (int at, MidiEvent::Type t, int num, float v) { if (count < (int) events.size()) events[(size_t) count++] = { at, t, (std::uint8_t) juce::jlimit (0, 127, num), v }; };
    if (const bool want = audition.load (std::memory_order_relaxed); want != auditioning)
    {
        auditioning = want;
        for (int note : { 48, 60, 63, 67 }) push (0, want ? MidiEvent::NoteOn : MidiEvent::NoteOff, note, 0.75f);
    }
    for (const auto meta : midi)
    {
        const auto* d = meta.data; const int status = d[0] & 0xf0, at = juce::jlimit (0, n - 1, meta.samplePosition);
        if (meta.numBytes < 2) continue;
        const float v2 = meta.numBytes > 2 ? (float) d[2] / 127.0f : 0.0f;
        switch (status)
        {
            case 0x90: push (at, d[2] > 0 ? MidiEvent::NoteOn : MidiEvent::NoteOff, d[1], v2); break;
            case 0x80: push (at, MidiEvent::NoteOff, d[1], 0); break;
            case 0xA0: push (at, MidiEvent::PolyPressure, d[1], v2); break;
            case 0xB0: if (d[1] == 120 || d[1] == 123) push (at, MidiEvent::AllNotesOff, 0, 0); else
                       {
                           if (const int id = learning.load (std::memory_order_relaxed); id >= 0 && d[1] != 64 && d[1] < 120)
                           {
                               for (auto& m : ccMap) if (m.load (std::memory_order_relaxed) == id) m.store (-1, std::memory_order_relaxed);
                               ccMap[d[1]].store (id, std::memory_order_relaxed);  learning.store (-1, std::memory_order_relaxed);
                           }
                           if (ccMap[d[1]].load (std::memory_order_relaxed) >= 0) ccMoved[d[1]].store (v2, std::memory_order_relaxed);
                           push (at, MidiEvent::Controller, d[1], v2);
                       }
                       break;
            case 0xD0: push (at, MidiEvent::ChannelPressure, 0, (float) d[1] / 127.0f); break;
            case 0xE0: push (at, MidiEvent::PitchBend, 0, juce::jlimit (-1.0f, 1.0f, (float) ((d[1] | (d[2] << 7)) - 8192) / 8191.0f)); break;
            default: break;
        }
        if (status != 0xf0) midiActivity.fetch_add (1, std::memory_order_relaxed);
    }
    midi.clear();

    HostTime ht;
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
            if (const auto bpm = pos->getBpm()) { ht.valid = true; ht.bpm = *bpm; ht.playing = pos->getIsPlaying(); if (const auto q = pos->getPpqPosition()) ht.ppq = *q; else ht.playing = false; }

    float* aux[4][2] {};
    for (int b = 0; b < 4; ++b)
        if (auto* bus = getBus (false, b + 1); bus != nullptr && bus->isEnabled())
        {
            auto view = getBusBuffer (buffer, false, b + 1);
            if (view.getNumChannels() >= 2) { aux[b][0] = view.getWritePointer (0); aux[b][1] = view.getWritePointer (1); }
        }
    auto main = getBusBuffer (buffer, false, 0);
    if (main.getNumChannels() < 2) return;
    engine.process (snapshot, events.data(), count, ht, ext, main.getWritePointer (0), main.getWritePointer (1), aux, n);

    const double used = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - started), avail = n / std::max (1.0, getSampleRate());
    cpuLoad.store (cpuLoad.load (std::memory_order_relaxed) * 0.95f + 0.05f * (float) (used / avail), std::memory_order_relaxed);
}

void AeronaProcessor::getStateInformation (juce::MemoryBlock& out)
{
    auto state = apvts.copyState();
    state.setProperty ("format", 1, nullptr);
    state.setProperty ("preset", presets.currentName(), nullptr);
    state.setProperty ("presetCategory", presets.currentCategory(), nullptr);
    state.setProperty ("locks", presets.lockedIds().joinIntoString (" "), nullptr);
    juce::StringArray map; for (int c = 0; c < 128; ++c) if (const int id = ccMap[(size_t) c].load(); id >= 0) map.add (juce::String (c) + ":" + ParameterManager::defs()[(size_t) id].id);
    state.setProperty ("midiLearn", map.joinIntoString (" "), nullptr);
    state.setProperty ("scale", editorScale, nullptr);
    if (const auto xml = state.createXml()) copyXmlToBinary (*xml, out);
}

void AeronaProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    const auto tree = juce::ValueTree::fromXml (*xml);

    // Read values by ID rather than replacing the tree: parameters this session did not know keep their defaults,
    // unknown ones from a newer version are ignored.
    auto values = ParameterManager::defaults();
    for (const auto child : tree)
        if (const int i = ParameterManager::find (child["id"].toString().toStdString()); i >= 0)
            values[(size_t) i] = ParameterManager::defs()[(size_t) i].clampValue ((float) child["value"]);
    presets.apply (values, true);
    presets.restoreIdentity (tree["preset"].toString(), tree["presetCategory"].toString());
    presets.setLockedIds (juce::StringArray::fromTokens (tree["locks"].toString(), " ", ""));
    for (auto& m : ccMap) m.store (-1);
    for (auto& s : juce::StringArray::fromTokens (tree["midiLearn"].toString(), " ", ""))
        if (const int c = s.upToFirstOccurrenceOf (":", false, false).getIntValue(); c >= 0 && c < 128) ccMap[(size_t) c].store (ParameterManager::find (s.fromFirstOccurrenceOf (":", false, false).toStdString()));
    editorScale = juce::jlimit (0.75f, 1.5f, (float) tree.getProperty ("scale", 1.0f));
}

juce::AudioProcessorEditor* AeronaProcessor::createEditor() { return new AeronaEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AeronaProcessor(); }
