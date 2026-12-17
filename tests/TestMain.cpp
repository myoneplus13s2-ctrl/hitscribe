// Offline test harness: runs HitScribe on synthetic drum recordings and checks the results.
#include "../Source/PluginProcessor.h"
#include <cstdio>

using namespace hs;

static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("\n"); } else { std::printf ("  ok: " __VA_ARGS__); std::printf ("\n"); } } while (0)

struct FakePlayHead : juce::AudioPlayHead
{
    juce::int64 pos = 0; bool playing = true; double bpm = 120.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setIsPlaying (playing);
        p.setTimeInSamples (pos);
        p.setPpqPosition ((double) pos / 48000.0 * bpm / 60.0);
        p.setBpm (bpm);
        p.setTimeSignature (TimeSignature { 4, 4 });
        return p;
    }
};

static const double SR = 48000.0;

// --- synthetic drums ---
static void addSnare (std::vector<float>& b, int at, float amp, juce::Random& rng)
{
    for (int i = 0; i < (int) (0.25 * SR) && at + i < (int) b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        const float env = std::exp (-t * 28.0f);
        const float tone = std::sin (2.0f * juce::MathConstants<float>::pi * 190.0f * t) * std::exp (-t * 40.0f);
        const float noise = (rng.nextFloat() * 2.0f - 1.0f) * env;
        b[(size_t) (at + i)] += amp * (0.55f * tone + 0.6f * noise);
    }
}
static void addKick (std::vector<float>& b, int at, float amp)
{
    double phase = 0;
    for (int i = 0; i < (int) (0.35 * SR) && at + i < (int) b.size(); ++i)
    {
        const double t = i / SR;
        const double f = 50.0 + 90.0 * std::exp (-t * 30.0);
        phase += 2.0 * juce::MathConstants<double>::pi * f / SR;
        b[(size_t) (at + i)] += (float) (amp * std::sin (phase) * std::exp (-t * 9.0));
    }
}

struct RunResult
{
    std::vector<std::pair<juce::int64, int>> noteOns;   // absolute output sample, velocity
    std::vector<float> out;
};

static RunResult run (HitScribeProcessor& p, const std::vector<float>& in, FakePlayHead& ph, int block = 512)
{
    RunResult r;
    r.out.resize (in.size());
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    for (size_t pos = 0; pos < in.size(); pos += (size_t) block)
    {
        const int n = (int) std::min<size_t> ((size_t) block, in.size() - pos);
        buf.setSize (2, n, false, false, true);
        for (int i = 0; i < n; ++i) { buf.setSample (0, i, in[pos + (size_t) i]); buf.setSample (1, i, in[pos + (size_t) i]); }
        midi.clear();
        ph.pos = (juce::int64) pos;
        p.processBlock (buf, midi);
        for (const auto m : midi)
            if (m.getMessage().isNoteOn()) r.noteOns.push_back ({ (juce::int64) pos + m.samplePosition, m.getMessage().getVelocity() });
        for (int i = 0; i < n; ++i) r.out[pos + (size_t) i] = buf.getSample (0, i);
    }
    return r;
}

static void setParam (HitScribeProcessor& p, const juce::String& id, float value)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

static std::unique_ptr<HitScribeProcessor> makeProc (FakePlayHead& ph, int mode)
{
    auto p = std::make_unique<HitScribeProcessor>();
    p->setPlayHead (&ph);
    setParam (*p, pid::mode, (float) mode);
    p->prepareToPlay (SR, 512);
    setParam (*p, pid::midiOut, 1.0f);
    p->setNonRealtime (true);
    return p;
}

//==============================================================================
static void testDetectionAndMidiOut (int mode)
{
    std::printf ("\n[detection + realtime MIDI out, %s]\n", mode == 0 ? "LIVE" : "STUDIO");
    juce::Random rng (1);
    std::vector<float> in ((size_t) (SR * 8), 0.0f);
    std::vector<int> times;
    const float amps[] = { 0.9f, 0.5f, 0.25f, 0.8f, 0.12f, 0.9f, 0.6f, 0.3f, 0.7f, 0.95f };
    for (int k = 0; k < 10; ++k) { const int t = (int) (SR * (0.5 + 0.7 * k)); times.push_back (t); addSnare (in, t, amps[k], rng); }

    FakePlayHead ph;
    auto p = makeProc (ph, mode);
    const int lat = p->getLatencySamples();
    auto r = run (*p, in, ph);

    CHECK ((int) r.noteOns.size() == (int) times.size(), "detected %d of %d hits", (int) r.noteOns.size(), (int) times.size());
    int maxErr = 0;
    for (size_t k = 0; k < std::min (r.noteOns.size(), times.size()); ++k)
        maxErr = std::max (maxErr, (int) std::abs (r.noteOns[k].first - (times[k] + lat)));
    CHECK (maxErr <= (int) (0.0015 * SR), "MIDI timing error after latency compensation: %.2f ms (latency %.2f ms)", maxErr * 1000.0 / SR, lat * 1000.0 / SR);

    bool ordered = true;
    if (r.noteOns.size() == times.size())
    {
        // velocity must follow the played dynamics
        for (size_t a = 0; a < times.size(); ++a)
            for (size_t b = 0; b < times.size(); ++b)
                if (amps[a] > amps[b] * 1.5f && r.noteOns[a].second <= r.noteOns[b].second) ordered = false;
    }
    CHECK (ordered, "velocities follow the input dynamics");
    std::printf ("    velocities:");
    for (auto& n : r.noteOns) std::printf (" %d", n.second);
    std::printf ("\n");
}

static void testGhostNotesAndHold()
{
    std::printf ("\n[DEPTH lets ghost notes through, HOLD blocks double triggers]\n");
    juce::Random rng (2);
    std::vector<float> in ((size_t) (SR * 4), 0.0f);
    // accent, then a ghost note 90 ms later while the accent still rings
    for (int k = 0; k < 4; ++k)
    {
        const int t = (int) (SR * (0.3 + 0.8 * k));
        addSnare (in, t, 0.9f, rng);
        addSnare (in, t + (int) (0.09 * SR), 0.18f, rng);
    }
    FakePlayHead ph;
    auto p = makeProc (ph, 1);
    setParam (*p, pid::depth, 90.0f);
    auto r = run (*p, in, ph);
    CHECK (r.noteOns.size() == 8, "DEPTH 90: %d of 8 hits incl. ghost notes", (int) r.noteOns.size());

    auto p2 = makeProc (ph, 1);
    setParam (*p2, pid::depth, 90.0f);
    setParam (*p2, pid::hold, 150.0f);
    auto r2 = run (*p2, in, ph);
    CHECK (r2.noteOns.size() == 4, "HOLD 150 ms: %d hits (ghosts inside hold are blocked)", (int) r2.noteOns.size());
}

static void testFocus()
{
    std::printf ("\n[FOCUS rejects kick bleed on a snare mic]\n");
    juce::Random rng (3);
    FakePlayHead ph;
    auto p = makeProc (ph, 1);
    setParam (*p, pid::hpf, 24.0f);          // detector filter wide open so only FOCUS can separate them
    setParam (*p, pid::focus, 1.0f);
    p->focusAuto = false;

    // learn phase: snare only
    std::vector<float> learn ((size_t) (SR * 3), 0.0f);
    for (int k = 0; k < 6; ++k) addSnare (learn, (int) (SR * (0.2 + 0.45 * k)), 0.8f, rng);
    p->startFocusLearn();
    run (*p, learn, ph);
    p->stopFocusLearn();
    CHECK (p->focusHasProfile.load() && p->focusLearnCount.load() == 6, "learned profile from %d hits", p->focusLearnCount.load());

    // test: snare hits plus loud kick bleed
    std::vector<float> in ((size_t) (SR * 6), 0.0f);
    for (int k = 0; k < 6; ++k)
    {
        addSnare (in, (int) (SR * (0.3 + 0.9 * k)), 0.7f, rng);
        addKick (in, (int) (SR * (0.75 + 0.9 * k)), 0.6f);
    }
    auto r = run (*p, in, ph);
    CHECK (r.noteOns.size() == 6, "with FOCUS: %d notes (6 snares expected, 6 kicks rejected)", (int) r.noteOns.size());

    setParam (*p, pid::focus, 0.0f);
    auto r2 = run (*p, in, ph);
    CHECK (r2.noteOns.size() == 12, "without FOCUS: %d notes (bleed gets through as expected)", (int) r2.noteOns.size());
}

static void testLink()
{
    std::printf ("\n[LINK: two instances share hits; bleed louder on the other track is rejected]\n");
    juce::Random rng (4);
    std::vector<float> snareMic ((size_t) (SR * 6), 0.0f), kickMic ((size_t) (SR * 6), 0.0f);
    for (int k = 0; k < 6; ++k)
    {
        const int ts = (int) (SR * (0.3 + 0.9 * k)), tk = (int) (SR * (0.75 + 0.9 * k));
        addSnare (snareMic, ts, 0.8f, rng); addSnare (kickMic, ts, 0.12f, rng);   // snare bleeds into kick mic
        addKick (kickMic, tk, 0.8f);        addKick (snareMic, tk, 0.15f);       // kick bleeds into snare mic
    }
    FakePlayHead ph;
    auto snare = makeProc (ph, 1);
    auto kick = makeProc (ph, 1);
    for (auto* p : { snare.get(), kick.get() })
    {
        setParam (*p, pid::hpf, 24.0f);
        setParam (*p, pid::threshold, 75.0f);
        setParam (*p, pid::link, 1.0f);
    }
    snare->setInstanceName ("SNARE");
    kick->setInstanceName ("KICK");
    snare->setLinkPeers ({ "KICK" });
    kick->setLinkPeers ({ "SNARE" });

    std::vector<int> sNotes, kNotes;
    juce::AudioBuffer<float> b1 (2, 512), b2 (2, 512);
    juce::MidiBuffer m1, m2;
    for (size_t pos = 0; pos < snareMic.size(); pos += 512)
    {
        const int n = (int) std::min<size_t> (512, snareMic.size() - pos);
        b1.setSize (2, n, false, false, true); b2.setSize (2, n, false, false, true);
        for (int i = 0; i < n; ++i)
        {
            b1.setSample (0, i, snareMic[pos + (size_t) i]); b1.setSample (1, i, snareMic[pos + (size_t) i]);
            b2.setSample (0, i, kickMic[pos + (size_t) i]);  b2.setSample (1, i, kickMic[pos + (size_t) i]);
        }
        ph.pos = (juce::int64) pos;
        m1.clear(); m2.clear();
        snare->processBlock (b1, m1);
        kick->processBlock (b2, m2);
        // LINK learns each track's level from its loudest hits: skip the first pattern bar (warm-up)
        if (pos < (size_t) (1.2 * SR)) continue;
        for (const auto m : m1) if (m.getMessage().isNoteOn()) sNotes.push_back (1);
        for (const auto m : m2) if (m.getMessage().isNoteOn()) kNotes.push_back (1);
    }
    CHECK (sNotes.size() == 5, "snare track after warm-up: %d notes (5 expected)", (int) sNotes.size());
    CHECK (kNotes.size() == 5, "kick track after warm-up: %d notes (5 expected)", (int) kNotes.size());
}

static juce::File writeTestSample (const juce::File& dir, const juce::String& name, float amp, float freq)
{
    auto f = dir.getChildFile (name);
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::FileOutputStream> os (f.createOutputStream());
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), SR, 1, 24, {}, 0));
    if (w == nullptr) return {};
    os.release();
    juce::AudioBuffer<float> b (1, (int) (0.2 * SR));
    for (int i = 0; i < b.getNumSamples(); ++i)
        b.setSample (0, i, amp * std::sin (2.0f * juce::MathConstants<float>::pi * freq * (float) i / (float) SR) * std::exp (-(float) i / (float) SR * 20.0f));
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    return f;
}

static void testSamplerCaptureAndState()
{
    std::printf ("\n[sampler: tag parsing, velocity layers, round robins, capture, state]\n");
    int v = 0, rr = 0;
    CHECK (parseLayerTags ("Snare_v03_rr02.wav", v, rr) && v == 3 && rr == 2, "parses Snare_v03_rr02.wav");
    CHECK (parseLayerTags ("kick-vel12-rr1.aif", v, rr) && v == 12 && rr == 1, "parses kick-vel12-rr1.aif");
    CHECK (! parseLayerTags ("snare_loud.wav", v, rr), "no tags in snare_loud.wav");

    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("hitscribe_test_samples");
    dir.deleteRecursively(); dir.createDirectory();
    juce::StringArray files;
    for (int layer = 1; layer <= 3; ++layer)
        for (int r = 1; r <= 2; ++r)
            files.add (writeTestSample (dir, "Snare_v0" + juce::String (layer) + "_rr0" + juce::String (r) + ".wav", 0.2f * layer, 200.0f + 10 * r).getFullPathName());

    auto data = buildSlot ({ files, {}, false, true });
    CHECK (data->cells[0][0].hasAudio && data->cells[2][1].hasAudio && ! data->cells[3][0].hasAudio, "tagged files placed in 3 layers x 2 RR");

    // multi-mic folder
    auto mm = dir.getChildFile ("multi");
    for (auto mic : { "Close", "OH", "Room" })
    {
        auto d = mm.getChildFile (mic); d.createDirectory();
        for (int layer = 1; layer <= 2; ++layer) writeTestSample (d, "Tom_v0" + juce::String (layer) + "_rr01.wav", 0.3f * layer, 120.0f);
    }
    SlotSource ms; ms.multiMicFolder = mm.getFullPathName();
    auto mdata = buildSlot (ms);
    CHECK (mdata->multiMic && mdata->numMics == 3 && mdata->cells[1][0].mics.size() == 3, "multi-mic folder: %d mics", mdata->numMics);

    // untagged: auto arrangement by loudness
    juce::StringArray loose;
    for (int i = 0; i < 4; ++i) loose.add (writeTestSample (dir, "hit" + juce::String (i) + ".wav", 0.9f - 0.2f * i, 150.0f).getFullPathName());
    auto adata = buildSlot ({ loose, {}, false, true });
    CHECK (adata->cells[0][0].hasAudio && adata->cells[3][0].hasAudio && adata->cells[0][0].peakDb < adata->cells[3][0].peakDb,
           "untagged files arranged quiet -> loud across layers");

    FakePlayHead ph;
    auto p = makeProc (ph, 0);
    p->loadSlot (0, { files, {}, false, true });
    for (int i = 0; i < 200 && (p->loadsInFlight.load() > 0); ++i) juce::Thread::sleep (10);
    setParam (*p, pid::capture, 1.0f);
    setParam (*p, pid::mix, 100.0f);

    juce::Random rng (5);
    std::vector<float> in ((size_t) (SR * 3), 0.0f);
    for (int k = 0; k < 4; ++k) addSnare (in, (int) (SR * (0.2 + 0.6 * k)), 0.3f + 0.2f * k, rng);
    auto r = run (*p, in, ph);
    float energy = 0; for (auto x : r.out) energy += x * x;
    CHECK (energy > 1.0f, "replacement samples are audible on MAIN (energy %.1f)", energy);
    CHECK (p->captureCount.load() == 4, "MIDI capture recorded %d hits", p->captureCount.load());

    auto midiFile = dir.getChildFile ("cap.mid");
    int bar = 0;
    CHECK (writeCaptureMidi (p->getCapturedHits(), p->getCaptureExportOptions(), midiFile, bar), "wrote .mid file");
    juce::MidiFile mf;
    juce::FileInputStream is (midiFile);
    int noteOnsRead = 0;
    if (mf.readFrom (is) && mf.getNumTracks() == 2)
        for (auto* e : *mf.getTrack (1)) if (e->message.isNoteOn()) ++noteOnsRead;
    CHECK (noteOnsRead == 4, "read back MIDI: %d note-ons in note track", noteOnsRead);

    // state round trip
    p->mixState[0].strips[0].levelDb = -7.5f;
    applyInsertDefaults (p->mixState[0].strips[0].inserts[1], InsertType::Comp);
    p->chokeMatrix[1][2] = true;
    juce::MemoryBlock mb;
    p->getStateInformation (mb);
    auto p2 = makeProc (ph, 1);
    p2->setStateInformation (mb.getData(), (int) mb.getSize());
    for (int i = 0; i < 200 && (p2->loadsInFlight.load() > 0); ++i) juce::Thread::sleep (10);
    CHECK (std::abs (p2->mixState[0].strips[0].levelDb.load() + 7.5f) < 0.01f && p2->mixState[0].strips[0].inserts[1].type.load() == (int) InsertType::Comp
           && p2->chokeMatrix[1][2].load() && ! p2->getSlotData (0)->isEmpty(), "state restored (mixer, inserts, choke, samples)");
    dir.deleteRecursively();
}

static void testArticulationAndChoke()
{
    std::printf ("\n[articulations by velocity, MIDI out by articulation]\n");
    FakePlayHead ph;
    auto p = makeProc (ph, 0);
    setParam (*p, pid::artMode, 1.0f);          // VEL
    setParam (*p, pid::midiOutMode, 1.0f);      // BY ARTICULATION
    p->artVelLo[0] = 1;  p->artVelHi[0] = 70;
    p->artVelLo[1] = 71; p->artVelHi[1] = 127;
    p->artVelLo[2] = 200; p->artVelHi[2] = 200; p->artVelLo[3] = 200; p->artVelHi[3] = 200;
    juce::Random rng (6);
    std::vector<float> in ((size_t) (512 * 280), 0.0f);
    addSnare (in, (int) (SR * 0.3), 0.95f, rng);
    addSnare (in, (int) (SR * 1.3), 0.08f, rng);
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    std::vector<int> notes;
    for (size_t pos = 0; pos < in.size(); pos += 512)
    {
        for (int i = 0; i < 512; ++i) { buf.setSample (0, i, in[pos + (size_t) i]); buf.setSample (1, i, in[pos + (size_t) i]); }
        midi.clear(); ph.pos = (juce::int64) pos;
        p->processBlock (buf, midi);
        for (const auto m : midi) if (m.getMessage().isNoteOn()) notes.push_back (m.getMessage().getNoteNumber());
    }
    std::printf ("    notes:"); for (auto nn : notes) std::printf (" %d", nn); std::printf ("\n");
    CHECK (notes.size() == 2 && notes[0] == 40 && notes[1] == 38, "loud hit -> slot 2 note 40, soft hit -> slot 1 note 38 (got %d notes)", (int) notes.size());
}

#include "../Source/PluginEditor.h"
static void snapshots (const juce::File& outDir)
{
    outDir.createDirectory();
    FakePlayHead ph;
    auto p = makeProc (ph, 1);
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("hitscribe_snap");
    dir.deleteRecursively(); dir.createDirectory();
    auto mm = dir.getChildFile ("Snare Kit");
    for (auto mic : { "Top", "Bottom", "OH", "Room" })
    {
        auto d = mm.getChildFile (mic); d.createDirectory();
        for (int layer = 1; layer <= 8; ++layer)
            for (int r = 1; r <= 5; ++r)
                writeTestSample (d, "Snare_v" + juce::String (layer).paddedLeft ('0', 2) + "_rr" + juce::String (r).paddedLeft ('0', 2) + ".wav", 0.1f * layer, 200.0f);
    }
    SlotSource ms; ms.multiMicFolder = mm.getFullPathName();
    p->loadSlot (0, ms);
    for (int i = 0; i < 500 && p->loadsInFlight.load() > 0; ++i) juce::Thread::sleep (10);
    applyInsertDefaults (p->mixState[0].strips[0].inserts[0], InsertType::EQ);
    applyInsertDefaults (p->mixState[0].strips[0].inserts[1], InsertType::Comp);
    applyInsertDefaults (p->mixState[0].strips[2].inserts[0], InsertType::Sat);
    setParam (*p, pid::capture, 1.0f);

    std::unique_ptr<HitScribeEditor> ed (dynamic_cast<HitScribeEditor*> (p->createEditor()));
    juce::Random rng (9);
    std::vector<float> in ((size_t) (512 * 200), 0.0f);
    for (int k = 0; k < 8; ++k) addSnare (in, (int) (SR * (0.15 + 0.25 * k)), 0.2f + 0.1f * (float) k, rng);
    auto& tabs = *dynamic_cast<juce::TabbedComponent*> (ed->getChildComponent (0)->getChildComponent (13));
    for (int t = 0; t < tabs.getNumTabs(); ++t)
    {
        if (t == 0) run (*p, in, ph);
        if (t == 1)
            if (auto* mp = dynamic_cast<MixerPanel*> (tabs.getTabContentComponent (1)))
                for (auto* ch : mp->getChildren())
                    if (auto* ie = dynamic_cast<InsertEditor*> (ch)) ie->setTarget (0, 0, 0);
        tabs.setCurrentTabIndex (t);
        ed->pollForTest(); ed->pollForTest(); juce::Thread::sleep (60);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds());
        juce::PNGImageFormat png;
        auto f = outDir.getChildFile ("tab" + juce::String (t) + ".png");
        f.deleteFile();
        juce::FileOutputStream os (f);
        png.writeImageToStream (img, os);
    }
    ed.reset();
    dir.deleteRecursively();
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 2 && juce::String (argv[1]) == "--snapshot") { snapshots (juce::File (argv[2])); return 0; }
    testDetectionAndMidiOut (0);
    testDetectionAndMidiOut (1);
    testGhostNotesAndHold();
    testFocus();
    testLink();
    testSamplerCaptureAndState();
    testArticulationAndChoke();
    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
