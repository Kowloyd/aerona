#pragma once
#include "../GUI/Components/Controls.h"

/** Generic list with click, double click and a painted favourite mark. */
struct BrowserList final : juce::ListBox, private juce::ListBoxModel
{
    struct Row { juce::String text, note; bool star = false, current = false; };
    BrowserList (juce::String title, int height) { setModel (this); setRowHeight (height); setTitle (title); setOutlineThickness (0); }
    std::vector<Row> rows; std::function<void (int)> picked; std::function<void (int)> starred; bool stars = false;
    void set (std::vector<Row> r) { rows = std::move (r); updateContent(); repaint(); }
    int getNumRows() override { return (int) rows.size(); }
    void paintListBoxItem (int i, juce::Graphics& g, int w, int h, bool sel) override
    {
        if (! juce::isPositiveAndBelow (i, (int) rows.size())) return;
        const auto& r = rows[(size_t) i]; if (r.current || sel) { g.setColour (r.current ? theme::leather : theme::iron.withAlpha (.5f)); g.fillRect (2, 1, w - 4, h - 2); }
        int x = 12; if (stars) { juce::Path p; p.addStar ({ 16, (float) h * .5f }, 4, 2.4f, 7); if (r.star) { g.setColour (theme::candle); g.fillPath (p); } else { g.setColour (theme::ironHi); g.strokePath (p, juce::PathStrokeType (1)); } x = 32; }
        g.setFont (theme::body (20)); g.setColour (r.current ? theme::bone : theme::bone.withAlpha (.86f)); g.drawText (r.text, x, 0, w - x - 8, h, juce::Justification::centredLeft); g.setFont (theme::body (17)); g.setColour (theme::silver); g.drawText (r.note, x, 0, w - x - 14, h, juce::Justification::centredRight);
    }
    void listBoxItemClicked (int i, const juce::MouseEvent& e) override { if (stars && e.x < 30) { if (starred) starred (i); } else if (picked) picked (i); }
    void returnKeyPressed (int i) override { if (picked && i >= 0) picked (i); }
    juce::String getNameForRow (int i) override { return juce::isPositiveAndBelow (i, (int) rows.size()) ? rows[(size_t) i].text : juce::String(); }
};
