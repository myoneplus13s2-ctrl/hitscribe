#pragma once
#include <cmath>
#include <complex>

namespace hs
{
constexpr double kPi = 3.14159265358979323846;
/** Transposed direct form II biquad, RBJ cookbook designs, up to 2 channels. */
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1[2] {}, z2[2] {};

    void reset() noexcept { z1[0] = z1[1] = z2[0] = z2[1] = 0.0; }

    inline float process (float x, int ch) noexcept
    {
        const double y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return (float) y;
    }

    void setIdentity() noexcept { b0 = 1; b1 = b2 = a1 = a2 = 0; }

    void setNormalised (double nb0, double nb1, double nb2, double na0, double na1, double na2) noexcept
    {
        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0; a1 = na1 / na0; a2 = na2 / na0;
    }

    static double clampF (double f, double sr) { return std::fmax (5.0, std::fmin (f, sr * 0.49)); }

    void setLowpass (double sr, double f, double q)
    {
        const double w = 2.0 * kPi * clampF (f, sr) / sr, c = std::cos (w), a = std::sin (w) / (2.0 * q);
        setNormalised ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + a, -2 * c, 1 - a);
    }

    void setHighpass (double sr, double f, double q)
    {
        const double w = 2.0 * kPi * clampF (f, sr) / sr, c = std::cos (w), a = std::sin (w) / (2.0 * q);
        setNormalised ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + a, -2 * c, 1 - a);
    }

    void setPeak (double sr, double f, double q, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * kPi * clampF (f, sr) / sr, c = std::cos (w), a = std::sin (w) / (2.0 * q);
        setNormalised (1 + a * A, -2 * c, 1 - a * A, 1 + a / A, -2 * c, 1 - a / A);
    }

    void setLowShelf (double sr, double f, double q, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * kPi * clampF (f, sr) / sr, c = std::cos (w), a = std::sin (w) / (2.0 * q);
        const double s = 2.0 * std::sqrt (A) * a;
        setNormalised (A * ((A + 1) - (A - 1) * c + s), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - s),
                       (A + 1) + (A - 1) * c + s, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - s);
    }

    void setHighShelf (double sr, double f, double q, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * kPi * clampF (f, sr) / sr, c = std::cos (w), a = std::sin (w) / (2.0 * q);
        const double s = 2.0 * std::sqrt (A) * a;
        setNormalised (A * ((A + 1) + (A - 1) * c + s), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - s),
                       (A + 1) - (A - 1) * c + s, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - s);
    }

    double magnitudeDb (double f, double sr) const
    {
        const double w = 2.0 * kPi * f / sr;
        const std::complex<double> z1c = std::polar (1.0, -w), z2c = std::polar (1.0, -2.0 * w);
        const auto num = b0 + b1 * z1c + b2 * z2c;
        const auto den = 1.0 + a1 * z1c + a2 * z2c;
        return 20.0 * std::log10 (std::fmax (1.0e-9, std::abs (num / den)));
    }
};

/** Cascaded Butterworth high/low-pass with selectable order (0, 2, 4, 8). */
struct CutFilter
{
    Biquad s[4];
    int numSections = 0;

    void reset() noexcept { for (auto& b : s) b.reset(); }

    void set (bool highpass, double sr, double f, int slopeIndex)
    {
        static const double q2[] = { 0.7071 };
        static const double q4[] = { 0.5412, 1.3066 };
        static const double q8[] = { 0.5098, 0.6013, 0.9000, 2.5629 };
        const double* qs = nullptr;
        switch (slopeIndex)
        {
            case 1: numSections = 1; qs = q2; break;
            case 2: numSections = 2; qs = q4; break;
            case 3: numSections = 4; qs = q8; break;
            default: numSections = 0; return;
        }
        for (int i = 0; i < numSections; ++i)
            highpass ? s[i].setHighpass (sr, f, qs[i]) : s[i].setLowpass (sr, f, qs[i]);
    }

    inline float process (float x, int ch) noexcept
    {
        for (int i = 0; i < numSections; ++i) x = s[i].process (x, ch);
        return x;
    }

    double magnitudeDb (double f, double sr) const
    {
        double m = 0;
        for (int i = 0; i < numSections; ++i) m += s[i].magnitudeDb (f, sr);
        return m;
    }
};
} // namespace hs
