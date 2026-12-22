# WaveForge 1.0

A Windows desktop audio lab for the ADLD Intel assembly domain. Load mono/stereo WAV audio, apply effects, inspect before/after signals, compare C++ with handwritten x64 assembly, and export processed audio.

## Start

```powershell
.\launch.ps1
```

This opens the original demo recording without autoplay. To open your recording: `./launch.ps1 -File 'C:\path\recording.wav'`.

To build, close WaveForge first and run:

```powershell
.\build.ps1
```

Requires Windows x64, CMake 3.24+, Git, Visual Studio 2019/2022 C++ Build Tools and a Windows SDK. The script detects an installed C++ toolchain. JUCE 8.0.12 is fetched at a pinned commit on the first configure. Python is optional for building, but required for the WAV integration tests. All build/dependency files are in this project directory.

## Features

- WAV play/pause/stop, seek, looping and output-device selection.
- High-pass and low-pass biquad filters.
- Noise gate and compressor with shared attack/release controls.
- Echo with delay, feedback and wet/dry controls.
- Smoothed output gain, a +/-0.98 sample clipper and clipping indication.
- C++ reference, scalar x64 assembly and SSE hybrid backends.
- Source waveform; live left-channel input/output waveform and frequency spectrum.
- Callback timing, block budget, observed deadline-overrun count and compression reduction.
- Deterministic added white noise for experiments; effects bypass for A/B comparison.
- Four built-in presets and JSON preset save/load.
- Background 24-bit WAV export; original sample rate and channel count preserved.
- Offline gain/full-chain benchmarks to CSV, with numerical error comparison.

The gate and compressor envelope calculations are C++ in every backend. Assembly implements gain, filter recurrence, echo and clipping. SIMD accelerates steady gain and clipping; dependent filter/delay recurrences remain scalar. The interface states this explicitly.

## Use

1. Open a WAV, select **Voice cleanup**, **Podcast dynamics** or **Echo space**, and press **Play**.
2. Toggle individual effects and adjust their controls. **A/B: bypass effects** bypasses noise/effects but keeps output gain and clipping active.
3. **Loop** stops playback when toggled; press Play to resume with the new loop setting.
4. **Export WAV** renders the entire file with a snapshot of current parameters, ignoring playback position and loop state. Echo adds a bounded two-second tail. Existing filenames receive a new numbered sibling, rather than being overwritten.
5. **Benchmark** pauses playback and saves a CSV beside the source WAV (or in the working directory if no file is loaded). This is a fixed synthetic benchmark, not a measurement of your chosen recording or settings.

Controls are immediate except output gain, which ramps over one audio block. Delay-length changes reset delay memory. Changing filter/effect controls abruptly may cause transients; pause playback for large parameter changes.

## Tests and experiments

```powershell
ctest --test-dir build/msvc -C Release --output-on-failure
.\build\msvc\Release\engine_tests.exe --benchmark outputs/benchmark.csv
```

Four suites cover 162 original gain cases, SIMD remainder/boundary handling, filter response, gate/compressor behaviour, echo impulse timing, stereo isolation, sample-rate variation, decoded WAV attenuation and 12 actual WAV exports.

The app also exposes the same export renderer for reproducible testing:

```powershell
& .\build\msvc\WaveForge_artefacts\Release\WaveForge.exe --render 'C:\absolute\input.wav' 'C:\absolute\new-output.wav' effects 2
```

Use `dry` or `effects`; backend IDs are `0` C++, `1` scalar assembly, `2` SIMD hybrid. Output must not already exist. Exit code 0 means success; 1 means a rendering/file error. This mode does not open an audio device.

## Source map

| File | Responsibility |
|---|---|
| `src/MainComponent.*` | Playback, parameter controls, real-time callback, analysis displays |
| `src/Jobs.cpp` | Presets and background export/benchmark jobs |
| `src/Render.cpp` | Renderer shared by desktop export and CLI integration tests |
| `src/dsp/Engine.*` | Signal chain, coefficients, envelope processing, state |
| `src/dsp/GainScalar.asm` | Scalar gain and gain ramp |
| `src/dsp/Kernels.asm` | SIMD gain/clip, scalar clip, biquad and circular delay |
| `src/dsp/Benchmark.cpp` | Repeatable offline benchmark |
| `tests/` | Numerical and end-to-end checks |
| `outputs/PROJECT_GUIDE.md` | Architecture, algorithms, viva material and demo script |
| `outputs/VALIDATION.md` | Test results, benchmark interpretation and limitations |

## Scope and limitations

This is an educational workstation, not a professional restoration product. The gate reduces sound in quiet sections; it cannot remove noise underneath speech. Compression is independent per channel, not stereo-linked. There is no microphone input, room reverb, AI denoising, plugin hosting, true-peak limiting or pitch shifting. The spectrum uses a 1024-point Hann-windowed FFT and is an approximate display. Reported callback duration is not end-to-end latency. Gain smoothing depends on block size. DSP buffers are preallocated, but JUCE transport synchronisation is not claimed to be lock-free.

## Third-party licensing

JUCE has its own AGPL/commercial licensing terms; review `build/msvc/_deps/juce-src/LICENSE.md` before distributing builds. See https://github.com/juce-framework/JUCE/blob/8.0.12/LICENSE.md. Original demo audio is generated by `tools/generate_demo.py`. No user audio is uploaded or processed remotely.
