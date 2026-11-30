#pragma once

#include <JuceHeader.h>

namespace anyvoc
{
/** Immutable stereo/mono source audio. Construct and publish off the audio thread. */
struct SampleData
{
    double sampleRate = 48000.0;
    juce::AudioBuffer<float> audio;
};
}
