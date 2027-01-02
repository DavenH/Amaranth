# Cycle oscillator sampling and spectral frames

## Production behaviour

Cycle 1 and Cycle 2 use the direct **Harmonic** sharpness response for
time-domain oscillators, including existing presets. A sharpness value of
0.5 selects the middle of the harmonic family. The Gentle and Cubic slider
remappings are excluded. Stored control points, authoring range and preset
formats are unchanged. Intermediate settings can sound softer, particularly
on layers that previously retained strong upper partials near full sharpness.

- The shared [VoiceRasterizer](../../lib/src/Curve/Rasterization/Rasterizer/VoiceRasterizer.cpp)
  selects the family for fixed and chained cycles. This includes a time
  layer rendered into a spectral frame.
- Cycle 1 selects it for GroupTime in the waveform editor and analysis
  columns. Cycle 2 selects it for TimeSignal Trimesh rendering, including
  the panel, slices and surface grids.
- Authored spectral magnitude and phase, envelopes, effects and IRs keep
  their existing tables. The separate two-control saw phase correction
  remains offline. See [Cycle 2 playback](#cycle-2-playback) for oscillator sampling.
  [Knot spacing](#sharpness-dependent-knot-spacing) now follows each corner.

The Icycle and Organ 2 regressions in `TestGraphAudioExecutor.cpp` use
frame 32 of the frozen graphs with 512-sample host blocks. Their expected
sample values come from the new Cycle 2 render. The frame timing, lane,
output length and tolerance checks are unchanged. Organ 2 now captures a
1,024-sample reconstruction for its 512-sample spectral frame. These two
captures alone do not establish end-to-end parity with Cycle 1.

The initial measurements below used the original tables on an Apple M3 Pro
in Release with the [shared oversampler change](https://github.com/DavenH/Amaranth/pull/242).
The [C++ listening experiment](#shared-c-listening-experiment) compares the
original and production families.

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
2 through N/2 − 1, in dB relative to the fundamental of the original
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

## Cycle 2 playback interpolation experiment

The [Basic Lead captures](audio-bugs.md#cycle-2-spectral-oscillator-images-on-basic-lead)
isolate images introduced when reading the reconstructed cycle. Increasing
the time mesh sampling density **before** the forward FFT cannot remove
these playback images. Conversely, padding the inverse FFT cannot repair
aliases already baked into a time mesh.

### Playback candidates

Apple M3 Pro, arm64 Release, 48 kHz, single precision. Compare isolated
sinusoids in a 128-sample periodic frame. H27 and H42 at 392 Hz approximate
the Res Lead and PWM examples. H58 at 376 Hz stresses the upper edge.
For each one-second coherent render, sum the power in every DFT bin except
the wanted tone and report it relative to that tone. More negative is
better. Doubling the frame preserves harmonic indices. The prototype uses
1,024 fractional intervals, Blackman-windowed sinc normalized per phase,
and linear interpolation between adjacent coefficient rows.

| Read method | H27 dBc | H42 dBc | H58 dBc | ns/sample median | p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Hermite | −37.8 | −18.9 | −4.8 | 2.01 | 2.12 |
| Double frame, Hermite | −67.4 | −48.6 | −34.7 | 1.98 | 2.18 |
| JUCE WindowedSincInterpolator | −102.3 | −95.5 | −82.9 | 258.67 | 261.93 |
| 24 taps, two vDSP_dotpr calls | −84.9 | −76.5 | −17.9 | 8.65 | 9.03 |
| 24 taps, inline NEON | −84.9 | −76.5 | −17.9 | 3.73 | 4.12 |
| Double frame, 16 taps, NEON | −92.2 | −81.3 | −85.7 | 2.54 | 2.68 |
| Double frame, 24 taps, NEON | −95.5 | −93.0 | −95.3 | 3.67 | 3.83 |

These are single-channel reads from prepared samples. JUCE consumes a
continuous repeated stream with 256 warmup outputs per render. Its
100-input-sample base latency needs explicit handling. The periodic
readers use wrap padding. Neither interpolation alone nor a fixed
source-rate sinc cutoff prevents a true harmonic above output Nyquist
from folding during upward pitch modulation.

### Cost including reconstruction

Synthetic mono split spectrum, one shared Accelerate real inverse FFT
per 64 outputs, wrap padding, previous and current frame reads for two
detuned lanes, raised-cosine crossfade and sum. No coefficient cache.
Scale the nominal 392 Hz pitch inversely with base size. Values are
median / p95 microseconds per interval over 31 interleaved batches of
2,048 intervals. Both tables use thread CPU time and percentiles of
batch means. The read benchmark uses three 48,000-output runs per batch.
These exclude graph, rasterization, forward FFT and scheduling costs.

| Base size | Hermite | 24 taps | Double frame, 16 taps |
| --- | ---: | ---: | ---: |
| 128 | 0.436 / 0.457 | 0.709 / 0.731 | 0.591 / 0.623 |
| 256 | 0.493 / 0.514 | 0.762 / 0.801 | 1.351 / 1.509 |
| 512 | 1.212 / 1.331 | 1.573 / 1.654 | 1.775 / 1.902 |

### Filter window and pitch follow-up

On the same M3 Pro, doubling the frame with 16 taps took 0.586 µs
per interval at base size 128. Doubling with 24 taps took 0.757 µs
and quadrupling with 24 taps took 1.686 µs. The Hermite reference was
0.434 µs. At base sizes 256 and 512 respectively, double/16 took 1.426
and 1.837 µs while quadruple/24 took 2.100 and 2.724 µs.

Doubling leaves the original positive bins at or below 0.25 cycles per
table sample. Search Kaiser window beta for low worst-case complex
response error over that band, then precompute the normalized rows.
The single-precision lookup loop is unchanged. At 16 taps the Blackman
and Kaiser reads measured 2.53 and 2.54 ns/sample in the same run.

| Frame and window | H27 dBc | H42 dBc | H58 dBc |
| --- | ---: | ---: | ---: |
| Quadruple, 24 taps, Blackman | −92.6 | −102.1 | −91.1 |
| Double, 16 taps, Kaiser β 12.5 | −130.3 | −119.4 | −120.2 |
| Double, 24 taps, Kaiser β 18.8 | −144.3 | −142.9 | −140.5 |

Each lane advances a double-precision phase by its instantaneous frequency
divided by sample rate. Only the fractional position between adjacent
table samples selects the two filter rows to interpolate. For a one-second
±200-cent sinusoidal bend around G4, test H42 at −6 and +6 cents detune
against an analytic sine at the same phase. Total RMS error relative to
the sine was −115.2 and −115.3 dB with double/16 Kaiser. In a separate
double-precision accumulation model, interpolating float coefficient rows
gave −140.5 dB error relative to evaluating that kernel directly. Nearest
row selection gave −70.7 dB. These probes exclude the changing spectrum,
frame transitions and output band limiting of a live patch.

Prototype the double frame with 16 Kaiser taps first. At 256 samples the jump
to a 512-point transform is expensive. For sparse spectra test keeping
the base size with 24 taps when the highest possible active bin is at
most one third of the frame length. Use a stable bound across a note to
avoid transitions. Verify moving meshes, bends, stereo, note boundaries
and callback cost on real presets before choosing a default.

### Where to combine

- In chained time regions, sample at the selected Voice factor. Sum
  compatible high-rate lanes and decimate once per output channel with
  continuous filter history, as in CycleBasedVoice.
- In spectral regions with time inputs, oversample the time sources
  before spectral processing. Retain the original harmonic coordinates.
  Sum compatible complex spectra before the inverse transform or combine
  aligned cycle buffers before playback. Preserve graph order around
  nonlinear operations, changing gains and independent probe taps.
- Share the reconstructed frame across matching lanes. Each distinct
  phase or pitch trajectory needs its own read. Fixed-time crossfades
  change every output sample, so a single constant blend of two whole
  frames would change the sound.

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
   the two-control ramp. Prototype sine compensation offline before selecting
   the oscillator response.

### Shared projection change

[Curve::recalculateCurve](../../lib/src/Curve/Curve.cpp) now projects a table
point `(u,v)` directly to `A + u(C−A) + v(B−(A+C)/2)`. The previous
implementation reconstructed shear from the difference of two squared
distances. For A=(0,−1), B=(0.5001,1), C=(1,−1), both round to 4 in float.
The small horizontal edit disappeared. The same cancellation affected the
opposite direction. The shared test covers both. Gesture scaling uses the
absolute cross product divided by chord length.

This affects both Cycle versions, including other shared curve consumers.
It preserves the intended affine map with different rounding. The measurements
in the following sections isolate the projection, table and transfer changes.

### Separating the blend from the polygon

Run `python3 scripts/analyze_cycle_curves.py` with NumPy. The
[offline reference](../../scripts/analyze_cycle_curves.py) evaluates each
continuous half at arbitrary positions, with the same 128-entry sharpness
quantization. The reference uses 8,192 chords per span and a 131,072-point
FFT. It excludes guides, mixed resolutions and modulation.

Here heights are bipolar. The four-control case uses (0,0), (.25,1),
(.5,0), (.75,−1). Two controls use (.25,1), (.75,−1). The descending
ramp uses (.004,1), (.996,−1), with an optional collinear (.5,0).
All use zero sharpness. Rounded and sharp are the two fixtures above.

For each span of 32 knots, [the bake](../../lib/src/Curve/Rasterization/Policies/Curves/WaveformBakePolicy.h)
reads the transfer at i/32. In the original table the incoming half uses
2i/63.0001 and the outgoing half uses 2(31−i)/63.0001 measured from its
outer end. Neither hits the exact centre. Aligning them to i/32 and
1−i/32 respectively restores reflection symmetry. A table implementation
can store the centre explicitly and mirror j to 64−j for 1 ≤ j < 32.

The first column measures actual harmonic content of the dense blend.
The other columns measure **error against that blend**, including phase
and gain at the fundamental. Sum squared complex differences from bin 1
through 65,535 and divide by reference fundamental power. All values in dBc.

| Shape | Dense THD | Original grid | Aligned | Adaptive | Aligned, twice the knots |
| --- | ---: | ---: | ---: | ---: | ---: |
| Four | −36.20 | −50.74 | −71.45 | −76.61 | −83.49 |
| Two | −43.66 | −32.79 | −61.99 | −62.68 | −74.03 |
| Ramp | −13.45 | −31.90 | −61.53 | −62.37 | −73.57 |
| Ramp + midpoint | −10.95 | −40.99 | −66.67 | −70.38 | −78.71 |
| Rounded | −23.87 | −65.79 | −76.05 | −79.66 | −88.09 |
| Sharp | −4.29 | −86.36 | −89.74 | −105.34 | −101.82 |

Adaptive redistributes the original knot count across the whole cycle.
Squared chord error integrated over one short interval scales as
`y″² Δx⁵`. Equidistributing that estimate gives density proportional to
`|y″|^(2/5)`. This offline calculation requires the dense reference and
doesn't pin corners. The sharp case justifies testing a local estimator
with explicit corner knots. The two-control cases gain less than 1 dB
over simple alignment.

A Release C++ probe used the point-list protocol above and both samplers
on identical buffers. An isolated build used the aligned coordinates,
double precision during table generation and explicit centre values.
Across all six cases, both grids and N=64, 256, 1024, maximum sample
difference from the offline reference for the corresponding polygon was
below 7 × 10⁻⁶. For two controls, alignment removed a 0.0221 radian
fundamental phase shift while polygon THD moved only from −41.39 to
−43.72 dBc. For the soft ramp it changed individual samples by up to
0.01283 at N=1024. The oscillator family uses the aligned grid.
Envelope, waveshaper and IR users retain their original grid.

### A sine after transfer

For a soft curvelet the peak height is g = 2/π. In the four-control case
the triplet centred at the zero crossing is collinear. With a common phase
t from peak to zero, that triplet supplies the straight line 1−t. Let
the peak triplet supply V(t) and w be the transfer. Solve

    (1−w) V(t) + w (1−t) = g cos(πt/2).

Direct inversion with the original w and equal spacing drives V negative near
the end. Instead choose w = t²(3−2t). With h = 1−t measured from the
outer end, the table's left half becomes

    u = h/2
    v = h + (sinc(h/2)−1) / (h (3−2h)),   v(0) = 0.

Mirror u for the right half. Symmetry supplies the other quarters. The
continuous output is exactly g sin(2πx). The script verifies every knot.
To **retain the existing transfer** W, use
`q = 1/2 − sin(asin(1−2W)/3)` in place of t in both halves. This solves
`q²(3−2q) = W`, so the same inverse works but knots bunch up near the ends.

| Four controls, N=256 | Polygon THD | Point THD | Centred area THD |
| --- | ---: | ---: | ---: |
| Original C++ | −35.65 | −35.65 | −35.66 |
| Aligned C++ | −36.25 | −36.25 | −36.26 |
| Inverse with cubic transfer | −80.93 | −76.44 | −82.46 |

With the original transfer and warped spacing the polygon reaches −70.02
dBc, dominated by H3. Uniform spacing moves the largest image to H127.
At N=64 the uniform polygon reads as a sine to numerical precision because
each point lands on every other knot and all integration windows see the
same relative pattern. At N=1024 point and area give −80.31 and −81.19
dBc. A single phase-locked frame can therefore hide segmentation error.

### Analytic continuation from sine to triangle

The first compensated experiment defined only the soft endpoint. Replacing
one entry in the old table would introduce a step. Instead, derive all
intermediates from one spectral law. These initial results use the offline
model. The production implementation follows below.

Let r run from 0 (sine) to 1 (sharp). Apply the same factor r^(n−1) to
harmonic n of either ideal polygon. For the four equally spaced controls,
the target sine coefficients at odd n are

    Aₙ = (2/π) (r/atan r) (−1)^((n−1)/2) r^(n−1) / n².

Even terms vanish by symmetry. The common factor r/atan r tends to 1
at zero and keeps the slope at the zero crossing equal to the polygon's.
At r=1 the usual triangle coefficients have magnitude 8/(π²n²).
Every allowed harmonic keeps its sign. H3/H1 = −r²/9 and H5/H1 = r⁴/25.
The initial change is quadratic in r. Using r = √sharpness instead would
give a linear H3 response while keeping the entire series analytic in
sharpness at zero.

Use h from the zero crossing to the peak. Differentiate the series at
phase πh/2. Summing the real part of atan(r exp(iπh/2)) gives the slope

    Dᵣ(h) = atan2(2r cos(πh/2), 1−r²) / (2 atan r).
    Tᵣ(h) = integral of Dᵣ from 0 to h.

At zero use D₀ = cos(πh/2). At one take the straight segment T₁ = h.
The waveform is continuous in r through both endpoints. The sharp limit
has a corner, so slope convergence at the peak cannot be uniform.
With S(h) = h²(3−2h), use the same inverse as before at every sharpness

    u = h/2
    v = h + (Tᵣ(h)−h)/S(h),    v(0) = 0.

Since Dᵣ(0)=1 and Dᵣ′(0)=0 the numerator vanishes at least cubically.
The correction goes to zero at the sharp end without a fitted taper.
Numerical quadrature evaluates a specified integral during table generation.
It has no fitted intermediate parameters. The script checks the two-triplet
blend on 1,024 knots at 42 sharpness values against a separately summed
odd-harmonic series, including folded bins, and the exact sharp polygon.
Maximum absolute error was below 4.5 × 10⁻¹³ in double precision. This
checks the knot values, not distortion from the chords between them.

#### What survives with uneven spacing and mixed sharpness?

Write the blended position between B and C as P(t), with A and D the outer
controls. Substituting the inverse into the two overlapping affine maps gives

    L = (1−t−T_B(1−t))/2
    R = (t−T_C(t))/2
    P = B + t(C−B) + L(A−2B+C) + R(B−2C+D).

Here T_B and T_C use the local sharpness of each control. This also shows
how to store the combined weights directly without dividing by small S.
The derivative is a weighted average of the three adjacent edge vectors

    a = (1−D_B(1−t))/2
    b = (1−D_C(t))/2
    P′ = a(B−A) + (1−a−b)(C−B) + b(D−C).

Both a and b lie in [0, 1/2]. Ordered control phases stay ordered.
Monotone runs stay monotone, and a turn can still reach a true corner
at full sharpness. Straight equal-step runs are unchanged. At a non-sharp
control the incoming and outgoing tangents equal half the chord between
its neighbours, even if those neighbours have different sharpness.
These are continuous-geometry guarantees for this family. The feel of an
edit and timbre of existing presets still require comparison.

#### Why the same table alone cannot solve the unequal two-control saw

Let the alternating bipolar controls be at phases 0 and d, with equal
sharpness. Compare corresponding positions on consecutive spans.
The affine maps give opposite heights y and −y. Subtract their horizontal
coordinates before or after the common transfer to obtain

    x₂ − x₁ = 1/2 + (d−1/2)y.

For a pure sine, opposite values on two forward-moving branches must be
half a period apart over an open interval. The other solution requires
x₁ + x₂ constant, which would reverse one branch. Thus d ≠ 1/2 rules out
an exact sine with a shared geometry-independent affine table and common
transfer. The argument does not cover a third control or independent phase
correction. With d=.992 the new four-point family still leaves H2/H1 near
0.205 at full softness. Use the harmonic law below for the ideal saw, or
relax the shared phase assumption for a mesh-based solution.

### What integration buys

For N=256 the original four-control polygon gives −85.23 dBc point error
and −87.06 dBc area error against its unfiltered coefficients. Relative
to the sinc-filtered target the area error is −91.28 dBc. For the sharp
fixture at N=64 those numbers are −24.70, −34.60 and −30.27. This
comparison includes the fundamental, unlike the earlier study. The script
uses a piecewise quadratic antiderivative as an independent check. Box
averaging helps with a sharp reset but leaves the low harmonics created
by the transfer. Keep sampler choice independent of the shape correction.

### A descending saw with a controllable sine endpoint

The two-control ramp still has H2 at −13.87 dBc in the original soft bake.
Adding a midpoint increases H2 to −11.68. The four-control inverse assumes
a straight zero-crossing triplet and quarter-cycle spacing, which neither
ramp supplies. For a dedicated oscillator shape, a different construction
keeps phase and fundamental level fixed throughout the sweep.

For a descending ±1 ramp with a linear reset of width e centred on phase
zero, integrate its two slopes to obtain sine amplitudes

    Aₙ = (2/π) sinc(ne) r^(n−1) / ((1−e)n),    0 ≤ r ≤ 1.

At e=0, r=1 this is the ideal descending saw series. Use the midpoint
value at the jump. At r=0 only H1 remains. With e=.008, H1 stays at
0.64169. Retaining H1–H127 gives THD of −2.08, −7.14, −11.51, −17.94 and
−26.00 dBc at r=1, .75, .5, .25 and .1 respectively. A finite cutoff
rounds the discontinuity and can produce overshoot. Reduce the harmonic
limit with pitch to keep partials below Nyquist. A shared spectral source
could generate coefficients by recurrence, with a periodic table for
time-domain consumers. This is an oscillator design option, separate from
the general mesh sharpness control.

For the ideal reset (e=0), Aₙ₊₁/Aₙ = r n/(n+1). Every in-band harmonic
is positive for r>0 and strictly smaller than the preceding one. At fixed
n>1 it fades monotonically toward zero as r decreases. A finite linear
reset already has sinc nulls, including H125 at e=.008. That null comes
from the reset geometry and is present throughout the sweep. The ideal
law has no such null. Chord interpolation, aliasing and playback filters
can still affect the rendered spectrum.

## Shared C++ listening experiment

The shared [harmonic table](../../lib/src/Curve/HarmonicCurveTable.cpp)
is precomputed during curve setup. For isolated comparisons, use
`RasterizationRequest::harmonicCurves` on point lists or
`VoiceRasterizer::setHarmonicCurves` on voices. Pass the address of
`HarmonicCurveTable::get()` for Harmonic or nullptr for the original family.
Only isolated oscillators were auditioned in the demo.

The first listening build used uniform spacing at three resolutions.
Setup integrates the analytic slope with Simpson's rule, concentrating
integration steps near the corner. Interpolating linearly
between 128 equally spaced sharpness entries produced peak knot error
0.001084 against the continuous four-point target. Clustering the same
number of entries toward sharp with r = t(2−t) reduced this to 0.0000202.
Intermediate rows always interpolate for this family.

### Listening sweep

Render the four-control case through PointListWaveformRasterizer in Release
using the original protocol above, enabling adjacent-row interpolation for
both tables. Use sharpness i/508 for i from 0 through 508 at every control,
with point and area reads at 256 and 1,024 samples. For each harmonic from
H2 up to but excluding Nyquist, track its highest level relative to H1 so
far. Count the harmonic once if it drops over 1 dB below that high after
reaching −80 dBc. This flags dips in a soft-to-sharp sweep. It doesn't
measure perceptibility or guarantee monotonicity between frames.

| 256 samples | Original | Harmonic |
| --- | ---: | ---: |
| Soft THD, point | −35.65 dBc | −76.44 dBc |
| Soft THD, area | −35.66 dBc | −82.46 dBc |
| Dipping harmonics, either read | H3, H5, H7, H9, H11, H13 | None |

Both reads at 1,024 gave the same dip classification. With 256 point
samples the original H3 dropped from −37.43 to −56.05 dBc at 2.36%
sharpness before recovering. The harmonic version begins near numerical
silence and increases steadily. At full sharpness both point reads reach
−18.33 dBc THD, the expected strong odd harmonics of a triangle.

The listening comparison uses 65 of the measured 256-point frames per
setting, interpolating between frames for playback. The uneven shape uses
the rounded fixture's phases and heights, with one common sharpness.
Its sound changes too. A successful symmetric sine test does not imply
timbre preservation on arbitrary meshes.

### Sharpness-dependent knot spacing

The first Harmonic build used one straight segment for the last 1/32 of
a span, even when the slope turned almost entirely inside that interval.
Both the editor and audio samplers see those same straight segments.
The shared table now brings the knots closer together near sharp controls.
Each control moves knots only on its own side of the midpoint.

For distance d from the nearer control in span units, use

    k = (15/16) × sharpness⁵
    new distance = d − k d (1 − 4d²)²

The fifth power concentrates the change at high sharpness. The derivative
is at least 1/16, and both halves meet at the midpoint with derivative 1.
Full softness keeps the uniform grid. Full sharpness still traces straight
lines. All 32, 16 and 8 segment paths share this rule.

Both curvelets must agree on the new position h. In the ordinary blend,
the inverse smoothstep in each curvelet cancels the smoothstep weight.
Start at the linear interpolation of the two controls. Add each control's
offset from its neighbours' midpoint multiplied by Tᵣ(h) − h, using
1 − h for the left control. A stationary guide endpoint instead cancels
its share of the straight line. Store the offsets at 17 spacings and
128 sharpness values, then interpolate both coordinates during the bake.
The full table occupies about 285 KiB. All integration runs during setup.

Release comparison against the dense continuous curve at 1,024 point
samples per cycle, with 65,536 reference intervals per span. Values are
RMS error in dB relative to the reference. Use sharpness i/508 as in the
listening sweep. The two-point saw uses the ordinary mesh transfer.

| Shape | Sharpness | Uniform | Redistributed |
| --- | ---: | ---: | ---: |
| Four controls | 0% | −73.2 | −73.2 |
| Four controls | 50% | −72.9 | −72.7 |
| Four controls | 90% | −68.5 | −75.2 |
| Four controls | 95% | −65.9 | −77.6 |
| Four controls | 99% | −64.1 | −85.1 |
| Two-point saw | 99% | −52.4 | −68.2 |
| Uneven mesh | 99% | −66.6 | −87.2 |

On the four-control sweep, the only new dip above the listening test's
threshold is H127 at 256 point samples. The uniform grid produces an
image at −76.4 dBc there even for a sine. It falls as the knots move.
The area read at 256 and both reads at 1,024 still flag no dips. For the
two-point saw at 256, the number of flagged harmonics drops from 96 to
71 for point reads and from 76 to 9 for area reads. This spacing change
does not guarantee a monotone spectrum on arbitrary meshes.

### Moving phase for the two-point saw

The harmonic table alone still gives −13.45 dBc at the soft end of the
two-point ramp. In a separate offline prototype, keep the blended heights
and move the horizontal coordinates. For a descending bipolar ramp centred
at 0.5 with reset centred at 1, let v be the signed height divided by peak
height, e the reset width, and r the common sharpness. The two branches use

    a = πr/2
    b = asin(sin(a v) / sin(a)), with b = asin(v) at r = 0
    x_down = 0.5 + (−b − (1−2e) a v) / (2π)
    x_up   = 1.0 + ( b − (1−2e) a v) / (2π).

At zero both branches trace a sine. At one, b = πv/2, so the down and up
spans are straight with widths 1−e and e. At zero reset width this inverts
the phase of the exponentially weighted saw series with retention sin(a).
The height comes from the mesh, so its raw fundamental changes through the
sweep. The demo matches fundamentals for listening.

Run `python3 scripts/analyze_cycle_curves.py` for the following independent
double-precision experiment. Use e=.008, the same 509 sharpness settings,
and 256 output samples. In addition to dips, count adjacent pairs where
the upper harmonic exceeds the lower by over 1 dB and exceeds −80 dBc.

| Knots per span | Read | Soft THD | Dipping harmonics | Adjacent rises |
| ---: | --- | ---: | ---: | ---: |
| 32 | Point | −68.33 | 85 | 43 |
| 32 | Area | −69.39 | 29 | 14 |
| 64 | Point | −80.45 | 13 | 0 |
| 64 | Area | −84.08 | 0 | 0 |
| 128 | Point | −93.86 | 0 | 0 |
| 128 | Area | −109.51 | 0 | 0 |

The demo uses the 128-knot point prototype. It requires four times the
current span density. The lower-cost 64-knot area case also passed this
scan. Neither result generalizes to arbitrary pitches or meshes. Keep this
two-control phase law out of the general table until varying reset widths,
independent sharpness, moving controls and realtime cost are understood.

## Cycle 2 playback

The Voice factor (1×, 2×, 4× or 8×) applies to time sources. Chained
regions mix the lanes at that rate. A streaming FIR evaluates one output
per host sample and channel. It keeps its history between callbacks and
resets at voice reset. At factors above one this causal filter adds about
16 samples of group delay. Event and envelope clocks stay at host rate.

In spectral regions a normalized forward FFT of the oversampled time
frame supplies only the original bins. Pure spectral regions skip this
work. LogRegionMapping, magnitude scaling, phase coordinates and graph
order stay on the base grid. At each update the fastest lane sets the
output Nyquist limit for the shared frame after curve processing.
This bound can lag rapid pitch changes between updates.

Both spectral clocks use a 2× zero-padded inverse FFT and a shared
16-tap periodic Kaiser sinc table (β 12.5). Linear interpolation between
1,025 rows follows each lane's continuous fractional phase. The table
and scratch storage are prepared before rendering. Distinct detunes and
time-varying crossfades still require separate reads. Adaptive sizing and
additional playback quality settings remain separate experiments.

### Verification

The Organ 2 test compares the nonlinear magnitude and phase rasters and
the complex spectrum across 1×, 2× and 4× reconstruction. The G4 filter-saw
test verifies 57 authored harmonics and 256 playback samples across all
Voice factors. A detuned H42 pitch sweep checks the reader against an
analytic reference at better than −100 dB relative RMS error. See the
[Basic Lead measurements](audio-bugs.md#cycle-2-spectral-oscillator-images-on-basic-lead)
for full-graph captures.

On the M3 Pro, Release automation took a median 43.7 → 63.4 ms for PWM-2
and 43.9 → 43.1 ms for Res Lead per four seconds of Basic Lead audio
(48 kHz, 256-sample blocks, eight captures after three warm-ups). These
wall times include command transport, preparation and scheduling on a busy
machine. They cannot establish a percentage change in audio callback CPU.

A separate Release test timed the production fixed-time compositor with
the old 128-sample Hermite cache versus the new 256-sample sinc reader.
Each interval advances a shared mono frame and crossfades 64 samples
on two lanes (391.3 and 392.7 Hz). Across four runs the median
thread CPU time per interval went from 0.44 µs to 1.41 µs (range of run
medians 0.43–0.55 µs and 1.38–1.84 µs). Each run alternated 31 batches
of 4,096 intervals, excluding warm-up. The
increase is roughly 0.07% of one core at 48 kHz for one such voice. This
isolates frame reads, wrapping and crossfades. It excludes FFT, time
rasterization, effects and the rest of the graph.
