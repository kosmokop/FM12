// FM12 Drums - engine parameters, the parameter table and the factory kits
#pragma once

#include "KitAlgorithms.h"

#include <array>
#include <string>
#include <vector>

namespace fm12
{
//==============================================================================
struct OpParams
{
    float mode = 0.0f;      // 0 = ratio of the drum's tune, 1 = fixed Hz
    float ratio = 1.0f;
    float fixedHz = 440.0f;
    float detune = 0.0f;    // cents
    float level = 0.0f;     // 0..1. Carrier: volume. Modulator: modulation depth.
    float attack = 0.0f;    // ms
    float hold = 0.0f;      // ms
    float decay = 200.0f;   // ms to fall 60 dB
    float velSens = 0.5f;   // 0..1
    float feedback = 0.0f;  // 0..1 self-modulation
};

struct SlotParams
{
    float tune = 100.0f;      // Hz, base frequency for ratio-mode operators
    float pitchAmount = 0.0f; // semitones added at the hit, falling back to 0
    float pitchDecay = 50.0f; // ms for the pitch envelope to fall to 1 %
    float level = 0.8f;
    float pan = 0.0f;         // -1..1
    float velSens = 0.5f;     // 0..1
    float noiseLevel = 0.0f;
    float noiseMode = 3.0f;   // 0 white, 1 low-pass, 2 band-pass, 3 high-pass
    float noiseFreq = 5000.0f;
    float noiseQ = 0.7f;
    float noiseDecay = 100.0f;
    float toneMode = 0.0f;    // filter on the FM part: 0 off, 1 LP, 2 BP, 3 HP
    float toneFreq = 8000.0f;
    float toneQ = 0.7f;
    float extraA = 0.0f;      // hats: open decay multiplier | toms: spread (st) | clap: bursts
    float extraB = 0.0f;      // clap: burst spacing (ms)
};

struct CrossModParams
{
    float source = 0.0f; // 0 = off, 1..12 = operator number
    float dest = 0.0f;   // 0..11 = operator index (Op 1..Op 12)
    float amount = 0.0f; // 0..1
};

struct EngineParams
{
    float algorithm = 0.0f;
    float masterDb = 0.0f;
    float drive = 0.0f;
    std::array<CrossModParams, 2> xmod {};
    std::array<SlotParams, kNumSlots> slot {};
    std::array<OpParams, kNumOps> op {};
};

//==============================================================================
enum class ParamKind { Float, Choice, Int };

struct ParamSpec
{
    std::string id;
    std::string name;
    float min = 0.0f, max = 1.0f;
    float centre = -1.0f; // skew centre; outside (min, max) = linear
    ParamKind kind = ParamKind::Float;
    std::vector<std::string> choices {};
    std::string unit {};
};

inline const char* slotKey (int s)
{
    static const char* keys[kNumSlots] = { "kick", "snare", "hats", "toms", "perc", "cymbal", "clap" };
    return keys[s];
}

inline const char* slotName (int s)
{
    static const char* names[kNumSlots] = { "Kick", "Snare", "Hats", "Toms", "Perc", "Cymbal", "Clap" };
    return names[s];
}

//==============================================================================
// Calls fn (spec, field) for every parameter, always in the same order.
// The plugin uses this to build its parameters and to copy their values into
// an EngineParams, so there is one list to maintain.
// Note: builds strings, so don't call it on the audio thread.
template <typename Fn>
void forEachParam (EngineParams& p, Fn&& fn)
{
    using K = ParamKind;

    std::vector<std::string> algorithmNames;
    for (const auto& a : kAlgorithms)
        algorithmNames.emplace_back (a.name);

    fn (ParamSpec { "algorithm", "Kit Algorithm", 0.0f, (float) (kNumAlgorithms - 1), -1.0f, K::Choice, algorithmNames }, p.algorithm);
    fn (ParamSpec { "master", "Master Level", -24.0f, 6.0f, -1.0f, K::Float, {}, "dB" }, p.masterDb);
    fn (ParamSpec { "drive", "Drive", 0.0f, 1.0f }, p.drive);

    std::vector<std::string> fromChoices { "Off" }, toChoices;
    for (int i = 1; i <= kNumOps; ++i)
    {
        fromChoices.push_back ("Op " + std::to_string (i));
        toChoices.push_back ("Op " + std::to_string (i));
    }

    for (int x = 0; x < 2; ++x)
    {
        const std::string k = "xmod" + std::to_string (x + 1);
        const std::string n = "X-Mod " + std::to_string (x + 1);
        auto& xm = p.xmod[(size_t) x];
        fn (ParamSpec { k + "_src", n + " From", 0.0f, (float) kNumOps, -1.0f, K::Choice, fromChoices }, xm.source);
        fn (ParamSpec { k + "_dst", n + " To", 0.0f, (float) (kNumOps - 1), -1.0f, K::Choice, toChoices }, xm.dest);
        fn (ParamSpec { k + "_amt", n + " Amount", 0.0f, 1.0f }, xm.amount);
    }

    const std::vector<std::string> noiseModes { "White", "Low-pass", "Band-pass", "High-pass" };
    const std::vector<std::string> toneModes { "Off", "Low-pass", "Band-pass", "High-pass" };

    for (int s = 0; s < kNumSlots; ++s)
    {
        auto& sp = p.slot[(size_t) s];
        const std::string k = slotKey (s);
        const std::string n = slotName (s);
        const bool hasOps = (s != kClap);

        if (hasOps)
        {
            fn (ParamSpec { k + "_tune", n + " Tune", 20.0f, 2000.0f, 150.0f, K::Float, {}, "Hz" }, sp.tune);
            fn (ParamSpec { k + "_pitch", n + " Pitch Env", -24.0f, 48.0f, -1.0f, K::Float, {}, "st" }, sp.pitchAmount);
            fn (ParamSpec { k + "_pdecay", n + " Pitch Decay", 1.0f, 1000.0f, 80.0f, K::Float, {}, "ms" }, sp.pitchDecay);
        }

        fn (ParamSpec { k + "_level", n + " Level", 0.0f, 1.0f }, sp.level);
        fn (ParamSpec { k + "_pan", n + " Pan", -1.0f, 1.0f }, sp.pan);
        fn (ParamSpec { k + "_vel", n + " Velocity", 0.0f, 1.0f }, sp.velSens);
        fn (ParamSpec { k + "_noise", n + " Noise Level", 0.0f, 1.0f }, sp.noiseLevel);
        fn (ParamSpec { k + "_nmode", n + " Noise Filter", 0.0f, 3.0f, -1.0f, K::Choice, noiseModes }, sp.noiseMode);
        fn (ParamSpec { k + "_nfreq", n + " Noise Freq", 20.0f, 20000.0f, 2000.0f, K::Float, {}, "Hz" }, sp.noiseFreq);
        fn (ParamSpec { k + "_nq", n + " Noise Q", 0.3f, 10.0f, 1.5f }, sp.noiseQ);
        fn (ParamSpec { k + "_ndecay", n + " Noise Decay", 1.0f, 3000.0f, 150.0f, K::Float, {}, "ms" }, sp.noiseDecay);

        if (hasOps)
        {
            fn (ParamSpec { k + "_tmode", n + " Tone Filter", 0.0f, 3.0f, -1.0f, K::Choice, toneModes }, sp.toneMode);
            fn (ParamSpec { k + "_tfreq", n + " Tone Freq", 20.0f, 20000.0f, 2000.0f, K::Float, {}, "Hz" }, sp.toneFreq);
            fn (ParamSpec { k + "_tq", n + " Tone Q", 0.3f, 10.0f, 1.5f }, sp.toneQ);
        }

        if (s == kHats)
            fn (ParamSpec { "hats_open", "Hats Open Decay", 1.0f, 20.0f, 6.0f, K::Float, {}, "x" }, sp.extraA);

        if (s == kToms)
            fn (ParamSpec { "toms_spread", "Toms Spread", 0.0f, 12.0f, -1.0f, K::Float, {}, "st" }, sp.extraA);

        if (s == kClap)
        {
            fn (ParamSpec { "clap_bursts", "Clap Bursts", 1.0f, 6.0f, -1.0f, K::Int }, sp.extraA);
            fn (ParamSpec { "clap_spacing", "Clap Spacing", 2.0f, 30.0f, -1.0f, K::Float, {}, "ms" }, sp.extraB);
        }
    }

    const std::vector<std::string> opModes { "Ratio", "Fixed" };

    for (int i = 0; i < kNumOps; ++i)
    {
        auto& op = p.op[(size_t) i];
        const std::string k = "op" + std::to_string (i + 1);
        const std::string n = "Op " + std::to_string (i + 1);

        fn (ParamSpec { k + "_mode", n + " Mode", 0.0f, 1.0f, -1.0f, K::Choice, opModes }, op.mode);
        fn (ParamSpec { k + "_ratio", n + " Ratio", 0.25f, 16.0f, 2.0f }, op.ratio);
        fn (ParamSpec { k + "_hz", n + " Fixed Freq", 20.0f, 16000.0f, 1000.0f, K::Float, {}, "Hz" }, op.fixedHz);
        fn (ParamSpec { k + "_detune", n + " Detune", -100.0f, 100.0f, -1.0f, K::Float, {}, "ct" }, op.detune);
        fn (ParamSpec { k + "_level", n + " Level", 0.0f, 1.0f }, op.level);
        fn (ParamSpec { k + "_attack", n + " Attack", 0.0f, 100.0f, 5.0f, K::Float, {}, "ms" }, op.attack);
        fn (ParamSpec { k + "_hold", n + " Hold", 0.0f, 500.0f, 40.0f, K::Float, {}, "ms" }, op.hold);
        fn (ParamSpec { k + "_decay", n + " Decay", 1.0f, 5000.0f, 250.0f, K::Float, {}, "ms" }, op.decay);
        fn (ParamSpec { k + "_vel", n + " Velocity", 0.0f, 1.0f }, op.velSens);
        fn (ParamSpec { k + "_fb", n + " Feedback", 0.0f, 1.0f }, op.feedback);
    }
}

//==============================================================================
// Factory kits
namespace detail
{
    inline OpParams ratioOp (float ratio, float level, float attack, float hold, float decay, float vel, float fb = 0.0f)
    {
        OpParams o;
        o.mode = 0.0f; o.ratio = ratio; o.level = level; o.attack = attack;
        o.hold = hold; o.decay = decay; o.velSens = vel; o.feedback = fb;
        return o;
    }

    inline OpParams fixedOp (float hz, float level, float attack, float hold, float decay, float vel, float fb = 0.0f)
    {
        OpParams o = ratioOp (1.0f, level, attack, hold, decay, vel, fb);
        o.mode = 1.0f; o.fixedHz = hz;
        return o;
    }

    // Slot settings shared by both factory kits
    inline void setCommonSlots (EngineParams& p)
    {
        auto& kick = p.slot[kKick];
        kick.tune = 48.0f; kick.pitchAmount = 26.0f; kick.pitchDecay = 55.0f;
        kick.level = 0.49f; kick.pan = 0.0f; kick.velSens = 0.5f;
        kick.noiseLevel = 0.12f; kick.noiseMode = 2.0f; kick.noiseFreq = 3000.0f; kick.noiseQ = 0.7f; kick.noiseDecay = 6.0f;
        kick.toneMode = 0.0f;

        auto& snare = p.slot[kSnare];
        snare.tune = 190.0f; snare.pitchAmount = 9.0f; snare.pitchDecay = 30.0f;
        snare.level = 0.34f; snare.pan = 0.0f; snare.velSens = 0.5f;
        snare.noiseLevel = 0.75f; snare.noiseMode = 2.0f; snare.noiseFreq = 4800.0f; snare.noiseQ = 0.55f; snare.noiseDecay = 190.0f;
        snare.toneMode = 0.0f;

        auto& hats = p.slot[kHats];
        hats.tune = 100.0f; hats.pitchAmount = 0.0f; hats.pitchDecay = 50.0f;
        hats.level = 0.36f; hats.pan = 0.15f; hats.velSens = 0.6f;
        hats.noiseLevel = 0.45f; hats.noiseMode = 3.0f; hats.noiseFreq = 9000.0f; hats.noiseQ = 0.7f; hats.noiseDecay = 45.0f;
        hats.toneMode = 3.0f; hats.toneFreq = 6500.0f; hats.toneQ = 1.0f;
        hats.extraA = 7.0f; // open hat decays 7x longer

        auto& toms = p.slot[kToms];
        toms.tune = 98.0f; toms.pitchAmount = 10.0f; toms.pitchDecay = 90.0f;
        toms.level = 0.44f; toms.pan = -0.1f; toms.velSens = 0.5f;
        toms.noiseLevel = 0.06f; toms.noiseMode = 2.0f; toms.noiseFreq = 1200.0f; toms.noiseQ = 0.8f; toms.noiseDecay = 25.0f;
        toms.toneMode = 0.0f;
        toms.extraA = 5.0f; // mid = +5 st, high = +10 st

        auto& perc = p.slot[kPerc];
        perc.tune = 100.0f; perc.pitchAmount = 0.0f;
        perc.level = 0.27f; perc.pan = -0.2f; perc.velSens = 0.5f;
        perc.noiseLevel = 0.0f;
        perc.toneMode = 1.0f; perc.toneFreq = 4500.0f; perc.toneQ = 0.7f;

        auto& cym = p.slot[kCymbal];
        cym.tune = 100.0f; cym.pitchAmount = 0.0f;
        cym.level = 0.32f; cym.pan = 0.25f; cym.velSens = 0.5f;
        cym.noiseLevel = 0.45f; cym.noiseMode = 3.0f; cym.noiseFreq = 6000.0f; cym.noiseQ = 0.7f; cym.noiseDecay = 1800.0f;
        cym.toneMode = 3.0f; cym.toneFreq = 5000.0f; cym.toneQ = 0.7f;

        auto& clap = p.slot[kClap];
        clap.level = 0.56f; clap.pan = 0.0f; clap.velSens = 0.5f;
        clap.noiseLevel = 1.0f; clap.noiseMode = 2.0f; clap.noiseFreq = 1150.0f; clap.noiseQ = 1.6f; clap.noiseDecay = 210.0f;
        clap.extraA = 4.0f;  // bursts
        clap.extraB = 9.0f;  // spacing ms
    }
}

constexpr int kNumKits = 2;

inline const char* kitName (int index)
{
    static const char* names[kNumKits] = { "Kit A - Weighted", "Kit B - Even + Cymbal" };
    return names[index < 0 || index >= kNumKits ? 0 : index];
}

inline EngineParams makeKit (int index)
{
    using namespace detail;

    EngineParams p;
    p.masterDb = 0.0f;
    p.drive = 0.0f;
    p.xmod[0] = { 0.0f, 2.0f, 0.0f }; // off, Op 3
    p.xmod[1] = { 0.0f, 5.0f, 0.0f }; // off, Op 6
    setCommonSlots (p);

    if (index == 1)
    {
        // Algorithm B: 1-2 kick | 3-4 snare | 5-6 hats | 7-8 toms | 9-10 perc | 11-12 cymbal
        p.algorithm = 1.0f;
        p.op[0]  = ratioOp (1.0f,  1.0f,  0.1f, 40.0f, 420.0f, 0.3f);
        p.op[1]  = ratioOp (1.0f,  0.45f, 0.0f,  0.0f,  35.0f, 0.6f);
        p.op[2]  = ratioOp (1.0f,  0.8f,  0.0f,  5.0f, 150.0f, 0.4f);
        p.op[3]  = ratioOp (1.59f, 0.5f,  0.0f,  0.0f,  60.0f, 0.5f, 0.3f);
        p.op[4]  = fixedOp (7350.0f, 0.8f, 0.0f, 0.0f,  50.0f, 0.5f);
        p.op[5]  = fixedOp (5230.0f, 0.9f, 0.0f, 0.0f, 220.0f, 0.5f, 0.9f);
        p.op[6]  = ratioOp (1.0f,  0.95f, 0.0f, 10.0f, 420.0f, 0.3f);
        p.op[7]  = ratioOp (1.59f, 0.3f,  0.0f,  0.0f,  70.0f, 0.5f);
        p.op[8]  = fixedOp (545.0f, 0.8f, 0.0f,  8.0f, 260.0f, 0.4f);
        p.op[9]  = fixedOp (815.0f, 0.42f, 0.0f, 0.0f, 180.0f, 0.5f);
        p.op[10] = fixedOp (4730.0f, 0.7f, 0.0f, 0.0f, 1300.0f, 0.5f);
        p.op[11] = fixedOp (6610.0f, 0.9f, 0.0f, 0.0f, 4000.0f, 0.5f, 0.95f);
        return p;
    }

    // Algorithm A: 1-2 kick | 3-5 snare | 6-8 hats | 9-10 toms | 11-12 perc
    p.algorithm = 0.0f;
    p.op[0]  = ratioOp (1.0f,  1.0f,  0.1f, 40.0f, 420.0f, 0.3f);  // kick body
    p.op[1]  = ratioOp (1.0f,  0.45f, 0.0f,  0.0f,  35.0f, 0.6f);  // kick click
    p.op[2]  = ratioOp (1.0f,  0.75f, 0.0f,  5.0f, 140.0f, 0.4f);  // snare head
    p.op[3]  = ratioOp (1.59f, 0.45f, 0.0f,  0.0f,  95.0f, 0.4f);  // snare 2nd mode
    p.op[4]  = ratioOp (1.47f, 0.4f,  0.0f,  0.0f,  50.0f, 0.5f, 0.2f); // snare grit
    p.op[5]  = fixedOp (7350.0f, 0.8f,  0.0f, 0.0f, 50.0f, 0.5f);   // hat carrier
    p.op[6]  = fixedOp (5230.0f, 0.9f,  0.0f, 0.0f, 220.0f, 0.5f);  // hat mod (decays slower than the carrier so the tail stays noisy)
    p.op[7]  = fixedOp (11030.0f, 0.75f, 0.0f, 0.0f, 220.0f, 0.5f, 0.9f); // hat mod + feedback
    p.op[8]  = ratioOp (1.0f,  0.95f, 0.0f, 10.0f, 420.0f, 0.3f);  // tom body
    p.op[9]  = ratioOp (1.59f, 0.3f,  0.0f,  0.0f,  70.0f, 0.5f);  // tom skin
    p.op[10] = fixedOp (545.0f, 0.8f,  0.0f, 8.0f, 260.0f, 0.4f);   // cowbell
    p.op[11] = fixedOp (815.0f, 0.42f, 0.0f, 0.0f, 180.0f, 0.5f);   // cowbell mod
    return p;
}

} // namespace fm12
