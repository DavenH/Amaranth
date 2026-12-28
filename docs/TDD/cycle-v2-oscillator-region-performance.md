# Cycle V2 Oscillator Region Performance

## Status

Measured source-rendering optimization complete (2026-09-15): detailed source
attribution, immutable guide sampling products, and point-only waveform
preparation are implemented and verified. The original region and recipe
attribution slices remain implemented. Speculative topology and direct-sampling
changes are explicitly deferred below; no chained wall-time improvement is
claimed beyond capture variability.

## Shared stereo work in spectral frames

The eight-voice Saxophone 3 trace on `c06c0e27` attributed 768 leaf samples
to vector power in magnitude transfers and 481 to FFT phase extraction.
The frame renderer was repeating both operations for identical channels.

- Compiled magnitude transfers point to a mono Trimesh before its pan chain.
  For Add and Multiply, shape each transferred operand once and apply the
  two channel gains separately. Reuse the existing magnitude and phase
  scratch for the second operand. Ordinary stereo inputs retain both channels.
- Compare the time channels byte for byte before the forward FFT. If equal,
  read the same polar spectrum into both output slots. Each channel keeps
  its own stage captures and subsequent processing.
- Store one held time raster per source. A refresh, reset or size change
  replaces it. No extra preparation runs at note start.

On an M3 Pro, 512 alternating mono and stereo inputs per power-of-two size
from 64 to 4,096 matched the previous forward stage bit for bit. Across 15
alternating batches at 512 samples, mono forward time fell from 2.57 to
1.49 µs. Stereo took 2.67 and 2.66 µs. In 15 instrumented Saxophone 3
replays, median forward time per block fell from 40.91 to 22.73 µs and graph
combining from 31.85 to 21.57 µs. Both runs processed 4,096 forward graph
operations and 8,192 combines per replay.

Across 11 alternating Release pairs at 48 kHz, eight voices and 256 frames,
median block time fell from 268.51 to 239.65 µs for Saxophone 3. Baroque
Flute, Bright Lead, Acoustic 2 and Padder improved by 4.0–5.1%. Padder's
batch p95 rose from 230.56 to 245.39 µs. The African Horn control went from
135.21 to 135.41 µs. Peak audio difference across one, four and eight
voices stayed below 6.6e-7.

Offline Saxophone 3 callback p99 at 64 frames fell from 139 to 127 µs.
In 1,536 isolated simultaneous eight-note starts, p99 at 64 frames instead
rose from 306 to 325 µs. A follow-up alternated both frame algorithms in
one process using the same mono cache. Across 8,192 starts per size, p99
fell from 323 to 284 µs at 64 frames with no misses. At 32 frames the
deadline misses were 11 and 12. At 16 frames low notes (MIDI 37–44) missed
8,192 and 7,971 times respectively. The shorter average processing time
does not establish a higher safe polyphony limit.

## Curve preparation

Full-resolution neighbors contribute 32 contiguous points each. Give the
compiler that fixed count and a transfer-table stride of two for the common
case. Reduced and mixed resolutions use the same blend with variable strides.
For mesh edges, compute all six coordinates before writing to either endpoint.
Clang can then vectorize the interpolation even when the output aliases an
input. Neither change adds per-voice storage or moves work to note start.

Keep the existing curve rotation and projection. Using the chord and midpoint
directly changed peak audio by up to 0.00298. Deriving sine and cosine from
the normalized chord changed it by up to 0.00193. Both exceed the 1e-6 limit.
The two retained changes matched all 600,000 vertex and 2,400,000 blend
values bit for bit in a randomized Release comparison.

Against `30319f37` on an M3 Pro at 48 kHz with eight voices, 15 paired
instrumented African Horn runs reduced median rasterization time from 78.31
to 70.48 µs per 256-frame block. Each replay processed 2,626,298 segments.
Across 11 alternating Release pairs per preset, whole-graph medians fell
4.5% for African Horn, 4.4% for Baroque Flute, 3.4% for Acoustic 2, 2.7%
for Bright Lead and 1.2% for Padder. Saxophone 3 rose 0.5%. The six
eight-voice reference and candidate captures matched exactly.

Separate-process African Horn replays included one 3.97 ms candidate
callback at 64 frames. A follow-up alternating both versions in one process
found no misses in 32,768 callback pairs at that size. Across 8,192 paired
simultaneous starts per block size, the 64-frame p99 fell from 192 to 180 µs.
At 16 frames, ordinary starts missed the 333 µs deadline 7 times before and
8 after. Low-note starts missed 10 times before and 4 after. In a separate
1,536-start low-note run the counts were 1 and 7. These offline results
do not establish a higher safe polyphony limit.

## Uniform waveform sampling

In the African Horn eight-voice profile at `c001b2d4`, uniform sampling
accounted for 2,754 of 12,020 samples. About 60% of adjacent output samples
stayed in the same segment and 24% crossed one knot. Keep the next knot in
the cursor and handle the first crossing separately. On captured African
Horn waveforms a loop that cached the knot alone took 1.96 ns per sample.
Handling the first crossing separately took 1.82 ns. The cursor still checks
every crossed knot and accumulates phase in the caller's precision.

On an M3 Pro at 48 kHz, 15 paired instrumented replays reduced median
sampling time from 29.65 to 25.20 µs per 256-sample block with 8,518 calls
and 2,626,298 waveform segments per replay. Across two independent sets
of 15 and 21 uninstrumented pairs the whole graph improved in 29 pairs.
The pooled medians were 153.03 and 148.64 µs. Saxophone 3 had a higher
whole-graph median (280.78 to 285.32 µs) despite a lower sampling time.

Offline timing of 8,192 paired simultaneous eight-note starts per block
size alternated both samplers within one process. At 32, 64 and 256 frames
both stayed within the nominal deadline. At 16 frames, 30 baseline and
36 candidate calls exceeded 333 µs, including 27 pairs where both did.
Separate process runs also showed intermittent outliers. These results
do not establish an increase in safe polyphony.

## Fixed-time Unison interpolation

The fixed-time compositor used to gather six periodic samples and compute
the cubic for each lane, channel and frame lookup. The coefficients depend
only on the waveform and integer knot. The lane's fractional phase is needed
only to evaluate the cubic.

For a control interval of H samples and U lanes, prepare coefficients if the
frame has at most H × U knots. Larger frames use the same six-point formula
directly. The compositor reserves space off-thread for two stereo frames,
bounded by the smaller of H × U and the maximum frame size. At H = 64 and
U = 10 this takes at most 40 KiB per voice. Mono frames compute one channel.
At each transition the renderer writes into the expired frame. After success
the old target and its coefficients become the previous frame. Starting a
new note refreshes both frames even when their addresses have not changed.

On an M3 Pro with H = 64 and U = 10, preparing and sampling a 512-knot stereo
frame took 3.41 µs per interval versus 7.00 µs for direct sampling. At 2,048
knots preparation took 7.66 µs versus 7.02 µs. These are medians of nine
alternating batches. The conservative cutoff limits storage and avoids
depending on the exact crossover for a particular CPU.

Against `848da9a3`, 11 alternating Release pairs of eight-voice Bright Lead
at 48 kHz and 256 samples per block reduced median block time from 330.67
to 243.46 µs at order ten and from 246.59 to 205.18 µs at order five. Both
improved in every pair. At order one the medians were 180.02 and 175.04 µs.
All three renders matched exactly. A separate comparison with the original
compositor matched 7,208,960 float samples bit for bit across frame sizes
from 4 to 4,096, alternating mono and stereo inputs and varying phases.

## Prepared guide curve baking

At `8a784b5a`, an eight-voice Acoustic 2 Release trace attributed 2,500 of
12,038 samples to guide baking, including 633 in memory copies. The bake
copied a prepared table and then scaled the destination. Phase shifts also
rotated a copied buffer through scratch.

The shared sampler writes scaled values directly from the prepared table
when there is no additive noise or vertical offset. It reads a wrapped guide
as two spans. Additive guides retain the order of rotation, noise, vertical
offset and gain. Providers without prepared tables keep the existing
sequence. Curve resolution, random draws, ramps and knot positions stay
unchanged. The audio thread needs no additional storage.

A Release comparison against the original guide sampler matched 9,483,200
float samples bit for bit across all 256 ratios, three fallback sizes, five
phase offsets, four gains and eight effect combinations. At 2,048 samples
on Apple M3 Pro, median time over 15 paired batches fell from 191 to 107 ns
for plain scaling and from 375 to 105 ns with a phase shift. Noise alone
still requires a separate gain pass and took 297 versus 305 ns.

In 11 alternating pairs of eight-voice CycleBench replays at 48 kHz, each
run measured 128 blocks of 256 samples after 16 warmups. Acoustic 2 improved
in every pair, from a median 443.35 to 423.64 µs per block (4.4%). Baroque
Flute rose 0.9%. African Horn, Padder and Bright Lead moved by at most 0.5%.
Saxophone 3 had a 3.5% lower median but improved in only four pairs, so the
result is inconclusive. Graph workload counts matched, peak audio differences
stayed under 1e-6 and realtime diagnostics recorded no heap operations,
locks or waits.

Nine separate instrumented Acoustic 2 pairs put median spectral rasterization
at 197.5 versus 179.7 µs per block. Both builds rendered 16,384 spectral
rasters and 42,737,664 segments per run. Guide baking still accounted for
2,108 of 12,040 samples in the follow-up trace, including 735 in ramp
generation. Trace counts are statistical estimates.

## Sparse spectral interval sampling

In the eight-voice Acoustic 2 Release profile, waveform finalization accounted
for 2,471 of 12,042 Time Profiler samples. The spectral sources baked 42,737,664
segments in 128 blocks. Each slope requires two differences, a minimum width
and a division, even when no harmonic lands in the segment.

The prepared spectral renderer passes its active harmonic count to the
shared bake policy. With at least eight segments per harmonic, it prepares
only the knots. The interval sampler gathers the selected segments in
batches of up to 128 and applies the same width floor and vector division as
a full bake. Scalar division changed Padder by up to 2.63e-6 in an early
experiment. The final implementation retains the original interpolation
expression. No mesh, guide noise, random draw, or frame scheduling changes
are involved.

For N segments and H harmonic positions, sparse sampling reduces N slope
calculations to H. The ordered knot search and full knot generation remain.
Dense, time-domain and integrated calls keep contiguous slope preparation.
An incremental update that needs missing slope or integral storage triggers
a full bake. Telemetry counts baked slopes separately from waveform segments.

The cutoff is a local performance heuristic. A Release sweep on Apple M3 Pro
compared 72 combinations of 96 to 4,096 segments and 16 to 512 intervals.
All samples matched exactly. With 1,024 segments, sparse sampling was 1.27×
as fast at 64 intervals and 0.99× at 128. At 2,608 segments it was 1.94×
as fast at 128 intervals. These timings include slope preparation and
interval sampling. Each uses the median of nine alternating batches of 500.

### Sparse sampling results

CycleBench compared 11 alternating Release pairs against `2a8c7a55` on
Apple M3 Pro. Each run used eight voices at 48 kHz with 16 warmup blocks
and 128 measured blocks of 256 samples. Values are medians of the batch
averages in µs per block, with telemetry disabled.

| Preset | Before | After | Change in time |
| --- | ---: | ---: | ---: |
| Acoustic 2 | 560.98 | 441.72 | −21.3% |
| Baroque Flute | 321.11 | 303.88 | −5.4% |
| Padder | 266.78 | 264.23 | −1.0% |
| Bright Lead | 348.93 | 346.87 | −0.6% |
| African Horn | 172.57 | 171.43 | −0.7% |
| Saxophone 3 | 295.77 | 307.01 | +3.8% |

Acoustic 2 and Baroque Flute improved in all 11 pairs. Nine separate
instrumented Acoustic 2 pairs put median spectral source time at 385.2
before and 267.8 after. Rasterization fell from 316.9 to 197.0, while
sampling rose from 36.2 to 38.8. Both builds generated 42,737,664 segments
in 16,384 spectral rasters. Prepared slopes fell from 42,737,664 to 799,232.
The remaining rasterization work includes guide baking and mesh slicing.

Saxophone 3 retained all 913,408 prepared slopes. An additional 41 pairs
showed two timing clusters on both builds. Median time rose from 296.8
to 307.4 µs, with p95 at 310.6 and 310.8 µs respectively. The paired sign
test for a slowdown gave p = 0.17. A small regression remains possible.

Graph workload counts matched and realtime diagnostics detected no heap
operations, locks or waits. All replays stayed within the 1e-6 audio
tolerance. Separate one- and four-voice checks covered these six presets,
Filter Saw and Bright Lead 6 C. The two existing phase velocity Spy failures
reproduce on the baseline and are recorded in [audio bugs](audio-bugs.md).

## Source Optimization Design

Start from `3db65105` on `cycle2/optimization-2`. First split each source into
morph resolution, rasterization (including request/configuration), sampling,
gain/phase scaling, and stereo copy. Use optional callback-owned POD counters
with nanosecond accumulation for sub-microsecond stages; export totals, calls,
and means through the existing non-realtime telemetry handoff. Shared lane
rasterization accepts the same optional measurements without depending on
Cycle V2. No render behavior, ownership, random draws, or lifecycle changes
belong in this instrumentation slice.

The authoritative implementations remain `TrilinearMeshRasterizer`,
`VoiceRasterizer`, `WaveformBakePolicy`, and `WaveformSampler`. Prepared meshes
and guide providers retain their current ownership. Each voice/lane retains
its mutable chaining, smoothing, and random state. Configuration setters and
mesh-validity checks inspected so far are O(1); harmonic positions already
reuse the shared default `LogRegions` table when dimensions match. Do not add
another position cache without measured evidence.

After baseline captures, record a concrete optimization and its complexity
contract here before implementation. Preserve shared-core behavior exactly;
do not cache a complete source solely on unchanged morph because guide noise,
chaining advancement, and lifecycle state can still change. No new adapter or
replacement rasterization algorithm is planned.

The spectral frame renderer was already at the translation-unit review
threshold. Its capture plumbing repeated frame identity at every stage. Move
that metadata into `SpectralFrameCapture` beside the authoritative capture sink;
the renderer delegates publication and becomes smaller while timing is added.
This helper translates capture metadata only and owns no rendering behavior.

Completion for this follow-up requires a measured source optimization,
operation-count evidence for any complexity claim, repeated Release spectral
and chained 0/1/4/8-voice captures, exact-output/parity and realtime checks,
refactor/style review, and committed changes. Deferred speculative work must
be identified explicitly rather than represented as implemented.

## Problem

Audio callback telemetry identifies voice rendering as 98.1% of the mean
eight-voice callback for the representative Baroque Flute graph, but does not
attribute work inside its prepared oscillator region. Optimizing FFT, mesh,
envelope, resampling, or Unison code from this broad measurement would be
speculative.

## Authoritative Implementations

- `GraphAudioExecutor` owns prepared-region dispatch and the total region
  boundary.
- `ChainedOscillatorRegionRuntime` owns cycle scheduling and lane buffering for
  chained recipes; `ChainedOscillatorRecipeRenderer` owns recipe evaluation.
- `SpectralOscillatorRegionRuntime` owns shared-frame scheduling, per-lane
  cycle reconstruction, resampling, and final mixing;
  `SpectralOscillatorFrameRenderer` owns spectral recipe evaluation.
- `AudioPerformanceMetrics` owns the lock-free realtime handoff and
  non-realtime aggregation. It must observe these implementations without
  reproducing their behavior.

## Design

Add a small `OscillatorRegionPerformanceCounts` POD to the prepared process
context. When callback telemetry is enabled, `GraphAudioExecutor` supplies one
callback-owned instance and the authoritative renderers accumulate:

- total prepared-region duration and region calls;
- recipe duration and recipe render calls (`renderCycle` or `renderFrame`);
- spectral lane-cycle reconstruction duration and lane-cycle calls;
- final lane-mix duration and mixed-lane count.

These are nested measurements beneath the existing voice-rendering phase, so
the telemetry schema exposes them separately as `oscillatorStages`, not as
additional top-level callback stages. Operation totals are reported alongside
the existing workload counts so results can be normalized by frames, cycles,
and lanes.

Timing reads occur only when the opt-in callback sample exists. The realtime
path performs no allocation, locking, formatting, publication retry, graph
search, or node-kind dispatch.

## Measurement Plan

1. Add aggregation/schema tests and prove output remains identical with
   profiling enabled.
2. Capture stable 0/1/4/8-voice windows for a spectral oscillator graph and a
   chained oscillator graph in Debug and Release standalone builds.
3. Compare absolute time, percentage of region time, and cost per recipe/lane
   operation. Propose an optimization only where the breakdown isolates a
   material stage.

## Completion Criteria

- Nested oscillator distributions and operation counts are available through
  `inspectAudioPerformance` without changing the existing callback phases.
- Focused tests prove aggregation, disabled-path behavior, output parity, and
  zero realtime allocation/locking.
- Representative chained and spectral Debug/Release measurements are recorded
  here with artifacts and an evidence-based optimization recommendation.
- Modified hot loops pass the scalar-math self-check and `git diff --check`;
  applicable targets and focused tests pass.

## Measurements

The fixtures use the same 0/1/4/8-note sequence for both graphs. Later steps
add higher notes, so operation counts and recipe sizes vary with the voice
count; these results identify stage ownership and representative callback cost,
not a claim that each added voice has identical work.

All durations below are mean milliseconds per callback. Counts are totals over
the captured window.

### Spectral: Baroque Flute

| Build | Voices | Callback | Region | Recipe | Lane cycle | Mix | Regions | Recipes | Lane cycles |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Debug | 0 | 0.816 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| Debug | 1 | 2.458 | 1.912 | 1.817 | 0.089 | 0.002 | 45 | 275 | 274 |
| Debug | 4 | 3.366 | 3.136 | 3.013 | 0.115 | 0.002 | 184 | 1,582 | 1,579 |
| Debug | 8 | 5.893 | 5.552 | 5.292 | 0.244 | 0.003 | 368 | 2,901 | 4,215 |
| Release | 0 | 0.065 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| Release | 1 | 0.340 | 0.260 | 0.244 | 0.013 | 0.001 | 44 | 269 | 268 |
| Release | 4 | 1.340 | 1.209 | 1.144 | 0.053 | 0.002 | 172 | 1,480 | 1,477 |
| Release | 8 | 2.346 | 2.167 | 2.032 | 0.114 | 0.004 | 344 | 2,713 | 3,941 |

At eight voices in Release, recipe generation is 93.8% of region time, lane
reconstruction is 5.2%, and final mixing is 0.2%. The window performs about
63.1 recipes per callback at approximately 32.2 microseconds per recipe.

Artifacts:

- `/private/tmp/cycle-v2-oscillator-spectral-debug.json`
- `/private/tmp/cycle-v2-oscillator-spectral-release.json`

### Chained: African Horn

| Build | Voices | Callback | Region | Recipe | Lane cycle | Mix | Regions | Recipes | Mixed lanes |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Debug | 0 | 0.940 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| Debug | 1 | 1.865 | 1.226 | 1.187 | 0 | 0.004 | 43 | 393 | 129 |
| Debug | 4 | 1.952 | 1.706 | 1.658 | 0 | 0.005 | 180 | 2,320 | 540 |
| Debug | 8 | 4.525 | 4.178 | 4.068 | 0 | 0.007 | 344 | 5,915 | 1,032 |
| Release | 0 | 0.100 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| Release | 1 | 0.295 | 0.198 | 0.184 | 0 | 0.003 | 44 | 402 | 132 |
| Release | 4 | 1.032 | 0.879 | 0.830 | 0 | 0.009 | 172 | 2,216 | 516 |
| Release | 8 | 2.058 | 1.836 | 1.741 | 0 | 0.015 | 344 | 5,916 | 1,032 |

At eight voices in Release, recipe generation is 94.8% of region time and
final mixing is 0.8%. The window performs about 137.6 recipes per callback at
approximately 12.7 microseconds per recipe. Chained rendering has no separate
spectral lane-reconstruction phase, so its lane-cycle metric is intentionally
zero.

Artifacts:

- `/private/tmp/cycle-v2-oscillator-chained-debug.json`
- `/private/tmp/cycle-v2-oscillator-chained-release.json`

## Recommendation

Do not optimize region dispatch, lane mixing, or spectral reconstruction first.
They collectively account for about 5.5% of spectral region time and less than
1% of chained region time at the representative eight-voice Release workload.

The next profiling boundary should be inside the two authoritative recipe
renderers:

1. Split `SpectralOscillatorFrameRenderer::renderFrameInternal` into graph/time
   evaluation, forward transform, spectral operations, and inverse transform.
2. Attribute `ChainedOscillatorRecipeRenderer::renderCycle` by prepared
   operation family and raster/evaluation work.
3. Add operation counts beside those durations before changing algorithms, so
   repeated invariant work and O(n) scans can be distinguished from required
   transform and raster costs.

This is the narrowest evidence-backed boundary: recipe evaluation consumes
roughly 94--95% of oscillator-region time in Release for both independent
rendering paths.

## Production Hotspot Attribution

The follow-up slice keeps Release telemetry available and divides recipe time
by the prepared operation families that perform production work:

- time-domain mesh source rendering, including morph resolution;
- spectral mesh source rendering, including morph resolution;
- forward transforms;
- inverse transforms;
- graph combining: pan, magnitude transfer, add, and multiply.

Each family reports callback duration distributions and executed-operation
counts. Unattributed recipe time remains visible as the difference from total
recipe duration and covers fixed per-frame setup and final output copies. This
avoids assigning orchestration overhead to a DSP operation family.

The slice is complete when Release 0/1/4/8-voice captures for both representative
graphs identify the dominant production operation family, tests cover the new
handoff/schema, and output parity plus realtime allocation/locking coverage
remain green.

### Production Release Measurements

The telemetry is present in Release builds and is enabled only during a
measurement window. With telemetry disabled, the renderer receives no
performance-count pointer and performs neither timestamp reads nor counter
updates. The automation endpoint successfully captured all fields from the
Release standalone executable.

Durations below are mean milliseconds per callback. `Other` is total recipe
time minus the measured operation families and covers per-frame setup and final
output copies.

| Graph | Voices | Recipe | Time source | Spectral source | Forward FFT | Inverse FFT | Combining | Other |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Baroque Flute | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| Baroque Flute | 1 | 0.301 | 0.052 | 0.186 | 0.016 | 0.012 | 0.030 | 0.005 |
| Baroque Flute | 4 | 1.367 | 0.209 | 0.925 | 0.049 | 0.044 | 0.119 | 0.020 |
| Baroque Flute | 8 | 2.217 | 0.343 | 1.524 | 0.071 | 0.065 | 0.183 | 0.031 |
| African Horn | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| African Horn | 1 | 0.167 | 0.162 | 0 | 0 | 0 | 0.003 | 0.002 |
| African Horn | 4 | 0.706 | 0.684 | 0 | 0 | 0 | 0.013 | 0.009 |
| African Horn | 8 | 1.649 | 1.603 | 0 | 0 | 0 | 0.026 | 0.020 |

At eight voices, Baroque Flute spends 68.8% of recipe time rendering spectral
mesh sources and 15.5% rendering its time-domain source. Graph combining is
8.3%, while both transforms together are only 6.1%. Its topology executes four
spectral source operations, one time source, one forward transform, one inverse
transform, and four combining operations per recipe. The spectral source cost
is therefore both individually material (about 6.0 microseconds per operation)
and repeated four times per generated frame.

African Horn spends 97.2% of recipe time rendering time-domain mesh sources.
It executes two time sources and one combining operation per recipe. At eight
voices, time sources average about 5.8 microseconds per operation while the
combining operation averages about 0.19 microseconds.

Two operation-level Release captures put the eight-voice callback at
2.30--2.52 milliseconds for Baroque Flute and 1.90--1.99 milliseconds for
African Horn. Despite that absolute run-to-run variation, the dominant shares
were stable: spectral source rendering remained about 68% for Baroque Flute
and time source rendering remained about 97% for African Horn. Normal
production playback has no detailed-timing overhead because telemetry is
disabled outside an explicit measurement window.

Artifacts:

- `/private/tmp/cycle-v2-oscillator-spectral-production.json`
- `/private/tmp/cycle-v2-oscillator-chained-production.json`

### Production Optimization Order

1. Profile and optimize spectral mesh rasterization in
   `TrimeshBlockwiseDsp::rasterizePrepared` and harmonic sampling in
   `renderPreparedHarmonicsInto`. This is the largest aggregate spectral cost.
2. Profile and optimize the shared time-domain mesh path used through
   `OscillatorLaneRasterizer`; it dominates the chained graph and remains the
   second-largest spectral-graph family.
3. Leave FFT/IFFT and graph combining alone until rasterization work is
   reduced. Together they are materially smaller than source rendering in the
   representative Release workloads.

## Verification

### Immutable guide sampling design

Prepare the guide downsampling products off-thread alongside each immutable
Cycle V2 guide snapshot. `WaveformBakePolicy` requests lengths `tableSize / r`
for integer resolution ratios 1 through 256. A shared
`PreparedGuideCurveTable` stores those exact products using the existing
`Buffer::downsampleFrom`; runtime performs an O(1) length lookup and contiguous
copy. Unsupported sizes retain the authoritative downsampling path. Preparation
cost and memory are bounded by `tableSize * H(256)` floats per guide (less after
duplicate lengths are removed); mutable noise/phase/vertical offsets are never
cached. The existing `GuideCurveTableDsp` continues to apply them, in the same
order, on every render. Source instances sharing a guide provider share these
immutable products. No lifecycle or random state is moved or skipped.

This removes strided sampling from prepared calls; the asymptotic destination
cost stays O(sample count). Optional work counters distinguish prepared copies
from fallback downsampling. Tests must compare exact samples over all supported
lengths, fallback lengths, seeds, phase/noise/DC combinations, and preparation
replacement. The stable end state is shared-core guide sampling with optional
immutable preparation; no compatibility layer or copied DSP is introduced.

Implemented: two Release captures reduce eight-voice spectral rasterization
from 5.165--5.347 to 4.846--4.859 microseconds/source (about 7.7% using the
two-run means). Recipe time moves from 2.289--2.368 to 2.237--2.251 ms/callback.
The deterministic Baroque WAV is byte-for-byte identical before/after.
Artifacts: `/private/tmp/cycle-v2-source-guide-spectral-{1,2}.json` and
`/private/tmp/cycle-v2-source-spectral-{before,guide}.wav`. Shared guide DSP
tests pass 12,580 assertions in 3 cases, including counters proving zero
runtime downsampling at all 256 supported resolution ratios. The constant
ratio bound is shared with the bake policy to prevent preparation drift.

### Point-sampling derivative design

The chained CPU sample attributes 50 samples to waveform finalization, alongside
151 in curve preparation and 139 in baking. Both representative oscillator
paths use point sampling; segment integral areas are computed but never read.
Add an explicit shared request capability to omit integral preparation while
retaining identical waveform points, slopes, clipping, padding, guide handling,
and sampling. The default remains full waveform preparation for existing
callers. Cycle V2 oscillator sources select point-only preparation. An omitted
area buffer is empty, so integral sampling cannot accidentally consume stale
data. Full renders rebind it; incremental rebuilds honor the same capability.

Optional bake counters report waveform segments and integral segments through
source telemetry. The expected work reduction is from N integral segments per
raster to zero, while waveform and slope work remains O(N). Tests compare
exact point samples and transitions back to full preparation. No topology,
curve-evaluation, noise, or chaining algorithm changes belong in this slice.

### Source-stage baseline (Release)

The first successful eight-voice split, in microseconds per source operation:

| Source | Morph | Rasterization | Sampling | Gain/phase | Stereo copy |
|---|---:|---:|---:|---:|---:|
| Baroque spectral | 0.114 | 5.165 | 0.730 | 0.051 | 0.035 |
| Baroque time | 0.147 | 4.724 | 0.491 | 0.026 | 0.055 |
| African Horn time | 0.108 | 4.811 | 0.885 | 0 (unity) | 0.051 |

Artifacts: `/private/tmp/cycle-v2-source-baseline-spectral-2.json`,
`/private/tmp/cycle-v2-source-baseline-spectral-3.json`, and
`/private/tmp/cycle-v2-source-baseline-chained-1.json`. These are the unchanged
0/1/4/8-voice fixtures. The first launch failed to produce a report; the retry
disabled focus-by-bundle-ID because another worktree has the same bundle ID.

A five-second macOS sample of eight-voice spectral playback, with timing
telemetry disabled, attributes 359 samples to `rasterizePrepared`: 203 beneath
waveform baking, including 97 in guide baking and 68 in derivative/integral
finalization. Approximately 60 are in mesh slicing. Within guide baking,
55 samples are in strided `Buffer::downsampleFrom`. This is evidence to examine
immutable guide resampling and unused integral preparation before introducing
topology caches or direct harmonic rasterization. The sample is statistical,
not an exact duration decomposition. Artifact:
`/private/tmp/cycle-v2-source-spectral-sample.txt`.

Instrumentation validation: Release build passes; the combined performance,
realtime and output-parity selection passes 474 assertions in 19 cases;
shared voice rasterizer tests pass 70 assertions in 9 cases. The source timer
does no timestamp reads or counter updates when its optional pointer is null.

- `CycleV2_tests '[cycle-v2][audio][performance]'`: 313 assertions in 5 cases.
- `CycleV2_tests '[cycle-v2][runtime][realtime]'`: 138 assertions in 13 cases.
- `CycleV2_tests '[cycle-v2][audio-device][realtime][performance]'`: 12
  assertions in 1 case.
- Debug and Release `CycleV2` standalone targets build successfully.
- Both profiling fixtures complete for Debug and Release with 0/1/4/8 voices.

### Final source optimization measurements (Release)

The comparison below uses the unchanged spectral and chained 0/1/4/8-voice
fixtures with detailed telemetry enabled in both baseline and final binaries.
Spectral values are arithmetic means of two baseline and two final captures;
chained values use one detailed baseline and three final captures. They are
descriptive local measurements, not confidence intervals. Callback and recipe
durations are milliseconds; rasterization is microseconds per source operation.

| Graph | Voices | Callback before | Callback after | Recipe before | Recipe after | Raster before | Raster after |
|---|---:|---:|---:|---:|---:|---:|---:|
| Baroque Flute | 0 | 0.134 | 0.140 | 0 | 0 | 0 | 0 |
| Baroque Flute | 1 | 0.534 | 0.534 | 0.401 | 0.393 | 8.378 | 7.590 |
| Baroque Flute | 4 | 1.700 | 1.575 | 1.493 | 1.366 | 6.052 | 5.128 |
| Baroque Flute | 8 | 2.635 | 2.501 | 2.328 | 2.185 | 5.256 | 4.579 |
| African Horn | 0 | 0.128 | 0.121 | 0 | 0 | 0 | 0 |
| African Horn | 1 | 0.333 | 0.323 | 0.201 | 0.191 | 8.065 | 7.533 |
| African Horn | 4 | 0.964 | 0.940 | 0.755 | 0.739 | 5.521 | 5.340 |
| African Horn | 8 | 1.978 | 1.963 | 1.708 | 1.688 | 4.811 | 4.693 |

At eight voices, spectral rasterization falls from 5.165--5.347 to
4.543--4.615 microseconds/source: approximately **12.9%** using the two-run
means. Recipe time falls **6.1%**, and callback time **5.1%**. An earlier
provisional capture measured 3.880 microseconds/source, but is excluded from
this final-executable comparison; repeated captures support the smaller gain.
African Horn final rasterization spans 4.583--4.835 microseconds/source and
callbacks span 1.920--2.009 ms, overlapping the baseline. Its small mean changes
are within observed variability, so a reliable chained speedup is not established.

Operation counts establish the removed work independently of timing:

- Shared guide tests cover every resolution ratio 1--256 and prove zero runtime
  downsampling for prepared sizes. Unsupported sizes still use the original
  sampler. For an 8,192-sample guide, preparation stores 149 distinct products,
  45,203 floats (180,812 bytes), plus the fixed 257-entry offset table. This is
  per immutable guide snapshot in a prepared provider, not per voice. Consumers
  of that provider reuse it, but existing preparation creates separate providers
  for different Trimesh configurations and includes every graph guide. Memory
  therefore scales with guides times distinct providers. Cross-provider
  immutable-product sharing is a follow-up in `refactors.md`, not implemented.
- Full and point-only waveform tests produce the same number of waveform
  segments. Full preparation computes N integral segments; point-only computes
  zero. Final eight-voice telemetry reports roughly 7.89 million spectral
  segments plus 0.79 million time-source segments for Baroque, and 3.65--3.74
  million time-source segments for African Horn, with **zero integral segments**
  throughout. Capture totals vary slightly with callback count.
- Remaining waveform/slope work is still O(rendered samples), and mesh slicing
  retains its existing traversal complexity. There is no claim of incremental
  topology rendering or reduced asymptotic total source complexity.

Final artifacts:

- `/private/tmp/cycle-v2-source-final-spectral-{2,3}.json`
- `/private/tmp/cycle-v2-source-final-chained-{1,2,3}.json`
- `/private/tmp/cycle-v2-source-final-parity-report.json`

### Exact output and engineering verification

Deterministic one-second captures use 44.1 kHz, 512-sample blocks, two channels,
seed 12345, note 60 at velocity 0.8, and release at 700 ms. Baroque's baseline,
guide-only, and final WAV files compare byte-for-byte identically. African
Horn's current-preset baseline and final also compare byte-for-byte identically.
Its reused baseline path contained two appended RIFF files; compare the last
264,704 bytes with the final WAV, not the entire concatenated file. The capture
writer issue is recorded separately in `audio-bugs.md` and remains open.

- Release `CycleV2`: `cmake --build --preset standalone-release --target CycleV2
  --parallel 10` passes.
- Debug tests: `cmake --build --preset tests --target CycleV2_tests
  AmaranthLib_tests --parallel 10` passes.
- Shared `[rasterization],[guide][dsp]`: **24,444 assertions / 85 cases** pass.
- Cycle V2 performance, realtime, Trimesh DSP/guide-grid, and voice-time parity
  selection: **572 assertions / 26 cases** pass. Coverage includes telemetry
  on/off output parity and realtime allocation/locking guards.
- Final `ctest --test-dir build/tests -R 'Prepared guide samples|Point-only
  waveform|Realtime audio telemetry|Prepared realtime voice mixing'
  --output-on-failure`: **4/4 tests pass**.
- Final filtered fixture logs contain no assertions or errors.
- Production diff reviewed for shared authority, abstraction boundaries, and
  style. Integral preparation is one shared helper used by full and incremental
  bakes; no copied rasterization, graph lookup, new node-kind branch, allocation,
  or locking was added to rendering. Spectral capture metadata was extracted
  into its existing capture module, leaving the frame renderer smaller than
  at the starting commit. No transitional adapter or deletion target remains.
- `git diff --check` and modified-hot-path scalar-math checks pass. CLion's
  clang-tidy was attempted with the Release compilation database. After supplying
  the installed compiler resource directory, it still fails on the existing
  JUCE `AudioPluginInstance`/`AudioProcessor` constructor compatibility error.
  Available diagnostics were reviewed; Buffer-by-value suggestions are retained
  as the established non-owning view convention. This is not a clean full
  clang-tidy result. Log: `/private/tmp/cycle-v2-source-clang-tidy.log`.
  The dependency-free `SourceRenderPerformance.cpp` passes clang-tidy with
  explicit installed SDK/libc++ paths.

The broader shared suite also exposed an uninitialized terminal `Curve::curveRes`;
initializing it to zero preserves the existing parity assertion and sampled
output. Two existing Organ 2 parity fixtures now use the archived preset path.
Both incidental findings and their resolutions are recorded in `audio-bugs.md`.

### Remaining opportunities, not implemented

The source split makes morph resolution, gain, and stereo copying too small to
justify lifecycle-sensitive caching or a lazy-stereo representation in this
slice. Configuration/mesh-validity checks are O(1); ordinary harmonic positions
already reuse `LogRegions`. Guide preparation was the measured immutable work
worth sharing, without caching noise or mutable phase/lifecycle state.

Direct harmonic-only rasterization, prepared topology/frontiers, and incremental
curve transforms require a further shared-core design and evidence that they
preserve guide, interpolation, chaining, and random-consumption semantics.
Chained curve preparation remains material in the CPU sample; removing unused
integrals alone has not demonstrated a reliable wall-time gain there. None of
those algorithms was approximated or duplicated. FFT/IFFT, final lane mixing,
and graph add/multiply were left unchanged.

### Held forward spectra and identical inverse inputs

A time source reports whether it restored the preceding frame. Each operation
owns its output slots for the entire prepared plan, so a directly connected
FFT can keep its polar outputs on that signal. Source reset, frame-size
changes and fresh renders report a new frame. Computed inputs always run
their FFT. The inverse stage shares reconstruction only for bit-identical
retained bins on both channels, including DC and phase, with no pending
magnitude transfer. Both paths still emit channel-specific stage captures.

Seven alternating Release pairs per preset (8 voices, 256 samples, 48 kHz)
reduced median time per block from 239 to 212 µs for Saxophone 3, 219 to
210 for Bright Lead, 349 to 341 for Acoustic 2 and 219 to 214 for Padder.
Peak absolute error was below 1e-6 and callback guard counters stayed zero.

### Reusing harmonic brackets across sparse frames

The oscillator allocates one integer per possible harmonic per spectral
source during setup. For knot-only waveforms the shared sampler checks the
last left index against the current knot count, forward cursor, interval
order and half-open segment. A hit goes directly to the two current knots.
On a miss the original cursor advances and records the new index. A changed
pitch, mesh, note or frame size needs no cache clearing. The sampler reads
fresh heights and widths and retains the vector division and width floor.
Dense frames still read prepared slopes. The full X/Y bake remains in place
because evaluating a ramp at isolated indices can round differently from
the vector ramp and change the selected segment.

Across 1,000 captured frames each from Acoustic 2, Padder, Saxophone 3,
Bright Lead and Acid Stab, all 374,124 samples matched the cursor reference
bit for bit. Nine alternating Release graph pairs per preset (eight voices,
256 samples, 48 kHz) reduced median Acoustic 2 block time from 357 to 341 µs
and Padder from 223 to 219 µs. Other medians changed by at most 1.1%.
The independent Acid Stab processes still differed by up to 2.86e-6
as recorded in the [replay notes](audio-bugs.md).

## Sharing spectral transform storage across voices

Cycle 1 shares a transform bank between serial filter voices. In Cycle 2
GraphAudioExecutor already serializes work through its own block arena.
Give it a single bank with stable lifetime across executor moves. Grow it
only during preparation, retaining transforms needed by earlier regions.
Destroy it after the voices on execution reset. Remove renderer-owned banks.
Keep per-renderer frame limits, held slots, capture, phase and random state.
Independent executors must remain safe to run concurrently. Validate with
mixed frame sizes, interleaved held frames, independent concurrent renders,
whole-graph setup time, memory, callback tails and PCM comparisons.

GraphAudioExecutor.cpp grew from 1,327 to 1,332 lines. The extra lines
manage lifetime alongside the existing arena and voice map. The prepared
region factory still selects the strategy. SpectralFrameTransformStage
owns size selection and transform allocation. A chained-only executor can
own an empty stage. No transform is allocated on a note or frame boundary.
Parallel voice execution would require separate scratch for each worker.

### Release measurements against 576fde74

On Apple Silicon with Accelerate, alternate 15 fresh launches of each
build at 48 kHz. Time initial graph preparation after compilation and
record process peak RSS immediately afterwards. After 16 idle blocks,
play 81 eight-note chords at velocity 0.8, with four callbacks each and a
hard reset outside timing. Alternate roots 37 and 38 in pairs for 41 starts,
then step by fifths through 12 roots. Measure the first callback per start.
The setup, memory and cold first chord columns are medians. The remaining
columns cover all 1,215 starts in each build.

| Preset / frames | Setup ms | Peak MiB | First µs | p99 µs | Max µs | Misses |
| --- | --- | --- | --- | --- | --- | --- |
| Saxophone 3 / 16 | 17.71 → 4.82 | 73.9 → 56.4 | 539 → 476 | 520 → 504 | 783 → 826 | 144 → 91 |
| Saxophone 3 / 64 | 18.78 → 5.71 | 75.7 → 58.1 | 593 → 523 | 570 → 526 | 787 → 773 | 0 → 0 |
| Saxophone 3 / 256 | 22.22 → 9.45 | 82.5 → 64.8 | 885 → 914 | 874 → 1,039 | 1,227 → 5,110 | 0 → 0 |
| Acoustic 2 / 16 | 18.00 → 5.08 | 70.6 → 53.0 | 370 → 350 | 428 → 347 | 747 → 563 | 30 → 13 |
| Bright Lead / 16 | 19.93 → 6.52 | 91.0 → 73.3 | 381 → 406 | 431 → 474 | 794 → 824 | 52 → 66 |

Peak RSS includes backend storage and the rest of the process. All 15 cold
Saxophone 3 chords still missed the 333 µs deadline at 16 samples. At 32
samples after a graph replacement, misses rose from 1 to 4 with a 2,602 µs
maximum. A separate 31-pair check gave 5 → 0 misses after replacement and
16 → 16 for Bright Lead at 16. Saxophone 3 at 64 and 256 had no misses in
2,511 starts each, with maxima of 877 → 693 and 1,706 → 1,297 µs.
These offline wall times do not establish a live polyphony limit.

Five CycleBench graph repetitions per preset at 256 samples passed the
default audio tolerance on Saxophone 3, Acoustic 2, Bright Lead, Padder,
Baroque Flute and African Horn. Work counts matched and callback diagnostics
reported zero allocations, frees, locks or waits. In nine separate timing
pairs, median block time changed by −8.5% to +4.6% across presets. The
reliable gains are in preparation and memory. The repeated hard-reset
workload exposed [small PCM differences](audio-bugs.md#cycle-2-repeated-chord-replay).
