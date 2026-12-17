#include "MidiFileExport.h"

namespace hs
{
static constexpr int kTicksPerQuarter = 960;

juce::MidiFile buildCaptureMidi (const std::vector<CapturedHit>& hits, const MidiExportOptions& opt, int& firstBarOut)
{
    juce::MidiFile file;
    file.setTicksPerQuarterNote (kTicksPerQuarter);
    firstBarOut = 1;

    const double bpm = hits.empty() ? 120.0 : juce::jlimit (20.0, 400.0, hits.front().bpm);
    const int tsNum = hits.empty() ? 4 : juce::jmax (1, hits.front().tsNum);
    const int tsDen = hits.empty() ? 4 : juce::jmax (1, hits.front().tsDen);
    const bool usePpq = ! hits.empty() && hits.front().hasPpq;

    auto toQuarters = [&] (const CapturedHit& h) { return usePpq && h.hasPpq ? h.ppq : h.seconds * bpm / 60.0; };

    double origin = 0.0;
    if (! hits.empty() && ! opt.fromSongStart)
    {
        double first = toQuarters (hits.front());
        for (auto& h : hits) first = std::min (first, toQuarters (h));
        const double barLen = tsNum * 4.0 / tsDen;
        const double bar = std::floor (std::max (0.0, first) / barLen);
        origin = bar * barLen;
        firstBarOut = (int) bar + 1;
    }

    juce::MidiMessageSequence meta;
    meta.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::lround (60000000.0 / bpm)), 0);
    meta.addEvent (juce::MidiMessage::timeSignatureMetaEvent (tsNum, tsDen), 0);
    meta.addEvent (juce::MidiMessage::textMetaEvent (3, "HitScribe Capture"), 0);
    file.addTrack (meta);

    juce::MidiMessageSequence seq;
    const int ch = juce::jlimit (1, 16, opt.channel);
    const double lenTicks = std::max (1.0, opt.noteLengthMs / 1000.0 * bpm / 60.0 * kTicksPerQuarter);
    for (auto& h : hits)
    {
        const double tick = std::max (0.0, (toQuarters (h) - origin) * kTicksPerQuarter);
        seq.addEvent (juce::MidiMessage::noteOn (ch, juce::jlimit (0, 127, h.note), (juce::uint8) juce::jlimit (1, 127, h.velocity)), tick);
        seq.addEvent (juce::MidiMessage::noteOff (ch, juce::jlimit (0, 127, h.note)), tick + lenTicks);
    }
    seq.updateMatchedPairs();
    seq.sort();
    file.addTrack (seq);
    return file;
}

bool writeCaptureMidi (const std::vector<CapturedHit>& hits, const MidiExportOptions& opt, const juce::File& dest, int& firstBarOut)
{
    auto file = buildCaptureMidi (hits, opt, firstBarOut);
    dest.deleteFile();
    juce::FileOutputStream out (dest);
    if (! out.openedOk()) return false;
    return file.writeTo (out, 1);
}
} // namespace hs
