#pragma once
#include "../../Plugin/PluginProcessor.h"
#include "Theme.h"

struct GuiContext { AeronaProcessor& proc; std::function<void (const juce::String&)> status; };

/** Shared behaviour of all parameter widgets: status line, lock and reset menu. */
struct ParamUi
{
    GuiContext& ctx; int id;
    juce::RangedAudioParameter& par() const { return ctx.proc.param (id); }
    juce::String readout() const { const int cc = ctx.proc.ccFor (id); return par().getName (64) + "   " + par().getCurrentValueAsText() + (cc >= 0 ? "   CC " + juce::String (cc) : juce::String()); }
    void hover (bool in) const { ctx.status (in ? readout() : juce::String()); }
    void menu (juce::Component& c) const
    {
        juce::PopupMenu m; const bool lk = ctx.proc.presets.isLocked (id); m.addSectionHeader (par().getName (64));
        m.addItem (1, "Lock from Random", true, lk); m.addItem (2, "Reset to default"); m.addSeparator(); m.addItem (3, "MIDI learn"); const int cc = ctx.proc.ccFor (id); m.addItem (4, cc >= 0 ? "Forget CC " + juce::String (cc) : juce::String ("No controller assigned"), cc >= 0);
        auto say = ctx.status;
        auto& pr = ctx.proc; const int i = id;
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&c), [&pr, i, say] (int r) { if (r == 3) { pr.learn (i); say ("MIDI learn   move a controller now to take over " + pr.param (i).getName (64)); } if (r == 4) pr.forget (i); if (r == 1) pr.presets.setLocked (i, ! pr.presets.isLocked (i)); if (r == 2) { auto& p = pr.param (i); p.beginChangeGesture(); p.setValueNotifyingHost (p.getDefaultValue()); p.endChangeGesture(); } });
    }
    static void padlock (juce::Graphics& g, float x, float y) { g.setColour (theme::candle); g.fillRoundedRectangle (x, y + 4, 8, 6, 1); juce::Path p; p.addCentredArc (x + 4, y + 4, 2.6f, 3.4f, 0, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true); g.strokePath (p, juce::PathStrokeType (1.3f)); }
};

/** Wrought-iron knob: cusped rim, lancet pointer, glass-coloured travel. */
class Knob final : public juce::Slider, public ParamUi
{
public:
    Knob (GuiContext& c, int id_, juce::Colour col, juce::String label = {}) : ParamUi { c, id_ }, colour (col), caption (label.isEmpty() ? shortName (id_) : label)
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0); setMouseDragSensitivity (190);
        attach = std::make_unique<juce::SliderParameterAttachment> (par(), *this); setDoubleClickReturnValue (true, par().convertFrom0to1 (par().getDefaultValue()));
        setPopupMenuEnabled (false); setTitle (par().getName (64)); onValueChange = [this] { if (isMouseOverOrDragging()) hover (true); };
    }
    static juce::String shortName (int id) { return juce::String (aerona::ParameterManager::defs()[(size_t) id].name); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat(); const auto text = r.removeFromBottom (19); const float d = juce::jmin (100.0f, juce::jmin (r.getWidth(), r.getHeight()) - 2); const auto c = r.getCentre(); const float R = d * .5f;
        const float a0 = juce::degreesToRadians (-135.0f), a1 = -a0, pos = (float) valueToProportionOfLength (getValue()), a = a0 + (a1 - a0) * pos;
        const bool bi = getMinimum() < 0 && getMaximum() > 0; const float z = bi ? a0 + (a1 - a0) * (float) valueToProportionOfLength (0) : a0; const bool hot = isMouseOverOrDragging() || hasKeyboardFocus (true);
        juce::Path tr; tr.addCentredArc (c.x, c.y, R - 1.5f, R - 1.5f, 0, a0, a1, true); g.setColour (juce::Colours::black.withAlpha (.65f)); g.strokePath (tr, juce::PathStrokeType (3.2f));
        if (std::abs (a - z) > .01f) { juce::Path v; v.addCentredArc (c.x, c.y, R - 1.5f, R - 1.5f, 0, juce::jmin (a, z), juce::jmax (a, z), true); g.setColour (colour.brighter (hot ? .45f : .15f)); g.strokePath (v, juce::PathStrokeType (2.6f)); }
        juce::Path body; const float rr = R - 5.5f; for (int i = 0; i <= 96; ++i) { const float t = (float) i / 96 * juce::MathConstants<float>::twoPi, q = rr * (0.93f + .07f * std::abs (std::sin (t * 6 + a * 6))); const juce::Point<float> p (c.x + q * std::sin (t), c.y - q * std::cos (t)); if (i == 0) body.startNewSubPath (p); else body.lineTo (p); } body.closeSubPath();
        g.setGradientFill ({ juce::Colour (0xff46404f), c.x - rr * .5f, c.y - rr, juce::Colour (0xff121016), c.x + rr * .4f, c.y + rr, false }); g.fillPath (body); g.setColour (hot ? theme::ironHi.brighter (.25f) : juce::Colours::black.withAlpha (.8f)); g.strokePath (body, juce::PathStrokeType (1.1f));
        const float in = rr * .68f; g.setGradientFill ({ juce::Colour (0xff1b1822), c.x, c.y - in, juce::Colour (0xff302b39), c.x, c.y + in, false }); g.fillEllipse (c.x - in, c.y - in, in * 2, in * 2);
        juce::Path pt; pt.startNewSubPath (0, -rr + 1.5f); pt.quadraticTo (rr * .17f, -rr * .62f, rr * .07f, -rr * .22f); pt.lineTo (-rr * .07f, -rr * .22f); pt.quadraticTo (-rr * .17f, -rr * .62f, 0, -rr + 1.5f); pt.closeSubPath();
        g.setColour (hot ? theme::candle : theme::bone); g.fillPath (pt, juce::AffineTransform::rotation (a).translated (c.x, c.y));
        g.setFont (theme::body (17.5f)); g.setColour (hot ? theme::candle : theme::silver.brighter (.15f)); g.drawFittedText (hot ? par().getCurrentValueAsText() : caption, text.toNearestInt(), juce::Justification::centred, 1, .72f);
        if (ctx.proc.presets.isLocked (id)) padlock (g, r.getRight() - 11, r.getY());
    }
    void mouseEnter (const juce::MouseEvent& e) override { juce::Slider::mouseEnter (e); hover (true); repaint(); }
    void mouseExit (const juce::MouseEvent& e) override  { juce::Slider::mouseExit (e); hover (false); repaint(); }
    void mouseDown (const juce::MouseEvent& e) override  { if (e.mods.isPopupMenu()) menu (*this); else juce::Slider::mouseDown (e); }
    void mouseDrag (const juce::MouseEvent& e) override  { if (! e.mods.isPopupMenu()) juce::Slider::mouseDrag (e); }
private:
    juce::Colour colour; juce::String caption; std::unique_ptr<juce::SliderParameterAttachment> attach;
};

class Choice final : public juce::Component, public ParamUi
{
public:
    Choice (GuiContext& c, int id_, juce::String label = {}) : ParamUi { c, id_ }, caption (label.isEmpty() ? Knob::shortName (id_) : label)
    {
        int i = 1; for (auto& s : aerona::ParameterManager::defs()[(size_t) id].choices) box.addItem (juce::String (s), i++);
        addAndMakeVisible (box); attach = std::make_unique<juce::ComboBoxParameterAttachment> (par(), box); box.setTitle (par().getName (64)); box.addMouseListener (this, true); box.setScrollWheelEnabled (true);
    }
    void resized() override { auto r = getLocalBounds(); if (caption != "-") { const auto g = r.withSizeKeepingCentre (r.getWidth() - 4, juce::jmin (r.getHeight(), 50)); box.setBounds (g.withHeight (29)); } else box.setBounds (r); }
    void paint (juce::Graphics& g) override
    {
        if (caption != "-") { g.setFont (theme::body (17.5f)); g.setColour (theme::silver.brighter (.15f)); g.drawFittedText (caption, 0, box.getBottom() + 1, getWidth(), 19, juce::Justification::centred, 1, .75f); }
        if (ctx.proc.presets.isLocked (id)) padlock (g, (float) getWidth() - 11, 0);
    }
    void mouseEnter (const juce::MouseEvent&) override { hover (true); }
    void mouseExit (const juce::MouseEvent&) override  { hover (false); }
    void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) { box.hidePopup(); menu (*this); } }
private:
    juce::ComboBox box; juce::String caption; std::unique_ptr<juce::ComboBoxParameterAttachment> attach;
};

/** On/off as a small lancet window: lit from behind when on. */
class Lamp final : public juce::Button, public ParamUi
{
public:
    Lamp (GuiContext& c, int id_, juce::Colour col, juce::String label = {}, bool wide = false) : juce::Button (label), ParamUi { c, id_ }, colour (col), caption (label.isEmpty() ? Knob::shortName (id_) : label), sideways (wide)
    { setClickingTogglesState (true); attach = std::make_unique<juce::ButtonParameterAttachment> (par(), *this); setTitle (par().getName (64)); }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        auto r = getLocalBounds().toFloat(); juce::Rectangle<float> win, label;
        if (sideways) { win = r.removeFromLeft (20).withSizeKeepingCentre (15, juce::jmin (25.0f, r.getHeight() - 3)); label = r.withTrimmedLeft (6); }
        else { label = r.removeFromBottom (19); win = r.withSizeKeepingCentre (22, juce::jmin (36.0f, r.getHeight() - 4)); }
        const auto p = theme::arch (win); const bool on = getToggleState();
        if (on) { g.setGradientFill ({ theme::candle.withAlpha (.34f), win.getCentreX(), win.getCentreY(), theme::candle.withAlpha (0.0f), win.getCentreX() + win.getHeight() * .95f, win.getCentreY(), true }); g.fillEllipse (win.withSizeKeepingCentre (win.getHeight() * 1.9f, win.getHeight() * 1.9f)); }
        if (on) g.setGradientFill ({ theme::candle.brighter (.45f), win.getCentreX(), win.getBottom(), colour, win.getCentreX(), win.getY(), false }); else g.setColour (theme::night);
        g.fillPath (p); g.setColour (over || hasKeyboardFocus (true) ? theme::candle : theme::ironHi); g.strokePath (p, juce::PathStrokeType (1.3f)); g.drawLine (win.getCentreX(), win.getY() + 3, win.getCentreX(), win.getBottom(), .9f);
        g.setFont (sideways ? (getWidth() > 110 ? theme::gothic (24) : theme::body (17)) : theme::body (17.5f)); g.setColour (on ? theme::bone : theme::silver); g.drawFittedText (caption, label.toNearestInt(), sideways ? juce::Justification::centredLeft : juce::Justification::centred, 1, .72f);
        if (ctx.proc.presets.isLocked (id)) padlock (g, (float) getWidth() - 11, 0);
    }
    void mouseEnter (const juce::MouseEvent& e) override { juce::Button::mouseEnter (e); hover (true); }
    void mouseExit (const juce::MouseEvent& e) override  { juce::Button::mouseExit (e); hover (false); }
    void mouseDown (const juce::MouseEvent& e) override  { if (e.mods.isPopupMenu()) menu (*this); else juce::Button::mouseDown (e); }
    void mouseUp (const juce::MouseEvent& e) override    { if (! e.mods.isPopupMenu()) juce::Button::mouseUp (e); }
private:
    juce::Colour colour; juce::String caption; bool sideways; std::unique_ptr<juce::ButtonParameterAttachment> attach;
};

inline std::unique_ptr<juce::Component> makeControl (GuiContext& c, int id, juce::Colour col, const juce::String& label = {})
{
    switch (aerona::ParameterManager::defs()[(size_t) id].kind)
    {
        case aerona::Kind::Bool:   return std::make_unique<Lamp> (c, id, col, label);
        case aerona::Kind::Choice: return std::make_unique<Choice> (c, id, label);
        case aerona::Kind::Float: case aerona::Kind::Int: default:                   return std::make_unique<Knob> (c, id, col, label);
    }
}

/** Titled stone tablet holding parameters in a grid. Choices take two cells. */
class Section : public juce::Component
{
public:
    struct Item { int id; juce::String label; int span; Item (int i, juce::String l = {}, int s = 0) : id (i), label (std::move (l)), span (s) {} };
    Section (GuiContext& c, juce::String t, juce::Colour col, int columns, std::vector<Item> items, int headerParam = -1) : ctx (c), colour (col), title (std::move (t)), cols (columns)
    {
        if (headerParam >= 0) { header = std::make_unique<Lamp> (c, headerParam, col, title, true); addAndMakeVisible (*header); }
        setItems (std::move (items));
    }
    void setItems (std::vector<Item> items)
    {
        cells.clear(); for (auto& i : items) { const bool ch = aerona::ParameterManager::defs()[(size_t) i.id].kind == aerona::Kind::Choice; cells.push_back ({ makeControl (ctx, i.id, colour, i.label), i.span > 0 ? i.span : ch ? 2 : 1 }); addAndMakeVisible (*cells.back().c); }
        resized();
    }
    void paint (juce::Graphics& g) override
    {
        theme::drawTablet (g, getLocalBounds().toFloat(), colour);
        if (header == nullptr) { g.setFont (theme::gothic (25)); g.setColour (theme::bone); g.drawText (title, 14, 5, getWidth() - 28, 26, juce::Justification::centredLeft); }
    }
    void resized() override
    {
        if (header) header->setBounds (12, 6, getWidth() - 24, 26);
        auto r = area(); if (cells.empty() || r.getWidth() < 10) return;
        std::vector<std::pair<int, int>> at; int row = 0, col = 0; for (auto& c : cells) { const int s = juce::jmin (c.span, cols); if (col + s > cols) { ++row; col = 0; } at.push_back ({ row, col }); col += s; }
        const int rows = row + 1; const float cw = (float) r.getWidth() / (float) cols, ch = juce::jmin (cellHeight, (float) r.getHeight() / (float) rows), pad = ((float) r.getHeight() - ch * (float) rows) * .5f;
        for (size_t i = 0; i < cells.size(); ++i) cells[i].c->setBounds (juce::Rectangle<float> ((float) r.getX() + cw * (float) at[i].second, (float) r.getY() + pad + ch * (float) at[i].first, cw * (float) juce::jmin (cells[i].span, cols), ch).reduced (2, 2).toNearestInt());
    }
    float cellHeight = 84;
    virtual juce::Rectangle<int> area() const { return getLocalBounds().reduced (10, 6).withTrimmedTop (28); }
protected:
    GuiContext& ctx; juce::Colour colour; juce::String title; int cols; struct Cell { std::unique_ptr<juce::Component> c; int span; }; std::vector<Cell> cells; std::unique_ptr<Lamp> header;
};

/** Base of all pages; tick() runs at 30 Hz while visible. */
struct Page : juce::Component
{
    explicit Page (GuiContext& c) : ctx (c) {}
    virtual void tick() {}
    template <typename T, typename... A> T& put (A&&... a) { auto p = std::make_unique<T> (ctx, std::forward<A> (a)...); auto& r = *p; addAndMakeVisible (r); owned.push_back (std::move (p)); return r; }
    float value (int id) const { return ctx.proc.apvts.getRawParameterValue (aerona::ParameterManager::defs()[(size_t) id].id)->load(); }
    GuiContext& ctx; std::vector<std::unique_ptr<juce::Component>> owned;
};
