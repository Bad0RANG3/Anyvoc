#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "PresetLibrary.h"
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>
#include <algorithm>
#include <limits>

namespace {
struct Preset { const char* name; std::initializer_list<std::pair<const char*,float>> values; };
const std::array<Preset,28> presets {{
    {"Init / Pure Canvas", {}},
    {"Keys / Glass Garden", {{"osc1Position",.08f},{"osc2Level",.24f},{"osc2Position",.24f},{"osc2Semi",12},{"ampAttack",.003f},{"ampDecay",1.2f},{"ampSustain",.12f},{"ampRelease",1.1f},{"cutoff",7500},{"filterEnv",.25f},{"reverbMix",.25f},{"delayMix",.14f}}},
    {"Pad / Northern Lights", {{"osc1Position",.62f},{"osc1Unison",5},{"osc1Detune",17},{"osc2Level",.38f},{"osc2Position",.38f},{"osc2Semi",12},{"osc2Unison",3},{"ampAttack",1.6f},{"ampDecay",1.9f},{"ampSustain",.7f},{"ampRelease",2.8f},{"cutoff",2400},{"filterEnv",.2f},{"chorusMix",.35f},{"reverbMix",.4f},{"reverbSize",.8f},{"mod1Source",1},{"mod1Dest",2},{"mod1Amount",.2f},{"lfo1Rate",.13f}}},
    {"Bass / Rubber Circuit", {{"osc1Position",.72f},{"osc2Level",.27f},{"osc2Position",.85f},{"osc2Semi",-12},{"subLevel",.4f},{"cutoff",480},{"resonance",.48f},{"filterEnv",.65f},{"envAttack",.003f},{"envDecay",.23f},{"envSustain",.05f},{"ampAttack",.002f},{"ampDecay",.2f},{"ampSustain",.6f},{"ampRelease",.12f},{"drive",.35f}}},
    {"Lead / Neon Skyline", {{"osc1Position",.66f},{"osc1Unison",7},{"osc1Detune",19},{"osc2Position",.66f},{"osc2Level",.3f},{"osc2Unison",3},{"osc2Semi",12},{"cutoff",6500},{"ampAttack",.008f},{"ampRelease",.25f},{"delayMix",.24f},{"delayTime",.375f},{"reverbMix",.18f}}},
    {"Pluck / Amber Drop", {{"osc1Position",.5f},{"osc1Unison",3},{"osc1Detune",10},{"cutoff",650},{"filterEnv",.75f},{"envAttack",.002f},{"envDecay",.32f},{"envSustain",0},{"ampAttack",.002f},{"ampDecay",.55f},{"ampSustain",0},{"ampRelease",.35f},{"delayMix",.3f},{"delayTime",.375f},{"reverbMix",.22f}}},
    {"Motion / Tide Machine", {{"osc1Position",.68f},{"osc1Unison",3},{"osc2Position",.95f},{"osc2Level",.3f},{"osc2Semi",7},{"cutoff",1500},{"resonance",.4f},{"mod1Source",1},{"mod1Dest",1},{"mod1Amount",.6f},{"mod2Source",2},{"mod2Dest",2},{"mod2Amount",.35f},{"lfo1Rate",2},{"lfo2Rate",.27f},{"lfo1Shape",1},{"ampRelease",.6f},{"reverbMix",.25f}}},
    {"Arp / Pixel Rain", {{"osc1Position",.3f},{"osc2Level",.2f},{"osc2Semi",12},{"ampDecay",.22f},{"ampSustain",.15f},{"ampRelease",.15f},{"arpEnabled",1},{"arpRate",2},{"arpOctaves",2},{"cutoff",4500},{"delayMix",.3f},{"delayTime",.375f},{"reverbMix",.2f}}},
    {"Bass / Sub Foundation", {{"osc1Position",0},{"osc1Level",.35f},{"subLevel",.7f},{"cutoff",1300},{"ampAttack",.005f},{"ampRelease",.14f},{"drive",.18f}}},
    {"Texture / Stardust", {{"osc1Position",.15f},{"osc1Unison",3},{"osc2Level",.3f},{"osc2Position",.3f},{"osc2Semi",19},{"osc3Level",.15f},{"osc3Position",.1f},{"osc3Semi",24},{"noiseLevel",.08f},{"filterType",1},{"cutoff",800},{"ampAttack",.8f},{"ampRelease",3},{"chorusMix",.4f},{"reverbMix",.5f},{"reverbSize",.9f},{"mod1Source",2},{"mod1Dest",7},{"mod1Amount",.6f},{"lfo2Rate",.2f}}},
    {"Sample / Copper Bell", {{"osc1Mode",1},{"osc1Position",0},{"subLevel",0},{"ampAttack",.001f},{"ampSustain",1},{"ampRelease",1.4f},{"reverbMix",.2f},{"delayMix",.12f}}},
    {"Granular / Cloud Bell", {{"osc1Mode",2},{"osc1Position",.2f},{"osc1GrainSize",.18f},{"osc1GrainDensity",25},{"osc1GrainSpray",.15f},{"osc1Unison",3},{"subLevel",0},{"ampAttack",.4f},{"ampSustain",1},{"ampRelease",1.4f},{"reverbMix",.35f},{"mod1Source",1},{"mod1Dest",2},{"mod1Amount",.15f},{"lfo1Rate",.12f}}},
    {"Motion / Painted Steps", {{"osc1Position",.65f},{"osc1Unison",3},{"osc1Detune",9},{"cutoff",950},{"resonance",.3f},{"ampAttack",.01f},{"ampSustain",.8f},{"ampRelease",.3f},{"lfo1Sync",1},{"lfo1Division",2},{"lfo1Kind",2},{"lfo1Mode",1},{"lfo1Interpolation",1},{"mod1Source",1},{"mod1Dest",1},{"mod1Amount",.65f},{"delayMix",.15f}}},
    {"Motion / Dual Current", {{"osc1Position",.66f},{"osc1Unison",3},{"osc1Detune",11},{"osc2Position",.3f},{"osc2Level",.23f},{"osc2Semi",7},{"subLevel",.24f},{"subFilterRoute",3},{"filterType",1},{"cutoff",180},{"resonance",.2f},{"filter2Enabled",1},{"filter2Cutoff",3400},{"filter2Resonance",.3f},{"filter2Slope",1},{"filter2Env",.4f},{"envAttack",.12f},{"envDecay",.7f},{"envSustain",.2f},{"ampAttack",.04f},{"ampSustain",.75f},{"ampRelease",.7f},{"lfo1Sync",1},{"lfo1Division",2},{"mod1Source",1},{"mod1DestBank",1},{"mod1FilterTarget",0},{"mod1Amount",.3f},{"mod2Source",6},{"mod2DestBank",1},{"mod2FilterTarget",2},{"mod2Amount",.35f},{"chorusMix",.12f},{"delayMix",.12f},{"reverbMix",.15f}}},
    {"Motion / Folded Orbit", {{"osc1Position",.12f},{"osc1Unison",3},{"osc1Detune",8},{"osc1Warp1Mode",1},{"osc1Warp1Amount",.28f},{"osc1Warp2Mode",6},{"osc1Warp2Amount",.4f},{"osc2Position",0},{"osc2Level",.12f},{"osc2Semi",12},{"subLevel",.18f},{"subFilterRoute",3},{"cutoff",3200},{"resonance",.25f},{"filterEnv",.25f},{"envAttack",.02f},{"envDecay",.65f},{"envSustain",.2f},{"ampAttack",.015f},{"ampSustain",.8f},{"ampRelease",.45f},{"lfo1Sync",1},{"lfo1Division",2},{"mod1Source",1},{"mod1WarpEnabled",1},{"mod1WarpTarget",0},{"mod1Amount",.2f},{"mod2Source",6},{"mod2WarpEnabled",1},{"mod2WarpTarget",1},{"mod2Amount",.35f},{"delayMix",.1f},{"reverbMix",.12f}}}
    ,{"Lead / Ribbon Glide", {{"voiceMode",2},{"glideTime",.18f},{"glideAlways",1},{"osc1Position",.58f},{"osc1Unison",3},{"osc1Detune",7},{"osc1Phase",.08f},{"osc1RandomUnison",0},{"osc2Level",.14f},{"osc2Position",.1f},{"osc2Semi",12},{"osc2Phase",.25f},{"osc2RandomUnison",0},{"subLevel",.1f},{"cutoff",3600},{"resonance",.18f},{"filterEnv",.15f},{"ampAttack",.008f},{"ampDecay",.25f},{"ampSustain",.78f},{"ampRelease",.18f},{"envAttack",.01f},{"envDecay",.32f},{"envSustain",.2f},{"envRelease",.15f},{"delayMix",.13f},{"delayTime",.375f},{"reverbMix",.1f},{"chorusMix",.06f}}}
    ,{"Keys / Phase Alloy", {{"osc1Level",.58f},{"osc1Position",0},{"osc1RandomUnison",0},{"osc1Warp1CrossMode",2},{"osc1Warp1CrossSource",1},{"osc1Warp1Amount",.16f},{"osc2Level",0},{"osc2Position",0},{"osc2Semi",12},{"osc2RandomUnison",0},{"subLevel",0},{"cutoff",7500},{"ampAttack",.002f},{"ampDecay",1.6f},{"ampSustain",.12f},{"ampRelease",.9f},{"envAttack",.002f},{"envDecay",.8f},{"envSustain",0},{"envRelease",.35f},{"mod1Source",3},{"mod1WarpEnabled",1},{"mod1WarpTarget",0},{"mod1Amount",.25f},{"reverbMix",.18f},{"delayMix",.1f}}}
    ,{"Bass / Vector Steel", {{"osc1Level",.52f},{"osc1Position",0},{"osc1Semi",-12},{"osc1RandomUnison",0},{"osc1Warp1CrossMode",1},{"osc1Warp1CrossSource",1},{"osc1Warp1Amount",.1f},{"osc2Level",0},{"osc2Position",0},{"osc2Semi",0},{"osc2RandomUnison",0},{"subLevel",.12f},{"subFilterRoute",3},{"cutoff",3600},{"resonance",.2f},{"ampAttack",.003f},{"ampDecay",.4f},{"ampSustain",.65f},{"ampRelease",.18f},{"envAttack",.003f},{"envDecay",.35f},{"envSustain",0},{"envRelease",.12f},{"mod1Source",3},{"mod1WarpEnabled",1},{"mod1WarpTarget",0},{"mod1Amount",.2f},{"mod2Source",6},{"mod2WarpEnabled",1},{"mod2WarpTarget",0},{"mod2Amount",.22f},{"drive",.12f}}}
    ,{"Motion / Prism Weave", {{"osc1Position",.62f},{"osc1Unison",3},{"osc1Detune",11},{"osc1Warp1Mode",1},{"osc1Warp1Amount",.15f},{"osc2Position",.25f},{"osc2Level",.22f},{"osc2Semi",7},{"subLevel",.14f},{"cutoff",1600},{"resonance",.3f},{"ampAttack",.08f},{"ampRelease",1.0f},{"env3Attack",.4f},{"env3Decay",1.6f},{"env3Sustain",.15f},{"env3Release",1.2f},{"lfo10Sync",1},{"lfo10Division",2},{"lfo10Shape",1},{"lfo3Rate",.17f},{"lfo4Rate",.11f},{"macro5",.75f},{"mod1SourceExtra",8},{"mod1Dest",1},{"mod1Amount",.38f},{"mod2SourceExtra",1},{"mod2Dest",2},{"mod2Amount",.25f},{"mod3SourceExtra",2},{"mod3Dest",7},{"mod3Amount",.4f},{"mod4SourceExtra",10},{"mod4WarpEnabled",1},{"mod4WarpTarget",0},{"mod4Amount",.3f},{"mod4AuxSourceExtra",12},{"chorusMix",.15f},{"delayMix",.12f},{"reverbMix",.2f}}}
    ,{"Pad / Four Horizons", {{"osc1Position",.42f},{"osc1Unison",5},{"osc1Detune",14},{"osc2Position",.1f},{"osc2Level",.2f},{"osc2Semi",12},{"subLevel",.08f},{"cutoff",1200},{"resonance",.2f},{"ampAttack",.9f},{"ampDecay",1.4f},{"ampSustain",.7f},{"ampRelease",2.0f},{"env3Attack",1.6f},{"env3Decay",2.0f},{"env3Sustain",.25f},{"env3Release",1.8f},{"env4Attack",.2f},{"env4Decay",2.2f},{"env4Sustain",.15f},{"env4Release",1.4f},{"lfo9Rate",.13f},{"macro8",.6f},{"mod1SourceExtra",10},{"mod1Dest",1},{"mod1Amount",.42f},{"mod2SourceExtra",11},{"mod2Dest",2},{"mod2Amount",.35f},{"mod3SourceExtra",7},{"mod3Dest",7},{"mod3Amount",.5f},{"mod3AuxSourceExtra",15},{"mod4SourceExtra",9},{"mod4Dest",3},{"mod4Amount",.2f},{"chorusMix",.3f},{"reverbMix",.35f},{"reverbSize",.7f}}}
    ,{"Motion / Clockwork Bloom", {{"osc1Position",.58f},{"osc1Unison",3},{"osc1Detune",9},{"osc2Position",.25f},{"osc2Level",.23f},{"osc2Semi",7},{"subLevel",.08f},{"cutoff",800},{"resonance",.25f},{"filterEnv",.55f},{"ampTempoSync",1},{"ampAttackDivision",1},{"ampHoldDivision",4},{"ampDecayDivision",4},{"ampSustain",.22f},{"ampReleaseDivision",4},{"ampAttackCurve",-.35f},{"ampDecayCurve",.45f},{"ampReleaseCurve",-.2f},{"envTempoSync",1},{"envDelayDivision",3},{"envAttackDivision",4},{"envHoldDivision",3},{"envDecayDivision",5},{"envSustain",.1f},{"envReleaseDivision",5},{"envAttackCurve",.4f},{"envDecayCurve",-.35f},{"envReleaseCurve",.25f},{"delayMix",.1f},{"reverbMix",.14f}}}
    ,{"Lead / Second Breath", {{"voiceMode",2},{"glideTime",.08f},{"osc1Position",.64f},{"osc1Unison",3},{"osc1Detune",7},{"osc2Position",.15f},{"osc2Level",.16f},{"osc2Semi",12},{"subLevel",.1f},{"cutoff",700},{"resonance",.3f},{"filterEnv",.6f},{"ampAttack",.005f},{"ampSustain",.8f},{"ampRelease",.25f},{"envAttack",.008f},{"envHold",.04f},{"envDecay",.45f},{"envSustain",.05f},{"envRelease",.2f},{"envAttackCurve",-.4f},{"envDecayCurve",-.25f},{"envRetriggerLegato",1},{"env3Attack",.015f},{"env3Decay",.3f},{"env3Sustain",0},{"env3Release",.15f},{"env3RetriggerLegato",1},{"env3DecayCurve",.3f},{"mod1SourceExtra",10},{"mod1Dest",2},{"mod1Amount",.18f},{"delayMix",.12f},{"delayTime",.375f},{"reverbMix",.08f}}}
    ,{"Motion / Swing Carousel", {{"osc1Position",.6f},{"osc1Unison",3},{"osc1Detune",9},{"osc2Level",.18f},{"osc2Position",.25f},{"osc2Semi",7},{"subLevel",.1f},{"cutoff",1200},{"resonance",.28f},{"ampAttack",.012f},{"ampSustain",.8f},{"ampRelease",.35f},{"lfo1Sync",1},{"lfo1Division",3},{"lfo1Kind",2},{"lfo1Mode",1},{"lfo1FollowSwing",1},{"lfo1Direction",2},{"lfo1Phase",.125f},{"swingAmount",.6f},{"swingDivision",0},{"mod1Source",1},{"mod1Dest",1},{"mod1Amount",.48f},{"mod2Source",1},{"mod2Dest",7},{"mod2Amount",.35f},{"delayMix",.08f},{"reverbMix",.12f}}}
    ,{"Keys / Phase Lantern", {{"osc1Position",.15f},{"osc1Level",.5f},{"osc1RandomUnison",0},{"subLevel",0},{"cutoff",9000},{"ampAttack",.004f},{"ampDecay",1.2f},{"ampSustain",.3f},{"ampRelease",.6f},{"lfo1AudioRateEnabled",1},{"lfo1AudioRateHz",110},{"lfo1Mode",1},{"lfo2Rate",.6f},{"lfo2Mode",1},{"lfo2Phase",.25f},{"lfo2Direction",1},{"mod1Source",1},{"mod1Dest",5},{"mod1Amount",.018f},{"mod2Source",2},{"mod2LfoPhaseEnabled",1},{"mod2LfoPhaseTarget",0},{"mod2Amount",.22f},{"reverbMix",.12f}}}
    ,{"Motion / Butterfly Current", {{"osc1Position",.62f},{"osc1Unison",3},{"osc1Detune",9},{"osc2Position",.2f},{"osc2Level",.16f},{"osc2Semi",7},{"subLevel",.12f},{"cutoff",1600},{"resonance",.22f},{"ampAttack",.04f},{"ampSustain",.8f},{"ampRelease",.8f},{"lfo1Chaos",1},{"lfo1Rate",1.8f},{"lfo1Mode",1},{"mod1Source",1},{"mod1Dest",1},{"mod1Amount",.52f},{"mod2Source",1},{"mod2Dest",2},{"mod2Amount",.3f},{"delayMix",.12f},{"reverbMix",.2f}}}
    ,{"Texture / Spiral Drift", {{"osc1Position",.37f},{"osc1Unison",3},{"osc1Detune",12},{"osc2Position",.15f},{"osc2Level",.25f},{"osc2Semi",12},{"noiseLevel",.01f},{"subLevel",.08f},{"cutoff",2200},{"resonance",.18f},{"ampAttack",.6f},{"ampSustain",.8f},{"ampRelease",1.4f},{"lfo1Chaos",2},{"lfo1Rate",.7f},{"lfo1Mode",0},{"mod1Source",1},{"mod1Dest",1},{"mod1Amount",.4f},{"mod2Source",1},{"mod2Dest",7},{"mod2Amount",.6f},{"chorusMix",.18f},{"reverbMix",.3f}}}
    ,{"Performance / Prism Handle", {{"osc1Position",.18f},{"osc1Unison",3},{"osc1Detune",8},{"osc1Warp1Mode",1},{"osc1Warp1Amount",.05f},{"osc2Position",.1f},{"osc2Level",.14f},{"osc2Semi",7},{"subLevel",.1f},{"cutoff",650},{"resonance",.22f},{"ampAttack",.04f},{"ampSustain",.8f},{"ampRelease",.55f},{"macro1",.4f},{"mod1Source",6},{"mod1Dest",1},{"mod1Amount",.4f},{"mod2Source",6},{"mod2Dest",2},{"mod2Amount",.35f},{"mod3Source",6},{"mod3WarpEnabled",1},{"mod3WarpTarget",0},{"mod3Amount",.25f},{"delayMix",.08f},{"reverbMix",.12f}}}
    ,{"Motion / Breathing Prism", {{"osc1Position",.18f},{"osc1Unison",3},{"osc1Detune",8},{"osc1Warp1Mode",1},{"osc1Warp1Amount",.05f},{"osc2Position",.1f},{"osc2Level",.14f},{"osc2Semi",7},{"subLevel",.1f},{"cutoff",650},{"resonance",.22f},{"ampAttack",.04f},{"ampSustain",.8f},{"ampRelease",.55f},{"macro1",.2f},{"mod1Source",6},{"mod1Dest",1},{"mod1Amount",.4f},{"mod2Source",6},{"mod2Dest",2},{"mod2Amount",.35f},{"mod3Source",6},{"mod3WarpEnabled",1},{"mod3WarpTarget",0},{"mod3Amount",.25f},{"lfo1Shape",1},{"lfo1Rate",.4f},{"lfo1Mode",1},{"mod4Source",1},{"mod4Polarity",1},{"mod4MacroEnabled",1},{"mod4MacroTarget",0},{"mod4Amount",.6f},{"delayMix",.08f},{"reverbMix",.12f}}}
}};
float v(std::atomic<float>* p) { return p->load(std::memory_order_relaxed); }
struct MacroResetScope
{
    explicit MacroResetScope(std::atomic<std::uint64_t>& value) : epoch(value) { epoch.fetch_add(1); }
    ~MacroResetScope() { epoch.fetch_add(1); }
    std::atomic<std::uint64_t>& epoch;
};
constexpr int maxStateBytes=40*1024*1024;
constexpr int maxSampleFrames=960000;
constexpr const char* editableWaveComment="Anyvoc Wavetable; frameLength=2048; normalise=0";
bool validWaveSamples(const juce::AudioBuffer<float>& audio)
{
    if(audio.getNumChannels()!=1 || audio.getNumSamples()<32 || audio.getNumSamples()>65536)return false;
    for(int n=0;n<audio.getNumSamples();++n){const auto sample=audio.getSample(0,n);if(!std::isfinite(sample) || std::abs(sample)>128.0f)return false;}
    return true;
}
bool isSampleParameter(const juce::String& id)
{
    for(int n=1;n<=3;++n)for(const auto* suffix:{"Mode","Root","Loop","Reverse","GrainSize","GrainDensity","GrainSpray"})
        if(id=="osc"+juce::String(n)+suffix)return true;
    return false;
}
bool isHighQualityParameter(const juce::String& id)
{
    for(int n=1;n<=3;++n)if(id=="osc"+juce::String(n)+"HighQuality")return true;
    return false;
}
bool isMultisampleParameter(const juce::String& id)
{
    for(int n=1;n<=3;++n)if(id=="osc"+juce::String(n)+"Multisample")return true;
    return false;
}
bool isSpectralParameter(const juce::String& id)
{
    // The switch and its three settings were appended together at schema 18, so
    // a project written at 17 or earlier gets their defaults like any other
    // parameter that did not exist yet.
    for(int n=1;n<=3;++n)for(const auto* suffix:{"Spectral","SpectralSpeed","SpectralFormant","SpectralTilt"})
        if(id=="osc"+juce::String(n)+suffix)return true;
    return false;
}
bool isRackParameter(const juce::String& id)
{
    // The whole rack arrived at schema 19. Every id under it starts with fxSlot,
    // eq, comp or phaser, and none of those prefixes existed before.
    return id.startsWith("bus") || id.startsWith("fxSlot") || id.startsWith("eqLow") || id.startsWith("eqMid")
        || id.startsWith("eqHigh") || id.startsWith("comp") || id.startsWith("phaser");
}
bool isMpeParameter(const juce::String& id)
{
    return id=="mpeEnabled" || id=="mpeBendRange" || id=="mpeLowerMembers" || id=="mpeUpperMembers";
}

bool isArpTimelineParameter(const juce::String& id)
{
    // The arp's host locking, pattern and swing were appended together at schema
    // 20. The original four arp ids belong to schema 1 and must not be reset.
    return id=="arpMode" || id=="arpSync" || id=="arpSwing" || id=="clipEnabled";
}
bool isLfoParameter(const juce::String& id)
{
    if(id=="tempo")return true;
    for(int n=1;n<=2;++n){
        const auto prefix="lfo"+juce::String(n);
        for(const auto* suffix:{"Sync","Division","Mode","Interpolation","Kind"})if(id==prefix+suffix)return true;
        for(int point=0;point<=32;++point)if(id==prefix+"Point"+juce::String(point))return true;
    }
    return false;
}
bool isDualFilterParameter(const juce::String& id)
{
    for(const auto* name:{"filterEnabled","filter2Enabled","filter2Type","filter2Cutoff","filter2Resonance","filter2Env",
                         "filterRouting","filterBalance","filterSlope","filter2Slope","filterKeyTrack","filter2KeyTrack",
                         "osc1FilterRoute","osc2FilterRoute","osc3FilterRoute","subFilterRoute","noiseFilterRoute"})
        if(id==name)return true;
    for(int route=1;route<=8;++route)if(id=="mod"+juce::String(route)+"DestBank" || id=="mod"+juce::String(route)+"FilterTarget")return true;
    return false;
}
bool isFilterModelParameter(const juce::String& id)
{
    return id=="filterModel" || id=="filter2Model";
}

bool isQualityParameter(const juce::String& id)
{
    return id=="qualityTier" || id=="renderQualityTier" || id=="sampleRateInvariance";
}
bool isWarpParameter(const juce::String& id)
{
    for(int osc=1;osc<=3;++osc)for(int slot=1;slot<=2;++slot){
        const auto prefix="osc"+juce::String(osc)+"Warp"+juce::String(slot);
        if(id==prefix+"Mode" || id==prefix+"Amount")return true;
    }
    for(int route=1;route<=8;++route){
        const auto prefix="mod"+juce::String(route);
        if(id==prefix+"WarpEnabled" || id==prefix+"WarpTarget")return true;
    }
    return false;
}
bool isVoicingParameter(const juce::String& id)
{
    if(id=="voiceMode" || id=="glideTime" || id=="glideAlways")return true;
    for(int osc=1;osc<=3;++osc)for(const auto* suffix:{"Phase","PhaseRandom","RandomUnison"})
        if(id=="osc"+juce::String(osc)+suffix)return true;
    return false;
}
bool isCrossModulationParameter(const juce::String& id)
{
    for(int osc=1;osc<=3;++osc)for(int slot=1;slot<=2;++slot){
        const auto prefix="osc"+juce::String(osc)+"Warp"+juce::String(slot);
        if(id==prefix+"CrossMode" || id==prefix+"CrossSource")return true;
    }
    return false;
}

constexpr std::array<const char*,21> modulationRouteSuffixes {
    "Source", "Dest", "Amount", "DestBank", "FilterTarget", "WarpEnabled", "WarpTarget",
    "Enabled", "Polarity", "Curve", "AuxSource", "AuxPolarity", "AuxCurve", "SourceExtra", "AuxSourceExtra",
    "LfoPhaseEnabled", "LfoPhaseTarget", "MacroEnabled", "MacroTarget", "ExtEnabled", "ExtTarget"
};
enum RouteField : size_t {
    routeSource, routeDestination, routeAmount, routeDestinationBank, routeFilterTarget,
    routeWarpEnabled, routeWarpTarget, routeEnabled, routePolarity, routeCurve,
    routeAuxSource, routeAuxPolarity, routeAuxCurve, routeSourceExtra, routeAuxSourceExtra,
    routeLfoPhaseEnabled, routeLfoPhaseTarget, routeMacroEnabled, routeMacroTarget, routeExtEnabled, routeExtTarget, routeFieldCount
};
static_assert(routeFieldCount==modulationRouteSuffixes.size());
static_assert(std::atomic<float>::is_always_lock_free && std::atomic<std::uint32_t>::is_always_lock_free
              && std::atomic<std::uint64_t>::is_always_lock_free,
              "Route publication requires lock-free scalar atomics on the target platform.");
bool isAdvancedModulationParameter(const juce::String& id)
{
    for(int route=1;route<=static_cast<int>(anyvoc::modulationRouteCount);++route){
        const auto prefix="mod"+juce::String(route);
        for(size_t suffix=route>8?0:7;suffix<13;++suffix)
            if(id==prefix+modulationRouteSuffixes[suffix])return true;
    }
    return false;
}

bool isExpandedSourceParameter(const juce::String& id)
{
    for(int lfo=3;lfo<=static_cast<int>(anyvoc::lfoCount);++lfo){
        const auto prefix="lfo"+juce::String(lfo);
        for(const auto* suffix:{"Rate","Shape","Kind","Sync","Division","Mode","Interpolation"})
            if(id==prefix+suffix)return true;
        for(int point=0;point<=32;++point)if(id==prefix+"Point"+juce::String(point))return true;
    }
    for(int env=3;env<=4;++env)for(const auto* suffix:{"Attack","Decay","Sustain","Release"})
        if(id=="env"+juce::String(env)+suffix)return true;
    for(int macro=5;macro<=static_cast<int>(anyvoc::macroCount);++macro)
        if(id=="macro"+juce::String(macro))return true;
    for(int route=1;route<=static_cast<int>(anyvoc::modulationRouteCount);++route){
        const auto prefix="mod"+juce::String(route);
        if(id==prefix+"SourceExtra" || id==prefix+"AuxSourceExtra")return true;
    }
    return false;
}

bool isExtendedEnvelopeParameter(const juce::String& id)
{
    for(const auto* prefix:{"amp","env","env3","env4"})
        for(const auto* suffix:{"Delay","Hold","AttackCurve","DecayCurve","ReleaseCurve","TempoSync",
                               "DelayDivision","AttackDivision","HoldDivision","DecayDivision","ReleaseDivision","RetriggerLegato"})
            if(id==juce::String(prefix)+suffix)return true;
    return false;
}

bool isLfoMotionParameter(const juce::String& id)
{
    if(id=="swingAmount" || id=="swingDivision")return true;
    for(int n=1;n<=static_cast<int>(anyvoc::lfoCount);++n)
        for(const auto* suffix:{"Phase","Direction","FollowSwing","AudioRateEnabled","AudioRateHz"})
            if(id=="lfo"+juce::String(n)+suffix)return true;
    for(int n=1;n<=static_cast<int>(anyvoc::modulationRouteCount);++n)
        for(const auto* suffix:{"LfoPhaseEnabled","LfoPhaseTarget"})
            if(id=="mod"+juce::String(n)+suffix)return true;
    return false;
}

bool isChaosLfoParameter(const juce::String& id)
{
    for(int n=1;n<=static_cast<int>(anyvoc::lfoCount);++n)
        if(id=="lfo"+juce::String(n)+"Chaos")return true;
    return false;
}

bool isMacroDestinationParameter(const juce::String& id)
{
    for(int n=1;n<=static_cast<int>(anyvoc::modulationRouteCount);++n)
        for(const auto* suffix:{"MacroEnabled","MacroTarget"})
            if(id=="mod"+juce::String(n)+suffix)return true;
    return false;
}

bool isExtendedDestinationParameter(const juce::String& id)
{
    for(int n=1;n<=static_cast<int>(anyvoc::modulationRouteCount);++n)
        for(const auto* suffix:{"ExtEnabled","ExtTarget"})
            if(id=="mod"+juce::String(n)+suffix)return true;
    return false;
}

// Import runs off the audio callback. A bandlimited, symmetric resampler avoids
// adding latency to sample start markers and filters before downsampling.
juce::AudioBuffer<float> toSampleRate48k(const juce::AudioBuffer<float>& input,double rate)
{
    if(std::abs(rate-48000.0)<.01)return juce::AudioBuffer<float>(input);
    const int frames=juce::jlimit(1,maxSampleFrames,static_cast<int>(std::round(input.getNumSamples()*48000.0/rate)));
    juce::AudioBuffer<float> output(input.getNumChannels(),frames);
    const double ratio=rate/48000.0,cutoff=juce::jmin(1.0,1.0/ratio)*.95;
    constexpr int radius=32;
    for(int n=0;n<frames;++n){
        const double position=n*ratio;const int centre=static_cast<int>(position);
        double sum[2]{},weight=0;
        for(int tap=centre-radius+1;tap<=centre+radius;++tap){
            const double distance=position-tap;
            if(std::abs(distance)>=radius)continue;
            const double x=juce::MathConstants<double>::pi*distance*cutoff;
            const double sinc=std::abs(x)<1.e-9?1.0:std::sin(x)/x;
            const double w=cutoff*sinc*(.5+.5*std::cos(juce::MathConstants<double>::pi*distance/radius));
            weight+=w;
            if(tap>=0 && tap<input.getNumSamples())for(int c=0;c<input.getNumChannels();++c)sum[c]+=w*input.getSample(c,tap);
        }
        for(int c=0;c<input.getNumChannels();++c)output.setSample(c,n,juce::jlimit(-1.0f,1.0f,static_cast<float>(sum[c]/juce::jmax(.000001,weight))));
    }
    return output;
}
}

class AnyvocAudioProcessor::RoutePublicationScope
{
public:
    explicit RoutePublicationScope(AnyvocAudioProcessor& p) : owner(p)
    {
        owner.routePublications.fetch_add(1);
    }
    ~RoutePublicationScope()
    {
        // Advance before releasing the writer count. This also detects an
        // entire nested/concurrent publication between the reader's checks.
        owner.routePublicationRevision.fetch_add(1);
        owner.routePublications.fetch_sub(1);
    }
    RoutePublicationScope(const RoutePublicationScope&) = delete;
    RoutePublicationScope& operator=(const RoutePublicationScope&) = delete;
private:
    AnyvocAudioProcessor& owner;
};

class AnyvocAudioProcessor::SoundHistory : private juce::AudioProcessorParameter::Listener
{
public:
    struct AssetState
    {
        std::shared_ptr<const WaveAsset> encoded;
        std::shared_ptr<const anyvoc::Wavetable> table;
        std::shared_ptr<const anyvoc::SampleData> sample;
        std::shared_ptr<const SampleMapAsset> map;
    };
    struct Identity { juce::String name, id; int program = 0; };
    // The clip is not an asset slot: it has no prepared or encoded copy, and a
    // single pointer is the whole state. It rides along in every snapshot so an
    // Undo or Redo of a clip edit lands with the same guarantee as one of audio.
    struct Snapshot { std::array<AssetState, 9> assets; Identity identity;
                      std::shared_ptr<const anyvoc::ClipTimeline> clip; };
    struct ParameterDelta { int index; float before, after; std::uint64_t epoch; };
    struct AssetDelta { size_t index; AssetState before, after; };
    struct Entry
    {
        juce::String name;
        std::vector<ParameterDelta> parameters;
        std::vector<AssetDelta> assets;
        Identity beforeIdentity, afterIdentity;
        bool identityChanged = false, resetSound = false;
        bool clipChanged = false;
        std::shared_ptr<const anyvoc::ClipTimeline> clipBefore, clipAfter;
    };
    struct Pending { Entry entry; Snapshot before; std::uint64_t token = 0; };
    struct Scope
    {
        Scope (SoundHistory* h, const juce::String& label) : history (h && onMessageThread() ? h : nullptr)
            { if (history) history->begin (label); }
        ~Scope() { if (history) history->end(); }
        SoundHistory* history;
    };
    struct ExternalPublication
    {
        explicit ExternalPublication (SoundHistory* h, bool enabled = true) : history (enabled ? h : nullptr)
        {
            if (history)
            {
                history->publications.fetch_add (1, std::memory_order_acq_rel);
                history->externalBoundary();
            }
        }
        ~ExternalPublication()
        {
            if (history)
            {
                // Publish a second boundary before making history available.
                // A UI query during a slow host restore must not consume the
                // only invalidation and capture a partially published sound.
                history->externalBoundary();
                history->publications.fetch_sub (1, std::memory_order_release);
            }
        }
        SoundHistory* history;
    };

    explicit SoundHistory (AnyvocAudioProcessor& p) : owner (p), parameterCount (p.getParameters().size()),
        epochs (std::make_unique<std::atomic<std::uint64_t>[]> (static_cast<size_t> (parameterCount)))
    {
        for (int i = 0; i < parameterCount; ++i) epochs[static_cast<size_t> (i)].store (0);
        for (auto* parameter : p.getParameters()) parameter->addListener (this);
    }
    ~SoundHistory() override
    {
        for (auto* parameter : owner.getParameters()) parameter->removeListener (this);
    }
    static bool onMessageThread()
    {
        const auto* manager = juce::MessageManager::getInstanceWithoutCreating();
        return manager != nullptr && manager->isThisTheMessageThread();
    }
    void externalBoundary()
    {
        // Hosts can restore state from a non-UI thread. Reclamation is deferred;
        // no history snapshots, locks, allocations or last asset releases here.
        boundary.fetch_add (1, std::memory_order_acq_rel);
        revision.fetch_add (1, std::memory_order_relaxed);
    }
    std::uint64_t generation() const { return boundary.load (std::memory_order_acquire); }
    bool isPublishing() const { return publications.load (std::memory_order_acquire) != 0; }
    void synchronize()
    {
        if (! onMessageThread()) return;
        const auto next = boundary.load (std::memory_order_acquire);
        if (next != observedBoundary)
        {
            undo.clear(); redo.clear(); pending.reset(); retainedBytes = 0;
            observedBoundary = next;
            // Preserve scope depth until existing mouse gestures close. Their
            // stale pre-restore snapshots must never become a new transaction.
        }
    }
    void begin (const juce::String& label)
    {
        if (! onMessageThread() || replaying) return;
        synchronize();
        if (depth++ == 0)
        {
            if (isPublishing()) return;
            const auto capturedBoundary = generation();
            pending = std::make_unique<Pending>();
            pending->token = ++transactionCounter;
            pending->entry.name = label.trim().isEmpty() ? "Edit sound" : label;
            pending->before = snapshot();
            if (isPublishing() || generation() != capturedBoundary) pending.reset();
        }
    }
    void fullSound()
    {
        if (onMessageThread() && pending) pending->entry.resetSound = true;
    }
    void end()
    {
        if (! onMessageThread()) return;
        synchronize();
        if (depth == 0 || --depth != 0 || ! pending) return;
        if (isPublishing()) { pending.reset(); return; }
        const auto capturedBoundary = generation();
        auto finished = std::move (pending);
        auto& entry = finished->entry;
        for (const auto& delta : entry.parameters)
            if (epochs[static_cast<size_t> (delta.index)].load() != delta.epoch)
            { clear(); return; }
        entry.parameters.erase (std::remove_if (entry.parameters.begin(), entry.parameters.end(),
            [] (const auto& delta) { return delta.before == delta.after; }), entry.parameters.end());
        const auto after = snapshot();
        if (isPublishing() || generation() != capturedBoundary) { clear(); return; }
        for (size_t i = 0; i < after.assets.size(); ++i)
            if (! sameAsset (finished->before.assets[i], after.assets[i]))
                entry.assets.push_back ({ i, finished->before.assets[i], after.assets[i] });
        if (! sameClip (finished->before.clip, after.clip))
        {
            entry.clipChanged = true;
            entry.clipBefore = finished->before.clip;
            entry.clipAfter = after.clip;
        }
        if (entry.resetSound && ! sameIdentity (finished->before.identity, after.identity))
        {
            entry.identityChanged = true;
            entry.beforeIdentity = finished->before.identity;
            entry.afterIdentity = after.identity;
        }
        if (entry.parameters.empty() && entry.assets.empty() && ! entry.identityChanged && ! entry.clipChanged) return;
        redo.clear();
        undo.push_back (std::make_unique<Entry> (std::move (entry)));
        trim();
        revision.fetch_add (1, std::memory_order_relaxed);
    }
    void write (juce::RangedAudioParameter& parameter, float normalized)
    {
        if (! onMessageThread() || replaying || isPublishing() || ! std::isfinite (normalized)) return;
        synchronize();
        normalized = juce::jlimit (0.0f, 1.0f, normalized);
        const auto before = parameter.getValue();
        if (before == normalized) return;
        const int index = parameter.getParameterIndex();
        if (! juce::isPositiveAndBelow (index, parameterCount)) return;
        const auto token = pending ? pending->token : 0;
        if (pending)
        {
            auto& list = pending->entry.parameters;
            const auto found = std::find_if (list.begin(), list.end(), [index] (const auto& d) { return d.index == index; });
            if (found == list.end())
            {
                list.push_back ({ index, before, before, epochs[static_cast<size_t> (index)].load() });
            }
        }
        RoutePublicationScope publication (owner);
        WriteOrigin origin (*this, index, normalized);
        parameter.setValueNotifyingHost (normalized);
        synchronize();
        // A host listener can synchronously restore a project or enter another
        // setter. Never retain a pointer into the pending vector across callbacks.
        if (pending && pending->token == token)
        {
            auto& list = pending->entry.parameters;
            const auto found = std::find_if (list.begin(), list.end(), [index] (const auto& d) { return d.index == index; });
            if (found != list.end()) found->after = parameter.getValue();
        }
    }
    bool available (bool forward)
    {
        if (! onMessageThread()) return false;
        synchronize();
        return depth == 0 && ! replaying && ! isPublishing() && ! (forward ? redo : undo).empty();
    }
    juce::String name (bool forward)
    {
        if (! available (forward)) return {};
        return (forward ? redo : undo).back()->name;
    }
    juce::Result replay (bool forward)
    {
        if (! onMessageThread()) return juce::Result::fail ("Sound history is available on the editor thread.");
        synchronize();
        if (isPublishing()) return juce::Result::fail ("The host is restoring the sound. Try Undo or Redo after it finishes.");
        if (depth > 0 || replaying) return juce::Result::fail ("Finish the current edit before using Undo or Redo.");
        auto& from = forward ? redo : undo;
        auto& to = forward ? undo : redo;
        if (from.empty()) return juce::Result::fail (forward ? "Nothing to redo." : "Nothing to undo.");
        auto ownedEntry = std::move (from.back()); from.pop_back();
        const auto& entry = *ownedEntry;
        const auto replayBoundary = boundary.load();
        for (const auto& delta : entry.parameters)
            if (epochs[static_cast<size_t> (delta.index)].load() != delta.epoch
                || std::abs (owner.getParameters()[delta.index]->getValue() - (forward ? delta.before : delta.after)) > 0.000001f)
            {
                clear();
                return juce::Result::fail ("A parameter in this edit changed outside the editor. Stale sound history was cleared.");
            }
        const auto current = snapshot();
        if (entry.clipChanged && ! sameClip (current.clip, forward ? entry.clipBefore : entry.clipAfter))
        {
            clear();
            return juce::Result::fail ("The clip in this edit changed outside the editor. Stale sound history was cleared.");
        }
        for (const auto& delta : entry.assets)
            if (! sameAsset (current.assets[delta.index], forward ? delta.before : delta.after))
            {
                clear();
                return juce::Result::fail ("An asset in this edit changed. Stale sound history was cleared.");
            }
        RoutePublicationScope publication (owner);
        const juce::ScopedValueSetter<bool> inReplay (replaying, true);
        auto interrupted = [&]
        {
            synchronize(); clear();
            return juce::Result::fail ("The host changed the sound during Undo or Redo. Stale history was cleared.");
        };
        for (const auto& delta : entry.parameters)
        {
            auto* parameter = owner.getParameters()[delta.index];
            const float next = forward ? delta.after : delta.before;
            auto changed = [&]
            {
                return isPublishing() || boundary.load() != replayBoundary
                    || epochs[static_cast<size_t> (delta.index)].load() != delta.epoch
                    || std::abs (parameter->getValue() - (forward ? delta.before : delta.after)) > 0.000001f;
            };
            // An earlier notification may automate a later parameter. Recheck
            // before writing so that an intervening host value is never replaced.
            if (changed()) return interrupted();
            WriteOrigin origin (*this, delta.index, next);
            parameter->beginChangeGesture();
            if (changed()) { parameter->endChangeGesture(); return interrupted(); }
            parameter->setValueNotifyingHost (next);
            parameter->endChangeGesture();
            if (isPublishing() || boundary.load() != replayBoundary || epochs[static_cast<size_t> (delta.index)].load() != delta.epoch)
                return interrupted();
        }
        if (isPublishing() || boundary.load() != replayBoundary) return interrupted();
        for (const auto& delta : entry.assets) publish (delta.index, forward ? delta.after : delta.before);
        if (entry.clipChanged) owner.installClip (forward ? entry.clipAfter : entry.clipBefore);
        if (entry.identityChanged)
        {
            const auto& expected = forward ? entry.beforeIdentity : entry.afterIdentity;
            const auto& next = forward ? entry.afterIdentity : entry.beforeIdentity;
            owner.currentProgram.store (next.program);
            // Saving has its own file identity. It must not be reverted by an
            // earlier sound edit, and Undo never changes files on disk.
            if (current.identity.name == expected.name && current.identity.id == expected.id)
                std::atomic_store (&owner.presetIdentity, std::make_shared<const PresetIdentity> (PresetIdentity { next.name, next.id }));
        }
        if (entry.resetSound) owner.soundResetRequested.store (true);
        owner.updateHostDisplay (juce::AudioProcessor::ChangeDetails{}.withNonParameterStateChanged (true));
        if (isPublishing() || boundary.load() != replayBoundary) return interrupted();
        for (const auto& delta : entry.parameters)
            if (epochs[static_cast<size_t> (delta.index)].load() != delta.epoch) return interrupted();
        to.push_back (std::move (ownedEntry));
        revision.fetch_add (1, std::memory_order_relaxed);
        return juce::Result::ok();
    }
    void setLimits (int entries, size_t bytes)
    {
        if (! onMessageThread() || replaying) return;
        synchronize();
        maximumEntries = juce::jlimit (0, 256, entries);
        maximumBytes = juce::jmin (size_t (512) * 1024 * 1024, bytes);
        trim(); revision.fetch_add (1, std::memory_order_relaxed);
    }
    int count (bool forward) { if (! onMessageThread()) return 0; synchronize(); return isPublishing() ? 0 : static_cast<int> ((forward ? redo : undo).size()); }
    size_t bytes() { if (! onMessageThread()) return 0; synchronize(); return isPublishing() ? 0 : retainedBytes; }
    bool active() { if (! onMessageThread()) return false; synchronize(); return depth > 0; }
    std::atomic<std::uint64_t> revision { 1 };

private:
    struct WriteOrigin
    {
        WriteOrigin (SoundHistory& h, int index, float value) : previous (writer), previousIndex (writeIndex), previousValue (writeValue)
            { writer = &h; writeIndex = index; writeValue = value; }
        ~WriteOrigin() { writer = previous; writeIndex = previousIndex; writeValue = previousValue; }
        SoundHistory* previous;
        int previousIndex;
        float previousValue;
    };
    void parameterValueChanged (int index, float value) override
    {
        owner.publishModulationParameter(index);
        if (writer == this && writeIndex == index && writeValue == value) return;
        if (juce::isPositiveAndBelow (index, parameterCount)) epochs[static_cast<size_t> (index)].fetch_add (1, std::memory_order_relaxed);
    }
    void parameterGestureChanged (int, bool) override {}
    Snapshot snapshot() const
    {
        Snapshot result;
        for (size_t i = 0; i < 3; ++i)
        {
            result.assets[i] = { std::atomic_load (&owner.assets[i]), std::atomic_load (&owner.preparedTables[i]), {}, {} };
            result.assets[i + 3] = { std::atomic_load (&owner.sampleAssets[i]), {}, std::atomic_load (&owner.preparedSamples[i]), {} };
            result.assets[i + 6] = { {}, {}, {}, std::atomic_load (&owner.sampleMapAssets[i]) };
        }
        result.identity = { owner.getLoadedPresetName(), owner.getLoadedPresetId(), owner.currentProgram.load() };
        result.clip = std::atomic_load (&owner.clip);
        return result;
    }
    static bool sameIdentity (const Identity& a, const Identity& b)
        { return a.program == b.program && a.name == b.name && a.id == b.id; }
    static bool sameClip (const std::shared_ptr<const anyvoc::ClipTimeline>& a,
                          const std::shared_ptr<const anyvoc::ClipTimeline>& b)
    {
        // Two edits that produce the same notes are the same clip, even when one
        // of them allocated a fresh snapshot: the note list is the identity.
        if (a == b) return true;
        if (a == nullptr || b == nullptr) return false;
        return a->sameContent (*b);
    }
    static bool sameAsset (const AssetState& a, const AssetState& b)
    {
        // Slots 0..5 keep the original identity rule: the encoded copy decides,
        // because the prepared table or sample is derived from it. A multisample
        // slot has no single encoded copy, so its installed asset decides.
        if (a.map != b.map) return false;
        if (a.encoded == b.encoded) return true;
        return a.encoded && b.encoded && a.encoded->name == b.encoded->name
            && a.encoded->normalise == b.encoded->normalise && a.encoded->data == b.encoded->data;
    }
    void publish (size_t index, const AssetState& asset)
    {
        if (index < 3)
        {
            std::atomic_store (&owner.assets[index], asset.encoded);
            std::atomic_store (&owner.preparedTables[index], asset.table);
            owner.engine.setUserWavetable (static_cast<int> (index), asset.table);
            ++owner.wavetableRevisions[index];
        }
        else if (index < 6)
        {
            const auto slot = index - 3;
            std::atomic_store (&owner.sampleAssets[slot], asset.encoded);
            std::atomic_store (&owner.preparedSamples[slot], asset.sample);
            owner.engine.setUserSample (static_cast<int> (slot), asset.sample);
            // An undo swaps the audio underneath the analysis without touching
            // sampleRevisions, so the cached spectrum would still look current.
            // Dropping it here makes the next trip through Spectral rebuild from
            // whatever the undo actually installed.
            std::atomic_store (&owner.spectralAssets[slot], std::shared_ptr<const anyvoc::SpectralFrameCache> {});
            owner.spectralStamps[slot].store (0);
            owner.engine.setUserSpectrum (static_cast<int> (slot), nullptr);
            ++owner.spectralRevisions[slot];
        }
        else
        {
            const auto slot = index - 6;
            std::atomic_store (&owner.sampleMapAssets[slot], asset.map);
            owner.engine.setUserSampleMap (static_cast<int> (slot), asset.map ? asset.map->map : nullptr);
            ++owner.sampleMapRevisions[slot];
        }
    }
    void clear()
    {
        undo.clear(); redo.clear(); pending.reset(); retainedBytes = 0;
        revision.fetch_add (1, std::memory_order_relaxed);
    }
    size_t measure() const
    {
        std::set<const void*> counted;
        size_t bytes = 0;
        auto add = [&] (const AssetState& asset)
        {
            if (asset.encoded && counted.insert (asset.encoded.get()).second)
                bytes += sizeof (WaveAsset) + asset.encoded->data.getSize() + asset.encoded->name.getNumBytesAsUTF8();
            if (asset.table && counted.insert (asset.table.get()).second)
                bytes += sizeof (anyvoc::Wavetable) + asset.table->samples.capacity() * sizeof (float);
            if (asset.sample && counted.insert (asset.sample.get()).second)
                bytes += sizeof (anyvoc::SampleData) + static_cast<size_t> (asset.sample->audio.getNumChannels())
                    * static_cast<size_t> (asset.sample->audio.getNumSamples()) * sizeof (float);
            if (asset.map)
            {
                if (counted.insert (asset.map.get()).second)
                {
                    bytes += sizeof (SampleMapAsset) + asset.map->name.getNumBytesAsUTF8()
                        + asset.map->warnings.joinIntoString ("\n").getNumBytesAsUTF8()
                        + asset.map->sources.capacity() * sizeof (SampleMapSource);
                    if (asset.map->map)
                        bytes += sizeof (anyvoc::SampleMap) + asset.map->map->zones.capacity() * sizeof (anyvoc::SampleZone);
                    for (const auto& source : asset.map->sources)
                    {
                        if (source.encoded && counted.insert (source.encoded.get()).second)
                            bytes += sizeof (WaveAsset) + source.encoded->data.getSize() + source.encoded->name.getNumBytesAsUTF8();
                        if (source.sample && counted.insert (source.sample.get()).second)
                            bytes += sizeof (anyvoc::SampleData) + static_cast<size_t> (source.sample->audio.getNumChannels())
                                * static_cast<size_t> (source.sample->audio.getNumSamples()) * sizeof (float);
                    }
                }
            }
        };
        for (const auto* stack : { &undo, &redo }) for (const auto& entry : *stack)
        {
            bytes += sizeof (Entry) + entry->parameters.capacity() * sizeof (ParameterDelta)
                + entry->assets.capacity() * sizeof (AssetDelta) + entry->name.getNumBytesAsUTF8()
                + entry->beforeIdentity.name.getNumBytesAsUTF8() + entry->beforeIdentity.id.getNumBytesAsUTF8()
                + entry->afterIdentity.name.getNumBytesAsUTF8() + entry->afterIdentity.id.getNumBytesAsUTF8()
                + (entry->clipBefore ? entry->clipBefore->storedBytes() : 0)
                + (entry->clipAfter ? entry->clipAfter->storedBytes() : 0);
            // Only one of the pair is retained in the worst case, but the undo
            // stack keeps whichever direction it needs, so count both.
            for (const auto& asset : entry->assets) { add (asset.before); add (asset.after); }
        }
        return bytes;
    }
    void trim()
    {
        retainedBytes = measure();
        while ((! undo.empty() || ! redo.empty())
               && (undo.size() + redo.size() > static_cast<size_t> (maximumEntries) || retainedBytes > maximumBytes))
        {
            if (! undo.empty()) undo.erase (undo.begin());
            else redo.erase (redo.begin());
            retainedBytes = measure();
        }
    }
    AnyvocAudioProcessor& owner;
    const int parameterCount;
    std::unique_ptr<std::atomic<std::uint64_t>[]> epochs;
    std::atomic<std::uint64_t> boundary { 0 };
    std::atomic<unsigned> publications { 0 };
    std::uint64_t observedBoundary = 0;
    std::uint64_t transactionCounter = 0;
    std::vector<std::unique_ptr<Entry>> undo, redo;
    std::unique_ptr<Pending> pending;
    int depth = 0, maximumEntries = 64;
    bool replaying = false;
    size_t maximumBytes = size_t (128) * 1024 * 1024, retainedBytes = 0;
    inline static thread_local SoundHistory* writer = nullptr;
    inline static thread_local int writeIndex = -1;
    inline static thread_local float writeValue = 0.0f;
};

juce::AudioProcessorValueTreeState::ParameterLayout AnyvocAudioProcessor::makeParameters()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    auto f = [&](juce::String id,juce::String name,float lo,float hi,float def,float skew=1.0f,const char* unit="") {
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id,1},name,
            juce::NormalisableRange<float>(lo,hi,0.0f,skew),def,juce::AudioParameterFloatAttributes{}.withLabel(unit)));
    };
    auto i = [&](juce::String id,juce::String name,int lo,int hi,int def) {
        layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{id,1},name,lo,hi,def));
    };
    auto c = [&](juce::String id,juce::String name,juce::StringArray choices,int def=0) {
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{id,1},name,choices,def));
    };
    for(int n=1;n<=3;++n) {
        auto id="osc"+juce::String(n); auto name="Osc "+juce::String::charToString(static_cast<juce::juce_wchar>('A'+n-1))+" ";
        f(id+"Position",name+"Wave",0,1,n==1?.33f:0);
        f(id+"Level",name+"Level",0,1,n==1?.65f:0);
        i(id+"Semi",name+"Semitone",-24,24,0); f(id+"Fine",name+"Fine",-100,100,0,1,"ct");
        i(id+"Unison",name+"Unison",1,7,1); f(id+"Detune",name+"Detune",0,50,12,1,"ct"); f(id+"Pan",name+"Pan",-1,1,0);
    }
    f("subLevel","Sub Level",0,1,.12f); f("noiseLevel","Noise Level",0,1,0);
    c("filterType","Filter Type",{"Low Pass","High Pass","Band Pass"});
    f("cutoff","Cutoff",20,20000,12000,.25f,"Hz"); f("resonance","Resonance",0,.95f,.15f); f("filterEnv","Filter Envelope Amount",-1,1,0);
    for(const auto& prefix : {juce::String("amp"),juce::String("env")}) {
        auto name=prefix=="amp"?"Amp ":"Filter Env ";
        f(prefix+"Attack",juce::String(name)+"Attack",.001f,8,.01f,.3f,"s");
        f(prefix+"Decay",juce::String(name)+"Decay",.001f,8,.2f,.3f,"s");
        f(prefix+"Sustain",juce::String(name)+"Sustain",0,1,prefix=="amp"?.7f:.3f);
        f(prefix+"Release",juce::String(name)+"Release",.001f,8,.3f,.3f,"s");
    }
    for(int n=1;n<=2;++n) { auto id="lfo"+juce::String(n); f(id+"Rate","LFO "+juce::String(n)+" Rate",.05f,20,static_cast<float>(n),.4f,"Hz"); c(id+"Shape","LFO "+juce::String(n)+" Shape",{"Sine","Triangle","Saw","Square"}); }
    for(int n=1;n<=4;++n) f("macro"+juce::String(n),"Macro "+juce::String(n),0,1,0);
    for(int n=1;n<=8;++n) {
        auto id="mod"+juce::String(n),name="Mod "+juce::String(n)+" ";
        c(id+"Source",name+"Source",{"Off","LFO 1","LFO 2","Filter Env","Velocity","Mod Wheel","Macro 1","Macro 2","Macro 3","Macro 4"});
        c(id+"Dest",name+"Destination",{"Off","Cutoff","Osc A Position","Osc B Position","Osc C Position","Pitch","Level","Pan"});
        f(id+"Amount",name+"Amount",-1,1,0);
    }
    f("drive","Drive",0,1,0); f("chorusMix","Chorus Mix",0,1,0);
    f("delayMix","Delay Mix",0,1,0); f("delayTime","Delay Time",.03f,1.5f,.3f,.5f,"s"); f("delayFeedback","Delay Feedback",0,.85f,.3f);
    f("reverbMix","Reverb Mix",0,1,0); f("reverbSize","Reverb Size",0,1,.5f); f("master","Master",0,1,.65f);
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"arpEnabled",1},"Arpeggiator",false));
    c("arpRate","Arp Rate",{"1/4","1/8","1/16","1/32"},1); i("arpOctaves","Arp Octaves",1,3,1); f("arpGate","Arp Gate",.1f,.95f,.7f);
    // Stage 4B appends three arp controls at schema 20. Up was the only released
    // pattern, so it stays the default and every older project keeps its sound.
    // Append new IDs so existing hosts retain the original automation ordering.
    for(int n=1;n<=3;++n){
        const auto id="osc"+juce::String(n),name="Osc "+juce::String(n)+" ";
        c(id+"Mode",name+"Mode",{"Wavetable","Sample","Granular"});
        i(id+"Root",name+"Sample Root",24,96,60);
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id+"Loop",2},name+"Sample Loop",false));
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id+"Reverse",2},name+"Sample Reverse",false));
        f(id+"GrainSize",name+"Grain Size",.01f,.5f,.08f,.5f,"s");
        f(id+"GrainDensity",name+"Grain Density",2,80,16,.6f,"Hz");
        f(id+"GrainSpray",name+"Grain Spray",0,1,.1f);
    }
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"tempo",3},"Standalone Tempo",juce::NormalisableRange<float>(30,300,0),120,juce::AudioParameterFloatAttributes{}.withLabel("BPM")));
    for(int n=1;n<=2;++n){
        const auto id="lfo"+juce::String(n),name="LFO "+juce::String(n)+" ";
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{id+"Kind",3},name+"Pattern Type",juce::StringArray{"Basic","Random","Custom"},0));
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id+"Sync",3},name+"Tempo Sync",false));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{id+"Division",3},name+"Division",juce::StringArray{"4 bars","2 bars","1 bar","1/2","1/4","1/8","1/16","1/32","1/8 T","1/16 T","1/8 D","1/16 D"},4));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{id+"Mode",3},name+"Mode",juce::StringArray{"Free","Trigger","Envelope"},0));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{id+"Interpolation",3},name+"Interpolation",juce::StringArray{"Linear","Step"},0));
        for(int point=0;point<=32;++point)layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{id+"Point"+juce::String(point),3},name+"Point "+juce::String(point),-1.0f,1.0f,
            std::sin(juce::MathConstants<float>::twoPi*point/32.0f)));
    }
    auto filterFloat=[&](const char* id,const char* name,float lo,float hi,float def,float skew=1.0f){
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id,5},name,juce::NormalisableRange<float>(lo,hi,0,skew),def));
    };
    auto filterChoice=[&](juce::String id,juce::String name,juce::StringArray choices,int def=0){
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{id,5},name,choices,def));
    };
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"filterEnabled",5},"Filter A Enabled",true));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"filter2Enabled",5},"Filter B Enabled",false));
    filterChoice("filter2Type","Filter B Type",{"Low Pass","High Pass","Band Pass"});
    filterFloat("filter2Cutoff","Filter B Cutoff",20,20000,12000,.25f);
    filterFloat("filter2Resonance","Filter B Resonance",0,.95f,.15f);
    filterFloat("filter2Env","Filter B Envelope Amount",-1,1,0);
    filterChoice("filterRouting","Filter Routing",{"A > B","B > A","Parallel"});
    filterFloat("filterBalance","Parallel Filter Balance",0,1,.5f);
    filterChoice("filterSlope","Filter A Slope",{"12 dB","24 dB"});
    filterChoice("filter2Slope","Filter B Slope",{"12 dB","24 dB"});
    filterFloat("filterKeyTrack","Filter A Key Tracking",0,1,0);
    filterFloat("filter2KeyTrack","Filter B Key Tracking",0,1,0);
    for(const auto* source:{"osc1","osc2","osc3","sub","noise"})filterChoice(juce::String(source)+"FilterRoute",juce::String(source)+" Filter Route",{"Both","A only","B only","Bypass"});
    // Keep the old eight-choice destination parameter unchanged: normalized host
    // automation must not select a different destination after an upgrade.
    for(int route=1;route<=8;++route){
        const auto prefix="mod"+juce::String(route),name="Mod "+juce::String(route)+" ";
        filterChoice(prefix+"DestBank",name+"Destination Bank",{"Original","Filter"});
        filterChoice(prefix+"FilterTarget",name+"Filter Target",{"Filter B Cutoff","Filter A Resonance","Filter B Resonance","Parallel Balance"});
    }
    for(int osc=1;osc<=3;++osc)for(int slot=1;slot<=2;++slot){
        const auto prefix="osc"+juce::String(osc)+"Warp"+juce::String(slot);
        const auto name="Osc "+juce::String(osc)+" Warp "+juce::String(slot)+" ";
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{prefix+"Mode",6},name+"Mode",juce::StringArray{"Off","Bend +","Bend -","Pulse Width","Sync","Mirror","Fold"},0));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{prefix+"Amount",6},name+"Amount",0.0f,1.0f,0.0f));
    }
    // The v0.5 two-choice bank and four filter targets retain their normalized
    // automation mappings. A separate selector adds the six warp targets.
    for(int route=1;route<=8;++route){
        const auto prefix="mod"+juce::String(route),name="Mod "+juce::String(route)+" ";
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{prefix+"WarpEnabled",6},name+"Warp Destination",false));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{prefix+"WarpTarget",6},name+"Warp Target",juce::StringArray{"Osc A Warp 1","Osc A Warp 2","Osc B Warp 1","Osc B Warp 2","Osc C Warp 1","Osc C Warp 2"},0));
    }
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"voiceMode",7},"Voice Mode",juce::StringArray{"Poly","Mono","Legato"},0));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"glideTime",7},"Glide Time",juce::NormalisableRange<float>(0,2,0,.4f),0,juce::AudioParameterFloatAttributes{}.withLabel("s")));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"glideAlways",7},"Always Glide",false));
    for(int osc=1;osc<=3;++osc){
        const auto prefix="osc"+juce::String(osc),name="Osc "+juce::String(osc)+" ";
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{prefix+"Phase",7},name+"Start Phase",0.0f,1.0f,0.0f));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{prefix+"PhaseRandom",7},name+"Phase Random",0.0f,1.0f,0.0f));
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{prefix+"RandomUnison",7},name+"Random Unison",true));
    }
    // Append instead of extending the original seven-choice Warp Mode: changing
    // its range would reinterpret existing normalized host automation.
    for(int osc=1;osc<=3;++osc)for(int slot=1;slot<=2;++slot){
        const auto prefix="osc"+juce::String(osc)+"Warp"+juce::String(slot);
        const auto name="Osc "+juce::String(osc)+" Warp "+juce::String(slot)+" ";
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{prefix+"CrossMode",8},name+"Cross Mode",juce::StringArray{"Classic","FM","PM","AM","RM"},0));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{prefix+"CrossSource",8},name+"Cross Source",juce::StringArray{"Osc A","Osc B","Osc C","Sub","Noise"},0));
    }
    // Every pre-0.13 parameter keeps its position and normalized mapping.
    const juce::StringArray modSources {"Off","LFO 1","LFO 2","Filter Env","Velocity","Mod Wheel","Macro 1","Macro 2","Macro 3","Macro 4"};
    auto modChoice=[&](const juce::String& id,const juce::String& name,const juce::StringArray& choices){
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{id,9},name,choices,0));
    };
    auto modFloat=[&](const juce::String& id,const juce::String& name){
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id,9},name,
            juce::NormalisableRange<float>(-1.0f,1.0f,0.0f),0.0f));
    };
    for(int route=9;route<=static_cast<int>(anyvoc::modulationRouteCount);++route){
        const auto id="mod"+juce::String(route),name="Mod "+juce::String(route)+" ";
        modChoice(id+"Source",name+"Source",modSources);
        modChoice(id+"Dest",name+"Destination",{"Off","Cutoff","Osc A Position","Osc B Position","Osc C Position","Pitch","Level","Pan"});
        modFloat(id+"Amount",name+"Amount");
        modChoice(id+"DestBank",name+"Destination Bank",{"Original","Filter"});
        modChoice(id+"FilterTarget",name+"Filter Target",{"Filter B Cutoff","Filter A Resonance","Filter B Resonance","Parallel Balance"});
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id+"WarpEnabled",9},name+"Warp Destination",false));
        modChoice(id+"WarpTarget",name+"Warp Target",{"Osc A Warp 1","Osc A Warp 2","Osc B Warp 1","Osc B Warp 2","Osc C Warp 1","Osc C Warp 2"});
    }
    auto auxSources=modSources;auxSources.set(0,"None");
    for(int route=1;route<=static_cast<int>(anyvoc::modulationRouteCount);++route){
        const auto id="mod"+juce::String(route),name="Mod "+juce::String(route)+" ";
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id+"Enabled",9},name+"Enabled",true));
        modChoice(id+"Polarity",name+"Polarity",{"Original","Unipolar","Bipolar"});
        modFloat(id+"Curve",name+"Curve");
        modChoice(id+"AuxSource",name+"Aux Source",auxSources);
        modChoice(id+"AuxPolarity",name+"Aux Polarity",{"Original","Unipolar","Bipolar"});
        modFloat(id+"AuxCurve",name+"Aux Curve");
    }
    // Preserve every 0.13 parameter definition. New source selectors leave the
    // normalized mapping of the original ten-choice sources intact.
    auto sourceFloat=[&](const juce::String& id,const juce::String& name,float low,float high,float def,float skew=1.0f,const juce::String& unit={}){
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id,10},name,
            juce::NormalisableRange<float>(low,high,0.0f,skew),def,juce::AudioParameterFloatAttributes{}.withLabel(unit)));
    };
    auto sourceChoice=[&](const juce::String& id,const juce::String& name,const juce::StringArray& choices,int def=0){
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{id,10},name,choices,def));
    };
    for(int n=3;n<=static_cast<int>(anyvoc::lfoCount);++n){
        const auto id="lfo"+juce::String(n),name="LFO "+juce::String(n)+" ";
        sourceFloat(id+"Rate",name+"Rate",.05f,20,static_cast<float>(n),.4f,"Hz");
        sourceChoice(id+"Shape",name+"Shape",{"Sine","Triangle","Saw","Square"});
        sourceChoice(id+"Kind",name+"Pattern Type",{"Basic","Random","Custom"});
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id+"Sync",10},name+"Tempo Sync",false));
        sourceChoice(id+"Division",name+"Division",{"4 bars","2 bars","1 bar","1/2","1/4","1/8","1/16","1/32","1/8 T","1/16 T","1/8 D","1/16 D"},4);
        sourceChoice(id+"Mode",name+"Mode",{"Free","Trigger","Envelope"});
        sourceChoice(id+"Interpolation",name+"Interpolation",{"Linear","Step"});
        for(int point=0;point<=32;++point)layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{id+"Point"+juce::String(point),10},name+"Point "+juce::String(point),-1.0f,1.0f,
            std::sin(juce::MathConstants<float>::twoPi*point/32.0f)));
    }
    for(int n=3;n<=4;++n){
        const auto id="env"+juce::String(n),name="Env "+juce::String(n)+" ";
        sourceFloat(id+"Attack",name+"Attack",.001f,8,.01f,.3f,"s");
        sourceFloat(id+"Decay",name+"Decay",.001f,8,.2f,.3f,"s");
        sourceFloat(id+"Sustain",name+"Sustain",0,1,.3f);
        sourceFloat(id+"Release",name+"Release",.001f,8,.3f,.3f,"s");
    }
    for(int n=5;n<=static_cast<int>(anyvoc::macroCount);++n)
        sourceFloat("macro"+juce::String(n),"Macro "+juce::String(n),0,1,0);
    const juce::StringArray extendedSources {"Legacy","LFO 3","LFO 4","LFO 5","LFO 6","LFO 7","LFO 8","LFO 9","LFO 10",
        "Amp Env","Env 3","Env 4","Macro 5","Macro 6","Macro 7","Macro 8"};
    for(int route=1;route<=static_cast<int>(anyvoc::modulationRouteCount);++route){
        const auto id="mod"+juce::String(route),name="Mod "+juce::String(route)+" ";
        sourceChoice(id+"SourceExtra",name+"Extended Source",extendedSources);
        sourceChoice(id+"AuxSourceExtra",name+"Extended Aux Source",extendedSources);
    }
    // Append only: the complete 0.14 host parameter prefix remains unchanged.
    const juce::StringArray envelopeDivisions {"Instant","1/64","1/32","1/16","1/8","1/4","1/2",
        "1 bar","2 bars","4 bars","1/8 T","1/16 T","1/8 D","1/16 D"};
    for(const auto* prefix:{"amp","env","env3","env4"}){
        const juce::String id(prefix);
        const auto name=id=="amp"?juce::String("Amp "):id=="env"?juce::String("Filter Env "):id=="env3"?juce::String("Env 3 "):juce::String("Env 4 ");
        auto addFloat=[&](const char* suffix,float low,float high,float def,float skew,const juce::String& unit){
            layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id+suffix,11},name+suffix,
                juce::NormalisableRange<float>(low,high,0.0f,skew),def,juce::AudioParameterFloatAttributes{}.withLabel(unit)));
        };
        addFloat("Delay",0,8,0,.3f,"s");addFloat("Hold",0,8,0,.3f,"s");
        for(const auto* suffix:{"AttackCurve","DecayCurve","ReleaseCurve"})addFloat(suffix,-1,1,0,1,{});
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id+"TempoSync",11},name+"Tempo Sync",false));
        constexpr std::array<const char*,5> stages {"Delay","Attack","Hold","Decay","Release"};
        constexpr std::array<int,5> defaults {0,3,0,5,5};
        for(size_t stage=0;stage<stages.size();++stage)
            layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{id+stages[stage]+"Division",11},
                name+stages[stage]+" Division",envelopeDivisions,defaults[stage]));
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id+"RetriggerLegato",11},name+"Retrigger in Legato",false));
    }
    // Append only: the complete 0.15 parameter prefix and its automation remain frozen.
    for(int n=1;n<=static_cast<int>(anyvoc::lfoCount);++n){
        const auto id="lfo"+juce::String(n),name="LFO "+juce::String(n)+" ";
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id+"Phase",12},name+"Phase",
            juce::NormalisableRange<float>(0.0f,1.0f,0.0f),0.0f));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{id+"Direction",12},name+"Direction",juce::StringArray{"Forward","Reverse","Ping Pong"},0));
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id+"FollowSwing",12},name+"Follow Swing",false));
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id+"AudioRateEnabled",12},name+"Audio Rate Enabled",false));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id+"AudioRateHz",12},name+"Audio Rate",
            juce::NormalisableRange<float>(20.0f,1000.0f,0.0f,.5f),100.0f,juce::AudioParameterFloatAttributes{}.withLabel("Hz")));
    }
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"swingAmount",12},"Swing Amount",
        juce::NormalisableRange<float>(0.0f,1.0f,0.0f),0.0f));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"swingDivision",12},"Swing Grid",juce::StringArray{"1/8","1/16"},0));
    juce::StringArray phaseTargets;
    for(int n=1;n<=static_cast<int>(anyvoc::lfoCount);++n)phaseTargets.add("LFO "+juce::String(n)+" Phase");
    for(int n=1;n<=static_cast<int>(anyvoc::modulationRouteCount);++n){
        const auto id="mod"+juce::String(n),name="Mod "+juce::String(n)+" ";
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id+"LfoPhaseEnabled",12},name+"LFO Phase Destination",false));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{id+"LfoPhaseTarget",12},name+"LFO Phase Target",phaseTargets,0));
    }
    // A separate selector preserves the complete 0.16 host parameter prefix,
    // including the normalised meaning of the original Shape and Kind choices.
    for(int n=1;n<=static_cast<int>(anyvoc::lfoCount);++n)
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"lfo"+juce::String(n)+"Chaos",13},
            "LFO "+juce::String(n)+" Chaos",juce::StringArray{"Off","Lorenz","Rossler"},0));
    // Append only: all 1,192 parameters of 0.18 retain their exact mappings.
    // A separate bank preserves the legacy destination choice ranges.
    juce::StringArray macroTargets;
    for(int n=1;n<=static_cast<int>(anyvoc::macroCount);++n)macroTargets.add("Macro "+juce::String(n));
    for(int n=1;n<=static_cast<int>(anyvoc::modulationRouteCount);++n){
        const auto id="mod"+juce::String(n),name="Mod "+juce::String(n)+" ";
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id+"MacroEnabled",14},name+"Macro Destination",false));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{id+"MacroTarget",14},name+"Macro Target",macroTargets,0));
    }
    // Append only: all 1,256 parameters of 0.19..0.21 retain their exact mappings.
    const juce::StringArray extTargets {
        "Osc A Level", "Osc B Level", "Osc C Level",
        "Osc A Pan", "Osc B Pan", "Osc C Pan",
        "Osc A Detune", "Osc B Detune", "Osc C Detune",
        "Osc A Fine", "Osc B Fine", "Osc C Fine",
        "Osc A Grain Size", "Osc B Grain Size", "Osc C Grain Size",
        "Osc A Grain Density", "Osc B Grain Density", "Osc C Grain Density",
        "Osc A Grain Spray", "Osc B Grain Spray", "Osc C Grain Spray",
        "Sub Level", "Noise Level", "Filter A Key Track", "Filter B Key Track",
        "Drive", "Chorus Mix", "Delay Mix", "Delay Time", "Delay Feedback", "Reverb Mix", "Reverb Size"
    };
    for(int n=1;n<=static_cast<int>(anyvoc::modulationRouteCount);++n){
        const auto id="mod"+juce::String(n),name="Mod "+juce::String(n)+" ";
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id+"ExtEnabled",15},name+"Extended Destination",false));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{id+"ExtTarget",15},name+"Extended Target",extTargets,0));
    }
    // Stage 3A tail: three interpolation switches. Kept as a trailing append so
    // every 0.19..0.22 parameter index and every stored route field stays put.
    for(int n=1;n<=3;++n){
        const auto id="osc"+juce::String(n);
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id+"HighQuality",16},
            "Osc "+juce::String::charToString(static_cast<juce::juce_wchar>('A'+n-1))+" Interpolation",
            false,juce::AudioParameterBoolAttributes{}.withLabel("High quality")));
    }
    // Stage 3B tail: a multisample switch per oscillator. It is a separate
    // switch, not a fourth Mode choice, because inserting a choice item would
    // renormalise every saved Mode automation value. Read together, the switch
    // and Mode select four playback engines without moving an existing index.
    for(int n=1;n<=3;++n){
        const auto id="osc"+juce::String(n);
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id+"Multisample",17},
            "Osc "+juce::String::charToString(static_cast<juce::juce_wchar>('A'+n-1))+" Multisample",
            false,juce::AudioParameterBoolAttributes{}.withLabel("SFZ instrument")));
    }
    // Stage 3C tail: a spectral switch per oscillator plus the three settings
    // that only exist in spectral mode. Like the multisample switch, the mode is
    // a separate switch rather than a fourth choice entry, so no saved Mode
    // automation value is renormalised by this release.
    for(int n=1;n<=3;++n){
        const auto id="osc"+juce::String(n),letter=juce::String::charToString(static_cast<juce::juce_wchar>('A'+n-1));
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id+"Spectral",18},
            "Osc "+letter+" Spectral",false,juce::AudioParameterBoolAttributes{}.withLabel("Spectral source")));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id+"SpectralSpeed",18},
            "Osc "+letter+" Spectral Speed",juce::NormalisableRange<float>(0.0f,4.0f,0.001f),1.0f,
            juce::AudioParameterFloatAttributes{}.withLabel("Speed")));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id+"SpectralFormant",18},
            "Osc "+letter+" Spectral Formant",juce::NormalisableRange<float>(-24.0f,24.0f,0.01f),0.0f,
            juce::AudioParameterFloatAttributes{}.withLabel("Formant").withStringFromValueFunction(
                [](float v,int){return (v>0?"+":"")+juce::String(v,1)+" st";})));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id+"SpectralTilt",18},
            "Osc "+letter+" Spectral Tilt",juce::NormalisableRange<float>(-1.0f,1.0f,0.001f),0.0f,
            juce::AudioParameterFloatAttributes{}.withLabel("Tilt")));
    }
    for(int n=1;n<=anyvoc::fxSlotCount;++n){
        const auto id="fxSlot"+juce::String(n);
        // The first four slots ship holding the legacy series chain, so a project
        // that predates the rack, or a fresh instance, renders the same order of
        // Drive -> Chorus -> Delay -> Reverb it always did. Slots five to eight
        // start empty.
        const int fallback=n<=4?n:0;
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{id,19},
            "FX Slot "+juce::String(n),juce::StringArray{"Off","Drive","Chorus","Delay","Reverb","EQ","Compressor","Phaser"},fallback));
    }
    // Bus routing. Every source starts on Main and every send starts at 1.0, so
    // a fresh instance and every pre-0.25.0 project render the single path.
    for(const auto* source:{"A","B","C","Sub","Noise"})
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{juce::String("bus")+source,19},
            juce::String("Bus ")+source,juce::StringArray{"Main","Bus 1","Bus 2"},0));
    // The three ids name their bus rather than counting from one, so "bus1"
    // always means Bus 1 and never the main path by accident.
    for(const auto* bus:{"Main","1","2"}){
        const auto suffix=juce::String(bus);
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"bus"+suffix+"Level",19},
            "Bus "+suffix+" Level",juce::NormalisableRange<float>(0.0f,2.0f,0.001f),1.0f,
            juce::AudioParameterFloatAttributes{}.withLabel("Level")));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"bus"+suffix+"Send",19},
            "Bus "+suffix+" Rack Send",juce::NormalisableRange<float>(0.0f,1.0f,0.001f),1.0f,
            juce::AudioParameterFloatAttributes{}.withLabel("Send")));
    }
    for(const auto* band:{"Low","Mid","High"}){
        const auto id=juce::String("eq")+band;
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{id,19},
            juce::String("EQ ")+band,juce::NormalisableRange<float>(-18.0f,18.0f,0.01f),0.0f,
            juce::AudioParameterFloatAttributes{}.withLabel("dB")));
    }
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"eqMidFreq",19},
        "EQ Mid Frequency",juce::NormalisableRange<float>(200.0f,6000.0f,1.0f,0.4f),1000.0f,
        juce::AudioParameterFloatAttributes{}.withLabel("Hz")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"compThreshold",19},
        "Compressor Threshold",juce::NormalisableRange<float>(-48.0f,0.0f,0.01f),0.0f,
        juce::AudioParameterFloatAttributes{}.withLabel("dB")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"compRatio",19},
        "Compressor Ratio",juce::NormalisableRange<float>(1.0f,20.0f,0.01f,0.4f),4.0f,
        juce::AudioParameterFloatAttributes{}.withLabel(":1")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"compAttack",19},
        "Compressor Attack",juce::NormalisableRange<float>(0.0005f,0.5f,0.0f,0.35f),0.01f,
        juce::AudioParameterFloatAttributes{}.withLabel("s")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"compRelease",19},
        "Compressor Release",juce::NormalisableRange<float>(0.005f,2.0f,0.0f,0.5f),0.15f,
        juce::AudioParameterFloatAttributes{}.withLabel("s")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"compMakeup",19},
        "Compressor Makeup",juce::NormalisableRange<float>(0.0f,24.0f,0.01f),0.0f,
        juce::AudioParameterFloatAttributes{}.withLabel("dB")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"phaserRate",19},
        "Phaser Rate",juce::NormalisableRange<float>(0.02f,8.0f,0.0f,0.35f),0.4f,
        juce::AudioParameterFloatAttributes{}.withLabel("Hz")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"phaserDepth",19},
        "Phaser Depth",juce::NormalisableRange<float>(0.0f,1.0f,0.001f),0.6f,
        juce::AudioParameterFloatAttributes{}.withLabel("")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"phaserCentre",19},
        "Phaser Centre",juce::NormalisableRange<float>(60.0f,6000.0f,0.0f,0.35f),700.0f,
        juce::AudioParameterFloatAttributes{}.withLabel("Hz")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"phaserFeedback",19},
        "Phaser Feedback",juce::NormalisableRange<float>(0.0f,0.9f,0.001f),0.3f,
        juce::AudioParameterFloatAttributes{}.withLabel("")));
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"phaserStages",19},
        "Phaser Stages",1,8,4));
    // Stage 4B: the timeline half of the arp. Appended after the frozen prefix
    // so old automation lanes keep their indices; a project written before these
    // existed maps to Up, host sync off and no swing, which is what it played.
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"arpMode",20},
        "Arp Mode",juce::StringArray{"Up","Down","Up-Down","Random","Order"},0));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"arpSync",20},
        "Arp Host Sync",false));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"arpSwing",20},
        "Arp Swing",juce::NormalisableRange<float>(0.0f,0.75f,0.001f),0.0f,
        juce::AudioParameterFloatAttributes{}.withLabel("")));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"clipEnabled",20},
        "Clip Playback",false));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"mpeEnabled",21},
        "MPE",false));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"mpeBendRange",21},
        "MPE Bend Range",juce::StringArray{"12 semitones","24 semitones","48 semitones","96 semitones"},
        anyvoc::mpeDefaultBendRange));
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"mpeLowerMembers",21},
        "MPE Lower Members",0,anyvoc::mpeMaximumMemberChannels,
        anyvoc::sanitiseMpeZones(anyvoc::MpeZones{anyvoc::mpeMaximumMemberChannels / 2,0}).lowerMembers));
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"mpeUpperMembers",21},
        "MPE Upper Members",0,anyvoc::mpeMaximumMemberChannels,0));
    // Stage 5 appends the filter models at the very tail. Model 0 is the
    // pre-0.27.0 state variable filter, so an upgraded project renders the
    // samples it always did and no host automation index moves.
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"filterModel",22},
        "Filter A Model",juce::StringArray{"State Variable","Ladder","Notch","Peak","Allpass","Formant","Comb"},0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"filter2Model",22},
        "Filter B Model",juce::StringArray{"State Variable","Ladder","Notch","Peak","Allpass","Formant","Comb"},0));
    // Stage 5 quality tiers, appended for the same reason the models were: a
    // parameter inserted mid-list renumbers every saved automation lane.
    // Normal is the pre-0.27.0 rendering, so an upgraded project sounds the
    // same until someone moves the selector.
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"qualityTier",23},
        "Quality",juce::StringArray{"Draft","Normal","High"},static_cast<int>(anyvoc::qualityNormal)));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"renderQualityTier",23},
        "Offline Quality",juce::StringArray{"Follow","Draft","Normal","High"},0));
    // Sample-rate invariance keeps the control grid and the crossfades at a
    // fixed wall-clock time instead of a fixed sample count. Off is the
    // pre-0.27.0 behaviour the frozen cache regression pins byte for byte.
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"sampleRateInvariance",23},
        "Rate Invariance",false));
    return layout;
}

AnyvocAudioProcessor::AnyvocAudioProcessor()
 : AudioProcessor(BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true)), apvts(*this,nullptr,"ANYVOC",makeParameters())
{
    auto p=[&](const juce::String& id){return apvts.getRawParameterValue(id);};
    for(int n=0;n<3;++n) { auto id="osc"+juce::String(n+1); oscParams[static_cast<size_t>(n)]={p(id+"Position"),p(id+"Level"),p(id+"Semi"),p(id+"Fine"),p(id+"Unison"),p(id+"Detune"),p(id+"Pan"),p(id+"Mode"),p(id+"Root"),p(id+"Loop"),p(id+"Reverse"),p(id+"GrainSize"),p(id+"GrainDensity"),p(id+"GrainSpray"),p(id+"HighQuality"),p(id+"Multisample"),p(id+"Spectral"),p(id+"SpectralSpeed"),p(id+"SpectralFormant"),p(id+"SpectralTilt")}; }
    for(size_t n=0;n<envParams.size();++n){
        const auto id=n==0?juce::String("amp"):(n==1?juce::String("env"):"env"+juce::String(static_cast<int>(n)+1));
        envParams[n]={p(id+"Attack"),p(id+"Decay"),p(id+"Sustain"),p(id+"Release"),p(id+"Delay"),p(id+"Hold"),
            p(id+"AttackCurve"),p(id+"DecayCurve"),p(id+"ReleaseCurve"),p(id+"TempoSync"),
            {p(id+"DelayDivision"),p(id+"AttackDivision"),p(id+"HoldDivision"),p(id+"DecayDivision"),p(id+"ReleaseDivision")},p(id+"RetriggerLegato")};
    }
    for(size_t n=0;n<routeParams.size();++n) { auto id="mod"+juce::String(static_cast<int>(n)+1);routeParams[n]={p(id+"Source"),p(id+"Dest"),p(id+"Amount"),p(id+"DestBank"),p(id+"FilterTarget"),p(id+"WarpEnabled"),p(id+"WarpTarget"),p(id+"Enabled"),p(id+"Polarity"),p(id+"Curve"),p(id+"AuxSource"),p(id+"AuxPolarity"),p(id+"AuxCurve"),p(id+"SourceExtra"),p(id+"AuxSourceExtra"),p(id+"LfoPhaseEnabled"),p(id+"LfoPhaseTarget"),p(id+"MacroEnabled"),p(id+"MacroTarget"),p(id+"ExtEnabled"),p(id+"ExtTarget")}; }
    static_assert(storedRouteFieldCount==routeFieldCount);
    routeFieldForParameter.assign(static_cast<size_t>(getParameters().size()),-1);
    for(size_t row=0;row<routeParams.size();++row)for(size_t field=0;field<storedRouteFieldCount;++field){
        auto* parameter=apvts.getParameter("mod"+juce::String(static_cast<int>(row)+1)+modulationRouteSuffixes[field]);
        const auto slot=row*storedRouteFieldCount+field;
        routeFieldForParameter[static_cast<size_t>(parameter->getParameterIndex())]=static_cast<int>(slot);
        publishedRouteFields[slot].store(parameter->convertFrom0to1(parameter->getValue()));
    }
    for(size_t osc=0;osc<3;++osc)for(size_t slot=0;slot<2;++slot){
        const auto id="osc"+juce::String(static_cast<int>(osc)+1)+"Warp"+juce::String(static_cast<int>(slot)+1);
        warpModes[osc][slot]=p(id+"Mode");warpAmounts[osc][slot]=p(id+"Amount");
        crossModes[osc][slot]=p(id+"CrossMode");crossSources[osc][slot]=p(id+"CrossSource");
    }
    for(size_t n=0;n<macroParams.size();++n) macroParams[n]=p("macro"+juce::String(static_cast<int>(n)+1));
    sub=p("subLevel");noise=p("noiseLevel");cutoff=p("cutoff");resonance=p("resonance");filterEnv=p("filterEnv");filterType=p("filterType");drive=p("drive");master=p("master");
    filterEnabled=p("filterEnabled");filter2Enabled=p("filter2Enabled");filter2Cutoff=p("filter2Cutoff");filter2Resonance=p("filter2Resonance");filter2Env=p("filter2Env");filter2Type=p("filter2Type");filterModel=p("filterModel");filter2Model=p("filter2Model");qualityTier=p("qualityTier");renderQualityTier=p("renderQualityTier");sampleRateInvariance=p("sampleRateInvariance");
    filterRouting=p("filterRouting");filterBalance=p("filterBalance");filterSlope=p("filterSlope");filter2Slope=p("filter2Slope");filterKeyTrack=p("filterKeyTrack");filter2KeyTrack=p("filter2KeyTrack");
    const std::array<const char*,5> sourceRoutes{"osc1FilterRoute","osc2FilterRoute","osc3FilterRoute","subFilterRoute","noiseFilterRoute"};
    for(size_t n=0;n<5;++n)filterRoutes[n]=p(sourceRoutes[n]);
    chorus=p("chorusMix");delayMix=p("delayMix");delayTime=p("delayTime");delayFeedback=p("delayFeedback");reverb=p("reverbMix");reverbSize=p("reverbSize");
    for(int n=0;n<anyvoc::fxSlotCount;++n) fxSlotParams[static_cast<size_t>(n)]=p("fxSlot"+juce::String(n+1));
    eqLowParam=p("eqLow");eqMidParam=p("eqMid");eqHighParam=p("eqHigh");eqMidFreqParam=p("eqMidFreq");
    compThreshold=p("compThreshold");compRatio=p("compRatio");compAttack=p("compAttack");compRelease=p("compRelease");compMakeup=p("compMakeup");
    phaserRate=p("phaserRate");phaserDepth=p("phaserDepth");phaserCentre=p("phaserCentre");phaserFeedback=p("phaserFeedback");phaserStages=p("phaserStages");
    const char* busSources[]{"busA","busB","busC","busSub","busNoise"};
    for(size_t n=0;n<5;++n) busRouteParams[n]=p(busSources[n]);
    {const char* levelIds[]{"busMainLevel","bus1Level","bus2Level"};const char* sendIds[]{"busMainSend","bus1Send","bus2Send"};for(size_t n=0;n<3;++n){busLevelParams[n]=p(levelIds[n]);busRackSendParams[n]=p(sendIds[n]);}}
    arpEnabled=p("arpEnabled");arpRate=p("arpRate");arpOctaves=p("arpOctaves");arpGate=p("arpGate");
    arpMode=p("arpMode");arpSync=p("arpSync");arpSwing=p("arpSwing");clipEnabled=p("clipEnabled");
    mpeEnabled=p("mpeEnabled");mpeBendRange=p("mpeBendRange");mpeLowerMembers=p("mpeLowerMembers");mpeUpperMembers=p("mpeUpperMembers");
    tempo=p("tempo");swingAmount=p("swingAmount");swingDivision=p("swingDivision");
    voiceMode=p("voiceMode");glideTime=p("glideTime");glideAlways=p("glideAlways");
    for(size_t osc=0;osc<3;++osc){const auto prefix="osc"+juce::String(static_cast<int>(osc)+1);oscPhases[osc]=p(prefix+"Phase");oscPhaseRandom[osc]=p(prefix+"PhaseRandom");oscRandomUnison[osc]=p(prefix+"RandomUnison");}
    for(size_t n=0;n<lfoRates.size();++n){
        const auto id="lfo"+juce::String(static_cast<int>(n)+1);
        lfoRates[n]=p(id+"Rate");lfoShapes[n]=p(id+"Shape");
        lfoPhaseOffset[n]=p(id+"Phase");lfoDirection[n]=p(id+"Direction");lfoFollowSwing[n]=p(id+"FollowSwing");
        lfoAudioRateEnabled[n]=p(id+"AudioRateEnabled");lfoAudioRateHz[n]=p(id+"AudioRateHz");
        lfoChaos[n]=p(id+"Chaos");
        lfoSync[n]=p(id+"Sync");lfoDivision[n]=p(id+"Division");lfoMode[n]=p(id+"Mode");lfoInterpolation[n]=p(id+"Interpolation");lfoKind[n]=p(id+"Kind");
        for(int point=0;point<=32;++point)lfoPoints[n][static_cast<size_t>(point)]=p(id+"Point"+juce::String(point));
    }
    formats.registerBasicFormats(); arpMidi.ensureSize(32768);
    juce::AudioBuffer<float> bell(2,96000);
    const double fundamental=juce::MidiMessage::getMidiNoteInHertz(60);
    for(int n=0;n<bell.getNumSamples();++n){
        const double t=n/48000.0;
        for(int c=0;c<2;++c){
            double value=0;
            for(int partial=0;partial<4;++partial){
                const double ratio=std::array<double,4>{1,2.01,3.98,6.02}[static_cast<size_t>(partial)];
                value+=std::sin(juce::MathConstants<double>::twoPi*fundamental*ratio*t+c*partial*.07)*std::exp(-t*(1.9+partial*1.6))/(1+partial*1.7);
            }
            bell.setSample(c,n,static_cast<float>(value*.47*juce::jmin(1.0,t/.002)*juce::jmin(1.0,(2.0-t)/.02)));
        }
    }
    factorySample=anyvoc::SynthEngine::makeSample(bell,48000);
    factorySampleAsset=encodeSample(bell,"Copper Bell (Anyvoc)");
    history=std::make_unique<SoundHistory>(*this);
}

AnyvocAudioProcessor::~AnyvocAudioProcessor() { history.reset(); }
void AnyvocAudioProcessor::beginUserEdit(const juce::String& label) { history->begin(label); }
void AnyvocAudioProcessor::endUserEdit() { history->end(); }
void AnyvocAudioProcessor::setUserParameter(const juce::String& id,float plainValue)
{
    if(!SoundHistory::onMessageThread() || !std::isfinite(plainValue))return;
    if(auto* parameter=apvts.getParameter(id)){
        SoundHistory::Scope edit(history.get(),"Change "+parameter->getName(128));
        history->write(*parameter,parameter->convertTo0to1(plainValue));
    }
}
bool AnyvocAudioProcessor::canUndo() const { return history->available(false); }
bool AnyvocAudioProcessor::canRedo() const { return history->available(true); }
juce::String AnyvocAudioProcessor::getUndoName() const { return history->name(false); }
juce::String AnyvocAudioProcessor::getRedoName() const { return history->name(true); }
juce::Result AnyvocAudioProcessor::undoUserEdit() { return history->replay(false); }
juce::Result AnyvocAudioProcessor::redoUserEdit() { return history->replay(true); }
std::uint64_t AnyvocAudioProcessor::getHistoryRevision() const { history->synchronize();return history->revision.load(); }
int AnyvocAudioProcessor::getUndoCount() const { return history->count(false); }
int AnyvocAudioProcessor::getRedoCount() const { return history->count(true); }
size_t AnyvocAudioProcessor::getHistoryBytes() const { return history->bytes(); }
bool AnyvocAudioProcessor::isUserEditActive() const { return history->active(); }
void AnyvocAudioProcessor::setHistoryLimits(int entries,size_t bytes) { history->setLimits(entries,bytes); }

void AnyvocAudioProcessor::publishModulationParameter(int index) noexcept
{
    if(index<0 || static_cast<size_t>(index)>=routeFieldForParameter.size())return;
    const auto slot=routeFieldForParameter[static_cast<size_t>(index)];
    if(slot<0)return;
    RoutePublicationScope publication(*this);
    const auto* parameter=static_cast<const juce::RangedAudioParameter*>(getParameters()[index]);
    // Read the actual parameter, not the callback payload or APVTS's later raw
    // update. Nested host restores can make an older notification stale. JUCE's
    // pinned per-parameter listener lock serializes same-field callbacks, and
    // this read/store contains no external callout, allocation, or new lock.
    publishedRouteFields[static_cast<size_t>(slot)].store(parameter->convertFrom0to1(parameter->getValue()));
}

void AnyvocAudioProcessor::readAudioModulationRoutes(
    std::array<anyvoc::ModRoute,anyvoc::modulationRouteCount>& result)
{
    // All bookkeeping and these route loads use sequential consistency. There
    // is one fixed-size attempt, never a wait for the message/host thread.
    const auto revision=routePublicationRevision.load();
    if(routePublications.load()==0){
        std::array<float,anyvoc::modulationRouteCount*storedRouteFieldCount> fields;
        for(size_t i=0;i<fields.size();++i)fields[i]=publishedRouteFields[i].load();
        if(routePublications.load()==0 && revision==routePublicationRevision.load()){
            for(size_t n=0;n<audioRoutes.size();++n){
                const auto* p=fields.data()+n*storedRouteFieldCount;auto& route=audioRoutes[n];
                route.source=p[routeSourceExtra]>0?static_cast<int>(p[routeSourceExtra])+9:static_cast<int>(p[routeSource]);
                route.auxSource=p[routeAuxSourceExtra]>0?static_cast<int>(p[routeAuxSourceExtra])+9:static_cast<int>(p[routeAuxSource]);
                if(p[routeExtEnabled]>.5f)route.destination=anyvoc::extendedDestinationId(static_cast<int>(p[routeExtTarget]));
                else if(p[routeMacroEnabled]>.5f)route.destination=anyvoc::macroDestinationId(static_cast<int>(p[routeMacroTarget]));
                else if(p[routeLfoPhaseEnabled]>.5f)route.destination=18+static_cast<int>(p[routeLfoPhaseTarget]);
                else if(p[routeWarpEnabled]>.5f)route.destination=12+static_cast<int>(p[routeWarpTarget]);
                else route.destination=p[routeDestinationBank]>.5f?8+static_cast<int>(p[routeFilterTarget]):static_cast<int>(p[routeDestination]);
                route.amount=p[routeAmount];route.enabled=p[routeEnabled]>.5f;
                route.polarity=static_cast<int>(p[routePolarity]);route.curve=p[routeCurve];
                route.auxPolarity=static_cast<int>(p[routeAuxPolarity]);route.auxCurve=p[routeAuxCurve];
            }
        }
    }
    result=audioRoutes;
}

anyvoc::SynthSettings AnyvocAudioProcessor::readSettings()
{
    anyvoc::SynthSettings s;
    s.voiceMode=static_cast<int>(v(voiceMode));s.glideTime=v(glideTime);s.glideAlways=v(glideAlways)>.5f;
    for(size_t osc=0;osc<3;++osc){s.osc[osc].phase=v(oscPhases[osc]);s.osc[osc].phaseRandom=v(oscPhaseRandom[osc]);s.osc[osc].randomUnison=v(oscRandomUnison[osc])>.5f;}
    for(size_t n=0;n<3;++n) { const auto& p=oscParams[n];auto& o=s.osc[n];o.position=v(p.position);o.level=v(p.level);o.semitone=v(p.semi);o.fine=v(p.fine);o.unison=static_cast<int>(v(p.unison));o.detune=v(p.detune);o.pan=v(p.pan);o.mode=static_cast<int>(v(p.mode));o.rootNote=static_cast<int>(v(p.root));o.sampleLoop=v(p.loop)>.5f;o.sampleReverse=v(p.reverse)>.5f;o.grainSize=v(p.grainSize);o.grainDensity=v(p.grainDensity);o.grainSpray=v(p.grainSpray);o.highQuality=v(p.highQuality)>.5f;if(v(p.spectral)>.5f)o.mode=4;else if(v(p.multisample)>.5f)o.mode=3;
        o.spectralSpeed=static_cast<double>(v(p.spectralSpeed));o.spectralFormant=static_cast<double>(v(p.spectralFormant));o.spectralTilt=static_cast<double>(v(p.spectralTilt)); }
    for(size_t osc=0;osc<3;++osc)for(size_t slot=0;slot<2;++slot){
        s.osc[osc].warpMode[slot]=static_cast<int>(v(warpModes[osc][slot]));s.osc[osc].warpAmount[slot]=v(warpAmounts[osc][slot]);
        s.osc[osc].crossMode[slot]=static_cast<int>(v(crossModes[osc][slot]));s.osc[osc].crossSource[slot]=static_cast<int>(v(crossSources[osc][slot]));
    }
    s.sub=v(sub);s.noise=v(noise);s.cutoff=v(cutoff);s.resonance=v(resonance);s.filterEnv=v(filterEnv);s.filterType=static_cast<int>(v(filterType));s.drive=v(drive);s.master=v(master);
    s.filterEnabled=v(filterEnabled)>.5f;s.filter2Enabled=v(filter2Enabled)>.5f;s.filter2Cutoff=v(filter2Cutoff);s.filter2Resonance=v(filter2Resonance);s.filter2Env=v(filter2Env);s.filter2Type=static_cast<int>(v(filter2Type));s.filterModel=static_cast<int>(v(filterModel));s.filter2Model=static_cast<int>(v(filter2Model));
    // Index 0 of the offline selector is "Follow": an offline bounce reuses
    // whatever tier the live program is on.
    s.qualityTier=static_cast<int>(v(qualityTier));
    {const auto renderIndex=static_cast<int>(v(renderQualityTier));
     s.renderQualityTier=renderIndex<=0 ? -1 : renderIndex-1;}
    s.sampleRateInvariance=v(sampleRateInvariance)>.5f;
    s.filterRouting=static_cast<int>(v(filterRouting));s.filterBalance=v(filterBalance);s.filterSlope=static_cast<int>(v(filterSlope));s.filter2Slope=static_cast<int>(v(filter2Slope));s.filterKeyTrack=v(filterKeyTrack);s.filter2KeyTrack=v(filter2KeyTrack);
    for(size_t n=0;n<5;++n)s.filterRoutes[n]=static_cast<int>(v(filterRoutes[n]));
    for(size_t n=0;n<envParams.size();++n){
        const auto& p=envParams[n];auto& e=n==0?s.amp:(n==1?s.filter:s.extraEnvelopes[n-2]);
        e.attack=v(p.attack);e.decay=v(p.decay);e.sustain=v(p.sustain);e.release=v(p.release);
        e.delay=v(p.delay);e.hold=v(p.hold);e.attackCurve=v(p.attackCurve);e.decayCurve=v(p.decayCurve);e.releaseCurve=v(p.releaseCurve);
        e.tempoSync=v(p.tempoSync)>.5f;e.retriggerLegato=v(p.retriggerLegato)>.5f;
        for(size_t stage=0;stage<e.divisions.size();++stage)e.divisions[stage]=static_cast<int>(v(p.divisions[stage]));
    }
    for(size_t n=0;n<lfoRates.size();++n){
        s.lfoRate[n]=v(lfoRates[n]);s.lfoShape[n]=getLfoShape(static_cast<int>(n));
        s.lfoPhaseOffset[n]=v(lfoPhaseOffset[n]);s.lfoDirection[n]=static_cast<int>(v(lfoDirection[n]));s.lfoFollowSwing[n]=v(lfoFollowSwing[n])>.5f;
        s.lfoAudioRateEnabled[n]=v(lfoAudioRateEnabled[n])>.5f;s.lfoAudioRateHz[n]=v(lfoAudioRateHz[n]);
        s.lfoSync[n]=v(lfoSync[n])>.5f;s.lfoDivision[n]=static_cast<int>(v(lfoDivision[n]));s.lfoMode[n]=static_cast<int>(v(lfoMode[n]));s.lfoInterpolation[n]=static_cast<int>(v(lfoInterpolation[n]));
        for(size_t point=0;point<33;++point)s.lfoPoints[n][point]=v(lfoPoints[n][point]);
    }
    s.swingAmount=v(swingAmount);s.swingDivision=static_cast<int>(v(swingDivision));
    for(size_t n=0;n<macroParams.size();++n)s.macros[n]=v(macroParams[n]);
    readAudioModulationRoutes(s.routes);
    s.chorus=v(chorus);s.delayMix=v(delayMix);s.delayTime=v(delayTime);s.delayFeedback=v(delayFeedback);s.reverb=v(reverb);s.reverbSize=v(reverbSize);
    for(size_t n=0;n<static_cast<size_t>(anyvoc::fxSlotCount);++n){
        const int choice=static_cast<int>(v(fxSlotParams[n]));
        s.fxSlots[n]=choice>0?choice-1:anyvoc::fxNone;
    }
    s.eqLow[0]=v(eqLowParam);s.eqMid[0]=v(eqMidParam);s.eqHigh[0]=v(eqHighParam);s.eqMidFrequency=v(eqMidFreqParam);
    s.compressorThreshold=v(compThreshold);s.compressorRatio=v(compRatio);s.compressorAttack=v(compAttack);
    s.compressorRelease=v(compRelease);s.compressorMakeup=v(compMakeup);
    s.phaserRate=v(phaserRate);s.phaserDepth=v(phaserDepth);s.phaserCentre=v(phaserCentre);
    s.phaserFeedback=v(phaserFeedback);s.phaserStages=static_cast<int>(v(phaserStages));
    for(size_t n=0;n<5;++n) s.busRoute[n]=static_cast<int>(v(busRouteParams[n]));
    for(size_t n=0;n<3;++n){s.busLevel[n]=v(busLevelParams[n]);s.busRackSend[n]=v(busRackSendParams[n]);}
    s.mpeEnabled=v(mpeEnabled)>.5f;
    s.mpeZones=anyvoc::sanitiseMpeZones(anyvoc::MpeZones{static_cast<int>(v(mpeLowerMembers)),static_cast<int>(v(mpeUpperMembers))});
    s.mpeBendRange=static_cast<int>(v(mpeBendRange));
    return s;
}

void AnyvocAudioProcessor::prepareToPlay(double sr,int maxBlock)
{
    MacroResetScope reset(macroResetEpoch);
    sampleRate=sr;
    engine.prepare(sr,maxBlock);
    // Nothing in the rack delays the signal: every stage runs on the block it
    // was handed, so the plugin reports no latency and the host compensates
    // other plugins against a zero. Reordering is a 5 ms fade, not a delay.
    setLatencySamples(0);
    engine.setSettings(readSettings());
    clearArp();
    arpWasEnabled=false;
    wasPlaying=false;
    outputLevel.store(0);
}
// Stage 4B: the clip sequencer.
//
// A clip is an immutable snapshot of notes on a quarter-note timeline and the
// scheduler below keeps one bit per note saying whether it is sounding. Each
// block asks the clip what belongs in the window the transport just gave us, so
// a tempo change, a seek, a loop wrap and a stop are all handled by the same
// comparison: a note whose start lies in the window starts, a note whose end
// passed releases. Nothing here counts samples across blocks, which is what
// makes a jump harmless.
void AnyvocAudioProcessor::renderClip(int samples,double bpm,double ppq,bool hasPpq,bool playing)
{
    clipMidi.clear();
    const auto current=std::atomic_load(&clip);
    if(current==nullptr){
        if(clipRendered!=nullptr){ownership.releaseOwner(anyvoc::NoteOwnership::clip,clipMidi,0);
            clipScheduler.reset();clipRendered=nullptr;}
        clipWasEnabled=false;
        return;
    }
    if(current.get()!=clipRendered){
        // A new snapshot was published. Whatever the previous one owned is
        // released at the top of this block rather than trusted to a list that no
        // longer exists.
        ownership.releaseOwner(anyvoc::NoteOwnership::clip,clipMidi,0);
        clipScheduler.reset();
        clipRendered=current.get();
        clipLastPpq=anyvoc::ClipTimeline::wrappedPpq(ppq,current->lengthPpq());
        clipLastBlock=samples;
        clipWasEnabled=false;
    }
    clipWasEnabled=true;
    if(!(hasPpq && playing && std::isfinite(ppq))){
        // No running timeline means no grid to place a note on: hold nothing.
        ownership.releaseOwner(anyvoc::NoteOwnership::clip,clipMidi,0);
        clipScheduler.reset();
        clipLastPpq=anyvoc::ClipTimeline::wrappedPpq(ppq,current->lengthPpq());
        clipLastBlock=0;
        return;
    }
    const double tempo=juce::jlimit(20.0,400.0,bpm);
    const double ppqPerSample=tempo/(60.0*sampleRate);
    const double length=current->lengthPpq();
    const double fromPpq=anyvoc::ClipTimeline::wrappedPpq(ppq,length);
    // A seek or a loop wrap is a window that does not continue the last one.
    const double expected=clipLastPpq+static_cast<double>(clipLastBlock)*ppqPerSample;
    const double tolerance=1.0e-6;
    if(std::abs(fromPpq-expected)>tolerance
       && std::abs(fromPpq-(expected-length))>tolerance
       && std::abs(fromPpq-(expected+length))>tolerance){
        ownership.releaseOwner(anyvoc::NoteOwnership::clip,clipMidi,0);
        clipScheduler.reset();
    }
    const double window=static_cast<double>(samples)*ppqPerSample;
    const double toPpq=fromPpq+window;
    if(toPpq>=length){
        // The tail of this pass and the head of the next both belong to this block.
        clipScheduler.render(*current,fromPpq,length,ppqPerSample,samples-1,clipMidi);
        clipScheduler.render(*current,0.0,toPpq-length,ppqPerSample,samples-1,clipMidi);
        clipLastPpq=toPpq-length;
    }
    else{
        clipScheduler.render(*current,fromPpq,toPpq,ppqPerSample,samples-1,clipMidi);
        clipLastPpq=toPpq;
    }
    clipLastBlock=samples;
   }

void AnyvocAudioProcessor::installClip(std::shared_ptr<const anyvoc::ClipTimeline> next)
{
    // Message thread only. The audio thread notices the new pointer on its next
    // block and releases whatever the old snapshot owned.
    std::atomic_store(&clip,std::move(next));
    clipRevision.fetch_add(1,std::memory_order_relaxed);
}

std::shared_ptr<const anyvoc::ClipTimeline> AnyvocAudioProcessor::getClip() const
{
    return std::atomic_load(&clip);
}

bool AnyvocAudioProcessor::setClip(std::vector<anyvoc::ClipNote> notes,double lengthPpq,const juce::String& name)
{
    if(!SoundHistory::onMessageThread())return false;
    auto next=anyvoc::ClipTimeline::create(std::move(notes),lengthPpq,name);
    if(next==nullptr)return false;
    SoundHistory::Scope edit(history.get(),"Edit clip");
    installClip(std::move(next));
    return true;
}

bool AnyvocAudioProcessor::clearClip()
{
    if(!SoundHistory::onMessageThread())return false;
    if(getClip()==nullptr)return true;
    SoundHistory::Scope edit(history.get(),"Clear clip");
    installClip(nullptr);
    return true;
}

int AnyvocAudioProcessor::getClipNoteCount() const
{
    const auto current=getClip();
    return current!=nullptr?current->noteCount():0;
}

double AnyvocAudioProcessor::getClipLengthPpq() const
{
    const auto current=getClip();
    return current!=nullptr?current->lengthPpq():0.0;
}

juce::String AnyvocAudioProcessor::getClipName() const
{
    const auto current=getClip();
    return current!=nullptr?current->name():juce::String{};
}

void AnyvocAudioProcessor::resetEngine()
{
    MacroResetScope reset(macroResetEpoch);
    engine.reset();
}
void AnyvocAudioProcessor::releaseResources() { resetEngine();clearArp(); }
double AnyvocAudioProcessor::getTailLengthSeconds() const
{
    // The rack is reorderable, so the tail is what the loaded order actually
    // rings for: a remain-on-Delay still echoes after the note, and Reverb is
    // the long one. Asking the slots instead of the fixed 0.24.0 chain means a
    // project with every slot Off reports only the envelope release, and a
    // project that moved Reverb to slot one is not credited with a tail it no
    // longer has.
    const double delaySeconds=juce::jmax(0.001,static_cast<double>(v(delayTime)));
    const double delayTail=v(delayMix)>0.0001f
        ? delaySeconds*juce::jmax(1.0,std::log(0.0001)/std::log(juce::jmax(0.001,static_cast<double>(v(delayFeedback)))))
        : 0.0;
    double rackTail=0.0;
    for(int slot=0;slot<anyvoc::fxSlotCount;++slot){
        const int choice=static_cast<int>(v(fxSlotParams[static_cast<size_t>(slot)]));
        if(choice<=0)continue;
        switch(choice-1){
            case anyvoc::fxDelay: rackTail=juce::jmax(rackTail,delayTail); break;
            // JUCE's Reverb has no tail query; 15 s is the ceiling the fixed
            // chain used and it stays the honest upper bound here.
            case anyvoc::fxReverb: if(v(reverb)>0.0001f)rackTail=juce::jmax(rackTail,15.0); break;
            // Chorus, EQ, Compressor and Phaser have no ringing state: their
            // output stops the moment the input does, so they add nothing here.
            default: break;
        }
    }
    anyvoc::EnvelopeSettings ampEnvelope;
    ampEnvelope.release=v(envParams[0].release);ampEnvelope.tempoSync=v(envParams[0].tempoSync)>.5f;
    ampEnvelope.divisions[4]=static_cast<int>(v(envParams[0].divisions[4]));
    const double tailTempo=hostTempo.load()?actualTempo.load():v(tempo);
    return anyvoc::envelopeStageSeconds(ampEnvelope,4,tailTempo)+rackTail+.1;
}
bool AnyvocAudioProcessor::isBusesLayoutSupported(const BusesLayout& l) const {return l.getMainInputChannelSet().isDisabled() && (l.getMainOutputChannelSet()==juce::AudioChannelSet::stereo() || l.getMainOutputChannelSet()==juce::AudioChannelSet::mono());}
void AnyvocAudioProcessor::clearArp()
{
    arpKeys.fill(ArpKey{});arpSustain.fill(false);arpCandidateCount=0;arpStampOrderCount=0;
    arpNote=-1;arpChannel=1;arpIndex=0;stepRemaining=0;gateRemaining=0;
    arpLastSlot=-1;arpHostStep=std::numeric_limits<int>::min();arpHostGateEnd=0;
    // Anything the arp started belongs to it. Dropping its claims here means a
    // reset can never leave a key sounding that another owner also holds.
    ownership.releaseOwner(anyvoc::NoteOwnership::arpeggiator,arpMidi,0);
}

// Stage 4B: host locking.
//
// With host sync off, or with no host timeline at all (standalone, offline
// render without a playhead), the arp keeps the free-running sample clock it has
// used since 0.20.2: a step counter and a gate counter, both advanced once per
// sample. With sync on and a playing timeline, the step boundary is a position
// on the host's PPQ grid instead of a count of samples elapsed, so a tempo
// change or a seek lands the next step exactly where the host says it belongs.
//
// The grid comes from the same arithmetic the free clock used:
//   rateChoice as 1/4, 1/8, 1/16, 1/32 note = 1, 1/2, 1/4, 1/8 of a beat.
// A slot is due when its fire time has passed; a step fires when the due slot is
// not the one that fired last. That single rule covers a tempo change (slots
// advance at a different rate), a forward seek (slot jumps, fires once), a
// backwards seek or loop wrap (slot goes back, fires once) and a stop (no new
// slots, so nothing fires), without ever needing to know how many samples the
// host skipped.
//
// Swing is a PPQ offset on odd slots, so it survives tempo changes and seeks for
// the same reason the grid does. At 0 the grid is untouched.
static double arpStepPpq (int rateChoice)
{
    static const double beats[] { 1.0, 0.5, 0.25, 0.125 };
    return beats[juce::jlimit (0, 3, rateChoice)];
}

namespace
{
// Pattern order. Up stays index 0 so a project that never wrote arpMode lands on
// exactly the sequence it played before.
int arpSequenceIndex (int mode, int step, int total, std::uint64_t seed)
{
    if (total <= 0) return 0;
    switch (mode)
    {
        case 1: // Down: the same candidate list, played from the top.
            return total - 1 - (step % total);
        case 2: // Up-Down: up without repeating either end, then back down.
        {
            const int span = total > 1 ? 2 * total - 2 : 1;
            const int walk = step % span;
            return walk < total ? walk : span - walk;
        }
        case 3: // Random: a well-mixed, deterministic pick so a rerun matches.
        {
            std::uint64_t x = seed * 6364136223846793005ull + 1442695040888963407ull;
            x ^= x >> 33; x *= 0xff51afd7ed558ccdull; x ^= x >> 33;
            return static_cast<int> (x % static_cast<std::uint64_t> (total));
        }
        default: // Up and Order share the counter; Order also swaps the list.
            return step % total;
    }
}
}

juce::MidiBuffer& AnyvocAudioProcessor::processArp(juce::MidiBuffer& midi,int samples,double bpm)
{
    const bool enabled=v(arpEnabled)>.5f;
    if(enabled!=arpWasEnabled){resetEngine();clearArp();arpWasEnabled=enabled;}
    if(!enabled){
        // The arp being off says nothing about the clip: they are two generators
        // that share a timeline and an ownership table, not one switch. Skipping
        // the clip here would make a project with the arp disabled play silently.
        arpMidi.clear();
        // With the arp off the host's own notes are passed straight through, as
        // they always were. Only the clip is added on top of them.
        for(const auto metadata:midi)arpMidi.addEvent(metadata.getMessage(),metadata.samplePosition);
        if(v(clipEnabled)>.5f)renderClip(samples,bpm,arpHostPpq,arpHostHasPpq,arpHostPlaying);
        else if(clipWasEnabled){
            ownership.releaseOwner(anyvoc::NoteOwnership::clip,arpMidi,0);
            clipRendered=nullptr;clipWasEnabled=false;
        }
        for(const auto metadata:clipMidi){
            const auto message=metadata.getMessage();
            if(message.isNoteOn()){
                if(ownership.claim(anyvoc::NoteOwnership::clip,message.getChannel(),
                                   message.getNoteNumber(),message.getFloatVelocity()))
                    arpMidi.addEvent(message,metadata.samplePosition);
            }
            else if(message.isNoteOff()){
                if(ownership.release(anyvoc::NoteOwnership::clip,message.getChannel(),
                                     message.getNoteNumber()))
                    arpMidi.addEvent(message,metadata.samplePosition);
            }
            else arpMidi.addEvent(message,metadata.samplePosition);
        }
        return arpMidi;
    }
    arpGenerated.clear();
    auto it=midi.cbegin(),end=midi.cend();
    const double arpTempo=juce::jlimit(20.0,400.0,bpm);
    const int rateChoice=static_cast<int>(v(arpRate));
    const int mode=static_cast<int>(v(arpMode));
    const bool hostLocked=v(arpSync)>.5f && arpHostHasPpq;
    const bool hostSync=hostLocked && arpHostPlaying;
    // Sync on with a stopped transport is a pause, not a switch back to the free
    // clock: the arp keeps tracking the keys so held notes resume on the next
    // play, but it releases its gate and fires nothing until the host runs.
    const bool hostPaused=hostLocked && !arpHostPlaying;
    if(hostPaused && arpNote>=0){
        arpGenerated.addEvent(juce::MidiMessage::noteOff(arpChannel,arpNote),0);arpNote=-1;
    }
    if(hostPaused){gateRemaining=0.0;arpLastSlot=-1;}
    const double freeStep=sampleRate*60.0/arpTempo/std::pow(2.0,static_cast<double>(rateChoice));
    const double stepPpq=arpStepPpq(rateChoice);
    const double swing=juce::jlimit(0.0,0.75,static_cast<double>(v(arpSwing)));
    const double samplesPerPpq=60.0*sampleRate/arpTempo;
    if(!hostLocked){arpHostStep=std::numeric_limits<int>::min();arpLastSlot=-1;}
    else if(arpHostStep!=std::numeric_limits<int>::min()){
        // A seek back, or a loop wrap, shows up as a block start that the elapsed
        // samples cannot explain. Cut the sounding pulse and let the next slot fire.
        const double elapsedPpq=static_cast<double>(samples)/samplesPerPpq;
        const double anchor=static_cast<double>(arpHostStep)*stepPpq;
        if(arpHostPpq<anchor-elapsedPpq-1.0e-9){
            if(arpNote>=0){arpGenerated.addEvent(juce::MidiMessage::noteOff(arpChannel,arpNote),0);arpNote=-1;}
            gateRemaining=0.0;arpLastSlot=-1;
        }
    }
    for(int pos=0;pos<samples;++pos){
        bool candidatesDirty=false;
        // Keep the host's ordering for simultaneous events, then advance the gate.
        while(it!=end && (*it).samplePosition<=pos){
            auto m=(*it).getMessage(); ++it;
            if(m.isNoteOn()){
                auto& key=arpKeys[static_cast<size_t>((m.getChannel()-1)*128+m.getNoteNumber())];
                const bool wasEligible=key.eligible();
                if(key.pressCount<std::numeric_limits<std::uint32_t>::max())++key.pressCount;
                key.velocity=m.getFloatVelocity();key.latched=false;
                if(!wasEligible && key.eligible() && arpStampOrderCount<16*128)
                    arpStampOrder[static_cast<size_t>(arpStampOrderCount++)]=
                        (m.getChannel()-1)*128+m.getNoteNumber();
                candidatesDirty|=wasEligible!=key.eligible();
            }
            else if(m.isNoteOff()){
                const auto channel=static_cast<size_t>(m.getChannel()-1);
                auto& key=arpKeys[channel*128+static_cast<size_t>(m.getNoteNumber())];
                if(key.pressCount>0){
                    const bool wasEligible=key.eligible();
                    if(--key.pressCount==0)key.latched=arpSustain[channel];
                    candidatesDirty|=wasEligible!=key.eligible();
                }
            }
            else if(m.isAllNotesOff() || m.isAllSoundOff()){
                const auto channel=static_cast<size_t>(m.getChannel()-1);
                for(size_t n=0;n<128;++n){
                    auto& key=arpKeys[channel*128+n];
                    candidatesDirty|=key.eligible();key=ArpKey{};
                }
                // Channel panic clears its keys, not its controller state or other channels.
                // The forwarded message releases (123) or kills (120) that channel's voices.
                if(arpNote>=0 && arpChannel==m.getChannel()){arpNote=-1;gateRemaining=0;}
                arpGenerated.addEvent(m,pos);
            }
            else if(m.isController() && (m.getControllerNumber()==64 || m.getControllerNumber()==121)){
                const auto channel=static_cast<size_t>(m.getChannel()-1);
                const bool resetControllers=m.getControllerNumber()==121;
                arpSustain[channel]=!resetControllers && m.getControllerValue()>=64;
                if(!arpSustain[channel])for(size_t n=0;n<128;++n){
                    auto& key=arpKeys[channel*128+n];
                    const bool wasEligible=key.eligible();key.latched=false;
                    candidatesDirty|=wasEligible!=key.eligible();
                }
                // CC64 holds source keys only; passing it on would sustain each generated gate.
                // RP-015 also resets the voice engine's pitch/modulation controllers.
                if(resetControllers)arpGenerated.addEvent(m,pos);
            }
            else arpGenerated.addEvent(m,pos);
        }
        if(candidatesDirty){
            arpCandidateCount=0;
            // Pitch first, then channel. A velocity update never invalidates these indices.
            for(int note=0;note<128;++note)for(int channel=0;channel<16;++channel){
                const int key=channel*128+note;
                if(arpKeys[static_cast<size_t>(key)].eligible())
                    arpCandidates[static_cast<size_t>(arpCandidateCount++)]=key;
            }
            // The press order holds only eligible keys, so drop the ones that left.
            int kept=0;
            for(int n=0;n<arpStampOrderCount;++n){
                const int key=arpStampOrder[static_cast<size_t>(n)];
                if(arpKeys[static_cast<size_t>(key)].eligible())arpStampOrder[static_cast<size_t>(kept++)]=key;
            }
            arpStampOrderCount=kept;
        }
        const int count=arpCandidateCount;
        const int octaves=static_cast<int>(v(arpOctaves));
        // Which slot is due? The largest slot whose fire time has passed. Swing
        // pushes odd slots later inside their own beat, never past the next one.
        int slot=-1;
        if(hostSync){
            const double hostNow=arpHostPpq+static_cast<double>(pos)/samplesPerPpq;
            const int base=static_cast<int>(std::floor(hostNow/stepPpq));
            const double fireTime=static_cast<double>(base)*stepPpq
                +(((base%2)!=0)?swing*stepPpq:0.0);
            slot=hostNow>=fireTime?base:base-1;
        }
        if(arpNote>=0 && (gateRemaining<=0 || count==0)){
            arpGenerated.addEvent(juce::MidiMessage::noteOff(arpChannel,arpNote),pos);arpNote=-1;
        }
        const bool fire=!hostPaused && count>0 && (hostSync ? slot!=arpLastSlot : stepRemaining<=0);
        if(fire){
            const int stepIndex=hostSync?std::abs(slot):static_cast<int>(arpIndex);
            const int total=count*octaves;
            int pick=juce::jlimit(0,total-1,arpSequenceIndex(mode,stepIndex,total,arpIndex));
            const int octave=pick/count;
            const int index=pick%count;
            const int key=(mode==4 && index<arpStampOrderCount)
                ?arpStampOrder[static_cast<size_t>(index)]
                :arpCandidates[static_cast<size_t>(index)];
            if(arpNote>=0)arpGenerated.addEvent(juce::MidiMessage::noteOff(arpChannel,arpNote),pos);
            arpChannel=key/128+1;arpNote=juce::jmin(127,key%128+12*octave);
            arpGenerated.addEvent(juce::MidiMessage::noteOn(arpChannel,arpNote,arpKeys[static_cast<size_t>(key)].velocity),pos);
            if(hostSync){
                arpLastSlot=slot;arpHostStep=slot;
                const double gatePpq=stepPpq*v(arpGate);
                gateRemaining=gatePpq*samplesPerPpq;
                arpHostGateEnd=static_cast<double>(slot)*stepPpq+gatePpq;
            }else{
                stepRemaining+=freeStep;gateRemaining=freeStep*v(arpGate);
            }
            ++arpIndex;
        }
        if(!hostSync && !hostPaused){
            if(count==0){stepRemaining=0;arpIndex=0;}else --stepRemaining;
        }
        --gateRemaining;
    }
    // Stage 4B: the clip and the arp both generate notes and either may hold the
    // same key. The ownership table decides which note-on actually sounds and
    // which note-off actually releases it, so a key they both hold is never
    // started twice and never left hanging by the first one to let go.
    arpMidi.clear();
    for(const auto metadata:arpGenerated){
        const auto message=metadata.getMessage();
        if(message.isNoteOn()){
            if(ownership.claim(anyvoc::NoteOwnership::arpeggiator,message.getChannel(),
                               message.getNoteNumber(),message.getFloatVelocity()))
                arpMidi.addEvent(message,metadata.samplePosition);
        }
        else if(message.isNoteOff()){
            if(ownership.release(anyvoc::NoteOwnership::arpeggiator,message.getChannel(),
                                 message.getNoteNumber()))
                arpMidi.addEvent(message,metadata.samplePosition);
        }
        else arpMidi.addEvent(message,metadata.samplePosition);
    }
    if(v(clipEnabled)>.5f)renderClip(samples,bpm,arpHostPpq,arpHostHasPpq,arpHostPlaying);
    else if(clipWasEnabled){
        // Switching playback off mid-clip must not leave its notes sounding.
        ownership.releaseOwner(anyvoc::NoteOwnership::clip,clipMidi,0);
        for(const auto metadata:clipMidi)arpMidi.addEvent(metadata.getMessage(),metadata.samplePosition);
        clipRendered=nullptr;clipWasEnabled=false;
    }
    // The clip's gates go through the same table. A key the arp is already
    // holding is claimed by both, so the arp's release no longer stops it and
    // the clip's release is the one that finally does.
    for(const auto metadata:clipMidi){
        const auto message=metadata.getMessage();
        if(message.isNoteOn()){
            if(ownership.claim(anyvoc::NoteOwnership::clip,message.getChannel(),
                               message.getNoteNumber(),message.getFloatVelocity()))
                arpMidi.addEvent(message,metadata.samplePosition);
        }
        else if(message.isNoteOff()){
            if(ownership.release(anyvoc::NoteOwnership::clip,message.getChannel(),
                                 message.getNoteNumber()))
                arpMidi.addEvent(message,metadata.samplePosition);
        }
    }
    return arpMidi;
}

void AnyvocAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;buffer.clear();
    if(panicRequested.load() || soundResetRequested.load()){
        // Enter the reset epoch before claiming either flag. The UI must never
        // mistake a claimed request for a completed engine reset.
        MacroResetScope reset(macroResetEpoch);
        const bool hardReset=panicRequested.exchange(false);
        if(soundResetRequested.exchange(false) || hardReset){engine.reset();clearArp();if(hardReset)keyboardState.reset();}
    }
    keyboardState.processNextMidiBuffer(midi,0,buffer.getNumSamples(),true);
    double bpm=v(tempo),ppq=0;bool fromHost=false,hasPpq=false,playing=false;
    if(auto* host=getPlayHead())if(auto position=host->getPosition()){
        if(auto hostBpm=position->getBpm())if(std::isfinite(*hostBpm) && *hostBpm>0){bpm=juce::jlimit(1.0,960.0,*hostBpm);fromHost=true;}
        if(auto hostPpq=position->getPpqPosition())if(std::isfinite(*hostPpq)){ppq=*hostPpq;hasPpq=true;}
        playing=position->getIsPlaying();
        if(wasPlaying && !playing){resetEngine();clearArp();}
        wasPlaying=playing;
    }
    actualTempo.store(static_cast<float>(bpm));hostTempo.store(fromHost);
    arpHostPpq=ppq;arpHostPlaying=playing;arpHostHasPpq=hasPpq;
    engine.setSettings(readSettings());
    // A bounce may run a different tier than the live session. The flag only
    // changes which of the two stored tiers the engine reads, so toggling it
    // never rewrites what the user saved.
    engine.setOfflineRendering(isNonRealtime());
    auto& renderMidi=processArp(midi,buffer.getNumSamples(),bpm);
    engine.setTransport(bpm,ppq,playing,hasPpq);engine.render(buffer,renderMidi);
    float peak=0;for(int c=0;c<buffer.getNumChannels();++c)peak=juce::jmax(peak,buffer.getMagnitude(c,0,buffer.getNumSamples()));
    outputLevel.store(juce::jmax(peak,outputLevel.load()*.85f));midi.clear();
}

int AnyvocAudioProcessor::getNumPrograms(){return static_cast<int>(presets.size());}
juce::StringArray AnyvocAudioProcessor::getPresetNames() const {juce::StringArray names;for(const auto& p:presets)names.add(p.name);return names;}
const juce::String AnyvocAudioProcessor::getProgramName(int index){return index>=0 && index<getNumPrograms()?presets[static_cast<size_t>(index)].name:juce::String{};}
juce::String AnyvocAudioProcessor::getLoadedPresetName() const
{
    if (auto identity = std::atomic_load (&presetIdentity)) return identity->name;
    return presets[static_cast<size_t> (juce::jlimit (0, static_cast<int> (presets.size()) - 1, currentProgram.load()))].name;
}
juce::String AnyvocAudioProcessor::getLoadedPresetId() const
{
    if (auto identity = std::atomic_load (&presetIdentity)) return identity->id;
    return anyvoc::PresetLibrary::factoryId (presets[static_cast<size_t> (juce::jlimit (0, static_cast<int> (presets.size()) - 1, currentProgram.load()))].name);
}
void AnyvocAudioProcessor::setCurrentProgram(int index)
{
    applyProgram(index,false);
}
void AnyvocAudioProcessor::selectFactoryPreset(int index)
{
    if(index<0 || index>=getNumPrograms() || !SoundHistory::onMessageThread() || history->isPublishing())return;
    SoundHistory::Scope edit(history.get(),index==0?"Initialize sound":"Load "+getProgramName(index));
    history->fullSound();
    applyProgram(index,true);
}
void AnyvocAudioProcessor::applyProgram(int index,bool userEdit)
{
    if(index<0 || index>=getNumPrograms())return;
    RoutePublicationScope routePublication(*this);
    SoundHistory::ExternalPublication publication(history.get(),!userEdit);
    const auto generation=history->generation();
    auto write=[&](juce::RangedAudioParameter& parameter,float normalized){
        if(history->generation()!=generation)return false;
        if(userEdit)history->write(parameter,normalized);else parameter.setValueNotifyingHost(normalized);
        return history->generation()==generation;
    };
    for(auto* base:getParameters())if(auto* parameter=dynamic_cast<juce::RangedAudioParameter*>(base))
        if(!write(*parameter,parameter->getDefaultValue()))return;
    for(const auto& pair:presets[static_cast<size_t>(index)].values)if(auto* parameter=apvts.getParameter(pair.first))
        if(!write(*parameter,parameter->convertTo0to1(pair.second)))return;
    if(index==12)for(int point=0;point<=32;++point){
        constexpr std::array<float,8> pattern{-.8f,.4f,-.3f,.9f,-.6f,.1f,.7f,-.2f};
        if(auto* parameter=apvts.getParameter("lfo1Point"+juce::String(point)))
            if(!write(*parameter,parameter->convertTo0to1(pattern[static_cast<size_t>(point/4)%8])))return;
    }
    if(index==22)for(int point=0;point<=32;++point){
        constexpr std::array<float,5> pattern{-1.0f,-.8f,.9f,.2f,-1.0f};
        const size_t left=static_cast<size_t>(juce::jmin(point/8,3));
        const float fraction=(point-static_cast<int>(left)*8)/8.0f;
        const float value=pattern[left]+fraction*(pattern[left+1]-pattern[left]);
        if(auto* parameter=apvts.getParameter("lfo1Point"+juce::String(point)))
            if(!write(*parameter,parameter->convertTo0to1(value)))return;
    }
    for(int n=0;n<3;++n){
        const auto osc=static_cast<size_t>(n);
        const bool bell=n==0 && (index==10 || index==11);
        std::atomic_store(&assets[osc],std::shared_ptr<const WaveAsset>{});
        std::atomic_store(&preparedTables[osc],std::shared_ptr<const anyvoc::Wavetable>{});
        engine.setUserWavetable(n,nullptr);++wavetableRevisions[osc];
        std::atomic_store(&sampleAssets[osc],bell?factorySampleAsset:std::shared_ptr<const WaveAsset>{});
        std::atomic_store(&preparedSamples[osc],bell?factorySample:std::shared_ptr<const anyvoc::SampleData>{});
        engine.setUserSample(n,bell?factorySample:nullptr);++sampleRevisions[osc];
        // A program change replaces the audio a spectral voice reads, so the
        // cached analysis goes with it. It is not rebuilt here: the switch to
        // Spectral calls ensureSpectralCache, which is the single place that
        // pays for an STFT.
        std::atomic_store(&spectralAssets[osc],std::shared_ptr<const anyvoc::SpectralFrameCache>{});
        spectralStamps[osc].store(0);engine.setUserSpectrum(n,nullptr);++spectralRevisions[osc];
        std::atomic_store(&sampleMapAssets[osc],std::shared_ptr<const SampleMapAsset>{});
        engine.setUserSampleMap(n,nullptr);++sampleMapRevisions[osc];
    }
    currentProgram.store(index);
    const juce::String name = presets[static_cast<size_t> (index)].name;
    std::atomic_store (&presetIdentity, std::make_shared<const PresetIdentity> (PresetIdentity { name, anyvoc::PresetLibrary::factoryId (name) }));
    soundResetRequested.store(true);
}

juce::ValueTree AnyvocAudioProcessor::createState() const
{
    auto state=const_cast<juce::AudioProcessorValueTreeState&>(apvts).copyState();
    state.setProperty("schemaVersion",23,nullptr);state.setProperty("program",currentProgram.load(),nullptr);
    const auto identity = std::atomic_load (&presetIdentity);
    const auto name = identity ? identity->name : juce::String (presets[static_cast<size_t> (juce::jlimit (0, static_cast<int> (presets.size()) - 1, currentProgram.load()))].name);
    state.setProperty ("presetName", name, nullptr);
    state.setProperty ("presetId", identity ? identity->id : anyvoc::PresetLibrary::factoryId (name), nullptr);
    for(int n=0;n<3;++n)if(auto asset=std::atomic_load(&assets[static_cast<size_t>(n)])){
        juce::ValueTree child("WAVETABLE");child.setProperty("osc",n,nullptr);child.setProperty("name",asset->name,nullptr);child.setProperty("wav",asset->data.toBase64Encoding(),nullptr);child.setProperty("normalise",asset->normalise,nullptr);state.addChild(child,-1,nullptr);
    }
    for(int n=0;n<3;++n)if(auto asset=std::atomic_load(&sampleAssets[static_cast<size_t>(n)])){
        juce::ValueTree child("SAMPLE");child.setProperty("osc",n,nullptr);child.setProperty("name",asset->name,nullptr);child.setProperty("wav",asset->data.toBase64Encoding(),nullptr);state.addChild(child,-1,nullptr);
    }
    // A multisample instrument is stored as one <SAMPLEMAP> holding one <SOURCE>
    // per distinct sample, then one <ZONE> per region that names a source by
    // index. Sharing the audio once keeps a 64-region instrument from repeating
    // the same WAV for every region that plays it.
    for(int n=0;n<3;++n)if(auto asset=std::atomic_load(&sampleMapAssets[static_cast<size_t>(n)])){
        juce::ValueTree child("SAMPLEMAP");
        child.setProperty("osc",n,nullptr);child.setProperty("name",asset->name,nullptr);
        child.setProperty("root",asset->sourceRoot.getFullPathName(),nullptr);
        child.setProperty("embedded",asset->embedded?1:0,nullptr);
        if(!asset->warnings.isEmpty())child.setProperty("warnings",asset->warnings.joinIntoString("\n"),nullptr);
        for(const auto& source:asset->sources){
            juce::ValueTree node("SOURCE");
            node.setProperty("path",source.relativePath,nullptr);node.setProperty("name",source.name,nullptr);
            if(asset->embedded && source.encoded)node.setProperty("wav",source.encoded->data.toBase64Encoding(),nullptr);
            child.addChild(node,-1,nullptr);
        }
        if(asset->map)for(const auto& zone:asset->map->zones){
            int sourceIndex=-1;
            for(size_t s=0;s<asset->sources.size();++s)
                if(asset->sources[s].sample==zone.sample){sourceIndex=static_cast<int>(s);break;}
            if(sourceIndex<0)continue;
            juce::ValueTree node("ZONE");
            node.setProperty("source",sourceIndex,nullptr);
            node.setProperty("lowKey",zone.lowKey,nullptr);node.setProperty("highKey",zone.highKey,nullptr);
            node.setProperty("lowVelocity",zone.lowVelocity,nullptr);node.setProperty("highVelocity",zone.highVelocity,nullptr);
            node.setProperty("keyCenter",zone.keyCenter,nullptr);
            node.setProperty("tune",zone.tuneSemitones,nullptr);node.setProperty("gain",zone.gain,nullptr);node.setProperty("pan",zone.pan,nullptr);
            node.setProperty("loop",zone.loop?1:0,nullptr);
            node.setProperty("loopStart",juce::String(zone.loopStart),nullptr);
            node.setProperty("loopEnd",juce::String(zone.loopEnd),nullptr);
            // Only a region that declared ampeg_* carries its own envelope, so
            // the flag is stored rather than inferred from the four values.
            if(zone.hasAmpEnvelope){
                node.setProperty("ampeg",1,nullptr);
                node.setProperty("ampegAttack",zone.ampAttack,nullptr);
                node.setProperty("ampegDecay",zone.ampDecay,nullptr);
                node.setProperty("ampegSustain",zone.ampSustain,nullptr);
                node.setProperty("ampegRelease",zone.ampRelease,nullptr);
            }
            child.addChild(node,-1,nullptr);
        }
        state.addChild(child,-1,nullptr);
    }
    // A spectral source is stored as a marker rather than as another copy of the
    // audio: the analysis is a deterministic function of the oscillator's own
    // <SAMPLE>, so the saved project carries the file once and rebuilding costs
    // one STFT at load. The frame count and rate are written so a mismatched or
    // future analysis can be recognised instead of silently played.
    for(int n=0;n<3;++n)if(auto cache=std::atomic_load(&spectralAssets[static_cast<size_t>(n)])){
        juce::ValueTree child("SPECTRAL");
        child.setProperty("osc",n,nullptr);
        child.setProperty("frames",cache->frameCount,nullptr);
        child.setProperty("rate",cache->sampleRate,nullptr);
        state.addChild(child,-1,nullptr);
    }
    // Stage 4B: the clip is notes, not audio, so it costs a few hundred bytes
    // and can live in the project directly. One <CLIP> with one <NOTE> per
    // event keeps the file readable and the restore a plain loop.
    if(auto current=std::atomic_load(&clip)){
        juce::ValueTree child("CLIP");
        child.setProperty("name",current->name(),nullptr);
        child.setProperty("length",current->lengthPpq(),nullptr);
        for(const auto& note:current->notes()){
            juce::ValueTree node("NOTE");
            node.setProperty("start",note.startPpq,nullptr);
            node.setProperty("length",note.lengthPpq,nullptr);
            node.setProperty("channel",note.channel,nullptr);
            node.setProperty("pitch",note.pitch,nullptr);
            node.setProperty("velocity",note.velocity,nullptr);
            child.addChild(node,-1,nullptr);
        }
        state.addChild(child,-1,nullptr);
    }
    return state;
}

bool AnyvocAudioProcessor::restoreState(const juce::ValueTree& incoming,bool userEdit)
{
    const bool recordUserEdit=userEdit && SoundHistory::onMessageThread();
    if(recordUserEdit && history->isPublishing())return false;
    const auto initialGeneration=history->generation();
    const int version=static_cast<int>(incoming.getProperty("schemaVersion",0));
    if(!incoming.hasType("ANYVOC") || version<1 || version>23)return false;
    const int incomingProgram = juce::jlimit (0, getNumPrograms() - 1, static_cast<int> (incoming.getProperty ("program", 0)));
    const bool hasName = incoming.hasProperty ("presetName"), hasId = incoming.hasProperty ("presetId");
    if (hasName != hasId) return false;
    juce::String restoredName = presets[static_cast<size_t> (incomingProgram)].name;
    juce::String restoredId = anyvoc::PresetLibrary::factoryId (restoredName);
    if (hasName)
    {
        restoredName = incoming.getProperty ("presetName").toString();
        restoredId = incoming.getProperty ("presetId").toString();
        if (restoredName.trim().isEmpty() || restoredName.length() > 512
            || restoredId.trim().isEmpty() || restoredId.length() > 4096) return false;
    }
    auto cleaned=apvts.copyState();
    for(int n=cleaned.getNumChildren();--n>=0;)if(!cleaned.getChild(n).hasType("PARAM"))cleaned.removeChild(n,nullptr);
    std::array<std::shared_ptr<const WaveAsset>,3> newAssets;
    std::array<std::shared_ptr<const anyvoc::Wavetable>,3> newTables;
    std::array<std::shared_ptr<const WaveAsset>,3> newSampleAssets;
    std::array<std::shared_ptr<const anyvoc::SampleData>,3> newSamples;
    std::array<std::shared_ptr<const SampleMapAsset>,3> newMapAssets;
    juce::StringArray seenParameters;
    std::array<bool,3> seenTables{};
    std::array<bool,3> seenSamples{};
    std::array<bool,3> seenMaps{};
    std::array<bool,3> seenSpectra{};
    bool seenClip=false;
    std::shared_ptr<const anyvoc::ClipTimeline> newClip;
    for(int n=0;n<incoming.getNumChildren();++n){auto child=incoming.getChild(n);
        if(child.hasType("PARAM")){
            if(!child.hasProperty("id") || !child.hasProperty("value"))return false;
            auto id=child.getProperty("id").toString();auto* param=apvts.getParameter(id);if(param==nullptr || seenParameters.contains(id))return false;
            seenParameters.add(id);
            const auto number=child.getProperty("value").toString().trim();char* tail=nullptr;
            const float value=std::strtof(number.toRawUTF8(),&tail);if(number.isEmpty() || tail==nullptr || *tail!='\0' || !std::isfinite(value))return false;
            auto target=cleaned.getChildWithProperty("id",id);if(target.isValid())target.setProperty("value",param->convertFrom0to1(juce::jlimit(0.0f,1.0f,param->convertTo0to1(value))),nullptr);
        } else if(child.hasType("WAVETABLE")){
            const int osc=static_cast<int>(child.getProperty("osc",-1));if(osc<0 || osc>2)return false;
            if(seenTables[static_cast<size_t>(osc)])return false;seenTables[static_cast<size_t>(osc)]=true;
            auto asset=std::make_shared<WaveAsset>();asset->name=child.getProperty("name").toString().substring(0,120);
            if(version>=4 && child.hasProperty("normalise")){
                const auto flag=child.getProperty("normalise").toString();if(flag!="0" && flag!="1")return false;
                asset->normalise=flag=="1";
            }
            const auto encoded=child.getProperty("wav").toString();
            if(encoded.length()>6*1024*1024 || !asset->data.fromBase64Encoding(encoded) || asset->data.getSize()>4*1024*1024)return false;
            std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(std::make_unique<juce::MemoryInputStream>(asset->data,false)));
            if(reader==nullptr || reader->lengthInSamples<32 || reader->lengthInSamples>65536)return false;
            juce::AudioBuffer<float> wave(1,static_cast<int>(reader->lengthInSamples));if(!reader->read(&wave,0,wave.getNumSamples(),0,true,false))return false;
            if(!validWaveSamples(wave) || (!asset->normalise && (reader->numChannels!=1 || wave.getNumSamples()%2048!=0)))return false;
            newTables[static_cast<size_t>(osc)]=anyvoc::SynthEngine::makeWavetable(wave,juce::jmin(2048,wave.getNumSamples()),asset->normalise);
            if(!newTables[static_cast<size_t>(osc)])return false;newAssets[static_cast<size_t>(osc)]=asset;
        } else if(child.hasType("SAMPLE") && version>=2){
            const int osc=static_cast<int>(child.getProperty("osc",-1));if(osc<0 || osc>2 || seenSamples[static_cast<size_t>(osc)])return false;
            seenSamples[static_cast<size_t>(osc)]=true;
            auto asset=std::make_shared<WaveAsset>();asset->name=child.getProperty("name").toString().substring(0,120);
            const auto encoded=child.getProperty("wav").toString();
            if(encoded.length()>8*1024*1024 || !asset->data.fromBase64Encoding(encoded) || asset->data.getSize()>6*1024*1024)return false;
            std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(std::make_unique<juce::MemoryInputStream>(asset->data,false)));
            if(!reader || reader->lengthInSamples<2 || reader->lengthInSamples>maxSampleFrames || reader->numChannels<1 || reader->numChannels>2 || std::abs(reader->sampleRate-48000.0)>.01)return false;
            juce::AudioBuffer<float> audio(static_cast<int>(reader->numChannels),static_cast<int>(reader->lengthInSamples));
            if(!reader->read(&audio,0,audio.getNumSamples(),0,true,true))return false;
            newSamples[static_cast<size_t>(osc)]=anyvoc::SynthEngine::makeSample(audio,48000);
            if(!newSamples[static_cast<size_t>(osc)])return false;
            newSampleAssets[static_cast<size_t>(osc)]=asset;
        } else if(child.hasType("SAMPLEMAP") && version>=17){
            const int osc=static_cast<int>(child.getProperty("osc",-1));if(osc<0 || osc>2 || seenMaps[static_cast<size_t>(osc)])return false;
            seenMaps[static_cast<size_t>(osc)]=true;
            auto asset=std::make_shared<SampleMapAsset>();
            asset->name=child.getProperty("name").toString().substring(0,120);
            asset->sourceRoot=juce::File(child.getProperty("root").toString());
            asset->embedded=static_cast<int>(child.getProperty("embedded",1))!=0;
            const auto warnings=child.getProperty("warnings").toString();
            if(warnings.isNotEmpty())asset->warnings.addLines(warnings);
            juce::int64 encodedBytes=0;
            for(int s=0;s<child.getNumChildren();++s){const auto node=child.getChild(s);
                if(!node.hasType("SOURCE"))continue;
                if(asset->sources.size()>=static_cast<size_t>(maximumSampleMapRegions))return false;
                SampleMapSource source;
                source.relativePath=node.getProperty("path").toString().substring(0,512);
                source.name=node.getProperty("name").toString().substring(0,120);
                if(asset->embedded){
                    const auto encoded=node.getProperty("wav").toString();
                    if(encoded.isEmpty())return false;
                    encodedBytes+=encoded.length();
                    if(encodedBytes>maximumSampleMapEncodedBytes)return false;
                    auto wavAsset=std::make_shared<WaveAsset>();wavAsset->name=source.name;
                    if(!wavAsset->data.fromBase64Encoding(encoded) || wavAsset->data.getSize()>6*1024*1024)return false;
                    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(std::make_unique<juce::MemoryInputStream>(wavAsset->data,false)));
                    if(!reader || reader->lengthInSamples<2 || reader->lengthInSamples>maxSampleFrames
                        || reader->numChannels<1 || reader->numChannels>2 || std::abs(reader->sampleRate-48000.0)>.01)return false;
                    juce::AudioBuffer<float> audio(static_cast<int>(reader->numChannels),static_cast<int>(reader->lengthInSamples));
                    if(!reader->read(&audio,0,audio.getNumSamples(),0,true,true))return false;
                    source.sample=anyvoc::SynthEngine::makeSample(audio,48000);
                    if(!source.sample)return false;
                    source.encoded=wavAsset;
                } else {
                    // A referenced library keeps only the path. A sample that has
                    // moved since the project was saved leaves its zones silent
                    // rather than refusing the whole restore.
                    const auto resolved=asset->sourceRoot.getChildFile(source.relativePath);
                    if(resolved.isAChildOf(asset->sourceRoot) && resolved.existsAsFile()){
                        std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(resolved));
                        if(reader && reader->numChannels>=1 && reader->numChannels<=2 && reader->lengthInSamples>=2
                            && reader->lengthInSamples<=maxSampleFrames && reader->sampleRate>=8000 && reader->sampleRate<=192000){
                            juce::AudioBuffer<float> audio(static_cast<int>(reader->numChannels),static_cast<int>(reader->lengthInSamples));
                            if(reader->read(&audio,0,audio.getNumSamples(),0,true,true)){
                                for(int c=0;c<audio.getNumChannels();++c)for(int frame=0;frame<audio.getNumSamples();++frame)
                                    audio.setSample(c,frame,juce::jlimit(-1.0f,1.0f,audio.getSample(c,frame)));
                                const auto normalized=toSampleRate48k(audio,reader->sampleRate);
                                source.sample=anyvoc::SynthEngine::makeSample(normalized,48000);
                                if(source.sample)source.encoded=encodeSample(normalized,source.name);
                            }
                        }
                    }
                }
                asset->sources.push_back(std::move(source));
            }
            if(asset->sources.empty())return false;
            auto map=std::make_shared<anyvoc::SampleMap>();map->name=asset->name;
            for(int s=0;s<child.getNumChildren();++s){const auto node=child.getChild(s);
                if(!node.hasType("ZONE"))continue;
                const int sourceIndex=static_cast<int>(node.getProperty("source",-1));
                if(sourceIndex<0 || static_cast<size_t>(sourceIndex)>=asset->sources.size())return false;
                anyvoc::SampleZone zone;
                zone.sample=asset->sources[static_cast<size_t>(sourceIndex)].sample;
                if(!zone.sample)continue; // A missing referenced sample drops its zones.
                const int lowKey=static_cast<int>(node.getProperty("lowKey",0)),highKey=static_cast<int>(node.getProperty("highKey",127));
                const int lowVelocity=static_cast<int>(node.getProperty("lowVelocity",0)),highVelocity=static_cast<int>(node.getProperty("highVelocity",127));
                const int keyCenter=static_cast<int>(node.getProperty("keyCenter",60));
                if(lowKey<0 || lowKey>127 || highKey<lowKey || highKey>127)return false;
                if(lowVelocity<0 || lowVelocity>127 || highVelocity<lowVelocity || highVelocity>127)return false;
                if(keyCenter<0 || keyCenter>127)return false;
                zone.lowKey=lowKey;zone.highKey=highKey;zone.lowVelocity=lowVelocity;zone.highVelocity=highVelocity;
                zone.keyCenter=keyCenter;
                const float tune=static_cast<float>(node.getProperty("tune",0.0));const float gain=static_cast<float>(node.getProperty("gain",1.0));
                const float pan=static_cast<float>(node.getProperty("pan",0.0));
                if(!std::isfinite(tune) || !std::isfinite(gain) || !std::isfinite(pan))return false;
                zone.tuneSemitones=tune;zone.gain=gain;zone.pan=pan;
                zone.loop=static_cast<int>(node.getProperty("loop",0))!=0;
                const auto loopStartText=node.getProperty("loopStart").toString(),loopEndText=node.getProperty("loopEnd").toString();
                char* startTail=nullptr;char* endTail=nullptr;
                const auto loopStart=std::strtoll(loopStartText.toRawUTF8(),&startTail,10);
                const auto loopEnd=std::strtoll(loopEndText.toRawUTF8(),&endTail,10);
                if(loopStartText.isEmpty() || startTail==nullptr || *startTail!='\0'
                    || loopEndText.isEmpty() || endTail==nullptr || *endTail!='\0')return false;
                zone.loopStart=loopStart;zone.loopEnd=loopEnd;
                zone.hasAmpEnvelope=static_cast<int>(node.getProperty("ampeg",0))!=0;
                if(zone.hasAmpEnvelope){
                    zone.ampAttack=static_cast<float>(node.getProperty("ampegAttack",0.001));
                    zone.ampDecay=static_cast<float>(node.getProperty("ampegDecay",0.2));
                    zone.ampSustain=static_cast<float>(node.getProperty("ampegSustain",0.7));
                    zone.ampRelease=static_cast<float>(node.getProperty("ampegRelease",0.3));
                    if(!std::isfinite(zone.ampAttack) || !std::isfinite(zone.ampDecay)
                        || !std::isfinite(zone.ampSustain) || !std::isfinite(zone.ampRelease))return false;
                }
                map->zones.push_back(zone);
            }
            if(map->zones.empty())return false;
            asset->map=map;newMapAssets[static_cast<size_t>(osc)]=asset;
        } else if(child.hasType("CLIP") && version>=20){
            // One clip per project. A second node is a corrupt file, not a merge.
            if(seenClip)return false;
            seenClip=true;
            const int noteCount=child.getNumChildren();
            if(noteCount>anyvoc::clipMaximumNotes)return false;
            std::vector<anyvoc::ClipNote> notes;
            notes.reserve(static_cast<size_t>(noteCount));
            for(const auto& node:child){
                if(!node.hasType("NOTE"))return false;
                anyvoc::ClipNote note;
                note.startPpq=static_cast<double>(node.getProperty("start",-1.0));
                note.lengthPpq=static_cast<double>(node.getProperty("length",-1.0));
                note.channel=static_cast<int>(node.getProperty("channel",0));
                note.pitch=static_cast<int>(node.getProperty("pitch",-1));
                note.velocity=static_cast<float>(static_cast<double>(node.getProperty("velocity",0.0)));
                if(!std::isfinite(note.startPpq) || !std::isfinite(note.lengthPpq)
                   || note.channel<1 || note.channel>16 || note.pitch<0 || note.pitch>127
                   || !std::isfinite(note.velocity) || note.velocity<=0.0f || note.velocity>1.0f)return false;
                notes.push_back(note);
            }
            newClip=anyvoc::ClipTimeline::create(std::move(notes),
                static_cast<double>(child.getProperty("length",0.0)),
                child.getProperty("name").toString());
        } else if(child.hasType("SPECTRAL") && version>=18){
            // Only the promise that an analysis existed is stored. The audio it
            // describes arrives as the oscillator's <SAMPLE>, and the analysis
            // itself is rebuilt below once every child is known, so a project
            // whose SAMPLE was rejected cannot leave a cache pointing at audio
            // that is no longer there.
            const int osc=static_cast<int>(child.getProperty("osc",-1));if(osc<0 || osc>2 || seenSpectra[static_cast<size_t>(osc)])return false;
            seenSpectra[static_cast<size_t>(osc)]=true;
            const auto frames=static_cast<int>(child.getProperty("frames",0));
            const auto rate=static_cast<double>(child.getProperty("rate",48000.0));
            if(frames<2 || frames>anyvoc::spectralMaximumFrames || !std::isfinite(rate) || rate<8000.0 || rate>192000.0)return false;
        } else return false;
    }
    // A <SPECTRAL> marker without the audio it describes cannot be rebuilt, and
    // restoring the marker alone would advertise a source that plays nothing.
    for(int n=0;n<3;++n)
        if(seenSpectra[static_cast<size_t>(n)] && newSamples[static_cast<size_t>(n)]==nullptr)return false;
    // A <CLIP> node that could not be built is a corrupt clip, and playing the
    // rest of the project without saying so would silently drop the sequence.
    if(seenClip && newClip==nullptr)return false;
    for(auto* base:getParameters())if(auto* param=dynamic_cast<juce::RangedAudioParameter*>(base)){
        if(seenParameters.contains(param->paramID))continue;
        if(!((version==1 && isSampleParameter(param->paramID)) || (version<3 && isLfoParameter(param->paramID)) || (version<5 && isDualFilterParameter(param->paramID)) || (version<6 && isWarpParameter(param->paramID)) || (version<7 && isVoicingParameter(param->paramID)) || (version<8 && isCrossModulationParameter(param->paramID)) || (version<9 && isAdvancedModulationParameter(param->paramID)) || (version<10 && isExpandedSourceParameter(param->paramID)) || (version<11 && isExtendedEnvelopeParameter(param->paramID)) || (version<12 && isLfoMotionParameter(param->paramID)) || (version<13 && isChaosLfoParameter(param->paramID)) || (version<14 && isMacroDestinationParameter(param->paramID)) || (version<15 && isExtendedDestinationParameter(param->paramID)) || (version<16 && isHighQualityParameter(param->paramID)) || (version<17 && isMultisampleParameter(param->paramID)) || (version<18 && isSpectralParameter(param->paramID)) || (version<19 && isRackParameter(param->paramID)) || (version<20 && isArpTimelineParameter(param->paramID)) || (version<21 && isMpeParameter(param->paramID)) || (version<23 && isQualityParameter(param->paramID))
        || (version<22 && isFilterModelParameter(param->paramID))))return false;
        cleaned.getChildWithProperty("id",param->paramID).setProperty("value",param->convertFrom0to1(param->getDefaultValue()),nullptr);
    }
    if(recordUserEdit && (history->isPublishing() || history->generation()!=initialGeneration))return false;
    RoutePublicationScope routePublication(*this);
    SoundHistory::ExternalPublication publication(history.get(),!recordUserEdit);
    if(recordUserEdit){
        history->fullSound();
        const auto generation=history->generation();
        for(auto* base:getParameters())if(auto* parameter=dynamic_cast<juce::RangedAudioParameter*>(base)){
            if(history->generation()!=generation)return false;
            history->write(*parameter,parameter->convertTo0to1(static_cast<float>(cleaned.getChildWithProperty("id",parameter->paramID).getProperty("value"))));
            if(history->generation()!=generation)return false;
        }
    }else {
        const auto generation=history->generation();
        apvts.replaceState(cleaned);
        if(history->generation()!=generation)return false;
        // A host may restore inside an outgoing parameter notification, before
        // APVTS's adapter sees that notification. Its cached raw value can still
        // equal the requested old value while the actual parameter has moved,
        // causing replaceState to skip that parameter. Reconcile the actual
        // values so the restored project wins when the old notification resumes.
        for(auto* base:getParameters())if(auto* parameter=dynamic_cast<juce::RangedAudioParameter*>(base)){
            const auto desired=parameter->convertTo0to1(static_cast<float>(cleaned.getChildWithProperty("id",parameter->paramID).getProperty("value")));
            if(!juce::approximatelyEqual(parameter->getValue(),desired))parameter->setValueNotifyingHost(desired);
            if(history->generation()!=generation)return false;
        }
    }
    std::atomic_store(&clip,newClip);
    clipRevision.fetch_add(1,std::memory_order_relaxed);
    for(int n=0;n<3;++n){const auto osc=static_cast<size_t>(n);
        std::atomic_store(&assets[osc],newAssets[osc]);std::atomic_store(&preparedTables[osc],newTables[osc]);engine.setUserWavetable(n,newTables[osc]);++wavetableRevisions[osc];
        std::atomic_store(&sampleAssets[osc],newSampleAssets[osc]);std::atomic_store(&preparedSamples[osc],newSamples[osc]);engine.setUserSample(n,newSamples[osc]);++sampleRevisions[osc];
        std::atomic_store(&sampleMapAssets[osc],newMapAssets[osc]);engine.setUserSampleMap(n,newMapAssets[osc]?newMapAssets[osc]->map:nullptr);++sampleMapRevisions[osc];
        // The analysis is rebuilt here, from the audio that was just accepted,
        // and never carried through the state. A marker whose stored frame count
        // no longer matches the rebuilt cache means the audio changed shape since
        // the project was written; the fresh cache wins so the note still sounds.
        std::shared_ptr<const anyvoc::SpectralFrameCache> cache;
        if(seenSpectra[osc] && newSamples[osc]!=nullptr)
            cache=buildSpectralCache(newSamples[osc]->audio,newSamples[osc]->sampleRate);
        std::atomic_store(&spectralAssets[osc],cache);
        spectralStamps[osc].store(cache?sampleRevisions[osc].load():0);
        engine.setUserSpectrum(n,cache);
        ++spectralRevisions[osc];}
    currentProgram.store(incomingProgram);
    std::atomic_store (&presetIdentity, std::make_shared<const PresetIdentity> (PresetIdentity { restoredName, restoredId }));
    soundResetRequested.store(true);return true;
}

void AnyvocAudioProcessor::getStateInformation(juce::MemoryBlock& data){if(auto xml=createState().createXml())copyXmlToBinary(*xml,data);}
void AnyvocAudioProcessor::setStateInformation(const void* data,int size){if(size>0 && size<maxStateBytes)if(auto xml=getXmlFromBinary(data,size))restoreState(juce::ValueTree::fromXml(*xml));}
bool AnyvocAudioProcessor::savePreset(const juce::File& file)
{
    const auto name = file.getFileNameWithoutExtension();
    const auto id = anyvoc::PresetLibrary::userId (file);
    if (name.trim().isEmpty() || name.length() > 512 || id.length() > 4096 || file.isDirectory()) return false;
    auto state = createState();
    state.setProperty ("presetName", name, nullptr);
    state.setProperty ("presetId", id, nullptr);
    auto xml = state.createXml();
    if (! xml) return false;
    // A .tmp suffix keeps an in-progress save out of concurrent library scans.
    juce::TemporaryFile temporary (file, file.getParentDirectory().getNonexistentChildFile ("Anyvoc-save-" + juce::Uuid().toString(), ".tmp", false));
    if (! xml->writeTo (temporary.getFile()) || ! temporary.overwriteTargetFileWithTemporary()) return false;
    std::atomic_store (&presetIdentity, std::make_shared<const PresetIdentity> (PresetIdentity { name, id }));
    updateHostDisplay (ChangeDetails{}.withNonParameterStateChanged (true));
    return true;
}
bool AnyvocAudioProcessor::loadPreset(const juce::File& file)
{
    SoundHistory::Scope edit(history.get(),"Load "+file.getFileNameWithoutExtension());
    if (file.getSize() <= 0 || file.getSize() > maxStateBytes) return false;
    if (auto xml = juce::XmlDocument::parse (file))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        if (! state.isValid()) return false;
        state.setProperty ("presetName", file.getFileNameWithoutExtension(), nullptr);
        state.setProperty ("presetId", anyvoc::PresetLibrary::userId (file), nullptr);
        if (! restoreState (state,true)) return false;
        updateHostDisplay (ChangeDetails{}.withNonParameterStateChanged (true));
        return true;
    }
    return false;
}

bool AnyvocAudioProcessor::importWavetable(int oscillator,const juce::File& file)
{
    return importWavetableWithReport(oscillator,file).success;
}
AnyvocAudioProcessor::ImportReport AnyvocAudioProcessor::importWavetableWithReport(int oscillator,const juce::File& file)
{
    ImportReport report;
    const bool userEdit=SoundHistory::onMessageThread();
    if(userEdit && history->isPublishing()){report.message="Another sound edit is being published.";return report;}
    const auto initialGeneration=history->generation();
    SoundHistory::Scope edit(history.get(),"Import wavetable");
    if(oscillator<0 || oscillator>2){report.message="Oscillator selection is out of range.";return report;}
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if(!reader){report.message="This file could not be read as audio.";return report;}
    report.sourceSampleRate=reader->sampleRate;
    report.sourceChannels=reader->numChannels;
    report.sourceBitsPerSample=reader->bitsPerSample;
    report.sourceFloatingPoint=reader->usesFloatingPointData;
    if(reader->lengthInSamples<32 || reader->lengthInSamples>65536){report.message="Wavetables must hold between 32 and 65536 frames.";return report;}
    juce::AudioBuffer<float> wave(1,static_cast<int>(reader->lengthInSamples));
    if(!reader->read(&wave,0,wave.getNumSamples(),0,true,false)){report.message="The audio could not be decoded.";return report;}
    if(!validWaveSamples(wave)){report.message="The audio contains a non-finite sample.";return report;}
    const bool normalise=reader->metadataValues.getValue(juce::WavAudioFormat::riffInfoComment,{})!=editableWaveComment;
    if(!normalise && (reader->numChannels!=1 || wave.getNumSamples()%2048!=0)){report.message="A saved Anyvoc table must be mono with a 2048-frame multiple.";return report;}
    auto table=anyvoc::SynthEngine::makeWavetable(wave,juce::jmin(2048,wave.getNumSamples()),normalise);if(!table){report.message="The table could not be built from this audio.";return report;}
    auto asset=encodeWavetable(wave,file.getFileNameWithoutExtension(),normalise);if(!asset){report.message="The table could not be stored.";return report;}
    if(userEdit && (history->isPublishing() || history->generation()!=initialGeneration)){report.message="Another sound edit replaced this import.";return report;}
    SoundHistory::ExternalPublication publication(history.get(),!userEdit);
    std::atomic_store(&assets[static_cast<size_t>(oscillator)],asset);
    std::atomic_store(&preparedTables[static_cast<size_t>(oscillator)],table);
    engine.setUserWavetable(oscillator,table);++wavetableRevisions[static_cast<size_t>(oscillator)];
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
    report.success=true;
    report.message=normalise
        ? "Imported as a " + juce::String(reader->bitsPerSample) + "-bit "
            + (reader->usesFloatingPointData ? juce::String("float") : juce::String("integer"))
            + " table and normalised every frame."
        : "Reimported an Anyvoc table without touching its stored samples.";
    return report;
}
juce::AudioBuffer<float> AnyvocAudioProcessor::getEditableWavetable(int oscillator) const
{
    if(oscillator<0 || oscillator>2)return {};
    return engine.copyWavetableAudio(oscillator);
}
std::shared_ptr<const AnyvocAudioProcessor::WaveAsset> AnyvocAudioProcessor::encodeWavetable(const juce::AudioBuffer<float>& audio,const juce::String& name,bool normalise)
{
    auto asset=std::make_shared<WaveAsset>();asset->name=name.substring(0,120);asset->normalise=normalise;
    juce::WavAudioFormat wav;std::unique_ptr<juce::OutputStream> stream=std::make_unique<juce::MemoryOutputStream>(asset->data,false);
    auto options=juce::AudioFormatWriterOptions{}.withSampleRate(44100).withNumChannels(1).withBitsPerSample(32)
        .withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);
    if(!normalise)options=options.withMetadata(juce::WavAudioFormat::riffInfoComment,editableWaveComment);
    auto writer=wav.createWriterFor(stream,options);
    if(!writer || !writer->writeFromAudioSampleBuffer(audio,0,audio.getNumSamples()))return {};
    writer.reset();return asset;
}
bool AnyvocAudioProcessor::applyEditedWavetable(int oscillator,const juce::AudioBuffer<float>& wave,const juce::String& name)
{
    const bool userEdit=SoundHistory::onMessageThread();
    if(userEdit && history->isPublishing())return false;
    const auto initialGeneration=history->generation();
    SoundHistory::Scope edit(history.get(),"Edit wavetable");
    if(oscillator<0 || oscillator>2 || !validWaveSamples(wave) || wave.getNumSamples()%2048!=0)return false;
    auto table=anyvoc::SynthEngine::makeWavetable(wave,2048,false);if(!table)return false;
    auto asset=encodeWavetable(wave,name.trim().isEmpty()?"Edited Wavetable":name,false);if(!asset)return false;
    if(userEdit && (history->isPublishing() || history->generation()!=initialGeneration))return false;
    SoundHistory::ExternalPublication publication(history.get(),!userEdit);
    std::atomic_store(&assets[static_cast<size_t>(oscillator)],asset);
    std::atomic_store(&preparedTables[static_cast<size_t>(oscillator)],table);
    engine.setUserWavetable(oscillator,table);++wavetableRevisions[static_cast<size_t>(oscillator)];
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));return true;
}
bool AnyvocAudioProcessor::exportWavetable(int oscillator,const juce::File& file) const
{
    const auto wave=getEditableWavetable(oscillator);if(!validWaveSamples(wave))return false;
    const auto asset=encodeWavetable(wave,getWavetableName(oscillator),false);if(!asset)return false;
    juce::TemporaryFile temporary(file);
    return temporary.getFile().replaceWithData(asset->data.getData(),asset->data.getSize()) && temporary.overwriteTargetFileWithTemporary();
}
juce::String AnyvocAudioProcessor::getWavetableName(int oscillator) const {if(oscillator>=0 && oscillator<3)if(auto asset=std::atomic_load(&assets[static_cast<size_t>(oscillator)]))return asset->name;return "Basic Shapes";}
float AnyvocAudioProcessor::getWavetableSample(int oscillator,float phase,float position) const {return engine.getWavetableSample(oscillator,phase,position);}
float AnyvocAudioProcessor::getWarpedWavetableSample(int oscillator,float phase,float position) const
{
    if(oscillator<0 || oscillator>=3)return 0.0f;
    const auto osc=static_cast<size_t>(oscillator);
    std::array<int,2> modes{};std::array<float,2> amounts{};
    // A static cycle cannot represent live cross-oscillator signals. Only
    // classic slots are shown; the UI identifies the omitted live modulation.
    for(size_t slot=0;slot<2;++slot){modes[slot]=v(crossModes[osc][slot])>.5f?0:static_cast<int>(v(warpModes[osc][slot]));amounts[slot]=v(warpAmounts[osc][slot]);}
    return engine.getWarpedWavetableSample(oscillator,phase,position,modes,amounts);
}
int AnyvocAudioProcessor::getWarpMode(int oscillator,int slot) const
{
    if(oscillator<0 || oscillator>=3 || slot<0 || slot>=2)return 0;
    const auto osc=static_cast<size_t>(oscillator),stage=static_cast<size_t>(slot);
    const int cross=static_cast<int>(v(crossModes[osc][stage]));
    return cross>0?6+cross:static_cast<int>(v(warpModes[osc][stage]));
}
void AnyvocAudioProcessor::setWarpMode(int oscillator,int slot,int mode)
{
    if(oscillator<0 || oscillator>=3 || slot<0 || slot>=2 || mode<0 || mode>10)return;
    if(SoundHistory::onMessageThread() && history->isPublishing())return;
    if(getWarpMode(oscillator,slot)==mode)return;
    SoundHistory::Scope edit(history.get(),"Change warp mode");
    const auto generation=history->generation();
    const auto prefix="osc"+juce::String(oscillator+1)+"Warp"+juce::String(slot+1);
    const std::array<juce::RangedAudioParameter*,2> parameters{apvts.getParameter(prefix+"Mode"),apvts.getParameter(prefix+"CrossMode")};
    std::array<float,2> expected{parameters[0]->getValue(),parameters[1]->getValue()};
    auto stillCurrent=[&]{
        return history->generation()==generation
            && juce::approximatelyEqual(parameters[0]->getValue(),expected[0])
            && juce::approximatelyEqual(parameters[1]->getValue(),expected[1]);
    };
    auto set=[&](size_t index,int value){
        if(!stillCurrent())return false;
        auto* parameter=parameters[index];
        const auto next=parameter->convertTo0to1(static_cast<float>(value));
        if(juce::approximatelyEqual(parameter->getValue(),next))return true;
        parameter->beginChangeGesture();
        if(stillCurrent()){
            if(SoundHistory::onMessageThread())history->write(*parameter,next);else parameter->setValueNotifyingHost(next);
            expected[index]=next;
        }
        parameter->endChangeGesture();
        return stillCurrent();
    };
    if(mode<=6){if(set(0,mode))set(1,0);}
    else set(1,mode-6);
}

std::shared_ptr<const AnyvocAudioProcessor::WaveAsset> AnyvocAudioProcessor::encodeSample(const juce::AudioBuffer<float>& audio,const juce::String& name)
{
    auto asset=std::make_shared<WaveAsset>();asset->name=name.substring(0,120);
    juce::WavAudioFormat wav;std::unique_ptr<juce::OutputStream> stream=std::make_unique<juce::MemoryOutputStream>(asset->data,false);
    auto writer=wav.createWriterFor(stream,juce::AudioFormatWriterOptions{}.withSampleRate(48000).withNumChannels(audio.getNumChannels()).withBitsPerSample(24));
    if(!writer || !writer->writeFromAudioSampleBuffer(audio,0,audio.getNumSamples()))return {};
    writer.reset();return asset;
}

bool AnyvocAudioProcessor::importSample(int oscillator,const juce::File& file)
{
    return importSampleWithReport(oscillator,file).success;
}
AnyvocAudioProcessor::ImportReport AnyvocAudioProcessor::importSampleWithReport(int oscillator,const juce::File& file)
{
    ImportReport report;
    const bool userEdit=SoundHistory::onMessageThread();
    if(userEdit && history->isPublishing()){report.message="Another sound edit is being published.";return report;}
    const auto initialGeneration=history->generation();
    SoundHistory::Scope edit(history.get(),"Import sample");
    if(oscillator<0 || oscillator>2){report.message="Oscillator selection is out of range.";return report;}
    if(file.getSize()>64*1024*1024){report.message="The file is larger than 64 MB.";return report;}
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if(!reader){report.message="This file could not be read as audio.";return report;}
    report.sourceSampleRate=reader->sampleRate;
    report.sourceChannels=reader->numChannels;
    report.sourceBitsPerSample=reader->bitsPerSample;
    report.sourceFloatingPoint=reader->usesFloatingPointData;
    if(reader->numChannels<1 || reader->numChannels>2){report.message="Samples must be mono or stereo.";return report;}
    if(reader->sampleRate<8000 || reader->sampleRate>192000){report.message="Sample rate must be between 8 kHz and 192 kHz.";return report;}
    if(reader->lengthInSamples<2 || reader->lengthInSamples>reader->sampleRate*20){report.message="Samples must be between 2 frames and 20 seconds long.";return report;}
    juce::AudioBuffer<float> audio(static_cast<int>(reader->numChannels),static_cast<int>(reader->lengthInSamples));
    if(!reader->read(&audio,0,audio.getNumSamples(),0,true,true)){report.message="The audio could not be decoded.";return report;}
    for(int c=0;c<audio.getNumChannels();++c)for(int n=0;n<audio.getNumSamples();++n){
        const float value=audio.getSample(c,n);if(!std::isfinite(value)){report.message="The audio contains a non-finite sample.";return report;}
        audio.setSample(c,n,juce::jlimit(-1.0f,1.0f,value));
    }
    report.resampled=std::abs(reader->sampleRate-48000.0)>=.01;
    auto normalized=toSampleRate48k(audio,reader->sampleRate);
    auto sample=anyvoc::SynthEngine::makeSample(normalized,48000);if(!sample){report.message="The audio was too short after preparation.";return report;}
    auto asset=encodeSample(normalized,file.getFileNameWithoutExtension());if(!asset){report.message="The audio could not be stored.";return report;}
    if(userEdit && (history->isPublishing() || history->generation()!=initialGeneration)){report.message="Another sound edit replaced this import.";return report;}
    SoundHistory::ExternalPublication publication(history.get(),!userEdit);
    std::atomic_store(&sampleAssets[static_cast<size_t>(oscillator)],asset);
    std::atomic_store(&preparedSamples[static_cast<size_t>(oscillator)],sample);
    engine.setUserSample(oscillator,sample);
    ++sampleRevisions[static_cast<size_t>(oscillator)];
    // Replacing the audio invalidates whatever was analysed from the old file.
    // Dropping the cache here rather than analysing on this thread keeps the
    // import as fast as it was before spectral existed; the switch to Spectral
    // mode builds the analysis the first time it is needed.
    std::atomic_store(&spectralAssets[static_cast<size_t>(oscillator)],std::shared_ptr<const anyvoc::SpectralFrameCache>{});
    spectralStamps[static_cast<size_t>(oscillator)].store(0);
    engine.setUserSpectrum(oscillator,nullptr);
    ++spectralRevisions[static_cast<size_t>(oscillator)];
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
    report.success=true;
    report.message=report.resampled
        ? "Imported " + juce::String(report.sourceSampleRate/1000.0,3) + " kHz audio and converted it to 48 kHz."
        : "Imported at its original 48 kHz rate.";
    return report;
}
juce::String AnyvocAudioProcessor::getSampleName(int oscillator) const
{
    if(oscillator>=0 && oscillator<3)if(auto asset=std::atomic_load(&sampleAssets[static_cast<size_t>(oscillator)]))return asset->name;
    return "Drop a WAV sample";
}
float AnyvocAudioProcessor::getSamplePreview(int oscillator,float position) const {return engine.getSamplePreview(oscillator,position);}

std::shared_ptr<const anyvoc::SpectralFrameCache> AnyvocAudioProcessor::buildSpectralCache(const juce::AudioBuffer<float>& audio,double rate) const
{
    // Off the audio thread by construction: the only callers are the state
    // restore path and ensureSpectralCache, which the editor drives from a
    // message thread. A cache whose length or rate the engine would reject is
    // returned as null so the caller can leave the previous one in place.
    return anyvoc::SpectralAnalyzer::analyse(audio,rate);
}
std::shared_ptr<const anyvoc::SpectralFrameCache> AnyvocAudioProcessor::getSpectralCache(int oscillator) const
{
    if(oscillator<0 || oscillator>=3)return {};
    return std::atomic_load(&spectralAssets[static_cast<size_t>(oscillator)]);
}
bool AnyvocAudioProcessor::ensureSpectralCache(int oscillator)
{
    if(oscillator<0 || oscillator>=3)return false;
    const auto slot=static_cast<size_t>(oscillator);
    auto prepared=std::atomic_load(&preparedSamples[slot]);
    if(prepared==nullptr)return false;
    // The revision doubles as the identity of what was analysed: a sample
    // replaced after the analysis ran bumps it, and the stale cache is dropped
    // on the next look rather than being played against the wrong audio.
    auto cached=std::atomic_load(&spectralAssets[slot]);
    const auto stamp=spectralStamps[slot].load();
    if(cached!=nullptr && stamp==sampleRevisions[slot].load())return true;
    auto built=buildSpectralCache(prepared->audio,prepared->sampleRate);
    if(built==nullptr)return false;
    spectralStamps[slot].store(sampleRevisions[slot].load());
    std::atomic_store(&spectralAssets[slot],built);
    engine.setUserSpectrum(oscillator,built);
    ++spectralRevisions[slot];
    return true;
}
juce::String AnyvocAudioProcessor::getSpectralName(int oscillator) const
{
    if(auto cache=getSpectralCache(oscillator))return "Spectrum "+juce::String(cache->frameCount)+" frames";
    return "No spectral analysis";
}
int AnyvocAudioProcessor::getSpectralFrameCount(int oscillator) const
{
    if(auto cache=getSpectralCache(oscillator))return cache->frameCount;
    return 0;
}
double AnyvocAudioProcessor::getSpectralDurationSeconds(int oscillator) const
{
    if(auto cache=getSpectralCache(oscillator))return cache->durationSeconds();
    return 0.0;
}

std::shared_ptr<const anyvoc::SampleMap> AnyvocAudioProcessor::buildSampleMap(const anyvoc::SfzInstrument& instrument,
    std::vector<SampleMapSource>& sources,juce::StringArray& warnings,juce::String& error){
    // Every region is decoded once and cached by resolved path: an SFZ commonly
    // points many regions at one WAV, and the engine wants one immutable copy.
    std::map<juce::String,size_t> byPath;
    std::uint64_t encodedTotal = 0;
    const auto root = instrument.source.getParentDirectory().getFullPathName();

    for (const auto& region : instrument.regions)
    {
        if (sources.size() >= static_cast<size_t>(maximumSampleMapRegions))
        { error = "The instrument declares more than 512 regions."; return {}; }

        const auto key = region.resolvedFile.getFullPathName();
        if (byPath.find(key) == byPath.end())
        {
            if (! region.resolvedFile.existsAsFile())
            { error = "The sample is missing: " + region.resolvedFile.getFileName(); return {}; }
            if (region.resolvedFile.getSize() > 64 * 1024 * 1024)
            { error = "The sample is larger than 64 MB: " + region.resolvedFile.getFileName(); return {}; }

            std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (region.resolvedFile));
            if (reader == nullptr)
            { error = "The sample could not be read as audio: " + region.resolvedFile.getFileName(); return {}; }
            if (reader->numChannels < 1 || reader->numChannels > 2)
            { error = "The sample must be mono or stereo: " + region.resolvedFile.getFileName(); return {}; }
            if (reader->sampleRate < 8000 || reader->sampleRate > 192000)
            { error = "The sample rate must be between 8 kHz and 192 kHz: " + region.resolvedFile.getFileName(); return {}; }
            if (reader->lengthInSamples < 2 || reader->lengthInSamples > reader->sampleRate * 20)
            { error = "The sample must be between 2 frames and 20 seconds long: " + region.resolvedFile.getFileName(); return {}; }

            juce::AudioBuffer<float> audio(static_cast<int>(reader->numChannels),
                                           static_cast<int>(reader->lengthInSamples));
            if (! reader->read(&audio, 0, audio.getNumSamples(), 0, true, true))
            { error = "The audio could not be decoded: " + region.resolvedFile.getFileName(); return {}; }
            for (int c = 0; c < audio.getNumChannels(); ++c)
                for (int n = 0; n < audio.getNumSamples(); ++n)
                {
                    const float value = audio.getSample(c, n);
                    if (! std::isfinite(value))
                    { error = "The audio contains a non-finite sample: " + region.resolvedFile.getFileName(); return {}; }
                    audio.setSample(c, n, juce::jlimit(-1.0f, 1.0f, value));
                }

            auto normalized = toSampleRate48k(audio, reader->sampleRate);
            auto sample = anyvoc::SynthEngine::makeSample(normalized, 48000);
            if (! sample)
            { error = "The sample was too short after preparation: " + region.resolvedFile.getFileName(); return {}; }
            auto encoded = encodeSample(normalized, region.resolvedFile.getFileNameWithoutExtension());
            if (! encoded)
            { error = "The sample could not be stored: " + region.resolvedFile.getFileName(); return {}; }

            // A 24-bit WAV grows by three bytes per frame and base64 by four, so
            // the stored text is exactly as large as the packed float audio. The
            // import ceiling therefore counts base64 bytes and uses the same
            // constant the restore path enforces; otherwise an instrument could
            // import happily and then refuse to come back with its project.
            encodedTotal += static_cast<std::uint64_t>(encoded->data.getSize()) / 3 * 4 + 4;
            if (encodedTotal > static_cast<std::uint64_t>(maximumSampleMapEncodedBytes))
            {
                error = "This instrument holds more than "
                      + juce::String(maximumSampleMapEncodedBytes / (1024 * 1024))
                      + " MB of audio once stored. Reduce the sample count or length.";
                return {};
            }

            SampleMapSource source;
            source.relativePath = region.resolvedFile.getRelativePathFrom(juce::File(root));
            source.name = region.resolvedFile.getFileNameWithoutExtension();
            source.encoded = encoded;
            source.sample = sample;
            byPath.emplace(key, sources.size());
            sources.push_back(std::move(source));
        }
    }

    auto map = std::make_shared<anyvoc::SampleMap>();
    map->name = instrument.name.isNotEmpty() ? instrument.name : instrument.source.getFileNameWithoutExtension();
    map->zones.reserve(instrument.regions.size());
    for (const auto& region : instrument.regions)
    {
        const auto found = byPath.find(region.resolvedFile.getFullPathName());
        if (found == byPath.end()) { error = "The sample map could not be assembled."; return {}; }
        const auto& source = sources[found->second];

        anyvoc::SampleZone zone;
        zone.sample = source.sample;
        zone.lowKey = region.lowKey; zone.highKey = region.highKey;
        zone.lowVelocity = region.lowVelocity; zone.highVelocity = region.highVelocity;
        zone.keyCenter = region.pitchKeyCenter;
        zone.tuneSemitones = region.tuneCents * 0.01f;
        zone.gain = juce::Decibels::decibelsToGain(region.volumeDb);
        zone.pan = region.pan;
        zone.loop = region.loop;
        zone.loopStart = region.loopStart;
        zone.loopEnd = region.loopEnd;
        zone.hasAmpEnvelope = region.hasAmpEnvelope;
        zone.ampAttack = region.ampegAttack;
        zone.ampDecay = region.ampegDecay;
        zone.ampSustain = region.ampegSustain;
        zone.ampRelease = region.ampegRelease;
        map->zones.push_back(zone);
    }

    for (const auto& warning : instrument.warnings) warnings.add(warning);
    return map;
}

AnyvocAudioProcessor::ImportReport AnyvocAudioProcessor::importSfzWithReport(int oscillator,const juce::File& file)
{
    ImportReport report;
    const bool userEdit = SoundHistory::onMessageThread();
    if (userEdit && history->isPublishing()){report.message="Another sound edit is being published.";return report;}
    const auto initialGeneration = history->generation();
    SoundHistory::Scope edit (history.get(), "Import multisample");
    if (oscillator < 0 || oscillator > 2){report.message="Oscillator selection is out of range.";return report;}
    if (! file.existsAsFile()){report.message="The instrument file does not exist.";return report;}
    if (file.getSize() <= 0 || file.getSize() > anyvoc::SfzParser::maximumFileBytes)
    {report.message="The instrument file must be between 1 byte and 2 MB.";return report;}
    if (! file.hasFileExtension ("sfz")){report.message="Multisample instruments must be .sfz files.";return report;}

    auto instrument = anyvoc::SfzParser::parse (file);
    if (! instrument.ok()){report.message = instrument.error.isNotEmpty() ? instrument.error
        : "The instrument does not declare any <region>.";return report;}

    std::vector<SampleMapSource> sources;
    juce::StringArray warnings;
    juce::String error;
    auto map = buildSampleMap (instrument, sources, warnings, error);
    if (! map){report.message = error;return report;}

    auto asset = std::make_shared<SampleMapAsset>();
    asset->name = map->name;
    asset->sourceRoot = file.getParentDirectory();
    asset->embedded = true;
    asset->warnings = warnings;
    asset->map = map;
    asset->sources = std::move (sources);

    // The state has one block for all three instruments, so accepting this one
    // must not push the project past what a restore will take back.
    juce::int64 incoming = 0;
    for (const auto& source : asset->sources)
        if (source.encoded != nullptr)
            incoming += static_cast<juce::int64> (source.encoded->data.getSize()) / 3 * 4 + 4;
    if (getStoredSampleMapBytes (oscillator) + incoming > maximumProjectAudioBytes)
    {
        report.message = "This instrument does not fit the project audio budget of "
                       + juce::String (maximumProjectAudioBytes / (1024 * 1024))
                       + " MB shared by all three oscillators. Replace another instrument first.";
        return report;
    }

    if (userEdit && (history->isPublishing() || history->generation() != initialGeneration))
    {report.message="Another sound edit replaced this import.";return report;}

    SoundHistory::ExternalPublication publication (history.get(), ! userEdit);
    std::shared_ptr<const SampleMapAsset> published = asset;
    std::atomic_store (&sampleMapAssets[static_cast<size_t>(oscillator)], published);
    engine.setUserSampleMap (oscillator, map);
    ++sampleMapRevisions[static_cast<size_t>(oscillator)];
    updateHostDisplay (ChangeDetails{}.withNonParameterStateChanged (true));

    report.success = true;
    report.sourceChannels = map->zones.empty() ? 0 : map->zones.front().sample->audio.getNumChannels();
    for (const auto& source : asset->sources)
        if (source.sample) report.sourceSampleRate = juce::jmax (report.sourceSampleRate, source.sample->sampleRate);
    report.message = "Loaded " + juce::String (static_cast<int>(map->zones.size())) + " region"
                   + (map->zones.size() == 1 ? "" : "s") + " from " + juce::String (static_cast<int>(asset->sources.size()))
                   + " sample" + (asset->sources.size() == 1 ? "" : "s") + ".";
    if (! warnings.isEmpty())
        report.message += " " + juce::String (warnings.size()) + " warning"
                        + (warnings.size() == 1 ? "" : "s") + ".";
    return report;
}

juce::String AnyvocAudioProcessor::getSampleMapName(int oscillator) const
{
    if (oscillator >= 0 && oscillator < 3)
        if (auto asset = std::atomic_load (&sampleMapAssets[static_cast<size_t>(oscillator)]))
            return asset->name;
    return "Drop an SFZ instrument";
}

int AnyvocAudioProcessor::getSampleMapRegionCount(int oscillator) const
{
    if (oscillator >= 0 && oscillator < 3)
        if (auto asset = std::atomic_load (&sampleMapAssets[static_cast<size_t>(oscillator)]))
            if (asset->map) return static_cast<int>(asset->map->zones.size());
    return 0;
}

juce::int64 AnyvocAudioProcessor::getStoredSampleMapBytes(int excludingOscillator) const
{
    // Counts what the state actually carries: the base64 text of each embedded
    // copy, which is four bytes per three WAV bytes.
    juce::int64 total = 0;
    for (int oscillator = 0; oscillator < 3; ++oscillator)
    {
        if (oscillator == excludingOscillator) continue;
        auto asset = std::atomic_load (&sampleMapAssets[static_cast<size_t>(oscillator)]);
        if (asset == nullptr || ! asset->embedded) continue;
        for (const auto& source : asset->sources)
            if (source.encoded != nullptr)
                total += static_cast<juce::int64> (source.encoded->data.getSize()) / 3 * 4 + 4;
    }
    return total;
}

void AnyvocAudioProcessor::setSourceMode(int oscillator, int mode)
{
    if (oscillator < 0 || oscillator >= 3 || mode < 0 || mode > 4) return;
    const auto prefix = "osc" + juce::String (oscillator + 1);
    auto* choice = apvts.getParameter (prefix + "Mode");
    auto* multisample = apvts.getParameter (prefix + "Multisample");
    auto* spectral = apvts.getParameter (prefix + "Spectral");
    if (choice == nullptr || multisample == nullptr || spectral == nullptr) return;
    const auto wantMultisample = mode == 3 ? 1.0f : 0.0f;
    const auto wantSpectral = mode == 4 ? 1.0f : 0.0f;
    // Choosing Multisample or Spectral leaves the three-entry choice exactly
    // where it was, so switching the instrument back off returns to the previous
    // source style instead of silently landing on Granular.
    const auto wantClassic = (mode == 3 || mode == 4)
        ? static_cast<float> (juce::jlimit (0, 2, static_cast<int> (std::lround (choice->convertFrom0to1 (choice->getValue())))))
        : static_cast<float> (juce::jmin (mode, 2));
    // Spectral is checked before Multisample in the engine, so a project that
    // somehow carried both switches on still reads as spectral. Clearing the
    // other switch here keeps the two from disagreeing in the first place.
    if (mode == 4) ensureSpectralCache (oscillator);
    applyModulationEdits ("Change " + choice->getName (128),
                          { { choice, choice->convertTo0to1 (wantClassic) },
                            { multisample, wantMultisample },
                            { spectral, wantSpectral } });
}
std::array<float,3> AnyvocAudioProcessor::getLfoChaosPoint(int index, int expectedShape, int expectedMode) const noexcept
{
    if(index<0 || index>=static_cast<int>(lfoRates.size()))return {};
    // The UI can observe a host edit before the next audio block applies it.
    // Do not label a snapshot from the preceding algorithm or mode as current.
    // A caller displaying captured labels must filter against those same labels.
    // Reading APVTS again here could otherwise admit a newer, differently tagged point.
    const int shape = expectedShape < 0 ? getLfoShape(index) : expectedShape;
    const int mode = expectedMode < 0 ? static_cast<int>(v(lfoMode[static_cast<size_t>(index)])) : expectedMode;
    return engine.getLfoChaosPoint(index, shape, mode);
}
int AnyvocAudioProcessor::getLfoShape(int index) const
{
    if(index<0 || index>=static_cast<int>(lfoRates.size()))return 0;
    const auto n=static_cast<size_t>(index);const int kind=static_cast<int>(v(lfoKind[n]));
    const int chaos=static_cast<int>(v(lfoChaos[n]));
    if(chaos>0)return chaos+5;
    return kind==0?static_cast<int>(v(lfoShapes[n])):kind+3;
}
void AnyvocAudioProcessor::setLfoShape(int index,int shape,const std::function<bool()>& isCurrent)
{
    if(index<0 || index>=static_cast<int>(lfoRates.size()) || shape<0 || shape>7)return;
    const auto id="lfo"+juce::String(index+1);
    auto* basic=apvts.getParameter(id+"Shape");auto* kind=apvts.getParameter(id+"Kind");auto* chaos=apvts.getParameter(id+"Chaos");
    applyModulationEdits("Change LFO shape",{
        {basic,shape<4?basic->convertTo0to1(static_cast<float>(shape)):basic->getValue()},
        {kind,shape<6?kind->convertTo0to1(static_cast<float>(shape<4?0:shape-3)):kind->getValue()},
        {chaos,chaos->convertTo0to1(static_cast<float>(shape>=6?shape-5:0))}
    },isCurrent);
}
int AnyvocAudioProcessor::getLfoRateMode(int index) const
{
    if(index<0 || index>=static_cast<int>(lfoRates.size()))return 0;
    const auto n=static_cast<size_t>(index);
    return v(lfoSync[n])>.5f?1:(v(lfoAudioRateEnabled[n])>.5f?2:0);
}
void AnyvocAudioProcessor::setLfoRateMode(int index,int mode,const std::function<bool()>& isCurrent)
{
    if(index<0 || index>=static_cast<int>(lfoRates.size()) || mode<0 || mode>2)return;
    const auto id="lfo"+juce::String(index+1);
    auto* sync=apvts.getParameter(id+"Sync");auto* audio=apvts.getParameter(id+"AudioRateEnabled");
    // Sync has precedence, including when an older host automates it directly.
    // Publish the destination flag before releasing the previous rate mode.
    if(mode==1)applyModulationEdits("Change LFO rate mode",{{sync,1.0f},{audio,0.0f}},isCurrent);
    else applyModulationEdits("Change LFO rate mode",{{audio,mode==2?1.0f:0.0f},{sync,0.0f}},isCurrent);
}
int AnyvocAudioProcessor::getModulationSource(int route,bool auxiliary) const
{
    if(route<0 || route>=static_cast<int>(routeParams.size()))return 0;
    const auto& p=routeParams[static_cast<size_t>(route)];
    const auto extra=static_cast<int>(v(auxiliary?p.auxSourceExtra:p.sourceExtra));
    return extra>0?extra+9:static_cast<int>(v(auxiliary?p.auxSource:p.source));
}
void AnyvocAudioProcessor::setModulationSource(int route,int source,bool auxiliary,const std::function<bool()>& isCurrent)
{
    if(route<0 || route>=static_cast<int>(routeParams.size()) || source<0 || source>=static_cast<int>(anyvoc::modulationSourceCount))return;
    const auto id="mod"+juce::String(route+1)+(auxiliary?"AuxSource":"Source");
    auto* legacy=apvts.getParameter(id);auto* extra=apvts.getParameter(id+"Extra");
    // Both selectors participate in stale-write checks, even if the remembered
    // legacy value is inactive. Switch the effective bank after writing its value.
    applyModulationEdits(auxiliary?"Change auxiliary source":"Change modulation source",{
        {legacy,source<10?legacy->convertTo0to1(static_cast<float>(source)):legacy->getValue()},
        {extra,extra->convertTo0to1(static_cast<float>(source<10?0:source-9))}
    },isCurrent);
}
int AnyvocAudioProcessor::getModulationDestination(int route) const
{
    if(route<0 || route>=static_cast<int>(routeParams.size()))return 0;
    const auto& p=routeParams[static_cast<size_t>(route)];
    if(v(p.extEnabled)>.5f)return anyvoc::extendedDestinationId(static_cast<int>(v(p.extTarget)));
    if(v(p.macroEnabled)>.5f)return anyvoc::macroDestinationId(static_cast<int>(v(p.macroTarget)));
    if(v(p.lfoPhaseEnabled)>.5f)return 18+static_cast<int>(v(p.lfoPhaseTarget));
    if(v(p.warpEnabled)>.5f)return 12+static_cast<int>(v(p.warpTarget));
    return v(p.bank)>.5f?8+static_cast<int>(v(p.filterTarget)):static_cast<int>(v(p.dest));
}
void AnyvocAudioProcessor::setModulationDestination(int route,int destination,const std::function<bool()>& isCurrent)
{
    if(route<0 || route>=static_cast<int>(routeParams.size()) || destination<0 || destination>=static_cast<int>(anyvoc::modulationDestinationCount))return;
    const auto id="mod"+juce::String(route+1);
    std::vector<std::pair<juce::RangedAudioParameter*,float>> edits;
    // Guard all destination selectors, including the remembered inactive ones.
    for(const auto* suffix:{"Dest","FilterTarget","DestBank","WarpTarget","WarpEnabled","LfoPhaseTarget","LfoPhaseEnabled","MacroTarget","MacroEnabled","ExtTarget","ExtEnabled"}){
        auto* parameter=apvts.getParameter(id+suffix);edits.emplace_back(parameter,parameter->getValue());
    }
    auto set=[&](size_t index,int plain){
        edits[index].second=edits[index].first->convertTo0to1(static_cast<float>(plain));
    };
    const int ext=anyvoc::extendedIndexForDestination(destination);
    if(ext>=0){set(9,ext);set(10,1);}
    else {
        const int macro=anyvoc::macroIndexForDestination(destination);
        if(macro>=0){set(7,macro);set(8,1);}
        else {
            if(destination>=18){set(5,destination-18);set(6,1);}
            else {
                if(destination>=12){set(3,destination-12);set(4,1);}
                else {
                    if(destination<8){set(0,destination);set(2,0);}
                    else {set(1,destination-8);set(2,1);}
                    set(4,0);
                }
                set(6,0);
            }
            set(8,0);
        }
        set(10,0);
    }
    applyModulationEdits("Change modulation destination",edits,isCurrent);
}

anyvoc::ModRoute AnyvocAudioProcessor::getModulationRoute(int route) const
{
    anyvoc::ModRoute result;
    if(route<0 || route>=static_cast<int>(routeParams.size()))return result;
    const auto& p=routeParams[static_cast<size_t>(route)];
    result.source=getModulationSource(route);result.destination=getModulationDestination(route);result.amount=v(p.amount);
    result.enabled=v(p.enabled)>.5f;result.polarity=static_cast<int>(v(p.polarity));result.curve=v(p.curve);
    result.auxSource=getModulationSource(route,true);result.auxPolarity=static_cast<int>(v(p.auxPolarity));result.auxCurve=v(p.auxCurve);
    return result;
}

bool AnyvocAudioProcessor::applyModulationEdits(const juce::String& label,
    const std::vector<std::pair<juce::RangedAudioParameter*,float>>& edits,const std::function<bool()>& isCurrent,
    const std::vector<float>* requiredBefore)
{
    if((isCurrent && !isCurrent()) || history->isPublishing())return false;
    if(requiredBefore!=nullptr && requiredBefore->size()!=edits.size())return false;
    const auto generation=history->generation();
    std::vector<float> expected;expected.reserve(edits.size());
    bool changed=false;
    for(const auto& edit:edits){
        if(edit.first==nullptr || !std::isfinite(edit.second) || edit.second<0 || edit.second>1)return false;
        const auto current=edit.first->getValue();
        if(requiredBefore!=nullptr && current!=(*requiredBefore)[expected.size()])return false;
        expected.push_back(current);changed=changed || expected.back()!=edit.second;
    }
    if(!changed)return true;
    RoutePublicationScope routePublication(*this);
    SoundHistory::Scope transaction(history.get(),label);
    auto valid=[&]{
        if((isCurrent && !isCurrent()) || history->generation()!=generation || history->isPublishing())return false;
        for(size_t i=0;i<edits.size();++i)if(edits[i].first->getValue()!=expected[i])return false;
        return true;
    };
    for(size_t i=0;i<edits.size();++i){
        if(!valid())return false;
        if(expected[i]==edits[i].second)continue;
        auto& parameter=*edits[i].first;
        parameter.beginChangeGesture();
        if(valid()){
            expected[i]=edits[i].second;
            if(SoundHistory::onMessageThread())history->write(parameter,expected[i]);
            else parameter.setValueNotifyingHost(expected[i]);
        }
        parameter.endChangeGesture();
        if(!valid())return false;
    }
    return true;
}

void AnyvocAudioProcessor::resetModulationRoute(int route)
{
    if(route<0 || route>=static_cast<int>(routeParams.size()))return;
    const auto prefix="mod"+juce::String(route+1);
    std::vector<std::pair<juce::RangedAudioParameter*,float>> edits;
    for(const auto* suffix:modulationRouteSuffixes){
        auto* parameter=apvts.getParameter(prefix+suffix);edits.emplace_back(parameter,parameter->getDefaultValue());
    }
    applyModulationEdits("Remove modulation route",edits);
}

bool AnyvocAudioProcessor::resetModulationRoutesToDestination(
    int destination,const std::function<bool()>& isCurrent)
{
    if(destination<1 || destination>=static_cast<int>(anyvoc::modulationDestinationCount)
       || !SoundHistory::onMessageThread() || history->isPublishing() || history->active())return false;
    if(isCurrent && !isCurrent())return false;
    std::vector<std::pair<juce::RangedAudioParameter*,float>> edits;
    std::vector<float> before;
    edits.reserve(routeParams.size()*modulationRouteSuffixes.size());
    before.reserve(routeParams.size()*modulationRouteSuffixes.size());
    for(size_t row=0;row<routeParams.size();++row){
        std::array<juce::RangedAudioParameter*,routeFieldCount> parameters{};
        std::array<float,routeFieldCount> captured{};
        const auto prefix="mod"+juce::String(static_cast<int>(row)+1);
        for(size_t field=0;field<parameters.size();++field){
            parameters[field]=apvts.getParameter(prefix+modulationRouteSuffixes[field]);
            captured[field]=parameters[field]->getValue();
        }
        const auto plain=[&](size_t field){return parameters[field]->convertFrom0to1(captured[field]);};
        const int extra=static_cast<int>(plain(routeSourceExtra));
        const int source=extra>0?extra+9:static_cast<int>(plain(routeSource));
        const int target=plain(routeExtEnabled)>.5f?anyvoc::extendedDestinationId(static_cast<int>(plain(routeExtTarget)))
            :plain(routeMacroEnabled)>.5f?anyvoc::macroDestinationId(static_cast<int>(plain(routeMacroTarget)))
            :plain(routeLfoPhaseEnabled)>.5f?18+static_cast<int>(plain(routeLfoPhaseTarget))
            :plain(routeWarpEnabled)>.5f?12+static_cast<int>(plain(routeWarpTarget))
            :plain(routeDestinationBank)>.5f?8+static_cast<int>(plain(routeFilterTarget)):static_cast<int>(plain(routeDestination));
        const bool remove=source!=0 && target==destination;
        for(size_t field=0;field<parameters.size();++field){
            // Unmatched rows remain unchanged guards. A host edit cannot add a
            // new matching route mid-command or repurpose a captured candidate.
            edits.emplace_back(parameters[field],remove?parameters[field]->getDefaultValue():captured[field]);
            before.push_back(captured[field]);
        }
    }
    if(history->isPublishing() || history->active())return false;
    return applyModulationEdits("Remove modulation routes",edits,isCurrent,&before);
}

void AnyvocAudioProcessor::moveModulationRoute(int from,int to)
{
    const auto count=static_cast<int>(routeParams.size());
    if(from<0 || from>=count || to<0 || to>=count || from==to)return;
    std::vector<std::pair<juce::RangedAudioParameter*,float>> edits;
    for(int target=juce::jmin(from,to);target<=juce::jmax(from,to);++target){
        const int source=target==to?from:(from<to?target+1:target-1);
        for(const auto* suffix:modulationRouteSuffixes){
            auto* parameter=apvts.getParameter("mod"+juce::String(target+1)+suffix);
            auto* sourceParameter=apvts.getParameter("mod"+juce::String(source+1)+suffix);
            edits.emplace_back(parameter,sourceParameter->getValue());
        }
    }
    applyModulationEdits("Move modulation route",edits);
}
bool AnyvocAudioProcessor::isModulationRouteEmpty(int route) const
{
    if(route<0 || route>=static_cast<int>(routeParams.size()))return false;
    const auto prefix="mod"+juce::String(route+1);
    for(const auto* suffix:modulationRouteSuffixes){
        const auto* parameter=apvts.getParameter(prefix+suffix);
        if(parameter->getValue()!=parameter->getDefaultValue())return false;
    }
    return true;
}

AnyvocAudioProcessor::ModulationCopyResult AnyvocAudioProcessor::copyModulationRoute(
    int source,const std::function<bool()>& isCurrent)
{
    using Status=ModulationCopyStatus;
    if(source<0 || source>=static_cast<int>(routeParams.size()))return {Status::invalidRoute};
    if(!SoundHistory::onMessageThread() || history->isPublishing() || history->active())return {Status::busy};
    if(isCurrent && !isCurrent())return {Status::cancelled};
    if(isModulationRouteEmpty(source))return {Status::emptySource};
    int destination=-1;
    for(int row=0;row<static_cast<int>(routeParams.size());++row)
        if(row!=source && isModulationRouteEmpty(row)){destination=row;break;}
    if(destination<0)return {Status::noEmptySlot};
    std::vector<std::pair<juce::RangedAudioParameter*,float>> edits;
    edits.reserve(modulationRouteSuffixes.size()*2);
    std::vector<float> before;before.reserve(modulationRouteSuffixes.size()*2);
    for(const auto* suffix:modulationRouteSuffixes){
        auto* original=apvts.getParameter("mod"+juce::String(source+1)+suffix);
        const float value=original->getValue();
        // Unchanged source entries guard every remembered field across host
        // callbacks, but never emit a gesture or write to the original row.
        edits.emplace_back(original,value);
        before.push_back(value);
        auto* target=apvts.getParameter("mod"+juce::String(destination+1)+suffix);
        edits.emplace_back(target,value);
        before.push_back(target->getDefaultValue());
    }
    const bool copied=applyModulationEdits("Copy modulation route",edits,isCurrent,&before);
    return {copied?Status::copied:Status::cancelled,copied?destination:-1};
}

bool AnyvocAudioProcessor::assignModulation(int source,int destination,float amount,const std::function<bool()>& isCurrent)
{
    if(source<1 || source>=static_cast<int>(anyvoc::modulationSourceCount) || destination<1 || destination>=static_cast<int>(anyvoc::modulationDestinationCount) || !std::isfinite(amount))return false;
    if(history->isPublishing())return false;
    int free=-1;
    for(int n=0;n<static_cast<int>(routeParams.size());++n){
        const int s=getModulationSource(n),d=getModulationDestination(n);
        if(s==source && d==destination){
            // A second drop re-enables a bypassed match without replacing its shape.
            std::vector<std::pair<juce::RangedAudioParameter*,float>> edits;
            for(const auto* suffix:modulationRouteSuffixes){
                auto* parameter=apvts.getParameter("mod"+juce::String(n+1)+suffix);
                edits.emplace_back(parameter,juce::String(suffix)=="Enabled"?1.0f:parameter->getValue());
            }
            return applyModulationEdits("Enable modulation route",edits,isCurrent);
        }
        if(free<0 && (s==0 || d==0))free=n;
    }
    if(free<0)return false;
    const auto prefix="mod"+juce::String(free+1);
    std::vector<std::pair<juce::RangedAudioParameter*,float>> edits;
    // Initialise the entire vacant row; inactive curves/aux settings must not leak
    // from a previous route. Publish the selected source selector last.
    for(size_t i=1;i<modulationRouteSuffixes.size();++i){
        const juce::String suffix=modulationRouteSuffixes[i];
        if(suffix=="SourceExtra")continue;
        auto* parameter=apvts.getParameter(prefix+suffix);
        float plain=parameter->convertFrom0to1(parameter->getDefaultValue());
        if(suffix=="Amount")plain=juce::jlimit(-1.0f,1.0f,amount);
        else if(suffix=="Dest" && destination<8)plain=static_cast<float>(destination);
        else if(suffix=="DestBank")plain=destination>=8 && destination<12?1.0f:0.0f;
        else if(suffix=="FilterTarget" && destination>=8 && destination<12)plain=static_cast<float>(destination-8);
        else if(suffix=="WarpEnabled")plain=destination>=12 && destination<18?1.0f:0.0f;
        else if(suffix=="WarpTarget" && destination>=12 && destination<18)plain=static_cast<float>(destination-12);
        else if(suffix=="LfoPhaseEnabled")plain=anyvoc::lfoIndexForPhaseDestination(destination)>=0?1.0f:0.0f;
        else if(suffix=="LfoPhaseTarget" && anyvoc::lfoIndexForPhaseDestination(destination)>=0)plain=static_cast<float>(destination-18);
        else if(suffix=="MacroEnabled")plain=anyvoc::macroIndexForDestination(destination)>=0?1.0f:0.0f;
        else if(suffix=="MacroTarget" && anyvoc::macroIndexForDestination(destination)>=0)plain=static_cast<float>(anyvoc::macroIndexForDestination(destination));
        else if(suffix=="ExtEnabled")plain=anyvoc::extendedIndexForDestination(destination)>=0?1.0f:0.0f;
        else if(suffix=="ExtTarget" && anyvoc::extendedIndexForDestination(destination)>=0)plain=static_cast<float>(anyvoc::extendedIndexForDestination(destination));
        edits.emplace_back(parameter,parameter->convertTo0to1(plain));
    }
    auto* sourceParameter=apvts.getParameter(prefix+"Source");
    auto* extraParameter=apvts.getParameter(prefix+"SourceExtra");
    if(source<10){
        edits.emplace_back(extraParameter,extraParameter->getDefaultValue());
        edits.emplace_back(sourceParameter,sourceParameter->convertTo0to1(static_cast<float>(source)));
    }else{
        edits.emplace_back(sourceParameter,sourceParameter->getDefaultValue());
        edits.emplace_back(extraParameter,extraParameter->convertTo0to1(static_cast<float>(source-9)));
    }
    return applyModulationEdits("Assign modulation",edits,isCurrent);
}
anyvoc::MacroModulationSnapshot AnyvocAudioProcessor::getMacroModulationSnapshot() const noexcept
{
    const auto idleBase=[this]{
        anyvoc::MacroModulationSnapshot result;
        for(size_t i=0;i<macroParams.size();++i)
            result.values[i]=anyvoc::finiteModulationValue(v(macroParams[i]),0.0f,1.0f);
        return result;
    };
    const auto pending=[this]{return panicRequested.load() || soundResetRequested.load();};
    // Epoch comparison covers reset's flag-claim window and an entire reset
    // occurring between the two reads. This UI fallback never changes audio.
    const auto before=macroResetEpoch.load();
    if((before & 1u)!=0 || pending())return idleBase();
    const auto snapshot=engine.getMacroModulationSnapshot();
    if(before!=macroResetEpoch.load() || pending())return idleBase();
    return snapshot;
}
juce::AudioProcessorEditor* AnyvocAudioProcessor::createEditor(){return new AnyvocAudioProcessorEditor(*this);}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new AnyvocAudioProcessor();}
