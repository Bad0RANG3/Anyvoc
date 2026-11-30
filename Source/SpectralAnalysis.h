#pragma once

#include <JuceHeader.h>
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace anyvoc
{
// Fixed geometry: a 2048-point periodic Hann with a 512-sample hop. Fixing it
// instead of deriving it from the session rate keeps an analysed instrument
// reproducible across devices, and keeps every buffer a compile-time size so
// the audio thread never allocates for a frame.
inline constexpr int spectralFftSize = 2048;
inline constexpr int spectralHopSize = 512;
inline constexpr int spectralBinCount = spectralFftSize / 2 + 1;
// Samples 0..spectralOnsetSamples-1 are covered by fewer than four analysis
// frames, so they need their own overlap normaliser. Past it the sum of the
// squared windows is constant, which is what makes the reconstruction exact
// from the very first sample instead of fading in.
inline constexpr int spectralOnsetSamples = spectralFftSize - spectralHopSize;
// Twenty seconds at 48 kHz is 1877 frames and at 96 kHz 3754, so the source
// length is capped in seconds and this stays the absolute ceiling.
inline constexpr int spectralMaximumFrames = 8192;
inline constexpr double spectralMaximumSeconds = 20.0;

/** Immutable STFT analysis of one sample.

    Storage is quantised on purpose. Magnitude is 16-bit decibels against a
    full-scale sinusoid (0.0018 dB steps over -120..0 dB) and phase is 16 bits
    over a full turn (1e-4 rad). Both sit far below what a partial can reveal,
    and together they cost 4 bytes per bin instead of 8, so a 20-second mono
    file costs 15 MB rather than 30 MB. The partial's true frequency is not
    stored at all: it is the phase difference between consecutive frames,
    recovered exactly at synthesis time.
*/
struct SpectralFrameCache
{
    double sampleRate = 48000.0;
    int fftSize = spectralFftSize, hopSize = spectralHopSize, binCount = spectralBinCount;
    int frameCount = 0;
    std::vector<std::uint16_t> magnitude; // frameCount * binCount, decibels in [0, 65535]
    std::vector<std::uint16_t> phase;     // frameCount * binCount, radians in [0, 65535]

    // Read-only tables shared by the analyser and every voice.
    std::array<float, spectralFftSize> window {};
    std::array<float, spectralFftSize / 2> cosTable {};
    std::array<float, spectralFftSize / 2> sinTable {};
    std::array<std::uint16_t, spectralFftSize> bitReverse {};
    // 1 / (sum of the squared windows covering the sample) for the first
    // spectralOnsetSamples samples, where not every frame is present yet.
    std::array<float, spectralOnsetSamples> onsetScale {};
    float steadyScale = 2.0f / 3.0f;

    // The frames reach from sample 0 to the end of the last window, so the
    // scanned span is (frameCount - 1) hops plus one window rather than the hop
    // grid alone: a two-second file reads back as two seconds, not 1.95.
    double durationSeconds() const noexcept
    {
        if (frameCount < 1)
            return 0.0;

        return ((frameCount - 1) * static_cast<double> (hopSize) + static_cast<double> (fftSize))
             / sampleRate;
    }

    std::size_t offset (int frame) const noexcept
    {
        return static_cast<std::size_t> (frame) * static_cast<std::size_t> (binCount);
    }

    // Linear magnitude, where 1.0 is a full-scale sinusoid's peak bin.
    float magnitudeAt (int frame, int bin) const noexcept
    {
        const auto raw = magnitude[offset (frame) + static_cast<std::size_t> (bin)];
        const auto decibels = static_cast<float> (raw) * (120.0f / 65535.0f) - 120.0f;
        return juce::Decibels::decibelsToGain (decibels);
    }

    float phaseAt (int frame, int bin) const noexcept
    {
        const auto raw = phase[offset (frame) + static_cast<std::size_t> (bin)];
        return static_cast<float> (raw) * (juce::MathConstants<float>::twoPi / 65535.0f)
             - juce::MathConstants<float>::pi;
    }

    // Exact angular frequency, in radians per sample, of the partial sitting in
    // a bin: the unwrapped phase advance over one hop plus the bin's own
    // rotation. Frame zero has no predecessor and falls back to the bin centre,
    // which is why a scan that starts mid-file reseeds phase rather than
    // carrying a stale accumulator.
    double trueFrequency (int frame, int bin) const noexcept;

    std::int64_t storedBytes() const noexcept
    {
        return static_cast<std::int64_t> (magnitude.size() + phase.size()) * 2
             + static_cast<std::int64_t> (sizeof (SpectralFrameCache));
    }
};

class SpectralAnalyzer
{
public:
    // Runs entirely off the audio thread. Returns null when the audio is
    // shorter than one window, longer than spectralMaximumSeconds, or when the
    // allocation itself fails.
    static std::shared_ptr<const SpectralFrameCache> analyse (const juce::AudioBuffer<float>& audio,
                                                              double sampleRate);
};

struct SpectralRenderSettings
{
    double position = 0.0;      // 0..1 scan head over the whole cache
    double speed = 1.0;         // analysis frames per synthesis frame; 0 freezes the head
    double pitchRatio = 1.0;    // 2^(semitones/12); moves every partial
    double formantRatio = 1.0;  // warps the spectral envelope against the partials
    double harmonicTilt = 0.0;  // -1 thins the top of the spectrum, +1 brightens it
};

/** One analyser-synthesiser pair: a phase vocoder whose analysis hop and
    synthesis hop are the same length, so the scan runs at the source rate when
    speed is 1.

    Every buffer is a fixed member and every loop bound is a compile-time
    constant, so next() neither allocates nor branches on capacity.
*/
class SpectralVoice
{
public:
    // Frame f is written into the overlap ring at output sample f * hop and the
    // ring is read at the output sample itself, so output sample t is covered
    // by exactly the frames that hold it before t is read: zero added latency,
    // not even a block's worth. The onset normaliser removes the dip that a
    // truncated window history would otherwise leave in the first 32 ms.
    static constexpr int latencySamples = 0;

    void reset() noexcept;

    // One sample. Returns zero while the cache is empty or the head has run off
    // the end of a finite scan.
    float next (const SpectralFrameCache& cache, const SpectralRenderSettings& settings) noexcept;

    bool finished() const noexcept { return flushed; }
    int framesRendered() const noexcept { return rendered; }
    int analysisFramesUsed() const noexcept { return synthesised; }

private:
    void synthesiseFrame (const SpectralFrameCache& cache, const SpectralRenderSettings& settings,
                          double head) noexcept;

    std::array<float, spectralFftSize> re {};
    std::array<float, spectralFftSize> im {};
    std::array<float, spectralFftSize> overlap {};
    // Region assignment for identity phase locking: every bin belongs to the
    // peak that owned it in the previous frame, so a partial that lands between
    // output bins keeps its two halves in step instead of letting them beat.
    std::array<int, spectralBinCount> owner {};
    std::array<double, spectralBinCount> phaseAcc {};
    bool phaseSeeded = false;
    bool started = false;
    int rendered = 0;
    int synthesised = 0;
    bool exhausted = false;
    bool flushed = false;
};
}
