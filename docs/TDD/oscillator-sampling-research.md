# Cycle oscillator sampling and spectral frames

These experiments leave production settings and signal paths unchanged.
Measurements used a Release build on an Apple M3 Pro with the oscillator
and decimator code from the [shared oversampler change](https://github.com/DavenH/Amaranth/pull/242).
The proposed FFT and curve experiments remain separate from the effects work.

## What the sampling choice changes

A point sample reads the height of the rasterized waveform. Cycle's
`samplePerfectly` integrates that same polyline over a sample interval
centred on the read position, then divides by the interval width. On a
straight segment the two methods agree. Differences arise when the
interval crosses a vertex, especially a steep edge.

![Point and area sampling of two Cycle curves at 168 increasing pitches](figures/oscillator-sampling.png)

The top row shows a steep rise over 0.8% of a cycle. The bottom row shows
a rounded five-intercept curve. Both use the same colour scale. As pitch
rises, harmonics cross Nyquist and fold back down. Follow the descending
lines to see which components the averaging suppresses.

| Isolated sampler result | Sharp edge | Rounded |
| --- | ---: | ---: |
| Median reduction in energy outside harmonic bins | 9.21 dB | 6.15 dB |
| Point sampling at 5,976.6 Hz | −10.48 dBc | −39.11 dBc |
| Area averaging at 5,976.6 Hz | −22.01 dBc | −45.59 dBc |

These measurements concern the raw samples before any decimation, spectral
layers or playback resampling. They do not quantify a change to a mixed
preset. The area average is a one-sample rectangular filter. Its response
at frequency f is sinc(f / sample rate), with sinc(x) = sin(πx) / (πx).
It reduces aliasing and attenuates wanted treble too. At 48 kHz the
theoretical loss at 20 kHz is about 2.64 dB. Higher-order integration of
the same straight segments alone cannot recover the original smooth curve.

### Where the code runs

- [WaveformSampler](../../lib/src/Curve/Rasterization/Sampling/WaveformSampler.h)
  implements both operations. [OscillatorLaneRasterizer](../../lib/src/Audio/CycleDsp/OscillatorLaneRasterizer.cpp)
  selects the area method for a fixed frame when integral sampling is
  enabled. Chained rendering uses the point method and carries fractional
  phase across cycles.
- [SynthFilterVoice](../../cycle/src/Audio/Voices/SynthFilterVoice.cpp)
  uses the fixed-frame path. In Cycle 1, [testIfOversamplingChanged](../../cycle/src/Audio/Voices/CycleBasedVoice.cpp)
  sets the flag when the factor changes, using SubsampleRltm or a factor
  above one. The early return for an unchanged factor matters when testing
  a setting in isolation. [SynthUnisonVoice](../../cycle/src/Audio/Voices/SynthUnisonVoice.cpp)
  uses point sampling in its interpolated path as well.
- Cycle 2's [spectral frame renderer](../../cycle-v2/src/Runtime/SpectralFrameSourceRenderer.cpp)
  and [Trimesh oscillator](../../cycle-v2/src/Nodes/Trimesh/Dsp/TrimeshOscillatorCycleRenderer.cpp)
  disable integral preparation. The shared fixed-frame helper alone does
  not establish that an oscillator uses the area method.
- Other users include the [waveshaper table](../../lib/src/Audio/WaveshaperTransfer.cpp),
  [drawn IR](../../lib/src/Audio/CycleDsp/IrModel.cpp) and
  [envelope morph surface](../../lib/src/Curve/Rasterization/Rasterizer/EnvelopeMorphSurfaceRasterizer.cpp).

### Spectrogram protocol

Use [PointListWaveformRasterizer](../../lib/src/Curve/Rasterization/Rasterizer/PointListWaveformRasterizer.h)
with a cyclic request, bipolar scaling, padding 0.45, integral preparation
and integral sampling enabled, and otherwise default options. Set adjusted X
to X. Bake once per shape. Pass that exact buffer to both methods. Toggling
the request between renders would also change [curve resolution policy](../../lib/src/Curve/Rasterization/Policies/Curves/CurvePolicies.h).

Each intercept below gives phase, normalized height and sharpness.

```
Sharp     (.032,.09,.94) (.174,.09,.99) (.182,.92,.99)
          (.390,.90,.87) (.618,.22,.73) (.813,.18,.64)
Rounded   (.035,.54,.16) (.205,.97,.23) (.450,.67,.28)
          (.700,.04,.18) (.875,.24,.20)
```

Each column is one 2,048-sample stationary frame at 48 kHz, starting at
phase zero. Use steps of k/2,048 cycles per sample for odd k from 7 to
341 inclusive. This covers 164–7,992 Hz in 168 steps. Wrap the read phase
each cycle, retaining its fractional remainder. The whole-cycle count
avoids leakage and the odd step visits all 2,048 phase positions. Use
a rectangular FFT with no overlap and a shared −100 to 0 dBFS peak scale.
Each plotted row takes the maximum of four bins. Compute metrics on the
original bins, excluding DC and Nyquist. Sum power outside integer
multiples of k and divide by fundamental power for that method. Report
the median of paired dB differences. A fold onto a harmonic bin is
invisible to this measure. Independent linear interpolation and cumulative
trapezoid integration agreed with the C++ samples within 5 × 10⁻⁷ peak.

## Does the curve builder dominate?

Sometimes. A second test separated changes to the baked polyline from
errors introduced by reading it. It used one cycle per FFT frame, as in
the spectral voice. The sweep used several cycles per frame.

For each polygon, integrate the complex Fourier coefficients of its
straight segments over [0, 1] using integration by parts, including the
seam terms. A separate 524,288-point numerical FFT agreed within 5 × 10⁻⁹
per coefficient through harmonic 1,024. Compare those coefficients with
the FFT of one cycle sampled by each method. For the geometry comparison,
repeat the bake with only Curve::resolution changed from 64 to 256 and
512 in isolated builds. The rounded shape has 160, 640 and 1,280 knots
per cycle respectively. The sharp shape has 192, 768 and 1,536.

Values below are the norm of complex coefficient differences for harmonics
2 through N/2 − 1, in dB relative to the fundamental of the production
polygon. More negative means closer. The area column includes its
intentional high-frequency attenuation. The last column removes that
attenuation from the error by applying the same sinc to the reference.

| Shape | N | Geometry 64 vs 512 | Point vs polygon | Area vs polygon | Area vs averaged polygon |
| --- | ---: | ---: | ---: | ---: | ---: |
| Rounded | 64 | −69.6 | −83.0 | −71.6 | −104.2 |
| Rounded | 256 | −69.6 | −85.0 | −91.7 | −93.7 |
| Rounded | 1,024 | −69.5 | −104.1 | −107.0 | −111.6 |
| Sharp | 64 | −87.9 | −24.8 | −34.6 | −30.3 |
| Sharp | 256 | −87.7 | −43.2 | −43.0 | −51.5 |
| Sharp | 1,024 | −87.4 | −61.8 | −62.0 | −67.0 |

At N = 256, geometry was the larger discrepancy for the rounded shape by
about 15 dB relative to point sampling. For the sharp shape the sampling
discrepancy was larger by about 45 dB. Raising resolution from 64 to 256
reduced the discrepancy against 512 to −86.5 and −105.7 dBc respectively.
The denser bake is a convergence check. It still uses the same tables,
curvelet selection and blending rules. This comparison cannot isolate
linear tessellation from those rules or establish error against an ideal
analytic curve. The harmonics deliberately drawn into a waveform are part
of its sound.

## What happens to the tail?

The FFT itself has no streaming filter tail. For a time-derived spectral
frame, SynthFilterVoice::calcCycle resets [FirDecimator](https://github.com/DavenH/Amaranth/blob/feb5afe287f95903f6f78f51881d3095a0bd333a/lib/src/Algo/FirDecimator.cpp)
per channel, filters one cycle and calls sampleDown with wrapTail enabled.
A zero-input flush adds the resulting samples back at the beginning of
that same frame. The next frame starts fresh. The implementation adds at
most one destination frame, so check very short periods where the FIR
could span several wraps.

The only oscillator getTail read is in CycleBasedVoice::fillLatency.
Repository search found no caller of that method. [SynthesizerVoice](../../cycle/src/Audio/Voices/SynthesizerVoice.cpp)
computes a latency count, but startLatencyFillingOrStopNote also has no
caller. CycleBasedVoice::render returns early when latencyFilling is set.
No active release dependency on that FIR history was found. Chained
oscillators do carry filter state between blocks. Keep their decimator,
the playback resampler and the IR path out of a spectral-frame experiment.

## Larger forward FFT experiment

For a periodic frame of N samples at oversampling factor M, transform
the M × N samples directly. The harmonic indices stay the same because
the frame spans one period. Normalize by M × N, keep the active positive
bins, then apply the existing spectral layers and N-point inverse. A
target Nyquist bin needs explicit handling if retained. Preserve the
existing DC policy. Removing the FIR also changes its phase delay and
roll-off. A direct transform cannot undo aliases already present in the
high-rate samples.

Median microseconds per mono frame on Accelerate, measured after sampling
and before the spectral layers. Every variant includes the same input
copy and returns magnitude and phase for bins 1 through N/2 − 1.
The first uses the current 64-tap FIR with reset, wrap and N-point FFT.
The second converts every bin of the larger FFT to magnitude and phase.
The last uses [Transform::forwardReal](../../lib/src/Algo/FFT.cpp) and
converts only the retained bins. The two larger transforms agreed within
10⁻⁶ magnitude and 10⁻⁵ radians on seeded input.

| N | Factor | Current | Larger FFT, all bins | Larger FFT, retained bins |
| ---: | ---: | ---: | ---: | ---: |
| 64 | 8× | 1.01 | 1.03 | 0.67 |
| 256 | 2× | 1.32 | 1.25 | 0.95 |
| 256 | 4× | 1.95 | 1.77 | 1.28 |
| 256 | 8× | 3.36 | 3.35 | 1.98 |
| 1,024 | 8× | 16.23 | 13.00 | 7.74 |

Three runs with rotating order, three warmup batches and nine timed
batches of 1,024 frames per variant. Report the median of run medians.
Short frames varied most. No mesh updates, allocation, inverse transforms
or host scheduling were timed. Whole-synth performance remains unmeasured.
The baseline still computes every FIR output before decimating.
Compare with direct decimation before choosing a design.

## Streaming decimation control

On the same machine, compare vDSP_conv plus downsampleFrom with
vDSP_desamp on the same prepared 1,024-sample high-rate input using
the current oscillator coefficients. The direct operation computes
only the retained outputs. These timings exclude history handling and
wrap. Each is a median of 13 alternating batches of 4,096 calls.

| Factor | Filter then select, µs | Direct, µs | Gain at 20 kHz | Gain at 28 kHz |
| ---: | ---: | ---: | ---: | ---: |
| 2× | 1.58 | 0.94 | −0.004 dB | −66.93 dB |
| 4× | 1.37 | 0.41 | −0.69 dB | −22.31 dB |
| 8× | 1.31 | 0.21 | −2.42 dB | −12.29 dB |
| 16× | 1.27 | 0.10 | −3.73 dB | −8.55 dB |

Peak absolute differences between implementations were below 6 × 10⁻⁸.
Both have the same response. At 48 kHz output, a 28 kHz tone folds to
20 kHz. A fixed 64-tap filter becomes less selective as the input rate
increases. Evaluate filter quality separately from the cost of decimation.

## Deferred work

- Compare the full voice against direct FIR decimation and retained-bin
  FFTs on the same moving meshes, at several pitches and unison counts.
  Verify stereo phase, DC, Nyquist, seamless short cycles and note release.
- Separate curvelet table resolution from chord spacing and blending with
  an independent continuous evaluator. Measure curvature-adaptive placement
  on smooth spans and explicit treatment of sharp intercepts.
- Keep the effects' existing oversampler and IR controls unchanged.

## Follow-up scope

1. Check the projection shared by both Cycle versions against the affine
   geometry, including nearly centred peaks. Remove unstable reconstruction
   of the shear while retaining the midpoint and perpendicular distance for
   panel tags and reshape gestures. Keep table selection and transfer unchanged.
2. Isolate shape, knot placement and sampling for the four-control wave and
   the two-control ramp. Prototype sine compensation offline. Changing the
   sound of existing presets or non-oscillator curves needs a separate decision.
