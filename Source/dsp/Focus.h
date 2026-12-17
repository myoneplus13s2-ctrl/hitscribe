#pragma once
#include "../Common.h"
#include <juce_dsp/juce_dsp.h>

namespace hs
{
using Fingerprint = std::array<float, kNumBands>;

/** Spectral fingerprint of a hit: log-spaced band energies (dB), mean removed. */
class Fingerprinter
{
public:
    void prepare (double sampleRate);
    int  getSize() const noexcept { return fftSize; }

    /** `input` must hold getSize() samples starting just before the onset. */
    void compute (const float* input, Fingerprint& out) noexcept;

    /** Mean absolute dB difference between two fingerprints. */
    static float distance (const Fingerprint& a, const Fingerprint& b) noexcept;

    /** 0..100 match score used for display. */
    static float matchPercent (float distanceDb) noexcept { return juce::jlimit (0.0f, 100.0f, 100.0f - distanceDb * 5.0f); }

    /** FOCUS amount (0..100) -> maximum accepted distance in dB. */
    static float toleranceFor (float amount) noexcept { return 18.0f - 0.16f * juce::jlimit (0.0f, 100.0f, amount); }

private:
    double sr = 44100.0;
    int fftOrder = 10, fftSize = 1024;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> window, work;
    std::array<int, kNumBands + 1> edges {};
};

/** Accumulates fingerprints while learning. */
struct FocusLearner
{
    Fingerprint sum {};
    int count = 0;
    void reset() noexcept { sum.fill (0.0f); count = 0; }
    void add (const Fingerprint& f) noexcept { for (int i = 0; i < kNumBands; ++i) sum[(size_t) i] += f[(size_t) i]; ++count; }
    Fingerprint average() const noexcept
    {
        Fingerprint r {};
        if (count > 0) for (int i = 0; i < kNumBands; ++i) r[(size_t) i] = sum[(size_t) i] / (float) count;
        return r;
    }
};
} // namespace hs
