#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace opto
{
// Calibratable, TUBE-inspired output stage. A compact nonlinear model rather
// than a circuit-level triode simulation. All state is per instance/channel.
class TubeOutputStage
{
public:
    struct Settings
    {
        float drive = 1.0f;          // 1..8
        float asymmetry = 0.12f;    // 0..0.5
        float secondHarmonic = 0.08f; // 0..0.5
        float thirdHarmonic = 0.025f; // 0..0.25
        float noiseDb = -120.0f;     // -120..-60 dBFS
        bool noiseEnabled = false;
    };

    void prepare (double newSampleRate, std::uint32_t seed = 0x9e3779b9u) noexcept
    {
        sampleRate = std::max (1.0, newSampleRate);
        randomState = seed != 0 ? seed : 1u;
        dcState = 0.0f;
        noiseState = 0.0f;
    }

    void reset() noexcept { dcState = 0.0f; noiseState = 0.0f; }

    float process (float input, const Settings& settings) noexcept
    {
        const auto drive = std::clamp (settings.drive, 1.0f, 8.0f);
        const auto x = input * drive;
        const auto x2 = x * x;
        const auto x3 = x2 * x;
        const auto asym = std::clamp (settings.asymmetry, 0.0f, 0.5f);
        const auto h2 = std::clamp (settings.secondHarmonic, 0.0f, 0.5f);
        const auto h3 = std::clamp (settings.thirdHarmonic, 0.0f, 0.25f);

        // Even-order curvature models push-pull imbalance; odd-order curvature
        // controls symmetric saturation. A soft limiter bounds extreme peaks.
        const auto shaped = x + asym * x2 + h2 * x2 + h3 * x3;
        const auto normaliser = 1.0f + 0.12f * drive * drive * (asym + h2 + h3);
        auto output = std::tanh (shaped) / std::max (1.0f, normaliser);

        if (settings.noiseEnabled && settings.noiseDb > -119.9f)
        {
            const auto white = nextNoise();
            // A one-pole low-pass gives the noise a gently bandwidth-limited,
            // analogue-like spectrum without allocations or shared state.
            const auto coefficient = std::exp (-2.0f * 3.14159265358979323846f * 12000.0f
                                                / static_cast<float> (sampleRate));
            noiseState = coefficient * noiseState + (1.0f - coefficient) * white;
            output += noiseState * std::pow (10.0f, settings.noiseDb / 20.0f);
        }
        return std::isfinite (output) ? output : 0.0f;
    }

private:
    float nextNoise() noexcept
    {
        randomState ^= randomState << 13;
        randomState ^= randomState >> 17;
        randomState ^= randomState << 5;
        return static_cast<float> (static_cast<std::int32_t> (randomState))
             / 2147483648.0f;
    }

    double sampleRate = 44100.0;
    std::uint32_t randomState = 0x9e3779b9u;
    float dcState = 0.0f;
    float noiseState = 0.0f;
};
} // namespace opto
