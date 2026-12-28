# Cycle V2 Realtime Note-On Envelope Preparation

## Status

Implemented on 2026-09-10.

## Decision

Cycle V2 must resolve a note's routed envelope cross-section synchronously
at the note-on sample offset. An exact prepared match can supply the result. Voice activation must not wait for a worker or
begin with a persistent/base-morph envelope while note-specific preparation is
pending.

The synchronous path must be lock-free, allocation-free, and bounded by
capacity established before the graph generation is accepted for audio. This
TDD governs initial note-on preparation. Authoring edits and graph compilation
remain non-realtime, and active-note live morph adoption remains governed by
`cycle-v2-dynamic-envelope-modulation.md`.

## Authoritative Behavior

Cycle 1 establishes the audible contract:

- `SynthAudioSource::processBlock()` calls `Synthesiser::renderNextBlock()` on
  the audio callback;
- JUCE dispatches a note-on to `SynthesizerVoice::startNote()` at its sample
  offset;
- `startNote()` routes key and inverse velocity into smoothed targets, then
  calls `initialiseEnvMeshes()` before rendering the note;
- `initialiseEnvMeshes()` materializes every active volume, pitch, and scratch
  envelope; and
- `SynthesizerVoice::updateSmoothedParameters()` is empty, so the current
  red/blue values consumed by rasterization remain at their initialized zero.

The legacy repository performs the same sequence with direct
`calcCrossPoints()` calls. Imported factory graphs preserve Cycle 1's audible
zero cross-section explicitly. Newly authored V2 Envelopes retain the intended
routed-value semantics and synchronous note-on timing defined by this TDD.
Cycle 1's mutex acquisition, UI-owned modulation routing, mutable mesh access,
empty smoothing update, and allocation-capable rasterizer call are
implementation defects and must not be copied.

The mature behavior to reuse unchanged is held in the shared rasterization
pipeline:

- `TrilinearMeshSlicer` for the red/blue mesh cross-section;
- intercept reduction, ordering, degeneracy, and padding policies;
- envelope marker and sustain/loop policies;
- curve preparation and waveform baking policies;
- guide-curve deformation, scaling, and deterministic seed behavior; and
- `EnvelopePlaybackEngine` for note, sustain, loop, and release lifecycle.

No Cycle V2 node-local version of those algorithms is permitted.

## Problem

`EnvelopeSignalProcessor` currently owns an immutable base preparation. At
note-on it reads routed red/blue controls and publishes a request to the
non-realtime preparation exchange. The voice has already started by the time
that result can be serviced and adopted. A note whose key or velocity changes
its envelope cross-section therefore emits initial audio from the authored
base morph.

Guitar 3 G originally appeared to demonstrate a static-envelope discrepancy,
but the `dynamic=false` flag concerns the time/yellow dimension. Cycle V2
Envelope has no time/yellow modulation port and already fixes that coordinate
to zero during preparation. Its red/blue inputs remain routed normally; the
converter must not replace them with explicit constants. Delaying a note until
the requested result is
ready would make scheduling latency dependent on worker timing and is outside
the product contract.

Calling the existing `EnvRasterizer::renderWaveformOnly()` from the callback is
also unacceptable. Its general-purpose data structures can resize, and the
legacy call chain can acquire UI/modulation locks. Exact parity therefore
requires an extracted realtime materialization core rather than reuse of the
legacy orchestration.

## Target Design

Preparation is split into a non-realtime plan and a realtime materialization:

```text
Envelope mesh + authored policy + guide-curve snapshot
        |
        | graph-generation preparation, non-realtime
        v
RealtimeEnvelopePlan
  immutable topology and policy inputs
  exact required workspace capacities
  no UI/model ownership
        |
        | note-on effective red/blue + deterministic voice seeds
        | synchronous, at the MIDI sample offset
        v
RealtimeEnvelopeMaterializer
  shared mature slicing/policy core
  voice-owned fixed-capacity workspace
        |
        v
PreparedEnvelopePlaybackView -> EnvelopePlaybackEngine::noteOn()
```

The accepted graph generation owns an immutable `RealtimeEnvelopePlan` for
each envelope configuration. Each prepared voice owns independent workspace
and result storage sized for that plan. Note-on supplies only scalar routed
controls, lifecycle identity, and already-derived deterministic seeds.

The materializer writes into the inactive side of a voice-local double buffer.
Only after successful completion does it swap the active prepared view and
start/reset envelope playback. No partially written result is observable.
Because note-on and voice rendering occur serially on the same audio callback,
this swap needs no mutex or cross-thread publication primitive.

### Capacity Contract

Graph-generation preparation calculates and validates upper bounds for:

- sliced intercept and reduction storage;
- display/render padding and envelope curves;
- baked waveform samples and loop representation;
- guide-curve regions and offset seeds; and
- any ordering or policy scratch storage.

Voice-pool preparation allocates those capacities before the generation is
published to audio. A configuration whose requirements exceed supported hard
limits fails generation preparation with a diagnostic; the previous complete
generation remains active. The callback must never grow a container, allocate
overflow storage, truncate geometry, use a lower-resolution approximation, or
defer activation.

Capacity is a property of the immutable plan, not a guessed per-note maximum.
Normal note-on work is bounded by that accepted plan's declared topology and
waveform limits.

### Shared Rasterization Core

Existing rasterization policies currently accept owning vectors and mutable
`EnvRasterizer` state. Where those interfaces permit implicit growth, extract
storage-neutral operations that accept caller-provided bounded spans or a
fixed-capacity writer. `EnvRasterizer` must call the extracted core for its
ordinary non-realtime/UI use; the realtime materializer calls the same core
with voice-owned storage.

The extraction may translate storage, request, and result views. It must not
copy interpolation, curve, topology, marker, guide, or waveform-baking logic.
The stable end state is one behavioral core with two storage/lifecycle hosts,
not a permanent parity implementation beside `EnvRasterizer`.

### Event Ordering

For a note-on at offset `k` within a host block:

1. render prior active voices through sample `k - 1`;
2. resolve that voice's key, velocity, and connected absolute red/blue inputs;
3. materialize each required initial envelope into its prepared voice storage;
4. initialize playback against those completed views; and
5. render the new voice beginning at sample `k`.

The effective morph is not smoothed from the authored base value at note-on.
It is the routed value at the event boundary, matching Cycle 1. An unconnected
axis uses its authored base value. Note-off, loop, release, and traversal rules
remain those of the shared playback engine.

## Thread And Ownership Boundaries

The non-realtime preparation owner may:

- snapshot graph/model geometry and guide curves;
- calculate capacity requirements and reject unsupported configurations;
- allocate immutable plans and per-voice workspace; and
- initialize shared lookup tables before audio begins.

The audio callback may:

- read the adopted immutable plan;
- write only the selected voice's preallocated inactive workspace;
- run the bounded shared materialization core; and
- swap that voice's active result before rendering its first sample.

The audio callback may not:

- acquire a mutex or call UI/model code;
- allocate, resize, destroy shared ownership, or initialize global tables;
- read a mutable `Mesh`, `NodeGraph`, or guide-curve provider;
- compile or publish a graph/configuration;
- wait for non-realtime work; or
- emit base-morph audio as a fallback for a routed note.

## Realtime Complexity

Let `C` be the number of cubes in the accepted envelope plan, `I` its maximum
cross-section intercept count, and `W` its maximum baked waveform length.
Note-on materialization is bounded by the mature pipeline's equivalent of
`O(C + I log I + W)`, using fixed-capacity storage. There is no dependence on
host block size, worker scheduling, UI state, or prior request backlog.

The implementation must instrument elapsed preparation work and capacity high-
water marks in tests. A hard realtime duration cannot be guaranteed on every
host, but accepted plans must have explicit finite bounds and must not contain
unbounded retry or dynamic-growth paths.

## Failure Semantics

Capacity or topology failure belongs to non-realtime graph preparation. Once a
generation is adopted, note-on materialization is expected to succeed for
every valid morph in `[0, 1]`.

An invariant violation discovered on the callback must fail closed: report it
through preallocated diagnostics and keep the affected voice silent. It must
not run an allocating fallback, activate late, or use the wrong cross-section.
Tests must make this path unreachable for every accepted plan.

## Semantic Tests

### First-Sample Parity

- Guitar 3 G at MIDI 48 produces the Cycle 1 scratch coordinate at frame zero,
  including the existing `0.00553` diagnostic point.
- Multiple notes with different key and velocity values each use their routed
  cross-section on their first rendered sample.
- A note-on at a nonzero block offset changes output exactly at that offset;
  host block partitioning does not change the rendered bytes.
- Unconnected red or blue axes use their authored values independently.
- Repeated identical notes with fixed seeds produce byte-identical envelope
  buffers and deterministic final audio.

### Mature-Core Equivalence

- Across boundary and interior red/blue values, the realtime materializer and
  `EnvRasterizer` produce identical intercepts, marker indices, loop metadata,
  waveform sizes, and waveform bytes from the same immutable input.
- Fixtures cover volume, pitch, scratch, sustain/release, loops, guide curves,
  logarithmic/bipolar scaling, degenerate slices, and low-resolution curves.
- Empty or unsampleable envelopes preserve existing neutral/silence semantics.

### Realtime Boundary

- Instrumented note-on processing performs zero heap allocations and zero
  mutex acquisitions.
- Note-on performs no graph/model/UI access, shared-pointer destruction, table
  initialization, snapshot publication, or non-realtime service call.
- Accepted maximum-capacity fixtures do not resize and report bounded high-
  water marks.
- Oversized configurations are rejected before publication; no voice can reach
  an overflow fallback.

### Lifecycle

- Playback starts only after the routed result is complete, without additional
  sample latency.
- Note-off, release normalization, looping, retrigger, and declick behavior are
  unchanged after adopting the per-note result.
- Polyphonic simultaneous note-ons use isolated workspaces and do not alter one
  another's prepared results.

## Implementation Slices

1. Characterize current and legacy Cycle 1 note-on ordering and add the Guitar
   3 G first-sample regression before changing production behavior.
2. Inventory every allocation, resize, lock, mutable owner, and static lazy
   initialization reached by `EnvRasterizer::renderWaveformOnly()`.
3. Extract storage-neutral shared rasterization operations from the mature
   policies. Keep `EnvRasterizer` on that core and prove byte equivalence.
4. Introduce immutable `RealtimeEnvelopePlan`, exact capacity calculation, and
   generation-rejection diagnostics.
5. Add per-voice preallocated double-buffered workspace during ordinary voice-
   pool preparation.
6. Materialize the routed initial envelope synchronously at the note-on event
   boundary and remove the note-on request/adoption transition.
7. Add realtime instrumentation, maximum-capacity, polyphony, block-split, and
   end-to-end Cycle 1/Cycle V2 parity tests.
8. Delete note-start compatibility state from
   `EnvelopePreparationExchange`; retain only pieces justified by the separate
   future live-adoption contract.

## Expected Production Change

Expected new or substantially changed production code:

- a shared bounded envelope materialization core and storage/result views in
  `lib/src/Curve/Rasterization/`;
- immutable plan and capacity types near Cycle V2 envelope configuration;
- voice-owned workspace preparation in the existing prepared-generation/voice
  lifecycle; and
- narrow note-on orchestration changes in `EnvelopeSignalProcessor` and its
  caller.

The expected production change is approximately 500-900 lines plus focused
tests, with the largest algorithmic change in the shared rasterization library.
Repeated rasterization policy code, a large `NodeKind` switch, or substantial
algorithmic growth inside `EnvelopeSignalProcessor` is evidence that the
design has been violated and requires review.

## Deletion Targets

- Note-on use of `LatestEnvelopePreparationRequest` and
  `PreparedEnvelopeExchange`.
- The adoption transition used solely to mask a late initial morph result.
- Any test that blesses base-morph output before routed preparation arrives.
- Any direct Cycle V2 copy of shared mesh slicing or envelope preparation.

The exchange may remain for a later active-note live-adoption policy only if
that responsibility is explicit and no note-start behavior depends on it.

## Completion Criteria

- The first sample of every accepted note uses the routed key/velocity/control
  envelope cross-section at that MIDI event's sample offset.
- Voice activation is never delayed for envelope preparation.
- Note-on materialization is allocation-free, lock-free, capacity-bounded, and
  independent of non-realtime scheduling.
- Cycle 1 and Cycle V2 exercise one shared rasterization behavior rather than
  parallel implementations.
- Capacity overflow is rejected before a graph generation reaches audio.
- Mature loop, sustain, release, scaling, guide-curve, and deterministic seed
  semantics remain intact.
- Guitar 3 G advances past the documented scratch-envelope mismatch and can be
  used to attribute the next parity discrepancy.
- All deletion targets are complete, and the implementation review records
  production diff size, largest files, new type branches, extracted mature
  sources, realtime instrumentation, and focused parity evidence.

## Implementation Review

The completed production change adds 646 lines and removes 463 lines across
the shared rasterization host, Cycle V2 envelope orchestration, and the Guitar
3 G conversion boundary, including deletion of the 243-line worker preparation
exchange. The largest new file is `EnvelopeMaterialization.cpp` at 379 lines;
the largest edited production file is `EnvelopeSignalProcessor.cpp`, which is
93 lines smaller after deleting the worker request/adoption and transition
path. No `NodeKind` branch was added.

The extracted shared behavior remains in `TrilinearMeshSlicer`, the intercept,
marker, sustain, padding, resolution, curve-preparation, waveform-bake, guide,
and playback policies. `EnvRasterizer` and `RealtimeEnvelopeMaterializer` now
call the same materialization function. The realtime host owns two prepared
result slots, reserves the accepted plan's intercept, curve, guide-region,
colour-point, and waveform capacities before audio, and swaps only after a
complete successful bake. Diagnostics record attempts, failures, elapsed
nanoseconds, and capacity high-water marks.

Focused evidence covers byte-identical mature-host/realtime intercepts,
curves, loop metadata, and waveform samples; capacity rejection; exact
nonzero-offset activation; independently authored input fallback; voice-state
isolation; and zero callback allocations and mutex acquisitions. The earlier
Guitar 3 G result attributed `dynamic=false` to red/blue morph pinning and is
superseded: Envelope fixes only its non-grammatical time/yellow coordinate to
zero and continues to consume red/blue modulation. Audio-parity measurements
depending on the synthetic 0/0 red/blue inputs were repeated and exposed an
open mismatch recorded in `audio-bugs.md`.

### Repeated note starts

Reuse a successful preparation only for the same resolved morph in the current
configuration. A retrigger still advances the cycle-envelope generation and
starts playback at the new note offset. First use, changed coordinates and
configuration replacement retain the existing preparation path.

In a local Release replay of 6,144 eight-note starts per preset (MIDI 37–44,
16 samples at 48 kHz, warmed voices), median / p99 callback times in µs were
342 / 416 → 165 / 207 for Saxophone 3, 187 / 254 → 177 / 241 for Acoustic 2
and 172 / 244 → 156 / 172 for Bright Lead. Misses varied between runs,
including 7 on Bright Lead and 11 on Saxophone 3 after reuse. These are
retrigger measurements and give no bound on a cold start.

### Cold starts and returning to a previous morph

A fresh graph reserves two materialization slots per envelope. On macOS the
first writes to that storage and to the spectral frame buffers incurred
hundreds of minor page faults on a simultaneous eight-note start. The first
pitch change could pay a second time when writing the inactive slot.

- During preparation, use the authored display and loop sizes to touch both
  slots' intercepts, curve storage and waveform pages. Clear their logical
  contents before playback. The first note still resolves its own inputs at
  the event offset. A larger slice may touch more pages.
- Keep both completed slices within one immutable plan. The active slice
  handles a direct repeat. A matching inactive slice can be staged without
  another bake, with the same joint adoption of display and cycle results.
  A failed replacement invalidates that slot. Preparing a new configuration
  invalidates both. A third distinct morph replaces the inactive slice.
- Playback uses point samples and slopes. Omit integral areas in the realtime
  plan. Matching low-resolution curve halves use the existing blend with a
  fixed count and stride. Mixed resolutions retain the general path.
- Spectral operations keep their slot identities and pack channels at the
  current frame size. A size change forces time sources to refresh before
  their FFT can use the new layout. Prepare the first 2,048 samples per
  channel in aggregate and retain capacity for larger frames. Frame scratch
  is initialized during graph setup. Note-on performs no warmup render.

The two slots retain the existing waveform capacity. Costs include a morph
key per slot and more resident pages per graph. Cache hits still advance the
generation on retrigger. The preparation attempt counter measures actual
bakes. Tests exercise 32 distinct live morph changes and another 32 returns
to the last two positions across eight voices.

#### Release measurements against 35e222a4

An offline worker prepared a graph at 48 kHz, ran 16 idle callbacks and
timed the renderer on 81 successive starts with four callbacks per start.
It reset voices between starts. Eight notes at velocity 0.8 began at MIDI
37–44. After direct repeats and alternating one-semitone shifts, the last 40
chords cycled through 12 roots in steps of five semitones. Runs alternated
build order. The timed call excluded graph preparation and voice reset.

Across 96 paired fresh launches of Saxophone 3 with a 16-sample block, median
first-chord time fell from 823 to 547 µs and median minor faults from 328 to
17. The first pitch change fell from 446 to 367 µs and 103 faults to zero.
A return to the previous morph fell from 307 to 148 µs. Median preparation
rose from 16.04 to 16.60 ms and peak process memory at setup from 64.6 to
73.0 MiB. These are process measurements on one Mac.

The 333 µs deadline still failed on every first chord. Overall onset misses
fell from 448 to 341 of 7,776, while p99.9 rose from 942 to 1,356 µs. The
12-root sequence improved in median time from 291 to 279 µs but had 126
misses versus 103, including a 20.26 ms outlier. Keep that tail in the
results. At 32 samples after replacing a playing graph, 16 paired launches
had first-chord medians of 772 and 520 µs, with misses falling from 16 to
zero. At 64 samples both builds met every measured first-chord deadline.

The onset replays and four warmed graph presets had peak absolute audio
error below 1e-6 per channel and zero detected callback allocations, frees,
locks or waits. These stress workloads do not establish live device limits.

### Exact key positions for dense pitch envelopes

On 88ae4395 a diagnostic eight-note Saxophone 3 start at 16 samples and
48 kHz spent 186 µs in pitch envelopes and 182 µs in the oscillator regions.
A 104-cube pitch mesh builds 109 display curves and 93 loop curves for
each voice. The default envelope routes select normalized key and a
controller at rest.

RealtimeGraphRenderer prepares one shared bank in its private plan before
voice setup. The bank covers MIDI 20–127 at zero controller input for the
first eligible two-dimensional pitch envelope. The 32–128 cube range is
a cost policy. Smaller meshes are cheaper to bake on demand and the upper
bound limits setup work and memory. Eligibility requires low resolution,
key and controller routing and no separate cycle guide. Preview and graph
compilation do no extra baking. Preview and realtime preparation use the
same compiled modulation source lookup.

PreparedKeyEnvelopes uses the ordinary materializer and reuses curve storage
between keys. Each entry retains the intercepts, loop markers and display
and loop waveforms. The rounded table index is only a candidate. All three
resolved coordinates must match exactly, including after a live change.
The existing materializer handles every miss. The voice still owns its
playback cursor, release, generation and two dynamic slots. Replacing
the configuration drops the borrowed entry before the next render.

Two other first writes occurred once per voice. Touch the first event in
each reserved queue at renderer construction and the ordinary waveform
prefix when growing trilinear storage. Leave the larger guide reservation
untouched beyond that prefix. RealtimeGraphRenderer.cpp grew from 833 to
839 lines for lifecycle wiring. The bank owns selection and construction,
and the shared rasterizer owns waveform storage.

#### Release measurements against 88ae4395

Use the same 81-start workload above at 48 kHz. The table shows 32
alternating fresh process pairs on Apple Silicon, Saxophone 3 with eight
voices at 16 samples. Time the first callback of each onset, excluding
reset and preparation. The deadline is 333 µs.

| Measurement | Before | After |
| --- | ---: | ---: |
| Median graph setup | 4.62 ms | 6.54 ms |
| Median peak process RSS after setup | 56.3 MiB | 60.8 MiB |
| Median minor faults on first chord | 16 | 0 |
| Median first chord | 510 µs | 337 µs |
| First chord misses | 32/32 | 20/32 |
| Median changing chord in 12-root sequence | 265 µs | 148 µs |
| p99 across 2,592 onsets | 482 µs | 312 µs |
| Maximum across 2,592 onsets | 787 µs | 472 µs |
| Total misses | 93 | 21 |

Two earlier runs before the independent release-boundary fix show the
scheduling sensitivity. In 64 pairs the median first chord fell from 456
to 297 µs, first misses from 64 to 14 and total misses from 125 to 36 of
5,184. Under heavier load in the initial 25 pairs both builds missed every
first chord. Total misses fell from 952 to 522 of 2,025 but the maximum
rose from 3.36 to 3.85 ms. First-chord reliability remains open.

At 32 samples after a graph swap, 25 pairs had one miss before and none
after. At 64 samples both had zero misses and median first chord fell from
571 to 367 µs. Acoustic 2 and Bright Lead at 16 samples still had 23 and
19 misses respectively in both builds. They gain no equivalent key bank.

The final 16-sample paired peak PCM difference was 4.18e-7 or less. An
earlier wider run reproduced the [known stress replay differences](audio-bugs.md#cycle-2-repeated-chord-replay)
at 256 samples on Saxophone 3 and 16 on Bright Lead. Five standard
CycleBench graph repetitions on each of the six presets passed the default
tolerance with matching work counts. No callback allocations, frees,
locks or waits were detected. Tests compare every supported key's display
and loop samples and slopes exactly, including transitions back to dynamic
rendering, offset notes, release and configuration replacement.
