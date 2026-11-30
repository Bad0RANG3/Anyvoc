#pragma once
#include <JuceHeader.h>
#include "SynthEngine.h"
#include "SfzInstrument.h"
#include "ClipTimeline.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <vector>

class AnyvocAudioProcessor : public juce::AudioProcessor
{
public:
    AnyvocAudioProcessor();
    ~AnyvocAudioProcessor() override;
    void prepareToPlay(double, int) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Anyvoc"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override;
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram.load(); }
    void setCurrentProgram(int) override;
    const juce::String getProgramName(int) override;
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    juce::StringArray getPresetNames() const;
    juce::String getLoadedPresetName() const;
    juce::String getLoadedPresetId() const;
    // Sound history and user setters are message-thread APIs. Host setters remain separate.
    void beginUserEdit(const juce::String& label);
    void endUserEdit();
    void setUserParameter(const juce::String& id, float plainValue);
    void selectFactoryPreset(int index);
    bool canUndo() const;
    bool canRedo() const;
    juce::String getUndoName() const;
    juce::String getRedoName() const;
    juce::Result undoUserEdit();
    juce::Result redoUserEdit();
    std::uint64_t getHistoryRevision() const;
    int getUndoCount() const;
    int getRedoCount() const;
    size_t getHistoryBytes() const;
    bool isUserEditActive() const;
    void setHistoryLimits(int maximumEntries, size_t maximumBytes);
    bool savePreset(const juce::File&);
    bool loadPreset(const juce::File&);
    bool importWavetable(int, const juce::File&);
    juce::AudioBuffer<float> getEditableWavetable(int oscillator) const;
    bool applyEditedWavetable(int oscillator, const juce::AudioBuffer<float>&, const juce::String& name);
    bool exportWavetable(int oscillator, const juce::File&) const;
    std::uint64_t getWavetableRevision(int oscillator) const { return oscillator>=0 && oscillator<3 ? wavetableRevisions[static_cast<size_t>(oscillator)].load() : 0; }
    juce::String getWavetableName(int) const;
    float getOutputLevel() const { return outputLevel.load(); }
    float getWavetableSample(int oscillator, float phase, float position) const;
    float getWarpedWavetableSample(int oscillator, float phase, float position) const;
    // Unified editor choice: classic 0..6, FM/PM/AM/RM 7..10. Indices are zero-based.
    int getWarpMode(int oscillator, int slot) const;
    void setWarpMode(int oscillator, int slot, int mode);
    bool importSample(int, const juce::File&);
    // Import never mutates the instrument when it fails. The report says what the
    // file actually was and whether the 48 kHz resampler changed its rate, so the
    // editor can tell the player instead of silently converting behind their back.
    struct ImportReport
    {
        bool success = false;
        double sourceSampleRate = 0.0;
        int sourceChannels = 0;
        int sourceBitsPerSample = 0;
        bool sourceFloatingPoint = false;
        bool resampled = false;
        juce::String message;
    };
    ImportReport importSampleWithReport(int, const juce::File&);
    ImportReport importWavetableWithReport(int, const juce::File&);
    juce::String getSampleName(int) const;
    std::uint64_t getSampleRevision(int oscillator) const { return oscillator>=0 && oscillator<3 ? sampleRevisions[static_cast<size_t>(oscillator)].load() : 0; }
    float getSamplePreview(int oscillator, float position) const;
    // Multisample instruments (Stage 3B). An SFZ file is read into a key and
    // velocity map published to the engine as one unit, so a failed or rejected
    // import leaves the current instrument untouched. The embedded copy carries
    // the audio, which keeps a saved project self-contained.
    ImportReport importSfzWithReport(int, const juce::File&);
    juce::String getSampleMapName(int) const;
    int getSampleMapRegionCount(int) const;
    std::uint64_t getSampleMapRevision(int oscillator) const { return oscillator>=0 && oscillator<3 ? sampleMapRevisions[static_cast<size_t>(oscillator)].load() : 0; }
    static constexpr int maximumSampleMapRegions = 512;
    static constexpr juce::int64 maximumSampleMapEncodedBytes = 16 * 1024 * 1024;
    // One saved project keeps every embedded copy inside a single state block, so
    // the per-instrument ceiling cannot on its own keep a project restorable. This
    // is the budget all three instruments share, chosen so that audio plus the
    // wavetables, samples and parameters still fit the 40 MB state limit.
    static constexpr juce::int64 maximumProjectAudioBytes = 32 * 1024 * 1024;
    juce::int64 getStoredSampleMapBytes(int excludingOscillator = -1) const;
    // Spectral source (Stage 3C). The source audio lives in the oscillator's
    // ordinary sample slot, so a spectral voice plays exactly the file the
    // sample engine plays. The analysis is a pure derivative of that audio: it
    // is built on whichever thread asks for it first, cached against the sample
    // it came from, and never rebuilt inside the audio callback. It is outside
    // the undo history because an edit that restores a sample implies its
    // analysis again.
    bool ensureSpectralCache(int oscillator);
    juce::String getSpectralName(int) const;
    int getSpectralFrameCount(int) const;
    double getSpectralDurationSeconds(int) const;
    std::uint64_t getSpectralRevision(int oscillator) const { return oscillator>=0 && oscillator<3 ? spectralRevisions[static_cast<size_t>(oscillator)].load() : 0; }
    std::shared_ptr<const anyvoc::SpectralFrameCache> getSpectralCache(int) const;
    // Clip sequencer (Stage 4B). A clip is an immutable snapshot of notes on a
    // quarter-note timeline, so playing it needs only the host PPQ position and
    // whatever tempo the host is running at. Editing publishes a new snapshot
    // and puts the old one on the undo stack, which is why the audio thread can
    // read a clip without a lock.
    bool setClip(std::vector<anyvoc::ClipNote> notes, double lengthPpq, const juce::String& name = {});
    bool clearClip();
    std::shared_ptr<const anyvoc::ClipTimeline> getClip() const;
    int getClipNoteCount() const;
    double getClipLengthPpq() const;
    juce::String getClipName() const;
    std::uint64_t getClipRevision(int) const { return clipRevision.load(); }
    // The generated gates for the block that just ran, for the same reason the
    // arp exposes its output: the validation suite compares them sample by
    // sample against a reference table.
    const juce::MidiBuffer& getClipOutput() const noexcept { return clipMidi; }
    int getSoundingOwnedNotes() const noexcept { return ownership.soundingCount(); }
    // The mode choice keeps its three released entries so old projects and host
    // automation maps stay identical. Choosing a mode therefore writes the SFZ
    // switch, the spectral switch and the classic choice as one undoable step.
    void setSourceMode(int oscillator, int mode);
    bool assignModulation(int source, int destination, float amount = .25f,
                          const std::function<bool()>& isCurrent = {});
    anyvoc::ModRoute getModulationRoute(int route) const;
    void resetModulationRoute(int route);
    // Clears the menu's routes (non-Off source, including bypassed rows) in one
    // publication/Undo. Off drafts are preserved. False means unavailable or
    // interrupted, not rollback; no matching routes is a successful no-op.
    bool resetModulationRoutesToDestination(int destination, const std::function<bool()>& isCurrent = {});
    // Moves the complete route and shifts intervening rows. Host IDs stay tied to rows.
    void moveModulationRoute(int from, int to);
    enum class ModulationCopyStatus { copied, emptySource, noEmptySlot, busy, cancelled, invalidRoute };
    struct ModulationCopyResult { ModulationCopyStatus status; int destination = -1; };
    // A row is empty only when all 21 stored fields equal their defaults.
    // Copies to the first such row without shifting or merging existing routes.
    bool isModulationRouteEmpty(int route) const;
    ModulationCopyResult copyModulationRoute(int source, const std::function<bool()>& isCurrent = {});
    int getModulationDestination(int route) const;
    void setModulationDestination(int route, int destination, const std::function<bool()>& isCurrent = {});
    // Effective source combines the frozen legacy choice and the appended selector.
    int getModulationSource(int route, bool auxiliary = false) const;
    void setModulationSource(int route, int source, bool auxiliary = false,
                             const std::function<bool()>& isCurrent = {});
    float getLfoPhase(int index) const { return engine.getLfoPhase(index); }
    std::array<float,3> getLfoChaosPoint(int index, int expectedShape = -1, int expectedMode = -1) const noexcept;
    int getLfoShape(int index) const;
    void setLfoShape(int index, int shape, const std::function<bool()>& isCurrent = {});
    int getLfoRateMode(int index) const;
    void setLfoRateMode(int index, int mode, const std::function<bool()>& isCurrent = {});
    anyvoc::MacroModulationSnapshot getMacroModulationSnapshot() const noexcept;
    float getTempo() const { return actualTempo.load(); }
    bool isTempoFromHost() const { return hostTempo.load(); }
    void panic() { panicRequested.store(true); }
    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;
private:
    static juce::AudioProcessorValueTreeState::ParameterLayout makeParameters();
    anyvoc::SynthSettings readSettings();
    void readAudioModulationRoutes(std::array<anyvoc::ModRoute, anyvoc::modulationRouteCount>&);
    void publishModulationParameter(int parameterIndex) noexcept;
    class RoutePublicationScope;
    juce::MidiBuffer& processArp(juce::MidiBuffer&, int, double);
    void clearArp();
    void resetEngine();
    juce::ValueTree createState() const;
    bool restoreState(const juce::ValueTree&, bool userEdit = false);
    bool applyModulationEdits(const juce::String& label,
                             const std::vector<std::pair<juce::RangedAudioParameter*, float>>& normalizedEdits,
                             const std::function<bool()>& isCurrent = {},
                             const std::vector<float>* requiredBefore = nullptr);
    void applyProgram(int index, bool userEdit);
    class SoundHistory;
    void installClip(std::shared_ptr<const anyvoc::ClipTimeline>);
    void renderClip(int samples, double bpm, double ppq, bool hasPpq, bool playing);
    std::unique_ptr<SoundHistory> history;
    struct PresetIdentity { juce::String name, id; };
    std::shared_ptr<const PresetIdentity> presetIdentity;
    struct WaveAsset { juce::String name; juce::MemoryBlock data; bool normalise=true; };
    std::array<std::shared_ptr<const WaveAsset>,3> assets;
    std::array<std::atomic<std::uint64_t>,3> wavetableRevisions{};
    std::array<std::atomic<std::uint64_t>,3> sampleRevisions{};
    std::array<std::shared_ptr<const WaveAsset>,3> sampleAssets;
    std::array<std::shared_ptr<const anyvoc::Wavetable>,3> preparedTables;
    std::array<std::shared_ptr<const anyvoc::SampleData>,3> preparedSamples;
    // One decoded sample, shared by every zone that names it. A zone stores the
    // audio; the encoded copy is what a self-contained project embeds, and the
    // relative path is what a referenced library re-reads on load.
    struct SampleMapSource
    {
        juce::String relativePath, name;
        std::shared_ptr<const WaveAsset> encoded;
        std::shared_ptr<const anyvoc::SampleData> sample;
    };
    // A whole SFZ instrument: the map the engine plays plus everything needed to
    // save and reload it. The asset is published as one unit so a region that
    // fails never leaves a half-mounted instrument behind.
    struct SampleMapAsset
    {
        juce::String name;
        juce::File sourceRoot;
        bool embedded = true;
        juce::StringArray warnings;
        std::shared_ptr<const anyvoc::SampleMap> map;
        std::vector<SampleMapSource> sources;
    };
    std::array<std::shared_ptr<const SampleMapAsset>,3> sampleMapAssets;
    std::array<std::atomic<std::uint64_t>,3> sampleMapRevisions{};
    // The analysed form of the oscillator's sample. Rebuilt from
    // sampleAssets/sampleFrames, so it is deliberately outside the undo history:
    // an edit that restores a sample reinvents its spectral cache from the same
    // audio rather than keeping a second copy alive through every step.
    std::array<std::shared_ptr<const anyvoc::SpectralFrameCache>,3> spectralAssets;
    std::array<std::atomic<std::uint64_t>,3> spectralRevisions{};
    // Which sample revision the stored cache was built from. Keeping the stamp
    // beside the cache is what lets a replaced sample invalidate its analysis
    // without analysing anything on the audio thread.
    std::array<std::atomic<std::uint64_t>,3> spectralStamps{};
    std::shared_ptr<const anyvoc::SpectralFrameCache> buildSpectralCache(const juce::AudioBuffer<float>&, double sampleRate) const;
    std::shared_ptr<const anyvoc::SampleMap> buildSampleMap(const anyvoc::SfzInstrument&, std::vector<SampleMapSource>&,
                                                            juce::StringArray&, juce::String& error);
    std::shared_ptr<const WaveAsset> factorySampleAsset;
    std::shared_ptr<const anyvoc::SampleData> factorySample;
    static std::shared_ptr<const WaveAsset> encodeSample(const juce::AudioBuffer<float>&, const juce::String&);
    static std::shared_ptr<const WaveAsset> encodeWavetable(const juce::AudioBuffer<float>&, const juce::String&, bool normalise);
    struct OscParams { std::atomic<float> *position,*level,*semi,*fine,*unison,*detune,*pan,*mode,*root,*loop,*reverse,*grainSize,*grainDensity,*grainSpray,*highQuality,*multisample,
        *spectral,*spectralSpeed,*spectralFormant,*spectralTilt; };
    struct EnvParams {
        std::atomic<float> *attack,*decay,*sustain,*release,*delay,*hold,*attackCurve,*decayCurve,*releaseCurve,*tempoSync;
        std::array<std::atomic<float>*,5> divisions;
        std::atomic<float>* retriggerLegato;
    };
    struct RouteParams { std::atomic<float> *source,*dest,*amount,*bank,*filterTarget,*warpEnabled,*warpTarget,
        *enabled,*polarity,*curve,*auxSource,*auxPolarity,*auxCurve,*sourceExtra,*auxSourceExtra,*lfoPhaseEnabled,*lfoPhaseTarget,*macroEnabled,*macroTarget,*extEnabled,*extTarget; };
    std::array<OscParams,3> oscParams;
    std::array<std::array<std::atomic<float>*,2>,3> warpModes,warpAmounts;
    std::array<std::array<std::atomic<float>*,2>,3> crossModes,crossSources;
    std::array<std::atomic<float>*,3> oscPhases,oscPhaseRandom,oscRandomUnison;
    std::atomic<float> *voiceMode,*glideTime,*glideAlways;
    std::array<EnvParams,4> envParams;
    std::array<RouteParams,anyvoc::modulationRouteCount> routeParams;
    // Fixed storage owned only by prepareToPlay/processBlock. A bounded read
    // keeps the last complete graph while a compound editor/state edit runs.
    std::array<anyvoc::ModRoute,anyvoc::modulationRouteCount> audioRoutes {};
    static constexpr size_t storedRouteFieldCount = 21;
    std::array<std::atomic<float>,anyvoc::modulationRouteCount * storedRouteFieldCount> publishedRouteFields {};
    std::vector<int> routeFieldForParameter; // Constructed once, never resized after listeners attach.
    std::atomic<std::uint32_t> routePublications { 0 };
    std::atomic<std::uint64_t> routePublicationRevision { 0 };
    std::array<std::atomic<float>*,anyvoc::lfoCount> lfoRates,lfoShapes;
    std::array<std::atomic<float>*,anyvoc::lfoCount> lfoSync,lfoDivision,lfoMode,lfoInterpolation,lfoKind;
    std::array<std::atomic<float>*,anyvoc::lfoCount> lfoPhaseOffset,lfoDirection,lfoFollowSwing,lfoAudioRateEnabled,lfoAudioRateHz;
    std::array<std::atomic<float>*,anyvoc::lfoCount> lfoChaos;
    std::array<std::array<std::atomic<float>*,33>,anyvoc::lfoCount> lfoPoints;
    std::atomic<float> *tempo,*swingAmount,*swingDivision;
    std::array<std::atomic<float>*,anyvoc::macroCount> macroParams;
    std::atomic<float> *sub,*noise,*cutoff,*resonance,*filterEnv,*filterType,*drive,*master;
    std::atomic<float> *filterEnabled,*filter2Enabled,*filter2Cutoff,*filter2Resonance,*filter2Env,*filter2Type;
    std::atomic<float> *filterRouting,*filterBalance,*filterSlope,*filter2Slope,*filterKeyTrack,*filter2KeyTrack;
    std::atomic<float> *filterModel,*filter2Model,*qualityTier,*renderQualityTier,*sampleRateInvariance;
    std::array<std::atomic<float>*,5> filterRoutes;
    std::atomic<float> *chorus,*delayMix,*delayTime,*delayFeedback,*reverb,*reverbSize;
    std::array<std::atomic<float>*,anyvoc::fxSlotCount> fxSlotParams;
    std::atomic<float> *eqLowParam,*eqMidParam,*eqHighParam,*eqMidFreqParam;
    std::atomic<float> *compThreshold,*compRatio,*compAttack,*compRelease,*compMakeup;
    std::atomic<float> *phaserRate,*phaserDepth,*phaserCentre,*phaserFeedback,*phaserStages;
    std::array<std::atomic<float>*,5> busRouteParams;
    std::array<std::atomic<float>*,3> busLevelParams,busRackSendParams;
    std::atomic<float> *arpEnabled,*arpRate,*arpOctaves,*arpGate;
    std::atomic<float> *arpMode,*arpSync,*arpSwing;
    std::atomic<float> *clipEnabled;
    std::atomic<float> *mpeEnabled,*mpeBendRange,*mpeLowerMembers,*mpeUpperMembers;
    anyvoc::SynthEngine engine;
    juce::AudioFormatManager formats;
    juce::MidiBuffer arpMidi;
    // Generated gates only. Host events keep their original buffer, so a claim
    // table can never swallow a key the player is holding in the DAW.
    juce::MidiBuffer arpGenerated;
    juce::MidiBuffer clipMidi;
    juce::MidiBuffer ownedMidi;
    std::shared_ptr<const anyvoc::ClipTimeline> clip;
    std::atomic<std::uint64_t> clipRevision{0};
    anyvoc::ClipScheduler clipScheduler;
    anyvoc::NoteOwnership ownership;
    const anyvoc::ClipTimeline* clipRendered=nullptr;
    bool clipWasEnabled=false;
    double clipLastPpq=0.0;
    int clipLastBlock=0;
public:
    // The arp's own output for the block that just ran. processArp replaces the
    // host buffer, so this is the only way to observe the generated gates; the
    // validation suite compares it sample by sample against a reference table.
    const juce::MidiBuffer& getArpOutput() const noexcept { return arpMidi; }
private:
    struct ArpKey
    {
        std::uint32_t pressCount=0;
        float velocity=0;
        bool latched=false;
        // Order mode replays the keys in the order they were pressed, so every
        // first press takes the next stamp. A release keeps the stamp, which is
        // what makes a re-press move the key to the end of the order.
        std::uint32_t stamp=0;
        bool eligible() const noexcept { return pressCount!=0 || latched; }
    };
    // One candidate per (channel, pitch); repeated presses retain one candidate.
    std::array<ArpKey,16*128> arpKeys{};
    std::array<int,16*128> arpCandidates{};
    std::array<bool,16> arpSustain{};
    int arpCandidateCount=0;
    // Order mode replays the keys in the order they were first pressed. The list
    // holds exactly the eligible keys, so it never needs a capacity guard: it is
    // appended on the press that makes a key eligible and compacted on the same
    // edge that makes one ineligible.
    std::array<int,16*128> arpStampOrder{};
    int arpStampOrderCount=0;
    bool arpWasEnabled=false,wasPlaying=false;
    int arpNote=-1,arpChannel=1;
    std::uint64_t arpIndex=0;
    int arpLastSlot=-1;
    std::uint32_t arpPressStamp=0;
    double stepRemaining=0,gateRemaining=0,sampleRate=44100;
    // Host timeline snapshot for the current block. processBlock fills these from
    // the playhead before the arp runs; with no playhead they keep the arp on the
    // free-running sample clock it used before host locking existed.
    double arpHostPpq=0;
    bool arpHostPlaying=false,arpHostHasPpq=false;
    int arpHostStep=std::numeric_limits<int>::min();
    double arpHostGateEnd=0;
    std::atomic<int> currentProgram{0};
    std::atomic<float> outputLevel{0};
    std::atomic<float> actualTempo{120};
    std::atomic<bool> hostTempo{false};
    std::atomic<bool> panicRequested{false};
    std::atomic<bool> soundResetRequested{false};
    std::atomic<std::uint64_t> macroResetEpoch{0};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AnyvocAudioProcessor)
};
