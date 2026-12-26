#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

/** Night masonry, wrought iron and stained glass. Each engine owns one glass colour; candlelight means "active now". */
namespace theme
{
using juce::Colour;
inline const Colour night   { 0xff0f0d13 }, stone  { 0xff1a1720 }, slab { 0xff221e2a }, iron { 0xff3a3444 }, ironHi { 0xff57506a },
                    silver  { 0xffa39cb0 }, bone   { 0xffe6decf }, candle { 0xffe9a94b },
                    reed    { 0xffb52a3f }, air    { 0xff4a83ae }, morph { 0xff8a5fc2 }, perf { 0xff4f9278 }, leather { 0xff6d1626 };

inline juce::Typeface::Ptr face (int i)
{
    static const juce::Typeface::Ptr f[3] = {
        juce::Typeface::createSystemTypefaceFor (Assets::GrenzeGotischMedium_ttf, Assets::GrenzeGotischMedium_ttfSize),
        juce::Typeface::createSystemTypefaceFor (Assets::GrenzeMedium_ttf, Assets::GrenzeMedium_ttfSize),
        juce::Typeface::createSystemTypefaceFor (Assets::GrenzeBold_ttf, Assets::GrenzeBold_ttfSize) };
    return f[i];
}
inline juce::Font gothic (float h) { return juce::Font (juce::FontOptions (face (0)).withHeight (h)); }
inline juce::Font body (float h)   { return juce::Font (juce::FontOptions (face (1)).withHeight (h)); }
inline juce::Font bold (float h)   { return juce::Font (juce::FontOptions (face (2)).withHeight (h)); }

/** Equilateral pointed arch filling `r`. */
inline juce::Path arch (juce::Rectangle<float> r, float spring = -1)
{
    const float rise = spring >= 0 ? spring : juce::jmin (r.getHeight(), r.getWidth() * 0.78f), y = r.getY() + rise, cx = r.getCentreX();
    juce::Path p; p.startNewSubPath (r.getX(), r.getBottom()); p.lineTo (r.getX(), y);
    p.cubicTo (r.getX(), y - rise * .52f, cx - r.getWidth() * .20f, r.getY() + rise * .16f, cx, r.getY());
    p.cubicTo (cx + r.getWidth() * .20f, r.getY() + rise * .16f, r.getRight(), y - rise * .52f, r.getRight(), y);
    p.lineTo (r.getRight(), r.getBottom()); p.closeSubPath(); return p;
}
/** Panel outline with notched stone corners. */
inline juce::Path tablet (juce::Rectangle<float> r, float c = 9)
{
    juce::Path p; p.startNewSubPath (r.getX() + c, r.getY()); p.lineTo (r.getRight() - c, r.getY());
    p.quadraticTo (r.getRight() - c, r.getY() + c, r.getRight(), r.getY() + c); p.lineTo (r.getRight(), r.getBottom() - c);
    p.quadraticTo (r.getRight() - c, r.getBottom() - c, r.getRight() - c, r.getBottom()); p.lineTo (r.getX() + c, r.getBottom());
    p.quadraticTo (r.getX() + c, r.getBottom() - c, r.getX(), r.getBottom() - c); p.lineTo (r.getX(), r.getY() + c);
    p.quadraticTo (r.getX() + c, r.getY() + c, r.getX() + c, r.getY()); p.closeSubPath(); return p;
}
inline void drawTablet (juce::Graphics& g, juce::Rectangle<float> r, Colour glass)
{
    const auto p = tablet (r.reduced (1));
    g.setGradientFill ({ slab.withAlpha (.94f), r.getX(), r.getY(), stone.withAlpha (.94f), r.getX(), r.getBottom(), false }); g.fillPath (p);
    g.setColour (juce::Colours::black.withAlpha (.7f)); g.strokePath (p, juce::PathStrokeType (2.4f));
    g.setColour (iron.interpolatedWith (glass, .22f)); g.strokePath (p, juce::PathStrokeType (1.1f));
}
/** Weathered wall with a blind arcade; rendered once. */
inline juce::Image wall (int w, int h)
{
    juce::Image im (juce::Image::RGB, w, h, false);
    { juce::Image::BitmapData d (im, juce::Image::BitmapData::writeOnly); juce::Random r (7);
      std::vector<float> low ((size_t) ((w / 24 + 2) * (h / 24 + 2))); for (auto& x : low) x = r.nextFloat();
      const int lw = w / 24 + 2;
      for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
      {
          const int ix = x / 24, iy = y / 24; const float fx = (float) (x % 24) / 24, fy = (float) (y % 24) / 24;
          auto at = [&] (int a, int b) { return low[(size_t) (b * lw + a)]; };
          const float cloud = juce::jmap (fy, juce::jmap (fx, at (ix, iy), at (ix + 1, iy)), juce::jmap (fx, at (ix, iy + 1), at (ix + 1, iy + 1)));
          const float v = 0.80f + 0.26f * cloud + 0.12f * (r.nextFloat() - .5f) - 0.28f * (float) y / (float) h;
          d.setPixelColour (x, y, Colour ((juce::uint8) (20 * v), (juce::uint8) (17.5f * v), (juce::uint8) (25 * v)));
      } }
    juce::Graphics g (im);
    for (int i = 0; i < 7; ++i)
    {
        const juce::Rectangle<float> r ((float) (i * w) / 7.0f + 8, 84, (float) w / 7.0f - 16, (float) h);
        g.setColour (juce::Colours::black.withAlpha (.22f)); g.fillPath (arch (r));
        g.setColour (ironHi.withAlpha (.13f)); g.strokePath (arch (r), juce::PathStrokeType (2)); g.strokePath (arch (r.reduced (9, 0).withTrimmedTop (12)), juce::PathStrokeType (1));
    }
    return im;
}

class Look final : public juce::LookAndFeel_V4
{
public:
    Look()
    {
        setDefaultSansSerifTypeface (face (1));
        setColour (juce::PopupMenu::backgroundColourId, slab); setColour (juce::PopupMenu::textColourId, bone); setColour (juce::PopupMenu::headerTextColourId, silver);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, leather); setColour (juce::PopupMenu::highlightedTextColourId, bone);
        setColour (juce::ComboBox::textColourId, bone); setColour (juce::TextEditor::backgroundColourId, night); setColour (juce::TextEditor::textColourId, bone);
        setColour (juce::TextEditor::outlineColourId, iron); setColour (juce::TextEditor::focusedOutlineColourId, candle); setColour (juce::TextEditor::highlightColourId, leather); setColour (juce::CaretComponent::caretColourId, candle);
        setColour (juce::ListBox::backgroundColourId, night.withAlpha (.55f)); setColour (juce::ScrollBar::thumbColourId, ironHi); setColour (juce::AlertWindow::backgroundColourId, slab); setColour (juce::AlertWindow::textColourId, bone); setColour (juce::AlertWindow::outlineColourId, iron);
        setColour (juce::TextButton::textColourOffId, bone); setColour (juce::TextButton::textColourOnId, bone); setColour (juce::Label::textColourId, bone); setColour (juce::ResizableWindow::backgroundColourId, night);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return body (18.5f); }
    juce::Font getPopupMenuFont() override { return body (19); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return body (18); }
    juce::Font getAlertWindowMessageFont() override { return body (17); }
    juce::Font getAlertWindowTitleFont() override { return gothic (26); }
    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b) override
    {
        const juce::Rectangle<float> r (.5f, .5f, (float) w - 1, (float) h - 1);
        g.setColour (night.withAlpha (.85f)); g.fillRoundedRectangle (r, 3); g.setColour (b.isMouseOver (true) || b.hasKeyboardFocus (true) ? candle.withAlpha (.8f) : iron); g.drawRoundedRectangle (r, 3, 1);
        juce::Path p; const float x = (float) w - 12, y = (float) h * .5f; p.addTriangle (x - 4, y - 2, x + 4, y - 2, x, y + 4); g.setColour (silver); g.fillPath (p);
    }
    void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override { l.setBounds (4, 0, b.getWidth() - 22, b.getHeight()); l.setFont (body (18.5f)); l.setMinimumHorizontalScale (.75f); }
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const Colour&, bool over, bool down) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (.5f); const auto p = tablet (r, 5);
        g.setColour (b.getToggleState() ? leather : down ? iron : slab); g.fillPath (p); g.setColour (over || b.hasKeyboardFocus (true) ? candle.withAlpha (.8f) : iron); g.strokePath (p, juce::PathStrokeType (1));
    }
    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override { g.fillAll (slab); g.setColour (iron); g.drawRect (0, 0, w, h); }
};
} // namespace theme
