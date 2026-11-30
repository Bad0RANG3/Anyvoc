#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace anyvoc
{
// One entry of a clip. Times are counted in quarter notes from the clip start,
// so a clip keeps its musical shape whatever tempo the host runs at. A clip is
// an immutable snapshot: editing builds a new one and publishes it, which is
// what lets the audio thread read a clip without a lock and what lets Undo put
// the previous one back by pointer.
struct ClipNote
{
    double startPpq = 0.0;   // 0 .. clip length
    double lengthPpq = 0.25; // > 0
    int channel = 1;         // 1 .. 16
    int pitch = 60;          // 0 .. 127
    float velocity = 0.8f;   // 0 .. 1

    bool operator== (const ClipNote& other) const noexcept
    {
        return startPpq == other.startPpq && lengthPpq == other.lengthPpq
            && channel == other.channel && pitch == other.pitch && velocity == other.velocity;
    }
    bool operator!= (const ClipNote& other) const noexcept { return ! operator== (other); }
};

// A 512-note ceiling keeps the sounding table (8 words) and every query fixed
// size, so nothing in this module allocates on the audio thread.
inline constexpr int clipMaximumNotes = 512;
inline constexpr double clipMaximumLengthPpq = 256.0; // 64 bars of four beats
inline constexpr double clipMinimumLengthPpq = 0.25;

class ClipTimeline
{
public:
    // Returns null when the notes or the length cannot describe a clip. Callers
    // treat null as "no clip", which is the same thing an empty clip sounds like.
    static std::shared_ptr<const ClipTimeline> create (std::vector<ClipNote> notes,
                                                      double lengthPpq,
                                                      juce::String name = {})
    {
        if (! std::isfinite (lengthPpq) || lengthPpq < clipMinimumLengthPpq || lengthPpq > clipMaximumLengthPpq)
            return {};
        if (static_cast<int> (notes.size()) > clipMaximumNotes)
            return {};

        for (auto& note : notes)
        {
            if (! std::isfinite (note.startPpq) || ! std::isfinite (note.lengthPpq)
                || ! std::isfinite (note.velocity))
                return {};
            note.channel = juce::jlimit (1, 16, note.channel);
            note.pitch = juce::jlimit (0, 127, note.pitch);
            note.velocity = juce::jlimit (0.0f, 1.0f, note.velocity);
            // A note that would begin past the end of the clip is not part of it.
            if (note.startPpq < 0.0 || note.startPpq >= lengthPpq - 1.0e-9)
                return {};
            note.lengthPpq = juce::jlimit (1.0e-6, lengthPpq - note.startPpq, note.lengthPpq);
        }

        std::stable_sort (notes.begin(), notes.end(), [] (const ClipNote& a, const ClipNote& b)
        {
            if (a.startPpq != b.startPpq) return a.startPpq < b.startPpq;
            if (a.pitch != b.pitch) return a.pitch < b.pitch;
            return a.channel < b.channel;
        });

        return std::shared_ptr<const ClipTimeline> (new ClipTimeline (std::move (notes), lengthPpq, std::move (name)));
    }

    const std::vector<ClipNote>& notes() const noexcept { return noteList; }
    int noteCount() const noexcept { return static_cast<int> (noteList.size()); }
    double lengthPpq() const noexcept { return length; }
    const juce::String& name() const noexcept { return clipName; }
    bool isEmpty() const noexcept { return noteList.empty(); }

    // Byte estimate for the history budget: the note vector is the whole object.
    size_t storedBytes() const noexcept
    {
        return sizeof (ClipTimeline) + noteList.capacity() * sizeof (ClipNote)
            + static_cast<size_t> (clipName.getNumBytesAsUTF8());
    }

    bool sameContent (const ClipTimeline& other) const
    {
        return length == other.length && clipName == other.clipName && noteList == other.noteList;
    }

    // The scheduler and the editor both need the note that ends first from a
    // given point; keeping that search here means one implementation, not two.
    static double wrappedPpq (double ppq, double lengthPpq) noexcept
    {
        if (! std::isfinite (ppq) || lengthPpq <= 0.0)
            return 0.0;
        double wrapped = std::fmod (ppq, lengthPpq);
        if (wrapped < 0.0) wrapped += lengthPpq;
        return wrapped;
    }

private:
    ClipTimeline (std::vector<ClipNote> notesIn, double lengthIn, juce::String nameIn)
        : noteList (std::move (notesIn)), length (lengthIn), clipName (std::move (nameIn)) {}

    std::vector<ClipNote> noteList;
    double length = 4.0;
    juce::String clipName;
};

// Turns a clip into note-ons and note-offs for a stream of playhead windows.
// Every window is compared against what the clip says should be sounding, so a
// seek, a loop wrap or a stopped transport is handled by handing the scheduler
// the new window (or calling reset), never by trusting a sample counter.
class ClipScheduler
{
public:
    static constexpr int words = (clipMaximumNotes + 63) / 64;

    void reset() noexcept { sounding.fill (0u); }

    bool isSounding (int noteIndex) const noexcept
    {
        if (noteIndex < 0 || noteIndex >= clipMaximumNotes) return false;
        return ((sounding[static_cast<size_t> (noteIndex / 64)] >> (noteIndex % 64)) & 1u) != 0u;
    }

    int soundingCount() const noexcept
    {
        int total = 0;
        for (const auto word : sounding)
            for (auto bits = word; bits != 0u; bits &= bits - 1u) ++total;
        return total;
    }

    static int sampleOffset (double ppq, double fromPpq, double ppqPerSample, int maximumSample) noexcept
    {
        if (! (ppqPerSample > 0.0) || ! std::isfinite (ppq) || ! std::isfinite (fromPpq))
            return 0;
        const double offset = (ppq - fromPpq) / ppqPerSample;
        if (! std::isfinite (offset)) return 0;
        return juce::jlimit (0, juce::jmax (0, maximumSample), static_cast<int> (std::llround (offset)));
    }

    // Renders the clip-local window [fromPpq, toPpq) into output. `note-ons`
    // whose start falls inside the window are emitted in pitch order; a note
    // that ran out while the window was elsewhere is released at the first
    // sample of this one, so a skipped block never leaves it sounding.
    void render (const ClipTimeline& clip, double fromPpq, double toPpq, double ppqPerSample,
                 int maximumSample, juce::MidiBuffer& output) noexcept
    {
        const auto& list = clip.notes();
        const int count = juce::jmin (static_cast<int> (list.size()), clipMaximumNotes);
        const double end = juce::jmax (fromPpq, toPpq);

        // Offs first: a note that ends inside this window must release before a
        // new note on the same pitch starts, or the engine hears them swapped.
        for (int index = 0; index < count; ++index)
        {
            if (! isSounding (index)) continue;
            const auto& note = list[static_cast<size_t> (index)];
            const double noteEnd = juce::jmin (clip.lengthPpq(), note.startPpq + note.lengthPpq);
            if (noteEnd >= end) continue;
            const int offset = noteEnd <= fromPpq
                ? 0
                : sampleOffset (noteEnd, fromPpq, ppqPerSample, maximumSample);
            output.addEvent (juce::MidiMessage::noteOff (note.channel, note.pitch), offset);
            sounding[static_cast<size_t> (index / 64)] &= ~(std::uint64_t (1) << (index % 64));
        }

        for (int index = 0; index < count; ++index)
        {
            if (isSounding (index)) continue;
            const auto& note = list[static_cast<size_t> (index)];
            if (note.startPpq < fromPpq || note.startPpq >= end) continue;
            const int offset = sampleOffset (note.startPpq, fromPpq, ppqPerSample, maximumSample);
            output.addEvent (juce::MidiMessage::noteOn (note.channel, note.pitch, note.velocity), offset);
            sounding[static_cast<size_t> (index / 64)] |= (std::uint64_t (1) << (index % 64));
        }
    }

    // Releases everything the scheduler believes is sounding. Used for a seek, a
    // loop wrap and every stop; it is also what a panic path calls.
    void releaseAll (const ClipTimeline& clip, int samplePosition, juce::MidiBuffer& output) noexcept
    {
        const auto& list = clip.notes();
        const int count = juce::jmin (static_cast<int> (list.size()), clipMaximumNotes);
        for (int index = 0; index < count; ++index)
        {
            if (! isSounding (index)) continue;
            const auto& note = list[static_cast<size_t> (index)];
            output.addEvent (juce::MidiMessage::noteOff (note.channel, note.pitch), juce::jmax (0, samplePosition));
        }
        reset();
    }

private:
    std::array<std::uint64_t, words> sounding {};
};

// The note-ownership table. An internally generated note is claimed by whoever
// started it (the arp, a clip, the on-screen keyboard) and a note-off is only
// emitted when the last claim on that channel and pitch goes away. Without it a
// clip and the arp both holding one key would emit two note-ons and one
// note-off, and the other voice would hang.
//
// Host MIDI never claims: it is passed through untouched, so a claim table here
// can never mute a key the player is holding at the keyboard or in the DAW.
class NoteOwnership
{
public:
    enum Owner : int { arpeggiator = 0, clip = 1, ownerCount = 2 };

    void reset() noexcept { keys.fill ({}); }

    // True when this claim should sound the note. A second owner on the same key
    // joins silently and inherits the release.
    bool claim (Owner owner, int channel, int pitch, float velocity) noexcept
    {
        auto* entry = find (channel, pitch);
        if (entry == nullptr) return false;
        const auto bit = static_cast<std::uint8_t> (1u << static_cast<int> (owner));
        const bool first = entry->owners == 0;
        entry->owners = static_cast<std::uint8_t> (entry->owners | bit);
        if (first) entry->velocity = velocity;
        return first;
    }

    // True when releasing this claim silenced the key, in which case the caller
    // must emit the note-off. A release by an owner that never claimed the key
    // is a no-op rather than a stray note-off.
    bool release (Owner owner, int channel, int pitch) noexcept
    {
        auto* entry = find (channel, pitch);
        if (entry == nullptr) return false;
        const auto bit = static_cast<std::uint8_t> (1u << static_cast<int> (owner));
        if ((entry->owners & bit) == 0) return false;
        entry->owners = static_cast<std::uint8_t> (entry->owners & ~bit);
        return entry->owners == 0;
    }

    bool holds (Owner owner, int channel, int pitch) const noexcept
    {
        const auto* entry = find (channel, pitch);
        if (entry == nullptr) return false;
        return (entry->owners & static_cast<std::uint8_t> (1u << static_cast<int> (owner))) != 0;
    }

    bool sounding (int channel, int pitch) const noexcept
    {
        const auto* entry = find (channel, pitch);
        return entry != nullptr && entry->owners != 0;
    }

    int soundingCount() const noexcept
    {
        int total = 0;
        for (const auto& entry : keys) if (entry.owners != 0) ++total;
        return total;
    }

    // Emits a note-off for every key this owner still holds, and forgets them.
    // A key another owner also holds keeps sounding under that owner.
    void releaseOwner (Owner owner, juce::MidiBuffer& output, int samplePosition) noexcept
    {
        const auto bit = static_cast<std::uint8_t> (1u << static_cast<int> (owner));
        for (size_t slot = 0; slot < keys.size(); ++slot)
        {
            auto& entry = keys[slot];
            if ((entry.owners & bit) == 0) continue;
            entry.owners = static_cast<std::uint8_t> (entry.owners & ~bit);
            if (entry.owners != 0) continue;
            output.addEvent (juce::MidiMessage::noteOff (static_cast<int> (slot / 128) + 1,
                                                         static_cast<int> (slot % 128)),
                             juce::jmax (0, samplePosition));
        }
    }

private:
    struct Entry { std::uint8_t owners = 0; float velocity = 0.0f; };

    static bool valid (int channel, int pitch) noexcept
    {
        return juce::isPositiveAndBelow (channel - 1, 16) && juce::isPositiveAndBelow (pitch, 128);
    }
    Entry* find (int channel, int pitch) noexcept
    {
        if (! valid (channel, pitch)) return nullptr;
        return &keys[static_cast<size_t> ((channel - 1) * 128 + pitch)];
    }
    const Entry* find (int channel, int pitch) const noexcept
    {
        if (! valid (channel, pitch)) return nullptr;
        return &keys[static_cast<size_t> ((channel - 1) * 128 + pitch)];
    }

    std::array<Entry, 16 * 128> keys {};
};
} // namespace anyvoc
