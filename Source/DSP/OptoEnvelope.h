#pragma once

#include <algorithm>
#include <cmath>

namespace opto
{
// Original T4-inspired optical model. This is a perceptual/DSP approximation,
// not a component-level or circuit-accurate emulation of a hardware T4 cell.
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
        photoFast = 0.0f;
        photoSlow = 0.0f;
        illuminationMemory = 0.0f;
        resistanceState = 1.0f;
        gainReductionDb = 0.0f;
    }

    // inputLevel is linear amplitude; result is positive gain reduction in dB.
    float process (float inputLevel, float thresholdDb, float ratio, float kneeDb,
                   Mode mode = Mode::compress) noexcept
    {
        constexpr float floorDb = -120.0f;
        const auto level = std::max (0.0f, inputLevel);
        const auto inputDb = level > 1.0e-6f ? 20.0f * std::log10 (level) : floorDb;

        // Fast photo-response plus a slower cell-memory branch.
        const auto lightTarget = std::clamp ((inputDb - (thresholdDb - 24.0f)) / 36.0f, 0.0f, 1.0f);
        smoothTowards (illuminationMemory, lightTarget, lightTarget > illuminationMemory ? 140.0f : 2600.0f);
        smoothTowards (photoFast, level, level > photoFast ? 8.0f : 90.0f + 360.0f * illuminationMemory);
        smoothTowards (photoSlow, level, level > photoSlow ? 55.0f : 450.0f + 1900.0f * illuminationMemory);

        // The slow branch creates program-dependent release and optical hysteresis.
        const auto opticalLevel = 0.72f * photoFast + 0.28f * photoSlow;
        const auto detectorDb = opticalLevel > 1.0e-6f ? 20.0f * std::log10 (opticalLevel) : floorDb;
        const auto memoryShiftDb = 1.5f * illuminationMemory;
        const auto effectiveThreshold = thresholdDb - memoryShiftDb;
        const auto overDb = detectorDb - effectiveThreshold;

        const auto safeRatio = std::max (1.0f, ratio);
        const auto knee = std::max (0.0f, kneeDb);
        const auto slope = mode == Mode::limit ? 0.975f : 1.0f - 1.0f / safeRatio;
        const auto effectiveKnee = mode == Mode::limit ? knee * 0.35f : knee;
        const auto targetReduction = softKneeReduction (overDb, effectiveKnee, slope);

        // Convert demanded attenuation into a nonlinear optical-cell resistance state.
        // This saturating map avoids a hard linear VCA-like control response.
        const auto targetResistance = std::exp (-0.115f * targetReduction
                                                * (1.0f + 0.22f * illuminationMemory));
        const auto resistanceTimeMs = targetResistance < resistanceState
            ? 6.0f + 10.0f * (1.0f - illuminationMemory)
            : 85.0f + 900.0f * illuminationMemory;
        smoothTowards (resistanceState, targetResistance, resistanceTimeMs);
        gainReductionDb = std::max (0.0f, -std::log (std::max (1.0e-6f, resistanceState)) / 0.115f);
        return gainReductionDb;
    }

    float getGainReductionDb() const noexcept { return gainReductionDb; }
    float getOpticalMemory() const noexcept { return illuminationMemory; }
    float getCellResistance() const noexcept { return resistanceState; }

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
    float photoFast = 0.0f;
    float photoSlow = 0.0f;
    float illuminationMemory = 0.0f;
    float resistanceState = 1.0f;
    float gainReductionDb = 0.0f;
};
} // namespace opto
