#include "LookAndFeel.h"

namespace wv
{
namespace
{
const std::array<Palette, 6> kPalettes {{
    { "ACNA",
      0xff08090b, 0xff101216, 0xff171a1f, 0xff272b33, 0xffd9dee6, 0xff7b8494,
      0xffc8ff3d, 0xff3fe0d0, 0xff5bff9d, 0xffffb020, 0xffff5b3d },
    { "Neon",
      0xff0a0d13, 0xff111722, 0xff0d131c, 0xff1f2a3a, 0xffe3e9f2, 0xff7d8ba1,
      0xff22d3ee, 0xffa78bfa, 0xff4ade80, 0xfffacc15, 0xffef4444 },
    { "Ember",
      0xff100b08, 0xff1a100b, 0xff140d09, 0xff3a2418, 0xfff3e6d8, 0xffa68a70,
      0xffff8a3d, 0xffff4d4d, 0xfffacc15, 0xffffb020, 0xffef4444 },
    { "Mint",
      0xff06100d, 0xff0d1a15, 0xff0a1511, 0xff1f3a30, 0xffdff5ea, 0xff7fa896,
      0xff34d399, 0xff22d3ee, 0xffa3e635, 0xfffacc15, 0xfffb7185 },
    { "Mono",
      0xff080808, 0xff111111, 0xff0c0c0c, 0xff2a2a2a, 0xfff0f0f0, 0xff888888,
      0xffe5e5e5, 0xffb0b0b0, 0xffd0d0d0, 0xfff0f0f0, 0xffff6b6b },
    { "Ocean",
      0xff050d16, 0xff0a1724, 0xff07121d, 0xff1b344a, 0xffe0f2ff, 0xff7da3bd,
      0xff38bdf8, 0xff818cf8, 0xff2dd4bf, 0xfffbbf24, 0xfffb7185 }
}};

int paletteIndex = 0;
bool brandActive = true;

void applyBrandColours (acna::brandtheme::Mode mode)
{
    const auto p = acna::brandtheme::makePalette (mode, acna::brandtheme::Product::Wvnder);
    colours::bg = p.background;
    colours::panel = p.surface;
    colours::panelAlt = p.surfaceAlt;
    colours::line = p.border;
    colours::text = p.text;
    colours::muted = p.textMuted;
    colours::cyan = p.accent;
    colours::violet = p.secondary;
    colours::green = p.success;
    colours::amber = p.warning;
    colours::red = p.danger;
}
} // namespace

const std::array<Palette, 6>& palettes() { return kPalettes; }
int currentPalette() { return paletteIndex; }

void setPalette (int index)
{
    brandActive = false;
    paletteIndex = juce::jlimit (0, (int) kPalettes.size() - 1, index);
    const auto& p = kPalettes[(size_t) paletteIndex];

    colours::bg = juce::Colour (p.bg);
    colours::panel = juce::Colour (p.panel);
    colours::panelAlt = juce::Colour (p.panelAlt);
    colours::line = juce::Colour (p.line);
    colours::text = juce::Colour (p.text);
    colours::muted = juce::Colour (p.muted);
    colours::cyan = juce::Colour (p.accent);
    colours::violet = juce::Colour (p.secondary);
    colours::green = juce::Colour (p.green);
    colours::amber = juce::Colour (p.amber);
    colours::red = juce::Colour (p.red);
}

void setBrandMode (acna::brandtheme::Mode mode)
{
    brandActive = true;
    applyBrandColours (mode);
}

juce::Font uiFont (float size, bool bold)
{
    return juce::Font (juce::FontOptions ("Segoe UI", size, bold ? juce::Font::bold : juce::Font::plain));
}

juce::Font monoFont (float size, bool bold)
{
    return juce::Font (juce::FontOptions ("Consolas", size, bold ? juce::Font::bold : juce::Font::plain));
}

WvLookAndFeel::WvLookAndFeel()
{
    refreshColours();
}

void WvLookAndFeel::refreshColours()
{
    if (brandActive)
        applyBrandColours (acna::brandtheme::currentMode);
    else
        setPalette (paletteIndex);

    setColour (juce::ResizableWindow::backgroundColourId, colours::bg);
    setColour (juce::Label::textColourId, colours::text);
    setColour (juce::Label::textWhenEditingColourId, colours::text);
    setColour (juce::TextButton::buttonColourId, colours::panelAlt);
    setColour (juce::TextButton::buttonOnColourId, colours::cyan.withAlpha (0.25f));
    setColour (juce::TextButton::textColourOffId, colours::text);
    setColour (juce::TextButton::textColourOnId, colours::cyan);
    setColour (juce::ComboBox::backgroundColourId, colours::panelAlt);
    setColour (juce::ComboBox::textColourId, colours::text);
    setColour (juce::ComboBox::outlineColourId, colours::line);
    setColour (juce::ComboBox::arrowColourId, colours::muted);
    setColour (juce::ComboBox::focusedOutlineColourId, colours::cyan.withAlpha (0.6f));
    setColour (juce::PopupMenu::backgroundColourId, colours::panel);
    setColour (juce::PopupMenu::textColourId, colours::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colours::cyan.withAlpha (0.2f));
    setColour (juce::PopupMenu::highlightedTextColourId, colours::cyan);
    setColour (juce::Slider::thumbColourId, colours::cyan);
    setColour (juce::Slider::trackColourId, colours::cyan.withAlpha (0.5f));
    setColour (juce::Slider::backgroundColourId, colours::line);
    setColour (juce::Slider::textBoxTextColourId, colours::text);
    setColour (juce::Slider::textBoxBackgroundColourId, colours::panelAlt);
    setColour (juce::Slider::textBoxOutlineColourId, colours::line);
    setColour (juce::TextEditor::backgroundColourId, colours::panelAlt);
    setColour (juce::TextEditor::textColourId, colours::text);
    setColour (juce::TextEditor::outlineColourId, colours::line);
    setColour (juce::ScrollBar::thumbColourId, colours::line.brighter (0.4f));
    setColour (juce::TooltipWindow::backgroundColourId, colours::panel);
    setColour (juce::TooltipWindow::textColourId, colours::text);
    setColour (juce::TooltipWindow::outlineColourId, colours::line);
}

void WvLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                      float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                      juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (5.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float lineWidth = juce::jmax (2.0f, radius * 0.14f);
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    juce::Path bg;
    bg.addCentredArc (centre.x, centre.y, radius - lineWidth, radius - lineWidth, 0.0f,
                      rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (colours::line);
    g.strokePath (bg, juce::PathStrokeType (lineWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const bool hover = slider.isMouseOverOrDragging();
    const auto accent = hover ? colours::cyan : colours::cyan.withAlpha (0.85f);

    juce::Path arc;
    arc.addCentredArc (centre.x, centre.y, radius - lineWidth, radius - lineWidth, 0.0f,
                       rotaryStartAngle, angle, true);
    g.setColour (accent);
    g.strokePath (arc, juce::PathStrokeType (lineWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (colours::text);
    g.fillEllipse (juce::Rectangle<float> (centre.x - 2.0f, centre.y - 2.0f, 4.0f, 4.0f));

    const juce::Point<float> tip (centre.x + std::sin (angle) * (radius - lineWidth * 1.2f),
                                  centre.y - std::cos (angle) * (radius - lineWidth * 1.2f));
    g.setColour (accent.brighter (0.3f));
    g.drawLine ({ centre, tip }, juce::jmax (1.6f, lineWidth * 0.55f));
}

void WvLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                                      float sliderPos, float minSliderPos, float maxSliderPos,
                                      juce::Slider::SliderStyle style, juce::Slider& slider)
{
    const bool vertical = style == juce::Slider::LinearVertical
                          || style == juce::Slider::LinearBarVertical;

    const auto area = juce::Rectangle<int> (x, y, width, height).toFloat();
    const float trackThickness = vertical ? juce::jmax (4.0f, area.getWidth() * 0.34f)
                                          : juce::jmax (4.0f, area.getHeight() * 0.26f);
    const float thumbRadius = vertical ? juce::jmin (7.0f, area.getWidth() * 0.35f)
                                       : juce::jmin (7.0f, area.getHeight() * 0.36f);

    const auto track = vertical
        ? juce::Rectangle<float> (area.getCentreX() - trackThickness * 0.5f,
                                  area.getY() + thumbRadius,
                                  trackThickness, area.getHeight() - thumbRadius * 2.0f)
        : juce::Rectangle<float> (area.getX() + thumbRadius,
                                  area.getCentreY() - trackThickness * 0.5f,
                                  area.getWidth() - thumbRadius * 2.0f, trackThickness);

    g.setColour (colours::panelAlt.brighter (0.06f));
    g.fillRoundedRectangle (track, trackThickness * 0.5f);
    g.setColour (colours::line.brighter (0.15f));
    g.drawRoundedRectangle (track.reduced (0.5f), trackThickness * 0.5f, 1.0f);

    const float lo = vertical ? track.getBottom() : track.getX();
    const float pos = sliderPos;

    const auto fill = vertical
        ? juce::Rectangle<float> (track.getX(), pos, track.getWidth(), lo - pos)
        : juce::Rectangle<float> (lo, track.getY(), pos - lo, track.getHeight());

    const auto accent = slider.isMouseOverOrDragging() ? colours::cyan : colours::cyan.withAlpha (0.86f);
    if (fill.getWidth() > 0.5f && fill.getHeight() > 0.5f)
    {
        juce::ColourGradient gradient (accent.darker (0.15f), fill.getX(), fill.getY(),
                                       accent.brighter (0.2f), fill.getRight(), fill.getBottom(),
                                       false);
        g.setGradientFill (gradient);
        g.fillRoundedRectangle (fill.reduced (0.0f), trackThickness * 0.5f);
    }

    if (style == juce::Slider::LinearHorizontal || style == juce::Slider::LinearBar)
    {
        g.setColour (colours::muted.withAlpha (0.24f));
        for (int i = 0; i <= 10; ++i)
        {
            const float tx = track.getX() + track.getWidth() * (float) i / 10.0f;
            g.fillRect (tx, track.getY() - 2.0f, 1.0f, 2.0f);
        }
    }

    const juce::Point<float> thumb (vertical ? area.getCentreX() : pos,
                                    vertical ? pos : area.getCentreY());

    g.setColour (accent.withAlpha (0.18f));
    g.fillEllipse (thumb.x - thumbRadius * 1.7f, thumb.y - thumbRadius * 1.7f,
                   thumbRadius * 3.4f, thumbRadius * 3.4f);
    g.setColour (accent);
    g.fillEllipse (thumb.x - thumbRadius, thumb.y - thumbRadius,
                   thumbRadius * 2.0f, thumbRadius * 2.0f);
    g.setColour (colours::bg.withAlpha (0.55f));
    g.fillEllipse (thumb.x - thumbRadius * 0.42f, thumb.y - thumbRadius * 0.42f,
                   thumbRadius * 0.84f, thumbRadius * 0.84f);

    juce::ignoreUnused (minSliderPos, maxSliderPos);
}

void WvLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                  int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<int> (0, 0, width, height).toFloat().reduced (0.5f);
    g.setColour (colours::panelAlt);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (box.hasKeyboardFocus (true) ? colours::cyan.withAlpha (0.55f) : colours::line);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);

    juce::Path arrow;
    const float cx = (float) width - 13.0f;
    const float cy = (float) height * 0.5f;
    arrow.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.5f);
    g.setColour (colours::muted);
    g.fillPath (arrow);
}

void WvLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                          const juce::Colour& backgroundColour,
                                          bool highlighted, bool down)
{
    auto r = button.getLocalBounds().toFloat().reduced (0.5f);
    auto base = backgroundColour;
    if (down) base = base.brighter (0.18f);
    else if (highlighted) base = base.brighter (0.08f);

    g.setColour (base);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (button.getToggleState() ? colours::cyan.withAlpha (0.65f) : colours::line);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
}

void WvLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                      bool highlighted, bool)
{
    auto r = button.getLocalBounds().toFloat();
    const float d = 13.0f;
    juce::Rectangle<float> dot (r.getX() + 2.0f, r.getCentreY() - d * 0.5f, d, d);
    const bool on = button.getToggleState();

    g.setColour (on ? colours::cyan : colours::line);
    g.fillEllipse (dot);
    if (! on)
    {
        g.setColour (colours::panelAlt);
        g.fillEllipse (dot.reduced (2.0f));
    }

    g.setColour ((highlighted || on) ? colours::text : colours::muted);
    g.setFont (uiFont (12.0f));
    g.drawText (button.getButtonText(), r.withTrimmedLeft (d + 7.0f),
                juce::Justification::centredLeft, true);
}

void WvLookAndFeel::drawTabButton (juce::TabBarButton& button, juce::Graphics& g,
                                   bool isMouseOver, bool isMouseDown)
{
    auto area = button.getActiveArea().toFloat();
    const bool active = button.getToggleState();
    juce::ignoreUnused (isMouseDown);

    if (active)
    {
        g.setColour (colours::panel);
        g.fillRoundedRectangle (area.reduced (2.0f, 0.0f), 3.0f);
        g.setColour (colours::cyan);
        g.fillRect (area.getX() + 4.0f, area.getBottom() - 2.0f, area.getWidth() - 8.0f, 2.0f);
    }

    g.setColour (active ? colours::text : (isMouseOver ? colours::text.withAlpha (0.8f) : colours::muted));
    g.setFont (uiFont (11.5f, active));
    g.drawText (button.getButtonText(), area, juce::Justification::centred, true);
}

void WvLookAndFeel::drawTabbedButtonBarBackground (juce::TabbedButtonBar&, juce::Graphics& g)
{
    g.fillAll (colours::panelAlt);
    g.setColour (colours::line);
    g.fillRect (0, 0, 10000, 1);
}

juce::Font WvLookAndFeel::getLabelFont (juce::Label& label)
{
    return uiFont (label.getFont().getHeight(), label.getFont().isBold());
}

juce::Font WvLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return uiFont (12.5f);
}

juce::Font WvLookAndFeel::getTextButtonFont (juce::TextButton&, int)
{
    return uiFont (12.0f);
}

juce::Font WvLookAndFeel::getPopupMenuFont()
{
    return uiFont (13.0f);
}
} // namespace wv
