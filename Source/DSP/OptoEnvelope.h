#pragma once

#include <algorithm>
#include <cmath>

namespace opto
{
// First-pass program-dependent optical memory model.
// This is an original, tunable approximation, not a component-level T4 model.
class OptoEnvelope
{
public:
    void prepare (double newSampleRate) noexcept
    {
        sampleRate = std::max (1.0, newSampleRate);
        reset();
    }

    void reset() noexcept { envelope = 0.0f; }

    float process (float inputLevel, float attackMs, float fastReleaseMs, float slowReleaseMs) noexcept
    {
        const auto level = std::max (0.0f, inputLevel);
        const auto rising = level > envelope;
        const auto releaseMs = fastReleaseMs + (slowReleaseMs - fastReleaseMs)
            * std::clamp (envelope, 0.0f, 1.0f);
        const auto timeMs = rising ? attackMs : releaseMs;
        const auto safeTime = std::max (0.1f, timeMs);
        const auto coefficient = std::exp (-1.0f / (0.001f * safeTime * static_cast<float> (sampleRate)));
        envelope = level + coefficient * (envelope - level);
        return envelope;
    }

private:
    double sampleRate = 44100.0;
    float envelope = 0.0f;
};
} // namespace opto
