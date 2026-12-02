#include "Model.h"

#include <cmath>

namespace wv
{
namespace
{
ParamDef P (const char* key, const char* label, float def, float min, float max,
            float step = 0.01f, const char* suffix = "")
{
    ParamDef d;
    d.key = key;
    d.label = label;
    d.def = def;
    d.min = min;
    d.max = max;
    d.step = step;
    d.suffix = suffix;
    return d;
}

ParamDef C (const char* key, const char* label, juce::StringArray choices, int def = 0)
{
    ParamDef d;
    d.key = key;
    d.label = label;
    d.isChoice = true;
    d.choices = std::move (choices);
    d.def = (float) def;
    d.min = 0.0f;
    d.max = (float) juce::jmax (1, d.choices.size() - 1);
    d.step = 1.0f;
    return d;
}

MotionDef M (MotionCategory cat, MotionMode mode, const char* name, const char* blurb)
{
    MotionDef d;
    d.category = cat;
    d.mode = mode;
    d.name = name;
    d.blurb = blurb;
    return d;
}

SourceDef S (SourceMode mode, const char* name, const char* blurb)
{
    SourceDef d;
    d.mode = mode;
    d.name = name;
    d.blurb = blurb;
    return d;
}

void setArray (juce::var& v, const std::array<float, kMaxMotionPrm>& a, int n)
{
    juce::Array<juce::var> out;
    for (int i = 0; i < n; ++i) out.add (a[(size_t) i]);
    v = out;
}

std::vector<MotionDef> buildMotionDefs()
{
    std::vector<MotionDef> d;

    auto v = M (MotionCategory::Vector, MotionMode::Gravity, "Gravity",
                "Bodies fall through a shared gravity well; mass and orbit bend the field.");
    v.params = { P ("speed", "Speed", 0.60f, 0.0f, 2.0f), P ("mass", "Mass", 0.50f, 0.0f, 1.0f),
                 P ("pull", "Pull", 0.70f, 0.0f, 2.0f), P ("damp", "Damping", 0.40f, 0.0f, 1.0f),
                 P ("orbit", "Orbit", 0.30f, -1.0f, 1.0f), P ("warp", "Warp", 0.20f, 0.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Vector, MotionMode::Chaos, "Chaos",
           "A strange attractor drives each body; curl and drift smear the trajectory.");
    v.params = { P ("speed", "Speed", 0.70f, 0.0f, 2.0f), P ("chaos", "Chaos", 0.50f, 0.0f, 1.0f),
                 P ("spread", "Spread", 0.60f, 0.0f, 1.0f), P ("curl", "Curl", 0.40f, 0.0f, 1.0f),
                 P ("damp", "Damping", 0.30f, 0.0f, 1.0f), P ("drift", "Drift", 0.20f, 0.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Vector, MotionMode::Flock, "Flock",
           "Boids cohere, align and separate; vision radius sets the local neighbourhood.");
    v.params = { P ("speed", "Speed", 0.65f, 0.0f, 2.0f), P ("cohesion", "Cohesion", 0.50f, 0.0f, 1.0f),
                 P ("separation", "Separation", 0.45f, 0.0f, 1.0f), P ("alignment", "Alignment", 0.50f, 0.0f, 1.0f),
                 P ("vision", "Vision", 0.40f, 0.05f, 1.0f), P ("jitter", "Jitter", 0.20f, 0.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Vector, MotionMode::Swarm, "Swarm",
           "A noisy swarm orbits an attractor with inertia; pulses flash through the cloud.");
    v.params = { P ("speed", "Speed", 0.60f, 0.0f, 2.0f), P ("attract", "Attract", 0.50f, 0.0f, 1.0f),
                 P ("noise", "Noise", 0.50f, 0.0f, 1.0f), P ("spread", "Spread", 0.50f, 0.0f, 1.0f),
                 P ("inertia", "Inertia", 0.40f, 0.0f, 1.0f), P ("pulse", "Pulse", 0.30f, 0.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Vector, MotionMode::Janus, "Janus",
           "Two opposed attractors pull each body; crossing the seam flips its polarity.");
    v.params = { P ("speed", "Speed", 0.60f, 0.0f, 2.0f), P ("duality", "Duality", 0.50f, 0.0f, 1.0f),
                 P ("pull", "Pull", 0.60f, 0.0f, 2.0f), P ("switchRate", "Switch", 0.40f, 0.0f, 2.0f),
                 P ("twist", "Twist", 0.30f, -1.0f, 1.0f), P ("damp", "Damping", 0.40f, 0.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Vector, MotionMode::Field, "Field",
           "Bodies ride a swirling flow field; scale and turbulence shape the current.");
    v.params = { P ("speed", "Speed", 0.55f, 0.0f, 2.0f), P ("scale", "Scale", 0.50f, 0.05f, 1.0f),
                 P ("swirl", "Swirl", 0.50f, -1.0f, 1.0f), P ("turbulence", "Turbulence", 0.35f, 0.0f, 1.0f),
                 P ("drift", "Drift", 0.30f, 0.0f, 1.0f), P ("damp", "Damping", 0.20f, 0.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Cell, MotionMode::Rules, "Rules",
           "A life-like automaton; survival and birth rules mutate a grid of living cells.");
    v.params = { P ("rate", "Rate", 0.50f, 0.02f, 2.0f), P ("survival", "Survive", 0.40f, 0.0f, 1.0f),
                 P ("birth", "Birth", 0.50f, 0.0f, 1.0f), P ("mutation", "Mutation", 0.25f, 0.0f, 1.0f),
                 P ("density", "Density", 0.50f, 0.0f, 1.0f), P ("blur", "Blur", 0.20f, 0.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Cell, MotionMode::Fractals, "Fractals",
           "A Julia/Mandelbrot escape-time field scrolls and warps beneath the listeners.");
    v.params = { P ("rate", "Rate", 0.35f, 0.0f, 2.0f), P ("zoom", "Zoom", 0.50f, 0.0f, 1.0f),
                 P ("julia", "Julia", 0.50f, 0.0f, 1.0f), P ("warp", "Warp", 0.40f, 0.0f, 1.0f),
                 P ("detail", "Detail", 0.60f, 0.1f, 1.0f), P ("drift", "Drift", 0.25f, 0.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Cell, MotionMode::Fluid, "Fluid",
           "A damped fluid solver advects density; viscosity and vorticity fold the flow.");
    v.params = { P ("speed", "Speed", 0.50f, 0.0f, 2.0f), P ("viscosity", "Viscosity", 0.40f, 0.0f, 1.0f),
                 P ("diffusion", "Diffusion", 0.50f, 0.0f, 1.0f), P ("force", "Force", 0.50f, 0.0f, 1.0f),
                 P ("vorticity", "Vorticity", 0.30f, 0.0f, 1.0f), P ("damp", "Damping", 0.30f, 0.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Cell, MotionMode::Ripple, "Ripple",
           "Wave emitters interfere across a membrane; listeners read the moving peaks.");
    v.params = { P ("speed", "Speed", 0.50f, 0.0f, 2.0f), P ("freq", "Frequency", 0.50f, 0.05f, 1.0f),
                 P ("damping", "Damping", 0.30f, 0.0f, 1.0f), P ("sources", "Sources", 0.50f, 1.0f, 6.0f, 1.0f),
                 P ("interference", "Interference", 0.40f, 0.0f, 1.0f), P ("spread", "Spread", 0.50f, 0.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Cell, MotionMode::Texture, "Texture",
           "Layered value noise forms a slowly evolving grain field.");
    v.params = { P ("rate", "Rate", 0.40f, 0.0f, 2.0f), P ("scale", "Scale", 0.50f, 0.05f, 1.0f),
                 P ("contrast", "Contrast", 0.50f, 0.0f, 1.0f), P ("evolve", "Evolve", 0.40f, 0.0f, 1.0f),
                 P ("octaves", "Octaves", 0.50f, 0.0f, 1.0f), P ("warp", "Warp", 0.30f, 0.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Cell, MotionMode::Video, "Video",
           "A synthetic video raster: scanlines, chroma shift and feedback generate motion.");
    v.params = { P ("rate", "Rate", 0.50f, 0.0f, 2.0f), P ("scan", "Scan", 0.50f, 0.0f, 1.0f),
                 P ("shift", "Shift", 0.40f, 0.0f, 1.0f), P ("noise", "Noise", 0.30f, 0.0f, 1.0f),
                 P ("chroma", "Chroma", 0.40f, 0.0f, 1.0f), P ("feedback", "Feedback", 0.30f, 0.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Network, MotionMode::Neural, "Neural",
           "A spiking network; activation spreads through weighted synapses and decays.");
    v.params = { P ("rate", "Rate", 0.50f, 0.05f, 2.0f), P ("threshold", "Threshold", 0.50f, 0.0f, 1.0f),
                 P ("decay", "Decay", 0.40f, 0.0f, 1.0f), P ("connections", "Connect", 0.50f, 0.0f, 1.0f),
                 P ("input", "Input", 0.40f, 0.0f, 1.0f), P ("noise", "Noise", 0.20f, 0.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Network, MotionMode::Circuit, "Circuit",
           "An analogue circuit of capacitors and resistors rings with coupled feedback.");
    v.params = { P ("rate", "Rate", 0.50f, 0.05f, 2.0f), P ("resistance", "Resist", 0.40f, 0.0f, 1.0f),
                 P ("capacitance", "Capacitance", 0.50f, 0.0f, 1.0f), P ("drive", "Drive", 0.50f, 0.0f, 1.0f),
                 P ("coupling", "Coupling", 0.40f, 0.0f, 1.0f), P ("chaos", "Chaos", 0.30f, 0.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Network, MotionMode::Pulse, "Pulse",
           "Pulses travel a node chain; spacing, decay and jitter set the rhythm.");
    v.params = { P ("rate", "Rate", 0.60f, 0.05f, 2.0f), P ("length", "Length", 0.40f, 0.0f, 1.0f),
                 P ("spacing", "Spacing", 0.50f, 0.0f, 1.0f), P ("decay", "Decay", 0.40f, 0.0f, 1.0f),
                 P ("feedback", "Feedback", 0.40f, 0.0f, 1.0f), P ("jitter", "Jitter", 0.20f, 0.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Network, MotionMode::Tension, "Tension",
           "A spring chain is plucked and settles; stiffness and coupling feed back.");
    v.params = { P ("rate", "Rate", 0.50f, 0.05f, 2.0f), P ("stiffness", "Stiffness", 0.50f, 0.0f, 1.0f),
                 P ("damping", "Damping", 0.40f, 0.0f, 1.0f), P ("gravity", "Gravity", 0.50f, -1.0f, 1.0f),
                 P ("coupling", "Coupling", 0.40f, 0.0f, 1.0f), P ("chaos", "Chaos", 0.20f, 0.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Network, MotionMode::Markov, "Markov",
           "A Markov chain walks states; memory and bias shape the transition table.");
    v.params = { P ("rate", "Rate", 0.50f, 0.05f, 2.0f), P ("memory", "Memory", 0.50f, 0.0f, 1.0f),
                 P ("jump", "Jump", 0.40f, 0.0f, 1.0f), P ("bias", "Bias", 0.50f, -1.0f, 1.0f),
                 P ("smoothing", "Smooth", 0.30f, 0.0f, 1.0f), P ("states", "States", 0.50f, 2.0f, 12.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Nature, MotionMode::Branch, "Branch",
           "A recursive tree grows; angle, branching and gravity shape the canopy.");
    v.params = { P ("growth", "Growth", 0.50f, 0.0f, 2.0f), P ("angle", "Angle", 0.50f, 0.0f, 1.0f),
                 P ("branch", "Branch", 0.50f, 0.0f, 1.0f), P ("decay", "Decay", 0.40f, 0.0f, 1.0f),
                 P ("gravity", "Gravity", 0.30f, -1.0f, 1.0f), P ("noise", "Noise", 0.20f, 0.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Nature, MotionMode::Forest, "Forest",
           "Competing growth fills a nutrient field; light and competition prune the stand.");
    v.params = { P ("growth", "Growth", 0.50f, 0.0f, 2.0f), P ("competition", "Competition", 0.50f, 0.0f, 1.0f),
                 P ("seed", "Seed", 0.40f, 0.0f, 1.0f), P ("light", "Light", 0.50f, 0.0f, 1.0f),
                 P ("decay", "Decay", 0.30f, 0.0f, 1.0f), P ("spread", "Spread", 0.50f, 0.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Nature, MotionMode::Crystal, "Crystal",
           "Diffusion-limited aggregation grows faceted crystals from seeded nuclei.");
    v.params = { P ("growth", "Growth", 0.50f, 0.0f, 2.0f), P ("symmetry", "Symmetry", 3.0f, 2.0f, 6.0f, 1.0f),
                 P ("temperature", "Temperature", 0.40f, 0.0f, 1.0f), P ("seed", "Seed", 0.30f, 0.0f, 1.0f),
                 P ("facets", "Facets", 0.50f, 0.0f, 1.0f), P ("decay", "Decay", 0.20f, 0.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Nature, MotionMode::Mycelium, "Mycelium",
           "A mycelial network grows toward nutrients and pulses signals through its links.");
    v.params = { P ("growth", "Growth", 0.50f, 0.0f, 2.0f), P ("branch", "Branch", 0.50f, 0.0f, 1.0f),
                 P ("chemotaxis", "Chemotaxis", 0.40f, 0.0f, 1.0f), P ("decay", "Decay", 0.30f, 0.0f, 1.0f),
                 P ("density", "Density", 0.50f, 0.0f, 1.0f), P ("noise", "Noise", 0.20f, 0.0f, 1.0f) };
    d.push_back (v);

    v = M (MotionCategory::Nature, MotionMode::Erosion, "Erosion",
           "Rain erodes a heightfield; hardness, flow and deposition sculpt the terrain.");
    v.params = { P ("rate", "Rate", 0.50f, 0.0f, 2.0f), P ("rain", "Rain", 0.50f, 0.0f, 1.0f),
                 P ("hardness", "Hardness", 0.50f, 0.0f, 1.0f), P ("flow", "Flow", 0.50f, 0.0f, 1.0f),
                 P ("evaporation", "Evaporate", 0.30f, 0.0f, 1.0f), P ("deposition", "Deposit", 0.40f, 0.0f, 1.0f) };
    d.push_back (v);

    return d;
}

std::vector<SourceDef> buildSourceDefs()
{
    std::vector<SourceDef> d;

    auto s = S (SourceMode::Tone, "Tone",
                "Morphing oscillators with FM, symmetry, ensemble, wavefolding and feedback.");
    s.algorithms = { "Morph", "Stack", "Sync" };
    s.params = { P ("morph", "Morph", 0.35f, 0.0f, 1.0f), P ("fm", "FM", 0.10f, 0.0f, 1.0f),
                 P ("symmetry", "Symmetry", 0.50f, 0.0f, 1.0f), P ("ensemble", "Ensemble", 0.25f, 0.0f, 1.0f),
                 P ("fold", "Wavefold", 0.15f, 0.0f, 1.0f), P ("feedback", "Feedback", 0.05f, 0.0f, 1.0f),
                 P ("tone", "Tone", 0.62f, 0.0f, 1.0f), P ("res", "Resonance", 0.20f, 0.0f, 1.0f),
                 P ("sub", "Sub", 0.15f, 0.0f, 1.0f), P ("level", "Level", 0.80f, 0.0f, 1.0f) };
    d.push_back (s);

    s = S (SourceMode::Model, "Model",
           "Physical models: modal rings or a plucked string, each with several algorithms.");
    s.algorithms = { "Ring", "String" };
    s.params = { P ("exciter", "Exciter", 0.35f, 0.0f, 1.0f), P ("bright", "Bright", 0.50f, 0.0f, 1.0f),
                 P ("decay", "Decay", 0.50f, 0.0f, 1.0f), P ("material", "Material", 0.50f, 0.0f, 1.0f),
                 P ("nonlinear", "Nonlinear", 0.15f, 0.0f, 1.0f), P ("position", "Position", 0.35f, 0.0f, 1.0f),
                 P ("tone", "Tone", 0.60f, 0.0f, 1.0f), P ("res", "Resonance", 0.40f, 0.0f, 1.0f),
                 P ("drive", "Drive", 0.10f, 0.0f, 1.0f), P ("level", "Level", 0.80f, 0.0f, 1.0f) };
    d.push_back (s);

    s = S (SourceMode::Recoil, "Recoil",
           "A dual feedback oscillator with crossfeedback, saturation and wavefolding.");
    s.algorithms = { "Twin", "Cascade", "Screech" };
    s.params = { P ("charge", "Charge", 0.40f, 0.0f, 1.0f), P ("feedback", "Feedback", 0.55f, 0.0f, 1.0f),
                 P ("cross", "Cross", 0.35f, 0.0f, 1.0f), P ("nonlinear", "Nonlinear", 0.45f, 0.0f, 1.0f),
                 P ("tone", "Tone", 0.50f, 0.0f, 1.0f), P ("fold", "Wavefold", 0.30f, 0.0f, 1.0f),
                 P ("damping", "Damping", 0.40f, 0.0f, 1.0f), P ("spread", "Spread", 0.30f, 0.0f, 1.0f),
                 P ("drive", "Drive", 0.25f, 0.0f, 1.0f), P ("level", "Level", 0.70f, 0.0f, 1.0f) };
    d.push_back (s);

    s = S (SourceMode::Mouth, "Mouth",
           "A vocal tract: glottal source through formant filters with growl and breath.");
    s.algorithms = { "Vowel", "Whisper", "Throat" };
    s.params = { P ("vowel", "Vowel", 0.35f, 0.0f, 1.0f), P ("glottis", "Glottis", 0.50f, 0.0f, 1.0f),
                 P ("breath", "Breath", 0.15f, 0.0f, 1.0f), P ("formant", "Formant", 0.50f, 0.0f, 1.0f),
                 P ("growl", "Growl", 0.10f, 0.0f, 1.0f), P ("tongue", "Tongue", 0.50f, -1.0f, 1.0f),
                 P ("throat", "Throat", 0.50f, 0.0f, 1.0f), P ("vibrato", "Vibrato", 0.15f, 0.0f, 1.0f),
                 P ("noise", "Noise", 0.10f, 0.0f, 1.0f), P ("level", "Level", 0.80f, 0.0f, 1.0f) };
    d.push_back (s);

    s = S (SourceMode::Sample, "Sample",
           "A built-in sample bank with classic, granular and scrub playback and a filter.");
    s.algorithms = { "Classic", "Granular", "Scrub" };
    s.params = { P ("slot", "Slot", 0.0f, 0.0f, 3.0f, 1.0f), P ("start", "Start", 0.0f, 0.0f, 1.0f),
                 P ("length", "Length", 1.0f, 0.02f, 1.0f), P ("speed", "Speed", 0.5f, -2.0f, 2.0f),
                 P ("grain", "Grain", 0.35f, 0.0f, 1.0f), P ("size", "Grain Size", 0.25f, 0.01f, 0.5f),
                 P ("spray", "Spray", 0.20f, 0.0f, 1.0f), P ("tone", "Tone", 0.65f, 0.0f, 1.0f),
                 P ("res", "Resonance", 0.15f, 0.0f, 1.0f), P ("level", "Level", 0.80f, 0.0f, 1.0f) };
    d.push_back (s);

    s = S (SourceMode::Fractal, "Fractal",
           "Two fractal planes per voice; orbit algorithms become the oscillator.");
    s.algorithms = { "Dual" };
    s.params = {};
    d.push_back (s);

    return d;
}

const std::array<juce::uint32, 5> kPresetSeed { 1u, 7u, 13u, 29u, 41u };

struct ScaleDef { const char* name; std::vector<int> steps; };

const std::vector<ScaleDef>& scaleTable()
{
    static const std::vector<ScaleDef> table {
        { "Chromatic",       { 0,1,2,3,4,5,6,7,8,9,10,11 } },
        { "Major",           { 0,2,4,5,7,9,11 } },
        { "Natural Minor",   { 0,2,3,5,7,8,10 } },
        { "Harmonic Minor",  { 0,2,3,5,7,8,11 } },
        { "Melodic Minor",   { 0,2,3,5,7,9,11 } },
        { "Dorian",          { 0,2,3,5,7,9,10 } },
        { "Phrygian",        { 0,1,3,5,7,8,10 } },
        { "Lydian",          { 0,2,4,6,7,9,11 } },
        { "Mixolydian",      { 0,2,4,5,7,9,10 } },
        { "Locrian",         { 0,1,3,5,6,8,10 } },
        { "Pentatonic Maj",  { 0,2,4,7,9 } },
        { "Pentatonic Min",  { 0,3,5,7,10 } },
        { "Blues",           { 0,3,5,6,7,10 } },
        { "Whole Tone",      { 0,2,4,6,8,10 } },
        { "Hirajoshi",       { 0,2,3,7,8 } },
        { "Pelog",           { 0,1,3,7,8 } },
        { "Arabian",         { 0,2,4,5,6,8,10 } },
        { "Hungarian Minor", { 0,2,3,6,7,8,11 } },
        { "Prometheus",      { 0,2,4,6,9,10 } },
        { "Just Major",      { 0,2,4,5,7,9,11 } }
    };
    return table;
}

float getNum (const juce::var& o, const char* key, float def)
{
    if (auto* obj = o.getDynamicObject())
        if (obj->hasProperty (key)) return (float) obj->getProperty (key);
    return def;
}

int getInt (const juce::var& o, const char* key, int def) { return (int) getNum (o, key, (float) def); }
bool getBool (const juce::var& o, const char* key, bool def) { return (bool) (int) getNum (o, key, def ? 1.0f : 0.0f); }
juce::String getStr (const juce::var& o, const char* key, const juce::String& def)
{
    if (auto* obj = o.getDynamicObject())
        if (obj->hasProperty (key)) return obj->getProperty (key).toString();
    return def;
}

void readArr (const juce::var& o, const char* key, float* dst, int n)
{
    if (auto* arr = o.getProperty (key, {}).getArray())
        for (int i = 0; i < juce::jmin (n, arr->size()); ++i)
            dst[i] = (float) arr->getUnchecked (i);
}

juce::var writeArr (const float* src, int n)
{
    juce::Array<juce::var> a;
    for (int i = 0; i < n; ++i) a.add (src[i]);
    return a;
}
} // namespace

/* ================= defs ================= */

const std::vector<MotionDef>& motionDefs()
{
    static const auto defs = buildMotionDefs();
    return defs;
}

const MotionDef& motionDef (MotionMode mode)
{
    return motionDefs()[(size_t) juce::jlimit (0, (int) motionDefs().size() - 1, (int) mode)];
}

int motionModeIndex (MotionMode mode) { return (int) mode; }
MotionMode motionModeFromIndex (int index)
{
    return (MotionMode) juce::jlimit (0, kNumMotionModes - 1, index);
}

juce::StringArray motionCategoryNames()
{
    return { "Vector", "Cell", "Network", "Nature" };
}

juce::StringArray motionNamesForCategory (int category)
{
    juce::StringArray out;
    for (const auto& d : motionDefs())
        if ((int) d.category == category)
            out.add (d.name);
    return out;
}

const std::vector<SourceDef>& sourceDefs()
{
    static const auto defs = buildSourceDefs();
    return defs;
}

const SourceDef& sourceDef (int index)
{
    return sourceDefs()[(size_t) juce::jlimit (0, (int) sourceDefs().size() - 1, index)];
}

juce::StringArray sourceNames()
{
    juce::StringArray out;
    for (const auto& d : sourceDefs()) out.add (d.name);
    return out;
}

/* ================= system helpers ================= */

void SystemParams::applyMotionDefaults()
{
    motion.fill (0.0f);
    const auto& def = motionDef ((MotionMode) mode);
    for (size_t i = 0; i < def.params.size() && i < (size_t) kMaxMotionPrm; ++i)
        motion[i] = def.params[i].def;
    category = (int) def.category;
}

void SystemParams::applySourceDefaults()
{
    source.fill (0.0f);
    const auto& def = sourceDef (sourceMode);
    for (size_t i = 0; i < def.params.size() && i < (size_t) kMaxSourcePrm; ++i)
        source[i] = def.params[i].def;
    if (sourceMode == (int) SourceMode::Fractal)
        fractal = FractalParams();
}

void SystemParams::setMode (int newMode)
{
    mode = juce::jlimit (0, kNumMotionModes - 1, newMode);
    applyMotionDefaults();
}

void SystemParams::setSource (int newSource)
{
    sourceMode = juce::jlimit (0, (int) sourceDefs().size() - 1, newSource);
    sourceAlgo = 0;
    applySourceDefaults();
}

/* ================= scales ================= */

juce::StringArray scaleNames()
{
    juce::StringArray out;
    for (const auto& s : scaleTable()) out.add (s.name);
    return out;
}

int scalePitch (int scaleId, int degree)
{
    const auto& table = scaleTable();
    const auto& s = table[(size_t) juce::jlimit (0, (int) table.size() - 1, scaleId)];
    const int n = (int) s.steps.size();
    const int oct = (int) std::floor ((double) degree / (double) n);
    const int idx = ((degree % n) + n) % n;
    return s.steps[(size_t) idx] + 12 * oct;
}

int quantiseNote (int note, int root, int scaleId)
{
    static thread_local int cachedScale = -1;
    static thread_local std::array<bool, 12> mask {};
    if (cachedScale != scaleId)
    {
        mask.fill (false);
        for (int i = 0; i < 12; ++i) mask[(size_t) i] = true;
        const auto& table = scaleTable();
        const auto& s = table[(size_t) juce::jlimit (0, (int) table.size() - 1, scaleId)];
        for (int st : s.steps) mask[(size_t) (((st % 12) + 12) % 12)] = true;
        cachedScale = scaleId;
    }

    const int pc = ((note - root) % 12 + 12) % 12;
    for (int d = 0; d <= 6; ++d)
    {
        if (mask[(size_t) (((pc + d) % 12 + 12) % 12)]) return note + d;
        if (mask[(size_t) (((pc - d) % 12 + 12) % 12)]) return note - d;
    }
    return note;
}

float motionToNote (float value, const SystemParams& sys)
{
    value = juce::jlimit (0.0f, 1.0f, value);
    const float lo = (float) ((sys.octave + 1) * 12);
    const float span = juce::jmax (0.25f, sys.pitchRange) * 12.0f;
    float note = lo + value * span + 6.0f;
    if (sys.quantize)
        note = (float) quantiseNote ((int) std::round (note), sys.root, sys.scale);
    return juce::jlimit (0.0f, 127.0f, note);
}

juce::String noteName (int midiNote)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int n = juce::jlimit (0, 127, midiNote);
    return juce::String (names[n % 12]) + juce::String (n / 12 - 1);
}

juce::StringArray triggerDivisionNames()
{
    return { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "FREE" };
}

juce::StringArray triggerDirectionNames()
{
    return { "OUT", "IN", "BOTH" };
}

juce::StringArray spaceModeNames()
{
    return { "ROOM", "PLATE", "RESONATOR", "DRIFT" };
}

juce::StringArray fractalMapNames()
{
    return { "MANDELBROT", "BURNING SHIP", "SHIP SINE", "TRICORN", "CELTIC",
             "PHOENIX", "IKEDA", "HENON", "TINKERBELL", "STANDARD",
             "GINGERBREAD", "DUFFING", "CLIFFORD", "LOZI" };
}

juce::StringArray fractalTrajectoryNames()
{
    return { "FREE", "LOOP", "FOLD", "BOUNCE", "BURST", "FREEZE",
             "GRAIN", "SYNC", "REVERSE", "FEEDBACK" };
}

juce::StringArray fractalEscapeNames()
{
    return { "SILENCE", "RESET", "FOLD", "WRAP" };
}

juce::StringArray droneModeNames()
{
    return { "HOLD", "STEP", "DRIFT", "ORBIT" };
}

namespace fractal
{
int mapCount() { return 14; }

void step (int map, double& x, double& y, double cx, double cy, double phase)
{
    const double xx = x, yy = y;
    double nx = xx, ny = yy;

    switch (juce::jlimit (0, 13, map))
    {
        case 0: /* Mandelbrot */
            nx = xx * xx - yy * yy + cx;
            ny = 2.0 * xx * yy + cy;
            break;
        case 1: /* Burning Ship */
            nx = xx * xx - yy * yy + cx;
            ny = 2.0 * std::abs (xx * yy) + cy;
            break;
        case 2: /* Ship Sine */
            nx = xx * xx - yy * yy + cx;
            ny = 2.0 * std::abs (xx * yy) + std::sin (cy * 3.0 + phase) * 0.18;
            break;
        case 3: /* Tricorn */
            nx = xx * xx - yy * yy + cx;
            ny = -2.0 * xx * yy + cy;
            break;
        case 4: /* Celtic */
            nx = std::abs (xx * xx - yy * yy) + cx;
            ny = 2.0 * xx * yy + cy;
            break;
        case 5: /* Phoenix */
            nx = xx * xx - yy * yy + cx + 0.22 * yy;
            ny = 2.0 * xx * yy + cy - 0.18 * xx;
            break;
        case 6: /* Ikeda */
        {
            const double t = 0.4 - 6.0 / (1.0 + xx * xx + yy * yy);
            nx = 1.0 + 0.9 * (xx * std::cos (t) - yy * std::sin (t)) + cx * 0.05;
            ny = 0.9 * (xx * std::sin (t) + yy * std::cos (t)) + cy * 0.05;
            break;
        }
        case 7: /* Henon */
            nx = 1.0 - 1.4 * xx * xx + yy + cx * 0.08;
            ny = 0.3 * xx + cy * 0.08;
            break;
        case 8: /* Tinkerbell */
            nx = xx * xx - yy * yy + 0.9 * xx - 0.6 * yy + cx * 0.08;
            ny = 2.0 * xx * yy + 2.0 * xx + 0.5 * yy + cy * 0.08;
            break;
        case 9: /* Standard / Chirikov */
            nx = xx + yy - (xx * xx * xx) / 3.0 + cx * 0.06;
            ny = -xx + cy * 0.06;
            break;
        case 10: /* Gingerbreadman */
            nx = 1.0 - yy + std::abs (xx) + cx * 0.05;
            ny = xx + cy * 0.05;
            break;
        case 11: /* Duffing */
            nx = yy;
            ny = -0.18 * yy + xx - xx * xx * xx + 0.28 * std::cos (phase) + cx * 0.06;
            break;
        case 12: /* Clifford */
            nx = std::sin (-1.4 * yy) + 0.72 * std::cos (-1.4 * xx) + cx * 0.04;
            ny = std::sin (1.6 * xx) + 0.60 * std::cos (1.6 * yy) + cy * 0.04;
            break;
        case 13: /* Lozi */
        default:
            nx = 1.0 - 1.7 * std::abs (xx) + yy + cx * 0.05;
            ny = 0.5 * xx + cy * 0.05;
            break;
    }

    if (! std::isfinite (nx) || ! std::isfinite (ny))
    {
        nx = cx;
        ny = cy;
    }
    x = juce::jlimit (-8.0, 8.0, nx);
    y = juce::jlimit (-8.0, 8.0, ny);
}
} // namespace fractal

/* ================= defaults / presets ================= */

Patch defaultPatch()
{
    Patch p;
    p.name = "Init";
    p.seed = (juce::uint32) juce::Time::getMillisecondCounter();

    p.systems[0].name = "SYSTEM A";
    p.systems[0].enabled = true;
    p.systems[0].mode = (int) MotionMode::Gravity;
    p.systems[0].applyMotionDefaults();
    p.systems[0].sourceMode = (int) SourceMode::Tone;
    p.systems[0].applySourceDefaults();
    p.systems[0].bodies = 18;
    p.systems[0].listeners = 4;
    p.systems[0].gain = 0.72f;
    p.systems[0].pan = -0.18f;
    p.systems[0].mod[0] = { (int) ModSource::Lfo1, (int) ModDest::Cutoff, 0.25f };
    p.systems[0].mod[1] = { (int) ModSource::Env1, (int) ModDest::Pitch, 0.05f };
    p.systems[0].mod[2] = { (int) ModSource::Velocity, (int) ModDest::Gain, 0.35f };
    p.systems[0].field.links[0] = { (int) ModDest::Cutoff, 0.30f };
    p.systems[0].field.links[1] = { (int) ModDest::Pan, 0.26f };
    p.systems[0].field.links[2] = { (int) ModDest::Wavefold, 0.10f };

    p.systems[1].name = "SYSTEM B";
    p.systems[1].enabled = false;
    p.systems[1].mode = (int) MotionMode::Rules;
    p.systems[1].applyMotionDefaults();
    p.systems[1].sourceMode = (int) SourceMode::Model;
    p.systems[1].sourceAlgo = 1;
    p.systems[1].applySourceDefaults();
    p.systems[1].bodies = 14;
    p.systems[1].listeners = 6;
    p.systems[1].gain = 0.55f;
    p.systems[1].pan = 0.22f;
    p.systems[1].ampEnv.attack = 0.02f;
    p.systems[1].ampEnv.decay = 0.5f;
    p.systems[1].ampEnv.sustain = 0.5f;
    p.systems[1].ampEnv.release = 0.8f;
    p.systems[1].mod[0] = { (int) ModSource::Lfo2, (int) ModDest::Pan, 0.3f };
    p.systems[1].mod[1] = { (int) ModSource::Macro2, (int) ModDest::Cutoff, 0.4f };
    p.systems[1].field.links[0] = { (int) ModDest::Resonance, 0.28f };
    p.systems[1].field.links[1] = { (int) ModDest::Pan, 0.22f };

    p.systems[0].field.nodes = 3;
    p.systems[0].field.spread = 0.34f;
    p.systems[1].field.nodes = 3;
    p.systems[1].field.spread = 0.30f;

    return p;
}

Patch factoryPreset (int index)
{
    Patch p = defaultPatch();
    p.seed = kPresetSeed[(size_t) juce::jlimit (0, 4, index)] * (juce::uint32) (index + 3);
    auto& a = p.systems[0];
    auto& b = p.systems[1];

    switch (index)
    {
        case 0:
            p.name = "Immanent Bloom";
            a.mode = (int) MotionMode::Branch; a.applyMotionDefaults();
            a.sourceMode = (int) SourceMode::Tone; a.applySourceDefaults();
            a.source[0] = 0.22f; a.source[3] = 0.45f;
            a.scale = 1; a.octave = 3; a.pitchRange = 3.0f;
            a.emitRate = 2.5f; a.emitProbability = 0.7f;
            a.ampEnv.release = 1.4f;
            a.mod[0] = { (int) ModSource::Lfo1, (int) ModDest::Cutoff, 0.35f };
            a.mod[1] = { (int) ModSource::Env1, (int) ModDest::Wavefold, 0.2f };
            b.enabled = true; b.mode = (int) MotionMode::Crystal; b.applyMotionDefaults();
            b.sourceMode = (int) SourceMode::Model; b.sourceAlgo = 1; b.applySourceDefaults();
            b.scale = 1; b.octave = 4; b.gain = 0.4f; b.pan = 0.3f;
            b.emitRate = 1.2f;
            p.global.reverbMix = 0.42f; p.global.reverbSize = 0.8f;
            break;

        case 1:
            p.name = "Drifting Cells";
            a.mode = (int) MotionMode::Fluid; a.applyMotionDefaults();
            a.sourceMode = (int) SourceMode::Sample; a.sourceAlgo = 1; a.applySourceDefaults();
            a.scale = 2; a.octave = 3; a.pitchRange = 2.5f;
            a.ampEnv.attack = 0.4f; a.ampEnv.release = 2.2f;
            a.emitRate = 0.9f; a.emitProbability = 0.6f;
            a.mod[0] = { (int) ModSource::Lfo1, (int) ModDest::SamplePos, 0.4f };
            a.mod[1] = { (int) ModSource::Lfo2, (int) ModDest::Pan, 0.4f };
            b.enabled = true; b.mode = (int) MotionMode::Ripple; b.applyMotionDefaults();
            b.sourceMode = (int) SourceMode::Mouth; b.sourceAlgo = 1; b.applySourceDefaults();
            b.scale = 2; b.octave = 4; b.gain = 0.35f; b.emitRate = 0.7f;
            p.global.delayMix = 0.3f; p.global.reverbMix = 0.5f;
            break;

        case 2:
            p.name = "Fractured Pulse";
            a.mode = (int) MotionMode::Pulse; a.applyMotionDefaults();
            a.motion[0] = 0.85f; a.motion[3] = 0.2f;
            a.sourceMode = (int) SourceMode::Recoil; a.sourceAlgo = 0; a.applySourceDefaults();
            a.scale = 0; a.octave = 2; a.pitchRange = 3.0f;
            a.emitRate = 6.0f; a.emitProbability = 0.9f;
            a.ampEnv.attack = 0.002f; a.ampEnv.decay = 0.12f; a.ampEnv.sustain = 0.15f; a.ampEnv.release = 0.25f;
            a.mod[0] = { (int) ModSource::Seq, (int) ModDest::Pitch, 0.3f };
            a.mod[1] = { (int) ModSource::Macro1, (int) ModDest::Drive, 0.4f };
            b.enabled = true; b.mode = (int) MotionMode::Circuit; b.applyMotionDefaults();
            b.sourceMode = (int) SourceMode::Recoil; b.sourceAlgo = 2; b.applySourceDefaults();
            b.octave = 2; b.gain = 0.35f; b.emitRate = 4.0f;
            p.global.overdrive = 0.3f; p.global.delayMix = 0.25f;
            break;

        case 3:
            p.name = "Markov Lattice";
            a.mode = (int) MotionMode::Markov; a.applyMotionDefaults();
            a.sourceMode = (int) SourceMode::Model; a.sourceAlgo = 0; a.applySourceDefaults();
            a.scale = 5; a.octave = 4; a.pitchRange = 2.0f;
            a.emitRate = 3.5f;
            a.mod[0] = { (int) ModSource::Seq, (int) ModDest::Cutoff, 0.4f };
            b.enabled = true; b.mode = (int) MotionMode::Neural; b.applyMotionDefaults();
            b.sourceMode = (int) SourceMode::Tone; b.applySourceDefaults();
            b.scale = 5; b.octave = 5; b.gain = 0.3f; b.emitRate = 2.0f;
            p.global.reverbMix = 0.35f;
            break;

        case 4:
            p.name = "Recursive Bloom";
            a.mode = (int) MotionMode::Fractals; a.applyMotionDefaults();
            a.sourceMode = (int) SourceMode::Fractal; a.applySourceDefaults();
            a.fractal.mapA = 0;
            a.fractal.mapB = 6;
            a.fractal.x = 0.62f; a.fractal.y = 0.41f;
            a.fractal.x2 = 0.34f; a.fractal.y2 = 0.57f;
            a.fractal.mix = 0.42f; a.fractal.width = 0.68f;
            a.fractal.xfm = 0.22f; a.fractal.xpm = 0.14f;
            a.fractal.algo = { 0.85f, 0.34f, 0.22f, 0.28f, 0.18f, 0.10f };
            a.field.nodes = 4;
            a.field.amount = 0.78f;
            a.field.links[0] = { (int) ModDest::Cutoff, 0.46f };
            a.field.links[1] = { (int) ModDest::Pan, 0.35f };
            a.scale = 3; a.octave = 3; a.pitchRange = 4.0f;
            a.emitRate = 2.0f;
            a.mod[0] = { (int) ModSource::Lfo2, (int) ModDest::Fm, 0.4f };
            a.mod[1] = { (int) ModSource::Macro1, (int) ModDest::Symmetry, 0.5f };
            b.enabled = true; b.mode = (int) MotionMode::Mycelium; b.applyMotionDefaults();
            b.sourceMode = (int) SourceMode::Model; b.sourceAlgo = 1; b.applySourceDefaults();
            b.gain = 0.32f; b.pan = -0.3f; b.emitRate = 1.4f;
            p.global.reverbMix = 0.45f;
            p.global.hive.enabled = true;
            p.global.hive.mix = 0.33f;
            p.global.hive.diffusion = 0.74f;
            p.global.drone.enabled = true;
            p.global.drone.mode = 1;
            p.global.drone.sync = true;
            p.global.drone.division = 0;
            p.global.drone.level = 0.34f;
            p.global.drone.root = 36;
            p.global.drone.drift = 0.42f;
            break;

        case 5:
            p.name = "Breeder";
            a.mode = (int) MotionMode::Rules; a.applyMotionDefaults();
            a.sourceMode = (int) SourceMode::Mouth; a.sourceAlgo = 0; a.applySourceDefaults();
            a.scale = 11; a.octave = 3; a.emitRate = 4.0f;
            a.mod[0] = { (int) ModSource::Spray, (int) ModDest::Formant, 0.5f };
            b.enabled = true; b.mode = (int) MotionMode::Erosion; b.applyMotionDefaults();
            b.sourceMode = (int) SourceMode::Sample; b.sourceAlgo = 2; b.applySourceDefaults();
            b.gain = 0.35f; b.pan = 0.25f; b.emitRate = 2.2f;
            p.global.overdrive = 0.2f; p.global.delayMix = 0.3f;
            break;

        case 6:
            p.name = "Swarm Cathedral";
            a.mode = (int) MotionMode::Swarm; a.applyMotionDefaults();
            a.sourceMode = (int) SourceMode::Mouth; a.sourceAlgo = 2; a.applySourceDefaults();
            a.scale = 4; a.octave = 3; a.pitchRange = 3.0f;
            a.emitRate = 1.5f; a.ampEnv.attack = 0.25f; a.ampEnv.release = 2.5f;
            a.mod[0] = { (int) ModSource::Lfo1, (int) ModDest::Formant, 0.3f };
            b.enabled = true; b.mode = (int) MotionMode::Forest; b.applyMotionDefaults();
            b.sourceMode = (int) SourceMode::Tone; b.applySourceDefaults();
            b.gain = 0.3f; b.emitRate = 1.0f;
            p.global.reverbMix = 0.55f; p.global.reverbSize = 0.9f;
            break;

        case 7:
            p.name = "Copper Field";
            a.mode = (int) MotionMode::Field; a.applyMotionDefaults();
            a.sourceMode = (int) SourceMode::Recoil; a.sourceAlgo = 1; a.applySourceDefaults();
            a.scale = 0; a.octave = 3; a.pitchRange = 2.5f; a.emitRate = 3.0f;
            a.mod[0] = { (int) ModSource::Macro1, (int) ModDest::Drive, 0.5f };
            a.mod[1] = { (int) ModSource::Lfo2, (int) ModDest::Wavefold, 0.3f };
            break;

        default:
            p.name = "Immanence " + juce::String (index + 1);
            a.mode = index % kNumMotionModes;
            a.applyMotionDefaults();
            a.sourceMode = index % 5;
            a.applySourceDefaults();
            b.enabled = true;
            b.mode = (index * 5 + 3) % kNumMotionModes;
            b.applyMotionDefaults();
            b.sourceMode = (index * 3 + 1) % 5;
            b.applySourceDefaults();
            p.global.reverbMix = 0.30f + 0.03f * (float) index;
            break;
    }

    /* A small helper preset set is enough for the factory bank; continue with
       generated variations so the bank always has a usable spread. */
    if (index >= 8)
    {
        juce::Random rng ((juce::int64) (p.seed + 0x51ed270b));
        p.name = "Bank " + juce::String (index + 1);
        randomisePatch (p, rng);
        p.systems[0].enabled = true;
        p.systems[1].enabled = (index % 2) == 0;
    }
    return p;
}

juce::StringArray presetNames()
{
    return { "Immanent Bloom", "Drifting Cells", "Fractured Pulse", "Markov Lattice",
             "Recursive Bloom", "Breeder", "Swarm Cathedral", "Copper Field",
             "Night Orchard", "Glass Current", "Tidal Grammar", "Lunar Weave",
             "Spore Radio", "Iron Garden", "Slow Mutation", "Deep Canopy" };
}

int factoryPresetCount() { return presetNames().size(); }

void randomiseSystem (SystemParams& sys, juce::Random& rng)
{
    sys.mode = rng.nextInt (kNumMotionModes);
    sys.applyMotionDefaults();
    for (int i = 0; i < kMaxMotionPrm; ++i)
        sys.motion[(size_t) i] = juce::jlimit (0.0f, 1.0f, sys.motion[(size_t) i] + rng.nextFloat() * 0.5f - 0.25f);
    sys.bodies = 8 + rng.nextInt (32);
    sys.listeners = 2 + rng.nextInt (10);
    sys.sourceMode = rng.nextInt ((int) sourceDefs().size());
    sys.sourceAlgo = rng.nextInt (3);
    sys.applySourceDefaults();
    for (int i = 0; i < kMaxSourcePrm; ++i)
        sys.source[(size_t) i] = juce::jlimit (0.0f, 1.0f, sys.source[(size_t) i] + rng.nextFloat() * 0.5f - 0.25f);
    sys.scale = rng.nextInt (scaleNames().size());
    sys.root = rng.nextInt (12);
    sys.octave = 2 + rng.nextInt (3);
    sys.pitchRange = 1.0f + rng.nextFloat() * 3.0f;
    sys.gain = 0.4f + rng.nextFloat() * 0.4f;
    sys.pan = rng.nextFloat() * 1.2f - 0.6f;
    sys.ampEnv.attack = 0.005f + rng.nextFloat() * 0.6f;
    sys.ampEnv.decay = 0.08f + rng.nextFloat() * 0.9f;
    sys.ampEnv.sustain = 0.2f + rng.nextFloat() * 0.7f;
    sys.ampEnv.release = 0.1f + rng.nextFloat() * 2.0f;
    sys.emitRate = 0.6f + rng.nextFloat() * 5.0f;
    sys.emitProbability = 0.4f + rng.nextFloat() * 0.55f;
    sys.filter.cutoff = 500.0f + rng.nextFloat() * 9000.0f;
    sys.filter.resonance = rng.nextFloat() * 0.6f;
    for (auto& r : sys.mod)
        r = { rng.nextInt ((int) ModSource::Macro2 + 1), rng.nextInt ((int) ModDest::Ensemble + 1),
              (rng.nextFloat() * 0.7f) - 0.35f };

    sys.field.enabled = rng.nextFloat() > 0.12f;
    sys.field.amount = 0.25f + rng.nextFloat() * 0.65f;
    sys.field.reach = 0.35f + rng.nextFloat() * 0.6f;
    sys.field.observerX = 0.25f + rng.nextFloat() * 0.5f;
    sys.field.observerY = 0.25f + rng.nextFloat() * 0.5f;
    sys.field.nodes = 1 + rng.nextInt (kMaxVoiceNodes);
    sys.field.spread = rng.nextFloat() * 0.8f;
    sys.field.network = rng.nextFloat() * 0.35f;
    sys.field.boundaryMorph = rng.nextFloat();
    sys.field.boundaryScale = 0.35f + rng.nextFloat() * 0.55f;
    sys.field.boundaryWarp = rng.nextFloat() * 0.5f;
    sys.field.links = {};
    const int links = 1 + rng.nextInt (kMaxFieldLinks - 1);
    for (int i = 0; i < links; ++i)
        sys.field.links[(size_t) i] = { 1 + rng.nextInt ((int) ModDest::Ensemble - 1),
                                        0.08f + rng.nextFloat() * 0.45f };

    sys.trigger.enabled = rng.nextFloat() < 0.22f;
    sys.trigger.division = rng.nextInt (triggerDivisionNames().size() - 1);
    sys.trigger.ring = 0.15f + rng.nextFloat() * 0.55f;
    sys.trigger.direction = rng.nextInt (3);
    sys.trigger.probability = 0.5f + rng.nextFloat() * 0.5f;
    sys.trigger.length = 0.12f + rng.nextFloat() * 0.6f;

    sys.fractal.mapA = rng.nextInt (fractal::mapCount());
    sys.fractal.mapB = rng.nextInt (fractal::mapCount());
    sys.fractal.trajectory = rng.nextInt (fractalTrajectoryNames().size());
    sys.fractal.escape = rng.nextInt (fractalEscapeNames().size());
    sys.fractal.x = 0.15f + rng.nextFloat() * 0.7f;
    sys.fractal.y = 0.15f + rng.nextFloat() * 0.7f;
    sys.fractal.x2 = 0.15f + rng.nextFloat() * 0.7f;
    sys.fractal.y2 = 0.15f + rng.nextFloat() * 0.7f;
    sys.fractal.mix = rng.nextFloat();
    sys.fractal.width = rng.nextFloat();
    sys.fractal.speed = 0.15f + rng.nextFloat() * 0.7f;
    sys.fractal.xfm = rng.nextFloat() * 0.5f;
    sys.fractal.xpm = rng.nextFloat() * 0.4f;
    sys.fractal.feedback = rng.nextFloat() * 0.3f;
    sys.fractal.orbitToFilter = rng.nextFloat() * 0.7f;
    for (auto& a : sys.fractal.algo) a = rng.nextFloat();
}

void randomisePatch (Patch& p, juce::Random& rng)
{
    p.seed = (juce::uint32) rng.nextInt();
    randomiseSystem (p.systems[0], rng);
    randomiseSystem (p.systems[1], rng);
    p.systems[0].enabled = true;
    p.systems[1].enabled = rng.nextFloat() > 0.35f;
    p.global.reverbMix = rng.nextFloat() * 0.6f;
    p.global.delayMix = rng.nextFloat() * 0.35f;
    p.global.overdrive = rng.nextFloat() * 0.4f;
    p.global.macro1 = rng.nextFloat();
    p.global.macro2 = rng.nextFloat();
    p.global.space.enabled = rng.nextFloat() > 0.25f;
    p.global.space.mode = rng.nextInt (4);
    p.global.space.mix = rng.nextFloat() * 0.4f;
    p.global.space.size = 0.25f + rng.nextFloat() * 0.75f;
    p.global.space.feedback = 0.2f + rng.nextFloat() * 0.65f;
    p.global.space.tone = rng.nextFloat();
    p.global.space.drift = rng.nextFloat() * 0.7f;

    p.global.hive.enabled = rng.nextFloat() > 0.2f;
    p.global.hive.mix = rng.nextFloat() * 0.45f;
    p.global.hive.time = 0.15f + rng.nextFloat() * 0.75f;
    p.global.hive.feedback = 0.2f + rng.nextFloat() * 0.6f;
    p.global.hive.lowCut = rng.nextFloat() * 0.3f;
    p.global.hive.highCut = 0.55f + rng.nextFloat() * 0.45f;
    p.global.hive.diffusion = 0.3f + rng.nextFloat() * 0.65f;
    p.global.hive.size = 0.3f + rng.nextFloat() * 0.7f;
    p.global.hive.width = rng.nextFloat();
    p.global.hive.mod = rng.nextFloat() * 0.6f;

    p.global.instinct.enabled = rng.nextFloat() < 0.35f;
    p.global.instinct.drive = rng.nextFloat() * 0.7f;
    p.global.instinct.tone = rng.nextFloat();
    p.global.instinct.bias = rng.nextFloat() * 0.4f - 0.2f;
    p.global.instinct.attack = rng.nextFloat();
    p.global.instinct.feedback = rng.nextFloat() * 0.3f;
    p.global.instinct.mix = 0.25f + rng.nextFloat() * 0.65f;
    p.global.instinct.output = 0.6f + rng.nextFloat() * 0.3f;

    p.global.drone.enabled = rng.nextFloat() < 0.12f;
    p.global.drone.mode = rng.nextInt (droneModeNames().size());
    p.global.drone.sync = rng.nextFloat() > 0.25f;
    p.global.drone.division = rng.nextInt (triggerDivisionNames().size() - 1);
    p.global.drone.rate = 0.15f + rng.nextFloat() * 1.2f;
    p.global.drone.level = 0.25f + rng.nextFloat() * 0.55f;
    p.global.drone.drift = rng.nextFloat();
    p.global.drone.root = 36 + rng.nextInt (24);
    p.global.drone.spread = rng.nextFloat() * 0.8f;
}

Patch randomPatch (juce::uint32 seed)
{
    juce::Random rng ((juce::int64) seed);
    Patch p = defaultPatch();
    p.seed = seed;
    randomisePatch (p, rng);
    return p;
}

Patch mixPatches (const Patch& a, const Patch& b, float t, juce::uint32 seed)
{
    t = juce::jlimit (0.0f, 1.0f, t);
    Patch out = a;
    out.name = t < 0.5f ? a.name : b.name;
    out.seed = seed;

    for (int s = 0; s < kSystems; ++s)
    {
        const auto& x = a.systems[(size_t) s];
        const auto& y = b.systems[(size_t) s];
        auto& o = out.systems[(size_t) s];
        o.enabled = t < 0.5f ? x.enabled : y.enabled;
        o.category = t < 0.5f ? x.category : y.category;
        o.mode = t < 0.5f ? x.mode : y.mode;
        for (int i = 0; i < kMaxMotionPrm; ++i) o.motion[(size_t) i] = x.motion[(size_t) i] * (1.0f - t) + y.motion[(size_t) i] * t;
        o.bodies = (int) std::round ((float) x.bodies * (1.0f - t) + (float) y.bodies * t);
        o.listeners = (int) std::round ((float) x.listeners * (1.0f - t) + (float) y.listeners * t);
        o.sourceMode = t < 0.5f ? x.sourceMode : y.sourceMode;
        o.sourceAlgo = t < 0.5f ? x.sourceAlgo : y.sourceAlgo;
        for (int i = 0; i < kMaxSourcePrm; ++i) o.source[(size_t) i] = x.source[(size_t) i] * (1.0f - t) + y.source[(size_t) i] * t;
        o.scale = t < 0.5f ? x.scale : y.scale;
        o.root = t < 0.5f ? x.root : y.root;
        o.octave = t < 0.5f ? x.octave : y.octave;
        o.pitchRange = x.pitchRange * (1.0f - t) + y.pitchRange * t;
        o.gain = x.gain * (1.0f - t) + y.gain * t;
        o.pan = x.pan * (1.0f - t) + y.pan * t;
        o.emitRate = x.emitRate * (1.0f - t) + y.emitRate * t;
        o.emitProbability = x.emitProbability * (1.0f - t) + y.emitProbability * t;
        o.filter.cutoff = x.filter.cutoff * (1.0f - t) + y.filter.cutoff * t;
        o.filter.resonance = x.filter.resonance * (1.0f - t) + y.filter.resonance * t;
        o.ampEnv.attack = x.ampEnv.attack * (1.0f - t) + y.ampEnv.attack * t;
        o.ampEnv.decay = x.ampEnv.decay * (1.0f - t) + y.ampEnv.decay * t;
        o.ampEnv.sustain = x.ampEnv.sustain * (1.0f - t) + y.ampEnv.sustain * t;
        o.ampEnv.release = x.ampEnv.release * (1.0f - t) + y.ampEnv.release * t;

        o.field.enabled = t < 0.5f ? x.field.enabled : y.field.enabled;
        o.field.amount = x.field.amount * (1.0f - t) + y.field.amount * t;
        o.field.reach = x.field.reach * (1.0f - t) + y.field.reach * t;
        o.field.observerX = x.field.observerX * (1.0f - t) + y.field.observerX * t;
        o.field.observerY = x.field.observerY * (1.0f - t) + y.field.observerY * t;
        o.field.nodes = (int) std::round ((float) x.field.nodes * (1.0f - t) + (float) y.field.nodes * t);
        o.field.spread = x.field.spread * (1.0f - t) + y.field.spread * t;
        o.field.network = x.field.network * (1.0f - t) + y.field.network * t;
        o.field.boundaryMorph = x.field.boundaryMorph * (1.0f - t) + y.field.boundaryMorph * t;
        o.field.boundaryScale = x.field.boundaryScale * (1.0f - t) + y.field.boundaryScale * t;
        o.field.boundaryWarp = x.field.boundaryWarp * (1.0f - t) + y.field.boundaryWarp * t;
        for (int i = 0; i < kMaxFieldLinks; ++i)
            o.field.links[(size_t) i] = t < 0.5f ? x.field.links[(size_t) i] : y.field.links[(size_t) i];

        o.trigger = t < 0.5f ? x.trigger : y.trigger;

        o.fractal.mapA = t < 0.5f ? x.fractal.mapA : y.fractal.mapA;
        o.fractal.mapB = t < 0.5f ? x.fractal.mapB : y.fractal.mapB;
        o.fractal.trajectory = t < 0.5f ? x.fractal.trajectory : y.fractal.trajectory;
        o.fractal.escape = t < 0.5f ? x.fractal.escape : y.fractal.escape;
        o.fractal.x = x.fractal.x * (1.0f - t) + y.fractal.x * t;
        o.fractal.y = x.fractal.y * (1.0f - t) + y.fractal.y * t;
        o.fractal.x2 = x.fractal.x2 * (1.0f - t) + y.fractal.x2 * t;
        o.fractal.y2 = x.fractal.y2 * (1.0f - t) + y.fractal.y2 * t;
        o.fractal.mix = x.fractal.mix * (1.0f - t) + y.fractal.mix * t;
        o.fractal.width = x.fractal.width * (1.0f - t) + y.fractal.width * t;
        o.fractal.speed = x.fractal.speed * (1.0f - t) + y.fractal.speed * t;
        o.fractal.xfm = x.fractal.xfm * (1.0f - t) + y.fractal.xfm * t;
        o.fractal.xpm = x.fractal.xpm * (1.0f - t) + y.fractal.xpm * t;
        o.fractal.feedback = x.fractal.feedback * (1.0f - t) + y.fractal.feedback * t;
        o.fractal.orbitToFilter = x.fractal.orbitToFilter * (1.0f - t) + y.fractal.orbitToFilter * t;
        for (int k = 0; k < 6; ++k)
            o.fractal.algo[(size_t) k] = x.fractal.algo[(size_t) k] * (1.0f - t) + y.fractal.algo[(size_t) k] * t;

        for (int i = 0; i < kModRoutes; ++i)
            o.mod[(size_t) i] = t < 0.5f ? x.mod[(size_t) i] : y.mod[(size_t) i];
    }

    out.global.reverbMix = a.global.reverbMix * (1.0f - t) + b.global.reverbMix * t;
    out.global.reverbSize = a.global.reverbSize * (1.0f - t) + b.global.reverbSize * t;
    out.global.delayMix = a.global.delayMix * (1.0f - t) + b.global.delayMix * t;
    out.global.delayFeedback = a.global.delayFeedback * (1.0f - t) + b.global.delayFeedback * t;
    out.global.overdrive = a.global.overdrive * (1.0f - t) + b.global.overdrive * t;
    out.global.space.mode = t < 0.5f ? a.global.space.mode : b.global.space.mode;
    out.global.space.enabled = t < 0.5f ? a.global.space.enabled : b.global.space.enabled;
    out.global.space.mix = a.global.space.mix * (1.0f - t) + b.global.space.mix * t;
    out.global.space.size = a.global.space.size * (1.0f - t) + b.global.space.size * t;
    out.global.space.feedback = a.global.space.feedback * (1.0f - t) + b.global.space.feedback * t;
    out.global.space.tone = a.global.space.tone * (1.0f - t) + b.global.space.tone * t;
    out.global.space.drift = a.global.space.drift * (1.0f - t) + b.global.space.drift * t;
    out.global.space.width = a.global.space.width * (1.0f - t) + b.global.space.width * t;
    out.global.hive.enabled = t < 0.5f ? a.global.hive.enabled : b.global.hive.enabled;
    out.global.hive.mix = a.global.hive.mix * (1.0f - t) + b.global.hive.mix * t;
    out.global.hive.time = a.global.hive.time * (1.0f - t) + b.global.hive.time * t;
    out.global.hive.feedback = a.global.hive.feedback * (1.0f - t) + b.global.hive.feedback * t;
    out.global.hive.lowCut = a.global.hive.lowCut * (1.0f - t) + b.global.hive.lowCut * t;
    out.global.hive.highCut = a.global.hive.highCut * (1.0f - t) + b.global.hive.highCut * t;
    out.global.hive.diffusion = a.global.hive.diffusion * (1.0f - t) + b.global.hive.diffusion * t;
    out.global.hive.size = a.global.hive.size * (1.0f - t) + b.global.hive.size * t;
    out.global.hive.width = a.global.hive.width * (1.0f - t) + b.global.hive.width * t;
    out.global.hive.mod = a.global.hive.mod * (1.0f - t) + b.global.hive.mod * t;
    out.global.instinct.enabled = t < 0.5f ? a.global.instinct.enabled : b.global.instinct.enabled;
    out.global.instinct.drive = a.global.instinct.drive * (1.0f - t) + b.global.instinct.drive * t;
    out.global.instinct.tone = a.global.instinct.tone * (1.0f - t) + b.global.instinct.tone * t;
    out.global.instinct.bias = a.global.instinct.bias * (1.0f - t) + b.global.instinct.bias * t;
    out.global.instinct.attack = a.global.instinct.attack * (1.0f - t) + b.global.instinct.attack * t;
    out.global.instinct.feedback = a.global.instinct.feedback * (1.0f - t) + b.global.instinct.feedback * t;
    out.global.instinct.mix = a.global.instinct.mix * (1.0f - t) + b.global.instinct.mix * t;
    out.global.instinct.output = a.global.instinct.output * (1.0f - t) + b.global.instinct.output * t;
    out.global.drone.enabled = t < 0.5f ? a.global.drone.enabled : b.global.drone.enabled;
    out.global.drone.mode = t < 0.5f ? a.global.drone.mode : b.global.drone.mode;
    out.global.drone.sync = t < 0.5f ? a.global.drone.sync : b.global.drone.sync;
    out.global.drone.division = t < 0.5f ? a.global.drone.division : b.global.drone.division;
    out.global.drone.rate = a.global.drone.rate * (1.0f - t) + b.global.drone.rate * t;
    out.global.drone.level = a.global.drone.level * (1.0f - t) + b.global.drone.level * t;
    out.global.drone.drift = a.global.drone.drift * (1.0f - t) + b.global.drone.drift * t;
    out.global.drone.root = (int) std::round ((float) a.global.drone.root * (1.0f - t) + (float) b.global.drone.root * t);
    out.global.drone.spread = a.global.drone.spread * (1.0f - t) + b.global.drone.spread * t;
    return out;
}

/* ================= serialization ================= */

namespace
{
juce::var envToVar (const EnvParams& e)
{
    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("a", e.attack); o->setProperty ("d", e.decay);
    o->setProperty ("s", e.sustain); o->setProperty ("r", e.release);
    o->setProperty ("rep", e.repeat); o->setProperty ("rate", e.repeatRate);
    return o.get();
}
EnvParams envFromVar (const juce::var& v)
{
    EnvParams e;
    e.attack = getNum (v, "a", e.attack); e.decay = getNum (v, "d", e.decay);
    e.sustain = getNum (v, "s", e.sustain); e.release = getNum (v, "r", e.release);
    e.repeat = getBool (v, "rep", e.repeat); e.repeatRate = getNum (v, "rate", e.repeatRate);
    return e;
}

juce::var lfoToVar (const LfoParams& l)
{
    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("shape", l.shape); o->setProperty ("rate", l.rate);
    o->setProperty ("amt", l.amount); o->setProperty ("phase", l.phase);
    o->setProperty ("sync", l.sync); o->setProperty ("noise", l.noise);
    return o.get();
}
LfoParams lfoFromVar (const juce::var& v)
{
    LfoParams l;
    l.shape = getInt (v, "shape", l.shape); l.rate = getNum (v, "rate", l.rate);
    l.amount = getNum (v, "amt", l.amount); l.phase = getNum (v, "phase", l.phase);
    l.sync = getBool (v, "sync", l.sync); l.noise = getNum (v, "noise", l.noise);
    return l;
}
} // namespace

juce::var patchToVar (const Patch& p)
{
    juce::DynamicObject::Ptr root = new juce::DynamicObject();
    root->setProperty ("format", "WVNDER-IMMANENCE");
    root->setProperty ("version", 2);
    root->setProperty ("name", p.name);
    root->setProperty ("seed", (int) p.seed);

    juce::DynamicObject::Ptr g = new juce::DynamicObject();
    g->setProperty ("master", p.global.master); g->setProperty ("voices", p.global.voiceLimit);
    g->setProperty ("mono", p.global.mono); g->setProperty ("spread", p.global.stereoSpread);
    g->setProperty ("drive", p.global.overdrive);
    g->setProperty ("revMix", p.global.reverbMix); g->setProperty ("revSize", p.global.reverbSize);
    g->setProperty ("revDamp", p.global.reverbDamp); g->setProperty ("revWidth", p.global.reverbWidth);
    g->setProperty ("dlyTime", p.global.delayTime); g->setProperty ("dlyFb", p.global.delayFeedback);
    g->setProperty ("dlyMix", p.global.delayMix);
    g->setProperty ("macro1", p.global.macro1); g->setProperty ("macro2", p.global.macro2);
    juce::DynamicObject::Ptr space = new juce::DynamicObject();
    space->setProperty ("on", p.global.space.enabled);
    space->setProperty ("mode", p.global.space.mode);
    space->setProperty ("mix", p.global.space.mix);
    space->setProperty ("size", p.global.space.size);
    space->setProperty ("fb", p.global.space.feedback);
    space->setProperty ("tone", p.global.space.tone);
    space->setProperty ("drift", p.global.space.drift);
    space->setProperty ("width", p.global.space.width);
    g->setProperty ("space", space.get());

    juce::DynamicObject::Ptr hive = new juce::DynamicObject();
    hive->setProperty ("on", p.global.hive.enabled);
    hive->setProperty ("mix", p.global.hive.mix);
    hive->setProperty ("time", p.global.hive.time);
    hive->setProperty ("fb", p.global.hive.feedback);
    hive->setProperty ("low", p.global.hive.lowCut);
    hive->setProperty ("high", p.global.hive.highCut);
    hive->setProperty ("diff", p.global.hive.diffusion);
    hive->setProperty ("size", p.global.hive.size);
    hive->setProperty ("width", p.global.hive.width);
    hive->setProperty ("mod", p.global.hive.mod);
    g->setProperty ("hive", hive.get());

    juce::DynamicObject::Ptr instinct = new juce::DynamicObject();
    instinct->setProperty ("on", p.global.instinct.enabled);
    instinct->setProperty ("drive", p.global.instinct.drive);
    instinct->setProperty ("tone", p.global.instinct.tone);
    instinct->setProperty ("bias", p.global.instinct.bias);
    instinct->setProperty ("attack", p.global.instinct.attack);
    instinct->setProperty ("fb", p.global.instinct.feedback);
    instinct->setProperty ("mix", p.global.instinct.mix);
    instinct->setProperty ("output", p.global.instinct.output);
    g->setProperty ("instinct", instinct.get());

    juce::DynamicObject::Ptr drone = new juce::DynamicObject();
    drone->setProperty ("on", p.global.drone.enabled);
    drone->setProperty ("mode", p.global.drone.mode);
    drone->setProperty ("sync", p.global.drone.sync);
    drone->setProperty ("div", p.global.drone.division);
    drone->setProperty ("rate", p.global.drone.rate);
    drone->setProperty ("level", p.global.drone.level);
    drone->setProperty ("drift", p.global.drone.drift);
    drone->setProperty ("root", p.global.drone.root);
    drone->setProperty ("spread", p.global.drone.spread);
    g->setProperty ("drone", drone.get());

    root->setProperty ("global", g.get());

    juce::Array<juce::var> systems;
    for (const auto& s : p.systems)
    {
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("name", s.name); o->setProperty ("enabled", s.enabled);
        o->setProperty ("category", s.category); o->setProperty ("mode", s.mode);
        o->setProperty ("motion", writeArr (s.motion.data(), kMaxMotionPrm));
        o->setProperty ("bodies", s.bodies); o->setProperty ("listeners", s.listeners);
        o->setProperty ("autoEmit", s.autoEmit); o->setProperty ("emitSync", s.emitSync);
        o->setProperty ("emitRate", s.emitRate); o->setProperty ("emitProb", s.emitProbability);
        o->setProperty ("emitVel", s.emitVelocity); o->setProperty ("emitOct", s.emitOctave);
        o->setProperty ("emitLen", s.emitLength);

        juce::DynamicObject::Ptr field = new juce::DynamicObject();
        field->setProperty ("on", s.field.enabled);
        field->setProperty ("amount", s.field.amount);
        field->setProperty ("reach", s.field.reach);
        field->setProperty ("ox", s.field.observerX);
        field->setProperty ("oy", s.field.observerY);
        field->setProperty ("morph", s.field.boundaryMorph);
        field->setProperty ("bscale", s.field.boundaryScale);
        field->setProperty ("spin", s.field.boundarySpin);
        field->setProperty ("warp", s.field.boundaryWarp);
        field->setProperty ("nodes", s.field.nodes);
        field->setProperty ("spread", s.field.spread);
        field->setProperty ("network", s.field.network);
        std::array<float, kMaxFieldLinks> fdest {}, fdepth {};
        for (int i = 0; i < kMaxFieldLinks; ++i)
        {
            fdest[(size_t) i] = (float) s.field.links[(size_t) i].dest;
            fdepth[(size_t) i] = s.field.links[(size_t) i].depth;
        }
        field->setProperty ("dest", writeArr (fdest.data(), kMaxFieldLinks));
        field->setProperty ("depth", writeArr (fdepth.data(), kMaxFieldLinks));
        o->setProperty ("field", field.get());

        juce::DynamicObject::Ptr trig = new juce::DynamicObject();
        trig->setProperty ("on", s.trigger.enabled);
        trig->setProperty ("sync", s.trigger.sync);
        trig->setProperty ("div", s.trigger.division);
        trig->setProperty ("rate", s.trigger.rate);
        trig->setProperty ("ring", s.trigger.ring);
        trig->setProperty ("width", s.trigger.width);
        trig->setProperty ("dir", s.trigger.direction);
        trig->setProperty ("prob", s.trigger.probability);
        trig->setProperty ("vel", s.trigger.velocity);
        trig->setProperty ("len", s.trigger.length);
        trig->setProperty ("oct", s.trigger.octave);
        trig->setProperty ("quant", s.trigger.quantize);
        o->setProperty ("trigger", trig.get());

        juce::DynamicObject::Ptr fract = new juce::DynamicObject();
        fract->setProperty ("mapA", s.fractal.mapA);
        fract->setProperty ("mapB", s.fractal.mapB);
        fract->setProperty ("traj", s.fractal.trajectory);
        fract->setProperty ("escape", s.fractal.escape);
        fract->setProperty ("x", s.fractal.x);
        fract->setProperty ("y", s.fractal.y);
        fract->setProperty ("x2", s.fractal.x2);
        fract->setProperty ("y2", s.fractal.y2);
        fract->setProperty ("mix", s.fractal.mix);
        fract->setProperty ("width", s.fractal.width);
        fract->setProperty ("speed", s.fractal.speed);
        fract->setProperty ("xfm", s.fractal.xfm);
        fract->setProperty ("xpm", s.fractal.xpm);
        fract->setProperty ("fb", s.fractal.feedback);
        fract->setProperty ("o2f", s.fractal.orbitToFilter);
        fract->setProperty ("algo", writeArr (s.fractal.algo.data(), 6));
        o->setProperty ("fractal", fract.get());
        o->setProperty ("sourceMode", s.sourceMode); o->setProperty ("sourceAlgo", s.sourceAlgo);
        o->setProperty ("source", writeArr (s.source.data(), kMaxSourcePrm));
        o->setProperty ("scale", s.scale); o->setProperty ("root", s.root);
        o->setProperty ("quantize", s.quantize); o->setProperty ("octave", s.octave);
        o->setProperty ("pitchRange", s.pitchRange); o->setProperty ("glide", s.glide);
        o->setProperty ("bendRange", s.bendRange);
        o->setProperty ("gain", s.gain); o->setProperty ("pan", s.pan);
        o->setProperty ("spread", s.spread); o->setProperty ("spray", s.spray);
        o->setProperty ("sustain", s.sustain);
        o->setProperty ("filterType", s.filter.type); o->setProperty ("cutoff", s.filter.cutoff);
        o->setProperty ("res", s.filter.resonance); o->setProperty ("fdrive", s.filter.drive);
        o->setProperty ("fenv", s.filter.envAmount); o->setProperty ("fkey", s.filter.keytrack);
        o->setProperty ("amp", envToVar (s.ampEnv));
        o->setProperty ("env1", envToVar (s.modEnv1)); o->setProperty ("env2", envToVar (s.modEnv2));
        o->setProperty ("lfo1", lfoToVar (s.lfo1)); o->setProperty ("lfo2", lfoToVar (s.lfo2));
        juce::DynamicObject::Ptr seq = new juce::DynamicObject();
        seq->setProperty ("steps", s.seq.steps); seq->setProperty ("rate", s.seq.rate);
        seq->setProperty ("sync", s.seq.sync); seq->setProperty ("values", writeArr (s.seq.values.data(), kSeqSteps));
        o->setProperty ("seq", seq.get());
        juce::Array<juce::var> mods;
        for (const auto& r : s.mod)
        {
            juce::DynamicObject::Ptr m = new juce::DynamicObject();
            m->setProperty ("src", r.src); m->setProperty ("dest", r.dest); m->setProperty ("amt", r.amount);
            mods.add (m.get());
        }
        o->setProperty ("mod", mods);
        systems.add (o.get());
    }
    root->setProperty ("systems", systems);
    return root.get();
}

Patch patchFromVar (const juce::var& v)
{
    Patch p = defaultPatch();
    p.name = getStr (v, "name", p.name);
    p.seed = (juce::uint32) getInt (v, "seed", (int) p.seed);

    const auto gv = v.getProperty ("global", {});
    p.global.master = getNum (gv, "master", p.global.master);
    p.global.voiceLimit = getInt (gv, "voices", p.global.voiceLimit);
    p.global.mono = getBool (gv, "mono", p.global.mono);
    p.global.stereoSpread = getNum (gv, "spread", p.global.stereoSpread);
    p.global.overdrive = getNum (gv, "drive", p.global.overdrive);
    p.global.reverbMix = getNum (gv, "revMix", p.global.reverbMix);
    p.global.reverbSize = getNum (gv, "revSize", p.global.reverbSize);
    p.global.reverbDamp = getNum (gv, "revDamp", p.global.reverbDamp);
    p.global.reverbWidth = getNum (gv, "revWidth", p.global.reverbWidth);
    p.global.delayTime = getNum (gv, "dlyTime", p.global.delayTime);
    p.global.delayFeedback = getNum (gv, "dlyFb", p.global.delayFeedback);
    p.global.delayMix = getNum (gv, "dlyMix", p.global.delayMix);
    p.global.macro1 = getNum (gv, "macro1", p.global.macro1);
    p.global.macro2 = getNum (gv, "macro2", p.global.macro2);
    const auto sp = gv.getProperty ("space", {});
    p.global.space.enabled = getBool (sp, "on", p.global.space.enabled);
    p.global.space.mode = juce::jlimit (0, 3, getInt (sp, "mode", p.global.space.mode));
    p.global.space.mix = getNum (sp, "mix", p.global.space.mix);
    p.global.space.size = getNum (sp, "size", p.global.space.size);
    p.global.space.feedback = getNum (sp, "fb", p.global.space.feedback);
    p.global.space.tone = getNum (sp, "tone", p.global.space.tone);
    p.global.space.drift = getNum (sp, "drift", p.global.space.drift);
    p.global.space.width = getNum (sp, "width", p.global.space.width);

    const auto hv = gv.getProperty ("hive", {});
    p.global.hive.enabled = getBool (hv, "on", p.global.hive.enabled);
    p.global.hive.mix = getNum (hv, "mix", p.global.hive.mix);
    p.global.hive.time = getNum (hv, "time", p.global.hive.time);
    p.global.hive.feedback = getNum (hv, "fb", p.global.hive.feedback);
    p.global.hive.lowCut = getNum (hv, "low", p.global.hive.lowCut);
    p.global.hive.highCut = getNum (hv, "high", p.global.hive.highCut);
    p.global.hive.diffusion = getNum (hv, "diff", p.global.hive.diffusion);
    p.global.hive.size = getNum (hv, "size", p.global.hive.size);
    p.global.hive.width = getNum (hv, "width", p.global.hive.width);
    p.global.hive.mod = getNum (hv, "mod", p.global.hive.mod);

    const auto iv = gv.getProperty ("instinct", {});
    p.global.instinct.enabled = getBool (iv, "on", p.global.instinct.enabled);
    p.global.instinct.drive = getNum (iv, "drive", p.global.instinct.drive);
    p.global.instinct.tone = getNum (iv, "tone", p.global.instinct.tone);
    p.global.instinct.bias = getNum (iv, "bias", p.global.instinct.bias);
    p.global.instinct.attack = getNum (iv, "attack", p.global.instinct.attack);
    p.global.instinct.feedback = getNum (iv, "fb", p.global.instinct.feedback);
    p.global.instinct.mix = getNum (iv, "mix", p.global.instinct.mix);
    p.global.instinct.output = getNum (iv, "output", p.global.instinct.output);

    const auto dv = gv.getProperty ("drone", {});
    p.global.drone.enabled = getBool (dv, "on", p.global.drone.enabled);
    p.global.drone.mode = juce::jlimit (0, 3, getInt (dv, "mode", p.global.drone.mode));
    p.global.drone.sync = getBool (dv, "sync", p.global.drone.sync);
    p.global.drone.division = juce::jlimit (0, triggerDivisionNames().size() - 1, getInt (dv, "div", p.global.drone.division));
    p.global.drone.rate = getNum (dv, "rate", p.global.drone.rate);
    p.global.drone.level = getNum (dv, "level", p.global.drone.level);
    p.global.drone.drift = getNum (dv, "drift", p.global.drone.drift);
    p.global.drone.root = juce::jlimit (0, 127, getInt (dv, "root", p.global.drone.root));
    p.global.drone.spread = getNum (dv, "spread", p.global.drone.spread);

    if (auto* systems = v.getProperty ("systems", {}).getArray())
    {
        for (int s = 0; s < juce::jmin (kSystems, systems->size()); ++s)
        {
            const auto sv = systems->getUnchecked (s);
            auto& o = p.systems[(size_t) s];
            o.name = getStr (sv, "name", o.name);
            o.enabled = getBool (sv, "enabled", o.enabled);
            o.category = getInt (sv, "category", o.category);
            o.mode = juce::jlimit (0, kNumMotionModes - 1, getInt (sv, "mode", o.mode));
            readArr (sv, "motion", o.motion.data(), kMaxMotionPrm);
            o.bodies = juce::jlimit (1, kMaxBodies, getInt (sv, "bodies", o.bodies));
            o.listeners = juce::jlimit (0, 16, getInt (sv, "listeners", o.listeners));
            o.autoEmit = getBool (sv, "autoEmit", o.autoEmit);
            o.emitSync = getBool (sv, "emitSync", o.emitSync);
            o.emitRate = getNum (sv, "emitRate", o.emitRate);
            o.emitProbability = getNum (sv, "emitProb", o.emitProbability);
            o.emitVelocity = getNum (sv, "emitVel", o.emitVelocity);
            o.emitOctave = getInt (sv, "emitOct", o.emitOctave);
            o.emitLength = getNum (sv, "emitLen", o.emitLength);
            const auto fv = sv.getProperty ("field", {});
            o.field.enabled = getBool (fv, "on", o.field.enabled);
            o.field.amount = juce::jlimit (0.0f, 1.0f, getNum (fv, "amount", o.field.amount));
            o.field.reach = juce::jlimit (0.05f, 1.0f, getNum (fv, "reach", o.field.reach));
            o.field.observerX = juce::jlimit (0.0f, 1.0f, getNum (fv, "ox", o.field.observerX));
            o.field.observerY = juce::jlimit (0.0f, 1.0f, getNum (fv, "oy", o.field.observerY));
            o.field.boundaryMorph = juce::jlimit (0.0f, 1.0f, getNum (fv, "morph", o.field.boundaryMorph));
            o.field.boundaryScale = juce::jlimit (0.1f, 1.0f, getNum (fv, "bscale", o.field.boundaryScale));
            o.field.boundarySpin = getNum (fv, "spin", o.field.boundarySpin);
            o.field.boundaryWarp = juce::jlimit (0.0f, 1.0f, getNum (fv, "warp", o.field.boundaryWarp));
            o.field.nodes = juce::jlimit (1, kMaxVoiceNodes, getInt (fv, "nodes", o.field.nodes));
            o.field.spread = juce::jlimit (0.0f, 1.0f, getNum (fv, "spread", o.field.spread));
            o.field.network = juce::jlimit (0.0f, 1.0f, getNum (fv, "network", o.field.network));
            {
                std::array<float, kMaxFieldLinks> fdest {}, fdepth {};
                readArr (fv, "dest", fdest.data(), kMaxFieldLinks);
                readArr (fv, "depth", fdepth.data(), kMaxFieldLinks);
                for (int i = 0; i < kMaxFieldLinks; ++i)
                    o.field.links[(size_t) i] = { juce::jlimit (0, (int) ModDest::Ensemble, (int) fdest[(size_t) i]),
                                                  juce::jlimit (0.0f, 1.0f, fdepth[(size_t) i]) };
            }
            const auto tv = sv.getProperty ("trigger", {});
            o.trigger.enabled = getBool (tv, "on", o.trigger.enabled);
            o.trigger.sync = getBool (tv, "sync", o.trigger.sync);
            o.trigger.division = juce::jlimit (0, triggerDivisionNames().size() - 1, getInt (tv, "div", o.trigger.division));
            o.trigger.rate = getNum (tv, "rate", o.trigger.rate);
            o.trigger.ring = juce::jlimit (0.0f, 1.0f, getNum (tv, "ring", o.trigger.ring));
            o.trigger.width = juce::jlimit (0.01f, 0.3f, getNum (tv, "width", o.trigger.width));
            o.trigger.direction = juce::jlimit (0, 2, getInt (tv, "dir", o.trigger.direction));
            o.trigger.probability = juce::jlimit (0.0f, 1.0f, getNum (tv, "prob", o.trigger.probability));
            o.trigger.velocity = juce::jlimit (0.0f, 1.0f, getNum (tv, "vel", o.trigger.velocity));
            o.trigger.length = juce::jlimit (0.02f, 3.0f, getNum (tv, "len", o.trigger.length));
            o.trigger.octave = juce::jlimit (-3, 3, getInt (tv, "oct", o.trigger.octave));
            o.trigger.quantize = getBool (tv, "quant", o.trigger.quantize);

            const auto frv = sv.getProperty ("fractal", {});
            o.fractal.mapA = juce::jlimit (0, fractal::mapCount() - 1, getInt (frv, "mapA", o.fractal.mapA));
            o.fractal.mapB = juce::jlimit (0, fractal::mapCount() - 1, getInt (frv, "mapB", o.fractal.mapB));
            o.fractal.trajectory = juce::jlimit (0, 9, getInt (frv, "traj", o.fractal.trajectory));
            o.fractal.escape = juce::jlimit (0, 3, getInt (frv, "escape", o.fractal.escape));
            o.fractal.x = juce::jlimit (0.0f, 1.0f, getNum (frv, "x", o.fractal.x));
            o.fractal.y = juce::jlimit (0.0f, 1.0f, getNum (frv, "y", o.fractal.y));
            o.fractal.x2 = juce::jlimit (0.0f, 1.0f, getNum (frv, "x2", o.fractal.x2));
            o.fractal.y2 = juce::jlimit (0.0f, 1.0f, getNum (frv, "y2", o.fractal.y2));
            o.fractal.mix = juce::jlimit (0.0f, 1.0f, getNum (frv, "mix", o.fractal.mix));
            o.fractal.width = juce::jlimit (0.0f, 1.0f, getNum (frv, "width", o.fractal.width));
            o.fractal.speed = juce::jlimit (0.0f, 1.0f, getNum (frv, "speed", o.fractal.speed));
            o.fractal.xfm = juce::jlimit (0.0f, 1.0f, getNum (frv, "xfm", o.fractal.xfm));
            o.fractal.xpm = juce::jlimit (0.0f, 1.0f, getNum (frv, "xpm", o.fractal.xpm));
            o.fractal.feedback = juce::jlimit (0.0f, 1.0f, getNum (frv, "fb", o.fractal.feedback));
            o.fractal.orbitToFilter = juce::jlimit (0.0f, 1.0f, getNum (frv, "o2f", o.fractal.orbitToFilter));
            readArr (frv, "algo", o.fractal.algo.data(), 6);
            o.sourceMode = juce::jlimit (0, (int) sourceDefs().size() - 1, getInt (sv, "sourceMode", o.sourceMode));
            o.sourceAlgo = juce::jlimit (0, 3, getInt (sv, "sourceAlgo", o.sourceAlgo));
            readArr (sv, "source", o.source.data(), kMaxSourcePrm);
            o.scale = getInt (sv, "scale", o.scale);
            o.root = getInt (sv, "root", o.root);
            o.quantize = getBool (sv, "quantize", o.quantize);
            o.octave = juce::jlimit (0, 8, getInt (sv, "octave", o.octave));
            o.pitchRange = getNum (sv, "pitchRange", o.pitchRange);
            o.glide = getNum (sv, "glide", o.glide);
            o.bendRange = getNum (sv, "bendRange", o.bendRange);
            o.gain = getNum (sv, "gain", o.gain);
            o.pan = getNum (sv, "pan", o.pan);
            o.spread = getNum (sv, "spread", o.spread);
            o.spray = getNum (sv, "spray", o.spray);
            o.sustain = getBool (sv, "sustain", o.sustain);
            o.filter.type = getInt (sv, "filterType", o.filter.type);
            o.filter.cutoff = getNum (sv, "cutoff", o.filter.cutoff);
            o.filter.resonance = getNum (sv, "res", o.filter.resonance);
            o.filter.drive = getNum (sv, "fdrive", o.filter.drive);
            o.filter.envAmount = getNum (sv, "fenv", o.filter.envAmount);
            o.filter.keytrack = getNum (sv, "fkey", o.filter.keytrack);
            o.ampEnv = envFromVar (sv.getProperty ("amp", {}));
            o.modEnv1 = envFromVar (sv.getProperty ("env1", {}));
            o.modEnv2 = envFromVar (sv.getProperty ("env2", {}));
            o.lfo1 = lfoFromVar (sv.getProperty ("lfo1", {}));
            o.lfo2 = lfoFromVar (sv.getProperty ("lfo2", {}));
            const auto sq = sv.getProperty ("seq", {});
            o.seq.steps = juce::jlimit (1, kSeqSteps, getInt (sq, "steps", o.seq.steps));
            o.seq.rate = getNum (sq, "rate", o.seq.rate);
            o.seq.sync = getBool (sq, "sync", o.seq.sync);
            readArr (sq, "values", o.seq.values.data(), kSeqSteps);
            if (auto* mods = sv.getProperty ("mod", {}).getArray())
                for (int m = 0; m < juce::jmin (kModRoutes, mods->size()); ++m)
                {
                    const auto mv = mods->getUnchecked (m);
                    o.mod[(size_t) m] = { getInt (mv, "src", 0), getInt (mv, "dest", 0), getNum (mv, "amt", 0.0f) };
                }
        }
    }
    return p;
}

juce::String patchToJson (const Patch& p)
{
    return juce::JSON::toString (patchToVar (p), false);
}

bool patchFromJson (const juce::String& text, Patch& out)
{
    juce::var v;
    if (juce::JSON::parse (text, v).wasOk() && v.isObject())
    {
        out = patchFromVar (v);
        return true;
    }
    return false;
}
} // namespace wv
