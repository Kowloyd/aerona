#pragma once
#include "../Presets/PresetBrowser.h"

struct PresetView final : Page, private juce::ChangeListener
{
    explicit PresetView (GuiContext& c) : Page (c), pm (c.proc.presets)
    {
        names = juce::StringArray { "All presets", "Favorites", "User" }; names.addArray (PresetManager::categories());
        for (auto* l : { &cats, &list, &perf })
            addAndMakeVisible (l);
        addAndMakeVisible (search); addAndMakeVisible (field); search.setTextToShowWhenEmpty ("Search by name or category", theme::silver); field.setTextToShowWhenEmpty ("New name", theme::silver); for (auto* t : { &search, &field }) { t->setFont (theme::body (18)); t->setIndents (8, 5); }
        search.onTextChange = [this] { refresh(); }; cats.picked = [this] (int i) { category = i; refresh(); }; list.stars = true; list.picked = [this] (int i) { pm.load (shown[(size_t) i]); }; list.starred = [this] (int i) { pm.toggleFavourite (pm.all()[(size_t) shown[(size_t) i]]); }; perf.picked = [this] (int i) { if (pm.loadPerformance (i)) say ("Performance configuration recalled: " + pm.performances()[(size_t) i].name); };
        button ("Save Preset", [this] { report (pm.saveUser (field.getText()), "Preset saved"); }); button ("Delete", [this] { remove(); }); button ("Import", [this] { choose (true); }); button ("Export", [this] { choose (false); }); button ("Save Performance", [this] { report (pm.savePerformance (field.getText()), "Performance configuration saved"); });
        const char* rn[] = { "Subtle", "Character", "Experimental", "Full" }; for (int i = 0; i < 4; ++i) button (rn[i], [this, i] { pm.randomise ((aerona::Randomizer::Mode) i); say ("Randomised. Locked controls kept their values."); }); button ("Release All Locks", [this] { pm.clearLocks(); });
        pm.addChangeListener (this); refresh();
    }
    ~PresetView() override { pm.removeChangeListener (this); }
    void button (const juce::String& n, std::function<void()> f) { auto b = std::make_unique<juce::TextButton> (n); b->onClick = std::move (f); addAndMakeVisible (*b); btn.push_back (std::move (b)); }
    void say (const juce::String& s) { message = s; repaint (rightInfo); }
    void report (const juce::Result& r, const juce::String& ok) { say (r.wasOk() ? ok : r.getErrorMessage()); if (r.wasOk()) field.clear(); }
    void remove()
    {
        const int i = pm.currentIndex(); if (! juce::isPositiveAndBelow (i, (int) pm.all().size()) || ! pm.all()[(size_t) i].isUser()) { say ("Only user presets can be deleted."); return; }
        juce::Component::SafePointer<PresetView> self (this); juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Delete preset").withMessage ("Delete \"" + pm.all()[(size_t) i].name + "\"? The file moves to the trash.").withButton ("Delete").withButton ("Keep").withAssociatedComponent (this), [self, i] (int r) { if (self && r == 1) { self->pm.removeUser (i); self->say ("Preset deleted"); } });
    }
    void choose (bool in)
    {
        chooser = std::make_unique<juce::FileChooser> (in ? "Import preset" : "Export preset", PresetManager::userFolder().getChildFile (in ? juce::String() : pm.currentName() + PresetManager::extension), "*.aerona"); const int fl = in ? juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles : juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting;
        chooser->launchAsync (fl, [this, in] (const juce::FileChooser& f) { const auto file = f.getResult(); if (file == juce::File()) return; report (in ? pm.importFile (file) : pm.exportFile (file), in ? "Preset imported" : "Preset exported"); });
    }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void refresh()
    {
        std::vector<BrowserList::Row> r; for (int i = 0; i < names.size(); ++i) r.push_back ({ names[i], juce::String (pm.filter (i == 0 ? juce::String() : names[i], {}).size()), false, i == category }); cats.set (std::move (r)); shown = pm.filter (category == 0 ? juce::String() : names[category], search.getText()); r.clear();
        for (int i : shown) { const auto& e = pm.all()[(size_t) i]; r.push_back ({ e.name, category == 0 || category == 1 ? e.category : juce::String(), pm.isFavourite (e), i == pm.currentIndex() }); } list.set (std::move (r)); const auto it = std::find (shown.begin(), shown.end(), pm.currentIndex()); if (it != shown.end()) list.scrollToEnsureRowIsOnscreen ((int) (it - shown.begin())); r.clear(); for (auto& e : pm.performances()) r.push_back ({ e.name, e.category }); perf.set (std::move (r)); repaint();
    }
    void paint (juce::Graphics& g) override
    {
        auto pane = [&] (juce::Rectangle<int> r, const juce::String& t, juce::Colour c) { theme::drawTablet (g, r.toFloat(), c); g.setFont (theme::gothic (25)); g.setColour (theme::bone); g.drawText (t, r.getX() + 14, r.getY() + 5, r.getWidth() - 28, 26, juce::Justification::left); };
        pane ({ 14, 4, 250, 648 }, "Collections", theme::candle); pane ({ 272, 4, 440, 648 }, "Presets", theme::reed); pane ({ 720, 4, 416, 170 }, "Keep", theme::candle); pane ({ 720, 182, 416, 150 }, "Random", theme::morph); pane ({ 720, 340, 416, 312 }, "Performance Configurations", theme::perf);
        g.setFont (theme::body (18)); g.setColour (theme::silver); g.drawFittedText (pm.lockedIds().isEmpty() ? "Right-click any control to lock it before randomising." : (pm.lockedIds().size() == 1 ? juce::String ("1 locked control keeps its value.") : juce::String (pm.lockedIds().size()) + " locked controls keep their values."), 734, 296, 250, 30, juce::Justification::centredLeft, 2); g.setColour (theme::candle); g.drawFittedText (message, 800, 8, 322, 24, juce::Justification::centredRight, 1, .7f);
        if (shown.empty()) { g.setColour (theme::silver); g.setFont (theme::body (18)); g.drawFittedText (category == 2 ? "Nothing here yet. Name the current sound on the right and save it." : category == 1 ? "No favorites yet. Click the star beside a preset." : "No preset matches this search.", 300, 120, 384, 60, juce::Justification::centred, 2); }
    }
    void resized() override
    {
        cats.setBounds (22, 40, 234, 604); search.setBounds (282, 40, 420, 32); list.setBounds (280, 80, 424, 564); perf.setBounds (728, 376, 400, 268); field.setBounds (732, 40, 392, 32);
        btn[0]->setBounds (732, 80, 126, 32); btn[4]->setBounds (866, 80, 150, 32); btn[1]->setBounds (1024, 80, 100, 32); btn[2]->setBounds (732, 120, 126, 32); btn[3]->setBounds (866, 120, 150, 32); for (int i = 0; i < 4; ++i) btn[(size_t) (5 + i)]->setBounds (732 + i * 99, 222, 94, 34); btn[9]->setBounds (984, 290, 140, 32); rightInfo = { 720, 4, 416, 34 }; refresh();
    }
    PresetManager& pm; BrowserList cats { "Collections", 34 }, list { "Presets", 29 }, perf { "Performance configurations", 27 }; juce::TextEditor search, field; std::vector<std::unique_ptr<juce::TextButton>> btn; juce::StringArray names; int category = 0; std::vector<int> shown; juce::String message; juce::Rectangle<int> rightInfo; std::unique_ptr<juce::FileChooser> chooser;
};
