#include "VisualTools.h"
#include "LookAndFeel.h"

#include <cmath>

namespace wv
{
namespace
{
constexpr float kPi = 3.14159265358979323846f;

float clamp01 (float v) { return juce::jlimit (0.0f, 1.0f, v); }

float graphNoise (float x)
{
    return std::sin (x * 12.9898f) * 43758.5453f - std::floor (std::sin (x * 12.9898f) * 43758.5453f);
}

void drawGraphBack (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& title,
                    const juce::String& value, juce::Colour accent)
{
    g.setColour (colours::panelAlt);
    g.fillRoundedRectangle (area, 5.0f);
    g.setColour (colours::line);
    g.drawRoundedRectangle (area.reduced (0.5f), 5.0f, 1.0f);

    g.setColour (colours::text);
    g.setFont (monoFont (9.5f, true));
    g.drawText (title, area.reduced (8.0f).removeFromTop (16.0f), juce::Justification::centredLeft);
    g.setColour (accent);
    g.setFont (monoFont (8.0f));
    g.drawText (value, area.reduced (8.0f).removeFromTop (16.0f), juce::Justification::centredRight);
}
} // namespace

/* ===================================================================== */

EnvelopeGraph::EnvelopeGraph (WvnderAudioProcessor& p, int systemIndex, std::function<void()> changed)
    : processor (p), index (systemIndex), notify (std::move (changed))
{
    targetBox.addItem ("AMP", 1);
    targetBox.addItem ("ENV 1", 2);
    targetBox.addItem ("ENV 2", 3);
    targetBox.setSelectedId (1, juce::dontSendNotification);
    targetBox.onChange = [this]
    {
        target = targetBox.getSelectedId() - 1;
        repaint();
    };
    addAndMakeVisible (targetBox);
}

EnvParams& EnvelopeGraph::env()
{
    auto& sys = processor.patch().systems[(size_t) index];
    return target == 0 ? sys.ampEnv : (target == 1 ? sys.modEnv1 : sys.modEnv2);
}

const EnvParams& EnvelopeGraph::env() const
{
    const auto& sys = processor.patch().systems[(size_t) index];
    return target == 0 ? sys.ampEnv : (target == 1 ? sys.modEnv1 : sys.modEnv2);
}

void EnvelopeGraph::sync()
{
    targetBox.setSelectedId (target + 1, juce::dontSendNotification);
    repaint();
}

juce::Rectangle<float> EnvelopeGraph::plotBounds() const
{
    return getLocalBounds().toFloat().reduced (8.0f).withTrimmedTop (20.0f);
}

void EnvelopeGraph::paint (juce::Graphics& g)
{
    const auto& e = env();
    drawGraphBack (g, getLocalBounds().toFloat(), target == 0 ? "AMP ENVELOPE" : (target == 1 ? "MOD ENV 1" : "MOD ENV 2"),
                   "A " + juce::String (e.attack, 2) + "  D " + juce::String (e.decay, 2)
                       + "  S " + juce::String (e.sustain, 2) + "  R " + juce::String (e.release, 2),
                   colours::cyan);

    auto p = plotBounds();
    g.setColour (colours::line.withAlpha (0.35f));
    for (int i = 1; i < 6; ++i)
        g.drawVerticalLine ((int) (p.getX() + p.getWidth() * (float) i / 6.0f), p.getY(), p.getBottom());
    for (int i = 1; i < 3; ++i)
        g.drawHorizontalLine ((int) (p.getY() + p.getHeight() * (float) i / 3.0f), p.getX(), p.getRight());

    const float x0 = p.getX(), right = p.getRight();
    const float top = p.getY(), bottom = p.getBottom();
    const float ax = x0 + p.getWidth() * (0.05f + 0.18f * clamp01 (e.attack / 2.0f));
    const float dx = ax + p.getWidth() * (0.08f + 0.18f * clamp01 (e.decay / 3.0f));
    const float sx = dx + p.getWidth() * 0.14f;
    const float rx = right - p.getWidth() * (0.05f + 0.16f * clamp01 (e.release / 4.0f));
    const float sy = bottom - p.getHeight() * clamp01 (e.sustain);

    juce::Path path;
    path.startNewSubPath (x0, bottom);
    path.lineTo (ax, top);
    path.lineTo (dx, sy);
    path.lineTo (juce::jmax (sx, rx), sy);
    path.lineTo (right, bottom);

    juce::Path fill = path;
    fill.lineTo (right, bottom);
    fill.lineTo (x0, bottom);
    fill.closeSubPath();
    g.setColour (colours::cyan.withAlpha (0.12f));
    g.fillPath (fill);
    g.setColour (colours::cyan);
    g.strokePath (path, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const std::array<juce::Point<float>, 4> handles {
        juce::Point<float> (ax, top), juce::Point<float> (dx, sy),
        juce::Point<float> (juce::jmax (sx, rx), sy), juce::Point<float> (rx, sy)
    };
    for (const auto& h : handles)
    {
        g.setColour (colours::bg);
        g.fillEllipse (h.x - 4.0f, h.y - 4.0f, 8.0f, 8.0f);
        g.setColour (colours::text);
        g.drawEllipse (h.x - 4.0f, h.y - 4.0f, 8.0f, 8.0f, 1.0f);
    }
}

void EnvelopeGraph::resized()
{
    targetBox.setBounds (getWidth() - 70, 4, 64, 16);
}

void EnvelopeGraph::choose (juce::Point<float> pos)
{
    auto p = plotBounds();
    const auto& e = env();
    const float x0 = p.getX(), right = p.getRight();
    const float top = p.getY(), bottom = p.getBottom();
    const float ax = x0 + p.getWidth() * (0.05f + 0.18f * clamp01 (e.attack / 2.0f));
    const float dx = ax + p.getWidth() * (0.08f + 0.18f * clamp01 (e.decay / 3.0f));
    const float rx = right - p.getWidth() * (0.05f + 0.16f * clamp01 (e.release / 4.0f));
    const float sy = bottom - p.getHeight() * clamp01 (e.sustain);
    const float sx = dx + p.getWidth() * 0.14f;

    const std::array<std::pair<Handle, juce::Point<float>>, 4> hs {{
        { Handle::attack, { ax, top } }, { Handle::decay, { dx, sy } },
        { Handle::sustain, { juce::jmax (sx, rx), sy } }, { Handle::release, { rx, sy } }
    }};
    float best = 14.0f;
    handle = Handle::none;
    for (const auto& h : hs)
    {
        const float d = pos.getDistanceFrom (h.second);
        if (d < best) { best = d; handle = h.first; }
    }
}

void EnvelopeGraph::apply (const juce::MouseEvent& e)
{
    auto p = plotBounds();
    const float x = (float) e.x, y = (float) e.y;
    auto& en = env();
    if (handle == Handle::attack)
        en.attack = juce::jlimit (0.001f, 4.0f, (x - p.getX()) / juce::jmax (1.0f, p.getWidth() * 0.18f) * 2.0f);
    else if (handle == Handle::decay)
        en.decay = juce::jlimit (0.002f, 5.0f, (x - p.getX()) / juce::jmax (1.0f, p.getWidth() * 0.18f) * 3.0f);
    else if (handle == Handle::sustain)
        en.sustain = juce::jlimit (0.0f, 1.0f, (p.getBottom() - y) / juce::jmax (1.0f, p.getHeight()));
    else if (handle == Handle::release)
        en.release = juce::jlimit (0.005f, 8.0f, (p.getRight() - x) / juce::jmax (1.0f, p.getWidth() * 0.16f) * 4.0f);
    else
        return;
    if (notify) notify();
    repaint();
}

void EnvelopeGraph::mouseDown (const juce::MouseEvent& e) { choose (e.position); dragStart = e.position; }
void EnvelopeGraph::mouseDrag (const juce::MouseEvent& e) { apply (e); }

/* ===================================================================== */

FilterGraph::FilterGraph (WvnderAudioProcessor& p, int systemIndex, std::function<void()> changed)
    : processor (p), index (systemIndex), notify (std::move (changed))
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

juce::Rectangle<float> FilterGraph::plotBounds() const
{
    return getLocalBounds().toFloat().reduced (8.0f).withTrimmedTop (20.0f);
}

void FilterGraph::paint (juce::Graphics& g)
{
    const auto& sys = system();
    static const char* names[] = { "LP 24", "LP 12", "HP", "BP", "NOTCH" };
    drawGraphBack (g, getLocalBounds().toFloat(), juce::String ("FILTER  ") + names[juce::jlimit (0, 4, sys.filter.type)],
                   juce::String (sys.filter.cutoff, 0) + " Hz  Q " + juce::String (sys.filter.resonance, 2),
                   colours::cyan);

    auto p = plotBounds();
    g.setColour (colours::line.withAlpha (0.3f));
    for (int i = 1; i < 6; ++i)
        g.drawVerticalLine ((int) (p.getX() + p.getWidth() * (float) i / 6.0f), p.getY(), p.getBottom());
    for (int i = 1; i < 3; ++i)
        g.drawHorizontalLine ((int) (p.getY() + p.getHeight() * (float) i / 3.0f), p.getX(), p.getRight());

    const float q = 0.5f + juce::jlimit (0.0f, 1.0f, sys.filter.resonance) * 18.0f;
    const float cutoff = juce::jmax (20.0f, sys.filter.cutoff);
    const int type = juce::jlimit (0, 4, sys.filter.type);

    juce::Path path;
    for (int i = 0; i <= 96; ++i)
    {
        const float t = (float) i / 96.0f;
        const float f = 20.0f * std::pow (1000.0f, t);
        const float w = f / cutoff;
        const float den = std::sqrt ((1.0f - w * w) * (1.0f - w * w) + (w / q) * (w / q)) + 1.0e-6f;
        float mag = 1.0f / den;
        if (type == 0) mag *= mag;
        if (type == 2) mag = (w * w) / den;
        if (type == 3) mag = (w / q) / den;
        if (type == 4) mag = std::abs (1.0f - w * w) / den;
        const float db = juce::jlimit (-42.0f, 12.0f, 20.0f * std::log10 (juce::jmax (1.0e-4f, mag)));
        const float y = p.getY() + (12.0f - db) / 54.0f * p.getHeight();
        if (i == 0) path.startNewSubPath (p.getX(), y);
        else path.lineTo (p.getX() + t * p.getWidth(), y);
    }

    juce::Path fill = path;
    fill.lineTo (p.getRight(), p.getBottom());
    fill.lineTo (p.getX(), p.getBottom());
    fill.closeSubPath();
    g.setColour (colours::cyan.withAlpha (0.10f));
    g.fillPath (fill);
    g.setColour (colours::cyan);
    g.strokePath (path, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float cx = p.getX() + std::log (cutoff / 20.0f) / std::log (1000.0f) * p.getWidth();
    g.setColour (colours::cyan.withAlpha (0.5f));
    g.drawVerticalLine ((int) cx, p.getY(), p.getBottom());
}

void FilterGraph::apply (const juce::MouseEvent& e)
{
    auto p = plotBounds();
    const float t = juce::jlimit (0.0f, 1.0f, ((float) e.x - p.getX()) / juce::jmax (1.0f, p.getWidth()));
    auto& sys = system();
    sys.filter.cutoff = juce::jlimit (20.0f, 18000.0f, 20.0f * std::pow (1000.0f, t));
    sys.filter.resonance = juce::jlimit (0.0f, 1.0f, 1.0f - ((float) e.y - p.getY()) / juce::jmax (1.0f, p.getHeight()));
    if (notify) notify();
    repaint();
}

void FilterGraph::mouseDown (const juce::MouseEvent&) { dragging = true; }
void FilterGraph::mouseDrag (const juce::MouseEvent& e) { if (dragging) apply (e); }
void FilterGraph::mouseDoubleClick (const juce::MouseEvent&)
{
    system().filter.type = (system().filter.type + 1) % 5;
    if (notify) notify();
    repaint();
}

/* ===================================================================== */

LfoGraph::LfoGraph (WvnderAudioProcessor& p, int systemIndex, std::function<void()> changed)
    : processor (p), index (systemIndex), notify (std::move (changed))
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

juce::Rectangle<float> LfoGraph::plotBounds() const
{
    return getLocalBounds().toFloat().reduced (8.0f).withTrimmedTop (20.0f);
}

float LfoGraph::shapeValue (double phase) const
{
    const auto& lfo = system().lfo1;
    phase -= std::floor (phase);
    switch ((LfoShape) juce::jlimit (0, 5, lfo.shape))
    {
        case LfoShape::Sine:     return (float) std::sin (phase * 2.0 * kPi);
        case LfoShape::Triangle: return (float) (1.0 - 4.0 * std::abs (phase - 0.5));
        case LfoShape::Saw:      return (float) (2.0 * phase - 1.0);
        case LfoShape::Square:   return phase < 0.5 ? 1.0f : -1.0f;
        case LfoShape::Random:   return graphNoise ((float) phase * 17.0f) * 2.0f - 1.0f;
        case LfoShape::Perlin:
        default:
        {
            const float a = graphNoise ((float) phase * 3.0f);
            const float b = graphNoise ((float) phase * 3.0f + 1.0f);
            const float tf = (float) phase;
            const float t = tf * tf * (3.0f - 2.0f * tf);
            return (a * (1.0f - t) + b * t) * 2.0f - 1.0f;
        }
    }
}

void LfoGraph::paint (juce::Graphics& g)
{
    const auto& lfo = system().lfo1;
    static const char* shapes[] = { "SINE", "TRI", "SAW", "SQUARE", "RANDOM", "PERLIN" };
    drawGraphBack (g, getLocalBounds().toFloat(), "LFO 1  /  " + juce::String (shapes[juce::jlimit (0, 5, lfo.shape)]),
                   juce::String (lfo.rate, 2) + " Hz  " + juce::String (lfo.amount, 2),
                   colours::cyan);

    auto p = plotBounds();
    const float mid = p.getCentreY();
    g.setColour (colours::line.withAlpha (0.4f));
    g.drawHorizontalLine ((int) mid, p.getX(), p.getRight());

    juce::Path path;
    const int points = 240;
    for (int i = 0; i <= points; ++i)
    {
        const float t = (float) i / (float) points;
        const float v = shapeValue ((double) t * 2.0) * lfo.amount;
        const float y = mid - v * p.getHeight() * 0.42f;
        if (i == 0) path.startNewSubPath (p.getX(), y);
        else path.lineTo (p.getX() + t * p.getWidth(), y);
    }
    g.setColour (colours::cyan);
    g.strokePath (path, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void LfoGraph::apply (const juce::MouseEvent& e)
{
    auto p = plotBounds();
    const float t = juce::jlimit (0.0f, 1.0f, ((float) e.x - p.getX()) / juce::jmax (1.0f, p.getWidth()));
    auto& lfo = system().lfo1;
    lfo.rate = juce::jlimit (0.01f, 20.0f, 0.01f * std::pow (2000.0f, t));
    lfo.amount = juce::jlimit (0.0f, 1.0f, 1.0f - ((float) e.y - p.getY()) / juce::jmax (1.0f, p.getHeight()));
    if (notify) notify();
    repaint();
}

void LfoGraph::mouseDrag (const juce::MouseEvent& e) { apply (e); }
void LfoGraph::mouseDoubleClick (const juce::MouseEvent&)
{
    system().lfo1.shape = (system().lfo1.shape + 1) % 6;
    if (notify) notify();
    repaint();
}

/* ===================================================================== */

SourceGraph::SourceGraph (WvnderAudioProcessor& p, int systemIndex, std::function<void()> changed)
    : processor (p), index (systemIndex), notify (std::move (changed))
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

juce::Rectangle<float> SourceGraph::plotBounds() const
{
    return getLocalBounds().toFloat().reduced (8.0f).withTrimmedTop (20.0f);
}

void SourceGraph::paint (juce::Graphics& g)
{
    const auto& sys = system();
    const auto& def = sourceDef (sys.sourceMode);
    const int algo = sys.sourceAlgo;
    juce::String subtitle = def.name;
    if (def.algorithms.size() > 0)
        subtitle += " / " + def.algorithms[juce::jlimit (0, def.algorithms.size() - 1, algo)];
    drawGraphBack (g, getLocalBounds().toFloat(), "SOURCE  /  " + subtitle,
                   "DRAG TO SHAPE", colours::cyan);

    auto p = plotBounds();
    const float mid = p.getCentreY();
    g.setColour (colours::line.withAlpha (0.35f));
    g.drawHorizontalLine ((int) mid, p.getX(), p.getRight());

    const auto& x = sys.source;
    juce::Path path;

    if (sys.sourceMode == (int) SourceMode::Tone)
    {
        const float morph = clamp01 (x[0]);
        const float fm = clamp01 (x[1]);
        const float fold = clamp01 (x[4]);
        const int points = 220;
        for (int i = 0; i <= points; ++i)
        {
            const float t = (float) i / (float) points;
            const double ph = (double) t * 3.0;
            const double base = std::sin (ph * 2.0 * kPi + std::sin (ph * 4.0 * kPi) * fm * 1.5);
            const double tri = 1.0 - 4.0 * std::abs (std::fmod (ph, 1.0) - 0.5);
            const double saw = 2.0 * std::fmod (ph, 1.0) - 1.0;
            const double sq = std::fmod (ph, 1.0) < 0.5 ? 1.0 : -1.0;
            double v = base * (1.0f - morph) + (morph < 0.5f ? tri : saw) * morph;
            v = std::sin (v * (1.0 + 9.0 * fold)) * (1.0f - fold * 0.4f) + sq * fold * 0.25f;
            const float y = mid - (float) v * p.getHeight() * 0.38f;
            if (i == 0) path.startNewSubPath (p.getX(), y);
            else path.lineTo (p.getX() + t * p.getWidth(), y);
        }
    }
    else if (sys.sourceMode == (int) SourceMode::Model)
    {
        const float decay = clamp01 (x[2]);
        const float bright = clamp01 (x[1]);
        const int points = 240;
        const bool string = algo == 1;
        for (int i = 0; i <= points; ++i)
        {
            const float t = (float) i / (float) points;
            const float env = std::exp (-t * (1.5f + (1.0f - decay) * 5.0f));
            double v = 0.0;
            if (string)
                v = std::sin (t * 25.0 * kPi + std::sin (t * 50.0 * kPi) * bright * 2.0) * env;
            else
                v = (std::sin (t * 20.0 * kPi) * 0.6 + std::sin (t * 41.0 * kPi) * 0.25
                    + std::sin (t * 63.0 * kPi) * 0.15) * env;
            const float y = mid - (float) v * p.getHeight() * 0.38f;
            if (i == 0) path.startNewSubPath (p.getX(), y);
            else path.lineTo (p.getX() + t * p.getWidth(), y);
        }
    }
    else if (sys.sourceMode == (int) SourceMode::Recoil)
    {
        const float feedback = clamp01 (x[1]);
        const float cross = clamp01 (x[2]);
        const int points = 220;
        for (int i = 0; i <= points; ++i)
        {
            const float t = (float) i / (float) points;
            const double a = std::sin (t * 6.0 * kPi);
            const double b = std::sin (t * 6.0 * kPi * 1.01 + cross * 2.0);
            double v = std::tanh (a + b * 0.5 + feedback * (a - b) * 0.7);
            const float y = mid - (float) v * p.getHeight() * 0.38f;
            if (i == 0) path.startNewSubPath (p.getX(), y);
            else path.lineTo (p.getX() + t * p.getWidth(), y);
        }
    }
    else if (sys.sourceMode == (int) SourceMode::Mouth)
    {
        const float vowel = clamp01 (x[0]);
        const float formant = 0.55f + x[3];
        juce::Path env;
        const int points = 160;
        for (int i = 0; i <= points; ++i)
        {
            const float t = (float) i / (float) points;
            const float f1 = (300.0f + vowel * 500.0f) * formant;
            const float f2 = (900.0f + vowel * 900.0f) * formant;
            const float f3 = (2400.0f + vowel * 600.0f) * formant;
            const float f = 100.0f + t * 3800.0f;
            auto peak = [&] (float c) { const float d = (f - c) / (90.0f + c * 0.05f); return std::exp (-d * d); };
            const float v = peak (f1) + peak (f2) * 0.6f + peak (f3) * 0.35f;
            const float y = p.getBottom() - v * p.getHeight() * 0.8f;
            if (i == 0) env.startNewSubPath (p.getX(), y);
            else env.lineTo (p.getX() + t * p.getWidth(), y);
        }
        path = env;
    }
    else
    {
        const float speed = (x[3] - 0.5f) * 2.0f;
        const int points = 260;
        for (int i = 0; i <= points; ++i)
        {
            const float t = (float) i / (float) points;
            const float env = 0.55f + 0.45f * std::sin (t * 19.0f + speed * 3.0f);
            const double v = (std::sin (t * 43.0 * kPi) * 0.55 + std::sin (t * 97.0 * kPi) * 0.25
                              + graphNoise (t * 300.0f) * 0.2) * env;
            const float y = mid - (float) v * p.getHeight() * 0.35f;
            if (i == 0) path.startNewSubPath (p.getX(), y);
            else path.lineTo (p.getX() + t * p.getWidth(), y);
        }
    }

    g.setColour (colours::cyan);
    g.strokePath (path, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (sys.sourceMode == (int) SourceMode::Sample)
    {
        const float start = clamp01 (x[1]);
        const float length = juce::jlimit (0.02f, 1.0f, x[2]);
        g.setColour (colours::cyan.withAlpha (0.08f));
        g.fillRect (p.getX() + start * p.getWidth(), p.getY(), length * p.getWidth(), p.getHeight());
        g.setColour (colours::cyan.withAlpha (0.7f));
        g.drawVerticalLine ((int) (p.getX() + start * p.getWidth()), p.getY(), p.getBottom());
        g.drawVerticalLine ((int) (p.getX() + juce::jmin (1.0f, start + length) * p.getWidth()), p.getY(), p.getBottom());
    }
}

void SourceGraph::apply (const juce::MouseEvent& e)
{
    auto p = plotBounds();
    auto& sys = system();
    const float tx = juce::jlimit (0.0f, 1.0f, ((float) e.x - p.getX()) / juce::jmax (1.0f, p.getWidth()));
    const float ty = juce::jlimit (0.0f, 1.0f, 1.0f - ((float) e.y - p.getY()) / juce::jmax (1.0f, p.getHeight()));
    auto& x = sys.source;

    switch ((SourceMode) sys.sourceMode)
    {
        case SourceMode::Tone:   x[0] = tx; x[1] = ty; break;
        case SourceMode::Model:  x[2] = ty; x[1] = tx; break;
        case SourceMode::Recoil: x[1] = ty; x[2] = tx; break;
        case SourceMode::Mouth:  x[0] = tx; x[3] = ty; break;
        case SourceMode::Sample: x[1] = tx; x[2] = juce::jmax (0.02f, ty); break;
    }
    if (notify) notify();
    repaint();
}

void SourceGraph::mouseDrag (const juce::MouseEvent& e) { apply (e); }
void SourceGraph::mouseDoubleClick (const juce::MouseEvent&)
{
    auto& sys = system();
    sys.sourceAlgo = (sys.sourceAlgo + 1) % juce::jmax (1, sourceDef (sys.sourceMode).algorithms.size());
    if (notify) notify();
    repaint();
}

/* ===================================================================== */

VisualToolsPage::VisualToolsPage (WvnderAudioProcessor& p, int systemIndex, std::function<void()> changed)
    : envelope (p, systemIndex, changed),
      filter (p, systemIndex, changed),
      lfo (p, systemIndex, changed),
      source (p, systemIndex, changed)
{
    addAndMakeVisible (envelope);
    addAndMakeVisible (filter);
    addAndMakeVisible (lfo);
    addAndMakeVisible (source);
}

void VisualToolsPage::sync()
{
    envelope.sync();
    filter.sync();
    lfo.sync();
    source.sync();
}

void VisualToolsPage::paint (juce::Graphics& g)
{
    juce::ignoreUnused (g);
}

void VisualToolsPage::resized()
{
    auto area = getLocalBounds().reduced (4);
    const int gap = 6;
    const int w = (area.getWidth() - gap) / 2;
    const int h = (area.getHeight() - gap) / 2;
    envelope.setBounds (area.getX(), area.getY(), w, h);
    filter.setBounds (area.getX() + w + gap, area.getY(), w, h);
    lfo.setBounds (area.getX(), area.getY() + h + gap, w, h);
    source.setBounds (area.getX() + w + gap, area.getY() + h + gap, w, h);
}
} // namespace wv
