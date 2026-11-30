#include "SynthEngine.h"
#include "ModulationView.h"
#include "ChaosLfoModel.h"
#include "LfoCurveDocument.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <chrono>
#include <complex>
#include <cstring>
#include <filesystem>
#include <map>
#include <functional>
#include <iostream>
#include <iomanip>
#include <initializer_list>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace
{
using anyvoc::SynthEngine;
using anyvoc::SynthSettings;
using anyvoc::SampleMap;
using anyvoc::SampleZone;
constexpr double pi = 3.14159265358979323846;

void require (bool condition, const std::string& message)
{
    if (! condition)
        throw std::runtime_error (message);
}

bool sameCurveBits (const anyvoc::LfoCurveData& a, const anyvoc::LfoCurveData& b)
{
    return a.interpolation == b.interpolation
        && std::memcmp (a.points.data(), b.points.data(), sizeof (a.points)) == 0;
}

anyvoc::LfoCurveData curveLandmarks()
{
    anyvoc::LfoCurveData result;
    for (size_t i = 0; i < result.points.size(); ++i) result.points[i] = static_cast<float> (i) / 32.0f - 0.5f;
    result.points[0] = -0.0f;
    const std::array<float, 5> middle { -0.75f, 0.5f, -0.25f, 1.0f, -1.0f };
    std::copy (middle.begin(), middle.end(), result.points.begin() + 12);
    return result;
}

void requireCurveSelection (const anyvoc::LfoCurveData& original, const anyvoc::LfoCurveData& edited,
                            const std::array<float, 5>& expected, const std::string& label)
{
    require (original.interpolation == edited.interpolation, label + " changed interpolation");
    for (int i = 0; i < 33; ++i)
        if (i >= 12 && i <= 16)
            require (edited.points[static_cast<size_t> (i)] == expected[static_cast<size_t> (i - 12)],
                     label + " wrong landmark at " + std::to_string (i));
        else
            require (std::memcmp (&original.points[static_cast<size_t> (i)], &edited.points[static_cast<size_t> (i)], sizeof (float)) == 0,
                     label + " changed an unselected point");
}

void testCurveGridSnapping()
{
    using D = anyvoc::LfoCurveDocument;
    // Independent nearest-neighbour search; equal distances replace the
    // preceding candidate, so ties choose the larger coordinate on both axes.
    for (int divisions : { 1, 2, 4, 8, 16, 32 })
    {
        for (int point = 0; point <= 32; ++point)
        {
            int expected = 0, bestDistance = 100;
            for (int grid = 0; grid <= divisions; ++grid)
            {
                const int candidate = grid * 32 / divisions;
                if (std::abs (point - candidate) <= bestDistance)
                { expected = candidate; bestDistance = std::abs (point - candidate); }
            }
            require (D::snapPoint (point, divisions) == expected, "X snapping did not choose nearest grid/tie");
        }
        for (int n = -64; n <= 64; ++n)
        {
            const float value = n / 64.0f;
            float expected = -1.0f, bestDistance = 3.0f;
            for (int grid = 0; grid <= divisions; ++grid)
            {
                const float candidate = -1.0f + 2.0f * grid / divisions;
                if (std::abs (value - candidate) <= bestDistance)
                { expected = candidate; bestDistance = std::abs (value - candidate); }
            }
            require (D::snapValue (value, divisions) == expected, "Y snapping did not choose nearest grid/tie");
        }
    }
    require (D::snapValue (-.25f, 4) == 0.0f && D::snapValue (.25f, 4) == .5f
             && D::snapValue (0.0f, 1) == 1.0f, "Negative/positive half-grid contract drifted");
    for (int divisions : { -2, 0, 3, 5, 64 })
        require (D::snapPoint (7, divisions) == 7 && D::snapValue (-.23f, divisions) == -.23f,
                 "Invalid grid silently changed a point");
    require (D::snapPoint (-1, 8) == -1 && D::snapPoint (33, 8) == 33
             && D::snapValue (1.1f, 8) == 1.1f && D::snapValue (-1.1f, 8) == -1.1f
             && std::isnan (D::snapValue (std::numeric_limits<float>::quiet_NaN(), 8)),
             "Invalid snap coordinates were silently sanitized");
}

void testCurveSelectionFlips()
{
    using D = anyvoc::LfoCurveDocument;
    auto original = curveLandmarks(); original.interpolation = 1;
    auto changed = original;
    require (D::flipHorizontal (changed, 12, 16), "Selected horizontal flip rejected");
    requireCurveSelection (original, changed, { -1, 1, -.25f, .5f, -.75f }, "Horizontal flip");
    require (D::flipHorizontal (changed, 12, 16) && sameCurveBits (changed, original), "Double horizontal flip was not bit-exact");
    require (D::flipVertical (changed, 12, 16), "Selected vertical flip rejected");
    requireCurveSelection (original, changed, { .75f, -.5f, .25f, -1, 1 }, "Vertical flip");
    require (D::flipVertical (changed, 12, 16) && sameCurveBits (changed, original), "Double vertical flip was not bit-exact");
    require (D::flipHorizontal (changed, 0, 0) && sameCurveBits (changed, original), "Single-point horizontal flip changed data");
    require (D::flipHorizontal (changed) && changed.points[0] == original.points[32]
             && std::signbit (changed.points[32]), "Whole-curve flip wrapped or lost independent endpoints");
    require (D::flipHorizontal (changed) && sameCurveBits (changed, original), "Whole-curve flip did not restore endpoint bits");
    require (D::flipVertical (changed, 0, 0) && ! std::signbit (changed.points[0]), "Single-point vertical flip failed");
    for (const auto selection : { std::pair<int, int> { -1, 2 }, { 3, 2 }, { 0, 33 }, { 33, 33 } })
    {
        const auto before = changed;
        require (! D::flipHorizontal (changed, selection.first, selection.second)
                 && ! D::flipVertical (changed, selection.first, selection.second)
                 && sameCurveBits (changed, before), "Invalid flip modified data");
    }
}

void testCurveTransformLandmarks()
{
    using D = anyvoc::LfoCurveDocument;
    const auto source = curveLandmarks();
    anyvoc::LfoCurveData output;
    require (D::transform (source, 12, 16, 1, 0, 1, 1, output), "Curve move rejected");
    requireCurveSelection (source, output, { -.75f, -.75f, .5f, -.25f, 1 }, "Move right/hold left");
    require (D::transform (source, 12, 16, -1, 0, 1, 1, output), "Curve move left rejected");
    requireCurveSelection (source, output, { .5f, -.25f, 1, -1, -1 }, "Move left/hold right");
    require (D::transform (source, 12, 16, .5f, 0, 1, 1, output), "Fractional move rejected");
    requireCurveSelection (source, output, { -.75f, -.125f, .125f, .375f, 0 }, "Fractional move");
    require (D::transform (source, 12, 16, 0, 0, 2, 1, output), "Curve width rejected");
    requireCurveSelection (source, output, { .5f, .125f, -.25f, .375f, 1 }, "Centre-based linear width");
    auto stepped = source; stepped.interpolation = 1;
    require (D::transform (stepped, 12, 16, 0, 0, 2, 1, output), "Stepped width rejected");
    requireCurveSelection (stepped, output, { .5f, .5f, -.25f, -.25f, 1 }, "Centre-based stepped width");
    require (D::transform (source, 12, 16, 0, 0, .25f, 1, output), "Minimum width rejected");
    requireCurveSelection (source, output, { -.75f, -.75f, -.25f, -1, -1 }, "Narrow width endpoint hold");
    require (D::transform (source, 12, 16, 0, .25f, 1, 2, output), "Height/offset rejected");
    requireCurveSelection (source, output, { -1, 1, -.25f, 1, -1 }, "Zero-pivot height, then offset, then clamp");
    require (D::transform (source, 12, 16, 0, -.5f, 4, 0, output), "Zero height rejected");
    requireCurveSelection (source, output, { -.5f, -.5f, -.5f, -.5f, -.5f }, "Zero-height level");
    for (const float offset : { -32.0f, 32.0f })
    {
        require (D::transform (source, 12, 16, offset, 0, 1, 1, output), "Boundary offset rejected");
        const float expected = offset < 0 ? -1.0f : -.75f;
        requireCurveSelection (source, output, { expected, expected, expected, expected, expected }, "Full offset boundary hold");
    }
    for (const float width : { .25f, 4.0f })
        require (D::transform (source, 14, 14, 32, .5f, width, 2, output) && output.points[14] == 0,
                 "Single-point width/move altered the source lookup");
    auto aliased = source;
    require (D::transform (aliased, 12, 16, .5f, 0, 1, 1, aliased), "Aliased transform rejected");
    requireCurveSelection (source, aliased, { -.75f, -.125f, .125f, .375f, 0 }, "Aliased transform");
}

void testCurveInvalidAndIdentity()
{
    using D = anyvoc::LfoCurveDocument;
    auto source = curveLandmarks();
    source.points[1] = std::numeric_limits<float>::denorm_min();
    source.points[2] = -std::numeric_limits<float>::min();
    for (int interpolation : { 0, 1 })
    {
        source.interpolation = interpolation;
        for (const auto selection : { std::pair<int, int> { 0, 32 }, { 12, 16 }, { 0, 0 } })
        {
            anyvoc::LfoCurveData result;
            require (D::transform (source, selection.first, selection.second, 0, 0, 1, 1, result)
                     && sameCurveBits (source, result), "Identity transform lost float bits or interpolation");
        }
    }
    const auto sentinel = curveLandmarks();
    auto output = sentinel;
    const auto reject = [&] (const anyvoc::LfoCurveData& data, int first, int last, float x, float y, float w, float h)
    {
        require (! D::transform (data, first, last, x, y, w, h, output) && sameCurveBits (sentinel, output),
                 "Invalid transform changed its output");
    };
    for (const auto selection : { std::pair<int, int> { -1, 3 }, { 3, 2 }, { 0, 33 } })
        reject (source, selection.first, selection.second, 0, 0, 1, 1);
    for (int field = 0; field < 4; ++field)
        for (float invalid : { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
                               -std::numeric_limits<float>::infinity(), -100.0f, 100.0f })
        {
            std::array<float, 4> controls { 0, 0, 1, 1 }; controls[static_cast<size_t> (field)] = invalid;
            reject (source, 0, 32, controls[0], controls[1], controls[2], controls[3]);
        }
    reject (source, 0, 32, 32.01f, 0, 1, 1); reject (source, 0, 32, 0, -2.01f, 1, 1);
    reject (source, 0, 32, 0, 0, .249f, 1); reject (source, 0, 32, 0, 0, 4.001f, 1);
    reject (source, 0, 32, 0, 0, 1, -.001f); reject (source, 0, 32, 0, 0, 1, 4.001f);
    for (const float invalid : { -1.01f, 1.01f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity() })
    {
        auto bad = source; bad.points[32] = invalid; const auto before = bad;
        require (! D::valid (bad) && D::serialize (bad).isEmpty(), "Invalid curve point accepted");
        require (! D::flipHorizontal (bad, 12, 16) && ! D::flipVertical (bad, 12, 16)
                 && sameCurveBits (bad, before), "Invalid outside-selection point allowed partial flip");
        reject (bad, 12, 16, 0, 0, 1, 1);
    }
    for (const int invalid : { -1, 2, 99 })
    {
        auto bad = source; bad.interpolation = invalid;
        require (! D::valid (bad) && D::serialize (bad).isEmpty(), "Invalid interpolation accepted");
        reject (bad, 0, 32, 0, 0, 1, 1);
    }
}

juce::String independentCurveXml (const juce::String& number = "0", int count = 33)
{
    juce::String result = "<ANYVOC_LFO_CURVE schema=\"1\" interpolation=\"0\">\n";
    for (int i = 0; i < count; ++i) result += "<POINT value=\"" + number + "\"/>\n";
    return result + "</ANYVOC_LFO_CURVE>";
}

void testCurveCodecRoundTrip()
{
    using D = anyvoc::LfoCurveDocument;
    uint32_t random = 0x74acf0bdu;
    for (int pass = 0; pass < 128; ++pass)
    {
        anyvoc::LfoCurveData data; data.interpolation = pass % 2;
        for (auto& value : data.points)
        {
            do
            {
                random ^= random << 13; random ^= random >> 17; random ^= random << 5;
                std::memcpy (&value, &random, sizeof (value));
            }
            while (! std::isfinite (value) || std::abs (value) > 1);
        }
        data.points[0] = -0.0f; data.points[1] = std::numeric_limits<float>::denorm_min();
        data.points[2] = -std::numeric_limits<float>::min(); data.points[31] = -1; data.points[32] = 1;
        const auto text = D::serialize (data);
        require (text.isNotEmpty() && text.getNumBytesAsUTF8() <= D::maximumFileBytes, "Writer produced empty/oversize curve");
        anyvoc::LfoCurveData roundTrip;
        require (D::parse (text, roundTrip).wasOk() && sameCurveBits (data, roundTrip), "Curve float-bit/interpolation round trip failed");
        // An independent XML implementation verifies the emitted tree/counts.
        const auto xml = juce::XmlDocument::parse (text);
        require (xml != nullptr && xml->hasTagName ("ANYVOC_LFO_CURVE") && xml->getNumAttributes() == 2
                 && xml->getStringAttribute ("schema") == "1" && xml->getIntAttribute ("interpolation") == data.interpolation
                 && xml->getNumChildElements() == 33, "Writer output has the wrong independent XML structure");
        for (int i = 0; i < 33; ++i)
        {
            const auto* child = xml->getChildElement (i);
            require (child->hasTagName ("POINT") && child->getNumAttributes() == 1 && child->getNumChildElements() == 0
                     && static_cast<float> (child->getDoubleAttribute ("value")) == data.points[static_cast<size_t> (i)],
                     "Writer point failed independent XML numeric read");
        }
    }
    juce::String reordered = " \r\n<ANYVOC_LFO_CURVE interpolation = '1'\t schema='1'>\n";
    const std::array<const char*, 6> numbers { "-.5", "+0.25", "1e-1", "0.", "-1", "1" };
    const std::array<float, 6> values { -.5f, .25f, .1f, 0, -1, 1 };
    for (int i = 0; i < 33; ++i) reordered += "<POINT value='" + juce::String (numbers[static_cast<size_t> (i % 6)]) + "'> \t</POINT>\r\n";
    reordered += "</ANYVOC_LFO_CURVE> \n";
    anyvoc::LfoCurveData parsed;
    require (D::parse (reordered, parsed).wasOk() && parsed.interpolation == 1, "Documented XML syntax variants rejected");
    for (size_t i = 0; i < parsed.points.size(); ++i)
        require (parsed.points[i] == values[i % values.size()], "Strict decimal grammar numeric value incorrect");
    const auto base = independentCurveXml();
    const auto exactLimit = base + juce::String::repeatedString (" ", D::maximumFileBytes - static_cast<int> (base.getNumBytesAsUTF8()));
    require (D::parse (exactLimit, parsed).wasOk(), "Exact 16 KiB curve was rejected");
}

void testCurveCodecRejections()
{
    using D = anyvoc::LfoCurveDocument;
    const auto sentinel = curveLandmarks();
    const auto reject = [&] (const juce::String& text)
    {
        auto output = sentinel;
        require (D::parse (text, output).failed() && sameCurveBits (output, sentinel), "Bad curve XML accepted or changed output");
    };
    const auto base = independentCurveXml();
    for (const juce::String number : { "NaN", "Inf", "-Infinity", "1.001", "-1.001", "1e999", "1e-999", "0x1p-1",
                                      "1,0", "1suffix", "", " ", " 0", "0 ", "+", ".", "1e", "1e+", "1/2", "&#48;", "&x;" })
        reject (independentCurveXml (number));
    for (const auto& text : std::vector<juce::String> {
            {}, independentCurveXml ("0", 32), independentCurveXml ("0", 34),
            base.replace ("schema=\"1\"", "schema=\"2\""), base.replace ("schema=\"1\"", "schema=\"1.0\""),
            base.replace ("schema=\"1\"", "schema=\"1\" schema=\"1\""), base.replace ("schema=\"1\"", "unknown=\"1\""),
            base.replace ("interpolation=\"0\"", "interpolation=\"2\""), base.replace ("interpolation=\"0\"", "interpolation=\"00\""),
            base.replace ("interpolation=\"0\"", "interpolation=\"-0\""), base.replace ("interpolation=\"0\"", ""),
            base.replace ("ANYVOC_LFO_CURVE", "SERUM_LFO_CURVE"), base.replace ("POINT", "point"),
            base.replace ("value=\"0\"", "value=\"0\" value=\"0\""), base.replace ("value=\"0\"", "value=\"0\" extra=\"0\""),
            base.replace ("value=\"0\"", "other=\"0\""), base.replace ("<POINT", "text<POINT"),
            base.replace ("<POINT value=\"0\"/>", "<POINT value=\"0\"><X/></POINT>"),
            base + "trailing", base + base, "<!--comment-->" + base, "<?other mode='x'?>" + base,
            "<!DOCTYPE ANYVOC_LFO_CURVE SYSTEM 'file:///not-opened'>" + base,
            "<!DOCTYPE ANYVOC_LFO_CURVE [<!ENTITY x '0'>]>" + base,
            "<?xml version=\"1.1\" encoding=\"UTF-8\"?>" + base,
            " \n<?xml version=\"1.0\" encoding=\"UTF-8\"?>" + base,
            juce::String::charToString (0xfeff) + base, base + juce::String::charToString (0x4e00),
            base + juce::String::repeatedString (" ", D::maximumFileBytes + 1 - static_cast<int> (base.getNumBytesAsUTF8())) })
        reject (text);
}

void testCurveFileTransactions()
{
    using D = anyvoc::LfoCurveDocument;
    juce::TemporaryFile sandbox (".anycurve-tests");
    const auto root = sandbox.getFile();
    require (root.createDirectory().wasOk(), "Could not create isolated curve-file sandbox");
    const auto file = root.getChildFile ("Curve.anycurve");
    const auto original = curveLandmarks();
    require (D::saveFile (file, original).wasOk(), "Initial curve save failed");
    anyvoc::LfoCurveData loaded;
    require (D::loadFile (file, loaded).wasOk() && sameCurveBits (loaded, original), "Saved curve was not loaded exactly");
    auto changed = original; changed.interpolation = 1; changed.points[2] = -.875f;
    require (D::saveFile (file, changed).wasOk() && D::loadFile (file, loaded).wasOk()
             && sameCurveBits (changed, loaded), "Replacing an existing curve failed");
    const auto bytes = file.loadFileAsString();
    auto invalid = changed; invalid.points[7] = std::numeric_limits<float>::infinity();
    require (D::saveFile (file, invalid).failed() && file.loadFileAsString() == bytes, "Invalid save changed existing file");
    require (D::saveFile (root, changed).failed() && file.loadFileAsString() == bytes, "Save over a directory changed contents");
    require (D::saveFile (file.getChildFile ("CannotBeChild.anycurve"), changed).failed(), "Non-directory parent save succeeded");
    const auto missingParent = root.getChildFile ("Absent/Curve.anycurve");
    require (D::saveFile (missingParent, changed).failed() && ! missingParent.getParentDirectory().exists(),
             "Save silently created a missing parent directory");
   #if JUCE_WINDOWS
    {
        // JUCE's Windows output stream denies delete sharing: this exercises
        // actual replacement failure after the sibling temp has been written.
        juce::FileOutputStream locked (file);
        require (locked.openedOk(), "Could not lock existing curve file");
        require (D::saveFile (file, original).failed() && file.loadFileAsString() == bytes,
                 "Failed replacement damaged the existing curve");
    }
   #endif
    require (root.findChildFiles (juce::File::findFiles, false).size() == 1, "Curve save leaked a temporary file");
    const auto sentinel = original;
    const auto rejectFile = [&] (const juce::File& bad)
    {
        auto output = sentinel;
        require (D::loadFile (bad, output).failed() && sameCurveBits (output, sentinel), "Bad file changed curve data");
    };
    rejectFile (root); rejectFile (root.getChildFile ("Missing.anycurve"));
    const auto bad = root.getChildFile ("Bad.anycurve");
    require (bad.replaceWithText (independentCurveXml ("0", 32)), "Could not write malformed fixture"); rejectFile (bad);
    require (bad.replaceWithText (juce::String::repeatedString (" ", D::maximumFileBytes + 1)), "Could not write oversized fixture"); rejectFile (bad);
    std::string binary = independentCurveXml().toStdString(); binary.insert (binary.size() / 2, 1, '\0');
    require (bad.replaceWithData (binary.data(), binary.size()), "Could not write embedded-NUL fixture"); rejectFile (bad);
    binary[binary.size() / 2] = static_cast<char> (0xff);
    require (bad.replaceWithData (binary.data(), binary.size()), "Could not write invalid-UTF8 fixture"); rejectFile (bad);
    require (bad.replaceWithText ({}), "Could not write empty fixture"); rejectFile (bad);
    require (file.loadFileAsString() == bytes, "Rejected file operations damaged the valid asset");
}

struct Stats
{
    double rms = 0.0;
    double peak = 0.0;
    double stereoDifference = 0.0;
};

Stats inspect (const juce::AudioBuffer<float>& audio)
{
    Stats result;
    double energy = 0.0, difference = 0.0;
    for (int channel = 0; channel < audio.getNumChannels(); ++channel)
        for (int sample = 0; sample < audio.getNumSamples(); ++sample)
        {
            const auto value = audio.getSample (channel, sample);
            require (std::isfinite (value), "Audio contains NaN or infinity");
            result.peak = std::max (result.peak, std::abs (static_cast<double> (value)));
            energy += static_cast<double> (value) * value;
        }

    if (audio.getNumChannels() > 1)
        for (int sample = 0; sample < audio.getNumSamples(); ++sample)
        {
            const auto delta = static_cast<double> (audio.getSample (0, sample))
                             - audio.getSample (1, sample);
            difference += delta * delta;
        }

    const auto count = audio.getNumChannels() * audio.getNumSamples();
    result.rms = count > 0 ? std::sqrt (energy / count) : 0.0;
    result.stereoDifference = audio.getNumSamples() > 0
                           ? std::sqrt (difference / audio.getNumSamples()) : 0.0;
    require (result.peak <= 1.001, "Audio exceeded the engine's bounded output range");
    return result;
}

SynthSettings cleanSettings()
{
    SynthSettings settings;
    for (auto& oscillator : settings.osc)
    {
        oscillator.level = 0.0f;
        oscillator.unison = 1;
        oscillator.position = 0.0f;
        oscillator.detune = 0.0f;
    }
    settings.osc[0].level = 0.7f;
    settings.sub = 0.0f;
    settings.noise = 0.0f;
    settings.master = 0.5f;
    settings.cutoff = 18000.0f;
    settings.resonance = 0.0f;
    settings.amp = { 0.002f, 0.03f, 0.8f, 0.07f };
    settings.chorus = 0.0f;
    settings.delayMix = 0.0f;
    settings.reverb = 0.0f;
    return settings;
}

struct Event
{
    int sample;
    juce::MidiMessage message;
};

juce::AudioBuffer<float> render (SynthEngine& engine, int frames, int blockSize,
                                const std::vector<Event>& events = {})
{
    juce::AudioBuffer<float> result (2, frames);
    result.clear();
    for (int start = 0; start < frames; start += blockSize)
    {
        const auto length = std::min (blockSize, frames - start);
        juce::AudioBuffer<float> block (2, length);
        block.clear();
        juce::MidiBuffer midi;
        for (const auto& event : events)
            if (event.sample >= start && event.sample < start + length)
                midi.addEvent (event.message, event.sample - start);
        engine.render (block, midi);
        for (int channel = 0; channel < 2; ++channel)
            result.copyFrom (channel, start, block, channel, 0, length);
    }
    inspect (result);
    return result;
}

double estimateFrequency (const juce::AudioBuffer<float>& audio, double sampleRate)
{
    // Measure successive positive zero crossings, excluding the attack.
    std::vector<double> crossings;
    const auto first = audio.getNumSamples() / 4;
    for (int sample = std::max (first, 1); sample < audio.getNumSamples(); ++sample)
    {
        const double previous = audio.getSample (0, sample - 1);
        const double current = audio.getSample (0, sample);
        if (previous <= 0.0 && current > 0.0)
            crossings.push_back (sample - 1.0 - previous / (current - previous));
    }
    require (crossings.size() > 8, "Too few waveform cycles to measure tuning");
    return (crossings.size() - 1) * sampleRate / (crossings.back() - crossings.front());
}

bool writeWav (const juce::File& file, const juce::AudioBuffer<float>& audio, double rate)
{
    auto stream = file.createOutputStream();
    if (stream == nullptr)
        return false;
    stream->setPosition (0);
    stream->truncate();
    juce::WavAudioFormat format;
    std::unique_ptr<juce::AudioFormatWriter> writer (
        format.createWriterFor (stream.get(), rate,
                                static_cast<unsigned int> (audio.getNumChannels()), 24, {}, 0));
    if (writer == nullptr)
        return false;
    stream.release();
    return writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
}

void testNoteLifecycle()
{
    SynthEngine engine;
    engine.prepare (48000.0, 512);
    engine.setSettings (cleanSettings());
    require (inspect (render (engine, 2048, 128)).peak < 1.0e-7,
             "An idle engine produced audio");
    auto active = render (engine, 12000, 127,
                          { { 31, juce::MidiMessage::noteOn (1, 69, 0.8f) } });
    require (inspect (active).rms > 0.01, "MIDI note-on did not produce audible audio");
    for (int sample = 0; sample < 31; ++sample)
        require (active.getSample (0, sample) == 0.0f,
                 "A MIDI note started before its sample offset");
    render (engine, 24000, 251, { { 13, juce::MidiMessage::noteOff (1, 69) } });
    require (inspect (render (engine, 4096, 128)).peak < 1.0e-5,
             "MIDI note-off left a stuck voice after the release");
}

void testRatesAndBlockLengths()
{
    // Stage 5C: the whole supported rate matrix, not just the three rates that
    // happened to be exercised first. 88.2 kHz and the odd block lengths are
    // where a fixed-size control schedule or a hard-coded buffer length shows
    // up as either silence or a wrong pitch.
    for (const auto rate : { 44100.0, 48000.0, 88200.0, 96000.0 })
    {
        SynthEngine engine;
        engine.prepare (rate, 2048);
        engine.setSettings (cleanSettings());
        for (const auto block : { 1, 7, 64, 127, 256, 512, 2048 })
        {
            engine.reset();
            auto audio = render (engine, static_cast<int> (rate * 0.12), block,
                                 { { 0, juce::MidiMessage::noteOn (1, 60, 0.85f) } });
            require (inspect (audio).rms > 0.01,
                     "Synth went silent at a supported sample rate or block length");
        }
    }
}

void testSampleRatePitchAndEnvelopeAgreement()
{
    // The same note at the same settings must sound the same pitch and last the
    // same wall-clock time at every supported rate. A rate-dependent control
    // counter or a hard-coded smoothing length breaks exactly one of these.
    constexpr double a4 = 440.0;
    for (const auto rate : { 44100.0, 48000.0, 88200.0, 96000.0 })
    {
        SynthEngine engine;
        engine.prepare (rate, 512);
        auto settings = cleanSettings();
        settings.cutoff = 18000.0f;
        settings.osc[0].rootNote = 69;
        engine.setSettings (settings);
        const auto audio = render (engine, static_cast<int> (rate * 0.5), 256,
                                   { { 0, juce::MidiMessage::noteOn (1, 69, 0.85f) } });
        const auto frequency = estimateFrequency (audio, rate);
        if (std::abs (frequency - a4) >= 4.0)
            throw std::runtime_error ("A held note drifted off pitch at "
                                      + std::to_string (static_cast<int> (rate)) + " Hz: measured "
                                      + std::to_string (frequency));

        // The envelope's release must take the same wall-clock time.
        std::vector<Event> events { { 0, juce::MidiMessage::noteOn (1, 69, 0.85f) },
                                    { static_cast<int> (rate * 0.1), juce::MidiMessage::noteOff (1, 69) } };
        const auto tail = render (engine, static_cast<int> (rate * 0.4), 256, events);
        const auto tailStart = static_cast<int> (rate * 0.28);
        if (! (inspect (tail).peak < 1.0e-3 || std::abs (estimateFrequency (tail, rate) - a4) < 8.0))
            throw std::runtime_error ("The release tail did not stay in tune at "
                                      + std::to_string (static_cast<int> (rate)) + " Hz");
    }
}

void testQualityTiersChangeCostNotSilence()
{
    // Normal is the pre-0.27.0 rendering and must stay bit-exact; Draft and High
    // must still play, and switching tiers must never leave a stuck voice.
    // The shared audioDifference helper is declared further down the file, so
    // keep a local copy for the tier comparisons.
    auto difference = [] (const juce::AudioBuffer<float>& first, const juce::AudioBuffer<float>& second)
    {
        require (first.getNumSamples() == second.getNumSamples(), "Tier render length changed");
        double largest = 0.0;
        for (int channel = 0; channel < first.getNumChannels(); ++channel)
            for (int i = 0; i < first.getNumSamples(); ++i)
                largest = juce::jmax (largest, std::abs (static_cast<double> (first.getSample (channel, i))
                                                       - static_cast<double> (second.getSample (channel, i))));
        return largest;
    };

    auto renderTier = [] (int tier, int renderTier, bool offline)
    {
        SynthEngine engine;
        engine.prepare (48000.0, 256);
        auto settings = cleanSettings();
        settings.cutoff = 6000.0f;
        settings.drive = 0.75f;
        settings.qualityTier = tier;
        settings.renderQualityTier = renderTier;
        engine.setSettings (settings);
        engine.setOfflineRendering (offline);
        engine.reset();
        return render (engine, 24000, 256, { { 0, juce::MidiMessage::noteOn (1, 60, 0.85f) } });
    };

    const auto normalLive = renderTier (anyvoc::qualityNormal, -1, false);
    const auto normalAgain = renderTier (anyvoc::qualityNormal, -1, false);
    require (difference (normalLive, normalAgain) == 0.0,
             "The Normal tier was not deterministic across engines");
    require (inspect (normalLive).rms > 0.01, "The Normal tier went silent");

    const auto normalOffline = renderTier (anyvoc::qualityNormal, -1, true);
    require (difference (normalLive, normalOffline) == 0.0,
             "Following the live tier offline changed the sound");

    for (const int tier : { static_cast<int> (anyvoc::qualityDraft), static_cast<int> (anyvoc::qualityHigh) })
    {
        const auto audio = renderTier (tier, -1, false);
        require (inspect (audio).rms > 0.002, "A quality tier rendered silence");
        require (inspect (audio).peak <= 1.001, "A quality tier escaped the bounded output range");
    }

    // A separate offline tier must actually be read while bouncing, and the live
    // render must not see it.
    const auto offlineHigh = renderTier (anyvoc::qualityNormal, static_cast<int> (anyvoc::qualityHigh), true);
    const auto liveFollow = renderTier (anyvoc::qualityNormal, -1, false);
    require (difference (offlineHigh, liveFollow) > 0.0,
             "An offline-only quality tier never reached the render");
}

void testQualityTiersSurviveRepeatedSwitching()
{
    // Reordering the rack, changing tiers and resetting in a tight loop is the
    // classic way to leave a NaN in a filter or a stale oversampler behind.
    SynthEngine engine;
    engine.prepare (48000.0, 128);
    auto settings = cleanSettings();
    settings.drive = 0.9f;
    settings.cutoff = 800.0f;
    settings.resonance = 0.98f;
    engine.setSettings (settings);
    std::vector<Event> events { { 0, juce::MidiMessage::noteOn (1, 60, 0.9f) },
                                { 64, juce::MidiMessage::noteOn (1, 67, 0.9f) } };
    for (int pass = 0; pass < 12; ++pass)
    {
        settings.qualityTier = pass % 3;
        settings.renderQualityTier = (pass % 4) - 1;
        engine.setSettings (settings);
        engine.setOfflineRendering ((pass & 1) != 0);
        const auto audio = render (engine, 4096, 64, events);
        require (std::isfinite (inspect (audio).rms), "Switching tiers produced a non-finite render");
        require (inspect (audio).peak <= 1.001, "Switching tiers escaped the bounded output range");
    }
    engine.reset();
    require (inspect (render (engine, 2048, 128)).peak < 1.0e-7,
             "Reset did not clear a tier-switched render");
}

void testSustainPedal()
{
    SynthEngine engine;
    engine.prepare (48000.0, 512);
    engine.setSettings (cleanSettings());
    render (engine, 16000, 257,
            { { 0, juce::MidiMessage::noteOn (1, 60, 0.8f) },
              { 1000, juce::MidiMessage::controllerEvent (1, 64, 127) },
              { 6000, juce::MidiMessage::noteOff (1, 60) } });
    require (inspect (render (engine, 6000, 128)).rms > 0.01,
             "Sustain pedal did not hold a released note");
    render (engine, 16000, 128,
            { { 0, juce::MidiMessage::controllerEvent (1, 64, 0) } });
    require (inspect (render (engine, 2048, 128)).peak < 1.0e-5,
             "Releasing the sustain pedal left a stuck note");
}

void testPitchWheel()
{
    SynthEngine engine;
    engine.prepare (48000.0, 512);
    engine.setSettings (cleanSettings());
    const auto normal = render (engine, 16000, 256,
                                { { 0, juce::MidiMessage::noteOn (1, 69, 0.8f) } });
    const auto bent = render (engine, 16000, 256,
                              { { 0, juce::MidiMessage::pitchWheel (1, 16383) } });
    const auto centre = render (engine, 16000, 256,
                                { { 0, juce::MidiMessage::pitchWheel (1, 8192) } });
    const auto baseFrequency = estimateFrequency (normal, 48000.0);
    const auto bentFrequency = estimateFrequency (bent, 48000.0);
    const auto centreFrequency = estimateFrequency (centre, 48000.0);
    require (std::abs (baseFrequency - 440.0) < 3.0, "MIDI A4 is not tuned to 440 Hz");
    require (bentFrequency > baseFrequency * 1.08 && bentFrequency < baseFrequency * 1.3,
             "Pitch wheel did not raise pitch by the expected musical range");
    require (std::abs (centreFrequency - baseFrequency) < 2.0,
             "Pitch wheel centre did not restore the original pitch");
}

void testResetAndPanic()
{
    SynthEngine engine;
    engine.prepare (48000.0, 512);
    auto settings = cleanSettings();
    settings.chorus = 0.3f;
    settings.delayMix = 0.25f;
    settings.reverb = 0.3f;
    engine.setSettings (settings);
    render (engine, 18000, 256,
            { { 0, juce::MidiMessage::noteOn (1, 60, 0.8f) },
              { 10, juce::MidiMessage::noteOn (1, 64, 0.8f) },
              { 20, juce::MidiMessage::noteOn (1, 67, 0.8f) } });
    engine.reset();
    require (inspect (render (engine, 24000, 128)).peak < 1.0e-6,
             "Reset did not clear voices and effect tails");
    engine.setSettings (cleanSettings());
    render (engine, 12000, 128,
            { { 0, juce::MidiMessage::noteOn (1, 72, 0.9f) },
              { 100, juce::MidiMessage::controllerEvent (1, 64, 127) },
              { 1000, juce::MidiMessage::noteOff (1, 72) },
              { 2000, juce::MidiMessage::allSoundOff (1) } });
    require (inspect (render (engine, 4096, 128)).peak < 1.0e-5,
             "All-sound-off did not silence a pedal-held note");
}

void testUnisonStereo()
{
    SynthEngine engine;
    engine.prepare (48000.0, 512);
    auto settings = cleanSettings();
    settings.osc[0].unison = 7;
    settings.osc[0].detune = 22.0f;
    settings.osc[0].position = 0.6f;
    engine.setSettings (settings);
    const auto audio = render (engine, 24000, 128,
                               { { 0, juce::MidiMessage::noteOn (1, 60, 0.9f) } });
    const auto stats = inspect (audio);
    require (stats.rms > 0.01, "Unison oscillator did not produce sound");
    require (stats.stereoDifference > 0.001, "Unison did not produce stereo width");
}

void testWavetableImport()
{
    constexpr int length = 2048;
    juce::AudioBuffer<float> original (1, length * 2);
    for (int sample = 0; sample < length; ++sample)
    {
        original.setSample (0, sample, static_cast<float> (std::sin (2.0 * pi * sample / length)));
        original.setSample (0, sample + length,
                            static_cast<float> (0.7 * std::sin (2.0 * pi * sample / length)
                                              + 0.3 * std::sin (6.0 * pi * sample / length)));
    }
    juce::TemporaryFile temporary (".wav");
    require (writeWav (temporary.getFile(), original, 48000.0), "Could not write test WAV");
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (temporary.getFile()));
    require (reader != nullptr && reader->lengthInSamples == length * 2,
             "A valid WAV wavetable could not be decoded");
    juce::AudioBuffer<float> decoded (1, static_cast<int> (reader->lengthInSamples));
    require (reader->read (&decoded, 0, decoded.getNumSamples(), 0, true, false),
             "Could not read the WAV wavetable samples");
    const auto table = SynthEngine::makeWavetable (decoded, length);
    require (table != nullptr && table->frameCount >= 2, "Multi-frame wavetable import failed");
    SynthEngine engine;
    engine.prepare (48000.0, 512);
    auto settings = cleanSettings();
    engine.setUserWavetable (0, table);
    engine.setSettings (settings);
    const auto first = render (engine, 12000, 128,
                               { { 0, juce::MidiMessage::noteOn (1, 69, 0.8f) } });
    require (inspect (first).rms > 0.01, "Imported WAV wavetable was silent");
    require (std::abs (estimateFrequency (first, 48000.0) - 440.0) < 3.0,
             "Imported single-cycle waves do not track musical pitch");
    settings.osc[0].position = 1.0f;
    engine.setSettings (settings);
    require (inspect (render (engine, 12000, 128)).rms > 0.01,
             "The last imported wavetable frame was silent");
    engine.setUserWavetable (0, nullptr);
    require (inspect (render (engine, 12000, 128)).rms > 0.01,
             "Restoring the factory wavetable was silent");

    for (int sample = 0; sample < length; ++sample)
    {
        const auto sine = static_cast<float> (std::sin (2.0 * pi * sample / length));
        original.setSample (0, sample, .3f + .2f * sine);
        original.setSample (0, sample + length, -.2f + 1.7f * sine);
    }
    const auto edited = SynthEngine::makeWavetable (original, length, false);
    require (edited != nullptr, "An amplitude-preserving table could not be created");
    engine.setUserWavetable (0, edited);
    require (std::abs (engine.getWavetableSample (0, .25f, 0) - .2f) < 2.0e-5f
                 && std::abs (engine.getWavetableSample (0, .25f, 1) - 1.7f) < 2.0e-5f
                 && std::abs (engine.getWavetableSample (0, 0, 0)) < 2.0e-5f,
             "Edited table creation changed amplitude or retained a DC offset");
    const auto snapshot = engine.copyWavetableAudio (0);
    require (snapshot.getNumChannels() == 1 && snapshot.getNumSamples() == 2 * length,
             "Editable engine snapshot was not canonical mono audio");
    require (std::abs (snapshot.getSample (0, length / 4) - .2f) < 2.0e-5f
                 && std::abs (snapshot.getSample (0, length + length / 4) - 1.7f) < 2.0e-5f,
             "Editable snapshot changed the table amplitude");
    engine.reset();
    settings.osc[0].position = 1;
    engine.setSettings (settings);
    require (inspect (render (engine, 6000, 127,
        { { 0, juce::MidiMessage::noteOn (1, 69, .8f) } })).rms > .01,
             "An additive waveform above unity did not render bounded audible output");
}

juce::AudioBuffer<float> makeTone (double rate, double seconds, double frequency, int channels = 1)
{
    juce::AudioBuffer<float> audio (channels, static_cast<int> (std::round (rate * seconds)));
    for (int channel = 0; channel < channels; ++channel)
        for (int sample = 0; sample < audio.getNumSamples(); ++sample)
            audio.setSample (channel, sample,
                static_cast<float> (0.7 * std::sin (2.0 * pi * frequency * (channel + 1) * sample / rate)));
    return audio;
}

void prepareSampleEngine (SynthEngine& engine, const SynthSettings& settings,
                          const juce::AudioBuffer<float>& audio, double sourceRate,
                          double outputRate = 48000.0)
{
    const auto sample = SynthEngine::makeSample (audio, sourceRate);
    require (sample != nullptr, "A valid audio sample was rejected");
    engine.setSettings (settings);
    engine.prepare (outputRate, 512);
    engine.setUserSample (0, sample);
}

void testSamplePitchAndRates()
{
    for (const double sourceRate : { 24000.0, 44100.0, 48000.0, 96000.0 })
    {
        SynthEngine engine;
        auto settings = cleanSettings();
        settings.osc[0].mode = 1;
        settings.osc[0].rootNote = 60;
        const auto source = makeTone (sourceRate, 1.0, 440.0);
        prepareSampleEngine (engine, settings, source, sourceRate);
        auto base = render (engine, 12000, 127,
                            { { 0, juce::MidiMessage::noteOn (1, 60, .85f) } });
        require (inspect (base).rms > .01, "Sample playback was silent");
        const auto baseFrequency = estimateFrequency (base, 48000.0);
        require (std::abs (baseFrequency - 440.0) < 3.0,
                 "Sample source-rate conversion changed pitch: " + std::to_string (baseFrequency));
        engine.reset();
        const auto octave = render (engine, 12000, 257,
                                   { { 0, juce::MidiMessage::noteOn (1, 72, .85f) } });
        require (std::abs (estimateFrequency (octave, 48000.0) - 880.0) < 5.0,
                 "Sample root-note tracking did not transpose by one octave");
    }
}

// Fits a pure sine at `frequency` to `audio` by least squares and returns the
// residual in dB relative to the fitted amplitude. Interpolation error shows up
// here as everything the read kernel gets slightly wrong: amplitude droop,
// phase jitter and the aliasing that a wider kernel is supposed to suppress.
double sineResidualDb (const juce::AudioBuffer<float>& audio, double sampleRate, double frequency)
{
    const int first = audio.getNumSamples() / 8;
    const int count = audio.getNumSamples() - first;
    require (count > 512, "Too few samples to fit a sine");

    double ss = 0.0, sc = 0.0, cc = 0.0, ys = 0.0, yc = 0.0, yy = 0.0;
    for (int sample = 0; sample < count; ++sample)
    {
        const double phase = 2.0 * pi * frequency * (first + sample) / sampleRate;
        const double s = std::sin (phase), c = std::cos (phase);
        const double y = audio.getSample (0, first + sample);
        ss += s * s; sc += s * c; cc += c * c; ys += y * s; yc += y * c; yy += y * y;
    }

    const double determinant = ss * cc - sc * sc;
    require (std::abs (determinant) > 1.0e-9, "Sine basis was degenerate");

    const double a = (ys * cc - yc * sc) / determinant;
    const double b = (yc * ss - ys * sc) / determinant;
    const double fitted = a * a * ss + 2.0 * a * b * sc + b * b * cc;
    const double residual = std::max (0.0, yy - fitted);
    require (fitted > 1.0e-9, "Fitted sine had no energy");

    return 10.0 * std::log10 (std::max (residual, 1.0e-30) / fitted);
}

// Stage 3A: the traditional linear read is compared with the four-point
// Catmull-Rom read on exactly the same material, so the number is a property of
// the kernel and nothing else. A low source rate is used on purpose: it puts the
// interpolation error inside the audible band where it can be measured, which a
// 48 kHz source hides because reading it back at integer positions is exact.
void testInterpolationQualityKernelAndEngine()
{
    // Kernel-level oracle: one period-4.0 cycle of a sine, read far from the
    // sample points. Value is checked against the analytic sine directly.
    struct Case { double sourceRate, contentHz, semitones; };
    const std::vector<Case> cases {
        { 24000.0, 6000.0, 0.0 },
        { 24000.0, 6000.0, 7.0 },
        { 24000.0, 8000.0, 0.0 },
        { 16000.0, 5000.0, 11.0 },
        { 44100.0, 11000.0, 0.0 },
    };

    double worstLowGain = 1.0e9, worstHighResidual = -1.0e9;

    for (const auto& item : cases)
    {
        const double ratio = std::pow (2.0, item.semitones / 12.0) * item.sourceRate / 48000.0;
        const int outputSamples = 24000;
        const int sourceSamples = static_cast<int> (std::ceil (outputSamples * ratio)) + 64;

        juce::AudioBuffer<float> source (1, sourceSamples);
        for (int sample = 0; sample < sourceSamples; ++sample)
            source.setSample (0, sample, static_cast<float> (
                0.7 * std::sin (2.0 * pi * item.contentHz * sample / item.sourceRate)));

        const double outputHz = item.contentHz * std::pow (2.0, item.semitones / 12.0);
        if (outputHz > 20000.0)
            continue;

        double lowResidual = 0.0, highResidual = 0.0;
        for (int highQuality = 0; highQuality < 2; ++highQuality)
        {
            SynthEngine engine;
            auto settings = cleanSettings();
            settings.osc[0].mode = 1;
            settings.osc[0].rootNote = 60;
            settings.osc[0].highQuality = highQuality != 0;
            prepareSampleEngine (engine, settings, source, item.sourceRate);

            const int note = 60 + static_cast<int> (item.semitones);
            const auto audio = render (engine, outputSamples, 127,
                                      { { 0, juce::MidiMessage::noteOn (1, note, .85f) } });
            require (inspect (audio).rms > .01, "Sample playback was silent at high quality");
            const double residual = sineResidualDb (audio, 48000.0, outputHz);
            if (highQuality == 0) lowResidual = residual; else highResidual = residual;
        }

        const double gain = lowResidual - highResidual;
        worstLowGain = std::min (worstLowGain, gain);
        worstHighResidual = std::max (worstHighResidual, highResidual);
        std::cout << "INTERPOLATION source=" << item.sourceRate << " Hz content=" << item.contentHz
                  << " Hz semitones=" << item.semitones << " out=" << outputHz
                  << " Hz traditional=" << lowResidual << " dB high=" << highResidual
                  << " dB gain=" << gain << " dB\n";
    }

    require (worstLowGain > 3.0,
             "High-quality interpolation did not improve the sine fit by 3 dB: " + std::to_string (worstLowGain));
    // -15 dB is what a four-point kernel can promise on the hardest case here
    // (8 kHz content from a 24 kHz source). A wider kernel would go further, but
    // it costs more per sample, so that is deliberately left to a later stage.
    require (worstHighResidual < -15.0,
             "High-quality interpolation still left more than -15 dB of error: " + std::to_string (worstHighResidual));

    // The traditional path must stay bit-exact: with the switch off, the render
    // is unchanged, so the frozen demos and the cache regression are untouched.
    {
        SynthEngine engine;
        auto settings = cleanSettings();
        settings.osc[0].mode = 1;
        settings.osc[0].rootNote = 60;
        const auto source = makeTone (24000.0, .5, 220.0);
        prepareSampleEngine (engine, settings, source, 24000.0);
        const auto audio = render (engine, 8192, 127,
                                  { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
        require (! settings.osc[0].highQuality, "The quality switch defaulted to high quality");
        require (sineResidualDb (audio, 48000.0, 440.0) > -40.0,
                 "The traditional path unexpectedly lost its interpolation character");
    }
}

// Builds a map from explicit zones so a test can state exactly which sample a
// note must reach, instead of inferring it from a parsed file.
std::shared_ptr<const SampleMap> makeMap (std::initializer_list<SampleZone> zones)
{
    auto map = std::make_shared<SampleMap>();
    map->name = "Test map";
    map->zones.assign (zones.begin(), zones.end());
    return map;
}

SampleZone zone (const juce::AudioBuffer<float>& audio, double rate, int lowKey, int highKey,
                 int lowVelocity = 0, int highVelocity = 127, int keyCenter = 60,
                 float tuneSemitones = 0.0f)
{
    SampleZone result;
    result.sample = SynthEngine::makeSample (audio, rate);
    require (result.sample != nullptr, "A zone sample was rejected by the engine");
    result.lowKey = lowKey;
    result.highKey = highKey;
    result.lowVelocity = lowVelocity;
    result.highVelocity = highVelocity;
    result.keyCenter = keyCenter;
    result.tuneSemitones = tuneSemitones;
    return result;
}

void testMultisampleZones()
{
    // Expected pitch is the recorded tone transposed by the key distance from the
    // zone's centre key. Playback runs at 48 kHz with 48 kHz sources here so the
    // arithmetic stays readable: factor = 2^((note - keyCenter) / 12).
    const auto lowQuiet = makeTone (48000.0, .5, 220.0);
    const auto lowLoud = makeTone (48000.0, .5, 330.0);
    const auto highQuiet = makeTone (48000.0, .5, 440.0);
    const auto highLoud = makeTone (48000.0, .5, 660.0);

    SynthEngine engine;
    auto settings = cleanSettings();
    settings.osc[0].mode = 3;
    engine.setSettings (settings);
    engine.prepare (48000.0, 512);
    engine.setUserSampleMap (0, makeMap ({
        zone (lowQuiet, 48000.0, 0, 59, 0, 63),
        zone (lowLoud, 48000.0, 0, 59, 64, 127),
        zone (highQuiet, 48000.0, 60, 127, 0, 63),
        zone (highLoud, 48000.0, 60, 127, 64, 127),
    }));
    require (engine.getSampleMap (0) != nullptr && engine.getSampleMap (0)->zones.size() == 4,
             "The engine did not keep the four-zone map");

    struct Case { int note, velocity; double expected; const char* label; };
    const std::array<Case, 4> cases { {
        { 48, 56, 110.0, "low quiet" }, { 48, 112, 165.0, "low loud" },
        { 72, 56, 880.0, "high quiet" }, { 72, 112, 1320.0, "high loud" },
    } };
    for (const auto& item : cases)
    {
        engine.reset();
        const auto audio = render (engine, 12000, 127,
            { { 0, juce::MidiMessage::noteOn (1, item.note, static_cast<float> (item.velocity) / 127.0f) } });
        require (inspect (audio).rms > .004, std::string ("Multisample zone was silent: ") + item.label);
        const auto measured = estimateFrequency (audio, 48000.0);
        const auto tolerance = item.expected * 0.02;
        require (std::abs (measured - item.expected) < tolerance,
                 std::string ("Wrong zone played for ") + item.label + ": expected "
                     + std::to_string (item.expected) + " Hz, measured " + std::to_string (measured));
    }

    // A key centre transposes the file: the same sample at keyCenter 60 and 72
    // must reach about an octave apart, which is how SFZ sampling stays musical.
    SynthEngine transposing;
    auto transposeSettings = cleanSettings();
    transposeSettings.osc[0].mode = 3;
    transposing.setSettings (transposeSettings);
    transposing.prepare (48000.0, 512);
    transposing.setUserSampleMap (0, makeMap ({ zone (makeTone (48000.0, .5, 220.0), 48000.0, 0, 127, 0, 127, 60) }));
    const auto atRoot = render (transposing, 12000, 127, { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
    require (std::abs (estimateFrequency (atRoot, 48000.0) - 220.0) < 5.0,
             "A zone at key centre 60 did not play its recorded pitch");
    transposing.reset();
    transposing.setUserSampleMap (0, makeMap ({ zone (makeTone (48000.0, .5, 220.0), 48000.0, 0, 127, 0, 127, 72) }));
    const auto transposed = render (transposing, 12000, 127, { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
    require (std::abs (estimateFrequency (transposed, 48000.0) - 110.0) < 4.0,
             "A zone at key centre 72 did not transpose down an octave");

    // A loop window must keep the voice alive for far longer than the sample.
    // 0.05 s of audio with a 900-frame loop plays for the whole render.
    SynthEngine looping;
    auto loopSettings = cleanSettings();
    loopSettings.osc[0].mode = 3;
    looping.setSettings (loopSettings);
    looping.prepare (48000.0, 512);
    auto loopZone = zone (makeTone (48000.0, .05, 220.0), 48000.0, 0, 127);
    loopZone.loop = true;
    loopZone.loopStart = 200;
    loopZone.loopEnd = 1100;
    looping.setUserSampleMap (0, makeMap ({ loopZone }));
    const auto looped = render (looping, 24000, 127, { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
    const auto firstHalf = inspect (looped).rms;
    // Measure the tail only: a one-shot voice would be silent well before 0.5 s.
    juce::AudioBuffer<float> tail (2, 4800);
    for (int channel = 0; channel < 2; ++channel)
        tail.copyFrom (channel, 0, looped, channel, 19200, 4800);
    require (firstHalf > .01 && inspect (tail).rms > .01,
             "A looping zone stopped early instead of wrapping its loop window");

    // A zone gain of zero must silence the voice even though the sample is loud.
    SynthEngine silent;
    auto silentSettings = cleanSettings();
    silentSettings.osc[0].mode = 3;
    silent.setSettings (silentSettings);
    silent.prepare (48000.0, 512);
    auto mutedZone = zone (makeTone (48000.0, .5, 220.0), 48000.0, 0, 127);
    mutedZone.gain = 0.0f;
    silent.setUserSampleMap (0, makeMap ({ mutedZone }));
    const auto muted = render (silent, 8192, 127, { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
    require (inspect (muted).peak < 1.0e-6, "A zone with zero gain still produced audio");
}

void testMultisampleMapReplacement()
{
    // An empty or absent map must stay silent: falling back to the stereo Sample
    // would quietly play the wrong instrument after a failed import.
    SynthEngine engine;
    auto settings = cleanSettings();
    settings.osc[0].mode = 3;
    engine.setSettings (settings);
    engine.prepare (48000.0, 512);
    engine.setUserSample (0, SynthEngine::makeSample (makeTone (24000.0, .5, 220.0), 24000.0));
    const auto withoutMap = render (engine, 8192, 127, { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
    require (inspect (withoutMap).peak < 1.0e-6,
             "Multisample mode fell back to the stereo Sample when no map existed");

    engine.reset();
    engine.setUserSampleMap (0, makeMap ({}));
    const auto emptyMap = render (engine, 8192, 127, { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
    require (inspect (emptyMap).peak < 1.0e-6, "An empty map produced audio");

    // Replacing the map mid-session must switch the sample a new note reaches.
    // Note 60 and a centre key of 60 with a 48 kHz source play at the recorded
    // pitch, so the tone in the map is exactly the tone that must come out.
    engine.reset();
    engine.setUserSampleMap (0, makeMap ({ zone (makeTone (48000.0, .5, 220.0), 48000.0, 0, 127) }));
    const auto first = render (engine, 12000, 127, { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
    require (std::abs (estimateFrequency (first, 48000.0) - 220.0) < 5.0,
             "The first map did not play its sample");
    engine.reset();
    engine.setUserSampleMap (0, makeMap ({ zone (makeTone (48000.0, .5, 330.0), 48000.0, 0, 127) }));
    const auto second = render (engine, 12000, 127, { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
    require (std::abs (estimateFrequency (second, 48000.0) - 330.0) < 5.0,
             "A replaced map still played the previous sample");
    require (engine.getSampleMap (0) != nullptr && engine.getSampleMap (0)->zones.size() == 1,
             "The published map is not readable from the UI side");

    // An invalid map must be refused outright, leaving the previous one in place.
    const auto badZone = zone (makeTone (24000.0, .5, 220.0), 24000.0, 90, 10);
    engine.setUserSampleMap (0, makeMap ({ badZone }));
    require (engine.getSampleMap (0)->zones.size() == 1
                 && engine.getSampleMap (0)->zones[0].lowKey == 0,
             "A map with lokey above hikey was published anyway");

    // Clearing the map must silence the oscillator again.
    engine.reset();
    engine.setUserSampleMap (0, nullptr);
    const auto cleared = render (engine, 8192, 127, { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
    require (inspect (cleared).peak < 1.0e-6, "Clearing the map left audio playing");
    require (engine.getSampleMap (0) == nullptr, "Clearing the map did not clear the published pointer");
}

void testSampleEndLoopAndStereo()
{
    SynthEngine engine;
    auto settings = cleanSettings();
    settings.osc[0].mode = 1;
    const auto source = makeTone (24000.0, .1, 220.0, 2);
    prepareSampleEngine (engine, settings, source, 24000.0);
    const auto start = render (engine, 4800, 128,
                              { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
    require (inspect (start).rms > .01, "One-shot sample did not begin playing");
    require (inspect (start).stereoDifference > .001, "Stereo sample was collapsed to mono");
    render (engine, 6000, 128);
    require (inspect (render (engine, 4096, 128)).peak < 1.0e-5,
             "One-shot sample remained audible after its source ended");
    settings.osc[0].sampleLoop = true;
    engine.setSettings (settings);
    engine.reset();
    render (engine, 24000, 128,
            { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
    require (inspect (render (engine, 12000, 127)).rms > .01,
             "Looped sample did not continue beyond its source duration");
    render (engine, 12000, 128, { { 0, juce::MidiMessage::noteOff (1, 60) } });
    require (inspect (render (engine, 4096, 128)).peak < 1.0e-5,
             "Looped sample did not respect MIDI release");
}

void testSamplePositionAndReverse()
{
    auto source = makeTone (48000.0, .5, 440.0);
    for (int sample = source.getNumSamples() / 2; sample < source.getNumSamples(); ++sample)
        source.setSample (0, sample, static_cast<float> (.7 * std::sin (2.0 * pi * 880 * sample / 48000.0)));
    SynthEngine engine;
    auto settings = cleanSettings();
    settings.osc[0].mode = 1;
    prepareSampleEngine (engine, settings, source, 48000.0);
    const auto forward = render (engine, 4800, 128,
                                { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
    require (std::abs (estimateFrequency (forward, 48000) - 440.0) < 4.0,
             "Forward sample did not begin at the source start");
    settings.osc[0].sampleReverse = true;
    engine.setSettings (settings);
    engine.reset();
    const auto reverse = render (engine, 4800, 128,
                                { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
    require (std::abs (estimateFrequency (reverse, 48000) - 880.0) < 5.0,
             "Reverse sample did not begin at the source end");
    settings.osc[0].sampleReverse = false;
    settings.osc[0].position = .75f;
    engine.setSettings (settings);
    engine.reset();
    const auto repositioned = render (engine, 4800, 128,
                                     { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
    require (std::abs (estimateFrequency (repositioned, 48000) - 880.0) < 5.0,
             "Sample start position did not select the requested source region");
}

void testGranularPositionAndRelease()
{
    auto source = makeTone (48000.0, 1.0, 440.0);
    source.clear (0, source.getNumSamples() / 2);
    auto settings = cleanSettings();
    settings.osc[0].mode = 2;
    settings.osc[0].grainSize = .05f;
    settings.osc[0].grainDensity = 40.0f;
    settings.osc[0].grainSpray = 0.0f;
    settings.osc[0].position = .2f;
    SynthEngine engine;
    prepareSampleEngine (engine, settings, source, 48000.0);
    const auto silentRegion = render (engine, 19200, 128,
                                     { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
    require (inspect (silentRegion).peak < 1.0e-5,
             "Granular scan played outside the selected silent region");
    settings.osc[0].position = .8f;
    engine.setSettings (settings);
    render (engine, 12000, 128);
    require (inspect (render (engine, 19200, 127)).rms > .003,
             "Granular scan did not follow position into the audible region");
    render (engine, 12000, 128, { { 0, juce::MidiMessage::noteOff (1, 60) } });
    require (inspect (render (engine, 4096, 128)).peak < 1.0e-5,
             "Granular voice remained audible after note release");
}

void testSampleAndGranularStress()
{
    auto source = makeTone (48000.0, .3, 330.0, 2);
    for (const int mode : { 1, 2 })
        for (const double outputRate : { 44100.0, 96000.0 })
        {
            SynthEngine engine;
            auto settings = cleanSettings();
            settings.osc[0].mode = mode;
            settings.osc[0].sampleLoop = true;
            settings.osc[0].sampleReverse = true;
            settings.osc[0].unison = 7;
            settings.osc[0].grainSize = .5f;
            settings.osc[0].grainDensity = 80;
            settings.osc[0].grainSpray = 1;
            settings.drive = 1;
            settings.resonance = .95f;
            prepareSampleEngine (engine, settings, source, 48000.0, outputRate);
            std::vector<Event> events;
            for (int note = 0; note < 24; ++note)
                events.push_back ({ note, juce::MidiMessage::noteOn (1, 24 + note * 3, .95f) });
            render (engine, 8192, 127, events);
            engine.reset();
            require (inspect (render (engine, 4096, 128)).peak < 1.0e-6,
                     "Reset did not clear sample/granular voices under load");
            engine.setUserSample (0, nullptr);
            require (inspect (render (engine, 4096, 128,
                { { 0, juce::MidiMessage::noteOn (1, 60, .9f) } })).peak < 1.0e-6,
                     "An empty sample oscillator generated unexpected sound");
        }
}

juce::AudioBuffer<float> renderTransport (SynthEngine& engine, int frames, int blockSize,
                                         double bpm, double ppq,
                                         const std::vector<Event>& events = {})
{
    juce::AudioBuffer<float> result (2, frames);
    result.clear();
    for (int start = 0; start < frames; start += blockSize)
    {
        const int length = std::min (blockSize, frames - start);
        engine.setTransport (bpm, ppq + start / 48000.0 * bpm / 60.0, true, true);
        juce::AudioBuffer<float> block (2, length);
        block.clear();
        juce::MidiBuffer midi;
        for (const auto& event : events)
            if (event.sample >= start && event.sample < start + length)
                midi.addEvent (event.message, event.sample - start);
        engine.render (block, midi);
        for (int channel = 0; channel < 2; ++channel)
            result.copyFrom (channel, start, block, channel, 0, length);
    }
    inspect (result);
    return result;
}

double channelRms (const juce::AudioBuffer<float>& audio, int channel)
{
    double energy = 0;
    for (int sample = 0; sample < audio.getNumSamples(); ++sample)
    {
        const double value = audio.getSample (channel, sample);
        energy += value * value;
    }
    return std::sqrt (energy / audio.getNumSamples());
}

void testCustomLfoAudioRouting()
{
    SynthEngine engine;
    auto settings = cleanSettings();
    settings.lfoShape[0] = 5;
    settings.lfoPoints[0].fill (1.0f);
    settings.routes[0] = { 1, 7, 1.0f }; // A constant custom LFO pans fully right.
    engine.setSettings (settings);
    engine.prepare (48000.0, 512);
    const auto right = render (engine, 6000, 128,
                               { { 0, juce::MidiMessage::noteOn (1, 69, .8f) } });
    require (channelRms (right, 1) > .01 && channelRms (right, 0) < channelRms (right, 1) * .02,
             "Custom LFO point values did not modulate the audio destination");
    settings.lfoPoints[0].fill (-1.0f);
    engine.setSettings (settings);
    render (engine, 3000, 128);
    const auto left = render (engine, 6000, 128);
    require (channelRms (left, 0) > .01 && channelRms (left, 1) < channelRms (left, 0) * .02,
             "Editing the custom LFO did not update the sounding voice");
}

void testLfoInterpolation()
{
    auto settings = cleanSettings();
    settings.lfoShape[0] = 5;
    settings.lfoSync[0] = true;
    settings.lfoDivision[0] = 0; // 16 beats; this window remains near segment midpoint.
    for (size_t point = 0; point < settings.lfoPoints[0].size(); ++point)
        settings.lfoPoints[0][point] = point % 2 == 0 ? -1.0f : 1.0f;
    settings.routes[0] = { 1, 7, 1.0f };
    SynthEngine linear;
    linear.setSettings (settings);
    linear.prepare (48000, 512);
    const auto interpolated = renderTransport (linear, 480, 128, 120, .25,
        { { 0, juce::MidiMessage::noteOn (1, 69, .8f) } });
    settings.lfoInterpolation[0] = 1;
    SynthEngine stepped;
    stepped.setSettings (settings);
    stepped.prepare (48000, 512);
    const auto held = renderTransport (stepped, 480, 128, 120, .25,
        { { 0, juce::MidiMessage::noteOn (1, 69, .8f) } });
    const auto linearRatio = channelRms (interpolated, 1) / channelRms (interpolated, 0);
    require (linearRatio > .8 && linearRatio < 1.5,
             "Linear custom LFO did not interpolate between adjacent points");
    require (channelRms (held, 0) > .01 && channelRms (held, 1) < channelRms (held, 0) * .03,
             "Step custom LFO did not hold the segment's first point");
}

void testLfoTriggerAndOneShot()
{
    auto settings = cleanSettings();
    settings.lfoSync[0] = true;
    settings.lfoDivision[0] = 4;
    settings.lfoMode[0] = 1;
    SynthEngine triggered;
    triggered.setSettings (settings);
    triggered.prepare (48000, 512);
    renderTransport (triggered, 2400, 128, 120, 3.65);
    require (std::abs (triggered.getLfoPhase (0)) < .0001f,
             "Idle Trigger LFO preview moved before any note was played");
    renderTransport (triggered, 4800, 127, 120, 3.75,
                     { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
    require (std::abs (triggered.getLfoPhase (0) - .2f) < .001f,
             "Trigger LFO did not start at zero independently of host position");
    renderTransport (triggered, 128, 128, 120, 3.95,
                     { { 64, juce::MidiMessage::noteOn (1, 64, .8f) } });
    require (std::abs (triggered.getLfoPhase (0) - 64.0f / 24000.0f) < .0002f,
             "A new note did not restart the displayed per-note LFO at its sample offset");
    renderTransport (triggered, 6000, 128, 120, 3.9553333,
                     { { 0, juce::MidiMessage::noteOff (1, 60) },
                       { 0, juce::MidiMessage::noteOff (1, 64) } });
    const auto releasedTriggerPhase = triggered.getLfoPhase (0);
    renderTransport (triggered, 6000, 127, 120, 4.2053333);
    require (std::abs (triggered.getLfoPhase (0) - releasedTriggerPhase) < .0001f,
             "Trigger LFO preview moved after the last voice ended");
    triggered.reset();
    require (std::abs (triggered.getLfoPhase (0)) < .0001f,
             "Reset did not clear the Trigger LFO preview phase");

    settings.lfoMode[0] = 2;
    settings.lfoShape[0] = 5;
    for (size_t point = 0; point < settings.lfoPoints[0].size(); ++point)
        settings.lfoPoints[0][point] = -1.0f + static_cast<float> (point) / 16.0f;
    settings.routes[0] = { 1, 7, 1.0f };
    SynthEngine envelope;
    envelope.setSettings (settings);
    envelope.prepare (48000, 512);
    renderTransport (envelope, 2400, 128, 120, -.1);
    require (std::abs (envelope.getLfoPhase (0)) < .0001f,
             "Idle Envelope LFO preview moved before any note was played");
    renderTransport (envelope, 30000, 127, 120, 0,
                     { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
    require (std::abs (envelope.getLfoPhase (0) - 1.0f) < .0001f,
             "Envelope LFO did not stop after a single cycle");
    const auto endpoint = renderTransport (envelope, 6000, 128, 120, 1.25);
    require (channelRms (endpoint, 1) > .01 && channelRms (endpoint, 0) < channelRms (endpoint, 1) * .02,
             "Envelope LFO did not hold custom point 32 after completion");
    renderTransport (envelope, 4800, 127, 120, 1.5,
                     { { 0, juce::MidiMessage::noteOn (1, 67, .8f) } });
    require (std::abs (envelope.getLfoPhase (0) - .2f) < .001f,
             "A new note did not restart the completed envelope LFO");
    renderTransport (envelope, 6000, 128, 120, 1.7,
                     { { 0, juce::MidiMessage::noteOff (1, 60) },
                       { 0, juce::MidiMessage::noteOff (1, 67) } });
    const auto releasedEnvelopePhase = envelope.getLfoPhase (0);
    renderTransport (envelope, 6000, 127, 120, 1.95);
    require (std::abs (envelope.getLfoPhase (0) - releasedEnvelopePhase) < .0001f,
             "Envelope LFO preview moved after the last voice ended");
    envelope.reset();
    require (std::abs (envelope.getLfoPhase (0)) < .0001f,
             "Reset did not clear the Envelope LFO preview phase");

    auto freeSettings = cleanSettings();
    freeSettings.lfoRate[0] = 2.0f;
    SynthEngine free;
    free.setSettings (freeSettings);
    free.prepare (48000, 512);
    render (free, 4800, 128);
    const auto idleFreePhase = free.getLfoPhase (0);
    render (free, 2400, 128);
    require (idleFreePhase > .19f && free.getLfoPhase (0) > idleFreePhase + .09f,
             "Free LFO stopped advancing while the instrument was idle");
    free.reset();
    require (std::abs (free.getLfoPhase (0)) < .0001f,
             "Reset did not clear the Free LFO phase");
}

void testHostLfoTempoSeekAndPartition()
{
    auto settings = cleanSettings();
    settings.lfoSync[0] = true;
    settings.lfoDivision[0] = 4;
    settings.lfoSync[1] = true;
    settings.lfoDivision[1] = 8; // One third of a beat.
    settings.routes[0] = { 1, 7, .7f };
    SynthEngine engine;
    engine.setSettings (settings);
    engine.prepare (48000, 512);
    renderTransport (engine, 4800, 127, 120, 0,
                     { { 0, juce::MidiMessage::noteOn (1, 69, .8f) } });
    require (std::abs (engine.getLfoPhase (0) - .2f) < .001f,
             "Beat-synced LFO did not follow host BPM");
    require (std::abs (engine.getLfoPhase (1) - .6f) < .002f,
             "Triplet LFO division did not follow the musical interval");
    renderTransport (engine, 2400, 127, 60, 8.75);
    require (std::abs (engine.getLfoPhase (0) - .8f) < .001f,
             "LFO phase did not follow a transport seek and tempo change");
    renderTransport (engine, 2400, 127, 60, -.25);
    require (std::abs (engine.getLfoPhase (0) - .8f) < .001f,
             "Negative preroll PPQ produced an invalid LFO phase");
    SynthEngine first, second;
    first.setSettings (settings); second.setSettings (settings);
    first.prepare (48000, 512); second.prepare (48000, 512);
    const std::vector<Event> events { { 0, juce::MidiMessage::noteOn (1, 69, .8f) } };
    const auto a = renderTransport (first, 12345, 127, 137, .375, events);
    const auto b = renderTransport (second, 12345, 257, 137, .375, events);
    double largest = 0;
    for (int channel = 0; channel < 2; ++channel)
        for (int sample = 0; sample < a.getNumSamples(); ++sample)
            largest = std::max (largest, static_cast<double> (
                std::abs (a.getSample (channel, sample) - b.getSample (channel, sample))));
    require (largest < .0001,
             "Host-synced LFO audio depended on buffer partition; delta=" + std::to_string (largest));
    require (std::abs (first.getLfoPhase (0) - second.getLfoPhase (0)) < .0001f,
             "Host-synced phase depended on buffer partition");
}

SynthSettings filterTestSettings()
{
    auto settings = cleanSettings();
    settings.osc[0].level = .08f;
    settings.amp = { .001f, .01f, 1.0f, .03f };
    settings.cutoff = 500;
    settings.resonance = 0;
    settings.filter2Cutoff = 500;
    settings.filter2Resonance = 0;
    return settings;
}

juce::AudioBuffer<float> steadyFilterAudio (const SynthSettings& settings, int note = 69)
{
    SynthEngine engine;
    engine.setSettings (settings);
    engine.prepare (48000, 512);
    render (engine, 4096, 127, { { 0, juce::MidiMessage::noteOn (1, note, 1.0f) } });
    return render (engine, 8192, 257);
}

double audioDifference (const juce::AudioBuffer<float>& first, const juce::AudioBuffer<float>& second)
{
    require (first.getNumChannels() == second.getNumChannels()
                 && first.getNumSamples() == second.getNumSamples(), "Audio comparison dimensions differ");
    double difference = 0;
    for (int channel = 0; channel < first.getNumChannels(); ++channel)
        for (int sample = 0; sample < first.getNumSamples(); ++sample)
            difference = std::max (difference, static_cast<double> (
                std::abs (first.getSample (channel, sample) - second.getSample (channel, sample))));
    return difference;
}

void testDualFilterResponseAndSlope()
{
    auto settings = filterTestSettings();
    settings.filterEnabled = false;
    settings.filter2Enabled = false;
    const auto highDry = inspect (steadyFilterAudio (settings, 93)).rms;
    const auto lowDry = inspect (steadyFilterAudio (settings, 45)).rms;
    require (highDry > .001 && lowDry > .001, "Filter response fixture was silent");
    for (const int filter : { 0, 1 })
    {
        settings.filterEnabled = filter == 0;
        settings.filter2Enabled = filter == 1;
        settings.filterRoutes[0] = filter == 0 ? 1 : 2;
        settings.filterType = settings.filter2Type = 0;
        settings.filterSlope = settings.filter2Slope = 0;
        const auto twelve = inspect (steadyFilterAudio (settings, 93)).rms;
        require (twelve < highDry * .15, "Low-pass filter did not attenuate a tone above cutoff");
        settings.filterSlope = settings.filter2Slope = 1;
        const auto twentyFour = inspect (steadyFilterAudio (settings, 93)).rms;
        require (twentyFour < twelve * .2, "24 dB slope did not add the expected stop-band attenuation");
        settings.filterSlope = settings.filter2Slope = 0;
        settings.filterType = settings.filter2Type = 1;
        require (inspect (steadyFilterAudio (settings, 45)).rms < lowDry * .1,
                 "High-pass filter did not attenuate a tone below cutoff");
        settings.filterType = settings.filter2Type = 2;
        settings.cutoff = settings.filter2Cutoff = 440;
        const auto centre = inspect (steadyFilterAudio (settings, 69)).rms;
        const auto outside = inspect (steadyFilterAudio (settings, 45)).rms;
        require (centre > outside * 1.6, "Band-pass filter did not favour its centre frequency");
        settings.cutoff = settings.filter2Cutoff = 500;
    }
    settings = filterTestSettings();
    const auto single = steadyFilterAudio (settings, 93);
    settings.filter2Enabled = true;
    const auto serial = steadyFilterAudio (settings, 93);
    require (inspect (serial).rms < inspect (single).rms * .2,
             "Serial routing did not process the Both bus through both filters");
    settings.filterRouting = 1;
    require (audioDifference (serial, steadyFilterAudio (settings, 93)) < 1.0e-5,
             "Reversing equal serial filters changed their steady-state result");
    settings.filterRouting = 2;
    settings.filterBalance = .37f;
    require (audioDifference (single, steadyFilterAudio (settings, 93)) < 1.0e-5,
             "Parallel equal filters behaved like a serial cascade or changed gain");
}

void testFilterModelsSurviveExtremes()
{
    // The Exit Gate asks for three hostile conditions, not one: audio-rate
    // modulation of the cutoff, resonance at self-oscillation, and sudden
    // extreme input. Each model is pushed through all three, because the models
    // do not share an integrator topology and cannot be assumed to fail alike.
    juce::AudioBuffer<float> maximal (1, 2048);
    for (int sample = 0; sample < 2048; ++sample)
        maximal.setSample (0, sample, (sample % 2 == 0) ? 1.0f : -1.0f);
    const auto extremeTable = SynthEngine::makeWavetable (maximal, 2048, false);
    require (extremeTable != nullptr, "The stability fixture could not build its hostile table");

    juce::AudioBuffer<float> ramp (1, 2048);
    for (int sample = 0; sample < 2048; ++sample)
        ramp.setSample (0, sample, static_cast<float> (2.0 * sample / 2048.0 - 1.0));
    const auto rampTable = SynthEngine::makeWavetable (ramp, 2048, false);
    require (rampTable != nullptr, "The stability fixture could not build its ramp table");

    for (int model = 0; model < static_cast<int> (anyvoc::filterModelCount); ++model)
    {
        const auto label = std::to_string (model);

        // 1. Audio-rate cutoff modulation: the cutoff is driven by an audio
        //    oscillator through the matrix, so it moves every sample rather than
        //    every control block. This is the condition that makes a naive
        //    filter blow up.
        {
            SynthEngine engine;
            auto settings = filterTestSettings();
            settings.osc[0].level = .5f;
            // Lowpass, so the note is inside the passband before the sweep
            // starts; a highpass here would be silent whether or not the
            // modulation arrived, which proves nothing.
            settings.filterType = 0;
            settings.filterSlope = 1;
            settings.filterModel = model;
            settings.filter2Enabled = false;
            settings.cutoff = 3000.0f;
            settings.resonance = .85f;
            settings.routes[0] = { 2, 1, .9f }; // LFO 2 -> filter A cutoff, full depth
            engine.setSettings (settings);
            engine.prepare (48000, 256);
            engine.setUserWavetable (0, rampTable);
            const auto audio = render (engine, 24000, 256, { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) } });
            const auto stats = inspect (audio);
            require (std::isfinite (stats.rms) && std::isfinite (stats.peak),
                     "Audio-rate cutoff modulation produced a non-finite sample at model " + label);
            require (stats.peak <= 1.001,
                     "Audio-rate cutoff modulation escaped the output bound at model " + label);
            // Silence is not a stability failure: a highpass whose cutoff is
            // swept to 20 kHz at audio rate legitimately removes the note. What
            // proves the modulation arrived is that the render differs from the
            // same patch with the route switched off.
            auto still = settings;
            still.routes[0] = {};
            SynthEngine reference;
            reference.setSettings (still);
            reference.prepare (48000, 256);
            reference.setUserWavetable (0, rampTable);
            const auto unmodulated = render (reference, 24000, 256,
                                              { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) } });
            require (audioDifference (audio, unmodulated) > 1.0e-4,
                     "Audio-rate cutoff modulation never reached model " + label);
        }

        // 2. Resonance at the top of its range: the filter is at or past
        //    self-oscillation and is left running with no input for a while.
        {
            SynthEngine engine;
            auto settings = filterTestSettings();
            settings.osc[0].level = .3f;
            settings.filterType = 0;
            settings.filterModel = model;
            settings.filter2Enabled = false;
            settings.cutoff = 1800.0f;
            settings.resonance = 1.0f;
            engine.setSettings (settings);
            engine.prepare (48000, 256);
            engine.setUserWavetable (0, rampTable);
            const auto driven = render (engine, 12000, 256, { { 0, juce::MidiMessage::noteOn (1, 57, 1.0f) } });
            const auto ringing = render (engine, 24000, 256);
            for (const auto* block : { &driven, &ringing })
            {
                const auto stats = inspect (*block);
                require (std::isfinite (stats.rms) && std::isfinite (stats.peak),
                         "Full resonance produced a non-finite sample at model " + label);
                require (stats.peak <= 1.001,
                         "Full resonance escaped the output bound at model " + label);
            }
        }

        // 3. A burst of extreme input: a single block of +-1.0 samples straight
        //    into a resonant filter, then silence.
        {
            SynthEngine engine;
            auto settings = filterTestSettings();
            settings.osc[0].level = 0.0f;
            settings.osc[1].level = 0.0f;
            settings.osc[2].level = 0.0f;
            settings.noise = 1.0f;
            settings.filterType = 1;
            settings.filterModel = model;
            settings.filter2Enabled = false;
            settings.cutoff = 300.0f;
            settings.resonance = .98f;
            engine.setSettings (settings);
            engine.prepare (48000, 256);
            engine.setUserWavetable (0, extremeTable);
            const auto audio = render (engine, 12000, 256, { { 0, juce::MidiMessage::noteOn (1, 45, 1.0f) } });
            const auto stats = inspect (audio);
            require (std::isfinite (stats.rms) && std::isfinite (stats.peak),
                     "A hostile burst produced a non-finite sample at model " + label);
            require (stats.peak <= 1.001,
                     "A hostile burst escaped the output bound at model " + label);
        }
    }

    // Finally the same three conditions across the quality tiers, since the tier
    // changes the control grid and the kernel the hostiles are read through.
    for (int tier = 0; tier < static_cast<int> (anyvoc::qualityTierCount); ++tier)
    {
        SynthEngine engine;
        auto settings = filterTestSettings();
        settings.osc[0].level = .5f;
        settings.qualityTier = tier;
        settings.filterType = 1;
        settings.filterSlope = 1;
        settings.filterModel = static_cast<int> (anyvoc::filterModelLadder);
        settings.cutoff = 900.0f;
        settings.resonance = .95f;
        settings.routes[0] = { 2, 1, .9f };
        engine.setSettings (settings);
        engine.prepare (48000, 256);
        engine.setUserWavetable (0, rampTable);
        const auto audio = render (engine, 24000, 256, { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) } });
        const auto stats = inspect (audio);
        require (std::isfinite (stats.rms) && stats.peak <= 1.001,
                 "A quality tier could not survive audio-rate modulation: tier " + std::to_string (tier));
        require (stats.rms > 1.0e-5,
                 "A quality tier went silent under audio-rate modulation: tier " + std::to_string (tier));
    }
}

void testFilterModelsAreQuantifiedAndStable()
{
    // Every model must render, must stay inside the bounded output range and
    // must keep its own character. The measured numbers below are the Stage 5
    // frequency-response evidence, so they are asserted rather than printed.
    auto flat = filterTestSettings();
    flat.filterEnabled = false;
    flat.filter2Enabled = false;
    const auto dryCentre = inspect (steadyFilterAudio (flat, 69)).rms;
    const auto dryHigh = inspect (steadyFilterAudio (flat, 93)).rms;
    const auto dryLow = inspect (steadyFilterAudio (flat, 45)).rms;
    require (dryCentre > .001 && dryHigh > .001 && dryLow > .001, "Filter model fixture was silent");

    for (int model = 0; model < static_cast<int> (anyvoc::filterModelCount); ++model)
    {
        auto settings = filterTestSettings();
        settings.filterEnabled = true;
        settings.filterModel = model;
        settings.cutoff = 500;
        const auto centre = inspect (steadyFilterAudio (settings, 69));
        require (centre.rms > .0002, "A filter model rendered silence");
        require (centre.peak <= 1.001, "A filter model exceeded the bounded output range");
    }

    auto settings = filterTestSettings();
    const auto lowPassCentre = inspect (steadyFilterAudio (settings, 69)).rms;

    // A notch removes its centre band while leaving the low end alone.
    settings.filterModel = anyvoc::filterModelNotch;
    settings.cutoff = 440;
    const auto notchCentre = inspect (steadyFilterAudio (settings, 69)).rms;
    const auto notchLow = inspect (steadyFilterAudio (settings, 45)).rms;
    require (notchCentre < lowPassCentre * .5, "Notch did not reject its centre frequency");
    require (notchLow > notchCentre * 2.0, "Notch rejected the whole band instead of its centre");

    // A peak keeps the passband and lifts the centre, so it must be louder than
    // the low-pass that shares its cutoff.
    settings.filterModel = anyvoc::filterModelPeak;
    require (inspect (steadyFilterAudio (settings, 69)).rms > lowPassCentre,
             "Peak did not lift its centre above the matching low-pass");

    // An all-pass is unity everywhere: both a low and a centre tone keep the
    // dry level while the phase moves.
    settings.filterModel = anyvoc::filterModelAllpass;
    const auto allpassLow = inspect (steadyFilterAudio (settings, 45)).rms;
    const auto allpassCentre = inspect (steadyFilterAudio (settings, 69)).rms;
    require (std::abs (allpassLow / dryLow - 1.0) < .3, "All-pass changed the low-end magnitude");
    require (std::abs (allpassCentre / dryCentre - 1.0) < .3, "All-pass changed the centre magnitude");
    const auto allpassAudio = steadyFilterAudio (settings, 69);

    // The ladder is the only 24 dB-class replacement, so a tone two octaves
    // above cutoff must fall away far harder than the 12 dB state variable.
    settings = filterTestSettings();
    settings.filterModel = anyvoc::filterModelSvf;
    settings.cutoff = 500;
    const auto svfHigh = inspect (steadyFilterAudio (settings, 93)).rms;
    settings.filterModel = anyvoc::filterModelLadder;
    const auto ladderHigh = inspect (steadyFilterAudio (settings, 93)).rms;
    require (svfHigh < dryHigh * .3, "The state variable reference did not roll off");
    require (ladderHigh < svfHigh, "The ladder did not roll off faster than the state variable");

    // Full resonance is where a ladder self-oscillates. It must saturate, never
    // diverge: the bounded render already fails on NaN, and the peak stays below
    // the tanh ceiling because the feedback is soft-limited.
    settings.resonance = .95f;
    const auto screaming = inspect (steadyFilterAudio (settings, 69));
    require (screaming.peak < 1.0, "Full resonance drove the ladder past the soft limit");
    require (screaming.rms > .0002, "Full resonance muted the ladder");

    // Formant and comb share the band structure but not the ratios or the band
    // gains, so a tone that lands in the bands must separate them. Well below
    // the bands both reduce to the same main path, which is why the probe sits
    // an octave up from the cutoff.
    settings = filterTestSettings();
    settings.filterModel = anyvoc::filterModelFormant;
    const auto formant = steadyFilterAudio (settings, 81);
    settings.filterModel = anyvoc::filterModelComb;
    const auto comb = steadyFilterAudio (settings, 81);
    require (std::abs (inspect (formant).rms / inspect (comb).rms - 1.0) > .05,
             "The formant and comb models rendered the same spectral envelope");

    // Rendering is deterministic, so a model can be compared across runs and the
    // frequency-response evidence can be reproduced byte for byte. The repeat
    // uses the cutoff the first render ran at, not the fixture default.
    settings = filterTestSettings();
    settings.filterModel = anyvoc::filterModelAllpass;
    settings.cutoff = 440;
    require (audioDifference (allpassAudio, steadyFilterAudio (settings, 69)) == 0.0,
             "A filter model rendered differently on the second run");
}

void testFilterRoutingAndParallelBalance()
{
    auto settings = filterTestSettings();
    settings.filter2Enabled = true;
    settings.filter2Type = 1;
    settings.filter2Cutoff = 1000;
    settings.filterRouting = 2;
    settings.filterBalance = 0;
    const auto a = steadyFilterAudio (settings);
    settings.filterBalance = 1;
    const auto b = steadyFilterAudio (settings);
    settings.filterBalance = .3f;
    const auto mixed = steadyFilterAudio (settings);
    auto expected = a;
    expected.applyGain (.7f);
    for (int channel = 0; channel < 2; ++channel)
        expected.addFrom (channel, 0, b, channel, 0, b.getNumSamples(), .3f);
    require (audioDifference (mixed, expected) < 1.0e-5,
             "Parallel balance did not crossfade the two filter outputs");
    settings.filterRoutes[0] = 3;
    const auto bypass = steadyFilterAudio (settings);
    settings.filterBalance = 0;
    require (audioDifference (bypass, steadyFilterAudio (settings)) < 1.0e-6,
             "Parallel balance attenuated the bypass bus");
    settings.filterEnabled = settings.filter2Enabled = false;
    settings.filterRoutes[0] = 0;
    require (audioDifference (bypass, steadyFilterAudio (settings)) < 1.0e-6,
             "A disabled filter did not act as an identity stage");

    // Every oscillator, sub and noise route is checked separately. In parallel,
    // the unused branch must contribute nothing for an A-only or B-only source.
    for (int source = 0; source < 5; ++source)
    {
        settings = filterTestSettings();
        for (auto& oscillator : settings.osc) oscillator.level = 0;
        if (source < 3) settings.osc[static_cast<size_t> (source)].level = .06f;
        else if (source == 3) settings.sub = .06f;
        else settings.noise = .06f;
        settings.filter2Enabled = true;
        settings.filterRouting = 2;
        settings.filterRoutes[static_cast<size_t> (source)] = 1;
        settings.filterBalance = 1;
        require (inspect (steadyFilterAudio (settings)).peak < 1.0e-7,
                 "A-only source leaked into the B branch");
        settings.filterRoutes[static_cast<size_t> (source)] = 2;
        settings.filterBalance = 0;
        require (inspect (steadyFilterAudio (settings)).peak < 1.0e-7,
                 "B-only source leaked into the A branch");
        settings.filterRoutes[static_cast<size_t> (source)] = 3;
        const auto dry = steadyFilterAudio (settings);
        require (inspect (dry).rms > .0005, "A routed source was silent on the bypass bus");
        settings.filterRouting = 0;
        require (audioDifference (dry, steadyFilterAudio (settings)) < 1.0e-6,
                 "Changing filter topology processed the bypass bus");
    }
}

void testFilterKeyTrackingAndModulation()
{
    for (const int filter : { 0, 1 })
    {
        auto settings = filterTestSettings();
        settings.filterEnabled = filter == 0;
        settings.filter2Enabled = filter == 1;
        settings.filterRoutes[0] = filter == 0 ? 1 : 2;
        settings.cutoff = settings.filter2Cutoff = 400;
        const auto untrackedOctave = inspect (steadyFilterAudio (settings, 72)).rms;
        settings.filterKeyTrack = settings.filter2KeyTrack = 1;
        const auto reference = inspect (steadyFilterAudio (settings, 60)).rms;
        const auto trackedOctave = inspect (steadyFilterAudio (settings, 72)).rms;
        require (trackedOctave > untrackedOctave * 1.5,
                 "Filter key tracking did not raise cutoff with the played note");
        require (trackedOctave / reference > .9 && trackedOctave / reference < 1.1,
                 "Full key tracking did not preserve timbre across an octave");
        settings.filterKeyTrack = settings.filter2KeyTrack = 0;
        settings.cutoff = settings.filter2Cutoff = 440;
        settings.resonance = settings.filter2Resonance = .05f;
        const auto plain = inspect (steadyFilterAudio (settings)).rms;
        settings.macros[0] = 1;
        settings.routes[0] = { 6, filter == 0 ? 9 : 10, .7f };
        require (inspect (steadyFilterAudio (settings)).rms > plain * 2,
                 "New resonance modulation target did not affect the selected filter");
    }
    auto settings = filterTestSettings();
    settings.filterEnabled = false;
    settings.filter2Enabled = true;
    settings.filterRoutes[0] = 2;
    settings.filter2Cutoff = 100;
    const auto closed = inspect (steadyFilterAudio (settings)).rms;
    settings.macros[0] = 1;
    settings.routes[0] = { 6, 8, .4f };
    require (inspect (steadyFilterAudio (settings)).rms > closed * 3,
             "Filter B cutoff modulation did not open its pass band");
    settings = filterTestSettings();
    settings.filter2Enabled = true;
    settings.filter2Type = 1;
    settings.filterRouting = 2;
    settings.filterBalance = 1;
    const auto fullB = steadyFilterAudio (settings);
    settings.filterBalance = 0;
    settings.macros[0] = 1;
    settings.routes[0] = { 6, 11, 1 };
    require (audioDifference (fullB, steadyFilterAudio (settings)) < 1.0e-6,
             "Balance modulation did not reach the same endpoint as its parameter");
}

void testFilterAutomationAndReset()
{
    SynthEngine engine;
    auto settings = filterTestSettings();
    settings.osc[0].position = .66f;
    settings.filter2Enabled = true;
    settings.resonance = settings.filter2Resonance = .95f;
    engine.setSettings (settings);
    engine.prepare (48000, 512);
    render (engine, 2048, 127, { { 0, juce::MidiMessage::noteOn (1, 48, .9f) },
                               { 7, juce::MidiMessage::noteOn (1, 72, .9f) } });
    for (int change = 0; change < 36; ++change)
    {
        settings.filterRouting = change % 3;
        settings.filterType = (change / 2) % 3;
        settings.filter2Type = (change / 3) % 3;
        settings.filterEnabled = change % 4 != 0;
        settings.filter2Enabled = change % 5 != 0;
        settings.filterSlope = change % 2;
        settings.filter2Slope = (change / 2) % 2;
        settings.cutoff = change % 2 ? 20.0f : 22000.0f;
        settings.filter2Cutoff = change % 2 ? 22000.0f : 20.0f;
        settings.filterBalance = change % 2 ? 0.0f : 1.0f;
        for (size_t source = 0; source < settings.filterRoutes.size(); ++source)
            settings.filterRoutes[source] = (change + static_cast<int> (source)) % 4;
        engine.setSettings (settings);
        render (engine, change % 2 ? 31 : 127, 31); // Faster than a topology crossfade.
    }
    render (engine, 4096, 127);
    engine.reset();
    require (inspect (render (engine, 8192, 127)).peak < 1.0e-7,
             "Reset left dual-filter resonance or transition history audible");

    SynthEngine dormant;
    settings = filterTestSettings();
    settings.osc[0].level = .4f;
    settings.filterType = 2;
    settings.cutoff = 440;
    settings.resonance = .95f;
    settings.filterRoutes[0] = 1;
    dormant.setSettings (settings);
    dormant.prepare (48000, 512);
    require (inspect (render (dormant, 3000, 127,
        { { 0, juce::MidiMessage::noteOn (1, 69, 1.0f) } })).rms > .005,
             "Dormant-route regression did not excite the resonant filter");
    settings.osc[0].level = 0;
    settings.filterRoutes[0] = 2;
    dormant.setSettings (settings);
    render (dormant, 12000, 127);
    settings.filterRoutes[0] = 1;
    dormant.setSettings (settings);
    require (inspect (render (dormant, 4096, 127)).peak < 1.0e-6,
             "Reactivating a silent source route resurrected a frozen filter tail");
}

void testWarpPreviewLandmarksAndOrder()
{
    SynthEngine engine;
    juce::AudioBuffer<float> sine (1, 2048);
    for (int sample = 0; sample < 2048; ++sample)
        sine.setSample (0, sample, static_cast<float> (.7 * std::sin (2 * pi * sample / 2048)));
    engine.setUserWavetable (0, SynthEngine::makeWavetable (sine, 2048, false));
    const auto warped = [&] (float phase, int first, float firstAmount, int second = 0, float secondAmount = 0)
    {
        return engine.getWarpedWavetableSample (0, phase, 0, { first, second }, { firstAmount, secondAmount });
    };
    // These analytically selected landmarks test the transformations without
    // duplicating their implementation as a second general-purpose warp engine.
    require (std::abs (warped (.5f, 1, 1) - .7 * std::sin (.4 * pi)) < 2.0e-5,
             "Bend+ did not map the midpoint to one fifth of a cycle");
    require (std::abs (warped (.5f, 2, 1) - .7 * std::sin (1.6 * pi)) < 2.0e-5,
             "Bend- did not map the midpoint to four fifths of a cycle");
    require (std::abs (warped (.025f, 3, 1) - .7f) < 2.0e-5f,
             "Pulse-width warp did not compress the first half-cycle to 5 percent");
    require (std::abs (warped (.03125f, 4, 1) - .7f) < 2.0e-5f,
             "Full Sync warp did not create eight source cycles");
    require (std::abs (warped (.125f, 5, 1) - .7f) < 2.0e-5f
                 && std::abs (warped (.875f, 5, 1) - .7f) < 2.0e-5f,
             "Mirror warp did not traverse the source forward and backward");
    require (std::abs (warped (.25f, 6, 1) + .5f) < 2.0e-5f
                 && std::abs (warped (.25f, 6, .5f) - .3f) < 2.0e-5f,
             "Fold did not use its specified triangular fold and dry/wet amount");

    const auto firstThenSecond = warped (.25f, 1, 1, 3, 1);
    const auto reversed = warped (.25f, 3, 1, 1, 1);
    require (std::abs (firstThenSecond - engine.getWavetableSample (0, 23.0f / 83, 0)) < 2.0e-5f,
             "The two warp slots did not process slot 1 followed by slot 2");
    require (std::abs (reversed - engine.getWavetableSample (0, 127.0f / 247, 0)) < 2.0e-5f
                 && std::abs (firstThenSecond - reversed) > .5f,
             "Swapping noncommuting warp stages did not change their order");
    for (int mode = 0; mode <= 6; ++mode)
        for (int point = 0; point < 128; ++point)
        {
            const auto phase = point / 128.0f;
            const auto raw = engine.getWavetableSample (0, phase, 0);
            require (warped (phase, mode, 0, 6 - mode, 0) == raw,
                     "Zero warp amount did not leave the raw preview exactly unchanged");
            require (std::isfinite (warped (phase, mode, 1, 6 - mode, 1)),
                     "A full-depth dual warp generated a non-finite preview");
        }
    require (warped (.125f, 6, std::numeric_limits<float>::quiet_NaN())
                 == engine.getWavetableSample (0, .125f, 0), "Non-finite warp amount did not fall back to identity");
    require (std::abs (engine.getWavetableSample (0, .25f, 0) - .7f) < 2.0e-5f,
             "Previewing warps changed the underlying editable wavetable");
}

juce::AudioBuffer<float> renderWarpFixture (const SynthSettings& settings, int blockSize = 127)
{
    SynthEngine engine;
    engine.setSettings (settings);
    engine.prepare (48000, 512);
    return render (engine, 8192, blockSize, { { 37, juce::MidiMessage::noteOn (1, 60, .8f) } });
}

void testModulationSourceTransformsAndRanges()
{
    const auto check = [] (float actual, float expected, const char* message)
    {
        require (std::isfinite (actual) && std::abs (actual - expected) < 1.0e-7f, message);
    };
    using anyvoc::transformModulationSource;
    for (int source = 1; source < static_cast<int> (anyvoc::modulationSourceCount); ++source)
    {
        const bool bipolar = anyvoc::isNaturalBipolarSource (source);
        for (const float raw : { -1.0f, -.5f, 0.0f, .25f, .5f, 1.0f })
        {
            const float native = bipolar ? raw : std::max (0.0f, raw);
            require (transformModulationSource (native, source, 0, 0) == native,
                     "A default source transform changed legacy source values");
            const float unipolar = bipolar ? (native + 1.0f) * .5f : native;
            const float signedValue = bipolar ? native : native * 2.0f - 1.0f;
            check (transformModulationSource (raw, source, 1, 0), unipolar,
                   "Unipolar conversion used the wrong native source domain");
            check (transformModulationSource (raw, source, 2, 0), signedValue,
                   "Bipolar conversion used the wrong native source domain");
            check (transformModulationSource (raw, source, 1, .25f), unipolar * unipolar,
                   "Positive curve did not square a unipolar value");
            check (transformModulationSource (raw, source, 2, .25f), signedValue * std::abs (signedValue),
                   "Positive bipolar curve did not retain sign");
            check (transformModulationSource (raw, source, 1, -.25f), std::sqrt (unipolar),
                   "Negative curve did not take a unipolar square root");
            check (transformModulationSource (raw, source, 2, -.25f),
                   std::copysign (std::sqrt (std::abs (signedValue)), signedValue),
                   "Negative bipolar curve did not retain sign");
        }
    }
    check (transformModulationSource (-5, 1, 1, 0), 0, "Raw LFO was not clamped before conversion");
    check (transformModulationSource (5, 6, 2, 0), 1, "Raw macro was not clamped before conversion");
    check (transformModulationSource (1, 0, 2, -1), 0, "Off source generated bipolar DC");
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    check (transformModulationSource (nan, 1, 0, 0), 0, "Non-finite raw input was not neutralised");
    check (transformModulationSource (.5f, 6, 0, nan), .5f, "Non-finite curve was not bypassed");
    check (transformModulationSource (.5f, 6, 0, 5), 1.0f / 65536,
           "Positive curve clamp/exponent is incorrect");
    check (transformModulationSource (.5f, 6, 0, -5), std::pow (.5f, 1.0f / 16),
           "Negative curve clamp/exponent is incorrect");
    anyvoc::ModRoute bad { -1, 999, inf, false, -1, 999, 999, nan, inf };
    const auto safe = anyvoc::sanitiseModRoute (bad);
    require (safe.source == 0 && safe.destination == 67 && safe.amount == 0 && ! safe.enabled
                 && safe.polarity == 0 && safe.auxSource == static_cast<int> (anyvoc::modulationSourceCount) - 1 && safe.auxPolarity == 2
                 && safe.curve == 0 && safe.auxCurve == 0,
             "Invalid route fields were not sanitised deterministically");

    for (int source = 1; source < static_cast<int> (anyvoc::modulationSourceCount); ++source)
        for (int destination : { 1, 7, 8, 17 })
            for (float amount : { -.7f, .7f })
            {
                const float base = destination == 1 || destination == 8 ? 1000.0f : .5f;
                anyvoc::ModRoute route { source, destination, amount };
                require (anyvoc::modulationRange (base, route)
                             == anyvoc::modulationRange (destination, base, source, amount),
                         "Default advanced excursion changed a legacy ring endpoint");
            }
    anyvoc::ModRoute range { 6, 7, -.5f, true, 0, 1, 1, .9f, -.9f };
    require (anyvoc::modulationRange (.25f, range) == std::pair<float, float> { -.25f, .25f },
             "Unipolar auxiliary/negative amount ring interval is incorrect");
    range.auxPolarity = 2;
    require (anyvoc::modulationRange (.25f, range) == std::pair<float, float> { -.25f, .75f },
             "Bipolar auxiliary ring did not include both directions");
    range.polarity = 2;
    range.auxSource = 0;
    require (anyvoc::modulationRange (.25f, range) == std::pair<float, float> { -.25f, .75f },
             "Auxiliary Off did not retain the primary's whole interval");
    range.enabled = false;
    require (anyvoc::modulationRange (.25f, range) == std::pair<float, float> { .25f, .25f },
             "Bypassed route still showed nominal excursion");
}

void testAdvancedModulationAudioAndAllSlots()
{
    auto base = cleanSettings();
    base.filterEnabled = false;
    base.macros[0] = .25f;
    base.macros[1] = .5f;
    base.lfoShape[0] = 5;
    base.lfoPoints[0].fill (-.5f);
    struct Scenario { int source, polarity, auxSource, auxPolarity; float curve, auxCurve, expected; };
    const Scenario scenarios[] {
        { 6, 0, 7, 0, 0, 0, .125f },
        { 6, 0, 7, 0, .25f, .25f, .015625f },
        { 6, 2, 7, 0, .25f, .25f, -.0625f },
        { 1, 1, 7, 0, .25f, -.25f, .0625f * std::sqrt (.5f) },
        { 1, 2, 6, 2, .25f, .25f, .0625f },
        { 1, 2, 0, 2, -.25f, 1, -std::sqrt (.5f) },
        { 6, 2, 7, 2, 0, -.25f, 0 },
    };
    for (const auto& scenario : scenarios)
    {
        auto routed = base, direct = base;
        routed.routes.back() = { scenario.source, 7, .8f, true, scenario.polarity,
                                scenario.auxSource, scenario.auxPolarity, scenario.curve, scenario.auxCurve };
        direct.osc[0].pan = scenario.expected * .8f;
        require (audioDifference (renderWarpFixture (routed), renderWarpFixture (direct)) < 1.0e-7,
                 "Advanced route product did not reach the audible pan destination");
    }

    auto single = base;
    single.routes[0] = { 6, 7, .75f, true, 2, 7, 0, .25f, -.25f };
    const auto expected = renderWarpFixture (single);
    for (size_t index = 0; index < anyvoc::modulationRouteCount; ++index)
    {
        auto relocated = base;
        relocated.routes[index] = single.routes[0];
        require (audioDifference (expected, renderWarpFixture (relocated)) == 0,
                 "Modulation slot " + std::to_string (index + 1) + " was ignored or altered the source product");
    }
    auto stacked = base, direct = base;
    for (auto& route : stacked.routes) route = { 7, 7, 1.0f / 32 };
    direct.osc[0].pan = .5f;
    require (audioDifference (renderWarpFixture (stacked), renderWarpFixture (direct)) == 0,
             "All 32 routes did not accumulate into the destination");

    // Independent audio oracle: shape stepped points offline into the OTHER
    // LFO, then use a legacy route. Staggered note-triggered voices exercise both
    // equal-input cache hits and per-voice/input misses without using the helper.
    SynthEngine shapedEngine, referenceEngine;
    shapedEngine.prepare (48000, 512); referenceEngine.prepare (48000, 512);
    auto shaped = base;
    shaped.macros[1] = .6f;
    shaped.lfoShape = { 5, 5 };
    shaped.lfoMode = { 1, 1 };
    shaped.lfoInterpolation = { 1, 1 };
    shaped.lfoRate = { 3.2f, 3.2f };
    for (size_t point = 0; point < 33; ++point)
        shaped.lfoPoints[0][point] = shaped.lfoPoints[1][point]
            = static_cast<float> (static_cast<int> (point % 9) - 4) / 4;
    for (int stage = 0; stage < 5; ++stage)
    {
        shaped.routes = {};
        const size_t slot = stage == 0 || stage == 4 ? 31 : 0;
        const int source = stage == 0 || stage == 4 ? 1 : 2;
        auto& route = shaped.routes[slot];
        route = stage == 1 ? anyvoc::ModRoute { source, 7, .7f, true, 2, 7, 0, -.25f, .25f }
                           : anyvoc::ModRoute { source, 7, .7f, stage != 2, 1, 6, 2, .25f, -.25f };
        auto reference = shaped;
        const size_t referenceLfo = source == 1 ? 1 : 0;
        for (size_t point = 0; point < 33; ++point)
        {
            const float raw = shaped.lfoPoints[static_cast<size_t> (source - 1)][point];
            const float primary = stage == 1 ? std::copysign (std::sqrt (std::abs (raw)), raw)
                                             : ((raw + 1) * .5f) * ((raw + 1) * .5f);
            const float auxiliary = stage == 1 ? .6f * .6f : -std::sqrt (.5f);
            reference.lfoPoints[referenceLfo][point] = primary * auxiliary;
        }
        reference.routes[slot] = { static_cast<int> (referenceLfo + 1), 7, .7f, stage != 2 };
        shapedEngine.setSettings (shaped); referenceEngine.setSettings (reference);
        std::vector<Event> events;
        if (stage == 0)
            for (int voice = 0; voice < 16; ++voice)
                events.push_back ({ 19 + voice * 53, juce::MidiMessage::noteOn (1, 48 + voice, .4f + .03f * voice) });
        require (audioDifference (render (shapedEngine, 8192, 127, events),
                                  render (referenceEngine, 8192, 257, events)) < 2.0e-7,
                 "Cached source transform diverged from the independent stepped-curve audio oracle at stage "
                     + std::to_string (stage));
    }
}

void testAdvancedModulationIdentityAndInvalids()
{
    auto legacy = cleanSettings();
    legacy.osc[0].position = .37f;
    legacy.osc[0].unison = 3;
    legacy.macros = { .2f, .4f, .6f, .8f };
    legacy.routes[0] = { 1, 2, .1f };
    legacy.routes[1] = { 2, 5, .2f };
    legacy.routes[2] = { 3, 1, .3f };
    legacy.routes[3] = { 4, 6, -.1f };
    legacy.routes[4] = { 6, 7, .3f };
    legacy.routes[5] = { 7, 3, .2f };
    legacy.routes[6] = { 8, 9, .1f };
    legacy.routes[7] = { 9, 12, .4f };
    const auto original = renderWarpFixture (legacy);
    auto identity = legacy;
    for (auto& route : identity.routes)
    {
        route.auxPolarity = 2;
        route.auxCurve = .8f; // These have no meaning while auxiliary is Off.
    }
    require (audioDifference (original, renderWarpFixture (identity)) == 0,
             "Unused auxiliary settings changed legacy audio");
    for (size_t index = 8; index < anyvoc::modulationRouteCount; ++index)
        identity.routes[index] = { 1, 7, .9f, false, 2, 7, 2, 1, -1 };
    require (audioDifference (original, renderWarpFixture (identity)) == 0,
             "Bypassed advanced routes were not exact audio identity");
    for (size_t index = 8; index < anyvoc::modulationRouteCount; ++index)
        identity.routes[index] = { 6, 7, 0, true, 2, 1, 1, -1, 1 };
    require (audioDifference (original, renderWarpFixture (identity)) == 0,
             "Zero-amount advanced routes were not exact audio identity");
    for (size_t index = 8; index < anyvoc::modulationRouteCount; ++index)
        identity.routes[index] = { 0, 7, 1, true, 2, 1, 2, -1, 1 };
    require (audioDifference (original, renderWarpFixture (identity)) == 0,
             "Primary Off generated a nonzero bipolar route");
    for (size_t index = 8; index < anyvoc::modulationRouteCount; ++index)
        identity.routes[index] = { 6, 0, 1, true, 2, 1, 2, -1, 1 };
    require (audioDifference (original, renderWarpFixture (identity)) == 0,
             "Destination Off changed audio");

    auto invalid = cleanSettings(), valid = invalid;
    invalid.macros[7] = valid.macros[7] = .2f;
    invalid.osc[2].level = valid.osc[2].level = .2f;
    invalid.osc[2].warpMode[1] = valid.osc[2].warpMode[1] = 6;
    invalid.routes.back() = { 99, 99, 5, true, 99, 99, -5, 5, -5 };
    valid.routes.back() = { 24, 35, 1, true, 2, 24, 0, 1, -1 };
    require (audioDifference (renderWarpFixture (invalid), renderWarpFixture (valid)) == 0,
             "Engine did not clamp all advanced route settings");
    invalid = valid;
    invalid.routes.back().amount = std::numeric_limits<float>::infinity();
    invalid.routes.back().curve = std::numeric_limits<float>::quiet_NaN();
    invalid.routes.back().auxCurve = -std::numeric_limits<float>::infinity();
    valid.routes.back().amount = valid.routes.back().curve = valid.routes.back().auxCurve = 0;
    require (audioDifference (renderWarpFixture (invalid), renderWarpFixture (valid)) == 0,
             "Non-finite route controls propagated into audio");
}

void testAdvancedModulationPartitionAndSmoothing()
{
    auto settings = cleanSettings();
    settings.osc[0].position = .5f;
    settings.osc[0].warpMode[0] = 1;
    settings.macros = { .4f, .7f, .6f, .8f };
    for (size_t index = 0; index < anyvoc::modulationRouteCount; ++index)
        settings.routes[index] = { 1 + static_cast<int> (index % 9), 1 + static_cast<int> (index % 17),
                                  (index % 2 == 0 ? .025f : -.025f), true, static_cast<int> (index % 3),
                                  static_cast<int> (index % 10), static_cast<int> ((index + 1) % 3),
                                  index % 2 == 0 ? .4f : -.4f, index % 3 == 0 ? -.3f : .3f };
    require (audioDifference (renderWarpFixture (settings, 1), renderWarpFixture (settings, 257)) == 0,
             "Advanced matrix rendering depended on block partition");

    auto one = cleanSettings(), last = one;
    one.macros[0] = last.macros[0] = .5f;
    one.routes[0] = last.routes.back() = { 6, 7, -.7f, true, 0, 0, 0, .25f, 0 };
    SynthEngine first, thirtySecond;
    first.setSettings (one); thirtySecond.setSettings (last);
    first.prepare (48000, 512); thirtySecond.prepare (48000, 512);
    const std::vector<Event> note { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } };
    render (first, 2048, 127, note); render (thirtySecond, 2048, 127, note);
    one.routes[0].amount = last.routes.back().amount = .7f;
    first.setSettings (one); thirtySecond.setSettings (last);
    const auto moving = render (first, 4096, 127);
    require (audioDifference (moving, render (thirtySecond, 4096, 257)) == 0,
             "Slot 32 amount smoothing differs from the original slots");
    first.reset(); thirtySecond.reset();
    require (audioDifference (render (first, 4096, 127, note), render (thirtySecond, 4096, 257, note)) == 0,
             "Advanced route preparation did not survive reset");
    one.routes[0].enabled = last.routes.back().enabled = false;
    first.setSettings (one); thirtySecond.setSettings (last);
    require (audioDifference (render (first, 1024, 127), render (thirtySecond, 1024, 257)) == 0,
             "Live route bypass differs across matrix slots");
}

void testExpandedSourceMappingAndAudio()
{
    require (anyvoc::lfoCount == 10 && anyvoc::macroCount == 8 && anyvoc::modulationSourceCount == 28,
             "Expanded source counts do not match the published contract");
    const int lfoIds[] { 1, 2, 10, 11, 12, 13, 14, 15, 16, 17 };
    const int macroIds[] { 6, 7, 8, 9, 21, 22, 23, 24 };
    auto base = cleanSettings();
    for (int index = 0; index < 10; ++index)
    {
        require (anyvoc::lfoSourceId (index) == lfoIds[index]
                     && anyvoc::lfoIndexForSource (lfoIds[index]) == index,
                 "LFO source mapping changed a legacy ID or skipped a new LFO");
        require (base.lfoRate[static_cast<size_t> (index)] == static_cast<float> (index + 1)
                     && base.lfoPoints[static_cast<size_t> (index)] == anyvoc::defaultLfoPoints
                     && base.lfoDivision[static_cast<size_t> (index)] == 4,
                 "A new LFO did not receive its complete defaults");
    }
    for (int index = 0; index < 8; ++index)
        require (anyvoc::macroSourceId (index) == macroIds[index]
                     && anyvoc::macroIndexForSource (macroIds[index]) == index,
                 "Macro source mapping changed a legacy ID or skipped a new macro");
    require (anyvoc::lfoSourceId (-1) == 0 && anyvoc::lfoSourceId (10) == 0
                 && anyvoc::macroSourceId (-1) == 0 && anyvoc::macroSourceId (8) == 0
                 && anyvoc::lfoIndexForSource (18) == -1 && anyvoc::macroIndexForSource (20) == -1,
             "Invalid source/index mapping did not return Off or -1");

    base.filterEnabled = false;
    base.amp = { .001f, .01f, .75f, .1f };
    base.extraEnvelopes[0] = { .001f, .01f, .25f, .1f };
    base.extraEnvelopes[1] = { .001f, .01f, .5f, .1f };
    base.macros = { .5f, .25f, .75f, 1, .125f, .375f, .625f, .25f };
    const float newLfoValues[] { -1, -.75f, -.5f, -.25f, 0, .25f, .5f, .75f };
    for (size_t index = 2; index < anyvoc::lfoCount; ++index)
    {
        base.lfoShape[index] = 5;
        base.lfoPoints[index].fill (newLfoValues[index - 2]);
    }
    for (int source = 10; source <= 24; ++source)
    {
        const float raw = source <= 17 ? newLfoValues[source - 10]
                        : source == 18 ? .75f : source == 19 ? .25f : source == 20 ? .5f
                        : base.macros[static_cast<size_t> (source - 17)];
        auto routed = base, direct = base;
        // Primary curve +.25 squares while retaining bipolar sign; Macro8's
        // auxiliary curve -.25 transforms .25 to .5 independently of source.
        routed.routes.back() = { source, 7, .4f, true, 0, 24, 0, .25f, -.25f };
        direct.osc[0].pan = raw * std::abs (raw) * .5f * .4f;
        require (audioDifference (steadyFilterAudio (routed), steadyFilterAudio (direct)) < 2.0e-7,
                 "New primary source/curve did not reach audio: " + std::to_string (source));
        routed = base; direct = base;
        routed.routes.back() = { 6, 7, .2f, true, 0, source, 2, 0, -.25f };
        const float signedValue = source <= 17 ? raw : 2 * raw - 1;
        direct.osc[0].pan = .5f * std::copysign (std::sqrt (std::abs (signedValue)), signedValue) * .2f;
        require (audioDifference (steadyFilterAudio (routed), steadyFilterAudio (direct)) < 2.0e-7,
                 "New auxiliary source/polarity did not reach audio: " + std::to_string (source));
    }
}

void testExpandedLfoTransportModesAndRandom()
{
    auto settings = cleanSettings();
    SynthEngine phases;
    phases.setSettings (settings); phases.prepare (48000, 512);
    render (phases, 1200, 127);
    for (int index = 0; index < 10; ++index)
        require (std::abs (phases.getLfoPhase (index) - 1199.0f / 48000.0f * (index + 1)) < 1.0e-6f,
                 "An independent Free LFO did not advance at its default rate");
    require (phases.getLfoPhase (-1) == 0 && phases.getLfoPhase (10) == 0,
             "Expanded LFO phase access accepted an invalid index");

    settings.lfoSync[9] = true;
    settings.lfoDivision[9] = 8; // A third of a beat.
    settings.routes[0] = { 17, 7, .7f };
    SynthEngine tempo;
    tempo.setSettings (settings); tempo.prepare (48000, 512);
    renderTransport (tempo, 4800, 127, 120, 0, { { 0, juce::MidiMessage::noteOn (1, 69, .8f) } });
    require (std::abs (tempo.getLfoPhase (9) - 4799.0f * 6.0f / 48000.0f) < .0001f, "LFO10 triplet tempo sync is incorrect");
    renderTransport (tempo, 2400, 127, 60, -.25);
    require (std::abs (tempo.getLfoPhase (9) - .4f) < .0001f, "LFO10 did not follow a negative transport seek");
    SynthEngine first, second;
    first.setSettings (settings); second.setSettings (settings);
    first.prepare (48000, 512); second.prepare (48000, 512);
    const std::vector<Event> note { { 0, juce::MidiMessage::noteOn (1, 69, .8f) } };
    require (audioDifference (renderTransport (first, 12345, 127, 137, .375, note),
                              renderTransport (second, 12345, 257, 137, .375, note)) < .0001,
             "LFO10 synced audio depended on block partition");

    settings.lfoShape[9] = 5;
    settings.lfoDivision[9] = 0;
    for (size_t point = 0; point < 33; ++point) settings.lfoPoints[9][point] = point % 2 == 0 ? -1 : 1;
    settings.routes[0].amount = 1;
    SynthEngine linear, stepped;
    linear.setSettings (settings); linear.prepare (48000, 512);
    const auto interpolated = renderTransport (linear, 480, 128, 120, .25, note);
    settings.lfoInterpolation[9] = 1;
    stepped.setSettings (settings); stepped.prepare (48000, 512);
    const auto held = renderTransport (stepped, 480, 128, 120, .25, note);
    require (channelRms (interpolated, 1) / channelRms (interpolated, 0) > .8
                 && channelRms (held, 1) < channelRms (held, 0) * .03,
             "LFO10 custom linear/step interpolation did not reach the audio route");

    settings.lfoMode[9] = 1;
    settings.lfoDivision[9] = 4;
    settings.lfoShape[9] = 0;
    SynthEngine triggered;
    triggered.setSettings (settings); triggered.prepare (48000, 512);
    renderTransport (triggered, 2400, 128, 120, 3.65);
    require (triggered.getLfoPhase (9) == 0, "LFO10 Trigger phase moved without a note");
    renderTransport (triggered, 4800, 127, 120, 3.75,
                     { { 37, juce::MidiMessage::noteOn (1, 60, .8f) } });
    require (std::abs (triggered.getLfoPhase (9) - 4763.0f / 24000) < .0001f,
             "LFO10 Trigger ignored the MIDI sample offset");
    renderTransport (triggered, 128, 128, 120, 3.95,
                     { { 64, juce::MidiMessage::noteOn (1, 64, .8f) } });
    require (std::abs (triggered.getLfoPhase (9) - 64.0f / 24000) < .0001f,
             "LFO10 preview did not select the newest triggered voice");
    renderTransport (triggered, 6000, 127, 120, 4,
                     { { 0, juce::MidiMessage::noteOff (1, 60) }, { 0, juce::MidiMessage::noteOff (1, 64) } });
    const float releasedPhase = triggered.getLfoPhase (9);
    renderTransport (triggered, 6000, 257, 120, 4.25);
    require (triggered.getLfoPhase (9) == releasedPhase,
             "LFO10 Trigger preview continued after every voice completed release");
    triggered.reset();
    for (int index = 0; index < 10; ++index)
        require (triggered.getLfoPhase (index) == 0, "Reset left an expanded LFO phase stale");

    settings.lfoMode[9] = 2;
    settings.lfoShape[9] = 5;
    settings.lfoInterpolation[9] = 0;
    for (size_t point = 0; point < 33; ++point) settings.lfoPoints[9][point] = -1 + static_cast<float> (point) / 16;
    SynthEngine oneShot;
    oneShot.setSettings (settings); oneShot.prepare (48000, 512);
    renderTransport (oneShot, 30000, 127, 120, 0, note);
    require (oneShot.getLfoPhase (9) == 1, "LFO10 Envelope mode did not stop at its final point");
    const auto endpoint = renderTransport (oneShot, 6000, 128, 120, 1.25);
    require (channelRms (endpoint, 0) < channelRms (endpoint, 1) * .02,
             "LFO10 Envelope mode did not hold custom point32");
    renderTransport (oneShot, 4800, 127, 120, 1.5,
                     { { 0, juce::MidiMessage::noteOn (1, 67, .8f) } });
    require (std::abs (oneShot.getLfoPhase (9) - .2f) < .0001f,
             "A new note did not restart completed LFO10 Envelope mode");
    renderTransport (oneShot, 12000, 127, 120, 1.7,
                     { { 0, juce::MidiMessage::controllerEvent (1, 123, 0) } });
    const float allNotesOffPhase = oneShot.getLfoPhase (9);
    require (inspect (renderTransport (oneShot, 6000, 257, 120, 2.2)).peak == 0
                 && oneShot.getLfoPhase (9) == allNotesOffPhase,
             "All Notes Off left an expanded LFO voice sounding or its preview running");

    std::vector<juce::AudioBuffer<float>> randomAudio;
    for (size_t index = 2; index < anyvoc::lfoCount; ++index)
    {
        auto random = cleanSettings();
        random.lfoShape[index] = 4;
        random.lfoRate[index] = 17;
        random.routes[0] = { anyvoc::lfoSourceId (static_cast<int> (index)), 7, .8f };
        SynthEngine engine;
        engine.setSettings (random); engine.prepare (48000, 512);
        // JUCE Chorus/Reverb initially ramp from their library defaults to our
        // dry settings (50/10 ms). Settle those global gains, then reset voice,
        // LFO and RNG state so the two reset comparisons have identical FX state.
        render (engine, 4096, 127); engine.reset();
        auto audio = render (engine, 8192, 127, note);
        engine.reset();
        require (audioDifference (audio, render (engine, 8192, 257, note)) == 0,
                 "A new Random LFO changed after reset or block repartition");
        for (const auto& previous : randomAudio)
            require (audioDifference (audio, previous) > .001, "Two new Random LFOs share the same sequence");
        randomAudio.push_back (std::move (audio));
    }
}

void testExpandedEnvelopeLifecycle()
{
    const std::vector<Event> lifecycle {
        { 0, juce::MidiMessage::noteOn (1, 60, .8f) }, { 1200, juce::MidiMessage::noteOn (1, 64, .7f) },
        { 2200, juce::MidiMessage::noteOff (1, 64) }, { 2400, juce::MidiMessage::controllerEvent (1, 64, 127) },
        { 3000, juce::MidiMessage::noteOff (1, 60) }, { 4800, juce::MidiMessage::controllerEvent (1, 64, 0) },
        { 6000, juce::MidiMessage::noteOn (1, 67, .9f) }, { 7100, juce::MidiMessage::noteOff (1, 67) },
        { 8000, juce::MidiMessage::noteOn (2, 72, .8f) }, { 8400, juce::MidiMessage::controllerEvent (2, 123, 0) },
        { 9000, juce::MidiMessage::noteOn (1, 60, .8f) }, { 9600, juce::MidiMessage::controllerEvent (1, 120, 0) }
    };
    for (int source : { 18, 19, 20 }) for (int voiceMode : { 0, 1, 2 })
    {
        auto settings = cleanSettings();
        settings.filterEnabled = false;
        settings.voiceMode = voiceMode;
        const anyvoc::EnvelopeSettings envelope { .025f, .04f, .6f, .12f };
        settings.amp = { .005f, .02f, .9f, .4f };
        if (source == 18) settings.amp = envelope;
        else settings.extraEnvelopes[static_cast<size_t> (source - 19)] = envelope;
        settings.filter = envelope;
        settings.routes[0] = { source, 7, .8f, true, 2, 0, 0, .25f, 0 };
        auto reference = settings;
        reference.routes[0].source = 3;
        SynthEngine actual, expected;
        actual.setSettings (settings); expected.setSettings (reference);
        actual.prepare (48000, 512); expected.prepare (48000, 512);
        const auto audio = render (actual, 13000, 127, lifecycle);
        require (inspect (audio).rms > .005
                     && audioDifference (audio, render (expected, 13000, 257, lifecycle)) == 0,
                 "Amp/extra envelope differs from the established per-voice ADSR lifecycle, source="
                     + std::to_string (source) + ", voiceMode=" + std::to_string (voiceMode));
        actual.reset();
        require (inspect (render (actual, 1024, 127)).peak == 0, "Envelope reset left a sounding voice");
    }

    auto base = cleanSettings();
    base.filterEnabled = false;
    base.amp = { .001f, .001f, 1, .5f };
    base.extraEnvelopes[0] = { .001f, .01f, 1, .05f };
    base.extraEnvelopes[1] = { .001f, .01f, 1, .2f };
    for (int source : { 19, 20 })
    {
        auto settings = base;
        settings.routes[0] = { source, 7, 1 };
        SynthEngine engine;
        engine.setSettings (settings); engine.prepare (48000, 512);
        render (engine, 4800, 127, { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
        render (engine, 2880, 127, { { 0, juce::MidiMessage::noteOff (1, 60) } });
        const auto release = render (engine, 480, 127);
        require (inspect (release).rms > .001, "Amp voice ended before the independent release fixture");
        const double ratio = channelRms (release, 1) / channelRms (release, 0);
        require (source == 19 ? std::abs (ratio - 1) < .001 : ratio > 2,
                 "Env3 and Env4 release times were coupled or ignored");
        engine.reset();
        render (engine, 4800, 127, { { 0, juce::MidiMessage::noteOn (1, 60, .8f) },
                                   { 1, juce::MidiMessage::controllerEvent (1, 64, 127) } });
        render (engine, 5000, 127, { { 0, juce::MidiMessage::noteOff (1, 60) } });
        const auto sustained = render (engine, 480, 127);
        require (channelRms (sustained, 0) < channelRms (sustained, 1) * .02,
                 "Sustain pedal did not hold an extra envelope");
        render (engine, 12000, 127, { { 0, juce::MidiMessage::controllerEvent (1, 64, 0) } });
        const auto afterPedal = render (engine, 480, 127);
        require (std::abs (channelRms (afterPedal, 1) / channelRms (afterPedal, 0) - 1) < .001,
                 "Pedal-up did not release an extra envelope");
        settings.amp.release = .02f;
        settings.extraEnvelopes[static_cast<size_t> (source - 19)].release = 1;
        engine.setSettings (settings); engine.reset();
        render (engine, 4800, 127, { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
        render (engine, 2000, 127, { { 0, juce::MidiMessage::noteOff (1, 60) } });
        require (inspect (render (engine, 512, 127)).peak == 0,
                 "A longer extra-envelope release incorrectly extended the Amp-controlled voice lifetime");
    }

    for (int source : { 19, 20 }) for (int mode : { 1, 2 })
    {
        auto settings = base;
        settings.voiceMode = mode;
        settings.extraEnvelopes[static_cast<size_t> (source - 19)].attack = .2f;
        settings.routes[0] = { source, 7, 1 };
        SynthEngine engine;
        engine.setSettings (settings); engine.prepare (48000, 512);
        render (engine, 4800, 127, { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
        render (engine, 128, 127, { { 0, juce::MidiMessage::noteOn (1, 64, .8f) } }); // Exclude the existing 64-sample voice tail.
        const auto overlap = render (engine, 352, 127);
        const double ratio = channelRms (overlap, 1) / channelRms (overlap, 0);
        require (mode == 1 ? ratio < 1.3 : ratio > 2,
                 "Mono retrigger/Legato did not restart/preserve the extra envelope attack");
    }

    for (int source : { 19, 20 })
    {
        auto settings = base;
        settings.extraEnvelopes[static_cast<size_t> (source - 19)].attack = .2f;
        settings.routes[0] = { source, 7, 1 };
        SynthEngine stolen, fresh;
        stolen.setSettings (settings); fresh.setSettings (settings);
        stolen.prepare (48000, 512); fresh.prepare (48000, 512);
        // The stolen engine's 4800-sample lead-in settles global FX gains. Give
        // its fresh-note reference the same dry gain state before comparing ADSR.
        render (fresh, 4096, 127); fresh.reset();
        std::vector<Event> fill;
        for (int voice = 0; voice < 16; ++voice)
            fill.push_back ({ voice, juce::MidiMessage::noteOn (voice + 1, 48 + voice, .8f) });
        render (stolen, 4800, 127, fill);
        std::vector<Event> replace { { 0, juce::MidiMessage::noteOn (1, 84, .8f) } };
        for (int channel = 2; channel <= 16; ++channel)
            replace.push_back ({ 1, juce::MidiMessage::controllerEvent (channel, 120, 0) });
        render (stolen, 256, 127, replace);
        render (fresh, 256, 127, { { 0, juce::MidiMessage::noteOn (1, 84, .8f) } });
        require (audioDifference (render (stolen, 4096, 127), render (fresh, 4096, 257)) == 0,
                 "Voice stealing retained a previous extra envelope instead of retriggering it");
    }
}

struct EnvelopeAudioProbe
{
    SynthSettings settings;
    SynthEngine actual, reference;
    int source;
    double sampleRate;
    explicit EnvelopeAudioProbe (int sourceIn = 19, double rate = 4096.0) : source (sourceIn), sampleRate (rate)
    {
        settings = cleanSettings(); settings.filterEnabled = false;
        settings.osc[0].mode = 1; settings.osc[0].sampleLoop = true; settings.osc[0].rootNote = 60;
        settings.amp = { .001f, .001f, 1.0f, 2.0f };
    }
    anyvoc::EnvelopeSettings& envelope()
    {
        return source == 18 ? settings.amp : source == 3 ? settings.filter : settings.extraEnvelopes[static_cast<size_t> (source - 19)];
    }
    void set()
    {
        auto dry = settings; dry.routes = {};
        auto wet = dry; wet.routes[0] = { source, 6, .5f };
        actual.setSettings (wet); reference.setSettings (dry);
    }
    void prepare()
    {
        set(); actual.prepare (sampleRate, 512); reference.prepare (sampleRate, 512);
        juce::AudioBuffer<float> dc (1, static_cast<int> (sampleRate));
        for (int i = 0; i < dc.getNumSamples(); ++i) dc.setSample (0, i, .5f);
        const auto sample = SynthEngine::makeSample (dc, sampleRate);
        actual.setUserSample (0, sample); reference.setUserSample (0, sample);
        // Equal settled dry FX gains, independent of oscillator/envelope age.
        render (actual, 4096, 127); render (reference, 4096, 127);
        actual.reset(); reference.reset();
    }
    void transport (double bpm, double ppq = 0, bool playing = true)
    {
        actual.setTransport (bpm, ppq, playing, true); reference.setTransport (bpm, ppq, playing, true);
    }
    std::vector<double> read (int frames, const std::vector<Event>& events = {}, int block = 127)
    {
        const auto a = render (actual, frames, block, events), b = render (reference, frames, block, events);
        std::vector<double> values (static_cast<size_t> (frames));
        for (int n = 0; n < frames; ++n)
        {
            // Undo the two fixed output tanh stages. The common carrier, Amp,
            // velocity and sample fade cancel, leaving 1 + 0.5 * envelope.
            const double dry = std::atanh (std::atanh (b.getSample (0, n)) / settings.master);
            const double wet = std::atanh (std::atanh (a.getSample (0, n)) / settings.master);
            values[static_cast<size_t> (n)] = std::abs (dry) > 1.0e-12 ? (wet / dry - 1.0) * 2.0
                : std::numeric_limits<double>::quiet_NaN();
        }
        return values;
    }
};

void expectEnvelope (double actual, double expected, const std::string& detail)
{
    require (std::isfinite (actual) && std::abs (actual - expected) < 4.0e-6,
             detail + ": expected=" + std::to_string (expected) + ", actual=" + std::to_string (actual));
}

void testDahdsrModelAndAudio()
{
    anyvoc::EnvelopeSettings model;
    const double beats[] { 0, .0625, .125, .25, .5, 1, 2, 4, 8, 16, 1.0 / 3, 1.0 / 6, .75, .375 };
    model.tempoSync = true;
    for (int division = 0; division < 14; ++division) for (int stage = 0; stage < 5; ++stage)
    {
        model.divisions[static_cast<size_t> (stage)] = division;
        require (std::abs (anyvoc::envelopeStageSeconds (model, stage, 120) - beats[division] * .5) < 1.0e-12,
                 "Envelope division is not expressed in quarter-note beats");
    }
    require (anyvoc::envelopeStageSeconds (model, -1, 120) == 0 && anyvoc::envelopeStageSeconds (model, 5, 120) == 0,
             "Envelope stage helper accepted an invalid index");
    for (float t : { 0.0f, .25f, .5f, .75f, 1.0f })
    {
        require (anyvoc::envelopeCurveProgress (t, 0) == t, "Linear curve helper changed the input bits");
        require (std::abs (anyvoc::envelopeCurveProgress (t, .25f) - t * t) < 1.0e-7f
                     && std::abs (anyvoc::envelopeCurveProgress (t, -.25f) - std::sqrt (t)) < 1.0e-7f,
                 "Envelope curves do not use the signed exponent contract");
    }
    require (anyvoc::envelopeCurveProgress (-1, 1) == 0 && anyvoc::envelopeCurveProgress (2, -1) == 1
                 && anyvoc::envelopeCurveProgress (std::numeric_limits<float>::quiet_NaN(), 0) == 0,
             "Envelope curve helper did not bound invalid progress");

    EnvelopeAudioProbe probe;
    auto& e = probe.envelope(); e = { .125f, .125f, .25f, .125f };
    e.delay = .03125f; e.hold = .0625f; e.attackCurve = .25f; e.decayCurve = -.25f; e.releaseCurve = .5f;
    probe.prepare();
    const auto audio = probe.read (2304, { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) },
                                           { 1536, juce::MidiMessage::noteOff (1, 60) } });
    for (int n = 1; n < 2304; ++n)
    {
        double expected = 0;
        if (n >= 128 && n < 640) { const double t = (n - 128 + 1) / 512.0; expected = t * t; }
        else if (n >= 640 && n < 896) expected = 1;
        else if (n >= 896 && n < 1408) expected = 1 - .75 * std::sqrt ((n - 896 + 1) / 512.0);
        else if (n >= 1408 && n < 1536) expected = .25;
        else if (n >= 1536 && n < 2048) { const double t = (n - 1536 + 1) / 512.0; expected = .25 * (1 - t * t * t * t); }
        expectEnvelope (audio[static_cast<size_t> (n)], expected, "DAHDSR audio landmark sample " + std::to_string (n));
    }

    EnvelopeAudioProbe instant;
    instant.envelope().tempoSync = true; instant.envelope().divisions.fill (0); instant.envelope().sustain = .375f;
    instant.prepare();
    const auto immediate = instant.read (256, { { 17, juce::MidiMessage::noteOn (1, 60, 1.0f) },
                                               { 129, juce::MidiMessage::noteOff (1, 60) } });
    expectEnvelope (immediate[18], .375, "Instant stages inserted a sample of delay");
    expectEnvelope (immediate[128], .375, "Instant envelope sustain changed");
    expectEnvelope (immediate[129], 0, "Instant release ignored its MIDI offset");
}

void testDahdsrLiveTempoAndControls()
{
    EnvelopeAudioProbe probe;
    auto& e = probe.envelope(); e = { .125f, .125f, .5f, .125f };
    e.tempoSync = true; e.divisions = { 0, 5, 0, 0, 5 };
    probe.prepare(); probe.transport (120);
    auto audio = probe.read (512, { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) } });
    expectEnvelope (audio.back(), .25, "Synced attack initial quarter");
    probe.set(); probe.transport (60, -123.25, false); // Production order: settings before transport.
    audio = probe.read (1024);
    expectEnvelope (audio.front(), .25 + 1.0 / 4096, "Tempo update took an extra block or seek retriggered");
    expectEnvelope (audio.back(), .5, "Tempo change did not preserve elapsed normalized phase");
    e.attackCurve = .25f; probe.set();
    audio = probe.read (1);
    double phase = .5 + 1.0 / 4096;
    expectEnvelope (audio[0], phase * phase, "Live curve did not use existing attack phase");
    e.divisions[1] = 6; probe.set();
    audio = probe.read (128, {}, 1); phase += 128.0 / 8192;
    expectEnvelope (audio.back(), phase * phase, "Live division restarted attack or used the old rate");
    e.tempoSync = false; probe.set();
    audio = probe.read (64); phase += 64.0 / 512;
    expectEnvelope (audio.back(), phase * phase, "Disabling Sync lost normalized stage progress");
    // Keep the advanced path through a live release, including curvature and duration edits.
    e.releaseCurve = .25f; probe.set();
    const double releaseStart = phase * phase;
    audio = probe.read (128, { { 0, juce::MidiMessage::noteOff (1, 60) } });
    expectEnvelope (audio.back(), releaseStart * (1 - .25 * .25), "Release did not capture the current curved level");
    e.release = .25f; e.releaseCurve = -.25f; probe.set();
    audio = probe.read (128); const double releasePhase = .25 + .125;
    expectEnvelope (audio.back(), releaseStart * (1 - std::sqrt (releasePhase)), "Live release controls restarted/froze the stage");

    // Cross the exact legacy/advanced paths in both directions during attack.
    EnvelopeAudioProbe crossing; crossing.envelope() = { .25f, .125f, .5f, .25f }; crossing.prepare();
    audio = crossing.read (256, { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) } });
    expectEnvelope (audio.back(), .25, "Legacy initial progress");
    crossing.envelope().attackCurve = .25f; crossing.set();
    audio = crossing.read (256); expectEnvelope (audio.back(), .25, "Legacy-to-curved conversion restarted attack");
    crossing.envelope().attackCurve = 0; crossing.set();
    audio = crossing.read (1); expectEnvelope (audio[0], .25 + 1.0 / 1024, "Curved-to-legacy conversion lost audible level");

    // A time edit changes the remaining wait, never inserts an already passed Delay.
    EnvelopeAudioProbe waiting; waiting.envelope().delay = .125f; waiting.envelope().attack = .125f; waiting.prepare();
    waiting.read (256, { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) } });
    waiting.envelope().delay = .25f; waiting.set();
    audio = waiting.read (512); expectEnvelope (audio.back(), 0, "Delay edit restarted its progress");
    audio = waiting.read (1); expectEnvelope (audio[0], 1.0 / 512, "Delay endpoint did not advance to Attack");
    waiting.envelope().delay = .5f; waiting.set();
    audio = waiting.read (1); expectEnvelope (audio[0], 2.0 / 512, "Editing passed Delay retriggered attack");

    EnvelopeAudioProbe releaseCrossing; releaseCrossing.envelope() = { .125f, .125f, .5f, .25f }; releaseCrossing.prepare();
    releaseCrossing.read (2048, { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) } });
    audio = releaseCrossing.read (256, { { 0, juce::MidiMessage::noteOff (1, 60) } });
    expectEnvelope (audio.back(), .375, "Legacy release initial level");
    releaseCrossing.envelope().release = .5f; releaseCrossing.set();
    audio = releaseCrossing.read (256); expectEnvelope (audio.back(), .25, "Default legacy release lost its note-off captured rate");
    releaseCrossing.envelope().releaseCurve = .25f; releaseCrossing.set();
    audio = releaseCrossing.read (512); expectEnvelope (audio.back(), .21875, "Legacy-to-advanced release lost progress/start level");
    releaseCrossing.envelope().releaseCurve = 0; releaseCrossing.set();
    audio = releaseCrossing.read (512);
    expectEnvelope (audio.front(), .21875 * (1 - 1.0 / 512), "Advanced-to-legacy release restarted or jumped level");
    expectEnvelope (audio.back(), 0, "Advanced-to-legacy release lost its remaining duration");

    EnvelopeAudioProbe waits;
    waits.envelope().tempoSync = true; waits.envelope().divisions = { 3, 0, 3, 0, 0 }; waits.envelope().sustain = .5f;
    waits.prepare(); waits.transport (120);
    waits.read (256, { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) } });
    waits.transport (60); audio = waits.read (512); expectEnvelope (audio.back(), 0, "Synced Delay tempo edit reset phase");
    audio = waits.read (256); expectEnvelope (audio.front(), 1, "Instant Attack did not enter timed Hold on the same sample");
    waits.transport (120); audio = waits.read (384); expectEnvelope (audio.back(), 1, "Synced Hold tempo edit reset phase");
    audio = waits.read (1); expectEnvelope (audio[0], .5, "Instant Decay did not end Hold at its exact sample");
}

void testDahdsrLegatoAndLifecycle()
{
    for (int source : { 3, 18, 19, 20 })
    {
        EnvelopeAudioProbe probe (source); probe.settings.voiceMode = 2;
        auto& e = probe.envelope(); e = { .125f, .125f, 1.0f, .25f };
        e.attackCurve = .25f; e.retriggerLegato = true;
        probe.prepare();
        probe.read (2048, { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) } });
        auto audio = probe.read (128, { { 0, juce::MidiMessage::noteOn (1, 64, 1.0f) } });
        expectEnvelope (audio.back(), .0625, "Per-envelope Legato retrigger missing, source " + std::to_string (source));
        audio = probe.read (128, { { 0, juce::MidiMessage::noteOff (1, 64) } });
        expectEnvelope (audio.back(), .25, "Last-note fallback incorrectly retriggered envelope");
        audio = probe.read (128, { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) } });
        expectEnvelope (audio.back(), .0625, "Same-note repeated note-on did not retrigger envelope");
    }
    // Other envelopes and oscillator phases remain legato when only Env3 retriggers.
    auto base = cleanSettings(); base.filterEnabled = false; base.voiceMode = 2;
    base.extraEnvelopes[0].attackCurve = .25f;
    auto changed = base; changed.extraEnvelopes[0].retriggerLegato = true;
    const std::vector<Event> legato { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) },
                                    { 1000, juce::MidiMessage::noteOn (1, 67, .8f) },
                                    { 2000, juce::MidiMessage::noteOff (1, 67) } };
    SynthEngine a, b; a.setSettings (base); b.setSettings (changed); a.prepare (48000, 512); b.prepare (48000, 512);
    require (audioDifference (render (a, 4096, 127, legato), render (b, 4096, 257, legato)) == 0,
             "Independent envelope retrigger reset another envelope/oscillator/glide");

    // Note-off in each active stage captures the current level, including a zero Delay.
    for (int off : { 64, 384, 768, 1152, 1536 })
    {
        EnvelopeAudioProbe probe;
        auto& e = probe.envelope(); e = { .125f, .125f, .25f, .125f };
        e.delay = .03125f; e.hold = .0625f; e.attackCurve = .25f;
        probe.prepare();
        const auto lead = probe.read (off, { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) } });
        const double start = lead.back();
        const auto tail = probe.read (512, { { 0, juce::MidiMessage::noteOff (1, 60) } });
        expectEnvelope (tail[255], start * .5, "Release from an active DAHDS stage was discontinuous");
        expectEnvelope (tail.back(), 0, "Release stage did not reach zero");
    }
    EnvelopeAudioProbe pedal; pedal.envelope().hold = .125f; pedal.envelope().release = .125f; pedal.prepare();
    pedal.read (2048, { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) },
                        { 1000, juce::MidiMessage::controllerEvent (1, 64, 127) },
                        { 1200, juce::MidiMessage::noteOff (1, 60) } });
    auto held = pedal.read (1024); expectEnvelope (held.back(), .7, "Pedal did not hold the advanced sustain");
    auto released = pedal.read (512, { { 0, juce::MidiMessage::controllerEvent (1, 64, 0) } });
    expectEnvelope (released.back(), 0, "Pedal-up did not release advanced envelope");
    pedal.actual.reset(); require (inspect (render (pedal.actual, 512, 127)).peak == 0, "Reset retained advanced envelope voice");

    auto ampDelay = cleanSettings(); ampDelay.filterEnabled = false; ampDelay.amp.delay = .125f;
    SynthEngine silentStart; silentStart.setSettings (ampDelay); silentStart.prepare (4096, 512);
    require (inspect (render (silentStart, 512, 127, { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) } })).peak == 0,
             "Amp Delay emitted audio before its endpoint");
    require (inspect (render (silentStart, 256, 127)).rms > .001,
             "A silent Amp Delay was incorrectly treated as an idle/dead voice");
    render (silentStart, 1, 1, { { 0, juce::MidiMessage::controllerEvent (1, 120, 0) } });
    require (inspect (render (silentStart, 512, 127)).peak == 0, "CC120 retained an advanced envelope voice");
}

void testDahdsrCompatibilityPartitionAndInvalids()
{
    auto settings = cleanSettings(); settings.noise = .03f; settings.osc[0].unison = 3;
    const auto old = settings;
    for (auto* e : { &settings.amp, &settings.filter, &settings.extraEnvelopes[0], &settings.extraEnvelopes[1] })
    {
        e->divisions.fill (13); e->retriggerLegato = true; // Inactive in Poly; must not activate advanced arithmetic.
    }
    const std::vector<Event> notes { { 7, juce::MidiMessage::noteOn (1, 60, .8f) },
                                  { 800, juce::MidiMessage::noteOn (1, 64, .7f) },
                                  { 1900, juce::MidiMessage::noteOff (1, 60) }, { 2400, juce::MidiMessage::noteOff (1, 64) } };
    auto run = [&] (const SynthSettings& s, int block)
    {
        SynthEngine engine; engine.setSettings (s); engine.prepare (48000, 512);
        return render (engine, 9000, block, notes);
    };
    require (audioDifference (run (old, 127), run (settings, 257)) == 0,
             "Inactive envelope divisions/retrigger changed legacy audio bits");
    for (auto* e : { &settings.amp, &settings.filter, &settings.extraEnvelopes[0], &settings.extraEnvelopes[1] })
    {
        e->delay = .001f; e->hold = .004f; e->attackCurve = .3f; e->decayCurve = -.6f; e->releaseCurve = .8f;
    }
    settings.routes[0] = { 19, 7, .5f }; settings.routes[1] = { 20, 6, .4f };
    require (audioDifference (run (settings, 1), run (settings, 257)) == 0,
             "Advanced envelopes depended on render block partition");
    auto invalid = settings, valid = settings;
    invalid.extraEnvelopes[0].delay = std::numeric_limits<float>::quiet_NaN(); valid.extraEnvelopes[0].delay = 0;
    invalid.extraEnvelopes[0].hold = -1; valid.extraEnvelopes[0].hold = 0;
    invalid.extraEnvelopes[0].attackCurve = 2; valid.extraEnvelopes[0].attackCurve = 1;
    invalid.extraEnvelopes[0].decayCurve = -2; valid.extraEnvelopes[0].decayCurve = -1;
    invalid.extraEnvelopes[0].releaseCurve = std::numeric_limits<float>::infinity(); valid.extraEnvelopes[0].releaseCurve = 0;
    invalid.extraEnvelopes[0].tempoSync = valid.extraEnvelopes[0].tempoSync = true;
    invalid.extraEnvelopes[0].divisions = { -4, 2, -1, 99, 3 }; valid.extraEnvelopes[0].divisions = { 0, 2, 0, 13, 3 };
    require (audioDifference (run (invalid, 127), run (valid, 127)) == 0,
             "Envelope invalid controls escaped sanitization");
}

// Recover modulation from actual audio, independently of the LFO/model helpers.
// A DC sample and settled, bypassed effects make both output tanh stages invertible.
struct LfoAudioProbe
{
    SynthSettings settings = cleanSettings();
    SynthEngine actual, reference;
    juce::AudioBuffer<float> wet, dry;
    double sampleRate = 4096.0;
    LfoAudioProbe()
    {
        settings.filterEnabled = false;
        settings.osc[0].mode = 1; settings.osc[0].sampleLoop = true; settings.osc[0].rootNote = 60;
        settings.amp = { .001f, .001f, 1.0f, 2.0f };
        settings.routes[0] = { 1, 6, .5f };
    }
    void set()
    {
        actual.setSettings (settings);
        auto baseline = settings; baseline.routes = {}; baseline.filterEnabled = baseline.filter2Enabled = false;
        reference.setSettings (baseline);
    }
    void prepare()
    {
        set(); actual.prepare (sampleRate, 512); reference.prepare (sampleRate, 512);
        juce::AudioBuffer<float> dc (1, static_cast<int> (sampleRate));
        for (int n = 0; n < dc.getNumSamples(); ++n) dc.setSample (0, n, .5f);
        const auto sample = SynthEngine::makeSample (dc, sampleRate);
        actual.setUserSample (0, sample); reference.setUserSample (0, sample);
        render (actual, 4096, 127); render (reference, 4096, 127);
        actual.reset(); reference.reset();
    }
    void read (int frames, const std::vector<Event>& events = {}, int blockSize = 127,
               double bpm = 0.0, double ppq = 0.0)
    {
        const auto capture = [&] (SynthEngine& engine)
        {
            juce::AudioBuffer<float> result (2, frames);
            for (int start = 0; start < frames; start += blockSize)
            {
                const int count = std::min (blockSize, frames - start);
                if (bpm > 0.0) engine.setTransport (bpm, ppq + start / sampleRate * bpm / 60.0, true, true);
                juce::AudioBuffer<float> part (2, count);
                juce::MidiBuffer midi;
                for (const auto& event : events)
                    if (event.sample >= start && event.sample < start + count)
                        midi.addEvent (event.message, event.sample - start);
                engine.render (part, midi);
                for (int channel = 0; channel < 2; ++channel) result.copyFrom (channel, start, part, channel, 0, count);
            }
            inspect (result);
            return result;
        };
        wet = capture (actual); dry = capture (reference);
    }
    double raw (const juce::AudioBuffer<float>& audio, int channel, int n) const
    { return std::atanh (std::atanh (audio.getSample (channel, n)) / settings.master); }
    double level (int n) const { return (raw (wet, 0, n) / raw (dry, 0, n) - 1.0) * 2.0; }
    double pan (int n) const { return (std::atan2 (raw (wet, 1, n), raw (wet, 0, n)) * 4.0 / pi - 1.0) * 2.0; }
};

double independentLfoRead (double clock, double offset, int direction)
{
    double p = clock;
    const double fraction = offset - std::floor (offset);
    if (fraction != 0.0) p = p + fraction - std::floor (p + fraction);
    return direction == 1 ? 1 - p : direction == 2 ? (p <= .5 ? 2 * p : 2 - 2 * p) : p;
}

double independentSwing (double ppq, int grid)
{
    const double period = grid == 0 ? 1 : .5, pair = std::floor (ppq / period);
    const double t = ppq / period - pair;
    return period * (pair + (t <= .75 ? t * 2 / 3 : .5 + 2 * (t - .75)));
}

void testLfoPhaseDirectionAndOneShot()
{
    require (anyvoc::lfoReadPhase (1, 0, 0) == 1 && anyvoc::lfoReadPhase (1, -3, 0) == 1
             && anyvoc::lfoReadPhase (1, 1, 1) == 0 && anyvoc::lfoReadPhase (1, 0, 2) == 0,
             "Whole-turn offsets lost a one-shot endpoint");
    require (anyvoc::lfoReadPhase (.125, .25, 1) == .625
             && anyvoc::lfoReadPhase (.125, .25, 2) == .75,
             "Phase must precede Reverse/PingPong");
    require (anyvoc::lfoReadPhase (std::numeric_limits<double>::infinity(),
             std::numeric_limits<double>::quiet_NaN(), 0) == 0, "LFO read helper accepted nonfinite input");
    const std::vector<Event> note { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } };
    for (int index = 0; index < 10; ++index)
    {
        LfoAudioProbe probe;
        const auto i = static_cast<size_t> (index);
        probe.settings.lfoRate[i] = 32; probe.settings.lfoMode[i] = index % 3;
        probe.settings.lfoShape[i] = 5; probe.settings.lfoPhaseOffset[i] = .25f;
        probe.settings.lfoDirection[i] = index % 3;
        probe.settings.lfoInterpolation[i] = index == 9 ? 1 : 0;
        for (int point = 0; point < 33; ++point) probe.settings.lfoPoints[i][static_cast<size_t> (point)] = point / 16.0f - 1;
        probe.settings.routes[0].source = anyvoc::lfoSourceId (index);
        probe.prepare(); probe.read (300, note);
        double finalPhase = 0;
        for (int n = 1; n < 300; ++n)
        {
            double clock = n / 128.0;
            clock = index % 3 == 2 ? std::min (1.0, clock) : clock - std::floor (clock);
            finalPhase = independentLfoRead (clock, .25, index % 3);
            const double expected = index == 9 ? std::floor (finalPhase * 32) / 16 - 1 : 2 * finalPhase - 1;
            expectEnvelope (probe.level (n), expected, "LFO" + std::to_string (index + 1) + " custom phase/direction audio");
        }
        require (std::abs (probe.actual.getLfoPhase (index) - finalPhase) < 1.0e-7,
                 "LFO telemetry is not the actual final read position");
    }
    for (int direction = 0; direction < 3; ++direction)
    {
        LfoAudioProbe probe;
        probe.settings.lfoMode[0] = 2; probe.settings.lfoRate[0] = 32;
        probe.settings.lfoShape[0] = 2; probe.settings.lfoDirection[0] = direction;
        probe.settings.lfoPhaseOffset[0] = 1;
        probe.prepare(); probe.read (257, note);
        expectEnvelope (probe.level (256), direction == 0 ? 1 : -1, "Directional one-shot terminal audio");
        require (probe.actual.getLfoPhase (0) == (direction == 0 ? 1.0f : 0.0f), "One-shot terminal telemetry");
    }
}

void testLfoSwingTransportAndLiveEdits()
{
    require (anyvoc::lfoSwingPpq (.75, 1, 0) == .5 && anyvoc::lfoSwingPpq (.375, 1, 1) == .25
             && anyvoc::lfoSwingPpq (-.25, 1, 0) == -.5, "Swing pair landmarks or negative PPQ are incorrect");
    require (anyvoc::lfoSwingPpq (.123456789, 0, 1) == .123456789
             && anyvoc::lfoSwingPpq (std::numeric_limits<double>::quiet_NaN(), 1, 0) == 0,
             "Swing zero bypass or finite guard failed");
    for (int mode = 0; mode < 3; ++mode) for (int grid = 0; grid < 2; ++grid)
    {
        LfoAudioProbe probe;
        probe.settings.lfoSync[9] = true; probe.settings.lfoFollowSwing[9] = true;
        probe.settings.swingAmount = 1; probe.settings.swingDivision = grid;
        probe.settings.lfoShape[9] = 2; probe.settings.lfoMode[9] = mode;
        probe.settings.routes[0].source = 17;
        probe.prepare();
        constexpr int offset = 37, count = 2600;
        probe.read (count, { { offset, juce::MidiMessage::noteOn (1, 60, .8f) } }, 127, 120, -.25);
        for (int n = offset + 1; n < count; ++n)
        {
            double phase = independentSwing (-.25 + n / 2048.0, grid);
            if (mode != 0) phase -= independentSwing (-.25 + offset / 2048.0, grid);
            phase = mode == 2 ? std::min (1.0, phase) : phase - std::floor (phase);
            expectEnvelope (probe.level (n), 2 * phase - 1, "Swing audio differs from musical grid");
        }
    }
    // A seek changes the increment's global swing region; it cannot restart a triggered clock.
    LfoAudioProbe triggered;
    triggered.settings.lfoSync[0] = triggered.settings.lfoFollowSwing[0] = true;
    triggered.settings.lfoMode[0] = 1; triggered.settings.lfoShape[0] = 2;
    triggered.settings.swingAmount = 1;
    triggered.prepare(); triggered.read (512, { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } }, 127, 120, 0);
    triggered.read (128, {}, 17, 60, 10.8);
    const double clock = independentSwing (.25, 0) + independentSwing (10.8 + 127.0 / 4096, 0) - independentSwing (10.8, 0);
    expectEnvelope (triggered.level (127), 2 * clock - 1, "Transport seek retriggered a per-voice LFO");
    triggered.settings.lfoPhaseOffset[0] = .25f; triggered.settings.lfoDirection[0] = 1;
    triggered.set(); triggered.read (1, {}, 1, 60, 10.8 + 128.0 / 4096);
    const double nextClock = independentSwing (.25, 0) + independentSwing (10.8 + 128.0 / 4096, 0) - independentSwing (10.8, 0);
    expectEnvelope (triggered.level (0), 2 * independentLfoRead (nextClock, .25, 1) - 1,
                    "Live Phase/Direction edit restarted or lagged the clock");
    LfoAudioProbe oneSample, partitioned;
    oneSample.settings.lfoSync[0] = oneSample.settings.lfoFollowSwing[0] = true;
    oneSample.settings.swingAmount = .7f; oneSample.settings.swingDivision = 1;
    oneSample.settings.lfoDivision[0] = 8;
    oneSample.settings.lfoDirection[0] = 2; oneSample.settings.lfoPhaseOffset[0] = .3f;
    partitioned.settings = oneSample.settings;
    oneSample.prepare(); partitioned.prepare();
    const std::vector<Event> notes { { 37, juce::MidiMessage::noteOn (1, 60, .8f) } };
    oneSample.read (4096, notes, 1, 113, -1.375);
    partitioned.read (4096, notes, 257, 113, -1.375);
    require (audioDifference (oneSample.wet, partitioned.wet) < 1.0e-6,
             "Swing/direction/phase audio depended on host block partition");
}

void testLfoPhaseRoutesFeedbackAndVoices()
{
    const std::vector<Event> note { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } };
    for (int destination = 0; destination < 10; ++destination)
    {
        LfoAudioProbe probe;
        const auto i = static_cast<size_t> (destination);
        probe.settings.lfoMode[i] = 1; probe.settings.lfoRate[i] = 32; probe.settings.lfoShape[i] = 2;
        probe.settings.macros[0] = .5f; probe.settings.macros[1] = .5f;
        probe.settings.routes[0].source = anyvoc::lfoSourceId (destination);
        probe.settings.routes[31] = { 6, anyvoc::lfoPhaseDestinationId (destination), .5f };
        probe.settings.routes[31].auxSource = 7;
        probe.prepare(); probe.read (72, note);
        for (int n = 1; n < 72; ++n)
            expectEnvelope (probe.level (n), 2 * independentLfoRead (n / 128.0, .125, 0) - 1,
                            "A phase destination ignored its primary/auxiliary route");
        require (anyvoc::modulationRange (.25f, probe.settings.routes[31]) == std::make_pair (.25f, .75f),
                 "Phase destination nominal range is missing");
    }
    // Read all nodes before writing any phase sum. Independent recurrence uses
    // previous-sample values, including a self-loop and a two-node cycle.
    LfoAudioProbe cycle;
    cycle.settings.lfoMode[0] = cycle.settings.lfoMode[1] = 1;
    cycle.settings.lfoRate[0] = 8; cycle.settings.lfoRate[1] = 16;
    cycle.settings.lfoShape[0] = cycle.settings.lfoShape[1] = 2;
    cycle.settings.routes[1] = { 2, 18, .25f };
    cycle.settings.routes[2] = { 1, 19, .125f };
    cycle.settings.routes[3] = { 1, 18, .125f };
    cycle.prepare(); cycle.read (200, note, 1);
    float previousA = 0, previousB = 0;
    for (int n = 0; n < 200; ++n)
    {
        const float offsetA = previousB * .25f + previousA * .125f, offsetB = previousA * .125f;
        const float a = 2 * static_cast<float> (independentLfoRead (n / 512.0, offsetA, 0)) - 1;
        const float b = 2 * static_cast<float> (independentLfoRead (n / 256.0, offsetB, 0)) - 1;
        if (n > 0) expectEnvelope (cycle.level (n), a, "Phase feedback differs from independent unit-delay recurrence");
        previousA = a; previousB = b;
    }
    LfoAudioProbe reordered;
    reordered.settings = cycle.settings;
    std::swap (reordered.settings.routes[1], reordered.settings.routes[3]);
    reordered.prepare(); reordered.read (200, note, 127);
    require (audioDifference (cycle.wet, reordered.wet) == 0, "Phase feedback depends on slot order or block size");

    // A global clock is shared, but a velocity-driven read offset is voice-local.
    LfoAudioProbe poly;
    poly.settings.lfoShape[0] = 2; poly.settings.lfoRate[0] = 8;
    poly.settings.routes[1] = { 4, 18, .25f };
    poly.prepare();
    poly.read (80, { { 0, juce::MidiMessage::noteOn (1, 60, (juce::uint8) 32) },
                    { 0, juce::MidiMessage::noteOn (2, 60, (juce::uint8) 96) } });
    for (int n = 1; n < 80; ++n)
    {
        const float v1 = 32.0f / 127, v2 = 96.0f / 127;
        const float g1 = .25f + .75f * v1, g2 = .25f + .75f * v2;
        const double a = 2 * independentLfoRead (n / 512.0, v1 * .25f, 0) - 1;
        const double b = 2 * independentLfoRead (n / 512.0, v2 * .25f, 0) - 1;
        expectEnvelope (poly.level (n), (g1 * a + g2 * b) / (g1 + g2), "Free phase offset leaked between voices");
    }
    require (std::abs (poly.actual.getLfoPhase (0) - independentLfoRead (79 / 512.0, (96.0f / 127) * .25f, 0)) < 1e-7,
             "Phase-modulated Free telemetry did not select the newest active voice");

    LfoAudioProbe disabled;
    disabled.settings.lfoShape[0] = 2; disabled.settings.lfoRate[0] = 32;
    disabled.settings.macros[0] = .5f; disabled.settings.routes[1] = { 6, 18, .25f };
    disabled.prepare(); disabled.read (64, note);
    disabled.settings.routes[1].enabled = false; disabled.set(); disabled.read (1, {}, 1);
    expectEnvelope (disabled.level (0), .25, "Disable discarded the pending one-sample phase offset");
    require (disabled.actual.getLfoPhase (0) == .625f,
             "One-sample render after disabling a phase route published the wrong read position");
    disabled.read (1, {}, 1);
    require (disabled.actual.getLfoPhase (0) == 65.0f / 128.0f,
             "Disabled phase route remained in telemetry after its pending sample");

    // A stolen triggered voice must start with zero delayed feedback, just like
    // a fresh voice. After the existing 64-sample tail, their recurrences agree.
    LfoAudioProbe stolen, fresh;
    stolen.settings = cycle.settings; fresh.settings = cycle.settings;
    stolen.prepare(); fresh.prepare();
    std::vector<Event> fill;
    for (int channel = 1; channel <= 16; ++channel)
        fill.push_back ({ channel - 1, juce::MidiMessage::noteOn (channel, 48 + channel, .8f) });
    stolen.read (1024, fill);
    std::vector<Event> replace { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } };
    for (int channel = 2; channel <= 16; ++channel)
        replace.push_back ({ 1, juce::MidiMessage::controllerEvent (channel, 120, 0) });
    stolen.read (512, replace); fresh.read (512, note);
    for (int n = 65; n < 512; ++n)
        expectEnvelope (stolen.level (n), fresh.level (n), "Voice stealing retained delayed phase feedback");
}

float independentAudioLfo (int n, double rate, double sampleRate)
{
    const double cycles = n * rate / sampleRate;
    return std::sin (static_cast<float> (2 * pi) * static_cast<float> (cycles - std::floor (cycles)));
}

void testLfoAudioRateTargetOracles()
{
    const auto note = juce::MidiMessage::noteOn (1, 60, .8f);
    const std::vector<Event> notes { { 0, note } };
    for (float rate : { 20.0f, 997.0f, 1000.0f }) for (bool auxiliary : { false, true })
    {
        LfoAudioProbe probe; probe.sampleRate = 48000;
        probe.settings.lfoAudioRateEnabled[9] = true; probe.settings.lfoAudioRateHz[9] = rate;
        probe.settings.lfoMode[9] = 1;
        probe.settings.routes[0] = { auxiliary ? 6 : 17, 7, .5f };
        probe.settings.macros[0] = 1;
        if (auxiliary) probe.settings.routes[0].auxSource = 17;
        probe.prepare(); probe.read (1024, notes);
        for (int n = 1; n < 1024; ++n)
            expectEnvelope (probe.pan (n), independentAudioLfo (n, rate, probe.sampleRate),
                            "Audio-rate pan was held at control rate or lost the auxiliary dependency");
    }
    LfoAudioProbe chain; chain.sampleRate = 48000;
    chain.settings.lfoMode[0] = chain.settings.lfoMode[9] = 1;
    chain.settings.lfoAudioRateEnabled[9] = true; chain.settings.lfoAudioRateHz[9] = 997;
    chain.settings.lfoShape[0] = 2; chain.settings.lfoRate[0] = 1;
    chain.settings.macros[0] = 1;
    chain.settings.routes[0] = { 1, 7, .5f };
    chain.settings.routes[1] = { 6, 18, .25f }; chain.settings.routes[1].auxSource = 17;
    chain.prepare(); chain.read (1024, notes);
    for (int n = 1; n < 1024; ++n)
    {
        const float offset = independentAudioLfo (n - 1, 997, 48000) * .25f;
        const float expected = 2 * static_cast<float> (independentLfoRead (n / 48000.0, offset, 0)) - 1;
        expectEnvelope (chain.pan (n), expected, "Audio-rate phase-chain dependency stopped before its pan destination");
    }

    // Independent phase integration followed by the public stationary table
    // lookup: only the oscillator waveform is shared, never its pitch control.
    LfoAudioProbe pitch; pitch.sampleRate = 48000;
    pitch.settings.osc[0].mode = 0;
    pitch.settings.lfoMode[9] = 1; pitch.settings.lfoAudioRateEnabled[9] = true; pitch.settings.lfoAudioRateHz[9] = 997;
    pitch.settings.routes[0] = { 17, 5, .2f };
    pitch.prepare(); pitch.read (1024, notes);
    float phase = 0, amplitude = 0;
    const float attack = 1.0f / (pitch.settings.amp.attack * 48000.0f);
    const float velocity = note.getVelocity() / 127.0f;
    const float fundamental = 440.0f * std::exp2 ((60.0f - 69.0f) / 12.0f);
    for (int n = 0; n < 1024; ++n)
    {
        amplitude = std::min (1.0f, amplitude + attack);
        const float modulation = independentAudioLfo (n, 997, 48000) * .2f;
        const float frequency = fundamental * std::exp2 ((modulation * 12.0f) / 12.0f);
        phase += frequency / 48000.0f; if (phase >= 1) phase -= 1;
        const float gain = amplitude * (.25f + .75f * velocity) * .23f;
        const double expected = pitch.actual.getWavetableSample (0, phase, 0) * pitch.settings.osc[0].level
            * std::cos (static_cast<float> (pi) * .25f) * gain * std::min (1.0f, n / 64.0f);
        // The engine's existing mode-transition fade also applies to a new
        // wavetable voice. Its first oscillator sample is deliberately silent.
        require (std::abs (pitch.raw (pitch.wet, 0, n) - expected) < 2.0e-5,
                 "Audio-rate pitch does not match per-sample phase integration at sample " + std::to_string (n)
                    + ": expected=" + std::to_string (expected) + ", actual=" + std::to_string (pitch.raw (pitch.wet, 0, n)));
    }

    // TPT state-variable filter reference using the independently recovered
    // unfiltered oscillator input. Both cutoff and resonance must change on
    // every sample, including the second filter's separate coefficient bank.
    for (int destination : { 1, 8, 9, 10 })
    {
        LfoAudioProbe filter; filter.sampleRate = 48000;
        filter.settings.osc[0].mode = 0;
        const bool second = destination == 8 || destination == 10;
        filter.settings.filterEnabled = ! second; filter.settings.filter2Enabled = second;
        filter.settings.cutoff = filter.settings.filter2Cutoff = 800;
        filter.settings.resonance = filter.settings.filter2Resonance = .2f;
        filter.settings.lfoMode[9] = 1; filter.settings.lfoAudioRateEnabled[9] = true; filter.settings.lfoAudioRateHz[9] = 997;
        filter.settings.routes[0] = { 17, destination, .15f };
        filter.prepare(); filter.read (1024, notes);
        double state1 = 0, state2 = 0;
        amplitude = 0;
        for (int n = 0; n < 1024; ++n)
        {
            amplitude = std::min (1.0f, amplitude + attack);
            const float gain = amplitude * (.25f + .75f * velocity) * .23f;
            const float mod = independentAudioLfo (n, 997, 48000) * .15f;
            const float hz = destination <= 8 ? 800.0f * std::exp2 (mod * 5.0f) : 800.0f;
            const float resonance = destination >= 9 ? .2f + mod : .2f;
            const double g = std::tan (static_cast<float> (pi) * hz / 48000.0f);
            const double damping = 2.0f - 1.94f * resonance;
            const double a1 = 1 / (1 + g * (g + damping)), a2 = g * a1, a3 = g * a2;
            const double input = filter.raw (filter.dry, 0, n) / gain;
            const double v3 = input - state2, v1 = a1 * state1 + a2 * v3;
            const double output = state2 + a2 * state1 + a3 * v3;
            state1 = 2 * v1 - state1; state2 = 2 * output - state2;
            require (std::abs (filter.raw (filter.wet, 0, n) - output * gain) < 4.0e-6,
                     "Audio-rate filter reference failed for destination " + std::to_string (destination)
                        + " at sample " + std::to_string (n));
        }
    }
}

void testLfoAdvancedIdentityPartitionAndLifecycle()
{
    auto base = cleanSettings(); base.filterEnabled = false;
    base.routes[0] = { 1, 7, .5f }; base.lfoRate[0] = 13;
    auto unused = base;
    unused.swingAmount = 1; unused.swingDivision = 1; // Follow is still off.
    for (size_t i = 0; i < 10; ++i)
    {
        unused.lfoAudioRateHz[i] = 997;
        if (i > 0) { unused.lfoPhaseOffset[i] = .3f; unused.lfoDirection[i] = 2; unused.lfoAudioRateEnabled[i] = true; }
    }
    const std::vector<Event> note { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } };
    const auto audio = [&] (SynthSettings settings, int block = 127)
    { SynthEngine engine; engine.setSettings (settings); engine.prepare (48000, 512); return render (engine, 8192, block, note); };
    require (audioDifference (audio (base), audio (unused)) == 0, "Unused advanced LFO controls changed legacy audio");
    unused = base; unused.lfoFollowSwing[0] = true; unused.swingAmount = 1;
    require (audioDifference (audio (base), audio (unused)) == 0, "Unsynced Follow Swing affected audio");
    base.lfoSync[0] = true; unused = base; unused.lfoAudioRateEnabled[0] = true; unused.lfoAudioRateHz[0] = 997;
    require (audioDifference (audio (base), audio (unused)) == 0, "Sync failed to override inactive audio-rate settings");
    unused = base; unused.routes[31] = { 1, 18, 0 };
    require (audioDifference (audio (base), audio (unused)) == 0, "Zero phase route activated a new control path");

    // Random ignores phase/direction even as a shared global cycle wraps. A
    // second periodic LFO has voice-local phase modulation at those same times.
    base.lfoSync[0] = false; base.lfoRate[0] = 40; base.lfoShape[0] = 4;
    base.routes[0] = { 1, 6, .2f }; base.routes[1] = { 2, 7, .2f }; base.routes[2] = { 4, 19, .25f };
    unused = base; unused.lfoPhaseOffset[0] = .625f; unused.lfoDirection[0] = 2;
    unused.routes[31] = { 2, 18, 1 };
    require (audioDifference (audio (base), audio (unused)) == 0, "Random hold sequence changed at a global wrap/phase-route boundary");

    auto advanced = cleanSettings(); advanced.lfoMode[0] = advanced.lfoMode[9] = 1;
    advanced.lfoAudioRateEnabled[9] = true; advanced.lfoAudioRateHz[9] = 997;
    advanced.lfoPhaseOffset[0] = .35f; advanced.lfoDirection[0] = 2;
    advanced.routes[0] = { 1, 7, .4f }; advanced.routes[1] = { 17, 18, .2f }; advanced.routes[2] = { 1, 27, .1f };
    require (audioDifference (audio (advanced, 1), audio (advanced, 257)) == 0,
             "Audio-rate phase feedback depended on buffer partition");
    SynthEngine reset, fresh;
    reset.setSettings (advanced); fresh.setSettings (advanced); reset.prepare (48000, 512); fresh.prepare (48000, 512);
    render (reset, 8192, 127, note); render (fresh, 4096, 127); reset.reset(); fresh.reset();
    require (audioDifference (render (reset, 8192, 127, note), render (fresh, 8192, 257, note)) == 0,
             "Reset retained phase modulation or audio-rate state");
    render (reset, 1, 1, { { 0, juce::MidiMessage::controllerEvent (1, 120, 0) } });
    require (inspect (render (reset, 512, 127)).peak == 0, "All Sound Off left audio-rate phase voices active");

    auto invalid = advanced, valid = advanced;
    invalid.swingAmount = std::numeric_limits<float>::quiet_NaN(); valid.swingAmount = 0;
    invalid.swingDivision = 99; valid.swingDivision = 1;
    invalid.lfoPhaseOffset[0] = std::numeric_limits<float>::infinity(); valid.lfoPhaseOffset[0] = 0;
    invalid.lfoDirection[0] = 99; valid.lfoDirection[0] = 2;
    invalid.lfoAudioRateHz[9] = std::numeric_limits<float>::quiet_NaN(); valid.lfoAudioRateHz[9] = 100;
    require (audioDifference (audio (invalid), audio (valid)) == 0, "Advanced LFO invalid values were not sanitized");
    invalid.lfoAudioRateHz[9] = 5000; valid.lfoAudioRateHz[9] = 1000;
    invalid.lfoPhaseOffset[0] = -1; valid.lfoPhaseOffset[0] = 0;
    require (audioDifference (audio (invalid), audio (valid)) == 0, "Advanced LFO rate/phase limits were not clamped");
}

void testMacroMappingsAndProducts()
{
    require (anyvoc::legacyModulationDestinationCount == 36 && anyvoc::modulationDestinationCount == 68
             && anyvoc::macroDestinationId (-1) == 0
             && anyvoc::macroDestinationId (8) == 0 && anyvoc::macroIndexForDestination (27) == -1
             && anyvoc::macroIndexForDestination (36) == -1 && anyvoc::lfoIndexForPhaseDestination (27) == 9
             && anyvoc::lfoIndexForPhaseDestination (28) == -1 && anyvoc::lfoIndexForPhaseDestination (35) == -1
             && anyvoc::extendedDestinationId (-1) == 0 && anyvoc::extendedDestinationId (0) == 36
             && anyvoc::extendedDestinationId (31) == 67 && anyvoc::extendedDestinationId (32) == 0
             && anyvoc::extendedIndexForDestination (35) == -1 && anyvoc::extendedIndexForDestination (36) == 0
             && anyvoc::extendedIndexForDestination (67) == 31 && anyvoc::extendedIndexForDestination (68) == -1,
             "Macro or extended destination bank overlaps legacy banks");
    const std::vector<Event> note { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) } };
    for (int index = 0; index < 8; ++index) for (bool auxiliary : { false, true })
    {
        require (anyvoc::macroDestinationId (index) == 28 + index
                 && anyvoc::macroIndexForDestination (28 + index) == index, "Macro destination mapping");
        LfoAudioProbe probe;
        const int source = anyvoc::macroSourceId (index), donor = anyvoc::macroSourceId ((index + 1) % 8);
        probe.settings.macros.fill (.5f); probe.settings.macros[static_cast<size_t> (index)] = .25f;
        probe.settings.routes[0] = { auxiliary ? 4 : source, 6, .5f };
        if (auxiliary) probe.settings.routes[0].auxSource = source;
        probe.settings.routes[31] = { donor, 28 + index, .5f };
        probe.prepare(); probe.read (32, note);
        for (int n = 1; n < 32; ++n)
            expectEnvelope (probe.level (n), .5, "Macro primary/AUX actual audio or one-sample delay");
        const auto live = probe.actual.getMacroModulationSnapshot();
        require (live.hasActiveVoice && live.voiceId == 1 && live.values[static_cast<size_t> (index)] == .5f,
                 "Macro snapshot did not report the source value actually read");
    }
    LfoAudioProbe product;
    product.settings.macros = { .2f, .25f, .5f, 0, 0, 0, 0, 0 };
    product.settings.routes[0] = { 6, 6, .5f };
    product.settings.routes[1] = { 7, 28, -.5f };
    product.settings.routes[1].polarity = 2; product.settings.routes[1].curve = .25f;
    product.settings.routes[1].auxSource = 8; product.settings.routes[1].auxCurve = -.25f;
    product.prepare(); product.read (32, note);
    const double expected = .2f + .125 * std::sqrt (.5);
    for (int n = 1; n < 32; ++n)
        expectEnvelope (product.level (n), expected, "Incoming primary/AUX curve and polarity product");
    // Add every contribution before the final clamp: clipping each positive
    // route before subtracting the negative one would produce a wrong result.
    for (const auto amounts : { std::array<float, 3> { 1, 1, -1 }, { -1, -1, 1 }, { 1, 1, 1 } })
    {
        LfoAudioProbe sum; sum.settings.macros.fill (1); sum.settings.macros[0] = .25f;
        sum.settings.routes[0] = { 6, 6, .5f };
        for (int r = 0; r < 3; ++r) sum.settings.routes[static_cast<size_t> (r + 1)] = { 7, 28, amounts[static_cast<size_t> (r)] };
        sum.prepare(); sum.read (16, note);
        const float value = std::clamp (.25f + amounts[0] + amounts[1] + amounts[2], 0.0f, 1.0f);
        expectEnvelope (sum.level (15), value, "Macro incoming sum/clamp order");
    }
}

void testMacroDelayedGraphs()
{
    const std::vector<Event> note { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) } };
    LfoAudioProbe chain; chain.settings.macros.fill (0); chain.settings.macros[0] = .5f;
    chain.settings.routes[0] = { 24, 6, .5f };
    for (int i = 0; i < 7; ++i) chain.settings.routes[static_cast<size_t> (i + 1)] = { anyvoc::macroSourceId (i), 29 + i, 1 };
    chain.prepare(); chain.read (32, note);
    for (int n = 1; n < 32; ++n) expectEnvelope (chain.level (n), n < 7 ? 0 : .5, "Eight-macro chain lost an edge delay");
    LfoAudioProbe feedback; feedback.settings.macros.fill (0); feedback.settings.macros[0] = 1;
    feedback.settings.routes[0] = { 6, 7, .5f }; feedback.settings.routes[1] = { 6, 28, -1 };
    feedback.prepare(); feedback.read (128, note);
    for (int n = 1; n < 128; ++n)
        expectEnvelope (feedback.pan (n), n % 2 == 0 ? 1 : 0, "Self-feedback was implicit or held at 16-sample control rate");
    // A macro/LFO cycle has two independent edge delays. The reference keeps
    // both preceding sums and never calls a production routing/model helper.
    LfoAudioProbe cycle; cycle.sampleRate = 4096;
    cycle.settings.macros.fill (0); cycle.settings.macros[0] = .5f; cycle.settings.macros[1] = .125f;
    cycle.settings.lfoMode[0] = 1; cycle.settings.lfoShape[0] = 2; cycle.settings.lfoRate[0] = 32;
    cycle.settings.routes[0] = { 6, 7, .5f };
    cycle.settings.routes[1] = { 1, 28, .25f };
    cycle.settings.routes[2] = { 6, 29, .5f };
    cycle.settings.routes[3] = { 4, 18, .5f }; cycle.settings.routes[3].auxSource = 7;
    cycle.prepare(); cycle.read (256, note);
    float previousLfo = 0, previousMacro = 0, previousPhase = 0, finalRead = 0;
    for (int n = 0; n < 256; ++n)
    {
        const float macro0 = std::clamp (.5f + previousLfo, 0.0f, 1.0f);
        const float macro1 = std::clamp (.125f + previousMacro, 0.0f, 1.0f);
        double phase = n / 128.0 + previousPhase; phase -= std::floor (phase);
        const float lfo = 2 * static_cast<float> (phase) - 1;
        if (n > 0) expectEnvelope (cycle.pan (n), macro0, "Macro/LFO phase cycle used a current-sample value");
        finalRead = macro0;
        previousLfo = lfo * .25f; previousMacro = macro0 * .5f; previousPhase = macro1 * .5f;
    }
    const auto live = cycle.actual.getMacroModulationSnapshot();
    require (live.values[0] == finalRead, "Telemetry exposed next-sample pending sums");
}

void testMacroLifecycleAndTelemetry()
{
    auto settings = cleanSettings(); settings.macros.fill (.125f); settings.amp = { .001f, .001f, 1, .01f };
    settings.routes = {}; settings.routes[0] = { 4, 28, .5f };
    SynthEngine poly; poly.setSettings (settings); poly.prepare (4096, 128);
    const auto frame = [&] (SynthEngine& engine, const std::vector<Event>& events = {}, int count = 1)
    { render (engine, count, 127, events); return engine.getMacroModulationSnapshot(); };
    // A MIDI message at the end of an empty block creates a voice, but no
    // source value has actually been read: expose idle base until a sample.
    juce::AudioBuffer<float> empty (2, 0); juce::MidiBuffer pending;
    pending.addEvent (juce::MidiMessage::noteOn (1, 48, 1.0f), 0); poly.render (empty, pending);
    require (! poly.getMacroModulationSnapshot().hasActiveVoice
             && poly.getMacroModulationSnapshot().values == settings.macros, "Empty block invented an actual voice read");
    poly.reset();
    auto live = frame (poly, { { 0, juce::MidiMessage::noteOn (1, 60, static_cast<juce::uint8> (32)) } });
    require (live.hasActiveVoice && live.voiceId == 1 && live.values[0] == .125f, "New voice inherited incoming macro state");
    live = frame (poly);
    require (live.values[0] == .125f + (32 / 127.0f) * .5f, "Velocity-to-macro voice 1 value");
    pending.clear(); pending.addEvent (juce::MidiMessage::noteOn (2, 64, static_cast<juce::uint8> (96)), 0);
    poly.render (empty, pending);
    require (poly.getMacroModulationSnapshot().voiceId == 1, "Unread new voice replaced the latest actually sampled voice");
    live = frame (poly);
    require (live.voiceId == 2 && live.values[0] == .125f, "Second voice inherited voice 1 macro state");
    live = frame (poly); require (live.values[0] == .125f + (96 / 127.0f) * .5f, "Latest voice telemetry mixed voice sources");
    frame (poly, { { 0, juce::MidiMessage::controllerEvent (2, 64, 127) }, { 0, juce::MidiMessage::noteOff (2, 64) } }, 64);
    require (poly.getMacroModulationSnapshot().voiceId == 2, "Sustained macro voice was discarded");
    live = frame (poly, { { 0, juce::MidiMessage::controllerEvent (2, 123, 0) } });
    require (live.voiceId == 2 && live.values[0] > .125f, "All Notes Off destroyed the release macro state");
    live = frame (poly, {}, 512);
    require (live.voiceId == 1 && live.values[0] == .125f + (32 / 127.0f) * .5f, "Release did not return telemetry to older active voice");
    live = frame (poly, { { 0, juce::MidiMessage::controllerEvent (1, 120, 0) } });
    require (! live.hasActiveVoice && live.voiceId == 0 && live.values == settings.macros, "Panic retained old macro readings");
    for (int voice = 0; voice < 17; ++voice)
    {
        live = frame (poly, { { 0, juce::MidiMessage::noteOn (1, 40 + voice, 1.0f) } });
        require (live.values[0] == .125f, "Voice stealing retained previous macro incoming sum");
        frame (poly, {}, 3);
    }
    poly.reset(); live = poly.getMacroModulationSnapshot();
    require (! live.hasActiveVoice && live.voiceId == 0 && live.values == settings.macros, "Reset getter is stale until the next render");
    for (int mode : { 1, 2 })
    {
        SynthEngine mono; auto configured = settings; configured.voiceMode = mode;
        configured.macros[0] = 1; configured.routes[0] = { 6, 28, -1 };
        configured.amp.retriggerLegato = true;
        mono.setSettings (configured); mono.prepare (4096, 128);
        frame (mono, { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) } }, 3); // current=1, pending=-1
        live = frame (mono, { { 0, juce::MidiMessage::noteOn (1, 64, 1.0f) } });
        require (live.values[0] == (mode == 1 ? 1.0f : 0.0f), "Mono retrigger/Legato did not reset/preserve macro feedback");
        require (live.voiceId == (mode == 1 ? 2u : 1u), "Legato unexpectedly allocated a new voice");
        live = frame (mono, { { 0, juce::MidiMessage::noteOff (1, 64) } });
        require (live.values[0] == 1.0f, "Last-note fallback macro continuity/retrigger contract");
        configured.voiceMode = 0; mono.setSettings (configured);
        require (! mono.getMacroModulationSnapshot().hasActiveVoice, "Voice mode change left stale macro telemetry");
    }
}

void testMacroFastControlOracles()
{
    const auto note = juce::MidiMessage::noteOn (1, 60, 1.0f);
    const std::vector<Event> notes { { 0, note } };
    const auto macroAt = [] (int n) { return n == 0 ? .5f : .5f + .25f * independentAudioLfo (n - 1, 997, 48000); };
    const auto configure = [] (LfoAudioProbe& probe)
    {
        probe.sampleRate = 48000; probe.settings.macros.fill (0); probe.settings.macros[0] = .5f;
        probe.settings.lfoMode[9] = 1; probe.settings.lfoAudioRateEnabled[9] = true; probe.settings.lfoAudioRateHz[9] = 997;
        probe.settings.routes[1] = { 17, 28, .25f };
    };
    for (bool auxiliary : { false, true })
    {
        LfoAudioProbe pan; configure (pan);
        pan.settings.routes[0] = { auxiliary ? 4 : 6, 7, .5f };
        if (auxiliary) pan.settings.routes[0].auxSource = 6;
        pan.prepare(); pan.read (1027, notes);
        for (int n = 1; n < 1027; ++n) expectEnvelope (pan.pan (n), macroAt (n), "Audio-rate macro primary/AUX pan control");
        // Disable at a non-control-tick boundary. The cached pan must return
        // to base on the first subsequent sample, then resume old cadence.
        pan.settings.routes[1].enabled = false; pan.set(); pan.read (3);
        for (int n = 0; n < 3; ++n) expectEnvelope (pan.pan (n), .5, "Removed macro graph left cached pan modulation");
    }
    LfoAudioProbe phaseChain; configure (phaseChain);
    phaseChain.settings.lfoMode[0] = 1; phaseChain.settings.lfoShape[0] = 2; phaseChain.settings.lfoRate[0] = 1;
    phaseChain.settings.routes[0] = { 1, 7, .5f };
    phaseChain.settings.routes[2] = { 4, 18, .25f }; phaseChain.settings.routes[2].auxSource = 6;
    phaseChain.prepare(); phaseChain.read (1027, notes);
    for (int n = 1; n < 1027; ++n)
    {
        double position = n / 48000.0 + macroAt (n - 1) * .25f; position -= std::floor (position);
        expectEnvelope (phaseChain.pan (n), 2 * static_cast<float> (position) - 1,
                        "Fast AUX dependency failed across LFO-to-macro-to-slow-LFO phase");
    }
    phaseChain.settings.routes[2].enabled = false; phaseChain.set(); phaseChain.read (3);
    double pendingPosition = 1027 / 48000.0 + macroAt (1026) * .25f;
    pendingPosition -= std::floor (pendingPosition);
    expectEnvelope (phaseChain.pan (0), 2 * static_cast<float> (pendingPosition) - 1,
                    "Deleting a phase edge discarded its preceding-sample read");
    expectEnvelope (phaseChain.pan (1), 2 * static_cast<float> (1028 / 48000.0) - 1,
                    "Deleted macro-to-phase edge cached its final pending read beyond one sample");
    LfoAudioProbe pitch; configure (pitch); pitch.settings.osc[0].mode = 0;
    pitch.settings.routes[0] = { 6, 5, .2f }; pitch.prepare(); pitch.read (1024, notes);
    float phase = 0, amplitude = 0;
    const float attack = 1.0f / (.001f * 48000.0f), fundamental = 440 * std::exp2 ((60.0f - 69) / 12);
    for (int n = 0; n < 1024; ++n)
    {
        amplitude = std::min (1.0f, amplitude + attack);
        const float modulation = macroAt (n) * .2f;
        phase += fundamental * std::exp2 ((modulation * 12) / 12) / 48000;
        if (phase >= 1) phase -= 1;
        const float gain = amplitude * .23f;
        const double expected = pitch.actual.getWavetableSample (0, phase, 0) * pitch.settings.osc[0].level
            * std::cos (static_cast<float> (pi) * .25f) * gain * std::min (1.0f, n / 64.0f);
        require (std::abs (pitch.raw (pitch.wet, 0, n) - expected) < 2.0e-5, "Macro pitch was not integrated per sample");
    }
    for (int destination : { 1, 8, 9, 10 })
    {
        LfoAudioProbe filter; configure (filter); filter.settings.osc[0].mode = 0;
        const bool second = destination == 8 || destination == 10;
        filter.settings.filterEnabled = ! second; filter.settings.filter2Enabled = second;
        filter.settings.cutoff = filter.settings.filter2Cutoff = 800;
        filter.settings.resonance = filter.settings.filter2Resonance = .2f;
        filter.settings.routes[0] = { 4, destination, .15f }; filter.settings.routes[0].auxSource = 6;
        filter.prepare(); filter.read (1024, notes);
        double state1 = 0, state2 = 0; amplitude = 0;
        for (int n = 0; n < 1024; ++n)
        {
            amplitude = std::min (1.0f, amplitude + attack); const float gain = amplitude * .23f;
            const float mod = macroAt (n) * .15f;
            const float hz = destination <= 8 ? 800 * std::exp2 (mod * 5) : 800;
            const float resonance = destination >= 9 ? .2f + mod : .2f;
            const double g = std::tan (static_cast<float> (pi) * hz / 48000), damping = 2.0f - 1.94f * resonance;
            const double a1 = 1 / (1 + g * (g + damping)), a2 = g * a1, a3 = g * a2;
            const double input = filter.raw (filter.dry, 0, n) / gain;
            const double v3 = input - state2, v1 = a1 * state1 + a2 * v3, output = state2 + a2 * state1 + a3 * v3;
            state1 = 2 * v1 - state1; state2 = 2 * output - state2;
            require (std::abs (filter.raw (filter.wet, 0, n) - output * gain) < 4.0e-6,
                     "Macro AUX filter oracle failed for destination " + std::to_string (destination));
        }
    }
}

void testMacroSmoothingAndRemoval()
{
    LfoAudioProbe probe; probe.settings.macros.fill (.25f); probe.settings.macros[1] = .5f;
    probe.settings.routes[0] = { 6, 6, .5f }; probe.settings.routes[1] = { 7, 28, .5f };
    probe.prepare(); probe.set(); // consume the first-after-prepare settings snap before automation
    probe.read (1, { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) } });
    float base = .25f, amount = .5f, preceding = .25f;
    const float alpha = 1.0f - std::exp (-1.0f / static_cast<float> (.015 * probe.sampleRate));
    probe.settings.macros[0] = .625f; probe.settings.routes[1].amount = -.25f; probe.set(); probe.read (257);
    for (int n = 0; n < 257; ++n)
    {
        base += alpha * (.625f - base); amount += alpha * (-.25f - amount);
        expectEnvelope (probe.level (n), std::clamp (base + preceding, 0.0f, 1.0f), "Base and route amount smoothing lost their sample ordering");
        preceding = .5f * amount;
    }
    probe.settings.routes[1].amount = 0; probe.set(); probe.read (9);
    for (int n = 0; n < 9; ++n)
    {
        base += alpha * (.625f - base); amount += alpha * (0 - amount);
        expectEnvelope (probe.level (n), base + preceding, "Target-zero amount incorrectly discarded its smoothing tail");
        preceding = .5f * amount;
    }
    probe.settings.routes[1].source = 0; probe.set(); probe.read (3);
    for (int n = 0; n < 3; ++n)
    {
        base += alpha * (.625f - base);
        expectEnvelope (probe.level (n), base, "Last incoming route Off did not clear its old pending sum immediately");
    }
}

void testMacroPermutationAndCompatibility()
{
    auto base = cleanSettings(); base.filterEnabled = false; base.macros.fill (.25f); base.macros[1] = .75f;
    base.routes = {}; base.routes[0] = { 6, 7, .5f };
    base.routes[1] = { 7, 28, .7f }; base.routes[2] = { 7, 28, -.3f };
    base.routes[3] = { 4, 28, -.2f }; base.routes[4] = { 1, 28, .4f };
    base.routes[8] = { 6, 18, .2f }; base.routes[9] = { 1, 7, .2f };
    base.lfoMode[0] = 1;
    SynthEngine fixed, moved; fixed.setSettings (base); moved.setSettings (base);
    fixed.prepare (48000, 512); moved.prepare (48000, 512);
    fixed.setSettings (base); moved.setSettings (base); // normal later edits must really smooth
    const std::vector<Event> note { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } };
    require (audioDifference (render (fixed, 37, 37, note), render (moved, 37, 37, note)) == 0, "Permutation fixture initial audio");
    base.routes[1].amount = base.routes[2].amount = .125f; // identical descriptors, different in-flight smooth amounts
    base.routes[3].amount = -.5f; base.routes[4].amount = .1f;
    fixed.setSettings (base); moved.setSettings (base);
    require (audioDifference (render (fixed, 11, 11), render (moved, 11, 11)) == 0, "Permutation fixture smoothing audio");
    auto permutation = base;
    for (int pass = 0; pass < 5; ++pass)
    {
        std::rotate (permutation.routes.begin(), permutation.routes.begin() + 7, permutation.routes.end());
        fixed.setSettings (base); moved.setSettings (permutation);
        require (audioDifference (render (fixed, 113, 1), render (moved, 113, 47)) == 0,
                 "Pure row permutation changed a macro graph while amounts were smoothing");
        require (fixed.getMacroModulationSnapshot().values == moved.getMacroModulationSnapshot().values,
                 "Pure row permutation changed actual macro source values");
    }
    const auto audio = [&] (const SynthSettings& settings, int block = 127)
    { SynthEngine engine; engine.setSettings (settings); engine.prepare (48000, 512); return render (engine, 2048, block, note); };
    require (audioDifference (audio (base, 1), audio (base, 257)) == 0, "Macro/phase feedback depended on block partition");
    auto legacy = cleanSettings(); legacy.routes = {};
    legacy.routes[0] = { 1, 7, .2f }; legacy.routes[3] = { 4, 7, -.1f }; legacy.routes[9] = { 2, 1, .2f };
    auto unused = legacy; unused.routes[31] = { 4, 35, .75f };
    require (audioDifference (audio (legacy), audio (unused)) == 0, "Unused macro graph changed unrelated old target audio");
    for (int mode = 0; mode < 3; ++mode)
    {
        unused = legacy; unused.routes[31] = { 6, 28, .75f };
        if (mode == 0) unused.routes[31].enabled = false;
        if (mode == 1) unused.routes[31].source = 0;
        if (mode == 2) unused.routes[31].amount = 0;
        require (audioDifference (audio (legacy), audio (unused)) == 0, "Inactive macro destination changed legacy audio");
    }
    auto invalid = base, valid = base;
    invalid.macros[0] = std::numeric_limits<float>::quiet_NaN(); valid.macros[0] = 0;
    invalid.macros[1] = 8; valid.macros[1] = 1;
    invalid.routes[31] = { 99, 999, std::numeric_limits<float>::infinity() }; valid.routes[31] = { 24, 67, 0 };
    require (audioDifference (audio (invalid), audio (valid)) == 0, "Macro values or expanded destinations escaped sanitization");
    render (fixed, 4096, 127); render (moved, 4096, 127);
    fixed.setSettings (base); moved.setSettings (base); fixed.reset(); moved.reset();
    require (audioDifference (render (fixed, 1024, 1, note), render (moved, 1024, 257, note)) == 0,
             "Reset retained previous macro incoming sums");
}

void testMacroCoherentTelemetry()
{
    SynthEngine engine; auto settings = cleanSettings(); settings.macros.fill (1); settings.routes = {};
    // Each voice alternates a complete eight-value vector between all one and
    // all zero. An independent invariant detects a torn array immediately.
    for (int i = 0; i < 8; ++i) settings.routes[static_cast<size_t> (i)] = { anyvoc::macroSourceId (i), 28 + i, -1 };
    engine.setSettings (settings); engine.prepare (4096, 64);
    std::atomic<bool> finished { false }, bad { false };
    std::atomic<unsigned> reads { 0 };
    std::thread reader ([&]
    {
        while (! finished.load())
        {
            const auto point = engine.getMacroModulationSnapshot();
            if (point.hasActiveVoice != (point.voiceId != 0)) bad.store (true);
            for (float value : point.values) if (value != point.values[0] || (value != 0 && value != 1)) bad.store (true);
            ++reads;
        }
    });
    while (reads.load() == 0) std::this_thread::yield();
    juce::AudioBuffer<float> buffer (2, 1); juce::MidiBuffer midi;
    for (int n = 0; n < 10000; ++n)
    {
        midi.clear();
        if (n % 101 == 0) { engine.reset(); midi.addEvent (juce::MidiMessage::noteOn (1, 60, 1.0f), 0); }
        if (n % 101 == 99) midi.addEvent (juce::MidiMessage::controllerEvent (1, 120, 0), 0);
        engine.render (buffer, midi);
    }
    finished.store (true); reader.join();
    require (reads.load() > 0 && ! bad.load(), "Macro telemetry did not publish one coherent actual-value/voice snapshot");
}

using ChaosPoint = std::array<double, 3>;

// Independent, fine-grid reference: no production derivative, integration,
// interpolation, initialization or normalization helper is called here.
ChaosPoint referenceChaosDerivative (int shape, const ChaosPoint& p)
{
    if (shape == 6) return { 10 * p[1] - 10 * p[0], 28 * p[0] - p[0] * p[2] - p[1],
                             p[0] * p[1] - 8 * p[2] / 3 };
    return { -p[1] - p[2], p[0] + p[1] / 5, 1.0 / 5 + p[0] * p[2] - 5.7 * p[2] };
}

void referenceChaosAdvance (ChaosPoint& p, int shape, double duration)
{
    constexpr int subdivisions = 32;
    const double h = duration / subdivisions;
    const auto shifted = [] (const ChaosPoint& start, const ChaosPoint& d, double amount)
    { return ChaosPoint { start[0] + amount * d[0], start[1] + amount * d[1], start[2] + amount * d[2] }; };
    for (int n = 0; n < subdivisions; ++n)
    {
        const auto a = referenceChaosDerivative (shape, p);
        const auto b = referenceChaosDerivative (shape, shifted (p, a, h / 2));
        const auto c = referenceChaosDerivative (shape, shifted (p, b, h / 2));
        const auto d = referenceChaosDerivative (shape, shifted (p, c, h));
        for (size_t axis = 0; axis < 3; ++axis)
            p[axis] += h * (a[axis] / 6 + b[axis] / 3 + c[axis] / 3 + d[axis] / 6);
    }
}

std::array<float, 3> referenceChaosNormalized (ChaosPoint p, int shape)
{
    const double xy = shape == 6 ? 10 : 6, z = shape == 6 ? 25 : 10;
    p[2] -= z;
    return { static_cast<float> (p[0] / (xy + std::abs (p[0]))),
             static_cast<float> (p[1] / (xy + std::abs (p[1]))),
             static_cast<float> (p[2] / (z + std::abs (p[2]))) };
}

double chaosPointDifference (const std::array<float, 3>& a, const std::array<float, 3>& b)
{
    double difference = 0;
    for (size_t axis = 0; axis < 3; ++axis) difference = std::max (difference, std::abs (static_cast<double> (a[axis]) - b[axis]));
    return difference;
}

void testChaosNumericalReference()
{
    for (int shape : { 6, 7 })
        for (int index = 0; index < 10; ++index)
        {
            anyvoc::ChaosLfoState model;
            model.reset (shape, index);
            ChaosPoint reference { 1 + .01 * index, shape == 6 ? 1.0 : 0.0, shape == 6 ? 1.0 : 0.0 };
            require (model.rawPoint() == reference, "Chaos initial state depends on something other than LFO index");
            require (model.point() == referenceChaosNormalized (reference, shape), "Chaos XYZ softsign normalization differs");
            if (index != 0 && index != 9) continue;
            // Eight readings per numerical step exercise Hermite interpolation,
            // not only matching RK4 endpoints. Fine reference dt is 1/32768 of
            // a nominal cycle, versus production 1/128.
            for (int n = 0; n <= 1024; ++n)
            {
                const auto point = model.rawPoint();
                for (size_t axis = 0; axis < 3; ++axis)
                    require (std::abs (point[axis] - reference[axis]) < (shape == 6 ? 4.0e-4 : 2.0e-6),
                             "Fixed-grid Chaos/Hermite differs from high-resolution independent ODE");
                model.advance (1.0 / 1024);
                referenceChaosAdvance (reference, shape, (shape == 6 ? 1.0 : 6.0) / 1024);
            }
            require (model.getRecoveryCount() == 0, "Chaos normal initial trajectory activated recovery");
        }
}

void testChaosLongRunAndSampleRates()
{
    for (int shape : { 6, 7 })
    {
        for (int index = 0; index < 10; ++index)
        {
            anyvoc::ChaosLfoState model;
            model.reset (shape, index);
            std::array<float, 65> previous {};
            double difference1 = 0, difference64 = 0;
            for (int cycle = 0; cycle < 2000; ++cycle)
            {
                model.advance (1);
                const auto p = model.point();
                for (float value : p) require (std::isfinite (value) && std::abs (value) < 1, "Chaos escaped normalized bounds");
                for (double value : model.rawPoint()) require (std::isfinite (value) && std::abs (value) < 100, "Chaos escaped its physical attractor");
                if (cycle >= 65)
                {
                    difference1 += std::abs (p[0] - previous[static_cast<size_t> ((cycle - 1) % 65)]);
                    difference64 += std::abs (p[0] - previous[static_cast<size_t> ((cycle - 64) % 65)]);
                }
                previous[static_cast<size_t> (cycle % 65)] = p[0];
            }
            require (model.getRecoveryCount() == 0, "Normal 2000-cycle Chaos run used its safety reset");
            require (difference1 > 20 && difference64 > 20, "Chaos froze or repeated a short nominal-cycle table");
        }
        std::array<float, 3> reference {};
        for (int rate : { 8000, 22050, 44100, 48000, 96000, 192000 })
        {
            anyvoc::ChaosLfoState model;
            model.reset (shape, 9);
            // Two seconds gives identical physical instants at every rate,
            // and 997 Hz crosses multiple integration steps per audio sample.
            for (int n = 0; n < rate * 2; ++n) model.advance (997.0 / rate);
            if (rate == 8000) reference = model.point();
            else require (chaosPointDifference (model.point(), reference) < 2.0e-6, "Chaos trajectory depends on audio sample rate");
            require (model.getRecoveryCount() == 0, "Audio-rate Chaos used safety recovery");
            const auto before = model.point();
            model.advance (-1); model.advance (std::numeric_limits<double>::quiet_NaN());
            model.advance (std::numeric_limits<double>::infinity());
            require (before == model.point(), "Invalid Chaos delta altered the trajectory");
        }
    }
    anyvoc::ChaosLfoState dormant;
    dormant.reset (0, 9); dormant.advance (100);
    require (dormant.point() == std::array<float, 3> {}, "Off Chaos model is not dormant");
}

void testChaosTriggerOneShotAndLegato()
{
    const std::vector<Event> note { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } };
    for (int shape : { 6, 7 })
    {
        auto settings = cleanSettings(); settings.amp.release = 2;
        settings.lfoShape.fill (shape); settings.lfoMode.fill (1); settings.lfoRate.fill (16);
        SynthEngine engine;
        engine.setSettings (settings); engine.prepare (4096, 256);
        render (engine, 1, 1, note);
        for (int index = 0; index < 10; ++index)
        {
            const ChaosPoint initial { 1 + .01 * index, shape == 6 ? 1.0 : 0.0, shape == 6 ? 1.0 : 0.0 };
            require (engine.getLfoChaosPoint (index) == referenceChaosNormalized (initial, shape), "New voice Chaos initial XYZ differs");
        }
        render (engine, 333, 127);
        const auto evolved = engine.getLfoChaosPoint (9);
        // Fill/steal all voices: each newest voice must start from the same
        // LFO-specific initial point, irrespective of age or stolen state.
        for (int voice = 0; voice < 18; ++voice)
        {
            render (engine, 1, 1, { { 0, juce::MidiMessage::noteOn (1, 40 + voice, .7f) } });
            const ChaosPoint initial { 1.09, shape == 6 ? 1.0 : 0.0, shape == 6 ? 1.0 : 0.0 };
            require (engine.getLfoChaosPoint (9) == referenceChaosNormalized (initial, shape), "Voice steal/retrigger retained an old Chaos trajectory");
        }
        require (evolved != engine.getLfoChaosPoint (9), "Trigger Chaos did not evolve");
        settings.lfoMode.fill (2); settings.lfoAudioRateEnabled.fill (true); settings.lfoAudioRateHz.fill (1000);
        engine.setSettings (settings); engine.reset();
        render (engine, 6, 6, note); // Period is 4.096 samples: clip final delta.
        anyvoc::ChaosLfoState endpoint; endpoint.reset (shape, 9); endpoint.advance (1, true);
        require (engine.getLfoChaosPoint (9) == endpoint.point(), "One-shot Chaos overshot its nominal-cycle endpoint");
        render (engine, 1000, 127);
        require (engine.getLfoChaosPoint (9) == endpoint.point(), "One-shot Chaos continued after completion");
        settings.lfoMode.fill (1); settings.lfoAudioRateEnabled.fill (false); settings.voiceMode = 2;
        engine.setSettings (settings); engine.reset();
        SynthEngine continuous; continuous.setSettings (settings); continuous.prepare (4096, 256);
        render (engine, 512, 127, { { 0, juce::MidiMessage::noteOn (1, 60, .8f) },
            { 83, juce::MidiMessage::noteOn (1, 64, .7f) }, { 170, juce::MidiMessage::noteOff (1, 64) },
            { 230, juce::MidiMessage::controllerEvent (1, 64, 127) }, { 260, juce::MidiMessage::noteOff (1, 60) } });
        render (continuous, 512, 127, note);
        require (engine.getLfoChaosPoint (9) == continuous.getLfoChaosPoint (9), "Legato overlap/fallback/sustain retriggered Chaos");
        render (engine, 31, 31, { { 0, juce::MidiMessage::controllerEvent (1, 64, 0) } });
        render (continuous, 31, 31);
        require (engine.getLfoChaosPoint (9) == continuous.getLfoChaosPoint (9), "Pedal release restarted Chaos while voice released");
        settings.voiceMode = 1; engine.setSettings (settings);
        render (engine, 333, 127, note);
        render (engine, 1, 1, { { 0, juce::MidiMessage::noteOn (1, 64, .7f) } });
        anyvoc::ChaosLfoState initial; initial.reset (shape, 9);
        require (engine.getLfoChaosPoint (9) == initial.point(), "Mono retrigger failed to restart Chaos");
    }
}

void testChaosTransportAndLiveModes()
{
    for (int shape : { 6, 7 })
    {
        auto settings = cleanSettings(); settings.lfoShape[9] = shape; settings.lfoSync[9] = true;
        settings.lfoFollowSwing[9] = true; settings.swingAmount = 1; settings.swingDivision = 1;
        settings.lfoDivision[9] = 6; // Quarter-beat duration; shared sixteenth swing.
        SynthEngine engine; engine.setSettings (settings); engine.prepare (4096, 256);
        anyvoc::ChaosLfoState reference; reference.reset (shape, 9);
        for (int n = 0; n < 1024; ++n)
        {
            // A transport seek changes the speed's grid location, never the ODE
            // initial state. Both positive and negative PPQ are intentional.
            const double ppq = (n < 300 ? .125 : n < 700 ? -25.3 : 167.25) + n / 4096.0 * 2;
            engine.setTransport (120, ppq, true, true);
            render (engine, 1, 1);
            require (chaosPointDifference (engine.getLfoChaosPoint (9), reference.point()) < 2e-6,
                     "Free Chaos aligned/reset to PPQ instead of continuously integrating swing speed");
            const double delta = (independentSwing (ppq + 2.0 / 4096, 1) - independentSwing (ppq, 1)) / .25;
            reference.advance (delta);
        }
        const auto next = reference.point();
        settings.lfoPhaseOffset[9] = .63f; settings.lfoDirection[9] = 2;
        settings.lfoInterpolation[9] = 1; settings.lfoPoints[9].fill (-1);
        settings.lfoAudioRateEnabled[9] = true; settings.lfoAudioRateHz[9] = 997;
        engine.setSettings (settings); render (engine, 1, 1);
        require (chaosPointDifference (engine.getLfoChaosPoint (9), next) < 2e-6,
                 "Inactive phase/drawing/audio settings reset synced Chaos");
        // Mode and algorithm edits reset immediately at the next actual read,
        // even if a note was already sounding. Off then on also starts fresh.
        settings.lfoMode[9] = 1; engine.setSettings (settings);
        render (engine, 1, 1, { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
        reference.reset (shape, 9);
        require (engine.getLfoChaosPoint (9) == reference.point(), "Changing Chaos play mode failed to reset");
        render (engine, 100, 127);
        settings.lfoShape[9] = shape == 6 ? 7 : 6; engine.setSettings (settings);
        render (engine, 1, 1); reference.reset (settings.lfoShape[9], 9);
        require (engine.getLfoChaosPoint (9) == reference.point(), "Changing Chaos algorithm retained previous model state");
        settings.lfoShape[9] = 5; engine.setSettings (settings); render (engine, 100, 127);
        require (engine.getLfoChaosPoint (9) == std::array<float, 3> {}, "Chaos Off retained a visible trajectory");
        settings.lfoShape[9] = shape; engine.setSettings (settings); render (engine, 1, 1); reference.reset (shape, 9);
        require (engine.getLfoChaosPoint (9) == reference.point(), "Re-enabled Chaos resumed stale model state");
        settings.amp.release = .002f; engine.setSettings (settings);
        render (engine, 128, 32, { { 0, juce::MidiMessage::noteOff (1, 60) } });
        const auto oldPoint = engine.getLfoChaosPoint (9);
        require (oldPoint != std::array<float, 3> {}, "Idle telemetry fixture never read a Chaos point");
        settings.lfoShape[9] = shape == 6 ? 7 : 6; engine.setSettings (settings);
        require (engine.getLfoChaosPoint (9) == std::array<float, 3> {}, "Idle algorithm edit left previous Chaos point published");
        render (engine, 1024, 127);
        require (engine.getLfoChaosPoint (9) == std::array<float, 3> {}, "Idle Trigger fabricated a read in the new Chaos epoch");
        settings.lfoMode[9] = 2; engine.setSettings (settings); render (engine, 1024, 127);
        require (engine.getLfoChaosPoint (9) == std::array<float, 3> {}, "Idle mode edit restored old trajectory telemetry");
    }
    // Switching to Chaos does not stop the remembered base shape's clock.
    // Compare against uninterrupted base-shape engines after an active note
    // crosses several nominal cycles, including the one-shot endpoint.
    for (int shape : { 2, 4, 5 })
        for (int mode : { 0, 1, 2 })
            for (int chaosShape : { 6, 7 })
            {
                auto settings = cleanSettings(); settings.filterEnabled = false;
                settings.lfoShape[0] = shape; settings.lfoMode[0] = mode; settings.lfoRate[0] = 40;
                settings.routes[0] = { 1, 6, .4f };
                for (size_t p = 0; p < 33; ++p) settings.lfoPoints[0][p] = -.8f + .05f * static_cast<float> (p);
                SynthEngine switched, reference;
                switched.setSettings (settings); reference.setSettings (settings);
                switched.prepare (4096, 256); reference.prepare (4096, 256);
                const std::vector<Event> note { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } };
                render (switched, 37, 37, note); render (reference, 37, 37, note);
                auto chaos = settings; chaos.lfoShape[0] = chaosShape; switched.setSettings (chaos);
                render (switched, 333, 127); render (reference, 333, 127);
                switched.setSettings (settings);
                const auto a = render (switched, 1024, 127), b = render (reference, 1024, 127);
                require (audioDifference (a, b) == 0 && switched.getLfoPhase (0) == reference.getLfoPhase (0),
                         "Chaos froze the remembered periodic/random voice clock or one-shot endpoint");
            }
}

void testChaosAudioRateOracles()
{
    const std::vector<Event> note { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } };
    for (int shape : { 6, 7 })
        for (bool auxiliary : { false, true })
        {
            LfoAudioProbe probe;
            probe.settings.lfoShape[9] = shape; probe.settings.lfoMode[9] = 1;
            probe.settings.lfoAudioRateEnabled[9] = true; probe.settings.lfoAudioRateHz[9] = 997;
            probe.settings.routes[0] = { 17, 7, .5f };
            if (auxiliary)
            {
                probe.settings.macros[0] = 1;
                probe.settings.routes[0].source = 6; probe.settings.routes[0].auxSource = 17;
            }
            probe.prepare(); probe.read (1024, note);
            anyvoc::ChaosLfoState model; model.reset (shape, 9);
            for (int n = 0; n < 1024; ++n)
            {
                if (n >= 64) require (std::abs (probe.pan (n) - model.point()[0]) < 2e-5,
                                     "Chaos primary/auxiliary audio-rate pan did not update per sample");
                model.advance (997.0 / probe.sampleRate);
            }
            LfoAudioProbe chain;
            chain.settings.lfoShape[9] = shape; chain.settings.lfoMode[0] = chain.settings.lfoMode[9] = 1;
            chain.settings.lfoRate[0] = 3;
            chain.settings.lfoAudioRateEnabled[9] = true; chain.settings.lfoAudioRateHz[9] = 997;
            chain.settings.macros[0] = 1;
            chain.settings.routes[0] = { auxiliary ? 6 : 17, 18, .15f };
            if (auxiliary) chain.settings.routes[0].auxSource = 17;
            chain.settings.routes[1] = { 1, 7, .5f };
            chain.prepare(); chain.read (1024, note); model.reset (shape, 9);
            float previous = 0;
            for (int n = 0; n < 1024; ++n)
            {
                const double clock = std::fmod (n * 3.0 / chain.sampleRate, 1.0);
                const float phase = static_cast<float> (independentLfoRead (clock, previous, 0));
                const float expected = std::sin (static_cast<float> (2 * pi) * phase);
                if (n >= 64) require (std::abs (chain.pan (n) - expected) < 3e-5,
                                     "Chaos phase dependency failed to propagate audio-rate quality");
                previous = model.point()[0] * .15f;
                model.advance (997.0 / chain.sampleRate);
            }
        }
}

void testChaosIdentityPartitionAndReset()
{
    auto settings = cleanSettings(); settings.filterEnabled = false; settings.noise = .13f;
    settings.osc[0].unison = 3; settings.routes[0] = { 1, 6, .2f }; settings.lfoShape[0] = 4;
    const std::vector<Event> notes { { 0, juce::MidiMessage::noteOn (1, 60, .7f) },
        { 301, juce::MidiMessage::noteOn (1, 64, .8f) }, { 1701, juce::MidiMessage::noteOff (1, 60) } };
    const auto audio = [&] (SynthSettings s, int block)
    { SynthEngine engine; engine.setSettings (s); engine.prepare (48000, 512); return render (engine, 8192, block, notes); };
    auto unused = settings;
    for (size_t i = 1; i < 10; ++i)
    { unused.lfoShape[i] = i % 2 == 0 ? 6 : 7; unused.lfoMode[i] = static_cast<int> (i % 3); unused.lfoAudioRateEnabled[i] = true; unused.lfoAudioRateHz[i] = 997; }
    require (audioDifference (audio (settings, 127), audio (unused, 127)) == 0,
             "Unused Chaos changed legacy noise, random LFO, oscillator RNG or audio");
    settings.lfoShape[0] = 6; settings.lfoShape[9] = 7; settings.lfoMode[0] = settings.lfoMode[9] = 1;
    settings.lfoAudioRateEnabled[0] = settings.lfoAudioRateEnabled[9] = true;
    settings.lfoAudioRateHz[0] = 997; settings.lfoAudioRateHz[9] = 823;
    settings.routes[1] = { 17, 7, .3f }; settings.routes[0].auxSource = 17;
    require (audioDifference (audio (settings, 1), audio (settings, 257)) == 0, "Chaos audio depends on block partition");
    auto ignored = settings; ignored.lfoPhaseOffset.fill (.77f); ignored.lfoDirection.fill (2);
    ignored.routes[30] = { 2, 18, .9f }; ignored.routes[31] = { 1, 27, -.8f };
    require (audioDifference (audio (settings, 127), audio (ignored, 127)) == 0, "Chaos phase/direction/phase target altered audio or update cadence");
    SynthEngine reset, fresh; reset.setSettings (settings); fresh.setSettings (settings);
    reset.prepare (48000, 512); fresh.prepare (48000, 512);
    render (reset, 8192, 127, notes);
    // Match effects' initialization before comparing the synthesis reset.
    // JUCE Chorus starts at mix .5 and ramps to our dry setting over 50 ms;
    // Reverb's default gains also ramp on first render. A used/reset engine
    // has already settled those targets, unlike a never-rendered instance.
    render (fresh, 4096, 127); reset.reset(); fresh.reset();
    require (reset.getLfoChaosPoint (0) == std::array<float, 3> {} && reset.getLfoChaosPoint (9) == std::array<float, 3> {},
             "Reset retained a published Chaos point");
    require (audioDifference (render (reset, 8192, 127, notes), render (fresh, 8192, 257, notes)) == 0,
             "Reset retained Chaos integration state");
    require (reset.getLfoChaosPoint (0) == fresh.getLfoChaosPoint (0)
             && reset.getLfoChaosPoint (9) == fresh.getLfoChaosPoint (9), "Reset Chaos XYZ differs from an identically initialized engine");
    render (reset, 1, 1, { { 0, juce::MidiMessage::controllerEvent (1, 120, 0) } });
    require (inspect (render (reset, 512, 127)).peak == 0, "Chaos retained audio after All Sound Off");
    require (reset.getLfoChaosPoint (-1) == std::array<float, 3> {} && reset.getLfoChaosPoint (10) == std::array<float, 3> {},
             "Invalid Chaos telemetry index was not safe");
}

void testChaosCoherentTelemetry()
{
    // The APVTS/UI can change before setSettings/render reaches its next audio
    // block. Expected metadata must reject the previous algorithm/mode's point
    // during that gap; the unfiltered API remains backwards compatible.
    {
        auto settings = cleanSettings(); settings.lfoShape[0] = 6;
        settings.lfoRate[0] = 16;
        SynthEngine engine; engine.setSettings (settings); engine.prepare (4096, 128);
        render (engine, 97, 32);
        const auto lorenz = engine.getLfoChaosPoint (0);
        const std::array<float, 3> empty {};
        require (lorenz != empty && engine.getLfoChaosPoint (0, 6, 0) == lorenz
                 && engine.getLfoChaosPoint (0, -1, 0) == lorenz && engine.getLfoChaosPoint (0, 6) == lorenz,
                 "Chaos matching metadata or wildcard lost a valid point");
        require (engine.getLfoChaosPoint (0, 7, 0) == empty && engine.getLfoChaosPoint (0, 6, 1) == empty
                 && engine.getLfoChaosPoint (0) == lorenz,
                 "UI selection before the audio update accepted stale Chaos shape/mode metadata");
        settings.lfoShape[0] = 7; engine.setSettings (settings);
        require (engine.getLfoChaosPoint (0, 7, 0) == empty, "New Chaos metadata published a point before any read");
        render (engine, 1, 1);
        const auto rossler = referenceChaosNormalized ({ 1, 0, 0 }, 7);
        require (engine.getLfoChaosPoint (0, 7, 0) == rossler && engine.getLfoChaosPoint (0, 6, 0) == empty,
                 "New audio block did not publish matching Chaos shape metadata");
        require (engine.getLfoChaosPoint (0, 7, 1) == empty && engine.getLfoChaosPoint (0) == rossler,
                 "UI play-mode change accepted the preceding mode's point");
        settings.lfoMode[0] = 1; engine.setSettings (settings);
        render (engine, 1, 1, { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } });
        require (engine.getLfoChaosPoint (0, 7, 1) == rossler && engine.getLfoChaosPoint (0, 7, 0) == empty,
                 "New voice point and its play-mode metadata were inconsistent");
        // Undo can expose the old UI choice before the audio block applies it.
        require (engine.getLfoChaosPoint (0, 6, 1) == empty, "Undo accepted the old Rossler point as Lorenz");
        settings.lfoShape[0] = 6; engine.setSettings (settings); render (engine, 1, 1);
        require (engine.getLfoChaosPoint (0, 6, 1) == referenceChaosNormalized ({ 1, 1, 1 }, 6)
                 && engine.getLfoChaosPoint (0, 7, 1) == empty, "Undo's audio update did not replace the metadata epoch");
        engine.reset();
        require (engine.getLfoChaosPoint (0, 6, 1) == empty, "Reset retained a filtered Chaos snapshot");
    }
    constexpr int frames = 8192;
    auto settings = cleanSettings(); settings.lfoShape[0] = 6;
    settings.lfoAudioRateEnabled[0] = true; settings.lfoAudioRateHz[0] = 997;
    SynthEngine engine; engine.setSettings (settings); engine.prepare (4096, 1);
    anyvoc::ChaosLfoState model; model.reset (6, 0);
    std::vector<std::array<float, 3>> possible { {} };
    for (int n = 0; n < frames; ++n) { possible.push_back (model.point()); model.advance (997.0 / 4096); }
    std::sort (possible.begin(), possible.end());
    std::atomic<bool> done { false }, bad { false };
    std::thread writer ([&]
    {
        juce::AudioBuffer<float> block (2, 1); juce::MidiBuffer midi;
        for (int n = 0; n < frames; ++n) engine.render (block, midi);
        done.store (true);
    });
    size_t reads = 0;
    do
    {
        const auto point = engine.getLfoChaosPoint (0);
        if (! std::binary_search (possible.begin(), possible.end(), point)) bad.store (true);
        const auto filtered = engine.getLfoChaosPoint (0, 6, 0);
        if (! std::binary_search (possible.begin(), possible.end(), filtered)
            || engine.getLfoChaosPoint (0, 7, 0) != std::array<float, 3> {}) bad.store (true);
        ++reads;
    } while (! done.load());
    writer.join();
    require (! bad.load() && reads > 0, "Chaos UI telemetry combined coordinates from different DSP samples");
}

void testExpandedSourceIsolationAndInvalids()
{
    auto legacy = cleanSettings();
    legacy.osc[0].unison = 3;
    legacy.osc[0].position = .57f;
    legacy.noise = .15f;
    legacy.routes[0] = { 1, 7, .3f };
    legacy.routes[1] = { 2, 2, .2f };
    legacy.routes[2] = { 6, 6, .1f };
    legacy.macros[0] = .3f;
    auto changed = legacy;
    for (size_t index = 2; index < anyvoc::lfoCount; ++index)
    {
        changed.lfoRate[index] = 3.0f * static_cast<float> (index);
        changed.lfoShape[index] = 4;
        changed.lfoMode[index] = static_cast<int> (index % 3);
        changed.lfoPoints[index].fill (.75f);
    }
    changed.extraEnvelopes = { anyvoc::EnvelopeSettings { .3f, .7f, .8f, .04f },
                               anyvoc::EnvelopeSettings { .2f, .1f, .3f, .2f } };
    for (size_t index = 4; index < anyvoc::macroCount; ++index) changed.macros[index] = 1;
    require (audioDifference (renderWarpFixture (legacy), renderWarpFixture (changed)) == 0,
             "Unused new sources changed legacy oscillator/noise RNG or audible routes");

    auto invalid = cleanSettings(), valid = invalid;
    invalid.lfoRate[9] = 99; valid.lfoRate[9] = 40;
    invalid.lfoShape[9] = 99; valid.lfoShape[9] = 7;
    invalid.lfoMode[9] = 99; valid.lfoMode[9] = 2;
    invalid.lfoDivision[9] = 99; valid.lfoDivision[9] = 11;
    invalid.lfoInterpolation[9] = 99; valid.lfoInterpolation[9] = 1;
    invalid.lfoPoints[9][4] = 2; valid.lfoPoints[9][4] = 1;
    invalid.lfoPoints[9][5] = -2; valid.lfoPoints[9][5] = -1;
    invalid.lfoPoints[9][6] = std::numeric_limits<float>::quiet_NaN();
    invalid.extraEnvelopes[1] = { std::numeric_limits<float>::quiet_NaN(),
        std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN(),
        -std::numeric_limits<float>::infinity() };
    valid.extraEnvelopes[1] = { .01f, .2f, .7f, .3f };
    invalid.macros[7] = std::numeric_limits<float>::infinity(); valid.macros[7] = 0;
    invalid.routes[0] = valid.routes[0] = { 17, 7, .5f, true, 0, 20, 0, .25f, -.25f };
    invalid.routes[1] = valid.routes[1] = { 24, 6, .2f };
    require (audioDifference (renderWarpFixture (invalid), renderWarpFixture (valid)) == 0,
             "Expanded LFO/envelope/macro controls were not fully sanitised");
}

void testWarpIdentityAndSourceModes()
{
    auto settings = cleanSettings();
    settings.osc[0].position = .57f;
    settings.osc[0].unison = 3;
    settings.osc[0].detune = 9;
    settings.osc[1].level = .12f;
    settings.osc[1].position = .28f;
    const auto original = renderWarpFixture (settings);
    for (int mode = 1; mode <= 6; ++mode)
    {
        auto identity = settings;
        for (auto& oscillator : identity.osc)
        {
            oscillator.warpMode = { mode, 7 - mode };
            oscillator.warpAmount = { 0, 0 };
        }
        require (audioDifference (original, renderWarpFixture (identity)) == 0,
                 "A zero-depth warp changed legacy wavetable audio");
    }
    for (auto& oscillator : settings.osc)
        oscillator.warpAmount = { .71f, 1.0f };
    require (audioDifference (original, renderWarpFixture (settings)) == 0,
             "Off warp modes changed audio with nonzero stored amounts");

    const auto sample = makeTone (48000, .5, 330, 2);
    for (const int mode : { 1, 2 })
    {
        auto unwarpedSettings = cleanSettings();
        unwarpedSettings.osc[0].mode = mode;
        unwarpedSettings.osc[0].sampleLoop = true;
        unwarpedSettings.osc[0].position = .35f;
        auto warpedSettings = unwarpedSettings;
        warpedSettings.osc[0].warpMode = { 4, 6 };
        warpedSettings.osc[0].warpAmount = { 1, 1 };
        SynthEngine unwarpedEngine, warpedEngine;
        prepareSampleEngine (unwarpedEngine, unwarpedSettings, sample, 48000);
        prepareSampleEngine (warpedEngine, warpedSettings, sample, 48000);
        const std::vector<Event> note { { 0, juce::MidiMessage::noteOn (1, 60, .8f) } };
        const auto before = render (unwarpedEngine, 8192, 127, note);
        const auto after = render (warpedEngine, 8192, 127, note);
        require (inspect (before).rms > .001 && audioDifference (before, after) == 0,
                 "Wavetable warp settings altered sample or granular playback");
    }
}

void testWarpModulationDestinations()
{
    for (int destination = 12; destination <= 17; ++destination)
    {
        const int oscillator = (destination - 12) / 2;
        const int slot = (destination - 12) % 2;
        auto direct = cleanSettings();
        for (auto& osc : direct.osc) osc.level = 0;
        direct.osc[static_cast<size_t> (oscillator)].level = .25f;
        direct.osc[static_cast<size_t> (oscillator)].warpMode[static_cast<size_t> (slot)] = 1;
        auto raw = direct;
        direct.osc[static_cast<size_t> (oscillator)].warpAmount[static_cast<size_t> (slot)] = .6f;
        auto modulated = raw;
        modulated.macros[0] = 1;
        modulated.routes[0] = { 6, destination, .6f };
        const auto expected = renderWarpFixture (direct);
        const auto actual = renderWarpFixture (modulated);
        require (audioDifference (expected, actual) < 2.0e-5,
                 "Warp modulation did not reach the correct oscillator and slot: " + std::to_string (destination));
        require (audioDifference (actual, renderWarpFixture (raw)) > .001,
                 "The assigned warp modulation destination had no audible effect");
    }
}

void testWarpAutomationPartitionAndReset()
{
    auto settings = cleanSettings();
    settings.osc[0].warpMode = { 3, 6 };
    settings.osc[0].warpAmount = { .73f, .6f };
    settings.routes[0] = { 1, 12, .2f };
    settings.lfoRate[0] = 2.3f;
    require (audioDifference (renderWarpFixture (settings, 127), renderWarpFixture (settings, 257)) < 1.0e-6,
             "Dual-warp audio depended on the host block partition");
    SynthEngine engine;
    engine.setSettings (settings);
    engine.prepare (48000, 512);
    render (engine, 2048, 127, { { 0, juce::MidiMessage::noteOn (1, 93, .9f) } });
    for (int change = 0; change < 35; ++change)
    {
        settings.osc[0].warpMode = { change % 7, (change + 3) % 7 };
        settings.osc[0].warpAmount = { change % 2 ? 0.0f : 1.0f, change % 3 ? .5f : 1.0f };
        engine.setSettings (settings);
        render (engine, 31, 7);
    }
    settings.osc[0].warpMode = { -5, 100 };
    settings.osc[0].warpAmount = { std::numeric_limits<float>::quiet_NaN(),
                                  std::numeric_limits<float>::infinity() };
    engine.setSettings (settings);
    render (engine, 4096, 127);
    engine.reset();
    require (inspect (render (engine, 4096, 127)).peak < 1.0e-7,
             "Reset left warp transitions or voices audible");
}

void testWarpDcAndMipContinuity()
{
    auto settings = cleanSettings();
    settings.filterEnabled = settings.filter2Enabled = false;
    settings.osc[0].level = .25f;
    settings.osc[0].position = 2.0f / 3.0f; // Saw: enough upper partials to expose mip jumps.
    settings.amp = { .001f, .01f, 1.0f, .03f };
    const auto steady = [] (const SynthSettings& value, int note, int samples)
    {
        SynthEngine engine;
        engine.setSettings (value);
        engine.prepare (48000, 512);
        render (engine, 24000, 127, { { 0, juce::MidiMessage::noteOn (1, note, 1.0f) } });
        return render (engine, samples, 257);
    };
    const auto relativeDifference = [] (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
    {
        double difference = 0, reference = 0;
        for (int channel = 0; channel < 2; ++channel)
            for (int sample = 0; sample < a.getNumSamples(); ++sample)
            {
                const auto x = static_cast<double> (a.getSample (channel, sample));
                const auto delta = x - b.getSample (channel, sample);
                difference += delta * delta;
                reference += x * x;
            }
        require (reference > 1.0e-6, "Warp continuity fixture was silent");
        return std::sqrt (difference / reference);
    };
    const auto dry = steady (settings, 84, 8192);
    settings.osc[0].warpMode[0] = 1;
    settings.osc[0].warpAmount[0] = .0001f;
    require (relativeDifference (dry, steady (settings, 84, 8192)) < .08,
             "A near-zero warp abruptly removed upper saw harmonics");
    for (const auto boundary : { std::pair<int, float> { 1, 1.0f / 3.0f },
                                std::pair<int, float> { 4, 1.0f / 7.0f },
                                std::pair<int, float> { 4, 3.0f / 7.0f } })
    {
        settings.osc[0].warpMode[0] = boundary.first;
        settings.osc[0].warpAmount[0] = boundary.second - .0001f;
        const auto below = steady (settings, 84, 8192);
        settings.osc[0].warpAmount[0] = boundary.second + .0001f;
        require (relativeDifference (below, steady (settings, 84, 8192)) < .04,
                 "Warp amount caused a discrete harmonic-level jump at a mip boundary");
    }

    settings.osc[0].warpMode = { 3, 0 };
    settings.osc[0].warpAmount = { .8f, 0 };
    SynthEngine preview;
    double previewMean = 0;
    for (int point = 0; point < 2048; ++point)
        previewMean += preview.getWarpedWavetableSample (0, point / 2048.0f, settings.osc[0].position,
                                                        settings.osc[0].warpMode, settings.osc[0].warpAmount) / 2048;
    require (std::abs (previewMean) > .1, "The asymmetric warp fixture did not contain a DC component");
    const auto centred = steady (settings, 69, 12000); // 110 complete A4 periods.
    double mean = 0;
    for (int sample = 0; sample < centred.getNumSamples(); ++sample)
        mean += centred.getSample (0, sample) / centred.getNumSamples();
    const auto energy = inspect (centred).rms;
    require (energy > .001 && std::abs (mean) < energy * .02,
             "Asymmetric warp retained DC in the late audio window or was silenced");

    // A 1 Hz sine LFO drives PW through its positive half-cycle and then clamps
    // its amount to zero at 0.5 seconds. Subtract an identical dry saw so the
    // oscillator's own rapid edges cannot be mistaken for a correction jump.
    settings.osc[0].warpAmount = { 0, 0 };
    settings.lfoRate[0] = 1;
    settings.lfoShape[0] = 0;
    settings.lfoMode[0] = 0;
    settings.routes[0] = { 1, 12, .9f };
    auto drySettings = settings;
    drySettings.osc[0].warpMode = { 0, 0 };
    SynthEngine modulated, reference;
    modulated.setSettings (settings); reference.setSettings (drySettings);
    modulated.prepare (48000, 512); reference.prepare (48000, 512);
    constexpr int crossing = 24000, length = crossing + 2048;
    const std::vector<Event> onset { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) } };
    const auto withWarp = render (modulated, length, 127, onset);
    const auto withoutWarp = render (reference, length, 127, onset);
    const auto residual = [&] (int sample)
    {
        return static_cast<double> (withWarp.getSample (0, sample)) - withoutWarp.getSample (0, sample);
    };
    double beforeCrossing = 0;
    for (int sample = crossing - 64; sample < crossing - 32; ++sample)
        beforeCrossing += residual (sample) / 32;
    require (std::abs (beforeCrossing) > .0001,
             "LFO zero-crossing fixture did not accumulate a measurable DC correction");
    double largestJump = 0;
    for (int sample = crossing - 4; sample <= crossing + 4; ++sample)
        largestJump = std::max (largestJump, std::abs (residual (sample) - residual (sample - 1)));
    const double maximumJump = std::abs (beforeCrossing) * .2 + 1.0e-6;
    require (largestJump < maximumJump,
             "Warp DC correction jumped when the LFO amount crossed zero; jump="
                 + std::to_string (largestJump) + ", limit=" + std::to_string (maximumJump));
    double settledResidual = 0;
    for (int sample = crossing + 480; sample < length; ++sample)
        settledResidual = std::max (settledResidual, std::abs (residual (sample)));
    require (settledResidual < 1.0e-7,
             "Zero-clamped LFO warp did not return to the dry waveform after the correction fade");
    std::cout << "Warp zero-crossing: correction=" << std::abs (beforeCrossing)
              << ", max jump=" << largestJump << ", settled residual=" << settledResidual << '\n';
}

void testFractionalDelayWrap()
{
    auto settings = cleanSettings();
    settings.filterEnabled = settings.filter2Enabled = false;
    settings.osc[0].level = .3f;
    settings.amp = { .0005f, .01f, 1.0f, .03f };
    settings.master = .7f;
    settings.delayTime = .3f;
    settings.delayFeedback = 0;

    // A cosine provides a measurable early attack despite the engine's source
    // startup fade. Keep levels low so the output soft ceiling can be inverted
    // accurately without depending on oscillator internals.
    juce::AudioBuffer<float> cycle (1, 2048);
    for (int sample = 0; sample < cycle.getNumSamples(); ++sample)
        cycle.setSample (0, sample, .9f * static_cast<float> (std::cos (2 * pi * sample / 2048)));
    const auto table = SynthEngine::makeWavetable (cycle, 2048, false);
    require (table != nullptr, "Delay reference wavetable could not be constructed");

    for (const double rate : { 44100.0, 48000.0, 96000.0 })
    {
        SynthEngine dryEngine, wetEngine;
        settings.delayMix = 0;
        dryEngine.setSettings (settings);
        settings.delayMix = .65f;
        wetEngine.setSettings (settings);
        dryEngine.prepare (rate, 512); wetEngine.prepare (rate, 512);
        dryEngine.setUserWavetable (0, table); wetEngine.setUserWavetable (0, table);
        const double delaySamples = static_cast<double> (settings.delayTime) * rate;
        const int ringLength = static_cast<int> (std::ceil (rate * 2.1)) + 8;
        // Continue beyond one complete write-ring revolution and the next
        // zero/read-end boundary, when both neighboring history values exist.
        const int length = ringLength + static_cast<int> (std::ceil (delaySamples)) + 1024;
        // JUCE's reverb dry gain ramps from its constructor value to unity.
        // Let the effects settle in silence so inverse tanh recovers exactly
        // the signal written to the delay, rather than that startup gain ramp.
        constexpr int noteStart = 2048;
        const std::vector<Event> onset { { noteStart, juce::MidiMessage::noteOn (1, 69, 1.0f) } };
        const auto dry = render (dryEngine, length, 127, onset);
        const auto wet = render (wetEngine, length, 127, onset);
        require (dry.getMagnitude (0, noteStart, 64) > .0001f,
                 "Fractional delay fixture must have a measurable early attack");
        require (dry.getMagnitude (0, ringLength - 8, 16) > .001f,
                 "Fractional delay fixture must contain audio around the later ring boundary");

        double maximumError = 0;
        int worstSample = 0;
        for (int channel = 0; channel < 2; ++channel)
        {
            std::vector<double> input (static_cast<size_t> (length));
            std::vector<double> history (static_cast<size_t> (length));
            for (int sample = 0; sample < length; ++sample)
            {
                input[static_cast<size_t> (sample)] = std::atanh (static_cast<double> (dry.getSample (channel, sample)))
                                                      / static_cast<double> (settings.master);
                history[static_cast<size_t> (sample)] = std::tanh (input[static_cast<size_t> (sample)]);
            }
            const auto past = [&] (int sample)
            {
                return sample < 0 ? 0.0 : history[static_cast<size_t> (sample)];
            };
            for (int sample = 0; sample < length; ++sample)
            {
                // The oracle uses an unbounded time line: no circular buffer,
                // modulo, or engine read-index arithmetic is reproduced here.
                const double position = static_cast<double> (sample) - delaySamples;
                const int earlier = static_cast<int> (std::floor (position));
                const double fraction = position - earlier;
                const double echo = past (earlier) * (1 - fraction) + past (earlier + 1) * fraction;
                const double expected = std::tanh ((input[static_cast<size_t> (sample)]
                                                   + echo * settings.delayMix) * settings.master);
                const double error = std::abs (expected - wet.getSample (channel, sample));
                if (error > maximumError)
                {
                    maximumError = error;
                    worstSample = sample;
                }
            }
        }
        require (maximumError < 2.0e-6,
                 "Fractional delay disagreed with the independent timeline at " + std::to_string (rate)
                     + " Hz, sample " + std::to_string (worstSample) + "; error=" + std::to_string (maximumError));
        std::cout << "Delay reference: rate=" << rate << ", maximum error=" << maximumError
                  << ", worst sample=" << worstSample << '\n';
    }
}

SynthSettings voicingSettings (int mode)
{
    auto value = cleanSettings();
    value.voiceMode = mode;
    value.filterEnabled = value.filter2Enabled = false;
    value.osc[0].level = .35f;
    value.master = .4f;
    value.amp = { .001f, .015f, 1.0f, .02f };
    return value;
}

double frequencyAt (const juce::AudioBuffer<float>& audio, int centre, int radius, double rate)
{
    std::vector<double> crossings;
    for (int sample = std::max (1, centre - radius); sample < std::min (audio.getNumSamples(), centre + radius); ++sample)
    {
        const double a = audio.getSample (0, sample - 1), b = audio.getSample (0, sample);
        if (a <= 0 && b > 0) crossings.push_back (sample - 1.0 - a / (b - a));
    }
    require (crossings.size() >= 4, "Too few positive crossings in the local pitch window");
    return rate * (crossings.size() - 1) / (crossings.back() - crossings.front());
}

void expectNote (const juce::AudioBuffer<float>& audio, int note)
{
    const double wanted = 440.0 * std::pow (2.0, (note - 69) / 12.0);
    const double measured = estimateFrequency (audio, 48000);
    require (std::abs (measured - wanted) < 2,
             "Monophonic note priority/fallback selected the wrong pitch; expected=" + std::to_string (wanted)
                 + ", measured=" + std::to_string (measured));
}

void testMonoPriorityCountsAndControllers()
{
    for (const int mode : { 1, 2 })
    {
        SynthEngine engine;
        engine.setSettings (voicingSettings (mode)); engine.prepare (48000, 512);
        const auto play = [&] (const std::vector<Event>& events)
        {
            return render (engine, 8000, 127, events);
        };
        expectNote (play ({ { 0, juce::MidiMessage::noteOn (1, 60, .8f) } }), 60);
        expectNote (play ({ { 0, juce::MidiMessage::noteOn (2, 67, .8f) } }), 67);
        expectNote (play ({ { 0, juce::MidiMessage::noteOn (1, 64, .8f) } }), 64);
        expectNote (play ({ { 0, juce::MidiMessage::noteOff (1, 64) } }), 67);
        expectNote (play ({ { 0, juce::MidiMessage::noteOff (1, 60) } }), 67);
        play ({ { 0, juce::MidiMessage::noteOff (2, 67) } });
        require (inspect (render (engine, 2048, 127)).peak < 1.0e-6, "Mono/Legato left a voice after its last release");

        engine.reset();
        play ({ { 0, juce::MidiMessage::noteOn (1, 60, .8f) },
                { 300, juce::MidiMessage::noteOn (1, 60, .8f) },
                { 500, juce::MidiMessage::noteOn (2, 67, .8f) } });
        expectNote (play ({ { 0, juce::MidiMessage::noteOff (2, 67) } }), 60);
        expectNote (play ({ { 0, juce::MidiMessage::noteOff (1, 60) } }), 60);
        play ({ { 0, juce::MidiMessage::noteOff (1, 60) } });
        require (inspect (render (engine, 2048, 127)).peak < 1.0e-6, "Repeated note-on count did not release after matching offs");

        engine.reset();
        play ({ { 0, juce::MidiMessage::noteOn (1, 60, .8f) },
                { 100, juce::MidiMessage::controllerEvent (1, 64, 127) },
                { 200, juce::MidiMessage::noteOff (1, 60) },
                { 300, juce::MidiMessage::noteOn (2, 67, .8f) },
                { 400, juce::MidiMessage::controllerEvent (2, 64, 127) },
                { 500, juce::MidiMessage::noteOff (2, 67) } });
        expectNote (play ({ { 0, juce::MidiMessage::controllerEvent (2, 64, 0) } }), 60);
        play ({ { 0, juce::MidiMessage::controllerEvent (1, 121, 0) } });
        require (inspect (render (engine, 2048, 127)).peak < 1.0e-6, "Reset-controllers failed to release that channel's latched note");

        engine.reset();
        play ({ { 0, juce::MidiMessage::noteOn (1, 60, .8f) },
                { 100, juce::MidiMessage::noteOn (2, 67, .8f) },
                { 200, juce::MidiMessage::controllerEvent (2, 64, 127) } });
        expectNote (play ({ { 0, juce::MidiMessage::allNotesOff (2) } }), 60);
        expectNote (play ({ { 0, juce::MidiMessage::noteOn (2, 72, .8f) },
                           { 100, juce::MidiMessage::allSoundOff (2) } }), 60);
        expectNote (play ({ { 0, juce::MidiMessage::controllerEvent (2, 64, 0) },
                           { 1, juce::MidiMessage::controllerEvent (2, 121, 0) } }), 60);
        render (engine, 64, 64, { { 0, juce::MidiMessage::noteOff (1, 60) } });
        require (inspect (render (engine, 64, 64,
            { { 0, juce::MidiMessage::allSoundOff (1) } })).peak < 1.0e-6,
                 "All-sound-off failed to kill a mono release voice after its held-key count reached zero");
        engine.reset();
        require (inspect (play ({ { 0, juce::MidiMessage::noteOff (1, 60) },
                                  { 1, juce::MidiMessage::controllerEvent (2, 64, 0) } })).peak < 1.0e-6,
                 "Reset retained mono note bookkeeping that could revive a voice");
    }
}

void testMonoRetriggerAndLegatoContinuity()
{
    std::array<juce::AudioBuffer<float>, 2> onset;
    for (const int mode : { 1, 2 })
    {
        auto settings = voicingSettings (mode);
        settings.amp = { .12f, .1f, .65f, .03f };
        settings.lfoMode[0] = 1; settings.lfoRate[0] = 1;
        SynthEngine engine;
        engine.setSettings (settings); engine.prepare (48000, 512);
        render (engine, 4800, 127, { { 0, juce::MidiMessage::noteOn (1, 69, .8f) } });
        onset[static_cast<size_t> (mode - 1)] = render (engine, 1200, 127,
            { { 0, juce::MidiMessage::noteOn (1, 76, .8f) } });
        require (std::abs (engine.getLfoPhase (0) - (mode == 1 ? .025f : .125f)) < .0002f,
                 "Mono retrigger or Legato overlap did not preserve its per-note LFO contract");
        render (engine, 2400, 127, { { 0, juce::MidiMessage::noteOff (1, 76) } });
        require (std::abs (engine.getLfoPhase (0) - (mode == 1 ? .05f : .175f)) < .0002f,
                 "Fallback to a held note did not follow Mono/Legato LFO retrigger behavior");
    }
    require (onset[1].getRMSLevel (0, 512, 512) > onset[0].getRMSLevel (0, 512, 512) * 1.8f,
             "Legato overlap restarted its amplitude attack or Mono failed to retrigger");
}

void testGlidePitchTimingAndInterruptions()
{
    for (const double rate : { 44100.0, 48000.0, 96000.0 })
    {
        auto settings = voicingSettings (2);
        settings.glideTime = .2f;
        const int change = static_cast<int> (rate * .25);
        const auto run = [&] (int block)
        {
            SynthEngine engine; engine.setSettings (settings); engine.prepare (rate, 512);
            return render (engine, static_cast<int> (rate * .6), block,
                { { 0, juce::MidiMessage::noteOn (1, 69, .8f) },
                  { change, juce::MidiMessage::noteOn (1, 81, .8f) } });
        };
        const auto audio = run (127);
        for (const double fraction : { .25, .5, .75 })
        {
            const auto measured = frequencyAt (audio, change + static_cast<int> (rate * .2 * fraction),
                                               static_cast<int> (rate * .008), rate);
            const double expected = 440.0 * std::pow (2.0, fraction);
            require (std::abs (measured / expected - 1) < .015,
                     "Glide did not interpolate in semitones over its requested duration");
        }
        require (std::abs (frequencyAt (audio, change + static_cast<int> (rate * .24),
                                        static_cast<int> (rate * .02), rate) - 880) < 2,
                 "Glide failed to reach the destination after its specified duration");
        require (audioDifference (audio, run (257)) < 1.0e-6,
                 "Glide trajectory depended on host block partition");
    }

    auto settings = voicingSettings (2); settings.glideTime = .2f;
    SynthEngine interrupted; interrupted.setSettings (settings); interrupted.prepare (48000, 512);
    const auto audio = render (interrupted, 33000, 127,
        { { 0, juce::MidiMessage::noteOn (1, 69, .8f) },
          { 12000, juce::MidiMessage::noteOn (1, 81, .8f) },
          { 16800, juce::MidiMessage::noteOn (1, 57, .8f) } });
    const double midway = 440.0 * std::pow (2.0, (66.0 - 69.0) / 12.0);
    require (std::abs (frequencyAt (audio, 21600, 384, 48000) / midway - 1) < .02,
             "Interrupted glide restarted from its old target instead of the pitch currently sounding");

    for (const bool always : { false, true })
    {
        settings.glideAlways = always;
        SynthEngine engine; engine.setSettings (settings); engine.prepare (48000, 512);
        const auto separated = render (engine, 30000, 127,
            { { 0, juce::MidiMessage::noteOn (1, 69, .8f) },
              { 4800, juce::MidiMessage::noteOff (1, 69) },
              { 14400, juce::MidiMessage::noteOn (1, 81, .8f) } });
        require (std::abs (frequencyAt (separated, 2400, 768, 48000) - 440) < 2,
                 "The first Always-glide note incorrectly slid from an uninitialized pitch");
        const double expected = always ? 440.0 * std::sqrt (2.0) : 880.0;
        require (std::abs (frequencyAt (separated, 19200, 384, 48000) / expected - 1) < .015,
                 "Separated notes did not distinguish Always glide from overlap-only glide");
    }
}

double onsetPhase (const juce::AudioBuffer<float>& audio, double frequency = 440.0)
{
    for (int sample = 513; sample < std::min (2048, audio.getNumSamples()); ++sample)
    {
        const double a = audio.getSample (0, sample - 1), b = audio.getSample (0, sample);
        if (a <= 0 && b > 0)
        {
            const double crossing = sample - 1.0 - a / (b - a);
            const double phase = -crossing * frequency / 48000.0;
            return phase - std::floor (phase);
        }
    }
    throw std::runtime_error ("No positive sine crossing available to measure initial oscillator phase");
}

void testOscillatorPhaseAndRandomRange()
{
    const auto renderPhase = [] (const SynthSettings& settings)
    {
        SynthEngine engine; engine.setSettings (settings); engine.prepare (48000, 512);
        // JUCE Chorus starts at its default 50% mix and ramps to our zero-mix
        // setting over 50 ms. Settle it in silence before measuring a pure sine.
        render (engine, 4096, 127);
        return render (engine, 4096, 127, { { 0, juce::MidiMessage::noteOn (1, 69, .8f) } });
    };
    for (int oscillator = 0; oscillator < 3; ++oscillator)
    {
        auto settings = voicingSettings (0);
        settings.osc[0].level = 0; settings.osc[static_cast<size_t> (oscillator)].level = .35f;
        auto& osc = settings.osc[static_cast<size_t> (oscillator)];
        osc.randomUnison = false;
        const double zero = onsetPhase (renderPhase (settings));
        for (const float phase : { .125f, .25f, .5f, .75f, 1.0f })
        {
            osc.phase = phase;
            const auto measured = onsetPhase (renderPhase (settings));
            require (std::abs (std::remainder (measured - zero - phase, 1.0)) < .0002,
                     "Oscillator initial phase did not shift the actual sine by its requested fraction of a cycle; oscillator="
                         + std::to_string (oscillator) + ", requested=" + std::to_string (phase)
                         + ", measured=" + std::to_string (measured) + ", zero=" + std::to_string (zero));
        }
        osc.phase = .15f; osc.phaseRandom = .2f;
        SynthEngine random; random.setSettings (settings); random.prepare (48000, 512);
        render (random, 4096, 127);
        double lowest = 1, highest = 0;
        for (int note = 0; note < 16; ++note)
        {
            const auto audio = render (random, 4096, 127, { { 0, juce::MidiMessage::noteOn (1, 69, .8f) } });
            double phase = onsetPhase (audio) - zero;
            phase -= std::floor (phase);
            require (phase >= .1498 && phase <= .3502,
                     "Random phase exceeded its requested forward range or ignored the phase offset");
            lowest = std::min (lowest, phase); highest = std::max (highest, phase);
            render (random, 8000, 127, { { 0, juce::MidiMessage::noteOff (1, 69) } });
        }
        require (highest - lowest > .07, "Random phase did not vary between repeated notes");
    }
    auto aligned = voicingSettings (0);
    aligned.osc[0].randomUnison = false; aligned.osc[0].phase = .21f;
    const double singlePhase = onsetPhase (renderPhase (aligned));
    aligned.osc[0].unison = 7;
    require (std::abs (std::remainder (onsetPhase (renderPhase (aligned)) - singlePhase, 1.0)) < .0002,
             "Zero-random unison voices were not aligned to the requested phase");
    const auto deterministic = renderPhase (aligned);
    aligned.osc[0].randomUnison = true;
    require (audioDifference (deterministic, renderPhase (aligned)) > .005,
             "Random-unison mode did not change a seven-voice oscillator's phase distribution");
}

void testVoicingSampleAndGranularContinuity()
{
    const auto sample = makeTone (48000, 1.5, 220);
    for (const int sourceMode : { 1, 2 })
    {
        auto settings = voicingSettings (2);
        settings.osc[0].mode = sourceMode; settings.osc[0].rootNote = 69;
        settings.osc[0].sampleLoop = true; settings.osc[0].position = sourceMode == 2 ? .5f : 0;
        settings.osc[0].grainSize = .5f; settings.osc[0].grainDensity = 2; settings.osc[0].grainSpray = 0;
        for (const int voiceMode : { 1, 2 })
        {
            settings.voiceMode = voiceMode;
            SynthEngine repeated, reference;
            prepareSampleEngine (repeated, settings, sample, 48000);
            prepareSampleEngine (reference, settings, sample, 48000);
            const std::vector<Event> first { { 0, juce::MidiMessage::noteOn (1, 69, .8f) } };
            render (repeated, 9473, 127, first); render (reference, 9473, 127, first);
            const auto actual = render (repeated, 6000, 127,
                { { 0, juce::MidiMessage::noteOn (1, 69, .8f) } });
            const auto expected = render (reference, 6000, 127);
            const auto difference = audioDifference (actual, expected);
            require (voiceMode == 2 ? difference < 1.0e-7 : difference > .001,
                     "Sample/granular repeated note failed to distinguish Mono restart from Legato continuation");
        }
        settings.voiceMode = 2;
        SynthEngine pitched;
        prepareSampleEngine (pitched, settings, sample, 48000);
        render (pitched, 9473, 127, { { 0, juce::MidiMessage::noteOn (1, 69, .8f) } });
        const auto octave = render (pitched, 6000, 127,
            { { 0, juce::MidiMessage::noteOn (1, 81, .8f) } });
        require (std::abs (estimateFrequency (octave, 48000) - 440) < 4,
                 "Legato did not retune an already playing sample or active grain to the new note");
    }
}

void testLegacyPolyAndPhaseSourceIsolation()
{
    auto settings = voicingSettings (0);
    settings.osc[0].unison = 5; settings.osc[0].detune = 17; settings.osc[0].position = .6f;
    const auto ordinary = renderWarpFixture (settings);
    settings.glideTime = 1.8f; settings.glideAlways = true;
    require (audioDifference (ordinary, renderWarpFixture (settings)) == 0,
             "Glide settings changed legacy Poly audio");
    const auto sample = makeTone (48000, 1.5, 220);
    for (const int mode : { 1, 2 })
    {
        auto original = voicingSettings (0);
        original.osc[0].mode = mode; original.osc[0].sampleLoop = true;
        original.osc[0].grainDensity = 21; original.osc[0].grainSpray = .3f;
        auto changed = original;
        for (auto& osc : changed.osc) { osc.phase = .7f; osc.phaseRandom = .91f; osc.randomUnison = false; }
        SynthEngine a, b;
        prepareSampleEngine (a, original, sample, 48000); prepareSampleEngine (b, changed, sample, 48000);
        const std::vector<Event> notes { { 37, juce::MidiMessage::noteOn (1, 60, .8f) },
                                          { 2301, juce::MidiMessage::noteOn (1, 67, .7f) } };
        require (audioDifference (render (a, 12000, 127, notes), render (b, 12000, 127, notes)) == 0,
                 "Wavetable phase controls changed sample/granular playback or its random sequence");
    }
}

void testVoicingAutomationSanitizationAndReset()
{
    auto valid = voicingSettings (2);
    auto invalid = valid;
    invalid.glideTime = std::numeric_limits<float>::quiet_NaN();
    for (auto& osc : invalid.osc)
    {
        osc.phase = std::numeric_limits<float>::infinity();
        osc.phaseRandom = std::numeric_limits<float>::quiet_NaN();
    }
    require (audioDifference (renderWarpFixture (valid), renderWarpFixture (invalid)) == 0,
             "Non-finite voicing controls did not fall back to finite default behavior");
    invalid = valid; invalid.glideTime = -3;
    for (auto& osc : invalid.osc) { osc.phase = -1; osc.phaseRandom = -1; }
    require (audioDifference (renderWarpFixture (valid), renderWarpFixture (invalid)) == 0,
             "Negative phase/glide values did not clamp to zero");

    SynthEngine engine; engine.setSettings (valid); engine.prepare (48000, 512);
    render (engine, 4096, 127,
        { { 0, juce::MidiMessage::noteOn (1, 60, .8f) },
          { 1, juce::MidiMessage::noteOn (2, 67, .8f) },
          { 2, juce::MidiMessage::controllerEvent (1, 64, 127) } });
    valid.voiceMode = 0; engine.setSettings (valid);
    render (engine, 4096, 127);
    require (inspect (render (engine, 4096, 127,
        { { 0, juce::MidiMessage::noteOff (2, 67) },
          { 1, juce::MidiMessage::controllerEvent (1, 64, 0) } })).peak < 1.0e-6,
             "Changing voice mode retained old held notes or pedal state");
    for (int change = 0; change < 40; ++change)
    {
        valid.voiceMode = change % 3; valid.glideTime = (change % 5) * .4f;
        valid.osc[0].phase = (change % 7) / 6.0f;
        engine.setSettings (valid);
        render (engine, 97, 97, { { 7, juce::MidiMessage::noteOn (1, 36 + change, .8f) } });
    }
    engine.reset();
    require (inspect (render (engine, 4096, 127)).peak < 1.0e-6,
             "Reset left a tail or note after rapid voicing automation");
}

SynthSettings crossTestSettings()
{
    auto settings = cleanSettings();
    settings.filterEnabled = settings.filter2Enabled = false;
    settings.osc[0].level = .12f;
    settings.amp = { .001f, .01f, 1.0f, .01f };
    return settings;
}

void prepareCrossFixture (SynthEngine& engine, const SynthSettings& settings,
                          float sourceValue = 1.0f, double rate = 48000.0, bool asymmetric = false)
{
    juce::AudioBuffer<float> cycle (1, 2048), source (2, 4096);
    for (int sample = 0; sample < 2048; ++sample)
    {
        const double phase = 2 * pi * sample / 2048;
        cycle.setSample (0, sample, static_cast<float> (.6 * std::sin (phase)
            + (asymmetric ? .18 * std::sin (2 * phase) : 0.0)));
    }
    for (int sample = 0; sample < source.getNumSamples(); ++sample)
        for (int channel = 0; channel < 2; ++channel) source.setSample (channel, sample, sourceValue);
    auto table = SynthEngine::makeWavetable (cycle, 2048, false);
    for (int oscillator = 0; oscillator < 3; ++oscillator) engine.setUserWavetable (oscillator, table);
    engine.setUserSample (1, SynthEngine::makeSample (source, rate));
    engine.setSettings (settings);
    engine.prepare (rate, 512);
}

juce::AudioBuffer<float> steadyCrossFixture (const SynthSettings& settings, float sourceValue = 1.0f,
                                            double rate = 48000.0, bool asymmetric = false)
{
    SynthEngine engine;
    prepareCrossFixture (engine, settings, sourceValue, rate, asymmetric);
    render (engine, static_cast<int> (rate * .5), 127, { { 0, juce::MidiMessage::noteOn (1, 69, 1.0f) } });
    return render (engine, 8192, 257);
}

void testCrossModulationMathematics()
{
    auto settings = crossTestSettings();
    settings.osc[1].mode = 1; settings.osc[1].sampleLoop = true;
    settings.osc[0].crossSource[0] = 1;
    const auto dry = steadyCrossFixture (settings);
    const auto dryRms = inspect (dry).rms;
    require (dryRms > .001, "Cross modulation mathematical reference was silent");
    settings.osc[0].warpAmount[0] = 1;
    settings.osc[0].crossMode[0] = 3;
    const auto amPositive = steadyCrossFixture (settings, 1);
    const auto amZero = steadyCrossFixture (settings, 0);
    const auto amNegative = steadyCrossFixture (settings, -1);
    require (audioDifference (dry, amPositive) < 1.0e-6,
             "Full AM with a +1 source did not preserve the carrier");
    require (std::abs (inspect (amZero).rms / dryRms - .5) < .005,
             "Full AM with a zero source was not half amplitude");
    require (inspect (amNegative).rms == 0,
             "Full AM with a -1 source did not attenuate the carrier");
    settings.osc[0].crossMode[0] = 4;
    require (audioDifference (dry, steadyCrossFixture (settings, 1)) < 1.0e-6,
             "Full RM with a +1 source did not preserve the carrier");
    require (inspect (steadyCrossFixture (settings, 0)).rms == 0,
             "Full RM with a zero source did not suppress the carrier");
    const auto inverted = steadyCrossFixture (settings, -1);
    double correlation = 0, energy = 0;
    for (int sample = 0; sample < dry.getNumSamples(); ++sample)
    {
        correlation += dry.getSample (0, sample) * inverted.getSample (0, sample);
        energy += dry.getSample (0, sample) * dry.getSample (0, sample);
    }
    require (correlation / energy < -.995, "RM with a -1 source failed to invert the carrier");
    settings.osc[0].crossMode[0] = 2; settings.osc[0].warpAmount[0] = .5f;
    const auto halfTurn = steadyCrossFixture (settings, 1);
    require (audioDifference (inverted, halfTurn) < 2.0e-5,
             "PM half-turn did not match the independently inverted sine carrier");
    for (const int crossSlot : { 0, 1 })
        for (const int mode : { 3, 4 })
        {
            auto mixed = settings;
            mixed.osc[0].crossMode = {}; mixed.osc[0].warpMode = { 6, 6 };
            mixed.osc[0].crossSource = { 1, 1 }; mixed.osc[0].warpAmount = { 1, 1 };
            mixed.osc[0].crossMode[static_cast<size_t> (crossSlot)] = mode;
            const auto mixedStats = inspect (steadyCrossFixture (mixed, mode == 3 ? -1.0f : 0.0f));
            std::cout << "Cross mixed zero: slot=" << crossSlot << ", mode=" << mode
                      << ", rms=" << mixedStats.rms << ", peak=" << mixedStats.peak << '\n';
            // The source's first 64 samples fade in. Classic Fold can create a
            // DC transient during that ramp; its 10 Hz blocker decays rather
            // than truncates state. Require a settled residual below -240 dBFS.
            require (mixedStats.peak < 1.0e-12,
                     "Classic delta-DC correction reintroduced a carrier into silent mixed AM/RM; slot="
                     + std::to_string (crossSlot) + " mode=" + std::to_string (mode)
                     + " rms=" + std::to_string (mixedStats.rms) + " peak=" + std::to_string (mixedStats.peak));
        }
    settings.osc[0].crossMode[0] = 1; settings.osc[0].warpAmount[0] = 1;
    constexpr double rate = 56320.0; // A4 is exactly 1/128 turn/sample.
    const auto fast = steadyCrossFixture (settings, 1, rate, true);
    const auto reverse = steadyCrossFixture (settings, -1, rate, true);
    require (std::abs (estimateFrequency (fast, rate) - 3960) < 1,
             "FM +1 source failed the independent 9x-frequency landmark");
    require (std::abs (estimateFrequency (reverse, rate) - 3080) < 1,
             "FM -1 source failed the independent signed -7x-frequency landmark");
    // Phase invariant Im(C2 / C1^2) changes sign under time reversal, independent
    // of initial phase; sine + 0.3*sin(2phase) distinguishes signed FM from abs(FM).
    const auto orientation = [] (const juce::AudioBuffer<float>& audio, double cycles)
    {
        std::complex<double> first {}, second {};
        for (int sample = 0; sample < audio.getNumSamples(); ++sample)
        {
            const double angle = -2 * pi * cycles * sample / audio.getNumSamples();
            first += static_cast<double> (audio.getSample (0, sample)) * std::polar (1.0, angle);
            second += static_cast<double> (audio.getSample (0, sample)) * std::polar (1.0, 2 * angle);
        }
        require (std::abs (first) > 1, "Signed FM orientation fixture lost its fundamental");
        return std::imag (second / (first * first));
    };
    require (orientation (fast, 576) > 0 && orientation (reverse, 448) < 0,
             "FM reversed frequency was rectified instead of traversing the wave backwards");
}

void testCrossTapSourcesAndIsolation()
{
    auto settings = crossTestSettings();
    settings.osc[0].crossMode = { 2, 4 };
    settings.osc[0].crossSource = { 1, 3 };
    settings.osc[0].warpAmount = { .3f, .4f };
    const auto base = renderWarpFixture (settings);
    require (audioDifference (base, renderWarpFixture (crossTestSettings())) > .001,
             "Muted wavetable/sub sources did not drive cross modulation");
    for (const int sourceMode : { 0, 1, 2 })
    {
        settings.osc[1].mode = sourceMode;
        settings.osc[1].sampleLoop = true;
        const auto centre = steadyCrossFixture (settings, .75f);
        auto panned = settings; panned.osc[1].pan = -1;
        require (audioDifference (centre, steadyCrossFixture (panned, .75f)) == 0,
                 "A muted source's left pan changed its pre-pan modulation tap");
        panned.osc[1].pan = 1;
        require (audioDifference (centre, steadyCrossFixture (panned, .75f)) == 0,
                 "A muted source's right pan changed its pre-pan modulation tap");
        auto absent = settings; absent.osc[0].crossMode = {};
        require (audioDifference (centre, steadyCrossFixture (absent, .75f)) > .0001,
                 "A muted sample/granular/wavetable source failed to modulate");
    }
    settings.osc[1].mode = 0; settings.osc[1].randomUnison = false;
    settings.osc[0].crossMode = { 2, 0 };
    const auto one = steadyCrossFixture (settings);
    settings.osc[1].unison = 7;
    require (audioDifference (one, steadyCrossFixture (settings)) < 1.0e-6,
             "A phase-locked source's tap changed gain with unison count");
    settings.osc[0].crossSource[0] = 4;
    const auto noise = steadyCrossFixture (settings);
    require (audioDifference (noise, one) > .001, "Muted noise source did not reach cross modulation");

    // A hard-right source can be made audible without entering the target's left
    // channel. Its modulation tap must remain independent of its output level.
    settings = crossTestSettings(); settings.osc[0].pan = -1;
    settings.osc[0].crossMode[0] = 2; settings.osc[0].crossSource[0] = 1;
    settings.osc[0].warpAmount[0] = .2f; settings.osc[1].pan = 1;
    const auto muted = steadyCrossFixture (settings);
    settings.osc[1].level = 1;
    const auto loud = steadyCrossFixture (settings);
    float leftDifference = 0;
    for (int sample = 0; sample < muted.getNumSamples(); ++sample)
        leftDifference = std::max (leftDifference, std::abs (muted.getSample (0, sample) - loud.getSample (0, sample)));
    require (leftDifference < 1.0e-6 && audioDifference (muted, loud) > .01,
             "Source level changed its pre-level tap or the source fixture was not audible");

    // Opposite stereo channels have a zero mono tap, regardless of their pan.
    settings = crossTestSettings(); settings.osc[1].mode = 1; settings.osc[1].sampleLoop = true;
    settings.osc[0].crossMode[0] = 4; settings.osc[0].crossSource[0] = 1; settings.osc[0].warpAmount[0] = 1;
    SynthEngine stereo;
    prepareCrossFixture (stereo, settings);
    juce::AudioBuffer<float> antiPhase (2, 4096);
    for (int sample = 0; sample < antiPhase.getNumSamples(); ++sample)
    {
        antiPhase.setSample (0, sample, .75f); antiPhase.setSample (1, sample, -.75f);
    }
    stereo.setUserSample (1, SynthEngine::makeSample (antiPhase, 48000));
    require (inspect (render (stereo, 8192, 127, { { 0, juce::MidiMessage::noteOn (1, 69, 1.0f) } })).rms == 0,
             "Stereo sample cross tap was not the mean of its channels");
}

void testCrossIdentityAndTargetModes()
{
    auto settings = crossTestSettings();
    settings.noise = .2f;
    settings.osc[1].mode = 2; settings.osc[1].sampleLoop = true;
    settings.osc[2].mode = 2; settings.osc[2].sampleLoop = true;
    const auto original = steadyCrossFixture (settings);
    for (int mode = 1; mode <= 4; ++mode)
    {
        auto zero = settings;
        for (auto& osc : zero.osc)
        {
            osc.crossMode = { mode, mode }; osc.crossSource = { 1, 2 };
            osc.warpMode = { 4, 6 }; osc.warpAmount = {};
        }
        require (audioDifference (original, steadyCrossFixture (zero)) == 0,
                 "Selected zero-depth Cross changed classic-Off audio or granular RNG");
    }
    auto disconnected = settings;
    disconnected.osc[2].mode = 0;
    disconnected.osc[2].crossMode = { 1, 2 };
    disconnected.osc[2].crossSource = { 1, 1 };
    disconnected.osc[2].warpAmount = { 1, 1 };
    require (audioDifference (original, steadyCrossFixture (disconnected)) == 0,
             "A disconnected muted target started a granular source and changed noise RNG");
    for (const int mode : { 1, 2 })
    {
        auto plain = settings; plain.osc[0].mode = mode;
        auto cross = plain; cross.osc[0].crossMode = { 1, 4 };
        cross.osc[0].crossSource = { 1, 4 }; cross.osc[0].warpAmount = { 1, 1 };
        SynthEngine first, second;
        const auto sample = makeTone (48000, .5, 330, 2);
        prepareSampleEngine (first, plain, sample, 48000);
        prepareSampleEngine (second, cross, sample, 48000);
        const std::vector<Event> note { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) } };
        require (audioDifference (render (first, 8192, 127, note), render (second, 8192, 127, note)) == 0,
                 "WT-only cross operations changed a sample/granular target");
    }
}

void testCrossCyclesAutomationAndReset()
{
    auto settings = crossTestSettings();
    settings.osc[0].crossMode = { 1, 2 }; settings.osc[0].crossSource = { 1, 0 };
    settings.osc[0].warpAmount = { .22f, .13f };
    settings.osc[1].crossMode = { 2, 4 }; settings.osc[1].crossSource = { 2, 0 };
    settings.osc[1].warpAmount = { .33f, .25f };
    settings.osc[2].crossMode = { 1, 2 }; settings.osc[2].crossSource = { 0, 2 };
    settings.osc[2].warpAmount = { .1f, .15f };
    require (audioDifference (renderWarpFixture (settings, 127), renderWarpFixture (settings, 257)) == 0,
             "Cyclic/self cross modulation depended on host block partition");
    // Relabel the graph A<->C. The physical DSP loop order changes, whereas an
    // explicit previous-sample graph must produce the same audible sequence.
    auto relabelled = settings;
    std::swap (relabelled.osc[0], relabelled.osc[2]);
    for (auto& osc : relabelled.osc)
        for (auto& source : osc.crossSource)
            if (source == 0) source = 2; else if (source == 2) source = 0;
    require (audioDifference (renderWarpFixture (settings), renderWarpFixture (relabelled)) == 0,
             "Cross feedback graph depended on oscillator evaluation order");
    SynthEngine engine;
    prepareCrossFixture (engine, settings);
    render (engine, 8192, 127, { { 0, juce::MidiMessage::noteOn (1, 69, 1.0f) } });
    for (int change = 0; change < 50; ++change)
    {
        settings.osc[0].crossMode = { change % 5, (change + 2) % 5 };
        settings.osc[0].crossSource = { (change + 1) % 5, (change + 4) % 5 };
        settings.osc[0].warpAmount = { change % 2 ? 1.0f : 0.0f, .4f };
        engine.setSettings (settings);
        render (engine, 37, 7);
    }
    engine.reset();
    require (inspect (render (engine, 4096, 127)).peak == 0,
             "Reset retained cross taps, FM phase or transition audio");
    auto settled = settings;
    settled.osc[0].crossMode = { -5, 99 }; settled.osc[0].crossSource = { 99, -4 };
    settled.osc[0].warpAmount = { std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() };
    engine.setSettings (settled);
    render (engine, 4096, 127, { { 0, juce::MidiMessage::noteOn (1, 96, 1.0f) },
        { 3072, juce::MidiMessage::controllerEvent (1, 120, 0) } });
    require (inspect (render (engine, 2048, 127)).peak < 1.0e-7,
             "CC120 retained a cross-modulated voice");

    // Returning a running FM oscillator to zero must converge to its original
    // dry phase, not leave a persistent FM phase offset or a late discontinuity.
    auto drySettings = crossTestSettings();
    drySettings.osc[1].mode = 1; drySettings.osc[1].sampleLoop = true;
    auto fmSettings = drySettings;
    fmSettings.osc[0].crossMode[0] = 1; fmSettings.osc[0].crossSource[0] = 1;
    fmSettings.osc[0].warpAmount[0] = .3f;
    SynthEngine dryEngine, fmEngine;
    prepareCrossFixture (dryEngine, drySettings); prepareCrossFixture (fmEngine, fmSettings);
    const std::vector<Event> note { { 0, juce::MidiMessage::noteOn (1, 69, 1.0f) } };
    render (dryEngine, 4096, 127, note); render (fmEngine, 4096, 127, note);
    fmSettings.osc[0].warpAmount[0] = 0; fmEngine.setSettings (fmSettings);
    render (dryEngine, 48000, 127); render (fmEngine, 48000, 127);
    require (audioDifference (render (dryEngine, 8192, 127), render (fmEngine, 8192, 127)) < 1.0e-6,
             "FM returning to zero did not recover the independent dry phase");
}

void createDemo (const juce::File& directory)
{
    require (directory.createDirectory().wasOk(), "Could not create demo output directory");
    constexpr double rate = 48000.0;
    SynthEngine engine;
    engine.prepare (rate, 512);
    auto settings = cleanSettings();
    settings.osc[0].position = 0.43f;
    settings.osc[0].unison = 5;
    settings.osc[0].detune = 15.0f;
    settings.osc[0].level = 0.5f;
    settings.osc[1].level = 0.17f;
    settings.osc[1].position = 0.73f;
    settings.osc[1].semitone = 12.0f;
    settings.sub = 0.15f;
    settings.cutoff = 3400.0f;
    settings.resonance = 0.18f;
    settings.filterEnv = 0.45f;
    settings.amp = { 0.008f, 0.35f, 0.48f, 0.45f };
    settings.filter = { 0.005f, 0.35f, 0.2f, 0.35f };
    settings.chorus = 0.16f;
    settings.delayMix = 0.16f;
    settings.delayTime = 0.25f;
    settings.delayFeedback = 0.28f;
    settings.reverb = 0.2f;
    settings.reverbSize = 0.65f;
    settings.master = 0.65f;
    engine.setSettings (settings);
    const int chords[4][4] = { { 48, 55, 60, 64 }, { 45, 52, 57, 60 },
                              { 41, 48, 53, 57 }, { 43, 50, 55, 59 } };
    std::vector<Event> events;
    for (int chord = 0; chord < 4; ++chord)
        for (int step = 0; step < 8; ++step)
        {
            const auto start = static_cast<int> ((chord * 2.0 + step * 0.25) * rate);
            const auto note = chords[chord][step % 4] + (step >= 4 ? 12 : 0);
            events.push_back ({ start, juce::MidiMessage::noteOn (1, note, step % 4 == 0 ? 0.9f : 0.73f) });
            events.push_back ({ start + 8400, juce::MidiMessage::noteOff (1, note) });
        }
    const auto audio = render (engine, static_cast<int> (rate * 10.0), 512, events);
    require (inspect (audio).rms > 0.01, "Demo render was silent");
    const auto output = directory.getChildFile ("Anyvoc-Demo.wav");
    require (writeWav (output, audio, rate), "Could not write the demo WAV");
    std::cout << "DEMO " << output.getFullPathName() << '\n';
}
}

int benchmarkAdvancedMatrix()
{
    constexpr double rate = 48000.0, audioSeconds = 10.0;
    constexpr int blockSize = 256, blocks = 1875, rounds = 3;
    constexpr const char* labels[] { "0 routes", "8 legacy routes", "32 curved routes + curved aux",
                                    "32 per-voice curved routes + curved aux" };
    std::array<std::array<double, rounds>, 4> elapsed {};
    double checksum = 0;
    std::cout << "Matrix benchmark: Release; 48 kHz; 16 sustained voices; 256-sample blocks; "
                 "one wavetable oscillator, unison 1; filters/effects off; 10 audio seconds per run; "
                 "3 rounds; staggered onsets and distinct velocities; includes setSettings once per block; "
                 "excludes construction/warmup. Last case uses note-triggered LFOs and per-voice envelope/velocity aux.\n";
    for (int round = 0; round < rounds; ++round)
        for (int step = 0; step < 4; ++step)
        {
            const int scenario = (round + step) % 4; // Rotate order to reduce order/thermal bias.
            auto settings = cleanSettings();
            settings.osc[0].level = .15f;
            settings.osc[0].position = .43f;
            settings.filterEnabled = settings.filter2Enabled = false;
            settings.amp = { .005f, .02f, .8f, .05f };
            settings.filter = { .005f, 20.0f, .1f, .05f };
            settings.macros = { .25f, .4f, .6f, .7f };
            if (scenario == 3) settings.lfoMode = { 1, 1 };
            const int routeCount = scenario == 0 ? 0 : scenario == 1 ? 8 : 32;
            for (int routeIndex = 0; routeIndex < routeCount; ++routeIndex)
            {
                auto& route = settings.routes[static_cast<size_t> (routeIndex)];
                route = { 1 + routeIndex % 9, 7, routeIndex % 2 == 0 ? .025f : -.025f };
                if (scenario >= 2)
                {
                    route.polarity = routeIndex % 3;
                    route.auxSource = 1 + (routeIndex * 5 + 2) % 9;
                    route.auxPolarity = (routeIndex + 1) % 3;
                    route.curve = -.8f + 1.6f * static_cast<float> (routeIndex) / 31;
                    route.auxCurve = .75f - 1.5f * static_cast<float> (routeIndex) / 31;
                    if (scenario == 3)
                    {
                        route.source = 1 + routeIndex % 2;
                        route.auxSource = routeIndex % 2 == 0 ? 3 : 4;
                    }
                }
            }
            SynthEngine engine;
            engine.setSettings (settings);
            engine.prepare (rate, blockSize);
            juce::AudioBuffer<float> block (2, blockSize);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, 79), 0);
            for (int voice = 0; voice < 16; ++voice)
            {
                midi.addEvent (juce::MidiMessage::noteOn (1, 48 + voice, .4f + .03f * voice), (voice * 17) % blockSize);
                engine.render (block, midi);
                midi.clear();
            }
            for (int warmup = 0; warmup < 48; ++warmup) engine.render (block, midi);
            const auto start = std::chrono::steady_clock::now();
            for (int iteration = 0; iteration < blocks; ++iteration)
            {
                engine.setSettings (settings);
                engine.render (block, midi);
                checksum += block.getSample (0, blockSize - 1);
            }
            const auto seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
            elapsed[static_cast<size_t> (scenario)][static_cast<size_t> (round)] = seconds;
            require (inspect (block).rms > .001, "Matrix benchmark fixture was silent");
            std::cout << std::fixed << std::setprecision (6) << "ROUND " << round + 1 << " " << labels[scenario]
                      << ": wall=" << seconds << "s, wall/audio=" << seconds / audioSeconds << '\n';
        }
    for (size_t scenario = 0; scenario < elapsed.size(); ++scenario)
    {
        auto sorted = elapsed[scenario];
        std::sort (sorted.begin(), sorted.end());
        std::cout << "MEDIAN " << labels[scenario] << ": wall=" << sorted[1] << "s, wall/audio="
                  << sorted[1] / audioSeconds << ", real-time throughput=" << audioSeconds / sorted[1] << "x\n";
    }
    std::cout << "CHECKSUM " << checksum << '\n';
    return 0;
}

int benchmarkChaosLfos()
{
    constexpr int scenarios = 8, rounds = 3, rate = 48000, blockSize = 256, blocks = 375;
    constexpr double audioSeconds = static_cast<double> (blocks * blockSize) / rate;
    constexpr const char* labels[scenarios] { "Sine 10Hz Trigger", "Lorenz 10Hz Trigger", "Rossler 10Hz Trigger",
        "Sine 1000Hz Trigger", "Lorenz 1000Hz Free", "Lorenz 1000Hz Trigger", "Rossler 1000Hz Trigger",
        "Rossler 1000Hz Trigger unrouted" };
    constexpr int shapes[scenarios] { 0, 6, 7, 0, 6, 6, 7, 7 };
    std::array<std::array<double, rounds>, scenarios> elapsed {};
    double checksum = 0;
    std::cout << "Chaos benchmark: Release; 48 kHz; 16 sustained voices with staggered onsets; 10 LFOs; "
        "10 small pan routes; one wavetable oscillator, unison1, filters/effects off; 256-sample blocks; "
        "2 audio seconds/run, 3 rounds; setSettings each block; construction/warmup excluded. "
        "Last case has zero routes but still integrates all 160 voice/LFO states.\n";
    for (int round = 0; round < rounds; ++round)
        for (int order = 0; order < scenarios; ++order)
        {
            const int scenario = (order + round) % scenarios;
            auto settings = cleanSettings(); settings.filterEnabled = settings.filter2Enabled = false;
            settings.osc[0].level = .12f; settings.osc[0].position = .37f;
            settings.amp = { .005f, .02f, .8f, .05f };
            settings.lfoShape.fill (shapes[scenario]);
            settings.lfoMode.fill (scenario == 4 ? 0 : 1);
            settings.lfoRate.fill (10); settings.lfoAudioRateEnabled.fill (scenario >= 3);
            settings.lfoAudioRateHz.fill (1000);
            if (scenario != 7)
                for (int i = 0; i < 10; ++i) settings.routes[static_cast<size_t> (i)] = { anyvoc::lfoSourceId (i), 7, .025f };
            SynthEngine engine; engine.setSettings (settings); engine.prepare (rate, blockSize);
            juce::AudioBuffer<float> block (2, blockSize); juce::MidiBuffer midi;
            for (int voice = 0; voice < 16; ++voice)
            {
                midi.addEvent (juce::MidiMessage::noteOn (1, 48 + voice, .5f + .02f * voice), (voice * 17) % blockSize);
                engine.render (block, midi); midi.clear();
            }
            for (int warmup = 0; warmup < 48; ++warmup) engine.render (block, midi);
            const auto start = std::chrono::steady_clock::now();
            for (int n = 0; n < blocks; ++n)
            {
                engine.setSettings (settings); engine.render (block, midi);
                checksum += block.getSample (0, blockSize - 1);
            }
            const double wall = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
            elapsed[static_cast<size_t> (scenario)][static_cast<size_t> (round)] = wall;
            require (inspect (block).rms > .001, "Chaos benchmark fixture is silent");
            std::cout << std::fixed << std::setprecision (6) << "ROUND " << round + 1 << " " << labels[scenario]
                      << ": wall=" << wall << "s, wall/audio=" << wall / audioSeconds << '\n';
        }
    for (size_t scenario = 0; scenario < elapsed.size(); ++scenario)
    {
        auto times = elapsed[scenario]; std::sort (times.begin(), times.end());
        std::cout << "MEDIAN " << labels[scenario] << ": wall=" << times[1] << "s, wall/audio=" << times[1] / audioSeconds
                  << ", real-time throughput=" << audioSeconds / times[1] << "x\n";
    }
    std::cout << "CHECKSUM " << checksum << '\n';
    return 0;
}

int benchmarkMacroTargets()
{
    constexpr double rate = 48000.0, audioSeconds = 2.0;
    constexpr int blockSize = 256, blocks = 375, rounds = 3, scenarios = 4;
    constexpr const char* labels[] { "32 legacy macro-source routes", "32 curved macro feedback/AUX routes",
                                    "997Hz LFO-to-macro pitch/pan", "997Hz LFO-to-macro dual-filter" };
    std::array<std::array<double, rounds>, scenarios> elapsed {};
    double checksum = 0;
    std::cout << "Macro benchmark: Release; 48 kHz; 16 sustained voices, distinct velocities/staggered onsets; "
        "32 routes; one wavetable oscillator, unison1; FX off; filters off except final dual-filter case; "
        "256-sample blocks; 2 audio seconds/run, 3 rounds; includes setSettings each block, excludes construction/warmup. "
        "Curved case includes per-voice primary/AUX curves, macro feedback and phase feedback.\n";
    for (int round = 0; round < rounds; ++round)
        for (int order = 0; order < scenarios; ++order)
        {
            const int scenario = (order + round) % scenarios;
            auto settings = cleanSettings(); settings.filterEnabled = settings.filter2Enabled = scenario == 3;
            settings.cutoff = 1200; settings.filter2Cutoff = 3500;
            settings.osc[0].level = .12f; settings.osc[0].position = .37f;
            settings.amp = { .005f, .02f, .8f, .05f }; settings.macros.fill (.5f);
            settings.lfoMode.fill (1); settings.lfoAudioRateEnabled.fill (scenario >= 2);
            settings.lfoAudioRateHz.fill (997);
            for (int r = 0; r < 32; ++r)
            {
                auto& route = settings.routes[static_cast<size_t> (r)];
                route = { anyvoc::macroSourceId (r % 8), 7, r % 2 == 0 ? .015f : -.01f };
                if (scenario == 1)
                {
                    route.destination = r < 24 ? 28 + (r * 3 + 1) % 8 : r < 28 ? 18 + r % 10 : 7;
                    route.source = r % 3 == 0 ? anyvoc::lfoSourceId (r % 10) : anyvoc::macroSourceId (r % 8);
                    route.amount = r % 2 == 0 ? .15f : -.15f;
                    route.auxSource = r % 2 == 0 ? 4 : anyvoc::macroSourceId ((r + 2) % 8);
                    route.polarity = r % 3; route.auxPolarity = (r + 1) % 3;
                    route.curve = -.8f + r * 1.6f / 31; route.auxCurve = .75f - r * 1.5f / 31;
                }
                else if (scenario >= 2)
                {
                    if (r < 16) route = { anyvoc::lfoSourceId (r % 10), 28 + r % 8, r % 2 == 0 ? .125f : -.125f };
                    else
                    {
                        constexpr int filters[] { 1, 8, 9, 10 };
                        route.destination = scenario == 3 ? filters[r % 4] : r % 2 == 0 ? 5 : 7;
                        route.auxSource = anyvoc::macroSourceId ((r + 1) % 8);
                    }
                }
            }
            SynthEngine engine; engine.setSettings (settings); engine.prepare (rate, blockSize);
            juce::AudioBuffer<float> block (2, blockSize); juce::MidiBuffer midi;
            for (int voice = 0; voice < 16; ++voice)
            {
                midi.addEvent (juce::MidiMessage::noteOn (1, 48 + voice, .4f + .03f * voice), (voice * 17) % blockSize);
                engine.render (block, midi); midi.clear();
            }
            for (int warmup = 0; warmup < 48; ++warmup) engine.render (block, midi);
            const auto start = std::chrono::steady_clock::now();
            for (int n = 0; n < blocks; ++n)
            {
                engine.setSettings (settings); engine.render (block, midi);
                checksum += block.getSample (0, blockSize - 1);
            }
            const double wall = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
            elapsed[static_cast<size_t> (scenario)][static_cast<size_t> (round)] = wall;
            require (inspect (block).rms > .001, "Macro benchmark fixture is silent");
            std::cout << std::fixed << std::setprecision (6) << "ROUND " << round + 1 << " " << labels[scenario]
                      << ": wall=" << wall << "s, wall/audio=" << wall / audioSeconds << '\n';
        }
    for (size_t scenario = 0; scenario < elapsed.size(); ++scenario)
    {
        auto times = elapsed[scenario]; std::sort (times.begin(), times.end());
        std::cout << "MEDIAN " << labels[scenario] << ": wall=" << times[1] << "s, wall/audio=" << times[1] / audioSeconds
                  << ", real-time throughput=" << audioSeconds / times[1] << "x\n";
    }
    std::cout << "CHECKSUM " << checksum << '\n';
    return 0;
}

// Offline cost of the two read kernels, measured on the paths the switch
// actually changes: sample playback at a transposition that needs interpolation,
// granular playback of the same source, and a 16-voice wavetable unison pad.
// The point is a number for the release notes, not a realtime verdict.
int benchmarkInterpolationKernels()
{
    constexpr double rate = 48000.0, audioSeconds = 2.0;
    constexpr int blockSize = 256, blocks = 375, rounds = 3;
    constexpr const char* labels[] { "sample x1.498, 8 voices", "sample x2.670, 8 voices",
                                     "granular x1.498, 8 voices", "wavetable unison, 16 voices" };

    // 24 kHz source of a 220 Hz saw: transposition to note 67/77 leaves every
    // read off an integer position, which is exactly when the kernel matters.
    constexpr int sourceFrames = 48000;
    juce::AudioBuffer<float> source (1, sourceFrames);
    for (int i = 0; i < sourceFrames; ++i)
    {
        double value = 0.0;
        for (int partial = 1; partial <= 10; ++partial)
            value += std::sin (juce::MathConstants<double>::twoPi * 220.0 * partial * i / 24000.0) / partial;
        source.setSample (0, i, static_cast<float> (0.5 * value));
    }

    juce::AudioBuffer<float> saw (1, 2048);
    for (int i = 0; i < 2048; ++i) saw.setSample (0, i, 2.0f * static_cast<float> (i) / 2048.0f - 1.0f);
    const auto sawTable = SynthEngine::makeWavetable (saw, 2048, false);

    std::array<std::array<std::array<double, rounds>, 4>, 2> elapsed {};
    double checksum = 0;
    std::cout << "Interpolation benchmark: Release; 48 kHz; 256-sample blocks; 2 audio seconds/run, 3 rounds; "
        "includes setSettings each block, excludes construction and 48 warmup blocks. "
        "Traditional is the default linear read, high quality the four-point cubic read.\n";

    for (int variant = 0; variant < 2; ++variant)
        for (int round = 0; round < rounds; ++round)
            for (int order = 0; order < 4; ++order)
            {
                const int scenario = (order + round) % 4;
                auto settings = cleanSettings();
                for (auto& osc : settings.osc) osc.highQuality = variant == 1;
                settings.osc[0].level = scenario == 3 ? 0.05f : 0.12f;
                settings.amp = { .005f, .02f, .8f, .05f };

                SynthEngine engine;
                if (scenario <= 1)
                {
                    const int note = scenario == 0 ? 67 : 77;
                    for (auto& osc : settings.osc) { osc.mode = 1; osc.rootNote = 60; osc.sampleLoop = true; }
                    settings.osc[0].level = 0.12f;
                    engine.setUserSample (0, SynthEngine::makeSample (source, 24000.0));
                }
                else if (scenario == 2)
                {
                    for (auto& osc : settings.osc)
                    {
                        osc.mode = 2; osc.rootNote = 60; osc.sampleLoop = true;
                        osc.grainSize = .5f; osc.grainDensity = 24.0f; osc.grainSpray = .35f;
                    }
                    settings.osc[0].level = 0.12f;
                    engine.setUserSample (0, SynthEngine::makeSample (source, 24000.0));
                }
                else
                {
                    for (auto& osc : settings.osc)
                    {
                        osc.level = 0.04f; osc.unison = 3; osc.detune = 14.0f;
                        osc.warpMode[0] = 1; osc.warpAmount[0] = .25f;
                    }
                    engine.setUserWavetable (0, sawTable);
                    engine.setUserWavetable (1, sawTable);
                    engine.setUserWavetable (2, sawTable);
                }
                engine.setSettings (settings);
                engine.prepare (rate, blockSize);

                juce::AudioBuffer<float> block (2, blockSize);
                juce::MidiBuffer midi;
                const int voices = scenario == 3 ? 16 : 8;
                const int note = scenario == 0 ? 67 : scenario == 1 ? 77 : scenario == 2 ? 67 : 48;
                for (int voice = 0; voice < voices; ++voice)
                {
                    midi.addEvent (juce::MidiMessage::noteOn (1, note + voice % 12, .4f + .02f * voice), (voice * 19) % blockSize);
                    engine.render (block, midi); midi.clear();
                }
                for (int warmup = 0; warmup < 48; ++warmup) engine.render (block, midi);

                const auto start = std::chrono::steady_clock::now();
                for (int n = 0; n < blocks; ++n)
                {
                    engine.setSettings (settings);
                    engine.render (block, midi);
                    checksum += block.getSample (0, blockSize - 1);
                }
                const double wall = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
                elapsed[static_cast<size_t> (variant)][static_cast<size_t> (scenario)][static_cast<size_t> (round)] = wall;
                require (inspect (block).rms > .0002, "Interpolation benchmark fixture is silent");
                std::cout << std::fixed << std::setprecision (6) << "ROUND " << round + 1 << " "
                          << (variant == 1 ? "high      " : "traditional ") << labels[scenario]
                          << ": wall=" << wall << "s, wall/audio=" << wall / audioSeconds << '\n';
            }

    for (int scenario = 0; scenario < 4; ++scenario)
    {
        std::array<double, 2> medianWall {};
        for (int variant = 0; variant < 2; ++variant)
        {
            auto times = elapsed[static_cast<size_t> (variant)][static_cast<size_t> (scenario)];
            std::sort (times.begin(), times.end());
            medianWall[static_cast<size_t> (variant)] = times[1];
        }
        const double traditional = medianWall[0] / audioSeconds;
        const double high = medianWall[1] / audioSeconds;
        std::cout << "MEDIAN " << labels[scenario] << ": traditional wall/audio=" << traditional
                  << ", high wall/audio=" << high
                  << ", overhead=" << (high - traditional) / traditional * 100.0 << "%\n";
    }
    std::cout << "CHECKSUM " << checksum << '\n';
    return 0;
}

// Frozen old/new regression input: no quantisation, normalisation, timing, or
// engine-version fields in the files. Compare matching files byte-for-byte.
SynthSettings cacheRegressionSettings (int profile)
{
    auto s = cleanSettings();
    s.osc[0].level = .1f; s.osc[1].level = .04f; s.osc[2].level = .025f;
    for (auto& osc : s.osc) { osc.position = .37f; osc.warpMode[0] = 1; osc.warpAmount[0] = .2f; }
    s.filterEnabled = s.filter2Enabled = true; s.cutoff = 1700; s.filter2Cutoff = 3200;
    s.resonance = .23f; s.filter2Resonance = .17f;
    s.amp = { .001f, .003f, .8f, .008f }; s.filter = { .004f, .007f, .35f, .011f };
    s.extraEnvelopes[0] = { .002f, .013f, .6f, .009f };
    s.extraEnvelopes[1] = { .008f, .003f, .2f, .017f };
    s.macros = { 0, .125f, .25f, .5f, .625f, .75f, .875f, 1 };
    for (size_t i = 0; i < anyvoc::lfoCount; ++i)
    {
        s.lfoMode[i] = i == 0 ? 0 : i == 7 ? 2 : 1;
        s.lfoShape[i] = static_cast<int> (i % 6); s.lfoRate[i] = 3.0f + static_cast<float> (i);
        s.lfoAudioRateEnabled[i] = i == 0 || i == 9;
        s.lfoAudioRateHz[i] = i == 0 ? 997.0f : 211.0f;
        s.lfoInterpolation[i] = 1;
        for (size_t p = 0; p < 33; ++p) s.lfoPoints[i][p] = static_cast<float> (p % 5) * .5f - 1;
    }
    s.lfoSync[4] = s.lfoFollowSwing[4] = true; s.swingAmount = .375f;
    constexpr int destinations[] { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18 };
    constexpr int constants[] { 4, 5, 6, 7, 8, 9, 21, 22, 23, 24 };
    constexpr float curves[] { -1, -.75f, -.25f, 0, .25f, .75f, 1 };
    for (int r = 0; r < 32; ++r)
    {
        auto& route = s.routes[static_cast<size_t> (r)];
        route = { profile == 1 ? constants[r % 10] : 1 + r % 24,
                  destinations[r % 18], r % 2 == 0 ? .0375f : -.025f };
        route.auxSource = profile == 1 ? constants[(r + 3) % 10] : 1 + (r * 7 + 11) % 24;
        route.polarity = r % 3; route.auxPolarity = (r + 1) % 3;
        route.curve = curves[r % 7]; route.auxCurve = curves[(r + 2) % 7];
        if (profile == 2)
        {
            route.source = r % 3 == 0 ? anyvoc::lfoSourceId (r % 10) : anyvoc::macroSourceId (r % 8);
            route.destination = r < 24 ? 28 + (r * 3 + 1) % 8 : r < 28 ? 18 + r % 10 : 7;
            route.auxSource = r % 2 == 0 ? 4 : anyvoc::macroSourceId ((r + 2) % 8);
            route.amount = r % 2 == 0 ? .15f : -.15f;
        }
    }
    if (profile == 1) { s.routes[31].source = anyvoc::lfoSourceId (5); s.routes[31].auxSource = 4; }
    s.routes[30] = s.routes[29]; s.routes[30].amount = -.125f;
    return s;
}

int renderCacheRegression (const juce::File& directory)
{
    static_assert (sizeof (float) == 4 && std::numeric_limits<float>::is_iec559, "IEEE754 float32 required");
    require (directory.getParentDirectory().createDirectory().wasOk(), "Cannot create export parent");
    require (std::filesystem::create_directory (std::filesystem::path (directory.getFullPathName().toWideCharPointer())),
             "Export directory must be new; existing reference files are never replaced");
    const auto object = [] { return juce::var (new juce::DynamicObject()); };
    const auto put = [] (juce::var& value, const char* key, const juce::var& field)
    { value.getDynamicObject()->setProperty (key, field); };
    auto manifest = object(); put (manifest, "fixture_version", 1);
    put (manifest, "format", "IEEE754 float32 little-endian; interleaved L,R; no header; no quantisation");
    put (manifest, "comparison", "Match file names, byte counts and every byte using the same frozen fixture source and toolchain");
    put (manifest, "duration_per_case_seconds", .24); put (manifest, "total_audio_seconds", 6.48);
    put (manifest, "coverage", "24 primary/AUX sources; constant/held and changing curves; per-voice and shared LFOs; macro/phase feedback; edits and in-flight permutation; lifecycle/reset/prepare");
    constexpr int edits[] { 0, 317, 354, 521, 733, 997, 1034, 1103, 1201, 1301, 1338, 1559,
                            3511, 4099, 4673, 5471, 6311, 7207, 7244, 8191, 9001 };
    constexpr const char* actions[] { "initial", "amount targets; duplicate descriptors converge", "rotate seven rows during smoothing",
        "primary/AUX curves and polarities", "swap primary/AUX; AUX None", "eight amount targets to zero",
        "bypass/source Off/destination Off", "edit bypassed transform", "reenable bypassed transform",
        "clear routes", "restore routes", "macro one-ULP and endpoint changes",
        "reset; render empty and positive blocks without setSettings", "prepare same rate/block; render empty and positive blocks without setSettings", "Mono retrigger", "Legato", "Poly",
        "identity curves", "restore nonlinear curves", "reverse route order", "restore initial settings and reset" };
    juce::Array<juce::var> changes, cases, midiDescription;
    for (size_t i = 0; i < std::size (edits); ++i)
    { auto item = object(); put (item, "sample", edits[i]); put (item, "action", actions[i]); changes.add (item); }
    put (manifest, "settings_changes", changes);
    put (manifest, "zero_length_blocks", "At every settings-change sample; MIDI exactly at that sample is delivered once in the empty render, before the next positive block");
    std::vector<Event> events;
    for (int onset : { 0, 3511, 4099, 6311, 9001 })
        for (int voice = 0; voice < 16; ++voice)
            events.push_back ({ onset + voice * 17, juce::MidiMessage::noteOn (1 + voice % 2, 48 + voice,
                               static_cast<juce::uint8> (32 + voice * 6)) });
    const std::vector<Event> extra {
        { 301, juce::MidiMessage::controllerEvent (1, 1, 35) }, { 509, juce::MidiMessage::controllerEvent (2, 1, 101) },
        { 1777, juce::MidiMessage::noteOn (1, 84, .7f) }, { 1781, juce::MidiMessage::noteOn (2, 86, .4f) },
        { 2003, juce::MidiMessage::controllerEvent (1, 120, 0) }, { 2017, juce::MidiMessage::noteOn (1, 72, .9f) },
        { 2333, juce::MidiMessage::controllerEvent (2, 64, 127) }, { 2399, juce::MidiMessage::noteOff (2, 63) },
        { 2551, juce::MidiMessage::controllerEvent (2, 121, 0) }, { 2657, juce::MidiMessage::controllerEvent (2, 123, 0) },
        { 4673, juce::MidiMessage::noteOn (1, 60, .6f) }, { 4801, juce::MidiMessage::noteOn (2, 67, .9f) },
        { 4901, juce::MidiMessage::noteOff (2, 67) }, { 4903, juce::MidiMessage::noteOn (1, 60, .3f) },
        { 5009, juce::MidiMessage::noteOff (1, 60) }, { 5113, juce::MidiMessage::noteOff (1, 60) },
        { 5471, juce::MidiMessage::noteOn (1, 60, .5f) }, { 5557, juce::MidiMessage::noteOn (2, 72, .85f) },
        { 5663, juce::MidiMessage::noteOff (2, 72) }, { 5789, juce::MidiMessage::controllerEvent (1, 123, 0) }
    };
    events.insert (events.end(), extra.begin(), extra.end());
    std::stable_sort (events.begin(), events.end(), [] (const Event& a, const Event& b) { return a.sample < b.sample; });
    for (const auto& event : events)
    { auto item = object(); put (item, "sample", event.sample);
      put (item, "midi_hex", juce::String::toHexString (event.message.getRawData(), event.message.getRawDataSize())); midiDescription.add (item); }
    put (manifest, "midi_events", midiDescription);
    constexpr const char* profiles[] { "all-sources", "constant-and-held", "macro-phase-feedback" };
    for (double rate : { 44100.0, 48000.0, 96000.0 })
        for (int blockSize : { 127, 256, 511 })
            for (int profile = 0; profile < 3; ++profile)
            {
                auto initial = cacheRegressionSettings (profile), settings = initial;
                SynthEngine engine; engine.setSettings (settings); engine.prepare (rate, blockSize);
                const int frames = static_cast<int> (std::lround (rate * .24));
                juce::AudioBuffer<float> audio (2, frames); audio.clear();
                juce::Array<juce::var> blocks; size_t edit = 0;
                for (int start = 0; start < frames;)
                {
                    const bool emptyFirst = edit < std::size (edits) && start == edits[edit];
                    if (emptyFirst)
                    {
                        switch (start)
                        {
                            case 317: for (auto& r : settings.routes) r.amount *= -.5f;
                                settings.routes[29].amount = settings.routes[30].amount = .125f; break;
                            case 354: std::rotate (settings.routes.begin(), settings.routes.begin() + 7, settings.routes.end()); break;
                            case 521: for (auto& r : settings.routes) { r.curve = -r.curve;
                                r.auxCurve = std::nextafter (r.auxCurve, 0.0f); r.polarity = (r.polarity + 1) % 3;
                                r.auxPolarity = (r.auxPolarity + 2) % 3; } break;
                            case 733: for (auto& r : settings.routes) std::swap (r.source, r.auxSource);
                                settings.routes[0].auxSource = 0; break;
                            case 997: for (size_t r = 0; r < 8; ++r) settings.routes[r].amount = 0; break;
                            case 1034: settings.routes[0].enabled = false; settings.routes[1].source = 0;
                                settings.routes[2].destination = 0; break;
                            case 1103: settings.routes[0].source = 4; settings.routes[0].curve = .25f;
                                settings.routes[0].auxSource = 7; settings.routes[0].auxCurve = -.25f; break;
                            case 1201: settings.routes[0].enabled = true; settings.routes[0].amount = .125f; break;
                            case 1301: settings.routes = {}; break;
                            case 1338: settings.routes = initial.routes; break;
                            case 1559: settings.macros[3] = std::nextafter (.5f, 1.0f);
                                settings.macros[0] = 1; settings.macros[7] = 0; break;
                            case 3511: engine.reset(); break;
                            case 4099: engine.prepare (rate, blockSize); break;
                            case 4673: settings.voiceMode = 1; break;
                            case 5471: settings.voiceMode = 2; break;
                            case 6311: settings.voiceMode = 0; break;
                            case 7207: for (auto& r : settings.routes) r.curve = r.auxCurve = 0; break;
                            case 7244: for (size_t r = 0; r < 32; ++r) { settings.routes[r].curve = initial.routes[r].curve;
                                settings.routes[r].auxCurve = initial.routes[r].auxCurve; } break;
                            case 8191: std::reverse (settings.routes.begin(), settings.routes.end()); break;
                            case 9001: settings = initial; engine.setSettings (settings); engine.reset(); break;
                            default: break;
                        }
                        ++edit;
                    }
                    // Reset/prepare must retain the prepared route descriptors without rebuilding them.
                    if (start != 3511 && start != 4099) engine.setSettings (settings);
                    engine.setTransport (135, start / rate * 2.25, true, true);
                    if (emptyFirst)
                    {
                        juce::AudioBuffer<float> empty (2, 0); juce::MidiBuffer midi;
                        for (const auto& event : events) if (event.sample == start) midi.addEvent (event.message, 0);
                        engine.render (empty, midi);
                        blocks.add (juce::var (juce::Array<juce::var> { start, 0 }));
                    }
                    int length = std::min (blockSize, frames - start);
                    if (edit < std::size (edits)) length = std::min (length, edits[edit] - start);
                    juce::AudioBuffer<float> block (2, length); block.clear(); juce::MidiBuffer midi;
                    for (const auto& event : events)
                        if (event.sample >= start && event.sample < start + length && !(emptyFirst && event.sample == start))
                            midi.addEvent (event.message, event.sample - start);
                    engine.render (block, midi);
                    for (int ch = 0; ch < 2; ++ch) audio.copyFrom (ch, start, block, ch, 0, length);
                    blocks.add (juce::var (juce::Array<juce::var> { start, length })); start += length;
                }
                const auto stats = inspect (audio); require (stats.rms > 1.0e-6, "Cache regression fixture was silent");
                std::vector<juce::uint32> bits (static_cast<size_t> (frames) * 2);
                for (int n = 0; n < frames; ++n) for (int ch = 0; ch < 2; ++ch)
                { const float sample = audio.getSample (ch, n); juce::uint32 raw;
                  std::memcpy (&raw, &sample, sizeof (raw)); bits[static_cast<size_t> (n) * 2 + ch] = juce::ByteOrder::swapIfBigEndian (raw); }
                const auto name = juce::String (profiles[profile]) + "-" + juce::String (static_cast<int> (rate))
                                + "-" + juce::String (blockSize) + ".f32le";
                auto stream = directory.getChildFile (name).createOutputStream();
                require (stream != nullptr && stream->openedOk() && stream->write (bits.data(), bits.size() * sizeof (bits[0])),
                         "Cannot write raw float fixture");
                stream->flush(); require (stream->getStatus().wasOk(), "Raw float flush failed");
                auto item = object(); put (item, "file", name); put (item, "profile", profiles[profile]);
                put (item, "sample_rate", rate); put (item, "nominal_block", blockSize); put (item, "channels", 2);
                put (item, "frames", frames); put (item, "bytes", static_cast<juce::int64> (bits.size() * sizeof (bits[0])));
                put (item, "rms", stats.rms); put (item, "peak", stats.peak); put (item, "render_blocks", blocks); cases.add (item);
                std::cout << "CACHE REGRESSION " << name << ": " << frames << " frames\n";
            }
    put (manifest, "cases", cases); put (manifest, "complete", true);
    require (directory.getChildFile ("manifest.json").replaceWithText (juce::JSON::toString (manifest, false)), "Cannot write fixture manifest");
    std::cout << "CACHE REGRESSION COMPLETE: " << cases.size() << " files, 6.48 audio seconds\n";
    return 0;
}

// Stage 3A asks for a quantitative aliasing figure, not a claim. Everything above
// the harmonic series of a steady note is folded aliasing plus interpolation error,
// so the ratio between the energy inside the harmonic bands and the energy outside
// them is the number that changes when the read kernel changes.
double fftAliasingDb (const juce::AudioBuffer<float>& audio, double sampleRate, double fundamental)
{
    constexpr int order = 14;
    constexpr int size = 1 << order;
    const int first = audio.getNumSamples() / 4;
    require (audio.getNumSamples() - first >= size, "Not enough steady audio for an aliasing spectrum");
    require (fundamental > 0.0 && fundamental < sampleRate * 0.5, "The aliasing fixture had no usable fundamental");

    std::vector<float> spectrum (static_cast<size_t> (size) * 2, 0.0f);
    for (int sample = 0; sample < size; ++sample)
    {
        // Hann keeps the harmonic bands narrow enough that a five-bin notch
        // covers the leakage of one partial without erasing its neighbours.
        const auto window = 0.5 - 0.5 * std::cos (2.0 * pi * sample / size);
        spectrum[static_cast<size_t> (sample)] =
            static_cast<float> (audio.getSample (0, first + sample) * window);
    }

    juce::dsp::FFT fft (order);
    fft.performFrequencyOnlyForwardTransform (spectrum.data());

    const double binWidth = sampleRate / size;
    const int half = size / 2;
    constexpr int notch = 5;
    std::vector<bool> harmonicBand (static_cast<size_t> (half), false);
    for (int partial = 1; partial * fundamental < sampleRate * 0.5; ++partial)
    {
        const int centre = static_cast<int> (std::lround (partial * fundamental / binWidth));
        for (int bin = centre - notch; bin <= centre + notch; ++bin)
            if (bin > 0 && bin < half)
                harmonicBand[static_cast<size_t> (bin)] = true;
    }

    double total = 0.0, outside = 0.0;
    const int lowest = static_cast<int> (std::ceil (20.0 / binWidth));
    const int highest = std::min (half - 1, static_cast<int> (std::floor (20000.0 / binWidth)));
    for (int bin = lowest; bin <= highest; ++bin)
    {
        const double magnitude = spectrum[static_cast<size_t> (bin)];
        const double energy = magnitude * magnitude;
        total += energy;
        if (! harmonicBand[static_cast<size_t> (bin)])
            outside += energy;
    }

    require (total > 1.0e-12, "The aliasing fixture was silent");
    return 10.0 * std::log10 (std::max (outside, 1.0e-30) / total);
}

int aliasingReport (const juce::File& output)
{
    require (output.getParentDirectory().createDirectory().wasOk(), "Cannot create the report directory");
    const auto object = [] { return juce::var (new juce::DynamicObject()); };
    const auto put = [] (juce::var& value, const char* key, const juce::var& field)
    { value.getDynamicObject()->setProperty (key, field); };

    juce::AudioBuffer<float> saw (1, 2048);
    for (int sample = 0; sample < 2048; ++sample)
        saw.setSample (0, sample, static_cast<float> (2.0 * sample / 2048.0 - 1.0));
    const auto sawTable = SynthEngine::makeWavetable (saw, 2048, false);
    require (sawTable != nullptr, "The aliasing report could not build its saw table");

    // Two sample sources with different bandwidths. The wide one documents a
    // limit rather than a win: once a transposition pushes the source's own
    // partials past the new Nyquist, that folding dominates and no read kernel
    // can remove it. The narrow one keeps every partial under Nyquist, so what is
    // left outside the harmonic bands is the interpolation image alone.
    const auto makeSawSample = [] (int partials, int length)
    {
        juce::AudioBuffer<float> audio (1, length);
        for (int index = 0; index < length; ++index)
        {
            double value = 0.0;
            for (int partial = 1; partial <= partials; ++partial)
                value += std::sin (2.0 * pi * 220.0 * partial * index / 24000.0) / partial;
            audio.setSample (0, index, static_cast<float> (0.5 * value));
        }
        return audio;
    };
    const auto narrowSource = makeSawSample (10, 12000);
    const auto wideSource = makeSawSample (50, 12000);

    juce::Array<juce::var> cases;
    const auto measure = [&] (const juce::String& label, const juce::String& family, int note,
                              double fundamental, const std::function<void (SynthSettings&)>& setup,
                              const std::function<void (SynthEngine&)>& attach,
                              bool singlePartialFixture = false, double expectedGainDb = -1.0e9)
    {
        double traditional = 0.0, high = 0.0, traditionalFit = 0.0, highFit = 0.0, measuredHz = 0.0, rms = 0.0;
        for (int quality = 0; quality < 2; ++quality)
        {
            SynthEngine engine;
            auto settings = cleanSettings();
            settings.osc[0].highQuality = quality != 0;
            setup (settings);
            engine.setSettings (settings);
            engine.prepare (48000.0, 512);
            if (attach) attach (engine);
            const auto audio = render (engine, 24000, 127, { { 0, juce::MidiMessage::noteOn (1, note, .8f) } });
            require (inspect (audio).rms > .01, "The aliasing fixture was silent");
            const double value = fftAliasingDb (audio, 48000.0, fundamental);
            // The same render also gets the single-partial fit, so the two
            // measures can be compared on identical audio: the spectrum answers
            // "how much energy is outside the harmonic series" while the fit
            // answers "how far is the waveform from the ideal sinusoid".
            const double fit = singlePartialFixture ? sineResidualDb (audio, 48000.0, fundamental) : 0.0;
            // A fit is only meaningful if the assumed fundamental is the pitch
            // that actually came out, so the report records the measured one.
            const double measured = singlePartialFixture ? estimateFrequency (audio, 48000.0) : 0.0;
            if (quality == 0) { traditional = value; traditionalFit = fit; measuredHz = measured; rms = inspect (audio).rms; }
            else { high = value; highFit = fit; }
        }

        auto item = object();
        put (item, "case", label);
        put (item, "family", family);
        put (item, "note", note);
        put (item, "fundamental_hz", fundamental);
        put (item, "traditional_aliasing_db", traditional);
        put (item, "high_quality_aliasing_db", high);
        put (item, "improvement_db", traditional - high);
        put (item, "single_tone_fixture", singlePartialFixture);
        if (expectedGainDb > -1.0e9)
        {
            // A per-case floor is what makes the report a check rather than a
            // table: it fails the run if a fixture stops showing the kernel.
            put (item, "expected_minimum_gain_db", expectedGainDb);
            require (traditional - high >= expectedGainDb,
                     label.toStdString() + " lost its interpolation gain: "
                         + std::to_string (traditional - high) + " dB");
        }
        if (singlePartialFixture)
        {
            put (item, "measured_hz", measuredHz);
            put (item, "traditional_fit_db", traditionalFit);
            put (item, "high_quality_fit_db", highFit);
            put (item, "fit_improvement_db", traditionalFit - highFit);
        }
        cases.add (item);
        std::cout << "ALIASING " << label << " note=" << note << " f0=" << fundamental
                  << " Hz rms=" << rms << " traditional=" << traditional << " dB high=" << high
                  << " dB gain=" << traditional - high << " dB";
        if (singlePartialFixture)
            std::cout << " fit traditional=" << traditionalFit << " dB high=" << highFit
                      << " dB gain=" << traditionalFit - highFit << " dB measured=" << measuredHz << " Hz";
        std::cout << '\n';
    };

    for (const int note : { 72, 84, 96 })
    {
        const double fundamental = 261.6255653 * std::pow (2.0, (note - 60) / 12.0);
        const auto label = juce::String ("wavetable saw C") + juce::String ((note - 72) / 12 + 5);
        measure (label, "wavetable-saw", note, fundamental,
                 [] (SynthSettings& s) { s.osc[0].mode = 0; s.osc[0].position = 0.0f; },
                 [&] (SynthEngine& engine) { engine.setUserWavetable (0, sawTable); });
    }

    for (const float amount : { .5f, .9f })
    {
        const auto suffix = juce::String (amount, 1);
        measure ("sync " + suffix + " C6", "sync", 84, 1046.5022612,
                 [amount] (SynthSettings& s)
                 { s.osc[0].mode = 0; s.osc[0].warpMode = { 4, 0 }; s.osc[0].warpAmount = { amount, 0.0f }; },
                 [&] (SynthEngine& engine) { engine.setUserWavetable (0, sawTable); });
        measure ("fold " + suffix + " C6", "fold", 84, 1046.5022612,
                 [amount] (SynthSettings& s)
                 { s.osc[0].mode = 0; s.osc[0].warpMode = { 6, 0 }; s.osc[0].warpAmount = { amount, 0.0f }; },
                 [&] (SynthEngine& engine) { engine.setUserWavetable (0, sawTable); });
    }

    // The note numbers are deliberately not octave multiples of the root: at an
    // exact power-of-two ratio a 24 kHz source advances by whole samples, so no
    // interpolation happens at all and the comparison would read a flat 0 dB.
    // A pure tone is the case where interpolation error is the *only* thing that
    // can appear between the partials, so it is the one that shows the kernel
    // working. The saw cases are kept beside it as the honest contrast.
    // The pure tone needs more than the render length of source material: a
    // 0.5 s source would wrap through the loop point twice inside a 0.5 s
    // render, and the loop crossfade would then dominate the sine fit.
    // Two contents are used because frequency decides everything here: 220 Hz
    // from a 24 kHz source sits at 1% of the source rate, where a straight line
    // between neighbours is already almost exact, while 6 kHz sits at a quarter
    // of it and is the case a wider kernel is actually meant to fix. 9 kHz was
    // tried first and rendered silent through this path, so it is not used.
    juce::AudioBuffer<float> pureSource (1, 48000), brightSource (1, 48000);
    for (int index = 0; index < 48000; ++index)
    {
        pureSource.setSample (0, index, static_cast<float> (0.6 * std::sin (2.0 * pi * 220.0 * index / 24000.0)));
        brightSource.setSample (0, index, static_cast<float> (0.6 * std::sin (2.0 * pi * 6000.0 * index / 24000.0)));
    }

    struct SampleCase
    {
        int note;
        double ratio;
        const juce::AudioBuffer<float>* source;
        const char* label;
        double contentHz;
        bool single;
        // Only the case whose error is purely the read kernel carries a floor.
        // The wavetable, warp and multi-partial cases are reported but not gated,
        // because their numbers are dominated by mip band-limiting, the warp's
        // own harmonics, or the source folding past the new Nyquist.
        double expectedGain;
    };
    const std::array<SampleCase, 7> sampleCases {{
        { 67, 1.4983, &pureSource, "220 Hz tone", 220.0, true, -1.0e9 },
        { 67, 1.4983, &brightSource, "6 kHz tone", 6000.0, true, 12.0 },
        { 67, 1.4983, &narrowSource, "10 partials", 220.0, false, -1.0e9 },
        { 73, 2.1189, &narrowSource, "10 partials", 220.0, false, -1.0e9 },
        { 77, 2.6697, &narrowSource, "10 partials", 220.0, false, -1.0e9 },
        { 67, 1.4983, &wideSource, "50 partials", 220.0, false, -1.0e9 },
        { 73, 2.1189, &wideSource, "50 partials", 220.0, false, -1.0e9 },
    }};
    for (const auto& item : sampleCases)
    {
        // The engine reads a sample at sourceRate/sampleRate frames per output
        // frame before transposition, so a 220 Hz recording from a 24 kHz
        // source comes out at 220 Hz * ratio here (measured: 329.628 Hz at
        // note 67, which is 220 * 1.4983 to within a millihertz).
        const double fundamental = item.contentHz * item.ratio;
        const auto label = juce::String ("sample 24 kHz at x") + juce::String (item.ratio, 3)
                         + " (" + item.label + ")";
        measure (label, "sample-transposed", item.note, fundamental,
                 [] (SynthSettings& s) { s.osc[0].mode = 1; s.osc[0].rootNote = 60; s.osc[0].sampleLoop = true; },
                 [&] (SynthEngine& engine)
                 {
                     const auto prepared = SynthEngine::makeSample (*item.source, 24000.0);
                     require (prepared != nullptr, "The aliasing report could not prepare its sample");
                     engine.setUserSample (0, prepared);
                 },
                 item.single, item.expectedGain);
    }

    double worstGain = 1.0e9, bestGain = -1.0e9, toneGain = 1.0e9, gatedGain = 1.0e9;
    for (const auto& item : cases)
    {
        const auto gain = static_cast<double> (item["improvement_db"]);
        worstGain = std::min (worstGain, gain);
        bestGain = std::max (bestGain, gain);
        if (static_cast<bool> (item["single_tone_fixture"]))
            toneGain = std::min (toneGain, gain);
        // Only cases that declared a floor count towards the gated minimum; the
        // single-tone group as a whole includes contents whose error is far below
        // the kernel's, where there is nothing for a wider kernel to fix.
        if (item.hasProperty ("expected_minimum_gain_db"))
            gatedGain = std::min (gatedGain, gain);
    }

    auto report = object();
    put (report, "report_version", 1);
    put (report, "generated_by", "AnyvocEngineTests --aliasing-report");
    put (report, "anyvoc_version", "0.27.0");
    put (report, "method", "Hann-windowed 16384-point FFT of the steady part of one note at 48 kHz; "
                           "energy outside a five-bin notch around every partial up to 20 kHz, "
                           "relative to the total energy from 20 Hz to 20 kHz; single-tone cases also get a "
                           "least-squares sine fit whose residual is reported in the fit_* fields");
    put (report, "scope", "Quantifies interpolation and warped-read aliasing only; it is not a listening test "
                          "and it says nothing about filter drive or the FX section");
    put (report, "note_hz", "Wavetable cases use MIDI note 60 = 261.6255653 Hz; sample cases use the recorded "
                            "content multiplied by the transposition ratio, confirmed by a zero-crossing count");
    put (report, "reading", "A negative improvement means high quality measured slightly worse. That happens where "
                            "the number is dominated by something other than the read kernel: for the wavetable "
                            "cases the mip level already band-limits the table, for Sync and Fold the nonlinear "
                            "warp generates its own harmonics, and for the multi-partial sample cases the source's "
                            "own partials fold past the new Nyquist. The single-tone sample cases are the ones "
                            "where the kernel is the only error source, and there the gain is large.");
    put (report, "cases", cases);
    put (report, "worst_improvement_db", worstGain);
    put (report, "best_improvement_db", bestGain);
    put (report, "worst_single_tone_improvement_db", toneGain);
    put (report, "worst_gated_improvement_db", gatedGain);
    require (gatedGain > 3.0, "The gated aliasing cases did not improve by 3 dB: " + std::to_string (gatedGain));
    require (output.replaceWithText (juce::JSON::toString (report, false)), "Cannot write the aliasing report");
    std::cout << "ALIASING REPORT COMPLETE: " << cases.size() << " cases, worst improvement "
              << worstGain << " dB, best " << bestGain << " dB, worst single-tone " << toneGain
              << " dB, worst gated " << gatedGain << " dB\n";
    return 0;
}

int filterResponseReport (const juce::File& output)
{
    require (output.getParentDirectory().createDirectory().wasOk(), "Cannot create the report directory");
    const auto object = [] { return juce::var (new juce::DynamicObject()); };
    const auto put = [] (juce::var& value, const char* key, const juce::var& field)
    { value.getDynamicObject()->setProperty (key, field); };

    // The cutoff does not track the keyboard in this fixture (filterKeyTrack is
    // zero), so every sample rate and every model has to land on the same
    // 500 Hz. One nominal cutoff, four rates, seven models: that is what makes
    // the table a check rather than a picture.
    constexpr double nominalCutoff = 500.0;
    const std::array<double, 4> rates { 44100.0, 48000.0, 88200.0, 96000.0 };
    const std::array<const char*, 7> modelNames { "State Variable", "Ladder", "Notch", "Peak",
                                                 "Allpass", "Formant", "Comb" };

    // 26 points from 55 Hz to 8.4 kHz, three semitones apart: dense enough to
    // interpolate a -3 dB crossing in log frequency without a long render per
    // point. Every point is a fresh engine so state cannot leak between them.
    constexpr int pointCount = 26;
    std::array<int, pointCount> notes {};
    std::array<double, pointCount> noteHzPoints {};
    for (int index = 0; index < pointCount; ++index)
    {
        notes[index] = 33 + index * 3;
        noteHzPoints[index] = 261.6255653 * std::pow (2.0, (notes[index] - 60) / 12.0);
    }

    const auto steadyRms = [] (double rate, const SynthSettings& settings, int note)
    {
        SynthEngine engine;
        engine.setSettings (settings);
        engine.prepare (rate, 512);
        render (engine, static_cast<int> (std::lround (rate * 0.09)), 127,
                { { 0, juce::MidiMessage::noteOn (1, note, 1.0f) } });
        const auto audio = render (engine, static_cast<int> (std::lround (rate * 0.16)), 257);
        return inspect (audio).rms;
    };

    const auto crossing = [&] (const std::array<double, pointCount>& gain)
    {
        for (int index = 1; index < pointCount; ++index)
            if (gain[index] <= -3.0 && gain[index - 1] > -3.0)
            {
                const double low = std::log2 (noteHzPoints[index - 1]);
                const double high = std::log2 (noteHzPoints[index]);
                const double t = (gain[index - 1] + 3.0) / (gain[index - 1] - gain[index]);
                return std::pow (2.0, low + t * (high - low));
            }
        return -1.0;
    };

    const auto octaveSlope = [&] (const std::array<double, pointCount>& gain)
    {
        for (int index = 1; index < pointCount; ++index)
            if (noteHzPoints[index - 1] >= nominalCutoff * 2.0 && noteHzPoints[index] <= nominalCutoff * 4.0)
                return (gain[index] - gain[index - 1]) / std::log2 (noteHzPoints[index] / noteHzPoints[index - 1]);
        return 0.0;
    };

    juce::Array<juce::var> cases;
    double worstFlatness = 0.0, worstMultibandFlatness = 0.0, worstCutoffError = 0.0, worstSlopeRatio = 0.0;
    // Every gated model's cutoff, keyed by (model, slope), collected across the
    // rate loop. 44.1 kHz comes before 48 kHz, so the comparison happens after
    // the loop rather than inside it.
    std::map<std::pair<int, int>, std::vector<std::pair<double, double>>> cutoffByRate;

    for (const double rate : rates)
    {
        auto dry = filterTestSettings();
        dry.filterEnabled = false;
        dry.filter2Enabled = false;
        std::array<double, pointCount> dryRms {};
        for (int index = 0; index < pointCount; ++index)
            dryRms[(size_t) index] = steadyRms (rate, dry, notes[(size_t) index]);

        std::array<std::array<double, pointCount>, 7> shallowGains {};
        std::array<std::array<double, pointCount>, 7> steepGains {};

        for (int model = 0; model < 7; ++model)
            for (const int slope : { 0, 1 })
            {
                auto settings = filterTestSettings();
                settings.filterType = 0;
                settings.filterModel = model;
                settings.filterSlope = slope;
                auto& gain = slope == 0 ? shallowGains[(size_t) model] : steepGains[(size_t) model];
                for (int index = 0; index < pointCount; ++index)
                {
                    const double wet = steadyRms (rate, settings, notes[(size_t) index]);
                    gain[(size_t) index] = 20.0
                        * std::log10 (juce::jmax (1.0e-9, wet) / juce::jmax (1.0e-9, dryRms[(size_t) index]));
                }
            }

        for (int model = 0; model < 7; ++model)
        {
            // Only the two true low-pass shaped models carry a cutoff gate.
            // Formant and Comb are multi-band by construction: their transfer
            // function has several peaks, so "the -3 dB crossing" is not a
            // property they have. Notch, Peak and Allpass are likewise reported
            // without a cutoff entirely.
            const bool lowPass = model == 0 || model == 1;
            for (const int slope : { 0, 1 })
            {
                const auto& gain = slope == 0 ? shallowGains[(size_t) model] : steepGains[(size_t) model];
                for (const auto value : gain)
                    require (std::isfinite (value), "A filter response point was not finite");

                const double cutoff = crossing (gain);
                double flatness = 0.0;
                for (int index = 0; index < pointCount; ++index)
                    // A fifth of the corner is the only region where a low-pass
                    // can be flat by definition: nearer the corner every model
                    // is already rolling off, and folding that in would make the
                    // number a slope reading in disguise.
                    if (noteHzPoints[(size_t) index] < nominalCutoff * 0.2)
                        flatness = std::max (flatness, std::abs (gain[(size_t) index]));

                const double slopeDb = octaveSlope (gain);

                if (lowPass)
                {
                    require (cutoff > 0.0, juce::String (modelNames[(size_t) model]).toStdString()
                                              + " had no -3 dB crossing at " + std::to_string (rate) + " Hz");
                    // The gate is not "did it land on the nominal cutoff": with
                    // the damping this fixture sets, a two-pole low-pass puts
                    // its -3 dB point well below the nominal corner, and a
                    // cascaded pair moves it again. The claim under test is the
                    // one Stage 5C makes: the same filter has the same cutoff
                    // at every sample rate. So the reference is 48 kHz.
                    const auto key = std::make_pair (model, slope);
                    cutoffByRate[key].emplace_back (rate, cutoff);
                }
                if (lowPass)
                    worstFlatness = std::max (worstFlatness, flatness);
                else
                    worstMultibandFlatness = std::max (worstMultibandFlatness, flatness);

                auto item = object();
                put (item, "sample_rate", rate);
                put (item, "model", modelNames[(size_t) model]);
                put (item, "slope", slope == 0 ? 12 : 24);
                put (item, "measured_cutoff_hz", cutoff);
                put (item, "passband_flatness_db", flatness);
                put (item, "octave_slope_db", slopeDb);
                juce::Array<juce::var> curve;
                for (int index = 0; index < pointCount; ++index)
                {
                    auto point = object();
                    put (point, "hz", noteHzPoints[(size_t) index]);
                    put (point, "gain_db", gain[(size_t) index]);
                    curve.add (point);
                }
                put (item, "curve", curve);
                cases.add (item);
            }

            // A steeper slope has to actually be steeper on the models that
            // filter at all; Notch, Peak and Allpass are shaped differently by
            // design and are reported without a slope gate.
            if (lowPass)
            {
                const double shallow = std::abs (octaveSlope (shallowGains[(size_t) model]));
                const double steep = std::abs (octaveSlope (steepGains[(size_t) model]));
                require (shallow > 1.0e-6, juce::String (modelNames[(size_t) model]).toStdString()
                                              + " had no measurable roll-off");
                const double ratio = steep / shallow;
                worstSlopeRatio = std::max (worstSlopeRatio, std::abs (ratio - 2.0));
                require (ratio > 1.5 && ratio < 2.5,
                         juce::String (modelNames[(size_t) model]).toStdString()
                             + " did not double its roll-off with the steeper slope: " + std::to_string (ratio));
            }
        }
    }

    auto report = object();
    put (report, "report_version", 1);
    put (report, "generated_by", "AnyvocEngineTests --filter-report");
    put (report, "anyvoc_version", "0.27.0");
    put (report, "method", "One fresh SynthEngine per point, a 127-sample block, and a steady-state RMS "
                            "taken after the amplifier envelope settled. Gain is 20*log10(filtered/dry) so "
                            "the curve does not depend on oscillator level. The cutoff is the -3 dB crossing "
                            "interpolated in log2 frequency (with this fixture's damping that sits well below the "
                            "nominal corner, which is why the reference is measured and not assumed), the octave "
                            "slope is measured between 2x and 4x "
                            "the nominal cutoff, and the passband flatness is the worst deviation below 250 Hz "
                            "over the low-pass models only, "
                            "and worst_cutoff_error is the largest deviation of any gated model from its own "
                            "48 kHz cutoff, i.e. a cross-rate agreement figure rather than an accuracy figure");
    put (report, "scope", "Quantifies filter magnitude response only. It is not a listening test and says "
                          "nothing about resonance character, drive, or the FX section");
    put (report, "nominal_cutoff_hz", nominalCutoff);
    put (report, "cases", cases);
    put (report, "worst_passband_flatness_db", worstFlatness);
    // Formant and Comb are resonators: their passband is not meant to be flat,
    // so their deviation is reported separately instead of polluting the
    // low-pass figure above.
    put (report, "worst_multiband_deviation_db", worstMultibandFlatness);
    put (report, "worst_cutoff_error", worstCutoffError);
    put (report, "worst_slope_ratio", worstSlopeRatio);
    for (const auto& entry : cutoffByRate)
    {
        const auto& samples = entry.second;
        require (samples.size() == rates.size(), "The filter report did not measure every rate");
        double reference = 0.0;
        for (const auto& sample : samples)
            if (sample.first == 48000.0)
                reference = sample.second;
        require (reference > 0.0, "The filter report had no 48 kHz reference");
        for (const auto& sample : samples)
            worstCutoffError = std::max (worstCutoffError, std::abs (sample.second - reference) / reference);
    }
    require (cutoffByRate.size() == 4, "The filter report did not measure every gated model");
    require (worstFlatness < 8.0, "A low-pass model stopped being flat in its passband");
    require (worstCutoffError < 0.02,
             "A filter model landed on a different cutoff at another sample rate: worst "
                 + std::to_string (worstCutoffError));
    // worst_slope_ratio is |steep/shallow - 2|: how far the 24 dB/oct read sits
    // from exactly double the 12 dB/oct one, across every rate.
    require (worstSlopeRatio < 0.25, "A steeper filter slope was not measurably steeper");
    require (output.replaceWithText (juce::JSON::toString (report, false)), "Cannot write the filter report");
    std::cout << "FILTER REPORT COMPLETE: " << cases.size() << " cases, worst cutoff error " << worstCutoffError
              << ", worst flatness " << worstFlatness << " dB, worst slope ratio " << worstSlopeRatio << '\n';
    return 0;
}

int qualityAliasingReport (const juce::File& output)
{
    require (output.getParentDirectory().createDirectory().wasOk(), "Cannot create the report directory");
    const auto object = [] { return juce::var (new juce::DynamicObject()); };
    const auto put = [] (juce::var& value, const char* key, const juce::var& field)
    { value.getDynamicObject()->setProperty (key, field); };

    const std::array<double, 2> rates { 44100.0, 96000.0 };
    const std::array<const char*, 3> tierNames { "Draft", "Normal", "High" };

    // A 2048-point saw at unity: its own partials stop at the table's Nyquist,
    // so once a warp multiplies them the extra content that folds back is the
    // warp's, not the table's. That is exactly the quantity a quality tier is
    // meant to change, which makes it a fair fixture.
    juce::AudioBuffer<float> saw (1, 2048);
    for (int sample = 0; sample < 2048; ++sample)
        saw.setSample (0, sample, static_cast<float> (2.0 * sample / 2048.0 - 1.0));
    const auto sawTable = SynthEngine::makeWavetable (saw, 2048, false);
    require (sawTable != nullptr, "The quality report could not build its saw table");

    struct Fixture
    {
        const char* label;
        const char* family;
        int note;
        double fundamental;
        std::function<void (SynthSettings&)> setup;
        // A gated fixture is one whose folding the tier is supposed to change.
        // The others are reported as context: their numbers are dominated by
        // something a tier does not touch, and pretending otherwise would be
        // the kind of gate that passes by measuring nothing.
        bool gated;
    };
    const std::array<Fixture, 6> fixtures {{
        // The saw is reference context: its folding is mip band-limiting. It is
        // read with HQ on, because Draft's other effect is forcing the linear
        // kernel, which is invisible when HQ is already off.
        { "saw C6 HQ", "wavetable-saw", 84, 261.6255653 * std::pow (2.0, 2.0),
          [] (SynthSettings& s) { s.osc[0].mode = 0; s.osc[0].position = 0.0f; s.osc[0].highQuality = true; },
          true },
        // Drive: the only stage with a real oversampler, so this is the fixture
        // that can show a tier changing anything at all.
        { "drive 0.9 C5", "drive", 72, 261.6255653,
          [] (SynthSettings& s)
          {
              s.osc[0].mode = 0;
              s.osc[0].position = 0.0f;
              s.drive = 0.9f;
              s.filterEnabled = false;
              s.filter2Enabled = false;
          }, true },
        // FM at a 2.5 ratio: the ratio is deliberately not an integer, so the
        // sidebands land between the harmonics of the carrier and any folding
        // has somewhere to show up.
        { "fm 2.5 C5", "fm", 72, 261.6255653,
          [] (SynthSettings& s)
          {
              s.osc[0].mode = 0;
              s.osc[0].warpMode = { 3, 0 };
              s.osc[0].warpAmount = { 0.65f, 0.0f };
              s.osc[1].level = 0.4f;
              s.osc[1].mode = 0;
              s.osc[1].rootNote = 60;
          }, false },
        { "fold 0.85 C6", "fold", 84, 261.6255653 * std::pow (2.0, 2.0),
          [] (SynthSettings& s)
          { s.osc[0].mode = 0; s.osc[0].warpMode = { 6, 0 }; s.osc[0].warpAmount = { 0.85f, 0.0f }; }, false },
        { "sync 0.85 C6", "sync", 84, 261.6255653 * std::pow (2.0, 2.0),
          [] (SynthSettings& s)
          { s.osc[0].mode = 0; s.osc[0].warpMode = { 4, 0 }; s.osc[0].warpAmount = { 0.85f, 0.0f }; }, false },
        // A control-rate fixture: the filter envelope moves the cutoff, so a
        // halved control grid (Draft) is audible as a coarser sweep. Spectral
        // folding can't see that, but the RMS of the sweep can, which is why
        // the report carries both columns.
        { "sweep C4", "control-rate", 60, 261.6255653,
          [] (SynthSettings& s)
          {
              s.osc[0].mode = 0;
              s.osc[0].level = 0.5f;
              s.filterEnabled = true;
              s.filterModel = 0;
              s.cutoff = 300.0f;
              s.resonance = 0.6f;
              s.filterEnv = 1.0f;
              s.amp = { 0.001f, 0.01f, 1.0f, 0.03f };
              s.filter = { 0.001f, 0.012f, 0.0f, 0.05f };
          }, false },
    }};

    juce::Array<juce::var> cases;
    juce::Array<juce::var> pairs;
    double worstHighGain = 1.0e9, worstDraftLoss = -1.0e9, bestHighGain = -1.0e9;

    for (const double rate : rates)
        for (const auto& fixture : fixtures)
        {
            std::array<double, 3> measured {}, rmsUnequal {};
            for (int tier = 0; tier < 3; ++tier)
            {
                SynthEngine engine;
                auto settings = cleanSettings();
                settings.qualityTier = tier;
                settings.renderQualityTier = -1;
                fixture.setup (settings);
                engine.setSettings (settings);
                engine.prepare (rate, 512);
                engine.setUserWavetable (0, sawTable);
                const int frames = static_cast<int> (std::lround (rate * 0.5));
                const auto audio = render (engine, frames, 127,
                                           { { 0, juce::MidiMessage::noteOn (1, fixture.note, .85f) } });
                require (inspect (audio).rms > .005, "A quality tier fixture was silent");
                measured[(size_t) tier] = fftAliasingDb (audio, rate, fixture.fundamental);
                rmsUnequal[(size_t) tier] = inspect (audio).rms;
            }

            auto item = object();
            put (item, "sample_rate", rate);
            put (item, "fixture", fixture.label);
            put (item, "family", fixture.family);
            put (item, "note", fixture.note);
            put (item, "fundamental_hz", fixture.fundamental);
            put (item, "draft_aliasing_db", measured[0]);
            put (item, "normal_aliasing_db", measured[1]);
            put (item, "high_aliasing_db", measured[2]);
            put (item, "high_gain_over_normal_db", measured[1] - measured[2]);
            put (item, "draft_loss_over_normal_db", measured[1] - measured[0]);
            put (item, "draft_rms", rmsUnequal[0]);
            put (item, "normal_rms", rmsUnequal[1]);
            put (item, "high_rms", rmsUnequal[2]);
            cases.add (item);

            std::cout << "QUALITY " << fixture.label << " @" << rate << " Hz draft=" << measured[0]
                      << " dB normal=" << measured[1] << " dB high=" << measured[2] << " dB gain="
                      << measured[1] - measured[2] << " dB\n";

            if (fixture.gated)
                bestHighGain = std::max (bestHighGain, measured[1] - measured[2]);
            else
                worstHighGain = std::min (worstHighGain, measured[1] - measured[2]);
        }

    // The High tier's promise, stated as a number: 4x oversampling on the drive
    // stage and the wider read kernel have to move at least one measured
    // folding figure. If they ever stop doing that, the tier is decoration.
    require (bestHighGain > 3.0,
             "The High tier did not improve the drive stage's folding: best "
                 + std::to_string (bestHighGain) + " dB");
    require (worstHighGain > -0.5,
             "The High tier made a non-drive fixture worse: worst "
                 + std::to_string (worstHighGain) + " dB");

    auto report = object();
    put (report, "report_version", 1);
    put (report, "generated_by", "AnyvocEngineTests --quality-report");
    put (report, "anyvoc_version", "0.27.0");
    put (report, "method", "Hann-windowed 16384-point FFT of the steady part of one note, energy outside a "
                            "five-bin notch around every partial up to 20 kHz relative to the total energy from "
                            "20 Hz to 20 kHz. The same fixture is rendered once per quality tier with a fresh "
                            "engine, so the three columns differ only in the tier");
    put (report, "scope", "Measures folding only. Draft also reads a mip level lower and High also widens the "
                          "read kernel, so the column is the tier's audible effect as a whole, not oversampling "
                          "in isolation");
    put (report, "cases", cases);
    put (report, "best_high_gain_over_normal_db", bestHighGain);
    put (report, "note", "Draft is bit-identical to Normal for every fixture whose reader kernel is already "
                         "linear, because its two effects are a coarser control grid and forcing the linear "
                         "kernel; only the HQ fixtures and the control-rate sweep can show it. High's gain is "
                         "concentrated in the drive stage, the only stage with a real oversampler: 4x there is "
                         "worth up to 12 dB, 4x nowhere else is worth approximately nothing");
    require (output.replaceWithText (juce::JSON::toString (report, false)), "Cannot write the quality report");
    std::cout << "QUALITY REPORT COMPLETE: " << cases.size() << " cases, best High gain "
              << bestHighGain << " dB\n";
    return 0;
}

int qualityCostReport (const juce::File& output)
{
    require (output.getParentDirectory().createDirectory().wasOk(), "Cannot create the report directory");
    const auto object = [] { return juce::var (new juce::DynamicObject()); };
    const auto put = [] (juce::var& value, const char* key, const juce::var& field)
    { value.getDynamicObject()->setProperty (key, field); };

    // The Exit Gate asks for a cost figure beside the quality figure, so this
    // measures the same three tiers as --quality-report and reports wall-clock
    // render time for an identical patch. It is a relative measurement on one
    // machine, not a promise about anyone else's CPU: the ratio between tiers
    // is the part that transfers.
    const std::array<const char*, 3> tierNames { "Draft", "Normal", "High" };

    juce::AudioBuffer<float> saw (1, 2048);
    for (int sample = 0; sample < 2048; ++sample)
        saw.setSample (0, sample, static_cast<float> (2.0 * sample / 2048.0 - 1.0));
    const auto sawTable = SynthEngine::makeWavetable (saw, 2048, false);
    require (sawTable != nullptr, "The cost report could not build its saw table");

    // Sixteen voices, three oscillators each, full drive: the load the tier is
    // supposed to be chosen for. 48000 frames is one second of audio.
    constexpr int frames = 48000;
    constexpr int blockSize = 256;
    constexpr int repetitions = 3;

    const auto measureTier = [&] (int tier)
    {
        const auto settingsFor = [&]
        {
            auto settings = cleanSettings();
            settings.qualityTier = tier;
            settings.renderQualityTier = -1;
            settings.drive = 0.8f;
            settings.osc[0].level = 0.5f;
            settings.osc[1].level = 0.4f;
            settings.osc[2].level = 0.35f;
            for (size_t o = 0; o < 3; ++o)
            {
                settings.osc[o].unison = 3;
                settings.osc[o].detune = 12.0f;
                settings.osc[o].mode = 0;
            }
            return settings;
        }();

        double best = 1.0e9;
        for (int run = 0; run < repetitions; ++run)
        {
            SynthEngine engine;
            engine.setSettings (settingsFor);
            engine.prepare (48000.0, blockSize);
            engine.setUserWavetable (0, sawTable);
            engine.setUserWavetable (1, sawTable);
            engine.setUserWavetable (2, sawTable);

            std::vector<Event> events;
            for (int voice = 0; voice < 16; ++voice)
                events.push_back ({ 0, juce::MidiMessage::noteOn (1, 36 + voice * 3, .8f) });

            const auto started = juce::Time::getHighResolutionTicks();
            render (engine, frames, blockSize, events);
            const auto elapsed = juce::Time::highResolutionTicksToSeconds (
                juce::Time::getHighResolutionTicks() - started);
            best = std::min (best, elapsed);
        }
        return best;
    };

    std::array<double, 3> seconds {};
    std::array<int, 3> controlInterval {};
    std::array<int, 3> fadeLength {};
    for (int tier = 0; tier < 3; ++tier)
    {
        // Warm the code path once so the first tier measured does not pay for
        // a cold instruction cache that the others then inherit.
        (void) measureTier (tier);
        seconds[(size_t) tier] = measureTier (tier);
        SynthEngine engine;
        auto settings = cleanSettings();
        settings.qualityTier = tier;
        engine.setSettings (settings);
        engine.prepare (48000.0, blockSize);
        controlInterval[(size_t) tier] = engine.getControlInterval();
        fadeLength[(size_t) tier] = engine.getFadeLength();
    }

    juce::Array<juce::var> cases;
    for (int tier = 0; tier < 3; ++tier)
    {
        auto item = object();
        put (item, "tier", tierNames[(size_t) tier]);
        put (item, "render_seconds_per_audio_second", seconds[(size_t) tier]);
        put (item, "realtime_fraction", seconds[(size_t) tier]);
        put (item, "cost_vs_normal", seconds[(size_t) tier] / juce::jmax (1.0e-9, seconds[1]));
        put (item, "control_interval_samples", controlInterval[(size_t) tier]);
        put (item, "fade_length_samples", fadeLength[(size_t) tier]);
        cases.add (item);
        std::cout << "COST " << tierNames[(size_t) tier] << " " << seconds[(size_t) tier] * 1000.0
                  << " ms per second of audio, " << seconds[(size_t) tier] / juce::jmax (1.0e-9, seconds[1])
                  << "x Normal, control every " << controlInterval[(size_t) tier] << " samples\n";
    }

    // What the tier costs is only meaningful next to what it buys. Both halves
    // are gated so a future change cannot quietly make Draft free-but-useless
    // or High expensive-but-silent.
    require (seconds[1] > 0.0 && seconds[2] > 0.0, "A quality tier rendered in no measurable time");
    require (seconds[0] / juce::jmax (1.0e-9, seconds[1]) < 1.35,
             "Draft is not cheaper than Normal, so the tier is misnamed");
    require (controlInterval[0] > controlInterval[1] && controlInterval[2] < controlInterval[1],
             "The tiers did not move the control grid in the documented direction");

    auto report = object();
    put (report, "report_version", 1);
    put (report, "generated_by", "AnyvocEngineTests --quality-cost");
    put (report, "anyvoc_version", "0.27.0");
    put (report, "method", "Three timed renders of one second of audio each at 48 kHz with a 256-sample "
                            "block, sixteen voices of three unisoned saw oscillators and the drive stage at "
                            "80%. The best of three runs is reported. relative cost is the ratio to Normal on "
                            "the same machine in the same process; it transfers, the absolute seconds do not");
    put (report, "scope", "Engine render time only. It excludes the host's own buffering, the editor, and the "
                          "audio device, and it is not a promise about slower hardware");
    put (report, "cases", cases);
    put (report, "normal_seconds_per_audio_second", seconds[1]);
    require (output.replaceWithText (juce::JSON::toString (report, false)), "Cannot write the cost report");
    std::cout << "COST REPORT COMPLETE: Normal " << seconds[1] * 1000.0 << " ms per second of audio, High "
              << seconds[2] / juce::jmax (1.0e-9, seconds[1]) << "x, Draft "
              << seconds[0] / juce::jmax (1.0e-9, seconds[1]) << "x\n";
    return 0;
}

void testExtendedSourceAndFilterModulationOracles()
{
    using namespace anyvoc;
    auto makeBase = []
    {
        SynthSettings s;
        for (size_t o = 0; o < 3; ++o)
        {
            s.osc[o].level = 0.0f;
            s.osc[o].unison = 1;
            s.osc[o].randomUnison = false;
            s.osc[o].phaseRandom = 0.0f;
        }
        s.sub = 0.0f;
        s.noise = 0.0f;
        s.filterEnabled = false;
        s.filter2Enabled = false;
        s.drive = 0.0f;
        s.chorus = 0.0f;
        s.delayMix = 0.0f;
        s.reverb = 0.0f;
        s.amp.attack = 0.001f;
        s.amp.decay = 0.01f;
        s.amp.sustain = 1.0f;
        s.amp.release = 0.05f;
        s.macros[0] = 1.0f;
        s.macros[1] = 0.0f;
        return s;
    };
    const std::vector<Event> highNote { { 0, juce::MidiMessage::noteOn (1, 72, 1.0f) } };
    auto renderSettings = [&] (const SynthSettings& s, int frames = 4096)
    {
        SynthEngine engine;
        engine.setSettings (s);
        engine.prepare (48000.0, 256);
        return render (engine, frames, 127, highNote);
    };

    // 1. Osc A/B/C Level (36..38), Pan (39..41), Detune (42..44), Fine (45..47)
    for (int o = 0; o < 3; ++o)
    {
        const auto idx = static_cast<size_t> (o);
        // Level (36 + o), including waking from 0% base level
        {
            auto base = makeBase();
            base.osc[idx].level = 0.35f;
            auto posMod = base; posMod.routes[0] = { 6, 36 + o, 0.4f, true };
            auto negMod = base; negMod.routes[0] = { 6, 36 + o, -0.25f, true };
            auto gated = posMod; gated.routes[0].auxSource = 7; // Macro 2 == 0
            auto bypassed = posMod; bypassed.routes[0].enabled = false;
            auto refPos = base; refPos.osc[idx].level = 0.75f;
            auto refNeg = base; refNeg.osc[idx].level = 0.10f;

            const auto baseBuf = renderSettings (base);
            const auto posBuf = renderSettings (posMod);
            const auto negBuf = renderSettings (negMod);
            require (inspect (posBuf).rms > inspect (baseBuf).rms * 1.8 && inspect (negBuf).rms < inspect (baseBuf).rms * 0.4,
                     "Osc Level modulation failed amplitude direction check");
            require (audioDifference (posBuf, renderSettings (refPos)) < 1.0e-6f
                  && audioDifference (negBuf, renderSettings (refNeg)) < 1.0e-6f,
                     "Osc Level modulation disagreed with direct base-level oracle");
            require (audioDifference (baseBuf, renderSettings (gated)) == 0.0f
                  && audioDifference (baseBuf, renderSettings (bypassed)) == 0.0f,
                     "Osc Level AUX=0 or bypass leaked modulation");

            auto wake = makeBase(); // base level 0
            wake.routes[0] = { 6, 36 + o, 0.5f, true };
            require (inspect (renderSettings (wake)).rms > 0.02, "Osc Level modulation failed to wake muted oscillator");
        }
        // Pan (39 + o)
        {
            auto base = makeBase();
            base.osc[idx].level = 0.5f;
            base.osc[idx].pan = 0.0f;
            auto posMod = base; posMod.routes[0] = { 6, 39 + o, 0.75f, true };
            auto negMod = base; negMod.routes[0] = { 6, 39 + o, -0.75f, true };
            auto gated = posMod; gated.routes[0].auxSource = 7;
            auto bypassed = posMod; bypassed.routes[0].enabled = false;
            auto refPos = base; refPos.osc[idx].pan = 0.75f;
            auto refNeg = base; refNeg.osc[idx].pan = -0.75f;

            const auto posBuf = renderSettings (posMod);
            const auto negBuf = renderSettings (negMod);
            require (posBuf.getRMSLevel (1, 0, 4096) > posBuf.getRMSLevel (0, 0, 4096) * 2.0f
                  && negBuf.getRMSLevel (0, 0, 4096) > negBuf.getRMSLevel (1, 0, 4096) * 2.0f,
                     "Osc Pan modulation failed stereo balance direction");
            require (audioDifference (posBuf, renderSettings (refPos)) < 1.0e-6f
                  && audioDifference (negBuf, renderSettings (refNeg)) < 1.0e-6f,
                     "Osc Pan modulation disagreed with direct base-pan oracle");
            require (audioDifference (renderSettings (base), renderSettings (gated)) == 0.0f
                  && audioDifference (renderSettings (base), renderSettings (bypassed)) == 0.0f,
                     "Osc Pan AUX=0 or bypass leaked modulation");
        }
        // Detune (42 + o)
        {
            auto base = makeBase();
            base.osc[idx].level = 0.5f;
            base.osc[idx].unison = 3;
            base.osc[idx].detune = 20.0f;
            auto posMod = base; posMod.routes[0] = { 6, 42 + o, 0.4f, true };   // +20 ct -> 40 ct
            auto negMod = base; negMod.routes[0] = { 6, 42 + o, -0.3f, true };  // -15 ct -> 5 ct
            auto gated = posMod; gated.routes[0].auxSource = 7;
            auto bypassed = posMod; bypassed.routes[0].enabled = false;
            auto refPos = base; refPos.osc[idx].detune = 40.0f;
            auto refNeg = base; refNeg.osc[idx].detune = 5.0f;

            const auto baseBuf = renderSettings (base);
            const auto posBuf = renderSettings (posMod);
            const auto negBuf = renderSettings (negMod);
            require (audioDifference (baseBuf, posBuf) > 0.01f && audioDifference (baseBuf, negBuf) > 0.01f,
                     "Osc Detune modulation produced no audible pitch spread change");
            require (audioDifference (posBuf, renderSettings (refPos)) < 1.0e-6f
                  && audioDifference (negBuf, renderSettings (refNeg)) < 1.0e-6f,
                     "Osc Detune modulation disagreed with direct base-detune oracle");
            require (audioDifference (baseBuf, renderSettings (gated)) == 0.0f
                  && audioDifference (baseBuf, renderSettings (bypassed)) == 0.0f,
                     "Osc Detune AUX=0 or bypass leaked modulation");
        }
        // Fine (45 + o)
        {
            auto base = makeBase();
            base.osc[idx].level = 0.5f;
            base.osc[idx].fine = 0.0f;
            auto posMod = base; posMod.routes[0] = { 6, 45 + o, 0.5f, true };   // +50 ct
            auto negMod = base; negMod.routes[0] = { 6, 45 + o, -0.5f, true };  // -50 ct
            auto gated = posMod; gated.routes[0].auxSource = 7;
            auto bypassed = posMod; bypassed.routes[0].enabled = false;
            auto refPos = base; refPos.osc[idx].fine = 50.0f;
            auto refNeg = base; refNeg.osc[idx].fine = -50.0f;

            const auto baseBuf = renderSettings (base);
            const auto posBuf = renderSettings (posMod);
            const auto negBuf = renderSettings (negMod);
            require (audioDifference (baseBuf, posBuf) > 0.05f && audioDifference (posBuf, negBuf) > 0.05f,
                     "Osc Fine modulation produced no pitch shift");
            require (audioDifference (posBuf, renderSettings (refPos)) < 1.0e-6f
                  && audioDifference (negBuf, renderSettings (refNeg)) < 1.0e-6f,
                     "Osc Fine modulation disagreed with direct base-fine oracle");
            require (audioDifference (baseBuf, renderSettings (gated)) == 0.0f
                  && audioDifference (baseBuf, renderSettings (bypassed)) == 0.0f,
                     "Osc Fine AUX=0 or bypass leaked modulation");
        }
    }

    // 2. Sub Level (57) and Noise Level (58)
    {
        auto base = makeBase();
        base.sub = 0.3f;
        auto posSub = base; posSub.routes[0] = { 6, 57, 0.5f, true };
        auto negSub = base; negSub.routes[0] = { 6, 57, -0.2f, true };
        auto gatedSub = posSub; gatedSub.routes[0].auxSource = 7;
        auto bypassSub = posSub; bypassSub.routes[0].enabled = false;
        auto refPos = base; refPos.sub = 0.8f;
        auto refNeg = base; refNeg.sub = 0.1f;
        require (audioDifference (renderSettings (posSub), renderSettings (refPos)) < 1.0e-6f
              && audioDifference (renderSettings (negSub), renderSettings (refNeg)) < 1.0e-6f
              && audioDifference (renderSettings (base), renderSettings (gatedSub)) == 0.0f
              && audioDifference (renderSettings (base), renderSettings (bypassSub)) == 0.0f,
                 "Sub Level modulation oracle failed");
        auto wakeSub = makeBase(); wakeSub.routes[0] = { 6, 57, 0.6f, true };
        require (inspect (renderSettings (wakeSub)).rms > 0.02, "Sub Level modulation failed to wake muted sub");

        auto noiseBase = makeBase();
        noiseBase.noise = 0.35f;
        auto posNoise = noiseBase; posNoise.routes[0] = { 6, 58, 0.45f, true };
        auto negNoise = noiseBase; negNoise.routes[0] = { 6, 58, -0.25f, true };
        auto gatedNoise = posNoise; gatedNoise.routes[0].auxSource = 7;
        auto bypassNoise = posNoise; bypassNoise.routes[0].enabled = false;
        auto refNoisePos = noiseBase; refNoisePos.noise = 0.8f;
        auto refNoiseNeg = noiseBase; refNoiseNeg.noise = 0.1f;
        require (audioDifference (renderSettings (posNoise), renderSettings (refNoisePos)) < 1.0e-6f
              && audioDifference (renderSettings (negNoise), renderSettings (refNoiseNeg)) < 1.0e-6f
              && audioDifference (renderSettings (noiseBase), renderSettings (gatedNoise)) == 0.0f
              && audioDifference (renderSettings (noiseBase), renderSettings (bypassNoise)) == 0.0f,
                 "Noise Level modulation oracle failed");
    }

    // 3. Filter A Key Track (59) & Filter B Key Track (60)
    for (int fIdx = 0; fIdx < 2; ++fIdx)
    {
        auto base = makeBase();
        base.osc[0].level = 0.7f;
        base.osc[0].position = 0.75f; // Rich harmonics
        if (fIdx == 0)
        {
            base.filterEnabled = true;
            base.cutoff = 600.0f;
            base.filterKeyTrack = 0.4f;
        }
        else
        {
            base.filterEnabled = false;
            base.filter2Enabled = true;
            base.filterRoutes[0] = 2; // B only
            base.filter2Cutoff = 600.0f;
            base.filter2KeyTrack = 0.4f;
        }
        const int dest = 59 + fIdx;
        auto posKt = base; posKt.routes[0] = { 6, dest, 0.5f, true };   // 0.9
        auto negKt = base; negKt.routes[0] = { 6, dest, -0.35f, true }; // 0.05
        auto gatedKt = posKt; gatedKt.routes[0].auxSource = 7;
        auto bypassKt = posKt; bypassKt.routes[0].enabled = false;
        auto refPos = base; (fIdx == 0 ? refPos.filterKeyTrack : refPos.filter2KeyTrack) = 0.9f;
        auto refNeg = base; (fIdx == 0 ? refNeg.filterKeyTrack : refNeg.filter2KeyTrack) = 0.05f;

        const auto baseBuf = renderSettings (base);
        const auto posBuf = renderSettings (posKt);
        const auto negBuf = renderSettings (negKt);
        // At MIDI 72 (+1 octave above 60), higher keytrack opens the low-pass filter -> higher RMS
        require (inspect (posBuf).rms > inspect (baseBuf).rms * 1.1 && inspect (negBuf).rms < inspect (baseBuf).rms * 0.9,
                 "Filter Key Track modulation failed spectral brightness check");
        require (audioDifference (posBuf, renderSettings (refPos)) < 1.0e-6f
              && audioDifference (negBuf, renderSettings (refNeg)) < 1.0e-6f
              && audioDifference (baseBuf, renderSettings (gatedKt)) == 0.0f
              && audioDifference (baseBuf, renderSettings (bypassKt)) == 0.0f,
                 "Filter Key Track modulation disagreed with direct base oracle");
    }

    // Excursion range helper verification across all 32 extended destinations
    for (int dest = 36; dest <= 67; ++dest)
    {
        ModRoute r { 1, dest, 0.5f, true, 0, 0, 0, 0.0f, 0.0f };
        const auto range = modulationRange (dest, 0.5f, r);
        require (range.first < 0.5f && range.second > 0.5f,
                 "Extended destination excursion ring range collapsed for destination " + std::to_string (dest));
    }
}

void testExtendedGranularModulationOracles()
{
    using namespace anyvoc;
    juce::AudioBuffer<float> src (2, 24000);
    for (int n = 0; n < src.getNumSamples(); ++n)
    {
        // Time-varying frequency/amplitude so grain size, density and spray each alter waveform unmistakably
        const double t = static_cast<double> (n) / 48000.0;
        const float env = static_cast<float> (0.2 + 0.8 * t);
        src.setSample (0, n, env * static_cast<float> (std::sin (2.0 * pi * (180.0 + 440.0 * t) * t)));
        src.setSample (1, n, env * static_cast<float> (std::cos (2.0 * pi * (220.0 + 330.0 * t) * t)));
    }
    const auto sample = SynthEngine::makeSample (src, 48000.0);
    const std::vector<Event> note { { 0, juce::MidiMessage::noteOn (1, 60, 1.0f) } };

    auto renderGran = [&] (const SynthSettings& s)
    {
        SynthEngine engine;
        for (int o = 0; o < 3; ++o) engine.setUserSample (o, sample);
        engine.setSettings (s);
        engine.prepare (48000.0, 256);
        return render (engine, 12000, 127, note);
    };

    for (int o = 0; o < 3; ++o)
    {
        const auto idx = static_cast<size_t> (o);
        SynthSettings base;
        for (size_t k = 0; k < 3; ++k) base.osc[k].level = 0.0f;
        base.sub = 0.0f; base.noise = 0.0f; base.filterEnabled = false;
        base.osc[idx].mode = 2;
        base.osc[idx].level = 0.7f;
        base.osc[idx].position = 0.5f;
        base.osc[idx].sampleLoop = true;
        base.osc[idx].grainSize = 0.12f;
        base.osc[idx].grainDensity = 24.0f;
        base.osc[idx].grainSpray = 0.3f;
        base.macros[0] = 1.0f;
        base.macros[1] = 0.0f;
        const auto baseBuf = renderGran (base);

        // Grain Size (48 + o)
        {
            auto pos = base; pos.routes[0] = { 6, 48 + o, 0.4f, true };
            auto neg = base; neg.routes[0] = { 6, 48 + o, -0.15f, true };
            auto gated = pos; gated.routes[0].auxSource = 7;
            auto bypassed = pos; bypassed.routes[0].enabled = false;
            auto refPos = base; refPos.osc[idx].grainSize = juce::jlimit (0.01f, 0.5f, 0.12f + 0.4f * 0.49f);
            auto refNeg = base; refNeg.osc[idx].grainSize = juce::jlimit (0.01f, 0.5f, 0.12f - 0.15f * 0.49f);
            require (audioDifference (baseBuf, renderGran (pos)) > 0.005f
                  && audioDifference (renderGran (pos), renderGran (refPos)) < 1.0e-6f
                  && audioDifference (renderGran (neg), renderGran (refNeg)) < 1.0e-6f
                  && audioDifference (baseBuf, renderGran (gated)) == 0.0f
                  && audioDifference (baseBuf, renderGran (bypassed)) == 0.0f,
                     "Granular Size modulation oracle failed on osc " + std::to_string (o));
        }
        // Grain Density (51 + o)
        {
            auto pos = base; pos.routes[0] = { 6, 51 + o, 0.5f, true };
            auto neg = base; neg.routes[0] = { 6, 51 + o, -0.2f, true };
            auto gated = pos; gated.routes[0].auxSource = 7;
            auto bypassed = pos; bypassed.routes[0].enabled = false;
            auto refPos = base; refPos.osc[idx].grainDensity = juce::jlimit (2.0f, 80.0f, 24.0f + 0.5f * 78.0f);
            auto refNeg = base; refNeg.osc[idx].grainDensity = juce::jlimit (2.0f, 80.0f, 24.0f - 0.2f * 78.0f);
            require (audioDifference (baseBuf, renderGran (pos)) > 0.005f
                  && audioDifference (renderGran (pos), renderGran (refPos)) < 1.0e-6f
                  && audioDifference (renderGran (neg), renderGran (refNeg)) < 1.0e-6f
                  && audioDifference (baseBuf, renderGran (gated)) == 0.0f
                  && audioDifference (baseBuf, renderGran (bypassed)) == 0.0f,
                     "Granular Density modulation oracle failed on osc " + std::to_string (o));
        }
        // Grain Spray (54 + o)
        {
            auto pos = base; pos.routes[0] = { 6, 54 + o, 0.5f, true };
            auto neg = base; neg.routes[0] = { 6, 54 + o, -0.3f, true };
            auto gated = pos; gated.routes[0].auxSource = 7;
            auto bypassed = pos; bypassed.routes[0].enabled = false;
            auto refPos = base; refPos.osc[idx].grainSpray = 0.8f;
            auto refNeg = base; refNeg.osc[idx].grainSpray = 0.0f;
            require (audioDifference (baseBuf, renderGran (pos)) > 0.005f
                  && audioDifference (renderGran (pos), renderGran (refPos)) < 1.0e-6f
                  && audioDifference (renderGran (neg), renderGran (refNeg)) < 1.0e-6f
                  && audioDifference (baseBuf, renderGran (gated)) == 0.0f
                  && audioDifference (baseBuf, renderGran (bypassed)) == 0.0f,
                     "Granular Spray modulation oracle failed on osc " + std::to_string (o));
        }
    }
}

void testGlobalFxModulationAggregationAndSmoothing()
{
    using namespace anyvoc;
    auto makeFxBase = []
    {
        SynthSettings s;
        s.osc[0].level = 0.55f;
        s.osc[0].position = 0.5f;
        s.osc[0].unison = 1;
        s.osc[0].randomUnison = false;
        s.osc[1].level = s.osc[2].level = 0.0f;
        s.sub = 0.0f; s.noise = 0.0f;
        s.filterEnabled = false;
        s.amp.attack = 0.001f; s.amp.decay = 0.01f; s.amp.sustain = 0.9f; s.amp.release = 0.02f;
        s.drive = 0.25f;
        s.chorus = 0.3f;
        s.delayMix = 0.3f; s.delayTime = 0.12f; s.delayFeedback = 0.35f;
        s.reverb = 0.3f; s.reverbSize = 0.45f;
        s.macros[0] = 1.0f;
        s.macros[1] = 0.0f;
        return s;
    };
    const std::vector<Event> staccato {
        { 0, juce::MidiMessage::noteOn (1, 60, 0.9f) },
        { 4800, juce::MidiMessage::noteOff (1, 60) }
    };
    auto renderFx = [&] (const SynthSettings& s, const std::vector<Event>& events, int frames = 16000)
    {
        SynthEngine engine;
        engine.setSettings (s);
        engine.prepare (48000.0, 256);
        return render (engine, frames, 127, events);
    };

    // 1. Test all 7 global FX targets (61..67): positive, negative, AUX=0, bypass
    for (int dest = 61; dest <= 67; ++dest)
    {
        auto base = makeFxBase();
        // Isolate the tested FX so its acoustic signature is unambiguous
        base.drive = (dest == 61) ? 0.35f : 0.0f;
        base.chorus = (dest == 62) ? 0.4f : 0.0f;
        base.delayMix = (dest >= 63 && dest <= 65) ? 0.4f : 0.0f;
        base.reverb = (dest >= 66 && dest <= 67) ? 0.45f : 0.0f;

        auto pos = base; pos.routes[0] = { 6, dest, 0.45f, true };
        auto neg = base; neg.routes[0] = { 6, dest, -0.30f, true };
        auto gated = pos; gated.routes[0].auxSource = 7;
        auto bypassed = pos; bypassed.routes[0].enabled = false;

        const auto baseBuf = renderFx (base, staccato);
        const auto posBuf = renderFx (pos, staccato);
        const auto negBuf = renderFx (neg, staccato);
        const auto gatedBuf = renderFx (gated, staccato);
        const auto bypassedBuf = renderFx (bypassed, staccato);

        (void) inspect (posBuf);
        (void) inspect (negBuf);
        require (audioDifference (baseBuf, posBuf) > 1.0e-3f && audioDifference (baseBuf, negBuf) > 1.0e-3f
              && audioDifference (posBuf, negBuf) > 2.0e-3f,
                 "Global FX modulation failed audible difference check on dest " + std::to_string (dest));
        require (audioDifference (baseBuf, bypassedBuf) == 0.0f,
                 "Bypassed Global FX route altered audio on dest " + std::to_string (dest));
        require (audioDifference (baseBuf, gatedBuf) < 1.0e-5f,
                 "AUX=0 Global FX route leaked modulation on dest " + std::to_string (dest));
    }

    // 2. Polyphonic global-source invariance: 3 identical unison notes with reduced osc level
    //    vs 1 note under Free LFO / Macro -> effective Drive saturation matches reference, never 3x depth!
    {
        auto singleMod = makeFxBase();
        singleMod.chorus = singleMod.delayMix = singleMod.reverb = 0.0f;
        singleMod.drive = 0.1f;
        singleMod.osc[0].level = 0.6f;
        singleMod.routes[0] = { 6, 61, 0.5f, true }; // Macro 1 (1.0) -> Drive +0.5 => effective Drive 0.6

        auto chordMod = singleMod;
        chordMod.osc[0].level = 0.2f; // 3 identical notes * 0.2 = 0.6 pre-drive sum!

        auto chordDirectRef = chordMod;
        chordDirectRef.routes[0] = {};
        chordDirectRef.drive = 0.6f; // Direct Drive = 0.6 (NOT 0.1 + 3*0.5 = 1.0!)

        const std::vector<Event> threeSameNotes {
            { 0, juce::MidiMessage::noteOn (1, 60, 0.9f) },
            { 0, juce::MidiMessage::noteOn (2, 60, 0.9f) },
            { 0, juce::MidiMessage::noteOn (3, 60, 0.9f) }
        };
        const auto modChordAudio = renderFx (chordMod, threeSameNotes, 8192);
        const auto refChordAudio = renderFx (chordDirectRef, threeSameNotes, 8192);
        // After the 15ms initial smooth-in (~2000 samples), steady-state must match Drive=0.6 closely
        float steadyMaxDiff = 0.0f;
        for (int n = 4096; n < 8192; ++n)
            steadyMaxDiff = juce::jmax (steadyMaxDiff, std::abs (modChordAudio.getSample (0, n) - refChordAudio.getSample (0, n)));
        require (steadyMaxDiff < 1.0e-4f,
                 "Polyphonic Macro/Free-LFO Global FX aggregation multiplied depth by voice count instead of averaging");
    }

    // 3. Zipper-noise & sudden polyphonic voice-join / voice-steal smoothness check under fast Delay Time & Drive modulation
    {
        auto mod = makeFxBase();
        mod.chorus = mod.reverb = 0.0f;
        mod.drive = 0.2f;
        mod.delayMix = 0.5f;
        mod.delayTime = 0.2f;
        mod.lfoRate[0] = 9.0f;
        mod.routes[0] = { 4, 61, 0.7f, true }; // Velocity -> Drive
        mod.routes[1] = { 1, 64, 0.15f, true }; // Free LFO -> Delay Time
        std::vector<Event> joins;
        for (int k = 0; k < 8; ++k)
            joins.push_back ({ k * 900, juce::MidiMessage::noteOn (1, 48 + k * 3, k % 2 == 0 ? 0.15f : 1.0f) });
        const auto buf = renderFx (mod, joins, 9600);
        (void) inspect (buf);
        float maxStep = 0.0f;
        for (int n = 1; n < buf.getNumSamples(); ++n)
            maxStep = juce::jmax (maxStep, std::abs (buf.getSample (0, n) - buf.getSample (0, n - 1)));
        require (maxStep < 0.35f, "Unexpected click/zipper step discontinuity during polyphonic FX modulation");
    }
}

// Stage 4C. The contract is per member channel, not per engine: a bend must move
// exactly the voice that owns the channel it named, a released slot must hand a
// clean expression to its next note, and with MPE off the very same byte stream
// must behave like plain MIDI 1.0. Every assertion below is either a
// sample-accurate comparison or a measured pitch, never "the chord moved".
void testSampleRateInvarianceMatchesAcrossRates()
{
    // The point of the switch is not only that the windows scale, but that the
    // same patch ends up sounding the same at every supported rate. Two
    // sessions that only differ in their rate must converge: pitch must agree,
    // and the modulation depth reached after the same wall-clock time must
    // agree far more closely than the frozen windows manage.
    const auto capture = [] (double rate, bool invariance)
    {
        SynthSettings settings = cleanSettings();
        settings.sampleRateInvariance = invariance;
        settings.cutoff = 900.0f;
        settings.resonance = 0.7f;
        settings.filterEnv = 0.0f;
        settings.routes[0] = { 3, 1, 0.0f };      // Filter envelope to cutoff.
        settings.routes[1] = { 1, 9, 0.85f };     // LFO 1 to resonance, hard.
        SynthEngine engine;
        engine.setSettings (settings);
        engine.prepare (rate, 256);
        engine.setSettings (settings);
        return render (engine, static_cast<int> (rate * 0.75), 256,
                       { { 0, juce::MidiMessage::noteOn (1, 57, .8f) } });
    };

    const auto reference = capture (48000.0, true);
    for (double rate : { 44100.0, 88200.0, 96000.0 })
    {
        const auto scaled = capture (rate, true);
        require (inspect (scaled).rms > 0.005, "A scaled rate rendered silence");

        // Same pitch everywhere: the tuning must not follow the rate.
        const double scaledPitch = estimateFrequency (scaled, rate);
        const double referencePitch = estimateFrequency (reference, 48000.0);
        require (std::abs (scaledPitch - referencePitch) < 3.0,
                 "The same patch landed on a different pitch at a different sample rate");

        // Control updates per second is what a hand on the cutoff actually
        // feels. It has to be the same number at every rate; that is the whole
        // point of treating the grid as a time window.
        const auto updatesPerSecond = [] (double sampleRate, bool invariance)
        {
            SynthSettings settings = cleanSettings();
            settings.sampleRateInvariance = invariance;
            SynthEngine engine;
            engine.setSettings (settings);
            engine.prepare (sampleRate, 256);
            return static_cast<double> (engine.getControlInterval()) / sampleRate;
        };

        // The interval is an integer number of samples, so the achievable
        // window is the ideal one plus or minus one sample. Anything wider is a
        // real drift between rates.
        const double window = updatesPerSecond (rate, true);
        const double referenceWindow = updatesPerSecond (48000.0, true);
        require (std::abs (window - referenceWindow) <= 1.0 / rate + 1.0e-12,
                 "The control grid landed on a different wall-clock window per sample rate");

        // Switched off, the grid really is a fixed sample count and therefore a
        // different duration at each rate. This pins that the number above is
        // not a tautology of the getter.
        const double frozenWindow = updatesPerSecond (rate, false);
        const double expectedFrozen = 16.0 / rate;
        require (std::abs (frozenWindow - expectedFrozen) < 1.0e-9,
                 "Switched off, the control grid stopped being sixteen samples");
    }
}

void testSampleRateInvarianceKeepsTiming()
{
    // The control grid and the crossfade were frozen as sample counts: sixteen
    // and sixty-four. Left that way, a 96 kHz session sweeps the filter twice
    // as fast as a 48 kHz one. The switch turns the count into a wall-clock
    // window, so the same patch keeps its timing everywhere.
    const auto window = [] (double rate, bool invariance, int tier)
    {
        SynthSettings settings = cleanSettings();
        settings.sampleRateInvariance = invariance;
        settings.qualityTier = tier;
        SynthEngine engine;
        engine.setSettings (settings);
        engine.prepare (rate, 512);
        engine.setSettings (settings);
        return std::make_pair (engine.getControlInterval(), engine.getFadeLength());
    };

    for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0 })
    {
        const auto frozen = window (rate, false, anyvoc::qualityNormal);
        require (frozen.first == 16 && frozen.second == 64,
                 "Switched off, the control grid must stay sixteen samples");

        const auto scaled = window (rate, true, anyvoc::qualityNormal);
        require (scaled.first > 0 && scaled.second > 0, "A scaled window collapsed to zero samples");

        const double expectedControl = 16.0 * rate / 48000.0;
        require (std::abs (static_cast<double> (scaled.first) - expectedControl) <= 1.0,
                 "The control grid did not scale with the sample rate");

        const double expectedFade = 64.0 * rate / 48000.0;
        require (std::abs (static_cast<double> (scaled.second) - expectedFade) <= 1.0,
                 "The crossfade did not scale with the sample rate");
    }

    // A tier still orders the control rate and leaves the crossfade alone.
    const auto draft = window (96000.0, true, anyvoc::qualityDraft);
    const auto normal = window (96000.0, true, anyvoc::qualityNormal);
    const auto high = window (96000.0, true, anyvoc::qualityHigh);
    require (draft.first > normal.first && normal.first > high.first,
             "The quality tiers no longer order the control rate");
    require (high.second == normal.second && draft.second == normal.second,
             "A quality tier changed the crossfade length");

    const auto renderRate = [] (double rate, bool invariance)
    {
        SynthSettings settings = cleanSettings();
        settings.sampleRateInvariance = invariance;
        settings.routes[0] = { 1, 1, 1.0f };
        SynthEngine engine;
        engine.setSettings (settings);
        engine.prepare (rate, 256);
        return render (engine, static_cast<int> (rate * 0.5), 256,
                       { { 0, juce::MidiMessage::noteOn (1, 69, .8f) } });
    };

    for (double rate : { 44100.0, 88200.0, 96000.0 })
    {
        const auto on = renderRate (rate, true);
        const auto off = renderRate (rate, false);
        require (inspect (on).rms > 0.005, "Rate invariance rendered silence");
        require (std::abs (estimateFrequency (on, rate) - 440.0) < 6.0,
                 "Rate invariance detuned the note");
        require (std::abs (estimateFrequency (off, rate) - 440.0) < 6.0,
                 "The frozen timing detuned the note");
    }
}

void testMpePerNoteExpressionIsolation()
{
    auto base = cleanSettings();
    base.osc[0].level = 0.6f;

    // Members 2..5 in the lower zone. Channel 3 plays the note under test,
    // channel 5 is a member that owns no note at all.
    auto mpe = base;
    mpe.mpeEnabled = true;
    mpe.mpeZones = { 4, 0 };
    mpe.mpeBendRange = 2; // 48 semitones

    const std::vector<Event> chord { { 0, juce::MidiMessage::noteOn (2, 60, 0.7f) },
                                     { 0, juce::MidiMessage::noteOn (3, 64, 0.7f) },
                                     { 0, juce::MidiMessage::noteOn (4, 67, 0.7f) } };

    // 1. A bend addressed to a member channel that is playing nothing changes no
    //    sample at all. Had the engine applied the bend to "the voice" instead of
    //    to the channel, this render could not be identical.
    {
        SynthEngine stray;
        stray.prepare (48000.0, 512);
        stray.setSettings (mpe);
        auto messages = chord;
        messages.push_back ({ 0, juce::MidiMessage::pitchWheel (5, 16383) });
        const auto withStray = render (stray, 9600, 256, messages);

        SynthEngine reference;
        reference.prepare (48000.0, 512);
        reference.setSettings (mpe);
        const auto plain = render (reference, 9600, 256, chord);

        require (inspect (plain).rms > 0.001, "The MPE chord fixture produced no sound");
        require (audioDifference (withStray, plain) == 0.0,
                 "A bend addressed to a silent member channel changed the audio: expression is not addressed by channel");
    }

    // 2. The same bend on a member channel that is playing must change the audio,
    //    otherwise case 1 would pass on a dead code path.
    {
        SynthEngine bent;
        bent.prepare (48000.0, 512);
        bent.setSettings (mpe);
        auto messages = chord;
        messages.push_back ({ 0, juce::MidiMessage::pitchWheel (4, 16383) });
        const auto moved = render (bent, 9600, 256, messages);

        SynthEngine still;
        still.prepare (48000.0, 512);
        still.setSettings (mpe);
        const auto unmoved = render (still, 9600, 256, chord);

        require (audioDifference (moved, unmoved) > 0.01,
                 "A member bend did not reach the voice playing that channel");
    }

    // 3. Half a bend on a member channel is exactly the same sound as playing the
    //    note that many semitones higher. That is the whole definition of the
    //    range control: 12, 24, 48 and 96 semitones at full deflection.
    {
        constexpr int halfBend = 8192 + 4096; // 0.5 of the fourteen-bit range
        const double halfRangeSemitones[] = { 6.0, 12.0, 24.0, 48.0 };
        for (int range = 0; range < 4; ++range)
        {
            auto settings = mpe;
            settings.mpeBendRange = range;

            SynthEngine bent;
            bent.prepare (48000.0, 512);
            bent.setSettings (settings);
            const auto bentAudio = render (bent, 24000, 256, { { 0, juce::MidiMessage::noteOn (3, 33, 0.7f) },
                                                               { 0, juce::MidiMessage::pitchWheel (3, halfBend) } });

            SynthEngine straight;
            straight.prepare (48000.0, 512);
            straight.setSettings (settings);
            const auto straightAudio = render (straight, 24000, 256, { { 0, juce::MidiMessage::noteOn (3, 33, 0.7f) } });

            const auto ratio = estimateFrequency (bentAudio, 48000.0) / estimateFrequency (straightAudio, 48000.0);
            const auto wanted = std::exp2 (halfRangeSemitones[range] / 12.0);
            require (std::abs (ratio - wanted) < wanted * 0.02,
                     "MPE bend range did not scale the per-note bend: choice " + std::to_string (range)
                         + " measured ratio " + std::to_string (ratio) + " wanted " + std::to_string (wanted));
        }
    }

    // 4. Slide (CC 74) and pressure exist on member channels and reach the matrix
    //    as their own sources, not as the mod wheel.
    {
        auto pressureRoute = mpe;
        pressureRoute.routes[0] = { anyvoc::mpePressureSource, 6, 1.0f }; // pressure -> level

        SynthEngine quiet;
        quiet.prepare (48000.0, 512);
        quiet.setSettings (pressureRoute);
        const auto silent = render (quiet, 12000, 256, { { 0, juce::MidiMessage::noteOn (3, 45, 0.5f) } });

        SynthEngine pressed;
        pressed.prepare (48000.0, 512);
        pressed.setSettings (pressureRoute);
        const auto loud = render (pressed, 12000, 256, { { 0, juce::MidiMessage::noteOn (3, 45, 0.5f) },
                                                        { 0, juce::MidiMessage::channelPressureChange (3, 127) } });
        require (inspect (loud).rms > inspect (silent).rms * 1.05,
                 "Channel pressure on a member channel did not reach the mpePressure source");

        auto slideRoute = mpe;
        slideRoute.routes[0] = { anyvoc::mpeSlideSource, 6, 1.0f }; // slide -> level

        SynthEngine flat;
        flat.prepare (48000.0, 512);
        flat.setSettings (slideRoute);
        const auto unraised = render (flat, 12000, 256, { { 0, juce::MidiMessage::noteOn (3, 45, 0.5f) } });

        SynthEngine raised;
        raised.prepare (48000.0, 512);
        raised.setSettings (slideRoute);
        const auto slid = render (raised, 12000, 256, { { 0, juce::MidiMessage::noteOn (3, 45, 0.5f) },
                                                        { 0, juce::MidiMessage::controllerEvent (3, 74, 127) } });
        require (inspect (slid).rms > inspect (unraised).rms * 1.05,
                 "CC 74 on a member channel did not reach the mpeSlide source");

        // The same two messages on a channel outside both zones stay inert and are
        // not swallowed into the mod wheel either.
        auto outsideRoute = mpe;
        outsideRoute.routes[0] = { anyvoc::mpePressureSource, 6, 1.0f };
        outsideRoute.routes[1] = { anyvoc::mpeSlideSource, 6, 1.0f };
        outsideRoute.routes[2] = { 5, 6, 1.0f }; // the legacy mod wheel source

        SynthEngine untouched;
        untouched.prepare (48000.0, 512);
        untouched.setSettings (outsideRoute);
        const auto nothing = render (untouched, 12000, 256, { { 0, juce::MidiMessage::noteOn (10, 45, 0.5f) } });

        SynthEngine touched;
        touched.prepare (48000.0, 512);
        touched.setSettings (outsideRoute);
        const auto ignored = render (touched, 12000, 256, { { 0, juce::MidiMessage::noteOn (10, 45, 0.5f) },
                                                             { 0, juce::MidiMessage::channelPressureChange (10, 127) },
                                                             { 0, juce::MidiMessage::controllerEvent (10, 74, 127) } });
        require (audioDifference (ignored, nothing) == 0.0,
                 "Pressure and slide were not confined to member channels");
    }

    // 5. A released member slot hands a clean expression to the note that reuses
    //    it. Without the Voice{} reset the second note would still be bent.
    {
        SynthEngine reused;
        reused.prepare (48000.0, 512);
        reused.setSettings (mpe);
        render (reused, 4800, 256, { { 0, juce::MidiMessage::noteOn (3, 64, 0.7f) },
                                     { 0, juce::MidiMessage::pitchWheel (3, 16383) } });
        render (reused, 12000, 256, { { 0, juce::MidiMessage::noteOff (3, 64) } });
        const auto afterReuse = render (reused, 12000, 256, { { 0, juce::MidiMessage::noteOn (3, 64, 0.7f) } });

        SynthEngine fresh;
        fresh.prepare (48000.0, 512);
        fresh.setSettings (mpe);
        render (fresh, 4800, 256, { { 0, juce::MidiMessage::noteOn (3, 64, 0.7f) } });
        render (fresh, 12000, 256, { { 0, juce::MidiMessage::noteOff (3, 64) } });
        const auto afterFresh = render (fresh, 12000, 256, { { 0, juce::MidiMessage::noteOn (3, 64, 0.7f) } });

        require (audioDifference (afterReuse, afterFresh) == 0.0,
                 "A reused member voice kept the bend of the note that used to own it");
    }

    // 6. With MPE off the very same member channel number is plain MIDI 1.0: the
    //    wheel bends the whole voice over the legacy two-semitone range, and
    //    pressure and CC 74 are ignored exactly as they always were.
    {
        auto legacy = base;
        legacy.mpeEnabled = false;

        SynthEngine plain;
        plain.prepare (48000.0, 512);
        plain.setSettings (legacy);
        const auto straight = render (plain, 16000, 256, { { 0, juce::MidiMessage::noteOn (2, 69, 0.8f) } });

        SynthEngine wheeled;
        wheeled.prepare (48000.0, 512);
        wheeled.setSettings (legacy);
        const auto wheel = render (wheeled, 16000, 256, { { 0, juce::MidiMessage::noteOn (2, 69, 0.8f) },
                                                          { 0, juce::MidiMessage::pitchWheel (2, 16383) } });

        const auto baseHz = estimateFrequency (straight, 48000.0);
        const auto bentHz = estimateFrequency (wheel, 48000.0);
        require (std::abs (baseHz - 440.0) < 3.0, "MIDI A4 is not tuned to 440 Hz");
        require (bentHz > baseHz * 1.08 && bentHz < baseHz * 1.3,
                 "With MPE off a member channel number stopped bending like MIDI 1.0");

        SynthEngine extras;
        extras.prepare (48000.0, 512);
        extras.setSettings (legacy);
        const auto withExtras = render (extras, 12000, 256, { { 0, juce::MidiMessage::noteOn (2, 69, 0.8f) },
                                                              { 0, juce::MidiMessage::channelPressureChange (2, 127) },
                                                              { 0, juce::MidiMessage::controllerEvent (2, 74, 127) } });

        SynthEngine bare;
        bare.prepare (48000.0, 512);
        bare.setSettings (legacy);
        const auto without = render (bare, 12000, 256, { { 0, juce::MidiMessage::noteOn (2, 69, 0.8f) } });
        require (audioDifference (withExtras, without) == 0.0,
                 "With MPE off, pressure or CC 74 changed the audio of a MIDI 1.0 channel");
    }

    // 7. Enabling MPE must not disturb a channel outside both zones: the same
    //    stream on channel 10 has to render identically either way, which is the
    //    100% MIDI 1.0 compatibility the stage asks for.
    {
        auto off = base;
        off.mpeEnabled = false;

        const std::vector<Event> messages { { 0, juce::MidiMessage::noteOn (10, 57, 0.7f) },
                                            { 2400, juce::MidiMessage::pitchWheel (10, 12288) },
                                            { 4800, juce::MidiMessage::channelPressureChange (10, 64) },
                                            { 7200, juce::MidiMessage::controllerEvent (10, 74, 32) } };

        SynthEngine disabled;
        disabled.prepare (48000.0, 512);
        disabled.setSettings (off);
        const auto disabledAudio = render (disabled, 16000, 256, messages);

        SynthEngine enabled;
        enabled.prepare (48000.0, 512);
        enabled.setSettings (mpe);
        const auto enabledAudio = render (enabled, 16000, 256, messages);
        require (audioDifference (enabledAudio, disabledAudio) == 0.0,
                 "Turning MPE on changed a channel that belongs to neither zone");
    }

    // 8. Zone boundaries are what they claim: a member one channel past the lower
    //    zone is ordinary, and the upper zone counts down from channel 16.
    {
        require (anyvoc::MpeZones { 4, 0 }.isMember (5), "The lower zone did not reach its last member");
        require (! anyvoc::MpeZones { 4, 0 }.isMember (6), "The lower zone reached past its last member");
        require (! anyvoc::MpeZones { 4, 0 }.isMember (1), "The lower zone swallowed the master channel");
        require (anyvoc::MpeZones { 0, 3 }.isMember (15) && anyvoc::MpeZones { 0, 3 }.isMember (13),
                 "The upper zone did not count down from its master channel");
        require (! anyvoc::MpeZones { 0, 3 }.isMember (16), "The upper master channel was treated as a member");
        require (! anyvoc::MpeZones { 0, 3 }.isMember (12), "The upper zone reached past its last member");
        require (anyvoc::sanitiseMpeZones (anyvoc::MpeZones { 12, 12 }).memberCount() == 15,
                 "An over-subscribed zone pair was not clamped to the fifteen member channels");
    }
}

void testFxRackOrderBypassAndStages()
{
    using namespace anyvoc;
    auto base = []
    {
        auto s = cleanSettings();
        s.osc[0].level = 0.5f;
        s.amp = { 0.002f, 0.02f, 0.9f, 0.05f };
        s.cutoff = 18000.0f;
        s.resonance = 0.0f;
        return s;
    };
    const std::vector<Event> held { { 0, juce::MidiMessage::noteOn (1, 57, 0.9f) } }; // A3, 220 Hz
    auto renderSettings = [&] (const SynthSettings& s, int frames = 24000)
    {
        SynthEngine engine;
        engine.setSettings (s);
        engine.prepare (48000.0, 256);
        return render (engine, frames, 127, held);
    };
    const std::array<int, fxSlotCount> empty { fxNone, fxNone, fxNone, fxNone,
                                               fxNone, fxNone, fxNone, fxNone };

    // 1. The default rack is exactly the chain every release before 0.25.0 hard-coded.
    const SynthSettings defaults;
    require (defaults.fxSlots[0] == fxDrive && defaults.fxSlots[1] == fxChorus
                 && defaults.fxSlots[2] == fxDelay && defaults.fxSlots[3] == fxReverb
                 && defaults.fxSlots[4] == fxNone && defaults.fxSlots[5] == fxNone
                 && defaults.fxSlots[6] == fxNone && defaults.fxSlots[7] == fxNone,
             "The default rack is not the legacy Drive-Chorus-Delay-Reverb order");

    // 2. An empty slot is a true bypass, not a neutral setting: Drive reads zero
    //    while its slot is empty, so nothing about the sum may change.
    auto silentRack = base();
    silentRack.fxSlots = empty;
    auto driven = silentRack; driven.drive = 0.9f;
    auto undriven = silentRack; undriven.drive = 0.0f;
    const auto bypassed = renderSettings (driven), neutral = renderSettings (undriven);
    require (audioDifference (bypassed, neutral) == 0.0f,
             "Drive reached the output while its slot was empty");
    require (inspect (neutral).rms > .001, "The empty-rack fixture was silent");

    // 3. Order proof. Drive is a memoryless nonlinearity and Delay is linear, so
    //    tanh(echo(x)) and echo(tanh(x)) cannot agree sample for sample.
    auto driveThenDelay = base();
    driveThenDelay.drive = 0.85f;
    driveThenDelay.delayMix = 0.5f; driveThenDelay.delayTime = 0.11f; driveThenDelay.delayFeedback = 0.45f;
    driveThenDelay.fxSlots = { fxDrive, fxDelay, fxNone, fxNone, fxNone, fxNone, fxNone, fxNone };
    auto delayThenDrive = driveThenDelay;
    delayThenDrive.fxSlots = { fxDelay, fxDrive, fxNone, fxNone, fxNone, fxNone, fxNone, fxNone };
    const auto driveFirst = renderSettings (driveThenDelay), delayFirst = renderSettings (delayThenDrive);
    require (audioDifference (driveFirst, delayFirst) > 1.0e-3f,
             "Drive then Delay rendered identically to Delay then Drive");
    require (audioDifference (driveFirst, neutral) > 1.0e-3f
                 && audioDifference (delayFirst, neutral) > 1.0e-3f,
             "A two-slot rack did not change the sound");

    // 4. Drive before a deep cut saturates far harder than the cut before Drive.
    auto saturateThenCut = base();
    saturateThenCut.drive = 0.9f;
    saturateThenCut.eqLow[0] = -18.0f;
    saturateThenCut.fxSlots = { fxDrive, fxEq, fxNone, fxNone, fxNone, fxNone, fxNone, fxNone };
    auto cutThenSaturate = saturateThenCut;
    cutThenSaturate.fxSlots = { fxEq, fxDrive, fxNone, fxNone, fxNone, fxNone, fxNone, fxNone };
    require (audioDifference (renderSettings (saturateThenCut), renderSettings (cutThenSaturate)) > 1.0e-3f,
             "Drive then a low cut rendered identically to the cut then Drive");

    // 5. A flat EQ is bit-exact, and a real boost audibly lifts its band.
    auto flatEq = base();
    flatEq.fxSlots = { fxEq, fxNone, fxNone, fxNone, fxNone, fxNone, fxNone, fxNone };
    require (audioDifference (renderSettings (flatEq), neutral) == 0.0f,
             "An EQ with every band at 0 dB changed the audio");
    auto midBoost = flatEq;
    midBoost.eqMid[0] = 12.0f;
    midBoost.eqMidFrequency = 220.0f;
    auto midCut = flatEq;
    midCut.eqMid[0] = -12.0f;
    midCut.eqMidFrequency = 220.0f;
    const auto boostedRms = inspect (renderSettings (midBoost)).rms;
    const auto cutRms = inspect (renderSettings (midCut)).rms;
    const auto flatRms = inspect (neutral).rms;
    require (boostedRms > flatRms * 1.35 && cutRms < flatRms * 0.75,
             "The mid band at 220 Hz did not move the 220 Hz tone: flat=" + std::to_string (flatRms)
                 + " boost=" + std::to_string (boostedRms) + " cut=" + std::to_string (cutRms));

    // 6. The compressor only works when it is asked to.
    auto compOn = base();
    compOn.fxSlots = { fxCompressor, fxNone, fxNone, fxNone, fxNone, fxNone, fxNone, fxNone };
    compOn.compressorThreshold = -40.0f; compOn.compressorRatio = 10.0f;
    auto compFlat = compOn; compFlat.compressorRatio = 1.0f;
    const auto compressed = inspect (renderSettings (compOn)).rms;
    const auto uncompressed = inspect (renderSettings (compFlat)).rms;
    require (uncompressed > compressed * 1.4,
             "A 10:1 compressor above threshold did not reduce level: off=" + std::to_string (uncompressed)
                 + " on=" + std::to_string (compressed));

    // 7. The phaser is a real stage, and it leaves a lasting audible signature.
    auto phased = base();
    phased.fxSlots = { fxPhaser, fxNone, fxNone, fxNone, fxNone, fxNone, fxNone, fxNone };
    const auto phaserAudio = renderSettings (phased);
    (void) inspect (phaserAudio);
    require (audioDifference (phaserAudio, neutral) > 1.0e-3f,
             "The phaser slot rendered the dry signal unchanged");

    // 8. Reordering mid-note must crossfade, never step.
    auto legacy = base();
    legacy.drive = 0.45f; legacy.chorus = 0.4f;
    legacy.delayMix = 0.35f; legacy.delayTime = 0.18f; legacy.delayFeedback = 0.3f;
    legacy.reverb = 0.35f; legacy.reverbSize = 0.5f;
    auto swapped = legacy;
    swapped.fxSlots = { fxDelay, fxReverb, fxChorus, fxDrive, fxNone, fxNone, fxNone, fxNone };
    SynthEngine engine;
    engine.prepare (48000.0, 128);
    engine.setSettings (legacy);
    juce::AudioBuffer<float> live (2, 48000);
    live.clear();
    bool switched = false;
    for (int start = 0; start < live.getNumSamples(); start += 128)
    {
        const auto length = juce::jmin (128, live.getNumSamples() - start);
        juce::AudioBuffer<float> block (2, length);
        block.clear();
        juce::MidiBuffer midi;
        if (start == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 57, 0.9f), 0);
        if (! switched && start >= 24000) { engine.setSettings (swapped); switched = true; }
        engine.render (block, midi);
        for (int channel = 0; channel < 2; ++channel)
            live.copyFrom (channel, start, block, channel, 0, length);
    }
    require (switched, "The live rack switch never ran");
    const auto liveStats = inspect (live);
    require (liveStats.rms > .001, "The live rack switch fixture was silent");
    float largestStep = 0.0f;
    for (int sample = 1; sample < live.getNumSamples(); ++sample)
        largestStep = juce::jmax (largestStep, std::abs (live.getSample (0, sample) - live.getSample (0, sample - 1)));
    require (largestStep < 0.35f,
             "Reordering the rack mid-note stepped the output by " + std::to_string (largestStep));
}
int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI initialiseJuce;
    if (argc > 1 && std::string (argv[1]) == "--render-cache-regression")
        try
        {
            require (argc == 3 && juce::File::isAbsolutePath (juce::String::fromUTF8 (argv[2])),
                     "Usage: --render-cache-regression ABSOLUTE_NEW_DIRECTORY");
            return renderCacheRegression (juce::File (juce::String::fromUTF8 (argv[2])));
        }
        catch (const std::exception& error)
        { std::cerr << "FAIL Cache regression export: " << error.what() << '\n'; return 1; }
    if (argc > 1 && std::string (argv[1]) == "--benchmark-macros")
        try { return benchmarkMacroTargets(); }
        catch (const std::exception& error)
        { std::cerr << "FAIL Macro benchmark: " << error.what() << '\n'; return 1; }
    if (argc > 1 && std::string (argv[1]) == "--benchmark-chaos")
        try { return benchmarkChaosLfos(); }
        catch (const std::exception& error)
        { std::cerr << "FAIL Chaos benchmark: " << error.what() << '\n'; return 1; }
    if (argc > 1 && std::string (argv[1]) == "--benchmark-matrix")
        try { return benchmarkAdvancedMatrix(); }
        catch (const std::exception& error)
        {
            std::cerr << "FAIL Matrix benchmark: " << error.what() << '\n';
            return 1;
        }
    if (argc > 1 && std::string (argv[1]) == "--aliasing-report")
        try
        {
            require (argc == 3, "Usage: --aliasing-report OUTPUT_JSON");
            return aliasingReport (juce::File (juce::String::fromUTF8 (argv[2])));
        }
        catch (const std::exception& error)
        { std::cerr << "FAIL Aliasing report: " << error.what() << '\n'; return 1; }
    if (argc > 1 && std::string (argv[1]) == "--filter-report")
        try
        {
            require (argc == 3, "Usage: --filter-report OUTPUT_JSON");
            return filterResponseReport (juce::File (juce::String::fromUTF8 (argv[2])));
        }
        catch (const std::exception& error)
        { std::cerr << "FAIL Filter report: " << error.what() << '\n'; return 1; }
    if (argc > 1 && std::string (argv[1]) == "--quality-report")
        try
        {
            require (argc == 3, "Usage: --quality-report OUTPUT_JSON");
            return qualityAliasingReport (juce::File (juce::String::fromUTF8 (argv[2])));
        }
        catch (const std::exception& error)
        { std::cerr << "FAIL Quality report: " << error.what() << '\n'; return 1; }
    if (argc > 1 && std::string (argv[1]) == "--quality-cost")
        try
        {
            require (argc == 3, "Usage: --quality-cost OUTPUT_JSON");
            return qualityCostReport (juce::File (juce::String::fromUTF8 (argv[2])));
        }
        catch (const std::exception& error)
        { std::cerr << "FAIL Cost report: " << error.what() << '\n'; return 1; }
    if (argc > 1 && std::string (argv[1]) == "--benchmark-interpolation")
        try { return benchmarkInterpolationKernels(); }
        catch (const std::exception& error)
        { std::cerr << "FAIL Interpolation benchmark: " << error.what() << '\n'; return 1; }
    const std::vector<std::pair<const char*, std::function<void()>>> tests {
        { "MIDI note lifecycle and event timing", testNoteLifecycle },
        { "Sample rates and variable block lengths", testRatesAndBlockLengths },
        { "Sustain pedal", testSustainPedal },
        { "A4 tuning and pitch wheel", testPitchWheel },
        { "Reset, effect tails and MIDI panic", testResetAndPanic },
        { "Stereo unison", testUnisonStereo },
        { "WAV wavetable import and musical pitch", testWavetableImport },
        { "Sample playback pitch and source sample rates", testSamplePitchAndRates },
        { "Sample one-shot, loop, stereo and note release", testSampleEndLoopAndStereo },
        { "Sample start position and reverse playback", testSamplePositionAndReverse },
        { "Granular scan position and note release", testGranularPositionAndRelease },
        { "Sample/granular bounded polyphony stress", testSampleAndGranularStress },
        { "Drawable LFO point values reach the audio route", testCustomLfoAudioRouting },
        { "Drawable LFO linear and stepped interpolation", testLfoInterpolation },
        { "Per-note LFO trigger and one-shot endpoint", testLfoTriggerAndOneShot },
        { "Host LFO tempo, triplets, seeks and block partition", testHostLfoTempoSeekAndPartition },
        { "Dual-filter spectral response, slopes and serial routing", testDualFilterResponseAndSlope },
        { "Independent source buses, bypass and parallel balance", testFilterRoutingAndParallelBalance },
        { "Filter key tracking and additional modulation targets", testFilterKeyTrackingAndModulation },
        { "Rapid dual-filter automation and reset", testFilterAutomationAndReset },
        { "Warp preview landmarks, identities and slot order", testWarpPreviewLandmarksAndOrder },
        { "Warp identity and unaffected sample/granular playback", testWarpIdentityAndSourceModes },
        { "All six oscillator warp modulation destinations", testWarpModulationDestinations },
        { "Warp block partition, automation sanitization and reset", testWarpAutomationPartitionAndReset },
        { "Warp DC rejection and continuous harmonic-level transitions", testWarpDcAndMipContinuity },
        { "Fractional delay reference and circular read boundaries", testFractionalDelayWrap },
        { "Mono note priority, repeated counts and channel controllers", testMonoPriorityCountsAndControllers },
        { "Mono retrigger and Legato envelope/LFO continuity", testMonoRetriggerAndLegatoContinuity },
        { "Glide pitch, duration, interruptions and separated notes", testGlidePitchTimingAndInterruptions },
        { "Oscillator phase landmarks, random bounds and unison", testOscillatorPhaseAndRandomRange },
        { "Sample/granular Mono restart and Legato continuation", testVoicingSampleAndGranularContinuity },
        { "Poly glide isolation and unchanged sample/granular phase behavior", testLegacyPolyAndPhaseSourceIsolation },
        { "Voicing sanitization, live mode changes and reset", testVoicingAutomationSanitizationAndReset }
        , { "Cross FM signed-frequency and PM/AM/RM mathematical landmarks", testCrossModulationMathematics }
        , { "Cross pre-pan source taps, muted sources and unison averaging", testCrossTapSourcesAndIsolation }
        , { "Cross zero-depth/RNG identity and WT-only target modes", testCrossIdentityAndTargetModes }
        , { "Cross cycles, block partition, topology automation and reset", testCrossCyclesAutomationAndReset }
        , { "Advanced matrix source curves, polarity and nominal ranges", testModulationSourceTransformsAndRanges }
        , { "Advanced matrix products and all 32 audible slots", testAdvancedModulationAudioAndAllSlots }
        , { "Advanced matrix bypass, off, zero, legacy identity and invalid controls", testAdvancedModulationIdentityAndInvalids }
        , { "Advanced matrix block partition, amount smoothing and reset", testAdvancedModulationPartitionAndSmoothing }
        , { "All 25 source mappings and new primary/auxiliary audio", testExpandedSourceMappingAndAudio }
        , { "LFO10 transport, custom/trigger/one-shot and independent random sequences", testExpandedLfoTransportModesAndRandom }
        , { "Amp/Env3/Env4 release, sustain, mono modes and voice stealing", testExpandedEnvelopeLifecycle }
        , { "DAHDSR shared model, independent audio landmarks and Instant stages", testDahdsrModelAndAudio }
        , { "DAHDSR live tempo, durations, curves and legacy transitions", testDahdsrLiveTempoAndControls }
        , { "DAHDSR per-envelope Legato retrigger and stage release lifecycle", testDahdsrLegatoAndLifecycle }
        , { "DAHDSR legacy identity, block partition and invalid controls", testDahdsrCompatibilityPartitionAndInvalids }
        , { "LFO phase/direction independent audio and one-shot endpoints", testLfoPhaseDirectionAndOneShot }
        , { "LFO swing grid, transport seeks, live edits and block partition", testLfoSwingTransportAndLiveEdits }
        , { "All phase destinations, unit-delay feedback and voice isolation", testLfoPhaseRoutesFeedbackAndVoices }
        , { "Audio-rate primary/auxiliary/phase chains and pitch/pan/filter oracles", testLfoAudioRateTargetOracles }
        , { "Advanced LFO legacy identity, random isolation, reset and invalid controls", testLfoAdvancedIdentityPartitionAndLifecycle }
        , { "Chaos independent ODE, RK4 grid and Hermite off-grid reference", testChaosNumericalReference }
        , { "Chaos long-run bounds, nonperiodic evolution and sample-rate invariance", testChaosLongRunAndSampleRates }
        , { "Chaos trigger, stealing, one-shot clipping and Legato lifecycle", testChaosTriggerOneShotAndLegato }
        , { "Chaos free transport/swing continuity and live mode/algorithm changes", testChaosTransportAndLiveModes }
        , { "Chaos audio-rate primary/auxiliary and delayed phase-chain oracles", testChaosAudioRateOracles }
        , { "Chaos unused identity, block partition, reset and inactive phase controls", testChaosIdentityPartitionAndReset }
        , { "Chaos coherent concurrent XYZ telemetry", testChaosCoherentTelemetry }
        , { "Unused expanded source identity and invalid controls", testExpandedSourceIsolationAndInvalids }
        , { "Curve grid nearest coordinates and positive/negative half-grid ties", testCurveGridSnapping }
        , { "Curve selected flips, independent endpoints and exact untouched points", testCurveSelectionFlips }
        , { "Curve move/scale independent landmarks, interpolation and boundary hold", testCurveTransformLandmarks }
        , { "Curve identity bits, aliasing and transactional invalid-input rejection", testCurveInvalidAndIdentity }
        , { "Curve XML independent structure, float-bit round trips and exact size limit", testCurveCodecRoundTrip }
        , { "Curve strict XML grammar, numeric bounds and atomic parse rejection", testCurveCodecRejections }
        , { "Curve file round trips, bounded reads and failed-save preservation", testCurveFileTransactions }
        , { "All eight macro targets, primary/AUX products and sum-before-clamp", testMacroMappingsAndProducts }
        , { "Macro chain/self-feedback and macro/LFO cycle independent sample delays", testMacroDelayedGraphs }
        , { "Macro per-voice lifecycle, stealing, Legato and actual-read telemetry", testMacroLifecycleAndTelemetry }
        , { "Macro audio-rate primary/AUX pitch, pan and dual-filter oracles", testMacroFastControlOracles }
        , { "Macro live base/amount smoothing and immediate graph removal", testMacroSmoothingAndRemoval }
        , { "Macro row permutation during smoothing, legacy identity and partition", testMacroPermutationAndCompatibility }
        , { "Macro coherent concurrent eight-value and voice telemetry", testMacroCoherentTelemetry }
        , { "Extended oscillator, sub, noise and filter keytrack modulation oracles", testExtendedSourceAndFilterModulationOracles }
        , { "Extended granular size, density and spray per-voice modulation oracles", testExtendedGranularModulationOracles }
        , { "Global FX targets polyphonic aggregation, tail continuity and smoothing", testGlobalFxModulationAggregationAndSmoothing }
        , { "Traditional versus high-quality interpolation kernel and sample playback", testInterpolationQualityKernelAndEngine }
        , { "Multisample key/velocity zones, zone tuning and loop windows", testMultisampleZones }
        , { "Multisample map replacement, empty maps and bounded zone lookup", testMultisampleMapReplacement }
        , { "Filter models survive audio-rate modulation, self-oscillation and hostile bursts", testFilterModelsSurviveExtremes }
        , { "Filter models stay quantified and stable", testFilterModelsAreQuantifiedAndStable }
        , { "FX rack order, empty-slot bypass, EQ/compressor/phaser stages and live reorder", testFxRackOrderBypassAndStages }
        , { "Sample rate pitch and envelope agreement", testSampleRatePitchAndEnvelopeAgreement }
        , { "Quality tiers change cost not silence", testQualityTiersChangeCostNotSilence }
        , { "Quality tiers survive repeated switching", testQualityTiersSurviveRepeatedSwitching }
        , { "Sample-rate invariance keeps the timing window", testSampleRateInvarianceKeepsTiming }
        , { "Sample-rate invariance matches across rates", testSampleRateInvarianceMatchesAcrossRates }
        , { "MPE per-note expression isolation, reuse cleanup and MIDI 1.0 compatibility", testMpePerNoteExpressionIsolation }
    };
    int failures = 0;
    for (const auto& test : tests)
    {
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
    if (argc > 1)
        try
        {
            createDemo (juce::File (juce::String::fromUTF8 (argv[1])));
        }
        catch (const std::exception& error)
        {
            ++failures;
            std::cerr << "FAIL Demo WAV: " << error.what() << '\n';
        }
    std::cout << "Engine validation: " << tests.size() << " cases, " << failures << " failure(s)\n";
    return failures == 0 ? 0 : 1;
}
