#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <cmath>
#include <algorithm>
#include <cstdint>

namespace opto
{
class RecordingAnalysis
{
public:
    struct Snapshot
    {
        bool active = false;
        bool hasData = false;
        float durationSeconds = 0.0f;
        float peakDb = -100.0f;
        float rmsDb = -100.0f;
        float crestDb = 0.0f;
        float stereoCorrelation = 1.0f;
    };

    void start() noexcept
    {
        publishedHasData.store (false, std::memory_order_release);
        publishedPeakDb.store (-100.0f, std::memory_order_relaxed);
        publishedRmsDb.store (-100.0f, std::memory_order_relaxed);
        publishedCrestDb.store (0.0f, std::memory_order_relaxed);
        publishedCorrelation.store (1.0f, std::memory_order_relaxed);
        publishedDuration.store (0.0f, std::memory_order_relaxed);
        resetRequested.store (true, std::memory_order_release);
        active.store (true, std::memory_order_release);
    }

    void stop() noexcept { active.store (false, std::memory_order_release); }
    bool isActive() const noexcept { return active.load (std::memory_order_acquire); }

    void process (const juce::AudioBuffer<float>& buffer, int channels, int samples, double sampleRate) noexcept
    {
        if (! active.load (std::memory_order_acquire) || channels < 1 || samples < 1 || sampleRate <= 0.0)
            return;

        if (resetRequested.exchange (false, std::memory_order_acq_rel))
        {
            peak = 0.0;
            squareSum = 0.0;
            leftSquareSum = rightSquareSum = crossSum = 0.0;
            sampleCount = 0;
            elapsed = 0.0;
        }

        const auto* left = buffer.getReadPointer (0);
        const auto* right = channels > 1 ? buffer.getReadPointer (1) : nullptr;
        for (int i = 0; i < samples; ++i)
        {
            const auto l = static_cast<double> (left[i]);
            const auto r = right != nullptr ? static_cast<double> (right[i]) : l;
            peak = std::max (peak, std::max (std::abs (l), std::abs (r)));
            squareSum += l * l + (right != nullptr ? r * r : 0.0);
            leftSquareSum += l * l;
            rightSquareSum += r * r;
            crossSum += l * r;
        }

        sampleCount += static_cast<std::uint64_t> (samples) * static_cast<std::uint64_t> (channels);
        elapsed += static_cast<double> (samples) / sampleRate;

        const auto rms = sampleCount > 0 ? std::sqrt (squareSum / static_cast<double> (sampleCount)) : 0.0;
        const auto leftEnergy = leftSquareSum;
        const auto rightEnergy = rightSquareSum;
        const auto correlationDenominator = std::sqrt (leftEnergy * rightEnergy);
        const auto correlation = correlationDenominator > 1.0e-20
            ? juce::jlimit (-1.0, 1.0, crossSum / correlationDenominator) : 1.0;
        const auto db = [] (double value) { return value > 1.0e-8 ? 20.0 * std::log10 (value) : -160.0; };

        publishedPeakDb.store (static_cast<float> (db (peak)), std::memory_order_relaxed);
        publishedRmsDb.store (static_cast<float> (db (rms)), std::memory_order_relaxed);
        publishedCrestDb.store (static_cast<float> (db (peak) - db (rms)), std::memory_order_relaxed);
        publishedCorrelation.store (static_cast<float> (correlation), std::memory_order_relaxed);
        publishedDuration.store (static_cast<float> (elapsed), std::memory_order_relaxed);
        publishedHasData.store (true, std::memory_order_release);
    }

    Snapshot getSnapshot() const noexcept
    {
        Snapshot s;
        s.active = isActive();
        s.hasData = publishedHasData.load (std::memory_order_acquire);
        s.durationSeconds = publishedDuration.load (std::memory_order_relaxed);
        s.peakDb = publishedPeakDb.load (std::memory_order_relaxed);
        s.rmsDb = publishedRmsDb.load (std::memory_order_relaxed);
        s.crestDb = publishedCrestDb.load (std::memory_order_relaxed);
        s.stereoCorrelation = publishedCorrelation.load (std::memory_order_relaxed);
        return s;
    }

private:
    std::atomic<bool> active { false }, resetRequested { false }, publishedHasData { false };
    std::atomic<float> publishedPeakDb { -100.0f }, publishedRmsDb { -100.0f };
    std::atomic<float> publishedCrestDb { 0.0f }, publishedCorrelation { 1.0f }, publishedDuration { 0.0f };
    double peak = 0.0, squareSum = 0.0, leftSquareSum = 0.0, rightSquareSum = 0.0, crossSum = 0.0;
    double elapsed = 0.0;
    std::uint64_t sampleCount = 0;
};
}
