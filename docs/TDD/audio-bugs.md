# Audio Bug Notes

## P2: Organ presets lost their sound in migration from Cycle 1 to Cycle 2

Reported on 2026-12-28. The migrated organ family sounds different from
Cycle 1. The affected presets and first divergent stage still need confirmation.
Start with `cycle/content/presets/Organ4.cyc` and the shipped
`cycle-v2/content/presets/organ-4.cyclegraph`. Check source identities for
the archived organ graphs separately. Compare matched pitches, velocities,
morph controls and note lengths, first dry and then including effect tails.

The [Organ 2 parity investigation](cycle-v1-v2-audio-parity.md) covers a
specific reference graph and leaves full reverb output diagnostic. It does
not establish fidelity of the shipped family. Track this separately from
the Cycle 1 preset loading crash and the Curve endpoint assertions.

## DSP benchmark findings

See the [benchmark design](cycle-v2-dsp-benchmarks.md) for the verification workloads.

### Saxophone 3 note-start tail at 16 samples

In the 48 kHz Release [note-start replay](cycle-v2-realtime-note-on-envelope-preparation.md#release-measurements-against-35e222a4),
one eight-voice callback took 20.26 ms at start index 59 of an 81-start
sequence. The process reported zero minor faults on that call. Several
surrounding callbacks also ran long. A separate candidate-only replay of
16,056 changing chords peaked at 498 µs wall time and 488 µs thread time
with 37 deadline misses. The extreme outlier remains unexplained. Check
live scheduling and thread time before drawing a polyphony conclusion.

### Unison regression fixtures

The [spectral-frame], [oscillator-region], [realtime] and [realtime-safety]
filters still find silence in chained Wave Unison, Time Pan and the mixed
voice terminal through Global Input. All three use an empty WaveSource.
`Voice Context scratch matches direct attachments across spectral branches`
passes but logs two assertions at GraphAudioExecutor.cpp:1236 in isolation.

### Small cross-process graph replay differences

Seed 42, 48 kHz, 256 frames and up to eight notes produced differences up to
2.87e-6 in Acid Stab and 3.66e-7 in Acoustic 2 across independent launches
of the same Release worker. Track maxReplayPeak separately from A/B error.
Processor comparisons share a single PCM input across both workers.

A 16-sample Acoustic 2 retrigger replay at 48 kHz with seed 42, eight
simultaneous notes (37–44), 32 voice resets and 1,024 frames per reset
varied by up to 3.64e-6 over 16 launches of the same worker on c43f6195.
The envelope, FFT, payload and harmonic lookup stack showed the same
within-worker maximum. Cross-build comparisons ranged from bit-identical
to 3.64e-6. This workload exceeds the 1e-6 threshold on both builds.

### Gain automation depends on block partition

Against 8d3ab36f, `scripts/cycle-bench gain --quick` reports peak absolute differences
of 0.5722 left and 0.2117 right between 32 and 256 frames at 48 kHz with
identical parameter changes every 8192 frames. Static gain matches. Check the
block ramp contract in GainAudioProcessor before changing smoothing behavior.

## P2: IR imports cap source samples before canonical-rate conversion

Source review on 2026-10-21 confirms that
`ImpulseResponseResourcePreparation::prepare` calls the mature
`CycleDsp::irTrimmedSampleCount` before resampling to 44.1 kHz. That helper
retains at most 16,384 source samples: about 171 ms at 96 kHz and 42.7 ms at
384 kHz, although the canonical Size can represent about 371 ms. The same
100 ms resonant response therefore fits at 44.1/48/96 kHz but is truncated
when imported at 384 kHz.

Status: existing import-duration limitation, confirmed by source; no shared
trim policy changed in M11. Its supported-rate validation is not a guarantee
of equal maximum retained source duration. A follow-up should compare the
same physical response at high source rates and retain the mature audible-tail
criterion while applying the maximum duration in the canonical timebase.
The current reed body's 160 retained source samples are unaffected. See
[IR audio resources](cycle-v2-ir-audio-resources.md) for the separate resolved
playback-rate conversion and compiled-runtime coverage.

## P3: Disabled noisy Guides may retain generated noise (unconfirmed)

During the 2026-10-21 reed/aspiration authoring study, source review found that
`GuideCurveSnapshotProvider::addGuide` copies noise, vertical-offset and phase
parameters before its disabled-resource branch. That branch zeros only the
curve table, prepares it and still publishes the Guide slot. Both
`getTableValue` and `sampleDownAddNoise` then call `GuideCurveTableDsp` with the
retained parameters; the latter adds noise and vertical offset after reading
the zero table. `GuideCurveMeshPreparation` still applies the typed assignment
for this slot. Disabling a noisy Guide may therefore leave generated texture.

Status: unconfirmed by rendered app audio; no runtime policy changed. Reproduce
with a neutral flat component Guide at noise 1, disable it, then compare seeded
PCM against the same resource at enabled=true/noise=0. Also check a nonzero
vertical-offset resource. A focused provider/PCM test should establish the
intended enable contract before a fix. Current reed tonal ablations explicitly
set noise=0 on both `reedGrain` and `reedAspiration` and do not rely on the enable
flag. Investigation notes are in
`.context/sax-reed-proud/capabilities/README.md`.

## P3: Flat-curve persistence rounds sharp IR control coordinates

On 2026-10-21, the new IR import automation test imported a normalized 48 kHz
impulse with nonzero samples at indices 0 and 100, modelled it through the
existing fitter, saved it and reloaded without the source file. The rendered
128-sample kernel changes by less than 0.0002 absolute; one observed sample
changes by about 0.000093. The unsmoothed display curve's maximum change is
0.002058. Undo/redo of the same imported state is exact.

Source diagnosis: `GraphSerializer` writes ordinary scalar model coordinates
to five decimal places. Its shortest-round-trip float path recognizes Trimesh
vertices but does not include flat-curve vertices. The new importer uses the
existing curve and codec, rather than introducing this rounding behavior.

Status: open, low-level numerical drift; audible impact is not established.
Reproduce with `[ir-import-automation]` and compare the prepared kernel before
and after serialization. Assess longer/steeper curves before choosing a
serialization-precision change. The focused test bounds the actual kernel
error for its fixture and retains canonical content and exact undo/redo checks.

## P2: Unipolar sustain floor attenuates a measured release below half scale

On 2026-10-21, the layer-2 saxophone anchor in
`.context/sax-anchor-fit/iteration-07/tenor-anchor-layer-2.cyclegraph` matches
the reference body but its captured output drops roughly 6–8 dB immediately
after the selected 6.75-second note-off. The reference has a gradual tail.
The paired layer-3 anchor retains its release at 5.82 seconds. Raw audio and
comparison plots are in the same iteration directory.

Source review explains the difference: the layer-2 volume envelope has sustain
amplitude 0.22281961; shared `EnvelopeSustainPointPolicy` inserts a point just
after sustain with amplitude at least 0.5. Unipolar `EnvelopeReleasePolicy`
starts at that inserted point, and `EnvelopePlaybackEngine::beginRelease`
scales the following tail by sustain level divided by its sampled release
level. The predicted later-tail factor is 0.44563922 (−7.0203 dB). Layer 3's
sustain amplitude 0.7656227 exceeds the floor, so its scale remains one.
The inserted point may preserve the very first release sample while the later
authored tail acquires the lower scale.

Status: open; this is a suspicious interaction with an existing shared/legacy
guard, not a proposed policy removal. Reproduce with a focused envelope
contract before changing playback or compatibility. The content workaround
factors each anchor's gain so its sustain exceeds half scale, then recaptures
the endpoints/bridge. Queue item M08 records discovery and invariance criteria.

## P2: Long reference imports omit the tail without an explicit truncation flag

On 2026-10-21, preparation of the downloaded saxophone references found
`PitchedSample::load` limits decoding to 2,097,152 frames. This is about
47.55 seconds at 44.1 kHz and 43.69 seconds at 48 kHz, shorter than most of the
45.8–70.9-second Iowa scales and the supplied 594-second solo. The existing
reference export reports the decoded duration alongside the full source path,
without an explicit original-length/truncated field. This source-reviewed
limitation has not been reproduced by importing these long recordings; the
calibration deliberately uses short VCSL notes instead.

Status: open. Expose the bounded decode/source extent and support source-aware
region preparation before interpreting long-reference analysis as complete.
Host observation crops currently select cached analysis without retracking;
they do not recover the omitted tail. Source headers and lengths are recorded
in `.context/sax-reference-downloads/iowa/collection.json` and
`youtube/acquisition.json`. Region workflow requirements are in modelling
feature queue M02; this is separate from adding a second decoder or tracker.

## Investigation: Baroque offline audition ignores a first-pole change

During the 2026-10-22 live-authoring audit, loading
`content/presets/old/baroque-flute.cyclegraph` and setting all eight corners of
`timeLayer1` cube 0 to amplitude .15 published successfully but left the seeded
offline PCM identical. Repro: seed 7143, 44.1 kHz, 8192 frames, blocks of 173,
note 60 at velocity 100 on channel 1. The downstream spectral graph may explain
the lack of sensitivity; this has not been assigned to an engine defect.

The direct mesh-to-output regression does change PCM and restores it exactly
through undo/redo. Use that isolated path as the addressed-edit proof until the
factory graph's sensitivity is understood. This observation preceded the
isolated `TestLiveShapeAudio` regression; no factory content was changed.

## P2: Reference analysis exports Cycle note numbers under MIDI field names

On 2026-10-20, saxophone-pilot reference triage found
`ReferenceAutomation.cpp` exports `sample.fundNote` as `effectiveMidiNote` and
raw pitch-path values as `midiNote`. These use Cycle's convention, where
`NumberUtils::noteToFrequency` maps note 81 to 440 Hz. The audition diagnostic
`cycle_audio_diff.harmonic_profile` uses standard MIDI, where note 69 is 440 Hz.
The saved sax-growl analysis reports effective note 57 and period frequencies
near 109.878 Hz; copying that number into audition pitch would put harmonic
bands an octave too high. This is a metadata/convention boundary, not evidence
of failed tracking or altered synthesis.

Evidence: `.context/reference-study-first/analyses/000.json`, source
`cycle-v2/src/Reference/ReferenceAutomation.cpp`, and
`lib/src/Util/NumberUtils.h`. Status: open; make the exported convention explicit
and provide a canonical conversion before consumers treat these fields as
standard MIDI. The bounded pilot keeps pitch unspecified and uses unpitched
descriptors; tracker confidence is not substituted for an observed pitch label.

## P3: Rendered controller output differences slightly precede scheduled events

On 2026-10-20, the explained-exemplar suite compared held CC1=0 with a matching
performance changing CC1 at 200/450 ms. Notes, velocity, seed and render settings
match and every condition repeats exactly. At 44.1 kHz, `reed.cyclegraph` differs
in two stereo PCM samples before 200 ms: first frame 8808 (199.727891 ms),
worst error one 24-bit LSB (`1.1920928955078125e-7`). `warmth.cyclegraph` differs
in 35 samples: first frame 8743 (198.253968 ms), worst error `3.421306610107422e-5`.
Sat-bass/filter-saw prefixes are exact. All four 0–180 ms windows are exact.

A two-repeat negative control replaced only the moving CC1 events with unused
CC118, retaining initial CC1=0 and the entire schedule. It matches the held
baseline exactly, including full 0–200 ms prefixes and motion descriptors, on
all four presets. Thus these boundary differences accompany actual CC1 changes,
not generic unused-event schedule splitting. Cause remains unverified; inspect
control interpolation/oversampling separately without changing this content
slice's DSP. Source WAVs and full-prefix diagnostics are in
`.context/exemplars-verified/{reed,warmth}/baseline-renders` and `results.json`
in the exemplar worktree. Both conditions use matching executable/effective-graph
hashes. Current status: open. Response proof records a 20 ms boundary guard and
complete raw audio; no sample-exact controller-onset claim is made.

The saxophone pilot reproduces this boundary behavior for CC2 with
`saxophone-3.cyclegraph`: four stereo PCM samples differ before the 200 ms event,
first frame 8757 (198.571429 ms), worst error one 24-bit LSB. Its 0–180 ms prefix
is exact, and held output versus the same-time unused-CC118 schedule is exact.
The slower-peak candidate differs in five pre-event samples, first at
198.752834 ms, with the same one-LSB bound and exact 180 ms/control prefixes.
Full diagnostics remain in `.context/sax-pilot-first/results.json` and original
captures in its `baseline-renders/` and `candidate-renders/` folders; the
independent candidate check is `.context/sax-pilot-artifact-audit.json` in the
implementation worktree.

## Open: Ubuntu legacy BlockConvolver Dirac test loses about 0.1% per stage

During the 2026-10-11 Reverb kernel portability fix, the isolated
`ConvReverb Convolution Accuracy` test failed all 512 Dirac-response sample
checks on Ubuntu. Errors were approximately `0.000978` in the first stage and
`0.001957` in the second against a `0.0001` tolerance. The test does not use
random kernel generation, while the focused Reverb kernel tests and all 14
Cycle V2 Reverb tests pass. Artifact: `/tmp/convreverb-accuracy.log`. Status:
open; inspect IPP real-FFT convolution scaling separately.

## Open: Linux Cycle visual DSP logs a NaN assertion during preset startup

The same debug automation still logs `VisualDsp.cpp:73` from
`calcSpectrogram input postEnvCols` while the first preset is settling. The
application continues and the audio capture succeeds, but the assertion is
unrelated to the stale global mesh crash and remains open for a separate
visual DSP investigation. Repro artifact: `/tmp/cycle-agent-preset-switch-audio.stderr`.

## Open: five broad realtime test failures reproduce with original grid warmup

During the 2026-10-08 preset-load optimization, the broad
`[cycle-v2][audio-device][realtime]` filter failed in five cases: mixed voice
terminal peak, legacy volume-envelope clock, Astral preset load, audio
telemetry waveform segments, and global Delay tail. An isolated mixed-terminal
run also failed. Rebuilding the test binary with the original realtime
`prewarmTraversalGrid = true` behavior reproduced the same five failures; the
new preparation policy assertion then failed as expected. The two focused
Output-gain tests and the Trimesh diagnostic-grid parity test pass with the
optimized policy. Logs: `/tmp/cycle-realtime-tests.log` and
`/tmp/cycle-realtime-baseline-full.log`. Status: open; these failures predate
the warmup removal and should be diagnosed separately.

## Open phase velocity Spy failures

On 2026-12-13, `CycleV2_tests '[phase-velocity][spy]'` failed identically on
a clean Debug build of `2a8c7a55` and the sparse spectral sampling branch.
In `TestTrimeshPhaseVelocity.cpp`, the Bright Lead 6 C traversal produced
0.107929558 instead of 0.093539141 at line 295. The inverse FFT case at
line 311 could not load `phase-velocity-test.cyclegraph`, removed in
`9368dacf`. Check the traversal timing and replace the missing test fixture
separately from audio rendering optimizations.

Update 2026-12-25. Restoring the deleted graph as a test fixture fixes the
inverse FFT case. The same Bright Lead discrepancy persists with the graph
from the phase velocity implementation at `91615f4c`.

## Open: broad Cycle V2 spectral test filter has unrelated fixture failures

During the 2026-10-06 phase-velocity work, the broad
`[cycle-v2][runtime][oscillator-region][spectral-frame]` filter failed in 15
of 25 cases. Several fail at `TestSpectralAudioRegression.cpp:45` because a
named preset file is absent; `TestChainedOscillatorRegionRuntime.cpp:754`
also reports failed fixed-frame rasterization. The new focused velocity
runtime test passes. Status: open; identify current preset fixtures and
recheck the broader spectral baseline separately.

## Open: repeated in-process Brass graph renders can differ with one seed

During the 2026-09-17 Envelope guide parity audit, an experimental focused
`OfflineGraphAudioRenderer` test rendered the same compiled Brass Section graph
twice in one process with `randomSeed = 1129927500`. The assertion
`guided.channels == repeated.channels` failed in three of eight runs, although
separate-process app captures with that seed were byte-identical. The
experimental assertion was removed. Current status: open.
Check retained processor/global state before adding a same-process parity gate.

## Open: Full Cycle V2 suite retains broad preset and spectral failures

The 2026-09-15 `ctest --test-dir build/tests -j10 --output-on-failure`
run completed 1,065 tests with 1,025 passing and 40 failing. The failures are
outside the preview mod-wheel UI slice and include missing factory-fixture
loads, the existing African Horn canonical graph mismatch, Stengah/Astral/
Organ 2 spectral expectations, and several prepared-oscillator parity cases.
The new mod-wheel test and all six neighboring performance-keyboard/layout
tests pass in the same CTest discovery. Full output is in
`build/tests/Testing/Temporary/LastTest.log`.

On 2026-10-05, a broader `[browser],[sequence],[realtime],[favorites]` run
passed 61 of 68 tests. Seven existing realtime/executor tests failed in
telemetry, global delay, spectral output, or factory preset load assertions;
the same telemetry test fails alone. Several factory preset files are currently
deleted or edited in the workspace. The focused preview Stop tests and 34
browser/sequence/favorites cases pass. Log:
`/private/tmp/cycle-v2-focused-tests.txt`. Current status: open.

Current status: open; reconcile the active preset/audio work independently of
the presentation-only keyboard control.

## Open: spectral reference amplitude assertions no longer match output scaling

The full test suite on `cycle2/fix-audio-parity-2` fails the existing
`Spectral reference content remains harmonic after realtime reconstruction`
and `Exact-period spectral reconstruction repeats one stable cyclogram row`
checks. Their structural and cyclogram comparisons remain accurate, but the
fixed-frame fundamental is `0.00359–0.00542` and the exact-period fundamental
is `0.00717`, below the older absolute `0.1`/`0.22` thresholds. This is
unrelated to document declick: neither test graph contains the new declick
parameter or volume-envelope path. Reconcile the assertions with the current
Output gain/headroom contract without weakening their harmonic-ratio checks.

Current status: open; reproduced independently after the declick-focused tests
passed.

## P1: Spectral Voice Context Japan Drum is not bit-exact across host blocks

Status: open, discovered 2026-09-09 during factory preset no-op cleanup.

Promoting `japan-drum.cyclegraph` from an empty waveform mesh/FFT seed to direct
spectral Voice Context preserves the intended signal topology but exposes a
small host-block dependency in the prepared oscillator path. The existing
partition matrix fails for all four MIDI notes at 4096 samples; the maximum
left-channel differences are approximately `1.1e-8` to `3.0e-8`, while frame
counts and the shorter 1024-sample cases remain exact. A focused rerun produces
the same four failures. This contradicts the earlier byte-identical matrix
claim above and must be resolved at the existing prepared spectral oscillator
timing/rasterization boundary rather than by weakening the exact test.

Artifacts:

- `/private/tmp/cycle-v2-preset-cleanup-full-tests.log`
- `/private/tmp/cycle-v2-preset-cleanup-partition-rerun.log`

## Open: Cycle V2 tests cannot create IR fixtures in the default temp directory

Context:

- The complete `CycleV2_tests` run on 2026-09-05 failed both cases using
  `writeImpulseWave()` at `TestImpulseResponseResourcePreparation.cpp:47`
  because `File::createOutputStream()` returned null.
- The cable Pan presentation work does not alter IR resource preparation or
  temporary-file handling; all focused Pan tests pass.
- The failure reproduced in a focused `[ir-resource]` run on 2026-09-07 under
  the workspace sandbox, so it is not dependent on full-suite ordering.
- Full-suite log: `/private/tmp/cycle-v2-full-tests.log`.

Current status: open as a sandbox/test-fixture path issue. Give the fixture an
explicitly writable test root and retain the existing resource-preparation
contract.

## Open: Full library order corrupts rasterizer comparison curve resolution

Context:

- The complete `AmaranthLib_tests` run on 2026-08-28 failed
  `TestFXRasterizerPointSource.cpp:158` and `TestWaveformBake.cpp:116` through
  `RasterizerCompare.h:114`.
- The comparisons reported `curveRes` mismatches of `0 == 32` for curve 5 and
  `0 == 975335533` for curve 7. The latter value resembles uninitialized or
  corrupted state.
- Both cases pass independently with 262 and 1252 assertions. The failures are
  therefore full-suite-order dependent and are unrelated to the IR domain-axis
  change, which does not alter a rasterizer implementation.
- The failing full log is `/private/tmp/ir-ticks-lib-full-tests.txt`.

Current status: open; identify the preceding test or shared rasterizer state
that leaves `curveRes` uninitialized before restoring the full library gate.

## Open: Stengah phase-pan swap parity no longer matches the bundled preset

Context:

- The full `CycleV2_tests` run on 2026-08-04 failed
  `TestChainedOscillatorRegionRuntime.cpp:276` in `Stengah phase layer pans
  survive spectral materialization`.
- Swapping the two authored phase-layer pans produced an L2 channel mismatch of
  `1.810257196` rather than the required value below `1.0e-5`. After restoring
  pitch-log Trimesh sampling on 2026-08-09, the mismatch remains open but is
  reduced to `0.612827003`.
- The failure reproduces in isolation and is outside the spectral traversal
  column normalization changed for probe previews.

Current status: open; reconcile the bundled Stengah phase-layer state and
spectral materialization parity before restoring this full-suite gate.

## Open: Stengah preview omits the authored phase-layer probe

Context:

- The full Cycle V2 suite and a focused rerun on 2026-09-07 fail
  `Stengah scratch topology changes every authored source-layer traversal` at
  `TestGraphAudioExecutor.cpp:1800` because preview results do not contain
  authored probe `probe7`.
- The preceding runtime comparisons pass: scratch changes each expected
  traversal, and the two phase layers retain their opposite stereo channels.
- The migration work does not modify the protected bundled Stengah graph or
  probe-preview construction. Full-suite log:
  `/private/tmp/cycle-v2-full-tests.log`.

Current status: open; trace why `GraphPreviewExecutor` omits this connected
phase probe after successful audio execution before changing the preset or
preview expectations.

## Open: Cycle V1/V2 exact parity differs beyond live spectral refresh

Compare equivalent session controls, converted graphs and random seeds
before interpreting residuals. Subbass inherits startup morph controls.
Cycle 1 still exhibits intermittent startup variation. Imported presets
intentionally use Voice Context modulation instead of reproducing Cycle 1's
stuck envelope morph. See the September 2026 investigation in Git history.

The Filter Saw MIDI 48/frame 32 reconstructed-frame residual reached
`2.6e-7`. Pitch-clocked Hermite resampling accounts for most of the remaining
`5.6e-5` output residual. Evidence in
`/tmp/cycle-filter-saw-final-harmonic/comparison.json`.

Recheck 2026-09-15: the grouped `[oscillator-region]` run again fails
`Prepared spectral reconstruction retains the final active harmonic` because
the captured final magnitude is zero. The same run also contains missing
preset-fixture failures and the known split-block tolerance failure. The Spy
traversal fix does not alter `SpectralOscillatorFrameRenderer`, and its focused
PWM Lead regression passes; treat this as an open baseline audit rather than
changing the established harmonic contract. Command:
`build/tests/cycle-v2/CycleV2_tests "[oscillator-region]"`.

## Open: Guitar 3 G effects diverge after an equivalent voice output

Context:

- Guitar 3 G now matches Cycle 1 through magnitude and phase operands. With
  waveshaper, IR, EQ, and delay disabled, MIDI 48 is zero-lag at
  `0.9999999997` correlation with a unity gain fit and `2.4e-5` residual.
- Enabling only the authored 2x waveshaper originally lowered correlation to
  `0.98330` and raised residual to `0.1820`. Cycle V2 incorrectly shared one
  stateful oversampler across both channels; matching Cycle 1's per-channel
  ownership raises correlation to `0.999999945` with a `0.000332` residual.
- Adding the impulse response originally lowered correlation to `0.75736` and
  raised residual to `0.6530`. Cycle V2 also shared one stateful convolver across
  both channels; matching Cycle 1's per-channel ownership raises correlation to
  `0.9999724` with a `0.00743` residual and `+0.0226 dB` fit.
- Cycle 1 still fails fresh-process exact repeatability at tiny startup samples
  even when every effect is disabled. Pinning Accelerate to one thread makes the
  effect-free graph repeat exactly, localizing that variation to the inverse
  FFT. Disabling macOS's Nano allocator also makes five full-effect MIDI 36
  renders exact, but a later full matrix failed at MIDI 48. The difference is
  already present in the dry output before a Delay tap can return. Disabling
  Delay produced three exact repeats, but Delay is not yet identified as the
  source because its presence changes allocation layout before rendering.

Artifacts:

- `/tmp/cycle-guitar-no-effects-final/comparison.json`
- `/tmp/cycle-guitar-waveshaper-final/comparison.json`
- `/tmp/cycle-guitar-waveshaper-channel-state/comparison.json`
- `/tmp/cycle-guitar-waveshaper-ir-final/comparison.json`
- `/tmp/cycle-guitar-ir-channel-state/comparison.json`
- `/tmp/cycle-guitar-full-matrix/comparison.json`
- `/tmp/cycle-guitar-midi36-repeat-recheck/comparison.json`
- `/tmp/cycle-guitar-repeat-allocator/comparison.json`
- `/tmp/cycle-guitar-verified-allocator/comparison.json`
- `/tmp/cycle-guitar-repeat-no-delay/comparison.json`

Current status: material waveshaper and IR gaps addressed. Their smaller
numerical residuals remain open. EQ and delay add no material discrepancy, but
Cycle 1's intermittent full-effect repeatability still blocks fixture admission.

## P2: Grouped Waveshaper tests can lose the traversal grid

Context:

- A grouped `[waveshaper]` Cycle V2 run on 2026-09-12 failed
  `Stengah Waveshaper post gain changes stereo traversal and downstream audio`
  because `lowShape.traversalGrid.isValid()` was false (Catch seed
  `1509597871`).
- The Waveshaper editor layout regression passes in isolation and does not
  touch graph-audio traversal state.

Current status: open; reproduce the grouped ordering independently of the UI
layout work and isolate the missing preview traversal grid.

## P2: Astral realtime fixture still references the pre-migration preset path

Context:

- A fresh `standalone-debug` build on 2026-09-15 passed the focused prepared
  realtime suite (9 cases, 118 assertions), but the broader
  `[cycle-v2][audio-device][realtime]` run failed one of 16 cases at
  `TestRealtimeGraphRenderer.cpp:66` because `loaded.succeeded()` was false.
- `renderAstralRealtimeNote()` loads
  `cycle-v2/content/presets/astral.cyclegraph`, while the tracked legacy file is
  now `cycle-v2/content/presets/old/astral.cyclegraph` and the current variants
  have distinct names.
- The failure occurs during fixture loading before realtime rendering.

Current status: open; choose the intended Astral parity fixture and update the
test path without weakening its audio assertions.

## P2: Offline spectral parity fixtures have stale expectations and paths

On 2026-12-14, running `[spectral-frame],[spectral][transfer],[spectral][parity]`
on `c06c0e27` and the stereo frame optimization produced the same 12 failing
cases and assertions. They include absent presets, the Stengah pan edit, the
time-raster secondary value, a zero final harmonic, and the default Trimesh
returning no fixed frame or audible Unison output. The split-block comparison
passes before the nonzero-output assertion fails.

Context:

- On 2026-09-15, `Offline spectral capture records equivalent harmonic
  boundaries` produced a time-raster secondary value of `0.225972116` instead
  of the asserted `0.7148094`. The failure reproduces with block-time spectral
  transfer resolution restored, so it is independent of prepared transfer
  binding. The older value is also discussed in the open same-clock spectral
  residual investigation above.
- `Offline guide seed controls spectral oscillator noise deterministically`
  fails while loading `content/presets/sitar.cyclegraph`; that file now lives
  at `content/presets/old/sitar.cyclegraph`, alongside distinct current Sitar
  variants.

Current status: open; reconcile the time-raster assertion with the current
frontier contract and choose the intended Sitar fixture before updating its
path.

Update 2026-09-15: a broad randomized runtime batch (seed `1479899913`) also
failed `Spectral frame refresh count is independent of Unison order` for the
64-sample partition: maximum difference `0.023058094` exceeded the existing
`0.02` tolerance. Focused realtime executor and prepared-context tests pass;
retain this as an open oscillator-region partition/parity issue.

On 2026-10-25, `[reference],[spectral]` again reports the same secondary value
`0.225972116` versus `0.7148094`, absent spectral-reference/Sitar presets and the
pitch-independent spectral-control fixture load failure. The run has twelve
failing cases including the existing mesh-preview fixtures; the fourteen focused
reference cases and direct signal display mapping checks pass. Evidence:
`.context/reference-spectrum-tests.log`. No audio/runtime preset files are changed
by the reference analysis work.

## P2: Shared-library spectral capture tests cannot write temporary artifacts

Context:

- A 2026-09-16 full `AmaranthLib_tests` run failed all three
  `SpectralStageCaptureRecorder::write` cases because the recorder returned
  false for the JUCE temporary file. The failures reproduce in isolation and
  occur before any payload assertion.
- The same run also failed existing Settings and Multisample tests while
  opening temporary files, indicating a common test-environment or temporary
  file setup issue rather than the pitch-independent compositor.

Current status: open; inspect the temporary-file paths and returned recorder
error under the standalone-debug test environment. The focused shared-DSP
fixed-time compositor suite passes 91 assertions.

## P2: Offline Voice Context octave test references a missing preset

Context: On 2026-09-16, `CycleV2_tests '[voice-context]'` passed 32 cases and
failed `Compiled Voice Context octave reaches the oscillator region` at
`TestOfflineGraphAudioRenderer.cpp:28` (`REQUIRE(loaded.succeeded())`). Its
`spectralReferencePlan()` loads `content/presets/spectral-reference.cyclegraph`,
which is absent from this checkout. The focused Voice Context editor test
passes 61 assertions.

Current status: open; restore the reference fixture or update that test to use
the intended maintained preset.

The 2026-10-11 Voice Context regression run also found that `Guitar 3 G uses
implicit Voice Context Envelope modulation` stops at
`TestGraphAudioExecutor.cpp:1176` because
`content/presets/guitar-3-g.cyclegraph` is absent. This is another missing
audio-test fixture; current status: open.

## P2: Broad Cycle V2 test run reaches a failed oscillator region render

During the 2026-09-17 master merge, the full `CycleV2_tests` binary emitted
`JUCE Assertion failure in GraphAudioExecutor.cpp:1069` (`jassert(rendered)`)
immediately before `Scratch Envelope drives every attached Trimesh from one
prepared trajectory` failed with `blockDifference == 0`. The complete log is
`/tmp/cycle-merge-tests.log`; an independent editor UI repair CTest run also
emitted the assertion (`/tmp/cycle-v2-ui-ctest.log`). The merge run had 38
failing cases, including the previously documented stale fixture paths and
offline spectral assertion.
The focused fixed-time, keyboard, and preview-mod-wheel suites pass. Current
status: open; isolate the region failure and distinguish it from the unrelated
fixture failures before changing audio behavior or test expectations.
The 2026-09-18 `CycleV2_tests '[trimesh]'` run reproduced the scratch-envelope
failure and also found zero traversal difference for `magnitudeLayer1` in the
Stengah scratch-topology case. Log: `/tmp/cycle-v2-trimesh-tests.txt`.

Update 2026-09-18: the workspace visual-hierarchy verification run completed
with 787 of 826 cases passing and 39 failures in the same preset-fixture and
audio/spectral groups. Its focused UI suite passed 117 assertions in nine
cases. The preset working tree was already modified and was left untouched.

Update 2026-09-20: the Curves-shelf verification run completed with 807 of 847
cases passing and 40 failures in the same documented missing/modified preset,
offline spectral, and prepared-runtime groups. The focused Guide dock and
inline-browser suites passed 123 assertions in eight cases. No DSP or preset
production path was changed, and the existing preset working-tree edits were
left untouched.

Update 2026-09-20: the scalar-surface material verification run completed with
1,130 of 1,172 cases passing. After rebuilding the one changed profile test,
the surface-material and Trimesh profile suites pass; the remaining failures
are in the same documented missing/modified preset, offline spectral, and
prepared-runtime groups. No audio or preset production behavior changed.

## P3: Broad preset-tag suite includes seven legacy parity failures

On 2026-09-20, the broad Cycle V2 Catch2 filter `[cycle-v2][preset]` passed 20
of 27 cases and exposed seven failures outside the preset-browser work: missing
archived preset fixtures, two preset deserialization failures, a Stengah phase
pan edit rejection, a one-sample frontier mismatch, and an unchanged magnitude
layer where the test expected a difference. Log:
`/private/tmp/cycle-v2-preset-broad-tests.log`.

Current status: open; the exact presentation, preview, async-browser, and probe
suites pass and none of these broad-suite cases were changed.

Update 2026-10-01: `[cycle-v2][preset]` passed 31 of 39 cases after adding MIDI
preview phrase tests. Eight failures remain in the same missing archived preset,
deserialization, spectral frontier, pan edit, and traversal/probe parity areas;
the detailed run is `/tmp/cycle-v2-all-preset-tests.txt`. A JSON comparison
against `HEAD` confirmed that the 249 edited factory files changed only their
new presentation sequence (plus the presentation wrapper for `empty`), leaving
all node, edge, and DSP content intact. Status: open.

## P2: Stengah probe test expects absent probe identifiers

Context: On 2026-09-20, the broad `[cycle-v2][probe]` run failed
`Stengah probes reflect an asynchronous Waveshaper curve edit at the correct
taps` because `findProbePreview(..., "probe2")` found no result. The focused
test reproduces the failure, and the current
`cycle-v2/content/presets/stengah.cyclegraph` contains no `probe2` identifier.
The indexed presentation-facts query, presentation, and ordinary probe tests
pass; no probe behavior or preset was changed in that refactor.

Current status: open; reconcile the test's `probe2`/`probe5` expectations with
the maintained Stengah preset before changing runtime behavior.

## P2: Broad Spy filter exposes preview and missing-preset expectations

On 2026-10-09, `CycleV2_tests '[cycle-v2][probe]' -r compact` passed 43 of
46 cases. `TestGraphRuntime.cpp:461` captured identical zero Spy values at
different preview Mod Wheel settings, and `TestGraphRuntime.cpp:501` expected
`probe` in `honerism-3.cyclegraph` but found none. The scratch-cable preview
failure at `TestNodeCanvasAuthoring.cpp:232` is already tracked in
`docs/TDD/ui-bugs.md`. Log: `/tmp/spy-broad-tests.log`. Focused Spy card
capture, display-domain persistence, and output visibility tests pass.
Status: open; reconcile these fixture and preview expectations independently
of Spy card presentation.


## Open: legacy scratch ControlSignal and strict pitch-guide comparison fixtures

During mesh dimensionality verification on 2026-10-20, the case
`Scratch Envelope drives every attached Trimesh from one prepared trajectory`
still reports `blockDifference == 0` with explicitly restored 3D Trimeshes and
2D authored scratch geometry. Its mesh operands resolve through ControlSignal;
`TrimeshMorphResolver::domainFor` accepts TimeSignal/spectral domains only
(the same boundary exists in HEAD). Inspect the older fixture's materialization
boundary separately; do not treat this result as native audio acceptance.
The preset case `Pitch Envelope Guide phase is distinct per Unison lane and
stable per note seed` also reports a strict `first == legacyValues` mismatch.
This run has not established whether that failure predates this change.
Evidence: `.context/dimensions-tests.log`, `.context/dimensions-regression.log`.
Focused guided migration through sustain/release and reduced interpolation
parity pass independently in TestMeshDimensionality.cpp.

## Playback cursor verification: existing runtime fixture failures

2026-10-24: the broad cursor/envelope/probe/realtime filter passed 169/185 cases.
One sustain-only traversal expectation needed updating for the new release
contract. The other 15 failures all reproduced after linking the original HEAD
DSP/preview implementations listed in `ui-bugs.md` against the same test harness.
Runtime failures include empty demo-mesh signal/telemetry expectations, Icycle's
hard-coded pitch frontier, attached/unattached scratch differences, and missing
Astral, Guitar 3 G, and pitch-independent preset fixtures. No incidental app
crash was observed. Exact cases and assertions: `.context/baseline/cases.json`
and `.context/baseline/results.xml`. The focused cursor, envelope lifecycle,
Guide-noise and realtime allocation/lock contracts pass separately.

2026-11-07 mainline merge verification: the broader 137-case MIDI/cursor/realtime
selection passes 130 cases. Its seven failures are the same telemetry-segment,
Astral load, missing pitch-independent preset, mixed-terminal peak, legacy
volume-clock, global Delay tail and shared spectral Unison signal fixtures.
Relinking the exact unmodified origin/master RealtimeGraphRenderer against the
same harness reproduces all seven at the same assertions; the merged renderer
was then restored and rebuilt. Logs: `.context/merge-mainline/tests.log` and
`.context/merge-mainline/baseline-tests.log`. These failures predate the cursor
clock reconciliation and do not justify changing synthesis during this merge.

## Open: empty Guide fixtures emit SignalBuffer assertions in passing tests

2026-10-25: the focused `[detail],[release-timing]` selection passes all twelve
cases but logs three `SignalBuffer.h:123` assertions after empty
`CycleV2GuidePreparationRasterizer` meshes. These are incidental to Spy header
painting; no app assertion or crash was observed in the isolated annotation
fixture. Evidence: `.context/spy-adsr-tests.log`. Investigate empty Guide input
materialization separately from the passing release-duration assertions.

## DAW startup device discovery

One debug session on 2026-12-22 logged CoreMIDI error 580 and two
juce_CoreMidi_mac.mm:595 assertions before the first plugin loaded.
Project reopen and offline render continued. The DAW now creates its audio
device manager on first live play or audition so editing and offline work do
not initiate host device discovery. The OS error may recur on a live device.

## Happy Arp preset checks

During the native host test migration, one isolated SimpleBass render of
MIDI 28 after project reload returned zero peak and RMS with no reported
errors. That run omitted CC 1 and rendered 2.25 seconds at 48 kHz with
512-sample blocks. The same setup also produced audio on a separate run.
The original 0.75-beat probe with CC 1 starting at 12 passed on repeat.
The cause of the silent render is unconfirmed.

The supplied terminal trace finished loading BrightLead6c and continued
logging modulation. It contained no assertion. Live changes to BrightLead6c
and BrightLead7 kept the transport and master signal active in both sections
of the revised project. The reported full dropout remains unconfirmed.

## Strata effect chain verification on macOS

- With Chorus in the six-insert chain, the same VisualDsp.cpp:75 assertion
  appeared during `python3 scripts/check_effects.py --chain` (postEnvCols,
  column 18, row 254, key 60). Both sample rates rendered finite audio.
  The four Chorus-only renders from an audio track had no assertion.
  The six-voice Dense Ensemble chain reproduced it at column 274, row 254,
  key 60, and again with pitch spread at column 2, row 300, key 60.
  Both sample rates still rendered finite audio.

- The existing Cycle visual NaN assertion also occurred in a debug Strata run
  of `python3 scripts/check_effects.py --chain`. VisualDsp.cpp:75 reported
  `calcSpectrogram input postEnvCols`, column 33, row 178, key 60. Both WAV
  renders had zero non-finite samples.
- On 2026-12-28 adding the five inserts one at a time after loading Cycle
  and then saving, reopening and rendering sometimes gave only the noise
  floor. This occurred with OohAah (peak 8.6e-18) and SimpleBass (3.0e-18).
  The silence persisted with all inserts bypassed. Saved instrument and
  effect blobs matched a good run byte for byte. Six Cycle solo reloads
  and the ping through the inserts on all ten Distortion programs worked.
  The cause remains unknown. The hosted check now creates the routing in
  one batch and requires RMS above 1e-5 both wet and bypassed. Three fresh
  sessions produced identical readings at both rates. Opening the saved
  demo directly in eight fresh hosts also gave consistent output. The
  VisualDsp.cpp:75 assertion occurred on both successful and silent runs
  and once with Cycle alone (column 9, row 105, key 60).

### Cycle 1 offline Acoustic2 repeated stops

On f46c1513 with the new Cycle1Bench workload, retaining all preset effects
and the preset gain instead of the dry setup gave minima below -600 after 64
hard chord resets (48 kHz, 256 frames, eight notes). Two seeded launches
differed by up to 0.046. Dry voices at gain 0.1 were repeatable. Cause and
live applicability unknown. A prototype harness also crashed when it treated
the IR and waveshaper panels as GuilessEffect. The driver now uses their actual
panel types.

### Cycle 1 dry replay has two repeatable variants

The unoptimized 1e067d97 Cycle1Bench produced two distinct complete Acoustic2
renders over 16 fresh processes with identical seeds, 256 frames and eight
voices. The largest difference was 0.0007281. Both versions reproduced both
outputs in the 11-pair run. At one voice the first 11 pairs missed one
reference variant and failed the comparison. Across 25 pairs both binaries
produced both variants and every candidate matched a complete reference.
The source of variation is unresolved. Retain the within-build differences
and use independent launches when testing for new output differences.

### Cycle 2 repeated chord replay

Across 32 launches per build of the [eight-note stress workload](cycle-v2-oscillator-region-performance.md#release-measurements-against-576fde74),
peak absolute differences against 576fde74 reached 1.55e-6 on Saxophone 3
at 256 frames and 1.34e-6 on Bright Lead at 16, above the ordinary graph
check's 1e-6 tolerance. Both peaks also occurred between repeated launches
of the shared FFT build. The corresponding baseline spreads were 5.96e-7
and 4.77e-7. Some complete captures had no identical baseline counterpart.
Setting VECLIB_MAXIMUM_THREADS=1 or MallocNanoZone=0 did not eliminate it.

A diagnostic binary prepared both private and common banks in the same
order and varied only which bank handled transforms. For Saxophone 3
(16/64/256), Bright Lead and Acoustic 2 (16), every shared render matched
a complete private render byte for byte across 20 pairs per case. This
points to allocation layout as a factor. The exact cause remains open.
