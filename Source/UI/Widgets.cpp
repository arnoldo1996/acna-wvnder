#include "Widgets.h"
#include "LookAndFeel.h"

#include <cmath>

namespace wv
{
Knob::Knob (const juce::String& label, double minValue, double maxValue, double value,
            double step, const juce::String& suffixText)
    : suffix (suffixText), accent (colours::cyan)
{
    setTooltip ("Drag a modulation source here, or drop FIELD to link it per node");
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

void Knob::setFieldDestination (int dest, std::function<void (int)> onDrop)
{
    fieldDest = dest;
    onFieldDrop = std::move (onDrop);
}

void Knob::setFieldLinked (bool linked, float depth)
{
    if (fieldLinked == linked && std::abs (fieldDepth - depth) < 1.0e-4f) return;
    fieldLinked = linked;
    fieldDepth = depth;
    repaint();
}

bool Knob::isInterestedInDragSource (const SourceDetails& d)
{
    const auto text = d.description.toString();
    return (modDest >= 0 && text.startsWith ("modsrc:"))
        || (fieldDest >= 0 && text.startsWith ("field:"));
}

void Knob::itemDragEnter (const SourceDetails&) { dragOver = true; repaint(); }
void Knob::itemDragExit (const SourceDetails&) { dragOver = false; repaint(); }

void Knob::itemDropped (const SourceDetails& d)
{
    dragOver = false;
    repaint();
    const auto text = d.description.toString();
    if (text.startsWith ("modsrc:"))
    {
        const int src = text.fromFirstOccurrenceOf (":", false, false).getIntValue();
        if (src > 0 && onModDrop) onModDrop (src);
    }
    else if (text.startsWith ("field:"))
    {
        if (fieldDest >= 0 && onFieldDrop) onFieldDrop (fieldDest);
    }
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

    if (fieldLinked)
    {
        const float cx = (float) getWidth() - 8.0f;
        juce::Path diamond;
        const float r = 2.0f + juce::jlimit (0.0f, 1.0f, fieldDepth) * 2.0f;
        diamond.addQuadrilateral (cx, 3.0f - r * 0.5f, cx + r, 5.0f, cx, 7.0f + r * 0.5f, cx - r, 5.0f);
        g.setColour (colours::amber.withAlpha (0.85f));
        g.fillPath (diamond);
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

void applyFieldBadges (Knob& knob, const SystemParams& sys)
{
    const int dest = knob.getFieldDestination();
    if (dest <= 0) return;
    for (const auto& link : sys.field.links)
        if (link.dest == dest)
        {
            knob.setFieldLinked (link.depth > 0.001f, link.depth);
            return;
        }
    knob.setFieldLinked (false, 0.0f);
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

FieldChip::FieldChip()
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setRepaintsOnMouseActivity (true);
    setTooltip ("Drag FIELD onto any parameter to make every node move it independently");
}

void FieldChip::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat().reduced (1.0f);
    const bool hover = isMouseOverOrDragging();
    g.setColour (colours::amber.withAlpha (hover ? 0.30f : 0.14f));
    g.fillRoundedRectangle (area, 3.0f);
    g.setColour (colours::amber.withAlpha (hover ? 0.95f : 0.55f));
    g.drawRoundedRectangle (area, 3.0f, 1.0f);
    g.setColour (colours::amber);
    g.setFont (monoFont (8.5f, true).withExtraKerningFactor (0.12f));
    g.drawText ("FIELD", getLocalBounds(), juce::Justification::centred);
}

void FieldChip::mouseDown (const juce::MouseEvent& e) { downPos = e.getPosition(); dragging = false; }

void FieldChip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 5) return;
    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
    {
        dragging = true;
        container->startDragging ("field:1", this);
    }
}

/* ------------------------------------------------------------------ */

ModDragBar::ModDragBar (int systemIndex) : system (systemIndex)
{
    juce::ignoreUnused (system);
    addAndMakeVisible (field);
    for (int src = 1; src < modSourceShortNames().size(); ++src)
        addAndMakeVisible (chips.add (new ModChip (src)));
}

void ModDragBar::paint (juce::Graphics& g)
{
    g.setColour (colours::muted);
    g.setFont (monoFont (7.5f, true).withExtraKerningFactor (0.1f));
    g.drawText ("DRAG", getLocalBounds().removeFromLeft (34), juce::Justification::centredLeft);
}

void ModDragBar::resized()
{
    auto area = getLocalBounds().reduced (0, 2);
    area.removeFromLeft (34);
    field.setBounds (area.removeFromLeft (46));
    area.removeFromLeft (3);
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
                g.setColour (c.withAlpha (0.035f + v * 0.30f));
                const float dot = juce::jmax (1.5f, cell * 0.55f);
                g.fillRoundedRectangle (ox + (float) x * cell + (cell - dot) * 0.5f,
                                        oy + (float) y * cell + (cell - dot) * 0.5f,
                                        dot, dot, 1.0f);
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

    /* field boundary */
    if (snap.fieldEnabled)
    {
        const float bx = inner.getCentreX();
        const float by = inner.getCentreY();
        const float base = juce::jmin (inner.getWidth(), inner.getHeight()) * 0.62f;
        juce::Path boundary;
        const int steps = 180;
        for (int i = 0; i <= steps; ++i)
        {
            const float angle = -juce::MathConstants<float>::pi
                              + juce::MathConstants<float>::twoPi * (float) i / (float) steps;
            const float morph = juce::jlimit (0.0f, 1.0f, snap.boundaryMorph);
            const float sides = 3.0f + morph * 5.0f;
            const float phase = angle * sides + snap.boundarySpin * 1.7f;
            const float polygon = 0.62f + 0.38f * std::cos (phase);
            const float star = 0.50f + 0.50f * std::cos (angle * (sides + 2.0f) + snap.boundarySpin * 2.3f);
            float r = polygon * (1.0f - morph) + star * morph;
            r *= 1.0f + std::sin (angle * 3.0f - snap.boundarySpin * 1.3f) * snap.boundaryWarp * 0.22f;
            r = juce::jlimit (0.06f, 0.98f, r * juce::jlimit (0.1f, 1.0f, snap.boundaryScale));
            const float px = bx + std::cos (angle) * r * base;
            const float py = by + std::sin (angle) * r * base;
            if (i == 0) boundary.startNewSubPath (px, py);
            else boundary.lineTo (px, py);
        }
        boundary.closeSubPath();
        g.setColour (accent.withAlpha (0.045f));
        g.fillPath (boundary);
        g.setColour (accent.withAlpha (0.20f));
        g.strokePath (boundary, juce::PathStrokeType (1.0f));
    }

    /* observer + reach + trigger ring */
    const float obsX = inner.getX() + juce::jlimit (0.0f, 1.0f, snap.observerX) * inner.getWidth();
    const float obsY = inner.getY() + juce::jlimit (0.0f, 1.0f, snap.observerY) * inner.getHeight();
    const auto& sysNow = processor.patch().systems[(size_t) system];
    const float reach = juce::jlimit (0.02f, 1.0f, sysNow.field.reach);
    g.setColour (colours::amber.withAlpha (0.055f));
    g.drawEllipse (obsX - reach * inner.getWidth(), obsY - reach * inner.getHeight(),
                   reach * inner.getWidth() * 2.0f, reach * inner.getHeight() * 2.0f, 1.0f);

    if (sysNow.trigger.enabled)
    {
        g.setColour (colours::amber.withAlpha (0.38f));
        g.drawEllipse (obsX - snap.ringRadius * inner.getWidth(), obsY - snap.ringRadius * inner.getHeight(),
                       snap.ringRadius * inner.getWidth() * 2.0f, snap.ringRadius * inner.getHeight() * 2.0f, 1.2f);
    }

    g.setColour (colours::amber);
    g.fillEllipse (obsX - 3.0f, obsY - 3.0f, 6.0f, 6.0f);
    g.setColour (colours::amber.withAlpha (0.35f));
    g.drawEllipse (obsX - 9.0f, obsY - 9.0f, 18.0f, 18.0f, 1.0f);
    g.setColour (colours::amber.withAlpha (0.85f));
    g.setFont (monoFont (7.5f, true).withExtraKerningFactor (0.14f));
    g.drawText ("OBSERVER", (int) obsX - 40, (int) obsY + 11, 80, 10, juce::Justification::centred);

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
        const float glow = snap.triggerGlow[(size_t) i];
        if (glow > 0.01f)
        {
            const float gr = r * (1.8f + glow * 3.2f);
            g.setColour (colours::amber.withAlpha (glow * 0.55f));
            g.drawEllipse (px - gr, py - gr, gr * 2.0f, gr * 2.0f, 1.4f);
        }
    }

    /* field links, quietly */
    if (sysNow.field.enabled)
    {
        juce::String linkText;
        for (const auto& link : sysNow.field.links)
        {
            if (link.dest <= 0 || link.depth <= 0.001f) continue;
            const auto names = modDestNames();
            if (! linkText.isEmpty()) linkText << "  ";
            linkText << names[juce::jlimit (0, names.size() - 1, link.dest)];
        }
        if (linkText.isNotEmpty())
        {
            g.setColour (colours::amber.withAlpha (0.72f));
            g.setFont (monoFont (8.0f, true).withExtraKerningFactor (0.12f));
            g.drawText ("FIELD  " + linkText, inner.reduced (10.0f).removeFromBottom (16.0f),
                        juce::Justification::bottomLeft);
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

    /* internal drone sequencer */
    if (processor.patch().global.drone.enabled)
    {
        const int step = processor.getDroneStep (system);
        auto strip = inner.reduced (10.0f).removeFromBottom (16.0f);
        const float dotW = 4.0f;
        const float gap = 3.0f;
        float x = strip.getRight() - (16.0f * (dotW + gap));
        for (int i = 0; i < 16; ++i)
        {
            const bool active = i == step;
            g.setColour (active ? colours::amber : colours::muted.withAlpha (0.35f));
            g.fillRoundedRectangle (x, strip.getCentreY() - 2.0f, dotW, 4.0f, 1.0f);
            x += dotW + gap;
        }
        g.setColour (colours::muted);
        g.setFont (monoFont (7.0f, true).withExtraKerningFactor (0.12f));
        g.drawText ("DRONE SEQ", strip.withTrimmedRight (16.0f * (dotW + gap) + 4.0f),
                    juce::Justification::bottomRight);
    }

    g.setColour (colours::line);
    g.drawRoundedRectangle (area, 4.0f, 1.0f);
}

void MotionView::mouseDown (const juce::MouseEvent& e)
{
    auto& sys = processor.patch().systems[(size_t) system];
    const float ox = juce::jlimit (0.0f, 1.0f, sys.field.observerX) * (float) getWidth();
    const float oy = juce::jlimit (0.0f, 1.0f, sys.field.observerY) * (float) getHeight();
    if (e.position.getDistanceFrom ({ ox, oy }) < 22.0f)
    {
        dragObserver = true;
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        return;
    }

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
    const int note = (int) std::round (motionToNote (snap.bodies[(size_t) best].value, sys));
    processor.previewNote (juce::jlimit (0, 127, note), 0.85f);
}

void MotionView::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragObserver) return;
    auto& sys = processor.patch().systems[(size_t) system];
    sys.field.observerX = juce::jlimit (0.0f, 1.0f, (float) e.position.x / juce::jmax (1.0f, (float) getWidth()));
    sys.field.observerY = juce::jlimit (0.0f, 1.0f, (float) e.position.y / juce::jmax (1.0f, (float) getHeight()));
    processor.commitPatch();
    if (onFieldChanged) onFieldChanged();
    repaint();
}

void MotionView::mouseUp (const juce::MouseEvent&)
{
    dragObserver = false;
    setMouseCursor (juce::MouseCursor::NormalCursor);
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
