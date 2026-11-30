#include "PluginEditor.h"
#include "VisualTools.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace wv
{
namespace
{
void fillCombo (juce::ComboBox& box, const juce::StringArray& names, int selected)
{
    box.clear (juce::dontSendNotification);
    for (int i = 0; i < names.size(); ++i)
        box.addItem (names[i], i + 1);
    if (names.size() > 0)
        box.setSelectedId (juce::jlimit (1, names.size(), selected + 1), juce::dontSendNotification);
}

int firstModeInCategory (int category)
{
    for (const auto& d : motionDefs())
        if ((int) d.category == category)
            return (int) d.mode;
    return 0;
}

juce::StringArray filterNames()
{
    return { "LP 24dB", "LP 12dB", "High Pass", "Band Pass", "Notch" };
}

juce::StringArray lfoShapeNames()
{
    return { "Sine", "Triangle", "Saw", "Square", "Random", "Perlin" };
}

juce::StringArray rootNames()
{
    return { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
}

std::unique_ptr<Knob> makeKnob (juce::Component& parent, const juce::String& label,
                                double lo, double hi, double value, double step,
                                const juce::String& suffix,
                                std::function<void (double)> onChange,
                                std::function<void()> onRelease = {})
{
    auto k = std::make_unique<Knob> (label, lo, hi, value, step, suffix);
    k->onChange = std::move (onChange);
    if (onRelease) k->onRelease = std::move (onRelease);
    parent.addAndMakeVisible (*k);
    return k;
}

int modDestForKey (int sourceMode, const juce::String& key)
{
    juce::ignoreUnused (sourceMode);
    if (key == "fm") return (int) ModDest::Fm;
    if (key == "symmetry" || key == "morph") return (int) ModDest::Symmetry;
    if (key == "fold") return (int) ModDest::Wavefold;
    if (key == "formant" || key == "vowel" || key == "glottis" || key == "tongue")
        return (int) ModDest::Formant;
    if (key == "decay" || key == "material") return (int) ModDest::Decay;
    if (key == "start" || key == "speed" || key == "grain" || key == "length"
        || key == "spray" || key == "position" || key == "slot")
        return (int) ModDest::SamplePos;
    if (key == "ensemble") return (int) ModDest::Ensemble;
    if (key == "feedback" || key == "nonlinear" || key == "growl" || key == "drive")
        return (int) ModDest::Drive;
    if (key == "level" || key == "sub" || key == "breath" || key == "noise")
        return (int) ModDest::Gain;
    if (key == "tone" || key == "bright" || key == "throat") return (int) ModDest::Cutoff;
    if (key == "res") return (int) ModDest::Resonance;
    return -1;
}
} // namespace

/* ===================================================================== */

class MotionPage : public juce::Component
{
public:
    MotionPage (WvnderAudioProcessor& p, int sysIndex, std::function<void()> changed)
        : processor (p), index (sysIndex), notify (std::move (changed))
    {
        auto& sys = system();
        auto cb = [this] { if (notify) notify(); };

        bodies = makeKnob (*this, "Bodies", 1, kMaxBodies, sys.bodies, 1, "", [this, cb] (double v) { system().bodies = (int) v; cb(); });
        listeners = makeKnob (*this, "Listeners", 1, 16, sys.listeners, 1, "", [this, cb] (double v) { system().listeners = (int) v; cb(); });
        emitRate = makeKnob (*this, "Emit Rate", 0.05, 12.0, sys.emitRate, 0.01, " Hz", [this, cb] (double v) { system().emitRate = (float) v; cb(); });
        emitProb = makeKnob (*this, "Probability", 0, 1, sys.emitProbability, 0.01, "", [this, cb] (double v) { system().emitProbability = (float) v; cb(); });
        emitVel = makeKnob (*this, "Velocity", 0, 1, sys.emitVelocity, 0.01, "", [this, cb] (double v) { system().emitVelocity = (float) v; cb(); });
        emitLen = makeKnob (*this, "Length", 0.05, 3, sys.emitLength, 0.01, "x", [this, cb] (double v) { system().emitLength = (float) v; cb(); });
        emitOct = makeKnob (*this, "Octave", -3, 3, sys.emitOctave, 1, "", [this, cb] (double v) { system().emitOctave = (int) v; cb(); });

        autoEmit.setButtonText ("AUTO EMIT");
        autoEmit.setToggleState (sys.autoEmit, juce::dontSendNotification);
        autoEmit.onClick = [this, cb] { system().autoEmit = autoEmit.getToggleState(); cb(); };
        addAndMakeVisible (autoEmit);

        emitSync.setButtonText ("SYNC");
        emitSync.setToggleState (sys.emitSync, juce::dontSendNotification);
        emitSync.onClick = [this, cb] { system().emitSync = emitSync.getToggleState(); cb(); };
        addAndMakeVisible (emitSync);

        rebuild();
    }

    void rebuild()
    {
        for (auto& k : defKnobs) removeChildComponent (k.get());
        defKnobs.clear();
        const auto& def = motionDef ((MotionMode) system().mode);
        for (size_t i = 0; i < def.params.size() && i < (size_t) kMaxMotionPrm; ++i)
        {
            const auto& pd = def.params[i];
            auto k = makeKnob (*this, pd.label, pd.min, pd.max, system().motion[i], pd.step, pd.suffix,
                               [this, i] (double v) { system().motion[i] = (float) v; if (notify) notify(); });
            defKnobs.push_back (std::move (k));
        }
        resized();
    }

    void sync()
    {
        const auto& sys = system();
        bodies->setValue (sys.bodies);
        listeners->setValue (sys.listeners);
        emitRate->setValue (sys.emitRate);
        emitProb->setValue (sys.emitProbability);
        emitVel->setValue (sys.emitVelocity);
        emitLen->setValue (sys.emitLength);
        emitOct->setValue (sys.emitOctave);
        autoEmit.setToggleState (sys.autoEmit, juce::dontSendNotification);
        emitSync.setToggleState (sys.emitSync, juce::dontSendNotification);
        for (size_t i = 0; i < defKnobs.size() && i < (size_t) kMaxMotionPrm; ++i)
            defKnobs[i]->setValue (sys.motion[i]);
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().reduced (6);
        drawSectionLabel (g, r.removeFromTop (18), "Motion behaviour");
        r.removeFromTop (72);
        drawSectionLabel (g, r.removeFromTop (18), "Emission");
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (6);
        area.removeFromTop (18);
        auto row = area.removeFromTop (72);
        const int n = juce::jmax (1, (int) defKnobs.size());
        const int cols = juce::jmin (n, 6);
        const int rows = (n + cols - 1) / cols;
        const int cw = row.getWidth() / cols;
        for (size_t i = 0; i < defKnobs.size(); ++i)
        {
            const int rr = (int) i / cols;
            defKnobs[i]->setBounds (row.getX() + (int) (i % (size_t) cols) * cw,
                                    row.getY() + rr * (row.getHeight() / rows), cw, row.getHeight() / rows);
        }
        area.removeFromTop (18);
        auto em = area.removeFromTop (72);
        auto toggles = em.removeFromRight (120).reduced (4);
        autoEmit.setBounds (toggles.removeFromTop (toggles.getHeight() / 2).reduced (2));
        emitSync.setBounds (toggles.reduced (2));
        const int ec = 7;
        const int ew = em.getWidth() / ec;
        std::array<Knob*, 7> ks { bodies.get(), listeners.get(), emitRate.get(), emitProb.get(),
                                  emitVel.get(), emitLen.get(), emitOct.get() };
        for (int i = 0; i < ec; ++i)
            if (ks[(size_t) i] != nullptr)
                ks[(size_t) i]->setBounds (em.getX() + i * ew, em.getY(), ew, em.getHeight());
    }

private:
    SystemParams& system() { return processor.patch().systems[(size_t) index]; }
    WvnderAudioProcessor& processor;
    int index = 0;
    std::function<void()> notify;
    std::vector<std::unique_ptr<Knob>> defKnobs;
    std::unique_ptr<Knob> bodies, listeners, emitRate, emitProb, emitVel, emitLen, emitOct;
    juce::ToggleButton autoEmit, emitSync;
};

/* ===================================================================== */

class SourcePage : public juce::Component
{
public:
    SourcePage (WvnderAudioProcessor& p, int sysIndex, std::function<void()> changed,
                std::function<void (int, int)> assigner)
        : processor (p), index (sysIndex), notify (std::move (changed)), assign (std::move (assigner))
    {
        auto& sys = system();
        auto cb = [this] { if (notify) notify(); };

        fillCombo (sourceBox, sourceNames(), sys.sourceMode);
        sourceBox.onChange = [this, cb]
        {
            system().setSource (sourceBox.getSelectedId() - 1);
            fillCombo (algoBox, sourceDef (system().sourceMode).algorithms, 0);
            rebuild();
            cb();
        };
        addAndMakeVisible (sourceBox);

        fillCombo (algoBox, sourceDef (sys.sourceMode).algorithms, sys.sourceAlgo);
        algoBox.onChange = [this, cb] { system().sourceAlgo = algoBox.getSelectedId() - 1; cb(); };
        addAndMakeVisible (algoBox);

        fillCombo (filterBox, filterNames(), sys.filter.type);
        filterBox.onChange = [this, cb] { system().filter.type = filterBox.getSelectedId() - 1; cb(); };
        addAndMakeVisible (filterBox);

        fillCombo (scaleBox, scaleNames(), sys.scale);
        scaleBox.onChange = [this, cb] { system().scale = scaleBox.getSelectedId() - 1; cb(); };
        addAndMakeVisible (scaleBox);

        fillCombo (rootBox, rootNames(), sys.root);
        rootBox.onChange = [this, cb] { system().root = rootBox.getSelectedId() - 1; cb(); };
        addAndMakeVisible (rootBox);

        cutoff = makeKnob (*this, "Cutoff", 30, 18000, sys.filter.cutoff, 1, " Hz", [this, cb] (double v) { system().filter.cutoff = (float) v; cb(); });
        resonance = makeKnob (*this, "Resonance", 0, 1, sys.filter.resonance, 0.01, "", [this, cb] (double v) { system().filter.resonance = (float) v; cb(); });
        fdrive = makeKnob (*this, "Drive", 0, 1, sys.filter.drive, 0.01, "", [this, cb] (double v) { system().filter.drive = (float) v; cb(); });
        fenv = makeKnob (*this, "Env Amt", 0, 1, sys.filter.envAmount, 0.01, "", [this, cb] (double v) { system().filter.envAmount = (float) v; cb(); });
        fkey = makeKnob (*this, "Keytrack", 0, 1, sys.filter.keytrack, 0.01, "", [this, cb] (double v) { system().filter.keytrack = (float) v; cb(); });
        cutoff->setModDestination ((int) ModDest::Cutoff, [this] (int src) { if (assign) assign ((int) ModDest::Cutoff, src); });
        resonance->setModDestination ((int) ModDest::Resonance, [this] (int src) { if (assign) assign ((int) ModDest::Resonance, src); });
        fdrive->setModDestination ((int) ModDest::Drive, [this] (int src) { if (assign) assign ((int) ModDest::Drive, src); });

        a = makeKnob (*this, "Attack", 0.001, 4, sys.ampEnv.attack, 0.001, " s", [this, cb] (double v) { system().ampEnv.attack = (float) v; cb(); });
        d = makeKnob (*this, "Decay", 0.002, 5, sys.ampEnv.decay, 0.001, " s", [this, cb] (double v) { system().ampEnv.decay = (float) v; cb(); });
        s = makeKnob (*this, "Sustain", 0, 1, sys.ampEnv.sustain, 0.01, "", [this, cb] (double v) { system().ampEnv.sustain = (float) v; cb(); });
        relKnob = makeKnob (*this, "Release", 0.005, 8, sys.ampEnv.release, 0.001, " s", [this, cb] (double v) { system().ampEnv.release = (float) v; cb(); });

        octave = makeKnob (*this, "Octave", 0, 8, sys.octave, 1, "", [this, cb] (double v) { system().octave = (int) v; cb(); });
        range = makeKnob (*this, "Range", 0.25, 6, sys.pitchRange, 0.01, " oct", [this, cb] (double v) { system().pitchRange = (float) v; cb(); });
        glide = makeKnob (*this, "Glide", 0, 2, sys.glide, 0.001, " s", [this, cb] (double v) { system().glide = (float) v; cb(); });
        bend = makeKnob (*this, "Bend", 1, 96, sys.bendRange, 1, " st", [this, cb] (double v) { system().bendRange = (float) v; cb(); });

        quantize.setButtonText ("QUANTIZE");
        quantize.setToggleState (sys.quantize, juce::dontSendNotification);
        quantize.onClick = [this, cb] { system().quantize = quantize.getToggleState(); cb(); };
        addAndMakeVisible (quantize);

        rebuild();
    }

    void rebuild()
    {
        for (auto& k : srcKnobs) removeChildComponent (k.get());
        srcKnobs.clear();
        const auto& def = sourceDef (system().sourceMode);
        for (size_t i = 0; i < def.params.size() && i < (size_t) kMaxSourcePrm; ++i)
        {
            const auto& pd = def.params[i];
            auto k = makeKnob (*this, pd.label, pd.min, pd.max, system().source[i], pd.step, pd.suffix,
                               [this, i] (double v) { system().source[i] = (float) v; if (notify) notify(); });
            const int dest = modDestForKey (system().sourceMode, pd.key);
            if (dest >= 0)
                k->setModDestination (dest, [this, dest] (int src) { if (assign) assign (dest, src); });
            srcKnobs.push_back (std::move (k));
        }
        resized();
        refreshBadges();
    }

    void sync()
    {
        const auto& sys = system();
        fillCombo (sourceBox, sourceNames(), sys.sourceMode);
        fillCombo (algoBox, sourceDef (sys.sourceMode).algorithms, sys.sourceAlgo);
        fillCombo (filterBox, filterNames(), sys.filter.type);
        fillCombo (scaleBox, scaleNames(), sys.scale);
        fillCombo (rootBox, rootNames(), sys.root);
        cutoff->setValue (sys.filter.cutoff);
        resonance->setValue (sys.filter.resonance);
        fdrive->setValue (sys.filter.drive);
        fenv->setValue (sys.filter.envAmount);
        fkey->setValue (sys.filter.keytrack);
        a->setValue (sys.ampEnv.attack);
        d->setValue (sys.ampEnv.decay);
        s->setValue (sys.ampEnv.sustain);
        relKnob->setValue (sys.ampEnv.release);
        octave->setValue (sys.octave);
        range->setValue (sys.pitchRange);
        glide->setValue (sys.glide);
        bend->setValue (sys.bendRange);
        quantize.setToggleState (sys.quantize, juce::dontSendNotification);
        for (size_t i = 0; i < srcKnobs.size() && i < (size_t) kMaxSourcePrm; ++i)
            srcKnobs[i]->setValue (sys.source[i]);
        refreshBadges();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().reduced (6);
        drawSectionLabel (g, r.removeFromTop (18), "Audio source");
        r.removeFromTop (26 + 118 + 26);
        drawSectionLabel (g, r.removeFromTop (18), "Source filter");
        r.removeFromTop (8 + 26 + 70);
        drawSectionLabel (g, r.removeFromTop (18), "Amplitude envelope");
        r.removeFromTop (8);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (6);
        area.removeFromTop (18);
        auto top = area.removeFromTop (26);
        sourceBox.setBounds (top.removeFromLeft (120));
        top.removeFromLeft (6);
        algoBox.setBounds (top.removeFromLeft (120));

        auto src = area.removeFromTop (118);
        const int n = juce::jmax (1, (int) srcKnobs.size());
        const int cols = juce::jmin (n, 5);
        const int rows = (n + cols - 1) / cols;
        const int cw = src.getWidth() / cols;
        for (size_t i = 0; i < srcKnobs.size(); ++i)
        {
            const int rr = (int) i / cols;
            srcKnobs[i]->setBounds (src.getX() + (int) (i % (size_t) cols) * cw,
                                    src.getY() + rr * (src.getHeight() / rows), cw, src.getHeight() / rows);
        }

        area.removeFromTop (26);
        auto fr = area.removeFromTop (26);
        filterBox.setBounds (fr.removeFromLeft (100));
        auto fk = area.removeFromTop (70);
        std::array<Knob*, 5> fks { cutoff.get(), resonance.get(), fdrive.get(), fenv.get(), fkey.get() };
        const int fw = fk.getWidth() / 5;
        for (int i = 0; i < 5; ++i) fks[(size_t) i]->setBounds (fk.getX() + i * fw, fk.getY(), fw, fk.getHeight());

        area.removeFromTop (34);
        auto env = area.removeFromTop (70);
        std::array<Knob*, 8> eks { a.get(), d.get(), s.get(), relKnob.get(), octave.get(), range.get(), glide.get(), bend.get() };
        const int ew = env.getWidth() / 8;
        for (int i = 0; i < 8; ++i) eks[(size_t) i]->setBounds (env.getX() + i * ew, env.getY(), ew, env.getHeight());

        auto tune = area.removeFromTop (26);
        scaleBox.setBounds (tune.removeFromLeft (120));
        tune.removeFromLeft (6);
        rootBox.setBounds (tune.removeFromLeft (64));
        tune.removeFromLeft (8);
        quantize.setBounds (tune.removeFromLeft (90));
    }

private:
    SystemParams& system() { return processor.patch().systems[(size_t) index]; }

    void refreshBadges()
    {
        applyModBadges (*cutoff, system());
        applyModBadges (*resonance, system());
        applyModBadges (*fdrive, system());
        for (auto& k : srcKnobs) applyModBadges (*k, system());
    }

    WvnderAudioProcessor& processor;
    int index = 0;
    std::function<void()> notify;
    std::function<void (int, int)> assign;
    std::vector<std::unique_ptr<Knob>> srcKnobs;
    juce::ComboBox sourceBox, algoBox, filterBox, scaleBox, rootBox;
    std::unique_ptr<Knob> cutoff, resonance, fdrive, fenv, fkey;
    std::unique_ptr<Knob> a, d, s, relKnob, octave, range, glide, bend;
    juce::ToggleButton quantize;
};

/* ===================================================================== */

class StepSeqEditor : public juce::Component
{
public:
    StepSeqEditor (WvnderAudioProcessor& p, int sysIndex, std::function<void()> changed)
        : processor (p), index (sysIndex), notify (std::move (changed))
    {
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    }

    void paint (juce::Graphics& g) override
    {
        auto area = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (colours::panelAlt);
        g.fillRoundedRectangle (area, 3.0f);
        const auto& sys = system();
        const int steps = juce::jlimit (1, kSeqSteps, sys.seq.steps);
        const float w = area.getWidth() / (float) steps;
        for (int i = 0; i < steps; ++i)
        {
            const float v = juce::jlimit (0.0f, 1.0f, sys.seq.values[(size_t) i]);
            auto bar = juce::Rectangle<float> (area.getX() + (float) i * w + 2.0f,
                                              area.getY() + (1.0f - v) * area.getHeight(),
                                              w - 4.0f, v * area.getHeight());
            g.setColour ((i == dragIndex ? colours::amber : colours::cyan).withAlpha (0.75f));
            g.fillRoundedRectangle (bar, 2.0f);
        }
        g.setColour (colours::line);
        g.drawRoundedRectangle (area, 3.0f, 1.0f);
    }

    void mouseDown (const juce::MouseEvent& e) override { apply (e); }
    void mouseDrag (const juce::MouseEvent& e) override { apply (e); }
    void mouseUp (const juce::MouseEvent&) override { dragIndex = -1; repaint(); }

    void refresh() { repaint(); }

private:
    SystemParams& system() { return processor.patch().systems[(size_t) index]; }

    void apply (const juce::MouseEvent& e)
    {
        const int steps = juce::jlimit (1, kSeqSteps, system().seq.steps);
        const int i = juce::jlimit (0, steps - 1, (int) ((float) e.x / juce::jmax (1.0f, (float) getWidth()) * (float) steps));
        const float v = juce::jlimit (0.0f, 1.0f, 1.0f - (float) e.y / juce::jmax (1.0f, (float) getHeight()));
        system().seq.values[(size_t) i] = v;
        dragIndex = i;
        if (notify) notify();
        repaint();
    }

    WvnderAudioProcessor& processor;
    int index = 0;
    std::function<void()> notify;
    int dragIndex = -1;
};

/* ===================================================================== */

class ModPage : public juce::Component
{
public:
    ModPage (WvnderAudioProcessor& p, int sysIndex, std::function<void()> changed)
        : processor (p), index (sysIndex), notify (std::move (changed)),
          stepEditor (p, sysIndex, notify)
    {
        auto& sys = system();
        auto cb = [this] { if (notify) notify(); };

        fillCombo (lfo1Shape, lfoShapeNames(), sys.lfo1.shape);
        fillCombo (lfo2Shape, lfoShapeNames(), sys.lfo2.shape);
        lfo1Shape.onChange = [this, cb] { system().lfo1.shape = lfo1Shape.getSelectedId() - 1; cb(); };
        lfo2Shape.onChange = [this, cb] { system().lfo2.shape = lfo2Shape.getSelectedId() - 1; cb(); };
        addAndMakeVisible (lfo1Shape);
        addAndMakeVisible (lfo2Shape);

        lfo1Rate = makeKnob (*this, "LFO1 Rate", 0.01, 20, sys.lfo1.rate, 0.01, " Hz", [this, cb] (double v) { system().lfo1.rate = (float) v; cb(); });
        lfo1Amt = makeKnob (*this, "LFO1 Amt", 0, 1, sys.lfo1.amount, 0.01, "", [this, cb] (double v) { system().lfo1.amount = (float) v; cb(); });
        lfo2Rate = makeKnob (*this, "LFO2 Rate", 0.01, 20, sys.lfo2.rate, 0.01, " Hz", [this, cb] (double v) { system().lfo2.rate = (float) v; cb(); });
        lfo2Amt = makeKnob (*this, "LFO2 Amt", 0, 1, sys.lfo2.amount, 0.01, "", [this, cb] (double v) { system().lfo2.amount = (float) v; cb(); });

        env1a = makeKnob (*this, "E1 A", 0.001, 4, sys.modEnv1.attack, 0.001, " s", [this, cb] (double v) { system().modEnv1.attack = (float) v; cb(); });
        env1d = makeKnob (*this, "E1 D", 0.002, 5, sys.modEnv1.decay, 0.001, " s", [this, cb] (double v) { system().modEnv1.decay = (float) v; cb(); });
        env1s = makeKnob (*this, "E1 S", 0, 1, sys.modEnv1.sustain, 0.01, "", [this, cb] (double v) { system().modEnv1.sustain = (float) v; cb(); });
        env1r = makeKnob (*this, "E1 R", 0.005, 8, sys.modEnv1.release, 0.001, " s", [this, cb] (double v) { system().modEnv1.release = (float) v; cb(); });
        env2a = makeKnob (*this, "E2 A", 0.001, 4, sys.modEnv2.attack, 0.001, " s", [this, cb] (double v) { system().modEnv2.attack = (float) v; cb(); });
        env2d = makeKnob (*this, "E2 D", 0.002, 5, sys.modEnv2.decay, 0.001, " s", [this, cb] (double v) { system().modEnv2.decay = (float) v; cb(); });
        env2s = makeKnob (*this, "E2 S", 0, 1, sys.modEnv2.sustain, 0.01, "", [this, cb] (double v) { system().modEnv2.sustain = (float) v; cb(); });
        env2r = makeKnob (*this, "E2 R", 0.005, 8, sys.modEnv2.release, 0.001, " s", [this, cb] (double v) { system().modEnv2.release = (float) v; cb(); });

        seqRate = makeKnob (*this, "Seq Rate", 0.1, 30, sys.seq.rate, 0.01, " Hz", [this, cb] (double v) { system().seq.rate = (float) v; cb(); });
        seqSteps = makeKnob (*this, "Steps", 1, 8, sys.seq.steps, 1, "", [this, cb] (double v) { system().seq.steps = (int) v; cb(); stepEditor.refresh(); });
        spray = makeKnob (*this, "Spray", 0, 1, sys.spray, 0.01, "", [this, cb] (double v) { system().spray = (float) v; cb(); });
        addAndMakeVisible (stepEditor);

        rep1.setButtonText ("E1 REP");
        rep1.setToggleState (sys.modEnv1.repeat, juce::dontSendNotification);
        rep1.onClick = [this, cb] { system().modEnv1.repeat = rep1.getToggleState(); cb(); };
        addAndMakeVisible (rep1);
        rep2.setButtonText ("E2 REP");
        rep2.setToggleState (sys.modEnv2.repeat, juce::dontSendNotification);
        rep2.onClick = [this, cb] { system().modEnv2.repeat = rep2.getToggleState(); cb(); };
        addAndMakeVisible (rep2);

        for (int i = 0; i < 12; ++i)
        {
            auto& row = routes[(size_t) i];
            fillCombo (row.src, modSourceNames(), sys.mod[(size_t) i].src);
            fillCombo (row.dest, modDestNames(), sys.mod[(size_t) i].dest);
            row.src.onChange = [this, i, cb] { system().mod[(size_t) i].src = routes[(size_t) i].src.getSelectedId() - 1; cb(); };
            row.dest.onChange = [this, i, cb] { system().mod[(size_t) i].dest = routes[(size_t) i].dest.getSelectedId() - 1; cb(); };
            row.amount = makeKnob (*this, "AMT", -1, 1, sys.mod[(size_t) i].amount, 0.01, "",
                                   [this, i, cb] (double v) { system().mod[(size_t) i].amount = (float) v; cb(); });
            addAndMakeVisible (row.src);
            addAndMakeVisible (row.dest);
        }
    }

    void sync()
    {
        const auto& sys = system();
        fillCombo (lfo1Shape, lfoShapeNames(), sys.lfo1.shape);
        fillCombo (lfo2Shape, lfoShapeNames(), sys.lfo2.shape);
        lfo1Rate->setValue (sys.lfo1.rate); lfo1Amt->setValue (sys.lfo1.amount);
        lfo2Rate->setValue (sys.lfo2.rate); lfo2Amt->setValue (sys.lfo2.amount);
        env1a->setValue (sys.modEnv1.attack); env1d->setValue (sys.modEnv1.decay);
        env1s->setValue (sys.modEnv1.sustain); env1r->setValue (sys.modEnv1.release);
        env2a->setValue (sys.modEnv2.attack); env2d->setValue (sys.modEnv2.decay);
        env2s->setValue (sys.modEnv2.sustain); env2r->setValue (sys.modEnv2.release);
        seqRate->setValue (sys.seq.rate); seqSteps->setValue (sys.seq.steps); spray->setValue (sys.spray);
        rep1.setToggleState (sys.modEnv1.repeat, juce::dontSendNotification);
        rep2.setToggleState (sys.modEnv2.repeat, juce::dontSendNotification);
        stepEditor.refresh();
        for (int i = 0; i < 12; ++i)
        {
            fillCombo (routes[(size_t) i].src, modSourceNames(), sys.mod[(size_t) i].src);
            fillCombo (routes[(size_t) i].dest, modDestNames(), sys.mod[(size_t) i].dest);
            routes[(size_t) i].amount->setValue (sys.mod[(size_t) i].amount);
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().reduced (6);
        drawSectionLabel (g, r.removeFromTop (18), "LFOs");
        r.removeFromTop (50);
        drawSectionLabel (g, r.removeFromTop (18), "Modulation envelopes");
        r.removeFromTop (50);
        drawSectionLabel (g, r.removeFromTop (18), "Step sequencer / spray");
        r.removeFromTop (50);
        drawSectionLabel (g, r.removeFromTop (18), "Modulation matrix");
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (6);
        area.removeFromTop (18);
        auto lfo = area.removeFromTop (50);
        lfo1Shape.setBounds (lfo.removeFromLeft (80).reduced (2, 9));
        lfo2Shape.setBounds (lfo.removeFromLeft (80).reduced (2, 9));
        const int lw = lfo.getWidth() / 4;
        lfo1Rate->setBounds (lfo.getX(), lfo.getY(), lw, lfo.getHeight());
        lfo1Amt->setBounds (lfo.getX() + lw, lfo.getY(), lw, lfo.getHeight());
        lfo2Rate->setBounds (lfo.getX() + lw * 2, lfo.getY(), lw, lfo.getHeight());
        lfo2Amt->setBounds (lfo.getX() + lw * 3, lfo.getY(), lw, lfo.getHeight());

        area.removeFromTop (18);
        auto env = area.removeFromTop (50);
        std::array<Knob*, 8> eks { env1a.get(), env1d.get(), env1s.get(), env1r.get(),
                                   env2a.get(), env2d.get(), env2s.get(), env2r.get() };
        const int ew = env.getWidth() / 8;
        for (int i = 0; i < 8; ++i) eks[(size_t) i]->setBounds (env.getX() + i * ew, env.getY(), ew, env.getHeight());
        rep1.setBounds (getWidth() - 160, env.getY() - 21, 70, 16);
        rep2.setBounds (getWidth() - 85, env.getY() - 21, 70, 16);

        area.removeFromTop (18);
        auto seq = area.removeFromTop (50);
        seqRate->setBounds (seq.removeFromLeft (70));
        seqSteps->setBounds (seq.removeFromLeft (60));
        spray->setBounds (seq.removeFromLeft (60));
        stepEditor.setBounds (seq.reduced (2, 4).withTrimmedRight (150));
        rep1.setBounds (getWidth() - 160, seq.getY() + 12, 70, 18);
        rep2.setBounds (getWidth() - 85, seq.getY() + 12, 70, 18);

        area.removeFromTop (18);
        const int colW = area.getWidth() / 2;
        for (int i = 0; i < 12; ++i)
        {
            const int col = i / 6;
            const int row = i % 6;
            const int x = area.getX() + col * colW;
            const int y = area.getY() + row * 34;
            auto r = juce::Rectangle<int> (x, y, colW, 34).reduced (2);
            routes[(size_t) i].src.setBounds (r.removeFromLeft (82).reduced (0, 8));
            r.removeFromLeft (2);
            routes[(size_t) i].dest.setBounds (r.removeFromLeft (92).reduced (0, 8));
            r.removeFromLeft (2);
            routes[(size_t) i].amount->setBounds (r.removeFromLeft (46));
        }
    }

private:
    struct Route
    {
        juce::ComboBox src, dest;
        std::unique_ptr<Knob> amount;
    };

    SystemParams& system() { return processor.patch().systems[(size_t) index]; }
    WvnderAudioProcessor& processor;
    int index = 0;
    std::function<void()> notify;
    juce::ComboBox lfo1Shape, lfo2Shape;
    std::unique_ptr<Knob> lfo1Rate, lfo1Amt, lfo2Rate, lfo2Amt;
    std::unique_ptr<Knob> env1a, env1d, env1s, env1r, env2a, env2d, env2s, env2r;
    std::unique_ptr<Knob> seqRate, seqSteps, spray;
    juce::ToggleButton rep1, rep2;
    StepSeqEditor stepEditor;
    std::array<Route, 12> routes;
};

/* ===================================================================== */

class SystemPanel : public juce::Component
{
public:
    SystemPanel (WvnderAudioProcessor& p, int sysIndex, std::function<void()> changed)
        : processor (p), index (sysIndex), notify (std::move (changed)),
          view (p, sysIndex),
          motionPage (p, sysIndex, notify),
          sourcePage (p, sysIndex, notify, [this] (int dest, int src) { assignModulation (dest, src); }),
          modPage (p, sysIndex, notify),
          visualPage (p, sysIndex, notify),
          modBar (sysIndex)
    {
        auto& sys = system();
        systemLabel.setText (sysIndex == 0 ? "SYSTEM A" : "SYSTEM B", juce::dontSendNotification);
        systemLabel.setFont (uiFont (15.0f, true));
        systemLabel.setColour (juce::Label::textColourId, sysIndex == 0 ? colours::cyan : colours::violet);
        addAndMakeVisible (systemLabel);

        enableButton.setButtonText ("ON");
        enableButton.setToggleState (sys.enabled, juce::dontSendNotification);
        enableButton.onClick = [this] { system().enabled = enableButton.getToggleState(); if (notify) notify(); };
        addAndMakeVisible (enableButton);

        fillCombo (categoryBox, motionCategoryNames(), sys.category);
        categoryBox.onChange = [this]
        {
            const int cat = categoryBox.getSelectedId() - 1;
            system().category = cat;
            system().setMode (firstModeInCategory (cat));
            fillModes();
            motionPage.rebuild();
            motionPage.sync();
            if (notify) notify();
        };
        addAndMakeVisible (categoryBox);

        fillModes();
        modeBox.onChange = [this]
        {
            system().setMode (modeBox.getSelectedId() - 1);
            motionPage.rebuild();
            motionPage.sync();
            if (notify) notify();
        };
        addAndMakeVisible (modeBox);

        gain = makeKnob (*this, "Gain", 0, 1.2, sys.gain, 0.01, "", [this] (double v) { system().gain = (float) v; if (notify) notify(); });
        pan = makeKnob (*this, "Pan", -1, 1, sys.pan, 0.01, "", [this] (double v) { system().pan = (float) v; if (notify) notify(); });
        gain->setModDestination ((int) ModDest::Gain, [this] (int src) { assignModulation ((int) ModDest::Gain, src); });
        pan->setModDestination ((int) ModDest::Pan, [this] (int src) { assignModulation ((int) ModDest::Pan, src); });

        addAndMakeVisible (view);
        addAndMakeVisible (motionPage);
        addAndMakeVisible (sourcePage);
        addAndMakeVisible (modPage);
        addAndMakeVisible (visualPage);
        addAndMakeVisible (modBar);

        const juce::StringArray pageNames { "MOTION", "SOURCE", "SHAPE", "MOD" };
        for (int i = 0; i < 4; ++i)
        {
            pageButtons[(size_t) i].setButtonText (pageNames[i]);
            pageButtons[(size_t) i].setClickingTogglesState (true);
            pageButtons[(size_t) i].setRadioGroupId (900 + index);
            pageButtons[(size_t) i].onClick = [this, i] { setPage (i); };
            addAndMakeVisible (pageButtons[(size_t) i]);
        }
        pageButtons[0].setToggleState (true, juce::dontSendNotification);
        setPage (0);
    }

    void sync()
    {
        auto& sys = system();
        enableButton.setToggleState (sys.enabled, juce::dontSendNotification);
        fillCombo (categoryBox, motionCategoryNames(), sys.category);
        fillModes();
        gain->setValue (sys.gain);
        pan->setValue (sys.pan);
        motionPage.sync();
        sourcePage.sync();
        modPage.sync();
        visualPage.sync();
        applyModBadges (*gain, sys);
        applyModBadges (*pan, sys);
    }

    void showPage (int page) { setPage (page); }

    void paint (juce::Graphics& g) override
    {
        drawPanelBackground (g, getLocalBounds());
        g.setColour (colours::line);
        g.drawHorizontalLine (getLocalBounds().getY() + 32, (float) getLocalBounds().getX() + 10.0f,
                              (float) getLocalBounds().getRight() - 10.0f);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (8);
        auto top = area.removeFromTop (52);
        enableButton.setBounds (top.removeFromLeft (44).reduced (2, 16));
        systemLabel.setBounds (top.removeFromLeft (96).reduced (4, 0));
        top.removeFromRight (100);
        pan->setBounds (top.removeFromRight (46));
        gain->setBounds (top.removeFromRight (46));
        modeBox.setBounds (top.removeFromRight (128).reduced (2, 14));
        categoryBox.setBounds (top.removeFromRight (78).reduced (2, 14));

        area.removeFromTop (4);
        view.setBounds (area.removeFromTop (juce::jlimit (100, 150, area.getHeight() / 4)));

        auto pagesBar = area.removeFromTop (24);
        for (auto& b : pageButtons) b.setBounds (pagesBar.removeFromLeft (70).reduced (1));

        modBar.setBounds (area.removeFromTop (24));
        area.removeFromTop (4);
        motionPage.setBounds (area);
        sourcePage.setBounds (area);
        visualPage.setBounds (area);
        modPage.setBounds (area);
    }

private:
    void assignModulation (int dest, int src)
    {
        if (dest <= 0 || src <= 0) return;
        auto& sys = system();
        for (auto& r : sys.mod)
            if (r.src == src && r.dest == dest)
            {
                r = { 0, 0, 0.0f };
                if (notify) notify();
                sync();
                return;
            }
        for (auto& r : sys.mod)
            if (r.src == 0 || r.dest == 0)
            {
                r = { src, dest, 0.35f };
                if (notify) notify();
                sync();
                return;
            }
        sys.mod[(size_t) (kModRoutes - 1)] = { src, dest, 0.35f };
        if (notify) notify();
        sync();
    }
    juce::StringArray motionModeNames()
    {
        juce::StringArray out;
        for (const auto& d : motionDefs())
            if ((int) d.category == system().category)
                out.add (d.name);
        return out;
    }

    void fillModes()
    {
        modeBox.clear (juce::dontSendNotification);
        for (const auto& d : motionDefs())
            if ((int) d.category == system().category)
                modeBox.addItem (d.name, (int) d.mode + 1);
        modeBox.setSelectedId (system().mode + 1, juce::dontSendNotification);
    }

    void setPage (int page)
    {
        currentPage = juce::jlimit (0, 3, page);
        motionPage.setVisible (currentPage == 0);
        sourcePage.setVisible (currentPage == 1);
        visualPage.setVisible (currentPage == 2);
        modPage.setVisible (currentPage == 3);
        pageButtons[(size_t) currentPage].setToggleState (true, juce::dontSendNotification);
    }

    SystemParams& system() { return processor.patch().systems[(size_t) index]; }

    WvnderAudioProcessor& processor;
    int index = 0;
    std::function<void()> notify;
    juce::Label systemLabel;
    juce::ToggleButton enableButton;
    juce::ComboBox categoryBox, modeBox;
    std::unique_ptr<Knob> gain, pan;
    MotionView view;
    MotionPage motionPage;
    SourcePage sourcePage;
    ModPage modPage;
    VisualToolsPage visualPage;
    ModDragBar modBar;
    std::array<juce::TextButton, 4> pageButtons;
    int currentPage = 0;
};

/* ===================================================================== */

WvnderAudioProcessorEditor::WvnderAudioProcessorEditor (WvnderAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), keyboard (p.keyboardState(), juce::MidiKeyboardComponent::horizontalKeyboard),
      meter (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (keyboard);
    keyboard.setKeyWidth (20.0f);
    keyboard.setAvailableRange (36, 96);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, colours::cyan.withAlpha (0.7f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, colours::violet.withAlpha (0.25f));
    processor.keyboardState().addListener (this);

    auto changed = [this] { processor.commitPatch(); };
    panels[0] = std::make_unique<SystemPanel> (processor, 0, changed);
    panels[1] = std::make_unique<SystemPanel> (processor, 1, changed);
    addAndMakeVisible (*panels[0]);
    addAndMakeVisible (*panels[1]);

    presetBox.setTooltip ("Factory and user presets");
    presetBox.setWantsKeyboardFocus (false);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0) applyPresetEntry (id - 1);
    };
    addAndMakeVisible (presetBox);

    fillCombo (mixPresetBox, processor.presetNames(), 0);
    addAndMakeVisible (mixPresetBox);

    prevButton.setTooltip ("Previous preset");
    prevButton.onClick = [this]
    {
        if (presetEntries.empty()) return;
        const int next = (currentEntry - 1 + (int) presetEntries.size()) % (int) presetEntries.size();
        applyPresetEntry (next);
    };
    nextButton.setTooltip ("Next preset");
    nextButton.onClick = [this]
    {
        if (presetEntries.empty()) return;
        const int next = (currentEntry + 1) % (int) presetEntries.size();
        applyPresetEntry (next);
    };
    randomButton.onClick = [this] { processor.randomise(); currentEntry = -1; refreshAll(); };
    panicButton.onClick = [this]
    {
        autoRunButton.setToggleState (false, juce::dontSendNotification);
        processor.setAutoEmitRun (false);
        processor.panic();
    };
    autoRunButton.setClickingTogglesState (true);
    autoRunButton.setTooltip ("Run motion auto-emit (also follows host transport)");
    autoRunButton.onClick = [this] { processor.setAutoEmitRun (autoRunButton.getToggleState()); };
    saveButton.setTooltip ("Save the current state as a user preset");
    saveButton.onClick = [this] { saveUserPreset(); };
    loadButton.setTooltip ("Import a .wvnder patch from disk");
    loadButton.onClick = [this] { loadPatch(); };
    presetMenuButton.setTooltip ("Preset folder, refresh, delete, reset");
    presetMenuButton.onClick = [this] { showPresetMenu(); };
    mixButton.onClick = [this]
    {
        if (mixAmount != nullptr)
            processor.mixWithPreset (mixPresetBox.getSelectedId() - 1, (float) mixAmount->getValue());
        currentEntry = -1;
        refreshAll();
    };
    mixRandomButton.onClick = [this] { randomMix(); };
    copyAB.setTooltip ("Copy System A into System B");
    copyAB.onClick = [this] { copySystem (0, 1); };
    copyBA.setTooltip ("Copy System B into System A");
    copyBA.onClick = [this] { copySystem (1, 0); };
    abButton.setTooltip ("A/B compare states");
    abButton.onClick = [this]
    {
        abSlots[abSlot] = processor.patch();
        abSlot = 1 - abSlot;
        processor.setPatch (abSlots[abSlot]);
        abButton.setButtonText (abSlot == 0 ? "A" : "B");
        currentEntry = -1;
        refreshAll();
    };
    abCopyButton.setTooltip ("Copy the current state into the other A/B slot");
    abCopyButton.onClick = [this]
    {
        abSlots[abSlot] = processor.patch();
        abSlots[1 - abSlot] = processor.patch();
    };
    for (auto* b : { &prevButton, &nextButton, &randomButton, &panicButton, &saveButton, &loadButton,
                     &mixButton, &mixRandomButton, &copyAB, &copyBA, &presetMenuButton, &abButton, &abCopyButton,
                     &autoRunButton })
        addAndMakeVisible (*b);

    fillCombo (paletteBox, juce::StringArray { "ACNA", "Neon", "Ember", "Mint", "Mono", "Ocean" }, currentPalette());
    paletteBox.onChange = [this]
    {
        setPalette (paletteBox.getSelectedId() - 1);
        lnf.refreshColours();
        repaint();
    };
    addAndMakeVisible (paletteBox);

    auto makeGlobal = [this] (const juce::String& label, double lo, double hi, double val,
                              std::function<void (double)> fn, double step = 0.01, const juce::String& suffix = "")
    {
        auto k = makeKnob (*this, label, lo, hi, val, step, suffix, [this, fn] (double v) { fn (v); processor.commitPatch(); });
        return k;
    };

    auto& g = processor.patch().global;
    macro1 = makeGlobal ("Macro 1", 0, 1, g.macro1, [this] (double v) { processor.patch().global.macro1 = (float) v; });
    macro2 = makeGlobal ("Macro 2", 0, 1, g.macro2, [this] (double v) { processor.patch().global.macro2 = (float) v; });
    master = makeGlobal ("Master", 0, 1.2, g.master, [this] (double v) { processor.patch().global.master = (float) v; });
    spread = makeGlobal ("Spread", 0, 1, g.stereoSpread, [this] (double v) { processor.patch().global.stereoSpread = (float) v; });
    drive = makeGlobal ("Overdrive", 0, 1, g.overdrive, [this] (double v) { processor.patch().global.overdrive = (float) v; });
    voiceKnob = makeGlobal ("Voices", 1, 16, g.voiceLimit, [this] (double v) { processor.patch().global.voiceLimit = (int) v; }, 1);
    mixAmount = makeGlobal ("Mix", 0, 1, 0.5, [] (double) {});
    mixAmount->onChange = [this] (double v) { juce::ignoreUnused (v); };

    revMix = makeGlobal ("Rev Mix", 0, 1, g.reverbMix, [this] (double v) { processor.patch().global.reverbMix = (float) v; });
    revSize = makeGlobal ("Size", 0, 1, g.reverbSize, [this] (double v) { processor.patch().global.reverbSize = (float) v; });
    revDamp = makeGlobal ("Damp", 0, 1, g.reverbDamp, [this] (double v) { processor.patch().global.reverbDamp = (float) v; });
    revWidth = makeGlobal ("Width", 0, 1, g.reverbWidth, [this] (double v) { processor.patch().global.reverbWidth = (float) v; });
    dlyTime = makeGlobal ("Time", 0.02, 1.5, g.delayTime, [this] (double v) { processor.patch().global.delayTime = (float) v; }, 0.001, " s");
    dlyFb = makeGlobal ("Feedback", 0, 0.95, g.delayFeedback, [this] (double v) { processor.patch().global.delayFeedback = (float) v; });
    dlyMix = makeGlobal ("Delay Mix", 0, 1, g.delayMix, [this] (double v) { processor.patch().global.delayMix = (float) v; });

    monoButton.setToggleState (g.mono, juce::dontSendNotification);
    monoButton.onClick = [this] { processor.patch().global.mono = monoButton.getToggleState(); processor.commitPatch(); };
    addAndMakeVisible (monoButton);
    addAndMakeVisible (meter);

    statusLabel.setFont (monoFont (9.0f));
    statusLabel.setColour (juce::Label::textColourId, colours::muted);
    statusLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (statusLabel);

    setResizable (true, true);
    setConstrainer (new juce::ComponentBoundsConstrainer());
    getConstrainer()->setMinimumSize (1080, 760);
    getConstrainer()->setMaximumSize (2200, 1500);

    int w = 1280, h = 820;
    if (auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        w = juce::jmin (1440, (int) display->userArea.getWidth() - 30);
        h = juce::jmin (900, (int) display->userArea.getHeight() - 70);
    }
    setSize (juce::jmax (1080, w), juce::jmax (760, h));
    abSlots[0] = abSlots[1] = processor.patch();
    currentEntry = processor.currentPresetIndex();
    refreshPresetList();
    if (juce::SystemStats::getEnvironmentVariable ("WVNDER_SELFTEST", "") == "1")
    {
        processor.runSelfTest();
        if (auto* app = juce::JUCEApplication::getInstance())
            app->systemRequestedQuit();
    }

    snapshotDir = juce::SystemStats::getEnvironmentVariable ("WVNDER_SHOTS", "");
    if (snapshotDir.isNotEmpty())
        juce::File (snapshotDir).createDirectory();

    startTimerHz (10);
    refreshAll();

    if (auto preset = juce::SystemStats::getEnvironmentVariable ("WVNDER_START_PRESET", ""); preset.isNotEmpty())
    {
        const int index = preset.getIntValue();
        if (juce::isPositiveAndBelow (index, (int) presetEntries.size()))
            applyPresetEntry (index);
    }
}

WvnderAudioProcessorEditor::~WvnderAudioProcessorEditor()
{
    stopTimer();
    processor.keyboardState().removeListener (this);
    setLookAndFeel (nullptr);
}

void WvnderAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::bg);

    g.setColour (colours::panel);
    g.fillRoundedRectangle (headerArea.toFloat(), 6.0f);
    g.setColour (colours::line);
    g.drawRoundedRectangle (headerArea.toFloat().reduced (0.5f), 6.0f, 1.0f);

    g.setColour (colours::text);
    g.setFont (uiFont (26.0f, true).withExtraKerningFactor (0.14f));
    g.drawText ("WVNDER", headerArea.getX() + 14, headerArea.getY() + 4, 220, 32,
                juce::Justification::centredLeft);

    g.setColour (colours::cyan);
    g.setFont (monoFont (8.5f, true).withExtraKerningFactor (0.22f));
    g.drawText ("ACNA AUDIO", headerArea.getX() + 16, headerArea.getY() + 35, 110, 12,
                juce::Justification::centredLeft);

    g.setColour (colours::muted);
    g.setFont (monoFont (8.0f).withExtraKerningFactor (0.12f));
    g.drawText ("SIMULATION SYNTH", headerArea.getX() + 126, headerArea.getY() + 35, 104, 12,
                juce::Justification::centredLeft);

    g.setColour (colours::cyan.withAlpha (0.75f));
    g.fillRect (headerArea.getX() + 16, headerArea.getBottom() - 5, 64, 2);

    drawPanelBackground (g, railArea);
    g.setColour (colours::muted);
    g.setFont (uiFont (9.5f, true));
    g.drawText ("GLOBAL", railArea.reduced (12).removeFromTop (16), juce::Justification::centredLeft);
    g.drawText ("EFFECTS", juce::Rectangle<int> (railArea.getX() + 12, revMix->getY() - 18, railArea.getWidth() - 24, 16),
                juce::Justification::centredLeft);
    g.drawText ("PRESET MIX", juce::Rectangle<int> (railArea.getX() + 12, mixPresetBox.getY() - 18, railArea.getWidth() - 24, 16),
                juce::Justification::centredLeft);
    g.drawText ("OUTPUT", juce::Rectangle<int> (railArea.getX() + 12, meter.getY() - 18, railArea.getWidth() - 24, 16),
                juce::Justification::centredLeft);

    g.setColour (colours::line);
    g.drawHorizontalLine (keyboardArea.getY() - 4, 10.0f, (float) getWidth() - 10.0f);

    g.setColour (colours::panel);
    g.fillRect (footerArea);
    g.setColour (colours::line);
    g.drawHorizontalLine (footerArea.getY(), 0.0f, (float) getWidth());
    g.setColour (colours::muted);
    g.setFont (monoFont (8.5f).withExtraKerningFactor (0.14f));
    g.drawText ("ACNA AUDIO  /  WVNDER", footerArea.reduced (12, 0), juce::Justification::centredLeft);
}

void WvnderAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (10);
    headerArea = area.removeFromTop (58);
    area.removeFromTop (8);
    footerArea = area.removeFromBottom (20);
    area.removeFromBottom (4);
    keyboardArea = area.removeFromBottom (62);
    area.removeFromBottom (8);
    railArea = area.removeFromRight (232);
    area.removeFromRight (8);
    systemsArea = area;

    auto left = systemsArea.removeFromLeft (systemsArea.getWidth() / 2 - 4);
    panels[0]->setBounds (left);
    panels[1]->setBounds (systemsArea.withTrimmedLeft (8));

    auto h = headerArea.reduced (12, 8);
    h.removeFromLeft (210);
    prevButton.setBounds (h.removeFromLeft (26));
    presetBox.setBounds (h.removeFromLeft (150).reduced (2, 2));
    nextButton.setBounds (h.removeFromLeft (26));
    h.removeFromLeft (4);
    randomButton.setBounds (h.removeFromLeft (62).reduced (1, 2));
    saveButton.setBounds (h.removeFromLeft (48).reduced (1, 2));
    loadButton.setBounds (h.removeFromLeft (48).reduced (1, 2));
    presetMenuButton.setBounds (h.removeFromLeft (28).reduced (1, 2));
    h.removeFromLeft (6);
    paletteBox.setBounds (h.removeFromLeft (84).reduced (1, 2));
    h.removeFromLeft (6);
    copyAB.setBounds (h.removeFromLeft (44).reduced (1, 2));
    copyBA.setBounds (h.removeFromLeft (44).reduced (1, 2));
    h.removeFromLeft (4);
    abButton.setBounds (h.removeFromLeft (30).reduced (1, 2));
    abCopyButton.setBounds (h.removeFromLeft (46).reduced (1, 2));

    auto right = h.removeFromRight (60);
    panicButton.setBounds (right.reduced (1, 2));
    auto runArea = h.removeFromRight (52);
    autoRunButton.setBounds (runArea.reduced (1, 2));
    auto macroArea = h.removeFromRight (110);
    macro1->setBounds (macroArea.removeFromLeft (55));
    macro2->setBounds (macroArea.removeFromLeft (55));
    auto masterArea = h.removeFromRight (130);
    master->setBounds (masterArea.removeFromLeft (55));
    dlyMix->setBounds (0, 0, 0, 0);
    mixAmount->setBounds (0, 0, 0, 0);

    keyboard.setBounds (keyboardArea.reduced (2, 6));
    keyboard.setKeyWidth (juce::jmax (10.0f, (float) keyboard.getWidth() / 61.0f));
    statusLabel.setBounds (footerArea.reduced (12, 0));

    auto rail = railArea.reduced (10);
    rail.removeFromTop (22);
    auto g1 = rail.removeFromTop (64);
    master->setBounds (g1.removeFromLeft (g1.getWidth() / 4));
    voiceKnob->setBounds (g1.removeFromLeft (g1.getWidth() / 3));
    spread->setBounds (g1.removeFromLeft (g1.getWidth() / 2));
    drive->setBounds (g1);
    auto g2 = rail.removeFromTop (26);
    monoButton.setBounds (g2.removeFromLeft (80).reduced (2, 3));

    rail.removeFromTop (44);
    auto fx = rail.removeFromTop (132);
    auto r1 = fx.removeFromTop (66);
    revMix->setBounds (r1.removeFromLeft (r1.getWidth() / 2));
    revSize->setBounds (r1);
    auto r2 = fx.removeFromTop (66);
    revDamp->setBounds (r2.removeFromLeft (r2.getWidth() / 2));
    revWidth->setBounds (r2);
    auto dly = rail.removeFromTop (70);
    dlyTime->setBounds (dly.removeFromLeft (dly.getWidth() / 3));
    dlyFb->setBounds (dly.removeFromLeft (dly.getWidth() / 2));
    dlyMix->setBounds (dly);

    rail.removeFromTop (50);
    mixPresetBox.setBounds (rail.removeFromTop (26).reduced (2, 2));
    auto mixRow = rail.removeFromTop (58);
    mixAmount->setBounds (mixRow.removeFromLeft (66));
    mixButton.setBounds (mixRow.removeFromLeft (64).reduced (2, 14));
    mixRandomButton.setBounds (mixRow.removeFromLeft (56).reduced (2, 14));

    rail.removeFromTop (60);
    meter.setBounds (rail.removeFromTop (14).reduced (0, 3));
}

void WvnderAudioProcessorEditor::updateHeader()
{
    const auto bpm = processor.getHostBpm();
    const int voices = processor.activeVoiceCount();
    const float rms = processor.getOutputRms();
    statusLabel.setText (juce::String ("BPM ") + juce::String (bpm, 1) + "   VOICES " + juce::String (voices)
                         + "   RMS " + juce::String (rms, 3), juce::dontSendNotification);
}

void WvnderAudioProcessorEditor::timerCallback()
{
    if (snapshotDir.isNotEmpty())
    {
        ++snapshotStage;
        switch (snapshotStage)
        {
            case 12: saveShot ("01-system-a-motion"); break;
            case 20: panels[0]->showPage (1); break;
            case 26: saveShot ("02-system-a-source"); break;
            case 34: panels[0]->showPage (2); break;
            case 40: saveShot ("03-system-a-shape"); break;
            case 50: panels[0]->showPage (3); break;
            case 56: saveShot ("04-system-a-mod"); break;
            case 66: panels[1]->showPage (1); break;
            case 72: saveShot ("05-system-b-source"); break;
            case 80: panels[1]->showPage (2); break;
            case 86: saveShot ("06-system-b-shape"); break;
            case 96: panels[1]->showPage (3); break;
            case 102: saveShot ("07-system-b-mod"); break;
            case 110:
                if (auto* app = juce::JUCEApplication::getInstance()) app->systemRequestedQuit();
                break;
            default: break;
        }
    }

    if (++ticks % 2 == 0) updateHeader();
}

void WvnderAudioProcessorEditor::copySystem (int from, int to)
{
    auto p = processor.patch();
    from = juce::jlimit (0, kSystems - 1, from);
    to = juce::jlimit (0, kSystems - 1, to);
    p.systems[(size_t) to] = p.systems[(size_t) from];
    p.systems[(size_t) to].name = to == 0 ? "SYSTEM A" : "SYSTEM B";
    processor.setPatch (p);
    currentEntry = -1;
    refreshAll();
}

void WvnderAudioProcessorEditor::randomMix()
{
    juce::Random r ((juce::int64) juce::Time::getHighResolutionTicks());
    const int preset = r.nextInt (processor.presetNames().size());
    const float amount = 0.25f + r.nextFloat() * 0.55f;
    mixPresetBox.setSelectedId (preset + 1, juce::dontSendNotification);
    mixAmount->setValue (amount);
    processor.mixWithPreset (preset, amount);
    currentEntry = -1;
    refreshAll();
}

void WvnderAudioProcessorEditor::saveShot (const juce::String& name)
{
    if (snapshotDir.isEmpty()) return;
    auto image = createComponentSnapshot (getLocalBounds());
    auto file = juce::File (snapshotDir).getChildFile (name + ".png");
    file.deleteFile();
    if (auto stream = file.createOutputStream())
    {
        juce::PNGImageFormat png;
        png.writeImageToStream (image, *stream);
    }
}

void WvnderAudioProcessorEditor::refreshAll()
{
    auto& g = processor.patch().global;
    macro1->setValue (g.macro1); macro2->setValue (g.macro2);
    master->setValue (g.master); spread->setValue (g.stereoSpread);
    drive->setValue (g.overdrive); voiceKnob->setValue (g.voiceLimit);
    revMix->setValue (g.reverbMix); revSize->setValue (g.reverbSize);
    revDamp->setValue (g.reverbDamp); revWidth->setValue (g.reverbWidth);
    dlyTime->setValue (g.delayTime); dlyFb->setValue (g.delayFeedback); dlyMix->setValue (g.delayMix);
    monoButton.setToggleState (g.mono, juce::dontSendNotification);
    refreshPresetList();
    panels[0]->sync();
    panels[1]->sync();
    repaint();
}

void WvnderAudioProcessorEditor::handleNoteOn (juce::MidiKeyboardState*, int, int midiNoteNumber, float velocity)
{
    processor.previewNote (midiNoteNumber, velocity);
}

void WvnderAudioProcessorEditor::handleNoteOff (juce::MidiKeyboardState*, int, int midiNoteNumber, float)
{
    processor.previewNoteOff (midiNoteNumber);
}

void WvnderAudioProcessorEditor::savePatch()
{
    fileChooser = std::make_unique<juce::FileChooser> ("Export WVNDER patch",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
            .getChildFile (processor.patch().name + ".wvnder"), "*.wvnder");
    fileChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == juce::File()) return;
            f.replaceWithText (patchToJson (processor.patch()));
        });
}

juce::File WvnderAudioProcessorEditor::userPresetDirectory()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("ACNA Audio")
        .getChildFile ("WVNDER")
        .getChildFile ("Presets");
}

juce::String WvnderAudioProcessorEditor::sanitisePresetName (const juce::String& in)
{
    juce::String out;
    for (auto c : in)
        out << (juce::String ("\\/:*?\"<>|").containsChar (c) ? '-' : c);
    return out.trim();
}

void WvnderAudioProcessorEditor::refreshPresetList()
{
    presetBox.clear (juce::dontSendNotification);
    presetEntries.clear();

    presetBox.addSectionHeading ("FACTORY");
    const auto factory = processor.presetNames();
    for (int i = 0; i < factory.size(); ++i)
    {
        presetEntries.push_back ({ factory[i], i, {} });
        presetBox.addItem (factory[i], (int) presetEntries.size());
    }

    presetBox.addSectionHeading ("USER");
    auto dir = userPresetDirectory();
    juce::Array<juce::File> files;
    if (dir.isDirectory())
        files = dir.findChildFiles (juce::File::findFiles, false, "*.wvnder");

    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
    {
        return a.getFileName().compareIgnoreCase (b.getFileName()) < 0;
    });

    for (const auto& file : files)
    {
        presetEntries.push_back ({ file.getFileNameWithoutExtension(), -1, file });
        presetBox.addItem (file.getFileNameWithoutExtension(), (int) presetEntries.size());
    }

    if (currentEntry >= 0 && currentEntry < (int) presetEntries.size())
        presetBox.setSelectedId (currentEntry + 1, juce::dontSendNotification);
    else
        presetBox.setSelectedId (0, juce::dontSendNotification);
}

void WvnderAudioProcessorEditor::applyPresetEntry (int entryIndex)
{
    if (! juce::isPositiveAndBelow (entryIndex, (int) presetEntries.size())) return;
    const auto entry = presetEntries[(size_t) entryIndex];

    if (entry.factoryIndex >= 0)
    {
        processor.loadPreset (entry.factoryIndex);
    }
    else
    {
        Patch p;
        if (! entry.file.existsAsFile() || ! patchFromJson (entry.file.loadFileAsString(), p))
            return;
        processor.setPatch (p);
    }

    currentEntry = entryIndex;
    presetBox.setSelectedId (entryIndex + 1, juce::dontSendNotification);
    refreshAll();
}

void WvnderAudioProcessorEditor::saveUserPreset()
{
    auto* window = new juce::AlertWindow ("Save Preset", "Preset name:", juce::MessageBoxIconType::NoIcon);
    window->addTextEditor ("name", sanitisePresetName (processor.patch().name));
    window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<WvnderAudioProcessorEditor> safeThis (this);
    window->enterModalState (true,
        juce::ModalCallbackFunction::create ([safeThis, window] (int result)
        {
            const auto typed = window->getTextEditorContents ("name");
            auto* self = safeThis.getComponent();
            if (self == nullptr || result != 1) return;
            const auto name = sanitisePresetName (typed);
            if (name.isEmpty()) return;

            auto dir = userPresetDirectory();
            dir.createDirectory();
            auto file = dir.getChildFile (name + ".wvnder");
            file.replaceWithText (patchToJson (self->processor.patch()));

            self->refreshPresetList();
            for (int i = 0; i < (int) self->presetEntries.size(); ++i)
                if (self->presetEntries[(size_t) i].file == file)
                {
                    self->currentEntry = i;
                    self->presetBox.setSelectedId (i + 1, juce::dontSendNotification);
                    break;
                }
        }), true);
}

void WvnderAudioProcessorEditor::showPresetMenu()
{
    const bool userSelected = juce::isPositiveAndBelow (currentEntry, (int) presetEntries.size())
                           && presetEntries[(size_t) currentEntry].factoryIndex < 0;

    juce::PopupMenu menu;
    menu.addItem (1, "Save Preset As...");
    menu.addItem (2, "Open Preset Folder");
    menu.addItem (3, "Refresh Preset List");
    menu.addSeparator();
    menu.addItem (4, "Delete Current User Preset", userSelected);
    menu.addItem (5, "Import .wvnder...");
    menu.addSeparator();
    menu.addItem (6, "Reset to Init");

    juce::Component::SafePointer<WvnderAudioProcessorEditor> safeThis (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetMenuButton),
        [safeThis] (int result)
        {
            auto* self = safeThis.getComponent();
            if (self == nullptr) return;
            switch (result)
            {
                case 1: self->saveUserPreset(); break;
                case 2:
                    userPresetDirectory().createDirectory();
                    userPresetDirectory().revealToUser();
                    break;
                case 3: self->refreshPresetList(); break;
                case 4:
                    if (juce::isPositiveAndBelow (self->currentEntry, (int) self->presetEntries.size()))
                    {
                        auto entry = self->presetEntries[(size_t) self->currentEntry];
                        if (entry.factoryIndex < 0 && entry.file.existsAsFile())
                        {
                            entry.file.deleteFile();
                            self->currentEntry = 0;
                            self->refreshPresetList();
                        }
                    }
                    break;
                case 5: self->loadPatch(); break;
                case 6:
                    self->processor.setPatch (defaultPatch());
                    self->currentEntry = -1;
                    self->refreshAll();
                    break;
                default: break;
            }
        });
}

void WvnderAudioProcessorEditor::loadPatch()
{
    fileChooser = std::make_unique<juce::FileChooser> ("Load WVNDER patch",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.wvnder");
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            Patch p;
            if (patchFromJson (f.loadFileAsString(), p))
            {
                processor.setPatch (p);
                currentEntry = -1;
                refreshAll();
            }
        });
}

bool WvnderAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    if (key.getTextCharacter() == 'r' || key.getTextCharacter() == 'R')
    {
        processor.randomise();
        refreshAll();
        return true;
    }
    if (key.getKeyCode() == juce::KeyPress::escapeKey)
    {
        processor.panic();
        return true;
    }
    return false;
}
} // namespace wv

/* factory ------------------------------------------------------------- */

namespace wv
{
juce::AudioProcessorEditor* WvnderAudioProcessor::createEditor()
{
    return new WvnderAudioProcessorEditor (*this);
}
} // namespace wv

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new wv::WvnderAudioProcessor();
}
