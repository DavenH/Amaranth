# Shared waveshaper oversampling

Cycle and Cycle 2 use the shared [Oversampler](../../lib/src/Algo/Oversampler.cpp)
around their waveshapers. At 8×, the new filter reduced the median stereo
round trip from 6.83 to 4.17 µs in the test below. It also reduced aliasing
and preserved more high-frequency content. The cost is more latency.
Existing presets can sound different because the passband and interpolation
gain have changed.

![Median stereo processing times and folded third harmonics for the previous and shared filters](figures/halfband-oversampling.png)

## Design

Each 2× stage computes two alternating streams of samples. For a half-band
filter, one stream is a delayed copy. Only the other needs a full dot product.
The first stage has the narrowest transition band. The higher stages can use
shorter filters because their nearest spectral images lie further away.

At 8×, three stages evaluate 54 + 2 × 16 + 4 × 12 = 134 dense coefficients
per input frame in each direction. The previous 32-tap filter evaluated
8 × 32 = 256. JUCE designs the filters once during setup. Each channel owns
its history and scratch space. The caller supplies the high-rate buffer.
Factor changes reset history without allocating. Unity bypasses the filters
with zero latency.

Oscillators and drawn impulses already supply high-rate samples. Their
one-way [FirDecimator](../../lib/src/Algo/FirDecimator.cpp) retains the
existing kernel, phase and tail handling. A replay on Accelerate covered
two kernel sizes, four factors, seven block sizes and both wrap modes.
All 112 outputs and delay histories matched the previous implementation.

## Measurements

The timing test measures an isolated stereo round trip on an Apple M3 Pro
in Release with Accelerate, 256 frames at 48 kHz. Each entry is the median
of five runs of 2,048 timed blocks after warmup. The Intel IPP path still
needs validation on its target platform.

| Factor | Previous Cycle (µs) | JUCE maximum quality FIR (µs) | Shared (µs) | Shared delay (frames) |
| --- | ---: | ---: | ---: | ---: |
| 2× | 2.25 | 17.79 | 1.33 | 54 |
| 4× | 3.71 | 34.75 | 2.46 | 62 |
| 8× | 6.83 | 61.54 | 4.17 | 65 |
| 16× | 13.04 | 105.79 | 8.25 | 67 |

At 8×, a cubic waveshaper generates a third harmonic above Nyquist for
each test tone. The chart shows how far the folded component falls below
the fundamental. The table gives the signed levels. The 20 kHz gain test
uses the linear round trip without waveshaping.

| Measurement | Previous Cycle | JUCE maximum quality FIR | Shared |
| --- | ---: | ---: | ---: |
| 9 kHz input, 21 kHz alias | −14.2 dBc | −98.7 dBc | −112.4 dBc |
| 10 kHz input, 18 kHz alias | −14.6 dBc | −94.0 dBc | −96.4 dBc |
| 20 kHz gain | −5.718 dB | −0.0062 dB | −0.0001 dB |

## Host alignment

Cycle previously estimated 16, 8 and 4 frames internally at 2×, 4× and 8×.
The VST3 registers the waveshaper with the processor's latency list and
updates the host on enable, disable, factor changes and preset loads.
The [Strata chain check](../../scripts/check_effects.py) exercises the
54 → 62 → 0 frame transitions with AcidStab, Omnius and FilterSquare.
Cycle 2's graph does not automatically align parallel paths through the
waveshaper. The library also supports 16× for callers that need it.
