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
            if (voices[(size_t) i].active)
            {
                voices[(size_t) i].releasing = true;
                voices[(size_t) i].ampStage = 3;
            }
        slot = 0;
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
    random.setSeed ((juce::int64) (attrs.seed * 100000.0f + (float) midiNote * 17.0f + (float) slot));
    v.spray = random.nextFloat();
    v.randomPhase = random.nextFloat() * kTwoPi;
    v.lfoPhase1 = random.nextDouble();
    v.lfoPhase2 = random.nextDouble();
    v.lfoRand1 = v.lfoRandTarget1 = random.nextFloat();
    v.lfoRand2 = v.lfoRandTarget2 = random.nextFloat();
    copySettings (sys, patch.global, v.settings);
    v.autoNote = attrs.autoEmit;
    v.gateSamples = attrs.gateSeconds > 0.0f ? attrs.gateSeconds * (float) sr : 0.0f;

    v.ampLevel = 0.0f;
    v.ampStage = 0;
    v.env1Level = v.env2Level = 0.0f;
    v.env1Stage = v.env2Stage = 0;
    v.filtEnv = 1.0f;
    v.fb1 = v.fb2 = v.lastOut = 0.0f;
    v.phaseA = random.nextDouble();
    v.phaseB = random.nextDouble();
    v.phaseSub = 0.0;
    v.delay.fill (0.0f);
    v.delayWrite = 0;
    v.delayFilter = 0.0f;
    v.samplePos = 0.0f;
    v.grainPos = 0.0f;
    v.grainPhase = 0.0f;
    v.grainCount = 0;
    v.scrubPhase = 0.0f;
    v.ctrlCounter = 0;

    if (v.settings.sourceMode == (int) SourceMode::Model && v.settings.sourceAlgo == 1)
    {
        /* initial pluck excitation */
        const float freq = 440.0f * std::pow (2.0f, (v.pitch - 69.0f) / 12.0f);
        v.delayLength = juce::jlimit (4.0f, 4090.0f, (float) sr / juce::jmax (20.0f, freq));
        for (int i = 0; i < (int) v.delayLength; ++i)
            v.delay[(size_t) i] = (random.nextFloat() * 2.0f - 1.0f) * (0.4f + attrs.motionValue * 0.5f);
        v.delayWrite = 0;
    }

    const float pan = juce::jlimit (-1.0f, 1.0f, sys.pan + attrs.pan + (random.nextFloat() - 0.5f) * sys.spread);
    const float angle = (pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
    v.panL = std::cos (angle);
    v.panR = std::sin (angle);

    for (auto& f : v.ring) f.reset();
    for (auto& f : v.formant) f.reset();
    v.preFilter.reset();
}

void SynthEngine::stopNote (int channel, int midiNote)
{
    for (auto& v : voices)
    {
        if (! v.active || v.releasing) continue;
        if (v.autoNote) continue;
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

float SynthEngine::sourceSample (Voice& v, const VoiceSettings& s, float freq, float sampleRate)
{
    const double inc = (double) freq / sampleRate;
    const float* x = s.src;
    switch ((SourceMode) s.sourceMode)
    {
        case SourceMode::Tone:
        {
            const int algo = s.sourceAlgo;
            v.phaseA += inc; v.phaseA -= std::floor (v.phaseA);
            const double fmInc = inc * (1.0 + std::floor (x[1] * 3.0f) + (algo == 2 ? 1.0 : 0.0));
            v.phaseB += fmInc; v.phaseB -= std::floor (v.phaseB);
            const float fm = (float) std::sin (v.phaseB * 2.0 * juce::MathConstants<double>::pi) * x[1] * 3.0f;

            double p = v.phaseA + fm * 0.15;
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
            base = tanhDrive (base + v.fb1 * x[5] * 0.9f);
            v.fb1 = base * 0.85f;
            v.phaseSub += inc * 0.5; v.phaseSub -= std::floor (v.phaseSub);
            const float sub = (float) std::sin (v.phaseSub * 2.0 * juce::MathConstants<double>::pi);
            return (base * (0.7f + x[6] * 0.3f) + sub * x[8] * 0.4f) * (0.4f + x[9] * 0.9f);
        }
        case SourceMode::Model:
        {
            float out = 0.0f;
            if (s.sourceAlgo == 1)
            {
                const float targetLen = juce::jlimit (4.0f, 4090.0f, sampleRate / juce::jmax (20.0f, freq));
                v.delayLength += (targetLen - v.delayLength) * 0.004f;
                float rd = (float) v.delayWrite - v.delayLength;
                if (rd < 0.0f) rd += 4096.0f;
                const int i0 = (int) rd % 4096;
                const int i1 = (i0 + 1) % 4096;
                const float frac = rd - std::floor (rd);
                const float delayed = v.delay[(size_t) i0] * (1.0f - frac) + v.delay[(size_t) i1] * frac;
                const float excite = (random.nextFloat() * 2.0f - 1.0f) * x[0] * 0.05f + v.velocity * 0.002f;
                const float fb = 0.90f + x[2] * 0.095f;
                v.delayFilter += (delayed - v.delayFilter) * (0.05f + x[1] * 0.4f);
                const float write = tanhDrive (excite + v.delayFilter * fb) * (1.0f - x[6] * 0.2f);
                v.delay[(size_t) v.delayWrite] = write;
                v.delayWrite = (v.delayWrite + 1) % 4096;
                out = write;
                if (x[4] > 0.01f) out = tanhDrive (out * (1.0f + x[4] * 6.0f));
                out *= (0.4f + x[3] * 0.6f);
            }            else
            {
                const float ratios[4] = { 1.0f, 2.01f + x[3] * 0.08f, 3.03f, 4.07f + x[3] * 0.2f };
                float exc = (random.nextFloat() * 2.0f - 1.0f) * x[0] * 0.12f + v.velocity * 0.02f;
                if (v.age < 0.03f) exc += (random.nextFloat() * 2.0f - 1.0f) * 0.5f;
                float sum = 0.0f;
                for (int i = 0; i < 4; ++i)
                {
                    const float q = 6.0f + x[7] * 24.0f - (float) i * 1.2f;
                    if (v.ctrlCounter == 0) v.ring[(size_t) i].set (freq * ratios[i] * (0.8f + x[1] * 0.5f), q, sampleRate);
                    float lp, bp, hp;
                    v.ring[(size_t) i].process (exc, lp, bp, hp);
                    sum += bp / (1.0f + (float) i * 0.7f);
                }
                out = tanhDrive (sum * (2.0f + x[6] * 3.0f) + v.fb1 * 0.1f);
                v.fb1 = out * 0.8f;
                if (x[8] > 0.01f) out = tanhDrive (out * (1.0f + x[8] * 4.0f));
            }
            return out * (s.sourceAlgo == 1 ? 8.0f : 2.0f) * (0.4f + x[9] * 0.9f);
        }
        case SourceMode::Recoil:
        {
            const int algo = s.sourceAlgo;
            v.phaseA += inc; v.phaseA -= std::floor (v.phaseA);
            v.phaseB += inc * (1.004 + x[7] * 0.02 + (algo == 2 ? 0.006 : 0.0)); v.phaseB -= std::floor (v.phaseB);
            const float a = (float) std::sin (v.phaseA * 2.0 * juce::MathConstants<double>::pi);
            const float b = (float) std::sin (v.phaseB * 2.0 * juce::MathConstants<double>::pi);
            const float fb = (algo == 2 ? 0.995f : 0.98f) * (0.25f + x[1] * 0.75f);
            const float cross = x[2] * (algo == 1 ? 0.95f : 0.6f);
            const float n1 = tanhDrive (a + v.fb1 * fb + v.fb2 * cross);
            const float n2 = tanhDrive (b - v.fb2 * fb + v.fb1 * cross);
            v.fb1 = n1 * (0.6f + x[0] * 0.35f) * (1.0f - x[6] * 0.1f);
            v.fb2 = n2 * (0.6f + x[0] * 0.35f) * (1.0f - x[6] * 0.1f);
            float out = algo == 1 ? (n1 * 0.35f + n2 * 0.65f) : (n1 + n2) * 0.5f;
            if (x[5] > 0.01f) out = out * (1.0f - x[5]) + std::sin (out * (1.0f + x[5] * 8.0f)) * x[5];
            out = tanhDrive (out * (1.0f + x[8] * 3.0f));
            return out * (0.5f + x[4] * 0.5f) * (0.4f + x[9] * 0.9f);
        }
        case SourceMode::Mouth:
        {
            const bool whisper = s.sourceAlgo == 1;
            const bool throat = s.sourceAlgo == 2;
            v.phaseA += inc; v.phaseA -= std::floor (v.phaseA);
            const double ph = v.phaseA;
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
                if (v.ctrlCounter == 0) v.formant[(size_t) i].set (f, 4.0f + x[3] * 12.0f, sampleRate);
                float lp, bp, hp;
                v.formant[(size_t) i].process (src, lp, bp, hp);
                out += bp * (0.7f - (float) i * 0.15f);
            }
            return out * 2.0f * (0.4f + x[9] * 0.9f);
        }
        case SourceMode::Sample:
        default:
        {
            const int slot = juce::jlimit (0, 3, (int) std::round (x[0]));
            const float speed = (x[3] - 0.5f) * 2.0f;
            const float rate = std::pow (2.0f, (v.pitch - 60.0f) / 12.0f) * (0.5f + std::abs (speed));
            const float start = juce::jlimit (0.0f, 0.98f, x[1]);
            const float length = juce::jlimit (0.02f, 1.0f, x[2]);
            float out = 0.0f;
            if (s.sourceAlgo == 1) /* granular */
            {
                const float grainRate = 2.0f + x[4] * 40.0f;
                v.grainPhase += grainRate / sampleRate;
                if (v.grainPhase >= 1.0f)
                {
                    v.grainPhase -= 1.0f;
                    v.grainPos = start + random.nextFloat() * length * (0.2f + x[6]);
                    v.grainCount = (int) ((0.005f + x[5] * 0.2f) * sampleRate);
                    if (v.grainCount < 16) v.grainCount = 16;
                    v.samplePos = 0.0f;
                }
                const float env = (float) std::sin (juce::MathConstants<double>::pi * juce::jlimit (0.0, 1.0, (double) v.samplePos / (double) juce::jmax (1, v.grainCount)));
                out = sampleAt (slot, (v.grainPos + v.samplePos * rate / (float) sampleRate) * (float) samples[(size_t) slot].getNumSamples()) * env;
                v.samplePos += 1.0f;
            }
            else if (s.sourceAlgo == 2) /* scrub */
            {
                v.scrubPhase += (0.02f + x[4] * 0.4f) / sampleRate * (speed < 0.0f ? -1.0f : 1.0f);
                const float pos = start + (0.5f + 0.5f * (float) std::sin (v.scrubPhase * 2.0 * juce::MathConstants<double>::pi)) * length;
                out = sampleAt (slot, pos * (float) samples[(size_t) slot].getNumSamples());
            }
            else
            {
                v.samplePos += rate / (float) sampleRate * (speed < 0.0f ? -1.0f : 1.0f);
                float pos = start + std::fmod (v.samplePos, juce::jmax (0.001f, length));
                if (pos < 0.0f) pos += length;
                out = sampleAt (slot, pos * (float) samples[(size_t) slot].getNumSamples());
            }
            return out * (0.5f + x[9] * 0.6f);
        }
    }
}

float SynthEngine::renderVoiceSample (Voice& v, const VoiceSettings& s, double bpm)
{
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

    /* modulation */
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

    float srcOut = sourceSample (v, s, freq, sampleRate);

    /* tone/source pre-filter amount */
    float bright = s.sourceMode == (int) SourceMode::Recoil ? s.src[4]
                 : s.sourceMode == (int) SourceMode::Mouth ? s.src[3]
                 : s.sourceMode == (int) SourceMode::Sample ? s.src[7]
                 : s.src[6];
    if (bright < 0.99f)
    {
        if (v.ctrlCounter == 0) v.preFilter.set (juce::jlimit (180.0f, sampleRate * 0.4f, freq * (1.5f + bright * 8.0f)), 0.7f, sampleRate);
        float lp, bp, hp;
        v.preFilter.process (srcOut, lp, bp, hp);
        srcOut = lp;
    }

    /* main system filter with envelope + modulation */
    const float envAmt = juce::jlimit (0.0f, 1.0f, s.fenv);
    v.filtEnv *= (float) std::exp (-1.0f / juce::jmax (1.0f, s.ampEnv.decay * sampleRate * 0.5f));
    const float cutoffMod = std::pow (2.0f, mods[(int) ModDest::Cutoff] * 3.0f);
    const float cutoff = juce::jlimit (30.0f, sampleRate * 0.45f,
                                       s.cutoff * cutoffMod * (1.0f + envAmt * v.filtEnv * 3.5f)
                                       * std::pow (2.0f, keyTrack * s.keytrack));
    const float res = juce::jlimit (0.5f, 24.0f, 0.65f + (s.resonance + mods[(int) ModDest::Resonance] * 0.5f) * 18.0f);
    if (v.ctrlCounter == 0)
    {
        v.filt1.set (cutoff, res, sampleRate);
        if (s.filterType == (int) FilterType::LP24) v.filt2.set (cutoff, res * 0.7f, sampleRate);
    }
    float lp, bp, hp, lp2, bp2, hp2;
    v.filt1.process (srcOut, lp, bp, hp);
    float filtered = lp;
    switch ((FilterType) juce::jlimit (0, 4, s.filterType))
    {
        case FilterType::LP12: filtered = lp; break;
        case FilterType::LP24:
            v.filt2.process (lp, lp2, bp2, hp2);
            filtered = lp2;
            break;
        case FilterType::HP: filtered = hp; break;
        case FilterType::BP: filtered = bp; break;
        case FilterType::Notch: filtered = lp + hp; break;
    }
    const float drive = 1.0f + juce::jmax (0.0f, s.fdrive + mods[(int) ModDest::Drive] * 0.5f) * 5.0f;
    filtered = tanhDrive (filtered * drive) / drive;

    /* amplitude envelope */
    const bool autoGate = v.autoNote && v.gateSamples > 0.0f;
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
    juce::ignoreUnused (autoGate);

    float pan = juce::jlimit (-1.0f, 1.0f, s.pan + v.panAttr + mods[(int) ModDest::Pan]);
    pan = juce::jlimit (-1.0f, 1.0f, pan + (v.motionValue - 0.5f) * 0.2f);
    const float angle = (pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
    const float gain = s.gain * (1.0f + mods[(int) ModDest::Gain] * 0.7f)
                     * (0.25f + v.velocityValue * 0.85f) * v.ampLevel;
    const float out = filtered * gain;
    v.lastOut = out;
    v.panL = std::cos (angle);
    v.panR = std::sin (angle);
    return out;
}

void SynthEngine::render (juce::AudioBuffer<float>& buffer, int startSample, int numSamples,
                          const Patch& patch, double bpm)
{
    auto* left = buffer.getWritePointer (0, startSample);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1, startSample) : left;

    for (int i = 0; i < numSamples; ++i)
    {
        float l = 0.0f, r = 0.0f;
        for (auto& v : voices)
        {
            if (! v.active) continue;
            const float s = renderVoiceSample (v, v.settings, bpm);
            const float spread = patch.global.stereoSpread * 0.5f;
            const float pl = juce::jlimit (0.0f, 1.0f, v.panL + spread * 0.2f);
            const float pr = juce::jlimit (0.0f, 1.0f, v.panR + spread * 0.2f);
            l += s * pl;
            r += s * pr;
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
