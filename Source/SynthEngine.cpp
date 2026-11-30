#include "SynthEngine.h"
#include "ChaosLfoModel.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstring>
#include <limits>
#include <mutex>
#include <tuple>
#include <juce_dsp/juce_dsp.h>

namespace anyvoc
{
namespace
{
constexpr float pi = juce::MathConstants<float>::pi;
constexpr float twoPi = juce::MathConstants<float>::twoPi;
constexpr int voiceCount = 16;
constexpr int maxUnison = 7;
constexpr int maxGrains = 48;
constexpr size_t modulationDestinations = modulationDestinationCount;
enum VoiceControlGroup : unsigned { pitchControl = 1, panControl = 2, filterAControl = 4,
                                   filterBControl = 8, warpMipControl = 16, allVoiceControls = 31 };

#ifdef _MSC_VER
 #define ANYVOC_NOINLINE __declspec(noinline)
#else
 #define ANYVOC_NOINLINE __attribute__((noinline))
#endif

inline uint32_t floatToBits (float value) noexcept
{
    uint32_t bits = 0;
    std::memcpy (&bits, &value, sizeof (bits));
    return bits;
}
constexpr std::array<double, 12> lfoBeats { 16.0, 8.0, 4.0, 2.0, 1.0, 0.5, 0.25, 0.125,
                                          1.0 / 3.0, 1.0 / 6.0, 0.75, 0.375 };
constexpr std::array<uint32_t, lfoCount> lfoRandomSeeds {
    0x9e3779b9u, 0x85ebca6bu, 0xc2b2ae35u, 0x27d4eb2fu, 0x165667b1u,
    0xd3a2646cu, 0xfd7046c5u, 0xb55a4f09u, 0x94d049bbu, 0x369dea0fu
};

float finiteClamp (float value, float lo, float hi, float fallback = 0.0f)
{
    return std::isfinite (value) ? juce::jlimit (lo, hi, value) : juce::jlimit (lo, hi, fallback);
}

// The spectral settings are doubles because the scan head accumulates over a
// whole note, so they get their own overload instead of narrowing at the call.
double finiteClamp (double value, double lo, double hi, double fallback = 0.0)
{
    return std::isfinite (value) ? juce::jlimit (lo, hi, value) : juce::jlimit (lo, hi, fallback);
}

bool sameModulationRoute (const ModRoute& a, const ModRoute& b)
{
    return a.source == b.source && a.destination == b.destination && a.amount == b.amount
        && a.enabled == b.enabled && a.polarity == b.polarity && a.auxSource == b.auxSource
        && a.auxPolarity == b.auxPolarity && a.curve == b.curve && a.auxCurve == b.auxCurve;
}

float lfoRandomValue (uint32_t cycle, uint32_t seed)
{
    uint32_t x = cycle ^ seed;
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
    return static_cast<float> (x & 0x00ffffffu) / 8388607.5f - 1.0f;
}

float readTable (const Wavetable& table, float phase, float position, int mip)
{
    const float frame = juce::jlimit (0.0f, 1.0f, position) * static_cast<float> (table.frameCount - 1);
    const int frameA = static_cast<int> (frame);
    const int frameB = juce::jmin (table.frameCount - 1, frameA + 1);
    const float frameBlend = frame - static_cast<float> (frameA);
    const float sample = phase * static_cast<float> (table.frameLength);
    const int index = juce::jlimit (0, table.frameLength - 1, static_cast<int> (sample));
    const float fraction = sample - static_cast<float> (index);
    const auto stride = static_cast<size_t> (table.frameLength + 1);
    const auto* a = table.samples.data() + (static_cast<size_t> (frameA * table.levels + mip) * stride);
    const auto* b = table.samples.data() + (static_cast<size_t> (frameB * table.levels + mip) * stride);
    const float va = a[index] + fraction * (a[index + 1] - a[index]);
    const float vb = b[index] + fraction * (b[index + 1] - b[index]);
    return va + frameBlend * (vb - va);
}

// Catmull-Rom through y1..y2 with t in [0,1). The four-point kernel is the
// cheapest interpolator that removes the linear-interpolator's first-order
// imaging without changing the storage format or the phase step.
float cubicBlend (float y0, float y1, float y2, float y3, float t)
{
    const float a = 0.5f * (3.0f * (y1 - y2) + y3 - y0);
    const float b = 0.5f * (2.0f * y0 - 5.0f * y1 + 4.0f * y2 - y3);
    const float c = 0.5f * (y2 - y0);
    return ((a * t + b) * t + c) * t + y1;
}

// A mip level stores frameLength samples plus one duplicate of sample zero, so
// the last tap wraps into the periodic cycle rather than clamping.
float periodicCubic (const float* cycle, int length, int index, float fraction)
{
    const int i0 = index == 0 ? length - 1 : index - 1;
    const int i2 = index + 1;
    const int i3 = index + 2 > length ? index + 2 - length : index + 2;
    return cubicBlend (cycle[i0], cycle[index], cycle[i2], cycle[i3], fraction);
}

float readTableHigh (const Wavetable& table, float phase, float position, int mip)
{
    const float frame = juce::jlimit (0.0f, 1.0f, position) * static_cast<float> (table.frameCount - 1);
    const int frameA = static_cast<int> (frame);
    const int frameB = juce::jmin (table.frameCount - 1, frameA + 1);
    const float frameBlend = frame - static_cast<float> (frameA);
    const float sample = phase * static_cast<float> (table.frameLength);
    const int index = juce::jlimit (0, table.frameLength - 1, static_cast<int> (sample));
    const float fraction = sample - static_cast<float> (index);
    const auto stride = static_cast<size_t> (table.frameLength + 1);
    const auto* a = table.samples.data() + (static_cast<size_t> (frameA * table.levels + mip) * stride);
    const auto* b = table.samples.data() + (static_cast<size_t> (frameB * table.levels + mip) * stride);
    const float va = periodicCubic (a, table.frameLength, index, fraction);
    const float vb = periodicCubic (b, table.frameLength, index, fraction);
    return va + frameBlend * (vb - va);
}

using WarpModes = std::array<int, 2>;
using WarpAmounts = std::array<float, 2>;

WarpModes effectiveWarpModes (const OscSettings& settings)
{
    auto modes = settings.warpMode;
    for (size_t slot = 0; slot < 2; ++slot)
        if (settings.crossMode[slot] != 0) modes[slot] = 0;
    return modes;
}

WarpModes effectiveCrossSources (const OscSettings& settings)
{
    auto sources = settings.crossSource;
    for (size_t slot = 0; slot < 2; ++slot)
        if (settings.crossMode[slot] == 0) sources[slot] = 0;
    return sources;
}

bool hasCross (const WarpModes& modes, const WarpAmounts& amounts)
{
    return (modes[0] != 0 && amounts[0] > 0.0f) || (modes[1] != 0 && amounts[1] > 0.0f);
}

bool hasFm (const WarpModes& modes) { return modes[0] == 1 || modes[1] == 1; }

float wrapPhase (float phase) { return phase - std::floor (phase); }

float warpedPhase (float phase, int mode, float amount)
{
    if (mode == 0 || mode == 6 || amount == 0.0f) return phase;
    const float bend = 1.0f + 3.0f * amount;
    switch (mode)
    {
        case 1: phase /= bend - (bend - 1.0f) * phase; break;
        case 2: phase = bend * phase / (1.0f + (bend - 1.0f) * phase); break;
        case 3:
        {
            const float width = 0.5f - 0.45f * amount;
            phase = phase < width ? 0.5f * phase / width
                                  : 0.5f + 0.5f * (phase - width) / (1.0f - width);
            break;
        }
        case 4: phase *= 1.0f + 7.0f * amount; break;
        case 5:
        {
            const float mirrored = phase < 0.5f ? 2.0f * phase : 2.0f - 2.0f * phase;
            phase += amount * (mirrored - phase);
            break;
        }
        default: break;
    }
    return phase - std::floor (phase);
}

float foldSample (float sample, float amount)
{
    if (amount == 0.0f) return sample;
    const float driven = sample * (1.0f + 4.0f * amount) + 1.0f;
    const float wrapped = driven - 4.0f * std::floor (driven * 0.25f);
    const float folded = 1.0f - std::abs (wrapped - 2.0f);
    return sample + amount * (folded - sample);
}

float readWarpedTable (const Wavetable& table, float phase, float position, float mip,
                       const WarpModes& modes, const WarpAmounts& amounts, bool highQuality = false)
{
    // Audible operator order is slot 1, then slot 2: W2(W1(f))(p).
    // Phase maps therefore compose as f(g1(g2(p))). Pointwise folds commute
    // with phase remapping, but their own amplitude operations retain slot order.
    for (int slot = 1; slot >= 0; --slot)
        phase = warpedPhase (phase, modes[static_cast<size_t> (slot)], amounts[static_cast<size_t> (slot)]);
    mip = juce::jlimit (0.0f, static_cast<float> (table.levels - 1), mip);
    const int lower = static_cast<int> (mip);
    const float fraction = mip - static_cast<float> (lower);
    auto read = highQuality ? readTableHigh : readTable;
    float sample = read (table, phase, position, lower);
    if (fraction > 0.0f)
        sample += fraction * (read (table, phase, position, juce::jmin (table.levels - 1, lower + 1)) - sample);
    for (size_t slot = 0; slot < 2; ++slot)
        if (modes[slot] == 6) sample = foldSample (sample, amounts[slot]);
    return sample;
}

float readCrossWarpedTable (const Wavetable& table, float phase, float position, float mip,
                           const WarpModes& modes, const WarpModes& crossModes,
                           const WarpModes& crossSources, const WarpAmounts& amounts,
                           const std::array<float, 5>& taps, bool highQuality = false)
{
    for (int slot = 1; slot >= 0; --slot)
    {
        const auto index = static_cast<size_t> (slot);
        if (crossModes[index] == 2)
            phase = wrapPhase (phase + amounts[index] * taps[static_cast<size_t> (crossSources[index])]);
        else if (crossModes[index] == 0)
            phase = warpedPhase (phase, modes[index], amounts[index]);
    }
    mip = juce::jlimit (0.0f, static_cast<float> (table.levels - 1), mip);
    const int lower = static_cast<int> (mip);
    const float fraction = mip - static_cast<float> (lower);
    auto read = highQuality ? readTableHigh : readTable;
    float sample = read (table, phase, position, lower);
    if (fraction > 0.0f)
        sample += fraction * (read (table, phase, position, juce::jmin (table.levels - 1, lower + 1)) - sample);
    for (size_t slot = 0; slot < 2; ++slot)
    {
        const float source = taps[static_cast<size_t> (crossSources[slot])];
        if (crossModes[slot] == 0 && modes[slot] == 6) sample = foldSample (sample, amounts[slot]);
        else if (crossModes[slot] == 3) sample *= 1.0f - amounts[slot] + amounts[slot] * (source + 1.0f) * 0.5f;
        else if (crossModes[slot] == 4) sample *= 1.0f - amounts[slot] + amounts[slot] * source;
    }
    return sample;
}

bool hasWarp (const WarpModes& modes, const WarpAmounts& amounts)
{
    return (modes[0] != 0 && amounts[0] > 0.0f) || (modes[1] != 0 && amounts[1] > 0.0f);
}

float warpMipOffset (const WarpModes& modes, const WarpAmounts& amounts)
{
    float expansion = 1.0f;
    for (size_t slot = 0; slot < 2; ++slot)
    {
        const float amount = amounts[slot];
        if (amount == 0.0f) continue;
        switch (modes[slot])
        {
            case 1: case 2: expansion *= 1.0f + 3.0f * amount; break;
            case 3: expansion *= 0.5f / (0.5f - 0.45f * amount); break;
            case 4: expansion *= 1.0f + 7.0f * amount; break;
            case 5: expansion *= 1.0f + amount; break;
            case 6: expansion *= 1.0f + 4.0f * amount; break;
            default: break;
        }
    }
    // Conservatively reduce source harmonics for phase expansion. Discontinuous
    // Sync/Mirror and nonlinear Fold still generate additional, non-bandlimited harmonics.
    return expansion == 1.0f ? 0.0f : std::log2 (expansion);
}

struct WarpMipState
{
    float value = 0.0f, target = 0.0f;
    bool valid = false;
    void set (float nextTarget)
    {
        target = nextTarget;
        if (! valid) value = target;
        valid = true;
    }
    float next()
    {
        value += 0.125f * (target - value);
        return value;
    }
};

void readAudio (const SampleData& sample, double position, float& left, float& right)
{
    const int length = sample.audio.getNumSamples();
    if (position < 0.0 || position > static_cast<double> (length - 1))
    {
        left = right = 0.0f;
        return;
    }
    const int a = static_cast<int> (position), b = juce::jmin (a + 1, length - 1);
    const float blend = static_cast<float> (position - a);
    const auto* l = sample.audio.getReadPointer (0);
    const auto* r = sample.audio.getReadPointer (sample.audio.getNumChannels() > 1 ? 1 : 0);
    left = l[a] + blend * (l[b] - l[a]);
    right = r[a] + blend * (r[b] - r[a]);
}

// High-quality playback reads the same sample data through a Catmull-Rom
// kernel. Taps are clamped at the buffer ends rather than wrapped, because an
// imported sample is not a periodic cycle; a zero-order edge is what a
// resampler's transient should see. The one-sample guard below keeps the read
// inside the buffer for the shortest legal sample.
void readAudioHigh (const SampleData& sample, double position, float& left, float& right)
{
    const int length = sample.audio.getNumSamples();
    if (position < 0.0 || position > static_cast<double> (length - 1))
    {
        left = right = 0.0f;
        return;
    }
    const int index = static_cast<int> (position);
    const float fraction = static_cast<float> (position - static_cast<double> (index));
    const int i0 = juce::jmax (0, index - 1);
    const int i1 = index;
    const int i2 = juce::jmin (length - 1, index + 1);
    const int i3 = juce::jmin (length - 1, index + 2);
    const auto* l = sample.audio.getReadPointer (0);
    const auto* r = sample.audio.getReadPointer (sample.audio.getNumChannels() > 1 ? 1 : 0);
    left = cubicBlend (l[i0], l[i1], l[i2], l[i3], fraction);
    right = cubicBlend (r[i0], r[i1], r[i2], r[i3], fraction);
}

double loopFadeLength (const SampleData& sample, double lower, double upper)
{
    return juce::jmin (sample.sampleRate * 0.005, (upper - lower) * 0.25);
}

void readPlayback (const SampleData& sample, double position, double lower, double upper,
                   bool loop, bool reverse, float& left, float& right, bool highQuality = false)
{
    auto read = highQuality ? readAudioHigh : readAudio;
    read (sample, position, left, right);
    if (position < lower || position > upper) { left = right = 0.0f; return; }
    const double width = juce::jmax (1.0, loopFadeLength (sample, lower, upper));
    const double distance = reverse ? position - lower : upper - position;
    if (loop && upper - lower > 4.0 && distance < width)
    {
        float nextL = 0.0f, nextR = 0.0f;
        const double nextPosition = reverse ? upper - (width - distance) : lower + (width - distance);
        read (sample, nextPosition, nextL, nextR);
        const float blend = static_cast<float> (1.0 - distance / width);
        left += blend * (nextL - left);
        right += blend * (nextR - right);
    }
    else if (! loop)
    {
        const float fade = static_cast<float> (juce::jlimit (0.0, 1.0,
            juce::jmin (position - lower, upper - position) / width));
        left *= fade; right *= fade;
    }
}

double advancePlayback (double position, double increment, double lower, double upper,
                        bool loop, double fadeWidth)
{
    position += increment;
    if (loop && upper - lower > 4.0)
    {
        const double loopLength = upper - lower - fadeWidth;
        if (position > upper)
            position = lower + fadeWidth + std::fmod (position - upper, loopLength);
        else if (position < lower)
            position = upper - fadeWidth - std::fmod (lower - position, loopLength);
    }
    return position;
}

std::shared_ptr<const Wavetable> createFactoryTable()
{
    constexpr int n = 2048;
    juce::AudioBuffer<float> source (1, n * 4);
    auto* data = source.getWritePointer (0);
    for (int i = 0; i < n; ++i)
    {
        const float p = static_cast<float> (i) / static_cast<float> (n);
        data[i] = std::sin (twoPi * p);
        data[n + i] = 1.0f - 4.0f * std::abs (p - 0.5f);
        data[2 * n + i] = 2.0f * p - 1.0f;
        data[3 * n + i] = p < 0.5f ? 1.0f : -1.0f;
    }
    return SynthEngine::makeWavetable (source, n);
}

struct EnvelopeRates
{
    std::array<double, 5> seconds {}, increment {}, samples {};
    std::array<float, 3> curve {}, exponent { 1, 1, 1 };
    bool advanced = false;
    void prepare (const EnvelopeSettings& settings, double sampleRate, double bpm)
    {
        for (int i = 0; i < 5; ++i)
        {
            const auto index = static_cast<size_t> (i);
            seconds[index] = envelopeStageSeconds (settings, i, bpm);
            samples[index] = seconds[index] * sampleRate;
            increment[index] = samples[index] > 0.0 ? 1.0 / samples[index] : 1.0;
        }
        curve = { settings.attackCurve, settings.decayCurve, settings.releaseCurve };
        for (size_t i = 0; i < curve.size(); ++i)
            exponent[i] = curve[i] == 0.0f ? 1.0f : std::exp2 (4.0f * curve[i]);
        advanced = settings.tempoSync || settings.delay != 0.0f || settings.hold != 0.0f
            || curve[0] != 0.0f || curve[1] != 0.0f || curve[2] != 0.0f;
    }
};

struct Envelope
{
    enum Stage { idle, attack, decay, sustain, release, delay, hold } stage = idle;
    float value = 0.0f, releaseStep = 0.0f;
    float releaseStart = 0.0f;
    double progress = 0.0, phaseAnchor = 0.0, phaseStep = 0.0;
    uint64_t phaseSamples = 0;
    bool advanced = false;
    void resetProgress (double position = 0.0)
    {
        progress = phaseAnchor = position; phaseStep = 0.0; phaseSamples = 0;
    }
    void start (const EnvelopeRates& rates)
    {
        value = 0.0f; releaseStart = 0.0f;
        advanced = rates.advanced;
        stage = advanced && rates.seconds[0] > 0.0 ? delay : attack;
        resetProgress();
    }
    void stop (float time, double sampleRate, const EnvelopeRates& rates)
    {
        if (stage != idle)
        {
            releaseStart = value;
            releaseStep = value / juce::jmax (1.0f, time * static_cast<float> (sampleRate));
            stage = release;
            advanced = rates.advanced;
            resetProgress();
        }
    }
    void reconcileMode (const EnvelopeSettings& settings, const EnvelopeRates& rates)
    {
        if (advanced == rates.advanced) return;
        if (rates.advanced)
        {
            // Transfer the old linear trajectory without restarting its stage.
            const double phase = stage == attack ? value
                : stage == decay ? (settings.sustain < 1.0f ? (1.0f - value) / (1.0f - settings.sustain) : 1.0)
                : stage == release ? (releaseStart > 0.0f ? 1.0f - value / releaseStart : 1.0) : 0.0;
            resetProgress (juce::jlimit (0.0, 1.0, phase));
        }
        else
        {
            // Resume the original recurrence from the audible level. Removing a
            // wait skips that wait; it never starts a new note or resets oscillators.
            if (stage == delay) { value = 0.0f; stage = attack; }
            else if (stage == hold) { value = 1.0f; stage = decay; }
            else if (stage == release)
                releaseStep = value / static_cast<float> (juce::jmax (1.0, (1.0 - progress) * rates.samples[4]));
        }
        advanced = rates.advanced;
    }
    float nextAdvanced (const EnvelopeSettings& settings, const EnvelopeRates& rates)
    {
        // At most five zero-length stages may be skipped in a sample. Nonzero
        // stages output their final sample before the next stage consumes time.
        for (int skipped = 0; skipped < 6; ++skipped)
        {
            if (stage == idle) return value;
            if (stage == sustain) return value = settings.sustain;
            const int timed = stage == delay ? 0 : stage == attack ? 1 : stage == hold ? 2 : stage == decay ? 3 : 4;
            const auto index = static_cast<size_t> (timed);
            const bool instant = rates.seconds[index] == 0.0;
            if (instant) progress = 1.0;
            else
            {
                const double step = rates.increment[index];
                if (step != phaseStep) { phaseAnchor = progress; phaseSamples = 0; phaseStep = step; }
                progress = juce::jmin (1.0, phaseAnchor + static_cast<double> (++phaseSamples) * step);
                if (progress >= 1.0 - 1.0e-14) progress = 1.0;
            }
            const float t = static_cast<float> (progress);
            if (stage == delay) value = 0.0f;
            else if (stage == hold) value = 1.0f;
            else
            {
                const size_t curveIndex = stage == attack ? 0u : stage == decay ? 1u : 2u;
                const float shaped = rates.curve[curveIndex] == 0.0f ? t : std::pow (t, rates.exponent[curveIndex]);
                value = stage == attack ? shaped
                    : stage == decay ? 1.0f + (settings.sustain - 1.0f) * shaped
                    : releaseStart + (0.0f - releaseStart) * shaped;
            }
            if (progress >= 1.0)
            {
                stage = stage == delay ? attack : stage == attack ? hold : stage == hold ? decay : stage == decay ? sustain : idle;
                resetProgress();
            }
            if (! instant) return value;
        }
        return value;
    }
    float next (const EnvelopeSettings& settings, float attackStep, float decayStep, const EnvelopeRates& rates)
    {
        reconcileMode (settings, rates);
        if (advanced) return nextAdvanced (settings, rates);
        // Preserve the original arithmetic and transition order byte-for-byte
        // when all new timing/curve controls are at their defaults.
        switch (stage)
        {
            case attack:
                value += attackStep;
                if (value >= 1.0f) { value = 1.0f; stage = decay; }
                break;
            case decay:
                value -= decayStep;
                if (value <= settings.sustain) { value = settings.sustain; stage = sustain; }
                break;
            case sustain: value = settings.sustain; break;
            case release:
                value -= releaseStep;
                if (value <= 0.0f) { value = 0.0f; stage = idle; }
                break;
            case idle: break;
            case delay: case hold: break;
        }
        return value;
    }
};

struct StateVariableFilter
{
    float ic1 = 0.0f, ic2 = 0.0f;
    float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, damping = 1.0f;
    // Every Stage 5 model past the legacy one owns private state here. None of
    // it is read unless that model is the active one, so an untouched program
    // renders the exact samples it did before the models existed.
    std::array<float, 4> ladder {};
    float ladderGain = 0.0f, ladderFeedback = 0.0f;
    std::array<float, 3> bandIc1 {}, bandIc2 {}, bandA1 {}, bandA2 {}, bandA3 {};
    // filterModelCount and the model ids live in SynthEngine.h so the host
    // parameter list can name them.
    std::array<float, 4> bandGain {};
    std::array<float, 3> bandRatio {};

    void set (float hz, float resonance, double sampleRate, int model = 0)
    {
        const float g = std::tan (pi * hz / static_cast<float> (sampleRate));
        damping = 2.0f - 1.94f * resonance;
        a1 = 1.0f / (1.0f + g * (g + damping));
        a2 = g * a1;
        a3 = g * a2;
        if (model == filterModelLadder)
        {
            // Zero-delay feedback: the loop is solved from the integrator
            // states themselves, so it needs no delayed sample and stays
            // exact while the cutoff is swept at audio rate.
            ladderGain = g / (1.0f + g);
            ladderFeedback = juce::jlimit (0.0f, 4.2f, 4.0f * resonance);
        }
        else if (model == filterModelFormant || model == filterModelComb)
        {
            const bool formant = model == filterModelFormant;
            const float limit = static_cast<float> (sampleRate) * 0.45f;
            bandRatio = formant ? std::array<float, 3> { 2.4f, 3.9f, 5.6f }
                                : std::array<float, 3> { 2.0f, 3.0f, 4.0f };
            bandGain = formant ? std::array<float, 4> { 0.52f, 0.38f, 0.26f, 0.17f }
                                : std::array<float, 4> { 0.48f, 0.30f, 0.20f, 0.13f };
            for (size_t band = 0; band < 3; ++band)
            {
                const float centre = juce::jmin (hz * bandRatio[band], limit);
                const float bandG = std::tan (pi * centre / static_cast<float> (sampleRate));
                bandA1[band] = 1.0f / (1.0f + bandG * (bandG + damping));
                bandA2[band] = bandG * bandA1[band];
                bandA3[band] = bandG * bandA2[band];
            }
        }
    }

    void copyCoefficients (const StateVariableFilter& other)
    {
        a1 = other.a1; a2 = other.a2; a3 = other.a3; damping = other.damping;
        ladderGain = other.ladderGain; ladderFeedback = other.ladderFeedback;
        bandA1 = other.bandA1; bandA2 = other.bandA2; bandA3 = other.bandA3;
        bandGain = other.bandGain; bandRatio = other.bandRatio;
    }

    float processLegacy (float x, int type)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return type == 1 ? x - damping * v1 - v2 : (type == 2 ? v1 : v2);
    }

    float processLadder (float x, int type)
    {
        const float G = ladderGain;
        const float G2 = G * G, G3 = G2 * G, G4 = G3 * G;
        const float k = ladderFeedback;
        const float passive = (1.0f - G) * (G3 * ladder[0] + G2 * ladder[1] + G * ladder[2] + ladder[3]);
        // The feedback is soft-limited so a driven self-oscillation saturates
        // instead of diverging, which is the whole point of the model.
        const float fourth = juce::jlimit (-12.0f, 12.0f, (G4 * x + passive) / (1.0f + k * G4));
        float stem = x - k * std::tanh (fourth);
        std::array<float, 4> tap {};
        for (size_t pole = 0; pole < 4; ++pole)
        {
            const float v = (stem - ladder[pole]) * G;
            tap[pole] = v + ladder[pole];
            ladder[pole] = juce::jlimit (-12.0f, 12.0f, tap[pole] + v);
            stem = tap[pole];
        }
        return type == 1 ? x - 4.0f * tap[0] + 6.0f * tap[1] - 4.0f * tap[2] + tap[3]
                         : (type == 2 ? 4.0f * (tap[1] - tap[2]) : std::tanh (tap[3]));
    }

    float processBands (float x)
    {
        float sum = bandGain[0] * ic2;
        for (size_t band = 0; band < 3; ++band)
        {
            const float v3 = x - bandIc2[band];
            const float v1 = bandA1[band] * bandIc1[band] + bandA2[band] * v3;
            const float v2 = bandIc2[band] + bandA2[band] * bandIc1[band] + bandA3[band] * v3;
            bandIc1[band] = 2.0f * v1 - bandIc1[band];
            bandIc2[band] = 2.0f * v2 - bandIc2[band];
            sum += bandGain[band + 1] * v1;
        }
        return sum;
    }

    float process (float x, int type, int model)
    {
        if (model == filterModelSvf) return processLegacy (x, type);
        if (model == filterModelLadder) return processLadder (x, type);
        if (model == filterModelFormant || model == filterModelComb) return processBands (x);
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        // Notch, peak and all-pass are mixes of the two integrators the
        // legacy filter already runs, so they cost one add and one multiply.
        const float low = v2, band = v1, high = x - damping * v1 - v2;
        if (model == filterModelNotch) return low + high;
        if (model == filterModelPeak) return low - high;
        return x - 2.0f * damping * band;
    }
};

struct StereoSignal
{
    float left = 0.0f, right = 0.0f;
    void add (const StereoSignal& other) { left += other.left; right += other.right; }
};

struct WarpDcBlocker
{
    StereoSignal previousInput, previousOutput;
    float wet = 0.0f;

    StereoSignal process (StereoSignal input, StereoSignal reference, bool active, float pole, float fadeStep)
    {
        if (! active && wet == 0.0f)
        {
            *this = WarpDcBlocker {};
            return input; // An untouched Off/zero path stays byte-identical.
        }
        // Remove only the DC introduced by the warp. Filtering the full waveform
        // would change its low-frequency response at arbitrarily small amounts.
        const StereoSignal difference = active
            ? StereoSignal { input.left - reference.left, input.right - reference.right } : StereoSignal {};
        const StereoSignal filtered { difference.left - previousInput.left + pole * previousOutput.left,
                                      difference.right - previousInput.right + pole * previousOutput.right };
        previousInput = difference; previousOutput = filtered;
        wet = juce::jlimit (0.0f, 1.0f, wet + (active ? fadeStep : -fadeStep));
        if (wet == 0.0f) { *this = WarpDcBlocker {}; return input; }
        return { input.left + wet * (filtered.left - difference.left),
                 input.right + wet * (filtered.right - difference.right) };
    }
};

struct FilterTopology
{
    std::array<bool, 2> enabled { true, false };
    std::array<int, 2> type {}, model {}, slope {};
    std::array<int, 5> routes {};
    int routing = 0;

    bool operator== (const FilterTopology& other) const
    {
        return enabled == other.enabled && type == other.type && model == other.model
            && slope == other.slope && routes == other.routes && routing == other.routing;
    }
    bool operator!= (const FilterTopology& other) const { return ! (*this == other); }
};

FilterTopology filterTopology (const SynthSettings& settings)
{
    return { { settings.filterEnabled, settings.filter2Enabled },
             { settings.filterType, settings.filter2Type },
             { settings.filterModel, settings.filter2Model },
             { settings.filterSlope, settings.filter2Slope },
             settings.filterRoutes, settings.filterRouting };
}

struct StereoFilter
{
    std::array<StateVariableFilter, 2> left, right;

    void set (const StateVariableFilter& coefficients)
    {
        for (auto& stage : left) stage.copyCoefficients (coefficients);
        for (auto& stage : right) stage.copyCoefficients (coefficients);
    }
    StereoSignal process (StereoSignal input, bool enabled, int type, int slope, int model)
    {
        if (! enabled) return input;
        input.left = left[0].process (input.left, type, model);
        input.right = right[0].process (input.right, type, model);
        if (slope != 0)
        {
            input.left = left[1].process (input.left, type, model);
            input.right = right[1].process (input.right, type, model);
        }
        return input;
    }
};

struct FilterNetwork
{
    // The shared (Both) and exclusive inputs need independent integrator states.
    std::array<StereoFilter, 2> both, exclusive;

    void set (const std::array<StateVariableFilter, 2>& coefficients)
    {
        for (size_t filter = 0; filter < 2; ++filter)
        {
            both[filter].set (coefficients[filter]);
            exclusive[filter].set (coefficients[filter]);
        }
    }
    void transition (const FilterTopology& previous, const FilterTopology& next)
    {
        std::array<bool, 4> changedGroups {};
        for (size_t source = 0; source < previous.routes.size(); ++source)
            if (previous.routes[source] != next.routes[source])
            {
                changedGroups[static_cast<size_t> (previous.routes[source])] = true;
                changedGroups[static_cast<size_t> (next.routes[source])] = true;
            }
        // A frozen unused path must never resurrect an earlier source's ringing.
        // Order changes also alter the input history of the shared filter pair,
        // and a new model cannot inherit integrators that belonged to another.
        if (changedGroups[0] || previous.routing != next.routing
            || previous.model[0] != next.model[0] || previous.model[1] != next.model[1]) both = {};
        if (changedGroups[1]) exclusive[0] = StereoFilter {};
        if (changedGroups[2]) exclusive[1] = StereoFilter {};
        for (size_t filter = 0; filter < 2; ++filter)
        {
            if (! previous.enabled[filter] && next.enabled[filter])
            {
                both[filter] = StereoFilter {};
                exclusive[filter] = StereoFilter {};
            }
            else if (previous.slope[filter] == 0 && next.slope[filter] != 0)
            {
                both[filter].left[1] = both[filter].right[1] = StateVariableFilter {};
                exclusive[filter].left[1] = exclusive[filter].right[1] = StateVariableFilter {};
            }
        }
    }
    StereoSignal process (const std::array<StereoSignal, 5>& sources,
                          const FilterTopology& topology, float balance)
    {
        std::array<StereoSignal, 4> groups {};
        std::array<bool, 4> used {};
        for (size_t source = 0; source < 3; ++source)
        {
            const auto route = static_cast<size_t> (topology.routes[source]);
            groups[route].add (sources[source]); used[route] = true;
        }
        const auto subRoute = static_cast<size_t> (topology.routes[3]);
        const auto noiseRoute = static_cast<size_t> (topology.routes[4]);
        if (subRoute == noiseRoute)
        {
            // Keep the legacy sum order for the default single-filter patch.
            groups[subRoute].add ({ sources[3].left + sources[4].left, sources[3].right + sources[4].right });
            used[subRoute] = true;
        }
        else
        {
            groups[subRoute].add (sources[3]); used[subRoute] = true;
            groups[noiseRoute].add (sources[4]); used[noiseRoute] = true;
        }
        auto apply = [&] (StereoFilter& filter, StereoSignal input, size_t index)
        {
            return filter.process (input, topology.enabled[index], topology.type[index],
                                    topology.slope[index], topology.model[index]);
        };
        StereoSignal a {}, b {}, shared {};
        if (used[1]) a = apply (exclusive[0], groups[1], 0);
        if (used[2]) b = apply (exclusive[1], groups[2], 1);
        if (topology.routing == 2)
        {
            if (used[0])
            {
                a.add (apply (both[0], groups[0], 0));
                b.add (apply (both[1], groups[0], 1));
            }
            // A disabled branch is identity, including its parallel balance weight.
            shared = { a.left * (1.0f - balance) + b.left * balance,
                       a.right * (1.0f - balance) + b.right * balance };
        }
        else
        {
            if (used[0])
                shared = topology.routing == 0
                    ? apply (both[1], apply (both[0], groups[0], 0), 1)
                    : apply (both[0], apply (both[1], groups[0], 1), 0);
            shared.add (a); shared.add (b);
        }
        shared.add (groups[3]);
        return shared;
    }
};

struct Grain
{
    bool active = false;
    int age = 0, length = 1, unisonIndex = 0;
    double position = 0.0, increment = 1.0;
    double windowCos = 1.0, windowSin = 0.0, stepCos = 1.0, stepSin = 0.0;
    float leftGain = 0.70710678f, rightGain = 0.70710678f;
};

struct SampleOscillator
{
    int mode = -1;
    bool loop = false, reverse = false;
    double lower = 0.0, upper = 1.0, grainCountdown = 0.0;
    std::array<double, maxUnison> position {}, increment {};
    std::array<int, maxUnison> age {};
    std::array<bool, maxUnison> finished {};
    std::array<Grain, maxGrains> grains;
    int activeGrains = 0;
    uint32_t grainCounter = 0;
    float lastLeft = 0.0f, lastRight = 0.0f, oldLeft = 0.0f, oldRight = 0.0f;
    float lastTap = 0.0f, oldTap = 0.0f;
    int fadeRemaining = 0;
};

struct Voice
{
    bool active = false, keyDown = false, sustained = false;
    int note = 0, channel = 0, controlCounter = 0;
    uint64_t age = 0;
    float velocity = 0.0f, noteHz = 440.0f, subPhase = 0.0f, subIncrement = 0.0f;
    // Per-note MPE expression. A stolen voice is reset with Voice {}, so the
    // bend of the note that used to own this slot can never leak into the new
    // one; that reset is the whole cleanup contract for reused member channels.
    MpeNoteExpression expression;
    double currentNote = 69.0, targetNote = 69.0, glideStep = 0.0;
    int glideRemaining = 0, velocityRemaining = 0;
    float targetVelocity = 0.0f, velocityStep = 0.0f;
    float lastLeft = 0.0f, lastRight = 0.0f, tailLeft = 0.0f, tailRight = 0.0f;
    int tailRemaining = 0;
    std::array<std::array<float, maxUnison>, 3> phase {}, increment {}, gainLeft {}, gainRight {};
    std::array<std::array<int, maxUnison>, 3> mip {};
    std::array<SampleOscillator, 3> sampleOsc;
    // Multisample mode resolves one zone per note-on. The raw pointer stays valid
    // because activeMaps and retiredMaps keep the owning map alive, and every
    // zone owns its SampleData through a shared_ptr.
    std::array<const SampleData*, 3> zoneSample {};
    std::array<double, 3> zoneRootNote { 60.0, 60.0, 60.0 };
    std::array<float, 3> zoneGain { 1.0f, 1.0f, 1.0f };
    std::array<float, 3> zonePan {};
    // Per-region amplifier envelopes from the SFZ ampeg_* opcodes. A region that
    // wrote none leaves zoneEnvActive false and the whole path is skipped, which
    // is what keeps every pre-3C render byte-identical.
    std::array<Envelope, 3> zoneAmp;
    std::array<EnvelopeSettings, 3> zoneAmpSettings;
    std::array<EnvelopeRates, 3> zoneAmpRates;
    std::array<float, 3> zoneAttackStep {}, zoneDecayStep {};
    std::array<bool, 3> zoneEnvActive {};
    // Spectral mode keeps its own overlap-add ring per oscillator. It is a
    // fixed 36 KB each (three 2048-sample float buffers plus the phase-locking
    // tables), so sixteen voices cost under two megabytes of state that is
    // never allocated on the audio thread.
    std::array<SpectralVoice, 3> spectralOsc;
    // The scan head lives here rather than inside SpectralVoice so a Speed
    // change never re-scales the note backwards: the engine advances the head
    // itself and hands the reader a frozen position. It is normalised 0..1 over
    // the analysis, in the same units as wavetable position.
    // Turns travelled since note-on, 0..1 over the whole analysis. Nothing is
    // remembered about where the last note stopped: the head is always
    // Position + this offset, so a new note starts exactly where the knob says.
    std::array<double, 3> spectralHead {};
    std::array<std::array<WarpDcBlocker, 2>, 3> warpDc;
    std::array<std::array<WarpMipState, 2>, 3> warpMip;
    std::array<std::array<std::array<float, maxUnison>, 2>, 3> fmOffset {};
    std::array<std::array<WarpDcBlocker, 2>, 3> warpTapDc;
    std::array<float, 5> crossTaps {};
    std::array<double, lfoCount> lfoPhase {};
    std::array<float, lfoCount> lfoPhaseMod {}, lfoReadPosition {};
    std::array<float, macroCount> macroIncoming {}, macroReadValues {};
    unsigned macroControlFlushMask = 0;
    int macroControlFlushRemaining = 0;
    bool macroReadValid = false;
    std::array<uint32_t, lfoCount> lfoCycle {};
    std::array<float, lfoCount> lfoRandom {};
    std::array<ChaosLfoState, lfoCount> chaosLfos;
    std::array<std::array<float, 3>, lfoCount> lfoChaosReadPoint {};
    std::array<int, lfoCount> lfoMode { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
    Envelope amp, filter;
    std::array<Envelope, 2> extraEnvelopes;
    std::array<StateVariableFilter, 2> filterCoefficients;
    std::array<FilterNetwork, 2> filterBanks;
    // Buses 1 and 2 own a private filter pair each. Main keeps the filterBanks
    // above, so the whole pre-bus signal path is untouched; these two are only
    // transitioned and processed once a source actually routes off Main.
    std::array<std::array<FilterNetwork, 2>, 2> busFilterBanks;
};

struct MonoNote
{
    uint32_t count = 0;
    uint64_t order = 0;
    int velocity = 0;
    bool latched = false;
    bool eligible() const { return count != 0 || latched; }
};

EnvelopeSettings sanitiseEnvelope (EnvelopeSettings e)
{
    e.attack = finiteClamp (e.attack, 0.0005f, 20.0f, 0.01f);
    e.decay = finiteClamp (e.decay, 0.001f, 20.0f, 0.2f);
    e.sustain = finiteClamp (e.sustain, 0.0f, 1.0f, 0.7f);
    e.release = finiteClamp (e.release, 0.002f, 30.0f, 0.3f);
    e.delay = finiteClamp (e.delay, 0.0f, 8.0f);
    e.hold = finiteClamp (e.hold, 0.0f, 8.0f);
    e.attackCurve = finiteClamp (e.attackCurve, -1.0f, 1.0f);
    e.decayCurve = finiteClamp (e.decayCurve, -1.0f, 1.0f);
    e.releaseCurve = finiteClamp (e.releaseCurve, -1.0f, 1.0f);
    for (auto& division : e.divisions) division = juce::jlimit (0, 13, division);
    return e;
}

SynthSettings sanitise (SynthSettings s)
{
    for (auto& o : s.osc)
    {
        o.position = finiteClamp (o.position, 0.0f, 1.0f);
        o.level = finiteClamp (o.level, 0.0f, 1.0f);
        o.semitone = finiteClamp (o.semitone, -48.0f, 48.0f);
        o.fine = finiteClamp (o.fine, -100.0f, 100.0f);
        o.detune = finiteClamp (o.detune, 0.0f, 100.0f, 12.0f);
        o.pan = finiteClamp (o.pan, -1.0f, 1.0f);
        o.phase = finiteClamp (o.phase, 0.0f, 1.0f);
        o.phaseRandom = finiteClamp (o.phaseRandom, 0.0f, 1.0f);
        o.unison = juce::jlimit (1, maxUnison, o.unison);
        o.mode = juce::jlimit (0, 4, o.mode);
        o.rootNote = juce::jlimit (0, 127, o.rootNote);
        o.grainSize = finiteClamp (o.grainSize, 0.01f, 0.5f, 0.08f);
        o.grainDensity = finiteClamp (o.grainDensity, 2.0f, 80.0f, 16.0f);
        o.grainSpray = finiteClamp (o.grainSpray, 0.0f, 1.0f, 0.1f);
        o.spectralSpeed = finiteClamp (o.spectralSpeed, 0.0, 4.0, 1.0);
        o.spectralFormant = finiteClamp (o.spectralFormant, -24.0, 24.0, 0.0);
        o.spectralTilt = finiteClamp (o.spectralTilt, -1.0, 1.0, 0.0);
        for (size_t slot = 0; slot < 2; ++slot)
        {
            o.warpMode[slot] = juce::jlimit (0, 6, o.warpMode[slot]);
            o.warpAmount[slot] = finiteClamp (o.warpAmount[slot], 0.0f, 1.0f);
            o.crossMode[slot] = juce::jlimit (0, 4, o.crossMode[slot]);
            o.crossSource[slot] = juce::jlimit (0, 4, o.crossSource[slot]);
        }
    }
    s.voiceMode = juce::jlimit (0, 2, s.voiceMode);
    s.glideTime = finiteClamp (s.glideTime, 0.0f, 2.0f);
    s.sub = finiteClamp (s.sub, 0.0f, 1.0f);
    s.noise = finiteClamp (s.noise, 0.0f, 1.0f);
    s.cutoff = finiteClamp (s.cutoff, 20.0f, 22000.0f, 12000.0f);
    s.resonance = finiteClamp (s.resonance, 0.0f, 1.0f);
    s.filterEnv = finiteClamp (s.filterEnv, -1.0f, 1.0f);
    s.filter2Cutoff = finiteClamp (s.filter2Cutoff, 20.0f, 22000.0f, 12000.0f);
    s.filter2Resonance = finiteClamp (s.filter2Resonance, 0.0f, 1.0f, 0.15f);
    s.filter2Env = finiteClamp (s.filter2Env, -1.0f, 1.0f);
    s.filterBalance = finiteClamp (s.filterBalance, 0.0f, 1.0f, 0.5f);
    s.filterKeyTrack = finiteClamp (s.filterKeyTrack, 0.0f, 1.0f);
    s.filter2KeyTrack = finiteClamp (s.filter2KeyTrack, 0.0f, 1.0f);
    s.drive = finiteClamp (s.drive, 0.0f, 1.0f);
    s.master = finiteClamp (s.master, 0.0f, 1.0f, 0.65f);
    s.filterType = juce::jlimit (0, 2, s.filterType);
    s.filter2Type = juce::jlimit (0, 2, s.filter2Type);
    s.filterModel = juce::jlimit (0, static_cast<int> (filterModelCount) - 1, s.filterModel);
    s.filter2Model = juce::jlimit (0, static_cast<int> (filterModelCount) - 1, s.filter2Model);
    s.filterRouting = juce::jlimit (0, 2, s.filterRouting);
    s.filterSlope = juce::jlimit (0, 1, s.filterSlope);
    s.filter2Slope = juce::jlimit (0, 1, s.filter2Slope);
    for (auto& route : s.filterRoutes) route = juce::jlimit (0, 3, route);
    s.amp = sanitiseEnvelope (s.amp);
    s.filter = sanitiseEnvelope (s.filter);
    for (auto& envelope : s.extraEnvelopes) envelope = sanitiseEnvelope (envelope);
    for (int i = 0; i < static_cast<int> (lfoCount); ++i)
    {
        s.lfoRate[static_cast<size_t> (i)] = finiteClamp (s.lfoRate[static_cast<size_t> (i)], 0.01f, 40.0f, 1.0f);
        const auto index = static_cast<size_t> (i);
        s.lfoShape[index] = juce::jlimit (0, 7, s.lfoShape[index]);
        s.lfoDivision[index] = juce::jlimit (0, 11, s.lfoDivision[index]);
        s.lfoMode[index] = juce::jlimit (0, 2, s.lfoMode[index]);
        s.lfoInterpolation[index] = juce::jlimit (0, 1, s.lfoInterpolation[index]);
        s.lfoPhaseOffset[index] = finiteClamp (s.lfoPhaseOffset[index], 0.0f, 1.0f);
        s.lfoDirection[index] = juce::jlimit (0, 2, s.lfoDirection[index]);
        s.lfoAudioRateHz[index] = finiteClamp (s.lfoAudioRateHz[index], 20.0f, 1000.0f, 100.0f);
        for (size_t point = 0; point < 33; ++point)
            s.lfoPoints[index][point] = finiteClamp (s.lfoPoints[index][point], -1.0f, 1.0f, defaultLfoPoints[point]);
    }
    s.swingAmount = finiteClamp (s.swingAmount, 0.0f, 1.0f);
    s.swingDivision = juce::jlimit (0, 1, s.swingDivision);
    for (auto& m : s.macros) m = finiteClamp (m, 0.0f, 1.0f);
    for (auto& r : s.routes) r = sanitiseModRoute (r);
    s.chorus = finiteClamp (s.chorus, 0.0f, 1.0f);
    s.delayMix = finiteClamp (s.delayMix, 0.0f, 1.0f);
    s.delayTime = finiteClamp (s.delayTime, 0.01f, 2.0f, 0.3f);
    s.delayFeedback = finiteClamp (s.delayFeedback, 0.0f, 0.92f, 0.3f);
    s.reverb = finiteClamp (s.reverb, 0.0f, 1.0f);
    s.reverbSize = finiteClamp (s.reverbSize, 0.0f, 1.0f, 0.5f);
    // The rack: a slot holding an unknown value is dropped rather than trusted,
    // and a value repeated twice keeps only its first occurrence.
    std::array<bool, fxTypeCount> used {};
    std::array<int, fxSlotCount> slots {};
    for (size_t i = 0; i < static_cast<size_t> (fxSlotCount); ++i)
    {
        const int type = s.fxSlots[i];
        if (type < 0 || type >= fxTypeCount || used[static_cast<size_t> (type)])
        {
            slots[i] = fxNone;
            continue;
        }
        used[static_cast<size_t> (type)] = true;
        slots[i] = type;
    }
    s.fxSlots = slots;
    for (auto& band : s.eqLow) band = finiteClamp (band, -18.0f, 18.0f);
    for (auto& band : s.eqMid) band = finiteClamp (band, -18.0f, 18.0f);
    for (auto& band : s.eqHigh) band = finiteClamp (band, -18.0f, 18.0f);
    s.eqMidFrequency = finiteClamp (s.eqMidFrequency, 200.0f, 6000.0f, 1000.0f);
    s.compressorThreshold = finiteClamp (s.compressorThreshold, -48.0f, 0.0f);
    s.compressorRatio = finiteClamp (s.compressorRatio, 1.0f, 20.0f, 4.0f);
    s.compressorAttack = finiteClamp (s.compressorAttack, 0.0005f, 0.5f, 0.01f);
    s.compressorRelease = finiteClamp (s.compressorRelease, 0.005f, 2.0f, 0.15f);
    s.compressorMakeup = finiteClamp (s.compressorMakeup, 0.0f, 24.0f);
    s.phaserRate = finiteClamp (s.phaserRate, 0.02f, 8.0f, 0.4f);
    s.phaserDepth = finiteClamp (s.phaserDepth, 0.0f, 1.0f, 0.6f);
    s.phaserCentre = finiteClamp (s.phaserCentre, 60.0f, 6000.0f, 700.0f);
    s.phaserFeedback = finiteClamp (s.phaserFeedback, 0.0f, 0.9f, 0.3f);
    s.phaserStages = juce::jlimit (1, 8, s.phaserStages);
    s.mpeZones = sanitiseMpeZones (s.mpeZones);
    s.mpeBendRange = juce::jlimit (0, mpeBendRangeCount - 1, s.mpeBendRange);
    for (auto& route : s.busRoute) route = juce::jlimit (0, 2, route);
    for (auto& level : s.busLevel) level = juce::jlimit (0.0f, 2.0f, level);
    for (auto& send : s.busRackSend) send = juce::jlimit (0.0f, 1.0f, send);
    s.qualityTier = juce::jlimit (0, static_cast<int> (qualityTierCount) - 1, s.qualityTier);
    s.renderQualityTier = s.renderQualityTier < 0 ? -1
        : juce::jlimit (0, static_cast<int> (qualityTierCount) - 1, s.renderQualityTier);
    return s;
}
}

// One biquad. A zero-gain shelf collapses to a passthrough on the first
// sample (b0 = 1, everything else 0), so an EQ slot left at 0 dB costs four
// multiplies and changes nothing.
struct RackBiquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    float z1L = 0.0f, z2L = 0.0f, z1R = 0.0f, z2R = 0.0f;

    void reset() { z1L = z2L = z1R = z2R = 0.0f; }

    void setLowShelf (float gainDb, float hz, double sampleRate)
    {
        if (std::abs (gainDb) < 1.0e-4f) { *this = RackBiquad {}; return; }
        const double a = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * pi * juce::jlimit (20.0, sampleRate * 0.45, (double) hz) / sampleRate;
        const double cs = std::cos (w), sn = std::sin (w);
        const double alpha = sn / 2.0 * std::sqrt ((a + 1.0 / a) * (1.0 / 0.9 - 1.0) + 2.0);
        const double twoSqrtAAlpha = 2.0 * std::sqrt (a) * alpha;
        const double a0 = (a + 1.0) + (a - 1.0) * cs + twoSqrtAAlpha;
        b0 = static_cast<float> (a * ((a + 1.0) - (a - 1.0) * cs + twoSqrtAAlpha) / a0);
        b1 = static_cast<float> (2.0 * a * ((a - 1.0) - (a + 1.0) * cs) / a0);
        b2 = static_cast<float> (a * ((a + 1.0) - (a - 1.0) * cs - twoSqrtAAlpha) / a0);
        a1 = static_cast<float> (-2.0 * ((a - 1.0) + (a + 1.0) * cs) / a0);
        a2 = static_cast<float> (((a + 1.0) + (a - 1.0) * cs - twoSqrtAAlpha) / a0);
    }

    void setHighShelf (float gainDb, float hz, double sampleRate)
    {
        if (std::abs (gainDb) < 1.0e-4f) { *this = RackBiquad {}; return; }
        const double a = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * pi * juce::jlimit (20.0, sampleRate * 0.45, (double) hz) / sampleRate;
        const double cs = std::cos (w), sn = std::sin (w);
        const double alpha = sn / 2.0 * std::sqrt ((a + 1.0 / a) * (1.0 / 0.9 - 1.0) + 2.0);
        const double twoSqrtAAlpha = 2.0 * std::sqrt (a) * alpha;
        const double a0 = (a + 1.0) - (a - 1.0) * cs + twoSqrtAAlpha;
        b0 = static_cast<float> (a * ((a + 1.0) + (a - 1.0) * cs + twoSqrtAAlpha) / a0);
        b1 = static_cast<float> (-2.0 * a * ((a - 1.0) + (a + 1.0) * cs) / a0);
        b2 = static_cast<float> (a * ((a + 1.0) + (a - 1.0) * cs - twoSqrtAAlpha) / a0);
        a1 = static_cast<float> (2.0 * ((a - 1.0) - (a + 1.0) * cs) / a0);
        a2 = static_cast<float> (((a + 1.0) - (a - 1.0) * cs - twoSqrtAAlpha) / a0);
    }

    void setMidPeak (float gainDb, float hz, double sampleRate)
    {
        if (std::abs (gainDb) < 1.0e-4f) { *this = RackBiquad {}; return; }
        const double a = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * pi * juce::jlimit (20.0, sampleRate * 0.45, (double) hz) / sampleRate;
        const double cs = std::cos (w), sn = std::sin (w);
        const double alpha = sn / (2.0 * 0.9);
        const double a0 = 1.0 + alpha / a;
        b0 = static_cast<float> ((1.0 + alpha * a) / a0);
        b1 = static_cast<float> (-2.0 * cs / a0);
        b2 = static_cast<float> ((1.0 - alpha * a) / a0);
        a1 = static_cast<float> (-2.0 * cs / a0);
        a2 = static_cast<float> ((1.0 - alpha / a) / a0);
    }

    void process (float* left, float* right, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            const float xl = left[i];
            const float yl = b0 * xl + z1L;
            z1L = b1 * xl - a1 * yl + z2L;
            z2L = b2 * xl - a2 * yl;
            left[i] = yl;

            const float xr = right[i];
            const float yr = b0 * xr + z1R;
            z1R = b1 * xr - a1 * yr + z2R;
            z2R = b2 * xr - a2 * yr;
            right[i] = yr;
        }
    }
};

// Stereo-linked peak compressor. The detector is rectified and smoothed in the
// linear domain, the gain computer works in dB, and both channels share one gain
// so the image never shifts while it works.
struct RackCompressor
{
    float thresholdDb = 0.0f, ratio = 4.0f, attack = 0.01f, release = 0.15f, makeupDb = 0.0f;
    float envelope = 0.0f, attackCoeff = 1.0f, releaseCoeff = 1.0f;

    void set (float threshold, float newRatio, float newAttack, float newRelease, float makeup, double sampleRate)
    {
        thresholdDb = juce::jlimit (-48.0f, 0.0f, threshold);
        ratio = juce::jlimit (1.0f, 20.0f, newRatio);
        attack = juce::jlimit (0.0005f, 0.5f, newAttack);
        release = juce::jlimit (0.005f, 2.0f, newRelease);
        makeupDb = juce::jlimit (0.0f, 24.0f, makeup);
        const auto sr = static_cast<float> (juce::jmax (1000.0, sampleRate));
        attackCoeff = 1.0f - std::exp (-1.0f / (attack * sr));
        releaseCoeff = 1.0f - std::exp (-1.0f / (release * sr));
    }

    void reset() { envelope = 0.0f; }

    void process (float* left, float* right, int count)
    {
        // A ratio of one is mathematically unity; skip the loop so an idling
        // compressor cannot colour the signal through rounding.
        if (ratio <= 1.0001f && std::abs (makeupDb) < 1.0e-4f) return;
        for (int i = 0; i < count; ++i)
        {
            const float detector = juce::jmax (std::abs (left[i]), std::abs (right[i]));
            const float coeff = detector > envelope ? attackCoeff : releaseCoeff;
            envelope += coeff * (detector - envelope);
            const float db = juce::Decibels::gainToDecibels (juce::jmax (envelope, 1.0e-6f), -120.0f);
            float reductionDb = 0.0f;
            if (db > thresholdDb)
                reductionDb = db - (thresholdDb + (db - thresholdDb) / ratio);
            const float gain = juce::Decibels::decibelsToGain (makeupDb - reductionDb, -120.0f);
            left[i] *= gain;
            right[i] *= gain;
        }
    }
};

// Cascaded all-pass phaser with a shared LFO. Eight stages cover the deepest
// setting; the count setting walks the same coefficient through fewer of them.
struct RackPhaser
{
    float rate = 0.4f, depth = 0.6f, centre = 700.0f, feedback = 0.3f;
    int stages = 4;
    double phase = 0.0;
    std::array<float, 8> zL {}, zR {};
    float feedbackL = 0.0f, feedbackR = 0.0f;

    void reset() { zL.fill (0.0f); zR.fill (0.0f); feedbackL = feedbackR = 0.0f; phase = 0.0; }

    void process (float* left, float* right, int count, double sampleRate)
    {
        const int used = juce::jlimit (1, 8, stages);
        const double increment = juce::jlimit (0.02f, 8.0f, rate) / juce::jmax (1.0, sampleRate);
        for (int i = 0; i < count; ++i)
        {
            const float lfo = 0.5f + 0.5f * std::sin (static_cast<float> (phase) * 2.0f * pi);
            const float hz = juce::jlimit (60.0f, static_cast<float> (sampleRate * 0.45),
                                           centre * std::pow (2.0f, depth * (lfo * 2.0f - 1.0f) * 2.0f));
            const float t = std::tan (pi * hz / static_cast<float> (sampleRate));
            const float a = (t - 1.0f) / (t + 1.0f);
            float l = left[i] + feedbackL * juce::jlimit (0.0f, 0.9f, feedback);
            float r = right[i] + feedbackR * juce::jlimit (0.0f, 0.9f, feedback);
            for (int s = 0; s < used; ++s)
            {
                const float yl = a * l + zL[static_cast<size_t> (s)];
                zL[static_cast<size_t> (s)] = l - a * yl;
                l = yl;
                const float yr = a * r + zR[static_cast<size_t> (s)];
                zR[static_cast<size_t> (s)] = r - a * yr;
                r = yr;
            }
            feedbackL = l;
            feedbackR = r;
            left[i] = 0.5f * (left[i] + l);
            right[i] = 0.5f * (right[i] + r);
            phase += increment;
            if (phase >= 1.0) phase -= std::floor (phase);
        }
    }
};

// One complete rack. Two of these exist so an order change can crossfade
// instead of stepping; only the active one advances in steady state.
struct FxChain
{
    juce::dsp::Chorus<float> chorus;
    juce::Reverb reverb;
    std::vector<float> delayLeft, delayRight;
    int delayWrite = 0;
    float delayLowLeft = 0.0f, delayLowRight = 0.0f;
    RackBiquad lowShelf, midBand, highShelf;
    RackCompressor compressor;
    RackPhaser phaser;
    // The High tier evaluates the Drive saturation four times per sample. The
    // oversampler only exists once that tier has been selected, so the Normal
    // and Draft tiers keep the pre-0.27.0 allocation and arithmetic.
    std::unique_ptr<juce::dsp::Oversampling<float>> driveOversampler;
    juce::AudioBuffer<float> driveInput, driveOutput;
    int driveOverFactor = 1;

    void prepare (double sampleRate, int maxBlock)
    {
        delayLeft.assign (static_cast<size_t> (std::ceil (sampleRate * 2.1)) + 8, 0.0f);
        delayRight.assign (delayLeft.size(), 0.0f);
        chorus.prepare ({ sampleRate, static_cast<juce::uint32> (juce::jmax (1, maxBlock)), 2 });
        chorus.setRate (0.32f);
        chorus.setDepth (0.32f);
        chorus.setCentreDelay (12.0f);
        chorus.setFeedback (0.08f);
        reverb.setSampleRate (sampleRate);
        compressor.set (0.0f, 4.0f, 0.01f, 0.15f, 0.0f, sampleRate);
        configureDriveOversampling (juce::jmax (1, maxBlock));
    }

    // Rebuilds the Drive oversampler for a tier. Normal and Draft release it so
    // the audio path is the plain per-sample tanh again.
    void configureDriveOversampling (int maxBlock, int factor = 1)
    {
        if (factor <= 1)
        {
            driveOversampler.reset();
            driveOverFactor = 1;
            return;
        }

        if (driveOversampler != nullptr && driveOverFactor == factor)
        {
            driveOversampler->initProcessing (static_cast<size_t> (maxBlock));
            return;
        }

        driveOverFactor = factor;
        driveOversampler = std::make_unique<juce::dsp::Oversampling<float>> (
            2, static_cast<size_t> (factor == 2 ? 1 : 2),
            juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        driveOversampler->initProcessing (static_cast<size_t> (maxBlock));
        driveInput.setSize (2, maxBlock * 4, false, false, true);
        driveOutput.setSize (2, maxBlock * 4, false, false, true);
    }

    void reset()
    {
        delayWrite = 0;
        delayLowLeft = delayLowRight = 0.0f;
        std::fill (delayLeft.begin(), delayLeft.end(), 0.0f);
        std::fill (delayRight.begin(), delayRight.end(), 0.0f);
        chorus.reset();
        reverb.reset();
        lowShelf = RackBiquad {};
        midBand = RackBiquad {};
        highShelf = RackBiquad {};
        compressor.reset();
        phaser.reset();
        if (driveOversampler != nullptr) driveOversampler->reset();
    }
};

class SynthEngine::Impl
{
public:
    Impl() : factory (createFactoryTable())
    {
        activeTables.fill (factory);
        target = sanitise (target);
        smooth = target;
        publishMacroSnapshot();
        prepareModulationRoutes();
        for (auto& phase : publishedLfoPhase) phase.store (0.0f, std::memory_order_relaxed);
    }

    void prepare (double newSampleRate, int newMaxBlock)
    {
        sampleRate = std::isfinite (newSampleRate) && newSampleRate > 1000.0 ? newSampleRate : 44100.0;
        maxBlock = juce::jmax (1, newMaxBlock);
        scratch.setSize (2, maxBlock, false, false, true);
        // 0 master gain, 1 delay time, 2 delay mix, 3 delay feedback,
        // 4 drive gain, 5 drive compensation.
        controlScratch.setSize (6, maxBlock, false, false, true);
        fxCrossfade.setSize (2, maxBlock, false, false, true);
        busDry.setSize (2, maxBlock, false, false, true);
        busWet.setSize (2, maxBlock, false, false, true);
        for (auto& chain : chains)
        {
            chain.prepare (sampleRate, maxBlock);
            chain.configureDriveOversampling (maxBlock, driveOversamplingFactor());
        }
        fxFadeRemaining = 0;
        fxFadeLength = juce::jmax (1, (int) std::lround (sampleRate * 0.005));
        appliedOrder = target.fxSlots;
        previousOrder = appliedOrder;
        activeChain = 0;
        previousChain = 1;
        smoothing = 1.0f - std::exp (-1.0f / static_cast<float> (0.015 * sampleRate));
        prepared = true;
        reset();
        firstSettingsAfterPrepare = true;
    }

    void reset()
    {
        for (auto& voice : voices) voice = Voice {};
        oscControlCache = {};
        smoothFxMod.fill (0.0f);
        fxModAccum.fill (0.0f);
        fxActiveVoices = 0;
        oscLevelModulated.fill (false);
        extendedVoiceModActive = false;
        extendedSubNoiseModActive = false;
        hasGlobalFxMod = false;
        activeGlobalFxRoutes = 0;
        for (auto& route : modulationRoutes)
        {
            route.primary.invalidate();
            route.auxiliary.invalidate();
        }
        clearMonoNotes();
        modeTails.fill (StereoSignal {});
        modeTailRemaining = 0;
        sustained.fill (false);
        pitchbend.fill (0.0f);
        smoothBend.fill (0.0f);
        modwheel.fill (0.0f);
        smoothWheel.fill (0.0f);
        lfoPhase.fill (0.0f);
        sampleLfoPhase.fill (0.0);
        lastLfoReadPosition.fill (0.0f);
        lastLfoChaosPoint.fill ({});
        renderPpq = 0.0;
        lfoCycle.fill (0);
        for (size_t i = 0; i < lfoCount; ++i)
        {
            heldRandom[i] = lfoRandomValue (0, lfoRandomSeeds[i]);
            publishedLfoPhase[i].store (0.0f, std::memory_order_relaxed);
            chaosLfos[i].reset (target.lfoShape[i], static_cast<int> (i));
            publishedLfoChaos[i].publish ({}, target.lfoShape[i], target.lfoMode[i]);
        }
        smooth = target;
        publishMacroSnapshot();
        snapFilterTopology();
        applyQualityToChains();
        snapWarpModes();
        ageCounter = 0;
        for (auto& chain : chains) chain.reset();
        appliedOrder = target.fxSlots;
        previousOrder = appliedOrder;
        activeChain = 0;
        previousChain = 1;
        fxFadeRemaining = 0;
        rng = 0x51f15e5u;
        updateEnvelopeRates();
    }

    void updateEnvelopeRates()
    {
        const float sr = static_cast<float> (sampleRate);
        ampAttack = 1.0f / juce::jmax (1.0f, target.amp.attack * sr);
        ampDecay = (1.0f - target.amp.sustain) / juce::jmax (1.0f, target.amp.decay * sr);
        filterAttack = 1.0f / juce::jmax (1.0f, target.filter.attack * sr);
        filterDecay = (1.0f - target.filter.sustain) / juce::jmax (1.0f, target.filter.decay * sr);
        for (size_t i = 0; i < target.extraEnvelopes.size(); ++i)
        {
            extraAttack[i] = 1.0f / juce::jmax (1.0f, target.extraEnvelopes[i].attack * sr);
            extraDecay[i] = (1.0f - target.extraEnvelopes[i].sustain)
                           / juce::jmax (1.0f, target.extraEnvelopes[i].decay * sr);
        }
        updateEnvelopeModels();
    }

    void updateEnvelopeModels()
    {
        envelopeRates[0].prepare (target.amp, sampleRate, transportBpm);
        envelopeRates[1].prepare (target.filter, sampleRate, transportBpm);
        for (size_t i = 0; i < target.extraEnvelopes.size(); ++i)
            envelopeRates[i + 2].prepare (target.extraEnvelopes[i], sampleRate, transportBpm);
    }

    void snapFilterTopology()
    {
        filterTopologies.fill (filterTopology (target));
        filterBank = 0;
        filterFadeRemaining = 0;
        filterFadeLength = juce::jmax (1, static_cast<int> (sampleRate * 0.005));
    }

    void updateFilterTopology()
    {
        const auto desired = filterTopology (target);
        if (filterFadeRemaining > 0 || desired == filterTopologies[filterBank]) return;
        const auto previousBank = filterBank;
        filterBank = 1u - filterBank;
        for (auto& voice : voices)
        {
            voice.filterBanks[filterBank] = voice.filterBanks[previousBank];
            voice.filterBanks[filterBank].transition (filterTopologies[previousBank], desired);
            for (auto& busBanks : voice.busFilterBanks)
            {
                busBanks[filterBank] = busBanks[previousBank];
                busBanks[filterBank].transition (filterTopologies[previousBank], desired);
            }
            voice.controlCounter = 0;
        }
        filterTopologies[filterBank] = desired;
        filterFadeRemaining = filterFadeLength;
    }

    void refreshCrossModActivity()
    {
        anyCrossModConfigured = false;
        for (size_t o = 0; o < 3; ++o)
            for (size_t bank = 0; bank < 2; ++bank)
            {
                if (bank != warpBank[o] && warpFadeRemaining[o] == 0) continue;
                for (size_t slot = 0; slot < 2; ++slot)
                    if (crossModes[o][bank][slot] != 0) anyCrossModConfigured = true;
            }
    }

    void snapWarpModes()
    {
        for (size_t oscillator = 0; oscillator < 3; ++oscillator)
        {
            warpModes[oscillator].fill (effectiveWarpModes (target.osc[oscillator]));
            crossModes[oscillator].fill (target.osc[oscillator].crossMode);
            crossSources[oscillator].fill (effectiveCrossSources (target.osc[oscillator]));
        }
        warpBank.fill (0);
        warpFadeRemaining.fill (0);
        warpFadeLength = juce::jmax (1, static_cast<int> (sampleRate * 0.005));
        warpDcPole = std::exp (-twoPi * 10.0f / static_cast<float> (sampleRate));
        warpDcFadeStep = 1.0f / static_cast<float> (warpFadeLength);
        refreshCrossModActivity();
    }

    void updateWarpModes()
    {
        bool changed = false;
        for (size_t oscillator = 0; oscillator < 3; ++oscillator)
        {
            const auto& settings = target.osc[oscillator];
            const auto desired = effectiveWarpModes (settings);
            const auto desiredSources = effectiveCrossSources (settings);
            const auto bank = warpBank[oscillator];
            if (warpFadeRemaining[oscillator] > 0 || (desired == warpModes[oscillator][bank]
                && settings.crossMode == crossModes[oscillator][bank]
                && desiredSources == crossSources[oscillator][bank])) continue;
            const auto previous = warpBank[oscillator];
            warpBank[oscillator] = 1u - previous;
            warpModes[oscillator][warpBank[oscillator]] = desired;
            crossModes[oscillator][warpBank[oscillator]] = settings.crossMode;
            crossSources[oscillator][warpBank[oscillator]] = desiredSources;
            for (auto& voice : voices)
            {
                voice.warpDc[oscillator][warpBank[oscillator]] = voice.warpDc[oscillator][previous];
                voice.warpTapDc[oscillator][warpBank[oscillator]] = voice.warpTapDc[oscillator][previous];
                voice.fmOffset[oscillator][warpBank[oscillator]] = hasFm (settings.crossMode) && hasFm (crossModes[oscillator][previous])
                    ? voice.fmOffset[oscillator][previous] : std::array<float, maxUnison> {};
                voice.warpMip[oscillator][warpBank[oscillator]].valid = false;
            }
            warpFadeRemaining[oscillator] = warpFadeLength;
            changed = true;
        }
        if (changed) refreshCrossModActivity();
    }

    float randomBipolar()
    {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        return static_cast<float> (rng & 0x00ffffffu) / 8388607.5f - 1.0f;
    }

    void releaseVoice (Voice& v)
    {
        v.keyDown = v.sustained = false;
        v.amp.stop (target.amp.release, sampleRate, envelopeRates[0]);
        for (size_t o = 0; o < 3; ++o)
            if (v.zoneEnvActive[o])
                v.zoneAmp[o].stop (v.zoneAmpSettings[o].release, sampleRate, v.zoneAmpRates[o]);
        v.filter.stop (target.filter.release, sampleRate, envelopeRates[1]);
        for (size_t i = 0; i < v.extraEnvelopes.size(); ++i)
            v.extraEnvelopes[i].stop (target.extraEnvelopes[i].release, sampleRate, envelopeRates[i + 2]);
    }

    void clearMonoNotes()
    {
        for (auto& note : monoNotes) note = MonoNote {};
        monoSelected = -1;
        monoOrder = 0;
        hasMonoPitch = false;
        lastMonoPitch = 69.0;
    }

    void changeVoiceMode()
    {
        // Retain only a short output ramp, never old note ownership or envelopes.
        // Note-offs from the previous mode therefore cannot revive a fallback note.
        const float oldTail = static_cast<float> (modeTailRemaining) / static_cast<float> (fadeLength());
        for (auto& tail : modeTails) { tail.left *= oldTail; tail.right *= oldTail; }
        for (auto& voice : voices)
        {
            if (voice.active)
            {
                auto& tail = modeTails[static_cast<size_t> (voice.channel)];
                tail.left += voice.lastLeft; tail.right += voice.lastRight;
            }
            voice = Voice {};
        }
        modeTailRemaining = std::any_of (modeTails.begin(), modeTails.end(), [] (const auto& tail)
            { return tail.left != 0.0f || tail.right != 0.0f; }) ? 64 : 0;
        clearMonoNotes();
        sustained.fill (false);
    }

    void initialiseVoice (Voice& v, int channel, int note, int velocity)
    {
        const float tailL = v.active ? v.lastLeft : 0.0f;
        const float tailR = v.active ? v.lastRight : 0.0f;
        v = Voice {};
        v.active = v.keyDown = true;
        v.note = note; v.channel = channel; v.age = ++ageCounter;
        v.velocity = v.targetVelocity = static_cast<float> (velocity) / 127.0f;
        v.currentNote = v.targetNote = static_cast<double> (note);
        v.noteHz = 440.0f * std::exp2 ((static_cast<float> (note) - 69.0f) / 12.0f);
        v.tailLeft = tailL; v.tailRight = tailR;
        v.tailRemaining = (tailL != 0.0f || tailR != 0.0f) ? fadeLength() : 0;
        for (size_t o = 0; o < 3; ++o)
        {
            const auto& settings = target.osc[o];
            const bool legacy = settings.mode != 0
                || (settings.phase == 0.0f && settings.phaseRandom == 0.0f && settings.randomUnison);
            for (int u = 0; u < maxUnison; ++u)
            {
                // Consume the original six random draws per oscillator even when
                // fewer unison voices play; sample/granular phase controls do nothing.
                const float random = u == 0 ? 0.0f : (randomBipolar() + 1.0f) * 0.5f;
                float phase = random;
                if (! legacy)
                {
                    // The newly randomized main voice uses an independent hash.
                    // Changing phase controls (even on a muted oscillator) must not
                    // advance the legacy stream used by noise, grains and unison.
                    const float offset = u == 0
                        ? (lfoRandomValue (static_cast<uint32_t> (v.age), 0xa511e9b3u
                              ^ (static_cast<uint32_t> (o) * 0x9e3779b9u)) + 1.0f) * 0.5f * settings.phaseRandom
                        : random * (settings.randomUnison ? 1.0f : settings.phaseRandom);
                    phase = settings.phase + offset;
                    phase -= std::floor (phase);
                }
                v.phase[o][static_cast<size_t> (u)] = phase;
            }
        }
        v.amp.start (envelopeRates[0]); v.filter.start (envelopeRates[1]);
        for (size_t i = 0; i < v.extraEnvelopes.size(); ++i) v.extraEnvelopes[i].start (envelopeRates[i + 2]);
    }

    void selectMonoNote (bool noteOnEvent = false)
    {
        int selected = -1;
        uint64_t newest = 0;
        for (size_t i = 0; i < monoNotes.size(); ++i)
            if (monoNotes[i].eligible() && (selected < 0 || monoNotes[i].order > newest))
            { selected = static_cast<int> (i); newest = monoNotes[i].order; }
        auto& voice = voices[0];
        if (selected < 0)
        {
            if (monoSelected >= 0 && voice.active) releaseVoice (voice);
            monoSelected = -1;
            return;
        }
        const auto& held = monoNotes[static_cast<size_t> (selected)];
        if (selected == monoSelected && ! noteOnEvent)
        {
            voice.keyDown = held.count != 0;
            voice.sustained = held.latched && ! voice.keyDown;
            return;
        }
        const bool overlapping = monoSelected >= 0;
        const bool legato = target.voiceMode == 2 && overlapping && voice.active;
        const double origin = hasMonoPitch ? lastMonoPitch : static_cast<double> (selected % 128);
        if (! legato) initialiseVoice (voice, selected / 128, selected % 128, held.velocity);
        else
        {
            voice.note = selected % 128; voice.channel = selected / 128;
            voice.targetVelocity = static_cast<float> (held.velocity) / 127.0f;
            voice.velocityRemaining = juce::jmax (1, static_cast<int> (sampleRate * 0.005));
            voice.velocityStep = (voice.targetVelocity - voice.velocity) / static_cast<float> (voice.velocityRemaining);
            // Invert Legato is per envelope, and only a real note-on is a
            // trigger. Last-note fallback, pedal changes and note-offs are not.
            if (noteOnEvent)
            {
                if (target.amp.retriggerLegato) voice.amp.start (envelopeRates[0]);
                if (target.filter.retriggerLegato) voice.filter.start (envelopeRates[1]);
                for (size_t i = 0; i < voice.extraEnvelopes.size(); ++i)
                    if (target.extraEnvelopes[i].retriggerLegato) voice.extraEnvelopes[i].start (envelopeRates[i + 2]);
            }
        }
        voice.currentNote = voice.targetNote = static_cast<double> (selected % 128);
        voice.glideRemaining = 0;
        if (hasMonoPitch && target.glideTime > 0.0f && (overlapping || target.glideAlways))
        {
            voice.currentNote = origin;
            voice.glideRemaining = juce::jmax (1, static_cast<int> (std::round (target.glideTime * sampleRate)));
            voice.glideStep = (voice.targetNote - origin) / static_cast<double> (voice.glideRemaining);
        }
        voice.noteHz = 440.0f * std::exp2 ((static_cast<float> (voice.currentNote) - 69.0f) / 12.0f);
        voice.keyDown = held.count != 0;
        voice.sustained = held.latched && ! voice.keyDown;
        voice.controlCounter = 0;
        monoSelected = selected;
        lastMonoPitch = voice.currentNote;
        hasMonoPitch = true;
    }

    void monoNoteOn (int channel, int note, int velocity)
    {
        auto& held = monoNotes[static_cast<size_t> (channel * 128 + note)];
        if (held.count < std::numeric_limits<uint32_t>::max()) ++held.count;
        held.latched = false;
        held.order = ++monoOrder;
        held.velocity = velocity;
        selectMonoNote (true);
    }

    void monoNoteOff (int channel, int note)
    {
        auto& held = monoNotes[static_cast<size_t> (channel * 128 + note)];
        if (held.count == 0) return;
        if (--held.count == 0) held.latched = sustained[static_cast<size_t> (channel)];
        selectMonoNote();
    }

    void monoController (size_t channel, int controller)
    {
        if (controller == 120 || controller == 123)
        {
            for (size_t note = 0; note < 128; ++note) monoNotes[channel * 128 + note] = MonoNote {};
            if (controller == 120 && voices[0].channel == static_cast<int> (channel))
                voices[0] = Voice {};
        }
        else // Pedal-up and Reset All Controllers remove only this channel's latches.
            for (size_t note = 0; note < 128; ++note) monoNotes[channel * 128 + note].latched = false;
        selectMonoNote();
    }

    // The member-channel bend a note carries, in semitones. Disabled MPE returns
    // exactly zero, so the legacy pitch arithmetic is untouched (adding 0.0f is
    // exact in binary floating point).
    float voiceBendSemitones (const Voice& v) const
    {
        if (! target.mpeEnabled) return 0.0f;
        return v.expression.bend * static_cast<float> (mpeBendRangeSemitones (target.mpeBendRange));
    }

    // The single voice a member channel is currently playing, or nullptr.
    Voice* memberVoice (int channel)
    {
        for (auto& v : voices)
            if (v.active && v.keyDown && v.channel == channel) return &v;
        return nullptr;
    }

    void noteOn (int channel, int note, int velocity)
    {
        Voice* chosen = nullptr;
        for (auto& v : voices)
            if (! v.active) { chosen = &v; break; }
        if (chosen == nullptr)
        {
            // Prefer the quietest released voice; otherwise steal the oldest held note.
            for (auto& v : voices)
                if (! v.keyDown && (chosen == nullptr || v.amp.value < chosen->amp.value)) chosen = &v;
            if (chosen == nullptr)
                chosen = &*std::min_element (voices.begin(), voices.end(),
                    [] (const Voice& a, const Voice& b) { return a.age < b.age; });
        }
        initialiseVoice (*chosen, channel, note, velocity);
    }

    void midi (const juce::uint8* data, int bytes)
    {
        if (bytes < 1) return;
        const int command = data[0] & 0xf0;
        const auto channel = static_cast<size_t> (data[0] & 15);
        const int a = bytes > 1 ? data[1] & 127 : 0;
        const int b = bytes > 2 ? data[2] & 127 : 0;
        // The low nibble is the internal zero-based voice channel; MPE zone
        // membership is spoken in the one-based channel numbers a controller
        // and a DAW show, so both readings are resolved here once. Getting this
        // wrong makes every member channel look like a plain MIDI 1.0 channel.
        const bool memberChannel = target.mpeEnabled
            && target.mpeZones.isMember (static_cast<int> (channel) + 1);
        if (bytes >= 3 && command == 0x90 && b > 0)
        {
            if (target.voiceMode == 0) noteOn (static_cast<int> (channel), a, b);
            else monoNoteOn (static_cast<int> (channel), a, b);
        }
        else if (bytes >= 3 && (command == 0x80 || (command == 0x90 && b == 0)))
        {
            if (target.voiceMode != 0) { monoNoteOff (static_cast<int> (channel), a); return; }
            for (auto& v : voices)
                if (v.active && v.keyDown && v.channel == static_cast<int> (channel) && v.note == a)
                {
                    v.keyDown = false;
                    if (sustained[channel]) v.sustained = true;
                    else releaseVoice (v);
                }
        }
        else if (bytes >= 3 && command == 0xe0)
        {
            // A member channel bends its own note; any other channel bends the
            // whole voice, exactly as MIDI 1.0 always did.
            if (memberChannel)
            {
                if (auto* v = memberVoice (static_cast<int> (channel)))
                    v->expression.bend = mpeBendFromFourteenBit (a + (b << 7));
            }
            else
                pitchbend[channel] = (static_cast<float> (a + (b << 7)) - 8192.0f) * (2.0f / 8192.0f);
        }
        else if (bytes >= 2 && command == 0xd0)
        {
            // Channel aftertouch only means pressure on a member channel; a
            // plain MIDI 1.0 channel has always ignored it and still does.
            if (memberChannel)
                if (auto* v = memberVoice (static_cast<int> (channel)))
                    v->expression.pressure = mpeUnitFromSevenBit (a);
        }
        else if (bytes >= 3 && command == 0xb0)
        {
            if (a == 74 && memberChannel)
            {
                if (auto* v = memberVoice (static_cast<int> (channel)))
                    v->expression.slide = mpeUnitFromSevenBit (b);
            }
            else if (a == 1) modwheel[channel] = static_cast<float> (b) / 127.0f;
            else if (a == 64)
            {
                sustained[channel] = b >= 64;
                if (! sustained[channel])
                {
                    if (target.voiceMode != 0) { monoController (channel, a); return; }
                    for (auto& v : voices)
                        if (v.active && v.channel == static_cast<int> (channel) && v.sustained) releaseVoice (v);
                }
            }
            else if (a == 120 || a == 123)
            {
                if (a == 120) modeTails[channel] = StereoSignal {};
                if (target.voiceMode != 0) { monoController (channel, a); return; }
                for (auto& v : voices)
                    if (v.channel == static_cast<int> (channel))
                    {
                        if (a == 120) v = Voice {};
                        else releaseVoice (v);
                    }
            }
            else if (a == 121)
            {
                pitchbend[channel] = modwheel[channel] = 0.0f;
                sustained[channel] = false;
                if (target.voiceMode != 0) { monoController (channel, a); return; }
                for (auto& v : voices)
                    if (v.active && v.channel == static_cast<int> (channel) && v.sustained) releaseVoice (v);
            }
        }
    }

    void prepareModulationRoutes()
    {
        activeModulationRoutes = 0;
        lfoReferencedInRoutes.fill (false);
        for (size_t index = 0; index < modulationRouteCount; ++index)
        {
            const auto& route = target.routes[index];
            if (! route.enabled || route.source == 0 || route.destination == 0) continue;
            modulationRouteOrder[activeModulationRoutes++] = index;
            auto& preparedRoute = modulationRoutes[index];
            preparedRoute.primary.prepare (route.source, route.polarity, route.curve);
            preparedRoute.auxiliary.prepare (route.auxSource, route.auxPolarity, route.auxCurve);
            const int primaryLfo = lfoIndexForSource (route.source);
            if (primaryLfo >= 0) lfoReferencedInRoutes[static_cast<size_t> (primaryLfo)] = true;
            const int auxLfo = lfoIndexForSource (route.auxSource);
            if (auxLfo >= 0) lfoReferencedInRoutes[static_cast<size_t> (auxLfo)] = true;
        }
        prepareLfoDependencies();
    }

    void preserveMacroRoutePermutation (const std::array<ModRoute, modulationRouteCount>& previous)
    {
        bool changed = false, hadMacroGraph = false;
        for (size_t i = 0; i < modulationRouteCount; ++i)
        {
            changed = changed || ! sameModulationRoute (previous[i], target.routes[i]);
            hadMacroGraph = hadMacroGraph || (previous[i].enabled && previous[i].source != 0
                && macroIndexForDestination (previous[i].destination) >= 0
                && (previous[i].amount != 0.0f || smooth.routes[i].amount != 0.0f));
        }
        // Preserve the legacy physical-slot smoothing for ordinary edits and
        // every graph without active macro targets. Only a complete multiset
        // permutation qualifies; no source/amount edit is guessed to be a move.
        if (! changed || ! hadMacroGraph) return;
        std::array<bool, modulationRouteCount> used {};
        std::array<float, modulationRouteCount> movedAmounts {};
        for (size_t next = 0; next < modulationRouteCount; ++next)
        {
            bool found = false;
            for (size_t old = 0; old < modulationRouteCount; ++old)
                if (! used[old] && sameModulationRoute (target.routes[next], previous[old]))
                {
                    used[old] = true;
                    movedAmounts[next] = smooth.routes[old].amount;
                    found = true;
                    break;
                }
            if (! found) return;
        }
        for (size_t i = 0; i < modulationRouteCount; ++i) smooth.routes[i].amount = movedAmounts[i];
    }

    void prepareLfoDependencies()
    {
        std::array<bool, lfoCount> fast {};
        std::array<bool, lfoCount> macroAffectedLfos {};
        std::array<bool, macroCount> nextModulatedMacros {};
        std::array<bool, modulationDestinations> canonicalDestinations {};
        phaseModulatedLfos.fill (false);
        for (size_t i = 0; i < lfoCount; ++i)
            fast[i] = target.lfoAudioRateEnabled[i] && ! target.lfoSync[i];
        const auto hasAmount = [this] (size_t index)
        { return target.routes[index].amount != 0.0f || smooth.routes[index].amount != 0.0f; };
        for (size_t r = 0; r < activeModulationRoutes; ++r)
        {
            const auto index = modulationRouteOrder[r];
            const int destination = lfoIndexForPhaseDestination (target.routes[index].destination);
            if (destination >= 0 && hasAmount (index) && target.lfoShape[static_cast<size_t> (destination)] != 4
                && ! isChaosLfoShape (target.lfoShape[static_cast<size_t> (destination)]))
                phaseModulatedLfos[static_cast<size_t> (destination)] = true;
            const int macro = macroIndexForDestination (target.routes[index].destination);
            if (macro >= 0 && hasAmount (index))
            {
                nextModulatedMacros[static_cast<size_t> (macro)] = true;
                canonicalDestinations[static_cast<size_t> (target.routes[index].destination)] = true;
            }
        }
        // Phase feedback can generate audio bandwidth even from a slow clock.
        // Close the primary AND auxiliary dependency graph with bounded work.
        for (size_t i = 0; i < lfoCount; ++i) fast[i] = fast[i] || phaseModulatedLfos[i];
        const auto fastSource = [&fast, &nextModulatedMacros] (int source)
        {
            const int lfo = lfoIndexForSource (source), macro = macroIndexForSource (source);
            return (lfo >= 0 && fast[static_cast<size_t> (lfo)])
                || (macro >= 0 && nextModulatedMacros[static_cast<size_t> (macro)]);
        };
        const auto macroAffectedSource = [&macroAffectedLfos, &nextModulatedMacros] (int source)
        {
            const int lfo = lfoIndexForSource (source), macro = macroIndexForSource (source);
            return (lfo >= 0 && macroAffectedLfos[static_cast<size_t> (lfo)])
                || (macro >= 0 && nextModulatedMacros[static_cast<size_t> (macro)]);
        };
        // Every driven macro is potentially audio bandwidth, including a
        // negative self-loop. The bounded LFO+macro graph includes AUX edges.
        for (size_t pass = 0; pass < lfoCount + macroCount; ++pass)
            for (size_t r = 0; r < activeModulationRoutes; ++r)
            {
                const auto index = modulationRouteOrder[r];
                const auto& route = target.routes[index];
                if (! hasAmount (index)) continue;
                const int destination = lfoIndexForPhaseDestination (route.destination);
                const bool periodicPhase = destination >= 0 && target.lfoShape[static_cast<size_t> (destination)] != 4
                    && ! isChaosLfoShape (target.lfoShape[static_cast<size_t> (destination)]);
                if (periodicPhase && (fastSource (route.source) || fastSource (route.auxSource)))
                    fast[static_cast<size_t> (destination)] = true;
                if (macroAffectedSource (route.source) || macroAffectedSource (route.auxSource))
                {
                    canonicalDestinations[static_cast<size_t> (route.destination)] = true;
                    if (periodicPhase) macroAffectedLfos[static_cast<size_t> (destination)] = true;
                }
            }
        fastControlMask = 0;
        unsigned nextMacroControlMask = 0;
        oscLevelModulated.fill (false);
        extendedVoiceModActive = false;
        extendedSubNoiseModActive = false;
        hasGlobalFxMod = false;
        activeGlobalFxRoutes = 0;
        for (size_t r = 0; r < activeModulationRoutes; ++r)
        {
            const auto index = modulationRouteOrder[r];
            const auto& route = target.routes[index];
            if (! hasAmount (index)) continue;
            // Destinations 36..60 are voice-local. The matrix only writes a
            // destination that an active route names, so a single control-rate
            // flag proves those slots are exactly zero for every voice. That
            // keeps the legacy fast path free of per-sample extended reads.
            if (route.destination >= 36 && route.destination <= 60)
            {
                extendedVoiceModActive = true;
                if (route.destination == 57 || route.destination == 58)
                    extendedSubNoiseModActive = true;
            }
            if (route.destination >= 36 && route.destination <= 38)
                oscLevelModulated[static_cast<size_t> (route.destination - 36)] = true;
            if (isGlobalFxDestination (route.destination))
            {
                hasGlobalFxMod = true;
                globalFxRouteOrder[activeGlobalFxRoutes++] = index;
            }
            if (! fastSource (route.source) && ! fastSource (route.auxSource)) continue;
            unsigned mask = 0;
            switch (route.destination)
            {
                case 5: case 42: case 43: case 44: case 45: case 46: case 47: mask = pitchControl; break;
                case 7: case 39: case 40: case 41: mask = panControl; break;
                case 1: case 9: case 59: mask = filterAControl; break;
                case 8: case 10: case 60: mask = filterBControl; break;
                default: if (route.destination >= 12 && route.destination <= 17) mask = warpMipControl; break;
            }
            fastControlMask |= mask;
            if (canonicalDestinations[static_cast<size_t> (route.destination)]) nextMacroControlMask |= mask;
        }
        const unsigned removedControls = macroFastControlMask & ~nextMacroControlMask;
        for (auto& voice : voices)
        {
            voice.macroControlFlushMask |= removedControls;
            if (removedControls != 0) voice.macroControlFlushRemaining = 2;
            for (size_t i = 0; i < macroCount; ++i)
                if (! nextModulatedMacros[i]) voice.macroIncoming[i] = 0.0f;
        }
        macroFastControlMask = nextMacroControlMask;
        modulatedMacros = nextModulatedMacros;

        // Only macro-affected destination sums change accumulation order. All
        // unrelated legacy sums retain physical-slot order, even if an unused
        // macro graph is present. Exact descriptor duplicates are ordered by
        // their block-start smoothed amount; equal-target IIRs never cross.
        std::sort (modulationRouteOrder.begin(), modulationRouteOrder.begin() + activeModulationRoutes,
            [&] (size_t a, size_t b)
            {
                const auto& x = target.routes[a]; const auto& y = target.routes[b];
                if (x.destination != y.destination) return x.destination < y.destination;
                if (! canonicalDestinations[static_cast<size_t> (x.destination)]) return a < b;
                const auto xKey = std::tie (x.source, x.auxSource, x.polarity, x.auxPolarity, x.curve, x.auxCurve, x.amount);
                const auto yKey = std::tie (y.source, y.auxSource, y.polarity, y.auxPolarity, y.curve, y.auxCurve, y.amount);
                if (xKey != yKey) return xKey < yKey;
                const float xAmount = smooth.routes[a].amount, yAmount = smooth.routes[b].amount;
                return xAmount != yAmount ? xAmount < yAmount : a < b;
            });
    }

    void smoothParameters()
    {
        auto approach = [this] (float& a, float b) { a += smoothing * (b - a); };
        auto approachWide = [this] (double& a, double b) { a += (double) smoothing * (b - a); };
        for (size_t i = 0; i < 3; ++i)
        {
            auto& a = smooth.osc[i]; const auto& b = target.osc[i];
            approach (a.position, b.position); approach (a.level, b.level);
            approach (a.semitone, b.semitone); approach (a.fine, b.fine);
            approach (a.detune, b.detune); approach (a.pan, b.pan);
            a.unison = b.unison;
            a.mode = b.mode; a.rootNote = b.rootNote;
            a.sampleLoop = b.sampleLoop; a.sampleReverse = b.sampleReverse;
            a.highQuality = b.highQuality;
            approach (a.grainSize, b.grainSize); approach (a.grainDensity, b.grainDensity);
            approach (a.grainSpray, b.grainSpray);
            // Speed is smoothed so a jump between 0 and 2 bends rather than
            // clicks; the head itself is integrated per sample, so smoothing the
            // rate never rewrites where the head already stands.
            approachWide (a.spectralSpeed, b.spectralSpeed);
            approachWide (a.spectralFormant, b.spectralFormant);
            approachWide (a.spectralTilt, b.spectralTilt);
            for (size_t slot = 0; slot < 2; ++slot) approach (a.warpAmount[slot], b.warpAmount[slot]);
        }
        approach (smooth.sub, target.sub); approach (smooth.noise, target.noise);
        approach (smooth.cutoff, target.cutoff); approach (smooth.resonance, target.resonance);
        approach (smooth.filterEnv, target.filterEnv); approach (smooth.master, target.master);
        approach (smooth.filter2Cutoff, target.filter2Cutoff); approach (smooth.filter2Resonance, target.filter2Resonance);
        approach (smooth.filter2Env, target.filter2Env); approach (smooth.filterBalance, target.filterBalance);
        approach (smooth.filterKeyTrack, target.filterKeyTrack); approach (smooth.filter2KeyTrack, target.filter2KeyTrack);
        approach (smooth.drive, target.drive); approach (smooth.delayMix, target.delayMix);
        approach (smooth.delayTime, target.delayTime); approach (smooth.delayFeedback, target.delayFeedback);
        // The bus map is structural, so it is copied whole like a unison count:
        // smoothing a route would leave a source in two places at once. The gains
        // that ride on top of it are smoothed, so muting a bus fades instead of
        // cutting.
        smooth.busRoute = target.busRoute;
        for (size_t n = 0; n < 3; ++n)
        {
            approach (smooth.busLevel[n], target.busLevel[n]);
            approach (smooth.busRackSend[n], target.busRackSend[n]);
        }
        approach (smooth.amp.sustain, target.amp.sustain); approach (smooth.filter.sustain, target.filter.sustain);
        for (size_t i = 0; i < smooth.extraEnvelopes.size(); ++i)
            approach (smooth.extraEnvelopes[i].sustain, target.extraEnvelopes[i].sustain);
        for (size_t i = 0; i < lfoCount; ++i) approach (smooth.lfoRate[i], target.lfoRate[i]);
        for (size_t i = 0; i < lfoCount; ++i) approach (smooth.lfoAudioRateHz[i], target.lfoAudioRateHz[i]);
        for (size_t i = 0; i < macroCount; ++i) approach (smooth.macros[i], target.macros[i]);
        for (size_t i = 0; i < modulationRouteCount; ++i) approach (smooth.routes[i].amount, target.routes[i].amount);
        for (size_t i = 0; i < 16; ++i)
        {
            approach (smoothBend[i], pitchbend[i]);
            approach (smoothWheel[i], modwheel[i]);
        }
    }

    double lfoIncrement (size_t i) const
    {
        if (target.lfoSync[i] && target.lfoFollowSwing[i] && target.swingAmount != 0.0f)
        {
            const double delta = transportBpm / (60.0 * sampleRate);
            return (lfoSwingPpq (renderPpq + delta, target.swingAmount, target.swingDivision)
                  - lfoSwingPpq (renderPpq, target.swingAmount, target.swingDivision))
                / lfoBeats[static_cast<size_t> (target.lfoDivision[i])];
        }
        const double rate = target.lfoSync[i]
            ? transportBpm / (60.0 * lfoBeats[static_cast<size_t> (target.lfoDivision[i])])
            : static_cast<double> (target.lfoAudioRateEnabled[i] ? smooth.lfoAudioRateHz[i] : smooth.lfoRate[i]);
        return rate / sampleRate;
    }

    double readLfoPhase (size_t i, double clock, float modulation = 0.0f) const
    {
        if (target.lfoShape[i] == 4 || isChaosLfoShape (target.lfoShape[i]) || (target.lfoPhaseOffset[i] == 0.0f
            && modulation == 0.0f && target.lfoDirection[i] == 0)) return clock;
        return lfoReadPhase (clock, static_cast<double> (target.lfoPhaseOffset[i]) + modulation, target.lfoDirection[i]);
    }

    float evaluateLfo (size_t i, double phase, float random) const
    {
        const float p = static_cast<float> (phase);
        switch (target.lfoShape[i])
        {
            case 1: return 1.0f - 4.0f * std::abs (p - 0.5f);
            case 2: return 2.0f * p - 1.0f;
            case 3: return p < 0.5f ? 1.0f : -1.0f;
            case 4: return random;
            case 5:
            {
                const float position = juce::jlimit (0.0f, 1.0f, p) * 32.0f;
                const auto a = static_cast<size_t> (position);
                const auto b = juce::jmin (static_cast<size_t> (32), a + 1);
                const auto& points = target.lfoPoints[i];
                return target.lfoInterpolation[i] == 1 ? points[a]
                    : points[a] + (position - static_cast<float> (a)) * (points[b] - points[a]);
            }
            default: return std::sin (twoPi * p);
        }
    }

    void alignLfosToTransport()
    {
        if (! transportPlaying || ! transportHasPpq) return;
        for (size_t i = 0; i < lfoCount; ++i)
        {
            if (! target.lfoSync[i] || target.lfoMode[i] != 0 || isChaosLfoShape (target.lfoShape[i])) continue;
            const double ppq = target.lfoFollowSwing[i] && target.swingAmount != 0.0f
                ? lfoSwingPpq (transportPpq, target.swingAmount, target.swingDivision) : transportPpq;
            const double cycles = ppq / lfoBeats[static_cast<size_t> (target.lfoDivision[i])];
            const double whole = std::floor (cycles);
            double phase = cycles - whole;
            double wrappedCycle = std::fmod (whole, 4294967296.0);
            if (wrappedCycle < 0.0) wrappedCycle += 4294967296.0;
            lfoCycle[i] = static_cast<uint32_t> (wrappedCycle);
            if (phase >= 1.0 - 1.0e-12) { phase = 0.0; ++lfoCycle[i]; }
            if (phase < 1.0e-12) phase = 0.0;
            lfoPhase[i] = phase;
            heldRandom[i] = lfoRandomValue (lfoCycle[i], lfoRandomSeeds[i]);
        }
    }

    static void advanceLfo (double& phase, uint32_t& cycle, float& random, double increment,
                            bool oneShot, uint32_t seed)
    {
        phase += increment;
        if (phase >= 1.0 - 1.0e-12)
        {
            if (oneShot) phase = 1.0;
            else
            {
                phase = juce::jmax (0.0, phase - 1.0);
                ++cycle;
                random = lfoRandomValue (cycle, seed);
            }
        }
    }

    std::array<float, lfoCount> nextLfos (bool captureTelemetry)
    {
        std::array<float, lfoCount> values {};
        for (size_t i = 0; i < lfoCount; ++i)
        {
            sampleLfoPhase[i] = lfoPhase[i];
            sampleLfoIncrement[i] = lfoIncrement (i);
            if (isChaosLfoShape (target.lfoShape[i]))
            {
                lastLfoReadPosition[i] = 0.0f; // A chaotic path has no curve position.
                if (target.lfoMode[i] == 0)
                {
                    if (captureTelemetry)
                    {
                        lastLfoChaosPoint[i] = chaosLfos[i].point();
                        values[i] = lastLfoChaosPoint[i][0];
                    }
                    else if (lfoReferencedInRoutes[i])
                        values[i] = chaosLfos[i].pointX();
                    chaosLfos[i].advance (sampleLfoIncrement[i]);
                }
                // Retain the underlying legacy clock; no chaos integration for
                // this unused shared state in per-voice modes.
                advanceLfo (lfoPhase[i], lfoCycle[i], heldRandom[i], sampleLfoIncrement[i], false, lfoRandomSeeds[i]);
                continue;
            }
            const bool needGlobalEval = (target.lfoMode[i] == 0 && lfoReferencedInRoutes[i]);
            if (needGlobalEval || captureTelemetry)
            {
                const double read = readLfoPhase (i, lfoPhase[i]);
                lastLfoReadPosition[i] = static_cast<float> (read);
                if (needGlobalEval) values[i] = evaluateLfo (i, read, heldRandom[i]);
            }
            advanceLfo (lfoPhase[i], lfoCycle[i], heldRandom[i], sampleLfoIncrement[i], false, lfoRandomSeeds[i]);
        }
        return values;
    }

    std::array<float, lfoCount> voiceLfos (Voice& voice, const std::array<float, lfoCount>& global, bool captureTelemetry)
    {
        auto values = global;
        for (size_t i = 0; i < lfoCount; ++i)
        {
            const auto seed = lfoRandomSeeds[i] ^ (static_cast<uint32_t> (voice.age) * 0x27d4eb2du);
            if (voice.lfoMode[i] != target.lfoMode[i])
            {
                voice.lfoMode[i] = target.lfoMode[i];
                voice.lfoPhase[i] = 0.0;
                voice.lfoCycle[i] = 0;
                voice.lfoRandom[i] = lfoRandomValue (0, seed);
                voice.lfoPhaseMod[i] = 0.0f;
                if (isChaosLfoShape (target.lfoShape[i]))
                    voice.chaosLfos[i].reset (target.lfoShape[i], static_cast<int> (i));
            }
            if (isChaosLfoShape (target.lfoShape[i]))
            {
                voice.lfoReadPosition[i] = 0.0f;
                if (target.lfoMode[i] == 0)
                {
                    if (captureTelemetry) voice.lfoChaosReadPoint[i] = lastLfoChaosPoint[i];
                }
                else
                {
                    auto& chaos = voice.chaosLfos[i];
                    if (chaos.getShape() != target.lfoShape[i]) chaos.reset (target.lfoShape[i], static_cast<int> (i));
                    if (captureTelemetry)
                    {
                        voice.lfoChaosReadPoint[i] = chaos.point();
                        values[i] = voice.lfoChaosReadPoint[i][0];
                    }
                    else if (lfoReferencedInRoutes[i])
                        values[i] = chaos.pointX();
                    chaos.advance (sampleLfoIncrement[i], target.lfoMode[i] == 2);
                    // The remembered periodic/random mode continues behind
                    // Chaos, so returning to it preserves its trigger clock,
                    // random sequence and one-shot endpoint.
                    advanceLfo (voice.lfoPhase[i], voice.lfoCycle[i], voice.lfoRandom[i], sampleLfoIncrement[i],
                                target.lfoMode[i] == 2, seed);
                }
                continue;
            }
            if (target.lfoMode[i] == 0)
            {
                if (voice.lfoPhaseMod[i] == 0.0f || target.lfoShape[i] == 4)
                {
                    if (captureTelemetry) voice.lfoReadPosition[i] = lastLfoReadPosition[i];
                    continue;
                }
                if (lfoReferencedInRoutes[i] || captureTelemetry)
                {
                    const double read = readLfoPhase (i, sampleLfoPhase[i], voice.lfoPhaseMod[i]);
                    voice.lfoReadPosition[i] = static_cast<float> (read);
                    if (lfoReferencedInRoutes[i]) values[i] = evaluateLfo (i, read, heldRandom[i]);
                }
                continue;
            }
            if (lfoReferencedInRoutes[i] || captureTelemetry)
            {
                const double read = readLfoPhase (i, voice.lfoPhase[i], voice.lfoPhaseMod[i]);
                voice.lfoReadPosition[i] = static_cast<float> (read);
                if (lfoReferencedInRoutes[i]) values[i] = evaluateLfo (i, read, voice.lfoRandom[i]);
            }
            advanceLfo (voice.lfoPhase[i], voice.lfoCycle[i], voice.lfoRandom[i], sampleLfoIncrement[i],
                        target.lfoMode[i] == 2, seed);
        }
        return values;
    }

    void publishLfoPhases()
    {
        const Voice* latest = nullptr;
        for (const auto& voice : voices)
            if (voice.active && (latest == nullptr || voice.age > latest->age)) latest = &voice;
        for (size_t i = 0; i < lfoCount; ++i)
        {
            if (isChaosLfoShape (target.lfoShape[i]))
            {
                if (target.lfoMode[i] == 0)
                    publishedLfoChaos[i].publish (lastLfoChaosPoint[i], target.lfoShape[i], target.lfoMode[i]);
                else if (latest != nullptr)
                    publishedLfoChaos[i].publish (latest->lfoChaosReadPoint[i], target.lfoShape[i], target.lfoMode[i]);
            }
            else publishedLfoChaos[i].publish ({}, target.lfoShape[i], target.lfoMode[i]);
            // A disabled phase route still has one pending sample. Its actual
            // read position must remain visible even after the graph is clear.
            if (target.lfoMode[i] > 0 || phaseModulatedLfos[i]
                || (latest != nullptr && latest->lfoReadPosition[i] != lastLfoReadPosition[i]))
            {
                if (latest != nullptr)
                    publishedLfoPhase[i].store (latest->lfoReadPosition[i], std::memory_order_relaxed);
                else if (target.lfoMode[i] == 0)
                    publishedLfoPhase[i].store (lastLfoReadPosition[i], std::memory_order_relaxed);
            }
            else
                publishedLfoPhase[i].store (lastLfoReadPosition[i], std::memory_order_relaxed);
        }
    }

    void publishMacroSnapshot()
    {
        const Voice* latest = nullptr;
        for (const auto& voice : voices)
            if (voice.active && voice.macroReadValid && (latest == nullptr || voice.age > latest->age)) latest = &voice;
        publishedMacros.publish (latest != nullptr ? latest->macroReadValues : smooth.macros,
                                 latest != nullptr, latest != nullptr ? latest->age : 0);
    }

    struct PersistentOscControl
    {
        bool valid = false;
        int unison = -1, mode = -1;
        float semitone = 0.0f, fine = 0.0f, detune = 0.0f, pan = -99.0f;
        float semitoneScale = 1.0f, normalisation = 1.0f;
        std::array<float, maxUnison> spread {}, detuneFloat {}, zeroModGainLeft {}, zeroModGainRight {};
        std::array<double, maxUnison> detuneDouble {};

        void refresh (const OscSettings& s) noexcept
        {
            const bool unisonOrDetuneChanged = ! valid || unison != s.unison || detune != s.detune || mode != s.mode;
            const bool tuningChanged = ! valid || semitone != s.semitone || fine != s.fine;
            const bool panChanged = ! valid || pan != s.pan || unison != s.unison;
            if (! unisonOrDetuneChanged && ! tuningChanged && ! panChanged) return;
            unison = s.unison; mode = s.mode;
            semitone = s.semitone; fine = s.fine; detune = s.detune; pan = s.pan;
            if (tuningChanged) semitoneScale = std::exp2 ((s.semitone + s.fine * 0.01f) / 12.0f);
            if (unisonOrDetuneChanged)
            {
                normalisation = s.unison == 1 ? 1.0f : 1.0f / std::sqrt (static_cast<float> (s.unison));
                for (int u = 0; u < s.unison; ++u)
                {
                    const auto idx = static_cast<size_t> (u);
                    const float sp = s.unison == 1 ? 0.0f
                        : 2.0f * static_cast<float> (u) / static_cast<float> (s.unison - 1) - 1.0f;
                    spread[idx] = sp;
                    if (s.mode == 0)
                        detuneFloat[idx] = std::exp2 (sp * s.detune / 1200.0f);
                    else
                        detuneDouble[idx] = std::exp2 (static_cast<double> (sp * s.detune) / 1200.0);
                }
            }
            if (panChanged)
            {
                for (int u = 0; u < s.unison; ++u)
                {
                    const auto idx = static_cast<size_t> (u);
                    const float pos = juce::jlimit (-1.0f, 1.0f, s.pan + spread[idx] * 0.75f + 0.0f);
                    zeroModGainLeft[idx] = std::cos ((pos + 1.0f) * pi * 0.25f) * normalisation;
                    zeroModGainRight[idx] = std::sin ((pos + 1.0f) * pi * 0.25f) * normalisation;
                }
            }
            valid = true;
        }
    };

    ANYVOC_NOINLINE void updateVoiceControl (Voice& v, const std::array<float, modulationDestinations>& mod, float filterEnvelope,
                             unsigned groups = allVoiceControls)
    {
        const bool pitch = (groups & pitchControl) != 0, pan = (groups & panControl) != 0;
        const float pitchScale = pitch
            ? std::exp2 ((smoothBend[static_cast<size_t> (v.channel)] + voiceBendSemitones (v) + mod[5] * 12.0f) / 12.0f)
            : 1.0f;
        const float sr = static_cast<float> (sampleRate);
        const bool fastTickOnly = (groups != allVoiceControls);
        for (size_t o = 0; o < 3; ++o)
        {
            const auto& settings = smooth.osc[o];
            if (fastTickOnly && ! anyCrossModConfigured && ! oscLevelModulated[o] && settings.level < 0.00001f) continue;
            if ((groups & warpMipControl) != 0 && settings.mode == 0)
            {
                const WarpAmounts amounts {
                    juce::jlimit (0.0f, 1.0f, settings.warpAmount[0] + mod[12 + o * 2]),
                    juce::jlimit (0.0f, 1.0f, settings.warpAmount[1] + mod[13 + o * 2]) };
                for (size_t bank = 0; bank < 2; ++bank)
                    v.warpMip[o][bank].set (crossMipOffset (o, bank, amounts));
            }
            if (! pitch && ! pan) continue;
            const auto& cached = oscControlCache[o];
            if (pitch)
            {
                // Detune (42..44) and Fine (45..47) only leave zero when an
                // extended route names them; the control-rate flag keeps the
                // legacy path byte-identical to 0.21.0 and skips the loads.
                const float detuneMod = extendedVoiceModActive ? mod[42 + o] : 0.0f;
                const float fineMod = extendedVoiceModActive ? mod[45 + o] : 0.0f;
                if (detuneMod == 0.0f && fineMod == 0.0f)
                {
                    if (settings.mode == 0)
                    {
                        const auto& table = *activeTables[o];
                        const float fundamental = v.noteHz * pitchScale * cached.semitoneScale;
                        for (int u = 0; u < settings.unison; ++u)
                        {
                            const auto index = static_cast<size_t> (u);
                            const float frequency = juce::jlimit (0.1f, sr * 0.45f,
                                fundamental * cached.detuneFloat[index]);
                            v.increment[o][index] = frequency / sr;
                            const float lod = std::log2 (static_cast<float> (table.frameLength / 2) * frequency / (sr * 0.45f));
                            v.mip[o][index] = juce::jlimit (0, table.levels - 1, static_cast<int> (std::ceil (lod)));
                        }
                    }
                    else
                    {
                        const auto* zoneSource = voiceSource (v, o);
                        const double sourceRate = zoneSource != nullptr ? zoneSource->sampleRate
                            : (activeSamples[o] != nullptr ? activeSamples[o]->sampleRate : sampleRate);
                        const double sourceNote = target.voiceMode == 0 ? static_cast<double> (v.note) : v.currentNote;
                        const double rootNote = settings.mode == 3 ? v.zoneRootNote[o]
                                                                   : static_cast<double> (settings.rootNote);
                        const double sourceRatio = sourceRate / sampleRate * std::exp2 (
                            (sourceNote - rootNote + settings.semitone + settings.fine * 0.01) / 12.0) * pitchScale;
                        const double direction = settings.sampleReverse ? -1.0 : 1.0;
                        for (int u = 0; u < settings.unison; ++u)
                        {
                            const auto index = static_cast<size_t> (u);
                            v.sampleOsc[o].increment[index] = juce::jlimit (0.000001, 65536.0,
                                sourceRatio * cached.detuneDouble[index]) * direction;
                        }
                    }
                }
                else
                {
                    const float effFine = juce::jlimit (-100.0f, 100.0f, settings.fine + fineMod * 100.0f);
                    const float effDetune = juce::jlimit (0.0f, 100.0f, settings.detune + detuneMod * 50.0f);
                    if (settings.mode == 0)
                    {
                        const auto& table = *activeTables[o];
                        const float effSemitoneScale = fineMod != 0.0f
                            ? std::exp2 ((settings.semitone + effFine * 0.01f) / 12.0f) : cached.semitoneScale;
                        const float fundamental = v.noteHz * pitchScale * effSemitoneScale;
                        for (int u = 0; u < settings.unison; ++u)
                        {
                            const auto index = static_cast<size_t> (u);
                            const float det = detuneMod != 0.0f
                                ? std::exp2 (cached.spread[index] * effDetune / 1200.0f) : cached.detuneFloat[index];
                            const float frequency = juce::jlimit (0.1f, sr * 0.45f, fundamental * det);
                            v.increment[o][index] = frequency / sr;
                            const float lod = std::log2 (static_cast<float> (table.frameLength / 2) * frequency / (sr * 0.45f));
                            v.mip[o][index] = juce::jlimit (0, table.levels - 1, static_cast<int> (std::ceil (lod)));
                        }
                    }
                    else
                    {
                        // Multisample voices play at the zone's own centre key,
                        // Sample voices at the oscillator's root note. Both keep
                        // the file's own rate, exactly like the released path.
                        const auto* zoneSource = voiceSource (v, o);
                        const double sourceRate = zoneSource != nullptr ? zoneSource->sampleRate
                            : (activeSamples[o] != nullptr ? activeSamples[o]->sampleRate : sampleRate);
                        const double sourceNote = target.voiceMode == 0 ? static_cast<double> (v.note) : v.currentNote;
                        const double rootNote = settings.mode == 3 ? v.zoneRootNote[o]
                                                                   : static_cast<double> (settings.rootNote);
                        const double sourceRatio = sourceRate / sampleRate * std::exp2 (
                            (sourceNote - rootNote + settings.semitone + effFine * 0.01) / 12.0) * pitchScale;
                        const double direction = settings.sampleReverse ? -1.0 : 1.0;
                        for (int u = 0; u < settings.unison; ++u)
                        {
                            const auto index = static_cast<size_t> (u);
                            const double det = detuneMod != 0.0f
                                ? std::exp2 (static_cast<double> (cached.spread[index] * effDetune) / 1200.0) : cached.detuneDouble[index];
                            v.sampleOsc[o].increment[index] = juce::jlimit (0.000001, 65536.0, sourceRatio * det) * direction;
                        }
                    }
                }
            }
            if (pan)
            {
                const float panMod = extendedVoiceModActive && mod[39 + o] != 0.0f ? mod[7] + mod[39 + o] : mod[7];
                // A Multisample zone carries its own pan; it is added once here so
                // the per-sample multiply stays the released one.
                const float zonePan = settings.mode == 3 ? v.zonePan[o] : 0.0f;
                if (panMod == 0.0f && zonePan == 0.0f)
                {
                    for (int u = 0; u < settings.unison; ++u)
                    {
                        const auto index = static_cast<size_t> (u);
                        v.gainLeft[o][index] = cached.zeroModGainLeft[index];
                        v.gainRight[o][index] = cached.zeroModGainRight[index];
                    }
                }
                else
                {
                    const float normalisation = cached.normalisation;
                    for (int u = 0; u < settings.unison; ++u)
                    {
                        const auto index = static_cast<size_t> (u);
                        const float position = juce::jlimit (-1.0f, 1.0f, settings.pan + cached.spread[index] * 0.75f + panMod + zonePan);
                        v.gainLeft[o][index] = std::cos ((position + 1.0f) * pi * 0.25f) * normalisation;
                        v.gainRight[o][index] = std::sin ((position + 1.0f) * pi * 0.25f) * normalisation;
                    }
                }
            }
        }
        if (pitch) v.subIncrement = juce::jmin (sr * 0.45f, v.noteHz * 0.5f * pitchScale) / sr;
        if ((groups & (filterAControl | filterBControl)) == 0) return;
        const float keyOctaves = target.voiceMode == 0 ? static_cast<float> (v.note - 60) / 12.0f
            : (static_cast<float> (v.currentNote) - 60.0f) / 12.0f;
        if ((groups & filterAControl) != 0)
        {
            const float effKeyTrackA = extendedVoiceModActive && mod[59] != 0.0f
                ? juce::jlimit (0.0f, 1.0f, smooth.filterKeyTrack + mod[59]) : smooth.filterKeyTrack;
            const float cutoffA = juce::jlimit (20.0f, juce::jmin (22000.0f, sr * 0.45f),
                smooth.cutoff * std::exp2 (smooth.filterEnv * filterEnvelope * 6.0f + mod[1] * 5.0f
                                          + keyOctaves * effKeyTrackA));
            v.filterCoefficients[0].set (cutoffA, juce::jlimit (0.0f, 1.0f, smooth.resonance + mod[9]),
                                         sampleRate, filterTopologies[filterBank].model[0]);
        }
        if ((groups & filterBControl) != 0)
        {
            const float effKeyTrackB = extendedVoiceModActive && mod[60] != 0.0f
                ? juce::jlimit (0.0f, 1.0f, smooth.filter2KeyTrack + mod[60]) : smooth.filter2KeyTrack;
            const float cutoffB = juce::jlimit (20.0f, juce::jmin (22000.0f, sr * 0.45f),
                smooth.filter2Cutoff * std::exp2 (smooth.filter2Env * filterEnvelope * 6.0f + mod[8] * 5.0f
                                                + keyOctaves * effKeyTrackB));
            v.filterCoefficients[1].set (cutoffB, juce::jlimit (0.0f, 1.0f, smooth.filter2Resonance + mod[10]),
                                         sampleRate, filterTopologies[filterBank].model[1]);
        }
        for (auto& bank : v.filterBanks) bank.set (v.filterCoefficients);
        for (auto& busBanks : v.busFilterBanks)
            for (auto& bank : busBanks) bank.set (v.filterCoefficients);
    }

    // The source a Sample or Multisample voice actually plays. Multisample
    // resolves its zone once per note-on, so this stays a pointer load.
    const SampleData* voiceSource (Voice& voice, size_t oscillator) const
    {
        if (smooth.osc[oscillator].mode == 3) return voice.zoneSample[oscillator];
        return activeSamples[oscillator].get();
    }

    void initialiseSampleOscillator (Voice& voice, size_t oscillator, float position)
    {
        auto& state = voice.sampleOsc[oscillator];
        voice.warpDc[oscillator] = {};
        voice.warpTapDc[oscillator] = {};
        voice.fmOffset[oscillator] = {};
        voice.warpMip[oscillator] = {};
        const float oldLeft = state.lastLeft, oldRight = state.lastRight, oldTap = state.lastTap;
        state = SampleOscillator {};
        const auto& settings = smooth.osc[oscillator];
        state.mode = settings.mode; state.loop = settings.sampleLoop; state.reverse = settings.sampleReverse;
        state.oldLeft = oldLeft; state.oldRight = oldRight; state.fadeRemaining = fadeLength();
        state.oldTap = oldTap;
        voice.zoneSample[oscillator] = nullptr;
        voice.zoneRootNote[oscillator] = 60.0;
        voice.zoneGain[oscillator] = 1.0f;
        voice.zonePan[oscillator] = 0.0f;
        voice.zoneEnvActive[oscillator] = false;
        voice.zoneAmp[oscillator] = Envelope {};
        // Spectral keeps no sample position of its own, but switching into the
        // mode must start the head at zero travel and clear the overlap ring,
        // otherwise the previous note's tail drains through the new voice.
        if (settings.mode == 4)
        {
            voice.spectralOsc[oscillator].reset();
            voice.spectralHead[oscillator] = 0.0;
            voice.controlCounter = 0;
            return;
        }
        if (settings.mode == 3)
        {
            const auto* map = activeMaps[oscillator].get();
            const auto* zone = map != nullptr
                ? map->find (voice.note, static_cast<int> (std::lround (voice.targetVelocity * 127.0f)))
                : nullptr;
            if (zone == nullptr || zone->sample == nullptr) { voice.controlCounter = 0; return; }
            voice.zoneSample[oscillator] = zone->sample.get();
            voice.zoneRootNote[oscillator] = static_cast<double> (zone->keyCenter)
                + static_cast<double> (zone->tuneSemitones);
            voice.zoneGain[oscillator] = zone->gain;
            voice.zonePan[oscillator] = zone->pan;
            state.loop = zone->loop;
            const double last = static_cast<double> (zone->sample->audio.getNumSamples() - 1);
            // Loop points are sample frames, inclusive, exactly as the SFZ file
            // states them. Without a valid loop the whole sample is the window.
            const double start = state.loop ? static_cast<double> (zone->loopStart) : 0.0;
            const double end = state.loop ? juce::jmin (last, static_cast<double> (zone->loopEnd)) : last;
            state.lower = juce::jmax (0.0, juce::jmin (start, last));
            state.upper = juce::jmax (state.lower + 1.0, end);
            state.position.fill (state.lower);
            // A region that wrote ampeg_* takes its own amplifier envelope. The
            // region settings are copied once per note-on into a voice-local
            // EnvelopeRates, so the audio thread never re-derives stage times.
            voice.zoneEnvActive[oscillator] = zone->hasAmpEnvelope;
            if (zone->hasAmpEnvelope)
            {
                auto& zoneSettings = voice.zoneAmpSettings[oscillator];
                zoneSettings = EnvelopeSettings {};
                zoneSettings.attack = zone->ampAttack;
                zoneSettings.decay = zone->ampDecay;
                zoneSettings.sustain = zone->ampSustain;
                zoneSettings.release = zone->ampRelease;
                voice.zoneAmpRates[oscillator].prepare (zoneSettings, sampleRate, transportBpm);
                const auto sr = static_cast<float> (sampleRate);
                voice.zoneAttackStep[oscillator] = 1.0f / juce::jmax (1.0f, zoneSettings.attack * sr);
                voice.zoneDecayStep[oscillator] = (1.0f - zoneSettings.sustain)
                    / juce::jmax (1.0f, zoneSettings.decay * sr);
                voice.zoneAmp[oscillator].start (voice.zoneAmpRates[oscillator]);
            }
            voice.controlCounter = 0;
            return;
        }
        if (const auto* source = activeSamples[oscillator].get())
        {
            const double last = static_cast<double> (source->audio.getNumSamples() - 1);
            const double start = (settings.sampleReverse ? 1.0 - position : position) * last;
            state.lower = settings.sampleReverse ? 0.0 : start;
            state.upper = settings.sampleReverse ? start : last;
            state.position.fill (start);
        }
        voice.controlCounter = 0;
    }

    ANYVOC_NOINLINE void sampleOscillator (Voice& voice, size_t oscillator, bool audible, float& left, float& right, float* tap)
    {
        const auto* source = voiceSource (voice, oscillator);
        if (source == nullptr) return;
        auto& state = voice.sampleOsc[oscillator];
        const auto& settings = smooth.osc[oscillator];
        if (state.upper - state.lower < 1.0) return;
        const double fadeWidth = loopFadeLength (*source, state.lower, state.upper);
        for (int u = 0; u < settings.unison; ++u)
        {
            const auto index = static_cast<size_t> (u);
            if (state.finished[index]) continue;
            float l = 0.0f, r = 0.0f;
            if (audible)
                readPlayback (*source, state.position[index], state.lower, state.upper,
                              state.loop, state.reverse, l, r, settings.highQuality);
            const auto attackLength = fadeLength();
            const float attack = juce::jmin (1.0f, static_cast<float> (state.age[index])
                                                       / static_cast<float> (attackLength));
            if (state.age[index] < attackLength) ++state.age[index];
            left += l * voice.gainLeft[oscillator][index] * attack;
            right += r * voice.gainRight[oscillator][index] * attack;
            if (tap != nullptr) *tap += (l + r) * 0.5f * attack / static_cast<float> (settings.unison);
            state.position[index] = advancePlayback (state.position[index], state.increment[index],
                state.lower, state.upper, state.loop, fadeWidth);
            if (state.position[index] < state.lower || state.position[index] > state.upper)
                state.finished[index] = true;
        }
    }

    void spawnGrain (Voice& voice, size_t oscillator, float position, float effGrainSize, float effGrainSpray)
    {
        auto& state = voice.sampleOsc[oscillator];
        if (state.activeGrains >= maxGrains) return; // Fixed pool; never allocate or steal a live window.
        const auto& settings = smooth.osc[oscillator];
        const auto& source = *activeSamples[oscillator];
        const auto unisonIndex = static_cast<size_t> (state.grainCounter++ % static_cast<uint32_t> (settings.unison));
        auto& grain = state.grains[static_cast<size_t> (state.activeGrains++)];
        grain = Grain {};
        grain.active = true;
        grain.length = juce::jmax (2, static_cast<int> (effGrainSize * static_cast<float> (sampleRate)));
        grain.increment = state.increment[unisonIndex];
        grain.unisonIndex = static_cast<int> (unisonIndex);
        const double last = static_cast<double> (source.audio.getNumSamples() - 1);
        const double centre = juce::jlimit (0.0, last,
            (static_cast<double> (position) + randomBipolar() * effGrainSpray * 0.5) * last);
        grain.position = centre - grain.increment * static_cast<double> (grain.length - 1) * 0.5;
        if (settings.sampleLoop && last > 4.0)
        {
            grain.position = std::fmod (grain.position, last);
            if (grain.position < 0.0) grain.position += last;
        }
        const double angle = juce::MathConstants<double>::twoPi / static_cast<double> (grain.length - 1);
        grain.stepCos = std::cos (angle); grain.stepSin = std::sin (angle);
        // Unison distributes grains across detune/stereo positions; it does not multiply density.
        const float unisonCompensation = std::sqrt (static_cast<float> (settings.unison));
        grain.leftGain = voice.gainLeft[oscillator][unisonIndex] * unisonCompensation;
        grain.rightGain = voice.gainRight[oscillator][unisonIndex] * unisonCompensation;
    }

    ANYVOC_NOINLINE void granularOscillator (Voice& voice, size_t oscillator, float position,
                                             float effGrainSize, float effGrainDensity, float effGrainSpray,
                                             float& left, float& right, float* tap)
    {
        const auto* source = activeSamples[oscillator].get();
        if (source == nullptr) return;
        auto& state = voice.sampleOsc[oscillator];
        const auto& settings = smooth.osc[oscillator];
        if (state.grainCountdown <= 0.0)
        {
            spawnGrain (voice, oscillator, position, effGrainSize, effGrainSpray);
            state.grainCountdown += sampleRate / effGrainDensity;
        }
        --state.grainCountdown;
        const int numSamples = source->audio.getNumSamples();
        const int maxSampleIdx = numSamples - 1;
        const double last = static_cast<double> (maxSampleIdx);
        const double fadeWidth = loopFadeLength (*source, 0.0, last);
        const double width = juce::jmax (1.0, fadeWidth);
        const double interiorUpper = last - width;
        const bool loop = settings.sampleLoop, reverse = settings.sampleReverse;
        const bool loopActive = loop && last > 4.0;
        const double loopLength = last - fadeWidth;
        const bool polyMode = (target.voiceMode == 0);
        const float* srcL = source->audio.getReadPointer (0);
        const float* srcR = source->audio.getNumChannels() > 1 ? source->audio.getReadPointer (1) : srcL;
        float accL = left, accR = right, accTap = tap != nullptr ? *tap : 0.0f;
        for (int i = 0; i < state.activeGrains;)
        {
            auto& grain = state.grains[static_cast<size_t> (i)];
            const double pos = grain.position;
            float l = 0.0f, r = 0.0f;
            if (pos >= width && pos <= interiorUpper)
            {
                const int a = static_cast<int> (pos);
                const float blend = static_cast<float> (pos - a);
                if (settings.highQuality)
                {
                    // Interior grains are the transposed ones, so this is where
                    // granular pitch shifting aliases hardest. The kernels clamp
                    // rather than wrap: a grain window reads an isolated slice of
                    // an imported sample, and wrapping would pull in the far end
                    // of the buffer as an audible click.
                    const int c0 = juce::jmax (0, a - 1), c2 = juce::jmin (maxSampleIdx, a + 1);
                    const int c3 = juce::jmin (maxSampleIdx, a + 2);
                    l = cubicBlend (srcL[c0], srcL[a], srcL[c2], srcL[c3], blend);
                    r = cubicBlend (srcR[c0], srcR[a], srcR[c2], srcR[c3], blend);
                }
                else
                {
                    l = srcL[a] + blend * (srcL[a + 1] - srcL[a]);
                    r = srcR[a] + blend * (srcR[a + 1] - srcR[a]);
                }
            }
            else
                readPlayback (*source, pos, 0.0, last, loop, reverse, l, r, settings.highQuality);
            const double wCos = grain.windowCos;
            const float window = static_cast<float> (0.5 - 0.5 * (wCos < -1.0 ? -1.0 : (wCos > 1.0 ? 1.0 : wCos)));
            accL += l * window * grain.leftGain;
            accR += r * window * grain.rightGain;
            if (tap != nullptr) accTap += (l + r) * 0.5f * window;
            const double nextCos = wCos * grain.stepCos - grain.windowSin * grain.stepSin;
            grain.windowSin = grain.windowSin * grain.stepCos + wCos * grain.stepSin;
            grain.windowCos = nextCos;
            // Legato retunes existing windows instead of replacing them. The Poly
            // path deliberately retains its original pitch-at-spawn behaviour.
            const double increment = polyMode ? grain.increment
                : state.increment[static_cast<size_t> (juce::jmin (settings.unison - 1, grain.unisonIndex))];
            double nextPos = pos + increment;
            if (loopActive)
            {
                if (nextPos > last)
                    nextPos = fadeWidth + std::fmod (nextPos - last, loopLength);
                else if (nextPos < 0.0)
                    nextPos = last - fadeWidth - std::fmod (-nextPos, loopLength);
            }
            grain.position = nextPos;
            if (++grain.age >= grain.length)
                grain = state.grains[static_cast<size_t> (--state.activeGrains)];
            else
                ++i;
        }
        const float normalisation = 1.0f / juce::jmax (1.0f, effGrainDensity * effGrainSize * 0.5f);
        left = accL * normalisation; right = accR * normalisation;
        if (tap != nullptr) *tap = accTap * normalisation;
    }

    // Phase-vocoder resynthesis of an analysed sample. The engine owns the scan
    // head (voice.spectralHead counts normalised turns travelled since note-on)
    // and the reader owns the overlap-add ring, so Position and Speed are two
    // independent controls: Position is where in the file the head sits, Speed
    // is how fast the head travels. At Speed 1 the head covers the file in the
    // file's own duration; at 0 it stands still and the frame is sustained.
    //
    // The reader is fed speed 0 and a new position every sample: it then
    // re-synthesises whatever frame the head points at each hop and keeps its
    // phase accumulators running, which is what makes a scrubbed or frozen head
    // hold a steady tone instead of clicking.
    //
    // One reader per oscillator, not one per unison voice: each reader is 36 KB
    // of fixed state, so seven detuned copies times three oscillators times
    // sixteen voices would not fit. Unison therefore pans by the first
    // sub-voice's gains and does not multiply the spectrum.
    ANYVOC_NOINLINE void spectralOscillator (Voice& voice, size_t oscillator, float position, bool audible,
                                             const std::array<float, modulationDestinations>& mod,
                                             float& left, float& right, float* tap)
    {
        if (! audible) return;
        const auto* cache = activeSpectra[oscillator].get();
        if (cache == nullptr || cache->frameCount < 2) return;
        const auto& settings = smooth.osc[oscillator];
        const auto lastFrame = static_cast<double> (cache->frameCount - 1);
        auto& travelled = voice.spectralHead[oscillator];
        // One analysis frame per hop output samples. Wrapping keeps the
        // accumulator bounded so a speed-2 scan of a long note cannot lose
        // alignment in the fraction of a double.
        travelled += settings.spectralSpeed / (static_cast<double> (spectralHopSize) * lastFrame);
        travelled -= std::floor (travelled);
        auto head = static_cast<double> (position) + travelled;
        head -= std::floor (head);
        // The partial grid moves with the note, with semitone/fine and with the
        // bend/modulation that already scales every other oscillator. The cache
        // is resynthesised at the output rate, so a source analysed at another
        // rate contributes its own ratio on top.
        const auto sourceNote = target.voiceMode == 0 ? static_cast<double> (voice.note) : voice.currentNote;
        const auto semitones = sourceNote - static_cast<double> (settings.rootNote)
                             + static_cast<double> (settings.semitone) + static_cast<double> (settings.fine) * 0.01
                             + static_cast<double> (smoothBend[static_cast<size_t> (voice.channel)])
                             + static_cast<double> (voiceBendSemitones (voice))
                             + static_cast<double> (mod[5]) * 12.0;
        SpectralRenderSettings render;
        render.position = head;
        render.speed = 0.0;
        render.pitchRatio = std::exp2 (semitones / 12.0) * cache->sampleRate / sampleRate;
        render.formantRatio = std::exp2 (settings.spectralFormant / 12.0);
        render.harmonicTilt = settings.spectralTilt;
        const auto sample = voice.spectralOsc[oscillator].next (*cache, render);
        left += sample * voice.gainLeft[oscillator][0];
        right += sample * voice.gainRight[oscillator][0];
        if (tap != nullptr) *tap += sample;
    }

    float crossMipOffset (size_t oscillator, size_t bank, const WarpAmounts& amounts) const
    {
        float expansion = 1.0f;
        for (size_t slot = 0; slot < 2; ++slot)
            if (crossModes[oscillator][bank][slot] == 1 || crossModes[oscillator][bank][slot] == 2)
                expansion += 8.0f * amounts[slot];
        // Conservative source harmonic reduction, not a claim of alias-free FM/PM.
        return warpMipOffset (warpModes[oscillator][bank], amounts)
            + (expansion == 1.0f ? 0.0f : std::log2 (expansion));
    }

    void wavetableOscillator (Voice& voice, size_t oscillator, float position, bool audible,
                              const std::array<float, modulationDestinations>& mod, float& left, float& right, float* tap)
    {
        const auto& settings = smooth.osc[oscillator];
        const auto& table = *activeTables[oscillator];
        const auto bank = warpBank[oscillator], previousBank = 1u - bank;
        const auto& currentModes = warpModes[oscillator][bank];
        const auto& previousModes = warpModes[oscillator][previousBank];
        const WarpAmounts amounts {
            juce::jlimit (0.0f, 1.0f, settings.warpAmount[0] + mod[12 + oscillator * 2]),
            juce::jlimit (0.0f, 1.0f, settings.warpAmount[1] + mod[13 + oscillator * 2]) };
        const bool currentCross = hasCross (crossModes[oscillator][bank], amounts);
        const bool previousCross = hasCross (crossModes[oscillator][previousBank], amounts);
        const bool currentActive = hasWarp (currentModes, amounts) || currentCross;
        const bool previousActive = hasWarp (previousModes, amounts) || previousCross;
        const bool fading = warpFadeRemaining[oscillator] > 0
            && (currentActive || previousActive || voice.warpDc[oscillator][bank].wet > 0.0f
                || voice.warpDc[oscillator][previousBank].wet > 0.0f);
        if (! currentActive && ! fading && voice.warpDc[oscillator][bank].wet == 0.0f)
        {
            voice.warpMip[oscillator][bank].value = voice.warpMip[oscillator][bank].target = 0.0f;
            // Keep the original no-warp loop, including its sum and RNG-independent order.
            auto read = settings.highQuality && ! draftTables() ? readTableHigh : readTable;
            for (int unison = 0; unison < settings.unison; ++unison)
            {
                const auto index = static_cast<size_t> (unison);
                float phase = voice.phase[oscillator][index] + voice.increment[oscillator][index];
                if (phase >= 1.0f) phase -= 1.0f;
                voice.phase[oscillator][index] = phase;
                if (! audible) continue;
                const float sample = read (table, phase, position, voice.mip[oscillator][index]);
                left += sample * voice.gainLeft[oscillator][index];
                right += sample * voice.gainRight[oscillator][index];
                if (tap != nullptr) *tap += sample / static_cast<float> (settings.unison);
            }
            return;
        }
        auto mipOffset = [&] (size_t index, bool active)
        {
            auto& state = voice.warpMip[oscillator][index];
            if (! active) { state.value = state.target = 0.0f; return 0.0f; }
            if (! state.valid) state.set (crossMipOffset (oscillator, index, amounts));
            return state.next();
        };
        const float currentOffset = mipOffset (bank, currentActive);
        const float previousOffset = fading ? mipOffset (previousBank, previousActive) : 0.0f;
        StereoSignal current {}, previous {}, reference {}, previousReference {};
        float currentTap = 0.0f, previousTap = 0.0f, referenceTap = 0.0f, previousReferenceTap = 0.0f;
        auto readBank = [&] (size_t bankIndex, size_t unisonIndex, float phase, int baseMip,
                            float offset, bool crossActive, float raw) -> std::pair<float, float>
        {
            if (! crossActive)
                return { readWarpedTable (table, phase, position, static_cast<float> (baseMip) + offset,
                                         warpModes[oscillator][bankIndex], amounts, settings.highQuality), raw };
            const auto& modes = crossModes[oscillator][bankIndex];
            const auto& sources = crossSources[oscillator][bankIndex];
            float fmSum = 0.0f, fmDepth = 0.0f;
            for (size_t slot = 0; slot < 2; ++slot)
                if (modes[slot] == 1)
                {
                    fmSum += amounts[slot] * voice.crossTaps[static_cast<size_t> (sources[slot])];
                    fmDepth += amounts[slot];
                }
            const float dryPhase = phase;
            if (fmDepth > 0.0f)
            {
                const float increment = voice.increment[oscillator][unisonIndex];
                auto& phaseOffset = voice.fmOffset[oscillator][bankIndex][unisonIndex];
                const float modulatedIncrement = juce::jlimit (-0.45f, 0.45f, increment * (1.0f + 8.0f * fmSum));
                phaseOffset = wrapPhase (phaseOffset + (modulatedIncrement - increment));
                phase = wrapPhase (phase + phaseOffset);
            }
            const float sample = readCrossWarpedTable (table, phase, position, static_cast<float> (baseMip) + offset,
                warpModes[oscillator][bankIndex], modes, sources, amounts, voice.crossTaps, settings.highQuality);
            const bool classicActive = hasWarp (warpModes[oscillator][bankIndex], amounts);
            // Correct only DC introduced by classic operations. Using a plain
            // dry reference here would reintroduce the carrier into silent AM/RM.
            const float crossReference = classicActive
                ? readCrossWarpedTable (table, phase, position, static_cast<float> (baseMip) + offset,
                                       {}, modes, sources, amounts, voice.crossTaps, settings.highQuality) : sample;
            // FM remembers an integrated phase offset. Over the final 1% depth,
            // fade it back to the dry phase so returning to zero never snaps phase.
            const float fmWet = juce::jmin (1.0f, fmDepth * 100.0f);
            if (fmDepth > 0.0f && fmWet < 1.0f)
            {
                const float dry = readCrossWarpedTable (table, dryPhase, position, static_cast<float> (baseMip) + offset,
                    warpModes[oscillator][bankIndex], modes, sources, amounts, voice.crossTaps, settings.highQuality);
                const float dryReference = classicActive
                    ? readCrossWarpedTable (table, dryPhase, position, static_cast<float> (baseMip) + offset,
                                           {}, modes, sources, amounts, voice.crossTaps, settings.highQuality) : dry;
                return { dry + fmWet * (sample - dry), dryReference + fmWet * (crossReference - dryReference) };
            }
            return { sample, crossReference };
        };
        auto readBase = settings.highQuality && ! draftTables() ? readTableHigh : readTable;
        for (int unison = 0; unison < settings.unison; ++unison)
        {
            const auto index = static_cast<size_t> (unison);
            float phase = voice.phase[oscillator][index] + voice.increment[oscillator][index];
            if (phase >= 1.0f) phase -= 1.0f;
            voice.phase[oscillator][index] = phase;
            if (! audible) continue;
            const int baseMip = voice.mip[oscillator][index];
            const float raw = readBase (table, phase, position, baseMip);
            const auto value = currentActive
                ? readBank (bank, index, phase, baseMip, currentOffset, currentCross, raw)
                : std::pair<float, float> { raw, raw };
            const float sample = value.first;
            reference.left += value.second * voice.gainLeft[oscillator][index];
            reference.right += value.second * voice.gainRight[oscillator][index];
            if (tap != nullptr) referenceTap += value.second / static_cast<float> (settings.unison);
            current.left += sample * voice.gainLeft[oscillator][index];
            current.right += sample * voice.gainRight[oscillator][index];
            if (tap != nullptr) currentTap += sample / static_cast<float> (settings.unison);
            if (fading)
            {
                const auto oldValue = previousActive
                    ? readBank (previousBank, index, phase, baseMip, previousOffset, previousCross, raw)
                    : std::pair<float, float> { raw, raw };
                const float old = oldValue.first;
                previous.left += old * voice.gainLeft[oscillator][index];
                previous.right += old * voice.gainRight[oscillator][index];
                previousReference.left += oldValue.second * voice.gainLeft[oscillator][index];
                previousReference.right += oldValue.second * voice.gainRight[oscillator][index];
                if (tap != nullptr) previousTap += old / static_cast<float> (settings.unison);
                if (tap != nullptr) previousReferenceTap += oldValue.second / static_cast<float> (settings.unison);
            }
        }
        const bool currentDc = hasWarp (currentModes, amounts), previousDc = hasWarp (previousModes, amounts);
        current = voice.warpDc[oscillator][bank].process (current, reference, currentDc, warpDcPole, warpDcFadeStep);
        if (tap != nullptr)
            currentTap = voice.warpTapDc[oscillator][bank].process ({ currentTap, 0.0f }, { referenceTap, 0.0f },
                currentDc, warpDcPole, warpDcFadeStep).left;
        if (fading)
        {
            previous = voice.warpDc[oscillator][previousBank].process (previous, previousReference, previousDc, warpDcPole, warpDcFadeStep);
            const float mix = static_cast<float> (warpFadeRemaining[oscillator]) / static_cast<float> (warpFadeLength);
            current.left += (previous.left - current.left) * mix;
            current.right += (previous.right - current.right) * mix;
            if (tap != nullptr)
            {
                previousTap = voice.warpTapDc[oscillator][previousBank].process ({ previousTap, 0.0f }, { previousReferenceTap, 0.0f },
                    previousDc, warpDcPole, warpDcFadeStep).left;
                currentTap += (previousTap - currentTap) * mix;
            }
        }
        left = current.left; right = current.right;
        if (tap != nullptr) *tap = currentTap;
    }

    ANYVOC_NOINLINE void evaluateModulationMatrix (size_t voiceIndex,
                                                   const std::array<float, modulationSourceCount>& sources,
                                                   std::array<float, modulationDestinations>& mod) noexcept
    {
        const size_t count = activeModulationRoutes;
        for (size_t r = 0; r < count; ++r)
        {
            const auto index = modulationRouteOrder[r];
            const float amount = smooth.routes[index].amount;
            if (amount == 0.0f) continue;
            auto& preparedRoute = modulationRoutes[index];
            const auto& route = target.routes[index];
            float value = preparedRoute.primary.value (sources[static_cast<size_t> (route.source)], voiceIndex);
            if (route.auxSource != 0)
                value *= preparedRoute.auxiliary.value (sources[static_cast<size_t> (route.auxSource)], voiceIndex);
            mod[static_cast<size_t> (route.destination)] += value * amount;
        }
    }

    // Each voice adds itself to the three buses; the caller owns the summing so
    // the rack sees one input and the dry part goes round it.
    void synthSample (std::array<StereoSignal, 3>& buses, bool captureTelemetry)
    {
        updateFilterTopology();
        updateWarpModes();
        smoothParameters();
        for (size_t o = 0; o < 3; ++o) oscControlCache[o].refresh (smooth.osc[o]);
        const auto globalLfo = nextLfos (captureTelemetry);
        for (auto& bus : buses) bus = {};
        // The FX accumulators live on the object and are only cleared when a
        // global FX route exists, so the legacy path pays nothing per sample.
        if (hasGlobalFxMod)
        {
            fxModAccum.fill (0.0f);
            fxActiveVoices = 0;
        }
        for (size_t voiceIndex = 0; voiceIndex < voices.size(); ++voiceIndex)
        {
            auto& v = voices[voiceIndex];
            if (! v.active) continue;
            if (target.voiceMode != 0)
            {
                if (v.glideRemaining > 0)
                {
                    v.currentNote += v.glideStep;
                    if (--v.glideRemaining == 0) v.currentNote = v.targetNote;
                    v.noteHz = 440.0f * std::exp2 ((static_cast<float> (v.currentNote) - 69.0f) / 12.0f);
                    // Only one mono voice exists. During glide update all source
                    // increments and keytracking each sample, keeping constant time
                    // in semitones even when a new target interrupts the movement.
                    v.controlCounter = 0;
                }
                if (v.velocityRemaining > 0)
                {
                    v.velocity += v.velocityStep;
                    if (--v.velocityRemaining == 0) v.velocity = v.targetVelocity;
                }
                lastMonoPitch = v.currentNote;
            }
            const float amplitude = v.amp.next (smooth.amp, ampAttack, ampDecay, envelopeRates[0]);
            const float filterEnvelope = v.filter.next (smooth.filter, filterAttack, filterDecay, envelopeRates[1]);
            if (v.amp.stage == Envelope::idle) { v.active = false; continue; }
            const auto lfo = voiceLfos (v, globalLfo, captureTelemetry);
            std::array<float, modulationSourceCount> sources { 0.0f, lfo[0], lfo[1], filterEnvelope, v.velocity,
                smoothWheel[static_cast<size_t> (v.channel)], smooth.macros[0], smooth.macros[1], smooth.macros[2], smooth.macros[3] };
            for (size_t i = 2; i < lfoCount; ++i) sources[static_cast<size_t> (lfoSourceId (static_cast<int> (i)))] = lfo[i];
            sources[18] = amplitude;
            for (size_t i = 0; i < v.extraEnvelopes.size(); ++i)
                sources[19 + i] = v.extraEnvelopes[i].next (smooth.extraEnvelopes[i], extraAttack[i], extraDecay[i], envelopeRates[i + 2]);
            for (size_t i = 4; i < macroCount; ++i)
                sources[static_cast<size_t> (macroSourceId (static_cast<int> (i)))] = smooth.macros[i];
            sources[static_cast<size_t> (mpeBendSource)] = v.expression.bend;
            sources[static_cast<size_t> (mpeSlideSource)] = v.expression.slide;
            sources[static_cast<size_t> (mpePressureSource)] = v.expression.pressure;
            // All macro sources are read before any incoming sum is written.
            // Only the modulation edge is delayed; base automation retains its
            // existing per-sample smoothing and never writes back to settings.
            for (size_t i = 0; i < macroCount; ++i)
            {
                const float value = modulatedMacros[i]
                    ? finiteClamp (smooth.macros[i] + v.macroIncoming[i], 0.0f, 1.0f) : smooth.macros[i];
                v.macroReadValues[i] = value;
                if (modulatedMacros[i]) sources[static_cast<size_t> (macroSourceId (static_cast<int> (i)))] = value;
            }
            v.macroReadValid = true;
            // Only the legacy half must be cleared every sample. The extended
            // half is written solely by routes that also raise
            // extendedVoiceModActive/hasGlobalFxMod at control rate, and every
            // read of 36..67 sits behind one of those flags, so skipping the
            // clear when they are false cannot expose a stale value. This keeps
            // the per-voice per-sample clearing cost at the 0.21.0 size.
            std::array<float, modulationDestinations> mod;
            std::fill_n (mod.begin(), static_cast<ptrdiff_t> (legacyModulationDestinationCount), 0.0f);
            if (extendedVoiceModActive || hasGlobalFxMod)
                std::fill (mod.begin() + static_cast<ptrdiff_t> (legacyModulationDestinationCount),
                           mod.end(), 0.0f);
            if (activeModulationRoutes != 0)
                evaluateModulationMatrix (voiceIndex, sources, mod);
            // All sources above read the preceding sample's phase offsets.
            // Publish this sample's sums only after the entire matrix has run.
            for (size_t i = 0; i < lfoCount; ++i)
                v.lfoPhaseMod[i] = target.lfoShape[i] == 4 || isChaosLfoShape (target.lfoShape[i]) ? 0.0f : mod[18 + i];
            for (size_t i = 0; i < macroCount; ++i)
                v.macroIncoming[i] = modulatedMacros[i]
                    ? finiteClamp (mod[28 + i], -static_cast<float> (modulationRouteCount), static_cast<float> (modulationRouteCount)) : 0.0f;
            for (size_t o = 0; o < 3; ++o)
            {
                const auto& state = v.sampleOsc[o];
                const auto& settings = smooth.osc[o];
                // A Multisample voice owns its loop points, so the zone decides
                // looping: comparing it against the oscillator switches here
                // would restart the voice on every sample.
                const bool loopMoved = settings.mode != 3
                    && (state.loop != settings.sampleLoop || state.reverse != settings.sampleReverse);
                if (state.mode != settings.mode || loopMoved)
                    initialiseSampleOscillator (v, o, juce::jlimit (0.0f, 1.0f,
                        (settings.mode == 1 ? target.osc[o].position : settings.position) + mod[o + 2]));
            }
            if (v.controlCounter-- <= 0)
            {
                updateVoiceControl (v, mod, filterEnvelope);
                v.controlCounter = controlInterval() - 1;
            }
            else if ((fastControlMask | v.macroControlFlushMask) != 0)
                updateVoiceControl (v, mod, filterEnvelope, fastControlMask | v.macroControlFlushMask);
            // A removed phase edge still has one actual read pending. Refresh
            // both that sample and the following cleared phase, then return
            // to the old 16-sample control schedule without caching the tail.
            if (v.macroControlFlushRemaining > 0 && --v.macroControlFlushRemaining == 0)
                v.macroControlFlushMask = 0;
            // Start from audible oscillators, then close over current AND fading
            // connections. A disconnected muted route must not start grains/RNG.
            std::array<float, 3> effOscLevel { smooth.osc[0].level, smooth.osc[1].level, smooth.osc[2].level };
            std::array<bool, 5> required {};
            if (extendedVoiceModActive)
                for (size_t o = 0; o < 3; ++o)
                    if (mod[36 + o] != 0.0f)
                        effOscLevel[o] = juce::jlimit (0.0f, 1.0f, effOscLevel[o] + mod[36 + o]);
            for (size_t o = 0; o < 3; ++o)
                required[o] = effOscLevel[o] >= 0.00001f;
            if (anyCrossModConfigured)
            {
                for (int pass = 0; pass < 3; ++pass)
                    for (size_t o = 0; o < 3; ++o)
                    {
                        if (! required[o] || smooth.osc[o].mode != 0) continue;
                        for (size_t bank = 0; bank < 2; ++bank)
                        {
                            if (bank != warpBank[o] && warpFadeRemaining[o] == 0) continue;
                            for (size_t slot = 0; slot < 2; ++slot)
                                if (crossModes[o][bank][slot] != 0
                                    && smooth.osc[o].warpAmount[slot] + mod[12 + o * 2 + slot] > 0.0f)
                                {
                                    const auto source = static_cast<size_t> (crossSources[o][bank][slot]);
                                    required[source] = true;
                                }
                        }
                    }
            }
            std::array<float, 5> nextTaps {};
            std::array<StereoSignal, 5> oscillatorSignals {};
            const bool needCrossTaps = (anyCrossModConfigured || captureTelemetry);
            for (size_t o = 0; o < 3; ++o)
            {
                const auto& settings = smooth.osc[o];
                const float position = juce::jlimit (0.0f, 1.0f, settings.position + mod[o + 2]);
                const bool audible = required[o];
                float oscLeft = 0.0f, oscRight = 0.0f;
                float* tap = (required[o] && needCrossTaps) ? &nextTaps[o] : nullptr;
                if (! required[o]) v.warpTapDc[o] = {};
                if (settings.mode == 1 || settings.mode == 3)
                {
                    sampleOscillator (v, o, audible, oscLeft, oscRight, tap);
                    if (settings.mode == 3)
                    {
                        float gain = v.zoneGain[o];
                        if (v.zoneEnvActive[o])
                        {
                            // The region owns its amplifier envelope. It advances
                            // once per sample per oscillator, exactly like the
                            // voice envelope, and fades to nothing on note-off so
                            // the voice is released by the global envelope only
                            // after the region has finished decaying.
                            const auto& zoneSettings = v.zoneAmpSettings[o];
                            gain *= v.zoneAmp[o].next (zoneSettings, v.zoneAttackStep[o],
                                                       v.zoneDecayStep[o], v.zoneAmpRates[o]);
                        }
                        oscLeft *= gain;
                        oscRight *= gain;
                        if (tap != nullptr) *tap *= gain;
                    }
                }
                else if (settings.mode == 2)
                {
                    if (audible)
                    {
                        // Grain Size/Density/Spray (48..56) only ever leave the
                        // base value when an extended route is active.
                        float effGrainSize = settings.grainSize;
                        float effGrainDensity = settings.grainDensity;
                        float effGrainSpray = settings.grainSpray;
                        if (extendedVoiceModActive)
                        {
                            if (mod[48 + o] != 0.0f)
                                effGrainSize = juce::jlimit (0.01f, 0.5f, effGrainSize + mod[48 + o] * 0.49f);
                            if (mod[51 + o] != 0.0f)
                                effGrainDensity = juce::jlimit (2.0f, 80.0f, effGrainDensity + mod[51 + o] * 78.0f);
                            if (mod[54 + o] != 0.0f)
                                effGrainSpray = juce::jlimit (0.0f, 1.0f, effGrainSpray + mod[54 + o]);
                        }
                        granularOscillator (v, o, position, effGrainSize, effGrainDensity, effGrainSpray, oscLeft, oscRight, tap);
                    }
                    else
                    {
                        v.sampleOsc[o].activeGrains = 0;
                        v.sampleOsc[o].grainCountdown = 0.0;
                    }
                }
                else if (settings.mode == 4)
                    spectralOscillator (v, o, position, audible, mod, oscLeft, oscRight, tap);
                else wavetableOscillator (v, o, position, audible, mod, oscLeft, oscRight, tap);
                auto& oscillator = v.sampleOsc[o];
                if (oscillator.fadeRemaining > 0)
                {
                    const float previous = static_cast<float> (oscillator.fadeRemaining--)
                    / static_cast<float> (fadeLength());
                    oscLeft = oscLeft * (1.0f - previous) + oscillator.oldLeft * previous;
                    oscRight = oscRight * (1.0f - previous) + oscillator.oldRight * previous;
                    if (tap != nullptr) *tap = *tap * (1.0f - previous) + oscillator.oldTap * previous;
                }
                oscillator.lastLeft = oscLeft; oscillator.lastRight = oscRight;
                oscillator.lastTap = nextTaps[o];
                oscillatorSignals[o] = { oscLeft * effOscLevel[o], oscRight * effOscLevel[o] };
            }
            v.subPhase += v.subIncrement;
            if (v.subPhase >= 1.0f) v.subPhase -= 1.0f;
            const float effSub = extendedSubNoiseModActive && mod[57] != 0.0f
                ? juce::jlimit (0.0f, 1.0f, smooth.sub + mod[57]) : smooth.sub;
            const bool needSubWave = (effSub != 0.0f || anyCrossModConfigured || captureTelemetry);
            const float subRaw = needSubWave ? std::sin (twoPi * v.subPhase) : 0.0f;
            const float sub = subRaw * effSub * 0.70710678f;
            oscillatorSignals[3] = { sub, sub };
            const float effNoise = extendedSubNoiseModActive && mod[58] != 0.0f
                ? juce::jlimit (0.0f, 1.0f, smooth.noise + mod[58]) : smooth.noise;
            const float noiseLeft = randomBipolar(), noiseRight = randomBipolar();
            oscillatorSignals[4] = { noiseLeft * effNoise * 0.35f,
                                     noiseRight * effNoise * 0.35f };
            if (hasGlobalFxMod)
            {
                ++fxActiveVoices;
                for (size_t k = 0; k < 7; ++k) fxModAccum[k] += mod[61 + k];
            }
            nextTaps[3] = subRaw;
            nextTaps[4] = (noiseLeft + noiseRight) * 0.5f;
            if (needCrossTaps)
                for (size_t source = 0; source < 5; ++source)
                    v.crossTaps[source] = finiteClamp (nextTaps[source], -1.0f, 1.0f);
            const float gain = amplitude * (0.25f + 0.75f * v.velocity) * juce::jlimit (0.0f, 2.0f, 1.0f + mod[6]) * 0.23f;
            const float balance = juce::jlimit (0.0f, 1.0f, smooth.filterBalance + mod[11]);
            // With every source on Main this block is the pre-0.25.0 statement
            // character for character. Splitting only starts once a program moves
            // something off Main, and then each bus runs the same filter over just
            // its own sources: the filter is linear, so splitting the inputs
            // across instances is exactly the sum of the whole.
            const bool busesIdle = smooth.busRoute[0] == 0 && smooth.busRoute[1] == 0
                && smooth.busRoute[2] == 0 && smooth.busRoute[3] == 0 && smooth.busRoute[4] == 0;
            std::array<StereoSignal, 3> filteredByBus {};
            if (busesIdle)
            {
                auto& main = filteredByBus[0];
                main = v.filterBanks[filterBank].process (oscillatorSignals, filterTopologies[filterBank], balance);
                if (filterFadeRemaining > 0)
                {
                    const auto previousBank = 1u - filterBank;
                    const auto previous = v.filterBanks[previousBank].process (oscillatorSignals, filterTopologies[previousBank], balance);
                    const float mix = static_cast<float> (filterFadeRemaining) / static_cast<float> (filterFadeLength);
                    main.left += (previous.left - main.left) * mix;
                    main.right += (previous.right - main.right) * mix;
                }
            }
            else
            {
                for (size_t bus = 0; bus < 3; ++bus)
                {
                    std::array<StereoSignal, 5> inputs {};
                    bool carriesSomething = false;
                    for (size_t source = 0; source < 5; ++source)
                        if (static_cast<size_t> (juce::jlimit (0, 2, smooth.busRoute[source])) == bus)
                        {
                            inputs[source] = oscillatorSignals[source];
                            carriesSomething = true;
                        }
                    if (! carriesSomething) continue;
                    auto& banks = bus == 0 ? v.filterBanks : v.busFilterBanks[bus - 1];
                    auto& output = filteredByBus[bus];
                    output = banks[filterBank].process (inputs, filterTopologies[filterBank], balance);
                    if (filterFadeRemaining > 0)
                    {
                        const auto previousBank = 1u - filterBank;
                        const auto previous = banks[previousBank].process (inputs, filterTopologies[previousBank], balance);
                        const float mix = static_cast<float> (filterFadeRemaining) / static_cast<float> (filterFadeLength);
                        output.left += (previous.left - output.left) * mix;
                        output.right += (previous.right - output.right) * mix;
                    }
                }
            }
            // One voice adds a single summed value to each bus, exactly as the
            // pre-0.25.0 code added one sum to one output: floating point
            // addition is not associative, so splitting the per-voice total into
            // several partial adds would move the last bit of the result.
            std::array<StereoSignal, 3> voiceBus {};
            for (size_t bus = 0; bus < 3; ++bus)
            {
                const float level = juce::jlimit (0.0f, 2.0f, smooth.busLevel[bus]);
                voiceBus[bus] = { filteredByBus[bus].left * gain * level,
                                  filteredByBus[bus].right * gain * level };
            }
            StereoSignal voiceOut {};
            if (v.tailRemaining > 0)
            {
                // A retrigger fades the previous note out over 64 samples. That
                // tail is part of the voice's output, so it is summed exactly
                // where the voice is and published as the last sample too: the
                // release path snapshots lastLeft/lastRight, and dropping the
                // tail here would silence the end of a retriggered note.
                const float fade = static_cast<float> (v.tailRemaining--) / static_cast<float> (fadeLength());
                const size_t tailBus = static_cast<size_t> (juce::jlimit (0, 2, smooth.busRoute[0]));
                const float tailLevel = juce::jlimit (0.0f, 2.0f, smooth.busLevel[tailBus]);
                voiceBus[tailBus].left += v.tailLeft * fade * tailLevel;
                voiceBus[tailBus].right += v.tailRight * fade * tailLevel;
            }
            for (size_t bus = 0; bus < 3; ++bus)
            {
                buses[bus].left += voiceBus[bus].left;
                buses[bus].right += voiceBus[bus].right;
                voiceOut.left += voiceBus[bus].left;
                voiceOut.right += voiceBus[bus].right;
            }
            v.lastLeft = voiceOut.left; v.lastRight = voiceOut.right;
        }
        if (filterFadeRemaining > 0) --filterFadeRemaining;
        bool warpFadeFinished = false;
        for (auto& remaining : warpFadeRemaining)
            if (remaining > 0 && --remaining == 0) warpFadeFinished = true;
        if (warpFadeFinished) refreshCrossModActivity();
        if (modeTailRemaining > 0)
        {
            const float fade = static_cast<float> (modeTailRemaining--) / static_cast<float> (fadeLength());
            const float mainLevel = juce::jlimit (0.0f, 2.0f, smooth.busLevel[0]);
            for (const auto& tail : modeTails)
            {
                buses[0].left += tail.left * fade * mainLevel;
                buses[0].right += tail.right * fade * mainLevel;
            }
        }
        if (hasGlobalFxMod)
        {
            std::array<float, 7> rawFxMod {};
            if (fxActiveVoices > 0)
            {
                const float invVoices = 1.0f / static_cast<float> (fxActiveVoices);
                for (size_t k = 0; k < 7; ++k) rawFxMod[k] = fxModAccum[k] * invVoices;
            }
            else
            {
                std::array<float, modulationSourceCount> idleSources {};
                idleSources[1] = globalLfo[0]; idleSources[2] = globalLfo[1];
                idleSources[5] = smoothWheel[0];
                for (size_t i = 0; i < 4; ++i) idleSources[6 + i] = smooth.macros[i];
                for (size_t i = 2; i < lfoCount; ++i)
                    idleSources[static_cast<size_t> (lfoSourceId (static_cast<int> (i)))] = globalLfo[i];
                for (size_t i = 4; i < macroCount; ++i)
                    idleSources[static_cast<size_t> (macroSourceId (static_cast<int> (i)))] = smooth.macros[i];
                for (size_t r = 0; r < activeGlobalFxRoutes; ++r)
                {
                    const auto index = globalFxRouteOrder[r];
                    const float amount = smooth.routes[index].amount;
                    if (amount == 0.0f) continue;
                    const auto& route = target.routes[index];
                    const auto& preparedRoute = modulationRoutes[index];
                    float val = transformModulationSource (idleSources[static_cast<size_t> (route.source)], preparedRoute.primary.transform);
                    if (route.auxSource != 0)
                        val *= transformModulationSource (idleSources[static_cast<size_t> (route.auxSource)], preparedRoute.auxiliary.transform);
                    rawFxMod[static_cast<size_t> (route.destination - 61)] += val * amount;
                }
            }
            for (size_t k = 0; k < 7; ++k)
                smoothFxMod[k] += smoothing * (rawFxMod[k] - smoothFxMod[k]);
        }
        else
            smoothFxMod.fill (0.0f);
        const float effDrive = hasGlobalFxMod ? juce::jlimit (0.0f, 1.0f, smooth.drive + smoothFxMod[0]) : smooth.drive;
        driveGainValue = 1.0f + effDrive * 9.0f;
        driveCompensationValue = 1.0f / (1.0f + effDrive * 2.0f);
        renderPpq += transportBpm / (60.0 * sampleRate);
        if (renderPpq >= 1.0) renderPpq -= std::floor (renderPpq);
    }

    void renderRange (juce::AudioBuffer<float>& output, int start, int length, int totalOutputSamples)
    {
        // The chorus and reverb parameters are only recomputed on the control
    // grid, which is a time window: keep it at sixteen samples per 48 kHz so a
    // high-rate session hears the same modulation speed as a 48 kHz one.
    const int controlSlice = target.sampleRateInvariance
        ? juce::jmax (1, static_cast<int> (std::lround (16.0 * sampleRate / 48000.0)))
        : 16;
    const int sliceLimit = hasGlobalFxMod ? juce::jmin (controlSlice, maxBlock) : maxBlock;
        while (length > 0)
        {
            const int count = juce::jmin (sliceLimit, length);
            auto* left = scratch.getWritePointer (0);
            auto* right = scratch.getWritePointer (1);
            auto* masterGain = controlScratch.getWritePointer (0);
            auto* delayTime = controlScratch.getWritePointer (1);
            auto* delayMix = controlScratch.getWritePointer (2);
            auto* delayFeedback = controlScratch.getWritePointer (3);
            auto* driveGain = controlScratch.getWritePointer (4);
            auto* driveCompensation = controlScratch.getWritePointer (5);
            auto* dryLeft = busDry.getWritePointer (0);
            auto* dryRight = busDry.getWritePointer (1);
            for (int i = 0; i < count; ++i)
            {
                std::array<StereoSignal, 3> buses;
                synthSample (buses, start + i + 1 == totalOutputSamples);
                // Each bus feeds the rack by its send and the output by the rest.
                // An untouched program keeps every send at 1.0, where the dry sum
                // is exactly zero and the wet sum is the pre-0.25.0 signal.
                left[i] = 0.0f;
                right[i] = 0.0f;
                dryLeft[i] = 0.0f;
                dryRight[i] = 0.0f;
                for (size_t bus = 0; bus < 3; ++bus)
                {
                    const float send = juce::jlimit (0.0f, 1.0f, smooth.busRackSend[bus]);
                    left[i] += buses[bus].left * send;
                    right[i] += buses[bus].right * send;
                    dryLeft[i] += buses[bus].left * (1.0f - send);
                    dryRight[i] += buses[bus].right * (1.0f - send);
                }
                masterGain[i] = smooth.master;
                driveGain[i] = driveGainValue;
                driveCompensation[i] = driveCompensationValue;
                if (hasGlobalFxMod)
                {
                    delayTime[i] = juce::jlimit (0.03f, 1.5f, smooth.delayTime + smoothFxMod[3] * 1.47f);
                    delayMix[i] = juce::jlimit (0.0f, 1.0f, smooth.delayMix + smoothFxMod[2]);
                    delayFeedback[i] = juce::jlimit (0.0f, 0.85f, smooth.delayFeedback + smoothFxMod[4] * 0.85f);
                }
                else
                {
                    delayTime[i] = smooth.delayTime;
                    delayMix[i] = smooth.delayMix;
                    delayFeedback[i] = smooth.delayFeedback;
                }
            }
            if (hasGlobalFxMod)
            {
                const float effChorus = juce::jlimit (0.0f, 1.0f, target.chorus + smoothFxMod[1]);
                chains[activeChain].chorus.setMix (effChorus * 0.65f);
                const float effReverbMix = juce::jlimit (0.0f, 1.0f, target.reverb + smoothFxMod[5]);
                const float effReverbSize = juce::jlimit (0.0f, 1.0f, target.reverbSize + smoothFxMod[6]);
                juce::Reverb::Parameters rp;
                rp.roomSize = effReverbSize;
                rp.damping = 0.5f;
                rp.width = 1.0f;
                rp.wetLevel = effReverbMix * 0.38f;
                rp.dryLevel = 0.5f - effReverbMix * 0.09f;
                rp.freezeMode = 0.0f;
                chains[activeChain].reverb.setParameters (rp);
            }
            if (fxFadeRemaining > 0 && fxFadeRemaining < fxFadeLength + 1 && fxFadeLength > 0)
            {
                // A rack edit swapped the order. Run the outgoing rack and the
                // incoming rack on the same dry input, then blend, so the change
                // arrives as a 5 ms fade instead of a step in the middle of a note.
                auto* fadeLeft = fxCrossfade.getWritePointer (0);
                auto* fadeRight = fxCrossfade.getWritePointer (1);
                for (int i = 0; i < count; ++i)
                {
                    fadeLeft[i] = left[i];
                    fadeRight[i] = right[i];
                }
                processChain (previousChain, previousOrder, fadeLeft, fadeRight, count,
                              masterGain, delayTime, delayMix, delayFeedback, driveGain, driveCompensation);
                processChain (activeChain, appliedOrder, left, right, count,
                              masterGain, delayTime, delayMix, delayFeedback, driveGain, driveCompensation);
                const int fade = juce::jmin (fxFadeRemaining, count);
                for (int i = 0; i < fade; ++i)
                {
                    const float t = static_cast<float> (fxFadeRemaining - i) / static_cast<float> (fxFadeLength);
                    left[i] = fadeLeft[i] * t + left[i] * (1.0f - t);
                    right[i] = fadeRight[i] * t + right[i] * (1.0f - t);
                }
                fxFadeRemaining -= fade;
            }
            else
            {
                fxFadeRemaining = 0;
                processChain (activeChain, appliedOrder, left, right, count,
                              masterGain, delayTime, delayMix, delayFeedback, driveGain, driveCompensation);
            }
            auto* outLeft = output.getWritePointer (0, start);
            auto* outRight = output.getNumChannels() > 1 ? output.getWritePointer (1, start) : nullptr;
            for (int i = 0; i < count; ++i)
            {
                // The dry part of every bus rejoins the sum here, past the rack but
                // before the master stage, so a bus can run series, parallel or any
                // blend of the two.
                left[i] += dryLeft[i];
                right[i] += dryRight[i];
                // A soft ceiling bounds extreme modulation, stacked voices, and feedback.
                const float l = std::isfinite (left[i]) ? std::tanh (left[i] * masterGain[i]) : 0.0f;
                const float r = std::isfinite (right[i]) ? std::tanh (right[i] * masterGain[i]) : 0.0f;
                outLeft[i] = outRight != nullptr ? l : 0.5f * (l + r);
                if (outRight != nullptr) outRight[i] = r;
            }
            start += count;
            length -= count;
        }
    }

    // One rack slot. The legacy four keep their exact 0.24.0 arithmetic; the
    // added three are neutral at their defaults, so a project that never opens
    // the rack renders exactly what it did before this release.
    void processStage (int type, int chainIndex, float* left, float* right, int count,
                       const float* delayTime, const float* delayMix, const float* delayFeedback,
                       const float* driveGain, const float* driveCompensation,
                       float* lowShelfOut = nullptr)
    {
        auto& chain = chains[chainIndex];
        switch (type)
        {
            case fxDrive:
                // The High tier evaluates the saturation on a four-times
                // oversampled grid so a hard, fast drive does not fold its own
                // harmonics back into the audio band. Per-sample gain is held
                // across the oversampled group it belongs to, so the control
                // schedule stays exactly the one the other tiers use.
                if (chain.driveOversampler != nullptr && count > 0
                    && count <= chain.driveInput.getNumSamples())
                {
                    auto* inputLeft = chain.driveInput.getWritePointer (0);
                    auto* inputRight = chain.driveInput.getWritePointer (1);
                    for (int i = 0; i < count; ++i)
                    {
                        inputLeft[i] = left[i];
                        inputRight[i] = right[i];
                    }
                    const juce::dsp::AudioBlock<const float> inputBlock (
                        chain.driveInput.getArrayOfReadPointers(), 2, static_cast<size_t> (count));
                    auto up = chain.driveOversampler->processSamplesUp (inputBlock);
                    const int factor = juce::jmax (1, chain.driveOverFactor);
                    const auto upSamples = static_cast<int> (up.getNumSamples());
                    for (size_t channel = 0; channel < up.getNumChannels(); ++channel)
                    {
                        auto* data = up.getChannelPointer (channel);
                        for (int j = 0; j < upSamples; ++j)
                        {
                            const int source = juce::jmin (count - 1, j / factor);
                            data[j] = std::tanh (data[j] * driveGain[source]) * driveCompensation[source];
                        }
                    }
                    auto downBlock = juce::dsp::AudioBlock<float> (chain.driveOutput)
                        .getSubBlock (0, static_cast<size_t> (count));
                    chain.driveOversampler->processSamplesDown (downBlock);
                    for (int i = 0; i < count; ++i)
                    {
                        left[i] = downBlock.getSample (0, static_cast<size_t> (i));
                        right[i] = downBlock.getSample (1, static_cast<size_t> (i));
                    }
                    break;
                }
                for (int i = 0; i < count; ++i)
                {
                    left[i] = std::tanh (left[i] * driveGain[i]) * driveCompensation[i];
                    right[i] = std::tanh (right[i] * driveGain[i]) * driveCompensation[i];
                }
                break;

            case fxChorus:
            {
                float* channels[2] = { left, right };
                juce::dsp::AudioBlock<float> block (channels, 2, static_cast<size_t> (count));
                juce::dsp::ProcessContextReplacing<float> context (block);
                chain.chorus.process (context);
                break;
            }

            case fxDelay:
            {
                const auto delaySize = static_cast<int> (chain.delayLeft.size());
                for (int i = 0; i < count; ++i)
                {
                    // Single precision can round (-0.0009765625 + 100808) to
                    // exactly 100808 at the 0.3 s / 48 kHz wrap, indexing one past
                    // the ring. Keep position arithmetic in double and enforce [0, size).
                    const double ringLength = static_cast<double> (delaySize);
                    double read = static_cast<double> (chain.delayWrite) - static_cast<double> (delayTime[i]) * sampleRate;
                    // The ring is longer than the maximum 2 s delay, so one wrap suffices.
                    if (read < 0.0) read += ringLength;
                    if (read >= ringLength) read = 0.0;
                    const int a = juce::jlimit (0, delaySize - 1, static_cast<int> (read));
                    const int b = a + 1 < delaySize ? a + 1 : 0;
                    const float mix = static_cast<float> (juce::jlimit (0.0, 1.0, read - static_cast<double> (a)));
                    const float dl = chain.delayLeft[static_cast<size_t> (a)] + mix * (chain.delayLeft[static_cast<size_t> (b)] - chain.delayLeft[static_cast<size_t> (a)]);
                    const float dr = chain.delayRight[static_cast<size_t> (a)] + mix * (chain.delayRight[static_cast<size_t> (b)] - chain.delayRight[static_cast<size_t> (a)]);
                    chain.delayLowLeft += 0.35f * (dl - chain.delayLowLeft);
                    chain.delayLowRight += 0.35f * (dr - chain.delayLowRight);
                    chain.delayLeft[static_cast<size_t> (chain.delayWrite)] = std::tanh (left[i] + chain.delayLowRight * delayFeedback[i]);
                    chain.delayRight[static_cast<size_t> (chain.delayWrite)] = std::tanh (right[i] + chain.delayLowLeft * delayFeedback[i]);
                    left[i] += dl * delayMix[i];
                    right[i] += dr * delayMix[i];
                    if (++chain.delayWrite == delaySize) chain.delayWrite = 0;
                }
                break;
            }

            case fxReverb:
                chain.reverb.processStereo (left, right, count);
                break;

            case fxEq:
                chain.lowShelf.process (left, right, count);
                chain.midBand.process (left, right, count);
                chain.highShelf.process (left, right, count);
                juce::ignoreUnused (lowShelfOut);
                break;

            case fxCompressor:
                chain.compressor.process (left, right, count);
                break;

            case fxPhaser:
                chain.phaser.process (left, right, count, static_cast<double> (sampleRate));
                break;

            default:
                break;
        }
    }

    void processChain (int chainIndex, const std::array<int, fxSlotCount>& order,
                       float* left, float* right, int count,
                       const float* masterGain, const float* delayTime, const float* delayMix,
                       const float* delayFeedback, const float* driveGain, const float* driveCompensation)
    {
        juce::ignoreUnused (masterGain);
        for (size_t slot = 0; slot < static_cast<size_t> (fxSlotCount); ++slot)
        {
            const int type = order[slot];
            if (type < 0 || type >= fxTypeCount) continue;
            processStage (type, chainIndex, left, right, count,
                          delayTime, delayMix, delayFeedback, driveGain, driveCompensation);
        }
    }


    // The rack order can change while the audio thread is rendering. Compare the
    // requested order with the one actually running and, if it differs, hand the
    // running order to the spare rack and let renderRange crossfade.
    void updateRackLayout()
    {
        if (target.fxSlots == appliedOrder) return;
        previousOrder = appliedOrder;
        appliedOrder = target.fxSlots;
        std::swap (activeChain, previousChain);
        chains[static_cast<size_t> (activeChain)].reset();
        fxFadeRemaining = fxFadeLength;
    }

    // Everything an effect slot needs is derived from target here, once per
    // render call, so the per-sample path stays branch-free where it matters.
    void updateFxParameters()
    {
        updateRackLayout();
        for (auto& chain : chains)
        {
            chain.chorus.setMix (target.chorus * 0.65f);
            juce::Reverb::Parameters rp;
            rp.roomSize = target.reverbSize;
            rp.damping = 0.5f;
            rp.width = 1.0f;
            rp.wetLevel = target.reverb * 0.38f;
            // JUCE's classic reverb scales its dry parameter by two internally.
            rp.dryLevel = 0.5f - target.reverb * 0.09f;
            rp.freezeMode = 0.0f;
            chain.reverb.setParameters (rp);
            chain.lowShelf.setLowShelf (target.eqLow[0], 120.0f, sampleRate);
            chain.midBand.setMidPeak (target.eqMid[0], target.eqMidFrequency, sampleRate);
            chain.highShelf.setHighShelf (target.eqHigh[0], 6500.0f, sampleRate);
            chain.compressor.set (target.compressorThreshold, target.compressorRatio,
                                  target.compressorAttack, target.compressorRelease,
                                  target.compressorMakeup, sampleRate);
            chain.phaser.rate = target.phaserRate;
            chain.phaser.depth = target.phaserDepth;
            chain.phaser.centre = target.phaserCentre;
            chain.phaser.feedback = target.phaserFeedback;
            chain.phaser.stages = target.phaserStages;
        }
    }

    double sampleRate = 44100.0;
    int maxBlock = 512;
    bool prepared = false;
    bool firstSettingsAfterPrepare = true;
    SynthSettings target, smooth;
    struct CachedModulationSource
    {
        struct VoiceMemo
        {
            float input = 0.0f, output = 0.0f;
            bool valid = false;
        };
        ModulationSourceTransform transform;
        int source = 0, polarity = 0;
        float curve = 0, previousInput = 0, previousOutput = 0;
        bool valid = false;
        std::array<VoiceMemo, voiceCount> voiceMemos {};

        void invalidate()
        {
            valid = false;
            for (auto& memo : voiceMemos) memo.valid = false;
        }

        void prepare (int nextSource, int nextPolarity, float nextCurve)
        {
            if (source == nextSource && polarity == nextPolarity && curve == nextCurve) return;
            source = nextSource; polarity = nextPolarity; curve = nextCurve;
            transform = prepareModulationSource (source, polarity, curve);
            invalidate();
        }

        float value (float raw, size_t voiceIndex)
        {
            // No approximation: equal inputs to the same descriptor have exactly
            // equal outputs. Retain the sign of zero for signed curve evaluation.
            if (! transform.curved) return transformModulationSource (raw, transform);
            // Keep the original shared hit first: Free LFOs and other common
            // changing sources still evaluate pow only once across the voices.
            if (valid && raw == previousInput
                && (raw != 0.0f || std::signbit (raw) == std::signbit (previousInput))) return previousOutput;
            auto& memo = voiceMemos[voiceIndex];
            previousInput = raw;
            if (memo.valid && raw == memo.input
                && (raw != 0.0f || std::signbit (raw) == std::signbit (memo.input)))
                previousOutput = memo.output;
            else
            {
                previousOutput = transformModulationSource (raw, transform);
                memo = { raw, previousOutput, true };
            }
            valid = true;
            return previousOutput;
        }
    };
    struct PreparedModulationRoute
    {
        CachedModulationSource primary, auxiliary;
    };
    // Cache entries belong to physical slots; sorting only the indices keeps
    // descriptors and exact memoised values intact across block preparation.
    // These are pure raw-input/descriptor memos, not voice history: voice reuse
    // is safe, including steal/legato, when both values and zero signs match.
    std::array<PreparedModulationRoute, modulationRouteCount> modulationRoutes {};
    std::array<size_t, modulationRouteCount> modulationRouteOrder {};
    // Account for ABI padding using the previous shared-only storage layout.
    struct SharedOnlyModulationCacheLayout
    {
        struct Source
        {
            ModulationSourceTransform transform;
            int source, polarity;
            float curve, previousInput, previousOutput;
            bool valid;
        };
        size_t index;
        Source primary, auxiliary;
    };
    static_assert (sizeof (modulationRoutes) + sizeof (modulationRouteOrder)
                   <= sizeof (std::array<SharedOnlyModulationCacheLayout, modulationRouteCount>) + 16 * 1024,
                   "Exact per-voice modulation caching must add at most 16 KiB");
    size_t activeModulationRoutes = 0;
    size_t activeGlobalFxRoutes = 0;
    std::array<size_t, modulationRouteCount> globalFxRouteOrder {};
    std::array<bool, lfoCount> lfoReferencedInRoutes {};
    std::array<bool, lfoCount> phaseModulatedLfos {};
    std::array<bool, macroCount> modulatedMacros {};
    std::array<bool, 3> oscLevelModulated {};
    bool extendedVoiceModActive = false;
    bool extendedSubNoiseModActive = false;
    bool hasGlobalFxMod = false;
    std::array<float, 7> smoothFxMod {};
    std::array<float, 7> fxModAccum {};
    int fxActiveVoices = 0;
    bool anyCrossModConfigured = false;
    std::array<PersistentOscControl, 3> oscControlCache {};
    unsigned fastControlMask = 0;
    unsigned macroFastControlMask = 0;
    std::array<FilterTopology, 2> filterTopologies;
    size_t filterBank = 0;
    int filterFadeRemaining = 0, filterFadeLength = 220;
    std::array<std::array<WarpModes, 2>, 3> warpModes {};
    std::array<std::array<WarpModes, 2>, 3> crossModes {}, crossSources {};
    std::array<size_t, 3> warpBank {};
    std::array<int, 3> warpFadeRemaining {};
    int warpFadeLength = 220;
    float warpDcPole = 0.9985763f, warpDcFadeStep = 1.0f / 220.0f;
    float smoothing = 0.001f, ampAttack = 0.01f, ampDecay = 0.001f, filterAttack = 0.01f, filterDecay = 0.001f;
    std::array<float, 2> extraAttack {}, extraDecay {};
    std::array<EnvelopeRates, 4> envelopeRates;
    std::array<Voice, voiceCount> voices;
    std::array<MonoNote, 16 * 128> monoNotes;
    int monoSelected = -1;
    uint64_t monoOrder = 0;
    double lastMonoPitch = 69.0;
    bool hasMonoPitch = false;
    std::array<StereoSignal, 16> modeTails {};
    int modeTailRemaining = 0;
    std::array<bool, 16> sustained {};
    std::array<float, 16> pitchbend {}, smoothBend {}, modwheel {}, smoothWheel {};
    std::array<double, lfoCount> lfoPhase {};
    std::array<double, lfoCount> sampleLfoPhase {}, sampleLfoIncrement {};
    std::array<float, lfoCount> lastLfoReadPosition {};
    std::array<uint32_t, lfoCount> lfoCycle {};
    std::array<float, lfoCount> heldRandom {};
    std::array<std::atomic<float>, lfoCount> publishedLfoPhase {};
    std::array<ChaosLfoState, lfoCount> chaosLfos;
    std::array<std::array<float, 3>, lfoCount> lastLfoChaosPoint {};
    struct PublishedChaosPoint
    {
        // All accesses are sequentially consistent, so equal even generations
        // bracket exactly one complete point in the global atomic order.
        // Only the UI reader retries; the audio writer has fixed bounded work.
        std::atomic<uint32_t> generation { 0 };
        std::array<std::atomic<float>, 3> coordinates {};
        std::atomic<int> shape { 0 }, mode { 0 };
        PublishedChaosPoint() noexcept
        { for (auto& coordinate : coordinates) coordinate.store (0.0f, std::memory_order_relaxed); }
        void publish (const std::array<float, 3>& point, int effectiveShape, int playMode) noexcept
        {
            generation.fetch_add (1);
            for (size_t axis = 0; axis < 3; ++axis) coordinates[axis].store (point[axis]);
            shape.store (effectiveShape);
            mode.store (playMode);
            generation.fetch_add (1);
        }
        std::array<float, 3> read (int expectedShape, int expectedMode) const noexcept
        {
            for (;;)
            {
                const auto before = generation.load();
                if ((before & 1u) != 0) continue;
                const std::array<float, 3> point { coordinates[0].load(), coordinates[1].load(), coordinates[2].load() };
                const int actualShape = shape.load(), actualMode = mode.load();
                if (generation.load() == before)
                    return (expectedShape >= 0 && expectedShape != actualShape)
                        || (expectedMode >= 0 && expectedMode != actualMode) ? std::array<float, 3> {} : point;
            }
        }
    };
    std::array<PublishedChaosPoint, lfoCount> publishedLfoChaos;
    struct PublishedMacros
    {
        // As with Chaos snapshots, all participating accesses are seq_cst.
        // The single audio writer never waits; UI retries a torn generation.
        std::atomic<std::uint64_t> generation { 0 }, voiceId { 0 };
        std::array<std::atomic<float>, macroCount> values {};
        std::atomic<bool> active { false };
        void publish (const std::array<float, macroCount>& next, bool hasVoice, std::uint64_t id) noexcept
        {
            generation.fetch_add (1);
            for (size_t i = 0; i < macroCount; ++i) values[i].store (next[i]);
            active.store (hasVoice);
            voiceId.store (id);
            generation.fetch_add (1);
        }
        MacroModulationSnapshot read() const noexcept
        {
            for (;;)
            {
                const auto before = generation.load();
                if ((before & 1u) != 0) continue;
                MacroModulationSnapshot result;
                for (size_t i = 0; i < macroCount; ++i) result.values[i] = values[i].load();
                result.hasActiveVoice = active.load();
                result.voiceId = voiceId.load();
                if (generation.load() == before) return result;
            }
        }
    } publishedMacros;
    double transportBpm = 120.0, transportPpq = 0.0;
    double renderPpq = 0.0; // Fractional beat loses tiny sample deltas at huge PPQ.
    bool transportPlaying = false, transportHasPpq = false;
    bool offlineRendering = false;

    // The render tier applies when the host bounces offline and the program
    // asked for a separate one; a negative render tier follows the live one.
    int effectiveQualityTier() const noexcept
    {
        if (offlineRendering && target.renderQualityTier >= 0)
            return juce::jlimit (0, static_cast<int> (qualityTierCount) - 1, target.renderQualityTier);
        return juce::jlimit (0, static_cast<int> (qualityTierCount) - 1, target.qualityTier);
    }

    // Samples between control updates. Sixteen samples at 48 kHz is the
    // reference the pre-0.27.0 engine ran, so a Normal program at 48 kHz still
    // renders the exact same samples; Draft halves that control rate and High
    // doubles it. The interval is scaled by the sample rate because it is a
    // time window, not a sample count: left as a fixed count, a 96 kHz session
    // would sweep the filter, the pan and the pitch twice as fast as a 48 kHz
    // one and the same patch would not sound the same.
    int controlInterval() const noexcept
    {
        int base = 16;

        switch (effectiveQualityTier())
        {
            case qualityDraft: base = 32; break;
            case qualityHigh: base = 8; break;
            default: break;
        }

        if (! target.sampleRateInvariance)
            return base;

        return juce::jmax (1, static_cast<int> (std::lround (static_cast<double> (base) * sampleRate / 48000.0)));
    }

    bool draftTables() const noexcept { return effectiveQualityTier() == qualityDraft; }

    // Crossfades (sample-oscillator mode changes, retrigger tails, mono mode
    // tails, granular attack) were counted in samples since the first release.
    // Sixty-four samples is 1.33 ms at 48 kHz but only 0.67 ms at 96 kHz, so
    // the same patch clicks differently per sample rate. Scale the window by
    // the rate instead; 48 kHz gives exactly sixty-four, so old renders keep
    // their samples.
    int fadeLength() const noexcept
    {
        if (! target.sampleRateInvariance)
            return 64;

        return juce::jmax (1, static_cast<int> (std::lround (64.0 * sampleRate / 48000.0)));
    }

    // High oversamples the Drive stage four times; every other tier runs the
    // plain per-sample saturation the pre-0.27.0 engine ran.
    int driveOversamplingFactor() const noexcept
    {
        return effectiveQualityTier() == qualityHigh ? 4 : 1;
    }

    void applyQualityToChains()
    {
        const auto factor = driveOversamplingFactor();
        for (auto& chain : chains) chain.configureDriveOversampling (maxBlock, factor);
    }
    uint64_t ageCounter = 0;
    uint32_t rng = 0x51f15e5u;
    std::shared_ptr<const Wavetable> factory;
    std::array<std::shared_ptr<const Wavetable>, 3> userTables, activeTables;
    std::array<std::shared_ptr<const SampleData>, 3> userSamples, activeSamples;
    std::array<std::shared_ptr<const SampleMap>, 3> userMaps, activeMaps;
    std::array<std::shared_ptr<const SpectralFrameCache>, 3> userSpectra, activeSpectra;
    std::mutex tableWriterMutex;
    // A writer retains replaced tables while the audio thread still reads them.
    // Their potentially large allocations are reclaimed by a later writer, not render().
    std::vector<std::shared_ptr<const Wavetable>> retiredTables;
    std::vector<std::shared_ptr<const SampleData>> retiredSamples;
    std::vector<std::shared_ptr<const SampleMap>> retiredMaps;
    std::vector<std::shared_ptr<const SpectralFrameCache>> retiredSpectra;
    juce::AudioBuffer<float> scratch, controlScratch;
    // Two racks: the applied order runs on one while the previous order fades
    // out on the other after a layout edit. Steady state only touches the first.
    std::array<FxChain, 2> chains;
    std::array<int, fxSlotCount> appliedOrder { fxDrive, fxChorus, fxDelay, fxReverb, fxNone, fxNone, fxNone, fxNone };
    std::array<int, fxSlotCount> previousOrder { fxDrive, fxChorus, fxDelay, fxReverb, fxNone, fxNone, fxNone, fxNone };
    int activeChain = 0;
    int previousChain = 1;
    int fxFadeRemaining = 0;
    int fxFadeLength = 0;
    juce::AudioBuffer<float> fxCrossfade;
    // The part of the three buses that bypasses the rack, and the part it takes.
    // A program that leaves every send at 1.0 puts the whole signal in busWet and
    // leaves busDry at zero, so the sum is exactly what the single path produced.
    juce::AudioBuffer<float> busDry, busWet;
    float driveGainValue = 1.0f, driveCompensationValue = 1.0f;
};

SynthEngine::SynthEngine() : impl (std::make_unique<Impl>()) {}
SynthEngine::~SynthEngine() = default;
void SynthEngine::prepare (double sampleRate, int maxBlock) { impl->prepare (sampleRate, maxBlock); }
void SynthEngine::reset() { impl->reset(); }

void SynthEngine::setSettings (const SynthSettings& settings)
{
    const int previousVoiceMode = impl->target.voiceMode;
    const auto previousOsc = impl->target.osc;
    const auto previousShapes = impl->target.lfoShape, previousModes = impl->target.lfoMode;
    const auto previousRoutes = impl->target.routes;
    const int previousQuality = impl->target.qualityTier;
    const int previousRenderQuality = impl->target.renderQualityTier;
    impl->target = sanitise (settings);
    impl->preserveMacroRoutePermutation (previousRoutes);
    for (size_t o = 0; o < 3; ++o)
        if (previousOsc[o].mode != impl->target.osc[o].mode
            || (previousOsc[o].level == 0.0f && impl->target.osc[o].level > 0.0f))
            for (auto& voice : impl->voices) voice.controlCounter = 0;
    for (size_t i = 0; i < lfoCount; ++i)
        if ((previousShapes[i] != impl->target.lfoShape[i] || previousModes[i] != impl->target.lfoMode[i])
            && (isChaosLfoShape (previousShapes[i]) || isChaosLfoShape (impl->target.lfoShape[i])))
        {
            impl->chaosLfos[i].reset (impl->target.lfoShape[i], static_cast<int> (i));
            // No actual read exists in this new algorithm/mode epoch yet.
            // In particular, an idle Trigger must not publish the old model.
            impl->lastLfoChaosPoint[i] = {};
            impl->publishedLfoChaos[i].publish ({}, impl->target.lfoShape[i], impl->target.lfoMode[i]);
            for (auto& voice : impl->voices)
            {
                voice.chaosLfos[i].reset (impl->target.lfoShape[i], static_cast<int> (i));
                voice.lfoChaosReadPoint[i] = {};
            }
        }
    impl->prepareModulationRoutes();
    if (previousQuality != impl->target.qualityTier || previousRenderQuality != impl->target.renderQualityTier)
        impl->applyQualityToChains();
    if (previousVoiceMode != impl->target.voiceMode) impl->changeVoiceMode();
    if (impl->firstSettingsAfterPrepare)
    {
        impl->smooth = impl->target;
        impl->snapFilterTopology();
        impl->snapWarpModes();
        impl->firstSettingsAfterPrepare = false;
    }
    impl->updateEnvelopeRates();
    if (std::none_of (impl->voices.begin(), impl->voices.end(), [] (const auto& voice) { return voice.active; }))
        impl->publishMacroSnapshot();
}

int SynthEngine::getControlInterval() const noexcept { return impl->controlInterval(); }
int SynthEngine::getFadeLength() const noexcept { return impl->fadeLength(); }

void SynthEngine::setOfflineRendering (bool offline)
{
    if (impl->offlineRendering == offline) return;
    impl->offlineRendering = offline;
    impl->applyQualityToChains();
}

void SynthEngine::setTransport (double bpm, double ppq, bool playing, bool hasPpq)
{
    impl->transportBpm = std::isfinite (bpm) ? juce::jlimit (1.0, 960.0, bpm) : 120.0;
    // Processor supplies transport after settings. Resolve this block's tempo
    // here; PPQ seeks and play/stop never retrigger a note envelope.
    impl->updateEnvelopeModels();
    impl->transportHasPpq = hasPpq && std::isfinite (ppq) && std::abs (ppq) <= 1.0e12;
    impl->transportPpq = impl->transportHasPpq ? ppq : 0.0;
    impl->transportPlaying = playing;
}

float SynthEngine::getLfoPhase (int zeroBased) const
{
    if (zeroBased < 0 || zeroBased >= static_cast<int> (lfoCount)) return 0.0f;
    return impl->publishedLfoPhase[static_cast<size_t> (zeroBased)].load (std::memory_order_relaxed);
}

std::array<float, 3> SynthEngine::getLfoChaosPoint (int zeroBased, int expectedShape, int expectedMode) const noexcept
{
    if (zeroBased < 0 || zeroBased >= static_cast<int> (lfoCount)) return {};
    return impl->publishedLfoChaos[static_cast<size_t> (zeroBased)].read (expectedShape, expectedMode);
}

MacroModulationSnapshot SynthEngine::getMacroModulationSnapshot() const noexcept
{
    return impl->publishedMacros.read();
}

void SynthEngine::render (juce::AudioBuffer<float>& output, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    output.clear();
    if (! impl->prepared || output.getNumChannels() == 0) return;
    if (impl->transportPlaying && impl->transportHasPpq)
        impl->renderPpq = impl->transportPpq - std::floor (impl->transportPpq);
    impl->prepareLfoDependencies();
    impl->alignLfosToTransport();
    for (size_t o = 0; o < 3; ++o)
    {
        auto table = std::atomic_load (&impl->userTables[o]);
        auto next = table != nullptr ? std::move (table) : impl->factory;
        if (impl->activeTables[o] != next)
        {
            impl->activeTables[o] = std::move (next);
            for (auto& v : impl->voices) v.controlCounter = 0;
        }
        auto sample = std::atomic_load (&impl->userSamples[o]);
        if (impl->activeSamples[o] != sample)
        {
            impl->activeSamples[o] = std::move (sample);
            for (auto& v : impl->voices)
            {
                v.sampleOsc[o].mode = -1;
                v.controlCounter = 0;
            }
        }
        auto map = std::atomic_load (&impl->userMaps[o]);
        if (impl->activeMaps[o] != map)
        {
            impl->activeMaps[o] = std::move (map);
            for (auto& v : impl->voices)
            {
                v.sampleOsc[o].mode = -1;
                v.controlCounter = 0;
            }
        }
        auto spectrum = std::atomic_load (&impl->userSpectra[o]);
        if (impl->activeSpectra[o] != spectrum)
        {
            impl->activeSpectra[o] = std::move (spectrum);
            for (auto& v : impl->voices)
            {
                // A new analysis restarts the scan head on the next sample: the
                // overlap ring still holds the old file's tail, and flushing it
                // is the only way the new file begins at its own first frame.
                v.spectralOsc[o].reset();
                v.spectralHead[o] = 0.0;
                v.controlCounter = 0;
            }
        }
    }
    impl->updateFxParameters();
    const int totalSamples = output.getNumSamples();
    int cursor = 0;
    for (const auto metadata : midi)
    {
        const int position = juce::jlimit (cursor, totalSamples, metadata.samplePosition);
        impl->renderRange (output, cursor, position - cursor, totalSamples);
        impl->midi (metadata.data, metadata.numBytes);
        cursor = position;
    }
    impl->renderRange (output, cursor, totalSamples - cursor, totalSamples);
    impl->publishLfoPhases();
    impl->publishMacroSnapshot();
}

void SynthEngine::setUserWavetable (int oscillator, std::shared_ptr<const Wavetable> table)
{
    if (oscillator < 0 || oscillator >= 3) return;
    if (table != nullptr)
    {
        if (table->frameLength < 32 || table->frameLength > 8192 || table->frameCount < 1
            || table->frameCount > 128 || table->levels < 1 || table->levels > 14)
            return;
        const auto expected = static_cast<size_t> (table->frameLength + 1)
                            * static_cast<size_t> (table->frameCount) * static_cast<size_t> (table->levels);
        if (table->samples.size() < expected) return;
    }
    const std::lock_guard<std::mutex> lock (impl->tableWriterMutex);
    impl->retiredTables.erase (std::remove_if (impl->retiredTables.begin(), impl->retiredTables.end(),
        [] (const auto& previous) { return previous.use_count() == 1; }), impl->retiredTables.end());
    auto previous = std::atomic_exchange (&impl->userTables[static_cast<size_t> (oscillator)], std::move (table));
    if (previous != nullptr) impl->retiredTables.push_back (std::move (previous));
}

float SynthEngine::getWavetableSample (int oscillator, float phase, float position) const
{
    if (oscillator < 0 || oscillator >= 3 || ! std::isfinite (phase)) return 0.0f;
    auto table = std::atomic_load (&impl->userTables[static_cast<size_t> (oscillator)]);
    if (table == nullptr) table = impl->factory;
    phase -= std::floor (phase);
    return readTable (*table, phase, finiteClamp (position, 0.0f, 1.0f), 0);
}

float SynthEngine::getWarpedWavetableSample (int oscillator, float phase, float position,
                                            const std::array<int, 2>& modes,
                                            const std::array<float, 2>& amounts) const
{
    if (oscillator < 0 || oscillator >= 3 || ! std::isfinite (phase)) return 0.0f;
    auto table = std::atomic_load (&impl->userTables[static_cast<size_t> (oscillator)]);
    if (table == nullptr) table = impl->factory;
    WarpModes safeModes;
    WarpAmounts safeAmounts;
    for (size_t slot = 0; slot < 2; ++slot)
    {
        safeModes[slot] = juce::jlimit (0, 6, modes[slot]);
        safeAmounts[slot] = finiteClamp (amounts[slot], 0.0f, 1.0f);
    }
    phase -= std::floor (phase);
    return readWarpedTable (*table, phase, finiteClamp (position, 0.0f, 1.0f), 0.0f, safeModes, safeAmounts);
}

void SynthEngine::setUserSample (int oscillator, std::shared_ptr<const SampleData> sample)
{
    if (oscillator < 0 || oscillator >= 3) return;
    if (sample != nullptr && (! std::isfinite (sample->sampleRate) || sample->sampleRate < 1000.0
        || sample->sampleRate > 384000.0 || sample->audio.getNumChannels() < 1
        || sample->audio.getNumChannels() > 2 || sample->audio.getNumSamples() < 2)) return;
    const std::lock_guard<std::mutex> lock (impl->tableWriterMutex);
    impl->retiredSamples.erase (std::remove_if (impl->retiredSamples.begin(), impl->retiredSamples.end(),
        [] (const auto& previous) { return previous.use_count() == 1; }), impl->retiredSamples.end());
    auto previous = std::atomic_exchange (&impl->userSamples[static_cast<size_t> (oscillator)], std::move (sample));
    if (previous != nullptr) impl->retiredSamples.push_back (std::move (previous));
}

void SynthEngine::setUserSampleMap (int oscillator, std::shared_ptr<const SampleMap> map)
{
    if (oscillator < 0 || oscillator >= 3) return;
    if (map != nullptr)
    {
        // Reject a map the audio thread could not read safely rather than
        // publishing a half-valid one. The caller keeps its previous map.
        for (const auto& zone : map->zones)
            if (zone.sample == nullptr || zone.lowKey > zone.highKey || zone.lowVelocity > zone.highVelocity
                || zone.keyCenter < 0 || zone.keyCenter > 127 || ! std::isfinite (zone.gain)
                || ! std::isfinite (zone.pan) || ! std::isfinite (zone.tuneSemitones))
                return;
    }
    const std::lock_guard<std::mutex> lock (impl->tableWriterMutex);
    auto previous = std::atomic_exchange (&impl->userMaps[static_cast<size_t> (oscillator)], std::move (map));
    if (previous != nullptr) impl->retiredMaps.push_back (std::move (previous));
}

std::shared_ptr<const SampleMap> SynthEngine::getSampleMap (int oscillator) const
{
    if (oscillator < 0 || oscillator >= 3) return nullptr;
    return std::atomic_load (&impl->userMaps[static_cast<size_t> (oscillator)]);
}

void SynthEngine::setUserSpectrum (int oscillator, std::shared_ptr<const SpectralFrameCache> cache)
{
    if (oscillator < 0 || oscillator >= 3) return;
    if (cache != nullptr)
    {
        // Reject an analysis the audio thread could not read safely rather than
        // publishing a half-valid one. The caller keeps its previous cache.
        const auto expectedBins = static_cast<std::size_t> (cache->frameCount)
                                * static_cast<std::size_t> (cache->binCount);
        if (cache->fftSize != spectralFftSize || cache->hopSize != spectralHopSize
            || cache->binCount != spectralBinCount || cache->frameCount < 1
            || cache->frameCount > spectralMaximumFrames
            || cache->magnitude.size() != expectedBins || cache->phase.size() != expectedBins
            || ! std::isfinite (cache->sampleRate) || cache->sampleRate < 8000.0
            || cache->sampleRate > 192000.0)
            return;
    }
    const std::lock_guard<std::mutex> lock (impl->tableWriterMutex);
    impl->retiredSpectra.erase (std::remove_if (impl->retiredSpectra.begin(), impl->retiredSpectra.end(),
        [] (const auto& previous) { return previous.use_count() == 1; }), impl->retiredSpectra.end());
    auto previous = std::atomic_exchange (&impl->userSpectra[static_cast<size_t> (oscillator)], std::move (cache));
    if (previous != nullptr) impl->retiredSpectra.push_back (std::move (previous));
}

std::shared_ptr<const SpectralFrameCache> SynthEngine::getSpectrum (int oscillator) const
{
    if (oscillator < 0 || oscillator >= 3) return nullptr;
    return std::atomic_load (&impl->userSpectra[static_cast<size_t> (oscillator)]);
}

float SynthEngine::getSamplePreview (int oscillator, float normalizedPosition) const
{
    if (oscillator < 0 || oscillator >= 3) return 0.0f;
    const auto position = finiteClamp (normalizedPosition, 0.0f, 1.0f);
    if (const auto map = std::atomic_load (&impl->userMaps[static_cast<size_t> (oscillator)]))
    {
        // Preview the sample the instrument would actually play: the first zone
        // that is both audible and holds audio, so a muted first layer does not
        // flatten the waveform display. A map whose every zone is muted still
        // previews its first zone rather than showing nothing at all.
        const SampleZone* chosen = nullptr;
        for (const auto& zone : map->zones)
        {
            if (zone.sample == nullptr || zone.sample->audio.getNumSamples() <= 1) continue;
            if (chosen == nullptr) chosen = &zone;
            if (zone.gain > 0.001f) { chosen = &zone; break; }
        }
        if (chosen == nullptr) return 0.0f;
        float left = 0.0f, right = 0.0f;
        readAudio (*chosen->sample, static_cast<double> (position)
                   * static_cast<double> (chosen->sample->audio.getNumSamples() - 1), left, right);
        return left * chosen->gain;
    }
    const auto sample = std::atomic_load (&impl->userSamples[static_cast<size_t> (oscillator)]);
    if (sample == nullptr) return 0.0f;
    float left = 0.0f, right = 0.0f;
    readAudio (*sample, static_cast<double> (position)
                       * static_cast<double> (sample->audio.getNumSamples() - 1), left, right);
    return left;
}

std::shared_ptr<const SampleData> SynthEngine::makeSample (const juce::AudioBuffer<float>& audio, double sampleRate)
{
    if (! std::isfinite (sampleRate) || sampleRate < 1000.0 || sampleRate > 384000.0
        || audio.getNumSamples() < 2 || audio.getNumChannels() < 1
        || static_cast<double> (audio.getNumSamples()) > sampleRate * 20.0) return {};
    auto sample = std::make_shared<SampleData>();
    sample->sampleRate = sampleRate;
    sample->audio.setSize (juce::jmin (2, audio.getNumChannels()), audio.getNumSamples());
    for (int channel = 0; channel < sample->audio.getNumChannels(); ++channel)
    {
        const auto* source = audio.getReadPointer (channel);
        auto* destination = sample->audio.getWritePointer (channel);
        for (int i = 0; i < audio.getNumSamples(); ++i)
            destination[i] = finiteClamp (source[i], -8.0f, 8.0f);
    }
    return sample;
}

juce::AudioBuffer<float> SynthEngine::copyWavetableAudio (int oscillator) const
{
    if (oscillator < 0 || oscillator >= 3) return {};
    auto table = std::atomic_load (&impl->userTables[static_cast<size_t> (oscillator)]);
    if (table == nullptr) table = impl->factory;
    constexpr int canonicalLength = 2048;
    juce::AudioBuffer<float> result (1, table->frameCount * canonicalLength);
    auto* destination = result.getWritePointer (0);
    for (int frame = 0; frame < table->frameCount; ++frame)
    {
        const auto* source = table->samples.data() + static_cast<size_t> (frame * table->levels)
                                                   * static_cast<size_t> (table->frameLength + 1);
        for (int i = 0; i < canonicalLength; ++i)
        {
            const double position = static_cast<double> (i) * table->frameLength / canonicalLength;
            const int a = static_cast<int> (position);
            const float fraction = static_cast<float> (position - a);
            destination[frame * canonicalLength + i] = source[a] + fraction * (source[a + 1] - source[a]);
        }
    }
    return result;
}

std::shared_ptr<const Wavetable> SynthEngine::makeWavetable (const juce::AudioBuffer<float>& audio, int frameLength, bool normalise)
{
    if (audio.getNumSamples() < 2 || audio.getNumChannels() < 1) return {};
    frameLength = juce::jlimit (32, 8192, juce::nextPowerOfTwo (juce::jlimit (32, 8192, frameLength)));
    const int frames = juce::jlimit (1, 128, audio.getNumSamples() / frameLength);
    const int order = static_cast<int> (std::log2 (frameLength));
    auto table = std::make_shared<Wavetable>();
    table->frameLength = frameLength;
    table->frameCount = frames;
    table->levels = order;
    table->samples.resize (static_cast<size_t> (frames) * static_cast<size_t> (order) * static_cast<size_t> (frameLength + 1));
    juce::dsp::FFT fft (order);
    std::vector<std::complex<float>> input (static_cast<size_t> (frameLength));
    std::vector<std::complex<float>> spectrum (input.size()), filtered (input.size()), result (input.size());
    for (int frame = 0; frame < frames; ++frame)
    {
        float mean = 0.0f, peak = 0.0f;
        for (int i = 0; i < frameLength; ++i)
        {
            const float source = audio.getNumSamples() < frameLength
                ? static_cast<float> (i) * static_cast<float> (audio.getNumSamples()) / static_cast<float> (frameLength)
                : static_cast<float> (frame * frameLength + i);
            const int a = juce::jmin (audio.getNumSamples() - 1, static_cast<int> (source));
            const int b = juce::jmin (audio.getNumSamples() - 1, a + 1);
            float sample = 0.0f;
            for (int channel = 0; channel < audio.getNumChannels(); ++channel)
            {
                const auto* data = audio.getReadPointer (channel);
                const float maximum = normalise ? 32.0f : 128.0f;
                const float va = finiteClamp (data[a], -maximum, maximum);
                const float vb = finiteClamp (data[b], -maximum, maximum);
                sample += va + (source - static_cast<float> (a)) * (vb - va);
            }
            sample /= static_cast<float> (audio.getNumChannels());
            input[static_cast<size_t> (i)] = { sample, 0.0f };
            mean += sample;
        }
        mean /= static_cast<float> (frameLength);
        for (auto& sample : input)
        {
            sample.real (sample.real() - mean);
            peak = juce::jmax (peak, std::abs (sample.real()));
        }
        if (! normalise && peak > 128.0f) return {};
        const float normalisation = normalise ? (peak > 0.00001f ? 0.95f / peak : 0.0f) : 1.0f;
        for (auto& sample : input) sample *= normalisation;
        fft.perform (input.data(), spectrum.data(), false);
        for (int level = 0; level < order; ++level)
        {
            const int harmonics = juce::jmax (1, (frameLength / 2 - 1) >> level);
            filtered = spectrum;
            filtered[0] = {};
            for (int bin = harmonics + 1; bin < frameLength - harmonics; ++bin)
                filtered[static_cast<size_t> (bin)] = {};
            fft.perform (filtered.data(), result.data(), true);
            auto* destination = table->samples.data()
                + static_cast<size_t> (frame * order + level) * static_cast<size_t> (frameLength + 1);
            for (int i = 0; i < frameLength; ++i)
            {
                const float value = result[static_cast<size_t> (i)].real();
                if (! normalise && level == 0 && (! std::isfinite (value) || std::abs (value) > 128.0f)) return {};
                destination[i] = value;
            }
            destination[frameLength] = destination[0];
        }
    }
    return table;
}
}
