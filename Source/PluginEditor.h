#pragma once

#include "PluginProcessor.h"
#include "UI/LookAndFeel.h"
#include "UI/Widgets.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_utils/juce_audio_utils.h>

namespace wv
{
class SystemPanel;

class WvnderAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   public juce::DragAndDropContainer,
                                   private juce::Timer,
                                   private juce::MidiKeyboardState::Listener
{
public:
    explicit WvnderAudioProcessorEditor (WvnderAudioProcessor&);
    ~WvnderAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    void refreshAll();
    void notifyPatchChanged() { processor.commitPatch(); }
private:
    void timerCallback() override;
    void handleNoteOn (juce::MidiKeyboardState*, int midiChannel, int midiNoteNumber, float velocity) override;
    void handleNoteOff (juce::MidiKeyboardState*, int midiChannel, int midiNoteNumber, float velocity) override;
    void savePatch();
    void loadPatch();
    void updateHeader();
    void saveShot (const juce::String& name);
    void copySystem (int from, int to);
    void randomMix();
    void setActiveSystem (int system);

    struct PresetEntry
    {
        juce::String name;
        int factoryIndex = -1;
        juce::File file;
    };

    void refreshPresetList();
    void applyPresetEntry (int entryIndex);
    void saveUserPreset();
    void showPresetMenu();
    static juce::File userPresetDirectory();
    static juce::String sanitisePresetName (const juce::String&);

    WvnderAudioProcessor& processor;
    WvLookAndFeel lnf;

    std::unique_ptr<SystemPanel> panels[2];

    juce::ComboBox presetBox, mixPresetBox, paletteBox, droneModeBox, droneDivisionBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, randomButton { "RANDOM" },
                     saveButton { "SAVE" }, loadButton { "LOAD" }, panicButton { "PANIC" },
                     mixButton { "MIX" }, mixRandomButton { "RND" },
                     copyAB { "A>B" }, copyBA { "B>A" }, presetMenuButton { "..." },
                     abButton { "A" }, abCopyButton { "COPY" }, autoRunButton { "AUTO" },
                     droneButton { "DRONE" }, sysAButton { "A" }, sysBButton { "B" };
    std::unique_ptr<Knob> macro1, macro2, master, spread, drive, voiceKnob, mixAmount;
    std::unique_ptr<Knob> revMix, revSize, revDamp, revWidth, dlyTime, dlyFb, dlyMix;
    std::unique_ptr<Knob> droneLevel, droneRate, droneDrift, droneRoot;
    juce::ToggleButton monoButton { "MONO" }, droneSyncButton { "SYNC" };

    juce::MidiKeyboardComponent keyboard;
    LevelMeter meter;
    juce::Label statusLabel;
    std::unique_ptr<juce::FileChooser> fileChooser;

    juce::Rectangle<int> headerArea, railArea, systemsArea, keyboardArea, footerArea;
    int ticks = 0;
    juce::String snapshotDir;
    int snapshotStage = 0;
    std::vector<PresetEntry> presetEntries;
    int currentEntry = 0;
    int activeSystem = 0;
    Patch abSlots[2];
    int abSlot = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WvnderAudioProcessorEditor)
};
} // namespace wv
