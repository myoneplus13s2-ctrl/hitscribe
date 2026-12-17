#include "Focus.h"

namespace hs
{
void Fingerprinter::prepare (double sampleRate)
{
    sr = sampleRate;
    fftOrder = sr <= 50000.0 ? 10 : (sr <= 100000.0 ? 11 : 12);
    fftSize = 1 << fftOrder;
    fft = std::make_unique<juce::dsp::FFT> (fftOrder);
    window.resize ((size_t) fftSize);
    for (int i = 0; i < fftSize; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) (fftSize - 1));
    work.assign ((size_t) fftSize * 2, 0.0f);

    const double lo = 40.0, hi = std::min (16000.0, sr * 0.45);
    for (int b = 0; b <= kNumBands; ++b)
    {
        const double f = lo * std::pow (hi / lo, (double) b / kNumBands);
        edges[(size_t) b] = juce::jlimit (1, fftSize / 2, (int) std::lround (f * fftSize / sr));
    }
    for (int b = 1; b <= kNumBands; ++b)
        edges[(size_t) b] = std::max (edges[(size_t) b], edges[(size_t) b - 1] + 1);
}

void Fingerprinter::compute (const float* input, Fingerprint& out) noexcept
{
    std::fill (work.begin(), work.end(), 0.0f);
    for (int i = 0; i < fftSize; ++i)
        work[(size_t) i] = input[i] * window[(size_t) i];
    fft->performFrequencyOnlyForwardTransform (work.data(), true);

    float mean = 0.0f;
    for (int b = 0; b < kNumBands; ++b)
    {
        double e = 0.0;
        const int a = edges[(size_t) b], z = std::min (edges[(size_t) b + 1], fftSize / 2);
        for (int k = a; k < z; ++k) e += (double) work[(size_t) k] * work[(size_t) k];
        e /= std::max (1, z - a);
        out[(size_t) b] = 10.0f * std::log10 ((float) e + 1.0e-12f);
        mean += out[(size_t) b];
    }
    mean /= (float) kNumBands;
    for (auto& v : out) v = std::max (-60.0f, v - mean);
}

float Fingerprinter::distance (const Fingerprint& a, const Fingerprint& b) noexcept
{
    float d = 0.0f;
    for (int i = 0; i < kNumBands; ++i) d += std::abs (a[(size_t) i] - b[(size_t) i]);
    return d / (float) kNumBands;
}
} // namespace hs
