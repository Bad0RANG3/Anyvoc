#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <vector>

namespace anyvoc
{
/** One parsed <region>. Everything is resolved and validated offline: the audio
    thread only ever sees immutable data built from these fields.
*/
struct SfzRegion
{
    juce::String samplePath;   // Exactly as written, before resolution.
    juce::File resolvedFile;   // Absolute path that was proven to exist and read.
    juce::String sampleName;   // File name without extension, for display.

    int lowKey = 0, highKey = 127;
    int lowVelocity = 0, highVelocity = 127;
    int pitchKeyCenter = 60;

    bool loop = false;
    juce::int64 loopStart = 0, loopEnd = 0; // Sample frames, inclusive end.

    // Applied on top of the sample's own rate and the key centre.
    float tuneCents = 0.0f; // tune + tune_up + tune_down already summed
    float volumeDb = 0.0f;
    float pan = 0.0f;       // -1 left, +1 right

    // ampeg_* mapped to the engine envelope fields. Only the four stages are
    // supported; curve and velocity tracking opcodes are ignored by design.
    // hasAmpEnvelope records that the file actually wrote at least one of them,
    // because a region that never mentions ampeg_* must keep using the global
    // AMP ENVELOPE rather than the defaults above.
    bool hasAmpEnvelope = false;
    float ampegAttack = 0.001f, ampegDecay = 0.2f, ampegSustain = 0.7f, ampegRelease = 0.3f;

    int sampleRate = 48000;
    juce::int64 lengthInSamples = 0;

    bool coversKey (int note) const noexcept { return note >= lowKey && note <= highKey; }
    bool coversVelocity (int velocity) const noexcept
    {
        return velocity >= lowVelocity && velocity <= highVelocity;
    }
};

/** Result of parsing one .sfz file. A non-empty error means nothing may be
    loaded: the caller must keep whatever instrument it already had.
*/
struct SfzInstrument
{
    juce::String name;
    juce::File source;
    std::vector<SfzRegion> regions;
    juce::StringArray warnings;
    juce::String error;

    bool ok() const noexcept { return error.isEmpty() && ! regions.empty(); }

    // Highest-priority region for a note/velocity pair, or nullptr. Regions
    // earlier in the file win, matching the SFZ layering convention.
    const SfzRegion* findRegion (int note, int velocity) const noexcept
    {
        for (const auto& region : regions)
            if (region.coversKey (note) && region.coversVelocity (velocity))
                return &region;
        return nullptr;
    }
};

/** Strict, side-effect-free .sfz reader for the frozen subset in
    docs/SFZ_SUBSET.md. Unknown opcodes are ignored with one warning each;
    unsupported headers are skipped wholesale. Nothing is ever written.
*/
class SfzParser
{
public:
    static constexpr int maximumFileBytes = 2 * 1024 * 1024;
    static constexpr int maximumRegions = 512;
    static constexpr int maximumTextLength = 4 * 1024 * 1024;

    /** Reads the file and resolves every sample path against its directory.
        Any missing sample, path escape, unreadable WAV or malformed value makes
        the whole instrument invalid: partial loads are never returned.
    */
    static SfzInstrument parse (const juce::File& sfzFile);

    /** Parses text directly. Used by the tests and by the file entry point. */
    static SfzInstrument parseText (const juce::String& text, const juce::File& baseDirectory);

    /** The frozen opcode lists, exposed so the documentation test can prove the
        reader and docs/SFZ_SUBSET.md never drift apart.
    */
    static juce::StringArray supportedOpcodes();
    static juce::StringArray supportedHeaders();
    static juce::StringArray declaredUnsupportedOpcodes();
};
}
