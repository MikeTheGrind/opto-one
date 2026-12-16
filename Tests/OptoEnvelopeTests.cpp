#include "../Source/DSP/OptoEnvelope.h"
#include "../Source/DSP/StereoOptoEngine.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

namespace
{
int failures = 0;

void expect (bool condition, const std::string& message)
{
    if (! condition)
    {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
    else
    {
        std::cout << "PASS: " << message << '\n';
    }
}

void testSilenceAndReset()
{
    opto::OptoEnvelope detector;
    detector.prepare (48000.0);
    float gr = 0.0f;
    for (int i = 0; i < 48000; ++i)
        gr = detector.process (0.0f, -18.0f, 4.0f, 6.0f);
    expect (std::isfinite (gr) && gr < 0.01f, "silence produces no gain reduction");
    detector.reset();
    expect (detector.getGainReductionDb() == 0.0f && detector.getOpticalMemory() == 0.0f,
            "reset clears gain reduction and optical memory");
}

void testThresholdAndRatio()
{
    opto::OptoEnvelope below;
    below.prepare (48000.0);
    float belowGr = 0.0f;
    for (int i = 0; i < 48000; ++i)
        belowGr = below.process (0.001f, -18.0f, 4.0f, 0.0f);
    expect (belowGr < 0.05f, "signal well below threshold is not compressed");

    opto::OptoEnvelope lowRatio, highRatio;
    lowRatio.prepare (48000.0);
    highRatio.prepare (48000.0);
    float lowGr = 0.0f, highGr = 0.0f;
    for (int i = 0; i < 96000; ++i)
    {
        lowGr = lowRatio.process (0.8f, -18.0f, 2.0f, 0.0f);
        highGr = highRatio.process (0.8f, -18.0f, 8.0f, 0.0f);
    }
    expect (highGr > lowGr, "higher compression ratio produces greater gain reduction");
}

float runReleaseScenario (bool sustained)
{
    opto::OptoEnvelope detector;
    detector.prepare (48000.0);
    const int signalSamples = sustained ? 96000 : 480;
    for (int i = 0; i < signalSamples; ++i)
        detector.process (0.9f, -18.0f, 4.0f, 3.0f);
    for (int i = 0; i < 4800; ++i)
        detector.process (0.0f, -18.0f, 4.0f, 3.0f);
    return detector.getGainReductionDb();
}

void testProgramDependentRelease()
{
    const auto transientTail = runReleaseScenario (false);
    const auto sustainedTail = runReleaseScenario (true);
    expect (sustainedTail > transientTail + 0.5f,
            "sustained illumination leaves a longer optical release tail");
}

void testCompressAndLimitModes()
{
    opto::OptoEnvelope compressor, limiter;
    compressor.prepare (48000.0);
    limiter.prepare (48000.0);
    float compressGr = 0.0f, limitGr = 0.0f;
    for (int i = 0; i < 96000; ++i)
    {
        compressGr = compressor.process (0.9f, -18.0f, 4.0f, 6.0f, opto::OptoEnvelope::Mode::compress);
        limitGr = limiter.process (0.9f, -18.0f, 4.0f, 6.0f, opto::OptoEnvelope::Mode::limit);
    }
    expect (limitGr > compressGr, "Limit mode applies a firmer gain-reduction curve than Compress");
    expect (std::isfinite (limitGr) && limitGr >= 0.0f, "limiter gain reduction remains finite and non-negative");
}

void testOpticalCellNonlinearity()
{
    opto::OptoEnvelope detector;
    detector.prepare (48000.0);
    for (int i = 0; i < 96000; ++i)
        detector.process (0.85f, -18.0f, 4.0f, 6.0f);
    expect (detector.getOpticalMemory() > 0.5f, "sustained illumination charges optical memory");
    expect (detector.getCellResistance() > 0.0f && detector.getCellResistance() < 1.0f,
            "optical cell resistance falls smoothly under illumination");
    expect (std::isfinite (detector.getGainReductionDb()), "optical cell output remains finite");
}

void testStereoLinking()
{
    opto::StereoOptoEngine linked, unlinked;
    linked.prepare (48000.0);
    unlinked.prepare (48000.0);
    opto::StereoGainReduction linkedResult, unlinkedResult;
    for (int i = 0; i < 96000; ++i)
    {
        linkedResult = linked.process (0.9f, 0.1f, 1.0f, -18.0f, 4.0f, 6.0f, opto::OptoEnvelope::Mode::compress);
        unlinkedResult = unlinked.process (0.9f, 0.1f, 0.0f, -18.0f, 4.0f, 6.0f, opto::OptoEnvelope::Mode::compress);
    }
    expect (std::abs (linkedResult.leftDb - linkedResult.rightDb) < 0.001f,
            "100 percent stereo link applies identical gain reduction to L/R");
    expect (unlinkedResult.leftDb > unlinkedResult.rightDb + 0.5f,
            "0 percent stereo link retains independent channel gain reduction");
}
} // namespace

int main()
{
    testSilenceAndReset();
    testThresholdAndRatio();
    testProgramDependentRelease();
    testCompressAndLimitModes();
    testOpticalCellNonlinearity();
    testStereoLinking();
    if (failures != 0)
    {
        std::cerr << failures << " test(s) failed\n";
        return EXIT_FAILURE;
    }
    std::cout << "All DSP tests passed\n";
    return EXIT_SUCCESS;
}
