#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

namespace hs
{
namespace colours
{
    const juce::Colour bg        { 0xff121418 };
    const juce::Colour panel     { 0xff1a1d23 };
    const juce::Colour panelHi   { 0xff23272f };
    const juce::Colour outline   { 0xff2e333d };
    const juce::Colour text      { 0xffd9dde4 };
    const juce::Colour textDim   { 0xff7d8592 };
    const juce::Colour accent    { 0xffffb547 };   // amber
    const juce::Colour hit       { 0xff3fd0c9 };   // teal: accepted hit
    const juce::Colour reject    { 0xffef5b5b };   // red: rejected / missing
    const juce::Colour link      { 0xff8f7bff };   // violet: link
    const juce::Colour slot[4]   { juce::Colour (0xffffb547), juce::Colour (0xff3fd0c9), juce::Colour (0xffe478c8), juce::Colour (0xff8fd14f) };
}

class HitScribeLookAndFeel : public juce::LookAndFeel_V4
{
public:
    HitScribeLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
    juce::Font getLabelFont (juce::Label&) override;
    void drawTabButton (juce::TabBarButton&, juce::Graphics&, bool over, bool down) override;
    int getTabButtonBestWidth (juce::TabBarButton&, int) override { return 118; }
    void drawTabAreaBehindFrontButton (juce::TabbedButtonBar&, juce::Graphics&, int, int) override {}
};

/** Rotary knob with caption and optional parameter attachment. */
class Knob : public juce::Component
{
public:
    Knob (const juce::String& caption, juce::Colour c = colours::accent);
    Knob (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const juce::String& caption, juce::Colour c = colours::accent);
    void resized() override;

    juce::Slider slider;
    juce::Label label;
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

/** Toggle bound to a bool parameter, drawn as a pill button. */
class ParamToggle : public juce::TextButton
{
public:
    ParamToggle (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const juce::String& text, juce::Colour on = colours::accent);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};

/** ComboBox bound to a choice parameter. */
class ParamCombo : public juce::ComboBox
{
public:
    ParamCombo (juce::AudioProcessorValueTreeState& s, const juce::String& paramId);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};

void drawSectionTitle (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title);
void drawPanel (juce::Graphics& g, juce::Rectangle<int> r);
juce::String midiNoteName (int note);
} // namespace hs
