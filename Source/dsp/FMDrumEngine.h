// FM12 Drums - 12-operator FM drum engine (no JUCE dependency)
//
// Twelve sine operators are shared across the kit. The kit algorithm decides
// which drum each operator belongs to and how they modulate each other.
// Each drum also has a filtered noise source. Clap is noise only.
// The engine runs at 4x the host rate and decimates with two half-band FIRs.
#pragma once

#include "DspUtils.h"
#include "EngineParams.h"

#include <array>

namespace fm12
{
class FMDrumEngine
{
public:
    static constexpr int kOversampling = 4;

    FMDrumEngine();

    void prepare (double sampleRate);
    void reset();                              // silence everything
    void setParams (const EngineParams& p);    // call once per block, before process()

    // General MIDI drum notes. Returns false if the note isn't mapped.
    bool noteOn (int midiNote, float velocity01);
    void trigger (int slot, int variant, float velocity01);

    // Renders numSamples into left/right (overwrites).
    void process (float* left, float* right, int numSamples) noexcept;

    int getLatencySamples() const noexcept;

    // Highest envelope level an operator reached since the last call, scaled
    // by its level and velocity (0..1), then resets it. For the panel meters.
    float takeOpMeter (int op) noexcept;

    // variant: hats 0 = closed, 1 = open | toms 0/1/2 = low/mid/high
    static bool mapNote (int midiNote, int& slot, int& variant) noexcept;

private:
    struct OpVoice
    {
        AHDEnvelope env;
        double phase = 0.0, baseInc = 0.0;
        float carrierGain = 0.0f, modIndex = 0.0f, feedback = 0.0f;
        float prev1 = 0.0f, prev2 = 0.0f;
        bool fixed = false, active = false;
    };

    struct SlotVoice
    {
        PitchEnvelope pitch;
        BurstEnvelope noiseEnv;
        StateVariableFilter tone, noiseFilter;
        float gain = 0.0f, noiseGain = 0.0f;
        float panL = 1.0f, panR = 1.0f;
        float declick = 0.0f, lastOut = 0.0f, pitchMult = 1.0f;
    };

    struct CrossMod
    {
        bool active = false;
        int src = 0, dst = 0;
        float radians = 0.0f;
    };

    void renderOversampled (float& outL, float& outR) noexcept;

    EngineParams params;
    int algorithmIndex = 0;
    double sampleRate = 48000.0, osRate = 192000.0;

    std::array<OpVoice, kNumOps> ops {};
    std::array<SlotVoice, kNumSlots> slots {};
    std::array<float, kNumOps> opOut {};
    std::array<float, kNumOps> opMeter {};
    std::array<CrossMod, 2> xmods {};

    NoiseSource noise;
    HalfbandDecimator decim1L, decim1R, decim2L, decim2R;
    DcBlocker dcL, dcR;
    float declickCoef = 0.99f;
    float masterGain = 1.0f, driveAmount = 0.0f;
};

} // namespace fm12
