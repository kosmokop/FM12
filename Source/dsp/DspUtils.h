// FM12 Drums - small DSP building blocks (no JUCE dependency)
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace fm12
{
constexpr double kPiD = 3.14159265358979323846;
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kInvTwoPi = 1.0f / kTwoPi;

//==============================================================================
// Sine lookup with linear interpolation. Phase is in cycles (any real value).
class SineTable
{
public:
    static constexpr int kSize = 4096;

    static const SineTable& instance()
    {
        static const SineTable table;
        return table;
    }

    inline float operator() (double phaseCycles) const noexcept
    {
        const double p = phaseCycles - std::floor (phaseCycles);
        const double x = p * (double) kSize;
        int i = (int) x;
        float frac = (float) (x - (double) i);

        if (i >= kSize) // p rounded up to 1.0 for tiny negative phases
        {
            i = 0;
            frac = 0.0f;
        }

        return values[i] + frac * (values[i + 1] - values[i]);
    }

private:
    SineTable()
    {
        for (int i = 0; i <= kSize; ++i)
            values[i] = (float) std::sin (2.0 * kPiD * (double) i / (double) kSize);
    }

    float values[kSize + 1] {};
};

//==============================================================================
// Fast white noise, -1..1
struct NoiseSource
{
    uint32_t state = 0x9E3779B9u;

    inline float next() noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (float) (int32_t) state * (1.0f / 2147483648.0f);
    }
};

//==============================================================================
// Coefficient for an exponential decay that falls 60 dB in decayMs.
inline double decayCoefficient (double decayMs, double sampleRate) noexcept
{
    const double samples = std::max (0.1, decayMs) * 0.001 * sampleRate;
    return std::exp (std::log (0.001) / samples);
}

//==============================================================================
// Linear attack, hold, exponential decay (decay time = time to fall 60 dB).
class AHDEnvelope
{
public:
    void trigger (float attackMs, float holdMs, float decayMs, double sampleRate) noexcept
    {
        const double attackSamples = std::max (0.0, (double) attackMs) * 0.001 * sampleRate;
        holdSamples = (int) (std::max (0.0, (double) holdMs) * 0.001 * sampleRate);
        decayCoef = decayCoefficient (decayMs, sampleRate);
        value = 0.0;

        if (attackSamples >= 1.0)
        {
            attackInc = 1.0 / attackSamples;
            stage = Stage::Attack;
        }
        else
        {
            value = 1.0;
            stage = holdSamples > 0 ? Stage::Hold : Stage::Decay;
        }
    }

    void kill() noexcept
    {
        value = 0.0;
        stage = Stage::Idle;
    }

    bool isActive() const noexcept { return stage != Stage::Idle; }
    float current() const noexcept { return (float) value; }

    inline float next() noexcept
    {
        switch (stage)
        {
            case Stage::Idle:
                return 0.0f;

            case Stage::Attack:
                value += attackInc;
                if (value >= 1.0)
                {
                    value = 1.0;
                    stage = holdSamples > 0 ? Stage::Hold : Stage::Decay;
                }
                return (float) value;

            case Stage::Hold:
                if (--holdSamples <= 0)
                    stage = Stage::Decay;
                return (float) value;

            case Stage::Decay:
                value *= decayCoef;
                if (value < 1.0e-5)
                {
                    value = 0.0;
                    stage = Stage::Idle;
                }
                return (float) value;
        }

        return 0.0f;
    }

private:
    enum class Stage { Idle, Attack, Hold, Decay };

    Stage stage = Stage::Idle;
    double value = 0.0, attackInc = 1.0, decayCoef = 0.0;
    int holdSamples = 0;
};

//==============================================================================
// Noise envelope: instant attack, exponential decay, with optional clap-style
// bursts (several fast re-triggers before the final decay).
class BurstEnvelope
{
public:
    void trigger (int bursts, float spacingMs, float decayMs, double sampleRate) noexcept
    {
        const double spacingSafe = std::max (0.5, (double) spacingMs);
        burstsLeft = std::max (1, bursts) - 1;
        spacing = std::max (1, (int) (spacingSafe * 0.001 * sampleRate));
        counter = spacing;
        shortCoef = decayCoefficient (spacingSafe * 2.5, sampleRate); // saw-tooth bursts
        longCoef = decayCoefficient (decayMs, sampleRate);
        coef = burstsLeft > 0 ? shortCoef : longCoef;
        value = 1.0;
        active = true;
    }

    void kill() noexcept
    {
        value = 0.0;
        burstsLeft = 0;
        active = false;
    }

    bool isActive() const noexcept { return active; }

    inline float next() noexcept
    {
        if (! active)
            return 0.0f;

        const float out = (float) value;
        value *= coef;

        if (burstsLeft > 0)
        {
            if (--counter <= 0)
            {
                --burstsLeft;
                counter = spacing;
                value = 1.0;
                coef = burstsLeft > 0 ? shortCoef : longCoef;
            }
        }
        else if (value < 1.0e-5)
        {
            value = 0.0;
            active = false;
        }

        return out;
    }

private:
    double value = 0.0, coef = 0.0, shortCoef = 0.0, longCoef = 0.0;
    int burstsLeft = 0, spacing = 1, counter = 0;
    bool active = false;
};

//==============================================================================
// Pitch envelope: starts at `semitones` and decays to 0 (time = fall to 1 %).
class PitchEnvelope
{
public:
    void trigger (float semitones, float timeMs, double sampleRate) noexcept
    {
        amount = semitones;
        level = std::abs (semitones) > 1.0e-4f ? 1.0 : 0.0;
        const double samples = std::max (0.1, (double) timeMs) * 0.001 * sampleRate;
        coef = std::exp (std::log (0.01) / samples);
    }

    void reset() noexcept { level = 0.0; }

    inline float nextMultiplier() noexcept
    {
        if (level < 1.0e-6)
            return 1.0f;

        const float m = std::exp2 (amount * (float) level * (1.0f / 12.0f));
        level *= coef;
        return m;
    }

private:
    float amount = 0.0f;
    double level = 0.0, coef = 0.0;
};

//==============================================================================
// Topology-preserving state variable filter (Cytomic / Simper form).
class StateVariableFilter
{
public:
    enum Mode { Off = 0, LowPass = 1, BandPass = 2, HighPass = 3 };

    void setup (int newMode, float cutoffHz, float q, double sampleRate) noexcept
    {
        mode = std::clamp (newMode, 0, 3);
        const double fc = std::clamp ((double) cutoffHz, 10.0, sampleRate * 0.45);
        g = (float) std::tan (kPiD * fc / sampleRate);
        k = 1.0f / std::max (0.1f, q);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    void reset() noexcept { ic1 = ic2 = 0.0f; }

    inline float process (float v0) noexcept
    {
        if (mode == Off)
            return v0;

        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;

        switch (mode)
        {
            case LowPass:  return v2;
            case BandPass: return k * v1;            // unity gain at the centre
            case HighPass: return v0 - k * v1 - v2;
            default:       return v0;
        }
    }

private:
    int mode = Off;
    float g = 0.0f, k = 1.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, ic1 = 0.0f, ic2 = 0.0f;
};

//==============================================================================
// Kaiser-windowed half-band FIR, decimates by 2 (two samples in, one out).
class HalfbandDecimator
{
public:
    void prepare (int numTaps = 63, double kaiserBeta = 8.0)
    {
        taps = numTaps;
        coeffs.assign ((size_t) taps, 0.0f);
        const int m = (taps - 1) / 2;

        std::vector<double> h ((size_t) taps);
        double sum = 0.0;

        for (int n = 0; n < taps; ++n)
        {
            const int k = n - m;
            const double ideal = (k == 0) ? 0.5 : std::sin (kPiD * (double) k * 0.5) / (kPiD * (double) k);
            const double r = (double) k / (double) m;
            const double w = besselI0 (kaiserBeta * std::sqrt (std::max (0.0, 1.0 - r * r))) / besselI0 (kaiserBeta);
            h[(size_t) n] = ideal * w;
            sum += h[(size_t) n];
        }

        for (int n = 0; n < taps; ++n)
            coeffs[(size_t) n] = (float) (h[(size_t) n] / sum);

        history.assign ((size_t) taps * 2, 0.0f);
        pos = 0;
    }

    void reset()
    {
        std::fill (history.begin(), history.end(), 0.0f);
        pos = 0;
    }

    // Group delay in samples at this stage's input rate
    int latency() const noexcept { return (taps - 1) / 2; }

    inline float process (float a, float b) noexcept
    {
        push (a);
        push (b);

        const float* x = history.data() + pos;
        float acc = 0.0f;

        for (int n = 0; n < taps; ++n)
            acc += coeffs[(size_t) n] * x[n];

        return acc;
    }

private:
    inline void push (float s) noexcept
    {
        pos = (pos == 0) ? taps - 1 : pos - 1;
        history[(size_t) pos] = s;
        history[(size_t) (pos + taps)] = s;
    }

    static double besselI0 (double x)
    {
        double sum = 1.0, term = 1.0;
        const double q = x * x * 0.25;

        for (int k = 1; k < 60; ++k)
        {
            term *= q / ((double) k * (double) k);
            sum += term;
            if (term < 1.0e-12 * sum)
                break;
        }

        return sum;
    }

    std::vector<float> coeffs, history;
    int taps = 63, pos = 0;
};

//==============================================================================
struct DcBlocker
{
    float x1 = 0.0f, y1 = 0.0f, r = 0.9995f;

    void setup (double sampleRate, double cutoffHz = 5.0) noexcept
    {
        r = (float) (1.0 - (2.0 * kPiD * cutoffHz / sampleRate));
    }

    void reset() noexcept { x1 = y1 = 0.0f; }

    inline float process (float x) noexcept
    {
        const float y = x - x1 + r * y1;
        x1 = x;
        y1 = y;
        return y;
    }
};

} // namespace fm12
