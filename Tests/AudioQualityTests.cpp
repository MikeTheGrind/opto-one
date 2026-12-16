#include "../Source/DSP/AnalogOutputStage.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdlib>
#include <iostream>
#include <vector>

namespace
{
constexpr double pi = 3.14159265358979323846;
struct Metrics { double fundamental = 0.0, harmonic2 = 0.0, harmonic3 = 0.0, thd = 0.0; };

Metrics measureTone (const std::vector<float>& x, double frequency, double sampleRate)
{
    auto amplitude = [&] (double f)
    {
        std::complex<double> sum {};
        for (std::size_t n = 0; n < x.size(); ++n)
            sum += static_cast<double> (x[n]) * std::exp (std::complex<double> (0.0, -2.0 * pi * f * n / sampleRate));
        return 2.0 * std::abs (sum) / static_cast<double> (x.size());
    };
    Metrics m;
    m.fundamental = amplitude (frequency);
    m.harmonic2 = amplitude (2.0 * frequency);
    m.harmonic3 = amplitude (3.0 * frequency);
    m.thd = m.fundamental > 1.0e-12
        ? std::sqrt (m.harmonic2 * m.harmonic2 + m.harmonic3 * m.harmonic3) / m.fundamental : 0.0;
    return m;
}

void expect (bool ok, const char* message, int& failures)
{
    std::cout << (ok ? "PASS: " : "FAIL: ") << message << '\n';
    if (! ok) ++failures;
}

void testThdAndHarmonics (int& failures)
{
    constexpr double sr = 48000.0, f = 997.0;
    opto::TubeOutputStage clean, coloured;
    clean.prepare (sr, 1);
    coloured.prepare (sr, 1);
    opto::TubeOutputStage::Settings a, b;
    a.drive = 1.0f; a.asymmetry = a.secondHarmonic = a.thirdHarmonic = 0.0f;
    b.drive = 2.0f; b.asymmetry = 0.22f; b.secondHarmonic = 0.18f; b.thirdHarmonic = 0.06f;
    std::vector<float> dry (48000), wet (48000);
    for (std::size_t n = 0; n < dry.size(); ++n)
    {
        const auto s = 0.2f * std::sin (static_cast<float> (2.0 * pi * f * n / sr));
        dry[n] = clean.process (s, a);
        wet[n] = coloured.process (s, b);
    }
    const auto d = measureTone (dry, f, sr), w = measureTone (wet, f, sr);
    expect (w.thd > d.thd + 1.0e-4, "tube stage adds controllable harmonic content", failures);
    expect (w.harmonic2 > d.harmonic2, "asymmetry and H2 control increase second harmonic", failures);
    expect (std::isfinite (w.thd), "THD measurement remains finite", failures);
}

void testNoiseRepeatability (int& failures)
{
    opto::TubeOutputStage a, b;
    a.prepare (48000.0, 123u); b.prepare (48000.0, 123u);
    opto::TubeOutputStage::Settings s;
    s.noiseEnabled = true; s.noiseDb = -90.0f;
    bool identical = true, nonZero = false;
    for (int i = 0; i < 2048; ++i)
    {
        const auto x = a.process (0.0f, s), y = b.process (0.0f, s);
        identical = identical && x == y;
        nonZero = nonZero || std::abs (x) > 0.0f;
    }
    expect (identical, "analog noise is deterministic for a fixed seed", failures);
    expect (nonZero, "enabled analog noise is present at silence", failures);
}


void testFrequencyResponseAndStereoCorrelation (int& failures)
{
    constexpr double sr = 48000.0;
    opto::TubeOutputStage left, right;
    left.prepare (sr, 77u); right.prepare (sr, 77u);
    opto::TubeOutputStage::Settings neutral;
    neutral.drive = 1.0f; neutral.asymmetry = 0.0f;
    neutral.secondHarmonic = 0.0f; neutral.thirdHarmonic = 0.0f;
    neutral.noiseEnabled = false;
    double inputEnergy = 0.0, outputEnergy = 0.0, cross = 0.0;
    for (int n = 0; n < 48000; ++n)
    {
        const auto x = 0.25f * std::sin (static_cast<float> (2.0 * pi * 1000.0 * n / sr));
        const auto yL = left.process (x, neutral);
        const auto yR = right.process (x, neutral);
        inputEnergy += static_cast<double> (x) * x;
        outputEnergy += static_cast<double> (yL) * yL;
        cross += static_cast<double> (yL) * yR;
    }
    const auto gain = std::sqrt (outputEnergy / std::max (1.0e-20, inputEnergy));
    const auto correlation = cross / std::max (1.0e-20, outputEnergy);
    expect (std::isfinite (gain) && gain > 0.7 && gain < 1.1,
            "neutral output-stage passband gain is bounded", failures);
    expect (std::abs (correlation - 1.0) < 1.0e-5,
            "matched stereo channels preserve full correlation", failures);
}

void testTransientBound (int& failures)
{
    opto::TubeOutputStage stage;
    stage.prepare (96000.0);
    opto::TubeOutputStage::Settings s;
    s.drive = 8.0f; s.asymmetry = 0.5f; s.secondHarmonic = 0.5f; s.thirdHarmonic = 0.25f;
    float peak = 0.0f;
    for (int i = 0; i < 256; ++i)
    {
        const auto x = (i == 0 ? 4.0f : 0.0f);
        const auto y = stage.process (x, s);
        peak = std::max (peak, std::abs (y));
    }
    expect (std::isfinite (peak) && peak <= 1.001f, "output stage bounds high-level transients", failures);
}
}

int main()
{
    int failures = 0;
    testThdAndHarmonics (failures);
    testNoiseRepeatability (failures);
    testFrequencyResponseAndStereoCorrelation (failures);
    testTransientBound (failures);
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
