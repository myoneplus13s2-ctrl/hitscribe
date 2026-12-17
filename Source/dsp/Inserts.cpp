#include "Inserts.h"

namespace hs
{
//==============================================================================
const std::vector<InsertParamDesc>& getInsertParams (InsertType t)
{
    static const std::vector<InsertParamDesc> none;
    static const std::vector<InsertParamDesc> eq = []
    {
        std::vector<InsertParamDesc> v;
        const juce::StringArray types { "OFF", "BELL", "LO SHELF", "HI SHELF" };
        const float defT[] = { 2, 1, 1, 3 };
        const float defF[] = { 100, 400, 2500, 8000 };
        for (int b = 0; b < 4; ++b)
        {
            const auto n = juce::String (b + 1);
            v.push_back ({ "BAND " + n, 0, 3, defT[b], 0, "", types });
            v.push_back ({ n + " FREQ", 20, 20000, defF[b], 1000, "", {} });
            v.push_back ({ n + " GAIN", -18, 18, 0, 0, "", {} });
            v.push_back ({ n + " Q", 0.2f, 10, 0.9f, 1.0f, "", {} });
        }
        const juce::StringArray slopes { "OFF", "12 dB", "24 dB", "48 dB" };
        v.push_back ({ "HPF", 20, 2000, 30, 200, " Hz", {} });
        v.push_back ({ "HPF SLOPE", 0, 3, 0, 0, "", slopes });
        v.push_back ({ "LPF", 1000, 20000, 18000, 6000, " Hz", {} });
        v.push_back ({ "LPF SLOPE", 0, 3, 0, 0, "", slopes });
        return v;
    }();
    static const std::vector<InsertParamDesc> comp = {
        { "MODE", 0, 2, 0, 0, "", { "CLEAN", "FET", "VCA PUNCH" } },
        { "THRESHOLD", -60, 0, -18, 0, " dB", {} },
        { "RATIO", 1, 20, 4, 4, ":1", {} },
        { "ATTACK", 0.05f, 100, 10, 8, " ms", {} },
        { "RELEASE", 5, 1000, 120, 120, " ms", {} },
        { "MAKEUP", 0, 24, 0, 0, " dB", {} },
        { "INPUT", 0, 24, 0, 0, " dB", {} },
        { "SC LOW CUT", 0, 500, 0, 120, " Hz", {} },
        { "DRY/WET", 0, 100, 100, 0, " %", {} },
    };
    static const std::vector<InsertParamDesc> sat = {
        { "MODE", 0, 1, 0, 0, "", { "TAPE", "TUBE" } },
        { "DRIVE", 0, 36, 6, 0, " dB", {} },
        { "OUTPUT", -24, 12, 0, 0, " dB", {} },
        { "LO CUT", 10, 500, 10, 80, " Hz", {} },
        { "HI CUT", 2000, 20000, 20000, 8000, " Hz", {} },
        { "TONE", -100, 100, 0, 0, "", {} },
        { "MIX", 0, 100, 100, 0, " %", {} },
        { "AUTO", 0, 1, 1, 0, "", { "OFF", "ON" } },
    };

    switch (t)
    {
        case InsertType::EQ:   return eq;
        case InsertType::Comp: return comp;
        case InsertType::Sat:  return sat;
        default:               return none;
    }
}

void applyInsertDefaults (InsertState& s, InsertType t)
{
    const auto& d = getInsertParams (t);
    for (int i = 0; i < kMaxInsertParams; ++i)
        s.p[(size_t) i].store (i < (int) d.size() ? d[(size_t) i].defV : 0.0f);
    s.type = (int) t;
    s.bypass = false;
    s.bump();
}

juce::String insertTypeName (InsertType t)
{
    switch (t)
    {
        case InsertType::EQ:   return "EQ";
        case InsertType::Comp: return "COMP";
        case InsertType::Sat:  return "SAT";
        default:               return "";
    }
}

//==============================================================================
void EQDesign::design (const InsertState& s, double sr)
{
    for (int b = 0; b < 4; ++b)
    {
        const int base = b * eqp::bandStride;
        const int type = (int) std::lround (s.get (base + eqp::bType));
        const double f = s.get (base + eqp::bFreq), g = s.get (base + eqp::bGain), q = std::max (0.1f, s.get (base + eqp::bQ));
        bandOn[b] = type != 0;
        switch (type)
        {
            case 1: bands[b].setPeak (sr, f, q, g); break;
            case 2: bands[b].setLowShelf (sr, f, std::min (q, 2.0), g); break;
            case 3: bands[b].setHighShelf (sr, f, std::min (q, 2.0), g); break;
            default: bands[b].setIdentity(); break;
        }
    }
    hpf.set (true,  sr, s.get (eqp::hpfFreq), (int) std::lround (s.get (eqp::hpfSlope)));
    lpf.set (false, sr, s.get (eqp::lpfFreq), (int) std::lround (s.get (eqp::lpfSlope)));
}

double EQDesign::magnitudeDb (double f, double sr) const
{
    double m = hpf.magnitudeDb (f, sr) + lpf.magnitudeDb (f, sr);
    for (int b = 0; b < 4; ++b)
        if (bandOn[b]) m += bands[b].magnitudeDb (f, sr);
    return m;
}

//==============================================================================
void InsertProcessor::prepare (double sampleRate)
{
    sr = sampleRate;
    lastVersion = 0;
    lastType = -1;
    reset();
}

void InsertProcessor::reset()
{
    for (auto& b : eq.bands) b.reset();
    eq.hpf.reset(); eq.lpf.reset();
    scFilter.reset(); satLoCut.reset(); satHiCut.reset(); tiltLo.reset(); tiltHi.reset(); dcBlock.reset();
    envDb = -120.0f; rms = 0.0f; grSmooth = 0.0f;
}

void InsertProcessor::update (InsertState& st, int type)
{
    if (type == (int) InsertType::EQ)
    {
        eq.design (st, sr);
    }
    else if (type == (int) InsertType::Comp)
    {
        const float atkMs = std::max (0.05f, st.get (compp::attack));
        const float relMs = std::max (5.0f, st.get (compp::release));
        atkCoef = (float) std::exp (-1.0 / (atkMs * 0.001 * sr));
        relCoef = (float) std::exp (-1.0 / (relMs * 0.001 * sr));
        rmsCoef = (float) std::exp (-1.0 / (0.010 * sr));
        const float sc = st.get (compp::scFreq);
        scOn = sc >= 20.0f;
        if (scOn) scFilter.setHighpass (sr, sc, 0.7071);
    }
    else if (type == (int) InsertType::Sat)
    {
        satLoCut.setHighpass (sr, st.get (satp::loCut), 0.7071);
        satHiCut.setLowpass (sr, st.get (satp::hiCut), 0.7071);
        const float tone = st.get (satp::tone) / 100.0f;             // -1 dark .. +1 bright
        tiltLo.setLowShelf (sr, 700.0, 0.7071, -tone * 6.0);
        tiltHi.setHighShelf (sr, 2500.0, 0.7071, tone * 6.0);
        dcBlock.setHighpass (sr, 8.0, 0.7071);
    }
}

void InsertProcessor::process (float* l, float* r, int n, InsertState& st)
{
    const int type = st.type.load();
    if (type == 0 || st.bypass.load())
    {
        gainReductionDb = 0.0f;
        return;
    }

    const auto v = st.version.load();
    if (v != lastVersion || type != lastType)
    {
        if (type != lastType) reset();
        lastVersion = v; lastType = type;
        update (st, type);
    }

    if (type == (int) InsertType::EQ)
    {
        for (int i = 0; i < n; ++i)
        {
            float a = l[i], b = r[i];
            a = eq.hpf.process (a, 0); b = eq.hpf.process (b, 1);
            for (int k = 0; k < 4; ++k)
                if (eq.bandOn[k]) { a = eq.bands[k].process (a, 0); b = eq.bands[k].process (b, 1); }
            a = eq.lpf.process (a, 0); b = eq.lpf.process (b, 1);
            l[i] = a; r[i] = b;
        }
        return;
    }

    if (type == (int) InsertType::Comp)
    {
        const int mode = (int) std::lround (st.get (compp::mode));
        const float thr = st.get (compp::threshold);
        const float ratio = std::max (1.0f, st.get (compp::ratio));
        const float makeup = dbToGain (st.get (compp::makeup));
        const float inGain = mode == 1 ? dbToGain (st.get (compp::input)) : 1.0f;
        const float wet = st.get (compp::mix) * 0.01f;
        const float knee = mode == 0 ? 6.0f : (mode == 2 ? 2.0f : 0.0f);
        float maxGr = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            float a = l[i] * inGain, b = r[i] * inGain;
            if (mode == 1) { a = std::tanh (a * 0.9f) / 0.9f; b = std::tanh (b * 0.9f) / 0.9f; }

            float det = 0.5f * (a + b);
            if (scOn) det = scFilter.process (det, 0);
            float levelDb;
            if (mode == 0)
            {
                rms = rmsCoef * rms + (1.0f - rmsCoef) * det * det;
                levelDb = gainToDb (std::sqrt (rms) * 1.414f);
            }
            else
            {
                levelDb = gainToDb (std::max (std::abs (a), std::abs (b)));
            }

            // static curve with soft knee
            const float over = levelDb - thr;
            float gr = 0.0f;
            if (knee > 0.0f && over > -knee * 0.5f && over < knee * 0.5f)
            {
                const float x = over + knee * 0.5f;
                gr = (1.0f / ratio - 1.0f) * x * x / (2.0f * knee);
            }
            else if (over >= knee * 0.5f)
            {
                gr = over * (1.0f / ratio - 1.0f);
            }

            // attack/release ballistics on gain reduction (gr <= 0)
            float relC = relCoef;
            if (mode == 2) relC = std::pow (relCoef, 1.0f + std::min (3.0f, -grSmooth / 6.0f)); // punchier release
            grSmooth = gr < grSmooth ? atkCoef * grSmooth + (1.0f - atkCoef) * gr
                                     : relC * grSmooth + (1.0f - relC) * gr;
            maxGr = std::min (maxGr, grSmooth);

            const float g = dbToGain (grSmooth) * makeup;
            l[i] = l[i] * (1.0f - wet) + a * g * wet;
            r[i] = r[i] * (1.0f - wet) + b * g * wet;
        }
        gainReductionDb = maxGr;
        return;
    }

    if (type == (int) InsertType::Sat)
    {
        const int mode = (int) std::lround (st.get (satp::mode));
        const float driveDb = st.get (satp::drive);
        const float drive = dbToGain (driveDb);
        const bool autoGain = st.get (satp::autoGain) > 0.5f;
        const float outDb = autoGain ? -driveDb * 0.75f : st.get (satp::output);
        const float outG = dbToGain (outDb);
        const float wet = st.get (satp::mix) * 0.01f;
        const float bias = mode == 1 ? 0.25f : 0.0f;
        const float biasOff = std::tanh (bias);

        float* ch[2] = { l, r };
        for (int c = 0; c < 2; ++c)
        {
            float* x = ch[c];
            for (int i = 0; i < n; ++i)
            {
                const float dry = x[i];
                float s = satLoCut.process (dry, c) * drive;
                if (mode == 0) // tape: smooth symmetric with gentle compression
                    s = std::tanh (s) * (1.0f - 0.08f * s * s / (1.0f + s * s));
                else           // tube: asymmetric, even harmonics
                    s = std::tanh (s + bias) - biasOff;
                s = tiltHi.process (tiltLo.process (s, c), c);
                s = satHiCut.process (dcBlock.process (s, c), c) * outG;
                x[i] = dry * (1.0f - wet) + s * wet;
            }
        }
        gainReductionDb = 0.0f;
    }
}
} // namespace hs
