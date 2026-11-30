#pragma once

#include "Engine/Model.h"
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
    bool autoEmit = false;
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

    void setPitchBend (int channel, float value01);
    void setPressure (int channel, float value01);
    void setTimbre (int channel, float value01);
    void setModWheel (float value01);
    void setSustainPedal (bool down);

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
    };

    struct Voice
    {
        bool active = false;
        bool releasing = false;
        bool autoNote = false;
        int system = 0, channel = 1, midiNote = 60;
        float velocity = 0.8f;
        float pitch = 60.0f, targetPitch = 60.0f;
        float gateSamples = 0.0f;
        float age = 0.0f;
        float seed = 0.0f;
        float motionValue = 0.5f;
        float panAttr = 0.0f;
        float timbreAttr = 0.5f;

        double phaseA = 0.0, phaseB = 0.0, phaseSub = 0.0;
        double lfoPhase1 = 0.0, lfoPhase2 = 0.0;
        float lfoRand1 = 0.0f, lfoRand2 = 0.0f, lfoRandTarget1 = 0.0f, lfoRandTarget2 = 0.0f;
        float spray = 0.0f;

        float ampLevel = 0.0f;
        int ampStage = 0;            /* 0 attack 1 decay 2 sustain 3 release */
        float env1Level = 0.0f, env2Level = 0.0f;
        int env1Stage = 0, env2Stage = 0;

        float velocityValue = 0.0f, pressure = 0.0f, timbre = 0.0f;
        float bend = 0.0f;

        float fb1 = 0.0f, fb2 = 0.0f, lastOut = 0.0f;
        float filtEnv = 1.0f;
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

        float panL = 0.7071f, panR = 0.7071f;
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
    float sourceSample (Voice& v, const VoiceSettings& s, float freq, float sampleRate);
    float renderVoiceSample (Voice& v, const VoiceSettings& s, double bpm);
    float wt (float morph, double phase, double inc);
    float polyBlep (double t, double dt);
    float noise();

    double sr = 48000.0;
    std::array<Voice, kMaxVoices> voices {};
    int cursor = 0;
    std::array<ChannelState, 16> channels {};
    float modWheel = 0.0f;
    bool sustainPedal = false;

    std::array<juce::AudioBuffer<float>, 4> samples;
    juce::Random random;
    float rmsSmoothed = 0.0f;

    juce::AudioBuffer<float> delayBuffer;
    int delayWrite = 0;
    juce::Reverb reverb;
    juce::dsp::Compressor<float> compressor;
    int channelsCount = 2;
};
} // namespace wv
