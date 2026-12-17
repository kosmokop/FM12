// FM12 Drums - kit algorithms: how the 12 operators are split across the drums
#pragma once

#include <cstdint>

namespace fm12
{
constexpr int kNumOps = 12;

// Drum slots. Clap is noise-only and never owns operators.
enum Slot : int
{
    kKick = 0,
    kSnare,
    kHats,
    kToms,
    kPerc,
    kCymbal,
    kClap,
    kNumSlots
};

struct KitAlgorithm
{
    const char* name;
    int slotOf[kNumOps];         // which drum each operator belongs to (-1 = unused)
    bool carrier[kNumOps];       // true = operator is heard
    uint16_t modulates[kNumOps]; // bit j set = operator modulates operator j+1.
                                 // A modulator must always have a higher number than
                                 // its targets, and both must belong to the same drum.
    bool cymbalUsesHats;         // no cymbal operators: cymbal notes play the hat
                                 // operators with a long decay (and choke the hats)
};

// Bit for a 1-based operator number
constexpr uint16_t opBit (int opNumber) noexcept { return (uint16_t) (1u << (opNumber - 1)); }

inline const KitAlgorithm kAlgorithms[] =
{
    // A: ops 1-2 kick | 3-5 snare | 6-8 hats | 9-10 toms | 11-12 perc | cymbal shares the hats
    {
        "A: Weighted 2-3-3-2-2",
        { kKick, kKick, kSnare, kSnare, kSnare, kHats, kHats, kHats, kToms, kToms, kPerc, kPerc },
        { true, false, true, true, false, true, false, false, true, false, true, false },
        { 0, opBit (1), 0, 0, (uint16_t) (opBit (3) | opBit (4)), 0, opBit (6), opBit (7), 0, opBit (9), 0, opBit (11) },
        true
    },

    // B: six pairs - ops 1-2 kick | 3-4 snare | 5-6 hats | 7-8 toms | 9-10 perc | 11-12 cymbal
    {
        "B: Even 6 x 2",
        { kKick, kKick, kSnare, kSnare, kHats, kHats, kToms, kToms, kPerc, kPerc, kCymbal, kCymbal },
        { true, false, true, false, true, false, true, false, true, false, true, false },
        { 0, opBit (1), 0, opBit (3), 0, opBit (5), 0, opBit (7), 0, opBit (9), 0, opBit (11) },
        false
    },
};

constexpr int kNumAlgorithms = (int) (sizeof (kAlgorithms) / sizeof (kAlgorithms[0]));

// Returns true when every algorithm follows the routing rules above.
inline bool validateAlgorithms() noexcept
{
    for (const auto& alg : kAlgorithms)
    {
        for (int i = 0; i < kNumOps; ++i)
        {
            const uint16_t mask = alg.modulates[i];
            for (int j = 0; j < kNumOps; ++j)
            {
                if ((mask & (1u << j)) == 0)
                    continue;

                if (j >= i || alg.slotOf[j] != alg.slotOf[i] || alg.slotOf[i] < 0)
                    return false;
            }
        }
    }

    return true;
}

} // namespace fm12
