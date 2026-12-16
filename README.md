# OPTO ONE

A modern optical leveling-amplifier audio plugin inspired by classic opto compressors.

**Formats:** VST3 and AU (AU on macOS)  
**Language:** C++20  
**Framework:** JUCE  
**Build system:** CMake

> OPTO ONE is an original product. It is inspired by the broad behavior of classic optical compressors; it does not use proprietary schematics, branding, artwork, or copied circuit models.

## Project goals

- Smooth, program-dependent optical gain reduction.
- Stable mono and stereo operation.
- Musical output-stage coloration, controllable by the user.
- Low-latency, real-time-safe audio processing.
- Host automation and reliable parameter/state recall.
- Clean, modern studio-oriented interface.

## Initial controls

| Control | Purpose |
| --- | --- |
| Peak Reduction | Sets the optical detector drive / compression amount |
| Gain | Output makeup gain |
| Mode | Compress / Limit behavior |
| Mix | Dry/wet blend |
| Analog Drive | Output-stage coloration amount |
| Stereo Link | Links detector behavior across stereo channels |

The initial implementation is a development scaffold. The optical model and analog coloration will be calibrated and tested before being described as a faithful hardware emulation.

## Build

Requirements: CMake 3.22+, a C++20 compiler, Git, and JUCE (fetched automatically by CMake).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

On macOS, the project builds VST3 and AU. On Windows and Linux, it builds VST3 and Standalone.

## Development

- DSP code lives in `Source/DSP`.
- Plugin integration lives in `Source/PluginProcessor.*`.
- UI components live in `Source/UI`.

All audio processing must remain real-time safe: do not allocate memory, perform file/network I/O, or take blocking locks in the audio callback.

## License

License decision pending. Do not redistribute binaries or source until a project license has been selected.