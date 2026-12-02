#pragma once

#include "Engine/Model.h"
#include "Engine/Motion.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

namespace wv
{
/* Two-pole TPT state-variable filter. */
struct Svf
{
    float ic1 = 0.0f, ic2 = 0.0f;
    float g = 0.0f, k = 1.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;

    void set (float cutoffHz, float q, float sampleRate)
    {
        const float fc = juce::jlimit (20.0f, sampleRate * 0.45f, cutoffHz);
        g = std::tan (juce::MathConstants<float>::pi * fc / sampleRate);
        k = 1.0f / juce::jmax (0.3f, q);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0.0f; }
    void process (float x, float& lp, float& bp, float& hp)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2;
        bp = v1;
        hp = x - k * v1 - v2;
    }
};

struct VoiceAttrs
{
    float motionValue = 0.5f;
    float pan = 0.0f;
    float timbre = 0.5f;
    float pressure = 0.0f;
    float seed = 0.0f;
    float gateSeconds = 0.0f;   /* 0 = held until note-off */
    int bodyIndex = 0;
    bool autoEmit = false;
    bool drone = false;
};

/* One signal path inside a voice. A voice is a small swarm of these. */
struct NodeState
{
    double phaseA = 0.0, phaseB = 0.0, phaseSub = 0.0;
    float fb1 = 0.0f, fb2 = 0.0f;
    Svf filt1, filt2, preFilter;
    Svf ring[4];
    Svf formant[4];

    std::array<float, 4096> delay {};
    int delayWrite = 0;
    float delayFilter = 0.0f;
    float delayLength = 100.0f;

    float samplePos = 0.0f;
    float grainPos = 0.0f;
    int grainCount = 0;
    float grainPhase = 0.0f;
    float scrubPhase = 0.0f;

    float lastOut = 0.0f;
    float field = 0.5f;
    float pan = 0.0f;
    float detune = 0.0f;
    float gain = 1.0f;

    /* dual fractal orbit state */
    double fxA = 0.1, fyA = 0.1, fxB = 0.2, fyB = 0.2;
    double fPrevA = 0.0, fPrevB = 0.0;
    float fPhaseA = 0.0f, fPhaseB = 0.0f;
    float fEnvA = 1.0f, fEnvB = 1.0f;
    float fFb = 0.0f;
    float fOrbit = 0.0f;
    float fPan = 0.0f;
    float fOutA = 0.0f, fOutB = 0.0f;
    float fRadiusA = 0.0f, fAngleA = 0.0f;
    float fRadiusB = 0.0f, fAngleB = 0.0f;
    int fCounter = 0;
};

class SynthEngine
{
public:
    void prepare (double sampleRate, int maximumBlock, int channels);
    void reset();

    void startNote (const Patch& patch, int systemIndex, int midiNote, float velocity,
                    int channel, const VoiceAttrs& attrs);
    void stopNote (int channel, int midiNote);
    void stopAutoNotes();
    void allNotesOff();

    void startDrone (const Patch& patch, int systemIndex, int midiNote, float velocity);
    void setDroneNote (int systemIndex, int midiNote);
    void stopDrone (int systemIndex);

    void setPitchBend (int channel, float value01);
    void setPressure (int channel, float value01);
    void setTimbre (int channel, float value01);
    void setModWheel (float value01);
    void setSustainPedal (bool down);

    void setMotion (int systemIndex, const MotionSnapshot& snapshot);

    void render (juce::AudioBuffer<float>& buffer, int startSample, int numSamples,
                 const Patch& patch, double bpm);
    void finishBlock (juce::AudioBuffer<float>& buffer, const Patch& patch);

    int activeVoiceCount() const;
    float lastRms() const noexcept { return rmsSmoothed; }

private:
    struct VoiceSettings
    {
        int sourceMode = 0, sourceAlgo = 0, filterType = 0;
        float src[kMaxSourcePrm] {};
        float cutoff = 4200.0f, resonance = 0.22f, fdrive = 0.12f, fenv = 0.35f, keytrack = 0.35f;
        EnvParams ampEnv, env1, env2;
        LfoParams lfo1, lfo2;
        SeqParams seq;
        ModRoute mod[kModRoutes] {};
        int scale = 0, root = 0;
        float pitchRange = 2.0f, glide = 0.0f, bendRange = 48.0f;
        float gain = 0.75f, pan = 0.0f, spread = 0.35f;
        float spray = 0.18f;
        bool sustain = true, quantize = true;
        int octave = 4;
        float macro1 = 0.35f, macro2 = 0.55f;

        /* Field */
        bool fieldEnabled = true;
        float fieldAmount = 0.55f, fieldReach = 0.62f;
        float observerX = 0.5f, observerY = 0.5f;
        float boundaryMorph = 0.0f, boundaryScale = 0.6f, boundarySpin = 0.0f, boundaryWarp = 0.0f;
        int fieldNodes = 3;
        float nodeSpread = 0.35f;
        float network = 0.0f;
        FieldLink fieldLinks[kMaxFieldLinks] {};

        FractalParams fractal;
    };

    struct Voice
    {
        bool active = false;
        bool releasing = false;
        bool autoNote = false;
        bool drone = false;
        float droneLevel = 1.0f;
        int system = 0, channel = 1, midiNote = 60;
        int bodyIndex = 0;
        float velocity = 0.8f;
        float pitch = 60.0f, targetPitch = 60.0f;
        float gateSamples = 0.0f;
        float age = 0.0f;
        float seed = 0.0f;
        float motionValue = 0.5f;
        float panAttr = 0.0f;
        float timbreAttr = 0.5f;

        double lfoPhase1 = 0.0, lfoPhase2 = 0.0;
        float lfoRand1 = 0.0f, lfoRand2 = 0.0f, lfoRandTarget1 = 0.0f, lfoRandTarget2 = 0.0f;
        float spray = 0.0f;

        float ampLevel = 0.0f;
        int ampStage = 0;            /* 0 attack 1 decay 2 sustain 3 release */
        float env1Level = 0.0f, env2Level = 0.0f;
        int env1Stage = 0, env2Stage = 0;

        float velocityValue = 0.0f, pressure = 0.0f, timbre = 0.0f;
        float bend = 0.0f;

        float filtEnv = 1.0f;
        float panL = 0.7071f, panR = 0.7071f;
        int nodeCount = 1;
        std::array<NodeState, kMaxVoiceNodes> nodes {};

        VoiceSettings settings;
        float randomPhase = 0.0f;
        bool heldByPedal = false;
        int ctrlCounter = 0;
    };

    struct ChannelState
    {
        float bend = 0.0f, pressure = 0.0f, timbre = 0.0f;
    };

    float sampleAt (int source, float position) const;
    void startVoice (Voice& v, const Patch& patch, int system, int midiNote,
                     float velocity, int channel, const VoiceAttrs& attrs);
    void copySettings (const SystemParams& sys, const GlobalParams& g, VoiceSettings& out);
    float envTick (float level, int& stage, const EnvParams& env, bool gate, float sr, bool looping);
    float lfoTick (double& phase, const LfoParams& lfo, float bpm, float sr, float& randA, float& randB);
    float sourceSample (Voice& v, NodeState& n, const VoiceSettings& s, const float* srcParams, float freq, float sampleRate);
    void renderVoiceSample (Voice& v, const VoiceSettings& s, double bpm, float& outL, float& outR);
    void refreshSettings (const Patch& patch);
    void refreshField (Voice& v);
    float boundaryRadius (float angle, const VoiceSettings& s) const;
    float wt (float morph, double phase, double inc);
    float polyBlep (double t, double dt);
    float noise();

    double sr = 48000.0;
    std::array<Voice, kMaxVoices> voices {};
    int cursor = 0;
    std::array<ChannelState, 16> channels {};
    float modWheel = 0.0f;
    bool sustainPedal = false;

    std::array<MotionSnapshot, kSystems> motionSnapshots {};

    std::array<juce::AudioBuffer<float>, 4> samples;
    juce::Random random;
    float rmsSmoothed = 0.0f;

    juce::AudioBuffer<float> delayBuffer;
    int delayWrite = 0;
    juce::Reverb reverb;
    juce::dsp::Compressor<float> compressor;
    int channelsCount = 2;

    /* Space: four-line feedback delay network */
    std::array<std::array<float, 8192>, 4> spaceLines {};
    std::array<int, 4> spaceWrite {};
    std::array<float, 4> spaceDamp {};
    std::array<float, 4> spaceModPhase {};

    /* Hive: diffusion delay network */
    std::array<std::array<float, 16384>, 2> hiveDelay {};
    std::array<int, 2> hiveWrite {};
    std::array<std::array<float, 512>, 8> hiveAp {};
    std::array<int, 8> hiveApWrite {};
    std::array<float, 2> hiveLp {};
    std::array<float, 2> hiveHp {};
    float hiveModPhase = 0.0f;

    /* Instinct */
    std::array<float, 2> instinctEnv {};
    std::array<float, 2> instinctLast {};
    std::array<float, 2> instinctLp {};
};
} // namespace wv
