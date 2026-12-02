#pragma once

#include "AcnaBrandTheme.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace wv
{
namespace colours
{
inline juce::Colour bg        { 0xff0a0d13 };
inline juce::Colour panel     { 0xff111722 };
inline juce::Colour panelAlt  { 0xff0d131c };
inline juce::Colour line      { 0xff1f2a3a };
inline juce::Colour text      { 0xffe3e9f2 };
inline juce::Colour muted     { 0xff7d8ba1 };
inline juce::Colour cyan      { 0xff22d3ee };
inline juce::Colour violet    { 0xffa78bfa };
inline juce::Colour green     { 0xff4ade80 };
inline juce::Colour amber     { 0xfffacc15 };
inline juce::Colour red       { 0xffef4444 };
} // namespace colours

struct Palette
{
    const char* name;
    juce::uint32 bg, panel, panelAlt, line, text, muted;
    juce::uint32 accent, secondary, green, amber, red;
};

const std::array<Palette, 6>& palettes();
int currentPalette();
void setPalette (int index);

/** Switch the whole interface onto the Brand System V1 palette. */
void setBrandMode (acna::brandtheme::Mode mode);

juce::Font uiFont (float size, bool bold = false);
juce::Font monoFont (float size, bool bold = false);

class WvLookAndFeel : public juce::LookAndFeel_V4
{
public:
    WvLookAndFeel();

    void refreshColours();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider&) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&,
                           bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    void drawTabButton (juce::TabBarButton&, juce::Graphics&, bool isMouseOver, bool isMouseDown) override;
    void drawTabbedButtonBarBackground (juce::TabbedButtonBar&, juce::Graphics&) override;

    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getPopupMenuFont() override;
};
} // namespace wv
