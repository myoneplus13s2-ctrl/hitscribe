#pragma once

#include "Common.h"
#include "dsp/HitDetector.h"
#include "dsp/Inserts.h"
#include "dsp/SampleLoader.h"
#include "dsp/Focus.h"
#include "dsp/LinkBus.h"
#include "dsp/MidiFileExport.h"
#include <mutex>

namespace hs
{
namespace pid
{
    inline const juce::String input = "input", threshold = "threshold", depth = "depth", hold = "hold",
        hpf = "hpf", lpf = "lpf", mode = "mode", focus = "focus", focusAmt = "focusAmt", link = "link",
        linkAmt = "linkAmt", mix = "mix", output = "output", phase = "phase", leveling = "leveling",
        rrMode = "rrMode", rrReset = "rrReset", artMode = "artMode", artSlot = "artSlot", choke = "choke",
        chokeFade = "chokeFade", midiOut = "midiOut", midiOutMode = "midiOutMode", midiOutCh = "midiOutCh",
        midiOutNote = "midiOutNote", midiOutLen = "midiOutLen", midiOutVel = "midiOutVel",
        useCapSettings = "useCapSettings", samplePlay = "samplePlay", capture = "capture",
        capNote = "capNote", capCh = "capCh", capVel = "capVel", capLen = "capLen";

    inline juce::String slot (const char* base, int s) { return juce::String (base) + juce::String (s + 1); }
}

enum class Mode { Live = 0, Studio = 1 };
enum class ArtMode { Off = 0, Velocity, Midi, Daw };
enum class RRMode { Cycle = 0, Random, NoRepeat };
enum class RRReset { Off = 0, Host, Timeout };
enum class ArtMidiSource { Sustain = 0, ModWheel, PitchBend, CustomCC, Pressure, NoteVelocity, KeyboardNotes };

/** Hit marker sent to the UI scope. */
struct ScopeMarker
{
    juce::int64 position = 0;   // input sample counter of the onset
    int velocity = 0;
    int status = 0;             // 0 accepted, 1 rejected by FOCUS, 2 rejected by LINK
};

//==============================================================================
class HitScribeProcessor : public juce::AudioProcessor,
                           private juce::AudioProcessorValueTreeState::Listener,
                           private juce::Timer
{
public:
    HitScribeProcessor();
    ~HitScribeProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return kProductName; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==============================================================================
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // ---- samples ----
    void loadSlot (int slot, const SlotSource& src);         // async
    void clearSlot (int slot);
    SlotSource getSlotSource (int slot) const;
    std::shared_ptr<const SlotData> getSlotData (int slot) const;
    std::atomic<int> loadsInFlight { 0 };
    std::atomic<uint32_t> slotVersion { 0 };                  // bumps whenever a slot is swapped
    void auditionCell (int slot, int vel, int rr);

    std::atomic<bool> cellEnabled[kNumSlots][kMaxVel][kMaxRR];
    std::atomic<bool> layerEnabled[kNumSlots][kMaxVel];
    std::atomic<int>  layerLo[kNumSlots], layerHi[kNumSlots];  // active column range (0..11)

    // ---- mixer ----
    SlotMixState mixState[kNumSlots];
    InsertProcessor& getInsertProcessor (int s, int m, int i) { return insertProcs[s][m][i]; }
    bool isAuxOutActive (int index) const;                    // index 0..9

    // ---- articulation / choke ----
    std::atomic<bool>  chokeMatrix[kNumSlots][kNumSlots];   // [new hit slot][older tail slot]
    std::atomic<int>   artVelLo[kNumSlots], artVelHi[kNumSlots];
    std::atomic<bool>  artMapFull { true };
    std::atomic<int>   artMidiSource { (int) ArtMidiSource::KeyboardNotes };
    std::atomic<int>   artMidiCC { 1 };
    std::atomic<int>   artMidiChannel { 0 };                  // 0 = omni
    std::atomic<int>   artInitial { 0 };
    std::atomic<bool>  artLatch { true };
    std::atomic<bool>  artInvert { false };
    std::atomic<float> artHysteresis { 0.05f };
    std::atomic<int>   artKeyNotes[kNumSlots];
    std::atomic<bool>  artLearnCC { false };
    std::atomic<int>   artLearnKey { -1 };
    std::atomic<int>   currentArt { 0 };
    juce::MidiMessageCollector keyboardCollector;            // computer-keyboard notes from the UI
    int getArticulationSlot() const;

    // ---- focus ----
    std::atomic<bool>  focusAuto { true };
    std::atomic<bool>  focusLearning { false };
    std::atomic<bool>  focusHasProfile { false };
    std::array<std::atomic<float>, kNumBands> focusProfile {};
    std::array<std::atomic<float>, kNumBands> lastFingerprint {};
    std::atomic<float> lastMatch { -1.0f };
    std::atomic<int>   focusLearnCount { 0 };
    void clearFocusProfile();
    void startFocusLearn();
    void stopFocusLearn();

    // ---- link ----
    int  getLinkId() const { return linkId; }
    void setInstanceName (const juce::String&);
    juce::String getInstanceName() const;
    juce::StringArray linkPeerNames;                           // message thread only
    void setLinkPeers (const juce::StringArray& names);
    std::atomic<int> linkStatus { 0 };                         // 0 off, 1 active, 2 waiting, 3 none selected, 4 disabled in LIVE

    // ---- capture ----
    std::vector<CapturedHit> getCapturedHits() const;
    void clearCapture()                    { captureClearRequest = true; }
    std::atomic<int> captureCount { 0 };
    MidiExportOptions getCaptureExportOptions() const;
    std::atomic<bool> captureFromSongStart { false };

    // ---- midi out ----
    void sendTestNote()  { testNoteRequest = true; }
    void panic()         { panicRequest = true; }
    std::atomic<uint32_t> midiSentCounter { 0 };

    // ---- UI feeds ----
    static constexpr int kScopeSize = 8192;
    juce::AbstractFifo scopeFifo { kScopeSize };
    float scopeData[kScopeSize] {};
    juce::AbstractFifo markerFifo { 256 };
    ScopeMarker markerData[256];
    std::atomic<juce::int64> scopeChunkSize { 128 };
    std::atomic<juce::int64> inputCounterForUi { 0 };
    std::atomic<float> inPeak { 0 }, outPeak { 0 };
    std::atomic<float> detectorThresholdDb { -33 };
    std::atomic<int>   lastVelocity { 0 };
    std::atomic<int>   currentLatency { 0 };
    std::atomic<double> currentSampleRate { 44100.0 };

    // ---- presets ----
    juce::String presetName { "Default" };
    std::atomic<bool> presetDirty { false };
    bool savePreset (const juce::File&);
    bool loadPreset (const juce::File&);
    juce::File presetFile;
    static juce::File getPresetFolder();

    // ---- state helpers ----
    juce::ValueTree createFullState();
    void restoreFullState (const juce::ValueTree&);
    void resetMixer (int slot);
    std::atomic<uint32_t> stateVersion { 0 };   // bumps when a state/preset is restored

private:
    void timerCallback() override;
    void parameterChanged (const juce::String&, float) override { presetDirty = true; }
    void updateLatency();
    void handleMidiInput (const juce::MidiBuffer& in);
    void setArtFromValue (float v01);
    void decideCandidates (juce::int64 blockEnd, int blockSize);
    void acceptHit (int candIndex);
    void triggerSlot (int slot, float vel01, int startOffsetAbs);
    void renderVoices (int numSamples);
    void mixStrips (juce::AudioBuffer<float>& wet, juce::AudioBuffer<float>& buffer, int numSamples, float outGain);
    void pushScope (float v);
    void pushMarker (juce::int64 pos, int vel, int status);
    int  slotOutNote (int s) const;

    //==============================================================================
    // parameters
    std::atomic<float>* pInput {}, *pThreshold {}, *pDepth {}, *pHold {}, *pHpf {}, *pLpf {}, *pMode {}, *pFocus {},
        *pFocusAmt {}, *pLink {}, *pLinkAmt {}, *pMix {}, *pOutput {}, *pPhase {}, *pLeveling {}, *pRRMode {},
        *pRRReset {}, *pArtMode {}, *pArtSlot {}, *pChoke {}, *pChokeFade {}, *pMidiOut {}, *pMidiOutMode {},
        *pMidiOutCh {}, *pMidiOutNote {}, *pMidiOutLen {}, *pMidiOutVel {}, *pUseCap {}, *pSamplePlay {},
        *pCapture {}, *pCapNote {}, *pCapCh {}, *pCapVel {}, *pCapLen {};
    std::atomic<float>* pSlotGain[kNumSlots] {}, *pSlotPan[kNumSlots] {}, *pSlotPitch[kNumSlots] {}, *pSlotCurve[kNumSlots] {},
        *pSlotMute[kNumSlots] {}, *pSlotSolo[kNumSlots] {}, *pSlotNote[kNumSlots] {};

    double sr = 44100.0;
    int maxBlock = 512;

    // detection
    HitDetector detector;
    Fingerprinter fingerprinter;
    FocusLearner learner, autoLearner;
    std::vector<float> history;   // ring of gain-adjusted mono input (for fingerprints)
    int historyMask = 0;
    std::vector<float> fpScratch;
    juce::int64 inCounter = 0;    // total input samples processed
    int latency = 0, velWindow = 0, decisionDelay = 0, analysisLen = 0;
    int lastModeForLatency = -1;

    struct Candidate
    {
        bool active = false;
        juce::int64 absIn = 0;
        juce::int64 timeline = 0;
        bool hasTimeline = false;
        double ppq = 0, seconds = 0, bpm = 120;
        bool hasPpq = false;
        int tsNum = 4, tsDen = 4;
        float peak = 0;
        bool published = false;
        float relDb = 0;
    };
    static constexpr int kMaxCand = 64;
    Candidate cands[kMaxCand];

    // dynamics statistics
    float typicalPeakDb = -120.0f, topDb = -120.0f, typicalVel = 90.0f, refPeakDb = -120.0f;
    int hitsSeen = 0;

    // samples
    mutable juce::SpinLock slotLock;
    std::shared_ptr<const SlotData> slots[kNumSlots];
    SlotSource sources[kNumSlots];
    mutable std::mutex sourceLock;
    std::mutex graveyardLock;
    std::vector<std::shared_ptr<const SlotData>> graveyard;
    juce::ThreadPool loaderPool { 1 };
    std::atomic<int> loadGeneration[kNumSlots] {};

    struct Voice
    {
        bool active = false;
        int slot = 0;
        std::shared_ptr<const SlotData> data;
        const SampleCell* cell = nullptr;
        double pos = 0, inc = 1;
        float gain = 1;
        int startDelay = 0, chokeAt = -1;
        float fade = 1, fadeStep = 0;
        bool fading = false;
        juce::uint64 order = 0;
    };
    static constexpr int kMaxVoices = 96;
    Voice voices[kMaxVoices];
    juce::uint64 voiceOrder = 0;
    int rrCounter[kNumSlots][kMaxVel] {};
    int rrLast[kNumSlots][kMaxVel] {};
    juce::Random rng;
    juce::int64 lastHitAbs = -1;

    struct Audition { std::atomic<bool> pending { false }; int slot = 0, vel = 0, rr = 0; } audition;

    // mixer
    InsertProcessor insertProcs[kNumSlots][kMaxMics][kNumInserts];
    juce::AudioBuffer<float> micBus[kNumSlots][kMaxMics];
    juce::AudioBuffer<float> wetBus, auxScratch;
    float stripGainL[kNumSlots][kMaxMics] {}, stripGainR[kNumSlots][kMaxMics] {};
    bool slotHasActivity[kNumSlots] {};

    // dry delay
    juce::AudioBuffer<float> dryDelay;
    int dryWrite = 0;

    // scheduled triggers (output-time)
    struct Pending { bool active = false; juce::int64 outAbs = 0; int velRaw = 0, velLev = 0; };
    static constexpr int kMaxPending = 64;
    Pending pending[kMaxPending];

    // midi out
    struct NoteOff { bool active = false; juce::int64 outAbs = 0; int ch = 1, note = 0; };
    static constexpr int kMaxNoteOffs = 256;
    NoteOff noteOffs[kMaxNoteOffs];
    std::atomic<bool> testNoteRequest { false }, panicRequest { false };
    juce::MidiBuffer midiOutScratch;

    // capture
    static constexpr int kMaxCapture = 32768;
    std::vector<CapturedHit> captureBuf;
    std::atomic<bool> captureClearRequest { false };

    // host transport
    bool wasPlaying = false;
    float artLastValue = -1.0f;
    juce::int64 scopeAccumCount = 0;
    float scopeAccum = 0;

    // link
    int linkId = -1;
    std::atomic<juce::uint64> linkPeerMask { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HitScribeProcessor)
};
} // namespace hs
