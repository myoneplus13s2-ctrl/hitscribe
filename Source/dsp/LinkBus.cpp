#include "LinkBus.h"

namespace hs
{
LinkBus& LinkBus::get()
{
    static LinkBus bus;
    return bus;
}

int LinkBus::registerInstance()
{
    std::lock_guard<std::mutex> g (nameLock);
    for (int i = 0; i < kMaxInstances; ++i)
    {
        bool expected = false;
        if (entries[i].used.compare_exchange_strong (expected, true))
        {
            const juce::SpinLock::ScopedLockType sl (entries[i].lock);
            entries[i].count = 0; entries[i].writePos = 0;
            entries[i].progress = -1;
            entries[i].name = "DRUM " + juce::String (i + 1);
            return i;
        }
    }
    return -1;
}

void LinkBus::unregisterInstance (int id)
{
    if (id < 0 || id >= kMaxInstances) return;
    std::lock_guard<std::mutex> g (nameLock);
    entries[id].used = false;
    entries[id].name.clear();
}

void LinkBus::setName (int id, const juce::String& name)
{
    if (id < 0 || id >= kMaxInstances) return;
    std::lock_guard<std::mutex> g (nameLock);
    entries[id].name = name;
}

juce::String LinkBus::getName (int id) const
{
    if (id < 0 || id >= kMaxInstances) return {};
    std::lock_guard<std::mutex> g (nameLock);
    return entries[id].name;
}

std::vector<LinkBus::InstanceInfo> LinkBus::listInstances() const
{
    std::vector<InstanceInfo> out;
    std::lock_guard<std::mutex> g (nameLock);
    for (int i = 0; i < kMaxInstances; ++i)
        if (entries[i].used.load())
            out.push_back ({ i, entries[i].name, entries[i].playing.load() });
    return out;
}

void LinkBus::publish (int id, juce::int64 timeline, float relStrengthDb) noexcept
{
    if (id < 0 || id >= kMaxInstances) return;
    auto& e = entries[id];
    const juce::SpinLock::ScopedLockType sl (e.lock);
    e.ring[e.writePos] = { timeline, relStrengthDb };
    e.writePos = (e.writePos + 1) % kRing;
    e.count = std::min (e.count + 1, kRing);
}

void LinkBus::setProgress (int id, juce::int64 timelineEnd, bool playing) noexcept
{
    if (id < 0 || id >= kMaxInstances) return;
    entries[id].progress.store (timelineEnd);
    entries[id].playing.store (playing);
}

LinkBus::Verdict LinkBus::check (int selfId, juce::uint64 peerMask, juce::int64 t, float relDb,
                                 float marginDb, juce::int64 tol, juce::int64 requiredProgress) noexcept
{
    bool waiting = false;
    for (int i = 0; i < kMaxInstances; ++i)
    {
        if (i == selfId || (peerMask & (juce::uint64 (1) << i)) == 0) continue;
        auto& e = entries[i];
        if (! e.used.load()) continue;
        if (! e.playing.load() || e.progress.load() < requiredProgress) waiting = true;

        const juce::SpinLock::ScopedLockType sl (e.lock);
        for (int k = 0; k < e.count; ++k)
        {
            const auto& o = e.ring[(e.writePos - 1 - k + kRing) % kRing];
            if (o.t < t - tol * 4) break;            // ring is in time order; older entries can stop the scan
            if (std::abs (o.t - t) <= tol && o.rel - relDb >= marginDb)
                return Verdict::Bleed;
        }
    }
    return waiting ? Verdict::Waiting : Verdict::NoBleed;
}
} // namespace hs
