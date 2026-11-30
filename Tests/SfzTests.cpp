#include "SfzInstrument.h"

#include <JuceHeader.h>

#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
using anyvoc::SfzInstrument;
using anyvoc::SfzParser;

void require (bool condition, const std::string& message)
{
    if (! condition) throw std::runtime_error (message);
}

// An isolated instrument folder holding real WAV files, so the reader is tested
// against actual decoders rather than a mock.
struct Sandbox
{
    Sandbox()
        : root (juce::File::getSpecialLocation (juce::File::tempDirectory)
                    .getNonexistentChildFile ("Anyvoc-SfzTests", {}, false))
    {
        require (root.createDirectory().wasOk(), "Could not create the instrument folder");
    }
    ~Sandbox() { root.deleteRecursively(); }

    juce::File root;

    juce::File writeWav (const juce::String& relative, int frames = 4096, double rate = 48000.0,
                         int channels = 1, double frequency = 220.0)
    {
        const auto file = root.getChildFile (relative);
        require (file.getParentDirectory().createDirectory().wasOk(), "Could not create the sample folder");
        file.deleteFile();
        std::unique_ptr<juce::FileOutputStream> stream (file.createOutputStream());
        require (stream != nullptr, "Could not open a sample for writing");
        juce::WavAudioFormat format;
        std::unique_ptr<juce::AudioFormatWriter> writer (
            format.createWriterFor (stream.get(), rate, channels, 24, {}, 0));
        require (writer != nullptr, "Could not create the WAV writer");
        stream.release();
        juce::AudioBuffer<float> audio (channels, frames);
        for (int channel = 0; channel < channels; ++channel)
        {
            auto* data = audio.getWritePointer (channel);
            for (int i = 0; i < frames; ++i)
                data[i] = 0.5f * std::sin (juce::MathConstants<double>::twoPi * frequency * i / rate);
        }
        require (writer->writeFromAudioSampleBuffer (audio, 0, frames), "Could not write the sample");
        writer.reset();
        return file;
    }

    juce::File writeText (const juce::String& name, const juce::String& text)
    {
        const auto file = root.getChildFile (name);
        require (file.replaceWithText (text), "Could not write the instrument file");
        return file;
    }

    SfzInstrument parse (const juce::String& text)
    {
        return SfzParser::parseText (text, root);
    }
};

void expectError (const juce::String& text, const juce::String& fragment, Sandbox& sandbox)
{
    const auto instrument = sandbox.parse (text);
    require (! instrument.ok(), "Expected the instrument to be rejected");
    require (instrument.error.containsIgnoreCase (fragment),
             "Expected an error mentioning '" + fragment.toStdString() + "', got '"
                 + instrument.error.toStdString() + "'");
}

void testMinimalRegionAndInheritance()
{
    Sandbox sandbox;
    sandbox.writeWav ("samples/low.wav");
    sandbox.writeWav ("samples/high.wav");
    const auto instrument = sandbox.parse (
        "<control> default_path=samples\n"
        "<global> ampeg_attack=0.01 ampeg_release=0.4 pan=-50\n"
        "<group> lovel=1 hivel=64\n"
        "<region> sample=low.wav lokey=0 hikey=59 pitch_keycenter=60 tune=-12\n"
        "<group> lovel=65 hivel=127\n"
        "<region> sample=high.wav lokey=60 hikey=127\n");
    require (instrument.ok(), "A minimal two-region instrument must load: " + instrument.error.toStdString());
    require (instrument.regions.size() == 2, "Expected exactly two regions");
    const auto& low = instrument.regions[0];
    require (low.lowKey == 0 && low.highKey == 59, "The low region kept the wrong key span");
    require (low.lowVelocity == 1 && low.highVelocity == 64, "The low region lost its group velocity span");
    require (low.sampleName == "low", "The low region name should come from the file");
    require (std::abs (low.tuneCents + 12.0f) < 1.0e-4f, "tune was not applied");
    require (std::abs (low.ampegAttack - 0.01f) < 1.0e-6f, "The global attack was not inherited");
    require (std::abs (low.pan + 0.5f) < 1.0e-6f, "pan=-50 should map to -0.5");
    require (low.pitchKeyCenter == 60, "pitch_keycenter did not survive");
    const auto& high = instrument.regions[1];
    require (high.lowVelocity == 65 && high.highVelocity == 127, "The high region kept the wrong velocity span");
    require (high.tuneCents == 0.0f, "The second region must not inherit the first one's tune");
    require (instrument.findRegion (59, 32) == &low, "Note 59 at velocity 32 belongs to the low region");
    require (instrument.findRegion (60, 96) == &high, "Note 60 at velocity 96 belongs to the high region");
    require (instrument.findRegion (59, 96) == nullptr, "Note 59 at velocity 96 matches nothing");
    require (instrument.warnings.isEmpty(), "A fully supported file must not warn");
}

void testOverlapPrecedenceAndImplicitRegions()
{
    Sandbox sandbox;
    sandbox.writeWav ("a.wav");
    sandbox.writeWav ("b.wav");
    const auto instrument = sandbox.parse (
        "sample=a.wav key=60\n"
        "sample=b.wav key=60\n");
    require (instrument.ok(), "An implicit region file must load: " + instrument.error.toStdString());
    require (instrument.regions.size() == 2, "Expected two implicit regions");
    require (instrument.findRegion (60, 100) == &instrument.regions[0],
             "The first matching region must win");
    require (instrument.regions[0].lowKey == 60 && instrument.regions[0].highKey == 60,
             "key= must pin both ends of the span");
}

void testLoopModesAndBounds()
{
    Sandbox sandbox;
    sandbox.writeWav ("loop.wav", 8192);
    const auto looped = sandbox.parse (
        "<region> sample=loop.wav key=60 loop_mode=loop_continuous loop_start=1000 loop_end=6000");
    require (looped.ok(), "A valid loop must load: " + looped.error.toStdString());
    require (looped.regions[0].loop, "loop_continuous must turn looping on");
    require (looped.regions[0].loopStart == 1000 && looped.regions[0].loopEnd == 6000,
             "The loop points did not survive");

    const auto oneShot = sandbox.parse ("<region> sample=loop.wav key=60 loop_mode=one_shot loop_start=10 loop_end=20");
    require (oneShot.ok() && ! oneShot.regions[0].loop, "one_shot must disable looping");

    expectError ("<region> sample=loop.wav key=60 loop_mode=loop_continuous loop_start=6000 loop_end=1000",
                 "loop_start", sandbox);
    expectError ("<region> sample=loop.wav key=60 loop_mode=loop_continuous loop_start=1000 loop_end=999999",
                 "outside", sandbox);
    expectError ("<region> sample=loop.wav key=60 loop_mode=sideways", "loop_mode", sandbox);
}

void testPathSafetyAndMissingSamples()
{
    Sandbox sandbox;
    sandbox.writeWav ("safe.wav");
    expectError ("<region> sample=../escape.wav key=60", "leaves the instrument folder", sandbox);
    expectError ("<region> sample=C:\\Windows\\win.wav key=60", "leaves the instrument folder", sandbox);
    expectError ("<region> sample=/etc/passwd key=60", "leaves the instrument folder", sandbox);
    expectError ("<region> sample=back\\..\\down.wav key=60", "leaves the instrument folder", sandbox);
    expectError ("<region> sample=missing.wav key=60", "missing", sandbox);
    expectError ("<control> default_path=../elsewhere\n<region> sample=safe.wav key=60",
                 "default_path", sandbox);

    const juce::File text (sandbox.writeText ("broken.wav.sfz", "not actually audio"));
    sandbox.writeText ("bad.wav", "not a wave file");
    const auto instrument = sandbox.parse ("<region> sample=bad.wav key=60");
    require (! instrument.ok(), "A non-audio file must be rejected");
    require (instrument.error.containsIgnoreCase ("read as audio"), "Expected a decode error");
    juce::ignoreUnused (text);
}

void testMalformedValuesAndUnknownOpcodes()
{
    Sandbox sandbox;
    sandbox.writeWav ("ok.wav");
    expectError ("<region> sample=ok.wav lokey=200 key=60", "lokey", sandbox);
    expectError ("<region> sample=ok.wav lokey=notanote key=60", "lokey", sandbox);
    expectError ("<region> sample=ok.wav lokey=70 hikey=60", "above hikey", sandbox);
    expectError ("<region> sample=ok.wav lovel=100 hivel=10", "above hivel", sandbox);
    expectError ("<region> sample=ok.wav key=60 pan=500", "pan", sandbox);
    expectError ("<region> sample=ok.wav key=60 volume=abc", "volume", sandbox);
    expectError ("<region> sample=ok.wav key=60 ampeg_attack=-3", "ampeg_attack", sandbox);

    const auto tolerated = sandbox.parse (
        "<region> sample=ok.wav key=60 fil_type=lpf_2p cutoff=800 ampeg_curve=2 nonsense_opcode=7\n");
    require (tolerated.ok(), "Unknown opcodes must be ignored, not fatal: " + tolerated.error.toStdString());
    require (tolerated.warnings.size() == 4, "Each unknown opcode must warn once, got "
                                                 + juce::String (tolerated.warnings.size()).toStdString());
    require (tolerated.warnings.joinIntoString (" ").contains ("fil_type"), "fil_type should be named");
    require (tolerated.warnings.joinIntoString (" ").contains ("nonsense_opcode"),
             "A completely foreign opcode should be named too");

    const auto unknownHeader = sandbox.parse (
        "<effect> type=reverb\n<region> sample=ok.wav key=60");
    require (unknownHeader.ok(), "An unknown header must be skipped: " + unknownHeader.error.toStdString());
    require (unknownHeader.regions.size() == 1, "The skipped header must not become a region");
    require (unknownHeader.warnings.joinIntoString (" ").contains ("effect"),
             "The skipped header must be reported");
}

void testNoteNamesAndComments()
{
    Sandbox sandbox;
    sandbox.writeWav ("names.wav");
    const auto instrument = sandbox.parse (
        "// leading comment\n"
        "<region> sample=names.wav lokey=C2 hikey=C4\n"
        "/* block\n   comment */\n"
        "<region> sample=names.wav key=A#3\n");
    require (instrument.ok(), "Note names must parse: " + instrument.error.toStdString());
    require (instrument.regions[0].lowKey == 36 && instrument.regions[0].highKey == 60,
             "C2..C4 should be 36..60");
    require (instrument.regions[1].lowKey == 58 && instrument.regions[1].highKey == 58,
             "A#3 should be 58");
}

void testFileEntryPointAndLimits()
{
    Sandbox sandbox;
    sandbox.writeWav ("file.wav");
    const auto instrumentFile = sandbox.writeText (
        "limits.sfz", "<control> default_path=.\n<region> sample=file.wav key=60\n");
    const auto instrument = SfzParser::parse (instrumentFile);
    require (instrument.ok(), "The file entry point must load a valid instrument: " + instrument.error.toStdString());
    require (instrument.name == "limits", "The instrument name should be the file stem");
    require (instrument.source == instrumentFile, "The source file must be recorded");

    const auto missing = SfzParser::parse (sandbox.root.getChildFile ("absent.sfz"));
    require (! missing.ok() && missing.error.containsIgnoreCase ("does not exist"),
             "A missing instrument must be reported, not thrown");

    const auto empty = SfzParser::parse (sandbox.writeText ("empty.sfz", ""));
    require (! empty.ok(), "An empty instrument must be rejected");

    // 513 regions exceed the hard cap.
    juce::String many;
    for (int i = 0; i < 600; ++i)
        many << "<region> sample=file.wav key=60\n";
    const auto oversized = sandbox.parse (many);
    require (! oversized.ok() && oversized.error.containsIgnoreCase ("512"),
             "More than 512 regions must be rejected");

    const auto noRegion = sandbox.parse ("<control> default_path=.\n<global> ampeg_attack=0.1\n");
    require (! noRegion.ok() && noRegion.error.containsIgnoreCase ("region"),
             "An instrument without regions must be rejected");
}

void testDocumentedOpcodeListMatchesTheReader()
{
    // docs/SFZ_SUBSET.md is the frozen contract. Every opcode it lists must be
    // accepted by the reader, so this stays a single source of truth.
    const auto documented = juce::StringArray { "sample", "default_path", "lokey", "hikey", "key",
                                                "lovel", "hivel", "vel", "pitch_keycenter", "keycenter",
                                                "loop_mode", "loop_start", "loop_end",
                                                "tune", "tune_up", "tune_down", "volume", "pan",
                                                "ampeg_attack", "ampeg_decay", "ampeg_sustain",
                                                "ampeg_release" };
    const auto supported = SfzParser::supportedOpcodes();
    require (supported.size() == documented.size(),
             "The documented opcode count and the reader drifted apart");
    for (const auto& name : documented)
        require (supported.contains (name), "The reader is missing the documented opcode " + name.toStdString());

    const auto headers = juce::StringArray { "control", "global", "group", "region" };
    require (SfzParser::supportedHeaders() == headers, "The documented header list drifted");

    const auto ignored = SfzParser::declaredUnsupportedOpcodes();
    require (ignored.size() > 20, "The frozen ignore list should be explicit, not empty");
    for (const auto& name : ignored)
        require (! supported.contains (name), "An opcode cannot be both supported and ignored: " + name.toStdString());
}
}

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    const std::vector<std::pair<const char*, std::function<void()>>> tests {
        { "Minimal region, inheritance and key/velocity lookup", testMinimalRegionAndInheritance },
        { "Overlapping regions, implicit headers and precedence", testOverlapPrecedenceAndImplicitRegions },
        { "Loop modes, loop bounds and rejected loop values", testLoopModesAndBounds },
        { "Path traversal, missing samples and undecodable audio", testPathSafetyAndMissingSamples },
        { "Malformed values, unknown opcodes and unknown headers", testMalformedValuesAndUnknownOpcodes },
        { "Note names and comment stripping", testNoteNamesAndComments },
        { "File entry point, empty files and hard limits", testFileEntryPointAndLimits },
        { "Documented opcode list matches the reader", testDocumentedOpcodeListMatchesTheReader },
    };
    int failures = 0;
    int count = 0;
    for (const auto& test : tests)
    {
        ++count;
        try
        {
            test.second();
            std::cout << "PASS " << test.first << '\n';
        }
        catch (const std::exception& error)
        {
            ++failures;
            std::cerr << "FAIL " << test.first << ": " << error.what() << '\n';
        }
    }
    std::cout << "SFZ validation: " << count << " cases, " << failures << " failure(s)" << std::endl;
    return failures == 0 ? 0 : 1;
}
