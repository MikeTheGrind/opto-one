#pragma once

#include "OptoEnvelope.h"

namespace opto
{
struct StereoGainReduction
{
    float leftDb = 0.0f;
    float rightDb = 0.0f;
    float linkedDb = 0.0f;
};

// Maintains independent detectors and one common stereo detector.
// At 100% link both channels receive exactly the same gain reduction.
class StereoOptoEngine
{
public:
    void prepare (double sampleRate) noexcept
    {
        left.prepare (sampleRate);
        right.prepare (sampleRate);
        linked.prepare (sampleRate);
    }

    void reset() noexcept
    {
        left.reset();
        right.reset();
        linked.reset();
    }

    StereoGainReduction process (float leftInput, float rightInput, float linkAmount,
                                 float thresholdDb, float ratio, float kneeDb,
                                 OptoEnvelope::Mode mode) noexcept
    {
        const auto link = std::clamp (linkAmount, 0.0f, 1.0f);
        const auto leftGr = left.process (std::abs (leftInput), thresholdDb, ratio, kneeDb, mode);
        const auto rightGr = right.process (std::abs (rightInput), thresholdDb, ratio, kneeDb, mode);
        const auto linkedLevel = std::max (std::abs (leftInput), std::abs (rightInput));
        const auto linkedGr = linked.process (linkedLevel, thresholdDb, ratio, kneeDb, mode);

        return { leftGr + link * (linkedGr - leftGr),
                 rightGr + link * (linkedGr - rightGr),
                 linkedGr };
    }

private:
    OptoEnvelope left, right, linked;
};
} // namespace opto
