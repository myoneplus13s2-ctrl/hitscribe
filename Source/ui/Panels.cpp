#include "Panels.h"

namespace hs
{
//==============================================================================
// ScopeView
ScopeView::ScopeView (HitScribeProcessor& p) : proc (p)
{
    for (auto* b : { &z1, &z2, &z4 })
    {
        addAndMakeVisible (*b);
        b->setClickingTogglesState (true);
        b->setRadioGroupId (77);
        b->setColour (juce::TextButton::buttonOnColourId, colours::hit);
    }
    z1.setToggleState (true, juce::dontSendNotification);
    z1.onClick = [this] { zoom = 1; repaint(); };
    z2.onClick = [this] { zoom = 2; repaint(); };
    z4.onClick = [this] { zoom = 4; repaint(); };
}

void ScopeView::resized()
{
    auto r = getLocalBounds().reduced (6).removeFromTop (20).removeFromRight (96);
    z1.setBounds (r.removeFromLeft (30)); r.removeFromLeft (3);
    z2.setBounds (r.removeFromLeft (30)); r.removeFromLeft (3);
    z4.setBounds (r.removeFromLeft (30));
}

void ScopeView::poll()
{
    const juce::int64 chunk = std::max<juce::int64> (1, proc.scopeChunkSize.load());
    const juce::int64 latestChunk = proc.inputCounterForUi.load() / chunk;

    int s1, n1, s2, n2;
    const int ready = proc.scopeFifo.getNumReady();
    proc.scopeFifo.prepareToRead (ready, s1, n1, s2, n2);
    const juce::int64 base = latestChunk - ready;
    int k = 0;
    if (! frozen)
    {
        for (int i = 0; i < n1; ++i) points[(size_t) ((base + k++) % kPoints + kPoints) % kPoints] = proc.scopeData[s1 + i];
        for (int i = 0; i < n2; ++i) points[(size_t) ((base + k++) % kPoints + kPoints) % kPoints] = proc.scopeData[s2 + i];
    }
    proc.scopeFifo.finishedRead (n1 + n2);

    proc.markerFifo.prepareToRead (proc.markerFifo.getNumReady(), s1, n1, s2, n2);
    auto addMarker = [&] (const ScopeMarker& m) { if (! frozen) markers.push_back ({ m.position / chunk, m.velocity, m.status }); };
    for (int i = 0; i < n1; ++i) addMarker (proc.markerData[s1 + i]);
    for (int i = 0; i < n2; ++i) addMarker (proc.markerData[s2 + i]);
    proc.markerFifo.finishedRead (n1 + n2);

    if (! frozen)
    {
        pointCount = latestChunk;
        markers.erase (std::remove_if (markers.begin(), markers.end(), [&] (const M& m) { return m.chunk < pointCount - kPoints; }), markers.end());
    }
    repaint();
}

void ScopeView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();
    drawPanel (g, area);
    auto r = area.reduced (8).toFloat();
    r.removeFromTop (22);

    const int visible = 900 / zoom;
    const float dx = r.getWidth() / (float) visible;
    auto yFor = [&] (float db) { return juce::jmap (juce::jlimit (-66.0f, 0.0f, db), -66.0f, 0.0f, r.getBottom(), r.getY()); };

    // grid
    g.setColour (colours::outline.withAlpha (0.5f));
    for (float db : { -12.0f, -24.0f, -36.0f, -48.0f, -60.0f })
    {
        g.drawHorizontalLine ((int) yFor (db), r.getX(), r.getRight());
        g.setFont (juce::FontOptions (9.5f));
        g.drawText (juce::String ((int) db), (int) r.getX() + 2, (int) yFor (db) - 11, 30, 10, juce::Justification::left);
    }

    // waveform envelope
    const juce::int64 start = pointCount - visible;
    juce::Path wave;
    wave.startNewSubPath (r.getX(), r.getBottom());
    for (int i = 0; i < visible; ++i)
    {
        const juce::int64 idx = start + i;
        const float v = idx >= 0 ? points[(size_t) (idx % kPoints)] : 0.0f;
        wave.lineTo (r.getX() + i * dx, yFor (gainToDb (v)));
    }
    wave.lineTo (r.getRight(), r.getBottom());
    wave.closeSubPath();
    g.setColour (colours::hit.withAlpha (0.18f));
    g.fillPath (wave);
    g.setColour (colours::hit.withAlpha (0.55f));
    g.strokePath (wave, juce::PathStrokeType (1.0f));

    // threshold
    const float thrY = yFor (proc.detectorThresholdDb.load());
    g.setColour (colours::accent);
    const float dash[] = { 6.0f, 4.0f };
    g.drawDashedLine (juce::Line<float> (r.getX(), thrY, r.getRight(), thrY), dash, 2, 1.2f);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.drawText ("THRESHOLD", (int) r.getRight() - 80, (int) thrY - 13, 78, 12, juce::Justification::right);

    // markers + HOLD
    const double sr = proc.currentSampleRate.load();
    const float holdMs = proc.apvts.getRawParameterValue (pid::hold)->load();
    const float holdChunks = (float) (holdMs * 0.001 * sr / (double) std::max<juce::int64> (1, proc.scopeChunkSize.load()));
    for (auto& m : markers)
    {
        if (m.chunk < start) continue;
        const float x = r.getX() + (float) (m.chunk - start) * dx;
        if (m.status == 0)
        {
            g.setColour (colours::reject.withAlpha (0.55f));
            g.fillRect (x, r.getY(), std::max (1.0f, holdChunks * dx), 3.0f);
            const float h = r.getHeight() * (float) m.vel / 127.0f;
            g.setColour (colours::hit);
            g.fillRect (x - 1.0f, r.getBottom() - h, 2.0f, h);
            g.setColour (colours::text);
            g.setFont (juce::FontOptions (9.5f));
            g.drawText (juce::String (m.vel), (int) x - 12, (int) std::max (r.getY() + 2.0f, r.getBottom() - h - 12.0f), 24, 11, juce::Justification::centred);
        }
        else
        {
            g.setColour (m.status == 1 ? colours::accent.withAlpha (0.8f) : colours::link);
            g.drawVerticalLine ((int) x, r.getY() + 4, r.getBottom());
            g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
            g.drawText (m.status == 1 ? "F" : "L", (int) x - 6, (int) r.getY() + 4, 12, 11, juce::Justification::centred);
        }
    }

    // header
    auto hdr = area.reduced (10, 6).removeFromTop (20);
    drawSectionTitle (g, hdr, "DETECTOR" + juce::String (frozen ? "  (FROZEN, CLICK TO RESUME)" : ""));
    g.setColour (colours::text);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText ("VEL " + juce::String (proc.lastVelocity.load()), hdr.withTrimmedRight (110), juce::Justification::centredRight);
}

void LevelMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto cap = r.removeFromBottom (14);
    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
    g.drawText (caption, cap, juce::Justification::centred);
    r = r.reduced (r.getWidth() * 0.3f, 0);
    g.setColour (colours::bg); g.fillRoundedRectangle (r, 2);
    const float db = gainToDb (level);
    const float h = juce::jmap (juce::jlimit (-60.0f, 6.0f, db), -60.0f, 6.0f, 0.0f, r.getHeight());
    g.setColour (db > -0.5f ? colours::reject : colours::hit);
    g.fillRoundedRectangle (r.withTop (r.getBottom() - h), 2);
}

//==============================================================================
// SlotButtons
SlotButtons::SlotButtons (HitScribeProcessor& p, SlotSelection& sel) : proc (p), selection (sel)
{
    for (int s = 0; s < kNumSlots; ++s)
    {
        auto* b = buttons.add (new juce::TextButton());
        b->setColour (juce::TextButton::buttonOnColourId, colours::slot[s]);
        b->setTooltip ("Select slot. Alt-click clears the slot.");
        b->onClick = [this, s]
        {
            if (juce::ModifierKeys::currentModifiers.isAltDown()) { proc.clearSlot (s); return; }
            selection.set (s);
        };
        addAndMakeVisible (b);
    }
    refresh();
}

void SlotButtons::resized()
{
    auto r = getLocalBounds();
    const int w = r.getWidth() / kNumSlots;
    for (auto* b : buttons) b->setBounds (r.removeFromLeft (w).reduced (2, 0));
}

void SlotButtons::refresh()
{
    for (int s = 0; s < kNumSlots; ++s)
    {
        auto data = proc.getSlotData (s);
        juce::String name = data != nullptr && ! data->isEmpty() ? data->displayName : "empty";
        if (data != nullptr && data->multiMic) name << " [" << data->numMics << " mics]";
        buttons[s]->setButtonText (juce::String (s + 1) + "  " + name);
        buttons[s]->setToggleState (s == selection.slot, juce::dontSendNotification);
    }
}

//==============================================================================
// MatrixView
juce::Rectangle<float> MatrixView::cellRect (int v, int r) const
{
    auto area = getLocalBounds().toFloat();
    area.removeFromTop (18); area.removeFromLeft (30);
    const float cw = area.getWidth() / kMaxVel, ch = area.getHeight() / kMaxRR;
    return { area.getX() + v * cw + 1, area.getY() + r * ch + 1, cw - 2, ch - 2 };
}

bool MatrixView::hitTestCell (juce::Point<int> p, int& v, int& r, bool& header) const
{
    auto area = getLocalBounds().toFloat();
    header = p.y < 18;
    area.removeFromTop (18); area.removeFromLeft (30);
    if (p.x < area.getX()) return false;
    v = juce::jlimit (0, kMaxVel - 1, (int) ((p.x - area.getX()) / (area.getWidth() / kMaxVel)));
    r = juce::jlimit (0, kMaxRR - 1, (int) ((p.y - area.getY()) / (area.getHeight() / kMaxRR)));
    return true;
}

void MatrixView::paint (juce::Graphics& g)
{
    const int s = selection.slot;
    auto data = proc.getSlotData (s);
    const int lo = proc.layerLo[s].load(), hi = proc.layerHi[s].load();
    const auto col = colours::slot[s];

    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    for (int v = 0; v < kMaxVel; ++v)
    {
        auto c = cellRect (v, 0);
        const bool on = proc.layerEnabled[s][v].load() && v >= lo && v <= hi;
        g.setColour (on ? colours::text : colours::textDim.withAlpha (0.5f));
        g.drawText ("V" + juce::String (v + 1), (int) c.getX(), 0, (int) c.getWidth(), 16, juce::Justification::centred);
    }
    for (int r = 0; r < kMaxRR; ++r)
    {
        auto c = cellRect (0, r);
        g.setColour (colours::textDim);
        g.drawText ("RR" + juce::String (r + 1), 0, (int) c.getY(), 28, (int) c.getHeight(), juce::Justification::centredLeft);
    }

    for (int v = 0; v < kMaxVel; ++v)
        for (int r = 0; r < kMaxRR; ++r)
        {
            auto c = cellRect (v, r);
            const SampleCell* cell = data != nullptr ? &data->cells[v][r] : nullptr;
            const bool inRange = v >= lo && v <= hi && proc.layerEnabled[s][v].load();
            const bool enabled = proc.cellEnabled[s][v][r].load();
            if (cell != nullptr && cell->missing)
            {
                g.setColour (colours::reject.withAlpha (0.35f)); g.fillRoundedRectangle (c, 2);
                g.setColour (colours::reject); g.drawText ("?", c, juce::Justification::centred);
            }
            else if (cell != nullptr && cell->hasAudio)
            {
                float a = enabled ? (inRange ? 0.85f : 0.3f) : 0.12f;
                g.setColour (col.withAlpha (a)); g.fillRoundedRectangle (c, 2);
                if (! enabled) { g.setColour (colours::textDim); g.drawLine (c.getX() + 2, c.getBottom() - 2, c.getRight() - 2, c.getY() + 2, 1.0f); }
            }
            else
            {
                g.setColour (colours::bg); g.fillRoundedRectangle (c, 2);
            }
        }
}

void MatrixView::mouseDown (const juce::MouseEvent& e)
{
    int v = 0, r = 0; bool header = false;
    if (! hitTestCell (e.getPosition(), v, r, header)) return;
    const int s = selection.slot;
    if (header)
    {
        proc.layerEnabled[s][v] = ! proc.layerEnabled[s][v].load();
        proc.presetDirty = true;
    }
    else if (e.mods.isAltDown() || e.mods.isCommandDown())
    {
        proc.cellEnabled[s][v][r] = ! proc.cellEnabled[s][v][r].load();
        proc.presetDirty = true;
    }
    else
    {
        proc.auditionCell (s, v, r);
    }
    repaint();
}

void MatrixView::mouseDoubleClick (const juce::MouseEvent& e)
{
    int v = 0, r = 0; bool header = false;
    if (! hitTestCell (e.getPosition(), v, r, header) || header) return;
    const int s = selection.slot;
    proc.cellEnabled[s][v][r] = ! proc.cellEnabled[s][v][r].load();
    proc.presetDirty = true;
    repaint();
}

void MatrixView::mouseMove (const juce::MouseEvent& e)
{
    int v = 0, r = 0; bool header = false;
    if (! hitTestCell (e.getPosition(), v, r, header)) { setTooltip ({}); return; }
    if (header) { setTooltip ("Click to include or exclude velocity layer V" + juce::String (v + 1)); return; }
    auto data = proc.getSlotData (selection.slot);
    juce::String tip = "V" + juce::String (v + 1) + " RR" + juce::String (r + 1);
    if (data != nullptr)
    {
        const auto& c = data->cells[v][r];
        if (c.missing) tip << "  MISSING: " << c.name << " (use LOCATE FILES)";
        else if (c.hasAudio) tip << "  " << c.name << "  peak " << juce::String (c.peakDb, 1) << " dB";
    }
    tip << "\nClick: audition. Double-click / Alt-click: enable or disable.";
    setTooltip (tip);
}

//==============================================================================
// SamplesPanel
SamplesPanel::SamplesPanel (HitScribeProcessor& p, SlotSelection& sel)
    : proc (p), selection (sel), slotButtons (p, sel), matrix (p, sel),
      rrMode (p.apvts, pid::rrMode), rrReset (p.apvts, pid::rrReset)
{
    addAndMakeVisible (slotButtons);
    addAndMakeVisible (matrix);
    for (auto* b : { &loadFilesBtn, &loadMultiBtn, &clearBtn, &locateBtn, &prioBtn, &trimBtn })
        addAndMakeVisible (*b);
    addAndMakeVisible (rrMode); addAndMakeVisible (rrReset);
    for (auto* l : { &info, &rrLabel, &rrResetLabel, &rangeLabel })
    {
        addAndMakeVisible (*l);
        l->setFont (juce::FontOptions (11.0f, juce::Font::bold));
        l->setColour (juce::Label::textColourId, colours::textDim);
    }
    rrLabel.setText ("ROUND ROBIN", juce::dontSendNotification);
    rrResetLabel.setText ("RR RESET", juce::dontSendNotification);
    rangeLabel.setText ("ACTIVE LAYERS", juce::dontSendNotification);

    range.setSliderStyle (juce::Slider::TwoValueHorizontal);
    range.setRange (1, kMaxVel, 1);
    range.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    range.onValueChange = [this]
    {
        proc.layerLo[selection.slot] = (int) range.getMinValue() - 1;
        proc.layerHi[selection.slot] = (int) range.getMaxValue() - 1;
        proc.presetDirty = true;
        matrix.repaint();
    };
    addAndMakeVisible (range);

    loadFilesBtn.setTooltip ("Load WAV / AIFF / FLAC / MP3 files. Name them like Snare_v01_rr01.wav to place them exactly; otherwise they are arranged by loudness.");
    loadMultiBtn.setTooltip ("Choose a folder whose sub-folders are microphones (Close, OH, Room...) containing identically named files.");
    locateBtn.setTooltip ("Search a folder for files that have moved.");
    prioBtn.setTooltip ("Automatic arrangement: V fills velocity layers first, R fills round robins first.");
    trimBtn.setTooltip ("Remove leading silence when preparing samples (source files are not changed).");
    trimBtn.setClickingTogglesState (true);

    loadFilesBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Load samples", juce::File(), supportedAudioWildcards().joinIntoString (";"));
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                              [this] (const juce::FileChooser& fc)
                              {
                                  juce::StringArray paths;
                                  for (auto& f : fc.getResults()) paths.add (f.getFullPathName());
                                  if (! paths.isEmpty()) loadFiles (paths);
                              });
    };
    loadMultiBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Choose multi-mic folder", juce::File());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [this] (const juce::FileChooser& fc)
                              {
                                  auto dir = fc.getResult();
                                  if (! dir.isDirectory()) return;
                                  auto src = proc.getSlotSource (selection.slot);
                                  src.files.clear();
                                  src.multiMicFolder = dir.getFullPathName();
                                  proc.loadSlot (selection.slot, src);
                                  proc.presetDirty = true;
                              });
    };
    clearBtn.onClick = [this] { proc.clearSlot (selection.slot); proc.presetDirty = true; };
    locateBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Search for missing files in...", juce::File());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [this] (const juce::FileChooser& fc)
                              {
                                  auto dir = fc.getResult();
                                  if (! dir.isDirectory()) return;
                                  auto src = proc.getSlotSource (selection.slot);
                                  const int n = relinkMissingFiles (src, dir, true);
                                  proc.loadSlot (selection.slot, src);
                                  info.setText ("Relinked " + juce::String (n) + " file(s)", juce::dontSendNotification);
                              });
    };
    prioBtn.onClick = [this]
    {
        auto src = proc.getSlotSource (selection.slot);
        src.priorityRR = ! src.priorityRR;
        proc.loadSlot (selection.slot, src);
        prioBtn.setButtonText (src.priorityRR ? "AUTO: R" : "AUTO: V");
    };
    trimBtn.onClick = [this]
    {
        auto src = proc.getSlotSource (selection.slot);
        src.trim = trimBtn.getToggleState();
        proc.loadSlot (selection.slot, src);
    };

    rebuildSlotControls();
}

void SamplesPanel::rebuildSlotControls()
{
    const int s = selection.slot;
    const auto col = colours::slot[s];
    gain  = std::make_unique<Knob> (proc.apvts, pid::slot ("gain", s), "GAIN", col);
    pan   = std::make_unique<Knob> (proc.apvts, pid::slot ("pan", s), "PAN", col);
    pitch = std::make_unique<Knob> (proc.apvts, pid::slot ("pitch", s), "PITCH", col);
    curve = std::make_unique<Knob> (proc.apvts, pid::slot ("curve", s), "VEL CURVE", col);
    mute  = std::make_unique<ParamToggle> (proc.apvts, pid::slot ("mute", s), "MUTE", colours::reject);
    solo  = std::make_unique<ParamToggle> (proc.apvts, pid::slot ("solo", s), "SOLO", colours::accent);
    for (juce::Component* c : { (juce::Component*) gain.get(), (juce::Component*) pan.get(), (juce::Component*) pitch.get(),
                                (juce::Component*) curve.get(), (juce::Component*) mute.get(), (juce::Component*) solo.get() })
        addAndMakeVisible (c);
    pitch->slider.setTooltip ("Shift-drag for fine control, double-click to reset.");

    range.setMinAndMaxValues (proc.layerLo[s].load() + 1, proc.layerHi[s].load() + 1, juce::dontSendNotification);
    range.setColour (juce::Slider::trackColourId, col);
    const auto src = proc.getSlotSource (s);
    prioBtn.setButtonText (src.priorityRR ? "AUTO: R" : "AUTO: V");
    trimBtn.setToggleState (src.trim, juce::dontSendNotification);
    resized();
}

void SamplesPanel::slotChanged()
{
    rebuildSlotControls();
    slotButtons.refresh();
    matrix.repaint();
    lastVersion = 0;
    poll();
}

void SamplesPanel::poll()
{
    const auto v = proc.slotVersion.load() + (uint32_t) proc.loadsInFlight.load() * 7919u;
    if (v == lastVersion) return;
    lastVersion = v;
    slotButtons.refresh();
    matrix.repaint();
    auto data = proc.getSlotData (selection.slot);
    juce::String t;
    if (proc.loadsInFlight.load() > 0) t = "LOADING...";
    else if (data == nullptr || data->isEmpty()) t = "Drop samples or a multi-mic folder here";
    else
    {
        int cells = 0, layers = 0;
        for (int vv = 0; vv < kMaxVel; ++vv) { if (data->layerHasAudio (vv)) ++layers; for (int r = 0; r < kMaxRR; ++r) cells += data->cells[vv][r].hasAudio ? 1 : 0; }
        t << cells << " samples, " << layers << " layers";
        if (data->multiMic) t << ", mics: " << data->micNames.joinIntoString (" / ");
        if (data->numMissing > 0) t << "  |  " << data->numMissing << " MISSING";
    }
    info.setText (t, juce::dontSendNotification);
}

void SamplesPanel::loadFiles (const juce::StringArray& files)
{
    auto src = proc.getSlotSource (selection.slot);
    src.files.clear();
    src.multiMicFolder.clear();

    if (files.size() == 1 && juce::File (files[0]).isDirectory())
    {
        const juce::File dir (files[0]);
        bool hasMicDirs = false;
        for (const auto& e : juce::RangedDirectoryIterator (dir, false, "*", juce::File::findDirectories))
        {
            for (const auto& f : juce::RangedDirectoryIterator (e.getFile(), false, "*", juce::File::findFiles))
                if (isSupportedAudioFile (f.getFile())) { hasMicDirs = true; break; }
            if (hasMicDirs) break;
        }
        if (hasMicDirs) src.multiMicFolder = dir.getFullPathName();
        else
            for (const auto& f : juce::RangedDirectoryIterator (dir, false, "*", juce::File::findFiles))
                if (isSupportedAudioFile (f.getFile())) src.files.add (f.getFile().getFullPathName());
        src.files.sort (true);
    }
    else
    {
        for (auto& f : files)
            if (isSupportedAudioFile (juce::File (f))) src.files.add (f);
    }
    if (src.isEmpty()) { info.setText ("No supported audio files found", juce::dontSendNotification); return; }
    proc.loadSlot (selection.slot, src);
    proc.presetDirty = true;
}

void SamplesPanel::filesDropped (const juce::StringArray& files, int, int)
{
    dragOver = false;
    loadFiles (files);
    repaint();
}

void SamplesPanel::paint (juce::Graphics& g)
{
    if (dragOver)
    {
        g.setColour (colours::slot[selection.slot].withAlpha (0.15f));
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (2), 6);
        g.setColour (colours::slot[selection.slot]);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (2), 6, 2);
    }
}

void SamplesPanel::resized()
{
    auto r = getLocalBounds().reduced (10);
    auto top = r.removeFromTop (28);
    slotButtons.setBounds (top.removeFromLeft (560));
    top.removeFromLeft (12);
    info.setBounds (top);
    r.removeFromTop (8);

    auto left = r.removeFromLeft (330);
    auto knobs = left.removeFromTop (92);
    const int kw = knobs.getWidth() / 4;
    if (gain)  gain->setBounds (knobs.removeFromLeft (kw));
    if (pan)   pan->setBounds (knobs.removeFromLeft (kw));
    if (pitch) pitch->setBounds (knobs.removeFromLeft (kw));
    if (curve) curve->setBounds (knobs);
    left.removeFromTop (6);
    auto ms = left.removeFromTop (24);
    if (mute) mute->setBounds (ms.removeFromLeft (80));
    ms.removeFromLeft (6);
    if (solo) solo->setBounds (ms.removeFromLeft (80));
    left.removeFromTop (10);

    auto rr = left.removeFromTop (16);
    rrLabel.setBounds (rr.removeFromLeft (160)); rrResetLabel.setBounds (rr);
    auto rrc = left.removeFromTop (24);
    rrMode.setBounds (rrc.removeFromLeft (150)); rrc.removeFromLeft (10); rrReset.setBounds (rrc.removeFromLeft (150));
    left.removeFromTop (12);

    auto b1 = left.removeFromTop (26);
    loadFilesBtn.setBounds (b1.removeFromLeft (160)); b1.removeFromLeft (10); loadMultiBtn.setBounds (b1.removeFromLeft (160));
    left.removeFromTop (6);
    auto b2 = left.removeFromTop (26);
    const int bw = (b2.getWidth() - 30) / 4;
    clearBtn.setBounds (b2.removeFromLeft (bw)); b2.removeFromLeft (10);
    locateBtn.setBounds (b2.removeFromLeft (bw)); b2.removeFromLeft (10);
    prioBtn.setBounds (b2.removeFromLeft (bw)); b2.removeFromLeft (10);
    trimBtn.setBounds (b2);

    r.removeFromLeft (16);
    auto rangeRow = r.removeFromBottom (22);
    rangeLabel.setBounds (rangeRow.removeFromLeft (110));
    range.setBounds (rangeRow.withTrimmedLeft (20));
    r.removeFromBottom (4);
    matrix.setBounds (r);
}

//==============================================================================
// ArticulationPanel
ArticulationPanel::ArticulationPanel (HitScribeProcessor& p) : proc (p), mode (p.apvts, pid::artMode)
{
    addAndMakeVisible (mode);
    addAndMakeVisible (modeLabel); addAndMakeVisible (curLabel);
    modeLabel.setText ("ARTICULATION", juce::dontSendNotification);
    modeLabel.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    modeLabel.setColour (juce::Label::textColourId, colours::textDim);
    curLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));

    for (int s = 0; s < kNumSlots; ++s)
    {
        auto& vr = velRange[s];
        vr.setSliderStyle (juce::Slider::TwoValueHorizontal);
        vr.setRange (1, 127, 1);
        vr.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        vr.setColour (juce::Slider::trackColourId, colours::slot[s]);
        vr.onValueChange = [this, s] { proc.artVelLo[s] = (int) velRange[s].getMinValue(); proc.artVelHi[s] = (int) velRange[s].getMaxValue(); proc.presetDirty = true; repaint(); };
        addAndMakeVisible (vr);

        auto& kn = keyNote[s];
        kn.setSliderStyle (juce::Slider::IncDecButtons);
        kn.setRange (0, 127, 1);
        kn.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 70, 20);
        kn.textFromValueFunction = [] (double v) { return juce::MidiMessage::getMidiNoteName ((int) v, true, true, 3); };
        kn.onValueChange = [this, s] { proc.artKeyNotes[s] = (int) keyNote[s].getValue(); proc.presetDirty = true; };
        addAndMakeVisible (kn);

        auto& lk = learnKey[s];
        lk.setButtonText ("LEARN");
        lk.onClick = [this, s] { proc.artLearnKey = s; };
        addAndMakeVisible (lk);

        auto& sn = slotNote[s];
        sn.setSliderStyle (juce::Slider::IncDecButtons);
        sn.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 80, 20);
        noteAtts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, pid::slot ("note", s), sn));
        sn.textFromValueFunction = [] (double v) { return midiNoteName ((int) v); };
        sn.updateText();
        addAndMakeVisible (sn);

        for (int t = 0; t < kNumSlots; ++t)
        {
            auto& c = chokeCell[s][t];
            c.setClickingTogglesState (true);
            c.setColour (juce::TextButton::buttonOnColourId, colours::reject);
            c.setTooltip ("A new hit on slot " + juce::String (s + 1) + " stops the tail of slot " + juce::String (t + 1));
            c.onClick = [this, s, t] { proc.chokeMatrix[s][t] = chokeCell[s][t].getToggleState(); proc.presetDirty = true; };
            addAndMakeVisible (c);
        }
    }
    addAndMakeVisible (mapFull);
    mapFull.onClick = [this] { proc.artMapFull = mapFull.getToggleState(); proc.presetDirty = true; };

    source.addItemList ({ "SUSTAIN (CC64)", "MOD WHEEL", "PITCH BEND", "CUSTOM CC", "PRESSURE", "NOTE VELOCITY", "KEYBOARD NOTES" }, 1);
    source.onChange = [this] { proc.artMidiSource = source.getSelectedItemIndex(); proc.presetDirty = true; };
    channel.addItem ("OMNI", 1);
    for (int c = 1; c <= 16; ++c) channel.addItem ("CH " + juce::String (c), c + 1);
    channel.onChange = [this] { proc.artMidiChannel = channel.getSelectedId() - 1; proc.presetDirty = true; };
    for (int s = 0; s < kNumSlots; ++s) initial.addItem ("START: SLOT " + juce::String (s + 1), s + 1);
    initial.onChange = [this] { proc.artInitial = initial.getSelectedId() - 1; proc.presetDirty = true; };
    for (auto* c : { &source, &channel, &initial }) addAndMakeVisible (*c);

    ccNumber.setSliderStyle (juce::Slider::IncDecButtons);
    ccNumber.setRange (0, 127, 1);
    ccNumber.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 50, 20);
    ccNumber.textFromValueFunction = [] (double v) { return "CC " + juce::String ((int) v); };
    ccNumber.onValueChange = [this] { proc.artMidiCC = (int) ccNumber.getValue(); proc.presetDirty = true; };
    addAndMakeVisible (ccNumber);
    learnCC.onClick = [this] { proc.artLearnCC = true; };
    addAndMakeVisible (learnCC);

    hysteresis.setSliderStyle (juce::Slider::LinearHorizontal);
    hysteresis.setRange (0, 20, 0.5);
    hysteresis.setTextValueSuffix (" % HYST");
    hysteresis.setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 18);
    hysteresis.setColour (juce::Slider::trackColourId, colours::accent);
    hysteresis.onValueChange = [this] { proc.artHysteresis = (float) hysteresis.getValue() * 0.01f; proc.presetDirty = true; };
    addAndMakeVisible (hysteresis);

    latch.onClick = [this] { proc.artLatch = latch.getToggleState(); proc.presetDirty = true; };
    invert.onClick = [this] { proc.artInvert = invert.getToggleState(); proc.presetDirty = true; };
    for (auto* b : { &latch, &invert, &computerKeys }) addAndMakeVisible (*b);
    computerKeys.setTooltip ("Play articulation notes from the computer keyboard: A W S E D F T G Y H U J K O L P ;  ");

    octaveSlider.setSliderStyle (juce::Slider::IncDecButtons);
    octaveSlider.setRange (-1, 8, 1);
    octaveSlider.setValue (2);
    octaveSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 60, 20);
    octaveSlider.textFromValueFunction = [] (double v) { return "OCT " + juce::String ((int) v); };
    octaveSlider.updateText();
    addAndMakeVisible (octaveSlider);

    dawSlot = std::make_unique<Knob> (proc.apvts, pid::artSlot, "DAW SLOT");
    addAndMakeVisible (*dawSlot);
    chokeOn = std::make_unique<ParamToggle> (proc.apvts, pid::choke, "CHOKE", colours::reject);
    chokeFade = std::make_unique<Knob> (proc.apvts, pid::chokeFade, "FADE", colours::reject);
    addAndMakeVisible (*chokeOn); addAndMakeVisible (*chokeFade);
    chokeReset.setTooltip ("Restore the default 8 ms fade");
    chokeReset.onClick = [this] { if (auto* p = proc.apvts.getParameter (pid::chokeFade)) p->setValueNotifyingHost (p->convertTo0to1 (8.0f)); };
    addAndMakeVisible (chokeReset);

    refreshFromProcessor();
}

void ArticulationPanel::refreshFromProcessor()
{
    for (int s = 0; s < kNumSlots; ++s)
    {
        velRange[s].setMinAndMaxValues (proc.artVelLo[s].load(), proc.artVelHi[s].load(), juce::dontSendNotification);
        keyNote[s].setValue (proc.artKeyNotes[s].load(), juce::dontSendNotification);
        for (int t = 0; t < kNumSlots; ++t)
        {
            chokeCell[s][t].setToggleState (proc.chokeMatrix[s][t].load(), juce::dontSendNotification);
            chokeCell[s][t].setButtonText (juce::String (s + 1) + juce::String::fromUTF8 ("\xe2\x86\x92") + juce::String (t + 1));
        }
    }
    mapFull.setToggleState (proc.artMapFull.load(), juce::dontSendNotification);
    source.setSelectedItemIndex (proc.artMidiSource.load(), juce::dontSendNotification);
    channel.setSelectedId (proc.artMidiChannel.load() + 1, juce::dontSendNotification);
    initial.setSelectedId (proc.artInitial.load() + 1, juce::dontSendNotification);
    ccNumber.setValue (proc.artMidiCC.load(), juce::dontSendNotification);
    hysteresis.setValue (proc.artHysteresis.load() * 100.0, juce::dontSendNotification);
    latch.setToggleState (proc.artLatch.load(), juce::dontSendNotification);
    invert.setToggleState (proc.artInvert.load(), juce::dontSendNotification);
}

void ArticulationPanel::poll()
{
    if (proc.stateVersion.load() != seenState) { seenState = proc.stateVersion.load(); refreshFromProcessor(); }
    // reflect learned values
    if (proc.artLearnKey.load() < 0)
        for (int s = 0; s < kNumSlots; ++s)
            if ((int) keyNote[s].getValue() != proc.artKeyNotes[s].load()) keyNote[s].setValue (proc.artKeyNotes[s].load(), juce::dontSendNotification);
    if (! proc.artLearnCC.load() && (int) ccNumber.getValue() != proc.artMidiCC.load())
    {
        ccNumber.setValue (proc.artMidiCC.load(), juce::dontSendNotification);
        source.setSelectedItemIndex (proc.artMidiSource.load(), juce::dontSendNotification);
    }
    learnCC.setToggleState (proc.artLearnCC.load(), juce::dontSendNotification);
    for (int s = 0; s < kNumSlots; ++s) learnKey[s].setToggleState (proc.artLearnKey.load() == s, juce::dontSendNotification);

    const int art = proc.currentArt.load();
    const auto modeIdx = (int) proc.apvts.getRawParameterValue (pid::artMode)->load();
    curLabel.setText (modeIdx == 0 ? "ART OFF: all slots layer" : "ACTIVE: SLOT " + juce::String (art + 1), juce::dontSendNotification);
    curLabel.setColour (juce::Label::textColourId, modeIdx == 0 ? colours::textDim : colours::slot[art]);
    const bool midiMode = modeIdx == 2, velMode = modeIdx == 1;
    for (auto& v : velRange) v.setEnabled (velMode);
    mapFull.setEnabled (velMode);
    for (juce::Component* c : { (juce::Component*) &source, (juce::Component*) &channel, (juce::Component*) &initial, (juce::Component*) &ccNumber,
                                (juce::Component*) &learnCC, (juce::Component*) &latch, (juce::Component*) &invert, (juce::Component*) &hysteresis })
        c->setEnabled (midiMode);
    dawSlot->setEnabled (modeIdx == 3);
}

void ArticulationPanel::paint (juce::Graphics& g)
{
    for (auto a : { velArea, midiArea, chokeArea, notesArea }) drawPanel (g, a);
    drawSectionTitle (g, velArea.reduced (10, 4).removeFromTop (18), "VELOCITY ZONES");
    drawSectionTitle (g, midiArea.reduced (10, 4).removeFromTop (18), "MIDI CONTROL");
    drawSectionTitle (g, chokeArea.reduced (10, 4).removeFromTop (18), "CHOKE  (HIT FROM ROW, STOPS COLUMN)");
    drawSectionTitle (g, notesArea.reduced (10, 4).removeFromTop (18), "SLOT OUTPUT NOTES");

    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    for (int s = 0; s < kNumSlots; ++s)
    {
        auto b = velRange[s].getBounds();
        g.setColour (colours::slot[s]);
        g.drawText (juce::String (s + 1), b.getX() - 18, b.getY(), 14, b.getHeight(), juce::Justification::centred);
        g.setColour (colours::textDim);
        g.drawText (juce::String (proc.artVelLo[s].load()) + "-" + juce::String (proc.artVelHi[s].load()),
                    b.getRight() + 2, b.getY(), 50, b.getHeight(), juce::Justification::centredLeft);
        auto k = keyNote[s].getBounds();
        g.setColour (colours::slot[s]);
        g.drawText ("KEY " + juce::String (s + 1), k.getX() - 44, k.getY(), 42, k.getHeight(), juce::Justification::centredLeft);
        auto n = slotNote[s].getBounds();
        g.drawText ("SLOT " + juce::String (s + 1), n.getX() - 50, n.getY(), 48, n.getHeight(), juce::Justification::centredLeft);
    }
}

void ArticulationPanel::resized()
{
    auto r = getLocalBounds().reduced (10);
    auto top = r.removeFromTop (26);
    modeLabel.setBounds (top.removeFromLeft (100));
    mode.setBounds (top.removeFromLeft (140));
    top.removeFromLeft (20);
    curLabel.setBounds (top.removeFromLeft (260));
    r.removeFromTop (8);

    const int gap = 10;
    const int w = (r.getWidth() - 3 * gap) / 4;
    velArea = r.removeFromLeft (w); r.removeFromLeft (gap);
    midiArea = r.removeFromLeft (w + 60); r.removeFromLeft (gap);
    chokeArea = r.removeFromLeft (w - 30); r.removeFromLeft (gap);
    notesArea = r;

    {
        auto a = velArea.reduced (10).withTrimmedTop (22);
        for (int s = 0; s < kNumSlots; ++s) { velRange[s].setBounds (a.removeFromTop (26).withTrimmedLeft (20).withTrimmedRight (52)); a.removeFromTop (4); }
        a.removeFromTop (6);
        mapFull.setBounds (a.removeFromTop (24));
    }
    {
        auto a = midiArea.reduced (10).withTrimmedTop (22);
        auto row = a.removeFromTop (24);
        source.setBounds (row.removeFromLeft (150)); row.removeFromLeft (6); channel.setBounds (row);
        a.removeFromTop (5);
        row = a.removeFromTop (24);
        ccNumber.setBounds (row.removeFromLeft (110)); row.removeFromLeft (6); learnCC.setBounds (row.removeFromLeft (80));
        row.removeFromLeft (6); initial.setBounds (row);
        a.removeFromTop (5);
        row = a.removeFromTop (22);
        latch.setBounds (row.removeFromLeft (80)); invert.setBounds (row.removeFromLeft (80)); hysteresis.setBounds (row);
        a.removeFromTop (6);
        for (int s = 0; s < kNumSlots; ++s)
        {
            row = a.removeFromTop (22);
            row.removeFromLeft (44);
            keyNote[s].setBounds (row.removeFromLeft (130)); row.removeFromLeft (6);
            learnKey[s].setBounds (row.removeFromLeft (60));
            a.removeFromTop (3);
        }
        a.removeFromTop (4);
        row = a.removeFromTop (22);
        computerKeys.setBounds (row.removeFromLeft (140));
        octaveSlider.setBounds (row.removeFromLeft (110));
    }
    {
        auto a = chokeArea.reduced (10).withTrimmedTop (22);
        auto row = a.removeFromTop (24);
        chokeOn->setBounds (row.removeFromLeft (80)); row.removeFromLeft (6); chokeReset.setBounds (row.removeFromLeft (60));
        a.removeFromTop (6);
        auto grid = a.removeFromTop (std::min (a.getHeight() - 80, 4 * 30));
        const int cw = grid.getWidth() / kNumSlots, ch = grid.getHeight() / kNumSlots;
        for (int s = 0; s < kNumSlots; ++s)
            for (int t = 0; t < kNumSlots; ++t)
                chokeCell[s][t].setBounds (grid.getX() + t * cw + 1, grid.getY() + s * ch + 1, cw - 2, ch - 2);
        a.removeFromTop (6);
        chokeFade->setBounds (a.removeFromTop (76).withSizeKeepingCentre (80, 76));
    }
    {
        auto a = notesArea.reduced (10).withTrimmedTop (22);
        for (int s = 0; s < kNumSlots; ++s) { slotNote[s].setBounds (a.removeFromTop (24).withTrimmedLeft (50)); a.removeFromTop (4); }
        a.removeFromTop (8);
        dawSlot->setBounds (a.removeFromTop (80).withSizeKeepingCentre (90, 80));
    }
}

//==============================================================================
// Capture
void CaptureView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (colours::bg); g.fillRoundedRectangle (r, 4);
    if (hits.empty())
    {
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("Enable capture and play: detected hits appear here", r, juce::Justification::centred);
        return;
    }
    const bool ppq = hits.front().hasPpq;
    auto t = [&] (const CapturedHit& h) { return ppq ? h.ppq : h.seconds; };
    double t0 = t (hits.front()), t1 = t0;
    for (auto& h : hits) { t0 = std::min (t0, t (h)); t1 = std::max (t1, t (h)); }
    if (t1 - t0 < 1e-6) t1 = t0 + 1;
    r = r.reduced (8);

    // bar lines when musical time is known
    if (ppq)
    {
        const double barLen = hits.front().tsNum * 4.0 / std::max (1, hits.front().tsDen);
        g.setColour (colours::outline);
        for (double b = std::floor (t0 / barLen) * barLen; b <= t1; b += barLen)
        {
            const float x = r.getX() + (float) ((b - t0) / (t1 - t0)) * r.getWidth();
            if (x >= r.getX()) g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        }
    }
    for (auto& h : hits)
    {
        const float x = r.getX() + (float) ((t (h) - t0) / (t1 - t0)) * r.getWidth();
        const float hgt = r.getHeight() * (float) h.velocity / 127.0f;
        g.setColour (colours::hit);
        g.fillRect (x - 1.0f, r.getBottom() - hgt, 2.0f, hgt);
    }
}

void DragMidiArea::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1);
    g.setColour (colours::accent.withAlpha (dragging ? 0.35f : 0.15f));
    g.fillRoundedRectangle (r, 6);
    g.setColour (colours::accent);
    const float dash[] = { 5.0f, 4.0f };
    juce::Path p; p.addRoundedRectangle (r, 6);
    juce::Path d; juce::PathStrokeType (1.5f).createDashedStroke (d, p, dash, 2);
    g.fillPath (d);
    auto top = r.withTrimmedBottom (r.getHeight() * 0.5f), bottom = r.withTrimmedTop (r.getHeight() * 0.5f);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText ("DRAG MIDI", top.withTrimmedBottom (4), juce::Justification::centredBottom);
    g.setFont (juce::FontOptions (11.0f));
    g.setColour (colours::text);
    g.drawText (status.isEmpty() ? "drag onto a DAW track" : status, bottom.withTrimmedTop (6), juce::Justification::centredTop);
}

void DragMidiArea::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    auto hits = proc.getCapturedHits();
    if (hits.empty()) { status = "nothing captured yet"; repaint(); return; }
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("HitScribe");
    dir.createDirectory();
    auto file = dir.getChildFile ("HitScribe Capture " + juce::Time::getCurrentTime().formatted ("%H%M%S") + ".mid");
    int firstBar = 1;
    if (! writeCaptureMidi (hits, proc.getCaptureExportOptions(), file, firstBar)) { status = "could not write file"; repaint(); return; }
    status = proc.captureFromSongStart.load() ? "aligned to song start" : "place at bar " + juce::String (firstBar);
    dragging = true;
    repaint();
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this, [this] { dragging = false; repaint(); });
}

CapturePanel::CapturePanel (HitScribeProcessor& p) : proc (p), velSrc (p.apvts, pid::capVel), dragArea (p)
{
    enable = std::make_unique<ParamToggle> (proc.apvts, pid::capture, "CAPTURE", colours::reject);
    note = std::make_unique<Knob> (proc.apvts, pid::capNote, "NOTE");
    channel = std::make_unique<Knob> (proc.apvts, pid::capCh, "CHANNEL");
    length = std::make_unique<Knob> (proc.apvts, pid::capLen, "LENGTH");
    note->slider.textFromValueFunction = [] (double v) { return juce::MidiMessage::getMidiNoteName ((int) v, true, true, 3); };
    note->slider.updateText();
    for (juce::Component* c : { (juce::Component*) enable.get(), (juce::Component*) note.get(), (juce::Component*) channel.get(),
                                (juce::Component*) length.get(), (juce::Component*) &velSrc, (juce::Component*) &velLabel,
                                (juce::Component*) &countLabel, (juce::Component*) &songStart, (juce::Component*) &review,
                                (juce::Component*) &saveBtn, (juce::Component*) &clearBtn, (juce::Component*) &view, (juce::Component*) &dragArea })
        addAndMakeVisible (c);
    velLabel.setText ("VELOCITY SOURCE", juce::dontSendNotification);
    velLabel.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    velLabel.setColour (juce::Label::textColourId, colours::textDim);
    countLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    songStart.setTooltip ("Off: the clip starts at the bar of the first hit. On: notes keep their absolute song position.");
    songStart.setToggleState (proc.captureFromSongStart.load(), juce::dontSendNotification);
    songStart.onClick = [this] { proc.captureFromSongStart = songStart.getToggleState(); };
    review.onClick = [this] { view.setHits (proc.getCapturedHits()); };
    clearBtn.onClick = [this] { proc.clearCapture(); view.setHits ({}); dragArea.status.clear(); dragArea.repaint(); };
    saveBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Save captured MIDI", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("HitScribe Capture.mid"), "*.mid");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& fc)
                              {
                                  auto f = fc.getResult();
                                  if (f == juce::File()) return;
                                  int bar = 1;
                                  writeCaptureMidi (proc.getCapturedHits(), proc.getCaptureExportOptions(), f.withFileExtension (".mid"), bar);
                              });
    };
}

void CapturePanel::poll()
{
    const int c = proc.captureCount.load();
    if (c != lastCount)
    {
        lastCount = c;
        countLabel.setText (juce::String (c) + " hits captured", juce::dontSendNotification);
        view.setHits (proc.getCapturedHits());
    }
    const bool on = proc.apvts.getRawParameterValue (pid::capture)->load() > 0.5f;
    countLabel.setColour (juce::Label::textColourId, on ? colours::reject : colours::text);
}

void CapturePanel::paint (juce::Graphics&) {}

void CapturePanel::resized()
{
    auto r = getLocalBounds().reduced (10);
    auto left = r.removeFromLeft (330);
    auto row = left.removeFromTop (28);
    enable->setBounds (row.removeFromLeft (110)); row.removeFromLeft (10);
    countLabel.setBounds (row);
    left.removeFromTop (8);
    auto knobs = left.removeFromTop (88);
    const int kw = knobs.getWidth() / 3;
    note->setBounds (knobs.removeFromLeft (kw)); channel->setBounds (knobs.removeFromLeft (kw)); length->setBounds (knobs);
    left.removeFromTop (6);
    velLabel.setBounds (left.removeFromTop (16));
    velSrc.setBounds (left.removeFromTop (24).removeFromLeft (200));
    left.removeFromTop (6);
    songStart.setBounds (left.removeFromTop (24));
    left.removeFromTop (8);
    row = left.removeFromTop (26);
    review.setBounds (row.removeFromLeft (110)); row.removeFromLeft (8);
    saveBtn.setBounds (row.removeFromLeft (100)); row.removeFromLeft (8);
    clearBtn.setBounds (row.removeFromLeft (80));

    r.removeFromLeft (14);
    auto drag = r.removeFromRight (180);
    dragArea.setBounds (drag.withSizeKeepingCentre (180, std::min (drag.getHeight(), 140)));
    r.removeFromRight (14);
    view.setBounds (r);
}

//==============================================================================
// MIDI Out
MidiOutPanel::MidiOutPanel (HitScribeProcessor& p) : proc (p), mode (p.apvts, pid::midiOutMode), velSrc (p.apvts, pid::midiOutVel)
{
    enable = std::make_unique<ParamToggle> (proc.apvts, pid::midiOut, "MIDI OUT", colours::hit);
    useCap = std::make_unique<ParamToggle> (proc.apvts, pid::useCapSettings, "USE CAPTURE SETTINGS");
    samplePlay = std::make_unique<ParamToggle> (proc.apvts, pid::samplePlay, "SAMPLE PLAYBACK");
    channel = std::make_unique<Knob> (proc.apvts, pid::midiOutCh, "CHANNEL", colours::hit);
    note = std::make_unique<Knob> (proc.apvts, pid::midiOutNote, "NOTE", colours::hit);
    length = std::make_unique<Knob> (proc.apvts, pid::midiOutLen, "LENGTH", colours::hit);
    note->slider.textFromValueFunction = [] (double v) { return juce::MidiMessage::getMidiNoteName ((int) v, true, true, 3); };
    note->slider.updateText();
    for (juce::Component* c : { (juce::Component*) enable.get(), (juce::Component*) useCap.get(), (juce::Component*) samplePlay.get(),
                                (juce::Component*) channel.get(), (juce::Component*) note.get(), (juce::Component*) length.get(),
                                (juce::Component*) &mode, (juce::Component*) &velSrc, (juce::Component*) &test, (juce::Component*) &panic,
                                (juce::Component*) &modeLabel, (juce::Component*) &velLabel, (juce::Component*) &hint })
        addAndMakeVisible (c);
    for (auto* l : { &modeLabel, &velLabel })
    {
        l->setFont (juce::FontOptions (11.0f, juce::Font::bold));
        l->setColour (juce::Label::textColourId, colours::textDim);
    }
    modeLabel.setText ("NOTE MAPPING", juce::dontSendNotification);
    velLabel.setText ("VELOCITY SOURCE", juce::dontSendNotification);
    hint.setFont (juce::FontOptions (12.0f));
    hint.setColour (juce::Label::textColourId, colours::textDim);
    hint.setJustificationType (juce::Justification::topLeft);
    hint.setText ("Sends each accepted hit as a MIDI note to another instrument, in time with the audio.\n"
                  "Route this track's MIDI output to an instrument track in your DAW (e.g. Reaper, Cubase, Studio One, Bitwig).\n"
                  "BY ARTICULATION uses the four slot notes set on the Articulation page.\n"
                  "SAMPLE PLAYBACK off silences the samples but keeps the dry signal (MIX).\n"
                  "MIDI Out works without loading any samples.", juce::dontSendNotification);
    test.onClick = [this] { proc.sendTestNote(); };
    panic.onClick = [this] { proc.panic(); };
    panic.setColour (juce::TextButton::buttonColourId, colours::reject.withAlpha (0.4f));
}

void MidiOutPanel::poll()
{
    const bool cap = proc.apvts.getRawParameterValue (pid::useCapSettings)->load() > 0.5f;
    channel->setEnabled (! cap); note->setEnabled (! cap); length->setEnabled (! cap); velSrc.setEnabled (! cap);
}

void MidiOutPanel::paint (juce::Graphics&) {}

void MidiOutPanel::resized()
{
    auto r = getLocalBounds().reduced (10);
    auto left = r.removeFromLeft (520);
    auto row = left.removeFromTop (28);
    enable->setBounds (row.removeFromLeft (110)); row.removeFromLeft (10);
    useCap->setBounds (row.removeFromLeft (180)); row.removeFromLeft (10);
    samplePlay->setBounds (row.removeFromLeft (150));
    left.removeFromTop (10);
    auto knobs = left.removeFromTop (88);
    const int kw = 100;
    channel->setBounds (knobs.removeFromLeft (kw)); note->setBounds (knobs.removeFromLeft (kw)); length->setBounds (knobs.removeFromLeft (kw));
    left.removeFromTop (8);
    auto lbl = left.removeFromTop (16);
    modeLabel.setBounds (lbl.removeFromLeft (200)); lbl.removeFromLeft (10); velLabel.setBounds (lbl.removeFromLeft (200));
    row = left.removeFromTop (24);
    mode.setBounds (row.removeFromLeft (200)); row.removeFromLeft (10); velSrc.setBounds (row.removeFromLeft (200));
    left.removeFromTop (12);
    row = left.removeFromTop (28);
    test.setBounds (row.removeFromLeft (110)); row.removeFromLeft (10); panic.setBounds (row.removeFromLeft (90));
    r.removeFromLeft (20);
    hint.setBounds (r);
}

//==============================================================================
// Focus & Link
FocusLinkPanel::FocusLinkPanel (HitScribeProcessor& p) : proc (p)
{
    focusOn = std::make_unique<ParamToggle> (proc.apvts, pid::focus, "FOCUS", colours::accent);
    linkOn = std::make_unique<ParamToggle> (proc.apvts, pid::link, "LINK", colours::link);
    focusAmt = std::make_unique<Knob> (proc.apvts, pid::focusAmt, "STRICTNESS");
    linkAmt = std::make_unique<Knob> (proc.apvts, pid::linkAmt, "MARGIN", colours::link);
    for (juce::Component* c : { (juce::Component*) focusOn.get(), (juce::Component*) linkOn.get(), (juce::Component*) focusAmt.get(),
                                (juce::Component*) linkAmt.get(), (juce::Component*) &autoBtn, (juce::Component*) &manualBtn,
                                (juce::Component*) &learnBtn, (juce::Component*) &clearBtn, (juce::Component*) &nameEditor,
                                (juce::Component*) &nameLabel, (juce::Component*) &peersLabel, (juce::Component*) &statusLabel,
                                (juce::Component*) &focusStatus, (juce::Component*) &noneBtn })
        addAndMakeVisible (c);

    for (auto* b : { &autoBtn, &manualBtn })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (91);
    }
    autoBtn.setToggleState (proc.focusAuto.load(), juce::dontSendNotification);
    manualBtn.setToggleState (! proc.focusAuto.load(), juce::dontSendNotification);
    autoBtn.setTooltip ("AUTO learns the drum's sound from its first strong, repeated hits.");
    manualBtn.setTooltip ("MANUAL: press LEARN, play several hits of this drum, press LEARN again.");
    autoBtn.onClick = [this] { proc.focusAuto = autoBtn.getToggleState(); proc.presetDirty = true; };
    manualBtn.onClick = [this] { proc.focusAuto = ! manualBtn.getToggleState(); proc.presetDirty = true; };
    learnBtn.setClickingTogglesState (true);
    learnBtn.setColour (juce::TextButton::buttonOnColourId, colours::reject);
    learnBtn.onClick = [this] { learnBtn.getToggleState() ? proc.startFocusLearn() : proc.stopFocusLearn(); };
    clearBtn.onClick = [this] { proc.clearFocusProfile(); learnBtn.setToggleState (false, juce::dontSendNotification); };

    nameLabel.setText ("THIS TRACK'S NAME", juce::dontSendNotification);
    peersLabel.setText ("LISTEN FOR BLEED FROM", juce::dontSendNotification);
    for (auto* l : { &nameLabel, &peersLabel })
    {
        l->setFont (juce::FontOptions (11.0f, juce::Font::bold));
        l->setColour (juce::Label::textColourId, colours::textDim);
    }
    statusLabel.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    focusStatus.setFont (juce::FontOptions (12.0f));
    nameEditor.setText (proc.getInstanceName(), false);
    nameEditor.onReturnKey = [this] { proc.setInstanceName (nameEditor.getText().trim()); };
    nameEditor.onFocusLost = [this] { proc.setInstanceName (nameEditor.getText().trim()); };
    noneBtn.setTooltip ("Clear all LINK references");
    noneBtn.onClick = [this] { proc.setLinkPeers ({}); lastPeerSignature.clear(); refreshPeers(); };
}

void FocusLinkPanel::refreshPeers()
{
    auto list = LinkBus::get().listInstances();
    juce::String sig;
    for (auto& i : list) if (i.id != proc.getLinkId()) sig << i.id << ":" << i.name << "|";
    sig << proc.linkPeerNames.joinIntoString (",");
    if (sig == lastPeerSignature) return;
    lastPeerSignature = sig;

    peerButtons.clear();
    peerIds.clear();
    for (auto& i : list)
    {
        if (i.id == proc.getLinkId()) continue;
        auto* b = peerButtons.add (new juce::TextButton (i.name));
        b->setClickingTogglesState (true);
        b->setColour (juce::TextButton::buttonOnColourId, colours::link);
        b->setToggleState (proc.linkPeerNames.contains (i.name), juce::dontSendNotification);
        const auto name = i.name;
        b->onClick = [this, b, name]
        {
            auto names = proc.linkPeerNames;
            if (b->getToggleState()) names.addIfNotAlreadyThere (name); else names.removeString (name);
            proc.setLinkPeers (names);
            proc.presetDirty = true;
        };
        addAndMakeVisible (b);
        peerIds.push_back (i.id);
    }
    resized();
}

void FocusLinkPanel::poll()
{
    refreshPeers();
    if (! nameEditor.hasKeyboardFocus (true) && nameEditor.getText() != proc.getInstanceName())
        nameEditor.setText (proc.getInstanceName(), false);

    const bool studio = (int) proc.apvts.getRawParameterValue (pid::mode)->load() == 1;
    juce::String st;
    juce::Colour c = colours::textDim;
    switch (proc.linkStatus.load())
    {
        case 0: st = "LINK OFF"; break;
        case 1: st = "LINK ACTIVE"; c = colours::link; break;
        case 2: st = "WAIT: start playback so linked tracks can compare"; c = colours::accent; break;
        case 3: st = "NONE: choose at least one other drum track"; c = colours::accent; break;
        case 4: st = "LINK is not available in LIVE mode (settings kept)"; c = colours::reject; break;
        default: break;
    }
    statusLabel.setText (st, juce::dontSendNotification);
    statusLabel.setColour (juce::Label::textColourId, c);

    juce::String fs;
    if (! studio) fs = "FOCUS needs STUDIO mode (settings kept).";
    else if (proc.focusLearning.load()) fs = "LEARNING... " + juce::String (proc.focusLearnCount.load()) + " hits";
    else if (proc.focusHasProfile.load())
    {
        fs = "Profile learned.";
        if (proc.lastMatch.load() >= 0) fs << "  Last hit match: " << juce::String ((int) proc.lastMatch.load()) << "%";
    }
    else fs = proc.focusAuto.load() ? "AUTO: play the drum, learning from strong hits (" + juce::String (proc.focusLearnCount.load()) + "/8)"
                                    : "No profile yet. Press LEARN and play a few hits.";
    focusStatus.setText (fs, juce::dontSendNotification);
    learnBtn.setEnabled (! proc.focusAuto.load() || proc.focusLearning.load());
    learnBtn.setToggleState (proc.focusLearning.load(), juce::dontSendNotification);
    autoBtn.setToggleState (proc.focusAuto.load(), juce::dontSendNotification);
    manualBtn.setToggleState (! proc.focusAuto.load(), juce::dontSendNotification);
    repaint (fpArea);
}

void FocusLinkPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().reduced (10);
    auto left = r.removeFromLeft (r.getWidth() / 2 - 5);
    r.removeFromLeft (10);
    drawPanel (g, left); drawPanel (g, r);
    drawSectionTitle (g, left.reduced (10, 4).removeFromTop (18), "FOCUS: ignore sounds that don't match this drum");
    drawSectionTitle (g, r.reduced (10, 4).removeFromTop (18), "LINK: reject bleed that is louder on another drum's track");

    // fingerprint display
    auto a = fpArea.toFloat();
    g.setColour (colours::bg); g.fillRoundedRectangle (a, 4);
    a = a.reduced (6);
    const float bw = a.getWidth() / kNumBands;
    auto y = [&] (float db) { return juce::jmap (juce::jlimit (-30.0f, 30.0f, db), -30.0f, 30.0f, a.getBottom(), a.getY()); };
    if (proc.focusHasProfile.load())
        for (int b = 0; b < kNumBands; ++b)
        {
            const float v = proc.focusProfile[(size_t) b].load();
            g.setColour (colours::accent.withAlpha (0.55f));
            const float y0 = y (0), y1 = y (v);
            g.fillRect (a.getX() + b * bw + 1, std::min (y0, y1), bw - 2, std::abs (y1 - y0));
        }
    juce::Path p;
    for (int b = 0; b < kNumBands; ++b)
    {
        const float px = a.getX() + (b + 0.5f) * bw, py = y (proc.lastFingerprint[(size_t) b].load());
        b == 0 ? p.startNewSubPath (px, py) : p.lineTo (px, py);
    }
    g.setColour (colours::hit);
    g.strokePath (p, juce::PathStrokeType (1.5f));
    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (9.5f));
    g.drawText ("LOW", fpArea.reduced (6, 2), juce::Justification::bottomLeft);
    g.drawText ("HIGH", fpArea.reduced (6, 2), juce::Justification::bottomRight);
    g.drawText ("bars: learned profile   line: last hit", fpArea.reduced (6, 2), juce::Justification::topRight);
}

void FocusLinkPanel::resized()
{
    auto r = getLocalBounds().reduced (10);
    auto left = r.removeFromLeft (r.getWidth() / 2 - 5).reduced (10).withTrimmedTop (22);
    r.removeFromLeft (10);
    auto right = r.reduced (10).withTrimmedTop (22);

    auto row = left.removeFromTop (26);
    focusOn->setBounds (row.removeFromLeft (80)); row.removeFromLeft (10);
    autoBtn.setBounds (row.removeFromLeft (70)); row.removeFromLeft (4);
    manualBtn.setBounds (row.removeFromLeft (80)); row.removeFromLeft (10);
    learnBtn.setBounds (row.removeFromLeft (70)); row.removeFromLeft (10);
    clearBtn.setBounds (row.removeFromLeft (110));
    left.removeFromTop (6);
    auto body = left;
    focusAmt->setBounds (body.removeFromLeft (90).removeFromTop (88));
    body.removeFromLeft (8);
    focusStatus.setBounds (body.removeFromBottom (22));
    fpArea = body;

    row = right.removeFromTop (26);
    linkOn->setBounds (row.removeFromLeft (80)); row.removeFromLeft (10);
    statusLabel.setBounds (row);
    right.removeFromTop (6);
    auto knobCol = right.removeFromLeft (90);
    linkAmt->setBounds (knobCol.removeFromTop (88));
    right.removeFromLeft (10);
    nameLabel.setBounds (right.removeFromTop (16));
    nameEditor.setBounds (right.removeFromTop (24).removeFromLeft (220));
    right.removeFromTop (8);
    auto pl = right.removeFromTop (18);
    peersLabel.setBounds (pl.removeFromLeft (200));
    noneBtn.setBounds (pl.removeFromRight (60));
    right.removeFromTop (4);
    auto grid = right;
    const int bw = 130, bh = 24;
    int x = grid.getX(), yy = grid.getY();
    for (auto* b : peerButtons)
    {
        if (x + bw > grid.getRight()) { x = grid.getX(); yy += bh + 4; }
        b->setBounds (x, yy, bw, bh);
        x += bw + 6;
    }
}
} // namespace hs
