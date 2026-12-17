#include "MixerPanel.h"

namespace hs
{
//==============================================================================
void EQCurve::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (colours::bg); g.fillRoundedRectangle (r, 4);
    r = r.reduced (4);
    auto xFor = [&] (double f) { return r.getX() + (float) (std::log (f / 20.0) / std::log (1000.0)) * r.getWidth(); };
    auto yFor = [&] (double db) { return juce::jmap ((float) juce::jlimit (-24.0, 24.0, db), -24.0f, 24.0f, r.getBottom(), r.getY()); };

    g.setColour (colours::outline);
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 }) g.drawVerticalLine ((int) xFor (f), r.getY(), r.getBottom());
    for (double db : { -12.0, 0.0, 12.0 }) g.drawHorizontalLine ((int) yFor (db), r.getX(), r.getRight());
    if (state == nullptr) return;

    EQDesign d;
    d.design (*state, sr);
    juce::Path p;
    for (int i = 0; i <= 200; ++i)
    {
        const double f = 20.0 * std::pow (1000.0, i / 200.0);
        const float x = xFor (f), y = yFor (d.magnitudeDb (f, sr));
        i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
    }
    g.setColour (colours::accent);
    g.strokePath (p, juce::PathStrokeType (2.0f));

    for (int b = 0; b < 4; ++b)
    {
        const int base = b * eqp::bandStride;
        if ((int) std::lround (state->get (base + eqp::bType)) == 0) continue;
        const float x = xFor (state->get (base + eqp::bFreq)), y = yFor (state->get (base + eqp::bGain));
        g.setColour (colours::text);
        g.fillEllipse (x - 4, y - 4, 8, 8);
        g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
        g.setColour (colours::bg);
        g.drawText (juce::String (b + 1), (int) x - 4, (int) y - 4, 8, 8, juce::Justification::centred);
    }
}

//==============================================================================
void InsertEditor::setTarget (int s, int m, int i)
{
    slot = s; mic = m; ins = i;
    knobs.clear(); combos.clear(); knobParam.clear(); comboParam.clear();
    removeAllChildren();
    type = 0;
    if (mic < 0 || ins < 0) { repaint(); return; }

    auto& st = proc.mixState[slot].strips[(size_t) mic].inserts[(size_t) ins];
    type = st.type.load();
    addAndMakeVisible (title);
    title.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    title.setText (insertTypeName ((InsertType) type) + "   mic " + juce::String (mic + 1) + ", insert " + juce::String (ins + 1), juce::dontSendNotification);
    if (type == 0) { repaint(); return; }

    addAndMakeVisible (bypass);
    bypass.setClickingTogglesState (true);
    bypass.setColour (juce::TextButton::buttonOnColourId, colours::reject);
    bypass.setToggleState (st.bypass.load(), juce::dontSendNotification);
    bypass.onClick = [this, &st] { st.bypass = bypass.getToggleState(); st.bump(); proc.presetDirty = true; };

    const auto& desc = getInsertParams ((InsertType) type);
    for (int pi = 0; pi < (int) desc.size(); ++pi)
    {
        const auto& d = desc[(size_t) pi];
        if (! d.choices.isEmpty())
        {
            auto* c = combos.add (new juce::ComboBox());
            c->addItemList (d.choices, 1);
            c->setSelectedItemIndex ((int) std::lround (st.get (pi)), juce::dontSendNotification);
            c->setTooltip (d.name);
            c->onChange = [this, c, pi, &st] { st.set (pi, (float) c->getSelectedItemIndex()); proc.presetDirty = true; curve.repaint(); };
            addAndMakeVisible (c);
            comboParam.push_back (pi);
        }
        else
        {
            auto* k = knobs.add (new Knob (d.name));
            k->slider.setRange (d.minV, d.maxV, 0.0);
            if (d.skewCentre > 0) k->slider.setSkewFactorFromMidPoint (d.skewCentre);
            k->slider.setTextValueSuffix (d.suffix);
            k->slider.setNumDecimalPlacesToDisplay (d.maxV - d.minV > 50 ? 0 : 1);
            k->slider.setDoubleClickReturnValue (true, d.defV);
            k->slider.setValue (st.get (pi), juce::dontSendNotification);
            k->slider.onValueChange = [this, k, pi, &st]
            {
                st.set (pi, (float) k->slider.getValue());
                // moving OUTPUT by hand turns the saturator's AUTO gain off
                if (type == (int) InsertType::Sat && pi == satp::output && st.get (satp::autoGain) > 0.5f)
                {
                    st.set (satp::autoGain, 0.0f);
                    for (size_t ci = 0; ci < comboParam.size(); ++ci)
                        if (comboParam[ci] == satp::autoGain) combos[(int) ci]->setSelectedItemIndex (0, juce::dontSendNotification);
                }
                proc.presetDirty = true;
                curve.repaint();
            };
            addAndMakeVisible (k);
            knobParam.push_back (pi);
        }
    }

    if (type == (int) InsertType::EQ)
    {
        addAndMakeVisible (curve);
        curve.setState (&st, proc.currentSampleRate.load());

        addAndMakeVisible (presets);
        presets.clear (juce::dontSendNotification);
        presets.addItemList ({ "PRESET: FLAT", "KICK: PUNCH", "SNARE: CRACK", "TOMS: CLEAN", "OVERHEADS: AIR", "ROOM: DARK" }, 1);
        presets.setSelectedItemIndex (-1, juce::dontSendNotification);
        presets.setTextWhenNothingSelected ("PRESET");
        presets.onChange = [this, &st]
        {
            applyInsertDefaults (st, InsertType::EQ);
            auto band = [&] (int b, float t, float f, float gdb, float q)
            { const int base = b * eqp::bandStride; st.p[(size_t) (base + eqp::bType)] = t; st.p[(size_t) (base + eqp::bFreq)] = f;
              st.p[(size_t) (base + eqp::bGain)] = gdb; st.p[(size_t) (base + eqp::bQ)] = q; };
            switch (presets.getSelectedItemIndex())
            {
                case 1: band (0, 2, 60, 3, 0.7f); band (1, 1, 350, -5, 1.4f); band (2, 1, 3500, 4, 1.2f); st.p[eqp::hpfFreq] = 30; st.p[eqp::hpfSlope] = 2; break;
                case 2: band (0, 1, 200, 2, 1.0f); band (1, 1, 900, -3, 1.5f); band (2, 1, 5000, 3, 1.0f); band (3, 3, 10000, 2, 0.7f); st.p[eqp::hpfFreq] = 80; st.p[eqp::hpfSlope] = 2; break;
                case 3: band (1, 1, 400, -4, 1.2f); band (2, 1, 4000, 3, 1.0f); st.p[eqp::hpfFreq] = 50; st.p[eqp::hpfSlope] = 1; break;
                case 4: band (0, 2, 200, -3, 0.7f); band (3, 3, 12000, 4, 0.7f); st.p[eqp::hpfFreq] = 120; st.p[eqp::hpfSlope] = 2; break;
                case 5: band (2, 1, 3000, -3, 0.8f); band (3, 3, 8000, -4, 0.7f); st.p[eqp::hpfFreq] = 60; st.p[eqp::hpfSlope] = 1; break;
                default: break;
            }
            st.bump();
            proc.presetDirty = true;
            const int s0 = slot, m0 = mic, i0 = ins;
            juce::MessageManager::callAsync ([this, s0, m0, i0] { setTarget (s0, m0, i0); });
        };
    }
    resized();
    repaint();
}

void InsertEditor::poll()
{
    if (type == (int) InsertType::Comp && mic >= 0) repaint();
}

void InsertEditor::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds());
    if (mic < 0 || ins < 0 || type == 0)
    {
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("Click an insert slot on a mic strip to add EQ, COMP or SAT. Right-click an insert for more options.",
                    getLocalBounds().reduced (12), juce::Justification::centred, true);
        return;
    }
    if (type == (int) InsertType::Comp)
    {
        const float gr = proc.getInsertProcessor (slot, mic, ins).gainReductionDb.load();
        auto r = getLocalBounds().reduced (12).removeFromRight (18).withTrimmedTop (30);
        g.setColour (colours::bg); g.fillRoundedRectangle (r.toFloat(), 2);
        const float h = r.getHeight() * juce::jlimit (0.0f, 1.0f, -gr / 24.0f);
        g.setColour (colours::accent); g.fillRect (r.toFloat().withHeight (h));
        g.setColour (colours::textDim); g.setFont (juce::FontOptions (9.0f));
        g.drawText ("GR", r.withY (r.getY() - 14).withHeight (12), juce::Justification::centred);
    }
}

void InsertEditor::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto top = r.removeFromTop (24);
    title.setBounds (top.removeFromLeft (260));
    bypass.setBounds (top.removeFromRight (80));
    if (type == (int) InsertType::EQ) presets.setBounds (top.removeFromRight (150).withTrimmedRight (8));
    r.removeFromTop (6);
    if (type == (int) InsertType::Comp) r.removeFromRight (26);

    if (type == (int) InsertType::EQ)
    {
        curve.setBounds (r.removeFromLeft (std::min (300, r.getWidth() / 3)));
        r.removeFromLeft (8);
        // 4 bands in columns: TYPE combo above FREQ / GAIN / Q; HPF and LPF columns at the end
        const int cols = 6;
        const int cw = r.getWidth() / cols;
        int k = 0, c = 0;
        for (int b = 0; b < 4; ++b)
        {
            auto col = juce::Rectangle<int> (r.getX() + b * cw, r.getY(), cw, r.getHeight()).reduced (3, 0);
            combos[c++]->setBounds (col.removeFromTop (22));
            col.removeFromTop (4);
            const int kw = col.getWidth() / 3;
            for (int j = 0; j < 3; ++j) knobs[k++]->setBounds (j < 2 ? col.removeFromLeft (kw) : col);
        }
        for (int f = 0; f < 2; ++f)
        {
            auto col = juce::Rectangle<int> (r.getX() + (4 + f) * cw, r.getY(), cw, r.getHeight()).reduced (3, 0);
            combos[c++]->setBounds (col.removeFromTop (22));
            col.removeFromTop (4);
            knobs[k++]->setBounds (col.withSizeKeepingCentre (std::min (col.getWidth(), 80), col.getHeight()));
        }
        return;
    }

    auto comboRow = r.removeFromTop (combos.isEmpty() ? 0 : 24);
    for (auto* c : combos) { c->setBounds (comboRow.removeFromLeft (130)); comboRow.removeFromLeft (8); }
    r.removeFromTop (6);
    const int kw = std::min (90, r.getWidth() / std::max (1, knobs.size()));
    for (auto* k : knobs) k->setBounds (r.removeFromLeft (kw).removeFromTop (std::min (r.getHeight(), 92)));
}

//==============================================================================
StripComponent::StripComponent (HitScribeProcessor& p, int s, int m, const juce::String& n, std::function<void (int, int)> onSel)
    : proc (p), slot (s), mic (m), name (n), selectInsert (std::move (onSel))
{
    auto& st = proc.mixState[slot].strips[(size_t) mic];
    for (int k = 0; k < kNumInserts; ++k)
    {
        auto& b = insertBtn[k];
        b.setTooltip ("Click: add or edit. Right-click: bypass, move, copy, remove.");
        b.onClick = [this, k] { insertMenu (k, juce::ModifierKeys::currentModifiers.isPopupMenu()); };
        addAndMakeVisible (b);
    }
    for (auto* b : { &pol, &mute, &solo }) { b->setClickingTogglesState (true); addAndMakeVisible (*b); }
    pol.setColour (juce::TextButton::buttonOnColourId, colours::link);
    mute.setColour (juce::TextButton::buttonOnColourId, colours::reject);
    solo.setColour (juce::TextButton::buttonOnColourId, colours::accent);
    pol.setTooltip ("Polarity");
    solo.setTooltip ("Solo (Ctrl/Cmd-click to solo several)");
    pol.onClick  = [this, &st] { st.polarity = pol.getToggleState(); proc.presetDirty = true; };
    mute.onClick = [this, &st] { st.mute = mute.getToggleState(); proc.presetDirty = true; };
    solo.onClick = [this, &st]
    {
        if (! juce::ModifierKeys::currentModifiers.isCommandDown() && solo.getToggleState())
            for (int i = 0; i < kMaxMics; ++i) if (i != mic) proc.mixState[slot].strips[(size_t) i].solo = false;
        st.solo = solo.getToggleState();
        proc.presetDirty = true;
        if (auto* parent = getParentComponent()) for (auto* c : parent->getChildren()) if (auto* sc = dynamic_cast<StripComponent*> (c)) sc->refresh();
    };

    pan.setSliderStyle (juce::Slider::LinearHorizontal);
    pan.setRange (-1.0, 1.0, 0.01);
    pan.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    pan.setColour (juce::Slider::trackColourId, colours::slot[slot]);
    pan.setTooltip ("Pan / stereo balance (double-click to centre)");
    pan.setDoubleClickReturnValue (true, 0.0);
    pan.setPopupDisplayEnabled (true, true, nullptr);
    pan.onValueChange = [this, &st] { st.pan = (float) pan.getValue(); proc.presetDirty = true; };
    addAndMakeVisible (pan);

    level.setSliderStyle (juce::Slider::LinearVertical);
    level.setRange (-60.0, 12.0, 0.1);
    level.setSkewFactorFromMidPoint (-6.0);
    level.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 16);
    level.setTextValueSuffix (" dB");
    level.setNumDecimalPlacesToDisplay (1);
    level.setColour (juce::Slider::trackColourId, colours::slot[slot]);
    level.setDoubleClickReturnValue (true, 0.0);
    level.onValueChange = [this, &st] { st.levelDb = level.getValue() <= -59.9 ? -100.0f : (float) level.getValue(); proc.presetDirty = true; };
    addAndMakeVisible (level);

    output.onChange = [this, &st] { st.output = output.getSelectedId() - 1; proc.presetDirty = true; refresh(); };
    addAndMakeVisible (output);
    refresh();
}

void StripComponent::refresh()
{
    auto& st = proc.mixState[slot].strips[(size_t) mic];
    for (int k = 0; k < kNumInserts; ++k)
    {
        auto& ins = st.inserts[(size_t) k];
        const auto t = (InsertType) ins.type.load();
        insertBtn[k].setButtonText (t == InsertType::None ? "+" : insertTypeName (t));
        insertBtn[k].setColour (juce::TextButton::buttonColourId, t == InsertType::None ? colours::bg
                                : (ins.bypass.load() ? colours::panelHi : colours::accent.withAlpha (0.35f)));
    }
    pol.setToggleState (st.polarity.load(), juce::dontSendNotification);
    mute.setToggleState (st.mute.load(), juce::dontSendNotification);
    solo.setToggleState (st.solo.load(), juce::dontSendNotification);
    pan.setValue (st.pan.load(), juce::dontSendNotification);
    level.setValue (std::max (-60.0f, st.levelDb.load()), juce::dontSendNotification);

    output.clear (juce::dontSendNotification);
    output.addItem ("MAIN", 1);
    for (int o = 0; o < kNumAuxOuts; ++o)
        output.addItem ("OUT " + juce::String (o + 1) + (proc.isAuxOutActive (o) ? "" : " !"), o + 2);
    output.setSelectedId (st.output.load() + 1, juce::dontSendNotification);
    output.setTooltip (st.output.load() > 0 && ! proc.isAuxOutActive (st.output.load() - 1)
                         ? "! This output is not active in the host. Enable it in your DAW's plug-in output routing."
                         : "Send this mic to MAIN or a separate DAW output");
    repaint();
}

void StripComponent::insertMenu (int k, bool rightClick)
{
    auto& st = proc.mixState[slot].strips[(size_t) mic];
    auto& ins = st.inserts[(size_t) k];
    const auto t = (InsertType) ins.type.load();
    if (t != InsertType::None && ! rightClick) { selectInsert (mic, k); return; }

    juce::PopupMenu m;
    m.addSectionHeader (t == InsertType::None ? "ADD INSERT" : insertTypeName (t));
    m.addItem (1, "EQ", true, t == InsertType::EQ);
    m.addItem (2, "COMP", true, t == InsertType::Comp);
    m.addItem (3, "SAT", true, t == InsertType::Sat);
    if (t != InsertType::None)
    {
        m.addSeparator();
        m.addItem (10, ins.bypass.load() ? "Enable" : "Bypass");
        m.addItem (11, "Move left", k > 0);
        m.addItem (12, "Move right", k < kNumInserts - 1);
        m.addItem (13, "Copy to next empty insert");
        m.addItem (14, "Remove");
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&insertBtn[k]), [this, k, &st] (int r)
    {
        auto& in = st.inserts[(size_t) k];
        auto swap = [&] (int a, int b)
        {
            InsertState tmp; tmp.copyFrom (st.inserts[(size_t) a]);
            st.inserts[(size_t) a].copyFrom (st.inserts[(size_t) b]);
            st.inserts[(size_t) b].copyFrom (tmp);
        };
        if (r >= 1 && r <= 3)      { if (in.type.load() != r) applyInsertDefaults (in, (InsertType) r); selectInsert (mic, k); }
        else if (r == 10)          { in.bypass = ! in.bypass.load(); in.bump(); }
        else if (r == 11)          { swap (k, k - 1); selectInsert (mic, k - 1); }
        else if (r == 12)          { swap (k, k + 1); selectInsert (mic, k + 1); }
        else if (r == 13)
        {
            for (int j = 0; j < kNumInserts; ++j)
                if (st.inserts[(size_t) j].type.load() == 0) { st.inserts[(size_t) j].copyFrom (in); break; }
        }
        else if (r == 14)          { in.type = 0; in.bump(); selectInsert (-1, -1); }
        if (r != 0) proc.presetDirty = true;
        refresh();
    });
}

void StripComponent::paint (juce::Graphics& g)
{
    g.setColour (colours::panelHi);
    g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (2), 4);
    g.setColour (colours::text);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawFittedText (name, getLocalBounds().reduced (4).removeFromTop (16), juce::Justification::centred, 1);
}

void StripComponent::resized()
{
    auto r = getLocalBounds().reduced (6);
    r.removeFromTop (18);
    for (auto& b : insertBtn) { b.setBounds (r.removeFromTop (20)); r.removeFromTop (2); }
    r.removeFromTop (4);
    auto row = r.removeFromTop (20);
    const int bw = row.getWidth() / 3;
    pol.setBounds (row.removeFromLeft (bw).reduced (1, 0));
    mute.setBounds (row.removeFromLeft (bw).reduced (1, 0));
    solo.setBounds (row.reduced (1, 0));
    r.removeFromTop (4);
    pan.setBounds (r.removeFromTop (18));
    output.setBounds (r.removeFromBottom (22));
    r.removeFromBottom (4);
    level.setBounds (r);
}

//==============================================================================
MixerPanel::MixerPanel (HitScribeProcessor& p, SlotSelection& sel)
    : proc (p), selection (sel), slotButtons (p, sel), editor (p)
{
    addAndMakeVisible (slotButtons);
    addAndMakeVisible (editor);
    addAndMakeVisible (master);
    addAndMakeVisible (bypassAll);
    addAndMakeVisible (resetBtn);
    addAndMakeVisible (masterLabel);
    addAndMakeVisible (emptyLabel);
    masterLabel.setText ("MASTER", juce::dontSendNotification);
    masterLabel.setJustificationType (juce::Justification::centred);
    masterLabel.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    emptyLabel.setText ("Load samples into this slot to see its mic channels.", juce::dontSendNotification);
    emptyLabel.setColour (juce::Label::textColourId, colours::textDim);
    emptyLabel.setJustificationType (juce::Justification::centred);

    master.setSliderStyle (juce::Slider::LinearVertical);
    master.setRange (-60.0, 12.0, 0.1);
    master.setSkewFactorFromMidPoint (-6.0);
    master.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 16);
    master.setTextValueSuffix (" dB");
    master.setDoubleClickReturnValue (true, 0.0);
    master.onValueChange = [this] { proc.mixState[selection.slot].masterDb = master.getValue() <= -59.9 ? -100.0f : (float) master.getValue(); proc.presetDirty = true; };

    bypassAll.setClickingTogglesState (true);
    bypassAll.setColour (juce::TextButton::buttonOnColourId, colours::reject);
    bypassAll.setTooltip ("Bypass every insert in this slot (mix and routing are kept)");
    bypassAll.onClick = [this] { proc.mixState[selection.slot].bypassAll = bypassAll.getToggleState(); proc.presetDirty = true; };
    resetBtn.onClick = [this]
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Reset mixer",
            "Reset all levels, pans, routing and inserts of slot " + juce::String (selection.slot + 1) + "?", "Reset", "Cancel", this,
            juce::ModalCallbackFunction::create ([this] (int r) { if (r == 1) { proc.resetMixer (selection.slot); slotChanged(); } }));
    };
    slotChanged();
}

void MixerPanel::rebuildStrips()
{
    strips.clear();
    auto data = proc.getSlotData (selection.slot);
    const int n = data != nullptr && ! data->isEmpty() ? data->numMics : 0;
    for (int m = 0; m < n; ++m)
    {
        auto* sc = strips.add (new StripComponent (proc, selection.slot, m, data->micNames[m],
                                                   [this] (int mic, int ins) { editor.setTarget (selection.slot, mic, ins); }));
        addAndMakeVisible (sc);
    }
    emptyLabel.setVisible (n == 0);
    resized();
}

void MixerPanel::slotChanged()
{
    slotButtons.refresh();
    const auto& ms = proc.mixState[selection.slot];
    master.setValue (std::max (-60.0f, ms.masterDb.load()), juce::dontSendNotification);
    master.setColour (juce::Slider::trackColourId, colours::slot[selection.slot]);
    bypassAll.setToggleState (ms.bypassAll.load(), juce::dontSendNotification);
    editor.setTarget (selection.slot, -1, -1);
    lastVersion = proc.slotVersion.load();
    rebuildStrips();
}

void MixerPanel::poll()
{
    if (proc.slotVersion.load() != lastVersion) slotChanged();
    editor.poll();
}

void MixerPanel::paint (juce::Graphics& g)
{
    drawPanel (g, stripArea.expanded (4));
    drawPanel (g, masterArea);
}

void MixerPanel::resized()
{
    auto r = getLocalBounds().reduced (10);
    slotButtons.setBounds (r.removeFromTop (28).removeFromLeft (560));
    r.removeFromTop (10);
    editorArea = r.removeFromBottom (190);
    editor.setBounds (editorArea);
    r.removeFromBottom (8);
    masterArea = r.removeFromRight (100);
    auto ma = masterArea.reduced (8);
    masterLabel.setBounds (ma.removeFromTop (16));
    resetBtn.setBounds (ma.removeFromBottom (22));
    ma.removeFromBottom (4);
    bypassAll.setBounds (ma.removeFromBottom (22));
    ma.removeFromBottom (4);
    master.setBounds (ma);
    r.removeFromRight (10);
    stripArea = r.reduced (4);
    emptyLabel.setBounds (stripArea);
    const int sw = strips.isEmpty() ? 90 : std::min (110, stripArea.getWidth() / strips.size());
    auto sa = stripArea;
    for (auto* s : strips) s->setBounds (sa.removeFromLeft (sw));
}
} // namespace hs
