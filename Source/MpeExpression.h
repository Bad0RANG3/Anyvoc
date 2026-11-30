#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace anyvoc
{
/* MPE (MIDI Polyphonic Expression) splits the sixteen channels into a lower
   zone, whose master channel carries the normal channel-wide messages, and a
   set of member channels that each own one note and its own expression. The
   upper zone mirrors that at the top of the channel range, so a controller can
   play two independent halves of the keyboard.

   Nothing here allocates and nothing here reads a clock: the engine keeps one
   MpeNoteExpression inside each voice, which is cleared by the same
   Voice {} reset that already clears the envelopes, so a reused voice can
   never inherit the expression of the note it replaced. */

inline constexpr int mpeMaximumMemberChannels = 15;
inline constexpr int mpeLowerMasterChannel = 1;
inline constexpr int mpeUpperMasterChannel = 16;

// Per-note pitch bend ranges the panel offers. A member channel bends one note
// by this many semitones at full deflection, which is what makes MPE
// expressive: the master channel keeps the usual two semitones.
inline constexpr int mpeBendRangeCount = 4;
inline constexpr int mpeDefaultBendRange = 2; // index into mpeBendRangeSemitones == 48
inline constexpr int mpeBendRangeSemitones (int choice)
{
    switch (std::clamp (choice, 0, mpeBendRangeCount - 1))
    {
        case 0:  return 12;
        case 1:  return 24;
        case 3:  return 96;
        default: return 48;
    }
}

inline constexpr int mpeBendRangeIndex (int semitones)
{
    switch (semitones)
    {
        case 12: return 0;
        case 24: return 1;
        case 96: return 3;
        default: return mpeDefaultBendRange;
    }
}

/* Where each channel sits. Member channels are counted from the master
   outwards, so a lower zone of four members owns channels 2..5 and an upper
   zone of four owns 12..15. A channel claimed by neither zone is a plain MIDI
   1.0 channel and behaves exactly as it always did. */
struct MpeZones
{
    int lowerMembers = 0; // 0..15, channels 2 .. 1+lowerMembers
    int upperMembers = 0; // 0..15, channels 16-upperMembers .. 15

    bool enabled() const noexcept { return lowerMembers > 0 || upperMembers > 0; }
    bool isValid() const noexcept
    {
        return lowerMembers >= 0 && lowerMembers <= mpeMaximumMemberChannels
            && upperMembers >= 0 && upperMembers <= mpeMaximumMemberChannels
            && lowerMembers + upperMembers <= mpeMaximumMemberChannels;
    }
    bool isLowerMember (int channel) const noexcept
    {
        return channel >= 2 && channel <= 1 + lowerMembers;
    }
    bool isUpperMember (int channel) const noexcept
    {
        return channel >= mpeUpperMasterChannel - upperMembers && channel <= 15;
    }
    bool isMember (int channel) const noexcept
    {
        return isLowerMember (channel) || isUpperMember (channel);
    }
    int memberCount() const noexcept { return lowerMembers + upperMembers; }
};

inline MpeZones sanitiseMpeZones (MpeZones zones)
{
    zones.lowerMembers = std::clamp (zones.lowerMembers, 0, mpeMaximumMemberChannels);
    zones.upperMembers = std::clamp (zones.upperMembers, 0, mpeMaximumMemberChannels);
    if (zones.lowerMembers + zones.upperMembers > mpeMaximumMemberChannels)
        zones.upperMembers = mpeMaximumMemberChannels - zones.lowerMembers;
    return zones;
}

/* One note's expression. Bend is bipolar (-1..1); slide (CC 74) and pressure
   (channel aftertouch) are unipolar (0..1). The defaults are the values a note
   that has received nothing yet must read: centred bend, no slide, no press. */
struct MpeNoteExpression
{
    float bend = 0.0f;
    float slide = 0.0f;
    float pressure = 0.0f;

    bool operator== (const MpeNoteExpression& other) const noexcept
    {
        return bend == other.bend && slide == other.slide && pressure == other.pressure;
    }
    bool operator!= (const MpeNoteExpression& other) const noexcept { return ! (*this == other); }
};

inline MpeNoteExpression sanitiseMpeExpression (MpeNoteExpression expression)
{
    expression.bend = std::isfinite (expression.bend)
        ? std::clamp (expression.bend, -1.0f, 1.0f) : 0.0f;
    expression.slide = std::isfinite (expression.slide)
        ? std::clamp (expression.slide, 0.0f, 1.0f) : 0.0f;
    expression.pressure = std::isfinite (expression.pressure)
        ? std::clamp (expression.pressure, 0.0f, 1.0f) : 0.0f;
    return expression;
}

/* MIDI 1.0 encodes a fourteen-bit bend centred on 8192 and a seven-bit
   controller/aftertouch value. Both converters keep the sign and the exact
   endpoint, so a controller that sends 0 and 16383 reaches -1 and +1. */
inline float mpeBendFromFourteenBit (int value) noexcept
{
    return std::clamp ((static_cast<float> (std::clamp (value, 0, 16383)) - 8192.0f) / 8191.0f, -1.0f, 1.0f);
}

inline float mpeUnitFromSevenBit (int value) noexcept
{
    return static_cast<float> (std::clamp (value, 0, 127)) / 127.0f;
}
}
