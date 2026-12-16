# Oversampling and calibration

## Signal path

The plugin offers two polyphase-IIR oversampling modes using JUCE DSP:

- **2x**: one half-band oversampling stage.
- **4x**: two cascaded half-band oversampling stages.

The optical detector and nonlinear tube output stage run at the selected internal sample rate. Detector and output-stage state is maintained separately for each rate so coefficients are calculated against the correct internal rate.

## Dry/wet and host latency

The dry path is passed through a matching oversampler (without nonlinear processing), so dry and wet signals share the same reconstruction/filter response. The plugin reports a fixed latency equal to the larger of the measured 2x and 4x filter latencies. A preallocated ring buffer adds the difference to whichever mode has the shorter latency. No memory allocation occurs in the audio callback.

The fixed reported latency avoids changing plug-in delay compensation when switching modes. Both modes are aligned to the same host-visible latency. On a mode change, the newly selected DSP path is reset and faded in over 10 ms to avoid a hard discontinuity from stale filter or optical-cell state.

## Regression tests

`Tests/OversamplingQualityTests.cpp` exercises:

- folded third-harmonic energy at a coherent high-frequency test tone (1x vs 2x vs 4x);
- THD at 44.1, 48, and 96 kHz;
- passband response over a frequency sweep;
- identical-channel stereo correlation;
- matched dry/wet oversampler latency and fixed-latency feasibility.

Build and run:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

These are regression checks, not a claim that aliasing is eliminated. The remaining alias level depends on the nonlinear drive, input frequency and level, and the half-band filter response.
