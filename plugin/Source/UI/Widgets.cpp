#include "Widgets.h"
#include "LookAndFeel.h"

#include <cmath>

namespace wv
{
Knob::Knob (const juce::String& label, double minValue, double maxValue, double value,
            double step, const juce::String& suffixText)
    : suffix (suffixText), accent (colours::cyan)
{
    setTooltip ("Drag a modulation source here");
    setRepaintsOnMouseActivity (true);
    decimals = step >= 1.0 ? 0 : (step >= 0.01 ? 2 : 3);

    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRange (minValue, maxValue, step);
    slider.setValue (value, juce::dontSendNotification);
    slider.setDoubleClickReturnValue (true, value);
    slider.setMouseDragSensitivity (120);
    addAndMakeVisible (slider);

    nameLabel.setText (label, juce::dontSendNotification);
    nameLabel.setJustificationType (juce::Justification::centred);
    nameLabel.setFont (uiFont (9.5f, true));
    nameLabel.setColour (juce::Label::textColourId, colours::muted);
    nameLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (nameLabel);

    valueLabel.setJustificationType (juce::Justification::centred);
    valueLabel.setFont (monoFont (9.5f));
    valueLabel.setColour (juce::Label::textColourId, colours::text);
    valueLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (valueLabel);

    auto updateText = [this]
    {
        valueLabel.setText (juce::String (slider.getValue(), decimals) + suffix, juce::dontSendNotification);
    };
    updateText();

    slider.onValueChange = [this, updateText]
    {
        updateText();
        if (onChange) onChange (slider.getValue());
    };
    slider.onDragEnd = [this] { if (onRelease) onRelease(); };
}

void Knob::setAccent (juce::Colour c) { accent = c; repaint(); }

void Knob::setKnobText (const juce::String& t) { nameLabel.setText (t, juce::dontSendNotification); }

void Knob::setModDestination (int dest, std::function<void (int)> onDrop)
{
    modDest = dest;
    onModDrop = std::move (onDrop);
}

void Knob::setModBadges (const std::vector<std::pair<int, float>>& badges)
{
    if (badges == modBadges) return;
    modBadges = badges;
    repaint();
}

bool Knob::isInterestedInDragSource (const SourceDetails& d)
{
    return modDest >= 0 && d.description.toString().startsWith ("modsrc:");
}

void Knob::itemDragEnter (const SourceDetails&) { dragOver = true; repaint(); }
void Knob::itemDragExit (const SourceDetails&) { dragOver = false; repaint(); }

void Knob::itemDropped (const SourceDetails& d)
{
    dragOver = false;
    repaint();
    const auto text = d.description.toString();
    if (! text.startsWith ("modsrc:")) return;
    const int src = text.fromFirstOccurrenceOf (":", false, false).getIntValue();
    if (src > 0 && onModDrop) onModDrop (src);
}

void Knob::setValue (double v, bool notify)
{
    slider.setValue (v, notify ? juce::sendNotificationSync : juce::dontSendNotification);
    valueLabel.setText (juce::String (slider.getValue(), decimals) + suffix, juce::dontSendNotification);
}

void Knob::resized()
{
    const int h = getHeight();
    const int knobSize = juce::jlimit (16, 58, juce::jmin (getWidth() - 2, h - 20));
    const int contentH = knobSize + 20;
    const int top = juce::jmax (0, (h - contentH) / 2);
    slider.setBounds ((getWidth() - knobSize) / 2, top, knobSize, knobSize);
    nameLabel.setBounds (0, top + knobSize - 3, getWidth(), 11);
    valueLabel.setBounds (0, top + knobSize + 8, getWidth(), 11);
}

void Knob::paint (juce::Graphics& g)
{
    if (dragOver)
    {
        g.setColour (colours::cyan.withAlpha (0.9f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 4.0f, 1.6f);
        g.setColour (colours::cyan.withAlpha (0.08f));
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 4.0f);
    }

    int x = 4;
    for (const auto& badge : modBadges)
    {
        g.setColour (modSourceColour (badge.first));
        g.fillEllipse ((float) x, 2.0f, 4.0f, 4.0f);
        x += 6;
    }
}

/* ------------------------------------------------------------------ */

juce::StringArray modSourceNames()
{
    return { "OFF", "LFO 1", "LFO 2", "ENV 1", "ENV 2", "SEQ", "SPRAY",
             "VEL", "PRESS", "TIMB", "BEND", "MOD", "KEY", "MACRO 1", "MACRO 2" };
}

juce::StringArray modDestNames()
{
    return { "OFF", "PITCH", "CUTOFF", "RES", "PAN", "GAIN", "FM", "SYM",
             "FOLD", "FORMANT", "DRIVE", "DECAY", "SAMPLE", "ENSEM" };
}

juce::StringArray modSourceShortNames()
{
    return { "OFF", "L1", "L2", "E1", "E2", "SEQ", "SPRAY", "VEL", "PRESS",
             "TIMB", "BEND", "MOD", "KEY", "M1", "M2" };
}

juce::Colour modSourceColour (int source)
{
    static const std::array<juce::Colour, 8> c {
        juce::Colour (0xffc8ff3d), juce::Colour (0xff3fe0d0), juce::Colour (0xffffb020),
        juce::Colour (0xffff5b8d), juce::Colour (0xff8f7bff), juce::Colour (0xff5bafff),
        juce::Colour (0xff5bff9d), juce::Colour (0xffff8f3d)
    };
    const int i = juce::jlimit (1, 14, source) - 1;
    return c[(size_t) (i % (int) c.size())];
}

void applyModBadges (Knob& knob, const SystemParams& sys)
{
    std::vector<std::pair<int, float>> badges;
    if (knob.getModDestination() >= 0)
        for (const auto& route : sys.mod)
            if (route.src > 0 && route.dest == knob.getModDestination())
                badges.push_back ({ route.src, route.amount });
    knob.setModBadges (badges);
}

/* ------------------------------------------------------------------ */

ModChip::ModChip (int sourceIndex) : source (sourceIndex)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setRepaintsOnMouseActivity (true);
    setTooltip (modSourceNames()[source]);
}

void ModChip::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat().reduced (1.0f);
    const auto c = modSourceColour (source);
    const bool hover = isMouseOverOrDragging();
    g.setColour (c.withAlpha (hover ? 0.28f : 0.15f));
    g.fillRoundedRectangle (area, 3.0f);
    g.setColour (c.withAlpha (hover ? 0.9f : 0.55f));
    g.drawRoundedRectangle (area, 3.0f, 1.0f);
    g.setColour (c);
    g.setFont (monoFont (8.5f, true));
    g.drawText (modSourceShortNames()[source], getLocalBounds(), juce::Justification::centred);
}

void ModChip::mouseDown (const juce::MouseEvent& e) { downPos = e.getPosition(); dragging = false; }

void ModChip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 5) return;
    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
    {
        dragging = true;
        container->startDragging ("modsrc:" + juce::String (source), this);
    }
}

/* ------------------------------------------------------------------ */

ModDragBar::ModDragBar (int systemIndex) : system (systemIndex)
{
    juce::ignoreUnused (system);
    for (int src = 1; src < modSourceShortNames().size(); ++src)
        addAndMakeVisible (chips.add (new ModChip (src)));
}

void ModDragBar::paint (juce::Graphics& g)
{
    g.setColour (colours::muted);
    g.setFont (monoFont (7.5f, true));
    g.drawText ("DRAG MOD", getLocalBounds().removeFromLeft (58), juce::Justification::centredLeft);
}

void ModDragBar::resized()
{
    auto area = getLocalBounds().reduced (0, 2);
    area.removeFromLeft (58);
    const int n = juce::jmax (1, chips.size());
    const int w = area.getWidth() / n;
    for (int i = 0; i < chips.size(); ++i)
        chips[i]->setBounds (area.getX() + i * w, area.getY(), w - 1, area.getHeight());
}

LfoShape lfoShapeFromIndex (int index) { return (LfoShape) juce::jlimit (0, 5, index); }

/* ------------------------------------------------------------------ */

MotionView::MotionView (WvnderAudioProcessor& p, int systemIndex)
    : processor (p), system (systemIndex)
{
    setInterceptsMouseClicks (true, false);
    snap = processor.getMotionSnapshot (system);
    startTimerHz (30);
}

void MotionView::timerCallback()
{
    snap = processor.getMotionSnapshot (system);
    repaint();
}

void MotionView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (colours::bg);
    g.fillRoundedRectangle (area, 4.0f);

    auto inner = area.reduced (1.0f);

    /* grid */
    g.setColour (colours::line.withAlpha (0.45f));
    for (int i = 1; i < 8; ++i)
    {
        const float x = inner.getX() + inner.getWidth() * (float) i / 8.0f;
        const float y = inner.getY() + inner.getHeight() * (float) i / 8.0f;
        g.drawVerticalLine ((int) x, inner.getY(), inner.getBottom());
        g.drawHorizontalLine ((int) y, inner.getX(), inner.getRight());
    }

    const auto accent = system == 0 ? colours::cyan : colours::violet;
    const int cat = snap.category;

    const float cell = juce::jmin (inner.getWidth(), inner.getHeight()) / (float) kGrid;
    const float ox = inner.getX() + (inner.getWidth() - cell * (float) kGrid) * 0.5f;
    const float oy = inner.getY() + (inner.getHeight() - cell * (float) kGrid) * 0.5f;

    if (cat != (int) MotionCategory::Vector)
    {
        for (int y = 0; y < kGrid; ++y)
            for (int x = 0; x < kGrid; ++x)
            {
                const float v = juce::jlimit (0.0f, 1.0f, snap.grid[(size_t) (y * kGrid + x)]);
                if (v < 0.02f) continue;
                const auto c = accent.interpolatedWith (colours::violet, v);
                g.setColour (c.withAlpha (0.15f + v * 0.8f));
                g.fillRect (ox + (float) x * cell, oy + (float) y * cell, cell + 0.5f, cell + 0.5f);
            }
        g.setColour (colours::line.withAlpha (0.6f));
        g.drawRect (juce::Rectangle<float> (ox, oy, cell * (float) kGrid, cell * (float) kGrid), 1.0f);
    }
    else
    {
        /* heat trails as points so the wide view does not distort them */
        for (int y = 0; y < kGrid; ++y)
            for (int x = 0; x < kGrid; ++x)
            {
                const float v = juce::jlimit (0.0f, 1.0f, snap.grid[(size_t) (y * kGrid + x)]);
                if (v < 0.03f) continue;
                const float px = inner.getX() + ((float) x + 0.5f) / (float) kGrid * inner.getWidth();
                const float py = inner.getY() + ((float) y + 0.5f) / (float) kGrid * inner.getHeight();
                g.setColour (accent.withAlpha (v * 0.32f));
                g.fillEllipse (px - 1.6f, py - 1.6f, 3.2f, 3.2f);
            }
    }

    if (snap.nodeCount > 1 && cat != (int) MotionCategory::Cell)
    {
        for (int i = 0; i < snap.linkCount; ++i)
        {
            const int a = snap.linkA[(size_t) i], b = snap.linkB[(size_t) i];
            if (a < 0 || b < 0 || a >= snap.nodeCount || b >= snap.nodeCount) continue;
            const auto& na = snap.nodes[(size_t) a];
            const auto& nb = snap.nodes[(size_t) b];
            g.setColour (accent.withAlpha (0.10f + 0.35f * (na.value + nb.value) * 0.5f));
            g.drawLine (inner.getX() + na.x * inner.getWidth(), inner.getY() + na.y * inner.getHeight(),
                        inner.getX() + nb.x * inner.getWidth(), inner.getY() + nb.y * inner.getHeight(), 1.0f);
        }
        for (int i = 0; i < snap.nodeCount; ++i)
        {
            const auto& n = snap.nodes[(size_t) i];
            if (n.x < 0.0f || n.y < 0.0f) continue;
            const float r = 1.5f + n.value * 4.0f;
            g.setColour (accent.withAlpha (0.35f + n.value * 0.65f));
            g.fillEllipse (inner.getX() + n.x * inner.getWidth() - r * 0.5f,
                           inner.getY() + n.y * inner.getHeight() - r * 0.5f, r, r);
        }
    }

    for (int i = 0; i < snap.bodyCount; ++i)
    {
        const auto& b = snap.bodies[(size_t) i];
        if (! b.active) continue;
        const float px = inner.getX() + juce::jlimit (0.0f, 1.0f, b.x) * inner.getWidth();
        const float py = inner.getY() + juce::jlimit (0.0f, 1.0f, b.y) * inner.getHeight();
        const float r = 3.0f + b.value * 4.0f;
        g.setColour (colours::text.withAlpha (0.06f));
        g.fillEllipse (px - r * 2.0f, py - r * 2.0f, r * 4.0f, r * 4.0f);
        g.setColour (accent.interpolatedWith (colours::text, 0.35f).withAlpha (0.55f + b.value * 0.45f));
        g.fillEllipse (px - r * 0.5f, py - r * 0.5f, r, r);
        if (snap.flash == i)
        {
            g.setColour (colours::amber);
            g.drawEllipse (px - r, py - r, r * 2.0f, r * 2.0f, 1.3f);
        }
    }

    const auto def = motionDef ((MotionMode) snap.mode);
    g.setColour (colours::text.withAlpha (0.85f));
    g.setFont (monoFont (12.0f, true));
    g.drawText (def.name, inner.reduced (8.0f).removeFromTop (18.0f), juce::Justification::topLeft);
    g.setColour (colours::muted);
    g.setFont (monoFont (9.0f));
    g.drawText (juce::String ("SYS ") + (system == 0 ? "A" : "B") + "  /  " + motionCategoryNames()[juce::jlimit (0, 3, cat)],
                inner.reduced (8.0f).removeFromTop (18.0f), juce::Justification::topRight);

    g.setColour (colours::line);
    g.drawRoundedRectangle (area, 4.0f, 1.0f);
}

void MotionView::mouseDown (const juce::MouseEvent& e)
{
    if (snap.bodyCount <= 0) return;
    const float mx = (float) e.position.x / juce::jmax (1.0f, (float) getWidth());
    const float my = (float) e.position.y / juce::jmax (1.0f, (float) getHeight());
    int best = 0;
    float bestD = 1.0e9f;
    for (int i = 0; i < snap.bodyCount; ++i)
    {
        const auto& b = snap.bodies[(size_t) i];
        const float d = (b.x - mx) * (b.x - mx) + (b.y - my) * (b.y - my);
        if (d < bestD) { bestD = d; best = i; }
    }
    const auto& sys = processor.patch().systems[(size_t) system];
    const int note = (int) std::round (motionToNote (snap.bodies[(size_t) best].value, sys));
    processor.previewNote (juce::jlimit (0, 127, note), 0.85f);
}

/* ------------------------------------------------------------------ */

LevelMeter::LevelMeter (WvnderAudioProcessor& p) : processor (p) { startTimerHz (24); }

void LevelMeter::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (colours::panelAlt);
    g.fillRoundedRectangle (area, 3.0f);
    level = level * 0.7f + juce::jlimit (0.0f, 1.0f, processor.getOutputRms() * 3.0f) * 0.3f;
    auto filled = area.reduced (2.0f);
    filled.setWidth (filled.getWidth() * level);
    g.setColour ((level > 0.85f ? colours::red : colours::green).withAlpha (0.8f));
    g.fillRoundedRectangle (filled, 2.0f);
    g.setColour (colours::line);
    g.drawRoundedRectangle (area, 3.0f, 1.0f);
}

/* ------------------------------------------------------------------ */

void drawPanelBackground (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (area.toFloat(), 6.0f);
    g.setColour (colours::line);
    g.drawRoundedRectangle (area.toFloat().reduced (0.5f), 6.0f, 1.0f);
}

void drawSectionLabel (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& text)
{
    g.setColour (colours::muted);
    g.setFont (monoFont (9.0f, true));
    g.drawText (text.toUpperCase(), area, juce::Justification::centredLeft);
    g.setColour (colours::line);
    g.drawHorizontalLine (area.getBottom() - 2, (float) area.getX(), (float) area.getRight());
}
} // namespace wv
