#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace hs
{
//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout HitScribeProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto fmt = [] (int decimals, const char* suffix)
    {
        return AudioParameterFloatAttributes().withLabel (suffix)
                 .withStringFromValueFunction ([decimals, suffix] (float v, int) { return String (v, decimals) + (suffix[0] ? " " : "") + suffix; });
    };
    auto pct = fmt (0, "%");
    auto db  = fmt (1, "dB");
    auto ms  = fmt (0, "ms");
    auto hz  = AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
                 { return v >= 1000.0f ? String (v / 1000.0f, 1) + " kHz" : String (juce::roundToInt (v)) + " Hz"; });
    auto plain = fmt (0, "");
    auto bip = fmt (2, "");

    auto freqRange = [] (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    };

    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::input, 1 }, "Input", NormalisableRange<float> (-24.f, 24.f, 0.1f), 0.f, db));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::threshold, 1 }, "Threshold", NormalisableRange<float> (0.f, 100.f, 0.1f), 50.f, plain));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::depth, 1 }, "Depth", NormalisableRange<float> (0.f, 100.f, 0.1f), 50.f, plain));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::hold, 1 }, "Hold", freqRange (8.f, 250.f, 40.f), 15.f, ms));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::hpf, 1 }, "Detector HPF", freqRange (24.f, 2000.f, 200.f), 58.f, hz));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::lpf, 1 }, "Detector LPF", freqRange (1000.f, 20000.f, 5000.f), 20000.f, hz));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::mode, 1 }, "Mode", StringArray { "LIVE", "STUDIO" }, 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { pid::focus, 1 }, "Focus", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::focusAmt, 1 }, "Focus Amount", NormalisableRange<float> (0.f, 100.f, 0.1f), 50.f, plain));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { pid::link, 1 }, "Link", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::linkAmt, 1 }, "Link Margin", NormalisableRange<float> (3.f, 24.f, 0.1f), 9.f, db));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::mix, 1 }, "Mix", NormalisableRange<float> (0.f, 100.f, 0.1f), 100.f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::output, 1 }, "Output", NormalisableRange<float> (-24.f, 12.f, 0.1f), 0.f, db));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { pid::phase, 1 }, "Phase", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::leveling, 1 }, "Leveling", NormalisableRange<float> (0.f, 100.f, 0.1f), 0.f, pct));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::rrMode, 1 }, "RR Mode", StringArray { "CYCLE", "RANDOM", "NOREP" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::rrReset, 1 }, "RR Reset", StringArray { "OFF", "HOST", "TIMEOUT" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::artMode, 1 }, "Articulation Mode", StringArray { "OFF", "VEL", "MIDI", "DAW" }, 0));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { pid::artSlot, 1 }, "Articulation Slot", 1, 4, 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { pid::choke, 1 }, "Choke", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::chokeFade, 1 }, "Choke Fade", freqRange (1.f, 200.f, 20.f), 8.f, ms));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { pid::midiOut, 1 }, "MIDI Out", false));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::midiOutMode, 1 }, "MIDI Out Mode", StringArray { "SINGLE NOTE", "BY ARTICULATION" }, 0));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { pid::midiOutCh, 1 }, "MIDI Out Channel", 1, 16, 10));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { pid::midiOutNote, 1 }, "MIDI Out Note", 0, 127, 38));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::midiOutLen, 1 }, "MIDI Out Length", NormalisableRange<float> (1.f, 200.f, 1.f), 50.f, ms));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::midiOutVel, 1 }, "MIDI Out Velocity", StringArray { "INPUT DYNAMICS", "AFTER LEVELING" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { pid::useCapSettings, 1 }, "Use Capture Settings", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { pid::samplePlay, 1 }, "Sample Playback", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { pid::capture, 1 }, "MIDI Capture", false));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { pid::capNote, 1 }, "Capture Note", 0, 127, 38));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { pid::capCh, 1 }, "Capture Channel", 1, 16, 10));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::capVel, 1 }, "Capture Velocity", StringArray { "INPUT DYNAMICS", "AFTER LEVELING" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::capLen, 1 }, "Capture Length", NormalisableRange<float> (1.f, 200.f, 1.f), 50.f, ms));

    const int defNotes[] = { 38, 40, 37, 39 };
    for (int s = 0; s < kNumSlots; ++s)
    {
        const auto n = " " + String (s + 1);
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::slot ("gain", s), 1 }, "Slot Gain" + n, NormalisableRange<float> (-48.f, 12.f, 0.1f), 0.f, db));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::slot ("pan", s), 1 }, "Slot Pan" + n, NormalisableRange<float> (-1.f, 1.f, 0.01f), 0.f, bip));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::slot ("pitch", s), 1 }, "Slot Pitch" + n, NormalisableRange<float> (-6.f, 6.f, 0.01f), 0.f, fmt (2, "st")));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::slot ("curve", s), 1 }, "Slot Vel Curve" + n, NormalisableRange<float> (-1.f, 1.f, 0.01f), 0.f, bip));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { pid::slot ("mute", s), 1 }, "Slot Mute" + n, false));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { pid::slot ("solo", s), 1 }, "Slot Solo" + n, false));
        l.add (std::make_unique<AudioParameterInt> (ParameterID { pid::slot ("note", s), 1 }, "Slot Note" + n, 0, 127, defNotes[s]));
    }
    return l;
}

//==============================================================================
HitScribeProcessor::HitScribeProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Main",   juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Out 1",  juce::AudioChannelSet::stereo(), false)
                        .withOutput ("Out 2",  juce::AudioChannelSet::stereo(), false)
                        .withOutput ("Out 3",  juce::AudioChannelSet::stereo(), false)
                        .withOutput ("Out 4",  juce::AudioChannelSet::stereo(), false)
                        .withOutput ("Out 5",  juce::AudioChannelSet::stereo(), false)
                        .withOutput ("Out 6",  juce::AudioChannelSet::stereo(), false)
                        .withOutput ("Out 7",  juce::AudioChannelSet::stereo(), false)
                        .withOutput ("Out 8",  juce::AudioChannelSet::stereo(), false)
                        .withOutput ("Out 9",  juce::AudioChannelSet::stereo(), false)
                        .withOutput ("Out 10", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "HITSCRIBE", createLayout())
{
    auto P = [this] (const juce::String& id) { return apvts.getRawParameterValue (id); };
    pInput = P (pid::input); pThreshold = P (pid::threshold); pDepth = P (pid::depth); pHold = P (pid::hold);
    pHpf = P (pid::hpf); pLpf = P (pid::lpf); pMode = P (pid::mode); pFocus = P (pid::focus); pFocusAmt = P (pid::focusAmt);
    pLink = P (pid::link); pLinkAmt = P (pid::linkAmt); pMix = P (pid::mix); pOutput = P (pid::output); pPhase = P (pid::phase);
    pLeveling = P (pid::leveling); pRRMode = P (pid::rrMode); pRRReset = P (pid::rrReset); pArtMode = P (pid::artMode);
    pArtSlot = P (pid::artSlot); pChoke = P (pid::choke); pChokeFade = P (pid::chokeFade); pMidiOut = P (pid::midiOut);
    pMidiOutMode = P (pid::midiOutMode); pMidiOutCh = P (pid::midiOutCh); pMidiOutNote = P (pid::midiOutNote);
    pMidiOutLen = P (pid::midiOutLen); pMidiOutVel = P (pid::midiOutVel); pUseCap = P (pid::useCapSettings);
    pSamplePlay = P (pid::samplePlay); pCapture = P (pid::capture); pCapNote = P (pid::capNote); pCapCh = P (pid::capCh);
    pCapVel = P (pid::capVel); pCapLen = P (pid::capLen);
    for (int s = 0; s < kNumSlots; ++s)
    {
        pSlotGain[s] = P (pid::slot ("gain", s)); pSlotPan[s] = P (pid::slot ("pan", s)); pSlotPitch[s] = P (pid::slot ("pitch", s));
        pSlotCurve[s] = P (pid::slot ("curve", s)); pSlotMute[s] = P (pid::slot ("mute", s)); pSlotSolo[s] = P (pid::slot ("solo", s));
        pSlotNote[s] = P (pid::slot ("note", s));
    }

    const int defKeys[] = { 36, 37, 38, 39 };
    for (int s = 0; s < kNumSlots; ++s)
    {
        layerLo[s] = 0; layerHi[s] = kMaxVel - 1;
        artVelLo[s] = s * 32; artVelHi[s] = std::min (127, s * 32 + 31);
        artKeyNotes[s] = defKeys[s];
        for (int v = 0; v < kMaxVel; ++v)
        {
            layerEnabled[s][v] = true;
            for (int r = 0; r < kMaxRR; ++r) cellEnabled[s][v][r] = true;
        }
        for (int t = 0; t < kNumSlots; ++t) chokeMatrix[s][t] = false;
        slots[s] = std::make_shared<SlotData>();
    }
    artVelLo[0] = 1;

    captureBuf.resize (kMaxCapture);
    for (auto* p : getParameters())
        if (auto* wp = dynamic_cast<juce::AudioProcessorParameterWithID*> (p))
            apvts.addParameterListener (wp->paramID, this);
    linkId = LinkBus::get().registerInstance();
    startTimer (250);
}

HitScribeProcessor::~HitScribeProcessor()
{
    stopTimer();
    loaderPool.removeAllJobs (true, 10000);
    LinkBus::get().unregisterInstance (linkId);
}

bool HitScribeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != out) return false;
    for (int i = 1; i < layouts.outputBuses.size(); ++i)
    {
        const auto& b = layouts.outputBuses.getReference (i);
        if (! b.isDisabled() && b != juce::AudioChannelSet::stereo()) return false;
    }
    return true;
}

bool HitScribeProcessor::isAuxOutActive (int index) const
{
    auto* bus = getBus (false, index + 1);
    return bus != nullptr && bus->isEnabled() && bus->getNumberOfChannels() > 0;
}

//==============================================================================
void HitScribeProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    currentSampleRate = sr;
    maxBlock = std::max (32, samplesPerBlock);
    const int cap = std::max (maxBlock, 8192);

    detector.prepare (sr);
    fingerprinter.prepare (sr);
    fpScratch.assign ((size_t) fingerprinter.getSize(), 0.0f);

    for (int s = 0; s < kNumSlots; ++s)
        for (int m = 0; m < kMaxMics; ++m)
        {
            micBus[s][m].setSize (2, cap, false, true, false);
            micBus[s][m].clear();
            for (int i = 0; i < kNumInserts; ++i) insertProcs[s][m][i].prepare (sr);
        }
    wetBus.setSize (2, cap);
    keyboardCollector.reset (sr);
    midiOutScratch.ensureSize (4096);

    scopeChunkSize = std::max<juce::int64> (16, (juce::int64) (sr / 300.0));
    lastModeForLatency = -1;
    updateLatency();

    for (auto& c : cands) c.active = false;
    for (auto& p : pending) p.active = false;
    for (auto& v : voices) { v.active = false; v.data.reset(); }
}

void HitScribeProcessor::updateLatency()
{
    const int mode = (int) pMode->load();
    if (mode == lastModeForLatency) return;
    lastModeForLatency = mode;

    if (mode == (int) Mode::Live)
    {
        velWindow = std::max (8, (int) std::lround (0.0042 * sr));
        analysisLen = velWindow;
        decisionDelay = velWindow;
    }
    else
    {
        velWindow = (int) std::lround (0.010 * sr);
        analysisLen = fingerprinter.getSize() - 64;
        decisionDelay = std::max (velWindow, analysisLen) + maxBlock;
    }
    latency = decisionDelay;
    currentLatency = latency;

    const int histNeeded = latency + 2 * std::max (maxBlock, 8192) + fingerprinter.getSize() + 256;
    int histSize = 1;
    while (histSize < histNeeded) histSize <<= 1;
    history.assign ((size_t) histSize, 0.0f);
    historyMask = histSize - 1;

    dryDelay.setSize (2, latency + std::max (maxBlock, 8192) + 1);
    dryDelay.clear();
    dryWrite = 0;

    for (auto& c : cands) c.active = false;
    for (auto& p : pending) p.active = false;
    setLatencySamples (latency);
}

//==============================================================================
void HitScribeProcessor::pushScope (float v)
{
    scopeAccum = std::max (scopeAccum, v);
    if (++scopeAccumCount >= scopeChunkSize.load())
    {
        int s1, n1, s2, n2;
        scopeFifo.prepareToWrite (1, s1, n1, s2, n2);
        if (n1 > 0) scopeData[s1] = scopeAccum;
        scopeFifo.finishedWrite (n1 + n2);
        scopeAccum = 0; scopeAccumCount = 0;
    }
}

void HitScribeProcessor::pushMarker (juce::int64 pos, int vel, int status)
{
    int s1, n1, s2, n2;
    markerFifo.prepareToWrite (1, s1, n1, s2, n2);
    if (n1 > 0) markerData[s1] = { pos, vel, status };
    markerFifo.finishedWrite (n1 + n2);
}

int HitScribeProcessor::slotOutNote (int s) const { return (int) pSlotNote[s]->load(); }

int HitScribeProcessor::getArticulationSlot() const { return currentArt.load(); }

void HitScribeProcessor::setArtFromValue (float v)
{
    if (artInvert.load()) v = 1.0f - v;
    v = juce::jlimit (0.0f, 1.0f, v);
    const int cur = currentArt.load();
    const int zone = std::min (kNumSlots - 1, (int) (v * kNumSlots));
    if (zone == cur) return;
    const float h = artHysteresis.load();
    const float lo = (float) cur / kNumSlots - h, hi = (float) (cur + 1) / kNumSlots + h;
    if (v < lo || v > hi || artLastValue < 0.0f) currentArt = zone;
    artLastValue = v;
}

void HitScribeProcessor::handleMidiInput (const juce::MidiBuffer& in)
{
    auto handle = [this] (const juce::MidiMessage& m)
    {
        const int chFilter = artMidiChannel.load();
        if (chFilter > 0 && m.getChannel() != chFilter) return;

        if (artLearnCC.load() && m.isController())
        {
            artMidiCC = m.getControllerNumber();
            artMidiSource = (int) ArtMidiSource::CustomCC;
            artLearnCC = false;
            return;
        }
        const int learnKey = artLearnKey.load();
        if (learnKey >= 0 && m.isNoteOn())
        {
            artKeyNotes[learnKey] = m.getNoteNumber();
            artLearnKey = -1;
            return;
        }
        if ((ArtMode) (int) pArtMode->load() != ArtMode::Midi) return;

        switch ((ArtMidiSource) artMidiSource.load())
        {
            case ArtMidiSource::Sustain:
                if (m.isControllerOfType (64)) setArtFromValue (m.getControllerValue() / 127.0f); break;
            case ArtMidiSource::ModWheel:
                if (m.isControllerOfType (1)) setArtFromValue (m.getControllerValue() / 127.0f); break;
            case ArtMidiSource::CustomCC:
                if (m.isControllerOfType (artMidiCC.load())) setArtFromValue (m.getControllerValue() / 127.0f); break;
            case ArtMidiSource::PitchBend:
                if (m.isPitchWheel()) setArtFromValue (m.getPitchWheelValue() / 16383.0f); break;
            case ArtMidiSource::Pressure:
                if (m.isChannelPressure()) setArtFromValue (m.getChannelPressureValue() / 127.0f);
                else if (m.isAftertouch()) setArtFromValue (m.getAfterTouchValue() / 127.0f);
                break;
            case ArtMidiSource::NoteVelocity:
                if (m.isNoteOn()) setArtFromValue (m.getVelocity() / 127.0f); break;
            case ArtMidiSource::KeyboardNotes:
                for (int k = 0; k < kNumSlots; ++k)
                {
                    if (m.getNoteNumber() != artKeyNotes[k].load()) continue;
                    if (m.isNoteOn()) currentArt = k;
                    else if (m.isNoteOff() && ! artLatch.load() && currentArt.load() == k) currentArt = artInitial.load();
                }
                break;
        }
    };

    for (const auto meta : in) handle (meta.getMessage());

    juce::MidiBuffer kb;
    keyboardCollector.removeNextBlockOfMessages (kb, 1);
    for (const auto meta : kb) handle (meta.getMessage());
}

//==============================================================================
void HitScribeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = std::min (buffer.getNumSamples(), wetBus.getNumSamples());
    auto mainIn = getBusBuffer (buffer, true, 0);
    auto mainOut = getBusBuffer (buffer, false, 0);
    const int numMain = mainOut.getNumChannels();
    if (n <= 0 || numMain == 0) { midi.clear(); return; }

    for (int o = 0; o < kNumAuxOuts; ++o)
        if (isAuxOutActive (o)) getBusBuffer (buffer, false, o + 1).clear();

    updateLatency();
    const auto mode = (Mode) (int) pMode->load();
    const bool studio = mode == Mode::Studio;

    // ---- host transport ----
    bool playing = false, hasTl = false, hasPpq = false;
    juce::int64 tl = 0; double ppq = 0, bpm = 120; int tsN = 4, tsD = 4;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            playing = pos->getIsPlaying();
            if (auto t = pos->getTimeInSamples()) { tl = *t; hasTl = true; }
            if (auto p = pos->getPpqPosition())   { ppq = *p; hasPpq = true; }
            if (auto b = pos->getBpm())           bpm = *b;
            if (auto ts = pos->getTimeSignature()) { tsN = ts->numerator; tsD = ts->denominator; }
        }
    if (playing && ! wasPlaying)
    {
        if ((RRReset) (int) pRRReset->load() == RRReset::Host)
            for (int s = 0; s < kNumSlots; ++s) for (int v = 0; v < kMaxVel; ++v) { rrCounter[s][v] = 0; rrLast[s][v] = -1; }
        if ((ArtMode) (int) pArtMode->load() == ArtMode::Midi) currentArt = artInitial.load();
    }
    wasPlaying = playing;

    handleMidiInput (midi);
    midi.clear();

    if (captureClearRequest.exchange (false)) captureCount = 0;

    // ---- detection ----
    detector.setFilters (pHpf->load(), pLpf->load());
    detector.setDetection (pThreshold->load(), pDepth->load(), pHold->load());
    detectorThresholdDb = detector.getThresholdDb();
    const float inGain = dbToGain (pInput->load());

    const float* inL = mainIn.getNumChannels() > 0 ? mainIn.getReadPointer (0) : nullptr;
    const float* inR = mainIn.getNumChannels() > 1 ? mainIn.getReadPointer (1) : inL;
    float inPk = 0.0f;
    int measuring = 0;
    for (auto& c : cands) if (c.active && ! c.published) ++measuring;

    for (int i = 0; i < n; ++i)
    {
        const float x = inL != nullptr ? 0.5f * (inL[i] + inR[i]) * inGain : 0.0f;
        const juce::int64 abs = inCounter + i;
        history[(size_t) (abs & historyMask)] = x;
        inPk = std::max (inPk, std::abs (x));

        bool onset = false;
        const float y = detector.process (x, onset);
        const float ay = std::abs (y);

        if (onset)
        {
            for (auto& c : cands)
            {
                if (c.active) continue;
                c = Candidate();
                c.active = true;
                c.absIn = abs;
                c.hasTimeline = hasTl && playing;
                c.timeline = tl + i;
                c.hasPpq = hasPpq && playing;
                c.ppq = ppq + (double) i / sr * bpm / 60.0;
                c.seconds = hasTl && playing ? (double) (tl + i) / sr : (double) abs / sr;
                c.bpm = bpm; c.tsNum = tsN; c.tsDen = tsD;
                ++measuring;
                break;
            }
        }
        if (measuring > 0)
            for (auto& c : cands)
                if (c.active && ! c.published && abs < c.absIn + velWindow)
                    c.peak = std::max (c.peak, ay);

        pushScope (ay);
    }

    const juce::int64 blockStart = inCounter;
    const juce::int64 blockEnd = inCounter + n;
    inPeak = std::max (inPeak.load() * 0.9f, inPk);

    // publish finished peak measurements to LINK
    const bool linkOn = studio && pLink->load() > 0.5f;
    for (auto& c : cands)
    {
        if (! c.active || c.published || c.absIn + velWindow > blockEnd) continue;
        c.published = true;
        const float pk = gainToDb (c.peak);
        refPeakDb = std::max (refPeakDb, pk);      // loudest recent hit on this track = reference
        c.relDb = pk - refPeakDb;
        if (linkOn && c.hasTimeline) LinkBus::get().publish (linkId, c.timeline, c.relDb);
    }
    LinkBus::get().setProgress (linkId, tl + n, linkOn && playing && hasTl);
    if (! studio) linkStatus = pLink->load() > 0.5f ? 4 : 0;
    else if (! linkOn) linkStatus = 0;
    else if (linkPeerMask.load() == 0) linkStatus = 3;
    else linkStatus = playing ? 1 : 2;

    // decay the dynamic range top slowly (1 dB every 5 s) and the LINK reference (1 dB every 10 s)
    topDb -= (float) n / (float) sr * 0.2f;
    refPeakDb -= (float) n / (float) sr * 0.1f;

    decideCandidates (blockEnd, n);

    // RR timeout reset
    if ((RRReset) (int) pRRReset->load() == RRReset::Timeout && lastHitAbs >= 0 && blockStart - lastHitAbs > (juce::int64) (2.0 * sr))
    {
        for (int s = 0; s < kNumSlots; ++s) for (int v = 0; v < kMaxVel; ++v) { rrCounter[s][v] = 0; rrLast[s][v] = -1; }
        lastHitAbs = -1;
    }

    // ---- fire triggers due in this block (output time) ----
    const bool midiOutOn = pMidiOut->load() > 0.5f;
    const bool useCap = pUseCap->load() > 0.5f;
    const int outCh  = (int) (useCap ? pCapCh->load() : pMidiOutCh->load());
    const int outVelSrc = (int) (useCap ? pCapVel->load() : pMidiOutVel->load());
    const float outLenMs = useCap ? pCapLen->load() : pMidiOutLen->load();
    const int singleNote = (int) (useCap ? pCapNote->load() : pMidiOutNote->load());
    const bool byArt = (int) pMidiOutMode->load() == 1;
    const bool samplePlay = pSamplePlay->load() > 0.5f;
    const auto artMode = (ArtMode) (int) pArtMode->load();

    if (artMode == ArtMode::Daw) currentArt = juce::jlimit (0, kNumSlots - 1, (int) pArtSlot->load() - 1);

    bool anySolo = false;
    for (int s = 0; s < kNumSlots; ++s) anySolo = anySolo || pSlotSolo[s]->load() > 0.5f;
    auto slotAudible = [&] (int s)
    {
        const bool mute = pSlotMute[s]->load() > 0.5f;
        return anySolo ? (pSlotSolo[s]->load() > 0.5f && ! mute) : ! mute;
    };

    for (auto& p : pending)
    {
        if (! p.active || p.outAbs >= blockEnd) continue;
        p.active = false;
        const int offset = (int) juce::jlimit<juce::int64> (0, n - 1, p.outAbs - blockStart);

        // choose slots
        int sel[kNumSlots]; float selVel[kNumSlots]; int numSel = 0;
        const float v01 = p.velLev / 127.0f;
        switch (artMode)
        {
            case ArtMode::Off:
                for (int s = 0; s < kNumSlots; ++s) { sel[numSel] = s; selVel[numSel++] = v01; }
                break;
            case ArtMode::Velocity:
                for (int s = 0; s < kNumSlots; ++s)
                {
                    const int lo = artVelLo[s].load(), hi = artVelHi[s].load();
                    if (p.velLev < lo || p.velLev > hi) continue;
                    sel[numSel] = s;
                    selVel[numSel++] = artMapFull.load() ? (hi > lo ? (float) (p.velLev - lo) / (float) (hi - lo) : 1.0f) : v01;
                }
                break;
            case ArtMode::Midi:
            case ArtMode::Daw:
                sel[0] = currentArt.load(); selVel[0] = v01; numSel = 1;
                break;
        }

        if (samplePlay)
            for (int k = 0; k < numSel; ++k)
                if (slotAudible (sel[k])) triggerSlot (sel[k], selVel[k], offset);

        if (midiOutOn)
        {
            const int vel = juce::jlimit (1, 127, outVelSrc == 0 ? p.velRaw : p.velLev);
            auto sendNote = [&] (int note, int velocity)
            {
                midi.addEvent (juce::MidiMessage::noteOn (outCh, note, (juce::uint8) velocity), offset);
                for (auto& no : noteOffs)
                    if (! no.active) { no = { true, p.outAbs + std::max<juce::int64> (1, (juce::int64) (outLenMs * 0.001 * sr)), outCh, note }; break; }
            };
            if (byArt && artMode != ArtMode::Off)
            {
                for (int k = 0; k < numSel; ++k)
                    sendNote (slotOutNote (sel[k]), artMode == ArtMode::Velocity && artMapFull.load()
                                                        ? juce::jlimit (1, 127, (int) std::lround (selVel[k] * 126.0f) + 1) : vel);
            }
            else
            {
                sendNote (singleNote, vel);
            }
            midiSentCounter.fetch_add (1);
        }
    }

    // audition request from the UI
    if (audition.pending.exchange (false))
    {
        std::shared_ptr<const SlotData> data;
        { const juce::SpinLock::ScopedTryLockType tl2 (slotLock); if (tl2.isLocked()) data = slots[audition.slot]; }
        if (data != nullptr)
        {
            const auto& cell = data->cells[audition.vel][audition.rr];
            if (cell.hasAudio)
                for (auto& v : voices)
                    if (! v.active)
                    {
                        v = Voice();
                        v.active = true; v.slot = audition.slot; v.data = data; v.cell = &cell;
                        v.inc = cell.sampleRate / sr * std::pow (2.0, pSlotPitch[audition.slot]->load() / 12.0);
                        v.order = ++voiceOrder;
                        break;
                    }
        }
    }

    // ---- MIDI out: test note, note-offs, panic ----
    if (testNoteRequest.exchange (false))
    {
        midi.addEvent (juce::MidiMessage::noteOn (outCh, singleNote, (juce::uint8) 100), 0);
        for (auto& no : noteOffs)
            if (! no.active) { no = { true, blockStart + (juce::int64) (outLenMs * 0.001 * sr), outCh, singleNote }; break; }
        midiSentCounter.fetch_add (1);
    }
    for (auto& no : noteOffs)
        if (no.active && no.outAbs < blockEnd)
        {
            midi.addEvent (juce::MidiMessage::noteOff (no.ch, no.note), (int) juce::jlimit<juce::int64> (0, n - 1, no.outAbs - blockStart));
            no.active = false;
        }
    if (panicRequest.exchange (false))
    {
        for (auto& no : noteOffs) no.active = false;
        for (int ch = 1; ch <= 16; ++ch)
        {
            midi.addEvent (juce::MidiMessage::allNotesOff (ch), n - 1);
            midi.addEvent (juce::MidiMessage::allSoundOff (ch), n - 1);
        }
    }

    // ---- render samples ----
    renderVoices (n);

    // ---- dry path (delayed by latency) ----
    const float mix = pMix->load() * 0.01f;
    const float dryG = std::min (1.0f, 2.0f * (1.0f - mix)) * inGain;
    const float wetG = std::min (1.0f, 2.0f * mix) * (pPhase->load() > 0.5f ? -1.0f : 1.0f);
    const float outGain = dbToGain (pOutput->load());

    mixStrips (wetBus, buffer, n, outGain);

    const int dlen = dryDelay.getNumSamples();
    float outPk = 0.0f;
    for (int ch = 0; ch < numMain; ++ch)
    {
        const float* src = mainIn.getNumChannels() > ch ? mainIn.getReadPointer (ch) : (mainIn.getNumChannels() > 0 ? mainIn.getReadPointer (0) : nullptr);
        float* out = mainOut.getWritePointer (ch);
        float* dl = dryDelay.getWritePointer (std::min (ch, 1));
        int w = dryWrite;
        for (int i = 0; i < n; ++i)
        {
            const float in = src != nullptr ? src[i] : 0.0f;
            dl[w] = in;
            int r = w - latency; if (r < 0) r += dlen;
            const float dry = dl[r];
            float wet;
            if (numMain == 1) wet = 0.5f * (wetBus.getSample (0, i) + wetBus.getSample (1, i));
            else wet = wetBus.getSample (std::min (ch, 1), i);
            out[i] = (dry * dryG + wet * wetG) * outGain;
            outPk = std::max (outPk, std::abs (out[i]));
            if (++w >= dlen) w = 0;
        }
        if (ch == numMain - 1) dryWrite = w;
    }
    outPeak = std::max (outPeak.load() * 0.9f, outPk);

    inCounter += n;
    inputCounterForUi = inCounter;
}

//==============================================================================
void HitScribeProcessor::decideCandidates (juce::int64 blockEnd, int)
{
    const bool studio = (Mode) (int) pMode->load() == Mode::Studio;
    const bool focusOn = studio && pFocus->load() > 0.5f;
    const bool learning = studio && focusLearning.load();
    const bool linkOn = studio && pLink->load() > 0.5f;
    const float tol = Fingerprinter::toleranceFor (pFocusAmt->load());
    const auto peerMask = linkPeerMask.load();

    // process in time order
    for (;;)
    {
        int best = -1;
        for (int k = 0; k < kMaxCand; ++k)
            if (cands[k].active && cands[k].published && cands[k].absIn + decisionDelay <= blockEnd
                && (best < 0 || cands[k].absIn < cands[best].absIn))
                best = k;
        if (best < 0) break;
        auto& c = cands[best];
        int status = 0;

        if (studio && (focusOn || learning))
        {
            const juce::int64 start = c.absIn - 64;
            const int fsz = fingerprinter.getSize();
            for (int i = 0; i < fsz; ++i) fpScratch[(size_t) i] = history[(size_t) ((start + i) & historyMask)];
            Fingerprint fp;
            fingerprinter.compute (fpScratch.data(), fp);
            for (int b = 0; b < kNumBands; ++b) lastFingerprint[(size_t) b] = fp[(size_t) b];

            if (learning)
            {
                learner.add (fp);
                const auto avg = learner.average();
                for (int b = 0; b < kNumBands; ++b) focusProfile[(size_t) b] = avg[(size_t) b];
                focusHasProfile = true;
                focusLearnCount = learner.count;
                lastMatch = 100.0f;
            }
            else if (focusHasProfile.load())
            {
                Fingerprint prof;
                for (int b = 0; b < kNumBands; ++b) prof[(size_t) b] = focusProfile[(size_t) b].load();
                const float d = Fingerprinter::distance (fp, prof);
                lastMatch = Fingerprinter::matchPercent (d);
                if (d > tol) status = 1;
            }
            else if (focusAuto.load())
            {
                // AUTO: learn from the first strong, repeated hits, then lock the profile.
                if (c.relDb > -6.0f || hitsSeen < 2) autoLearner.add (fp);
                focusLearnCount = autoLearner.count;
                if (autoLearner.count >= 8)
                {
                    const auto avg = autoLearner.average();
                    for (int b = 0; b < kNumBands; ++b) focusProfile[(size_t) b] = avg[(size_t) b];
                    focusHasProfile = true;
                    autoLearner.reset();
                }
            }
        }

        if (status == 0 && linkOn && c.hasTimeline && peerMask != 0)
        {
            const auto verdict = LinkBus::get().check (linkId, peerMask, c.timeline, c.relDb, pLinkAmt->load(),
                                                       (juce::int64) (0.002 * sr), c.timeline + velWindow);
            if (verdict == LinkBus::Verdict::Bleed) status = 2;
            else if (verdict == LinkBus::Verdict::Waiting) linkStatus = 2;
        }

        if (status == 0) acceptHit (best);
        else pushMarker (c.absIn, 0, status);
        c.active = false;
    }
}

void HitScribeProcessor::acceptHit (int k)
{
    auto& c = cands[k];
    const float peakDb = gainToDb (c.peak);
    const float floorDb = detector.getThresholdDb();

    if (hitsSeen == 0) topDb = std::max (peakDb, floorDb + 24.0f);
    topDb = std::max (topDb, peakDb);
    const float top = std::max (topDb, floorDb + 12.0f);
    const float norm = juce::jlimit (0.0f, 1.0f, (peakDb - floorDb) / (top - floorDb));
    const int velRaw = juce::jlimit (1, 127, 1 + (int) std::lround (norm * 126.0f));

    typicalPeakDb = hitsSeen == 0 ? peakDb : 0.9f * typicalPeakDb + 0.1f * peakDb;
    typicalVel    = hitsSeen == 0 ? (float) velRaw : 0.9f * typicalVel + 0.1f * (float) velRaw;
    ++hitsSeen;

    const float lev = pLeveling->load() * 0.01f;
    const int velLev = juce::jlimit (1, 127, (int) std::lround (typicalVel + ((float) velRaw - typicalVel) * (1.0f - lev)));
    lastVelocity = velRaw;
    lastHitAbs = c.absIn;

    for (auto& p : pending)
        if (! p.active) { p = { true, c.absIn + latency, velRaw, velLev }; break; }

    pushMarker (c.absIn, velRaw, 0);

    // MIDI capture
    if (pCapture->load() > 0.5f)
    {
        const int vel = (int) pCapVel->load() == 0 ? velRaw : velLev;
        const auto artMode = (ArtMode) (int) pArtMode->load();
        auto add = [&] (int note, int velocity)
        {
            const int idx = captureCount.load();
            if (idx >= kMaxCapture) return;
            auto& h = captureBuf[(size_t) idx];
            h.seconds = c.seconds; h.ppq = c.ppq; h.hasPpq = c.hasPpq; h.bpm = c.bpm;
            h.tsNum = c.tsNum; h.tsDen = c.tsDen; h.note = note; h.velocity = velocity;
            captureCount.store (idx + 1, std::memory_order_release);
        };
        if (artMode == ArtMode::Off)
            add ((int) pCapNote->load(), vel);
        else if (artMode == ArtMode::Velocity)
        {
            for (int s = 0; s < kNumSlots; ++s)
                if (velLev >= artVelLo[s].load() && velLev <= artVelHi[s].load()) add (slotOutNote (s), vel);
        }
        else
            add (slotOutNote (artMode == ArtMode::Daw ? juce::jlimit (0, 3, (int) pArtSlot->load() - 1) : currentArt.load()), vel);
    }
}

void HitScribeProcessor::triggerSlot (int s, float vel01, int offset)
{
    std::shared_ptr<const SlotData> data;
    {
        const juce::SpinLock::ScopedTryLockType tl (slotLock);
        if (! tl.isLocked()) return;
        data = slots[s];
    }
    if (data == nullptr || data->numMics == 0) return;

    // CHOKE: the new hit on slot s fades tails of earlier hits on chosen slots
    if (pChoke->load() > 0.5f)
    {
        const float fadeStep = 1.0f / std::max (1.0f, pChokeFade->load() * 0.001f * (float) sr);
        for (auto& v : voices)
            if (v.active && chokeMatrix[s][v.slot].load() && v.startDelay <= offset)
            {
                v.chokeAt = offset;
                v.fadeStep = fadeStep;
            }
    }

    // pick velocity layer
    const float v = applyVelocityCurve (vel01, pSlotCurve[s]->load());
    int layers[kMaxVel]; int nl = 0;
    const int lo = juce::jlimit (0, kMaxVel - 1, layerLo[s].load()), hi = juce::jlimit (lo, kMaxVel - 1, layerHi[s].load());
    for (int c = lo; c <= hi; ++c)
    {
        if (! layerEnabled[s][c].load()) continue;
        bool any = false;
        for (int r = 0; r < kMaxRR && ! any; ++r) any = data->cells[c][r].hasAudio && cellEnabled[s][c][r].load();
        if (any) layers[nl++] = c;
    }
    if (nl == 0) return;
    const float scaled = v * (float) nl;
    const int idx = std::min (nl - 1, (int) scaled);
    const int layer = layers[idx];
    const float within = juce::jlimit (0.0f, 1.0f, scaled - (float) idx);
    const float rangeDb = 24.0f / (float) nl;
    const float gainDb = (within - 1.0f) * rangeDb;

    // pick round robin
    int rrs[kMaxRR]; int nr = 0;
    for (int r = 0; r < kMaxRR; ++r)
        if (data->cells[layer][r].hasAudio && cellEnabled[s][layer][r].load()) rrs[nr++] = r;
    if (nr == 0) return;
    int pick = 0;
    switch ((RRMode) (int) pRRMode->load())
    {
        case RRMode::Cycle:    pick = rrCounter[s][layer]++ % nr; break;
        case RRMode::Random:   pick = rng.nextInt (nr); break;
        case RRMode::NoRepeat:
            pick = rng.nextInt (nr);
            if (nr > 1 && rrs[pick] == rrLast[s][layer]) pick = (pick + 1 + rng.nextInt (nr - 1)) % nr;
            break;
    }
    rrLast[s][layer] = rrs[pick];
    const auto& cell = data->cells[layer][rrs[pick]];

    // allocate voice (steal oldest)
    Voice* target = nullptr;
    for (auto& vc : voices) if (! vc.active) { target = &vc; break; }
    if (target == nullptr)
    {
        target = &voices[0];
        for (auto& vc : voices) if (vc.order < target->order) target = &vc;
    }
    *target = Voice();
    target->active = true;
    target->slot = s;
    target->data = std::move (data);
    target->cell = &cell;
    target->inc = cell.sampleRate / sr * std::pow (2.0, pSlotPitch[s]->load() / 12.0);
    target->gain = dbToGain (gainDb);
    target->startDelay = offset;
    target->order = ++voiceOrder;
}

void HitScribeProcessor::renderVoices (int n)
{
    for (int s = 0; s < kNumSlots; ++s)
    {
        const bool had = slotHasActivity[s];
        slotHasActivity[s] = false;
        if (had) for (int m = 0; m < kMaxMics; ++m) micBus[s][m].clear (0, n);
    }

    for (auto& v : voices)
    {
        if (! v.active) continue;
        const auto* cell = v.cell;
        const int numMics = std::min ((int) cell->mics.size(), kMaxMics);
        if (! slotHasActivity[v.slot])
        {
            slotHasActivity[v.slot] = true;
            for (int m = 0; m < kMaxMics; ++m) micBus[v.slot][m].clear (0, n);
        }

        int maxLen = 0;
        for (int m = 0; m < numMics; ++m)
            if (cell->mics[(size_t) m] != nullptr) maxLen = std::max (maxLen, cell->mics[(size_t) m]->getNumSamples());

        bool alive = true;
        for (int i = v.startDelay; i < n && alive; ++i)
        {
            if (i == v.chokeAt) v.fading = true;
            const int ip = (int) v.pos;
            if (ip + 1 >= maxLen) { alive = false; break; }
            const float fr = (float) (v.pos - ip);
            const float g = v.gain * v.fade;
            for (int m = 0; m < numMics; ++m)
            {
                const auto* b = cell->mics[(size_t) m].get();
                if (b == nullptr || ip + 1 >= b->getNumSamples()) continue;
                const float* d0 = b->getReadPointer (0);
                const float l = (d0[ip] + fr * (d0[ip + 1] - d0[ip])) * g;
                float r = l;
                if (b->getNumChannels() > 1)
                {
                    const float* d1 = b->getReadPointer (1);
                    r = (d1[ip] + fr * (d1[ip + 1] - d1[ip])) * g;
                }
                micBus[v.slot][m].addSample (0, i, l);
                micBus[v.slot][m].addSample (1, i, r);
            }
            v.pos += v.inc;
            if (v.fading)
            {
                v.fade -= v.fadeStep;
                if (v.fade <= 0.0f) alive = false;
            }
        }
        v.startDelay = std::max (0, v.startDelay - n);
        if (v.chokeAt >= 0) v.chokeAt = -1;
        if (! alive) { v.active = false; v.data.reset(); v.cell = nullptr; }
    }
}

void HitScribeProcessor::mixStrips (juce::AudioBuffer<float>& wet, juce::AudioBuffer<float>& buffer, int n, float outGain)
{
    wet.clear (0, n);
    bool anySlotSolo = false;
    for (int s = 0; s < kNumSlots; ++s) anySlotSolo = anySlotSolo || pSlotSolo[s]->load() > 0.5f;
    const bool samplePlay = pSamplePlay->load() > 0.5f;

    for (int s = 0; s < kNumSlots; ++s)
    {
        if (! slotHasActivity[s]) continue;
        std::shared_ptr<const SlotData> data;
        {
            const juce::SpinLock::ScopedTryLockType tl (slotLock);
            if (tl.isLocked()) data = slots[s];
        }
        const int numMics = data != nullptr ? std::max (1, data->numMics) : 1;
        auto& ms = mixState[s];

        const bool mute = pSlotMute[s]->load() > 0.5f;
        const bool audible = samplePlay && (anySlotSolo ? (pSlotSolo[s]->load() > 0.5f && ! mute) : ! mute);
        const float slotGain = audible ? dbToGain (pSlotGain[s]->load()) * dbToGain (ms.masterDb.load()) : 0.0f;
        float sgl, sgr; balanceGains (pSlotPan[s]->load(), sgl, sgr);

        bool anyStripSolo = false;
        for (int m = 0; m < numMics; ++m) anyStripSolo = anyStripSolo || ms.strips[(size_t) m].solo.load();

        for (int m = 0; m < numMics; ++m)
        {
            auto& st = ms.strips[(size_t) m];
            auto& bus = micBus[s][m];
            float* l = bus.getWritePointer (0);
            float* r = bus.getWritePointer (1);

            if (! ms.bypassAll.load())
                for (int k = 0; k < kNumInserts; ++k)
                    insertProcs[s][m][k].process (l, r, n, st.inserts[(size_t) k]);

            const bool sm = st.mute.load();
            const bool stripAudible = anyStripSolo ? (st.solo.load() && ! sm) : ! sm;
            float g = stripAudible ? dbToGain (st.levelDb.load()) * slotGain : 0.0f;
            if (st.polarity.load()) g = -g;
            float pl, pr; balanceGains (st.pan.load(), pl, pr);
            const float targetL = g * pl * sgl, targetR = g * pr * sgr;

            const int outIdx = st.output.load();
            float* dstL; float* dstR; float extra = 1.0f;
            if (outIdx > 0 && outIdx <= kNumAuxOuts)
            {
                if (! isAuxOutActive (outIdx - 1)) { stripGainL[s][m] = targetL; stripGainR[s][m] = targetR; continue; }
                auto aux = getBusBuffer (buffer, false, outIdx);
                dstL = aux.getWritePointer (0);
                dstR = aux.getWritePointer (aux.getNumChannels() > 1 ? 1 : 0);
                extra = outGain;   // direct outs bypass MIX but follow OUTPUT
            }
            else
            {
                dstL = wet.getWritePointer (0);
                dstR = wet.getWritePointer (1);
            }

            const float gl0 = stripGainL[s][m], gr0 = stripGainR[s][m];
            const float dl = (targetL - gl0) / (float) n, dr = (targetR - gr0) / (float) n;
            for (int i = 0; i < n; ++i)
            {
                dstL[i] += l[i] * (gl0 + dl * (float) i) * extra;
                dstR[i] += r[i] * (gr0 + dr * (float) i) * extra;
            }
            stripGainL[s][m] = targetL; stripGainR[s][m] = targetR;
        }
    }
}

//==============================================================================
void HitScribeProcessor::loadSlot (int slot, const SlotSource& src)
{
    {
        std::lock_guard<std::mutex> g (sourceLock);
        sources[slot] = src;
    }
    ++loadsInFlight;
    const int gen = ++loadGeneration[slot];
    loaderPool.addJob ([this, slot, src, gen]
    {
        auto data = buildSlot (src);
        if (gen == loadGeneration[slot].load())
        {
            std::shared_ptr<const SlotData> old;
            {
                const juce::SpinLock::ScopedLockType sl (slotLock);
                old = std::move (slots[slot]);
                slots[slot] = data;
            }
            {
                std::lock_guard<std::mutex> g (graveyardLock);
                graveyard.push_back (std::move (old));
            }
            slotVersion.fetch_add (1);
        }
        --loadsInFlight;
    });
}

void HitScribeProcessor::clearSlot (int slot) { loadSlot (slot, SlotSource()); }

SlotSource HitScribeProcessor::getSlotSource (int slot) const
{
    std::lock_guard<std::mutex> g (sourceLock);
    return sources[slot];
}

std::shared_ptr<const SlotData> HitScribeProcessor::getSlotData (int slot) const
{
    const juce::SpinLock::ScopedLockType sl (slotLock);
    return slots[slot];
}

void HitScribeProcessor::auditionCell (int slot, int vel, int rr)
{
    audition.slot = slot; audition.vel = vel; audition.rr = rr;
    audition.pending = true;
}

void HitScribeProcessor::timerCallback()
{
    {
        std::lock_guard<std::mutex> g (graveyardLock);
        graveyard.erase (std::remove_if (graveyard.begin(), graveyard.end(),
                                         [] (const std::shared_ptr<const SlotData>& p) { return p == nullptr || p.use_count() <= 1; }),
                         graveyard.end());
    }

    // resolve LINK peer names to instance ids (instances can come and go)
    juce::uint64 mask = 0;
    for (auto& info : LinkBus::get().listInstances())
        if (info.id != linkId && linkPeerNames.contains (info.name))
            mask |= juce::uint64 (1) << info.id;
    linkPeerMask = mask;
}

void HitScribeProcessor::setInstanceName (const juce::String& name)
{
    LinkBus::get().setName (linkId, name);
    presetDirty = true;
}

juce::String HitScribeProcessor::getInstanceName() const { return LinkBus::get().getName (linkId); }

void HitScribeProcessor::setLinkPeers (const juce::StringArray& names)
{
    linkPeerNames = names;
    timerCallback();
}

void HitScribeProcessor::clearFocusProfile()
{
    focusHasProfile = false;
    focusLearning = false;
    learner.reset(); autoLearner.reset();
    focusLearnCount = 0;
    lastMatch = -1.0f;
}

void HitScribeProcessor::startFocusLearn()
{
    learner.reset();
    focusLearnCount = 0;
    focusLearning = true;
}

void HitScribeProcessor::stopFocusLearn() { focusLearning = false; }

std::vector<CapturedHit> HitScribeProcessor::getCapturedHits() const
{
    const int n = captureCount.load (std::memory_order_acquire);
    return std::vector<CapturedHit> (captureBuf.begin(), captureBuf.begin() + n);
}

MidiExportOptions HitScribeProcessor::getCaptureExportOptions() const
{
    MidiExportOptions o;
    o.channel = (int) pCapCh->load();
    o.noteLengthMs = pCapLen->load();
    o.fromSongStart = captureFromSongStart.load();
    return o;
}

void HitScribeProcessor::resetMixer (int slot)
{
    mixState[slot].masterDb = 0.0f;
    mixState[slot].bypassAll = false;
    for (auto& st : mixState[slot].strips) st.reset();
}

//==============================================================================
static juce::String bitsToString (const std::function<bool (int)>& get, int count)
{
    juce::String s;
    for (int i = 0; i < count; ++i) s << (get (i) ? '1' : '0');
    return s;
}

juce::ValueTree HitScribeProcessor::createFullState()
{
    auto state = apvts.copyState();
    if (auto old = state.getChildWithName ("EXTRA"); old.isValid()) state.removeChild (old, nullptr);

    juce::ValueTree ex ("EXTRA");
    ex.setProperty ("presetName", presetName, nullptr);
    ex.setProperty ("instanceName", getInstanceName(), nullptr);
    ex.setProperty ("linkPeers", linkPeerNames.joinIntoString ("\n"), nullptr);
    ex.setProperty ("capSongStart", captureFromSongStart.load(), nullptr);
    ex.setProperty ("focusAuto", focusAuto.load(), nullptr);
    ex.setProperty ("focusHas", focusHasProfile.load(), nullptr);
    {
        juce::StringArray f;
        for (auto& v : focusProfile) f.add (juce::String (v.load(), 3));
        ex.setProperty ("focusProfile", f.joinIntoString (","), nullptr);
    }
    ex.setProperty ("choke", bitsToString ([this] (int i) { return chokeMatrix[i / kNumSlots][i % kNumSlots].load(); }, kNumSlots * kNumSlots), nullptr);
    ex.setProperty ("artMapFull", artMapFull.load(), nullptr);
    ex.setProperty ("artSrc", artMidiSource.load(), nullptr);
    ex.setProperty ("artCC", artMidiCC.load(), nullptr);
    ex.setProperty ("artCh", artMidiChannel.load(), nullptr);
    ex.setProperty ("artInit", artInitial.load(), nullptr);
    ex.setProperty ("artLatch", artLatch.load(), nullptr);
    ex.setProperty ("artInvert", artInvert.load(), nullptr);
    ex.setProperty ("artHyst", artHysteresis.load(), nullptr);

    for (int s = 0; s < kNumSlots; ++s)
    {
        juce::ValueTree st ("SLOT");
        st.setProperty ("index", s, nullptr);
        st.appendChild (getSlotSource (s).toValueTree(), nullptr);
        st.setProperty ("layerLo", layerLo[s].load(), nullptr);
        st.setProperty ("layerHi", layerHi[s].load(), nullptr);
        st.setProperty ("artLo", artVelLo[s].load(), nullptr);
        st.setProperty ("artHi", artVelHi[s].load(), nullptr);
        st.setProperty ("key", artKeyNotes[s].load(), nullptr);
        st.setProperty ("layers", bitsToString ([this, s] (int i) { return layerEnabled[s][i].load(); }, kMaxVel), nullptr);
        st.setProperty ("cells", bitsToString ([this, s] (int i) { return cellEnabled[s][i / kMaxRR][i % kMaxRR].load(); }, kMaxVel * kMaxRR), nullptr);

        auto& ms = mixState[s];
        st.setProperty ("master", ms.masterDb.load(), nullptr);
        st.setProperty ("bypassAll", ms.bypassAll.load(), nullptr);
        for (int m = 0; m < kMaxMics; ++m)
        {
            auto& sp = ms.strips[(size_t) m];
            juce::ValueTree t ("STRIP");
            t.setProperty ("level", sp.levelDb.load(), nullptr);
            t.setProperty ("pan", sp.pan.load(), nullptr);
            t.setProperty ("pol", sp.polarity.load(), nullptr);
            t.setProperty ("mute", sp.mute.load(), nullptr);
            t.setProperty ("solo", sp.solo.load(), nullptr);
            t.setProperty ("out", sp.output.load(), nullptr);
            for (int k = 0; k < kNumInserts; ++k)
            {
                auto& ins = sp.inserts[(size_t) k];
                juce::ValueTree it ("INSERT");
                it.setProperty ("type", ins.type.load(), nullptr);
                it.setProperty ("bypass", ins.bypass.load(), nullptr);
                juce::StringArray ps;
                for (int i = 0; i < kMaxInsertParams; ++i) ps.add (juce::String (ins.get (i), 4));
                it.setProperty ("params", ps.joinIntoString (","), nullptr);
                t.appendChild (it, nullptr);
            }
            st.appendChild (t, nullptr);
        }
        ex.appendChild (st, nullptr);
    }
    state.appendChild (ex, nullptr);
    return state;
}

void HitScribeProcessor::restoreFullState (const juce::ValueTree& tree)
{
    if (! tree.hasType (apvts.state.getType())) return;
    auto copy = tree.createCopy();
    auto ex = copy.getChildWithName ("EXTRA");
    if (ex.isValid()) copy.removeChild (ex, nullptr);
    apvts.replaceState (copy);
    if (! ex.isValid()) return;

    presetName = ex.getProperty ("presetName", "Default").toString();
    if (ex.hasProperty ("instanceName")) LinkBus::get().setName (linkId, ex.getProperty ("instanceName").toString());
    linkPeerNames = juce::StringArray::fromLines (ex.getProperty ("linkPeers").toString());
    linkPeerNames.removeEmptyStrings();
    captureFromSongStart = (bool) ex.getProperty ("capSongStart", false);
    focusAuto = (bool) ex.getProperty ("focusAuto", true);
    {
        auto parts = juce::StringArray::fromTokens (ex.getProperty ("focusProfile").toString(), ",", "");
        for (int b = 0; b < kNumBands && b < parts.size(); ++b) focusProfile[(size_t) b] = parts[b].getFloatValue();
        focusHasProfile = (bool) ex.getProperty ("focusHas", false) && parts.size() >= kNumBands;
    }
    {
        const auto bits = ex.getProperty ("choke").toString();
        for (int i = 0; i < kNumSlots * kNumSlots; ++i) chokeMatrix[i / kNumSlots][i % kNumSlots] = bits[i] == '1';
    }
    artMapFull = (bool) ex.getProperty ("artMapFull", true);
    artMidiSource = (int) ex.getProperty ("artSrc", (int) ArtMidiSource::KeyboardNotes);
    artMidiCC = (int) ex.getProperty ("artCC", 1);
    artMidiChannel = (int) ex.getProperty ("artCh", 0);
    artInitial = (int) ex.getProperty ("artInit", 0);
    artLatch = (bool) ex.getProperty ("artLatch", true);
    artInvert = (bool) ex.getProperty ("artInvert", false);
    artHysteresis = (float) ex.getProperty ("artHyst", 0.05f);
    currentArt = artInitial.load();

    for (auto st : ex)
    {
        if (! st.hasType ("SLOT")) continue;
        const int s = (int) st.getProperty ("index", -1);
        if (s < 0 || s >= kNumSlots) continue;
        layerLo[s] = (int) st.getProperty ("layerLo", 0);
        layerHi[s] = (int) st.getProperty ("layerHi", kMaxVel - 1);
        artVelLo[s] = (int) st.getProperty ("artLo", s * 32);
        artVelHi[s] = (int) st.getProperty ("artHi", s * 32 + 31);
        artKeyNotes[s] = (int) st.getProperty ("key", 36 + s);
        const auto layers = st.getProperty ("layers").toString();
        for (int i = 0; i < kMaxVel; ++i) layerEnabled[s][i] = layers.length() <= i || layers[i] == '1';
        const auto cells = st.getProperty ("cells").toString();
        for (int i = 0; i < kMaxVel * kMaxRR; ++i) cellEnabled[s][i / kMaxRR][i % kMaxRR] = cells.length() <= i || cells[i] == '1';

        auto& ms = mixState[s];
        ms.masterDb = (float) st.getProperty ("master", 0.0f);
        ms.bypassAll = (bool) st.getProperty ("bypassAll", false);
        int m = 0;
        for (auto t : st)
        {
            if (! t.hasType ("STRIP") || m >= kMaxMics) continue;
            auto& sp = ms.strips[(size_t) m++];
            sp.levelDb = (float) t.getProperty ("level", 0.0f);
            sp.pan = (float) t.getProperty ("pan", 0.0f);
            sp.polarity = (bool) t.getProperty ("pol", false);
            sp.mute = (bool) t.getProperty ("mute", false);
            sp.solo = (bool) t.getProperty ("solo", false);
            sp.output = (int) t.getProperty ("out", 0);
            int k = 0;
            for (auto it : t)
            {
                if (! it.hasType ("INSERT") || k >= kNumInserts) continue;
                auto& ins = sp.inserts[(size_t) k++];
                auto ps = juce::StringArray::fromTokens (it.getProperty ("params").toString(), ",", "");
                for (int i = 0; i < kMaxInsertParams && i < ps.size(); ++i) ins.p[(size_t) i] = ps[i].getFloatValue();
                ins.type = (int) it.getProperty ("type", 0);
                ins.bypass = (bool) it.getProperty ("bypass", false);
                ins.bump();
            }
        }
        loadSlot (s, SlotSource::fromValueTree (st.getChildWithName ("SOURCE")));
    }
    timerCallback();
    stateVersion.fetch_add (1);
}

void HitScribeProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = createFullState().createXml())
        copyXmlToBinary (*xml, dest);
}

void HitScribeProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        restoreFullState (juce::ValueTree::fromXml (*xml));
    presetDirty = false;
}

juce::File HitScribeProcessor::getPresetFolder()
{
    auto f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("HitScribe").getChildFile ("Presets");
    f.createDirectory();
    return f;
}

bool HitScribeProcessor::savePreset (const juce::File& file)
{
    presetName = file.getFileNameWithoutExtension();
    auto xml = createFullState().createXml();
    if (xml == nullptr || ! xml->writeTo (file)) return false;
    presetFile = file;
    presetDirty = false;
    return true;
}

bool HitScribeProcessor::loadPreset (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr) return false;
    restoreFullState (juce::ValueTree::fromXml (*xml));
    presetName = file.getFileNameWithoutExtension();
    presetFile = file;
    presetDirty = false;
    return true;
}

juce::AudioProcessorEditor* HitScribeProcessor::createEditor() { return new HitScribeEditor (*this); }
} // namespace hs

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new hs::HitScribeProcessor(); }
