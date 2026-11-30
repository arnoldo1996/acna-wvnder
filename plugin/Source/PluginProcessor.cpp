#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <cmath>

namespace wv
{
WvnderAudioProcessor::WvnderAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    uiPatch = defaultPatch();
    currentProgram = -1;
    activePatch = uiPatch;
    for (int s = 0; s < kSystems; ++s)
        motions[s].prepare (uiPatch.seed + (juce::uint32) s * 7919u, uiPatch.systems[(size_t) s].mode);
    random.reseed (uiPatch.seed);
}

void WvnderAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    synth.prepare (sampleRate, samplesPerBlock, juce::jmax (2, getTotalNumOutputChannels()));
    synth.reset();
    controlAccum = 0.0f;
    for (int s = 0; s < kSystems; ++s)
    {
        motions[s].prepare (uiPatch.seed + (juce::uint32) s * 7919u, uiPatch.systems[(size_t) s].mode);
        emitTimer[s] = 0.0;
        emitIndex[s] = 0;
    }
    activePatch = uiPatch;
    keyboard.reset();
}

void WvnderAudioProcessor::releaseResources()
{
    synth.reset();
}

bool WvnderAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void WvnderAudioProcessor::applyPending()
{
    if (! patchDirty.exchange (false)) return;
    {
        const juce::SpinLock::ScopedLockType lock (patchLock);
        activePatch = pendingPatch;
    }
    const bool reset = motionReset.exchange (false);
    for (int s = 0; s < kSystems; ++s)
    {
        const auto& sys = activePatch.systems[(size_t) s];
        if (reset)
            motions[s].prepare (activePatch.seed + (juce::uint32) s * 7919u, sys.mode);
        else if (motions[s].getSnapshot().mode != sys.mode)
            motions[s].setMode (sys.mode);
    }
}

void WvnderAudioProcessor::commitPatch()
{
    {
        const juce::SpinLock::ScopedLockType lock (patchLock);
        pendingPatch = uiPatch;
    }
    patchDirty = true;
}

void WvnderAudioProcessor::setPatch (const Patch& p)
{
    uiPatch = p;
    {
        const juce::SpinLock::ScopedLockType lock (patchLock);
        pendingPatch = p;
    }
    motionReset = true;
    patchDirty = true;
    currentProgram = -1;
}

void WvnderAudioProcessor::loadPreset (int index)
{
    currentProgram = juce::jlimit (0, factoryPresetCount() - 1, index);
    setPatch (factoryPreset (currentProgram));
    currentProgram = index;
}

void WvnderAudioProcessor::randomise()
{
    const auto seed = (juce::uint32) juce::Time::getMillisecondCounter() ^ (juce::uint32) random.nextU32();
    auto p = randomPatch (seed);
    p.name = "Random " + juce::String::toHexString ((juce::int64) (seed & 0xffffu)).toUpperCase();
    setPatch (p);
    currentProgram = -1;
}

void WvnderAudioProcessor::mixWithPreset (int index, float amount)
{
    const auto other = factoryPreset (juce::jlimit (0, factoryPresetCount() - 1, index));
    auto mixed = mixPatches (uiPatch, other, juce::jlimit (0.0f, 1.0f, amount),
                             (juce::uint32) random.nextU32() ^ uiPatch.seed);
    mixed.name = uiPatch.name + " x " + other.name;
    setPatch (mixed);
    currentProgram = -1;
}

void WvnderAudioProcessor::newSeed()
{
    uiPatch.seed = (juce::uint32) random.nextU32();
    motionReset = true;
    commitPatch();
}

void WvnderAudioProcessor::panic()
{
    {
        const juce::SpinLock::ScopedLockType lock (synthLock);
        synth.allNotesOff();
    }
    keyboard.allNotesOff (0);
    for (int s = 0; s < kSystems; ++s) emitTimer[s] = 0.0;
}

void WvnderAudioProcessor::setCurrentProgram (int index)
{
    loadPreset (index);
}

const juce::String WvnderAudioProcessor::getProgramName (int index)
{
    const auto names = presetNames();
    if (index >= 0 && index < names.size()) return names[index];
    return {};
}

MotionSnapshot WvnderAudioProcessor::getMotionSnapshot (int system) const
{
    const juce::SpinLock::ScopedLockType lock (snapLock);
    return snapshots[juce::jlimit (0, kSystems - 1, system)];
}

void WvnderAudioProcessor::previewNote (int note, float velocity)
{
    const auto& p = uiPatch;
    const juce::SpinLock::ScopedLockType lock (synthLock);
    for (int s = 0; s < kSystems; ++s)
    {
        if (! p.systems[(size_t) s].enabled) continue;
        const auto snap = getMotionSnapshot (s);
        VoiceAttrs attrs;
        const int body = snap.bodyCount > 0 ? (note % snap.bodyCount) : 0;
        if (snap.bodyCount > 0)
        {
            attrs.motionValue = snap.bodies[(size_t) body].value;
            attrs.pan = snap.bodies[(size_t) body].x * 2.0f - 1.0f;
        }
        attrs.gateSeconds = 0.6f;
        attrs.autoEmit = true;
        attrs.seed = (float) random.next() * 1000.0f;
        synth.startNote (p, s, note, velocity, 1, attrs);
    }
}

void WvnderAudioProcessor::previewNoteOff (int note)
{
    const juce::SpinLock::ScopedLockType lock (synthLock);
    synth.stopNote (1, note);
}

void WvnderAudioProcessor::handleMidi (const juce::MidiBuffer& midi, const Patch& p)
{
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn())
        {
            const int note = m.getNoteNumber();
            const float vel = m.getFloatVelocity();
            const int ch = m.getChannel();
            for (int s = 0; s < kSystems; ++s)
            {
                if (! p.systems[(size_t) s].enabled) continue;
                const auto& snap = motions[s].getSnapshot();
                VoiceAttrs attrs;
                if (snap.bodyCount > 0)
                {
                    const int body = (note * 7 + s * 3) % snap.bodyCount;
                    attrs.motionValue = snap.bodies[(size_t) body].value;
                    attrs.pan = snap.bodies[(size_t) body].x * 2.0f - 1.0f;
                    attrs.timbre = snap.bodies[(size_t) body].value;
                }
                attrs.seed = (float) random.next() * 1000.0f;
                attrs.autoEmit = false;
                synth.startNote (p, s, note, vel, ch, attrs);
            }
        }
        else if (m.isNoteOff())
        {
            synth.stopNote (m.getChannel(), m.getNoteNumber());
        }
        else if (m.isPitchWheel())
        {
            synth.setPitchBend (m.getChannel(), juce::jlimit (-1.0f, 1.0f, (m.getPitchWheelValue() - 8192) / 8192.0f));
        }
        else if (m.isChannelPressure())
        {
            synth.setPressure (m.getChannel(), m.getChannelPressureValue() / 127.0f);
        }
        else if (m.isAftertouch())
        {
            synth.setPressure (m.getChannel(), m.getAfterTouchValue() / 127.0f);
        }
        else if (m.isController())
        {
            const int cc = m.getControllerNumber();
            const float v = m.getControllerValue() / 127.0f;
            if (cc == 1) synth.setModWheel (v);
            else if (cc == 74) synth.setTimbre (m.getChannel(), v);
            else if (cc == 64) synth.setSustainPedal (v > 0.5f);
            else if (cc == 123 || cc == 120) synth.allNotesOff();
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())
        {
            synth.allNotesOff();
        }
    }
}

void WvnderAudioProcessor::runMotion (const Patch& p, int numSamples)
{
    const float dt = (float) numSamples / (float) sr;
    controlAccum += dt;
    const float step = 1.0f / 120.0f;
    int guard = 0;
    while (controlAccum >= step && guard++ < 8)
    {
        controlAccum -= step;
        for (int s = 0; s < kSystems; ++s)
            if (p.systems[(size_t) s].enabled)
                motions[s].advance (p.systems[(size_t) s], step);
    }

    if (++snapCounter >= 4)
    {
        snapCounter = 0;
        pushSnapshots();
    }
}

void WvnderAudioProcessor::pushSnapshots()
{
    const juce::SpinLock::ScopedLockType lock (snapLock);
    for (int s = 0; s < kSystems; ++s)
        snapshots[s] = motions[s].getSnapshot();
}

void WvnderAudioProcessor::autoEmit (const Patch& p, int samplesThisBlock)
{
    const double dt = (double) samplesThisBlock / sr;
    const float bpm = juce::jmax (20.0f, hostBpm.load());

    for (int s = 0; s < kSystems; ++s)
    {
        const auto& sys = p.systems[(size_t) s];
        if (! sys.enabled || ! sys.autoEmit) continue;
        const float rate = juce::jmax (0.05f, sys.emitRate) * (sys.emitSync ? bpm / 120.0f : 1.0f);
        const double interval = 1.0 / (double) rate;
        emitTimer[s] += dt;
        int guard = 0;
        while (emitTimer[s] >= interval && guard++ < 8)
        {
            emitTimer[s] -= interval;
            if (! random.chance (juce::jlimit (0.0f, 1.0f, sys.emitProbability))) continue;

            const auto& snap = motions[s].getSnapshot();
            const int count = juce::jmax (1, snap.bodyCount);
            const int body = juce::jlimit (0, count - 1, emitIndex[s]++);
            const float v = snap.bodyCount > 0 ? snap.bodies[(size_t) body].value : 0.5f;
            float note = motionToNote (v + (random.next() - 0.5f) * sys.spray, sys);
            note = juce::jlimit (0.0f, 127.0f, note);

            VoiceAttrs attrs;
            attrs.motionValue = v;
            attrs.pan = snap.bodyCount > 0 ? (snap.bodies[(size_t) body].x * 2.0f - 1.0f) : 0.0f;
            attrs.timbre = v;
            attrs.seed = (float) random.next() * 1000.0f;
            attrs.autoEmit = true;
            attrs.gateSeconds = juce::jmax (0.04f, (float) interval * juce::jmax (0.1f, sys.emitLength));

            const float velocity = juce::jlimit (0.05f, 1.0f,
                sys.emitVelocity * (0.55f + v * 0.6f) * (0.8f + random.next() * 0.35f));
            synth.startNote (p, s, (int) std::round (note), velocity, 1, attrs);
        }
    }
}

void WvnderAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    applyPending();

    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) hostBpm.store ((float) *bpm);
            hostPlaying.store (pos->getIsPlaying());
        }
    }

    const auto& p = activePatch;
    const juce::SpinLock::ScopedLockType voiceLock (synthLock);
    handleMidi (midi, p);
    runMotion (p, buffer.getNumSamples());
    if (autoEmitRun.load() || hostPlaying.load())
        autoEmit (p, buffer.getNumSamples());
    else
        for (int s = 0; s < kSystems; ++s) emitTimer[s] = 0.0;
    synth.render (buffer, 0, buffer.getNumSamples(), p, hostBpm.load());
    synth.finishBlock (buffer, p);

    voiceCount.store (synth.activeVoiceCount());
    outputRms.store (synth.lastRms());
}

void WvnderAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const auto json = patchToJson (uiPatch);
    destData.replaceAll (json.toRawUTF8(), json.getNumBytesAsUTF8());
}

void WvnderAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const juce::String text (juce::CharPointer_UTF8 ((const char*) data), sizeInBytes);
    Patch p;
    if (patchFromJson (text, p))
    {
        setPatch (p);
        currentProgram = -1;
    }
}

void WvnderAudioProcessor::runSelfTest()
{
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("wvnder-selftest");
    dir.createDirectory();
    juce::String report;
    report << "WVNDER IMMANENCE SELF-TEST\n=========================\n";

    constexpr int kTestBlock = 256;
    constexpr double testRate = 48000.0;

    auto renderTest = [&] (Patch p, int blocks, juce::AudioBuffer<float>& captured) -> std::pair<float, bool>
    {
        WvnderAudioProcessor test;
        test.prepareToPlay (testRate, kTestBlock);
        test.setAutoEmitRun (true);
        test.setPatch (p);
        juce::AudioBuffer<float> buffer (2, kTestBlock);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 0);
        float peak = 0.0f;
        bool finite = true;
        captured.setSize (2, blocks * kTestBlock, false, true, false);
        captured.clear();
        for (int b = 0; b < blocks; ++b)
        {
            buffer.clear();
            if (b == blocks * 3 / 4)
                midi.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
            test.processBlock (buffer, midi);
            midi.clear();
            for (int ch = 0; ch < 2; ++ch)
            {
                const auto* d = buffer.getReadPointer (ch);
                for (int i = 0; i < kTestBlock; ++i)
                {
                    if (! std::isfinite (d[i])) finite = false;
                    peak = juce::jmax (peak, std::abs (d[i]));
                }
                captured.copyFrom (ch, b * kTestBlock, buffer, ch, 0, kTestBlock);
            }
        }
        return { peak, finite };
    };

    auto base = factoryPreset (0);
    base.systems[0].enabled = true;
    base.systems[0].autoEmit = false;
    base.systems[1].enabled = false;
    base.systems[0].sourceMode = (int) SourceMode::Tone;
    base.systems[0].applySourceDefaults();

    juce::AudioBuffer<float> capture;
    auto r = renderTest (base, 160, capture);
    report << "preset render peak=" << juce::String (r.first, 5) << " finite=" << (r.second ? "yes" : "NO") << "\n";

    for (int s = 0; s < 5; ++s)
    {
        auto p = base;
        p.systems[0].sourceMode = s;
        p.systems[0].sourceAlgo = s == (int) SourceMode::Model ? 1 : (s == (int) SourceMode::Sample ? 1 : 0);
        p.systems[0].applySourceDefaults();
        auto res = renderTest (p, 80, capture);
        report << "source " << sourceDef (s).name << " peak=" << juce::String (res.first, 5)
               << " finite=" << (res.second ? "yes" : "NO") << "\n";
    }

    for (int m = 0; m < kNumMotionModes; ++m)
    {
        auto p = base;
        p.systems[0].mode = m;
        p.systems[0].applyMotionDefaults();
        p.systems[0].autoEmit = true;
        p.systems[0].emitRate = 6.0f;
        p.systems[0].emitProbability = 1.0f;
        auto res = renderTest (p, 60, capture);
        report << "motion " << motionDef ((MotionMode) m).name << " peak=" << juce::String (res.first, 5)
               << " finite=" << (res.second ? "yes" : "NO") << "\n";
    }

    for (int testMode : { (int) MotionMode::Crystal, (int) MotionMode::Branch })
    {
        MotionEngine engine;
        auto sp = base.systems[0];
        sp.mode = testMode;
        sp.applyMotionDefaults();
        engine.prepare (12345u, testMode);
        for (int i = 0; i < 360; ++i) engine.advance (sp, 1.0f / 120.0f);
        const auto& sn = engine.getSnapshot();
        int nonzero = 0, minX = 99, maxX = -1, minY = 99, maxY = -1;
        for (int y = 0; y < kGrid; ++y)
            for (int x = 0; x < kGrid; ++x)
                if (sn.grid[(size_t) (y * kGrid + x)] > 0.02f)
                {
                    ++nonzero; minX = juce::jmin (minX, x); maxX = juce::jmax (maxX, x);
                    minY = juce::jmin (minY, y); maxY = juce::jmax (maxY, y);
                }
        report << "shape " << motionDef ((MotionMode) testMode).name << " mode=" << sn.mode
               << " cells=" << nonzero << " box=" << minX << "," << minY << ".." << maxX << "," << maxY
               << " nodes=" << sn.nodeCount << "\n";
    }

    /* JSON round trip */
    auto restored = patchFromVar (patchToVar (base));
    report << "json name=" << restored.name << " sysA=" << restored.systems[0].name
           << " mode=" << restored.systems[0].mode << " source=" << restored.systems[0].sourceMode << "\n";

    r = renderTest (base, 300, capture);
    auto wavFile = dir.getChildFile ("selftest.wav");
    wavFile.deleteFile();
    if (auto* out = wavFile.createOutputStream().release())
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (out, testRate, 2, 24, {}, 0));
        if (writer != nullptr)
            writer->writeFromAudioSampleBuffer (capture, 0, capture.getNumSamples());
    }
    report << "wav=" << wavFile.getFullPathName() << "\n";
    report << "peak=" << juce::String (r.first, 5) << " finite=" << (r.second ? "yes" : "NO") << "\n";

    dir.getChildFile ("report.txt").replaceWithText (report);
}
} // namespace wv
