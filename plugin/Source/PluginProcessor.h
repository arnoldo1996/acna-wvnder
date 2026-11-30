#pragma once

#include "Dsp/Synth.h"
#include "Engine/Motion.h"
#include "Engine/Model.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace wv
{
class WvnderAudioProcessor : public juce::AudioProcessor
{
public:
    WvnderAudioProcessor();
    ~WvnderAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "WVNDER"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return factoryPresetCount(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    /* ---------- message-thread API ---------- */
    Patch& patch() noexcept { return uiPatch; }
    const Patch& patch() const noexcept { return uiPatch; }

    void commitPatch();
    void setPatch (const Patch& p);
    void loadPreset (int index);
    void randomise();
    void mixWithPreset (int index, float amount);
    void newSeed();
    void panic();

    juce::StringArray presetNames() const { return wv::presetNames(); }
    int currentPresetIndex() const noexcept { return currentProgram; }
    void runSelfTest();

    MotionSnapshot getMotionSnapshot (int system) const;
    int activeVoiceCount() const noexcept { return voiceCount.load(); }
    float getOutputRms() const noexcept { return outputRms.load(); }
    float getHostBpm() const noexcept { return hostBpm.load(); }

    juce::MidiKeyboardState& keyboardState() noexcept { return keyboard; }
    void previewNote (int note, float velocity);
    void previewNoteOff (int note);

    void setAutoEmitRun (bool on) { autoEmitRun = on; }
    bool isAutoEmitRun() const noexcept { return autoEmitRun.load(); }

    std::atomic<float> hostBpm { 120.0f };
    std::atomic<bool> hostPlaying { false };

private:
    void applyPending();
    void handleMidi (const juce::MidiBuffer&, const Patch&);
    void runMotion (const Patch&, int numSamples);
    void autoEmit (const Patch&, int samplesThisBlock);
    void pushSnapshots();

    Patch uiPatch, pendingPatch, activePatch;
    juce::SpinLock patchLock;
    std::atomic<bool> patchDirty { false };
    std::atomic<bool> motionReset { false };
    juce::SpinLock synthLock;

    MotionEngine motions[kSystems];
    mutable juce::SpinLock snapLock;
    MotionSnapshot snapshots[kSystems];
    int snapCounter = 0;

    SynthEngine synth;
    juce::MidiKeyboardState keyboard;

    double sr = 48000.0;
    float controlAccum = 0.0f;
    double emitTimer[kSystems] { 0.0, 0.0 };
    int emitIndex[kSystems] { 0, 0 };
    int currentProgram = 0;
    std::atomic<int> voiceCount { 0 };
    std::atomic<float> outputRms { 0.0f };
    std::atomic<bool> autoEmitRun { false };
    Rng random { 1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WvnderAudioProcessor)
};
} // namespace wv
