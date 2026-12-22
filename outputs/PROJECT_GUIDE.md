# WaveForge: project guide and demonstration

## Project statement

**Design and implementation of a real-time audio-processing workstation using Intel x86-64 assembly and SIMD optimisation.**

The project belongs to ADLD Domain 2. Its academic contribution is implementing and validating processor-level audio kernels, integrating them into a working application, and evaluating numerical correctness and timing. It does not claim a new denoising algorithm or guaranteed performance superiority over a compiler.

## Architecture

```mermaid
flowchart LR
  WAV[WAV file] --> Transport[JUCE read-ahead and resampling]
  Transport --> Noise[Optional test noise]
  Noise --> Filters[HP / LP biquad filters]
  Filters --> Dynamics[Gate / compressor]
  Dynamics --> Echo[Circular-buffer echo]
  Echo --> Gain[Smoothed gain]
  Gain --> Clip[Sample clipping]
  Clip --> Device[Audio device]
  Transport --> FIFO[Bounded analysis queue]
  Clip --> FIFO
  FIFO --> Display[Message-thread FFT and plots]
```

The UI publishes individual parameter values through atomics. The audio thread owns filter histories, envelope states and delay buffers. A single-producer/single-consumer FIFO transfers bounded input/output snapshots to the UI; FFT and drawing run outside the audio callback. Export creates a separate engine and snapshots parameters. A worker performs file I/O and returns a result through JUCE's message queue.

Backend changes share the same state layout. C++ and assembly are interchangeable implementations of the same recurrences; the change happens at a block boundary. Preset changes are individual atomic parameter updates, not an all-or-nothing transactional update.

## Assembly contribution

| Function | Work performed | Key instructions |
|---|---|---|
| `gain_scalar` | Multiply one sample at a time | MOVSS, MULSS, ADD, DEC, JNZ |
| `gain_ramp_scalar` | Multiply while advancing gain | MOVSS, MULSS, ADDSS |
| `gain_simd` | Four float samples per XMM operation, then scalar tail | MOVUPS, MULPS, SHUFPS |
| `clip_scalar` / `clip_simd` | Clamp samples between negative/positive ceiling | MINSS/MAXSS, MINPS/MAXPS |
| `filter_asm` | Biquad recurrence and persistent history | MULSS, ADDSS, SUBSS, memory addressing |
| `delay_asm` | Ring-buffer read/write, feedback and mixing | indexed addressing, CMP, conditional branch |

These are handwritten `.asm` functions, not calls into a library effect. C++ owns decoding, device access, UI, coefficients, gate/compressor envelopes, FFT and export. The SIMD mode is deliberately labelled a hybrid.

### Windows x64 calling convention

For `gain_ramp_scalar(float* data, uint32_t count, float gain, float step)`, arguments arrive in RCX, EDX, XMM2 and XMM3. Register assignment follows argument position, not an independently counted floating-point list. For `filter_asm(data, count, state)`, the state pointer is R8.

All kernels are leaf functions and use volatile registers only. They do not need a stack frame, save/restore sequence or calls to C++ helpers. If a future function calls another function, it must respect shadow-space and stack-alignment rules. SIMD uses unaligned loads because a channel's start offset need not be 16-byte aligned. Non-multiples of four use a scalar remainder loop.

Filter state layout: seven floats at offsets 0,4,8,12,16,20,24: b0,b1,b2,a1,a2,z1,z2. Delay state: pointer at offset 0, size at 8, position at 12, feedback at 16, wet mix at 20. Static assertions validate the layouts used by assembly.

## Algorithms to explain

**Gain:** `y[n] = g*x[n]`, where `g = 10^(dB/20)`. A block transition adds `(target-current)/N` per sample. This reduces abrupt gain changes; its duration varies with block size.

**Biquad filter:** transposed direct form II:

```text
y  = b0*x + z1
z1 = b1*x - a1*y + z2
z2 = b2*x - a2*y
```

The high-pass and low-pass use Butterworth-style Q = 1/sqrt(2), with coefficients calculated in C++. Cutoffs are limited to 45% of sample rate internally. Each channel has separate states. Recurrence dependencies explain why simply processing consecutive samples in SIMD lanes would be incorrect.

**Envelope:** `e = a*e_previous + (1-a)*abs(x)`. Attack or release selects `a = exp(-1/(sampleRate*timeSeconds))` according to whether the magnitude is rising or falling. The gate smooths its open/closed gain with the same time controls.

**Compressor:** for detected level L, threshold T and ratio R, reduction is `max(0,L-T)*(1-1/R)` dB. The corresponding linear gain multiplies the sample. There is no lookahead, soft knee or automatic makeup gain. Independent stereo envelopes can alter stereo balance.

**Echo:** read `d = ring[position]`, write `x + feedback*d`, output `x + wet*(d-x)`, increment and wrap the index. Feedback is capped at 0.85. Delay-time changes clear the ring. Export adds two seconds of tail; very long feedback tails are intentionally truncated.

**Clipping:** `min(0.98,max(-0.98,x))`. This protects sample amplitude, but is a distortion-producing sample clamp, not an intersample/true-peak limiter.

**Spectrum:** 1024 samples, Hann window, magnitude FFT. Both traces use the same scale; plots show the left channel. The spectrum is an educational approximation with limited low-frequency resolution. The top waveform is the original entire file, not the processed output.

## Timing experiment

A block of N samples at rate Fs represents `N/Fs` seconds. At 48 kHz, 256 samples represent 5.333 ms. The callback's wall-clock processing duration must fit within the available scheduling budget. Device latency, OS scheduling and driver buffering are separate issues.

The benchmark measures fixed synthetic mono input at 128/256/512/1024 samples, with 50 warm-up rounds and 300 measured rounds. Gain timing batches 128 unity-gain calls on the same buffer to reduce clock-resolution error, then divides by 128. The full-chain benchmark processes evolving filter/envelope/delay state once per measurement. Allocation, source copying and correctness comparison are outside the measured interval.

The CSV includes median, p95, maximum observed microseconds, theoretical block budget and maximum output error versus C++. IDs: 0=C++, 1=scalar, 2=SIMD hybrid. This is a hot-cache microbenchmark, not a formal worst-case execution-time proof. CPU scheduling and clock scaling affect results; the compiler may already optimise the C++ code.

## Five-minute demo

1. Run `launch.ps1`. Explain the loaded 48 kHz stereo sample and choose SIMD hybrid.
2. Play and enable Loop. Show the source playhead and live analysis.
3. Change output gain. Explain XMM registers and four samples per SIMD instruction.
4. Enable Filters and lower the low-pass cutoff. Show the spectrum change.
5. Enable Echo. Change wet mix and feedback; explain ring-buffer indexing.
6. Try Podcast dynamics on a voice recording. Point to compression reduction and attack/release.
7. Toggle A/B effects bypass. Output gain and clip protection remain active.
8. Export a new WAV; the renderer processes the entire source with captured settings.
9. Run Benchmark, open the CSV, and compare both timings and numerical errors.
10. Open `Kernels.asm` and show the filter or echo loop. Finish with the automated test results.

## Viva questions

- Why assembly? To study actual instructions, calling conventions, addressing and optimisation; measured speedup is a result, not an assumption.
- Why not assembly for the whole UI? Processor-level kernels are the course contribution; an established framework supplies platform services.
- Why floating point? Audio arithmetic and filter states are convenient in float; fixed-point saturation and scaling would be a separate experiment.
- Why a noise gate is not denoising? It attenuates low-level intervals; noise overlapping speech remains.
- Why does echo need state? A current output depends on a sample written earlier, across callback boundaries.
- Why separate channel states? Sharing filter or delay history causes cross-channel leakage.
- Why compare against C++ and known signals? Agreement catches implementation differences, while impulse/sine/steady-state tests check behaviour against independent expectations.
- Why no guaranteed 4x speedup? Instruction count, dependencies, memory traffic, function overhead and non-SIMD stages limit application speedup.

## References

- [Microsoft: x64 calling convention](https://learn.microsoft.com/en-us/cpp/build/x64-calling-convention)
- [JUCE audio-player tutorial](https://juce.com/tutorials/tutorial_playing_sound_files/)
- [JUCE FFT interface](https://docs.juce.com/master/classjuce_1_1dsp_1_1FFT.html)
- [Pinned JUCE source](https://github.com/juce-framework/JUCE/tree/8.0.12)
