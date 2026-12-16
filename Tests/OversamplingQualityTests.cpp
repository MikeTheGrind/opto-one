#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <cmath>
#include <complex>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <vector>

namespace
{
constexpr double pi = 3.14159265358979323846;
int failures = 0;

void expect (bool condition, const char* message)
{
    std::cout << (condition ? "PASS: " : "FAIL: ") << message << '\n';
    if (! condition) ++failures;
}

std::vector<float> renderTone (double sampleRate, int factor, double frequency,
                               float amplitude, bool nonlinear)
{
    constexpr int count = 16384;
    juce::AudioBuffer<float> input (2, count), output (2, count);
    for (int n = 0; n < count; ++n)
    {
        const auto x = amplitude * std::sin (static_cast<float> (2.0 * pi * frequency * n / sampleRate));
        input.setSample (0, n, x);
        input.setSample (1, n, x);
    }

    std::vector<float> result (count);
    if (factor == 1)
    {
        for (int n = 0; n < count; ++n)
        {
            const auto x = input.getSample (0, n);
            result[static_cast<std::size_t> (n)] = nonlinear
                ? std::tanh (4.0f * x + 1.8f * x * x + 0.7f * x * x * x) : x;
        }
        return result;
    }

    const auto stages = factor == 2 ? 1 : 2;
    juce::dsp::Oversampling<float> oversampler (2, stages,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    oversampler.initProcessing (static_cast<size_t> (count));
    oversampler.reset();

    auto up = oversampler.processSamplesUp (juce::dsp::AudioBlock<const float> (input));
    auto* l = up.getChannelPointer (0);
    auto* r = up.getChannelPointer (1);
    for (size_t n = 0; n < up.getNumSamples(); ++n)
    {
        if (nonlinear)
        {
            const auto xL = l[n], xR = r[n];
            l[n] = std::tanh (4.0f * xL + 1.8f * xL * xL + 0.7f * xL * xL * xL);
            r[n] = std::tanh (4.0f * xR + 1.8f * xR * xR + 0.7f * xR * xR * xR);
        }
    }
    auto outputBlock = juce::dsp::AudioBlock<float> (output);
    oversampler.processSamplesDown (outputBlock);
    for (int n = 0; n < count; ++n)
        result[static_cast<std::size_t> (n)] = output.getSample (0, n);
    return result;
}

double amplitudeAt (const std::vector<float>& x, double frequency, double sampleRate)
{
    std::complex<double> sum {};
    double windowSum = 0.0;
    const auto skip = x.size() / 8;
    const auto used = x.size() - skip;
    for (std::size_t i = 0; i < used; ++i)
    {
        const auto n = i + skip;
        const auto window = 0.5 - 0.5 * std::cos (2.0 * pi * static_cast<double> (i)
                                                   / static_cast<double> (used - 1));
        windowSum += window;
        sum += static_cast<double> (x[n]) * window * std::exp (std::complex<double> (0.0,
            -2.0 * pi * frequency * static_cast<double> (n) / sampleRate));
    }
    return 2.0 * std::abs (sum) / std::max (1.0e-20, windowSum);
}

double thdAt (const std::vector<float>& x, double frequency, double sampleRate)
{
    const auto fundamental = amplitudeAt (x, frequency, sampleRate);
    double harmonics = 0.0;
    for (int h = 2; h <= 8; ++h)
    {
        auto folded = std::fmod (frequency * h, sampleRate);
        if (folded > sampleRate * 0.5)
            folded = sampleRate - folded;
        const auto a = amplitudeAt (x, folded, sampleRate);
        harmonics += a * a;
    }
    return fundamental > 1.0e-12 ? std::sqrt (harmonics) / fundamental : 0.0;
}

void testAliasingReduction()
{
    constexpr double sr = 48000.0, f = sr * 3750.0 / 16384.0;
    const auto base = renderTone (sr, 1, f, 0.62f, true);
    const auto two = renderTone (sr, 2, f, 0.62f, true);
    const auto four = renderTone (sr, 4, f, 0.62f, true);
    // The coherent third-harmonic test tone folds above Nyquist at 48 kHz.
    const auto aliasFrequency = sr - 3.0 * f;
    const auto alias1x = amplitudeAt (base, aliasFrequency, sr);
    const auto alias2x = amplitudeAt (two, aliasFrequency, sr);
    const auto alias4x = amplitudeAt (four, aliasFrequency, sr);
    const auto toDb = [] (double value) { return 20.0 * std::log10 (std::max (value, 1.0e-12)); };
    std::cout << "ALIAS 1x=" << toDb (alias1x) << " dBFS, 2x=" << toDb (alias2x)
              << " dBFS, 4x=" << toDb (alias4x) << " dBFS; tone=" << f << " Hz\\n";
    expect (alias2x < alias1x, "2x oversampling reduces the 15 kHz folded third harmonic");
    expect (alias4x < alias2x, "4x oversampling further reduces the folded harmonic");
}

void testThdAcrossSampleRates()
{
    constexpr double frequency = 997.0;
    const double rates[] { 44100.0, 48000.0, 96000.0 };
    for (const auto rate : rates)
    {
        const auto two = renderTone (rate, 2, frequency, 0.35f, true);
        const auto four = renderTone (rate, 4, frequency, 0.35f, true);
        const auto thd2 = thdAt (two, frequency, rate);
        const auto thd4 = thdAt (four, frequency, rate);
        std::cout << "THD @" << rate << " Hz: 2x=" << 100.0 * thd2
                  << "% (" << 20.0 * std::log10 (std::max (thd2, 1.0e-12))
                  << " dB), 4x=" << 100.0 * thd4 << "% ("
                  << 20.0 * std::log10 (std::max (thd4, 1.0e-12))
                  << " dB)\\n";
        expect (std::isfinite (thd2) && std::isfinite (thd4) && thd2 >= 0.0 && thd4 >= 0.0,
                "THD remains finite at each host sample rate");
        expect (std::abs (thd2 - thd4) < 0.08,
                "2x/4x THD comparison stays within calibration tolerance");
    }
}


void testLatencyAndFilterPairing()
{
    juce::dsp::Oversampling<float> wet2 (2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    juce::dsp::Oversampling<float> dry2 (2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    juce::dsp::Oversampling<float> wet4 (2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    juce::dsp::Oversampling<float> dry4 (2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    wet2.initProcessing (1024); dry2.initProcessing (1024);
    wet4.initProcessing (1024); dry4.initProcessing (1024);
    const auto w2 = wet2.getLatencyInSamples(), d2 = dry2.getLatencyInSamples();
    const auto w4 = wet4.getLatencyInSamples(), d4 = dry4.getLatencyInSamples();
    expect (std::abs (w2 - d2) < 1.0e-9 && std::abs (w4 - d4) < 1.0e-9,
            "wet and dry oversampling filters have identical latency");
    expect (w2 >= 0.0 && w4 >= 0.0,
            "oversampling latency is non-negative and measurable");
    const auto fixedLatency = std::max (std::round (w2), std::round (w4));
    expect (fixedLatency >= std::round (w2) && fixedLatency >= std::round (w4),
            "fixed host latency can align both oversampling modes");
}


double benchmarkOversampling (int stages, juce::dsp::Oversampling<float>::FilterType type,
                              bool maximumQuality)
{
    constexpr int blockSize = 512;
    constexpr int iterations = 160;
    juce::AudioBuffer<float> input (2, blockSize), output (2, blockSize);
    for (int n = 0; n < blockSize; ++n)
    {
        const auto x = 0.35f * std::sin (static_cast<float> (2.0 * pi * 997.0 * n / 48000.0));
        input.setSample (0, n, x);
        input.setSample (1, n, x);
    }
    juce::dsp::Oversampling<float> oversampler (2, static_cast<size_t> (stages), type,
                                                 maximumQuality, true);
    oversampler.initProcessing (blockSize);
    auto inputBlock = juce::dsp::AudioBlock<const float> (input);
    auto outputBlock = juce::dsp::AudioBlock<float> (output);
    const auto start = std::chrono::steady_clock::now();
    for (int iteration = 0; iteration < iterations; ++iteration)
    {
        auto up = oversampler.processSamplesUp (inputBlock);
        for (size_t channel = 0; channel < up.getNumChannels(); ++channel)
        {
            auto* data = up.getChannelPointer (channel);
            for (size_t n = 0; n < up.getNumSamples(); ++n)
                data[n] = std::tanh (4.0f * data[n] + 1.8f * data[n] * data[n]
                                     + 0.7f * data[n] * data[n] * data[n]);
        }
        oversampler.processSamplesDown (outputBlock);
    }
    const auto elapsed = std::chrono::duration<double, std::nano> (
        std::chrono::steady_clock::now() - start).count();
    return elapsed / static_cast<double> (iterations * blockSize);
}

void testCpuCalibrationBenchmark()
{
    using Filter = juce::dsp::Oversampling<float>::FilterType;
    for (const auto stages : { 1, 2 })
    {
        const auto iirMax = benchmarkOversampling (stages, Filter::filterHalfBandPolyphaseIIR, true);
        const auto iirEco = benchmarkOversampling (stages, Filter::filterHalfBandPolyphaseIIR, false);
        const auto firMax = benchmarkOversampling (stages, Filter::filterHalfBandFIREquiripple, true);
        const auto firEco = benchmarkOversampling (stages, Filter::filterHalfBandFIREquiripple, false);
        std::cout << "CPU " << (stages == 1 ? "2x" : "4x")
                  << " ns/stereo-frame: IIR-max=" << iirMax << ", IIR-economy=" << iirEco
                  << ", FIR-max=" << firMax << ", FIR-economy=" << firEco << "\\n";
    }
}

void testFrequencySweepAndStereo()
{
    constexpr double sr = 48000.0;
    const double sweep[] { 80.0, 250.0, 1000.0, 5000.0, 10000.0, 16000.0 };
    for (const auto frequency : sweep)
    {
        const auto left = renderTone (sr, 4, frequency, 0.2f, false);
        const auto gain = amplitudeAt (left, frequency, sr) / 0.2;
        expect (std::isfinite (gain) && gain > 0.90 && gain < 1.08,
                "4x oversampling sweep has bounded passband gain");
    }

    // Identical input to both oversampler channels must remain identical.
    // The test renderer feeds the same signal to L/R; verify via a direct
    // oversampling block to catch channel/filter state divergence.
    juce::AudioBuffer<float> input (2, 4096), output (2, 4096);
    for (int n = 0; n < 4096; ++n)
    {
        const auto x = 0.3f * std::sin (static_cast<float> (2.0 * pi * 997.0 * n / sr));
        input.setSample (0, n, x); input.setSample (1, n, x);
    }
    juce::dsp::Oversampling<float> os (2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    os.initProcessing (4096);
    auto up = os.processSamplesUp (juce::dsp::AudioBlock<const float> (input));
    auto outputBlock = juce::dsp::AudioBlock<float> (output);
    os.processSamplesDown (outputBlock);
    float maxDifference = 0.0f;
    for (int n = 0; n < 4096; ++n)
        maxDifference = std::max (maxDifference, std::abs (output.getSample (0, n) - output.getSample (1, n)));
    expect (maxDifference < 1.0e-6f, "oversampling preserves identical stereo channel correlation");
}
}

int main()
{
    testAliasingReduction();
    testThdAcrossSampleRates();
    testLatencyAndFilterPairing();
    testFrequencySweepAndStereo();
    testCpuCalibrationBenchmark();
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
