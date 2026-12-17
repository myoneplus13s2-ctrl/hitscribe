#pragma once
#include "LookAndFeel.h"
#include "../PluginProcessor.h"

namespace hs
{
/** Scrolling detector view with threshold line, HOLD marker and hit markers. */
class ScopeView : public juce::Component
{
public:
    explicit ScopeView (HitScribeProcessor& p);
    void poll();                // pull data from the processor (called by the editor timer)
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override { frozen = ! frozen; repaint(); }

private:
    HitScribeProcessor& proc;
    static constexpr int kPoints = 4096;
    float points[kPoints] {};
    juce::int64 pointCount = 0;         // total points received
    struct M { juce::int64 chunk; int vel; int status; };
    std::vector<M> markers;
    int zoom = 1;
    bool frozen = false;
    juce::TextButton z1 { "x1" }, z2 { "x2" }, z4 { "x4" };
};

class LevelMeter : public juce::Component
{
public:
    LevelMeter (std::atomic<float>& src, juce::String name) : source (src), caption (std::move (name)) {}
    void poll() { const float v = source.load(); level = std::max (v, level * 0.85f); repaint(); }
    void paint (juce::Graphics&) override;
private:
    std::atomic<float>& source;
    juce::String caption;
    float level = 0;
};

//==============================================================================
/** Shared notion of the slot being edited. */
struct SlotSelection
{
    int slot = 0;
    std::function<void (int)> onChange;
    void set (int s) { slot = s; if (onChange) onChange (s); }
};

class SlotButtons : public juce::Component
{
public:
    SlotButtons (HitScribeProcessor& p, SlotSelection& sel);
    void resized() override;
    void refresh();
    void mouseDown (const juce::MouseEvent&) override {}
private:
    HitScribeProcessor& proc;
    SlotSelection& selection;
    juce::OwnedArray<juce::TextButton> buttons;
};

/** 12 x 12 velocity / round-robin matrix for one slot. */
class MatrixView : public juce::Component, public juce::SettableTooltipClient
{
public:
    MatrixView (HitScribeProcessor& p, SlotSelection& sel) : proc (p), selection (sel) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
private:
    juce::Rectangle<float> cellRect (int v, int r) const;
    bool hitTestCell (juce::Point<int>, int& v, int& r, bool& header) const;
    HitScribeProcessor& proc;
    SlotSelection& selection;
};

class SamplesPanel : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    SamplesPanel (HitScribeProcessor& p, SlotSelection& sel);
    void resized() override;
    void paint (juce::Graphics&) override;
    void slotChanged();
    void poll();

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }

private:
    void loadFiles (const juce::StringArray& files);
    void rebuildSlotControls();

    HitScribeProcessor& proc;
    SlotSelection& selection;
    SlotButtons slotButtons;
    MatrixView matrix;
    std::unique_ptr<Knob> gain, pan, pitch, curve;
    std::unique_ptr<ParamToggle> mute, solo;
    juce::Slider range;   // active layer columns
    juce::TextButton loadFilesBtn { "LOAD FILES" }, loadMultiBtn { "LOAD MULTI-MIC" }, clearBtn { "CLEAR" },
                     locateBtn { "LOCATE FILES" }, prioBtn { "AUTO: V" }, trimBtn { "TRIM" };
    ParamCombo rrMode, rrReset;
    juce::Label info, rrLabel, rrResetLabel, rangeLabel;
    std::unique_ptr<juce::FileChooser> chooser;
    bool dragOver = false;
    uint32_t lastVersion = 0;
};

//==============================================================================
class ArticulationPanel : public juce::Component
{
public:
    ArticulationPanel (HitScribeProcessor& p);
    void resized() override;
    void paint (juce::Graphics&) override;
    void poll();
    bool computerKeysEnabled() const { return computerKeys.getToggleState(); }
    int  octave() const { return (int) octaveSlider.getValue(); }

private:
    void refreshFromProcessor();
    HitScribeProcessor& proc;
    ParamCombo mode;
    juce::Label modeLabel, curLabel;
    // VEL
    juce::Slider velRange[kNumSlots];
    juce::ToggleButton mapFull { "MAP EACH ZONE TO FULL RANGE" };
    // MIDI
    juce::ComboBox source, channel, initial;
    juce::Slider ccNumber, hysteresis;
    juce::TextButton learnCC { "LEARN CC" };
    juce::ToggleButton latch { "LATCH" }, invert { "INVERT" }, computerKeys { "COMPUTER KEYS" };
    juce::Slider octaveSlider;
    juce::Slider keyNote[kNumSlots];
    juce::TextButton learnKey[kNumSlots];
    // DAW
    std::unique_ptr<Knob> dawSlot;
    // CHOKE
    std::unique_ptr<ParamToggle> chokeOn;
    std::unique_ptr<Knob> chokeFade;
    juce::TextButton chokeCell[kNumSlots][kNumSlots];
    juce::TextButton chokeReset { "RESET" };
    // output notes
    juce::Slider slotNote[kNumSlots];
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> noteAtts;
    juce::Rectangle<int> velArea, midiArea, chokeArea, notesArea;
    uint32_t seenState = 0;
};

//==============================================================================
class CaptureView : public juce::Component
{
public:
    void setHits (std::vector<CapturedHit> h) { hits = std::move (h); repaint(); }
    void paint (juce::Graphics&) override;
private:
    std::vector<CapturedHit> hits;
};

class DragMidiArea : public juce::Component
{
public:
    explicit DragMidiArea (HitScribeProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
    juce::String status;
private:
    HitScribeProcessor& proc;
    bool dragging = false;
};

class CapturePanel : public juce::Component
{
public:
    explicit CapturePanel (HitScribeProcessor& p);
    void resized() override;
    void paint (juce::Graphics&) override;
    void poll();
private:
    HitScribeProcessor& proc;
    std::unique_ptr<ParamToggle> enable;
    std::unique_ptr<Knob> note, channel, length;
    ParamCombo velSrc;
    juce::Label velLabel, countLabel;
    juce::ToggleButton songStart { "KEEP SONG POSITION" };
    juce::TextButton review { "REVIEW / FIT" }, saveBtn { "SAVE .MID" }, clearBtn { "CLEAR" };
    CaptureView view;
    DragMidiArea dragArea;
    std::unique_ptr<juce::FileChooser> chooser;
    int lastCount = -1;
};

class MidiOutPanel : public juce::Component
{
public:
    explicit MidiOutPanel (HitScribeProcessor& p);
    void resized() override;
    void paint (juce::Graphics&) override;
    void poll();
private:
    HitScribeProcessor& proc;
    std::unique_ptr<ParamToggle> enable, useCap, samplePlay;
    ParamCombo mode, velSrc;
    std::unique_ptr<Knob> channel, note, length;
    juce::TextButton test { "TEST NOTE" }, panic { "PANIC" };
    juce::Label modeLabel, velLabel, hint;
};

class FocusLinkPanel : public juce::Component
{
public:
    explicit FocusLinkPanel (HitScribeProcessor& p);
    void resized() override;
    void paint (juce::Graphics&) override;
    void poll();
private:
    void refreshPeers();
    HitScribeProcessor& proc;
    std::unique_ptr<ParamToggle> focusOn, linkOn;
    std::unique_ptr<Knob> focusAmt, linkAmt;
    juce::TextButton autoBtn { "AUTO" }, manualBtn { "MANUAL" }, learnBtn { "LEARN" }, clearBtn { "CLEAR PROFILE" };
    juce::TextEditor nameEditor;
    juce::Label nameLabel, peersLabel, statusLabel, focusStatus;
    juce::OwnedArray<juce::TextButton> peerButtons;
    juce::TextButton noneBtn { "NONE" };
    juce::Rectangle<int> fpArea;
    std::vector<int> peerIds;
    juce::String lastPeerSignature;
};
} // namespace hs
