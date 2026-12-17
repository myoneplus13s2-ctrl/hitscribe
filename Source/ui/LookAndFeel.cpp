#include "LookAndFeel.h"

namespace hs
{
HitScribeLookAndFeel::HitScribeLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, colours::bg);
    setColour (juce::Label::textColourId, colours::text);
    setColour (juce::Slider::textBoxTextColourId, colours::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::TextButton::buttonColourId, colours::panelHi);
    setColour (juce::TextButton::buttonOnColourId, colours::accent);
    setColour (juce::TextButton::textColourOffId, colours::text);
    setColour (juce::TextButton::textColourOnId, colours::bg);
    setColour (juce::ComboBox::backgroundColourId, colours::panelHi);
    setColour (juce::ComboBox::textColourId, colours::text);
    setColour (juce::ComboBox::outlineColourId, colours::outline);
    setColour (juce::ComboBox::arrowColourId, colours::textDim);
    setColour (juce::PopupMenu::backgroundColourId, colours::panel);
    setColour (juce::PopupMenu::textColourId, colours::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colours::accent.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, colours::text);
    setColour (juce::TextEditor::backgroundColourId, colours::panelHi);
    setColour (juce::TextEditor::textColourId, colours::text);
    setColour (juce::TextEditor::outlineColourId, colours::outline);
    setColour (juce::TextEditor::focusedOutlineColourId, colours::accent);
    setColour (juce::ToggleButton::textColourId, colours::text);
    setColour (juce::ToggleButton::tickColourId, colours::accent);
    setColour (juce::TabbedComponent::backgroundColourId, colours::panel);
    setColour (juce::TabbedComponent::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TooltipWindow::backgroundColourId, colours::panelHi);
    setColour (juce::TooltipWindow::textColourId, colours::text);
    setColour (juce::AlertWindow::backgroundColourId, colours::panel);
    setColour (juce::AlertWindow::textColourId, colours::text);
    setColour (juce::ListBox::backgroundColourId, colours::panel);
}

void HitScribeLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = std::min (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = start + pos * (end - start);
    const auto colour = s.findColour (juce::Slider::rotarySliderFillColourId);

    g.setColour (colours::bg);
    g.fillEllipse (centre.x - radius, centre.y - radius, radius * 2, radius * 2);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, radius - 2.5f, radius - 2.5f, 0, start, end, true);
    g.setColour (colours::outline);
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float from = bipolar ? start + (float) ((0 - s.getMinimum()) / (s.getMaximum() - s.getMinimum())) * (end - start) : start;
    juce::Path val;
    val.addCentredArc (centre.x, centre.y, radius - 2.5f, radius - 2.5f, 0, std::min (from, angle), std::max (from, angle), true);
    g.setColour (s.isEnabled() ? colour : colours::textDim);
    g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float inner = radius * 0.62f;
    g.setColour (colours::panelHi);
    g.fillEllipse (centre.x - inner, centre.y - inner, inner * 2, inner * 2);
    juce::Path p;
    p.startNewSubPath (centre.getPointOnCircumference (inner * 0.25f, angle));
    p.lineTo (centre.getPointOnCircumference (inner * 0.95f, angle));
    g.setColour (colours::text);
    g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void HitScribeLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                                             juce::Slider::SliderStyle style, juce::Slider& s)
{
    const auto colour = s.findColour (juce::Slider::trackColourId);
    const bool vertical = style == juce::Slider::LinearVertical || style == juce::Slider::TwoValueVertical;
    auto r = juce::Rectangle<int> (x, y, w, h).toFloat();
    if (vertical)
    {
        const auto tr = juce::Rectangle<float> (r.getCentreX() - 2, r.getY(), 4, r.getHeight());
        g.setColour (colours::outline); g.fillRoundedRectangle (tr, 2);
        g.setColour (colour); g.fillRoundedRectangle (tr.withTop (pos), 2);
        g.setColour (colours::text); g.fillRoundedRectangle (r.getCentreX() - 9, pos - 3, 18, 6, 2);
        return;
    }
    const auto tr = juce::Rectangle<float> (r.getX(), r.getCentreY() - 2, r.getWidth(), 4);
    g.setColour (colours::outline); g.fillRoundedRectangle (tr, 2);
    if (style == juce::Slider::TwoValueHorizontal)
    {
        g.setColour (colour); g.fillRoundedRectangle (juce::Rectangle<float> (minPos, tr.getY(), maxPos - minPos, 4), 2);
        g.setColour (colours::text);
        g.fillRoundedRectangle (minPos - 3, r.getCentreY() - 8, 6, 16, 2);
        g.fillRoundedRectangle (maxPos - 3, r.getCentreY() - 8, 6, 16, 2);
        return;
    }
    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float zero = bipolar ? (float) s.getPositionOfValue (0.0) : r.getX();
    g.setColour (colour);
    g.fillRoundedRectangle (juce::Rectangle<float> (std::min (zero, pos), tr.getY(), std::abs (pos - zero), 4), 2);
    g.setColour (colours::text);
    g.fillEllipse (pos - 6, r.getCentreY() - 6, 12, 12);
}

void HitScribeLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    auto base = on ? b.findColour (juce::TextButton::buttonOnColourId) : b.findColour (juce::TextButton::buttonColourId);
    if (! b.isEnabled()) base = base.withMultipliedAlpha (0.4f);
    if (over) base = base.brighter (0.08f);
    if (down) base = base.darker (0.1f);
    g.setColour (base);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (on ? base.brighter (0.2f) : colours::outline);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
}

void HitScribeLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.findColour (b.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId)
                    .withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (3, 1), juce::Justification::centred, 1);
}

void HitScribeLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool)
{
    auto r = b.getLocalBounds().toFloat();
    auto box = r.removeFromLeft (r.getHeight()).reduced (4);
    g.setColour (colours::bg); g.fillRoundedRectangle (box, 3);
    g.setColour (colours::outline); g.drawRoundedRectangle (box, 3, 1);
    if (b.getToggleState()) { g.setColour (colours::accent); g.fillRoundedRectangle (box.reduced (3), 2); }
    g.setColour (colours::text);
    g.setFont (juce::FontOptions (12.0f));
    g.drawFittedText (b.getButtonText(), r.toNearestInt().withTrimmedLeft (2), juce::Justification::centredLeft, 1);
}

void HitScribeLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& c)
{
    auto r = juce::Rectangle<int> (0, 0, w, h).toFloat().reduced (0.5f);
    g.setColour (c.findColour (juce::ComboBox::backgroundColourId)); g.fillRoundedRectangle (r, 4);
    g.setColour (colours::outline); g.drawRoundedRectangle (r, 4, 1);
    juce::Path arrow;
    const float ax = (float) w - 12.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (colours::textDim); g.fillPath (arrow);
}

juce::Font HitScribeLookAndFeel::getComboBoxFont (juce::ComboBox&)     { return juce::FontOptions (12.5f); }
juce::Font HitScribeLookAndFeel::getTextButtonFont (juce::TextButton&, int h) { return juce::FontOptions (std::min (12.5f, (float) h * 0.55f), juce::Font::bold); }
juce::Font HitScribeLookAndFeel::getLabelFont (juce::Label& l)          { return l.getFont(); }

void HitScribeLookAndFeel::drawTabButton (juce::TabBarButton& b, juce::Graphics& g, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (2, 3);
    const bool front = b.isFrontTab();
    g.setColour (front ? colours::panelHi : (over ? colours::panel.brighter (0.05f) : colours::bg));
    g.fillRoundedRectangle (r, 4);
    if (front) { g.setColour (colours::accent); g.fillRect (r.removeFromBottom (2)); }
    g.setColour (front ? colours::text : colours::textDim);
    g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}

//==============================================================================
Knob::Knob (const juce::String& caption, juce::Colour c)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    slider.setColour (juce::Slider::rotarySliderFillColourId, c);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxTextColourId, colours::text);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    label.setText (caption, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    label.setColour (juce::Label::textColourId, colours::textDim);
    addAndMakeVisible (slider);
    addAndMakeVisible (label);
}

Knob::Knob (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const juce::String& caption, juce::Colour c)
    : Knob (caption, c)
{
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, paramId, slider);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (15));
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, std::min (70, r.getWidth()), 16);
    slider.setBounds (r);
}

ParamToggle::ParamToggle (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const juce::String& caption, juce::Colour on)
    : juce::TextButton (caption)
{
    setClickingTogglesState (true);
    setColour (juce::TextButton::buttonOnColourId, on);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, paramId, *this);
}

ParamCombo::ParamCombo (juce::AudioProcessorValueTreeState& s, const juce::String& paramId)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (paramId)))
        addItemList (p->choices, 1);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, paramId, *this);
}

void drawPanel (juce::Graphics& g, juce::Rectangle<int> r)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (r.toFloat(), 6.0f);
    g.setColour (colours::outline);
    g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 6.0f, 1.0f);
}

void drawSectionTitle (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title)
{
    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (title, r, juce::Justification::centredLeft);
}

juce::String midiNoteName (int note)
{
    return juce::MidiMessage::getMidiNoteName (note, true, true, 3) + " (" + juce::String (note) + ")";
}
} // namespace hs
