#include "PluginEditor.h"

struct AeronaCanvas::Tabs final : juce::Component
{
    AeronaCanvas& c; int hover = -1; explicit Tabs (AeronaCanvas& o) : c (o) { setTitle ("Pages"); }
    static constexpr const char* names[N] = { "Main", "Reed", "Air", "Bellows", "Mechanics", "Morph", "Extended", "Perform", "Modulate", "Rhythm", "Effects", "Presets" };
    juce::Rectangle<float> tab (int i) const { const float w = (float) (getWidth() - 28) / N; return { 14 + w * (float) i, 0, w, (float) getHeight() }; }
    void paint (juce::Graphics& g) override
    {
        static const juce::Colour k[N] = { theme::candle, theme::reed, theme::air, theme::reed, theme::perf, theme::morph, theme::reed, theme::perf, theme::air, theme::morph, theme::air, theme::candle };
        for (int i = 0; i < N; ++i) { const auto r = tab (i).reduced (3, 0); const bool on = c.page == i; const auto p = theme::arch (r.withTrimmedTop (on ? 0.0f : 5.0f).withHeight (r.getHeight() + 12), 15); g.setColour (on ? theme::slab : theme::night.withAlpha (.75f)); g.fillPath (p); g.setColour (on ? k[i].brighter (.2f) : i == hover ? theme::ironHi : theme::iron); g.strokePath (p, juce::PathStrokeType (on ? 2.0f : 1.0f)); g.setFont (theme::gothic (22)); g.setColour (on ? theme::bone : i == hover ? theme::bone.withAlpha (.9f) : theme::silver); g.drawText (names[i], r.withTrimmedTop (10), juce::Justification::centred); }
    }
    void mouseMove (const juce::MouseEvent& e) override { hover = juce::jlimit (0, N - 1, (int) ((e.position.x - 14) / tab (0).getWidth())); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override { c.showPage (juce::jlimit (0, N - 1, (int) ((e.position.x - 14) / tab (0).getWidth()))); }
};

/** Hold to hear the patch without a controller: a C minor chord. */
struct AeronaCanvas::Bell final : juce::Component
{
    AeronaProcessor& p; bool down = false; explicit Bell (AeronaProcessor& q) : p (q) { setTitle ("Audition: hold to hear a chord"); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1); const auto t = theme::tablet (r, 6); g.setColour (down ? theme::leather : theme::slab); g.fillPath (t); g.setColour (isMouseOver() ? theme::candle : theme::iron); g.strokePath (t, juce::PathStrokeType (1.2f)); const float x = r.getX() + 20, y = r.getCentreY(); juce::Path b; b.startNewSubPath (x, y - 11); b.cubicTo (x + 9, y - 10, x + 5, y + 2, x + 11, y + 7); b.lineTo (x - 11, y + 7); b.cubicTo (x - 5, y + 2, x - 9, y - 10, x, y - 11); b.addEllipse (x - 2.5f, y + 7.5f, 5, 4); g.setColour (down ? theme::candle : theme::silver); g.fillPath (b); g.setFont (theme::bold (19)); g.setColour (theme::bone); g.drawText ("Audition", r.withTrimmedLeft (38), juce::Justification::centredLeft);
    }
    void mouseDown (const juce::MouseEvent&) override { down = true; p.audition = true; repaint(); }
    void mouseUp (const juce::MouseEvent&) override { down = false; p.audition = false; repaint(); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    ~Bell() override { p.audition = false; }
};

AeronaCanvas::AeronaCanvas (AeronaProcessor& p) : proc (p), ctx { p, [this] (const juce::String& s) { if (s != status) { status = s; repaint (0, H - 28, W, 28); } } }, wall (theme::wall (W, H))
{
    setOpaque (true); tabs = std::make_unique<Tabs> (*this); bell = std::make_unique<Bell> (p); addAndMakeVisible (*tabs); addAndMakeVisible (*bell);
    for (auto* b : { &prev, &next, &scale }) addAndMakeVisible (b);
    auto all = [this] { return proc.presets.filter ({}, {}); }; prev.onClick = [this, all] { proc.presets.step (-1, all()); }; next.onClick = [this, all] { proc.presets.step (1, all()); }; prev.setTitle ("Previous preset"); next.setTitle ("Next preset"); scale.setTitle ("Interface scale");
    scale.onClick = [this] { juce::PopupMenu m; for (int s : { 75, 90, 100, 110, 125, 150 }) m.addItem (s, juce::String (s) + " %", true, juce::roundToInt (proc.editorScale * 100) == s); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (scale), [this] (int r) { if (r > 0 && onScale) onScale ((float) r / 100.0f); }); };
    proc.presets.addChangeListener (this); setSize (W, H); showPage (0); startTimerHz (30);
}
AeronaCanvas::~AeronaCanvas() { stopTimer(); proc.presets.removeChangeListener (this); }

void AeronaCanvas::showPage (int i)
{
    if (i == page) return;
    auto& s = pages[(size_t) i];
    if (s == nullptr)
    {
        switch (i) { case 0: s = std::make_unique<MainView> (ctx); break; case 1: s = std::make_unique<ReedView> (ctx); break; case 2: s = std::make_unique<AirView> (ctx); break; case 3: s = std::make_unique<BellowsPage> (ctx); break; case 4: s = std::make_unique<MechanicsView> (ctx); break; case 5: s = std::make_unique<MorphView> (ctx); break; case 6: s = std::make_unique<RiftView> (ctx); break; case 7: s = std::make_unique<PerformanceView> (ctx); break; case 8: s = std::make_unique<ModulationView> (ctx); break; case 9: s = std::make_unique<SequencerView> (ctx); break; case 10: s = std::make_unique<EffectsView> (ctx); break; default: s = std::make_unique<PresetView> (ctx); break; }
        addChildComponent (*s); s->setBounds (0, 98, W, 656);
    }
    if (page >= 0) pages[(size_t) page]->setVisible (false);
    page = i; s->setVisible (true); s->tick(); tabs->repaint();
}

void AeronaCanvas::paint (juce::Graphics& g)
{
    g.drawImageAt (wall, 0, 0); g.setGradientFill ({ juce::Colour (0xff241f2c), 0, 0, juce::Colour (0xff131017), 0, 58, false }); g.fillRect (0, 0, W, 58); g.setColour (theme::iron); g.drawHorizontalLine (58, 0, W);
    g.setFont (theme::gothic (54)); g.setColour (juce::Colours::black); g.drawText ("Aerona", 18, 3, 230, 54, juce::Justification::centredLeft); g.setColour (theme::bone); g.drawText ("Aerona", 16, 1, 230, 54, juce::Justification::centredLeft);
    const juce::Rectangle<float> name (372, 9, 406, 40); g.setColour (theme::night); g.fillPath (theme::tablet (name, 7)); g.setColour (theme::iron); g.strokePath (theme::tablet (name, 7), juce::PathStrokeType (1.2f)); g.setFont (theme::gothic (27)); g.setColour (theme::candle); g.drawText (proc.presets.currentName(), name.reduced (16, 0).withTrimmedBottom (1), juce::Justification::centredLeft); g.setFont (theme::body (17)); g.setColour (theme::silver); g.drawText (proc.presets.currentCategory(), name.reduced (16, 0), juce::Justification::centredRight);
    g.setColour (theme::night.withAlpha (.9f)); g.fillRect (0, H - 24, W, 24); g.setFont (theme::body (18)); g.setColour (status.isEmpty() ? theme::silver.withAlpha (.75f) : theme::bone); g.drawText (status.isEmpty() ? (proc.learningParam() >= 0 ? "MIDI learn   move a controller now to take over " + proc.param (proc.learningParam()).getName (64) : juce::String ("Right-click a control for MIDI learn, lock and reset. Double-click returns it to its default.")) : status, 16, H - 24, 700, 24, juce::Justification::centredLeft);
    auto& t = proc.engine.telemetry; g.setColour (theme::silver); g.drawText (juce::String (t.voices.load()) + " / 16 voices     CPU " + juce::String (juce::roundToInt (proc.cpuLoad.load() * 100)) + " %     MIDI", W - 330, H - 24, 288, 24, juce::Justification::centredRight); g.setColour (midiGlow > 0 ? theme::candle : theme::iron); g.fillPath (theme::arch ({ (float) W - 32, (float) H - 19, 9, 14 }));
}
void AeronaCanvas::resized() { tabs->setBounds (0, 62, W, 36); prev.setBounds (330, 13, 34, 32); next.setBounds (786, 13, 34, 32); bell->setBounds (836, 11, 122, 36); scale.setBounds (1056, 13, 80, 32); }
void AeronaCanvas::timerCallback()
{
    if (page >= 0) pages[(size_t) page]->tick();
    const int m = proc.midiActivity.load(); if (m != lastMidi) { lastMidi = m; midiGlow = 5; } else if (midiGlow > 0) --midiGlow;
    scale.setButtonText (juce::String (juce::roundToInt (proc.editorScale * 100)) + " %"); repaint (W - 330, H - 24, 330, 24);
}

AeronaEditor::AeronaEditor (AeronaProcessor& p) : AudioProcessorEditor (p), canvas (p), proc (p)
{
    setLookAndFeel (&look); addAndMakeVisible (canvas); const float s = p.editorScale; limits.setFixedAspectRatio ((double) AeronaCanvas::W / AeronaCanvas::H); limits.setSizeLimits (juce::roundToInt (AeronaCanvas::W * .75), juce::roundToInt (AeronaCanvas::H * .75), juce::roundToInt (AeronaCanvas::W * 1.5), juce::roundToInt (AeronaCanvas::H * 1.5));
    canvas.onScale = [this] (float v) { setSize (juce::roundToInt (AeronaCanvas::W * v), juce::roundToInt (AeronaCanvas::H * v)); }; setConstrainer (&limits); setResizable (true, true); setSize (juce::roundToInt (AeronaCanvas::W * s), juce::roundToInt (AeronaCanvas::H * s));
}
AeronaEditor::~AeronaEditor() { setLookAndFeel (nullptr); }
void AeronaEditor::resized() { const float s = (float) getWidth() / AeronaCanvas::W; proc.editorScale = s; canvas.setTransform (juce::AffineTransform::scale (s)); canvas.setTopLeftPosition (0, 0); }
