#include "SfzInstrument.h"

#include <cmath>
#include <map>

namespace anyvoc
{
namespace
{
constexpr int lowestNote = 0, highestNote = 127;

bool parseInteger (const juce::String& text, juce::int64& value)
{
    const auto trimmed = text.trim();
    if (trimmed.isEmpty()) return false;
    juce::int64 parsed = 0;
    for (auto character : trimmed)
    {
        if (character < '0' || character > '9') return false;
        parsed = parsed * 10 + (character - '0');
        if (parsed > 0x7fffffff) return false;
    }
    value = parsed;
    return true;
}

bool parseDouble (const juce::String& text, double& value)
{
    const auto trimmed = text.trim();
    if (trimmed.isEmpty()) return false;
    // Reject anything getDoubleValue() would silently truncate.
    for (auto character : trimmed)
        if (! (juce::CharacterFunctions::isDigit (character) || character == '-' || character == '+'
               || character == '.' || character == 'e' || character == 'E'))
            return false;
    if (trimmed == "-" || trimmed == "+" || trimmed == ".") return false;
    const auto parsed = trimmed.getDoubleValue();
    if (! std::isfinite (parsed)) return false;
    value = parsed;
    return true;
}

// SFZ allows either a MIDI number or a note name such as C4, A#3 or Bb-1.
bool parseKey (const juce::String& text, int& key)
{
    juce::int64 number = 0;
    if (parseInteger (text, number))
    {
        if (number < lowestNote || number > highestNote) return false;
        key = static_cast<int> (number);
        return true;
    }
    const auto name = text.trim().toUpperCase();
    if (name.length() < 2 || name.length() > 4) return false;
    static constexpr int semitones[] { 0, 2, 4, 5, 7, 9, 11 };
    const int letter = juce::String ("CDEFGAB").indexOfChar (name[0]);
    if (letter < 0) return false;
    int offset = semitones[letter];
    int position = 1;
    if (position < name.length() && (name[position] == '#' || name[position] == 'b' || name[position] == 'B'))
    {
        offset += name[position] == '#' ? 1 : -1;
        ++position;
    }
    auto octaveText = name.substring (position);
    const bool negative = octaveText.startsWithChar ('-');
    if (negative) octaveText = octaveText.substring (1);
    juce::int64 octave = 0;
    if (octaveText.isEmpty() || ! parseInteger (octaveText, octave)) return false;
    if (negative) octave = -octave;
    const auto result = (octave + 1) * 12 + offset;
    if (result < lowestNote || result > highestNote) return false;
    key = static_cast<int> (result);
    return true;
}

// // and /* */ comments, but only outside quotes and only where a comment can
// start, so a path such as "samples//kick.wav" survives intact.
juce::String stripComments (const juce::String& text)
{
    juce::String result;
    bool inLine = false, inBlock = false, inQuote = false;
    const auto commentAllowed = [&result]
    {
        if (result.isEmpty()) return true;
        const auto last = result[result.length() - 1];
        return juce::CharacterFunctions::isWhitespace (last);
    };
    for (int i = 0; i < text.length(); ++i)
    {
        const auto character = text[i];
        const auto next = i + 1 < text.length() ? text[i + 1] : juce::juce_wchar (0);
        if (inBlock)
        {
            if (character == '*' && next == '/') { inBlock = false; ++i; }
            continue;
        }
        if (inLine)
        {
            if (character == '\n') { inLine = false; result += character; }
            continue;
        }
        if (! inQuote && character == '/' && commentAllowed())
        {
            if (next == '/') { inLine = true; ++i; continue; }
            if (next == '*') { inBlock = true; ++i; continue; }
        }
        if (character == '"') inQuote = ! inQuote;
        result += character;
    }
    return result;
}

bool readableAudio (const juce::File& file, int& sampleRate, juce::int64& length, juce::String& error)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
    {
        error = "the sample could not be read as audio: " + file.getFileName();
        return false;
    }
    if (reader->lengthInSamples < 2 || reader->lengthInSamples > 48000LL * 20LL)
    {
        error = "the sample must hold between 2 frames and 20 seconds: " + file.getFileName();
        return false;
    }
    if (reader->numChannels < 1 || reader->numChannels > 2)
    {
        error = "the sample must be mono or stereo: " + file.getFileName();
        return false;
    }
    if (reader->sampleRate < 8000.0 || reader->sampleRate > 192000.0)
    {
        error = "the sample rate must be between 8 kHz and 192 kHz: " + file.getFileName();
        return false;
    }
    sampleRate = static_cast<int> (std::lround (reader->sampleRate));
    length = reader->lengthInSamples;
    return true;
}

// A region path may not climb out of the instrument directory in any form.
bool safeRelativePath (const juce::String& raw)
{
    if (raw.isEmpty()) return false;
    if (raw.contains ("..")) return false;
    if (raw.startsWithChar ('/') || raw.startsWithChar ('\\')) return false;
    if (raw.length() > 1 && raw[1] == ':') return false;
    return true;
}

// One token from the file: a header keyword or a name=value opcode, in order.
struct Token
{
    bool isHeader = false;
    juce::String header; // Set on every token: the header it belongs to.
    juce::String name, value;
};

std::vector<Token> tokenise (const juce::String& text)
{
    std::vector<Token> result;
    juce::String header ("region");
    juce::String buffer;
    bool quoted = false;
    const auto flush = [&]
    {
        if (buffer.isEmpty()) return;
        if (buffer.startsWithChar ('<') && buffer.endsWithChar ('>'))
        {
            header = buffer.substring (1, buffer.length() - 1).trim().toLowerCase();
            Token token;
            token.isHeader = true;
            token.header = header;
            result.push_back (token);
        }
        else if (buffer.containsChar ('='))
        {
            const auto name = buffer.upToFirstOccurrenceOf ("=", false, false).trim().toLowerCase();
            const auto value = buffer.fromFirstOccurrenceOf ("=", false, false).trim().unquoted();
            if (name.isNotEmpty())
            {
                Token token;
                token.header = header;
                token.name = name;
                token.value = value;
                result.push_back (token);
            }
        }
        buffer.clear();
    };
    for (auto character : text)
    {
        if (character == '"')
        {
            quoted = ! quoted;
            buffer += character;
            continue;
        }
        if (! quoted && juce::CharacterFunctions::isWhitespace (character))
        {
            flush();
            continue;
        }
        buffer += character;
    }
    flush();
    return result;
}
}

juce::StringArray SfzParser::supportedHeaders()
{
    return { "control", "global", "group", "region" };
}

juce::StringArray SfzParser::supportedOpcodes()
{
    return { "sample", "default_path", "lokey", "hikey", "key",
             "lovel", "hivel", "vel", "pitch_keycenter", "keycenter",
             "loop_mode", "loop_start", "loop_end",
             "tune", "tune_up", "tune_down", "volume", "pan",
             "ampeg_attack", "ampeg_decay", "ampeg_sustain", "ampeg_release" };
}

juce::StringArray SfzParser::declaredUnsupportedOpcodes()
{
    // Frozen list of names this reader recognises and deliberately ignores. Any
    // other name is ignored too, with one warning, so a foreign library still
    // loads but the user can see what was dropped.
    return { "sample_quality", "ampeg_curve", "ampeg_veltrack", "ampeg_hold", "ampeg_delay",
             "fil_type", "cutoff", "resonance", "loop_crossfade", "seq_length", "seq_position",
             "group", "off_by", "off_mode", "trigger", "sw_last", "sw_label",
             "lfo01_freq", "eg01_attack", "pitcheg_attack", "amp_veltrack",
             "effect1", "effect2", "output", "gain", "width", "position",
             "start", "end", "offset" };
}

SfzInstrument SfzParser::parse (const juce::File& sfzFile)
{
    SfzInstrument instrument;
    instrument.source = sfzFile;
    instrument.name = sfzFile.getFileNameWithoutExtension();
    if (! sfzFile.existsAsFile())
    {
        instrument.error = "The instrument file does not exist.";
        return instrument;
    }
    if (sfzFile.getSize() <= 0 || sfzFile.getSize() > maximumFileBytes)
    {
        instrument.error = "The instrument file must be between 1 byte and 2 MB.";
        return instrument;
    }
    const auto text = sfzFile.loadFileAsString();
    if (text.isEmpty() || text.length() > maximumTextLength)
    {
        instrument.error = "The instrument text could not be read.";
        return instrument;
    }
    auto parsed = parseText (text, sfzFile.getParentDirectory());
    parsed.source = sfzFile;
    parsed.name = sfzFile.getFileNameWithoutExtension();
    return parsed;
}

SfzInstrument SfzParser::parseText (const juce::String& rawText, const juce::File& baseDirectory)
{
    SfzInstrument instrument;
    instrument.name = baseDirectory.getFileName();
    if (rawText.length() > maximumTextLength)
    {
        instrument.error = "The instrument text is longer than 4 MB.";
        return instrument;
    }

    const auto tokens = tokenise (stripComments (rawText));
    const auto supported = supportedOpcodes();
    const auto headers = supportedHeaders();

    std::map<juce::String, juce::String> control, global, group;
    std::vector<std::map<juce::String, juce::String>> regions;

    for (const auto& token : tokens)
    {
        if (! headers.contains (token.header))
        {
            const auto message = "Ignored unknown header <" + token.header + ">.";
            if (! instrument.warnings.contains (message)) instrument.warnings.add (message);
            continue;
        }
        if (! supported.contains (token.name) && ! token.isHeader)
        {
            const auto message = "Ignored opcode <" + token.name + ">.";
            if (! instrument.warnings.contains (message)) instrument.warnings.add (message);
            continue;
        }
        if (token.header == "control") { control[token.name] = token.value; continue; }
        if (token.header == "global") { global[token.name] = token.value; continue; }
        if (token.header == "group") { group[token.name] = token.value; continue; }

        // Region level. A header token opens nothing by itself: a region only
        // begins when its first opcode arrives, and a second sample= in the same
        // block starts the next one. That keeps `lokey=... sample=...` attached
        // to the region it belongs to.
        if (! token.isHeader)
        {
            if (regions.empty() || (token.name == "sample" && regions.back().count ("sample") != 0))
            {
                regions.push_back ({});
                auto& fresh = regions.back();
                for (const auto& inherited : global) fresh.insert (inherited);
                for (const auto& inherited : group) fresh.insert (inherited);
            }
            regions.back()[token.name] = token.value;
        }
    }

    if (regions.empty())
    {
        instrument.error = "The instrument does not declare any <region>.";
        return instrument;
    }
    if (static_cast<int> (regions.size()) > maximumRegions)
    {
        instrument.error = "The instrument declares more than 512 regions.";
        return instrument;
    }

    const auto defaultPath = control.count ("default_path") != 0 ? control["default_path"] : juce::String();
    if (defaultPath.isNotEmpty() && ! safeRelativePath (defaultPath))
    {
        instrument.error = "default_path may not leave the instrument folder.";
        return instrument;
    }
    const auto root = defaultPath.isEmpty() ? baseDirectory : baseDirectory.getChildFile (defaultPath);
    const auto canonicalRoot = root.getFullPathName();

    int index = 0;
    for (const auto& values : regions)
    {
        ++index;
        SfzRegion parsed;
        const auto label = "Region " + juce::String (index) + ": ";
        const auto get = [&values] (const char* key)
        {
            const auto found = values.find (juce::String (key));
            return found == values.end() ? juce::String() : found->second;
        };
        const auto has = [&values] (const char* key) { return values.count (juce::String (key)) != 0; };

        const auto samplePath = get ("sample");
        if (samplePath.isEmpty())
        {
            instrument.error = label + "no sample was given.";
            return instrument;
        }
        if (! safeRelativePath (samplePath))
        {
            instrument.error = label + "the sample path leaves the instrument folder.";
            return instrument;
        }
        parsed.samplePath = samplePath;
        parsed.resolvedFile = root.getChildFile (samplePath);
        const auto canonicalSample = parsed.resolvedFile.getFullPathName();
        if (canonicalRoot.isEmpty() || ! canonicalSample.startsWith (canonicalRoot))
        {
            instrument.error = label + "the sample path resolves outside the instrument folder.";
            return instrument;
        }
        if (! parsed.resolvedFile.existsAsFile())
        {
            instrument.error = label + "the sample is missing: " + samplePath;
            return instrument;
        }
        parsed.sampleName = parsed.resolvedFile.getFileNameWithoutExtension();
        juce::String audioError;
        if (! readableAudio (parsed.resolvedFile, parsed.sampleRate, parsed.lengthInSamples, audioError))
        {
            instrument.error = label + audioError;
            return instrument;
        }

        juce::int64 number = 0;
        if (has ("lokey"))
        {
            if (! parseKey (get ("lokey"), parsed.lowKey)) { instrument.error = label + "lokey is not a note."; return instrument; }
        }
        else if (has ("key"))
        {
            if (! parseKey (get ("key"), parsed.lowKey)) { instrument.error = label + "key is not a note."; return instrument; }
        }
        if (has ("hikey"))
        {
            if (! parseKey (get ("hikey"), parsed.highKey)) { instrument.error = label + "hikey is not a note."; return instrument; }
        }
        else if (has ("key"))
        {
            parsed.highKey = parsed.lowKey;
        }
        if (parsed.lowKey > parsed.highKey)
        {
            instrument.error = label + "lokey is above hikey.";
            return instrument;
        }
        if (has ("lovel"))
        {
            if (! parseInteger (get ("lovel"), number) || number < 0 || number > 127) { instrument.error = label + "lovel must be 0..127."; return instrument; }
            parsed.lowVelocity = static_cast<int> (number);
        }
        if (has ("hivel"))
        {
            if (! parseInteger (get ("hivel"), number) || number < 0 || number > 127) { instrument.error = label + "hivel must be 0..127."; return instrument; }
            parsed.highVelocity = static_cast<int> (number);
        }
        if (has ("vel"))
        {
            if (! parseInteger (get ("vel"), number) || number < 0 || number > 127) { instrument.error = label + "vel must be 0..127."; return instrument; }
            parsed.lowVelocity = parsed.highVelocity = static_cast<int> (number);
        }
        if (parsed.lowVelocity > parsed.highVelocity)
        {
            instrument.error = label + "lovel is above hivel.";
            return instrument;
        }
        if (has ("pitch_keycenter"))
        {
            if (! parseKey (get ("pitch_keycenter"), parsed.pitchKeyCenter)) { instrument.error = label + "pitch_keycenter is not a note."; return instrument; }
        }
        else if (has ("keycenter"))
        {
            if (! parseKey (get ("keycenter"), parsed.pitchKeyCenter)) { instrument.error = label + "keycenter is not a note."; return instrument; }
        }

        double decimal = 0.0;
        if (has ("tune"))
        {
            if (! parseDouble (get ("tune"), decimal)) { instrument.error = label + "tune is not a number."; return instrument; }
            parsed.tuneCents += static_cast<float> (decimal);
        }
        if (has ("tune_up"))
        {
            if (! parseDouble (get ("tune_up"), decimal)) { instrument.error = label + "tune_up is not a number."; return instrument; }
            parsed.tuneCents += static_cast<float> (decimal);
        }
        if (has ("tune_down"))
        {
            if (! parseDouble (get ("tune_down"), decimal)) { instrument.error = label + "tune_down is not a number."; return instrument; }
            parsed.tuneCents += static_cast<float> (decimal);
        }
        if (has ("volume"))
        {
            if (! parseDouble (get ("volume"), decimal) || decimal < -96.0 || decimal > 24.0) { instrument.error = label + "volume must be -96..24 dB."; return instrument; }
            parsed.volumeDb = static_cast<float> (decimal);
        }
        if (has ("pan"))
        {
            if (! parseDouble (get ("pan"), decimal) || decimal < -100.0 || decimal > 100.0) { instrument.error = label + "pan must be -100..100."; return instrument; }
            parsed.pan = static_cast<float> (decimal / 100.0);
        }
        if (has ("ampeg_attack"))
        {
            if (! parseDouble (get ("ampeg_attack"), decimal) || decimal < 0.0005 || decimal > 20.0) { instrument.error = label + "ampeg_attack must be 0.0005..20 s."; return instrument; }
            parsed.hasAmpEnvelope = true;
            parsed.ampegAttack = static_cast<float> (decimal);
        }
        if (has ("ampeg_decay"))
        {
            if (! parseDouble (get ("ampeg_decay"), decimal) || decimal < 0.001 || decimal > 20.0) { instrument.error = label + "ampeg_decay must be 0.001..20 s."; return instrument; }
            parsed.hasAmpEnvelope = true;
            parsed.ampegDecay = static_cast<float> (decimal);
        }
        if (has ("ampeg_sustain"))
        {
            if (! parseDouble (get ("ampeg_sustain"), decimal) || decimal < 0.0 || decimal > 100.0) { instrument.error = label + "ampeg_sustain must be 0..100."; return instrument; }
            parsed.hasAmpEnvelope = true;
            parsed.ampegSustain = static_cast<float> (decimal / 100.0);
        }
        if (has ("ampeg_release"))
        {
            if (! parseDouble (get ("ampeg_release"), decimal) || decimal < 0.002 || decimal > 30.0) { instrument.error = label + "ampeg_release must be 0.002..30 s."; return instrument; }
            parsed.hasAmpEnvelope = true;
            parsed.ampegRelease = static_cast<float> (decimal);
        }

        const auto loopMode = get ("loop_mode").trim().toLowerCase();
        if (loopMode.isNotEmpty())
        {
            if (loopMode == "no_loop" || loopMode == "one_shot") parsed.loop = false;
            else if (loopMode == "loop_continuous" || loopMode == "loop_sustain") parsed.loop = true;
            else
            {
                instrument.error = label + "loop_mode must be no_loop, one_shot, loop_continuous or loop_sustain.";
                return instrument;
            }
        }
        if (has ("loop_start"))
        {
            if (! parseInteger (get ("loop_start"), number) || number < 0 || number >= parsed.lengthInSamples) { instrument.error = label + "loop_start is outside the sample."; return instrument; }
            parsed.loopStart = number;
        }
        if (has ("loop_end"))
        {
            if (! parseInteger (get ("loop_end"), number) || number >= parsed.lengthInSamples) { instrument.error = label + "loop_end is outside the sample."; return instrument; }
            parsed.loopEnd = number;
        }
        if (parsed.loop && parsed.loopEnd <= parsed.loopStart)
        {
            instrument.error = label + "a looping region needs loop_start before loop_end.";
            return instrument;
        }

        instrument.regions.push_back (parsed);
    }

    return instrument;
}
}
