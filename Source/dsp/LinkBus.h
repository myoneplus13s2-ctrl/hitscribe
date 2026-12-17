#pragma once
#include "../Common.h"
#include <mutex>

namespace hs
{
/**
    Process-wide exchange between HitScribe instances on different drum tracks.

    Each instance publishes the onsets it detects (host timeline position + how strong the hit
    is relative to that instance's normal hits). When deciding whether a candidate hit is real,
    an instance asks: did a linked instance see the same moment much more strongly? If so, the
    candidate is most likely bleed from that other drum.
*/
class LinkBus
{
public:
    static constexpr int kMaxInstances = 64;
    static constexpr int kRing = 128;

    static LinkBus& get();

    int  registerInstance();
    void unregisterInstance (int id);

    void setName (int id, const juce::String& name);
    juce::String getName (int id) const;

    struct InstanceInfo { int id; juce::String name; bool live; };
    std::vector<InstanceInfo> listInstances() const;

    /** Audio thread: publish an onset (timeline in samples at the instance's sample rate). */
    void publish (int id, juce::int64 timeline, float relStrengthDb) noexcept;

    /** Audio thread: report how far this instance has analysed the timeline. */
    void setProgress (int id, juce::int64 timelineEnd, bool playing) noexcept;

    enum class Verdict { NoBleed, Bleed, Waiting };

    /** Audio thread: compares a candidate against the onsets of the instances in peerMask. */
    Verdict check (int selfId, juce::uint64 peerMask, juce::int64 timeline, float relDb,
                   float marginDb, juce::int64 tolerance, juce::int64 requiredProgress) noexcept;

private:
    LinkBus() = default;

    struct Onset { juce::int64 t; float rel; };
    struct Entry
    {
        std::atomic<bool> used { false };
        std::atomic<juce::int64> progress { -1 };
        std::atomic<bool> playing { false };
        juce::SpinLock lock;
        Onset ring[kRing] {};
        int writePos = 0, count = 0;
        juce::String name;   // guarded by nameLock
    };

    Entry entries[kMaxInstances];
    mutable std::mutex nameLock;
};
} // namespace hs
