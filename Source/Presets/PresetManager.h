#pragma once
#include "Randomizer.h"
#include <juce_audio_processors/juce_audio_processors.h>

/** Factory and user presets, favourites, performance configurations, locks and randomisation.
    Message thread only, except isLoading(). */
class PresetManager : public juce::ChangeBroadcaster
{
public:
    struct Entry { juce::String name, category; int factory = -1; juce::File file; bool isUser() const { return factory < 0; } };

    PresetManager (juce::AudioProcessorValueTreeState&, std::function<void()> beforeChange);

    const std::vector<Entry>& all() const           { return entries; }
    const std::vector<Entry>& performances() const  { return perfEntries; }
    std::vector<int> filter (const juce::String& category, const juce::String& search) const;   // category: "", "Favorites", "User", or a factory one
    static juce::StringArray categories();

    void loadFactory (int factoryIndex);
    bool load (int index);
    void step (int delta, const std::vector<int>& within);
    int  currentIndex() const                       { return current; }
    juce::String currentName() const                { return name; }
    juce::String currentCategory() const            { return category; }

    juce::Result saveUser (const juce::String& presetName);
    bool removeUser (int index);
    juce::Result importFile (const juce::File&);
    juce::Result exportFile (const juce::File&) const;
    bool isFavourite (const Entry&) const;
    void toggleFavourite (const Entry&);

    bool loadPerformance (int index);
    juce::Result savePerformance (const juce::String& configName);

    void randomise (aerona::Randomizer::Mode);
    bool isLocked (int id) const                    { return locks[(size_t) id]; }
    void setLocked (int id, bool b)                 { locks[(size_t) id] = b; sendChangeMessage(); }
    void clearLocks()                               { locks.reset(); sendChangeMessage(); }
    juce::StringArray lockedIds() const;
    void setLockedIds (const juce::StringArray&);

    aerona::ParamArray capture() const;
    void apply (const aerona::ParamArray&, bool includeSession);
    void restoreIdentity (const juce::String& n, const juce::String& c);
    bool isLoading() const noexcept                 { return loading.load (std::memory_order_acquire); }

    static juce::File userFolder();
    static juce::var toJson (const aerona::ParamArray&, const juce::String& name, const juce::String& category, bool performanceOnly);
    static juce::Result fromJson (const juce::String& text, aerona::ParamArray& inOut, juce::String& name);
    static constexpr int formatVersion = 1;
    static constexpr const char* extension = ".aerona";
    static constexpr const char* perfExtension = ".aeronaperf";

private:
    void rescan();
    juce::AudioProcessorValueTreeState& state; std::function<void()> onChange;
    std::vector<Entry> entries, perfEntries; juce::StringArray favourites; aerona::ParamSet locks;
    int current = 0; juce::String name, category; std::atomic<bool> loading { false }; juce::Random random;
};
