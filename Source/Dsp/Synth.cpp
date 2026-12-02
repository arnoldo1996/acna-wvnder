#include "Synth.h"

#include <algorithm>
#include <cmath>

namespace wv
{
namespace
{
constexpr float kTwoPi = 6.28318530717958647692f;

float clamp01 (float v) { return juce::jlimit (0.0f, 1.0f, v); }

float tanhDrive (float x) { return std::tanh (x); }

float softClip (float x) { return x / (1.0f + std::abs (x)); }

/* Which source parameter a modulation destination bends, per source. */
int sourceIndexForDest (int sourceMode, int dest)
{
    switch ((ModDest) dest)
    {
        case ModDest::Fm:
            return sourceMode == (int) SourceMode::Tone ? 1
                 : sourceMode == (int) SourceMode::Recoil ? 2 : -1;
        case ModDest::Symmetry:
            return sourceMode == (int) SourceMode::Tone ? 2
                 : sourceMode == (int) SourceMode::Mouth ? 1 : -1;
        case ModDest::Wavefold:
            return sourceMode == (int) SourceMode::Tone ? 4
                 : sourceMode == (int) SourceMode::Recoil ? 5
                 : sourceMode == (int) SourceMode::Model ? 4 : -1;
        case ModDest::Formant:
            return sourceMode == (int) SourceMode::Mouth ? 0 : -1;
        case ModDest::Decay:
            return sourceMode == (int) SourceMode::Model ? 2
                 : sourceMode == (int) SourceMode::Sample ? 2 : -1;
        case ModDest::SamplePos:
            return sourceMode == (int) SourceMode::Sample ? 1 : -1;
        case ModDest::Ensemble:
            return sourceMode == (int) SourceMode::Tone ? 3 : -1;
        default:
            return -1;
    }
}
} // namespace

void SynthEngine::prepare (double sampleRate, int maximumBlock, int numChannels)
{
    sr = sampleRate;
    channelsCount = juce::jmax (2, numChannels);
    juce::ignoreUnused (maximumBlock);

    /* ---- sample bank: four synthetic sources, loopable ---- */
    const int len = (int) (sr * 2.0);
    for (int s = 0; s < 4; ++s)
    {
        samples[(size_t) s].setSize (1, len, false, true, false);
        auto* d = samples[(size_t) s].getWritePointer (0);
        for (int i = 0; i < len; ++i)
        {
            const double t = (double) i / sr;
            double v = 0.0;
            if (s == 0) /* glass */
            {
                const double env = 0.35 + 0.65 * (0.5 + 0.5 * std::sin (kTwoPi * 0.23 * t));
                v = std::sin (kTwoPi * 220.0 * t) * 0.5
                  + std::sin (kTwoPi * 331.0 * t) * 0.25
                  + std::sin (kTwoPi * 553.0 * t) * 0.16
                  + std::sin (kTwoPi * 887.0 * t) * 0.09;
                v *= env;
            }
            else if (s == 1) /* choir */
            {
                const double vib = 1.0 + 0.004 * std::sin (kTwoPi * 4.7 * t);
                const double f = 196.0 * vib;
                v = std::sin (kTwoPi * f * t) * 0.5
                  + std::sin (kTwoPi * f * 2.0 * t) * 0.2
                  + std::sin (kTwoPi * f * 3.01 * t) * 0.12
                  + std::sin (kTwoPi * f * 5.02 * t) * 0.06;
                v *= 0.65 + 0.35 * std::sin (kTwoPi * 0.13 * t);
            }
            else if (s == 2) /* metal */
            {
                const double env = std::exp (-t * 0.6);
                v = std::sin (kTwoPi * 173.0 * t) * 0.3
                  + std::sin (kTwoPi * 311.0 * t) * 0.25 * env
                  + std::sin (kTwoPi * 457.7 * t) * 0.2 * env
                  + std::sin (kTwoPi * 701.3 * t) * 0.14 * env;
            }
            else /* noise texture */
            {
                const double n = (double) random.nextFloat() * 2.0 - 1.0;
                const double mod = 0.5 + 0.5 * std::sin (kTwoPi * 0.17 * t);
                v = n * 0.35 * mod + std::sin (kTwoPi * 110.0 * t) * 0.2;
            }
            d[i] = (float) v;
        }
        /* remove DC and normalise */
        float sum = 0.0f, peak = 0.0f;
        for (int i = 0; i < len; ++i) { sum += d[i]; peak = juce::jmax (peak, std::abs (d[i])); }
        const float mean = sum / (float) len;
        const float norm = peak > 1.0e-6f ? 0.8f / peak : 1.0f;
        for (int i = 0; i < len; ++i) d[i] = (d[i] - mean) * norm;
    }

    reverb.reset();
    reverb.setSampleRate (sr);
    juce::dsp::ProcessSpec spec { sr, (juce::uint32) juce::jmax (1, maximumBlock), (juce::uint32) channelsCount };
    compressor.prepare (spec);
    compressor.setThreshold (-14.0f);
    compressor.setRatio (4.0f);
    compressor.setAttack (3.0f);
    compressor.setRelease (200.0f);

    delayBuffer.setSize (2, (int) (sr * 2.0) + 4, false, true, false);
    delayWrite = 0;

    for (auto& line : spaceLines) line.fill (0.0f);
    spaceWrite.fill (0);
    spaceDamp.fill (0.0f);
    for (int i = 0; i < 4; ++i) spaceModPhase[(size_t) i] = (float) i * 0.23f;

    for (auto& line : hiveDelay) line.fill (0.0f);
    hiveWrite.fill (0);
    for (auto& ap : hiveAp) ap.fill (0.0f);
    hiveApWrite.fill (0);
    hiveLp.fill (0.0f);
    hiveHp.fill (0.0f);
    hiveModPhase = 0.0f;
    instinctEnv.fill (0.0f);
    instinctLast.fill (0.0f);
    instinctLp.fill (0.0f);

    reset();
}

void SynthEngine::reset()
{
    for (auto& v : voices) { v = Voice(); }
    for (auto& c : channels) c = ChannelState();
    delayBuffer.clear();
    delayWrite = 0;
    rmsSmoothed = 0.0f;
    modWheel = 0.0f;
    sustainPedal = false;
    for (auto& line : spaceLines) line.fill (0.0f);
    spaceWrite.fill (0);
    spaceDamp.fill (0.0f);
    for (auto& line : hiveDelay) line.fill (0.0f);
    hiveWrite.fill (0);
    for (auto& ap : hiveAp) ap.fill (0.0f);
    hiveApWrite.fill (0);
    hiveLp.fill (0.0f);
    hiveHp.fill (0.0f);
    hiveModPhase = 0.0f;
    instinctEnv.fill (0.0f);
    instinctLast.fill (0.0f);
    instinctLp.fill (0.0f);
    for (auto& m : motionSnapshots) m = {};
}

void SynthEngine::copySettings (const SystemParams& sys, const GlobalParams& g, VoiceSettings& s)
{
    s.sourceMode = sys.sourceMode;
    s.sourceAlgo = sys.sourceAlgo;
    s.filterType = sys.filter.type;
    for (int i = 0; i < kMaxSourcePrm; ++i) s.src[i] = sys.source[(size_t) i];
    s.cutoff = sys.filter.cutoff;
    s.resonance = sys.filter.resonance;
    s.fdrive = sys.filter.drive;
    s.fenv = sys.filter.envAmount;
    s.keytrack = sys.filter.keytrack;
    s.ampEnv = sys.ampEnv;
    s.env1 = sys.modEnv1;
    s.env2 = sys.modEnv2;
    s.lfo1 = sys.lfo1;
    s.lfo2 = sys.lfo2;
    s.seq = sys.seq;
    for (int i = 0; i < kModRoutes; ++i) s.mod[i] = sys.mod[(size_t) i];
    s.scale = sys.scale;
    s.root = sys.root;
    s.pitchRange = sys.pitchRange;
    s.glide = sys.glide;
    s.bendRange = sys.bendRange;
    s.gain = sys.gain;
    s.pan = sys.pan;
    s.spread = sys.spread;
    s.spray = sys.spray;
    s.sustain = sys.sustain;
    s.quantize = sys.quantize;
    s.octave = sys.octave;
    s.macro1 = g.macro1;
    s.macro2 = g.macro2;

    s.fieldEnabled = sys.field.enabled;
    s.fieldAmount = juce::jlimit (0.0f, 1.0f, sys.field.amount);
    s.fieldReach = juce::jlimit (0.05f, 1.0f, sys.field.reach);
    s.observerX = sys.field.observerX;
    s.observerY = sys.field.observerY;
    s.boundaryMorph = sys.field.boundaryMorph;
    s.boundaryScale = sys.field.boundaryScale;
    s.boundarySpin = sys.field.boundarySpin;
    s.boundaryWarp = sys.field.boundaryWarp;
    s.fieldNodes = juce::jlimit (1, kMaxVoiceNodes, sys.field.nodes);
    s.nodeSpread = juce::jlimit (0.0f, 1.0f, sys.field.spread);
    s.network = juce::jlimit (0.0f, 1.0f, sys.field.network);
    for (int i = 0; i < kMaxFieldLinks; ++i) s.fieldLinks[i] = sys.field.links[(size_t) i];
    s.fractal = sys.fractal;
}

void SynthEngine::setMotion (int systemIndex, const MotionSnapshot& snapshot)
{
    motionSnapshots[(size_t) juce::jlimit (0, kSystems - 1, systemIndex)] = snapshot;
}

void SynthEngine::startNote (const Patch& patch, int systemIndex, int midiNote, float velocity,
                             int channel, const VoiceAttrs& attrs)
{
    systemIndex = juce::jlimit (0, kSystems - 1, systemIndex);
    const auto& sys = patch.systems[(size_t) systemIndex];
    if (! sys.enabled) return;

    int slot = -1;
    const int limit = juce::jlimit (1, kMaxVoices, patch.global.voiceLimit);
    if (patch.global.mono)
    {
        for (int i = 0; i < kMaxVoices; ++i)
            if (voices[(size_t) i].active && ! voices[(size_t) i].drone)
            {
                voices[(size_t) i].releasing = true;
                voices[(size_t) i].ampStage = 3;
            }
        slot = 0;
        for (int i = 0; i < juce::jlimit (1, kMaxVoices, patch.global.voiceLimit); ++i)
            if (! voices[(size_t) i].active || ! voices[(size_t) i].drone) { slot = i; break; }
    }
    if (slot < 0)
        for (int i = 0; i < limit; ++i)
            if (! voices[(size_t) i].active) { slot = i; break; }
    if (slot < 0)
    {
        int quietest = 0;
        float lowest = 1.0e9f;
        for (int i = 0; i < limit; ++i)
        {
            const auto& v = voices[(size_t) i];
            if (v.drone) continue;
            const float score = v.ampLevel * (v.releasing ? 0.2f : 1.0f) + v.age * 0.0001f;
            if (score < lowest) { lowest = score; quietest = i; }
        }
        slot = quietest;
    }

    auto& v = voices[(size_t) slot];
    v = Voice();
    v.active = true;
    v.system = systemIndex;
    v.channel = juce::jlimit (1, 16, channel);
    v.midiNote = juce::jlimit (0, 127, midiNote);
    v.velocity = juce::jlimit (0.02f, 1.0f, velocity);
    v.pitch = v.targetPitch = (float) v.midiNote;
    v.velocityValue = v.velocity;
    v.pressure = channels[(size_t) (v.channel - 1)].pressure;
    v.timbre = channels[(size_t) (v.channel - 1)].timbre;
    v.bend = channels[(size_t) (v.channel - 1)].bend;
    v.motionValue = attrs.motionValue;
    v.panAttr = attrs.pan;
    v.timbreAttr = attrs.timbre;
    v.seed = attrs.seed;
    v.bodyIndex = juce::jmax (0, attrs.bodyIndex);
    random.setSeed ((juce::int64) (attrs.seed * 100000.0f + (float) midiNote * 17.0f + (float) slot));
    v.spray = random.nextFloat();
    v.randomPhase = random.nextFloat() * kTwoPi;
    v.lfoPhase1 = random.nextDouble();
    v.lfoPhase2 = random.nextDouble();
    v.lfoRand1 = v.lfoRandTarget1 = random.nextFloat();
    v.lfoRand2 = v.lfoRandTarget2 = random.nextFloat();
    copySettings (sys, patch.global, v.settings);
    v.autoNote = attrs.autoEmit;
    v.drone = attrs.drone;
    v.gateSamples = attrs.gateSeconds > 0.0f ? attrs.gateSeconds * (float) sr : 0.0f;

    v.ampLevel = 0.0f;
    v.ampStage = 0;
    v.env1Level = v.env2Level = 0.0f;
    v.env1Stage = v.env2Stage = 0;
    v.filtEnv = 1.0f;
    v.ctrlCounter = 0;

    v.nodeCount = v.settings.fieldEnabled ? juce::jlimit (1, kMaxVoiceNodes, v.settings.fieldNodes) : 1;
    const float spread = v.settings.nodeSpread;
    for (int n = 0; n < kMaxVoiceNodes; ++n)
    {
        auto& node = v.nodes[(size_t) n];
        node = NodeState();
        node.phaseA = random.nextDouble();
        node.phaseB = random.nextDouble();
        node.phaseSub = 0.0;
        node.field = v.motionValue;
        node.gain = 1.0f / std::sqrt ((float) juce::jmax (1, v.nodeCount));
        node.fPhaseA = random.nextFloat();
        node.fPhaseB = random.nextFloat();
        node.fxA = 0.1 + 0.035 * (double) n;
        node.fyA = 0.1 - 0.02 * (double) n;
        node.fxB = 0.2 + 0.03 * (double) n;
        node.fyB = 0.2 - 0.015 * (double) n;
        if (n < v.nodeCount)
        {
            const float t = v.nodeCount > 1 ? ((float) n / (float) (v.nodeCount - 1) - 0.5f) : 0.0f;
            node.pan = juce::jlimit (-1.0f, 1.0f, t * spread * 1.2f + (random.nextFloat() - 0.5f) * 0.08f);
            node.detune = t * spread * 38.0f + (random.nextFloat() - 0.5f) * spread * 6.0f;
        }

        if (v.settings.sourceMode == (int) SourceMode::Model && v.settings.sourceAlgo == 1)
        {
            /* initial pluck excitation */
            const float freq = 440.0f * std::pow (2.0f, (v.pitch - 69.0f) / 12.0f);
            node.delayLength = juce::jlimit (4.0f, 4090.0f, (float) sr / juce::jmax (20.0f, freq));
            for (int i = 0; i < (int) node.delayLength; ++i)
                node.delay[(size_t) i] = (random.nextFloat() * 2.0f - 1.0f) * (0.4f + attrs.motionValue * 0.5f);
            node.delayWrite = 0;
        }
    }

    const float pan = juce::jlimit (-1.0f, 1.0f, sys.pan + attrs.pan + (random.nextFloat() - 0.5f) * sys.spread);
    const float angle = (pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
    v.panL = std::cos (angle);
    v.panR = std::sin (angle);
    refreshField (v);
}

void SynthEngine::stopNote (int channel, int midiNote)
{
    for (auto& v : voices)
    {
        if (! v.active || v.releasing) continue;
        if (v.autoNote) continue;
        if (v.drone) continue;
        if (v.channel == channel && v.midiNote == midiNote)
        {
            if (sustainPedal) { v.heldByPedal = true; continue; }
            v.releasing = true;
            v.ampStage = 3;
        }
    }
}

void SynthEngine::stopAutoNotes()
{
    for (auto& v : voices)
        if (v.active && v.autoNote && ! v.releasing)
        {
            v.releasing = true;
            v.ampStage = 3;
        }
}

void SynthEngine::allNotesOff()
{
    for (auto& v : voices)
        if (v.active)
        {
            v.releasing = true;
            v.ampStage = 3;
            v.gateSamples = 0.0f;
        }
}

void SynthEngine::startDrone (const Patch& patch, int systemIndex, int midiNote, float velocity)
{
    systemIndex = juce::jlimit (0, kSystems - 1, systemIndex);
    for (auto& v : voices)
        if (v.active && v.drone && ! v.releasing && v.system == systemIndex)
        {
            v.targetPitch = (float) juce::jlimit (0, 127, midiNote);
            v.midiNote = juce::jlimit (0, 127, midiNote);
            return;
        }

    VoiceAttrs attrs;
    attrs.drone = true;
    attrs.autoEmit = false;
    attrs.gateSeconds = 0.0f;
    attrs.motionValue = 0.5f;
    attrs.bodyIndex = 0;
    attrs.seed = (float) random.nextFloat() * 1000.0f;
    attrs.pan = (systemIndex == 0 ? -1.0f : 1.0f) * patch.global.drone.spread * 0.35f;
    startNote (patch, systemIndex, midiNote, velocity, 1, attrs);

    for (auto& v : voices)
        if (v.active && v.drone && v.system == systemIndex)
        {
            v.droneLevel = juce::jlimit (0.0f, 1.5f, patch.global.drone.level);
            break;
        }
}

void SynthEngine::setDroneNote (int systemIndex, int midiNote)
{
    systemIndex = juce::jlimit (0, kSystems - 1, systemIndex);
    for (auto& v : voices)
        if (v.active && v.drone && ! v.releasing && v.system == systemIndex)
        {
            v.targetPitch = (float) juce::jlimit (0, 127, midiNote);
            v.midiNote = juce::jlimit (0, 127, midiNote);
            return;
        }
}

void SynthEngine::stopDrone (int systemIndex)
{
    systemIndex = juce::jlimit (0, kSystems - 1, systemIndex);
    for (auto& v : voices)
        if (v.active && v.drone && v.system == systemIndex)
        {
            v.drone = false;
            v.releasing = true;
            v.ampStage = 3;
            v.gateSamples = 0.0f;
        }
}

void SynthEngine::setPitchBend (int channel, float value01)
{
    channel = juce::jlimit (1, 16, channel);
    channels[(size_t) (channel - 1)].bend = juce::jlimit (-1.0f, 1.0f, value01);
    for (auto& v : voices)
        if (v.active && v.channel == channel) v.bend = value01;
}

void SynthEngine::setPressure (int channel, float value01)
{
    channel = juce::jlimit (1, 16, channel);
    channels[(size_t) (channel - 1)].pressure = juce::jlimit (0.0f, 1.0f, value01);
    for (auto& v : voices)
        if (v.active && v.channel == channel) v.pressure = value01;
}

void SynthEngine::setTimbre (int channel, float value01)
{
    channel = juce::jlimit (1, 16, channel);
    channels[(size_t) (channel - 1)].timbre = juce::jlimit (0.0f, 1.0f, value01);
    for (auto& v : voices)
        if (v.active && v.channel == channel) v.timbre = value01;
}

void SynthEngine::setModWheel (float value01) { modWheel = juce::jlimit (0.0f, 1.0f, value01); }

void SynthEngine::setSustainPedal (bool down)
{
    sustainPedal = down;
    if (! down)
        for (auto& v : voices)
            if (v.active && v.heldByPedal && ! v.autoNote)
            {
                v.releasing = true;
                v.ampStage = 3;
            }
}

int SynthEngine::activeVoiceCount() const
{
    int n = 0;
    for (const auto& v : voices) if (v.active) ++n;
    return n;
}

float SynthEngine::noise() { return random.nextFloat() * 2.0f - 1.0f; }

float SynthEngine::polyBlep (double t, double dt)
{
    if (t < dt)
    {
        t /= dt;
        return (float) (t + t - t * t - 1.0);
    }
    if (t > 1.0 - dt)
    {
        t = (t - 1.0) / dt;
        return (float) (t * t + t + t + 1.0);
    }
    return 0.0f;
}

float SynthEngine::wt (float morph, double phase, double inc)
{
    phase -= std::floor (phase);
    const double t = phase;
    const float saw = (float) (2.0 * t - 1.0) - polyBlep (t, inc);
    const float tri = (float) (1.0 - 4.0 * std::abs (t - 0.5));
    const float sq = (t < 0.5 ? 1.0f : -1.0f) + polyBlep (t, inc) - polyBlep (std::fmod (t + 0.5, 1.0), inc);
    const float sine = (float) std::sin (t * 2.0 * juce::MathConstants<double>::pi);

    morph = juce::jlimit (0.0f, 1.0f, morph);
    if (morph < 0.3333f)
    {
        const float m = morph / 0.3333f;
        return sine * (1.0f - m) + tri * m;
    }
    if (morph < 0.6666f)
    {
        const float m = (morph - 0.3333f) / 0.3333f;
        return tri * (1.0f - m) + saw * m;
    }
    const float m = (morph - 0.6666f) / 0.3334f;
    return saw * (1.0f - m) + sq * m;
}

float SynthEngine::sampleAt (int source, float position) const
{
    source = juce::jlimit (0, 3, source);
    const auto& buf = samples[(size_t) source];
    if (buf.getNumSamples() < 2) return 0.0f;
    const float len = (float) buf.getNumSamples();
    position -= std::floor (position / len) * len;
    const int i0 = (int) position;
    const int i1 = (i0 + 1) % buf.getNumSamples();
    const float t = position - (float) i0;
    const auto* d = buf.getReadPointer (0);
    return d[i0] * (1.0f - t) + d[i1] * t;
}

float SynthEngine::envTick (float level, int& stage, const EnvParams& env, bool gate, float sampleRate, bool looping)
{
    const float a = juce::jmax (0.001f, env.attack);
    const float d = juce::jmax (0.002f, env.decay);
    const float r = juce::jmax (0.005f, env.release);
    const float s = juce::jlimit (0.0f, 1.0f, env.sustain);

    if (looping && stage == 2 && level <= s + 1.0e-4f)
        stage = 0;

    if (stage == 0)
    {
        level += 1.0f / (a * sampleRate);
        if (level >= 1.0f) { level = 1.0f; stage = 1; }
    }
    else if (stage == 1)
    {
        level += (s - level) * (1.0f / juce::jmax (1.0f, d * sampleRate * 0.25f));
        if (std::abs (level - s) < 1.0e-4f) { level = s; stage = 2; }
    }
    else if (stage == 2)
    {
        level = s;
    }
    else
    {
        level -= level * (1.0f / juce::jmax (1.0f, r * sampleRate * 0.2f));
        if (level < 1.0e-4f) level = 0.0f;
    }

    if (! gate && stage < 3) stage = 3;
    return level;
}

float SynthEngine::lfoTick (double& phase, const LfoParams& lfo, float bpm, float sampleRate,
                            float& randA, float& randB)
{
    float rate = juce::jmax (0.01f, lfo.rate);
    if (lfo.sync) rate = rate * juce::jmax (0.2f, bpm) / 60.0f;
    phase += (double) rate / (double) sampleRate;
    if (phase >= 1.0) { phase -= std::floor (phase); randA = randB; randB = random.nextFloat(); }

    const double p = phase + (double) lfo.phase;
    float v = 0.0f;
    switch ((LfoShape) juce::jlimit (0, 5, lfo.shape))
    {
        case LfoShape::Sine:     v = (float) std::sin (p * 2.0 * juce::MathConstants<double>::pi); break;
        case LfoShape::Triangle: v = (float) (1.0 - 4.0 * std::abs (std::fmod (p, 1.0) - 0.5)); break;
        case LfoShape::Saw:      v = (float) (2.0 * std::fmod (p, 1.0) - 1.0); break;
        case LfoShape::Square:   v = std::fmod (p, 1.0) < 0.5 ? 1.0f : -1.0f; break;
        case LfoShape::Random:   v = randB * 2.0f - 1.0f; break;
        case LfoShape::Perlin:
        default:
        {
            const float t = (float) std::fmod (p, 1.0);
            const float sm = t * t * (3.0f - 2.0f * t);
            v = (randA * (1.0f - sm) + randB * sm) * 2.0f - 1.0f;
            break;
        }
    }
    v *= 1.0f - lfo.noise * 0.5f;
    v += (random.nextFloat() * 2.0f - 1.0f) * lfo.noise * 0.3f;
    return v;
}

float SynthEngine::sourceSample (Voice& v, NodeState& n, const VoiceSettings& s, const float* x, float freq, float sampleRate)
{
    const double inc = (double) freq / sampleRate;
    switch ((SourceMode) s.sourceMode)
    {
        case SourceMode::Tone:
        {
            const int algo = s.sourceAlgo;
            n.phaseA += inc; n.phaseA -= std::floor (n.phaseA);
            const double fmInc = inc * (1.0 + std::floor (x[1] * 3.0f) + (algo == 2 ? 1.0 : 0.0));
            n.phaseB += fmInc; n.phaseB -= std::floor (n.phaseB);
            const float fm = (float) std::sin (n.phaseB * 2.0 * juce::MathConstants<double>::pi) * x[1] * 3.0f;

            double p = n.phaseA + fm * 0.15;
            p -= std::floor (p);
            const float sym = juce::jlimit (0.0f, 1.0f, x[2]);
            if (sym < 0.49f || sym > 0.51f || algo == 2)
            {
                const double e = std::pow (2.0, (double) (sym - 0.5f) * 3.0 + (algo == 2 ? 0.6 : 0.0));
                p = std::pow (p, e);
            }
            float base = wt (x[0], p, inc);
            float ens = x[3];
            if (algo == 1) ens = juce::jmax (ens, 0.45f);
            if (ens > 0.01f)
                base = base * (1.0f - ens * 0.5f)
                     + wt (x[0], p + 0.004, inc) * ens * 0.25f
                     + wt (x[0], p - 0.004, inc) * ens * 0.25f;
            const float fold = x[4];
            if (fold > 0.01f) base = base * (1.0f - fold) + std::sin (base * (1.0f + fold * 10.0f)) * fold;
            base = tanhDrive (base + n.fb1 * x[5] * 0.9f);
            n.fb1 = base * 0.85f;
            n.phaseSub += inc * 0.5; n.phaseSub -= std::floor (n.phaseSub);
            const float sub = (float) std::sin (n.phaseSub * 2.0 * juce::MathConstants<double>::pi);
            return (base * (0.7f + x[6] * 0.3f) + sub * x[8] * 0.4f) * (0.4f + x[9] * 0.9f);
        }
        case SourceMode::Model:
        {
            float out = 0.0f;
            if (s.sourceAlgo == 1)
            {
                const float targetLen = juce::jlimit (4.0f, 4090.0f, sampleRate / juce::jmax (20.0f, freq));
                n.delayLength += (targetLen - n.delayLength) * 0.004f;
                float rd = (float) n.delayWrite - n.delayLength;
                if (rd < 0.0f) rd += 4096.0f;
                const int i0 = (int) rd % 4096;
                const int i1 = (i0 + 1) % 4096;
                const float frac = rd - std::floor (rd);
                const float delayed = n.delay[(size_t) i0] * (1.0f - frac) + n.delay[(size_t) i1] * frac;
                const float excite = (random.nextFloat() * 2.0f - 1.0f) * x[0] * 0.05f + v.velocity * 0.002f;
                const float fb = 0.90f + x[2] * 0.095f;
                n.delayFilter += (delayed - n.delayFilter) * (0.05f + x[1] * 0.4f);
                const float write = tanhDrive (excite + n.delayFilter * fb) * (1.0f - x[6] * 0.2f);
                n.delay[(size_t) n.delayWrite] = write;
                n.delayWrite = (n.delayWrite + 1) % 4096;
                out = write;
                if (x[4] > 0.01f) out = tanhDrive (out * (1.0f + x[4] * 6.0f));
                out *= (0.4f + x[3] * 0.6f);
            }
            else
            {
                const float ratios[4] = { 1.0f, 2.01f + x[3] * 0.08f, 3.03f, 4.07f + x[3] * 0.2f };
                float exc = (random.nextFloat() * 2.0f - 1.0f) * x[0] * 0.12f + v.velocity * 0.02f;
                if (v.age < 0.03f) exc += (random.nextFloat() * 2.0f - 1.0f) * 0.5f;
                float sum = 0.0f;
                for (int i = 0; i < 4; ++i)
                {
                    const float q = 6.0f + x[7] * 24.0f - (float) i * 1.2f;
                    if (v.ctrlCounter == 0) n.ring[(size_t) i].set (freq * ratios[i] * (0.8f + x[1] * 0.5f), q, sampleRate);
                    float lp, bp, hp;
                    n.ring[(size_t) i].process (exc, lp, bp, hp);
                    sum += bp / (1.0f + (float) i * 0.7f);
                }
                out = tanhDrive (sum * (2.0f + x[6] * 3.0f) + n.fb1 * 0.1f);
                n.fb1 = out * 0.8f;
                if (x[8] > 0.01f) out = tanhDrive (out * (1.0f + x[8] * 4.0f));
            }
            return out * (s.sourceAlgo == 1 ? 8.0f : 2.0f) * (0.4f + x[9] * 0.9f);
        }
        case SourceMode::Recoil:
        {
            const int algo = s.sourceAlgo;
            n.phaseA += inc; n.phaseA -= std::floor (n.phaseA);
            n.phaseB += inc * (1.004 + x[7] * 0.02 + (algo == 2 ? 0.006 : 0.0)); n.phaseB -= std::floor (n.phaseB);
            const float a = (float) std::sin (n.phaseA * 2.0 * juce::MathConstants<double>::pi);
            const float b = (float) std::sin (n.phaseB * 2.0 * juce::MathConstants<double>::pi);
            const float fb = (algo == 2 ? 0.995f : 0.98f) * (0.25f + x[1] * 0.75f);
            const float cross = x[2] * (algo == 1 ? 0.95f : 0.6f);
            const float n1 = tanhDrive (a + n.fb1 * fb + n.fb2 * cross);
            const float n2 = tanhDrive (b - n.fb2 * fb + n.fb1 * cross);
            n.fb1 = n1 * (0.6f + x[0] * 0.35f) * (1.0f - x[6] * 0.1f);
            n.fb2 = n2 * (0.6f + x[0] * 0.35f) * (1.0f - x[6] * 0.1f);
            float out = algo == 1 ? (n1 * 0.35f + n2 * 0.65f) : (n1 + n2) * 0.5f;
            if (x[5] > 0.01f) out = out * (1.0f - x[5]) + std::sin (out * (1.0f + x[5] * 8.0f)) * x[5];
            out = tanhDrive (out * (1.0f + x[8] * 3.0f));
            return out * (0.5f + x[4] * 0.5f) * (0.4f + x[9] * 0.9f);
        }
        case SourceMode::Mouth:
        {
            const bool whisper = s.sourceAlgo == 1;
            const bool throat = s.sourceAlgo == 2;
            n.phaseA += inc; n.phaseA -= std::floor (n.phaseA);
            const double ph = n.phaseA;
            const float glottal = (float) (2.0 * std::abs (std::sin (ph * juce::MathConstants<double>::pi)) - 1.0);
            float src = std::pow (0.5f + 0.5f * glottal, 1.0f + x[1] * 5.0f);
            if (whisper) src = src * 0.25f + (random.nextFloat() * 2.0f - 1.0f) * 0.55f;
            src += (random.nextFloat() * 2.0f - 1.0f) * x[2] * 0.35f;
            src += (random.nextFloat() * 2.0f - 1.0f) * x[8] * 0.15f;
            const float growlAmt = juce::jlimit (0.0f, 1.0f, x[4] + (throat ? 0.25f : 0.0f));
            const float growlMod = 0.5f + 0.5f * (float) std::sin (v.age * 2.0 * juce::MathConstants<double>::pi * 28.0f);
            src *= (1.0f - growlAmt * 0.4f) + growlAmt * 0.4f * growlMod;
            src *= 1.0f + 0.06f * x[7] * (float) std::sin (v.age * 2.0 * juce::MathConstants<double>::pi * 5.2f);

            static const float vowels[5][3] = {
                { 800.0f, 1150.0f, 2900.0f }, { 400.0f, 1600.0f, 2700.0f },
                { 300.0f, 2300.0f, 3000.0f }, { 450.0f, 800.0f, 2830.0f },
                { 350.0f, 600.0f, 2700.0f }
            };
            const float vp = juce::jlimit (0.0f, 0.999f, x[0]) * 4.0f;
            const int vi = (int) vp;
            const int vj = juce::jmin (4, vi + 1);
            const float vt = vp - (float) vi;
            const float fscale = (0.55f + x[3] * 1.0f) * (1.0f + x[5] * 0.25f) * (throat ? 0.72f : 1.0f);
            float out = 0.0f;
            for (int i = 0; i < 3; ++i)
            {
                const float f = (vowels[vi][i] * (1.0f - vt) + vowels[vj][i] * vt) * fscale * (0.8f + x[6] * 0.4f);
                if (v.ctrlCounter == 0) n.formant[(size_t) i].set (f, 4.0f + x[3] * 12.0f, sampleRate);
                float lp, bp, hp;
                n.formant[(size_t) i].process (src, lp, bp, hp);
                out += bp * (0.7f - (float) i * 0.15f);
            }
            return out * 2.0f * (0.4f + x[9] * 0.9f);
        }
        case SourceMode::Fractal:
        {
            const auto& f = s.fractal;
            ++n.fCounter;
            const double cxa = ((double) f.x * 2.0 - 1.0) * 2.2;
            const double cya = ((double) f.y * 2.0 - 1.0) * 1.4;
            const double cxb = ((double) f.x2 * 2.0 - 1.0) * 2.2;
            const double cyb = ((double) f.y2 * 2.0 - 1.0) * 1.4;
            const int stride = 1 + (int) ((1.0f - juce::jlimit (0.0f, 1.0f, f.speed)) * 7.0f);

            auto advance = [&] (double& zx, double& zy, double& prev, float& phase,
                                float& env, int map, double ccx, double ccy, float incStep,
                                float& radiusCache, float& angleCache)
            {
                if ((n.fCounter % stride) == 0)
                {
                    prev = zx;
                    fractal::step (map, zx, zy, ccx, ccy, phase);
                    double r = std::sqrt (zx * zx + zy * zy);
                    if (! std::isfinite (r)) { zx = ccx; zy = ccy; r = 0.0; }

                    if (r > 4.0)
                    {
                        switch (juce::jlimit (0, 3, f.escape))
                        {
                            case 0: env *= 0.94f; break;
                            case 1: zx = ccx; zy = ccy; env = 1.0f; prev = zx; break;
                            case 2:
                                zx = juce::jlimit (-2.0, 2.0, zx);
                                zy = juce::jlimit (-2.0, 2.0, zy);
                                break;
                            default:
                                zx = std::fmod (zx + 4.0, 8.0) - 4.0;
                                zy = std::fmod (zy + 4.0, 8.0) - 4.0;
                                break;
                        }
                    }

                    switch (juce::jlimit (0, 9, f.trajectory))
                    {
                        case 1: if (r > 3.0) { zx = ccx; zy = ccy; } break;
                        case 2:
                            zx = juce::jlimit (-2.5, 2.5, zx);
                            zy = juce::jlimit (-2.5, 2.5, zy);
                            break;
                        case 3: zy = -zy; break;
                        case 4: if (r > 3.0) { zx = ccx; zy = ccy; env = 1.0f; } break;
                        case 5: if ((n.fCounter & 511) != 0) { zx = prev; zy = prev * 0.7; } break;
                        case 6: if ((n.fCounter & 127) == 0) { zx = ccx; zy = ccy; } break;
                        case 8: if (r > 2.0) phase = -phase; break;
                        default: break;
                    }

                    radiusCache = (float) std::sqrt (zx * zx + zy * zy) + 1.0e-5f;
                    angleCache = (float) std::atan2 (zy, zx);
                }

                env *= 0.99985f;
                env = juce::jlimit (0.05f, 1.0f, env);
                phase += incStep;
                phase -= std::floor (phase);
            };

            auto sound = [&] (double zx, double zy, double prev, float phase, float env,
                              float rr, float ang) -> float
            {
                const float deriv = std::tanh ((float) (zx - prev) * 7.0f + (float) (zy - prev) * 3.0f);
                const float body = (float) std::sin (phase * 2.0 * juce::MathConstants<double>::pi);
                const float angle = (float) std::sin (ang * 2.0 + phase * 2.0 * juce::MathConstants<double>::pi)
                                  * (0.35f + 0.65f * std::tanh (rr));
                const float radius = std::tanh (rr - 0.9f);
                const float scanPhase = juce::jlimit (0.0f, 1.0f, 0.5f + 0.5f * (float) std::sin (
                    phase * 2.0 * juce::MathConstants<double>::pi + rr * 1.7f));
                const float scan = (float) std::sin (scanPhase * 2.0 * juce::MathConstants<double>::pi);
                const float sync = (phase < 0.5f ? 1.0f : -1.0f) * (0.6f + 0.4f * std::tanh (rr));
                float sum = body * f.algo[0] + deriv * f.algo[1] + angle * f.algo[2]
                          + radius * f.algo[3] + scan * f.algo[4] + sync * f.algo[5];
                const float norm = juce::jmax (0.25f, f.algo[0] + f.algo[1] + f.algo[2]
                                                    + f.algo[3] + f.algo[4] + f.algo[5]);
                sum /= norm;
                return sum * env;
            };

            const float incA = (float) inc * (1.0f + f.xfm * n.fOutB * 0.35f + f.xpm * n.fOutB * 0.08f);
            const float incB = (float) inc * (1.0f + f.xfm * n.fOutA * 0.35f + f.xpm * n.fOutA * 0.08f);

            advance (n.fxA, n.fyA, n.fPrevA, n.fPhaseA, n.fEnvA, f.mapA, cxa, cya, incA,
                     n.fRadiusA, n.fAngleA);
            n.fOutA = sound (n.fxA, n.fyA, n.fPrevA, n.fPhaseA, n.fEnvA, n.fRadiusA, n.fAngleA);
            advance (n.fxB, n.fyB, n.fPrevB, n.fPhaseB, n.fEnvB, f.mapB, cxb, cyb, incB,
                     n.fRadiusB, n.fAngleB);
            n.fOutB = sound (n.fxB, n.fyB, n.fPrevB, n.fPhaseB, n.fEnvB, n.fRadiusB, n.fAngleB);

            n.fOrbit = std::tanh (n.fRadiusA - 1.0f);
            n.fPan = (n.fOutA - n.fOutB) * f.width;

            float out = n.fOutA * (1.0f - f.mix) + n.fOutB * f.mix;
            out += n.fFb * f.feedback;
            out = tanhDrive (out * 1.6f);
            n.fFb = out * 0.55f;
            return out;
        }
        case SourceMode::Sample:
        default:
        {
            const int slot = juce::jlimit (0, 3, (int) std::round (x[0]));
            const float speed = (x[3] - 0.5f) * 2.0f;
            const float rate = (freq / 261.6256f) * (0.5f + std::abs (speed));
            const float start = juce::jlimit (0.0f, 0.98f, x[1]);
            const float length = juce::jlimit (0.02f, 1.0f, x[2]);
            float out = 0.0f;
            if (s.sourceAlgo == 1) /* granular */
            {
                const float grainRate = 2.0f + x[4] * 40.0f;
                n.grainPhase += grainRate / sampleRate;
                if (n.grainPhase >= 1.0f)
                {
                    n.grainPhase -= 1.0f;
                    n.grainPos = start + random.nextFloat() * length * (0.2f + x[6]);
                    n.grainCount = (int) ((0.005f + x[5] * 0.2f) * sampleRate);
                    if (n.grainCount < 16) n.grainCount = 16;
                    n.samplePos = 0.0f;
                }
                const float env = (float) std::sin (juce::MathConstants<double>::pi * juce::jlimit (0.0, 1.0, (double) n.samplePos / (double) juce::jmax (1, n.grainCount)));
                out = sampleAt (slot, (n.grainPos + n.samplePos * rate / (float) sampleRate) * (float) samples[(size_t) slot].getNumSamples()) * env;
                n.samplePos += 1.0f;
            }
            else if (s.sourceAlgo == 2) /* scrub */
            {
                n.scrubPhase += (0.02f + x[4] * 0.4f) / sampleRate * (speed < 0.0f ? -1.0f : 1.0f);
                const float pos = start + (0.5f + 0.5f * (float) std::sin (n.scrubPhase * 2.0 * juce::MathConstants<double>::pi)) * length;
                out = sampleAt (slot, pos * (float) samples[(size_t) slot].getNumSamples());
            }
            else
            {
                n.samplePos += rate / (float) sampleRate * (speed < 0.0f ? -1.0f : 1.0f);
                float pos = start + std::fmod (n.samplePos, juce::jmax (0.001f, length));
                if (pos < 0.0f) pos += length;
                out = sampleAt (slot, pos * (float) samples[(size_t) slot].getNumSamples());
            }
            return out * (0.5f + x[9] * 0.6f);
        }
    }
}

void SynthEngine::renderVoiceSample (Voice& v, const VoiceSettings& s, double bpm, float& outL, float& outR)
{
    outL = outR = 0.0f;
    const float sampleRate = (float) sr;
    v.age += 1.0f / sampleRate;
    v.ctrlCounter = (v.ctrlCounter + 1) & 31;

    /* glide */
    if (s.glide > 0.001f)
        v.pitch += (v.targetPitch - v.pitch) * (1.0f / (s.glide * sampleRate + 1.0f));
    else
        v.pitch = v.targetPitch;

    const float bend = juce::jlimit (-1.0f, 1.0f, v.bend);
    const float freq = 440.0f * std::pow (2.0f, (v.pitch + bend * s.bendRange - 69.0f) / 12.0f);

    /* voice-wide modulation */
    float mods[(int) ModDest::Ensemble + 1] {};
    const float l1 = lfoTick (v.lfoPhase1, s.lfo1, (float) bpm, sampleRate, v.lfoRand1, v.lfoRandTarget1) * s.lfo1.amount;
    const float l2 = lfoTick (v.lfoPhase2, s.lfo2, (float) bpm, sampleRate, v.lfoRand2, v.lfoRandTarget2) * s.lfo2.amount;
    const bool gate = ! v.releasing;
    const float e1 = envTick (v.env1Level, v.env1Stage, s.env1, gate, sampleRate, s.env1.repeat);
    const float e2 = envTick (v.env2Level, v.env2Stage, s.env2, gate, sampleRate, s.env2.repeat);
    v.env1Level = e1; v.env2Level = e2;
    const int seqStep = ((int) (v.age * juce::jmax (0.1f, s.seq.rate))) % juce::jlimit (1, kSeqSteps, s.seq.steps);
    const float seq = s.seq.values[(size_t) juce::jlimit (0, kSeqSteps - 1, seqStep)];
    const float keyTrack = juce::jlimit (-1.0f, 1.0f, (v.pitch - 60.0f) / 48.0f);

    auto srcValue = [&] (int src) -> float
    {
        switch ((ModSource) src)
        {
            case ModSource::Lfo1:     return l1;
            case ModSource::Lfo2:     return l2;
            case ModSource::Env1:     return e1 * 2.0f - 1.0f;
            case ModSource::Env2:     return e2 * 2.0f - 1.0f;
            case ModSource::Seq:      return seq * 2.0f - 1.0f;
            case ModSource::Spray:    return v.spray * 2.0f - 1.0f;
            case ModSource::Velocity: return v.velocityValue * 2.0f - 1.0f;
            case ModSource::Pressure: return v.pressure * 2.0f - 1.0f;
            case ModSource::Timbre:   return v.timbre * 2.0f - 1.0f;
            case ModSource::Bend:     return bend;
            case ModSource::ModWheel: return modWheel * 2.0f - 1.0f;
            case ModSource::KeyTrack: return keyTrack;
            case ModSource::Macro1:   return s.macro1 * 2.0f - 1.0f;
            case ModSource::Macro2:   return s.macro2 * 2.0f - 1.0f;
            default: return 0.0f;
        }
    };

    for (const auto& r : s.mod)
    {
        if (r.dest < 0 || r.dest > (int) ModDest::Ensemble) continue;
        mods[r.dest] += srcValue (r.src) * r.amount;
    }
    /* MPE expression subtly opens the source when it is not explicitly routed */
    mods[(int) ModDest::Cutoff] += (v.pressure - 0.5f) * 0.08f;

    const float envAmt = juce::jlimit (0.0f, 1.0f, s.fenv);
    v.filtEnv *= (float) std::exp (-1.0f / juce::jmax (1.0f, s.ampEnv.decay * sampleRate * 0.5f));

    const float bright = s.sourceMode == (int) SourceMode::Recoil ? s.src[4]
                       : s.sourceMode == (int) SourceMode::Mouth ? s.src[3]
                       : s.sourceMode == (int) SourceMode::Sample ? s.src[7]
                       : s.src[6];

    const int nodes = juce::jlimit (1, kMaxVoiceNodes, v.nodeCount);
    float accL = 0.0f, accR = 0.0f;

    for (int ni = 0; ni < nodes; ++ni)
    {
        auto& n = v.nodes[(size_t) ni];

        /* Each node reads the Field independently. */
        float nm[(int) ModDest::Ensemble + 1] {};
        for (int d = 0; d <= (int) ModDest::Ensemble; ++d) nm[d] = mods[d];
        if (s.fieldEnabled)
        {
            const float fv = n.field * 2.0f - 1.0f;
            for (int i = 0; i < kMaxFieldLinks; ++i)
            {
                const auto& link = s.fieldLinks[i];
                if (link.dest <= 0 || link.dest > (int) ModDest::Ensemble || link.depth <= 0.0f) continue;
                nm[link.dest] += fv * link.depth * s.fieldAmount;
            }
        }

        /* Fold the node mods into the source's own timbre controls. */
        float x[kMaxSourcePrm];
        for (int i = 0; i < kMaxSourcePrm; ++i) x[i] = s.src[i];
        for (int d = 1; d <= (int) ModDest::Ensemble; ++d)
        {
            const int idx = sourceIndexForDest (s.sourceMode, d);
            if (idx >= 0) x[idx] = juce::jlimit (0.0f, 1.0f, x[idx] + nm[d] * 0.45f);
        }

        const float nodeFreq = freq * std::pow (2.0f, (n.detune + nm[(int) ModDest::Pitch] * 200.0f) / 1200.0f);
        float srcOut = sourceSample (v, n, s, x, juce::jlimit (8.0f, sampleRate * 0.45f, nodeFreq), sampleRate);

        if (s.sourceMode == (int) SourceMode::Fractal)
            nm[(int) ModDest::Cutoff] += n.fOrbit * s.fractal.orbitToFilter * 0.8f;

        /* Network: every node reaches into its neighbour before filtering. */
        if (s.network > 0.001f)
        {
            const auto& neighbour = v.nodes[(size_t) ((ni + nodes - 1) % nodes)];
            srcOut = tanhDrive (srcOut + neighbour.lastOut * s.network * 1.4f);
        }

        if (bright < 0.99f)
        {
            if (v.ctrlCounter == 0) n.preFilter.set (juce::jlimit (180.0f, sampleRate * 0.4f, nodeFreq * (1.5f + bright * 8.0f)), 0.7f, sampleRate);
            float lp, bp, hp;
            n.preFilter.process (srcOut, lp, bp, hp);
            srcOut = lp;
        }

        const float cutoffMod = std::pow (2.0f, nm[(int) ModDest::Cutoff] * 3.0f);
        const float cutoff = juce::jlimit (30.0f, sampleRate * 0.45f,
                                           s.cutoff * cutoffMod * (1.0f + envAmt * v.filtEnv * 3.5f)
                                           * std::pow (2.0f, keyTrack * s.keytrack));
        const float res = juce::jlimit (0.5f, 24.0f, 0.65f + (s.resonance + nm[(int) ModDest::Resonance] * 0.5f) * 18.0f);
        if (v.ctrlCounter == 0)
        {
            n.filt1.set (cutoff, res, sampleRate);
            if (s.filterType == (int) FilterType::LP24) n.filt2.set (cutoff, res * 0.7f, sampleRate);
        }
        float lp, bp, hp, lp2, bp2, hp2;
        n.filt1.process (srcOut, lp, bp, hp);
        float filtered = lp;
        switch ((FilterType) juce::jlimit (0, 4, s.filterType))
        {
            case FilterType::LP12: filtered = lp; break;
            case FilterType::LP24:
                n.filt2.process (lp, lp2, bp2, hp2);
                filtered = lp2;
                break;
            case FilterType::HP: filtered = hp; break;
            case FilterType::BP: filtered = bp; break;
            case FilterType::Notch: filtered = lp + hp; break;
        }
        const float drive = 1.0f + juce::jmax (0.0f, s.fdrive + nm[(int) ModDest::Drive] * 0.5f) * 5.0f;
        filtered = tanhDrive (filtered * drive) / drive;
        n.lastOut = filtered;

        float pan = juce::jlimit (-1.0f, 1.0f, s.pan + v.panAttr + nm[(int) ModDest::Pan] + n.pan
                                        + n.fPan * 0.55f + (v.motionValue - 0.5f) * 0.12f);
        const float angle = (pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
        const float nodeGain = n.gain * (1.0f + nm[(int) ModDest::Gain] * 0.7f);
        accL += filtered * std::cos (angle) * nodeGain;
        accR += filtered * std::sin (angle) * nodeGain;
    }

    /* amplitude envelope */
    if (v.autoNote)
    {
        if (v.gateSamples > 0.0f) v.gateSamples -= 1.0f;
        else if (! v.releasing) { v.releasing = true; v.ampStage = 3; }
    }
    const float a = juce::jmax (0.0015f, s.ampEnv.attack);
    const float d = juce::jmax (0.005f, s.ampEnv.decay);
    const float r = juce::jmax (0.01f, s.ampEnv.release);
    const float sustain = juce::jlimit (0.0f, 1.0f, s.ampEnv.sustain);
    if (v.ampStage == 0)
    {
        v.ampLevel += 1.0f / (a * sampleRate);
        if (v.ampLevel >= 1.0f) { v.ampLevel = 1.0f; v.ampStage = 1; }
    }
    else if (v.ampStage == 1)
    {
        v.ampLevel += (sustain - v.ampLevel) * (1.0f / juce::jmax (1.0f, d * sampleRate * 0.3f));
        if (std::abs (v.ampLevel - sustain) < 1.0e-4f) { v.ampLevel = sustain; v.ampStage = 2; }
        if (! s.sustain && sustain > 0.0f) { v.ampStage = 3; }
    }
    else if (v.ampStage == 2)
    {
        v.ampLevel = sustain;
    }
    else
    {
        v.ampLevel -= v.ampLevel * (1.0f / juce::jmax (1.0f, r * sampleRate * 0.25f));
        if (v.ampLevel < 1.0e-5f) { v.ampLevel = 0.0f; v.active = false; }
    }

    const float gain = s.gain * (1.0f + mods[(int) ModDest::Gain] * 0.7f)
                     * (0.25f + v.velocityValue * 0.85f) * v.ampLevel
                     * (v.drone ? juce::jlimit (0.0f, 1.5f, v.droneLevel) : 1.0f);
    outL = accL * gain;
    outR = accR * gain;
}

float SynthEngine::boundaryRadius (float angle, const VoiceSettings& s) const
{
    const float morph = juce::jlimit (0.0f, 1.0f, s.boundaryMorph);
    const float sides = 3.0f + morph * 5.0f;
    const float phase = angle * sides + s.boundarySpin * 1.7f;
    const float polygon = 0.62f + 0.38f * std::cos (phase);
    const float star = 0.50f + 0.50f * std::cos (angle * (sides + 2.0f) + s.boundarySpin * 2.3f);
    float r = polygon * (1.0f - morph) + star * morph;
    r *= 1.0f + std::sin (angle * 3.0f - s.boundarySpin * 1.3f) * s.boundaryWarp * 0.22f;
    return juce::jlimit (0.06f, 0.98f, r * juce::jlimit (0.1f, 1.0f, s.boundaryScale));
}

void SynthEngine::refreshSettings (const Patch& patch)
{
    for (auto& v : voices)
    {
        if (! v.active) continue;
        const int system = juce::jlimit (0, kSystems - 1, v.system);
        copySettings (patch.systems[(size_t) system], patch.global, v.settings);
        if (v.drone) v.droneLevel = juce::jlimit (0.0f, 1.5f, patch.global.drone.level);

        const int wanted = v.settings.fieldEnabled
            ? juce::jlimit (1, kMaxVoiceNodes, v.settings.fieldNodes) : 1;
        if (wanted != v.nodeCount)
        {
            for (int n = v.nodeCount; n < wanted; ++n)
            {
                auto& node = v.nodes[(size_t) n];
                node = NodeState();
                node.phaseA = random.nextDouble();
                node.phaseB = random.nextDouble();
                node.field = v.motionValue;
            }
            v.nodeCount = wanted;
        }

        for (int n = 0; n < v.nodeCount; ++n)
        {
            auto& node = v.nodes[(size_t) n];
            const float t = v.nodeCount > 1 ? ((float) n / (float) (v.nodeCount - 1) - 0.5f) : 0.0f;
            node.gain = 1.0f / std::sqrt ((float) juce::jmax (1, v.nodeCount));
            node.detune = t * v.settings.nodeSpread * 38.0f;
        }
    }
}

void SynthEngine::refreshField (Voice& v)
{
    auto& s = v.settings;
    const int nodes = juce::jlimit (1, kMaxVoiceNodes, v.nodeCount);
    if (! s.fieldEnabled)
    {
        for (int i = 0; i < nodes; ++i)
        {
            auto& n = v.nodes[(size_t) i];
            const float t = nodes > 1 ? ((float) i / (float) (nodes - 1) - 0.5f) : 0.0f;
            n.field = v.motionValue;
            n.pan = t * s.nodeSpread * 1.2f;
        }
        return;
    }

    const auto& snap = motionSnapshots[(size_t) juce::jlimit (0, kSystems - 1, v.system)];
    const int count = juce::jlimit (0, kMaxBodies, snap.bodyCount);
    const float reach = juce::jmax (0.04f, s.fieldReach);

    for (int i = 0; i < nodes; ++i)
    {
        auto& n = v.nodes[(size_t) i];
        const float t = nodes > 1 ? ((float) i / (float) (nodes - 1) - 0.5f) : 0.0f;
        if (count <= 0)
        {
            n.field = juce::jlimit (0.0f, 1.0f, v.motionValue + t * s.nodeSpread * 0.3f);
            n.pan = t * s.nodeSpread * 1.2f;
            continue;
        }

        const int body = (v.bodyIndex + i * 3) % count;
        const auto& b = snap.bodies[(size_t) body];
        const float dx = b.x - s.observerX;
        const float dy = b.y - s.observerY;
        const float dist = std::sqrt (dx * dx + dy * dy);
        const float angle = std::atan2 (dy, dx);
        const float br = boundaryRadius (angle, s);
        const float proximity = juce::jlimit (0.0f, 1.0f, 1.0f - dist / reach);
        const float inside = juce::jlimit (0.0f, 1.0f, (br - dist) / juce::jmax (0.03f, br * 0.6f) + 0.35f);

        /* Field value is the node's own motion value, weighted by how close it
           sits to the Observer and whether it is inside the boundary. */
        n.field = juce::jlimit (0.0f, 1.0f, b.value * (0.30f + 0.70f * proximity) * (0.35f + 0.65f * inside));
        n.pan = juce::jlimit (-1.0f, 1.0f, (b.x * 2.0f - 1.0f) * 0.32f * s.nodeSpread + t * s.nodeSpread * 0.9f);
    }
}

void SynthEngine::render (juce::AudioBuffer<float>& buffer, int startSample, int numSamples,
                          const Patch& patch, double bpm)
{
    auto* left = buffer.getWritePointer (0, startSample);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1, startSample) : left;

    refreshSettings (patch);
    for (auto& v : voices)
        if (v.active) refreshField (v);

    for (int i = 0; i < numSamples; ++i)
    {
        float l = 0.0f, r = 0.0f;
        for (auto& v : voices)
        {
            if (! v.active) continue;
            float vl = 0.0f, vr = 0.0f;
            renderVoiceSample (v, v.settings, bpm, vl, vr);
            const float spread = patch.global.stereoSpread * 0.5f;
            l += vl * (1.0f + spread * 0.2f);
            r += vr * (1.0f + spread * 0.2f);
        }
        left[i] += l * 0.35f;
        right[i] += r * 0.35f;
    }

    float sum = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const float m = (left[i] + right[i]) * 0.5f;
        sum += m * m;
    }
    const float rms = std::sqrt (sum / (float) juce::jmax (1, numSamples));
    rmsSmoothed = rmsSmoothed * 0.9f + rms * 0.1f;
}

void SynthEngine::finishBlock (juce::AudioBuffer<float>& buffer, const Patch& patch)
{
    const int n = buffer.getNumSamples();
    if (n <= 0) return;
    auto* l = buffer.getWritePointer (0);
    auto* r = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : l;

    /* overdrive + soft clip */
    const float drive = 1.0f + patch.global.overdrive * 8.0f;
    for (int i = 0; i < n; ++i)
    {
        l[i] = softClip (l[i] * drive);
        r[i] = softClip (r[i] * drive);
    }

    /* Instinct: transient, pre-drive, saturation, post filter */
    const auto& ins = patch.global.instinct;
    if (ins.enabled && ins.mix > 0.001f)
    {
        const float mix = juce::jlimit (0.0f, 1.0f, ins.mix);
        const float driveGain = 1.0f + juce::jlimit (0.0f, 1.0f, ins.drive) * 12.0f;
        const float bias = juce::jlimit (-0.5f, 0.5f, ins.bias);
        const float attack = juce::jlimit (0.0f, 1.0f, ins.attack);
        const float fb = juce::jlimit (0.0f, 0.5f, ins.feedback);
        const float output = juce::jlimit (0.0f, 1.5f, ins.output);
        const float tone = juce::jlimit (0.0f, 1.0f, ins.tone);
        const float envCoeff = 0.0015f + (1.0f - attack) * 0.02f;

        for (int i = 0; i < n; ++i)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                float& sample = ch == 0 ? l[i] : r[i];
                const float x = sample;
                const float a = std::abs (x);
                instinctEnv[(size_t) ch] += (a - instinctEnv[(size_t) ch]) * envCoeff;
                const float transient = (a - instinctEnv[(size_t) ch]) * attack * 5.0f;
                float pre = x * (1.0f + transient);

                instinctLp[(size_t) ch] += (pre - instinctLp[(size_t) ch]) * (0.03f + tone * 0.42f);
                const float hp = pre - instinctLp[(size_t) ch];
                pre += hp * (0.25f + tone * 0.9f);

                float shaped = std::tanh (pre * driveGain + bias * 2.0f)
                             - std::tanh (bias * 2.0f);
                shaped /= (1.0f + driveGain * 0.35f);
                shaped += instinctLast[(size_t) ch] * fb;
                instinctLast[(size_t) ch] = shaped * 0.55f;
                shaped *= output;

                sample = x * (1.0f - mix) + shaped * mix;
            }
        }
    }

    /* Hive: diffusion delay and reverb */
    const auto& hive = patch.global.hive;
    if (hive.enabled && hive.mix > 0.001f)
    {
        const float mix = juce::jlimit (0.0f, 1.0f, hive.mix);
        const float fb = juce::jlimit (0.0f, 0.9f, hive.feedback);
        const float diffusion = juce::jlimit (0.0f, 0.9f, hive.diffusion);
        const float width = juce::jlimit (0.0f, 1.0f, hive.width);
        const float highCut = juce::jlimit (0.02f, 0.95f, hive.highCut);
        const float lowCut = juce::jlimit (0.0f, 0.9f, hive.lowCut);
        const float time = juce::jlimit (0.02f, 1.0f, hive.time);
        const float size = juce::jlimit (0.1f, 1.0f, hive.size);
        const float mod = juce::jlimit (0.0f, 1.0f, hive.mod);
        const int maxLen = (int) hiveDelay[0].size();
        const int baseLen = juce::jlimit (32, maxLen - 4,
            (int) ((0.04f + time * 0.75f) * (0.4f + size * 0.6f) * (float) sr));
        static const int apLens[4] { 113, 197, 311, 431 };

        for (int i = 0; i < n; ++i)
        {
            const float modFactor = 1.0f + std::sin (hiveModPhase) * mod * 0.035f;
            hiveModPhase += (0.03f + mod * 0.22f) / (float) juce::jmax (1.0, sr);
            if (hiveModPhase > juce::MathConstants<float>::twoPi) hiveModPhase -= juce::MathConstants<float>::twoPi;

            const int lenL = juce::jlimit (16, maxLen - 2, (int) ((float) baseLen * modFactor));
            const int lenR = juce::jlimit (16, maxLen - 2, (int) ((float) baseLen * 1.17f / modFactor));

            float wetL = 0.0f, wetR = 0.0f;
            for (int ch = 0; ch < 2; ++ch)
            {
                const int len = ch == 0 ? lenL : lenR;
                int rd = hiveWrite[(size_t) ch] - len;
                if (rd < 0) rd += maxLen;
                float v = hiveDelay[(size_t) ch][(size_t) rd];

                for (int stage = 0; stage < 4; ++stage)
                {
                    const int idx = ch * 4 + stage;
                    const int apLen = apLens[stage] + ch * 17;
                    auto& buf = hiveAp[(size_t) idx];
                    int& w = hiveApWrite[(size_t) idx];
                    const float delayed = buf[(size_t) (w % (int) buf.size())];
                    const float y = -diffusion * v + delayed;
                    buf[(size_t) (w % (int) buf.size())] = v + diffusion * y;
                    w = (w + 1) % juce::jmin (apLen, (int) buf.size());
                    v = y;
                }

                hiveLp[(size_t) ch] += (v - hiveLp[(size_t) ch]) * (0.02f + highCut * 0.55f);
                hiveHp[(size_t) ch] += (v - hiveHp[(size_t) ch]) * (0.001f + lowCut * 0.04f);
                const float band = hiveLp[(size_t) ch] - hiveHp[(size_t) ch];
                const float in = (ch == 0 ? l[i] : r[i]);
                hiveDelay[(size_t) ch][(size_t) hiveWrite[(size_t) ch]] = in * 0.5f + band * fb;
                hiveWrite[(size_t) ch] = (hiveWrite[(size_t) ch] + 1) % maxLen;

                if (ch == 0) wetL = v; else wetR = v;
            }

            const float crossL = wetL * (1.0f - width) + wetR * width;
            const float crossR = wetR * (1.0f - width) + wetL * width;
            l[i] = l[i] * (1.0f - mix) + crossL * mix;
            r[i] = r[i] * (1.0f - mix) + crossR * mix;
        }
    }

    /* Space: four-line feedback delay network */
    const auto& space = patch.global.space;
    if (space.enabled && space.mix > 0.001f)
    {
        const float mix = juce::jlimit (0.0f, 1.0f, space.mix);
        const float size = juce::jlimit (0.1f, 1.0f, space.size);
        const float modeBoost = space.mode == 2 ? 0.07f : 0.0f;
        const float fb = juce::jlimit (0.0f, 0.94f, space.feedback + modeBoost);
        const float damp = juce::jlimit (0.04f, 0.96f, 0.18f + space.tone * 0.78f);
        const float drift = juce::jlimit (0.0f, 1.0f, space.drift);
        const float width = juce::jlimit (0.0f, 1.0f, space.width);

        static const float room[4]   { 0.011f, 0.017f, 0.023f, 0.031f };
        static const float plate[4]  { 0.021f, 0.027f, 0.034f, 0.041f };
        static const float reson[4]  { 0.006f, 0.010f, 0.013f, 0.017f };
        static const float driftT[4] { 0.043f, 0.057f, 0.071f, 0.089f };
        const float* base = space.mode == 1 ? plate : space.mode == 2 ? reson
                          : space.mode == 3 ? driftT : room;

        const int maxLen = (int) spaceLines[0].size();
        for (int i = 0; i < n; ++i)
        {
            const float in = (l[i] + r[i]) * 0.5f;
            float taps[4] {};

            for (int k = 0; k < 4; ++k)
            {
                const float mod = space.mode == 3
                    ? 1.0f + std::sin (spaceModPhase[(size_t) k] + (float) i * 0.0007f) * drift * 0.16f
                    : 1.0f;
                int len = (int) (base[k] * (float) sr * (0.35f + size * 0.65f) * mod);
                len = juce::jlimit (16, maxLen - 2, len);
                int rd = spaceWrite[(size_t) k] - len;
                if (rd < 0) rd += maxLen;
                taps[k] = spaceLines[(size_t) k][(size_t) rd];
                spaceDamp[(size_t) k] += (taps[k] - spaceDamp[(size_t) k]) * damp;
                taps[k] = spaceDamp[(size_t) k];
            }

            const float a0 = taps[0], a1 = taps[1], a2 = taps[2], a3 = taps[3];
            const float o0 = (a0 + a1 + a2 + a3) * 0.5f;
            const float o1 = (a0 - a1 + a2 - a3) * 0.5f;
            const float o2 = (a0 + a1 - a2 - a3) * 0.5f;
            const float o3 = (a0 - a1 - a2 + a3) * 0.5f;

            for (int k = 0; k < 4; ++k)
            {
                const float o = k == 0 ? o0 : k == 1 ? o1 : k == 2 ? o2 : o3;
                spaceLines[(size_t) k][(size_t) spaceWrite[(size_t) k]] = in * 0.5f + o * fb;
                spaceWrite[(size_t) k] = (spaceWrite[(size_t) k] + 1) % maxLen;
            }

            const float wetL = a0 * (1.0f - width) + a1 * width;
            const float wetR = a3 * (1.0f - width) + a2 * width;
            l[i] = l[i] * (1.0f - mix) + wetL * mix;
            r[i] = r[i] * (1.0f - mix) + wetR * mix;
        }

        for (int k = 0; k < 4; ++k)
            spaceModPhase[(size_t) k] += (0.03f + (float) k * 0.007f) * (float) n / (float) juce::jmax (1.0, sr);
    }

    /* stereo delay */
    if (patch.global.delayMix > 0.001f && delayBuffer.getNumSamples() > 8)
    {
        const int dlen = delayBuffer.getNumSamples();
        const int delaySamples = juce::jlimit (1, dlen - 2, (int) (patch.global.delayTime * (float) sr));
        const float fb = juce::jlimit (0.0f, 0.95f, patch.global.delayFeedback);
        const float mix = juce::jlimit (0.0f, 1.0f, patch.global.delayMix);
        auto* dl = delayBuffer.getWritePointer (0);
        auto* dr = delayBuffer.getWritePointer (1);
        int w = delayWrite;
        for (int i = 0; i < n; ++i)
        {
            const int rd = (w - delaySamples + dlen) % dlen;
            const float dl0 = dl[rd], dr0 = dr[rd];
            dl[w] = l[i] + dr0 * fb;
            dr[w] = r[i] + dl0 * fb;
            l[i] += dl0 * mix;
            r[i] += dr0 * mix;
            w = (w + 1) % dlen;
        }
        delayWrite = w;
    }

    /* reverb */
    if (patch.global.reverbMix > 0.001f)
    {
        juce::Reverb::Parameters p;
        p.roomSize = juce::jlimit (0.0f, 1.0f, patch.global.reverbSize);
        p.damping = juce::jlimit (0.0f, 1.0f, patch.global.reverbDamp);
        p.wetLevel = juce::jlimit (0.0f, 1.0f, patch.global.reverbMix);
        p.dryLevel = 1.0f - p.wetLevel * 0.5f;
        p.width = juce::jlimit (0.0f, 1.0f, patch.global.reverbWidth);
        p.freezeMode = 0.0f;
        reverb.setParameters (p);
        reverb.processStereo (l, r, n);
    }

    const float master = juce::jlimit (0.0f, 1.5f, patch.global.master);
    for (int i = 0; i < n; ++i)
    {
        l[i] = softClip (l[i] * master);
        r[i] = softClip (r[i] * master);
    }
}
} // namespace wv
