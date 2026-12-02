#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <cstdint>
#include <vector>

namespace wv
{
constexpr int kSystems       = 2;
constexpr int kMaxBodies     = 64;
constexpr int kMaxNodes      = 48;
constexpr int kMaxMotionPrm  = 8;
constexpr int kMaxSourcePrm  = 10;
constexpr int kModRoutes     = 12;
constexpr int kMaxVoices     = 16;
constexpr int kSeqSteps      = 8;
constexpr int kGrid          = 32;
constexpr int kMaxFieldLinks = 6;
constexpr int kMaxVoiceNodes = 6;

/* ================= motion systems ================= */

enum class MotionCategory { Vector = 0, Cell, Network, Nature };

enum class MotionMode
{
    /* Vector */
    Gravity = 0, Chaos, Flock, Swarm, Janus, Field,
    /* Cell */
    Rules, Fractals, Fluid, Ripple, Texture, Video,
    /* Network */
    Neural, Circuit, Pulse, Tension, Markov,
    /* Nature */
    Branch, Forest, Crystal, Mycelium, Erosion
};

constexpr int kNumMotionModes = 22;

enum class SourceMode { Tone = 0, Model, Recoil, Mouth, Sample, Fractal };
enum class FilterType { LP24 = 0, LP12, HP, BP, Notch };

enum class ModSource
{
    None = 0, Lfo1, Lfo2, Env1, Env2, Seq, Spray,
    Velocity, Pressure, Timbre, Bend, ModWheel, KeyTrack, Macro1, Macro2
};

enum class ModDest
{
    None = 0, Pitch, Cutoff, Resonance, Pan, Gain, Fm, Symmetry,
    Wavefold, Formant, Drive, Decay, SamplePos, Ensemble
};

enum class LfoShape { Sine = 0, Triangle, Saw, Square, Random, Perlin };

/* A single editable parameter in a mode/source definition. The value is
   stored in the owning SystemParams array at the definition's index. */
struct ParamDef
{
    juce::String key, label;
    float def = 0.5f, min = 0.0f, max = 1.0f, step = 0.01f;
    bool isChoice = false;
    juce::StringArray choices;
    juce::String suffix;
};

struct MotionDef
{
    MotionMode mode = MotionMode::Gravity;
    MotionCategory category = MotionCategory::Vector;
    const char* name = "";
    const char* blurb = "";
    std::vector<ParamDef> params;
};

const std::vector<MotionDef>& motionDefs();
const MotionDef& motionDef (MotionMode mode);
int motionModeIndex (MotionMode mode);
MotionMode motionModeFromIndex (int index);
juce::StringArray motionCategoryNames();
juce::StringArray motionNamesForCategory (int category);

struct SourceDef
{
    SourceMode mode = SourceMode::Tone;
    const char* name = "";
    const char* blurb = "";
    juce::StringArray algorithms;
    std::vector<ParamDef> params;
};

const std::vector<SourceDef>& sourceDefs();
const SourceDef& sourceDef (int index);
juce::StringArray sourceNames();

/* ================= per-system settings ================= */

struct EnvParams
{
    float attack = 0.01f, decay = 0.32f, sustain = 0.7f, release = 0.5f;
    bool repeat = false;
    float repeatRate = 2.0f;
};

struct LfoParams
{
    int shape = (int) LfoShape::Sine;
    float rate = 0.5f, amount = 0.2f, phase = 0.0f;
    bool sync = false;
    float noise = 0.0f;
};

struct SeqParams
{
    int steps = 8;
    float rate = 2.0f;
    bool sync = true;
    std::array<float, kSeqSteps> values { 0.5f, 0.8f, 0.3f, 0.65f, 0.9f, 0.4f, 0.7f, 0.55f };
};

struct FilterParams
{
    int type = (int) FilterType::LP24;
    float cutoff = 4200.0f, resonance = 0.22f, drive = 0.12f;
    float envAmount = 0.35f, keytrack = 0.35f;
};

struct ModRoute
{
    int src = (int) ModSource::None;
    int dest = (int) ModDest::None;
    float amount = 0.0f;
};

/* A parameter linked to the Field. Each voice node reads its own value from
   the motion field and applies it to this destination independently. */
struct FieldLink
{
    int dest = (int) ModDest::None;
    float depth = 0.0f;
};

struct FieldParams
{
    bool enabled = true;
    float amount = 0.55f;
    float reach = 0.62f;
    float observerX = 0.5f, observerY = 0.5f;
    float boundaryMorph = 0.0f, boundaryScale = 0.60f;
    float boundarySpin = 0.0f, boundaryWarp = 0.0f;
    int nodes = 3;
    float spread = 0.35f;
    float network = 0.0f;
    std::array<FieldLink, kMaxFieldLinks> links {};
};

/* Ring trigger: bodies crossing a ring around the observer act as a kinetic
   sequencer. Divisions are tempo-locked when sync is on. */
struct TriggerParams
{
    bool enabled = false;
    bool sync = true;
    int division = 3;              /* index into triggerDivisionNames() */
    float rate = 2.0f;             /* free-running Hz when sync is off */
    float ring = 0.30f;            /* radius, 0..0.5 of the view */
    float width = 0.045f;
    int direction = 0;             /* 0 = outward, 1 = inward, 2 = both */
    float probability = 0.85f;
    float velocity = 0.78f;
    float length = 0.45f;
    int octave = 0;
    bool quantize = true;
};

struct SpaceParams
{
    bool enabled = true;
    int mode = 0;                  /* Room, Plate, Resonator, Drift */
    float mix = 0.18f;
    float size = 0.55f;
    float feedback = 0.55f;
    float tone = 0.45f;
    float drift = 0.20f;
    float width = 0.80f;
};

/* Dual fractal oscillator. Each system carries two planes; the orbit from each
   plane is read through six algorithm views. */
struct FractalParams
{
    int mapA = 0;                  /* Mandelbrot */
    int mapB = 5;                  /* Phoenix */
    int trajectory = 0;            /* Free */
    int escape = 1;                /* Reset */
    float x = 0.56f, y = 0.44f;    /* selected point on plane A */
    float x2 = 0.38f, y2 = 0.58f;  /* selected point on plane B */
    float mix = 0.50f;
    float width = 0.55f;
    float speed = 0.35f;
    float xfm = 0.12f, xpm = 0.08f;
    float feedback = 0.08f;
    float orbitToFilter = 0.25f;
    std::array<float, 6> algo { 0.72f, 0.16f, 0.12f, 0.16f, 0.10f, 0.06f };
};

/* Hive: diffusion delay and reverb. */
struct HiveParams
{
    bool enabled = true;
    float mix = 0.22f;
    float time = 0.42f;
    float feedback = 0.48f;
    float lowCut = 0.10f;
    float highCut = 0.78f;
    float diffusion = 0.68f;
    float size = 0.55f;
    float width = 0.82f;
    float mod = 0.22f;
};

/* Instinct: transient shaper, pre-drive filter, saturation and post filter. */
struct InstinctParams
{
    bool enabled = false;
    float drive = 0.32f;
    float tone = 0.54f;
    float bias = 0.0f;
    float attack = 0.38f;
    float feedback = 0.05f;
    float mix = 0.55f;
    float output = 0.80f;
};

/* Internal drone sequencer: a sustained bed that can hold, step, drift or
   follow the motion field while normal MIDI notes play over it. */
struct DroneParams
{
    bool enabled = false;
    int mode = 1;                  /* 0 Hold, 1 Step, 2 Drift, 3 Orbit */
    bool sync = true;
    int division = 0;              /* trigger division index */
    float rate = 0.5f;             /* free-running Hz */
    float level = 0.52f;
    float drift = 0.35f;
    int root = 48;                 /* MIDI note */
    float spread = 0.35f;
};

struct SystemParams
{
    juce::String name { "SYSTEM A" };
    bool enabled = true;

    /* motion */
    int category = 0;
    int mode = 0;
    std::array<float, kMaxMotionPrm> motion {};
    int bodies = 18;
    int listeners = 4;

    /* auto emit */
    bool autoEmit = false;
    bool emitSync = true;
    float emitRate = 3.0f;          /* Hz, or divisions per beat when synced */
    float emitProbability = 0.75f;
    float emitVelocity = 0.8f;
    int emitOctave = 0;
    float emitLength = 0.5f;

    /* field + ring trigger */
    FieldParams field;
    TriggerParams trigger;

    /* source */
    int sourceMode = 0;
    int sourceAlgo = 0;
    std::array<float, kMaxSourcePrm> source {};

    /* fractal source */
    FractalParams fractal;

    /* tuning */
    int scale = 0;
    int root = 0;
    bool quantize = true;
    int octave = 4;
    float pitchRange = 2.0f;        /* octaves spanned by motion value */
    float glide = 0.0f;             /* portamento seconds */
    float bendRange = 48.0f;

    /* voice shaping */
    FilterParams filter;
    EnvParams ampEnv;
    EnvParams modEnv1, modEnv2;
    LfoParams lfo1, lfo2;
    SeqParams seq;
    std::array<ModRoute, kModRoutes> mod {};

    float gain = 0.75f, pan = 0.0f, spread = 0.35f;
    float spray = 0.18f;
    float octaveJitter = 0.0f;
    bool sustain = true;

    void applyMotionDefaults();
    void applySourceDefaults();
    void setMode (int newMode);
    void setSource (int newSource);
};

struct GlobalParams
{
    float master = 0.8f;
    int voiceLimit = 16;
    bool mono = false;
    float stereoSpread = 0.35f;
    float overdrive = 0.0f;

    float reverbMix = 0.28f, reverbSize = 0.62f, reverbDamp = 0.45f, reverbWidth = 1.0f;
    float delayTime = 0.34f, delayFeedback = 0.3f, delayMix = 0.18f;
    float macro1 = 0.35f, macro2 = 0.55f;

    SpaceParams space;
    HiveParams hive;
    InstinctParams instinct;
    DroneParams drone;
};

struct Patch
{
    juce::String name { "Immanence" };
    juce::uint32 seed = 1;
    std::array<SystemParams, kSystems> systems;
    GlobalParams global;
};

/* ================= scales ================= */

juce::StringArray scaleNames();
int scalePitch (int scaleId, int degree);
int quantiseNote (int note, int root, int scaleId);
float motionToNote (float value, const SystemParams& sys);
juce::String noteName (int midiNote);

juce::StringArray triggerDivisionNames();
juce::StringArray triggerDirectionNames();
juce::StringArray spaceModeNames();
juce::StringArray fractalMapNames();
juce::StringArray fractalTrajectoryNames();
juce::StringArray fractalEscapeNames();
juce::StringArray droneModeNames();

namespace fractal
{
int mapCount();
void step (int map, double& x, double& y, double cx, double cy, double phase);
}

/* ================= defaults / presets ================= */

Patch defaultPatch();
Patch factoryPreset (int index);
juce::StringArray presetNames();
int factoryPresetCount();
Patch randomPatch (juce::uint32 seed);
Patch mixPatches (const Patch& a, const Patch& b, float t, juce::uint32 seed);
void randomiseSystem (SystemParams& sys, juce::Random& rng);
void randomisePatch (Patch& patch, juce::Random& rng);

/* ================= serialization ================= */

juce::var patchToVar (const Patch&);
Patch patchFromVar (const juce::var&);
juce::String patchToJson (const Patch&);
bool patchFromJson (const juce::String&, Patch& out);

/* Deterministic RNG shared by the motion engines. */
class Rng
{
public:
    explicit Rng (juce::uint32 seed = 1) { reseed (seed); }
    void reseed (juce::uint32 newSeed) { state = newSeed == 0 ? 0x9e3779b9u : newSeed; }
    juce::uint32 nextU32()
    {
        state += 0x6D2B79F5u;
        juce::uint32 t = state;
        t = (t ^ (t >> 15)) * (1u | t);
        t = (t + ((t ^ (t >> 7)) * 61u)) ^ t;
        return t ^ (t >> 14);
    }
    float next() { return (float) (nextU32() * 2.3283064365386963e-10); }
    float range (float a, float b) { return a + next() * (b - a); }
    int rangeInt (int a, int b) { return a + (int) std::floor (next() * (float) (b - a + 1)); }
    bool chance (float p) { return next() < p; }
private:
    juce::uint32 state = 1;
};
} // namespace wv
