# Audio Bug Notes

## Cycle 2 Voice Context Pitch leaves the rendered note unchanged

2027-01-02, standalone debug, `cycle-v2/resources/fft-sawtooth.cyclegraph`.
Render MIDI 60 at velocity 0.8 for 480 ms at 44.1 kHz, stereo, 256 frames,
seed 12345. Click `voiceContextEditor.pitch` at (0.97, 0.5) and repeat.
The readout moves from 0 to 12 semis. Both raw float renders are identical
(RMS 0.463098). Setting Pitch back to 0 and Octave to 1 changes the render
(RMS 0.462365). The same slider test on Baroque Flute also gives
identical audio at 0 and 12 semis. GraphCompiler sets pitchSemitones,
but GraphAudioExecutor takes the oscillator region’s note offset from
octave alone.

## Inlay debug session buffer assertion

On 2027-01-02 the log from the interactive Strata session launched by
`scripts/run_inlay.py` with the plugin-debug builds contained 1,040
`Buffer.h:165` assertions after opening Inlay. This is the size precondition
in `Buffer::withSize`. The triggering action, file and caller are unknown.
The debug import and playback suite and the synthetic chromatic folder
did not reproduce it. Capture a stack at the assertion on recurrence.

## Cycle 2 utility resets changed releasing voices (fixed)

Crosslight at 96 BPM, 48 kHz, 512 frames. Hold MIDI note 50 for 7.75 beats
with a per-note offset of −0.34 on a 0.55 voice gain source at the end.
The host reset at note-off raised gain during the tail even when playing
that note alone. Holding the final utility offsets reduced the first 80 ms
peak below 48 Hz from −41 to −67 dBFS in the isolated render. Channel reuse
and shared CC changes are covered by the modulation release test.

The same release in the full chord shows a short burst below the lowest
harmonic in build 4838. The burst disappears in build 4839.

![Crosslight at note-off before and after holding per-note offsets](figures/cycle-v2-expression-release.png)

## Cycle 2 spectral oscillator images on Basic Lead

At `4e5f9f13`, open factory `pwm-2` or `res-lead`, expand
`factory-basic-lead` with `exportPatternSchedule` and pass its events to
`captureAudio` for 4000 ms (native rate, block 256, voiceDurationSeconds 0,
randomSeed 34). At 48 kHz each preset produced identical WAV bytes with
Voice oversampling set to 1x, 2x and 8x. GraphCompiler read the setting,
but the spectral playback path ignored it.

To isolate G4, disable delay and pitchEnvelope1 and set PWM unison order
to 1. Measure the left channel from 1.10 to 1.38 s with a coherent-gain
corrected Blackman-Harris window. The following peaks move with sample
rate while their source harmonics stay put.

| Preset | Source | Image at 44.1 kHz | Image at 48 kHz | Level at 48 kHz |
| --- | ---: | ---: | ---: | ---: |
| pwm-2 | H42, 16464 Hz | 10388 Hz | 14288 Hz | −56.5 dBFS |
| res-lead | H27, 10584 Hz | 4508 Hz | 8408 Hz | −60.1 dBFS |

SpectralOscillatorRegionRuntime used 128 samples per G4 frame at both
rates. FixedTimeCyclicFrameCompositor (PWM) and Resampling::resample
(Res Lead) both used six-point Hermite interpolation. Its first image
folds to `abs(sampleRate - (128 - h) * f0)`. Predicted image levels
relative to H42 and H27 are −18.9 and −37.8 dB. Both match within 0.2 dB.
At 96 kHz the frame doubles to 256 samples and the old 48 kHz peaks
fall to −85 and −111 dBFS at those frequencies. These measurements
isolate the mechanism. Audibility in the full mix is unverified.

### Cycle 2 fix and retest

At Voice 2× the new 256-sample G4 reconstruction and 16-tap periodic sinc
reader reduced the measured 48 kHz peaks at 14,288 Hz to −89.0 dBFS
(PWM-2) and at 8,408 Hz to −110.3 dBFS (Res Lead). The source harmonics
changed by less than 1 dB. These numbers describe individual frequencies
in the isolated render. The preceding D♯4 release also has a harmonic near
8,400 Hz until about 1.16 s. Playback at 1×, 2× and 8× now produces distinct
files for each factory preset. At unity output gain PWM-2 peaks at 1.002
at 8× on this pattern. Leave headroom for fixed-point listening captures.

### Remaining C5 brightness and PWM sidebands at b898e631

Render both presets with Voice 4× using the same block size, seed and
voice duration as above. Set output gain to 0.65. Play notes 60, 67, 72
and 79 at velocity 110 for 940 ms each, with 1,300 ms between onsets.
Compare 48 kHz with a 192 kHz render low-pass filtered and decimated to
48 kHz (SciPy resample_poly, Kaiser β 12). Keep effects on. Measure the
fraction of stereo STFT power above 8 kHz during C5 (2.60–3.54 s,
50 ms Blackman-Harris windows, 5 ms hop, omit 40 ms at each end).

| Preset | 48 kHz | 192 kHz downsampled | 48 kHz, magnitude range 0.70 → 0.55 |
| --- | ---: | ---: | ---: |
| pwm-2 | 20.4% | 20.3% | 5.8% |
| res-lead | 33.8% | 33.7% | 6.3% |

A single C5 capture near 300 ms shows the filter multiplying PWM H30
by 10.74 (frame 225) and Res Lead H21 by 14.97 (frame 157). The boost
already exists before the inverse FFT. Changing range alters the patch.
These percentages measure brightness and cannot identify aliasing alone.

For a separate PWM check disable delay and pitchEnvelope1, set unison
order to one and play C5 alone. Sum stereo STFT power below 19 kHz more
than 115 Hz from the nearest multiple of 523.251 Hz, relative to all
power. Use 4,096-sample Blackman-Harris windows at 48 kHz, 8,192-point
FFT, 240-sample hop and omit 12 frames at each end of the held note.

| Voice | 64-sample updates | 16-sample updates |
| --- | ---: | ---: |
| 4× | −36.1 dB | −39.2 dB |
| 8× | −37.4 dB | −45.4 dB |

Matching the time raster length and updates per second at 192 kHz
(quarter the Voice factor and four times the update interval in samples)
reproduced all four results within 0.2 dB. With scratchEnvelope1 also
disabled, the 48 kHz 4× / 64-sample result falls below −85 dB. Moving
PWM creates real sidebands too. Further work should separate motion
from control-rate images before changing the playback filter or defaults.

### PWM-2 sidebands below the fundamental

Using the four-note sequence above, keep Voice at 4× and disable only
the delay. At 48 kHz the factory 64-sample interval gives 750 updates/s.
Measure the left channel from 100 to 840 ms after note-on using the
coherent-gain-corrected Blackman-Harris window and 1 Hz FFT spacing.
The peak near 298 Hz on C5 measures −91.7 dBFS. G5 has a peak near
31 Hz at −103.2 dBFS. Audibility at original levels remains unverified.

Disable pitchEnvelope1 and set Unison order to one to track the tones.
At 44,100, 46,080, 48,000 and 49,280 Hz the C5 peaks are 357, 326,
296 and 276 Hz. G5 gives 95, 64, 34 and 14 Hz. All agree within 1 Hz
with the difference between sampleRate / 64 and C5 H2 or G5 H1.

Two isolated builds kept the original modulation and changed one variable
at a time. Refreshing the time source every spectral update reduced the
peak within 286–306 Hz on C5 by 15.8 dB. Replacing the raised cosine
with a linear fade reduced it by 1.4 dB. G5 already refreshes every
64 samples. Its 24–44 Hz peak dropped by 12.4 dB with the linear fade.
These results concern individual bands. Any refresh policy change needs
to preserve the first-cycle behavior documented in
[pitch-independent spectral control](pitch-independent-spectral-frame-control.md).

### PWM-2 frame blend comparison

Use the same dry four-note sequence with the factory pitch envelope and
Unison. At the 64-sample interval, measure RMS from 30 through 400 Hz in
the left channel. Average power over 100 ms Blackman-Harris windows centered
100–840 ms after note-on, with a 5 ms hop and 9,600-point FFT at 48 kHz.

| Frame blend | C5 | G5 |
| --- | ---: | ---: |
| Raised cosine | −86.7 dBFS | −97.0 dBFS |
| Catmull-Rom | −85.8 dBFS | −102.7 dBFS |
| Cubic B-spline | −89.6 dBFS | −111.7 dBFS |

All four raised-cosine interval renders match the original WAV bytes.
B-spline reduced energy most on G5. The C5 peak within 286–306 Hz fell
only 3.9 dB. The blend leaves the time-source refresh clock unchanged.
These measurements include all signal in the band and cannot establish
how much of it is audible or caused by aliasing.

### Existing runtime test failures

The `[voice-context][scratch]` selection fails the same six of eleven
cases on the pre-existing December 31 test binary and with frame blending
enabled. Four GraphCompiler cases fail scratch inheritance or attachment
checks, GraphEditor fails inherited scratch lookup and NodeCanvasQueryModel
fails the inherited hover text check.


At f35a7da0, CycleV2_tests with
`[runtime],[oscillator-region],[spectral-frame],[oversampling],[offline-audio]`
and seed 1681161874 had 14 failing cases (17 assertions) across
TestGraphRuntime, TestGraphAudioExecutor, TestGraphPreviewExecutor and
TestNodePreviewProcessor. Examples include a final trace node of
`globalOutput` versus `out`, silent traversal grids and preview pixels.
These failures predate the oscillator playback changes.

## Strata VST3 reopen fixture compared the wrong capture (fixed)

On 2026-12-29 the standalone `[plugin-host]` test with a debug CycleV2
bundle failed the project comparison after reopen. The only differences
were the two `savedBuild` records written by `Engine::rememberBuilds` at
save. Compare the reopened score with the archive including provenance,
and the musical content with the pre-save score. The two-instance recall
and render test then passed at both sample rates.

## P2: Strata can export silence with the FL Studio AU

Reproduced on macOS with FL Studio 2026 on 2026-12-29. Scan
`AudioUnit:Synths/aumu,BNDL,FLAU` and load it on an instrument track.
The AU looked up `FLEngine_x64.dylib` and `../Resources/FL` relative to
the process working directory. A normal repository launch failed to link
the engine. FL also changed directory when opening a generator.

With those paths resolved via temporary links, a saved Sytrus Glass
project reopened and played MIDI channel 1 through the stereo master.
`renderAudio` created a second instance and reported success with zero
peak and RMS. Making the engine visible in the changed directory also
elicited FL's warning that another instance was open. A separate process
running only Strata's Render missed the first 3.9–8.5 seconds on two runs.
Waiting 1.6 seconds before processing yielded audio from 11 ms onward.
On the first three-part routing trial, tearing down the AU and creating
its replacement in the same process closed the Strata agent socket.
Retaining the live node across edits and bouncing in a fresh process
with a two-second startup delay yielded audio at 11 ms for both projects.
The delay is empirical. The macOS plugin helper now owns the private
resource layout for playback and offline export. Verified Three Glass
from a regular Strata launch. See `strata-plugin-hosting.md` for checks.

## P2: Organ presets sound different after migration from Cycle 1 to Cycle 2

Reported on 2026-12-28. The migrated organ family sounds different from
Cycle 1. The affected presets and first divergent stage still need confirmation.
Start with `cycle/content/presets/Organ4.cyc` and the shipped
`cycle-v2/content/presets/organ-4.cyclegraph`. Check source identities for
the archived organ graphs separately. Compare matched pitches, velocities,
morph controls and note lengths, first dry and then including effect tails.

The factory four-note probe measured Organ4 at +2.65 dBFS in Cycle 1 and
+2.64 dBFS in Cycle 2 before clipping. Similar peaks leave timbre unresolved.

For Guide comparisons use the frozen `tests/fixtures/presets/organ.cyclegraph`
from `bb9574c1` under Cycle 2. It has five Guides including guide5 on the
Red field of magnitudeLayer1 cube 3. The archived `old/organ.cyclegraph`
has three Guides and lacks that assignment. Verify each graph's source
before attributing audible differences to the migration.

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

### Organ 2 and Icycle sensitivity to offline block size

Changing only the offline request block size in the Organ 2 and Icycle
frame-32 tests also exposed existing partition sensitivity under
`LegacyInternal44100` at 48 kHz. With either renderer, Organ 2 lane 2
starts at 10,412 with 256 or 193 samples per block and 10,411 with 512.
Icycle keeps the same frontier but its first left sample changes at 193
versus 512 (0.257 vs 0.263 with the previous renderer, 0.119 vs 0.113
with Harmonic). This is separate from the prepared oscillator matrix.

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

## Known limitation: Unipolar sustain below half scale attenuates the release

The layer-2 saxophone anchor loses about 7 dB after note-off at sustain
0.22281961. A shared policy test confirms the 0.5 release entry floor and
the resulting tail scale of 0.44563922. Layer 3 at 0.7656227 retains unity
scale. To preserve the authored tail, keep sustain at or above 0.5 and
apply the remaining gain downstream. See [M08](cycle-v2-preset-modelling-feature-queue.md#m08--gain-factoring-changes-release-shape-below-the-sustain-floor)
for the compatibility decision and capture details.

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

## Open: repeated in-process Brass graph renders can differ with one seed

During the 2026-09-17 Envelope guide parity audit, an experimental focused
`OfflineGraphAudioRenderer` test rendered the same compiled Brass Section graph
twice in one process with `randomSeed = 1129927500`. The assertion
`guided.channels == repeated.channels` failed in three of eight runs, although
separate-process app captures with that seed were byte-identical. The
experimental assertion was removed. Current status: open.
Check retained processor/global state before adding a same-process parity gate.

## Open: Full Cycle 2 preset and spectral baseline

The September 2026 full CTest run had 40 failures in 1,065 cases, including
the African Horn canonical graph mismatch and Organ 2 spectral expectations.
The magnitude mode review reproduced the same 21 failures as `bacd4ce1` in
the graph, preset and spectral selection. These include guide and scratch
routing, stale port counts and preset fixtures. The canonical JSON check now
reaches `default.cyclegraph` before failing on both revisions.
Recheck the full suite after the move to frozen audio inputs. The narrower
[replay and authoring checks](playback-and-authoring-reliability.md#verification)
cover selected runtime paths.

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

## Playback cursor fixture follow-up

The 2026-10-24 run reported a hard-coded Icycle pitch frontier and a missing
pitch-independent preset. Check against the frozen inputs before changing
audio behavior. Historical cases are in `.context/baseline/cases.json`.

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

## Offline replay

### Factory chord headroom and migration outliers

The [factory level sweep](../cycle-dsp-benchmarks.md#factory-preset-levels)
on 2026-12-28 found four-note peaks above unity in 226/275 playable Cycle 1
presets and 185/218 Cycle 2 presets. Median peaks were +4.62 and +4.54 dBFS
respectively. Review output headroom in both engines. Cycle 2 Spank You
peaked at +27.20 dBFS before clipping. Bright Lead 8 exceeded unity in
48.6% of frames including release. Cycle 1 Rift did so in 72.8%.

Of 212 playable name matches, 17 rose and eight fell by at least 6 dB.
Check source identity, gain and effects on Astral2b (+16.13 dB), SpankYou
(+13.67 dB), PanFlute (−11.41 dB) and BrightLead7 (−10.29 dB) first.

### Cycle 2 spectral peaks before Gain

Using the same schedule, 20 of 218 playable graphs have Gain at or below
−12 dB. Eight reach −18 dB or lower. All eight already exceed +15 dBFS
at the rendered IFFT node on MIDI 60 alone. Inspect time-domain samples
separately from spectral coefficients.

In a diagnostic Release render of bright-lead-6-b, the time frame before
FFT peaked at 1.00, the reconstructed frame at 23.48 and the rendered IFFT
node at 21.42. Changing only magnitudeLayer1 range from 0.8 to 0.5 on a
copy reduced the node peak to 3.17. This changes spectral shape. The
[paired frame audit](cycle-v1-v2-audio-parity.md#factory-magnitude-transfer-and-reconstruction-audit)
confirmed high reconstruction levels in both versions for this patch.

New Cycle 1 imports preserve Spectrum mode when removing the first Add
against silence. Previously ported patches retain their saved sound. Review
the 13 affected presets for gain and polarity before changing their first
magnitude layer to Spectrum. On Astral 2b at MIDI 60, the reconstructed peak
fell from 26.73 to 1.92 in a temporary transfer test, close to Cycle 1's
1.88. Piano 3 and Cerebrate still have large output residuals.

### Cycle 2 output preview and final peak can disagree

The default Output Spy and live Gain meter tap the signal before trailing
EQ, delay, compression and reverb. The preview uses a separate render.
The meter samples block peaks and tops out at unity. On the four-note
probe, Icycle 3 reached +11.22 dBFS at Gain and −9.36 dBFS after the
effects. Honerism 3 went from −4.77 to +0.81 dBFS across delay. Fourteen
graphs crossed unity downstream while their Gain tap stayed below unity.
Distinguish this tap from the final output before clipping when auditing.

### Cycle 2 disabled Unison can retain the full audible layout

Render copies of bright-lead-6-b with `CycleBench levels` on MIDI 60.
Setting the attached Unison node's `enabled` to false produced byte-identical
stereo PCM to the enabled control. Removing its configuration attachment
changed the audio. Check the lane layout passed to the spectral runtime
in PreparedOscillatorRegion against the bypass check in
OscillatorRegionTraversalRenderer before using bypass for level comparisons.

### Cycle 1 Acoustic2 chord headroom

The [offline preset mix replay](cycle-1-dsp-replay.md#preset-mix-replay)
still exceeds unity before output limiting. Eight notes at 48 kHz and 256
frames peak at 3.80 with effects and 3.72 without reverb at the authored gain.
Check gain staging and live output separately. The earlier accumulating
negative offset was eliminated in this replay.

In the separate held-chord sweep, Acoustic2 measured −0.83 dBFS with four
notes and +4.40 dBFS with eight. Cycle 2 measured −1.43 and +3.55 dBFS.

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

### Strata playback of PWM Lead with Cycle 1

The user reported clicks and modulation that did not follow the Cycle 2
preview. Reproduce in Strata at 140 BPM with the 173 notes and eight CC1
points embedded in `cycle-v2/content/presets/pwm-lead.cyclegraph` at
0d400d74. Use separate 64-beat MIDI and modulation clips on channel 1,
Cycle 1 VST3's factory `PwmLead` at −12 dB track gain, and start at beat 0.
The original project used the pre-d095855c plugin (2,082 parameters).

- Clicks remain open. At 48 kHz and 512 frames the offline render peaked at
  0.654 without clipping. Single-sample jumps of 0.144, 0.157 and 0.191
  occurred at 1.503083, 24.003083 and 25.503083 seconds, each about 3 ms
  after a simultaneous note-off and note-on. A 0.162 jump at 24.109250
  followed note 36 starting without a simultaneous release. These are
  inspection points. The source of the transients is unconfirmed.
- The reported modulation mismatch needs a live check. In offline renders
  of the first eight beats, holding CC1 at 0 versus 127 changed stereo RMS
  from 0.0572 to 0.1420. Repeating CC1 at 0 reproduced the samples exactly.
  A separate CC1 ramp from 0 at beat 2 to 127 at beat 4 first diverged
  from the flat 0 render at 0.873 s (ramp starts at 0.857 s). MIDI CC1
  reaches the offline instrument. This check does not establish live
  control feedback or a match to the Cycle 2 patch.

For comparison, loading the actual graph into the d095855c Cycle 2 VST3
at −1 dB track gain gave jumps below 0.037 in the same four 1 ms windows.
The CC1 sweep reproduced the preview's rise and fall in high frequencies.
Two offline passes differed (stereo RMS difference 0.020). Holding CC1 at
123 instead increased the difference to 0.122. The source of the smaller
pass-to-pass variation is unknown.

## P2: An older Cycle 2 VST3 can silently retain Ooh Aah on state restore

On 2026-12-29 in Strata, open a project with the Dec 28 workspace release
CycleV2.vst3 and a version 1 component state containing the current format 10
simple-bass graph. inspectProject returned no errors. Saving again yielded
the default Ooh Aah title and patch. The same state with the Dec 29 published
plug-in restored simple-bass. The older build restored format 7 synpluck.
This was a cross-build state test, not a failure with the current published
build. Surface failed graph loads to the host or editor so an apparently
successful bounce cannot quietly substitute an instrument.

## Strata playback overloads on Afterglow

On 2026-12-29, play the 108-bar Afterglow Strata arrangement at 128 BPM
using the published Cycle 2 and Amaranth effects. Timed a private Release
host on macOS with live Core Audio, 44.1 kHz, 128 frames, no UI, output
cleared after processing. One pass per condition, 69,768 blocks per pass.
These are elapsed times, including scheduling and timing overhead.

- Full mix averaged 21.8% of the 2.902 ms block budget. Six measured blocks
  ran long, all coincident with device overloads. Core Audio reported 12
  overloads. JUCE added the six callback overruns to display 18.
- Every device increment followed the same phase of an eight-block cycle.
  Across those 12 blocks, Porcelain and Reverse light reverbs averaged
  0.705 and 0.493 ms. Horizon and Afterglow Cycle 2 took 0.627 and 0.490 ms.
  Peak was 3.470 ms at 86.140 s. Both convolution tails cost more every
  fourth block, consistent with the 512-frame head in effects/Reverb.cpp.
- Bypassing just those two inserts dropped P99 from 1.937 to 1.525 ms.
  Three device overloads remained near 165–173 s, with the largest single
  node time in Cycle 2. Separate profiling is needed to distinguish voice
  processing from thread interruptions. Compare aligned tail processing and
  Cycle 2 work bursts before changing DSP. Keep the device and callback
  counters separate when reporting incidents.

### Afterglow follow-up with shared convolution

A second instrumented host measured both audio-thread CPU and elapsed
time over 69,768 callbacks per build at the original 128 frames. Mean
thread CPU as a fraction of one deadline fell from 3.28% to 0.81% for
Porcelain Reverb, 2.61% to 0.27% for Reverse light Reverb and 6.91% to
5.89% for the complete Horizon synth. P99 elapsed mix time was 2.593 ms
before and 1.061 ms after. The optimized pass peaked at 1.573 ms and had
no device overloads. Background compilation was heavier during this
baseline, which had 601 device overloads versus 12 in the earlier run.
Use the [isolated comparisons](effects.md#reverb-verification) to estimate
the DSP savings. The live passes cannot isolate scheduling differences.

## Fixed: hidden dimensions allocated in prepared voice rendering

Giving the two-cube allocation test in TestVoiceRasterizer.cpp three hidden
dimensions exposed two heap allocations in the ordinary render even after
removing the request copy. TrilinearMeshSlicer copied the dimensions vector
once per cube before checking whether depth projection was enabled. Disabled
projection now skips setup. Both ordinary and chained renders borrow the
request and scope the instrumentation pointer to the bake.

## Fixed: imported Sytrus drops notes on unpopulated MIDI channels

A two-entry Bells rack with one linked wheel played a staggered pair when
only the first note had pitch expression. Adding expression to the second
note sent its entire gate to empty channel 3. A solo FL AU render lost
the second attack and its 357 Hz component even before the bend started.
The same render restored that attack when overflow returned to the
ordinary track channel. See `strata-flp.md` for the routing policy.

## Rail bend development build

A Debug run of the prepared voice allocation test asserted at VoicePolicies.h:38
and segfaulted after the voice context header changed during compilation.
Relinking against the rebuilt library cleared it. Both straight and bent cases
passed. Check for mixed objects before investigating any recurrence.
