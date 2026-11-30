#include "SpectralAnalysis.h"

namespace anyvoc
{
namespace
{
constexpr int fftSize = spectralFftSize;
constexpr int hopSize = spectralHopSize;
constexpr int binCount = spectralBinCount;

void buildTables (SpectralFrameCache& cache)
{
    const auto twoPiOverN = juce::MathConstants<double>::twoPi / fftSize;

    // Periodic Hann: w[n] = 0.5 - 0.5 cos(2 pi n / N). Periodic rather than
    // symmetric so a sinusoid at a whole multiple of the bin width lands on one
    // bin instead of being split across two.
    for (int n = 0; n < fftSize; ++n)
        cache.window[static_cast<std::size_t> (n)]
            = static_cast<float> (0.5 - 0.5 * std::cos (twoPiOverN * n));

    for (int n = 0; n < fftSize / 2; ++n)
    {
        cache.cosTable[static_cast<std::size_t> (n)]
            = static_cast<float> (std::cos (twoPiOverN * n));
        cache.sinTable[static_cast<std::size_t> (n)]
            = static_cast<float> (-std::sin (twoPiOverN * n));
    }

    int bits = 0;
    while ((1 << bits) < fftSize)
        ++bits;

    for (int n = 0; n < fftSize; ++n)
    {
        int reversed = 0;
        for (int b = 0; b < bits; ++b)
            if ((n & (1 << b)) != 0)
                reversed |= 1 << (bits - 1 - b);
        cache.bitReverse[static_cast<std::size_t> (n)] = static_cast<std::uint16_t> (reversed);
    }

    // Overlap-add weight. Analysis and synthesis share one periodic Hann, so the
    // composite weight of a sample is the sum of its squared windows: four frames
    // meet at a hop of N/4 and Hann squared sums to 1.5, so 2/3 in steady state.
    // The first samples are covered by fewer frames, and dividing by the smaller
    // sum there keeps them at unity instead of fading in.
    cache.steadyScale = 2.0f / 3.0f;
    for (int n = 0; n < spectralOnsetSamples; ++n)
    {
        double sum = 0.0;
        for (int frame = 0; frame * hopSize <= n; ++frame)
        {
            const auto offset = n - frame * hopSize;
            const auto w = static_cast<double> (cache.window[static_cast<std::size_t> (offset)]);
            sum += w * w;
        }
        cache.onsetScale[static_cast<std::size_t> (n)]
            = sum > 1.0e-6 ? static_cast<float> (1.0 / sum) : 1.0f;
    }
}

// Radix-2, in place, fixed size: no allocation and no recursion.
void fft (const SpectralFrameCache& cache, std::array<float, fftSize>& re,
          std::array<float, fftSize>& im)
{
    for (int n = 0; n < fftSize; ++n)
    {
        const auto r = cache.bitReverse[static_cast<std::size_t> (n)];
        if (static_cast<int> (r) > n)
        {
            std::swap (re[static_cast<std::size_t> (n)], re[r]);
            std::swap (im[static_cast<std::size_t> (n)], im[r]);
        }
    }

    for (int size = 2; size <= fftSize; size <<= 1)
    {
        const int half = size / 2;
        const int step = fftSize / size;
        for (int base = 0; base < fftSize; base += size)
        {
            for (int k = 0; k < half; ++k)
            {
                const auto twiddle = static_cast<std::size_t> (k * step);
                const auto c = cache.cosTable[twiddle];
                const auto s = cache.sinTable[twiddle];
                const auto i0 = static_cast<std::size_t> (base + k);
                const auto i1 = static_cast<std::size_t> (base + k + half);
                const auto tr = re[i1] * c - im[i1] * s;
                const auto ti = re[i1] * s + im[i1] * c;
                re[i1] = re[i0] - tr;
                im[i1] = im[i0] - ti;
                re[i0] += tr;
                im[i0] += ti;
            }
        }
    }
}

// Inverse through conj(fft(conj(x))) / N, reusing the one forward kernel.
void inverseFft (const SpectralFrameCache& cache, std::array<float, fftSize>& re,
                 std::array<float, fftSize>& im)
{
    for (auto& value : im)
        value = -value;

    fft (cache, re, im);

    const auto scale = 1.0f / static_cast<float> (fftSize);
    for (int n = 0; n < fftSize; ++n)
    {
        re[static_cast<std::size_t> (n)] *= scale;
        im[static_cast<std::size_t> (n)] = -im[static_cast<std::size_t> (n)] * scale;
    }
}
}

namespace
{
// Principal value in (-pi, pi].
double wrapToPi (double radians) noexcept
{
    const auto twoPi = juce::MathConstants<double>::twoPi;
    return radians - twoPi * std::floor ((radians + juce::MathConstants<double>::pi) / twoPi);
}
}

double SpectralFrameCache::trueFrequency (int frame, int bin) const noexcept
{
    const auto binRadians = juce::MathConstants<double>::twoPi * static_cast<double> (bin)
                          / static_cast<double> (fftSize);

    if (frameCount < 2)
        return binRadians;

    // A partial at angular frequency w advances by w * hop over one hop, while
    // the analysed phase difference is that advance wrapped into (-pi, pi]. The
    // bin centre itself advances by binRadians * hop, which is usually not a
    // multiple of two pi, so both sides have to be wrapped before subtracting:
    // the wrapped deviation from the bin centre is small, and adding it back to
    // the bin centre recovers the exact frequency instead of drifting by a
    // whole hop's worth of phase every frame.
    //
    // Frame zero has no predecessor. Borrowing the 0 -> 1 difference keeps a
    // frozen head on the real frequency instead of the bin centre, which would
    // otherwise smear every partial across its leakage bins.
    const auto current = juce::jlimit (1, frameCount - 1, juce::jmax (frame, 1));
    const auto hop = static_cast<double> (hopSize);
    const auto delta = wrapToPi (static_cast<double> (phaseAt (current, bin))
                                 - static_cast<double> (phaseAt (current - 1, bin)));
    const auto expected = wrapToPi (binRadians * hop);
    const auto deviation = wrapToPi (delta - expected);
    return binRadians + deviation / hop;
}

float SpectralVoice::next (const SpectralFrameCache& cache,
                           const SpectralRenderSettings& settings) noexcept
{
    if (cache.frameCount < 1 || cache.magnitude.empty() || flushed)
        return 0.0f;

    if (! started)
    {
        started = true;
        rendered = 0;
        synthesised = 0;
        exhausted = false;
        flushed = false;
    }

    const auto lastFrame = static_cast<double> (cache.frameCount - 1);
    const auto origin = juce::jlimit (0.0, lastFrame, settings.position * lastFrame);
    const auto head = origin + static_cast<double> (synthesised) * settings.speed;

    // Frame f lands at output sample f * hop and the ring is read at the output
    // sample itself, so the frame covering sample t is always written before t
    // is read: no added latency at all. The head is derived from the elapsed
    // synthesis count rather than accumulated, so a modulated position moves the
    // readout without ever having to clear the overlap history.
    while (! exhausted && synthesised * hopSize <= rendered)
    {
        if (head > lastFrame + 0.5)
        {
            exhausted = true;
            break;
        }

        synthesiseFrame (cache, settings, head);
        ++synthesised;
    }

    // Once the head has run off the end, keep reading the ring until the last
    // frame's window has drained, then stop.
    if (exhausted && rendered >= (synthesised - 1) * hopSize + fftSize)
    {
        flushed = true;
        return 0.0f;
    }

    const auto slot = static_cast<std::size_t> (rendered % fftSize);
    const auto scale = rendered < spectralOnsetSamples
                         ? cache.onsetScale[static_cast<std::size_t> (rendered)]
                         : cache.steadyScale;
    const auto value = overlap[slot] * scale;
    overlap[slot] = 0.0f;
    ++rendered;
    return value;
}

void SpectralVoice::synthesiseFrame (const SpectralFrameCache& cache,
                                     const SpectralRenderSettings& settings,
                                     double head) noexcept
{
    const auto lastFrame = cache.frameCount - 1;
    const auto frame = juce::jlimit (0, lastFrame, static_cast<int> (std::lround (head)));
    const auto ratio = settings.pitchRatio > 1.0e-6 ? settings.pitchRatio : 1.0e-6;
    const auto binHz = cache.sampleRate / static_cast<double> (fftSize);

    std::fill (re.begin(), re.end(), 0.0f);
    std::fill (im.begin(), im.end(), 0.0f);

    // Identity phase locking, Laroche and Dolson 1999. When the shift ratio is
    // not a whole number a partial lands between two output bins; both halves
    // are real and both must oscillate, but if each bin integrates its own
    // phase they drift apart and cancel. So the frame is split into regions
    // around the spectral peaks, one phase accumulator per peak, and every bin
    // in a region inherits that peak's advance plus its own fixed offset from
    // the peak. A partial split across a region boundary therefore keeps a
    // constant phase relationship and adds instead of beating.
    // Every bin starts owned by itself; the two hill-climbing passes below then
    // let each bin adopt whichever neighbour leads towards a spectral peak.
    for (int bin = 0; bin < binCount; ++bin)
        owner[static_cast<std::size_t> (bin)] = bin;

    for (int bin = 1; bin + 1 < binCount; ++bin)
    {
        const auto index = static_cast<std::size_t> (bin);
        const auto level = cache.magnitudeAt (frame, bin);

        if (level <= 0.0f)
            continue;

        // A local maximum in the source frame is a partial; adopt it as its own
        // region, and let the neighbours in this loop adopt it in turn.
        if (level > cache.magnitudeAt (frame, bin - 1) && level >= cache.magnitudeAt (frame, bin + 1))
            owner[index] = bin;
    }

    for (int bin = 1; bin < binCount; ++bin)
    {
        const auto index = static_cast<std::size_t> (bin);
        const auto previous = static_cast<std::size_t> (bin - 1);

        if (cache.magnitudeAt (frame, owner[previous]) > cache.magnitudeAt (frame, owner[index]))
            owner[index] = owner[previous];
    }

    for (int bin = binCount - 2; bin >= 0; --bin)
    {
        const auto index = static_cast<std::size_t> (bin);
        const auto next = static_cast<std::size_t> (bin + 1);

        if (cache.magnitudeAt (frame, owner[next]) > cache.magnitudeAt (frame, owner[index]))
            owner[index] = owner[next];
    }

    // One advance per region, not one per bin: a region can hold dozens of bins
    // and inheriting the peak's phase must not multiply its speed by that count.
    for (int bin = 0; bin < binCount; ++bin)
    {
        const auto index = static_cast<std::size_t> (bin);

        if (owner[index] != bin)
            continue;

        const auto omega = cache.trueFrequency (frame, bin) * ratio;

        if (! phaseSeeded)
            phaseAcc[index] = static_cast<double> (cache.phaseAt (frame, bin));
        else
            phaseAcc[index] += omega * static_cast<double> (hopSize);
    }

    for (int bin = 0; bin < binCount; ++bin)
    {
        const auto index = static_cast<std::size_t> (bin);

        // Output bin b is fed by source bin b * formant / ratio. With the two
        // ratios equal this is a plain shift and the spectral envelope travels
        // with the partials, which is the character of resampling. Raising the
        // formant ratio against the pitch ratio separates them: the partials
        // keep their spacing while the envelope stays nearer where it was.
        const auto sourcePosition = static_cast<double> (bin) * settings.formantRatio / ratio;
        if (sourcePosition < 0.0 || sourcePosition > static_cast<double> (binCount - 1))
            continue;

        const auto lowerBin = static_cast<int> (sourcePosition);
        const auto upperBin = juce::jmin (lowerBin + 1, binCount - 1);
        const auto fraction = static_cast<float> (sourcePosition - static_cast<double> (lowerBin));

        // Downshifting reads fewer source bins than the analysis wrote, so a
        // partial that sits between two of them falls into the gap: at half
        // speed output bin 10 reads source bin 20 and output bin 11 reads 22,
        // and a 500 Hz partial between 21 and 22 is sampled by neither. Summing
        // every source bin this output bin covers gathers the whole lobe, and
        // the sum needs no ratio scaling: the covered widths are what add back
        // to the original level. Upshifting goes the other way and needs the
        // sqrt calibration below.
        const auto width = ratio < 1.0
                             ? juce::jmax (1, static_cast<int> (std::lround (1.0 / ratio)))
                             : 1;
        const auto coveredEnd = juce::jmin (binCount, lowerBin + width);

        // The region is the strongest source bin under this output bin, so the
        // output bins that share a partial also share one phase accumulator and
        // their halves add instead of beating.
        auto peakSource = lowerBin;

        for (int source = lowerBin + 1; source < coveredEnd; ++source)
        {
            if (cache.magnitudeAt (frame, source) > cache.magnitudeAt (frame, peakSource))
                peakSource = source;
        }

        auto gain = 0.0f;

        if (ratio < 1.0)
        {
            for (int source = lowerBin; source < coveredEnd; ++source)
                gain += cache.magnitudeAt (frame, source);
        }
        else
        {
            gain = cache.magnitudeAt (frame, lowerBin) * (1.0f - fraction)
                 + cache.magnitudeAt (frame, upperBin) * fraction;
        }

        if (settings.harmonicTilt != 0.0)
        {
            const auto hz = juce::jmax (20.0, static_cast<double> (bin) * binHz);
            gain *= static_cast<float> (std::pow (hz / 1000.0, settings.harmonicTilt));
        }

        // Upshifting gathers each source bin into more than one output bin, so a
        // partial's leakage lobe arrives twice, half a bin apart, and the two
        // copies partly cancel: a 500 Hz tone shifted up an octave measured 3.8
        // dB low. Downshifting samples the lobe more sparsely and needs no
        // correction. sqrt of the ratio restores the level in both directions;
        // the factor is a measured calibration, not a derivation.
        if (ratio > 1.0)
            gain *= static_cast<float> (std::sqrt (ratio));

        // The region belongs to the source bin feeding this output bin, not to
        // the output index: with a ratio of 2 the output bin 43 reads source bin
        // 21.5, and it must inherit source bin 21's peak, otherwise the locking
        // groups land on the wrong partials. Downshifting picks the strongest
        // source bin under the output bin so the bins sharing a lobe share it.
        const auto peak = owner[static_cast<std::size_t> (peakSource)];
        const auto peakIndex = static_cast<std::size_t> (peak);

        if (gain <= 1.0e-6f)
            continue;

        auto offset = static_cast<double> (cache.phaseAt (frame, peakSource))
                    - static_cast<double> (cache.phaseAt (frame, peak));

        // Interpolating the offset the same way the gain was interpolated keeps
        // a partial that sits between source bins in step with its own halves.
        if (upperBin != lowerBin)
        {
            auto upperOffset = static_cast<double> (cache.phaseAt (frame, upperBin))
                             - static_cast<double> (cache.phaseAt (frame, peak));
            upperOffset += juce::MathConstants<double>::twoPi
                         * std::round ((offset - upperOffset) / juce::MathConstants<double>::twoPi);
            offset += (upperOffset - offset) * static_cast<double> (fraction);
        }

        const auto phase = phaseAcc[peakIndex] + offset;

        // A full-scale sinusoid's peak bin reads 1.0 out of the analysis, and the
        // inverse transform below divides by fftSize, so the amplitude that
        // reconstructs it is gain * fftSize / 2.
        const auto amplitude = gain * static_cast<float> (fftSize / 2);
        re[index] = amplitude * static_cast<float> (std::cos (phase));
        im[index] = amplitude * static_cast<float> (std::sin (phase));
    }

    phaseSeeded = true;

    // Mirror the upper half so the inverse transform lands on a real signal.
    for (int bin = 1; bin < fftSize / 2; ++bin)
    {
        re[static_cast<std::size_t> (fftSize - bin)] = re[static_cast<std::size_t> (bin)];
        im[static_cast<std::size_t> (fftSize - bin)] = -im[static_cast<std::size_t> (bin)];
    }
    im[0] = 0.0f;
    im[fftSize / 2] = 0.0f;

    inverseFft (cache, re, im);

    // Analysis and synthesis share one window: overlap-add with a periodic Hann
    // covered by four frames sums to 2, which steadyScale undoes.
    const auto start = static_cast<std::size_t> ((synthesised * hopSize) % fftSize);
    for (int n = 0; n < fftSize; ++n)
    {
        const auto slot = (start + static_cast<std::size_t> (n))
                        % static_cast<std::size_t> (fftSize);
        overlap[slot] += re[static_cast<std::size_t> (n)]
                       * cache.window[static_cast<std::size_t> (n)];
    }
}

void SpectralVoice::reset() noexcept
{
    std::fill (overlap.begin(), overlap.end(), 0.0f);
    std::fill (phaseAcc.begin(), phaseAcc.end(), 0.0);
    phaseSeeded = false;
    started = false;
    rendered = 0;
    synthesised = 0;
    exhausted = false;
    flushed = false;
}

std::shared_ptr<const SpectralFrameCache> SpectralAnalyzer::analyse (const juce::AudioBuffer<float>& audio,
                                                                    double sampleRate)
{
    if (sampleRate < 8000.0 || sampleRate > 192000.0)
        return {};

    const auto samples = audio.getNumSamples();
    if (samples < fftSize || audio.getNumChannels() < 1)
        return {};

    if (static_cast<double> (samples) / sampleRate > spectralMaximumSeconds)
        return {};

    const auto frameCount = (samples - fftSize) / hopSize + 1;
    if (frameCount < 1 || frameCount > spectralMaximumFrames)
        return {};

    auto cache = std::make_shared<SpectralFrameCache>();
    cache->sampleRate = sampleRate;
    cache->frameCount = frameCount;
    buildTables (*cache);

    try
    {
        cache->magnitude.assign (static_cast<std::size_t> (frameCount)
                                     * static_cast<std::size_t> (binCount), 0);
        cache->phase.assign (cache->magnitude.size(), 0);
    }
    catch (const std::bad_alloc&)
    {
        return {};
    }

    std::array<float, fftSize> re {};
    std::array<float, fftSize> im {};
    const auto channels = audio.getNumChannels();

    for (int frame = 0; frame < frameCount; ++frame)
    {
        const auto start = frame * hopSize;
        const auto offset = static_cast<std::size_t> (frame) * static_cast<std::size_t> (binCount);

        for (int n = 0; n < fftSize; ++n)
        {
            float mono = 0.0f;
            for (int channel = 0; channel < channels; ++channel)
                mono += audio.getSample (channel, start + n);
            mono /= static_cast<float> (channels);
            re[static_cast<std::size_t> (n)] = mono * cache->window[static_cast<std::size_t> (n)];
            im[static_cast<std::size_t> (n)] = 0.0f;
        }

        fft (*cache, re, im);

        for (int bin = 0; bin < binCount; ++bin)
        {
            const auto r = re[static_cast<std::size_t> (bin)];
            const auto i = im[static_cast<std::size_t> (bin)];
            // Two over the window sum turns a full-scale sinusoid's peak bin
            // into exactly 1.0, which is the scale the synthesis path reads.
            const auto magnitude = std::sqrt (r * r + i * i) * (2.0f / static_cast<float> (fftSize));
            const auto decibels = juce::Decibels::gainToDecibels (magnitude, -120.0f);
            cache->magnitude[offset + static_cast<std::size_t> (bin)]
                = static_cast<std::uint16_t> (juce::jlimit (0.0f, 65535.0f,
                                                            (decibels + 120.0f) / 120.0f * 65535.0f));

            const auto radians = std::atan2 (i, r);
            cache->phase[offset + static_cast<std::size_t> (bin)]
                = static_cast<std::uint16_t> (juce::jlimit (0.0f, 65535.0f,
                                                            (radians + juce::MathConstants<float>::pi)
                                                                / juce::MathConstants<float>::twoPi
                                                                * 65535.0f));
        }
    }

    return cache;
}
}
