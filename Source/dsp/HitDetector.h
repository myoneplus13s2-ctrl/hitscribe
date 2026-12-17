#pragma once
#include "../Common.h"
#include "Biquad.h"

namespace hs
{
/**
    Transient detector working on a mono, gain-adjusted signal.

    - The signal is band-limited by detector-only HPF/LPF (24 dB/oct each).
    - A fast peak envelope is compared with an absolute threshold and with a slower
      "background" envelope. A hit is an onset where the fast envelope clears the
      threshold AND rises a given ratio above the background (DEPTH lowers that ratio,
      which lets ghost notes and fast rolls through).
    - HOLD blocks re-triggering for a minimum interval.
*/
class HitDetector
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        fastRel = (float) std::exp (-1.0 / (0.010 * sr));
        slowAtk = (float) std::exp (-1.0 / (0.008 * sr));
        slowRel = (float) std::exp (-1.0 / (0.033 * sr));
        peakHoldLen = (int) (0.012 * sr);     // bridges the half-period of low drums (>= ~42 Hz)
        reset();
        lastHpf = lastLpf = -1.0f;
    }

    void reset()
    {
        hp.reset(); lp.reset();
        fastEnv = slowEnv = 0.0f;
        holdCount = 0;
        sinceHit = 1 << 30;
    }

    void setFilters (float hpfHz, float lpfHz)
    {
        if (hpfHz != lastHpf) { hp.set (true, sr, hpfHz, 2); lastHpf = hpfHz; }
        if (lpfHz != lastLpf) { lp.set (false, sr, lpfHz, 2); lastLpf = lpfHz; }
    }

    /** threshold param 0..100 (higher = more sensitive), depth 0..100, hold in ms. */
    void setDetection (float thresholdParam, float depthParam, float holdMs)
    {
        thresholdDb = thresholdParamToDb (thresholdParam);
        const float d = juce::jlimit (0.0f, 100.0f, depthParam);
        ratio = dbToGain (12.0f - 0.10f * d);                                   // 12 dB .. 2 dB rise needed
        const double relMs = 150.0 * std::pow (0.05, d / 100.0);                // background release 150 .. 7.5 ms
        slowRel = (float) std::exp (-1.0 / (relMs * 0.001 * sr));
        holdSamples = (int) (holdMs * 0.001 * sr);
        thrLin = dbToGain (thresholdDb);
    }

    static float thresholdParamToDb (float p) noexcept { return -6.0f - 0.54f * juce::jlimit (0.0f, 100.0f, p); }

    /** Returns the filtered sample. `onset` is set when a new hit starts at this sample. */
    inline float process (float x, bool& onset) noexcept
    {
        const float y = lp.process (hp.process (x, 0), 0);
        const float a = std::abs (y);

        const float prevSlow = slowEnv;
        if (a >= fastEnv) { fastEnv = a; holdCount = peakHoldLen; }
        else if (holdCount > 0) --holdCount;
        else fastEnv = fastRel * fastEnv + (1.0f - fastRel) * a;
        slowEnv = fastEnv > slowEnv ? slowAtk * slowEnv + (1.0f - slowAtk) * fastEnv
                                    : slowRel * slowEnv + (1.0f - slowRel) * fastEnv;

        onset = false;
        if (sinceHit < (1 << 30)) ++sinceHit;
        if (sinceHit >= holdSamples && fastEnv >= thrLin && fastEnv >= std::max (prevSlow, 1.0e-6f) * ratio)
        {
            onset = true;
            sinceHit = 0;
        }
        return y;
    }

    float getThresholdDb() const noexcept { return thresholdDb; }
    float getFastEnv() const noexcept { return fastEnv; }

private:
    double sr = 44100.0;
    CutFilter hp, lp;
    float lastHpf = -1, lastLpf = -1;
    float fastEnv = 0, slowEnv = 0, fastRel = 0, slowAtk = 0, slowRel = 0;
    float thresholdDb = -33.0f, thrLin = 0.02f, ratio = 2.0f;
    int holdSamples = 600, sinceHit = 1 << 30;
    int peakHoldLen = 512, holdCount = 0;
};
} // namespace hs
