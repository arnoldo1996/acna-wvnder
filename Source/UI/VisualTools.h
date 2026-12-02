#pragma once

#include "../PluginProcessor.h"
#include "Widgets.h"

namespace wv
{
/* Visual, draggable synth-shaping tools. Each graph edits the current System. */
class EnvelopeGraph : public juce::Component
{
public:
    EnvelopeGraph (WvnderAudioProcessor&, int systemIndex, std::function<void()> changed);
    void sync();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    enum class Handle { none, attack, decay, sustain, release };
    EnvParams& env();
    const EnvParams& env() const;
    juce::Rectangle<float> plotBounds() const;
    void choose (juce::Point<float>);
    void apply (const juce::MouseEvent&);

    WvnderAudioProcessor& processor;
    int index = 0;
    std::function<void()> notify;
    int target = 0;
    juce::ComboBox targetBox;
    Handle handle = Handle::none;
    juce::Point<float> dragStart;
};

class FilterGraph : public juce::Component
{
public:
    FilterGraph (WvnderAudioProcessor&, int systemIndex, std::function<void()> changed);
    void sync() { repaint(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void apply (const juce::MouseEvent&);
    juce::Rectangle<float> plotBounds() const;
    SystemParams& system() { return processor.patch().systems[(size_t) index]; }
    WvnderAudioProcessor& processor;
    int index = 0;
    std::function<void()> notify;
    bool dragging = false;
};

class LfoGraph : public juce::Component
{
public:
    LfoGraph (WvnderAudioProcessor&, int systemIndex, std::function<void()> changed);
    void sync() { repaint(); }
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void apply (const juce::MouseEvent&);
    float shapeValue (double phase) const;
    juce::Rectangle<float> plotBounds() const;
    SystemParams& system() { return processor.patch().systems[(size_t) index]; }
    const SystemParams& system() const { return processor.patch().systems[(size_t) index]; }
    WvnderAudioProcessor& processor;
    int index = 0;
    std::function<void()> notify;
};

class SourceGraph : public juce::Component
{
public:
    SourceGraph (WvnderAudioProcessor&, int systemIndex, std::function<void()> changed);
    void sync() { repaint(); }
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void apply (const juce::MouseEvent&);
    juce::Rectangle<float> plotBounds() const;
    SystemParams& system() { return processor.patch().systems[(size_t) index]; }
    WvnderAudioProcessor& processor;
    int index = 0;
    std::function<void()> notify;
};

class VisualToolsPage : public juce::Component
{
public:
    VisualToolsPage (WvnderAudioProcessor&, int systemIndex, std::function<void()> changed);
    void sync();
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    EnvelopeGraph envelope;
    FilterGraph filter;
    LfoGraph lfo;
    SourceGraph source;
};
} // namespace wv
