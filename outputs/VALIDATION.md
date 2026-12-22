# Validation record

## Build

Windows x64 Release build, MSVC 19.29 (Visual Studio 2019 Build Tools), Windows SDK 10.0.19041.0, JUCE pinned to 8.0.12. Test machine: Intel Core i9-12900H. The installed Visual Studio 2022 lacked its C++ compiler, so the build script selected the available 2019 toolchain.

## Automated checks

All four CTest suites passed:

1. **gain_correctness:** 162 scalar/ramp combinations, odd/zero lengths, negative gains and buffer guards.
2. **engine_correctness:** SIMD tails and guards; clipping; filter sine-response checks; gate closure; compressor steady-state expectation; exact impulse echo timing and ring wrap; stereo isolation; block continuity; C++/assembly comparisons at 22.05, 44.1, 48 and 96 kHz.
3. **wav_gain_integration:** actual MASM code called on decoded stereo WAV samples at 0, -6, -20 and -60 dB; attenuation and ramps verified.
4. **wav_export_integration:** 12 real exports using the app's shared renderer; mono/stereo 44.1 kHz input, dry/effects modes, all three backends, 24-bit format, duration/tail checks, clipping bound, gain/reference agreement and existing-file protection.

The shared render function is used by both the Export button and command-line tests, so the tested DSP/file-writing path is the production export path. File-dialog interaction is a separate UI concern.

## Interactive observations

The app was launched with the stereo demo loaded. The resized window fits the observed desktop. Looped playback, assembly echo, filters and the compressor ran while the playhead, spectrum and live waveform updated. The timing panel showed no observed callback overruns during that check. The Benchmark button paused playback and created its CSV. The Export WAV dialog successfully saved a 24-bit processed demo with an echo tail. This is an observation of that run, not a real-time scheduling guarantee. Physical speaker output was not independently recorded.

## Measured example

See `benchmark.csv` for all raw rows from this machine. At a 1024-sample block in this run:

| Backend | Gain median us | Chain median us | Chain maximum observed us |
|---|---:|---:|---:|
| C++ | 0.503125 | 36.7 | 46.0 |
| Scalar assembly | 0.288281 | 36.3 | 54.5 |
| SIMD hybrid | 0.105469 | 29.5 | 133.0 |

Maximum numerical error was zero for this benchmark input. The corresponding block budget at 48 kHz is about 21,333 us. SIMD improved the gain kernel substantially in this run, but full-chain improvement was smaller and maximum timings were affected by scheduling. At some other block sizes the assembly chain was slower; report those rows too. Do not generalise these results to every recording or computer.

## Remaining limitations

- Gate and compressor envelope processing is C++, not assembly.
- Gain changes are smoothed; filter cutoff, bypass, preset and delay changes are not fully click-free. Delay changes clear its memory.
- Export uses source sample rate; playback may resample to the output device, so these paths need not be bit-identical when rates differ.
- Export adds a fixed two-second echo tail; longer decay is truncated.
- Spectrum and live waveform show only the left channel; file waveform shows both.
- Callback budget overruns are distinct from driver-reported audio underruns. Device latency is not measured.
- Parameter atomics are read individually; a preset can span adjacent callback snapshots.
- Microphone input and room reverb remain optional future extensions.

To reproduce, close the app and run `build.ps1`, then `ctest --test-dir build/msvc -C Release --output-on-failure`. Run `engine_tests.exe --benchmark outputs/new-benchmark.csv` for fresh measurements.
