#pragma once

#include "Engine/Motion.h"
#include "../PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace wv
{
class Knob : public juce::Component,
             public juce::DragAndDropTarget,
             public juce::SettableTooltipClient
{
public:
    Knob (const juce::String& label, double minValue, double maxValue, double value,
          double step = 0.01, const juce::String& suffix = {});

    void setValue (double v, bool notify = false);
    double getValue() const { return slider.getValue(); }
    void setAccent (juce::Colour c);
    void setKnobText (const juce::String&);

    void setModDestination (int dest, std::function<void (int)> onDrop);
    int getModDestination() const noexcept { return modDest; }
    void setModBadges (const std::vector<std::pair<int, float>>& badges);

    void setFieldDestination (int dest, std::function<void (int)> onDrop);
    void setFieldLinked (bool linked, float depth);
    int getFieldDestination() const noexcept { return fieldDest; }

    std::function<void (double)> onChange;
    std::function<void()> onRelease;

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    juce::Slider slider;
    juce::Label nameLabel, valueLabel;
    juce::String suffix;
    int decimals = 2;
    juce::Colour accent;
    int modDest = -1;
    bool dragOver = false;
    std::function<void (int)> onModDrop;
    std::vector<std::pair<int, float>> modBadges;

    int fieldDest = -1;
    bool fieldLinked = false;
    float fieldDepth = 0.0f;
    std::function<void (int)> onFieldDrop;
};

class MotionView : public juce::Component,
                   private juce::Timer
{
public:
    MotionView (WvnderAudioProcessor& p, int systemIndex);
    ~MotionView() override = default;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    std::function<void()> onFieldChanged;

private:
    void timerCallback() override;
    WvnderAudioProcessor& processor;
    int system = 0;
    MotionSnapshot snap;
    juce::uint32 lastHash = 0;
    bool dragObserver = false;
};

class LevelMeter : public juce::Component,
                   private juce::Timer
{
public:
    explicit LevelMeter (WvnderAudioProcessor& p);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override { repaint(); }
    WvnderAudioProcessor& processor;
    float level = 0.0f;
};

void drawSectionLabel (juce::Graphics&, juce::Rectangle<int> area, const juce::String& text);
void drawPanelBackground (juce::Graphics&, juce::Rectangle<int> area);
juce::StringArray modSourceNames();
juce::StringArray modDestNames();
juce::StringArray modSourceShortNames();
juce::Colour modSourceColour (int source);
void applyModBadges (Knob&, const SystemParams&);
void applyFieldBadges (Knob&, const SystemParams&);
LfoShape lfoShapeFromIndex (int index);

class ModChip : public juce::Component,
                public juce::SettableTooltipClient
{
public:
    explicit ModChip (int source);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
private:
    int source = 1;
    juce::Point<int> downPos;
    bool dragging = false;
};

class FieldChip : public juce::Component,
                  public juce::SettableTooltipClient
{
public:
    FieldChip();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
private:
    juce::Point<int> downPos;
    bool dragging = false;
};

class ModDragBar : public juce::Component
{
public:
    explicit ModDragBar (int systemIndex);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    int system = 0;
    FieldChip field;
    juce::OwnedArray<ModChip> chips;
};
} // namespace wv
