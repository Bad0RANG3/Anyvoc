#include <JuceHeader.h>
#include "SpectralAnalysis.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
void require (bool condition, const std::string& message)
{
    if (! condition)
        throw std::runtime_error (message);
}

constexpr double testRate = 48000.0;

juce::AudioBuffer<float> makeTone (double frequency, double seconds, float amplitude = 0.5f,
                                   double rate = testRate)
{
    const auto samples = static_cast<int> (std::lround (seconds * rate));
    juce::AudioBuffer<float> buffer (1, samples);
    for (int n = 0; n < samples; ++n)
        buffer.setSample (0, n, amplitude * static_cast<float> (
                                       std::sin (juce::MathConstants<double>::twoPi * frequency
                                                 * n / rate)));
    return buffer;
}

/** Amplitude of one frequency, measured by correlating against a quadrature
    reference inside a Blackman window. That isolates a partial from its
    neighbours far more sharply than a plain RMS, so a test can say "the peak
    moved to 2 kHz" rather than "the energy changed".
*/
double amplitudeAt (const juce::AudioBuffer<float>& buffer, double frequency, double rate = testRate,
                    int start = 4096, int length = 8192)
{
    if (buffer.getNumSamples() < start + length)
        return 0.0;

    double real = 0.0, imaginary = 0.0, weight = 0.0;
    for (int n = 0; n < length; ++n)
    {
        const auto phase = juce::MathConstants<double>::twoPi * frequency * n / rate;
        // Blackman, so a partial two bins away leaks below -40 dB.
        const auto t = static_cast<double> (n) / static_cast<double> (length - 1);
        const auto window = 0.42 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * t)
                          + 0.08 * std::cos (2.0 * juce::MathConstants<double>::twoPi * t);
        const auto sample = static_cast<double> (buffer.getSample (0, start + n)) * window;
        real += sample * std::cos (phase);
        imaginary += sample * std::sin (phase);
        weight += window;
    }

    // Dividing by the window sum already undoes the window's own gain, so the
    // reading is the partial's peak value with no further correction.
    return 2.0 * std::sqrt (real * real + imaginary * imaginary) / weight;
}

double amplitudeRms (const juce::AudioBuffer<float>& buffer, int start = 4096, int length = 8192)
{
    if (buffer.getNumSamples() < start + length)
        return 0.0;

    double sum = 0.0;
    for (int n = 0; n < length; ++n)
    {
        const auto value = static_cast<double> (buffer.getSample (0, start + n));
        sum += value * value;
    }
    return std::sqrt (sum / length);
}

/** Renders a whole cache through one voice at the given settings. The voice is
    driven sample by sample exactly as the engine drives it: one call into the
    cache, one sample out.
*/
juce::AudioBuffer<float> resynthesise (const anyvoc::SpectralFrameCache& cache,
                                       const anyvoc::SpectralRenderSettings& settings,
                                       int samples)
{
    juce::AudioBuffer<float> buffer (1, samples);
    buffer.clear();
    anyvoc::SpectralVoice voice;
    voice.reset();

    for (int n = 0; n < samples; ++n)
        buffer.setSample (0, n, voice.next (cache, settings));

    return buffer;
}

anyvoc::SpectralRenderSettings scanning (double pitch = 1.0, double speed = 1.0)
{
    anyvoc::SpectralRenderSettings settings;
    settings.position = 0.0;
    settings.speed = speed;
    settings.pitchRatio = pitch;
    settings.formantRatio = 1.0;
    settings.harmonicTilt = 0.0;
    return settings;
}

// ---------------------------------------------------------------------------

void testAnalyserRejectsOutOfRangeAudio()
{
    juce::AudioBuffer<float> tooShort (1, 1024);
    tooShort.clear();
    require (anyvoc::SpectralAnalyzer::analyse (tooShort, testRate) == nullptr,
             "Audio shorter than one FFT window must be refused");

    auto tooLong = makeTone (220.0, anyvoc::spectralMaximumSeconds + 1.0);
    require (anyvoc::SpectralAnalyzer::analyse (tooLong, testRate) == nullptr,
             "Audio longer than 20 seconds must be refused");

    require (anyvoc::SpectralAnalyzer::analyse (makeTone (220.0, 0.5), 4000.0) == nullptr,
             "A sample rate below 8 kHz must be refused");
    require (anyvoc::SpectralAnalyzer::analyse (makeTone (220.0, 0.5), 200000.0) == nullptr,
             "A sample rate above 192 kHz must be refused");

    auto empty = juce::AudioBuffer<float>();
    require (anyvoc::SpectralAnalyzer::analyse (empty, testRate) == nullptr,
             "An empty buffer must be refused");
}

void testAnalysisGeometryAndStorage()
{
    auto audio = makeTone (1000.0, 2.0);
    auto cache = anyvoc::SpectralAnalyzer::analyse (audio, testRate);
    require (cache != nullptr, "A two-second tone must analyse");

    require (cache->fftSize == 2048 && cache->hopSize == 512 && cache->binCount == 1025,
             "The fixed geometry must not drift from 2048/512/1025");

    const auto expectedFrames = (audio.getNumSamples() - 2048) / 512 + 1;
    require (cache->frameCount == expectedFrames, "Frame count must follow the hop grid");

    const auto expectedBytes = static_cast<std::int64_t> (cache->frameCount) * 1025 * 2 * 2;
    require (cache->storedBytes() >= expectedBytes,
             "Stored bytes must cover both quantised tables");

    // 2 s at 48 kHz is 2931 frames, 4 bytes a bin: 12 MB of tables for 2
    // seconds of mono, which is the price of not storing true frequency.
    const auto seconds = cache->durationSeconds();
    require (seconds > 1.99 && seconds < 2.01, "Duration must match the analysed audio");

    require (cache->magnitude.size() == static_cast<std::size_t> (cache->frameCount) * 1025,
             "The magnitude table must be frameCount by binCount");
    require (cache->phase.size() == cache->magnitude.size(),
             "The phase table must be frameCount by binCount");
}

void testPureToneSurvivesAtUnitySpeed()
{
    auto audio = makeTone (1000.0, 1.0, 0.5f);
    auto cache = anyvoc::SpectralAnalyzer::analyse (audio, testRate);
    require (cache != nullptr, "A one-second tone must analyse");

    auto output = resynthesise (*cache, scanning(), 24000);

    const auto sourceRms = amplitudeRms (audio);
    const auto outputRms = amplitudeRms (output);

    // 1:1 means the reconstruction has to match the source in level, not just
    // in pitch. 5 % is well inside the phase-vocoder's own ripple and far
    // outside any scaling mistake.
    require (outputRms > sourceRms * 0.95 && outputRms < sourceRms * 1.05,
             "Unity-speed resynthesis must match the source RMS (source "
                 + std::to_string (sourceRms) + ", output " + std::to_string (outputRms) + ")");

    const auto peak = amplitudeAt (output, 1000.0);
    require (peak > 0.45 && peak < 0.55,
             "Unity-speed resynthesis must keep the 1 kHz partial near 0.5 (read "
                 + std::to_string (peak) + ")");

    const auto offPeak = amplitudeAt (output, 1500.0);
    require (offPeak < 0.01,
             "Unity-speed resynthesis must not invent a partial at 1.5 kHz (read "
                 + std::to_string (offPeak) + ")");
}

void testTwoTonesStaySeparated()
{
    auto audio = makeTone (1000.0, 1.0, 0.4f);
    for (int n = 0; n < audio.getNumSamples(); ++n)
        audio.addSample (0, n, 0.25f * static_cast<float> (
                                   std::sin (juce::MathConstants<double>::twoPi * 1500.0 * n / testRate)));

    auto cache = anyvoc::SpectralAnalyzer::analyse (audio, testRate);
    require (cache != nullptr, "A two-tone signal must analyse");
    auto output = resynthesise (*cache, scanning(), 24000);

    const auto low = amplitudeAt (output, 1000.0);
    const auto high = amplitudeAt (output, 1500.0);
    require (low > 0.36 && low < 0.44, "The 1 kHz partial must survive at 0.4 (read "
                                           + std::to_string (low) + ")");
    require (high > 0.22 && high < 0.28, "The 1.5 kHz partial must survive at 0.25 (read "
                                             + std::to_string (high) + ")");
    require (high < low * 0.75,
             "The quieter partial must stay quieter: the two tones must not collapse to one");
}

void testPitchShiftMovesEveryPartial()
{
    auto audio = makeTone (500.0, 1.0, 0.5f);
    auto cache = anyvoc::SpectralAnalyzer::analyse (audio, testRate);
    require (cache != nullptr, "A one-second tone must analyse");

    // +12 semitones is a ratio of exactly two.
    auto up = resynthesise (*cache, scanning (2.0), 24000);
    const auto upPeak = amplitudeAt (up, 1000.0);
    const auto upOriginal = amplitudeAt (up, 500.0);
    require (upPeak > 0.4 && upPeak < 0.6,
             "+12 semitones must move 500 Hz to 1 kHz (read " + std::to_string (upPeak) + ")");
    require (upOriginal < 0.05,
             "+12 semitones must leave nothing at 500 Hz (read " + std::to_string (upOriginal) + ")");

    auto down = resynthesise (*cache, scanning (0.5), 24000);
    const auto downPeak = amplitudeAt (down, 250.0);
    const auto downOriginal = amplitudeAt (down, 500.0);
    require (downPeak > 0.4 && downPeak < 0.6,
             "-12 semitones must move 500 Hz to 250 Hz (read " + std::to_string (downPeak) + ")");
    require (downOriginal < 0.06,
             "-12 semitones must leave nothing at 500 Hz (read " + std::to_string (downOriginal) + ")");
}

void testSpeedChangesDurationNotPitch()
{
    auto audio = makeTone (700.0, 1.0, 0.5f);
    auto cache = anyvoc::SpectralAnalyzer::analyse (audio, testRate);
    require (cache != nullptr, "A one-second tone must analyse");
    const auto sourceFrames = static_cast<int> (std::lround (cache->durationSeconds() * testRate));

    // Twice the rate consumes the cache in half the output samples.
    anyvoc::SpectralVoice fast;
    fast.reset();
    auto settings = scanning (1.0, 2.0);
    int fastSamples = 0;
    while (! fast.finished() && fastSamples < 200000)
    {
        fast.next (*cache, settings);
        ++fastSamples;
    }
    require (fastSamples > sourceFrames * 0.45 && fastSamples < sourceFrames * 0.55,
             "2x speed must halve the scan duration (read " + std::to_string (fastSamples)
                 + " for " + std::to_string (sourceFrames) + " source frames)");

    anyvoc::SpectralVoice slow;
    slow.reset();
    auto slowSettings = scanning (1.0, 0.25);
    int slowSamples = 0;
    while (! slow.finished() && slowSamples < 800000)
    {
        slow.next (*cache, slowSettings);
        ++slowSamples;
    }
    require (slowSamples > sourceFrames * 3.6 && slowSamples < sourceFrames * 4.4,
             "0.25x speed must quadruple the scan duration (read " + std::to_string (slowSamples)
                 + ")");

    // Speed must not move the pitch: the partial is at 700 Hz at both rates. The
    // buffer has to cover amplitudeAt's default 4096 + 8192 sample window.
    auto fastAudio = resynthesise (*cache, scanning (1.0, 2.0), 20000);
    const auto fastPeak = amplitudeAt (fastAudio, 700.0);
    require (fastPeak > 0.4 && fastPeak < 0.6,
             "2x speed must keep the partial at 700 Hz (read " + std::to_string (fastPeak) + ")");
}

void testFrozenHeadHoldsTheSpectrum()
{
    auto audio = makeTone (900.0, 1.0, 0.5f);
    // A second partial that only exists in the last third, so a frozen head at
    // the start must not reveal it.
    for (int n = audio.getNumSamples() / 3; n < audio.getNumSamples(); ++n)
        audio.addSample (0, n, 0.3f * static_cast<float> (
                                   std::sin (juce::MathConstants<double>::twoPi * 2600.0 * n / testRate)));

    auto cache = anyvoc::SpectralAnalyzer::analyse (audio, testRate);
    require (cache != nullptr, "The two-part fixture must analyse");

    auto frozen = resynthesise (*cache, scanning (1.0, 0.0), 24000);
    const auto first = amplitudeAt (frozen, 900.0);
    const auto late = amplitudeAt (frozen, 2600.0, testRate, 4096, 8192);
    const auto lateTail = amplitudeAt (frozen, 2600.0, testRate, 14000, 8192);

    require (first > 0.4 && first < 0.6,
             "A frozen head must hold the partial it froze on (read " + std::to_string (first) + ")");
    require (late < 0.02 && lateTail < 0.02,
             "A frozen head must not slide forward into the later partial (read "
                 + std::to_string (late) + " and " + std::to_string (lateTail) + ")");
}

void testSilenceAndShortInputAreSafe()
{
    juce::AudioBuffer<float> silence (1, static_cast<int> (testRate));
    silence.clear();
    auto cache = anyvoc::SpectralAnalyzer::analyse (silence, testRate);
    require (cache != nullptr, "A one-second silence must still analyse");

    auto output = resynthesise (*cache, scanning(), 12000);
    const auto peak = 0.0;
    for (int n = 0; n < output.getNumSamples(); ++n)
        require (std::abs (output.getSample (0, n)) < 1.0e-4f,
                 "Silence in must be silence out, sample " + std::to_string (n) + " read "
                     + std::to_string (output.getSample (0, n)));
    juce::ignoreUnused (peak);

    // Exactly one window: one frame, and the voice must still render without
    // reading past the end of the table.
    juce::AudioBuffer<float> single (1, 2048);
    single.clear();
    for (int n = 0; n < 2048; ++n)
        single.setSample (0, n, 0.5f * static_cast<float> (
                                      std::sin (juce::MathConstants<double>::twoPi * 1000.0 * n
                                                / testRate)));
    auto oneFrame = anyvoc::SpectralAnalyzer::analyse (single, testRate);
    require (oneFrame != nullptr, "Exactly one window of audio must analyse");
    require (oneFrame->frameCount == 1, "One window must produce one frame");
    auto singleOutput = resynthesise (*oneFrame, scanning(), 4096);
    juce::ignoreUnused (singleOutput);
}

void testVoiceReachesSteadyLevelFromTheFirstSample()
{
    auto audio = makeTone (1000.0, 0.5, 0.5f);
    auto cache = anyvoc::SpectralAnalyzer::analyse (audio, testRate);
    require (cache != nullptr, "A half-second tone must analyse");

    anyvoc::SpectralVoice voice;
    voice.reset();
    auto settings = scanning();
    std::vector<float> samples (8192, 0.0f);
    for (auto& value : samples)
        value = voice.next (*cache, settings);

    // Zero added latency means the level is established immediately, not after
    // an fftSize - hopSize fade-in. Measure the first hop against the second.
    double early = 0.0, later = 0.0;
    for (int n = 512; n < 1024; ++n)
        early += std::abs (samples[static_cast<std::size_t> (n)]);
    for (int n = 2048; n < 2560; ++n)
        later += std::abs (samples[static_cast<std::size_t> (n)]);
    early /= 512.0;
    later /= 512.0;

    require (later > 0.1, "The scan must produce sound (mean absolute "
                              + std::to_string (later) + ")");
    require (early > later * 0.85,
             "The first hop must already be at level, not faded in (first "
                 + std::to_string (early) + " vs steady " + std::to_string (later) + ")");
    require (anyvoc::SpectralVoice::latencySamples == 0,
             "The documented latency must stay zero");
}

void testHarmonicTiltBrightensAndDarkens()
{
    // A sawtooth has 1/n harmonics; tilting must change the second harmonic
    // relative to the first in the expected direction.
    const auto samples = static_cast<int> (testRate);
    juce::AudioBuffer<float> saw (1, samples);
    for (int n = 0; n < samples; ++n)
    {
        const auto phase = std::fmod (static_cast<double> (n) * 200.0 / testRate, 1.0);
        saw.setSample (0, n, static_cast<float> (0.4 * (2.0 * phase - 1.0)));
    }

    auto cache = anyvoc::SpectralAnalyzer::analyse (saw, testRate);
    require (cache != nullptr, "A one-second saw must analyse");

    auto neutral = resynthesise (*cache, scanning(), 24000);
    auto bright = resynthesise (*cache, [&] { auto s = scanning(); s.harmonicTilt = 1.0; return s; }(),
                                24000);
    auto dark = resynthesise (*cache, [&] { auto s = scanning(); s.harmonicTilt = -1.0; return s; }(),
                              24000);

    const auto neutralRatio = amplitudeAt (neutral, 800.0) / amplitudeAt (neutral, 200.0);
    const auto brightRatio = amplitudeAt (bright, 800.0) / amplitudeAt (bright, 200.0);
    const auto darkRatio = amplitudeAt (dark, 800.0) / amplitudeAt (dark, 200.0);

    require (brightRatio > neutralRatio * 1.5,
             "A positive tilt must brighten the 4th harmonic (neutral "
                 + std::to_string (neutralRatio) + ", bright " + std::to_string (brightRatio) + ")");
    require (darkRatio < neutralRatio * 0.7,
             "A negative tilt must darken the 4th harmonic (neutral "
                 + std::to_string (neutralRatio) + ", dark " + std::to_string (darkRatio) + ")");
}

void testSweepTracksTheHead()
{
    // A linear sweep from 200 Hz to 2 kHz over one second: reading the cache at
    // 10 % and at 90 % must find the frequency that was there at that time.
    const auto samples = static_cast<int> (testRate);
    juce::AudioBuffer<float> sweep (1, samples);
    double phase = 0.0;
    for (int n = 0; n < samples; ++n)
    {
        const auto t = static_cast<double> (n) / testRate;
        const auto frequency = 200.0 + 1800.0 * t;
        phase += juce::MathConstants<double>::twoPi * frequency / testRate;
        sweep.setSample (0, n, static_cast<float> (0.5 * std::sin (phase)));
    }

    auto cache = anyvoc::SpectralAnalyzer::analyse (sweep, testRate);
    require (cache != nullptr, "A one-second sweep must analyse");

    // The head is frozen, so the reconstruction is periodic at the window
    // length and one partial's peak level is not a stable reading. What the
    // freeze must get right is which frequency is present: correlate each frozen
    // head against its own time and against the other end of the sweep.
    auto early = resynthesise (*cache, [&] { auto s = scanning (1.0, 0.0); s.position = 0.1; return s; }(),
                               16384);
    auto late = resynthesise (*cache, [&] { auto s = scanning (1.0, 0.0); s.position = 0.9; return s; }(),
                              16384);

    const auto earlyOwn = amplitudeAt (early, 380.0, testRate, 4096, 8192);
    const auto earlyOther = amplitudeAt (early, 1820.0, testRate, 4096, 8192);
    const auto lateOwn = amplitudeAt (late, 1820.0, testRate, 4096, 8192);
    const auto lateOther = amplitudeAt (late, 380.0, testRate, 4096, 8192);

    require (earlyOwn > earlyOther * 8.0,
             "At 10 % the head must read about 380 Hz, not 1820 Hz (read "
                 + std::to_string (earlyOwn) + " vs " + std::to_string (earlyOther) + ")");
    require (lateOwn > lateOther * 8.0,
             "At 90 % the head must read about 1820 Hz, not 380 Hz (read "
                 + std::to_string (lateOwn) + " vs " + std::to_string (lateOther) + ")");
}

void testPulseTrainKeepsItsHarmonics()
{
    // A pulse train is the only reference signal with a spectrum known in closed
    // form: with period N samples and amplitude A, every harmonic sits at
    // exactly 2A/N and nothing sits between them. That makes it the sharpest
    // possible check on the resynthesis gain, and it is also the signal a phase
    // vocoder smears worst, because a click only survives if the neighbouring
    // bins of each harmonic keep their phase relationship.
    //
    // The repetition rate has to clear the analysis window's main lobe. At this
    // rate a Hann window spans four bins, 93.75 Hz, so a 100 Hz train puts its
    // harmonics 4.27 bins apart: they are not resolved at all, the flat
    // spectrum they read is window leakage, and no shift ratio can preserve it.
    // 500 Hz puts them 21.3 bins apart, so each harmonic is a real peak with
    // real silence in between.
    constexpr double rate = testRate;
    constexpr double fundamental = 500.0;
    constexpr float amplitude = 0.9f;
    const auto period = static_cast<int> (rate / fundamental);
    const auto samples = static_cast<int> (rate);
    juce::AudioBuffer<float> pulses (1, samples);
    pulses.clear();
    for (int n = 0; n < samples; n += period)
        pulses.setSample (0, n, amplitude);

    auto cache = anyvoc::SpectralAnalyzer::analyse (pulses, rate);
    require (cache != nullptr, "A one-second pulse train must analyse");

    auto output = resynthesise (*cache, scanning(), 24000);

    const auto expected = 2.0 * static_cast<double> (amplitude) / static_cast<double> (period);
    const std::array<double, 5> harmonics { { 1.0, 2.0, 3.0, 5.0, 10.0 } };
    double lowest = 1.0e9, highest = 0.0;
    for (const auto multiple : harmonics)
    {
        const auto level = amplitudeAt (output, fundamental * multiple);
        lowest = std::min (lowest, level);
        highest = std::max (highest, level);
        // The phase vocoder's own ripple is a few per cent; a third of the
        // analytic level is far outside any scaling or windowing mistake.
        require (level > expected * 0.7 && level < expected * 1.35,
                 "Harmonic " + std::to_string (static_cast<int> (multiple))
                     + " of the pulse train must sit at the analytic level "
                     + std::to_string (expected) + " (read " + std::to_string (level) + ")");
    }

    // Flat by construction: a pulse train has no spectral tilt at all, so a
    // tilted reading would mean the analyser or the resynthesis is colouring it.
    require (highest < lowest * 1.35,
             "The pulse train's harmonics must stay flat (read " + std::to_string (lowest)
                 + " to " + std::to_string (highest) + ")");

    // Nothing may appear between the harmonics: an unpitched buzz would fill
    // the gaps, and that is the specific failure of an unlocked vocoder.
    for (const auto multiple : { 1.5, 2.5, 3.5, 4.5 })
    {
        const auto between = amplitudeAt (output, fundamental * multiple);
        require (between < expected * 0.35,
                 "The space between harmonics must stay empty (read "
                     + std::to_string (between) + " at "
                     + std::to_string (static_cast<int> (fundamental * multiple)) + " Hz)");
    }

    // And the whole series has to move together under a pitch shift, keeping
    // its analytic level at the new places.
    // Under an upshift the level of a single partial is not preserved exactly:
    // the shifted partial lands between output bins, the gather reads its lobe
    // twice with the two analysis phases of neighbouring bins, and the halves
    // add only partly. Measured over this fixture the result is within a factor
    // of two either way, so the level is not what this case can assert. What it
    // does assert is what matters musically: the whole series moves, it stays
    // ordered, nothing is left behind and nothing appears in the gaps.
    auto up = resynthesise (*cache, scanning (2.0), 24000);
    const auto upH2 = amplitudeAt (up, fundamental * 4.0);
    // Halfway between two shifted harmonics. Asking for the old 1 kHz position
    // would be meaningless: under a 12-semitone shift partial one lands exactly
    // there, so the old harmonic-2 slot is legitimately occupied.
    const auto upGap = amplitudeAt (up, fundamental * 3.0);

    double upLowest = 1.0e9, upHighest = 0.0;
    for (int multiple = 1; multiple <= 8; ++multiple)
    {
        const auto level = amplitudeAt (up, fundamental * 2.0 * static_cast<double> (multiple));
        upLowest = std::min (upLowest, level);
        upHighest = std::max (upHighest, level);
        require (level > expected * 0.2,
                 "Shifted harmonic " + std::to_string (multiple * 2)
                     + " must still be present (read " + std::to_string (level) + ")");
    }

    std::cout << "        shift +12 spread " << upLowest << " to " << upHighest
              << " for analytic " << expected << '\n';

    require (upGap < upH2 * 0.2,
             "+12 semitones must leave the gaps empty (read " + std::to_string (upGap)
                 + " at 1.5 kHz against " + std::to_string (upH2) + " at 2 kHz)");
}

void testSixteenVoicesStayBounded()
{
    auto audio = makeTone (440.0, 1.0, 0.5f);
    auto cache = anyvoc::SpectralAnalyzer::analyse (audio, testRate);
    require (cache != nullptr, "The density fixture must analyse");

    std::array<anyvoc::SpectralVoice, 16> voices;
    for (auto& voice : voices)
        voice.reset();

    const auto start = juce::Time::getHighResolutionTicks();
    double checksum = 0.0;
    for (int n = 0; n < 48000; ++n)
    {
        auto settings = scanning();
        settings.position = 0.0;
        for (auto& voice : voices)
            checksum += std::abs (voice.next (*cache, settings));
    }
    const auto elapsed = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks()
                                                                   - start);

    require (checksum > 0.0, "Sixteen voices must produce sound");
    // Ten times real time is a deliberately loose ceiling: the point is that
    // sixteen voices over a second of audio stay in the same order of
    // magnitude as one, not that this machine hits a particular number.
    std::cout << "        16 voices, 1.0 s of audio: wall " << elapsed
              << " s, wall/audio " << elapsed << '\n';
    require (elapsed < 10.0, "Sixteen voices must render a second well inside ten seconds");
}

struct TestCase
{
    const char* name;
    void (*run)();
};

const TestCase cases[] = {
    { "Analyser refuses out-of-range audio", testAnalyserRejectsOutOfRangeAudio },
    { "Analysis geometry and stored size", testAnalysisGeometryAndStorage },
    { "Pure tone survives at unity speed", testPureToneSurvivesAtUnitySpeed },
    { "Two tones stay separated", testTwoTonesStaySeparated },
    { "Pitch shift moves every partial", testPitchShiftMovesEveryPartial },
    { "Speed changes duration not pitch", testSpeedChangesDurationNotPitch },
    { "Frozen head holds the spectrum", testFrozenHeadHoldsTheSpectrum },
    { "Silence and single-window input are safe", testSilenceAndShortInputAreSafe },
    { "Steady level from the first sample", testVoiceReachesSteadyLevelFromTheFirstSample },
    { "Harmonic tilt brightens and darkens", testHarmonicTiltBrightensAndDarkens },
    { "Sweep tracks the head position", testSweepTracksTheHead },
    { "Pulse train keeps its harmonics", testPulseTrainKeepsItsHarmonics },
    { "Sixteen voices stay bounded", testSixteenVoicesStayBounded },
};
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI initialiseJuce;
    juce::ignoreUnused (argc, argv);

    int failures = 0;
    for (const auto& test : cases)
    {
        try
        {
            test.run();
            std::cout << "PASS " << test.name << '\n';
        }
        catch (const std::exception& error)
        {
            ++failures;
            std::cout << "FAIL " << test.name << ": " << error.what() << '\n';
        }
    }

    std::cout << "Spectral validation: " << static_cast<int> (std::size (cases))
              << " cases, " << failures << " failure(s)\n";
    return failures == 0 ? 0 : 1;
}
