#pragma once
#include "../Common.h"
#include "Biquad.h"

namespace hs
{
namespace eqp   { enum { bandStride = 4, bType = 0, bFreq = 1, bGain = 2, bQ = 3, hpfFreq = 16, hpfSlope = 17, lpfFreq = 18, lpfSlope = 19 }; }
namespace compp { enum { mode = 0, threshold, ratio, attack, release, makeup, input, scFreq, mix }; }
namespace satp  { enum { mode = 0, drive, output, loCut, hiCut, tone, mix, autoGain }; }

/** Builds EQ filters from an InsertState (shared by DSP and the UI curve display). */
struct EQDesign
{
    Biquad bands[4];
    bool bandOn[4] {};
    CutFilter hpf, lpf;

    void design (const InsertState& s, double sr);
    double magnitudeDb (double f, double sr) const;
};

/** Runs one insert slot (EQ / compressor / saturator) on a stereo buffer. */
class InsertProcessor
{
public:
    void prepare (double sampleRate);
    void reset();
    void process (float* l, float* r, int n, InsertState& st);

    std::atomic<float> gainReductionDb { 0.0f };

private:
    void update (InsertState& st, int type);

    double sr = 44100.0;
    uint32_t lastVersion = 0;
    int lastType = -1;

    // EQ
    EQDesign eq;

    // Compressor
    Biquad scFilter;
    bool scOn = false;
    float envDb = -120.0f, rms = 0.0f, grSmooth = 0.0f;
    float atkCoef = 0, relCoef = 0, rmsCoef = 0;

    // Saturator
    Biquad satLoCut, satHiCut, tiltLo, tiltHi, dcBlock;
};
} // namespace hs
