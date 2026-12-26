#include "PresetManager.h"
using namespace aerona;

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s, std::function<void()> f) : state (s), onChange (std::move (f)) { rescan(); }

juce::File PresetManager::userFolder()
{
   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Presets/AERONA");
   #else
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AERONA/Presets");
   #endif
}

juce::StringArray PresetManager::categories() { juce::StringArray c; for (auto* k : kPresetCategories) c.add (k); return c; }

void PresetManager::rescan()
{
    entries.clear(); perfEntries.clear();
    int i = 0; for (auto& p : factoryPresets()) entries.push_back ({ p.name, p.category, i++, {} });
    i = 0;     for (auto& p : factoryPerformances()) perfEntries.push_back ({ p.name, p.category, i++, {} });
    auto scan = [] (std::vector<Entry>& out, const juce::String& ext)
    {
        auto files = userFolder().findChildFiles (juce::File::findFiles, false, "*" + ext); files.sort();
        for (auto& f : files) out.push_back ({ f.getFileNameWithoutExtension(), "User", -1, f });
    };
    scan (entries, extension); scan (perfEntries, perfExtension);
    favourites.clear(); userFolder().getChildFile ("favourites.txt").readLines (favourites); favourites.removeEmptyStrings();
}

std::vector<int> PresetManager::filter (const juce::String& cat, const juce::String& search) const
{
    std::vector<int> r;
    for (int i = 0; i < (int) entries.size(); ++i)
    {
        const auto& e = entries[(size_t) i];
        const bool c = cat.isEmpty() || (cat == "Favorites" ? isFavourite (e) : cat == "User" ? e.isUser() : e.category == cat);
        if (c && (search.trim().isEmpty() || (e.name + " " + e.category).containsIgnoreCase (search.trim()))) r.push_back (i);
    }
    return r;
}

ParamArray PresetManager::capture() const
{
    ParamArray a {}; int i = 0;
    for (auto& d : ParameterManager::defs()) a[(size_t) i++] = state.getRawParameterValue (d.id)->load();
    return a;
}

void PresetManager::apply (const ParamArray& v, bool includeSession)
{
    onChange();                                            // engine fades around the jump
    loading.store (true, std::memory_order_release);
    int i = -1;
    for (auto& d : ParameterManager::defs())
    {
        ++i;
        if (! includeSession && isSessionParameter (i)) continue;
        auto* p = state.getParameter (d.id);
        const float n = p->convertTo0to1 (d.clampValue (v[(size_t) i]));
        if (std::abs (p->getValue() - n) > 1.0e-7f) p->setValueNotifyingHost (n);
    }
    loading.store (false, std::memory_order_release);
}

void PresetManager::loadFactory (int f)
{
    auto a = ParameterManager::defaults();
    parsePresetValues (factoryPresets()[(size_t) f].values, a);
    apply (a, false);
    current = f; name = entries[(size_t) f].name; category = entries[(size_t) f].category;
    sendChangeMessage();
}

bool PresetManager::load (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) entries.size())) return false;
    const auto e = entries[(size_t) index];
    if (! e.isUser()) { loadFactory (e.factory); return true; }
    auto a = ParameterManager::defaults(); juce::String n;
    if (fromJson (e.file.loadFileAsString(), a, n).failed()) return false;
    apply (a, false); current = index; name = e.name; category = "User"; sendChangeMessage();
    return true;
}

void PresetManager::step (int delta, const std::vector<int>& in)
{
    if (in.empty()) return;
    const auto it = std::find (in.begin(), in.end(), current); const int n = (int) in.size();
    const int at = it == in.end() ? (delta > 0 ? -1 : 0) : (int) (it - in.begin());
    load (in[(size_t) (((at + delta) % n + n) % n)]);
}

juce::var PresetManager::toJson (const ParamArray& v, const juce::String& n, const juce::String& c, bool perfOnly)
{
    auto* vals = new juce::DynamicObject(); int i = -1;
    for (auto& d : ParameterManager::defs()) { ++i; if (isSessionParameter (i) || (perfOnly && d.group != Group::Perf)) continue; vals->setProperty (juce::Identifier (d.id), (double) v[(size_t) i]); }
    auto* o = new juce::DynamicObject();
    o->setProperty ("format", perfOnly ? "AERONA performance" : "AERONA preset"); o->setProperty ("version", formatVersion);
    o->setProperty ("name", n); o->setProperty ("category", c); o->setProperty ("values", juce::var (vals));
    return juce::var (o);
}

juce::Result PresetManager::fromJson (const juce::String& text, ParamArray& out, juce::String& n)
{
    juce::var j; const auto r = juce::JSON::parse (text, j);
    if (r.failed()) return juce::Result::fail ("This file is not a readable AERONA preset.");
    if (! j["format"].toString().startsWith ("AERONA") || j["values"].getDynamicObject() == nullptr) return juce::Result::fail ("This file is not an AERONA preset.");
    n = j["name"].toString();
    // Missing values keep what the caller supplied; IDs from newer versions are skipped.
    for (auto& p : j["values"].getDynamicObject()->getProperties())
        if (const int i = ParameterManager::find (p.name.toString().toStdString()); i >= 0) out[(size_t) i] = ParameterManager::defs()[(size_t) i].clampValue ((float) p.value);
    return juce::Result::ok();
}

static juce::Result write (const juce::File& f, const juce::var& v)
{
    if (const auto r = f.getParentDirectory().createDirectory(); r.failed()) return r;
    return f.replaceWithText (juce::JSON::toString (v)) ? juce::Result::ok() : juce::Result::fail ("Could not write " + f.getFullPathName());
}

juce::Result PresetManager::saveUser (const juce::String& n)
{
    const auto safe = juce::File::createLegalFileName (n.trim());
    if (safe.isEmpty()) return juce::Result::fail ("Give the preset a name first.");
    const auto file = userFolder().getChildFile (safe + extension);
    if (const auto r = write (file, toJson (capture(), safe, "User", false)); r.failed()) return r;
    rescan();
    for (int i = 0; i < (int) entries.size(); ++i) if (entries[(size_t) i].file == file) current = i;
    name = safe; category = "User"; sendChangeMessage();
    return juce::Result::ok();
}

bool PresetManager::removeUser (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) entries.size()) || ! entries[(size_t) index].isUser()) return false;
    const bool ok = entries[(size_t) index].file.moveToTrash() || entries[(size_t) index].file.deleteFile();
    rescan(); if (current >= (int) entries.size() || index <= current) current = -1;
    sendChangeMessage(); return ok;
}

juce::Result PresetManager::importFile (const juce::File& f)
{
    auto a = ParameterManager::defaults(); juce::String n;
    if (const auto r = fromJson (f.loadFileAsString(), a, n); r.failed()) return r;
    apply (a, false);
    return saveUser (n.isNotEmpty() ? n : f.getFileNameWithoutExtension());
}
juce::Result PresetManager::exportFile (const juce::File& f) const { return write (f.withFileExtension (extension), toJson (capture(), name, category, false)); }

static juce::String favKey (const PresetManager::Entry& e) { return (e.isUser() ? "user:" : "factory:") + e.name; }
bool PresetManager::isFavourite (const Entry& e) const { return favourites.contains (favKey (e)); }
void PresetManager::toggleFavourite (const Entry& e)
{
    if (isFavourite (e)) favourites.removeString (favKey (e)); else favourites.add (favKey (e));
    userFolder().createDirectory(); userFolder().getChildFile ("favourites.txt").replaceWithText (favourites.joinIntoString ("\n")); sendChangeMessage();
}

bool PresetManager::loadPerformance (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) perfEntries.size())) return false;
    const auto& e = perfEntries[(size_t) index];
    auto now = capture(); const auto def = ParameterManager::defaults(); int i = -1;
    for (auto& d : ParameterManager::defs()) { ++i; if (d.group == Group::Perf && ! isSessionParameter (i)) now[(size_t) i] = def[(size_t) i]; }
    if (e.isUser()) { juce::String n; if (fromJson (e.file.loadFileAsString(), now, n).failed()) return false; }
    else parsePresetValues (factoryPerformances()[(size_t) e.factory].values, now);
    apply (now, false); sendChangeMessage(); return true;
}
juce::Result PresetManager::savePerformance (const juce::String& n)
{
    const auto safe = juce::File::createLegalFileName (n.trim());
    if (safe.isEmpty()) return juce::Result::fail ("Give the configuration a name first.");
    const auto r = write (userFolder().getChildFile (safe + perfExtension), toJson (capture(), safe, "User", true));
    rescan(); sendChangeMessage(); return r;
}

void PresetManager::randomise (Randomizer::Mode m)
{
    auto a = capture(); Randomizer::apply (a, m, locks, (std::uint32_t) random.nextInt()); apply (a, false);
    if (! name.endsWith ("*")) name << " *";
    sendChangeMessage();
}
juce::StringArray PresetManager::lockedIds() const { juce::StringArray r; int i = 0; for (auto& d : ParameterManager::defs()) if (locks[(size_t) i++]) r.add (d.id); return r; }
void PresetManager::setLockedIds (const juce::StringArray& ids) { locks.reset(); for (auto& s : ids) if (const int i = ParameterManager::find (s.toStdString()); i >= 0) locks[(size_t) i] = true; sendChangeMessage(); }

void PresetManager::restoreIdentity (const juce::String& n, const juce::String& c)
{
    name = n; category = c; current = -1;
    for (int i = 0; i < (int) entries.size(); ++i) if (entries[(size_t) i].name == n.upToFirstOccurrenceOf (" *", false, false) && entries[(size_t) i].category == c) current = i;
    sendChangeMessage();
}
