// FM12 Drums - 12-operator FM drum engine
#include "FMDrumEngine.h"

#include <cassert>

namespace fm12
{
namespace
{
    constexpr float kMaxModIndex = 10.0f;   // radians of phase deviation at level 1.0
    constexpr float kMaxFeedback = 1.6f * kPi; // radians at feedback 1.0 (top ~20 % of the range turns noisy)
    constexpr float kMaxCrossMod = 8.0f;    // radians at cross-mod amount 1.0
    constexpr float kMaxDecayMs = 20000.0f; // longest envelope after decay scaling

    // Narrow-band noise is much quieter than full-band noise at the same
    // setting. Scale it by the square root of the lost bandwidth so the noise
    // level knob means roughly the same loudness in every filter mode.
    float noiseMakeup (int mode, float cutoffHz, float q) noexcept
    {
        constexpr float audible = 20000.0f;
        float bandwidth = audible;

        switch (mode)
        {
            case StateVariableFilter::LowPass:  bandwidth = std::min (cutoffHz, audible); break;
            case StateVariableFilter::BandPass: bandwidth = cutoffHz / std::max (q, 0.1f); break;
            case StateVariableFilter::HighPass: bandwidth = std::max (audible - cutoffHz, 2000.0f); break;
            default: break;
        }

        return std::clamp (std::sqrt (audible / std::max (bandwidth, 1.0f)), 1.0f, 8.0f);
    }
}

FMDrumEngine::FMDrumEngine()
{
    assert (validateAlgorithms());
    params = makeKit (0);
    prepare (sampleRate);
}

void FMDrumEngine::prepare (double newSampleRate)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
    osRate = sampleRate * kOversampling;

    for (auto* d : { &decim1L, &decim1R, &decim2L, &decim2R })
        d->prepare (63, 8.0);

    dcL.setup (sampleRate, 5.0);
    dcR.setup (sampleRate, 5.0);
    declickCoef = (float) std::exp (-1.0 / (0.0015 * osRate)); // 1.5 ms

    reset();
}

void FMDrumEngine::reset()
{
    for (auto& v : ops)
    {
        v.env.kill();
        v.active = false;
        v.phase = 0.0;
        v.prev1 = v.prev2 = 0.0f;
    }

    for (auto& s : slots)
    {
        s.pitch.reset();
        s.noiseEnv.kill();
        s.tone.reset();
        s.noiseFilter.reset();
        s.declick = s.lastOut = 0.0f;
        s.pitchMult = 1.0f;
    }

    opOut.fill (0.0f);
    opMeter.fill (0.0f);

    for (auto* d : { &decim1L, &decim1R, &decim2L, &decim2R })
        d->reset();

    dcL.reset();
    dcR.reset();
}

void FMDrumEngine::setParams (const EngineParams& p)
{
    params = p;

    const int alg = std::clamp ((int) std::lround (p.algorithm), 0, kNumAlgorithms - 1);
    if (alg != algorithmIndex)
    {
        algorithmIndex = alg;

        // Operators change owners, so stop everything that's ringing
        for (auto& v : ops)
        {
            v.env.kill();
            v.active = false;
        }

        for (auto& s : slots)
            s.noiseEnv.kill();
    }

    masterGain = std::pow (10.0f, p.masterDb / 20.0f);
    driveAmount = std::clamp (p.drive, 0.0f, 1.0f);

    for (size_t x = 0; x < xmods.size(); ++x)
    {
        const int src = (int) std::lround (p.xmod[x].source); // 0 = off, else op number
        const int dst = (int) std::lround (p.xmod[x].dest);   // op index
        auto& xm = xmods[x];
        xm.src = std::clamp (src - 1, 0, kNumOps - 1);
        xm.dst = std::clamp (dst, 0, kNumOps - 1);
        xm.active = src > 0 && p.xmod[x].amount > 0.0f && xm.src != xm.dst;
        xm.radians = std::clamp (p.xmod[x].amount, 0.0f, 1.0f) * kMaxCrossMod;
    }
}

bool FMDrumEngine::mapNote (int midiNote, int& slot, int& variant) noexcept
{
    variant = 0;

    switch (midiNote)
    {
        case 35: case 36:                   slot = kKick;   return true; // bass drums
        case 38: case 40:                   slot = kSnare;  return true; // snares
        case 37: case 56:                   slot = kPerc;   return true; // side stick, cowbell
        case 39:                            slot = kClap;   return true; // hand clap
        case 42: case 44:                   slot = kHats;   return true; // closed, pedal hat
        case 46:          variant = 1;      slot = kHats;   return true; // open hat
        case 41: case 43:                   slot = kToms;   return true; // low toms
        case 45: case 47: variant = 1;      slot = kToms;   return true; // mid toms
        case 48: case 50: variant = 2;      slot = kToms;   return true; // high toms
        case 49: case 51: case 52:
        case 55: case 57: case 59:          slot = kCymbal; return true; // crash, ride, china, splash
        default:                                            return false;
    }
}

bool FMDrumEngine::noteOn (int midiNote, float velocity01)
{
    int slot = 0, variant = 0;
    if (! mapNote (midiNote, slot, variant))
        return false;

    trigger (slot, variant, velocity01);
    return true;
}

void FMDrumEngine::trigger (int slot, int variant, float velocity01)
{
    const KitAlgorithm& alg = kAlgorithms[algorithmIndex];

    if (slot == kCymbal && alg.cymbalUsesHats)
    {
        slot = kHats;
        variant = 2;
    }

    if (slot < 0 || slot >= kNumSlots)
        return;

    const SlotParams& sp = params.slot[(size_t) slot];
    SlotVoice& sv = slots[(size_t) slot];
    const float vel = std::clamp (velocity01, 0.0f, 1.0f);

    // Per-note variations
    float decayScale = 1.0f, pitchOffset = 0.0f;

    if (slot == kHats && variant >= 1)
        decayScale = std::max (1.0f, sp.extraA) * (variant == 2 ? 2.5f : 1.0f);

    if (slot == kToms)
        pitchOffset = (float) variant * sp.extraA;

    const double variantMult = std::exp2 ((double) pitchOffset / 12.0);

    // Retriggering a drum that's still ringing: carry the last output sample
    // into a short fade so the restart doesn't click.
    sv.declick += sv.lastOut;

    sv.pitch.trigger (sp.pitchAmount, sp.pitchDecay, osRate);
    sv.tone.setup ((int) std::lround (sp.toneMode), sp.toneFreq, sp.toneQ, osRate);
    sv.gain = sp.level * (1.0f - sp.velSens + sp.velSens * vel);

    const float pan = std::clamp (sp.pan, -1.0f, 1.0f);
    sv.panL = std::min (1.0f, 1.0f - pan);
    sv.panR = std::min (1.0f, 1.0f + pan);

    if (sp.noiseLevel > 0.0f)
    {
        const bool isClap = (slot == kClap);
        const int noiseMode = (int) std::lround (sp.noiseMode);
        sv.noiseFilter.setup (noiseMode, sp.noiseFreq, sp.noiseQ, osRate);
        sv.noiseEnv.trigger (isClap ? (int) std::lround (sp.extraA) : 1,
                             isClap ? sp.extraB : 10.0f,
                             std::min (kMaxDecayMs, sp.noiseDecay * decayScale),
                             osRate);
        sv.noiseGain = sp.noiseLevel * noiseMakeup (noiseMode, sp.noiseFreq, sp.noiseQ);
    }
    else
    {
        sv.noiseEnv.kill();
    }

    for (int i = 0; i < kNumOps; ++i)
    {
        if (alg.slotOf[i] != slot)
            continue;

        const OpParams& op = params.op[(size_t) i];
        OpVoice& v = ops[(size_t) i];

        const float opVel = 1.0f - op.velSens + op.velSens * vel;
        const double detune = std::exp2 ((double) op.detune / 1200.0);
        v.fixed = op.mode >= 0.5f;

        const double hz = v.fixed ? (double) op.fixedHz * detune
                                  : (double) sp.tune * variantMult * (double) op.ratio * detune;

        v.baseInc = hz / osRate;
        v.phase = 0.0;
        v.prev1 = v.prev2 = 0.0f;
        v.carrierGain = op.level * opVel;
        v.modIndex = kMaxModIndex * op.level * op.level * opVel;
        v.feedback = std::clamp (op.feedback, 0.0f, 1.0f) * kMaxFeedback;
        v.env.trigger (op.attack, op.hold, std::min (kMaxDecayMs, op.decay * decayScale), osRate);
        v.active = op.level > 0.0f;

        if (v.active)
            opMeter[(size_t) i] = std::max (opMeter[(size_t) i], v.carrierGain);
        else
            v.env.kill();
    }
}

void FMDrumEngine::renderOversampled (float& outL, float& outR) noexcept
{
    const KitAlgorithm& alg = kAlgorithms[algorithmIndex];
    const SineTable& sine = SineTable::instance();

    float modIn[kNumOps] = {};
    float slotFm[kNumSlots] = {};
    bool slotBusy[kNumSlots] = {};

    // Cross-mod between drums uses last sample's output (one sample late),
    // so it works in any direction.
    for (const auto& xm : xmods)
        if (xm.active)
            modIn[xm.dst] += opOut[(size_t) xm.src] * xm.radians;

    for (auto& s : slots)
        s.pitchMult = s.pitch.nextMultiplier();

    // Highest operator first: modulators always outrank their targets
    for (int i = kNumOps - 1; i >= 0; --i)
    {
        OpVoice& v = ops[(size_t) i];

        if (! v.active)
        {
            opOut[(size_t) i] = 0.0f;
            continue;
        }

        const int s = alg.slotOf[i];
        const float fb = v.feedback > 0.0f ? 0.5f * (v.prev1 + v.prev2) * v.feedback : 0.0f;
        const float sn = sine (v.phase + (double) ((modIn[i] + fb) * kInvTwoPi));

        v.phase += v.fixed ? v.baseInc : v.baseInc * (double) slots[(size_t) s].pitchMult;
        if (v.phase >= 1.0)
            v.phase -= std::floor (v.phase);

        const float e = v.env.next();
        if (! v.env.isActive())
            v.active = false;

        const float out = sn * e;
        v.prev2 = v.prev1;
        v.prev1 = out;
        opOut[(size_t) i] = out;
        slotBusy[s] = true;

        if (alg.carrier[i])
            slotFm[s] += out * v.carrierGain;

        if (const uint16_t mask = alg.modulates[i])
        {
            const float m = out * v.modIndex;
            for (int j = 0; j < i; ++j)
                if ((mask & (1u << j)) != 0)
                    modIn[j] += m;
        }
    }

    float left = 0.0f, right = 0.0f;

    for (int s = 0; s < kNumSlots; ++s)
    {
        SlotVoice& sv = slots[(size_t) s];
        const bool noiseBusy = sv.noiseEnv.isActive();

        if (! slotBusy[s] && ! noiseBusy && std::abs (sv.declick) < 1.0e-7f)
        {
            sv.declick = 0.0f;
            sv.lastOut = 0.0f;
            continue;
        }

        float x = sv.tone.process (slotFm[s]);

        if (noiseBusy)
            x += sv.noiseFilter.process (noise.next()) * sv.noiseEnv.next() * sv.noiseGain;

        x = x * sv.gain + sv.declick;
        sv.declick *= declickCoef;
        sv.lastOut = x;

        left += x * sv.panL;
        right += x * sv.panR;
    }

    outL = left;
    outR = right;
}

void FMDrumEngine::process (float* left, float* right, int numSamples) noexcept
{
    const float driveGain = 1.0f + 4.0f * driveAmount;
    const float driveNorm = driveAmount > 0.0f ? 1.0f / std::tanh (driveGain) : 1.0f;

    for (int n = 0; n < numSamples; ++n)
    {
        float l4[kOversampling], r4[kOversampling];

        for (int k = 0; k < kOversampling; ++k)
            renderOversampled (l4[k], r4[k]);

        const float l2a = decim1L.process (l4[0], l4[1]);
        const float l2b = decim1L.process (l4[2], l4[3]);
        const float r2a = decim1R.process (r4[0], r4[1]);
        const float r2b = decim1R.process (r4[2], r4[3]);

        float l = dcL.process (decim2L.process (l2a, l2b));
        float r = dcR.process (decim2R.process (r2a, r2b));

        if (driveAmount > 0.0f)
        {
            l = std::tanh (driveGain * l) * driveNorm;
            r = std::tanh (driveGain * r) * driveNorm;
        }

        left[n] = l * masterGain;
        right[n] = r * masterGain;
    }

    for (size_t i = 0; i < ops.size(); ++i)
        if (ops[i].active)
            opMeter[i] = std::max (opMeter[i], ops[i].env.current() * ops[i].carrierGain);
}

float FMDrumEngine::takeOpMeter (int op) noexcept
{
    if (op < 0 || op >= kNumOps)
        return 0.0f;

    const float level = opMeter[(size_t) op];
    opMeter[(size_t) op] = 0.0f;
    return level;
}

int FMDrumEngine::getLatencySamples() const noexcept
{
    // Stage 1 runs at 4x, stage 2 at 2x the host rate
    const double samples = (double) decim1L.latency() / 4.0 + (double) decim2L.latency() / 2.0;
    return (int) std::lround (samples);
}

} // namespace fm12
