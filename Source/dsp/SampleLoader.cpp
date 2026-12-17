#include "SampleLoader.h"
#include <regex>

namespace hs
{
static constexpr double kMaxSampleSeconds = 30.0;

juce::StringArray supportedAudioWildcards()
{
    return { "*.wav", "*.aif", "*.aiff", "*.flac", "*.mp3" };
}

bool isSupportedAudioFile (const juce::File& f)
{
    const auto ext = f.getFileExtension().toLowerCase();
    return ext == ".wav" || ext == ".aif" || ext == ".aiff" || ext == ".flac" || ext == ".mp3";
}

juce::ValueTree SlotSource::toValueTree() const
{
    juce::ValueTree t ("SOURCE");
    t.setProperty ("multi", multiMicFolder, nullptr);
    t.setProperty ("prioRR", priorityRR, nullptr);
    t.setProperty ("trim", trim, nullptr);
    for (auto& f : files)
    {
        juce::ValueTree c ("FILE");
        c.setProperty ("path", f, nullptr);
        t.appendChild (c, nullptr);
    }
    return t;
}

SlotSource SlotSource::fromValueTree (const juce::ValueTree& t)
{
    SlotSource s;
    if (! t.isValid()) return s;
    s.multiMicFolder = t.getProperty ("multi").toString();
    s.priorityRR = (bool) t.getProperty ("prioRR", false);
    s.trim = (bool) t.getProperty ("trim", true);
    for (auto c : t)
        if (c.hasType ("FILE")) s.files.add (c.getProperty ("path").toString());
    return s;
}

bool parseLayerTags (const juce::String& fileName, int& vel, int& rr)
{
    const std::string name = juce::File::createFileWithoutCheckingPath (fileName).getFileNameWithoutExtension().toLowerCase().toStdString();
    static const std::regex velRe (R"((?:^|[_\-\s\.])v(?:el)?0*(\d{1,2})(?=$|[_\-\s\.]))");
    static const std::regex rrRe  (R"((?:^|[_\-\s\.])rr0*(\d{1,2})(?=$|[_\-\s\.]))");
    std::smatch m1, m2;
    if (! std::regex_search (name, m1, velRe) || ! std::regex_search (name, m2, rrRe))
        return false;
    vel = std::stoi (m1[1].str());
    rr  = std::stoi (m2[1].str());
    return true;
}

namespace
{
struct Entry
{
    juce::String key;
    juce::StringArray paths;                  // per mic
    std::vector<std::shared_ptr<juce::AudioBuffer<float>>> bufs;
    double sampleRate = 44100.0;
    bool missing = false;
    float peakDb = -120.0f;
    int vel = -1, rr = -1;
};

std::shared_ptr<juce::AudioBuffer<float>> readFile (juce::AudioFormatManager& fm, const juce::File& f, double& srOut)
{
    if (! f.existsAsFile()) return nullptr;
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (f));
    if (reader == nullptr) return nullptr;
    const int ch = (int) juce::jlimit (1u, 2u, reader->numChannels);
    const auto len = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (kMaxSampleSeconds * reader->sampleRate));
    if (len <= 0) return nullptr;
    auto buf = std::make_shared<juce::AudioBuffer<float>> (ch, len);
    reader->read (buf.get(), 0, len, 0, true, ch > 1);
    srOut = reader->sampleRate;
    return buf;
}

juce::Array<juce::File> sortedAudioFiles (const juce::File& dir)
{
    juce::Array<juce::File> out;
    for (const auto& e : juce::RangedDirectoryIterator (dir, false, "*", juce::File::findFiles))
        if (isSupportedAudioFile (e.getFile())) out.add (e.getFile());
    out.sort();
    return out;
}

void trimEntry (Entry& e)
{
    const float thr = dbToGain (-50.0f);
    int start = std::numeric_limits<int>::max();
    for (auto& b : e.bufs)
    {
        if (b == nullptr) continue;
        int first = b->getNumSamples();
        for (int c = 0; c < b->getNumChannels(); ++c)
        {
            auto* d = b->getReadPointer (c);
            for (int i = 0; i < b->getNumSamples(); ++i)
                if (std::abs (d[i]) > thr) { first = std::min (first, i); break; }
        }
        start = std::min (start, first);   // common start across microphones
    }
    if (start == std::numeric_limits<int>::max()) return;
    start = std::max (0, start - (int) (0.0005 * e.sampleRate));   // keep 0.5 ms pre-roll
    if (start <= 0) return;
    for (auto& b : e.bufs)
    {
        if (b == nullptr || start >= b->getNumSamples()) continue;
        auto nb = std::make_shared<juce::AudioBuffer<float>> (b->getNumChannels(), b->getNumSamples() - start);
        for (int c = 0; c < b->getNumChannels(); ++c)
            nb->copyFrom (c, 0, *b, c, start, nb->getNumSamples());
        b = nb;
    }
}
} // namespace

std::shared_ptr<SlotData> buildSlot (const SlotSource& src)
{
    auto slot = std::make_shared<SlotData>();
    if (src.isEmpty()) return slot;

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();

    std::vector<Entry> entries;

    if (src.multiMicFolder.isNotEmpty())
    {
        const juce::File root (src.multiMicFolder);
        slot->displayName = root.getFileName();
        juce::Array<juce::File> micDirs;
        for (const auto& e : juce::RangedDirectoryIterator (root, false, "*", juce::File::findDirectories))
            if (! sortedAudioFiles (e.getFile()).isEmpty()) micDirs.add (e.getFile());
        micDirs.sort();
        while (micDirs.size() > kMaxMics) micDirs.removeLast();

        if (micDirs.isEmpty())
        {
            // A folder without mic sub-folders behaves like a plain sample folder.
            slot->numMics = 1;
            slot->micNames.add ("SAMPLE");
            for (auto& f : sortedAudioFiles (root))
            {
                Entry e; e.key = f.getFileName(); e.paths.add (f.getFullPathName());
                entries.push_back (e);
            }
        }
        else
        {
            slot->multiMic = true;
            slot->numMics = micDirs.size();
            std::vector<juce::Array<juce::File>> lists;
            for (auto& d : micDirs) { slot->micNames.add (d.getFileName().toUpperCase()); lists.push_back (sortedAudioFiles (d)); }

            const auto& ref = lists[0];
            for (int i = 0; i < ref.size(); ++i)
            {
                Entry e; e.key = ref[i].getFileName();
                for (size_t m = 0; m < lists.size(); ++m)
                {
                    juce::File match;
                    for (auto& f : lists[m]) if (f.getFileName() == e.key) { match = f; break; }
                    if (match == juce::File() && i < lists[m].size()) match = lists[m][i];   // fall back to sorted order
                    e.paths.add (match.getFullPathName());
                }
                entries.push_back (e);
            }
        }
    }
    else
    {
        slot->numMics = 1;
        slot->micNames.add ("SAMPLE");
        for (auto& p : src.files)
        {
            Entry e; e.key = juce::File (p).getFileName(); e.paths.add (p);
            entries.push_back (e);
        }
        if (! src.files.isEmpty())
        {
            auto first = juce::File (src.files[0]).getFileNameWithoutExtension();
            slot->displayName = first.upToFirstOccurrenceOf ("_", false, false);
            if (src.files.size() > 1) slot->displayName << " (" << src.files.size() << ")";
        }
    }

    if ((int) entries.size() > kMaxVel * kMaxRR) entries.resize ((size_t) (kMaxVel * kMaxRR));

    // Read audio
    for (auto& e : entries)
    {
        e.bufs.resize ((size_t) slot->numMics);
        for (int m = 0; m < slot->numMics; ++m)
        {
            const auto path = e.paths[m];
            double sr = 44100.0;
            auto b = path.isNotEmpty() ? readFile (fm, juce::File (path), sr) : nullptr;
            if (b == nullptr) { e.missing = true; continue; }
            e.sampleRate = sr;
            e.bufs[(size_t) m] = b;
        }
        if (src.trim) trimEntry (e);
        for (auto& b : e.bufs)
            if (b != nullptr) { e.peakDb = gainToDb (b->getMagnitude (0, b->getNumSamples())); break; }
    }

    // Arrange: tags first
    bool tagged = ! entries.empty();
    bool used[kMaxVel][kMaxRR] {};
    for (auto& e : entries)
    {
        int v = 0, r = 0;
        if (! parseLayerTags (e.key, v, r) || v < 1 || v > kMaxVel || r < 1 || r > kMaxRR || used[v - 1][r - 1])
        { tagged = false; break; }
        used[v - 1][r - 1] = true;
        e.vel = v - 1; e.rr = r - 1;
    }

    if (! tagged)
    {
        // Automatic arrangement by loudness (quiet -> loud).
        std::stable_sort (entries.begin(), entries.end(), [] (const Entry& a, const Entry& b) { return a.peakDb < b.peakDb; });
        const int n = (int) entries.size();
        int numLayers;
        if (src.priorityRR)
        {
            const int numRR = std::min (kMaxRR, n);
            numLayers = std::max (1, (n + numRR - 1) / numRR);
        }
        else
        {
            numLayers = std::min (kMaxVel, n);
        }
        int rrCount[kMaxVel] {};
        for (int i = 0; i < n; ++i)
        {
            const int layer = std::min (numLayers - 1, i * numLayers / std::max (1, n));
            entries[(size_t) i].vel = layer;
            entries[(size_t) i].rr = std::min (kMaxRR - 1, rrCount[layer]++);
        }
    }

    for (auto& e : entries)
    {
        if (e.vel < 0 || e.rr < 0) continue;
        auto& c = slot->cells[e.vel][e.rr];
        if (c.hasAudio || c.missing) continue;     // out of space / duplicate
        c.paths = e.paths;
        c.sampleRate = e.sampleRate;
        c.missing = e.missing;
        c.peakDb = e.peakDb;
        c.name = e.key;
        for (auto& b : e.bufs) { c.mics.push_back (b); c.hasAudio = c.hasAudio || b != nullptr; }
        if (e.missing) ++slot->numMissing;
    }
    return slot;
}

int relinkMissingFiles (SlotSource& src, const juce::File& root, bool recursive)
{
    int fixed = 0;
    auto findByName = [&] (const juce::String& name) -> juce::File
    {
        for (const auto& e : juce::RangedDirectoryIterator (root, recursive, name, juce::File::findFiles))
            return e.getFile();
        return {};
    };

    if (src.multiMicFolder.isNotEmpty())
    {
        if (! juce::File (src.multiMicFolder).isDirectory())
        {
            const auto name = juce::File (src.multiMicFolder).getFileName();
            if (root.getFileName() == name) { src.multiMicFolder = root.getFullPathName(); return 1; }
            for (const auto& e : juce::RangedDirectoryIterator (root, recursive, name, juce::File::findDirectories))
            { src.multiMicFolder = e.getFile().getFullPathName(); return 1; }
        }
        return 0;
    }

    for (auto& p : src.files)
    {
        if (juce::File (p).existsAsFile()) continue;
        auto f = findByName (juce::File (p).getFileName());
        if (f.existsAsFile()) { p = f.getFullPathName(); ++fixed; }
    }
    return fixed;
}
} // namespace hs
