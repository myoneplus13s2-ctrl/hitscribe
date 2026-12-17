#pragma once
#include "../Common.h"

namespace hs
{
/** A detected hit recorded by MIDI Capture. */
struct CapturedHit
{
    double seconds = 0.0;    // host timeline seconds (or internal clock when transport stopped)
    double ppq = 0.0;        // host quarter-note position, valid if hasPpq
    bool hasPpq = false;
    double bpm = 120.0;
    int tsNum = 4, tsDen = 4;
    int note = 38;
    int velocity = 100;
};

struct MidiExportOptions
{
    int channel = 10;            // 1..16
    double noteLengthMs = 50.0;
    bool fromSongStart = false;  // true: keep absolute song position; false: start at the bar of the first hit
};

/** Builds a type-1 MIDI file. `firstBarOut` receives the 1-based bar the clip begins at. */
juce::MidiFile buildCaptureMidi (const std::vector<CapturedHit>& hits, const MidiExportOptions& opt, int& firstBarOut);

bool writeCaptureMidi (const std::vector<CapturedHit>& hits, const MidiExportOptions& opt, const juce::File& dest, int& firstBarOut);
} // namespace hs
