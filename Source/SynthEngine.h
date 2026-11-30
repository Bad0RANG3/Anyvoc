#pragma once

#include <JuceHeader.h>
#include "ModulationRoute.h"
#include "MpeExpression.h"
#include "EnvelopeModel.h"
#include "LfoModel.h"
#include "SampleData.h"
#include "SpectralAnalysis.h"
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace anyvoc
{
// Rack slot identities. The numeric values are the saved form, so a new effect
// must be appended here and never inserted, or every stored order shifts.
enum FxType
{
    fxNone = -1,
    fxDrive = 0,
    fxChorus,
    fxDelay,
    fxReverb,
    fxEq,
    fxCompressor,
    fxPhaser,
    fxTypeCount
};

inline constexpr int fxSlotCount = 8;

struct OscSettings
{
    float position = 0.0f, level = 0.6f, semitone = 0.0f, fine = 0.0f;
    float detune = 12.0f, pan = 0.0f;
    // Wavetable start phase. Randomness adds a forward [0, phaseRandom] turn.
    float phase = 0.0f, phaseRandom = 0.0f;
    bool randomUnison = true; // Other unison voices use a full random turn when enabled.
    int unison = 1;
    // 4: spectral (phase-vocoder resynthesis of an analysed sample). Mode 4 is
    // carried by its own parameter rather than by widening the wavetable /
    // sample / granular choice, so every saved automation lane keeps its old
    // normalised value; see PluginProcessor's oscMultisample / oscSpectral.
    int mode = 0; // 0: wavetable, 1: sample, 2: granular, 3: multisample map, 4: spectral
    int rootNote = 60;
    bool sampleLoop = false, sampleReverse = false;
    float grainSize = 0.08f, grainDensity = 16.0f, grainSpray = 0.1f;
    // Spectral scan head: the Position knob (plus its existing modulation
    // destination) drives 0..1 over the analysed file, in the same units as
    // wavetable position, so no extra destination is needed. Speed is analysis
    // frames per synthesis frame: 1 restores the source rate, 0 freezes, 2
    // doubles. It is double because the head accumulates over a whole note and
    // a float head loses a sample of alignment after a few seconds of scanning.
    // Pitch stays on semitone/fine: a phase vocoder shifts the partial grid
    // without changing duration, which is already what those two knobs mean.
    double spectralSpeed = 1.0;
    // Independent of that pitch: shifting a resynthesised partial grid and
    // warping its spectral envelope are different musical operations.
    double spectralFormant = 0.0; // semitones of envelope warp, -24..24
    double spectralTilt = 0.0;    // -1 darkens, +1 brightens
    // Traditional keeps every released 0.19..0.22 render byte-identical: it is
    // linear interpolation in wavetable phase and in sample position. High
    // quality swaps in a four-point Catmull-Rom kernel for the same two reads,
    // which is where detune, transposition and Warp aliasing actually come
    // from. Off by default, so old projects and the frozen demos do not move.
    bool highQuality = false;
    // Wavetable-only slots: Off, Bend+, Bend-, Pulse Width, Sync, Mirror, Fold.
    std::array<int, 2> warpMode {};
    std::array<float, 2> warpAmount {};
    // Cross replaces the classic mode in its slot: Classic, FM, PM, AM, RM.
    // Sources A/B/C/Sub/Noise are per-voice mono taps from the preceding sample,
    // before level, pan and filters. Amount shares the existing Warp control.
    std::array<int, 2> crossMode {}, crossSource {};
};

inline constexpr std::array<float, 33> defaultLfoPoints {
    0.0f, 0.19509032f, 0.38268343f, 0.55557023f, 0.70710678f, 0.83146961f,
    0.92387953f, 0.98078528f, 1.0f, 0.98078528f, 0.92387953f, 0.83146961f,
    0.70710678f, 0.55557023f, 0.38268343f, 0.19509032f, 0.0f, -0.19509032f,
    -0.38268343f, -0.55557023f, -0.70710678f, -0.83146961f, -0.92387953f,
    -0.98078528f, -1.0f, -0.98078528f, -0.92387953f, -0.83146961f,
    -0.70710678f, -0.55557023f, -0.38268343f, -0.19509032f, 0.0f
};

// Stage 5 filter models. The first entry is the pre-0.27.0 state variable
// filter, kept character for character so an untouched program renders the
// exact samples it did before the models existed. New models may only be
// appended: the numbers are the saved and automated form.
enum FilterModel
{
    filterModelSvf = 0, filterModelLadder, filterModelNotch, filterModelPeak,
    filterModelAllpass, filterModelFormant, filterModelComb, filterModelCount
};

// Stage 5 quality tiers. Normal is the pre-0.27.0 rendering, sample for sample:
// it is the value every saved program carries, so an untouched project still
// renders exactly what it did before the tiers existed. Draft spends less on
// the control schedule and the table read; High oversamples the nonlinear
// transfer functions four times per sample and doubles the control rate.
enum QualityTier
{
    qualityDraft = 0, qualityNormal, qualityHigh, qualityTierCount
};

struct SynthSettings
{
    std::array<OscSettings, 3> osc;
    int voiceMode = 0; // Poly, mono retrigger, mono legato; last-note priority in mono modes.
    float glideTime = 0.0f; // Seconds, linear in semitones; ignored in Poly.
    bool glideAlways = false; // Otherwise glide only between overlapping held/sustained notes.
    float sub = 0.15f, noise = 0.0f, cutoff = 12000.0f, resonance = 0.15f;
    float filterEnv = 0.0f, drive = 0.0f, master = 0.65f;
    int filterType = 0;
    bool filterEnabled = true, filter2Enabled = false;
    float filter2Cutoff = 12000.0f, filter2Resonance = 0.15f, filter2Env = 0.0f;
    int filter2Type = 0, filterRouting = 0; // A > B, B > A, parallel
    // Stage 5 models. Model 0 is the pre-0.27.0 state variable filter, so a
    // saved program that never touched these two keeps its exact rendering.
    int filterModel = 0, filter2Model = 0;
    int filterSlope = 0, filter2Slope = 0; // 12 dB or cascaded 24 dB
    float filterBalance = 0.5f, filterKeyTrack = 0.0f, filter2KeyTrack = 0.0f; // Tracking 0..1, MIDI 60 reference
    // Oscillator A/B/C, sub, noise: Both, A only, B only, bypass.
    std::array<int, 5> filterRoutes {};
    EnvelopeSettings amp, filter;
    std::array<EnvelopeSettings, 2> extraEnvelopes {}; // Env3/Env4; Amp determines voice lifetime.
    std::array<float, lfoCount> lfoRate { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
    std::array<int, lfoCount> lfoShape {}; // Sine/Triangle/Saw/Square/Random/Custom/Lorenz/Rossler.
    std::array<bool, lfoCount> lfoSync {};
    std::array<int, lfoCount> lfoDivision { 4, 4, 4, 4, 4, 4, 4, 4, 4, 4 };
    std::array<int, lfoCount> lfoMode {}; // Free/global, per-note trigger, per-note one-shot
    std::array<int, lfoCount> lfoInterpolation {}; // Linear or step
    std::array<float, lfoCount> lfoPhaseOffset {};
    std::array<int, lfoCount> lfoDirection {}; // Forward, reverse, ping-pong (one full round trip).
    std::array<bool, lfoCount> lfoFollowSwing {}, lfoAudioRateEnabled {};
    std::array<float, lfoCount> lfoAudioRateHz { 100, 100, 100, 100, 100, 100, 100, 100, 100, 100 };
    float swingAmount = 0.0f;
    int swingDivision = 0; // Eighth-note pairs or sixteenth-note pairs.
    std::array<std::array<float, 33>, lfoCount> lfoPoints = []
    {
        std::array<std::array<float, 33>, lfoCount> points {};
        for (auto& waveform : points) waveform = defaultLfoPoints;
        return points;
    }();
    std::array<float, macroCount> macros {};
    std::array<ModRoute, modulationRouteCount> routes {};
    float chorus = 0.0f, delayMix = 0.0f, delayTime = 0.3f, delayFeedback = 0.3f;
    float reverb = 0.0f, reverbSize = 0.5f;
    // The rack order, slot by slot. Each entry is an FxType or fxNone for an
    // empty slot; a type may appear at most once. The default is the fixed
    // chain that every release up to 0.24.0 hard-coded, so an old project that
    // never touched the rack renders byte-identically: read the comment on
    // Impl::legacyDriveInVoice for why Drive is the one slot that cannot move
    // into the bus without changing the sum.
    std::array<int, fxSlotCount> fxSlots { fxDrive, fxChorus, fxDelay, fxReverb,
                                           fxNone, fxNone, fxNone, fxNone };
    // Effect parameters that the rack exposes beyond the legacy four. Neutral
    // values reproduce "no effect", so adding them changes no stored render.
    std::array<float, 3> eqLow {}, eqMid {}, eqHigh {};      // dB, -18..18
    float eqMidFrequency = 1000.0f;                          // 200..6000 Hz
    float compressorThreshold = 0.0f;                        // dB, -48..0
    float compressorRatio = 4.0f;                            // 1..20
    float compressorAttack = 0.01f, compressorRelease = 0.15f; // seconds
    float compressorMakeup = 0.0f;                           // dB, 0..24
    float phaserRate = 0.4f;                                 // Hz
    float phaserDepth = 0.6f;                                // 0..1
    float phaserCentre = 700.0f;                             // Hz
    float phaserFeedback = 0.3f;                             // 0..0.9
    int phaserStages = 4;                                    // 2, 4, 6, 8
    // Bus routing. Every source sits on Main (0) until a program moves it, so a
    // project that never touches this layer renders the single-path signal it
    // always did. The order is oscillator A, B, C, Sub, Noise.
    std::array<int, 5> busRoute {};
    // Per bus: its output level, and how much of it goes through the rack rather
    // than straight to the output. The send is what makes the layer series or
    // parallel: 1 is fully serial through the rack, 0 is a fully dry path, and
    // the two always sum to the bus's own level.
    std::array<float, 3> busLevel { 1.0f, 1.0f, 1.0f };      // 0..2
    std::array<float, 3> busRackSend { 1.0f, 1.0f, 1.0f };   // 0..1
    // MPE. Disabled by default, and a disabled engine treats every channel as a
    // plain MIDI 1.0 channel: the member-channel expression path is never
    // entered, so a project that predates MPE renders byte-identically.
    bool mpeEnabled = false;
    MpeZones mpeZones;
    int mpeBendRange = mpeDefaultBendRange; // index into mpeBendRangeSemitones
    // Stage 5 quality. The realtime tier is what a live host hears; the render
    // tier is what an offline bounce uses. A negative render tier follows the
    // realtime one, which is the default and the pre-0.27.0 behaviour.
    int qualityTier = qualityNormal;
    int renderQualityTier = -1;
    // Every control update and crossfade the engine counts was frozen at
    // 48 kHz: sixteen samples between control updates, sixty-four for a
    // fade. Held as sample counts, a 96 kHz session sweeps the filter and
    // the pan twice as fast as a 48 kHz one, so the same patch does not
    // sound the same. Turned on, those windows follow the sample rate and
    // a patch keeps its timing everywhere. Left off, a render stays bit
    // identical to 0.20.4, which the frozen cache regression still checks.
    bool sampleRateInvariance = false;
};

/** Immutable after construction. Frames are periodic single-cycle waveforms;
    each mip level has successively fewer harmonics to reduce oscillator aliasing. */
struct Wavetable
{
    int frameLength = 2048;
    int frameCount = 0;
    int levels = 0;
    std::vector<float> samples;
};

/** One key/velocity zone of a Multisample oscillator. The sample is shared with
    the stereo Sample mode, so a mapping costs only the region metadata. */
struct SampleZone
{
    std::shared_ptr<const SampleData> sample;
    int lowKey = 0, highKey = 127;
    int lowVelocity = 0, highVelocity = 127;
    int keyCenter = 60;      // The key at which the file plays at its own rate.
    float tuneSemitones = 0.0f;
    float gain = 1.0f;       // Linear, from the region's volume in dB.
    float pan = 0.0f;        // -1..1, added to the oscillator pan.
    bool loop = false;
    std::int64_t loopStart = 0, loopEnd = 0;

    // Per-region amplifier envelope, from the SFZ ampeg_* opcodes. Only a region
    // that actually wrote at least one of them engages it: hasAmpEnvelope stays
    // false for every other instrument, so the gain path is skipped entirely and
    // old renders stay byte-identical.
    bool hasAmpEnvelope = false;
    float ampAttack = 0.0f, ampDecay = 0.0f, ampSustain = 1.0f, ampRelease = 0.0f;

    bool covers (int note, int velocity) const noexcept
    {
        return note >= lowKey && note <= highKey && velocity >= lowVelocity && velocity <= highVelocity;
    }
};

/** Immutable key/velocity map. Replaced as a whole off the audio thread; the
    audio thread only reads. An empty map means "Multisample mode is silent",
    never a fallback to another mode, so a broken import cannot silently play
    the wrong instrument.
*/
struct SampleMap
{
    juce::String name;
    std::vector<SampleZone> zones;

    // First matching zone wins, matching the SFZ layering convention used by
    // SfzParser. Linear over the (at most 512) zones, called once per note-on.
    const SampleZone* find (int note, int velocity) const noexcept
    {
        for (const auto& zone : zones)
            if (zone.covers (note, velocity))
                return &zone;
        return nullptr;
    }
};

struct MacroModulationSnapshot
{
    std::array<float, macroCount> values {};
    bool hasActiveVoice = false;
    std::uint64_t voiceId = 0; // Engine voice age; zero means no active, actually sampled voice.
};

class SynthEngine
{
public:
    SynthEngine();
    ~SynthEngine();
    SynthEngine (const SynthEngine&) = delete;
    SynthEngine& operator= (const SynthEngine&) = delete;

    void prepare (double sampleRate, int maxBlock);
    void reset();
    // Call on the audio thread, before render().
    void setSettings (const SynthSettings& settings);
    // Call each block on the audio thread. PPQ denotes the first sample of that block.
    void setTransport (double bpm, double ppq, bool playing, bool hasPpq);

    /** Tells the engine whether the host is bouncing offline. An offline render
        may use its own quality tier independently of the live one. */
    void setOfflineRendering (bool offline);

    /** Samples between control updates, and samples in a crossfade, after
        the live tier and the sample-rate invariance switch are applied.
        Exposed so validation can pin the timing window itself. */
    int getControlInterval() const noexcept;
    int getFadeLength() const noexcept;
    // UI-safe actual last read position, including offset/direction/swing and
    // preceding-sample phase modulation. Voice-specific modes show the newest voice.
    float getLfoPhase (int zeroBased) const;
    // Coherent UI snapshot of the last actual Chaos read, normalized to [-1,1].
    // Free shows the shared trajectory; Trigger/Envelope show the newest voice.
    // Optional expected shape/mode filter the same coherent snapshot. A UI
    // selection can precede its audio-block update; mismatches return zero.
    // Negative expectations are wildcards. Non-Chaos/invalid indices return
    // zero. UI-only: the reader may retry; the audio writer never waits.
    std::array<float, 3> getLfoChaosPoint (int zeroBased, int expectedShape = -1,
                                         int expectedMode = -1) const noexcept;
    // One coherent snapshot of the newest active voice which has actually
    // read source/AUX values, not its next-sample incoming sums. A new MIDI
    // voice at an empty/block-end boundary is skipped until its first sample.
    // No sampled active voice returns the smoothed base with voiceId zero.
    // UI-only: the reader may retry; the audio writer never waits or allocates.
    MacroModulationSnapshot getMacroModulationSnapshot() const noexcept;
    void render (juce::AudioBuffer<float>& output, juce::MidiBuffer& midi);

    // Construct/import tables off the audio thread. A null table restores the factory waves.
    void setUserWavetable (int oscillator, std::shared_ptr<const Wavetable> table);
    float getWavetableSample (int oscillator, float phase, float position) const;
    float getWarpedWavetableSample (int oscillator, float phase, float position,
                                   const std::array<int, 2>& modes,
                                   const std::array<float, 2>& amounts) const;
    juce::AudioBuffer<float> copyWavetableAudio (int oscillator) const; // Offline copy, 2048 samples per frame
    static std::shared_ptr<const Wavetable> makeWavetable (const juce::AudioBuffer<float>& audio,
                                                        int frameLength = 2048, bool normalise = true);
    void setUserSample (int oscillator, std::shared_ptr<const SampleData> sample);
    // Replace the whole key/velocity map. null clears it; the oscillator is then
    // silent in Multisample mode until a new map arrives.
    void setUserSampleMap (int oscillator, std::shared_ptr<const SampleMap> map);
    std::shared_ptr<const SampleMap> getSampleMap (int oscillator) const;
    // Replace the analysed spectrum that Spectral mode resynthesises. null makes
    // the oscillator silent in that mode. Analysing has to happen off the audio
    // thread, so the caller builds the cache with SpectralAnalyzer::analyse and
    // hands the finished, immutable result over here.
    void setUserSpectrum (int oscillator, std::shared_ptr<const SpectralFrameCache> cache);
    std::shared_ptr<const SpectralFrameCache> getSpectrum (int oscillator) const;
    float getSamplePreview (int oscillator, float normalizedPosition) const;
    static std::shared_ptr<const SampleData> makeSample (const juce::AudioBuffer<float>& audio,
                                                       double sampleRate);

private:
    class Impl;
    std::unique_ptr<Impl> impl;
};
}
