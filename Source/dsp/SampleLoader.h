#pragma once
#include "../Common.h"

namespace hs
{
using SampleBufferPtr = std::shared_ptr<const juce::AudioBuffer<float>>;

/** One cell of the velocity x round-robin matrix: one buffer per microphone. */
struct SampleCell
{
    std::vector<SampleBufferPtr> mics;   // size == SlotData::numMics (entries may be null)
    juce::StringArray paths;             // per mic, as requested
    double sampleRate = 44100.0;
    bool hasAudio = false;
    bool missing  = false;               // at least one file could not be found / read
    float peakDb  = -120.0f;
    juce::String name;
};

/** Immutable sample-set for one slot. Rebuilt on a background thread and swapped in. */
struct SlotData
{
    SampleCell cells[kMaxVel][kMaxRR];   // [velocity layer][round robin]
    int numMics = 0;
    juce::StringArray micNames;
    juce::String displayName;
    bool multiMic = false;
    int numMissing = 0;

    bool layerHasAudio (int v) const
    {
        for (int r = 0; r < kMaxRR; ++r) if (cells[v][r].hasAudio) return true;
        return false;
    }
    bool isEmpty() const
    {
        for (int v = 0; v < kMaxVel; ++v) if (layerHasAudio (v)) return false;
        return true;
    }
};

/** Where a slot's samples come from. Persisted in the plugin state. */
struct SlotSource
{
    juce::StringArray files;     // plain sample files (single mic)
    juce::String multiMicFolder; // folder whose sub-folders are microphones
    bool priorityRR = false;     // auto arrange: fill round robins first (R) vs velocity layers (V)
    bool trim = true;            // remove leading silence when preparing playback

    bool isEmpty() const { return files.isEmpty() && multiMicFolder.isEmpty(); }

    juce::ValueTree toValueTree() const;
    static SlotSource fromValueTree (const juce::ValueTree&);
};

/** Reads audio and arranges files into the matrix (tag-based, or automatic by loudness). */
std::shared_ptr<SlotData> buildSlot (const SlotSource& src);

/** Parses velocity / round-robin tags such as "Snare_v03_rr02.wav". Returns false if absent. */
bool parseLayerTags (const juce::String& fileName, int& vel, int& rr);

/** Recursively searches `root` for files with the same names as the missing ones and rewrites paths. */
int relinkMissingFiles (SlotSource& src, const juce::File& root, bool recursive);

juce::StringArray supportedAudioWildcards();
bool isSupportedAudioFile (const juce::File&);
} // namespace hs
