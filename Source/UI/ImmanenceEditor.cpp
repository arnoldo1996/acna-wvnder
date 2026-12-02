#include "PluginEditor.h"
#include "VisualTools.h"
#include "AcnaUserPaths.h"
#include "AcnaBrand.h"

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

void layoutKnobRow (juce::Rectangle<int> row, const std::vector<Knob*>& knobs, int columns = 0)
{
    if (knobs.empty()) return;
    const int cols = columns > 0 ? columns : (int) knobs.size();
    const int w = row.getWidth() / juce::jmax (1, cols);
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        const int c = (int) i % cols;
        const int r = (int) i / cols;
        const int rows = ((int) knobs.size() + cols - 1) / cols;
        knobs[i]->setBounds (row.getX() + c * w, row.getY() + r * (row.getHeight() / juce::jmax (1, rows)),
                             w, row.getHeight() / juce::jmax (1, rows));
    }
}
} // namespace

/* ===================================================================== */

class FieldPage : public juce::Component
{
public:
    FieldPage (WvnderAudioProcessor& p, int sysIndex, std::function<void()> changed,
               std::function<void (int)> assign)
        : processor (p), index (sysIndex), notify (std::move (changed)), fieldAssign (std::move (assign))
    {
        auto& f = system().field;
        auto cb = [this] { if (notify) notify(); };

        amount = makeKnob (*this, "Amount", 0, 1, f.amount, 0.01, "", [this, cb] (double v) { system().field.amount = (float) v; cb(); });
        reach = makeKnob (*this, "Reach", 0.05, 1, f.reach, 0.01, "", [this, cb] (double v) { system().field.reach = (float) v; cb(); });
        nodes = makeKnob (*this, "Nodes", 1, kMaxVoiceNodes, f.nodes, 1, "", [this, cb] (double v) { system().field.nodes = (int) v; cb(); });
        spread = makeKnob (*this, "Spread", 0, 1, f.spread, 0.01, "", [this, cb] (double v) { system().field.spread = (float) v; cb(); });
        network = makeKnob (*this, "Network", 0, 1, f.network, 0.01, "", [this, cb] (double v) { system().field.network = (float) v; cb(); });

        morph = makeKnob (*this, "Morph", 0, 1, f.boundaryMorph, 0.01, "", [this, cb] (double v) { system().field.boundaryMorph = (float) v; cb(); });
        scale = makeKnob (*this, "Boundary", 0.1, 1, f.boundaryScale, 0.01, "", [this, cb] (double v) { system().field.boundaryScale = (float) v; cb(); });
        spin = makeKnob (*this, "Spin", -1, 1, f.boundarySpin, 0.01, "", [this, cb] (double v) { system().field.boundarySpin = (float) v; cb(); });
        warp = makeKnob (*this, "Warp", 0, 1, f.boundaryWarp, 0.01, "", [this, cb] (double v) { system().field.boundaryWarp = (float) v; cb(); });
        obsX = makeKnob (*this, "Observer X", 0, 1, f.observerX, 0.001, "", [this, cb] (double v) { system().field.observerX = (float) v; cb(); });
        obsY = makeKnob (*this, "Observer Y", 0, 1, f.observerY, 0.001, "", [this, cb] (double v) { system().field.observerY = (float) v; cb(); });

        fieldOn.setButtonText ("FIELD ON");
        fieldOn.setToggleState (f.enabled, juce::dontSendNotification);
        fieldOn.onClick = [this, cb] { system().field.enabled = fieldOn.getToggleState(); cb(); };
        addAndMakeVisible (fieldOn);

        for (int i = 0; i < kMaxFieldLinks; ++i)
        {
            auto& row = links[(size_t) i];
            fillCombo (row.dest, modDestNames(), f.links[(size_t) i].dest);
            row.dest.onChange = [this, i, cb]
            {
                system().field.links[(size_t) i].dest = links[(size_t) i].dest.getSelectedId() - 1;
                cb();
                refreshBadges();
            };
            addAndMakeVisible (row.dest);

            row.depth.setSliderStyle (juce::Slider::LinearHorizontal);
            row.depth.setTextBoxStyle (juce::Slider::TextBoxRight, false, 34, 16);
            row.depth.setRange (0.0, 1.0, 0.01);
            row.depth.setValue (f.links[(size_t) i].depth, juce::dontSendNotification);
            row.depth.onValueChange = [this, i, cb]
            {
                system().field.links[(size_t) i].depth = (float) links[(size_t) i].depth.getValue();
                cb();
            };
            addAndMakeVisible (row.depth);
        }
    }

    void sync()
    {
        const auto& f = system().field;
        amount->setValue (f.amount); reach->setValue (f.reach); nodes->setValue (f.nodes);
        spread->setValue (f.spread); network->setValue (f.network);
        morph->setValue (f.boundaryMorph); scale->setValue (f.boundaryScale);
        spin->setValue (f.boundarySpin); warp->setValue (f.boundaryWarp);
        obsX->setValue (f.observerX); obsY->setValue (f.observerY);
        fieldOn.setToggleState (f.enabled, juce::dontSendNotification);
        for (int i = 0; i < kMaxFieldLinks; ++i)
        {
            links[(size_t) i].dest.setSelectedId (juce::jlimit (0, (int) ModDest::Ensemble, f.links[(size_t) i].dest) + 1,
                                                  juce::dontSendNotification);
            links[(size_t) i].depth.setValue (f.links[(size_t) i].depth, juce::dontSendNotification);
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().reduced (4);
        drawSectionLabel (g, r.removeFromTop (16), "Field / per-node modulation");
        auto right = r.removeFromRight (juce::jmax (250, r.getWidth() * 40 / 100));
        drawSectionLabel (g, right.removeFromTop (16), "Field links");
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (4);
        area.removeFromTop (16);
        auto right = area.removeFromRight (juce::jmax (250, area.getWidth() * 40 / 100));
        area.removeFromRight (8);
        right.removeFromTop (16);

        auto row = area.removeFromTop ((area.getHeight() - 6) / 2);
        layoutKnobRow (row, { amount.get(), reach.get(), nodes.get(), spread.get(), network.get() });
        area.removeFromTop (6);
        layoutKnobRow (area, { morph.get(), scale.get(), spin.get(), warp.get(), obsX.get(), obsY.get() });

        fieldOn.setBounds (juce::Rectangle<int> (right.getRight() - 86, 3, 84, 16));
        const int rowH = juce::jmax (22, right.getHeight() / kMaxFieldLinks);
        for (int i = 0; i < kMaxFieldLinks; ++i)
        {
            auto r = right.removeFromTop (rowH).reduced (0, 2);
            links[(size_t) i].dest.setBounds (r.removeFromLeft (88));
            r.removeFromLeft (4);
            links[(size_t) i].depth.setBounds (r);
        }
    }

private:
    SystemParams& system() { return processor.patch().systems[(size_t) index]; }

    void refreshBadges()
    {
        applyFieldBadges (*amount, system());
        applyFieldBadges (*reach, system());
        applyFieldBadges (*nodes, system());
        applyFieldBadges (*spread, system());
        applyFieldBadges (*network, system());
        applyFieldBadges (*morph, system());
        applyFieldBadges (*scale, system());
        applyFieldBadges (*spin, system());
        applyFieldBadges (*warp, system());
    }

    WvnderAudioProcessor& processor;
    int index = 0;
    std::function<void()> notify;
    std::function<void (int)> fieldAssign;
    std::unique_ptr<Knob> amount, reach, nodes, spread, network;
    std::unique_ptr<Knob> morph, scale, spin, warp, obsX, obsY;
    juce::ToggleButton fieldOn;
    struct LinkRow
    {
        juce::ComboBox dest;
        juce::Slider depth;
    };
    std::array<LinkRow, kMaxFieldLinks> links;
};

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

        /* ring trigger */
        triggerOn.setButtonText ("RING");
        triggerOn.setToggleState (sys.trigger.enabled, juce::dontSendNotification);
        triggerOn.onClick = [this, cb] { system().trigger.enabled = triggerOn.getToggleState(); cb(); };
        addAndMakeVisible (triggerOn);

        triggerSync.setButtonText ("SYNC");
        triggerSync.setToggleState (sys.trigger.sync, juce::dontSendNotification);
        triggerSync.onClick = [this, cb] { system().trigger.sync = triggerSync.getToggleState(); cb(); };
        addAndMakeVisible (triggerSync);

        fillCombo (divisionBox, triggerDivisionNames(), sys.trigger.division);
        divisionBox.onChange = [this, cb] { system().trigger.division = divisionBox.getSelectedId() - 1; cb(); };
        addAndMakeVisible (divisionBox);

        fillCombo (directionBox, triggerDirectionNames(), sys.trigger.direction);
        directionBox.onChange = [this, cb] { system().trigger.direction = directionBox.getSelectedId() - 1; cb(); };
        addAndMakeVisible (directionBox);

        ring = makeKnob (*this, "Ring", 0, 1, sys.trigger.ring, 0.01, "", [this, cb] (double v) { system().trigger.ring = (float) v; cb(); });
        ringWidth = makeKnob (*this, "Width", 0.01, 0.3, sys.trigger.width, 0.001, "", [this, cb] (double v) { system().trigger.width = (float) v; cb(); });
        trigProb = makeKnob (*this, "Chance", 0, 1, sys.trigger.probability, 0.01, "", [this, cb] (double v) { system().trigger.probability = (float) v; cb(); });
        trigVel = makeKnob (*this, "Velocity", 0, 1, sys.trigger.velocity, 0.01, "", [this, cb] (double v) { system().trigger.velocity = (float) v; cb(); });
        trigLen = makeKnob (*this, "Gate", 0.03, 3, sys.trigger.length, 0.01, " s", [this, cb] (double v) { system().trigger.length = (float) v; cb(); });
        trigOct = makeKnob (*this, "Octave", -3, 3, sys.trigger.octave, 1, "", [this, cb] (double v) { system().trigger.octave = (int) v; cb(); });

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
        triggerOn.setToggleState (sys.trigger.enabled, juce::dontSendNotification);
        triggerSync.setToggleState (sys.trigger.sync, juce::dontSendNotification);
        fillCombo (divisionBox, triggerDivisionNames(), sys.trigger.division);
        fillCombo (directionBox, triggerDirectionNames(), sys.trigger.direction);
        ring->setValue (sys.trigger.ring);
        ringWidth->setValue (sys.trigger.width);
        trigProb->setValue (sys.trigger.probability);
        trigVel->setValue (sys.trigger.velocity);
        trigLen->setValue (sys.trigger.length);
        trigOct->setValue (sys.trigger.octave);
        for (size_t i = 0; i < defKnobs.size() && i < (size_t) kMaxMotionPrm; ++i)
            defKnobs[i]->setValue (sys.motion[i]);
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().reduced (4);
        drawSectionLabel (g, r.removeFromTop (16), "Motion behaviour");
        r.removeFromTop (74);
        drawSectionLabel (g, r.removeFromTop (16), "Auto emit");
        r.removeFromTop (74);
        drawSectionLabel (g, r.removeFromTop (16), "Ring trigger / kinetic sequencer");
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (4);
        area.removeFromTop (16);
        auto row = area.removeFromTop (74);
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

        area.removeFromTop (16);
        auto em = area.removeFromTop (74);
        auto toggles = em.removeFromRight (116).reduced (2, 8);
        autoEmit.setBounds (toggles.removeFromTop (toggles.getHeight() / 2));
        emitSync.setBounds (toggles);
        std::array<Knob*, 7> eks { bodies.get(), listeners.get(), emitRate.get(), emitProb.get(),
                                   emitVel.get(), emitLen.get(), emitOct.get() };
        const int ew = em.getWidth() / 7;
        for (int i = 0; i < 7; ++i)
            eks[(size_t) i]->setBounds (em.getX() + i * ew, em.getY(), ew, em.getHeight());

        area.removeFromTop (16);
        auto tr = area.removeFromTop (74);
        triggerOn.setBounds (tr.removeFromLeft (58).reduced (0, 26));
        triggerSync.setBounds (tr.removeFromLeft (52).reduced (0, 26));
        divisionBox.setBounds (tr.removeFromLeft (60).reduced (0, 26));
        tr.removeFromLeft (3);
        directionBox.setBounds (tr.removeFromLeft (60).reduced (0, 26));
        tr.removeFromLeft (3);
        std::array<Knob*, 6> tks { ring.get(), ringWidth.get(), trigProb.get(), trigVel.get(), trigLen.get(), trigOct.get() };
        const int tw = tr.getWidth() / 6;
        for (int i = 0; i < 6; ++i)
            tks[(size_t) i]->setBounds (tr.getX() + i * tw, tr.getY(), tw, tr.getHeight());
    }

private:
    SystemParams& system() { return processor.patch().systems[(size_t) index]; }

    WvnderAudioProcessor& processor;
    int index = 0;
    std::function<void()> notify;
    std::vector<std::unique_ptr<Knob>> defKnobs;
    std::unique_ptr<Knob> bodies, listeners, emitRate, emitProb, emitVel, emitLen, emitOct;
    std::unique_ptr<Knob> ring, ringWidth, trigProb, trigVel, trigLen, trigOct;
    juce::ToggleButton autoEmit, emitSync, triggerOn, triggerSync;
    juce::ComboBox divisionBox, directionBox;
};

/* ===================================================================== */

class SourcePage : public juce::Component
{
public:
    SourcePage (WvnderAudioProcessor& p, int sysIndex, std::function<void()> changed,
                std::function<void (int, int)> assigner, std::function<void (int)> fieldAssign)
        : processor (p), index (sysIndex), notify (std::move (changed)), assign (std::move (assigner)),
          fieldAssigner (std::move (fieldAssign))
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
            if (onSourceChanged) onSourceChanged();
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

        auto setField = [this] (Knob& k, int dest)
        {
            k.setFieldDestination (dest, [this] (int d) { if (fieldAssigner) fieldAssigner (d); });
        };

        cutoff = makeKnob (*this, "Cutoff", 30, 18000, sys.filter.cutoff, 1, " Hz", [this, cb] (double v) { system().filter.cutoff = (float) v; cb(); });
        resonance = makeKnob (*this, "Resonance", 0, 1, sys.filter.resonance, 0.01, "", [this, cb] (double v) { system().filter.resonance = (float) v; cb(); });
        fdrive = makeKnob (*this, "Drive", 0, 1, sys.filter.drive, 0.01, "", [this, cb] (double v) { system().filter.drive = (float) v; cb(); });
        fenv = makeKnob (*this, "Env Amt", 0, 1, sys.filter.envAmount, 0.01, "", [this, cb] (double v) { system().filter.envAmount = (float) v; cb(); });
        fkey = makeKnob (*this, "Keytrack", 0, 1, sys.filter.keytrack, 0.01, "", [this, cb] (double v) { system().filter.keytrack = (float) v; cb(); });
        cutoff->setModDestination ((int) ModDest::Cutoff, [this] (int src) { if (assign) assign ((int) ModDest::Cutoff, src); });
        resonance->setModDestination ((int) ModDest::Resonance, [this] (int src) { if (assign) assign ((int) ModDest::Resonance, src); });
        fdrive->setModDestination ((int) ModDest::Drive, [this] (int src) { if (assign) assign ((int) ModDest::Drive, src); });
        setField (*cutoff, (int) ModDest::Cutoff);
        setField (*resonance, (int) ModDest::Resonance);
        setField (*fdrive, (int) ModDest::Drive);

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

    std::function<void()> onSourceChanged;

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
            {
                k->setModDestination (dest, [this, dest] (int src) { if (assign) assign (dest, src); });
                k->setFieldDestination (dest, [this] (int d) { if (fieldAssigner) fieldAssigner (d); });
            }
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
        auto r = getLocalBounds().reduced (4);
        drawSectionLabel (g, r.removeFromTop (16), "Audio source");
        r.removeFromTop (22);
        auto srcArea = r.removeFromTop (78);
        if (system().sourceMode == (int) SourceMode::Fractal)
        {
            g.setColour (colours::amber.withAlpha (0.8f));
            g.setFont (monoFont (9.0f, true).withExtraKerningFactor (0.12f));
            g.drawText ("FRACTAL  /  EDIT THE DUAL PLANES ON THE FRACTAL PAGE",
                        srcArea, juce::Justification::centred);
        }
        drawSectionLabel (g, r.removeFromTop (16), "Source filter");
        r.removeFromTop (78);
        drawSectionLabel (g, r.removeFromTop (16), "Amplitude envelope / tuning");
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (4);
        area.removeFromTop (16);
        auto top = area.removeFromTop (22);
        sourceBox.setBounds (top.removeFromLeft (106));
        top.removeFromLeft (5);
        algoBox.setBounds (top.removeFromLeft (106));
        top.removeFromLeft (12);
        filterBox.setBounds (top.removeFromLeft (88));
        top.removeFromLeft (10);
        scaleBox.setBounds (top.removeFromLeft (108));
        top.removeFromLeft (5);
        rootBox.setBounds (top.removeFromLeft (52));
        top.removeFromLeft (8);
        quantize.setBounds (top.removeFromLeft (82).reduced (0, 1));

        auto src = area.removeFromTop (78);
        const int cols = juce::jmin ((int) juce::jmax (1, (int) srcKnobs.size()), 10);
        const int rows = ((int) srcKnobs.size() + cols - 1) / juce::jmax (1, cols);
        const int cw = src.getWidth() / juce::jmax (1, cols);
        for (size_t i = 0; i < srcKnobs.size(); ++i)
        {
            const int rr = (int) i / cols;
            srcKnobs[i]->setBounds (src.getX() + (int) (i % (size_t) cols) * cw,
                                    src.getY() + rr * (src.getHeight() / juce::jmax (1, rows)),
                                    cw, src.getHeight() / juce::jmax (1, rows));
        }

        auto fr = area.removeFromTop (78);
        std::array<Knob*, 5> fks { cutoff.get(), resonance.get(), fdrive.get(), fenv.get(), fkey.get() };
        const int fw = fr.getWidth() / 5;
        for (int i = 0; i < 5; ++i) fks[(size_t) i]->setBounds (fr.getX() + i * fw, fr.getY(), fw, fr.getHeight());

        auto env = area.removeFromTop (78);
        std::array<Knob*, 8> eks { a.get(), d.get(), s.get(), relKnob.get(), octave.get(), range.get(), glide.get(), bend.get() };
        const int ew = env.getWidth() / 8;
        for (int i = 0; i < 8; ++i) eks[(size_t) i]->setBounds (env.getX() + i * ew, env.getY(), ew, env.getHeight());
    }

private:
    SystemParams& system() { return processor.patch().systems[(size_t) index]; }

    void refreshBadges()
    {
        applyModBadges (*cutoff, system());
        applyModBadges (*resonance, system());
        applyModBadges (*fdrive, system());
        applyFieldBadges (*cutoff, system());
        applyFieldBadges (*resonance, system());
        applyFieldBadges (*fdrive, system());
        for (auto& k : srcKnobs)
        {
            applyModBadges (*k, system());
            applyFieldBadges (*k, system());
        }
    }

    WvnderAudioProcessor& processor;
    int index = 0;
    std::function<void()> notify;
    std::function<void (int, int)> assign;
    std::function<void (int)> fieldAssigner;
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

        for (int i = 0; i < kModRoutes; ++i)
        {
            auto& row = routes[(size_t) i];
            fillCombo (row.src, modSourceNames(), sys.mod[(size_t) i].src);
            fillCombo (row.dest, modDestNames(), sys.mod[(size_t) i].dest);
            row.src.onChange = [this, i, cb] { system().mod[(size_t) i].src = routes[(size_t) i].src.getSelectedId() - 1; cb(); };
            row.dest.onChange = [this, i, cb] { system().mod[(size_t) i].dest = routes[(size_t) i].dest.getSelectedId() - 1; cb(); };
            row.amount.setSliderStyle (juce::Slider::LinearHorizontal);
            row.amount.setTextBoxStyle (juce::Slider::TextBoxRight, false, 36, 15);
            row.amount.setRange (-1.0, 1.0, 0.01);
            row.amount.setValue (sys.mod[(size_t) i].amount, juce::dontSendNotification);
            row.amount.onValueChange = [this, i, cb]
            {
                system().mod[(size_t) i].amount = (float) routes[(size_t) i].amount.getValue();
                cb();
            };
            addAndMakeVisible (row.src);
            addAndMakeVisible (row.dest);
            addAndMakeVisible (row.amount);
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
        for (int i = 0; i < kModRoutes; ++i)
        {
            fillCombo (routes[(size_t) i].src, modSourceNames(), sys.mod[(size_t) i].src);
            fillCombo (routes[(size_t) i].dest, modDestNames(), sys.mod[(size_t) i].dest);
            routes[(size_t) i].amount.setValue (sys.mod[(size_t) i].amount, juce::dontSendNotification);
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().reduced (4);
        drawSectionLabel (g, r.removeFromTop (16), "LFOs");
        r.removeFromTop (70);
        drawSectionLabel (g, r.removeFromTop (16), "Modulation envelopes");
        r.removeFromTop (70);
        drawSectionLabel (g, r.removeFromTop (16), "Step sequencer / spray");
        auto right = getLocalBounds().reduced (4);
        right.removeFromLeft (right.getWidth() * 56 / 100 + 8);
        drawSectionLabel (g, right.removeFromTop (16), "Modulation matrix");
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (4);
        auto left = area.removeFromLeft (area.getWidth() * 56 / 100);
        area.removeFromLeft (8);
        auto right = area;

        left.removeFromTop (16);
        auto lfo = left.removeFromTop (70);
        lfo1Shape.setBounds (lfo.removeFromLeft (66).reduced (0, 20));
        lfo2Shape.setBounds (lfo.removeFromLeft (66).reduced (0, 20));
        const int lw = lfo.getWidth() / 4;
        lfo1Rate->setBounds (lfo.getX(), lfo.getY(), lw, lfo.getHeight());
        lfo1Amt->setBounds (lfo.getX() + lw, lfo.getY(), lw, lfo.getHeight());
        lfo2Rate->setBounds (lfo.getX() + lw * 2, lfo.getY(), lw, lfo.getHeight());
        lfo2Amt->setBounds (lfo.getX() + lw * 3, lfo.getY(), lw, lfo.getHeight());

        left.removeFromTop (16);
        auto env = left.removeFromTop (70);
        std::array<Knob*, 8> eks { env1a.get(), env1d.get(), env1s.get(), env1r.get(),
                                   env2a.get(), env2d.get(), env2s.get(), env2r.get() };
        const int ew = env.getWidth() / 8;
        for (int i = 0; i < 8; ++i) eks[(size_t) i]->setBounds (env.getX() + i * ew, env.getY(), ew, env.getHeight());
        rep1.setBounds (left.getRight() - 130, env.getY() - 15, 60, 14);
        rep2.setBounds (left.getRight() - 66, env.getY() - 15, 60, 14);

        left.removeFromTop (16);
        auto seq = left.removeFromTop (70);
        seqRate->setBounds (seq.removeFromLeft (62));
        seqSteps->setBounds (seq.removeFromLeft (54));
        spray->setBounds (seq.removeFromLeft (54));
        stepEditor.setBounds (seq.reduced (2, 10));

        right.removeFromTop (16);
        const int rowH = juce::jmax (18, right.getHeight() / kModRoutes);
        for (int i = 0; i < kModRoutes; ++i)
        {
            auto r = juce::Rectangle<int> (right.getX(), right.getY() + i * rowH, right.getWidth(), rowH).reduced (1);
            routes[(size_t) i].src.setBounds (r.removeFromLeft (juce::jmax (70, r.getWidth() * 28 / 100)).reduced (0, 2));
            r.removeFromLeft (3);
            routes[(size_t) i].dest.setBounds (r.removeFromLeft (juce::jmax (80, r.getWidth() * 45 / 100)).reduced (0, 2));
            r.removeFromLeft (3);
            routes[(size_t) i].amount.setBounds (r.reduced (0, 1));
        }
    }

private:
    struct Route
    {
        juce::ComboBox src, dest;
        juce::Slider amount;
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
    std::array<Route, kModRoutes> routes;
};

/* ===================================================================== */

class SpacePage : public juce::Component
{
public:
    SpacePage (WvnderAudioProcessor& p, std::function<void()> changed)
        : processor (p), notify (std::move (changed))
    {
        auto& g = processor.patch().global;
        auto cb = [this] { if (notify) notify(); };

        spaceOn.setButtonText ("SPACE ON");
        spaceOn.setToggleState (g.space.enabled, juce::dontSendNotification);
        spaceOn.onClick = [this, cb] { processor.patch().global.space.enabled = spaceOn.getToggleState(); cb(); };
        addAndMakeVisible (spaceOn);

        fillCombo (modeBox, spaceModeNames(), g.space.mode);
        modeBox.onChange = [this, cb] { processor.patch().global.space.mode = modeBox.getSelectedId() - 1; cb(); };
        addAndMakeVisible (modeBox);

        sMix = makeKnob (*this, "Space Mix", 0, 1, g.space.mix, 0.01, "", [this, cb] (double v) { processor.patch().global.space.mix = (float) v; cb(); });
        sSize = makeKnob (*this, "Size", 0.1, 1, g.space.size, 0.01, "", [this, cb] (double v) { processor.patch().global.space.size = (float) v; cb(); });
        sFb = makeKnob (*this, "Feedback", 0, 0.94, g.space.feedback, 0.01, "", [this, cb] (double v) { processor.patch().global.space.feedback = (float) v; cb(); });
        sTone = makeKnob (*this, "Tone", 0, 1, g.space.tone, 0.01, "", [this, cb] (double v) { processor.patch().global.space.tone = (float) v; cb(); });
        sDrift = makeKnob (*this, "Drift", 0, 1, g.space.drift, 0.01, "", [this, cb] (double v) { processor.patch().global.space.drift = (float) v; cb(); });
        sWidth = makeKnob (*this, "Width", 0, 1, g.space.width, 0.01, "", [this, cb] (double v) { processor.patch().global.space.width = (float) v; cb(); });

        revMix = makeKnob (*this, "Rev Mix", 0, 1, g.reverbMix, 0.01, "", [this, cb] (double v) { processor.patch().global.reverbMix = (float) v; cb(); });
        revSize = makeKnob (*this, "Rev Size", 0, 1, g.reverbSize, 0.01, "", [this, cb] (double v) { processor.patch().global.reverbSize = (float) v; cb(); });
        revDamp = makeKnob (*this, "Damping", 0, 1, g.reverbDamp, 0.01, "", [this, cb] (double v) { processor.patch().global.reverbDamp = (float) v; cb(); });
        revWidth = makeKnob (*this, "Rev Width", 0, 1, g.reverbWidth, 0.01, "", [this, cb] (double v) { processor.patch().global.reverbWidth = (float) v; cb(); });

        dlyTime = makeKnob (*this, "Delay Time", 0.02, 1.5, g.delayTime, 0.001, " s", [this, cb] (double v) { processor.patch().global.delayTime = (float) v; cb(); });
        dlyFb = makeKnob (*this, "Delay Fb", 0, 0.95, g.delayFeedback, 0.01, "", [this, cb] (double v) { processor.patch().global.delayFeedback = (float) v; cb(); });
        dlyMix = makeKnob (*this, "Delay Mix", 0, 1, g.delayMix, 0.01, "", [this, cb] (double v) { processor.patch().global.delayMix = (float) v; cb(); });
    }

    void sync()
    {
        auto& g = processor.patch().global;
        spaceOn.setToggleState (g.space.enabled, juce::dontSendNotification);
        fillCombo (modeBox, spaceModeNames(), g.space.mode);
        sMix->setValue (g.space.mix); sSize->setValue (g.space.size); sFb->setValue (g.space.feedback);
        sTone->setValue (g.space.tone); sDrift->setValue (g.space.drift); sWidth->setValue (g.space.width);
        revMix->setValue (g.reverbMix); revSize->setValue (g.reverbSize);
        revDamp->setValue (g.reverbDamp); revWidth->setValue (g.reverbWidth);
        dlyTime->setValue (g.delayTime); dlyFb->setValue (g.delayFeedback); dlyMix->setValue (g.delayMix);
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().reduced (4);
        drawSectionLabel (g, r.removeFromTop (16), "Space network");
        r.removeFromTop (76);
        drawSectionLabel (g, r.removeFromTop (16), "Reverb");
        r.removeFromTop (76);
        drawSectionLabel (g, r.removeFromTop (16), "Delay");
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (4);
        area.removeFromTop (16);
        auto space = area.removeFromTop (76);
        auto toggles = space.removeFromLeft (110).reduced (2, 20);
        spaceOn.setBounds (toggles.removeFromTop (toggles.getHeight() / 2));
        modeBox.setBounds (toggles.reduced (0, 3));
        std::array<Knob*, 6> sks { sMix.get(), sSize.get(), sFb.get(), sTone.get(), sDrift.get(), sWidth.get() };
        const int sw = space.getWidth() / 6;
        for (int i = 0; i < 6; ++i) sks[(size_t) i]->setBounds (space.getX() + i * sw, space.getY(), sw, space.getHeight());

        area.removeFromTop (16);
        auto rev = area.removeFromTop (76);
        std::array<Knob*, 4> rks { revMix.get(), revSize.get(), revDamp.get(), revWidth.get() };
        const int rw = rev.getWidth() / 4;
        for (int i = 0; i < 4; ++i) rks[(size_t) i]->setBounds (rev.getX() + i * rw, rev.getY(), rw, rev.getHeight());

        area.removeFromTop (16);
        auto dly = area.removeFromTop (76);
        std::array<Knob*, 3> dks { dlyTime.get(), dlyFb.get(), dlyMix.get() };
        const int dw = dly.getWidth() / 3;
        for (int i = 0; i < 3; ++i) dks[(size_t) i]->setBounds (dly.getX() + i * dw, dly.getY(), dw, dly.getHeight());
    }

private:
    WvnderAudioProcessor& processor;
    std::function<void()> notify;
    juce::ToggleButton spaceOn;
    juce::ComboBox modeBox;
    std::unique_ptr<Knob> sMix, sSize, sFb, sTone, sDrift, sWidth;
    std::unique_ptr<Knob> revMix, revSize, revDamp, revWidth;
    std::unique_ptr<Knob> dlyTime, dlyFb, dlyMix;
};

/* ===================================================================== */

class FractalView : public juce::Component
{
public:
    FractalView (WvnderAudioProcessor& p, int sysIndex, std::function<void()> changed)
        : processor (p), index (sysIndex), notify (std::move (changed))
    {
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
    }

    void sync() { repaint(); }

    void paint (juce::Graphics& g) override
    {
        auto area = getLocalBounds().toFloat();
        g.setColour (colours::panelAlt);
        g.fillRoundedRectangle (area, 4.0f);
        auto plot = area.reduced (2.0f);

        const auto& f = system().fractal;
        const auto accent = index == 0 ? colours::cyan : colours::violet;
        const float cellW = plot.getWidth() / 72.0f;
        const float cellH = plot.getHeight() / 48.0f;
        const int iterations = 30;

        /* escape-time plane */
        for (int gy = 0; gy < 48; ++gy)
        {
            for (int gx = 0; gx < 72; ++gx)
            {
                const double cx = -2.4 + ((double) gx / 71.0) * 4.9;
                const double cy = -1.65 + ((double) gy / 47.0) * 3.3;
                double zx = 0.0, zy = 0.0;
                int it = 0;
                for (; it < iterations; ++it)
                {
                    fractal::step (f.mapA, zx, zy, cx, cy, (double) it * 0.2);
                    if (zx * zx + zy * zy > 4.0) break;
                }

                float alpha = 0.0f;
                if (it >= iterations)
                    alpha = 0.15f;              /* interior */
                else if (it > 3)
                    alpha = (float) it / (float) iterations * 0.10f;

                if (alpha < 0.01f) continue;
                g.setColour (accent.withAlpha (alpha));
                g.fillRect (plot.getX() + (float) gx * cellW, plot.getY() + (float) gy * cellH,
                            cellW + 0.5f, cellH + 0.5f);
            }
        }

        auto trace = [&] (int map, float px, float py, juce::Colour colour)
        {
            const double cx = ((double) px * 2.0 - 1.0) * 2.2;
            const double cy = ((double) py * 2.0 - 1.0) * 1.4;
            double zx = 0.0, zy = 0.0;
            juce::Path path;
            const float scale = plot.getHeight() * 0.22f;
            for (int i = 0; i < 360; ++i)
            {
                fractal::step (map, zx, zy, cx, cy, (double) i * 0.11);
                const float x = plot.getCentreX() + (float) zx * scale;
                const float y = plot.getCentreY() - (float) zy * scale;
                if (! std::isfinite (x) || ! std::isfinite (y)) break;
                if (i == 0) path.startNewSubPath (x, y);
                else path.lineTo (x, y);
            }
            g.setColour (colour.withAlpha (0.72f));
            g.strokePath (path, juce::PathStrokeType (1.1f));
        };

        trace (f.mapA, f.x, f.y, accent);
        trace (f.mapB, f.x2, f.y2, colours::amber);

        const float px = plot.getX() + juce::jlimit (0.0f, 1.0f, f.x) * plot.getWidth();
        const float py = plot.getY() + (1.0f - juce::jlimit (0.0f, 1.0f, f.y)) * plot.getHeight();
        g.setColour (accent);
        g.drawVerticalLine ((int) px, plot.getY(), plot.getBottom());
        g.drawHorizontalLine ((int) py, plot.getX(), plot.getRight());
        g.fillEllipse (px - 3.0f, py - 3.0f, 6.0f, 6.0f);
        g.setColour (accent.withAlpha (0.3f));
        g.drawEllipse (px - 9.0f, py - 9.0f, 18.0f, 18.0f, 1.0f);

        g.setColour (colours::muted);
        g.setFont (monoFont (8.0f, true).withExtraKerningFactor (0.12f));
        g.drawText ("PLANE A  " + fractalMapNames()[juce::jlimit (0, fractalMapNames().size() - 1, f.mapA)],
                    plot.reduced (7.0f).removeFromTop (13.0f), juce::Justification::topLeft);
        g.setColour (colours::amber.withAlpha (0.8f));
        g.drawText ("B  " + fractalMapNames()[juce::jlimit (0, fractalMapNames().size() - 1, f.mapB)],
                    plot.reduced (7.0f).removeFromTop (13.0f), juce::Justification::topRight);
        g.setColour (colours::line);
        g.drawRoundedRectangle (area, 4.0f, 1.0f);
    }

    void mouseDown (const juce::MouseEvent& e) override { apply (e); }
    void mouseDrag (const juce::MouseEvent& e) override { apply (e); }

private:
    SystemParams& system() { return processor.patch().systems[(size_t) index]; }

    void apply (const juce::MouseEvent& e)
    {
        auto& f = system().fractal;
        f.x = juce::jlimit (0.0f, 1.0f, (float) e.position.x / juce::jmax (1.0f, (float) getWidth()));
        f.y = juce::jlimit (0.0f, 1.0f, 1.0f - (float) e.position.y / juce::jmax (1.0f, (float) getHeight()));
        if (notify) notify();
        repaint();
    }

    WvnderAudioProcessor& processor;
    int index = 0;
    std::function<void()> notify;
};

class FractalPage : public juce::Component
{
public:
    FractalPage (WvnderAudioProcessor& p, int sysIndex, std::function<void()> changed)
        : processor (p), index (sysIndex), notify (std::move (changed)),
          view (p, sysIndex, notify)
    {
        auto& f = system().fractal;
        auto cb = [this] { if (notify) notify(); view.sync(); };
        auto fader = [this, cb] (int i) { system().fractal.algo[(size_t) i] = (float) algo[(size_t) i].getValue(); cb(); };

        fillCombo (mapABox, fractalMapNames(), f.mapA);
        mapABox.onChange = [this, cb] { system().fractal.mapA = mapABox.getSelectedId() - 1; cb(); };
        addAndMakeVisible (mapABox);

        fillCombo (mapBBox, fractalMapNames(), f.mapB);
        mapBBox.onChange = [this, cb] { system().fractal.mapB = mapBBox.getSelectedId() - 1; cb(); };
        addAndMakeVisible (mapBBox);

        fillCombo (trajBox, fractalTrajectoryNames(), f.trajectory);
        trajBox.onChange = [this, cb] { system().fractal.trajectory = trajBox.getSelectedId() - 1; cb(); };
        addAndMakeVisible (trajBox);

        fillCombo (escapeBox, fractalEscapeNames(), f.escape);
        escapeBox.onChange = [this, cb] { system().fractal.escape = escapeBox.getSelectedId() - 1; cb(); };
        addAndMakeVisible (escapeBox);

        useButton.setButtonText ("USE FRACTAL");
        useButton.onClick = [this]
        {
            system().setSource ((int) SourceMode::Fractal);
            if (notify) notify();
            if (onSourceChanged) onSourceChanged();
            sync();
            view.sync();
        };
        addAndMakeVisible (useButton);
        addAndMakeVisible (view);

        for (int i = 0; i < 6; ++i)
        {
            algo[(size_t) i].setSliderStyle (juce::Slider::LinearVertical);
            algo[(size_t) i].setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            algo[(size_t) i].setRange (0.0, 1.0, 0.01);
            algo[(size_t) i].setValue (f.algo[(size_t) i], juce::dontSendNotification);
            algo[(size_t) i].onValueChange = [fader, i] { fader (i); };
            addAndMakeVisible (algo[(size_t) i]);
        }

        x = makeKnob (*this, "Point A X", 0, 1, f.x, 0.001, "", [this, cb] (double v) { system().fractal.x = (float) v; cb(); });
        y = makeKnob (*this, "Point A Y", 0, 1, f.y, 0.001, "", [this, cb] (double v) { system().fractal.y = (float) v; cb(); });
        x2 = makeKnob (*this, "Point B X", 0, 1, f.x2, 0.001, "", [this, cb] (double v) { system().fractal.x2 = (float) v; cb(); });
        y2 = makeKnob (*this, "Point B Y", 0, 1, f.y2, 0.001, "", [this, cb] (double v) { system().fractal.y2 = (float) v; cb(); });
        mix = makeKnob (*this, "A / B", 0, 1, f.mix, 0.01, "", [this, cb] (double v) { system().fractal.mix = (float) v; cb(); });
        width = makeKnob (*this, "Width", 0, 1, f.width, 0.01, "", [this, cb] (double v) { system().fractal.width = (float) v; cb(); });
        speed = makeKnob (*this, "Orbit", 0, 1, f.speed, 0.01, "", [this, cb] (double v) { system().fractal.speed = (float) v; cb(); });
        xfm = makeKnob (*this, "XFM", 0, 1, f.xfm, 0.01, "", [this, cb] (double v) { system().fractal.xfm = (float) v; cb(); });
        xpm = makeKnob (*this, "XPM", 0, 1, f.xpm, 0.01, "", [this, cb] (double v) { system().fractal.xpm = (float) v; cb(); });
        feedback = makeKnob (*this, "Feedback", 0, 1, f.feedback, 0.01, "", [this, cb] (double v) { system().fractal.feedback = (float) v; cb(); });
        orbitFilter = makeKnob (*this, "Orbit > Filter", 0, 1, f.orbitToFilter, 0.01, "", [this, cb] (double v) { system().fractal.orbitToFilter = (float) v; cb(); });
    }

    void sync()
    {
        const auto& f = system().fractal;
        fillCombo (mapABox, fractalMapNames(), f.mapA);
        fillCombo (mapBBox, fractalMapNames(), f.mapB);
        fillCombo (trajBox, fractalTrajectoryNames(), f.trajectory);
        fillCombo (escapeBox, fractalEscapeNames(), f.escape);
        for (int i = 0; i < 6; ++i) algo[(size_t) i].setValue (f.algo[(size_t) i], juce::dontSendNotification);
        x->setValue (f.x); y->setValue (f.y); x2->setValue (f.x2); y2->setValue (f.y2);
        mix->setValue (f.mix); width->setValue (f.width); speed->setValue (f.speed);
        xfm->setValue (f.xfm); xpm->setValue (f.xpm); feedback->setValue (f.feedback);
        orbitFilter->setValue (f.orbitToFilter);
        useButton.setVisible (system().sourceMode != (int) SourceMode::Fractal);
        view.sync();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().reduced (4);
        drawSectionLabel (g, r.removeFromTop (16), "Fractal plane / orbit trace");
        r.removeFromTop (16);
        drawSectionLabel (g, r.removeFromTop (16), "Algorithm views");
        r.removeFromTop (96);
        drawSectionLabel (g, r.removeFromTop (16), "Oscillator / routing");

        static const char* names[6] { "BODY", "DERIV", "ANGLE", "RADIUS", "SCAN", "SYNC" };
        const int w = juce::jmax (1, faderLabels.getWidth() / 6);
        g.setColour (colours::muted);
        g.setFont (monoFont (7.5f, true));
        for (int i = 0; i < 6; ++i)
            g.drawText (names[i], faderLabels.getX() + i * w, faderLabels.getY(), w, faderLabels.getHeight(),
                        juce::Justification::centred);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (4);
        auto left = area.removeFromLeft (area.getWidth() * 42 / 100);
        view.setBounds (left.withTrimmedTop (16));
        area.removeFromLeft (8);

        area.removeFromTop (16);
        auto combos = area.removeFromTop (22);
        mapABox.setBounds (combos.removeFromLeft (98));
        combos.removeFromLeft (4);
        mapBBox.setBounds (combos.removeFromLeft (98));
        combos.removeFromLeft (4);
        trajBox.setBounds (combos.removeFromLeft (86));
        combos.removeFromLeft (4);
        escapeBox.setBounds (combos.removeFromLeft (82));
        combos.removeFromLeft (6);
        useButton.setBounds (combos.removeFromLeft (92).reduced (0, 1));

        area.removeFromTop (16);
        auto faders = area.removeFromTop (96);
        faderLabels = faders.removeFromBottom (12);
        const int fw = faders.getWidth() / 6;
        for (int i = 0; i < 6; ++i)
        {
            const int barW = juce::jmin (fw - 12, 34);
            algo[(size_t) i].setBounds (faders.getX() + i * fw + (fw - barW) / 2,
                                        faders.getY(), barW, faders.getHeight());
        }

        area.removeFromTop (16);
        auto knobs = area;
        auto r1 = knobs.removeFromTop (knobs.getHeight() / 2);
        auto r2 = knobs;
        std::array<Knob*, 6> row1 { x.get(), y.get(), x2.get(), y2.get(), mix.get(), width.get() };
        std::array<Knob*, 5> row2 { speed.get(), xfm.get(), xpm.get(), feedback.get(), orbitFilter.get() };
        const int w1 = r1.getWidth() / 6;
        for (int i = 0; i < 6; ++i) row1[(size_t) i]->setBounds (r1.getX() + i * w1, r1.getY(), w1, r1.getHeight());
        for (int i = 0; i < 5; ++i) row2[(size_t) i]->setBounds (r2.getX() + i * (r2.getWidth() / 6), r2.getY(), r2.getWidth() / 6, r2.getHeight());
    }

    std::function<void()> onSourceChanged;

private:
    SystemParams& system() { return processor.patch().systems[(size_t) index]; }

    WvnderAudioProcessor& processor;
    int index = 0;
    std::function<void()> notify;
    FractalView view;
    juce::ComboBox mapABox, mapBBox, trajBox, escapeBox;
    std::array<juce::Slider, 6> algo;
    juce::Rectangle<int> faderLabels;
    std::unique_ptr<Knob> x, y, x2, y2, mix, width, speed, xfm, xpm, feedback, orbitFilter;
    juce::TextButton useButton;
};

/* ===================================================================== */

class FxPage : public juce::Component
{
public:
    FxPage (WvnderAudioProcessor& p, std::function<void()> changed)
        : processor (p), notify (std::move (changed))
    {
        auto& g = processor.patch().global;
        auto cb = [this] { if (notify) notify(); };

        hiveOn.setButtonText ("HIVE ON");
        hiveOn.setToggleState (g.hive.enabled, juce::dontSendNotification);
        hiveOn.onClick = [this, cb] { processor.patch().global.hive.enabled = hiveOn.getToggleState(); cb(); };
        addAndMakeVisible (hiveOn);

        auto& h = g.hive;
        hMix = makeKnob (*this, "Mix", 0, 1, h.mix, 0.01, "", [this, cb] (double v) { processor.patch().global.hive.mix = (float) v; cb(); });
        hTime = makeKnob (*this, "Time", 0.02, 1, h.time, 0.01, "", [this, cb] (double v) { processor.patch().global.hive.time = (float) v; cb(); });
        hFb = makeKnob (*this, "Feedback", 0, 0.9, h.feedback, 0.01, "", [this, cb] (double v) { processor.patch().global.hive.feedback = (float) v; cb(); });
        hLow = makeKnob (*this, "Low Cut", 0, 1, h.lowCut, 0.01, "", [this, cb] (double v) { processor.patch().global.hive.lowCut = (float) v; cb(); });
        hHigh = makeKnob (*this, "High Cut", 0, 1, h.highCut, 0.01, "", [this, cb] (double v) { processor.patch().global.hive.highCut = (float) v; cb(); });
        hDiff = makeKnob (*this, "Diffusion", 0, 1, h.diffusion, 0.01, "", [this, cb] (double v) { processor.patch().global.hive.diffusion = (float) v; cb(); });
        hSize = makeKnob (*this, "Size", 0.1, 1, h.size, 0.01, "", [this, cb] (double v) { processor.patch().global.hive.size = (float) v; cb(); });
        hWidth = makeKnob (*this, "Width", 0, 1, h.width, 0.01, "", [this, cb] (double v) { processor.patch().global.hive.width = (float) v; cb(); });
        hMod = makeKnob (*this, "Mod", 0, 1, h.mod, 0.01, "", [this, cb] (double v) { processor.patch().global.hive.mod = (float) v; cb(); });

        instinctOn.setButtonText ("INSTINCT ON");
        instinctOn.setToggleState (g.instinct.enabled, juce::dontSendNotification);
        instinctOn.onClick = [this, cb] { processor.patch().global.instinct.enabled = instinctOn.getToggleState(); cb(); };
        addAndMakeVisible (instinctOn);

        auto& in = g.instinct;
        iDrive = makeKnob (*this, "Drive", 0, 1, in.drive, 0.01, "", [this, cb] (double v) { processor.patch().global.instinct.drive = (float) v; cb(); });
        iTone = makeKnob (*this, "Tone", 0, 1, in.tone, 0.01, "", [this, cb] (double v) { processor.patch().global.instinct.tone = (float) v; cb(); });
        iBias = makeKnob (*this, "Bias", -0.5, 0.5, in.bias, 0.01, "", [this, cb] (double v) { processor.patch().global.instinct.bias = (float) v; cb(); });
        iAttack = makeKnob (*this, "Attack", 0, 1, in.attack, 0.01, "", [this, cb] (double v) { processor.patch().global.instinct.attack = (float) v; cb(); });
        iFb = makeKnob (*this, "Feedback", 0, 0.5, in.feedback, 0.01, "", [this, cb] (double v) { processor.patch().global.instinct.feedback = (float) v; cb(); });
        iMix = makeKnob (*this, "Mix", 0, 1, in.mix, 0.01, "", [this, cb] (double v) { processor.patch().global.instinct.mix = (float) v; cb(); });
        iOut = makeKnob (*this, "Output", 0, 1.5, in.output, 0.01, "", [this, cb] (double v) { processor.patch().global.instinct.output = (float) v; cb(); });
    }

    void sync()
    {
        auto& g = processor.patch().global;
        hiveOn.setToggleState (g.hive.enabled, juce::dontSendNotification);
        hMix->setValue (g.hive.mix); hTime->setValue (g.hive.time); hFb->setValue (g.hive.feedback);
        hLow->setValue (g.hive.lowCut); hHigh->setValue (g.hive.highCut); hDiff->setValue (g.hive.diffusion);
        hSize->setValue (g.hive.size); hWidth->setValue (g.hive.width); hMod->setValue (g.hive.mod);
        instinctOn.setToggleState (g.instinct.enabled, juce::dontSendNotification);
        iDrive->setValue (g.instinct.drive); iTone->setValue (g.instinct.tone); iBias->setValue (g.instinct.bias);
        iAttack->setValue (g.instinct.attack); iFb->setValue (g.instinct.feedback); iMix->setValue (g.instinct.mix);
        iOut->setValue (g.instinct.output);
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().reduced (4);
        auto left = r.removeFromLeft (r.getWidth() / 2);
        auto right = r;
        drawSectionLabel (g, left.removeFromTop (16), "Hive / diffusion delay + reverb");
        drawSectionLabel (g, right.removeFromTop (16), "Instinct / transient + drive");
        g.setColour (colours::line);
        g.drawVerticalLine (getWidth() / 2, 4.0f, (float) getHeight() - 4.0f);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (4);
        auto left = area.removeFromLeft (area.getWidth() / 2);
        auto right = area;
        left.removeFromTop (16);
        right.removeFromTop (16);

        auto lt = left.removeFromTop (22);
        hiveOn.setBounds (lt.removeFromLeft (86).reduced (0, 1));
        auto rt = right.removeFromTop (22);
        instinctOn.setBounds (rt.removeFromLeft (100).reduced (0, 1));

        auto h1 = left.removeFromTop (76);
        auto h2 = left.removeFromTop (76);
        std::array<Knob*, 9> hks { hMix.get(), hTime.get(), hFb.get(), hLow.get(), hHigh.get(), hDiff.get(), hSize.get(), hWidth.get(), hMod.get() };
        for (int i = 0; i < 5; ++i) hks[(size_t) i]->setBounds (h1.getX() + i * (h1.getWidth() / 5), h1.getY(), h1.getWidth() / 5, h1.getHeight());
        for (int i = 5; i < 9; ++i) hks[(size_t) i]->setBounds (h2.getX() + (i - 5) * (h2.getWidth() / 4), h2.getY(), h2.getWidth() / 4, h2.getHeight());

        auto i1 = right.removeFromTop (76);
        auto i2 = right.removeFromTop (76);
        std::array<Knob*, 7> iks { iDrive.get(), iTone.get(), iBias.get(), iAttack.get(), iFb.get(), iMix.get(), iOut.get() };
        for (int i = 0; i < 4; ++i) iks[(size_t) i]->setBounds (i1.getX() + i * (i1.getWidth() / 4), i1.getY(), i1.getWidth() / 4, i1.getHeight());
        for (int i = 4; i < 7; ++i) iks[(size_t) i]->setBounds (i2.getX() + (i - 4) * (i2.getWidth() / 4), i2.getY(), i2.getWidth() / 4, i2.getHeight());
    }

private:
    WvnderAudioProcessor& processor;
    std::function<void()> notify;
    juce::ToggleButton hiveOn, instinctOn;
    std::unique_ptr<Knob> hMix, hTime, hFb, hLow, hHigh, hDiff, hSize, hWidth, hMod;
    std::unique_ptr<Knob> iDrive, iTone, iBias, iAttack, iFb, iMix, iOut;
};

/* ===================================================================== */

class SystemPanel : public juce::Component
{
public:
    SystemPanel (WvnderAudioProcessor& p, int sysIndex, std::function<void()> changed)
        : processor (p), index (sysIndex), notify (std::move (changed)),
          view (p, sysIndex),
          fieldPage (p, sysIndex, notify, [this] (int dest) { assignField (dest); }),
          sourcePage (p, sysIndex, notify, [this] (int dest, int src) { assignModulation (dest, src); },
                      [this] (int dest) { assignField (dest); }),
          motionPage (p, sysIndex, notify),
          modPage (p, sysIndex, notify),
          visualPage (p, sysIndex, notify),
          spacePage (p, notify),
          fractalPage (p, sysIndex, notify),
          fxPage (p, notify),
          modBar (sysIndex)
    {
        auto& sys = system();
        systemLabel.setText (sysIndex == 0 ? "SYSTEM A" : "SYSTEM B", juce::dontSendNotification);
        systemLabel.setFont (uiFont (16.0f, true).withExtraKerningFactor (0.1f));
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
        gain->setFieldDestination ((int) ModDest::Gain, [this] (int dest) { assignField (dest); });
        pan->setFieldDestination ((int) ModDest::Pan, [this] (int dest) { assignField (dest); });

        addAndMakeVisible (view);
        view.onFieldChanged = [this] { fieldPage.sync(); };
        addAndMakeVisible (fieldPage);
        addAndMakeVisible (sourcePage);
        addAndMakeVisible (motionPage);
        addAndMakeVisible (modPage);
        addAndMakeVisible (visualPage);
        addAndMakeVisible (spacePage);
        addAndMakeVisible (fractalPage);
        addAndMakeVisible (fxPage);
        addAndMakeVisible (modBar);
        fractalPage.onSourceChanged = [this] { sourcePage.sync(); motionPage.sync(); };
        sourcePage.onSourceChanged = [this] { fractalPage.sync(); };

        const juce::StringArray pageNames { "FIELD", "VOICE", "SHAPE", "FRACTAL", "MOTION", "MOD", "SPACE", "FX" };
        for (int i = 0; i < (int) pageButtons.size(); ++i)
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
        fieldPage.sync();
        motionPage.sync();
        sourcePage.sync();
        modPage.sync();
        visualPage.sync();
        spacePage.sync();
        fractalPage.sync();
        fxPage.sync();
        applyModBadges (*gain, sys);
        applyModBadges (*pan, sys);
        applyFieldBadges (*gain, sys);
        applyFieldBadges (*pan, sys);
    }

    void showPage (int page) { setPage (page); }

    void paint (juce::Graphics& g) override
    {
        drawPanelBackground (g, getLocalBounds());
        g.setColour (colours::line);
        g.drawHorizontalLine (getLocalBounds().getY() + 44, (float) getLocalBounds().getX() + 10.0f,
                              (float) getLocalBounds().getRight() - 10.0f);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (8);
        auto top = area.removeFromTop (44);
        enableButton.setBounds (top.removeFromLeft (42).reduced (1, 13));
        systemLabel.setBounds (top.removeFromLeft (96).reduced (4, 0));
        pan->setBounds (top.removeFromRight (44));
        gain->setBounds (top.removeFromRight (44));
        top.removeFromRight (6);
        modeBox.setBounds (top.removeFromRight (126).reduced (1, 11));
        categoryBox.setBounds (top.removeFromRight (76).reduced (1, 11));

        area.removeFromTop (4);
        const int viewH = juce::jlimit (150, 260, area.getHeight() * 38 / 100);
        view.setBounds (area.removeFromTop (viewH));

        auto pagesBar = area.removeFromTop (26);
        const int tabW = juce::jmax (54, juce::jmin (88, pagesBar.getWidth() / 10));
        for (auto& b : pageButtons)
        {
            b.setBounds (pagesBar.removeFromLeft (tabW).reduced (1, 1));
        }

        modBar.setBounds (area.removeFromTop (20));
        area.removeFromTop (2);
        fieldPage.setBounds (area);
        sourcePage.setBounds (area);
        visualPage.setBounds (area);
        motionPage.setBounds (area);
        modPage.setBounds (area);
        spacePage.setBounds (area);
        fractalPage.setBounds (area);
        fxPage.setBounds (area);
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

    void assignField (int dest)
    {
        if (dest <= 0) return;
        auto& f = system().field;
        for (auto& link : f.links)
            if (link.dest == dest && link.depth > 0.001f)
            {
                link.depth = 0.0f;
                if (notify) notify();
                sync();
                return;
            }
        for (auto& link : f.links)
            if (link.dest == 0 || link.depth <= 0.001f)
            {
                link = { dest, 0.32f };
                if (notify) notify();
                sync();
                return;
            }
        f.links[(size_t) (kMaxFieldLinks - 1)] = { dest, 0.32f };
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
        currentPage = juce::jlimit (0, (int) pageButtons.size() - 1, page);
        fieldPage.setVisible (currentPage == 0);
        sourcePage.setVisible (currentPage == 1);
        visualPage.setVisible (currentPage == 2);
        fractalPage.setVisible (currentPage == 3);
        motionPage.setVisible (currentPage == 4);
        modPage.setVisible (currentPage == 5);
        spacePage.setVisible (currentPage == 6);
        fxPage.setVisible (currentPage == 7);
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
    FieldPage fieldPage;
    SourcePage sourcePage;
    MotionPage motionPage;
    ModPage modPage;
    VisualToolsPage visualPage;
    SpacePage spacePage;
    FractalPage fractalPage;
    FxPage fxPage;
    ModDragBar modBar;
    std::array<juce::TextButton, 8> pageButtons;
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

    sysAButton.setButtonText ("A");
    sysBButton.setButtonText ("B");
    sysAButton.setClickingTogglesState (true);
    sysBButton.setClickingTogglesState (true);
    sysAButton.setRadioGroupId (700);
    sysBButton.setRadioGroupId (700);
    sysAButton.setToggleState (true, juce::dontSendNotification);
    sysAButton.onClick = [this] { setActiveSystem (0); };
    sysBButton.onClick = [this] { setActiveSystem (1); };
    addAndMakeVisible (sysAButton);
    addAndMakeVisible (sysBButton);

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
        refreshAll();
    };
    autoRunButton.setClickingTogglesState (true);
    autoRunButton.setTooltip ("Run auto emit and ring triggers (also follows host transport)");
    autoRunButton.onClick = [this] { processor.setAutoEmitRun (autoRunButton.getToggleState()); };
    droneButton.setClickingTogglesState (true);
    droneButton.setTooltip ("Hold an internal drone bed and sequencer while MIDI plays normally");
    droneButton.onClick = [this]
    {
        processor.patch().global.drone.enabled = droneButton.getToggleState();
        processor.commitPatch();
    };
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
                     &autoRunButton, &droneButton })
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

    monoButton.setToggleState (g.mono, juce::dontSendNotification);
    monoButton.onClick = [this] { processor.patch().global.mono = monoButton.getToggleState(); processor.commitPatch(); };
    addAndMakeVisible (monoButton);

    fillCombo (droneModeBox, droneModeNames(), g.drone.mode);
    droneModeBox.onChange = [this]
    {
        processor.patch().global.drone.mode = droneModeBox.getSelectedId() - 1;
        processor.commitPatch();
    };
    addAndMakeVisible (droneModeBox);
    fillCombo (droneDivisionBox, triggerDivisionNames(), g.drone.division);
    droneDivisionBox.onChange = [this]
    {
        processor.patch().global.drone.division = droneDivisionBox.getSelectedId() - 1;
        processor.commitPatch();
    };
    addAndMakeVisible (droneDivisionBox);
    droneSyncButton.setToggleState (g.drone.sync, juce::dontSendNotification);
    droneSyncButton.onClick = [this]
    {
        processor.patch().global.drone.sync = droneSyncButton.getToggleState();
        processor.commitPatch();
    };
    addAndMakeVisible (droneSyncButton);

    droneLevel = makeGlobal ("Level", 0, 1, g.drone.level, [this] (double v) { processor.patch().global.drone.level = (float) v; });
    droneRate = makeGlobal ("Rate", 0.05, 4, g.drone.rate, [this] (double v) { processor.patch().global.drone.rate = (float) v; });
    droneDrift = makeGlobal ("Drift", 0, 1, g.drone.drift, [this] (double v) { processor.patch().global.drone.drift = (float) v; });
    droneRoot = makeGlobal ("Root", 24, 84, g.drone.root, [this] (double v) { processor.patch().global.drone.root = (int) v; }, 1);
    addAndMakeVisible (meter);

    statusLabel.setFont (monoFont (8.5f));
    statusLabel.setColour (juce::Label::textColourId, colours::muted);
    statusLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (statusLabel);

    setResizable (true, true);
    setConstrainer (new juce::ComponentBoundsConstrainer());
    getConstrainer()->setMinimumSize (1080, 760);
    getConstrainer()->setMaximumSize (2200, 1500);

    int w = 1360, h = 860;
    if (auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        w = juce::jmin (1500, (int) display->userArea.getWidth() - 30);
        h = juce::jmin (940, (int) display->userArea.getHeight() - 70);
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
    setActiveSystem (0);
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

void WvnderAudioProcessorEditor::setActiveSystem (int system)
{
    activeSystem = juce::jlimit (0, kSystems - 1, system);
    panels[0]->setVisible (activeSystem == 0);
    panels[1]->setVisible (activeSystem == 1);
    sysAButton.setToggleState (activeSystem == 0, juce::dontSendNotification);
    sysBButton.setToggleState (activeSystem == 1, juce::dontSendNotification);
    refreshAll();
}

void WvnderAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::bg);

    g.setColour (colours::panel);
    g.fillRoundedRectangle (headerArea.toFloat(), 6.0f);
    g.setColour (colours::line);
    g.drawRoundedRectangle (headerArea.toFloat().reduced (0.5f), 6.0f, 1.0f);

    acna::brand::drawMark (g, juce::Rectangle<int> (headerArea.getX() + 14,
                                                    headerArea.getY() + 6, 22, 22).toFloat(),
                           colours::text, colours::cyan);

    g.setColour (colours::text);
    g.setFont (uiFont (25.0f, true).withExtraKerningFactor (0.14f));
    g.drawText ("WVNDER", headerArea.getX() + 42, headerArea.getY() + 4, 220, 30,
                juce::Justification::centredLeft);

    g.setColour (activeSystem == 0 ? colours::cyan : colours::violet);
    g.setFont (monoFont (8.5f, true).withExtraKerningFactor (0.22f));
    g.drawText ("FIELD INSTRUMENT", headerArea.getX() + 44, headerArea.getY() + 34, 180, 12,
                juce::Justification::centredLeft);

    g.setColour (colours::line);
    g.drawHorizontalLine (headerArea.getBottom() - 1, (float) headerArea.getX() + 8.0f,
                          (float) headerArea.getRight() - 8.0f);

    drawPanelBackground (g, railArea);
    g.setColour (colours::muted);
    g.setFont (monoFont (8.5f, true).withExtraKerningFactor (0.12f));
    g.drawText ("GLOBAL", juce::Rectangle<int> (railArea.getX() + 12, railArea.getY() + 8, railArea.getWidth() - 24, 14),
                juce::Justification::centredLeft);
    g.drawText ("MACROS", juce::Rectangle<int> (railArea.getX() + 12, macro1->getY() - 15, railArea.getWidth() - 24, 14),
                juce::Justification::centredLeft);
    g.drawText ("OUTPUT", juce::Rectangle<int> (railArea.getX() + 12, meter.getY() - 16, railArea.getWidth() - 24, 14),
                juce::Justification::centredLeft);
    g.drawText ("PRESET MIX", juce::Rectangle<int> (railArea.getX() + 12, mixPresetBox.getY() - 16, railArea.getWidth() - 24, 14),
                juce::Justification::centredLeft);
    g.drawText ("DRONE / INTERNAL SEQ", juce::Rectangle<int> (railArea.getX() + 12, droneModeBox.getY() - 15, railArea.getWidth() - 24, 14),
                juce::Justification::centredLeft);

    g.setColour (colours::line);
    g.drawHorizontalLine (keyboardArea.getY() - 4, 10.0f, (float) getWidth() - 10.0f);

    g.setColour (colours::panel);
    g.fillRect (footerArea);
    g.setColour (colours::line);
    g.drawHorizontalLine (footerArea.getY(), 0.0f, (float) getWidth());
    g.setColour (colours::muted);
    g.setFont (monoFont (8.5f).withExtraKerningFactor (0.14f));
    g.drawText ("ACNA Audio  /  WVNDER  /  FIELD + RING", footerArea.reduced (12, 0), juce::Justification::centredLeft);
}

void WvnderAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (10);
    headerArea = area.removeFromTop (58);
    area.removeFromTop (8);
    footerArea = area.removeFromBottom (18);
    area.removeFromBottom (4);
    keyboardArea = area.removeFromBottom (58);
    area.removeFromBottom (8);
    railArea = area.removeFromRight (206);
    area.removeFromRight (8);
    systemsArea = area;

    panels[0]->setBounds (systemsArea);
    panels[1]->setBounds (systemsArea);

    auto h = headerArea.reduced (12, 8);
    h.removeFromLeft (196);
    sysAButton.setBounds (h.removeFromLeft (32).reduced (1, 1));
    sysBButton.setBounds (h.removeFromLeft (32).reduced (1, 1));
    h.removeFromLeft (8);
    prevButton.setBounds (h.removeFromLeft (24));
    presetBox.setBounds (h.removeFromLeft (154).reduced (2, 1));
    nextButton.setBounds (h.removeFromLeft (24));
    h.removeFromLeft (4);
    randomButton.setBounds (h.removeFromLeft (60).reduced (1, 2));
    saveButton.setBounds (h.removeFromLeft (46).reduced (1, 2));
    loadButton.setBounds (h.removeFromLeft (46).reduced (1, 2));
    presetMenuButton.setBounds (h.removeFromLeft (26).reduced (1, 2));
    h.removeFromLeft (6);
    paletteBox.setBounds (h.removeFromLeft (78).reduced (1, 2));
    h.removeFromLeft (6);
    copyAB.setBounds (h.removeFromLeft (36).reduced (1, 2));
    copyBA.setBounds (h.removeFromLeft (36).reduced (1, 2));
    h.removeFromLeft (3);
    abButton.setBounds (h.removeFromLeft (28).reduced (1, 2));
    abCopyButton.setBounds (h.removeFromLeft (42).reduced (1, 2));

    auto right = h.removeFromRight (56);
    panicButton.setBounds (right.reduced (1, 2));
    autoRunButton.setBounds (h.removeFromRight (48).reduced (1, 2));
    droneButton.setBounds (h.removeFromRight (54).reduced (1, 2));

    keyboard.setBounds (keyboardArea.reduced (2, 4));
    keyboard.setKeyWidth (juce::jmax (10.0f, (float) keyboard.getWidth() / 61.0f));
    statusLabel.setBounds (footerArea.reduced (12, 0));

    auto rail = railArea.reduced (10);
    rail.removeFromTop (20);
    auto g1 = rail.removeFromTop (62);
    master->setBounds (g1.removeFromLeft (g1.getWidth() / 2));
    voiceKnob->setBounds (g1.removeFromLeft (g1.getWidth() / 2));
    auto g2 = rail.removeFromTop (62);
    spread->setBounds (g2.removeFromLeft (g2.getWidth() / 2));
    drive->setBounds (g2.removeFromLeft (g2.getWidth() / 2));
    auto g3 = rail.removeFromTop (28);
    monoButton.setBounds (g3.removeFromLeft (86).reduced (2, 3));

    rail.removeFromTop (26);
    auto m = rail.removeFromTop (62);
    macro1->setBounds (m.removeFromLeft (m.getWidth() / 2));
    macro2->setBounds (m.removeFromLeft (m.getWidth() / 2));

    rail.removeFromTop (30);
    meter.setBounds (rail.removeFromTop (14).reduced (0, 3));

    rail.removeFromTop (28);
    auto mix = rail.removeFromTop (26);
    mixPresetBox.setBounds (mix.reduced (1, 1));
    auto mixRow = rail.removeFromTop (58);
    mixAmount->setBounds (mixRow.removeFromLeft (64));
    mixButton.setBounds (mixRow.removeFromLeft (58).reduced (1, 14));
    mixRandomButton.setBounds (mixRow.removeFromLeft (48).reduced (1, 14));

    rail.removeFromTop (22);
    auto droneBar = rail.removeFromTop (22);
    droneModeBox.setBounds (droneBar.removeFromLeft (82).reduced (1, 1));
    droneDivisionBox.setBounds (droneBar.removeFromLeft (58).reduced (1, 1));
    droneSyncButton.setBounds (droneBar.removeFromLeft (46).reduced (1, 1));
    auto droneKnobs = rail.removeFromTop (62);
    droneLevel->setBounds (droneKnobs.removeFromLeft (droneKnobs.getWidth() / 4));
    droneRate->setBounds (droneKnobs.removeFromLeft (droneKnobs.getWidth() / 3));
    droneDrift->setBounds (droneKnobs.removeFromLeft (droneKnobs.getWidth() / 2));
    droneRoot->setBounds (droneKnobs);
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
            case 10: setActiveSystem (0); panels[0]->showPage (0); break;
            case 16: saveShot ("01-field-a"); break;
            case 24: panels[0]->showPage (1); break;
            case 30: saveShot ("02-voice-a"); break;
            case 38: panels[0]->showPage (2); break;
            case 44: saveShot ("03-shape-a"); break;
            case 52: panels[0]->showPage (3); break;
            case 58: saveShot ("04-fractal-a"); break;
            case 66: panels[0]->showPage (4); break;
            case 72: saveShot ("05-motion-a"); break;
            case 80: panels[0]->showPage (5); break;
            case 86: saveShot ("06-mod-a"); break;
            case 94: panels[0]->showPage (6); break;
            case 100: saveShot ("07-space-a"); break;
            case 108: panels[0]->showPage (7); break;
            case 114: saveShot ("08-fx-a"); break;
            case 122: setActiveSystem (1); panels[1]->showPage (0); break;
            case 128: saveShot ("09-field-b"); break;
            case 136:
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
    monoButton.setToggleState (g.mono, juce::dontSendNotification);
    droneButton.setToggleState (g.drone.enabled, juce::dontSendNotification);
    fillCombo (droneModeBox, droneModeNames(), g.drone.mode);
    fillCombo (droneDivisionBox, triggerDivisionNames(), g.drone.division);
    droneSyncButton.setToggleState (g.drone.sync, juce::dontSendNotification);
    droneLevel->setValue (g.drone.level);
    droneRate->setValue (g.drone.rate);
    droneDrift->setValue (g.drone.drift);
    droneRoot->setValue (g.drone.root);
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
        acna::userpaths::presets ("WVNDER")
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
    return acna::userpaths::presets ("WVNDER");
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
        acna::userpaths::presets ("WVNDER"), "*.wvnder");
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
    if (acna::brandtheme::handleThemeKey (key))
    {
        setBrandMode (acna::brandtheme::currentMode);
        lnf.refreshColours();
        repaint();
        return true;
    }

    if (key.getTextCharacter() == 'r' || key.getTextCharacter() == 'R')
    {
        processor.randomise();
        refreshAll();
        return true;
    }
    if (key.getKeyCode() == juce::KeyPress::escapeKey)
    {
        processor.panic();
        refreshAll();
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
