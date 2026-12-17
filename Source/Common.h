#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <atomic>
#include <array>
#include <memory>
#include <vector>

namespace hs
{
constexpr int kNumSlots    = 4;
constexpr int kMaxVel      = 12;
constexpr int kMaxRR       = 12;
constexpr int kMaxMics     = 10;
constexpr int kNumInserts  = 3;
constexpr int kNumAuxOuts  = 10;
constexpr int kNumBands    = 24;
constexpr int kMaxInsertParams = 20;

inline const char* kProductName = "HitScribe";

enum class InsertType : int { None = 0, EQ, Comp, Sat };

//==============================================================================
/** Lock-free parameter block for one insert effect. Written by the UI, read by audio. */
struct InsertState
{
    std::atomic<int>  type   { 0 };
    std::atomic<bool> bypass { false };
    std::array<std::atomic<float>, kMaxInsertParams> p {};
    std::atomic<uint32_t> version { 1 };

    float get (int i) const noexcept          { return p[(size_t) i].load (std::memory_order_relaxed); }
    void  set (int i, float v) noexcept       { p[(size_t) i].store (v); version.fetch_add (1); }
    void  bump() noexcept                     { version.fetch_add (1); }

    void copyFrom (const InsertState& o) noexcept
    {
        type.store (o.type.load()); bypass.store (o.bypass.load());
        for (int i = 0; i < kMaxInsertParams; ++i) p[(size_t) i].store (o.get (i));
        bump();
    }
};

/** One microphone channel strip inside a slot's mixer. */
struct StripState
{
    std::atomic<float> levelDb  { 0.0f };
    std::atomic<float> pan      { 0.0f };
    std::atomic<bool>  polarity { false };
    std::atomic<bool>  mute     { false };
    std::atomic<bool>  solo     { false };
    std::atomic<int>   output   { 0 };      // 0 = MAIN, 1..10 = aux out
    std::array<InsertState, kNumInserts> inserts;

    void reset() noexcept
    {
        levelDb = 0.0f; pan = 0.0f; polarity = false; mute = false; solo = false; output = 0;
        for (auto& i : inserts) { i.type = 0; i.bypass = false; i.bump(); }
    }
};

struct SlotMixState
{
    std::array<StripState, kMaxMics> strips;
    std::atomic<float> masterDb  { 0.0f };
    std::atomic<bool>  bypassAll { false };
};

//==============================================================================
/** Describes a parameter of an insert effect (used by the UI and for defaults). */
struct InsertParamDesc
{
    juce::String name;
    float minV, maxV, defV;
    float skewCentre;               // 0 = linear
    juce::String suffix;
    juce::StringArray choices;      // non-empty => discrete choice
};

const std::vector<InsertParamDesc>& getInsertParams (InsertType t);
void applyInsertDefaults (InsertState& s, InsertType t);
juce::String insertTypeName (InsertType t);

//==============================================================================
inline float dbToGain (float db) noexcept      { return db <= -96.0f ? 0.0f : std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) noexcept       { return g > 1.0e-6f ? 20.0f * std::log10 (g) : -120.0f; }

/** Equal-power-ish balance law for a stereo signal. */
inline void balanceGains (float pan, float& gl, float& gr) noexcept
{
    pan = juce::jlimit (-1.0f, 1.0f, pan);
    gl = pan <= 0.0f ? 1.0f : 1.0f - pan;
    gr = pan >= 0.0f ? 1.0f : 1.0f + pan;
}

/** Applies a per-slot velocity curve. bend in [-1, 1]. */
inline float applyVelocityCurve (float vel01, float bend) noexcept
{
    vel01 = juce::jlimit (0.0f, 1.0f, vel01);
    const float expo = std::pow (4.0f, -bend);
    return std::pow (vel01, expo);
}
} // namespace hs
