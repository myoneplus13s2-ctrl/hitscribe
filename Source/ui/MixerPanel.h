#pragma once
#include "Panels.h"

namespace hs
{
struct InsertSelection { int mic = -1, insert = -1; };

/** Frequency response of an EQ insert. */
class EQCurve : public juce::Component
{
public:
    void setState (InsertState* s, double sampleRate) { state = s; sr = sampleRate; repaint(); }
    void paint (juce::Graphics&) override;
private:
    InsertState* state = nullptr;
    double sr = 48000.0;
};

/** Generic editor for the selected insert, built from its parameter descriptors. */
class InsertEditor : public juce::Component
{
public:
    explicit InsertEditor (HitScribeProcessor& p) : proc (p) {}
    void setTarget (int slot, int mic, int insert);
    void poll();
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    HitScribeProcessor& proc;
    int slot = 0, mic = -1, ins = -1, type = 0;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<juce::ComboBox> combos;
    std::vector<int> knobParam, comboParam;
    EQCurve curve;
    juce::TextButton bypass { "BYPASS" };
    juce::Label title;
    juce::ComboBox presets;
};

class StripComponent : public juce::Component
{
public:
    StripComponent (HitScribeProcessor& p, int slot, int mic, const juce::String& name, std::function<void (int, int)> onSelectInsert);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh();
    int micIndex() const { return mic; }
private:
    void insertMenu (int k, bool rightClick);
    HitScribeProcessor& proc;
    int slot, mic;
    juce::String name;
    std::function<void (int, int)> selectInsert;
    juce::TextButton insertBtn[kNumInserts];
    juce::TextButton pol { juce::String::fromUTF8 ("\xc3\x98") }, mute { "M" }, solo { "S" };
    juce::Slider pan, level;
    juce::ComboBox output;
};

class MixerPanel : public juce::Component
{
public:
    MixerPanel (HitScribeProcessor& p, SlotSelection& sel);
    void resized() override;
    void paint (juce::Graphics&) override;
    void slotChanged();
    void poll();
private:
    void rebuildStrips();
    HitScribeProcessor& proc;
    SlotSelection& selection;
    SlotButtons slotButtons;
    juce::OwnedArray<StripComponent> strips;
    juce::Slider master;
    juce::TextButton bypassAll { "BYPASS ALL" }, resetBtn { "RESET" };
    juce::Label masterLabel, emptyLabel;
    InsertEditor editor;
    uint32_t lastVersion = 0;
    juce::Rectangle<int> stripArea, masterArea, editorArea;
};
} // namespace hs
