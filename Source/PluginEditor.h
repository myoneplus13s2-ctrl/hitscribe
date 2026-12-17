#pragma once

#include "PluginProcessor.h"
#include "ui/LookAndFeel.h"
#include "ui/Panels.h"
#include "ui/MixerPanel.h"

namespace hs
{
class HitScribeEditor : public juce::AudioProcessorEditor,
                        public juce::DragAndDropContainer,
                        private juce::Timer
{
public:
    explicit HitScribeEditor (HitScribeProcessor&);
    ~HitScribeEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool isKeyDown) override;

    static constexpr int kBaseW = 1180, kBaseH = 920;
    void pollForTest() { timerCallback(); }

private:
    void timerCallback() override;
    void showPresetMenu();
    void initPatch();
    void setScale (float s);
    void slotChanged();

    HitScribeProcessor& proc;
    HitScribeLookAndFeel lnf;
    SlotSelection selection;

    juce::Component content;   // everything, drawn at base size and scaled

    // header
    juce::TextButton presetBtn, liveBtn { "LIVE" }, studioBtn { "STUDIO" }, helpBtn { "?" };
    juce::Label linkLamp, captureLamp, midiLamp, latencyLabel;
    juce::ComboBox scaleBox;
    std::unique_ptr<juce::TooltipWindow> tooltips;

    // detection & output
    std::unique_ptr<Knob> input, threshold, depth, hold, hpf, lpf, leveling, mix, output;
    std::unique_ptr<ParamToggle> phase;
    ScopeView scope;
    LevelMeter inMeter, outMeter;

    // tabs
    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
    SamplesPanel samples;
    MixerPanel mixer;
    ArticulationPanel articulation;
    CapturePanel capture;
    MidiOutPanel midiOut;
    FocusLinkPanel focusLink;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> detectArea, outArea, headerArea;
    uint32_t lastMidiCount = 0;
    int midiFlash = 0;
    float scale = 1.0f;
    juce::Array<int> heldKeys;
    uint32_t seenState = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HitScribeEditor)
};
} // namespace hs
