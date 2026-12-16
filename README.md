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

## Controls

| Control | Purpose |
| --- | --- |
| Peak Reduction | Sets detector threshold and compression intensity |
| Gain | Output makeup gain |
| Mode | Compress / Limit behavior |
| Mix | Dry/wet blend |
| Analog Drive | Output-stage coloration amount |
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
- `Source/PluginProcessor.*` — audio processing, parameter state, and meter telemetry.
- `Source/PluginEditor.*` — modern editor and live gain-reduction meter.
- `Tests/OptoEnvelopeTests.cpp` — standalone DSP behavior tests.

All audio processing must remain real-time safe: do not allocate memory, perform file/network I/O, or take blocking locks in the audio callback.

## License

License decision pending. Do not redistribute binaries or source until a project license has been selected.