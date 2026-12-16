#pragma once

#include <algorithm>
#include <cmath>

namespace opto
{
// A lightweight, original optical-memory approximation.
// It models a fast photo-response plus a slower history-dependent cell memory;
// it is not a component-level or circuit-accurate T4 model.
class OptoEnvelope
{
public:
    enum class Mode { compress, limit };

    void prepare (double newSampleRate) noexcept
    {
        sampleRate = std::max (1.0, newSampleRate);
        reset();
    }

    void reset() noexcept
    {
        fastEnvelope = 0.0f;
        opticalMemory = 0.0f;
        gainReductionDb = 0.0f;
    }

    // Returns positive gain reduction in dB. inputLevel is linear amplitude.
    float process (float inputLevel, float thresholdDb, float ratio, float kneeDb,
                   Mode mode = Mode::compress) noexcept
    {
        constexpr float minDb = -120.0f;
        const auto level = std::max (0.0f, inputLevel);
        const auto inputDb = level > 1.0e-6f ? 20.0f * std::log10 (level) : minDb;

        // The slow state represents accumulated illumination in the optical cell.
        // Its charge increases with sustained level and decays independently.
        const auto memoryTarget = std::clamp ((inputDb - (thresholdDb - 18.0f)) / 30.0f, 0.0f, 1.0f);
        const auto memoryTimeMs = memoryTarget > opticalMemory ? 180.0f : 2200.0f;
        smoothTowards (opticalMemory, memoryTarget, memoryTimeMs);

        // Memory lengthens the release after sustained illumination (program dependence).
        const auto releaseMs = 70.0f + 930.0f * std::clamp (opticalMemory, 0.0f, 1.0f);
        const auto attackMs = 10.0f;
        const auto detectorTarget = level;
        smoothTowards (fastEnvelope, detectorTarget, detectorTarget > fastEnvelope ? attackMs : releaseMs);

        const auto detectorDb = fastEnvelope > 1.0e-6f ? 20.0f * std::log10 (fastEnvelope) : minDb;
        const auto effectiveThreshold = thresholdDb - 2.0f * opticalMemory;
        const auto overDb = detectorDb - effectiveThreshold;
        const auto safeRatio = std::max (1.0f, ratio);
        const auto knee = std::max (0.0f, kneeDb);

        float targetReduction = 0.0f;
        if (mode == Mode::limit)
        {
            // Limiting uses a steeper transfer curve and a firmer soft-knee ceiling.
            targetReduction = softKneeReduction (overDb, knee * 0.5f, 1.0f - 1.0f / 20.0f);
        }
        else
        {
            targetReduction = softKneeReduction (overDb, knee, 1.0f - 1.0f / safeRatio);
        }

        // Smooth the control voltage separately to avoid zippering in the gain cell.
        const auto grTimeMs = targetReduction > gainReductionDb ? 5.0f : releaseMs;
        smoothTowards (gainReductionDb, targetReduction, grTimeMs);
        return std::max (0.0f, gainReductionDb);
    }

    float getGainReductionDb() const noexcept { return std::max (0.0f, gainReductionDb); }
    float getOpticalMemory() const noexcept { return opticalMemory; }

private:
    void smoothTowards (float& state, float target, float timeMs) noexcept
    {
        const auto safeTime = std::max (0.1f, timeMs);
        const auto coefficient = std::exp (-1.0f / (0.001f * safeTime * static_cast<float> (sampleRate)));
        state = target + coefficient * (state - target);
    }

    static float softKneeReduction (float overDb, float kneeDb, float slope) noexcept
    {
        if (kneeDb > 0.0f)
        {
            const auto halfKnee = 0.5f * kneeDb;
            if (overDb <= -halfKnee)
                return 0.0f;
            if (overDb < halfKnee)
            {
                const auto x = overDb + halfKnee;
                return slope * x * x / (2.0f * kneeDb);
            }
        }
        return slope * std::max (0.0f, overDb);
    }

    double sampleRate = 44100.0;
    float fastEnvelope = 0.0f;
    float opticalMemory = 0.0f;
    float gainReductionDb = 0.0f;
};
} // namespace opto
