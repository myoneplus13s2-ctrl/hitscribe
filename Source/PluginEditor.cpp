#include "PluginEditor.h"

namespace hs
{
HitScribeEditor::HitScribeEditor (HitScribeProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      scope (p), inMeter (p.inPeak, "IN"), outMeter (p.outPeak, "OUT"),
      samples (p, selection), mixer (p, selection), articulation (p), capture (p), midiOut (p), focusLink (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    selection.onChange = [this] (int) { slotChanged(); };

    auto& s = proc.apvts;
    input     = std::make_unique<Knob> (s, pid::input, "INPUT");
    threshold = std::make_unique<Knob> (s, pid::threshold, "THRESHOLD");
    depth     = std::make_unique<Knob> (s, pid::depth, "DEPTH");
    hold      = std::make_unique<Knob> (s, pid::hold, "HOLD", colours::reject);
    hpf       = std::make_unique<Knob> (s, pid::hpf, "HPF", colours::hit);
    lpf       = std::make_unique<Knob> (s, pid::lpf, "LPF", colours::hit);
    leveling  = std::make_unique<Knob> (s, pid::leveling, "LEVELING");
    mix       = std::make_unique<Knob> (s, pid::mix, "MIX");
    output    = std::make_unique<Knob> (s, pid::output, "OUTPUT");
    phase     = std::make_unique<ParamToggle> (s, pid::phase, "PHASE", colours::link);

    threshold->slider.setTooltip ("Higher = more sensitive. Hits must rise above the dashed line in the scope.");
    depth->slider.setTooltip ("How readily weaker transients (ghost notes, fast rolls) are accepted.");
    hold->slider.setTooltip ("Minimum time between accepted hits (red bar in the scope).");
    hpf->slider.setTooltip ("Detector-only high-pass filter. Use it to ignore kick bleed on a snare.");
    lpf->slider.setTooltip ("Detector-only low-pass filter. Use it to ignore cymbal bleed.");
    leveling->slider.setTooltip ("Evens out the dynamics of triggered samples. 0% keeps every accent.");
    mix->slider.setTooltip ("0% = original only, 50% = original + samples, 100% = samples only.");
    input->slider.setTooltip ("Input gain for detection (also scales the dry signal).");

    for (juce::Component* c : { (juce::Component*) input.get(), (juce::Component*) threshold.get(), (juce::Component*) depth.get(),
                                (juce::Component*) hold.get(), (juce::Component*) hpf.get(), (juce::Component*) lpf.get(),
                                (juce::Component*) leveling.get(), (juce::Component*) mix.get(), (juce::Component*) output.get(),
                                (juce::Component*) phase.get(), (juce::Component*) &scope, (juce::Component*) &inMeter,
                                (juce::Component*) &outMeter, (juce::Component*) &tabs, (juce::Component*) &presetBtn,
                                (juce::Component*) &liveBtn, (juce::Component*) &studioBtn, (juce::Component*) &helpBtn,
                                (juce::Component*) &linkLamp, (juce::Component*) &captureLamp, (juce::Component*) &midiLamp,
                                (juce::Component*) &latencyLabel, (juce::Component*) &scaleBox })
        content.addAndMakeVisible (c);

    const auto tabBg = colours::panel;
    tabs.addTab ("SAMPLES", tabBg, &samples, false);
    tabs.addTab ("MIXER", tabBg, &mixer, false);
    tabs.addTab ("ARTICULATION", tabBg, &articulation, false);
    tabs.addTab ("MIDI CAPTURE", tabBg, &capture, false);
    tabs.addTab ("MIDI OUT", tabBg, &midiOut, false);
    tabs.addTab ("FOCUS & LINK", tabBg, &focusLink, false);
    tabs.setTabBarDepth (32);
    tabs.setOutline (0);

    presetBtn.onClick = [this] { showPresetMenu(); };
    for (auto* b : { &liveBtn, &studioBtn })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (5);
    }
    liveBtn.setColour (juce::TextButton::buttonOnColourId, colours::reject);
    studioBtn.setColour (juce::TextButton::buttonOnColourId, colours::hit);
    liveBtn.setTooltip ("LIVE: about 4 ms latency for tracking and monitoring. FOCUS and LINK are disabled.");
    studioBtn.setTooltip ("STUDIO: extra look-ahead (compensated by the DAW) enables FOCUS and LINK and more accurate velocities.");
    auto setMode = [this] (int m)
    {
        if (auto* prm = proc.apvts.getParameter (pid::mode)) prm->setValueNotifyingHost (prm->convertTo0to1 ((float) m));
    };
    liveBtn.onClick = [setMode] { setMode (0); };
    studioBtn.onClick = [setMode] { setMode (1); };

    helpBtn.setClickingTogglesState (true);
    helpBtn.setToggleState (true, juce::dontSendNotification);
    helpBtn.setTooltip ("Show or hide tooltips");
    helpBtn.onClick = [this] { tooltips = helpBtn.getToggleState() ? std::make_unique<juce::TooltipWindow> (this, 600) : nullptr; };
    tooltips = std::make_unique<juce::TooltipWindow> (this, 600);

    for (auto* l : { &linkLamp, &captureLamp, &midiLamp, &latencyLabel })
    {
        l->setFont (juce::FontOptions (11.0f, juce::Font::bold));
        l->setJustificationType (juce::Justification::centred);
    }
    linkLamp.setText ("LINK", juce::dontSendNotification);
    captureLamp.setText ("CAPTURE", juce::dontSendNotification);
    midiLamp.setText ("MIDI", juce::dontSendNotification);
    latencyLabel.setColour (juce::Label::textColourId, colours::textDim);

    scaleBox.addItemList ({ "75%", "90%", "100%", "125%", "150%" }, 1);
    scaleBox.setSelectedId (3, juce::dontSendNotification);
    scaleBox.onChange = [this]
    {
        const float scales[] = { 0.75f, 0.9f, 1.0f, 1.25f, 1.5f };
        setScale (scales[juce::jlimit (0, 4, scaleBox.getSelectedItemIndex())]);
    };

    setWantsKeyboardFocus (true);
    setScale (1.0f);
    startTimerHz (30);
}

HitScribeEditor::~HitScribeEditor()
{
    stopTimer();
    tooltips.reset();
    setLookAndFeel (nullptr);
}

void HitScribeEditor::setScale (float s)
{
    scale = s;
    content.setTransform (juce::AffineTransform::scale (s));
    setSize ((int) std::round (kBaseW * s), (int) std::round (kBaseH * s));
}

void HitScribeEditor::slotChanged()
{
    samples.slotChanged();
    mixer.slotChanged();
}

void HitScribeEditor::timerCallback()
{
    scope.poll();
    inMeter.poll();
    outMeter.poll();
    samples.poll();
    mixer.poll();
    articulation.poll();
    capture.poll();
    midiOut.poll();
    focusLink.poll();

    if (proc.stateVersion.load() != seenState)
    {
        seenState = proc.stateVersion.load();
        slotChanged();
    }

    const bool studio = (int) proc.apvts.getRawParameterValue (pid::mode)->load() == 1;
    liveBtn.setToggleState (! studio, juce::dontSendNotification);
    studioBtn.setToggleState (studio, juce::dontSendNotification);
    latencyLabel.setText ("LATENCY " + juce::String (proc.currentLatency.load() * 1000.0 / proc.currentSampleRate.load(), 1) + " ms",
                          juce::dontSendNotification);

    const int ls = proc.linkStatus.load();
    linkLamp.setColour (juce::Label::textColourId, ls == 1 ? colours::link : (ls == 2 || ls == 3 ? colours::accent : colours::textDim));
    linkLamp.setText (ls == 2 ? "LINK: WAIT" : (ls == 3 ? "LINK: NONE" : "LINK"), juce::dontSendNotification);
    captureLamp.setColour (juce::Label::textColourId,
                           proc.apvts.getRawParameterValue (pid::capture)->load() > 0.5f ? colours::reject : colours::textDim);

    const auto mc = proc.midiSentCounter.load();
    if (mc != lastMidiCount) { lastMidiCount = mc; midiFlash = 4; }
    const bool midiOn = proc.apvts.getRawParameterValue (pid::midiOut)->load() > 0.5f;
    midiLamp.setColour (juce::Label::textColourId, midiFlash > 0 ? colours::text : (midiOn ? colours::hit : colours::textDim));
    if (midiFlash > 0) --midiFlash;

    presetBtn.setButtonText (proc.presetName + (proc.presetDirty.load() ? " *" : ""));
}

void HitScribeEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::bg);
    g.addTransform (juce::AffineTransform::scale (scale));

    // header
    auto h = headerArea;
    g.setColour (colours::panel);
    g.fillRect (h);
    g.setColour (colours::accent);
    juce::Path mark;   // stylised transient: a spike over a baseline
    const float mx = (float) h.getX() + 16, my = (float) h.getCentreY();
    mark.startNewSubPath (mx, my + 6);
    mark.lineTo (mx + 6, my + 6); mark.lineTo (mx + 9, my - 12); mark.lineTo (mx + 13, my + 12); mark.lineTo (mx + 16, my + 2);
    mark.lineTo (mx + 26, my + 6);
    g.strokePath (mark, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (colours::text);
    g.setFont (juce::FontOptions (21.0f, juce::Font::bold));
    g.drawText ("HITSCRIBE", h.withTrimmedLeft (52), juce::Justification::centredLeft);
    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("drum performance to MIDI", h.withTrimmedLeft (170), juce::Justification::centredLeft);

    drawPanel (g, detectArea);
    drawSectionTitle (g, detectArea.reduced (10, 4).removeFromTop (18), "TRIGGER");
    drawPanel (g, outArea);
    drawSectionTitle (g, outArea.reduced (10, 4).removeFromTop (18), "OUTPUT");
}

void HitScribeEditor::resized()
{
    content.setBounds (0, 0, kBaseW, kBaseH);
    auto r = juce::Rectangle<int> (0, 0, kBaseW, kBaseH);

    headerArea = r.removeFromTop (48);
    {
        auto h = headerArea.reduced (10, 10);
        h.removeFromLeft (330);
        presetBtn.setBounds (h.removeFromLeft (230));
        h.removeFromLeft (16);
        liveBtn.setBounds (h.removeFromLeft (64)); h.removeFromLeft (2);
        studioBtn.setBounds (h.removeFromLeft (74));
        h.removeFromLeft (10);
        latencyLabel.setBounds (h.removeFromLeft (110));
        helpBtn.setBounds (h.removeFromRight (28)); h.removeFromRight (6);
        scaleBox.setBounds (h.removeFromRight (76)); h.removeFromRight (10);
        midiLamp.setBounds (h.removeFromRight (50));
        captureLamp.setBounds (h.removeFromRight (70));
        linkLamp.setBounds (h.removeFromRight (90));
    }

    r.reduce (10, 8);
    auto upper = r.removeFromTop (262);
    r.removeFromTop (8);

    detectArea = upper.removeFromLeft (300);
    {
        auto a = detectArea.reduced (10).withTrimmedTop (18);
        const int kw = a.getWidth() / 3, kh = a.getHeight() / 2;
        auto row1 = a.removeFromTop (kh), row2 = a;
        input->setBounds (row1.removeFromLeft (kw)); threshold->setBounds (row1.removeFromLeft (kw)); depth->setBounds (row1);
        hold->setBounds (row2.removeFromLeft (kw));  hpf->setBounds (row2.removeFromLeft (kw));      lpf->setBounds (row2);
    }
    upper.removeFromLeft (8);
    outArea = upper.removeFromRight (190);
    {
        auto a = outArea.reduced (10).withTrimmedTop (18);
        auto meters = a.removeFromRight (50);
        inMeter.setBounds (meters.removeFromLeft (25));
        outMeter.setBounds (meters);
        const int kh = (a.getHeight() - 28) / 2;
        auto row = a.removeFromTop (kh);
        leveling->setBounds (row.removeFromLeft (row.getWidth() / 2)); mix->setBounds (row);
        row = a.removeFromTop (kh);
        output->setBounds (row.removeFromLeft (row.getWidth() / 2));
        phase->setBounds (row.withSizeKeepingCentre (row.getWidth() - 10, 24));
    }
    upper.removeFromRight (8);
    scope.setBounds (upper);

    tabs.setBounds (r);
}

void HitScribeEditor::showPresetMenu()
{
    juce::PopupMenu m;
    m.addItem (1, "Open preset...");
    m.addItem (2, "Save", proc.presetFile.existsAsFile());
    m.addItem (3, "Save as...");
    m.addItem (4, "Init (reset everything)");
    m.addSeparator();
    juce::Array<juce::File> files;
    for (const auto& e : juce::RangedDirectoryIterator (HitScribeProcessor::getPresetFolder(), false, "*.hitscribe"))
        files.add (e.getFile());
    files.sort();
    for (int i = 0; i < files.size(); ++i)
        m.addItem (100 + i, files[i].getFileNameWithoutExtension(), true, files[i] == proc.presetFile);

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetBtn), [this, files] (int r)
    {
        if (r == 1)
        {
            chooser = std::make_unique<juce::FileChooser> ("Open preset", HitScribeProcessor::getPresetFolder(), "*.hitscribe");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) proc.loadPreset (fc.getResult()); });
        }
        else if (r == 2) proc.savePreset (proc.presetFile);
        else if (r == 3)
        {
            chooser = std::make_unique<juce::FileChooser> ("Save preset", HitScribeProcessor::getPresetFolder().getChildFile (proc.presetName + ".hitscribe"), "*.hitscribe");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      auto f = fc.getResult();
                                      if (f != juce::File()) proc.savePreset (f.withFileExtension (".hitscribe"));
                                  });
        }
        else if (r == 4) initPatch();
        else if (r >= 100 && r - 100 < files.size()) proc.loadPreset (files[r - 100]);
    });
}

void HitScribeEditor::initPatch()
{
    for (auto* prm : proc.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            rp->setValueNotifyingHost (rp->getDefaultValue());
    for (int s = 0; s < kNumSlots; ++s)
    {
        proc.clearSlot (s);
        proc.resetMixer (s);
        proc.layerLo[s] = 0; proc.layerHi[s] = kMaxVel - 1;
        for (int v = 0; v < kMaxVel; ++v) { proc.layerEnabled[s][v] = true; for (int rr = 0; rr < kMaxRR; ++rr) proc.cellEnabled[s][v][rr] = true; }
        for (int t = 0; t < kNumSlots; ++t) proc.chokeMatrix[s][t] = false;
    }
    proc.clearFocusProfile();
    proc.presetName = "Default";
    proc.presetFile = juce::File();
    proc.presetDirty = false;
    proc.stateVersion.fetch_add (1);
}

bool HitScribeEditor::keyPressed (const juce::KeyPress& key)
{
    if (! articulation.computerKeysEnabled()) return false;
    static const juce::String layout ("awsedftgyhujkolp;");
    const auto c = (juce::juce_wchar) juce::CharacterFunctions::toLowerCase (key.getTextCharacter());
    if (c == 'z' || c == 'x') return true;   // octave handled by the panel's control
    const int idx = layout.indexOfChar (c);
    if (idx < 0) return false;
    const int code = key.getKeyCode();
    if (heldKeys.contains (code)) return true;
    heldKeys.add (code);
    const int note = juce::jlimit (0, 127, (articulation.octave() + 1) * 12 + idx);
    auto msg = juce::MidiMessage::noteOn (1, note, (juce::uint8) 100);
    msg.setTimeStamp (juce::Time::getMillisecondCounterHiRes() * 0.001);
    proc.keyboardCollector.addMessageToQueue (msg);
    return true;
}

bool HitScribeEditor::keyStateChanged (bool)
{
    static const juce::String layout ("awsedftgyhujkolp;");
    for (int i = heldKeys.size(); --i >= 0;)
    {
        const int code = heldKeys[i];
        if (juce::KeyPress::isKeyCurrentlyDown (code)) continue;
        heldKeys.remove (i);
        const int idx = layout.indexOfChar ((juce::juce_wchar) juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) code));
        if (idx < 0) continue;
        const int note = juce::jlimit (0, 127, (articulation.octave() + 1) * 12 + idx);
        auto msg = juce::MidiMessage::noteOff (1, note);
        msg.setTimeStamp (juce::Time::getMillisecondCounterHiRes() * 0.001);
        proc.keyboardCollector.addMessageToQueue (msg);
    }
    return false;
}
} // namespace hs
