# Stereo Optical Engine

## Stereo linking

`StereoOptoEngine` runs left and right optical detectors alongside a common detector. The common detector is driven by the greater absolute channel level, so a transient in either channel produces one shared gain-reduction control signal. `Stereo Link` crossfades between the independent channel gain-reduction values and the common value. At 100%, both channels receive exactly the same attenuation and the stereo balance is preserved.

## Optical response

`OptoEnvelope` combines fast and slow photo-response states with a separate illumination-memory state. Sustained illumination changes the recovery constants and the optical-cell resistance trajectory. A nonlinear resistance mapping converts the requested attenuation into a smoothed gain-control response. The model is an original T4-inspired approximation, not a component-accurate T4 emulation.

## Gain-reduction meter

The processor publishes the maximum channel gain reduction in dB through an atomic value. A short attack and longer release smoothing are applied on the audio thread. The editor reads this value on its UI timer and draws a 0–20 dB analog-style meter. The UI never reads or modifies audio buffers.

## Tests

`Tests/OptoEnvelopeTests.cpp` covers silence/reset, threshold and ratio response, program-dependent release, Compress/Limit behavior, optical memory/resistance, and linked versus independent stereo gain reduction.

Run locally:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```
