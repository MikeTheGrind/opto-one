# OPTO ONE

A modern optical leveling-amplifier audio plugin inspired by classic opto compressors.

**Formats:** VST3 and AU (AU on macOS)  
**Language:** C++20  
**Framework:** JUCE  
**Build system:** CMake

> OPTO ONE is an original product. Its T4-inspired optical response is a DSP approximation, not a component-level or circuit-accurate hardware emulation. No proprietary schematics, branding, or artwork are used.

## Current DSP

- Fast and slow photo-response branches with illumination memory.
- Program-dependent release and nonlinear optical-cell resistance mapping.
- Soft-knee Compress and firmer Limit transfer curves.
- Stereo detector with independent, linked, and continuously blendable behavior.
- 100% Stereo Link applies identical gain reduction to left and right, preserving the stereo image.
- Smoothed gain-reduction telemetry in dB, displayed by the custom analog-style VU meter.
- Calibratable tube-inspired output stage with asymmetry and independent second/third harmonic controls.
- Optional deterministic, bandwidth-limited analog-noise generator.
- Selectable 2x/4x JUCE polyphase-IIR oversampling around the detector and nonlinear output stage; dry and wet paths use matched filters, with a fixed maximum latency reported to the host and a preallocated compensation delay for the shorter mode. Mode changes reset the newly selected DSP path and use a 10 ms transition ramp.
- Standalone audio-quality tests for THD/harmonics, noise repeatability, passband gain, stereo correlation, and transient bounds.

## Controls

| Control | Purpose |
| --- | --- |
| Peak Reduction | Sets detector threshold and compression intensity |
| Gain | Output makeup gain |
| Mode | Compress / Limit behavior |
| Mix | Dry/wet blend |
| Analog Drive | Output-stage coloration amount |
| Tube Asymmetry | Even-order curvature / second-harmonic character |
| Second Harmonic | Additional H2 content |
| Third Harmonic | Additional H3 content |
| Analog Noise | Enables the low-level noise floor |
| Noise Level | Noise amplitude in dBFS |
| Oversampling | 2x or 4x internal processing rate |
| Stereo Link | Blends independent and common stereo detector behavior |

## Build

Requirements: CMake 3.22+, a C++20 compiler, Git, and JUCE (fetched automatically by CMake).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

On macOS, the project builds VST3 and AU. On Windows, it builds VST3 and Standalone.

## Source layout

- `Source/DSP/OptoEnvelope.h` — optical cell and memory model.
- `Source/DSP/StereoOptoEngine.h` — linked and independent stereo detector paths.
- `Source/DSP/AnalogOutputStage.h` — nonlinear tube-inspired stage, harmonic shaping, and optional analog noise.
- `Source/PluginProcessor.*` — audio processing, parameter state, and meter telemetry.
- `Source/PluginEditor.*` — modern editor and live gain-reduction meter.
- `Tests/OptoEnvelopeTests.cpp` — standalone compressor and stereo behavior tests.
- `Tests/AudioQualityTests.cpp` — output-stage THD, noise, response, and transient tests.
- `Tests/OversamplingQualityTests.cpp` — oversampling alias rejection, frequency sweep, stereo correlation, and THD comparisons at multiple sample rates.

All audio processing must remain real-time safe: do not allocate memory, perform file/network I/O, or take blocking locks in the audio callback.

## License

License decision pending. Do not redistribute binaries or source until a project license has been selected.