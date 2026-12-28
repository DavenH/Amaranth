# Audio Bug Notes

## Addressed: original IR point replay leaves the authored filter at the dragged shape (2026-11-11)

The original IR point probe completes real hover/down/two moves/up and Undo/Redo.
For the authored source, inverse coordinates and authored raw restore correctly,
but graphic impulse/magnitudes and audio remain at the last dragged source through
real 128-sample processing. IrModellerUI still inherits the empty transform-replay
preparation hook; WaveshaperUI already supplies its mature source owner there.
Imported-wave source retention is a separate valid case, not evidence of this bug.

Status: bounded shared correction verified by focused source-freshness GREEN.
IrModellerUI now captures the established transform-replay seam and delegates
checked preparation to the existing IR owner; audio still settles through real
128-sample host processing. No filter/convolution implementation or UI audio drain.
The immutable original first/repeat receipts remain separate from post-correction
captures. Evidence: build/qt-ir-points-integrated/freshness-{red,green}/receipt.json
(two cases, 666 assertions, 48 intended RED failures and zero GREEN failures across
eight point/scalar workflows). Full post-correction classification is in progress.

## Addressed: original IR inspector edits leave graphic/audio at the previous source (2026-11-11)

Actual IR scalar down/two values/up changes coordinates and authored raw, but
graphic impulse/magnitudes and audio retain the pre-edit authored source in both
enabled states and RT modes; no rasterize audio action is queued. The generic
inspector queues SourceIr raw/detail work and its DSP marker is empty, without
calling the IR owner's updateDspSync. Preserve the original no-coordinate-undo
row and retained Delay history contract; the source freshness defect is separate.

Status: bounded shared correction verified by the same focused RED/GREEN above.
The scalar panel captures an optional owner-preparation callback before writes and
invokes it only at the existing accepted realtime refresh and release boundaries.
IR supplies the checked owner callback; other interactors retain an empty default.
The original no-coordinate-undo row and Delay history remain separate from source
freshness. Native publication follows characterized scalar eligibility. The retained
sticky refresh request after prior enablement is separately qualified in the active
IR points design. Scoped first/repeat and final C1 receipts are byte exact;
imported outputs remain whole-byte original matches. Authored changed fields
are explicitly qualified in the slice manifest, including40 scalar output
fields for which old-output bit parity is not claimed.

## Addressed: original IR mesh Paste leaves the graphic and audio impulse stale (2026-11-11)

The real C1 selector Copy -> accept a different IR mesh -> same-pointer Paste
sequence restores durable vertices and, after SourceIrModeller drains, the authored
raw curve. It does not request rasterization: graphic impulse/magnitudes and the
audio impulse retain the accepted mesh through a real 128-sample audio block.
The UI setter queues raw/UI/FX work, but its DSP graph node is empty and the IR
panel's update only repaints. Three original cases pass twice with 5,544,227 bytes
of exact repeated receipts. Disabled imported-IR commands preserve their loaded
wave resource and separate pending-audio behavior.

Status: shared correction verified. The focused RED fails at the four intended
graphic/magnitude/audio-request/audio-restoration assertions. Both clients now
reuse IrModeller::updateDspSync after Paste selection, requesting immediate graphic
preparation and normal deferred audio work. No filter/convolver algorithm or
UI-side audio drain is introduced. Final C1/core/runtime checks pass 36 cases and
14,191 assertions; repeated chooser receipts and the final four raw files match
exactly. Evidence: build/qt-ir-mesh-chooser-integrated/
original-gates-receipt.json and phase-summary.json. Frozen original source,
compiler, runnable binary and the unrelated Delay-fixture timing failure remain
preserved separately.

## Addressed: original IR import leaves its graphic at the authored impulse (2026-11-11)

Loading the known 64-sample IR through the actual native FileDialog publishes the
owned wave and prepares audio, but leaves the graphic impulse/magnitudes at the
authored mesh. The first chooser preview then changes all 64 impulse samples and
32 magnitudes to the loaded source. Normal C1 LoadIRWave follows the same
doPostWaveLoad path; the chooser's original imported baseline explicitly called
updateDspSync afterwards and therefore did not expose this prefix.

The direct native regression fails at sample zero (0.014425129 versus the known
normalized WAV's 0.5), with 42 of 43 assertions passing and a normal Catch2 failure
exit. The shared correction requests the existing rasterize action after
usingWavFile becomes true, preparing graphics immediately while leaving audio
queued. Status: shared correction verified in native, C1 and actual-window tests. Preserve
the older frozen mono/stereo-before-explicit-refresh observations and qualify
only their intentionally stale graphic products against the independent refreshed
source. The corrected complete C1 runtime has 59/64 phases unchanged; five phases
differ only in graphic sample payloads/output. XML output-history expectations
reuse the public convolver with frozen original impulse/input/postamp data. All
codec, resource, metadata, authored raw and audio observations stay exact.
Native known-WAV and full GUI workflows pass at DPR 1/2. Evidence:
build/qt-ir-mesh-chooser-integrated/import-graphic-red/,
imported-graphic-diagnosis.json, runtime-proof-import-graphic-comparison.json and
final-c1/receipt.json.

## Resolved: unavailable native output erased offline rate/block metadata

The real unavailable-output check reproduced AudioHub publishing failed device
setup values (sampleRate0 and blockSize0) over valid offline preparation. The
native output error was displayed, but later editing could use invalid metadata.
AudioHub now publishes rate/block changes only after an actual output device
opens. The focused failure → two Delay updates → commit → undo → accepted load
case passes 25 assertions; the before run fails at 0 vs44100. Actual native main
also captures the Console error and exits0. Configuration is process-local empty
ALSA, with no fake device or change to user/system preferences. Evidence:
`build/native-audio-unavailable-before.log`,
`build/native-audio-unavailable-after.log`, and
`build/qt-native-audio-integrated/manifest.json`.

## Resolved native IR resource boundary; one-sample host edge remains open

Native import/unload initially reproduced `ConvReverb.cpp:211` because an inactive
host had never prepared a convolver. The explicit owner-owned offline entry now
announces its configured work block only if unprepared and no usable host request
is pending; real queued/prepared blocks are preserved. It delegates the unchanged
queue. AudioHub remains inactive; the inherited size-1 equality/bootstrap edge below
is not fixed or claimed supported. Evidence: `build/qt-frontend-ir-20261028/`.

## Open: original FileManager A-to-B-to-A sequence retains observable state differences

On 2026-10-25, the genuine synchronous FileManager preparation command profile
completed default → Epiano2 → CalmingKeys → Epiano2 at 44.1/48 kHz in fresh first/
repeat processes. Complete sequences repeat exactly, but first and second Epiano2
checkpoints differ in exported Unison Phase/Pan/Fine values and output audio.
No extra resets or smoothing settling were added. Cause is not attributed; this
may include legitimate carried runtime state and must not be called a fixed-load
bug without isolation. Status: open investigation, behavior preserved for the
preparation extraction. Evidence: `build/preset-preparation-command-cut-20261025/`
`round-trip-model-facts.json`, `audio-trace-facts.json`, and immutable model/audio
capture matrices. The known scheduled-startup VisualDsp NaN is a separate path.

## Resolved fixture setup: suppressed-device IR processing retained the one-sample bootstrap size

The 2026-10-24 parent run `build/parity-resume-ir-property.log` logged fourteen
`JUCE Assertion failure in ConvReverb.cpp:211` lines despite passing the affected
interaction cases. GDB isolated the real direct-import/unload callback sequence:
`Effect::process` → `checkForPendingUpdates` → `setAudioImpulseLength` →
`rasterizeImpulseDirect` → `BlockConvolver::init(sizeOfBlock=0)`.

`AudioHub` starts at buffer size 1 and the shared harness suppresses device
initialization. Its initial notification therefore equals `ConvState::blockSize`
(also 1), so `setAudioBlockSize` skips preparation while the actual convolvers
remain at size 0. GDB confirmed applied size 1, convolver size 0, and a consumed
buffer-size action with value 1. These defaults and the equality guard are also
present in the pre-extraction implementation; this is not a newly changed DSP
calculation. Evidence: `build/ir-modeller-zero-block-gdb.log` and
`build/ir-modeller-bootstrap-values-gdb.log`.

The IR integration fixtures now announce their actual 128-sample processing
block through the existing host notification, as the original oracle fixture
already did, and assert the applied block size after processing. Production
DSP, assertions, and the frozen artifact are unchanged. The complete IR run
passes 28 cases / 12,300 assertions, and a fresh no-DISPLAY headless run passes
17 / 9,969; both logs contain zero JUCE assertion lines. Artifacts:
`build/ir-modeller-runtime-resume-final.log` and
`build/ir-modeller-runtime-headless-final.log`.

Status: fixture setup resolved. The inherited unprepared one-sample bootstrap
edge is not fixed or claimed supported; real hosts must prepare their actual
block size before processing. Keep that edge separate from this extraction.

## Open: original IR A-to-B-to-A Length commands can retain the intermediate pending length

Frozen during the 2026-10-24 IR-owner extraction. In oracle phase
`commands/return-to-applied-length-before-audio`, the saved requested Length is
4,096 and the applied audio length is 4,096, but the graphic length is 1,024;
after `Effect::process`, both applied buffers have length 1,024. The original
`IrModeller::doParamChange(Length)` compares with the applied audio length and
returns early for the final command, leaving the intermediate pending action.

Status: open mature scheduling defect, deliberately unchanged by the ownership
extraction. Desired normalized state and applied preparation are distinct facts.
Repro: `TestIrModellerRuntimeProof.cpp`, artifact
`build/ir-modeller-runtime-before.json` (SHA256
`d429059c247ffe7fa1ca7180e799557b01027c7d0d72ec1c1a632855aaa459dc`).
Do not change that golden phase or silently call the saved target applied.

## Open: original IR maximum length exceeds its shared oversampling buffer

Found during the 2026-10-24 Cycle 1 IR-owner extraction audit. The existing
`CycleDsp::irImpulseLength(1.0)` selects 16,384 samples, and
`CycleDsp::rasterizeIrImpulse` requests twice that length from the IR owner's
2x `Oversampler`. `MemoryPool::audioPool` currently allocates 16,384 samples;
`Oversampler::getMemoryBuffer` asserts `size <= memoryBuf.size()` before
returning the borrowed view. The maximum therefore requests 32,768 samples
from a 16,384-sample allocation.

Status: open, source-confirmed capacity mismatch; the unsafe maximum was not
executed. The original-engine baseline in `TestIrModellerRuntimeProof.cpp`
uses lengths through 8,192 so it can freeze working DSP and persistence without
suppressing assertions or changing the original implementation. Do not treat
that fixture bound as a new product limit, or broaden this extraction into an
unrelated audio-callback allocation redesign.

## Open review: audio owners must advance envelope morph smoothing once per elapsed interval

Clarified by the user on 2026-10-22: `EnvRasterizer::updateValue` intentionally
publishes targets for audio consumers. A different current value immediately
after assignment is correct, not a defect in that API. The earlier entry and
immediate-endpoint tests misclassified this distinction; historical logs
`build/modulation-known-envelope-failures.log` and
`build/modulation-envelope-isolation.log` do not establish that audio should snap.
Graphic instances resolve targets explicitly instead (see `ui-bugs.md`). Shared
`EnvRasterizer`, `SmoothedParameter`, materialization and playback are unchanged.

The separate owner review found `SynthesizerVoice::updateSmoothedParameters`
is empty; library smoothing advances layer positions, not the private local or
global `EnvRasterizer` morph. Dynamic command callbacks rerender at current
position, and `renderGlobalEnvs` advances playback only. No working morph
advancement/rematerialization cadence was found in those consumers. Do not
blindly fill every smoothing hook: calls overlap block, cycle/frame and unison
phases, which could advance elapsed time more than once.

Status: open owner-level review, not a reason to change target assignment or
snap shared rendering. Before claiming full native audio effect parity, define
one elapsed-time authority and assert changed authored output plus invariance
under block partitioning/unison count. Corrected standalone tests in
`TestModulationEnvelopeDelivery.cpp` cover two explicit owner advances against
independently positioned authored-envelope output while retaining playback
continuity. Routed/direct real-source parity remains covered separately; neither
is claimed to prove the missing source/voice owner cadence.

## Resolved: zero-density component guide resolution converted infinity to int

Found on 2026-10-21 while extracting guide resources for the native Cycle v1
frontend. `WaveformBakePolicy::prepare` derived zero desired resolution from an
empty guide's true density 0, divided by zero and converted infinity to int.
Phase-guide empty cases did not exercise this branch. The shared policy now
explicitly chooses its minimum supported 32 samples (8192 / maximum ratio 256),
retaining the Bulk -0.5 guide table and its effect rather than manufacturing
vertices/density or disabling the guide. Positive-density behavior is unchanged.
The regression covers two morph positions at low/high detail. Shared tests pass;
normal Cello pre-extraction/final guide output remains exactly equal. Artifacts:
`build/guide-resources-before.json`, `build/guide-resources-final.json` and
`build/native-migration-verified-shared.log`. Status: resolved; the fallback is
newly defined behavior, not parity with the previous undefined conversion.

## DSP benchmark findings

See the [benchmark design](cycle-v2-dsp-benchmarks.md) for the verification workloads.

### Unison regression fixtures

`build/tests/cycle-v2/CycleV2_tests '[unison]'` includes five failures seen
both on `848da9a3` and with fixed-time Hermite reuse. Blinding and Organ 2
look for presets now under `content/presets/old`. Icycle reports frontier
10,562 instead of 10,561. The chained Wave and shared spectral frame tests
fail their nonzero output checks in `TestGraphAudioExecutor.cpp:382` and
`TestChainedOscillatorRegionRuntime.cpp:901`.

### Prepared IR FFT locks

The Acoustic 2 fixture at 48 kHz reached pthread_mutex_lock eight times in
one 512-frame block via IrSignalProcessor, BlockConvolver and Transform.
The previous same-image interposition missed these calls. Resolved by enabling
exclusive access for the convolver's private FFT. The pitch-independent control
executor test now uses the current preset and the separate macOS probe library.

### Empty WaveSource in the spectral Unison fixture

At 8d3ab36f the shared spectral Wave Unison test produced silence.
WaveSource builds a default Trimesh configuration with an empty mesh.
The reconstruction test now supplies an explicit populated TrilinearMesh.
The temporary fixture leaked eight VertCubes until the source mesh was
destroyed after copying. Default WaveSource behavior remains unchanged.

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

## P2: Reusing a scheduled WAV capture path kept the preceding recording

On 2026-10-22, saxophone modelling found that `captureAudio` returned metrics
for newly rendered PCM while a reused WAV path still played its first capture.
`File::createOutputStream` appends by default; the scheduled writer added a new
RIFF stream after the previous file. A 100 ms then 30 ms regression grows the
file from 28,904 to 37,648 bytes before the fix, rather than replacing it.

Status: resolved. The scheduled WAV writer now seeks to zero and truncates
before constructing the JUCE writer, with explicit stream-error handling.
The raw writer already follows that contract. `[capture-replacement]` checks
that repeated-path WAV length and decoded PCM match a fresh shorter capture
at a different pitch, and that raw float output is replaced exactly. The
failing-before log is `.context/return-to-sax/capture-replacement-red.log`.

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

## P2: Repeated Guide edits after reopening can retain the preceding audio plan

On 2026-10-21, the shared-body reed preset under
`.context/sax-reed-core/shared-body/` retained bit-identical noisy PCM after
setting `reedGrain.noise=0`, although the exported resource correctly stored
zero. Reopening the original and repeating that edit still did not reliably
prepare the new audio. The command/capture sequence is retained in
`verification-commands.jsonl`; the original PCM hash begins `5d16bd5e`.

The focused `[guide-reopen]` regression reproduces original graph → noise zero
→ reopen original → noise zero using actual offline PCM. Before the fix it
fails because the repeated edit's PCM is unchanged, with 21 of 22 assertions
passing before the failure (`.context/guide-reopen-before.txt`). Guide component
assignments and the canonical noise renderer are valid.

Source diagnosis: full compilation cleared prepared-product cache entries but
retained semantic source fingerprints, allowing the second identical request
to be suppressed against a newly loaded plan. Committed Guide automation also
scheduled an asynchronous refresh before returning, permitting capture to copy
the prior plan. The fix resets request/product caches together at compilation
and uses the existing synchronous refresh for committed Guide automation.
It preserves graph-gesture ownership and cancellation baselines. Status:
resolved; focused checks pass 67 assertions in three cases and adjacent checks
pass 502 assertions in 38 cases. Rebuilt app verification captures identical
zero-noise PCM immediately after the edit and after reopening/repeating it,
while the noisy baseline differs. Evidence is
`.context/sax-reed-core/ready/verification.json`; details are recorded in the
[presentation lifecycle TDD](cycle-v2-presentation-cache-lifecycle.md). Queue M12
tracks the modelling obstacle and its resolution, rather than a new noise DSP.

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

## P2: Expressive articulation validation exposes resampler assertions and unused-axis allocation

On 2026-10-21, the new opted-in legato path retained a 2048-sample spectral
frame across high-to-low slurs. Its large frame/period ratios violated the
streaming Hermite resampler's small-padding assumption (`Resampling.cpp:281`),
with 20 counted allocations including assertion reporting. Evidence:
`.context/articulation-domain-second.log` in the articulation implementation
worktree. The fix reuses the shared periodic Hermite sampler for this path;
ordinary polyphonic playback keeps its original streaming behavior.

The eight-voice factory benchmark then exposed a separate pre-existing
allocation: ModulationTriple rendered its disconnected yellow axis through
`makeOutputPayload`, creating one fallback SignalBuffer per voice/callback.
The allocation stack is `.context/legato-allocation-trace.log`; 32 callbacks
over eight voices counted 256 allocations. Realtime execution now retains
empty placeholders for explicitly disconnected output views. Diagnostic and
direct processing retain all axes. A timed connected-axis regression checks
that skipping unused axes preserves the controller response.

Status: resolved. Final clean allocation, assertion and performance verification
is recorded in the articulation TDD, including the eight-voice factory graph.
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

## P2: Reference comparison Spies use a legacy note as standard MIDI

The saxophone audit found a 293.665 Hz recording correctly stored as note 74
under the mature sample convention (standard MIDI plus 12). Passing that value
unchanged into the standard MIDI preview oscillator rendered one octave high.
Cycle V2 now translates only the comparison/presentation boundary. Pitch
storage, pitch paths and folding retain their established convention.

The focused generated-recording test covers the actual period, standard note
62, edit/undo/reload and preview clock. Native verification on the preceding
study branch confirmed identical pitch frames and folded values after the fix.
The comparison fixture checks both reference and pinned Spy note values.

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

## Resolved: Linux Cycle preset reload could rasterize a stale global mesh

Loading an active preset after another active preset could leave the standalone
audio path silent and could crash during teardown. The audio update queue ran
global rasterization before globality rebuilt the scratch and mesh references,
so the rasterizer could use objects destroyed by the preset load. The queue now
rebuilds globality before rasterization.

The regression fixture
`scripts/fixtures/cycle-agent-preset-switch-audio.json` loads AfricanHorn,
loads CalmingKeys, and captures a note with peak and RMS thresholds. The
standalone debug run now completes the capture with peak `0.5975` and RMS
`0.1884`; repeated runs through five preset changes also remained non-silent
and produced no kernel SIGSEGV.

Status: resolved 2026-09-18.

## Open: Linux Cycle visual DSP logs a NaN assertion during preset startup

The same debug automation still logs `VisualDsp.cpp:73` from
`calcSpectrogram input postEnvCols` while the first preset is settling. The
application continues and the audio capture succeeds, but the assertion is
unrelated to the stale global mesh crash and remains open for a separate
visual DSP investigation. Repro artifact: `/tmp/cycle-agent-preset-switch-audio.stderr`.
Reobserved during N5's passing legacy regression run on 2026-10-22 at the shifted
`VisualDsp.cpp:73`: `calcSpectrogram input postEnvCols`, column 0/row 75 during a
factory preset's post-load update. Artifact: `build/n5-legacy-final.log`. This is
not evidence of assertion-clean runtime despite the Catch cases passing.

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

## Resolved: preview Mod Wheel did not change Filter Saw 2 audio morph

Reported 2026-09-17. Load `cycle-v2/content/presets/filter-saw-2.cyclegraph`,
hold the MIDI keyboard's preview note, and move its Mod Wheel across the range.
The spectral filter's audible cutoff stays the same, while the Spy output and
Trimesh node presentation respond to the wheel. The preset's `morph`
modulation triple explicitly uses `blueSource: modWheel` and attaches to the
Voice Context, so the audio preview should follow that Blue morph value too.

Current status: resolved 2026-09-17. The focused offline capture confirmed
CC1 modulates the DSP, but the first live keyboard capture was byte-identical
at low and high wheel positions. `RealtimeGraphRenderer::setPreparedGraph`
cleared `MidiControlState` when the wheel's saved morph edit replaced the plan,
so the next audition started at CC1=0. Non-null graph adoption now preserves
channel controllers; device stop still resets them. The focused live fixture
records RMS 0.0320 versus 0.0670 and has a threshold that fails the old path.
See `docs/TDD/cycle-v2-mod-wheel-refresh-audit.md`.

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

## Open: offline capture appends when the WAV path already exists

On 2026-09-15, two `captureAudio` commands reused
`/private/tmp/cycle-v2-source-chained-before.wav`. The file contained two
consecutive 264,704-byte RIFF files (529,408 bytes total), although the second
report describes only the latest one-second capture. The newest RIFF starts
at byte 264,704 and compares exactly with the optimized capture. Reproduction:
capture twice to one existing path. The capture writer should replace or
truncate its output; use unique paths until this is addressed. This is separate
from oscillator rendering and remains open.

## Resolved: waveform parity compared an uninitialized terminal curve size

The rasterization suite exposed `actual.curveRes == expected.curveRes` as
`0 == 998507208` in `RasterizerCompare.h:114`, from
`FXRasterizer mesh adapter matches direct vertex list rasterization` (seed
2766437482). The terminal curve is not baked, and `Curve::nullify()` did not
initialize its `curveRes`. Initialize it to zero; this changes no sampled
waveform and keeps the existing parity assertion intact. Found during the
2026-09-15 source-rendering optimization.

## Resolved: Organ 2 oscillator parity tests referenced an archived path

During source-rendering optimization on 2026-09-15, two voice-time parity
tests failed at `TestChainedOscillatorRegionRuntime.cpp:91` with
`loaded.succeeded() == false`. `3db65105` already stores this fixture only at
`content/presets/old/organ-2.cyclegraph`. Point these two historical parity
tests at that exact archive; their DSP expectations remain unchanged.

## Resolved: AcidStab3 crashed in uninitialized sinc resampling

Loading the legacy `AcidStab3.cyc` preset and auditioning low notes produced
four repeatable macOS crashes on the realtime audio thread. The preset selects
sinc for realtime resampling. Each crash entered `Buffer<float>::copyTo()` from
`Resampler::resample()` and `CycleBasedVoice::renderInterpolatedCycles()` while
copying a 512- or 1024-sample oscillator cycle.

The immediate cause was a stale `USE_IPP` gate in `CycleBasedVoice`: its sinc
path ran on Apple Silicon, but allocation, initialization, reset, and priming of
the newer JUCE/Accelerate resampler were still omitted there. Uninitialized
source/destination sizes then corrupted the resampler memory layout. Sinc voice
setup and tail finalization now use the existing platform-independent
`Resampler` implementation on every platform.

`Resampler::resample()` also already had an exhausted-source-window rejection
path, but it tested `lastread` only after copying into `source + lastread`. The
capacity test now runs before pointer arithmetic or copying. A focused resampler
regression creates that retained-window condition and proves the second input is
rejected without touching invalid memory.

The repaired path also exposed an independent bug in the oscillator
oversampler's cyclical-tail handling. The IPP implementation used to receive the
number of produced downsampled samples from `ippsSampleDown`, but that count was
left uninitialized when the shared `Buffer::downsampleFrom` call replaced it.
`downsampleFrom` now reports its exact output count on both IPP and Accelerate,
and the oversampler adds only that portion of its tail. A focused test verifies
that the wrapped tail affects exactly the produced prefix.

The AcidStab3 automation fixture opens the preset, immediately auditions low
note 41, requests a four-second realtime capture, and requires non-silent
output.

Artifacts: `/private/tmp/cycle-agent-acidstab3-fixed-report.json` and
`/private/tmp/cycle-agent-acidstab3-offline-final-report.json`. Status:
resolved 2026-09-13.

## Resolved: Subbass realtime fixture asserted the pre-reconciliation octave

The full `standalone-debug` CTest run fails
`Strictly ported subbass fixture renders through the realtime path` because the
test still expects octave `-2`, while the canonical preset reconciliation in
`b2129dc0` deliberately changed `subbass-parity.cyclegraph` to octave `-1` and
moved the remaining legacy reference translation into the comparison manifest.
The failure repeats in isolation and is unrelated to Astral graph publication.
Reconcile the stale structural assertion with the fixture's current audible
parity contract. The assertion now guards octave `-1`; the manifest continues
to own the separate `-12` legacy MIDI-reference translation. Status: resolved
2026-09-13.

## Resolved: one-sided Add bypassed prepared pitch reconstruction

Astral was reported to sound heavily distorted and remain near F2 for every
keyboard note in the standalone Cycle V2 app. Dirty Guitar 2 exhibited the
same behavior. F2 is suspiciously close to the 44.1 kHz / 512-sample callback
cadence (86.13 Hz).

The investigation did find that successful graph loads updated the canvas
synchronously while `NodeWorkspace` deferred publication of the new audio plan
to a 30 Hz timer. Earlier one-shot UI captures therefore rendered the startup
plan while reporting Astral's canvas state.

Graph loads now prepare and publish their audio plan immediately. The remaining
reproduction depended on the exact preset payload: the Astral graph in the
Amaranth2 sister worktree and the canonical Dirty Guitar 2 graph both contain
an Add node with only its right input connected. The ordinary
`BinarySignalProcessor` correctly treats the absent input as zero, but the
prepared oscillator recipes rejected the graph. Preparation failure was not
surfaced, so realtime execution fell back to the ordinary IFFT processor and
emitted raw host blocks. The resulting spectrum was a comb spaced at 86.13 Hz.

Both spectral-frame and chained-cycle recipes now preserve a lone Add operand,
matching the authoritative blockwise Add semantics. The focused regression
inserts the same right-only Add into otherwise supported spectral and chained
graphs and proves that the output is unchanged. Factory regressions cover the
existing Dirty Guitar 2 and Time graphs. In a live 44.1 kHz/512-sample capture
of the exact sister-worktree Astral file, MIDI 72 moved from 10.5 dB below the
callback-frequency component to 31.7 dB above it.

The renderer still needs an explicit contract for any future oscillator region
that compiles but cannot be prepared. Today that failure is silent and permits
the ordinary blockwise processors to run, which can turn another unsupported
recipe into callback-period audio. Publication should reject the plan or
replace that region with a surfaced error/silence path rather than silently
changing its execution model. Status: open architecture follow-up 2026-09-13.

Artifacts: `/private/tmp/cycle-v2-amaranth2-astral-note72.wav` and
`/private/tmp/cycle-v2-amaranth2-astral-fixed-note72.wav`. Status: resolved
2026-09-13.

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

## Resolved for parity: Cycle V2 Voice Context pitch fields

Context:

- The Subbass differential render showed that the compiled Voice Context
  octave never reached `PreparedOscillatorRegion`; Cycle V2 rendered the graph
  one octave above Cycle 1.
- The octave now becomes an integer MIDI-note offset at the prepared region
  boundary and has a focused equivalence test.
- Cycle 1 has no base-pitch or portamento controls. The converter's zero/off
  values are neutral V2 state, not omitted Cycle 1 behavior.
- Realtime oscillator oversampling remains a future V2 feature. Stengah is the
  only factory graph with a non-default imported value, and its pure spectral
  voice never enters Cycle 1's time-cycle oversampling/downsampling branch.
- A separate converter error folded the already translated legacy reference
  note into stored octave. Correcting Cycle 1's actual control rounding updates
  twelve factory graphs and moves Accoustic dry MIDI 48 from `0.19646` to
  `0.99733` correlation; Subbass reaches `0.99997`.

Current status: Cycle 1 parity is resolved. Base pitch, portamento, and audible
oscillator oversampling require a separate feature TDD rather than parity code.

## Open: Cycle V1/V2 exact parity differs beyond live spectral refresh

Context:

- The 2026-09-08 current-branch Subbass comparison no longer reproduces its
  historical verified thresholds. At 48 kHz, MIDI 48, 60, and 72 report
  correlations of `0.96886`, `0.95866`, and `0.95695`; the same trend remains
  at 44.1 kHz.
- Fresh Cycle 1 canonical exports did not convert exactly to several newly
  merged graphs. Accoustic, Icycle, and Organ 2 have now been reconciled while
  preserving their Cycle V2 presentation and explicit global topology.
  These are preset-input failures, not yet DSP verdicts. `guitar-3-g` and
  `japan-drum` were regenerated from live exports and now match the converter
  exactly while retaining their prior presentation.
- Some legacy documents omit session-owned controls entirely. Subbass does not
  persist its morph-panel state, so Cycle 1 inherits the startup document's
  values while a context-free conversion currently uses defaults. Artifact
  hashes cannot prove equivalent input until the harness pins that state.
- Cycle 1 reverb still seeds its noise from `Time::currentTimeMillis()`, while
  Cycle V2's shared reverb kernel derives a stable seed. Guide-noise and Unison
  jitter seed equivalence have not yet been proven across applications.
- Cycle 1's per-voice rasterizer RNG was also wall-clock seeded. The offline
  parity command now injects a fixed test seed without changing realtime
  behavior. Japan Drum repeated across fresh processes in one corrected-note
  run but not in a later run, so Cycle 1 still has intermittent startup state.
  The corrected-note Guitar 3 G comparison also differs at tiny pre-note
  effect-tail levels in Cycle 1 and is not yet deterministic.
- The paired runner now also disables macOS's Nano allocator for both child
  renderers, in addition to pinning vecLib to one thread. This makes Sitar
  byte-repeatable across its full MIDI matrix. Japan Drum MIDI 48 repeated five
  times under that contract, but one of two Cycle 1 renders differed in a later
  full matrix, so its separate intermittent state remains open. Artifacts:
  `/tmp/cycle-japan-drum-repeat-allocator/comparison.json` and
  `/tmp/cycle-japan-drum-verified-allocator/comparison.json`.
- End-to-end exact output was initially masked by Cycle 1 master gain and
  Cycle V2's separate Output fader and safety headroom. Output gain is now
  translated into the graph, and the parity runner applies the same recorded
  master gain at the Cycle 1 capture boundary. Simple Bass's fitted gain is
  effectively unity; its remaining raw difference is the already-localized
  same-clock numerical residual.
- The paired runner recorded Cycle 1's `-12` legacy MIDI reference but omitted
  it from scheduled note events. Comparisons produced before the 2026-09-08
  runner fix were therefore an octave apart and are not DSP evidence.
- The regenerated static `saw` pair is the first useful minimal baseline. With
  corrected note scheduling it reaches `0.98850` to `0.99844` correlation at
  MIDI 36–72 and closely matches the expected `1/n` harmonic ratios. It is not
  exact: Cycle 1 starts roughly three samples later at the low notes, runs at
  its declared master gain versus Cycle V2 headroom, and has small
  pitch-dependent reconstruction differences. Its first 992 output samples
  also differed across two fresh Cycle 1 processes even though the steady
  render converged exactly; this startup smoothing/state boundary remains open.
- The exact regenerated `power` port is excluded from audio parity because its
  active Cycle 1 time layer has no authored waveform geometry and renders
  silence.

Artifacts:

- `/tmp/cycle-subbass-current/comparison.json`
- `/tmp/cycle-subbass-44100/comparison.json`
- `/tmp/cycle-guitar-3-g-raw-parity/comparison.json`
- `/tmp/cycle-guitar-3-g-reconciled/comparison.json`
- `/tmp/cycle-japan-drum-parity/comparison.json`
- `/tmp/cycle-japan-drum-notes/comparison.json`
- `/tmp/cycle-saw-midi-reference-fixed/comparison.json`
- `/tmp/cycle-saw-reference-fixed-notes/comparison.json`
- `/tmp/cycle-japan-drum-reference-fixed/comparison.json`
- `/tmp/cycle-guitar-3-g-reference-fixed/comparison.json`
- `/tmp/cycle-filter-saw-reference-fixed/comparison.json`
- `/tmp/cycle-filter-saw-reference-fixed-notes/comparison.json`
- `/tmp/cycle-filter-saw-log-region-fix/comparison.json`
- `/tmp/cycle-filter-saw-log-region-fix-notes/comparison.json`

After correcting MIDI scheduling, the admitted pairs still expose a valid DSP
mismatch beyond the minimal time oscillator. Effect-free `japan-drum` reached
only `0.51389` correlation at MIDI 48 in a repeatable run; Cycle V2's cyclogram
was stable while Cycle 1's evolved strongly. A later Cycle 1 run was not
repeatable, so this fixture also exposes intermittent startup state. The
effect-heavy `guitar-3-g` reaches `0.19678` and its Cycle 1 render is likewise
not repeatable. The next diagnostic must capture Cycle 1's time-cycle, FFT,
post-layer spectral, and IFFT boundaries so the first divergent Japan Drum
stage can be compared with Cycle V2 probes.

The smaller `filter-saw` pair locates that boundary more precisely. It contains
one time mesh followed by one subtractive magnitude mesh and no phase or effect
processing. Both engines repeat byte-for-byte. Before correction, correlation
fell from `0.94389` at MIDI 36 to `0.83398` at MIDI 72, while normalized residual
rose from `0.3303` to `0.5518`. Cycle 1 samples the magnitude mesh using
`LogRegions::getRegion(noteState.lastNoteNumber)`; Cycle V2 passes its region
MIDI note through `TrimeshBlockwiseDsp::setFrequencyMidiNote()`. The shared
`LogRegionMapping` already applies a legacy note bias internally. Translating
the standard Cycle V2 oscillator note at that boundary, bounding mesh sampling,
and clearing IFFT bins through `SpectralLayerCore` improves correlation to
`0.95298`, `0.93823`, `0.91239`, and `0.89154` at MIDI 36, 48, 60, and 72. The
normalized residuals improve to `0.3030`, `0.3460`, `0.4093`, and `0.4529`.

The remaining Filter Saw discrepancy was time-dependent: 20 ms windows at MIDI
48 ranged from `0.85560` to `0.99423` correlation. Source inspection showed
that Cycle 1 recalculated its magnitude raster per cycle, whereas Cycle V2
rendered one prepared frame after note reset. That implementation gap was
resolved on 2026-09-08: prepared spectral frames now sample live morph and
scratch controls and rerasterize at synthesis-cycle frontiers.

The deterministic Cycle V2 runtime matrix now covers Saw, Filter Saw, PWM,
Dunk 2, and Japan Drum at MIDI 36, 48, 60, and 72, note lengths of 1024 and
4096 samples, and host blocks of 64, 127, 256, and 512 samples. Audio, scratch
signals, and frame-render counts are byte-identical across block partitions.
An automation fixture also verifies Dunk 2 evolution, PWM duty-cycle and
scratch evolution, repeated fully released notes, and byte-identical WAV files
from fresh Cycle V2 processes.

Fresh post-fix comparisons remain repeatable within both engines but are not
equal at the captured effect-free final voice-output boundary. Filter Saw now
reports correlations of `0.94219`, `0.91977`, `0.88743`, and `0.84886` at MIDI
36, 48, 60, and 72. Japan Drum reports `0.22121`, `0.34862`, `0.24436`, and
`0.23510`. The artifacts are:

- `/private/tmp/cycle-filter-saw-live-modulation-final/comparison.json`
- `/private/tmp/cycle-japan-drum-live-modulation-final/comparison.json`
- `/private/tmp/cycle-v2-time-evolution-final-rerun/summary.json`

The shared spectral-stage recorder now resolves boundaries 1–4 directly. For
Filter Saw at MIDI 48, frame 0 is already non-exact but very close: the time
frame has `0.00022` normalized residual, post-layer magnitude has `0.00223`,
and the reconstructed frame has `0.00803`. The material evolving mismatch
appeared at the magnitude-layer boundary. At selected frame 32, the forward
FFT still had only `0.00077` gain-matched residual and `0.9999997` correlation,
while the post-layer spectrum had `0.51` gain-matched residual and `0.86`
correlation; the IFFT added no meaningful additional error.

The investigation also found two narrower legacy-contract discrepancies:

- Cycle 1 rasterizes nonwrapping magnitude and phase meshes over
  `[-0.05, 1.05]`; Cycle V2 used `[0, 1]`.
- Cycle 1 derives unscripted voice time from the absolute synthesis-cycle
  frontier and applies yellow directly. Cycle V2 restarted a float voice-time
  ramp per host block and smoothed yellow with red and blue.
- Cycle V2's envelope processor advanced every authored envelope with
  `1 / sampleRate`, ignoring the voice-duration-derived normalized time
  increment already carried by `AudioVoiceContext`. Filter Saw therefore played
  its scratch envelope over one second instead of its authored `0.47689545`
  seconds.

The spectral margin has an exact adapter guard. Prepared spectral renderers now
derive Voice Time from the absolute voice sample frontier, apply yellow
directly, and retain byte-identical output across host block partitions. The
graph compiler also supplies default yellow/red/blue modulation to oscillator
region members; it previously inferred only downstream nodes. Depth controls
snap to their routed note-start values as in Cycle 1. The envelope processor
now passes the same normalized voice-time increment to the shared playback
engine, with a focused duration regression. Prepared frame calls carry their
absolute synthesis frontier explicitly, including when Unison renders ahead of
the current host block. Realtime execution skips region-internal fallback
processors and materializes each prepared region once, preserving the existing
zero-allocation contract when live morph inputs are present.

These corrections move Filter Saw at MIDI 48 from `0.91977` to `0.99937`
correlation and reduce gain-matched residual from approximately `0.39` to
`0.0356`. At frame 32 the raw magnitude raster now has `0.99901` correlation
and `0.04448` gain-matched residual; its effective time coordinate is `0.71481`
in Cycle 1 and `0.72422` in Cycle V2. The post-layer spectrum has `0.99755`
correlation and `0.06989` gain-matched residual. The remaining difference is
small and begins before reconstruction, not in IFFT.

The shaped-operand boundary confirms that both engines use the same mature
nonlinear magnitude transfer. At frame 0 its gain-matched residual is only
`0.00068`. At equal frame index 32, the raw coordinate difference is amplified
by shaping to `0.14866` residual before compositing. However, Cycle 1 frame 32
matches Cycle V2 frame 31 almost exactly: scratch is `0.7148094` versus
`0.7148041`, the raw raster residual is `0.0000101`, the shaped operand residual
is `0.0000111`, and the reconstructed-frame residual is `0.0001167`. The final
audio analyzer independently chooses a `-370`-sample lag, approximately one
synthesis cycle. The remaining material discrepancy is therefore a
pitch-clocked frame-latency convention, not a different magnitude-shaping
algorithm.

The pitch-clocked capture then identified the exact convention. Cycle 1 uses
the cycle-start interpolation position when compositing its previous and
current fixed frames; Cycle V2 used the post-advance cycle end. At 44.1 kHz,
Cycle 1 pitch-cycle frame 32 therefore matched pre-fix Cycle V2 frame 30 with
`0.999878` correlation, and their frontiers differed by one 337-sample cycle.
Cycle V2 now evaluates the shared `CyclicFrameLaneRenderer` at cycle start, as
the authoritative Cycle 1 caller does. The same-rate final render now aligns
within one sample at effectively `1.00000` correlation and `0.00049`
gain-matched residual. This resolves the evolving synthesis discrepancy.

At the normal 48 kHz device rate, correlation is `0.99888` with `0.0474`
gain-matched residual because Cycle 1 still synthesizes internally at 44.1 kHz
and crosses its Hermite output-rate converter, while Cycle V2 synthesizes
directly at the device rate. The former `+18.66 dB` difference was the ratio of
Cycle 1's persisted `1.0711173` master gain to Cycle V2's production `0.125`
output headroom. Both offline automation renderers now accept an explicit
output-gain policy, and the parity runner requests unity from both rather than
normalizing after capture. This removes the gain difference while preserving
production defaults. Cycle V2's explicit compatibility policy now reuses the
extracted Cycle 1 block clock and the existing shared Hermite converter while
leaving production rendering at the native device rate.

The first converted render reduced the 48 kHz residual from `0.0474` to
`0.0158`, revealing a fractional delay rather than a converter mismatch. Cycle
V2 reset each oscillator FIFO with an extra zero, while Cycle 1's active
Hermite oscillator path resets the FIFO and immediately writes its first
cycle. Removing that non-authoritative pad makes both 44.1 and 48 kHz Filter
Saw renders align at zero lag with effectively `1.00000` correlation and
`0.00049` residual. The remaining non-exact samples already exist at the raw
time-frame boundary and are now the next localization target.

A separate converter audit also found that legacy modulation input 2 means
`1-Velocity`; future ports now map it to Cycle V2 `inverseVelocity`. Cycle V2
now shares Cycle 1's MIDI 20–127 normalization range. Voice Context octave is
also applied to inherited key-scale modulation as of parity slice 56. Filter
Saw is invariant in red and blue, so neither correction explains this
fixture's remaining residual audio.

New artifacts:

- `/tmp/cycle-filter-saw-stages/comparison.json`
- `/tmp/cycle-filter-saw-frame-1/comparison.json`
- `/tmp/cycle-filter-saw-frame-8/comparison.json`
- `/tmp/cycle-filter-saw-frame-32/comparison.json`
- `/tmp/cycle-filter-saw-envelope-duration/comparison.json`
- `/tmp/cycle-filter-saw-absolute-frontier/comparison.json`
- `/tmp/cycle-filter-saw-shaped-operand/comparison.json`
- `/tmp/cycle-filter-saw-shaped-frame0/comparison.json`
- `/tmp/cycle-filter-saw-shaped-frame31/comparison.json`
- `/tmp/cycle-filter-saw-pitch-cycle-44100/comparison.json`
- `/tmp/cycle-filter-saw-pitch-cycle31-44100/comparison.json`
- `/tmp/cycle-filter-saw-pitch-cycle30-44100/comparison.json`
- `/tmp/cycle-filter-saw-cycle-start-44100/comparison.json`
- `/tmp/cycle-filter-saw-unity-gain-44100/comparison.json`
- `/tmp/cycle-filter-saw-unity-gain-48000/comparison.json`
- `/tmp/cycle-filter-saw-cycle-start-48000/comparison.json`
- `/tmp/cycle-filter-saw-legacy-rate-48000/comparison.json`
- `/tmp/cycle-filter-saw-no-extra-pad-44100/comparison.json`
- `/tmp/cycle-filter-saw-no-extra-pad-48000/comparison.json`

Current status: open for the remaining same-clock numerical residual; evolving
synthesis, gain, integer latency, and output-rate policy are resolved. Stage
capture is implemented for the rasterized time frame, FFT, raw magnitude
operand plus effective morph, post-layer spectrum, reconstructed frame, and
pitch-clocked cycle. The first byte difference is in the time frame at very low
residual, so that boundary is the next investigation. Canonical input
reconciliation, deterministic seed control, startup state, and remaining Voice
Context fields must still be separated before enabling `exactSamplesRequired`.

The same-clock residual is now localized below the time frame. A new
`time-raster` capture records both the raw mesh output and its effective morph.
At Filter Saw MIDI 48/frame 32, Cycle 1 and Cycle V2 use identical blue and the
same legacy-range red after separating the audible oscillator note from the
translated control note. Yellow remains `0.7148094` versus `0.7242211`.
Regenerating the time, magnitude, and scratch meshes with shortest-round-trip
vertex values reduces serialization drift without multiline JSON churn, but
does not remove this timing difference. The exact-model 48 kHz render reaches
`0.99999991` correlation with `0.000424` gain-matched residual.

Source comparison identifies the missing contract. Cycle 1 configures scratch
and pitch rasterizers for low-resolution curves and advances the shared
`EnvelopePlaybackEngine` once per synthesis frame in one-sample-per-cycle mode;
it samples the current decoupled value before advancing. Cycle V2 now restores
the purpose-specific low-resolution preparation, but prepared meshes still
sample the ordinary per-sample envelope block at the frame frontier. A trial
one-frame history made the selected raw frame nearly exact but broke the live
frame and host-partition contracts, so it was removed. The open fix is the
cycle-clocked envelope playback boundary specified in parity TDD slice 22, not
a buffer-history approximation.

New artifacts:

- `/tmp/cycle-filter-saw-split-note-48000/comparison.json`
- `/tmp/cycle-filter-saw-exact-models-frame32/comparison.json`

Current status: open at the cycle-clocked scratch-envelope boundary.

Update: the cycle-clocked boundary is implemented. Prepared oscillator regions
now share a dedicated one-sample-per-cycle `EnvelopePlaybackEngine` cursor for
each compiled envelope attachment, including lifecycle and live prepared-morph
adoption. Spectral frame refresh follows Cycle 1's high-quality
`round(16 / cyclePeriod)` stride. At Filter Saw MIDI 48/frame 32, both the raw
time raster and all three morph coordinates are byte-identical between engines.
The first stage difference is now five magnitude bins with an `8.8e-8`
normalized residual.

Correct scratch timing exposed a distinct downstream scheduling issue: Cycle
V2 emitted each cycle from the frame at the same frontier, while Cycle 1 first
prepares the future frame and uses it to synthesize the preceding control
interval. The old one-cycle-early scratch sampling had masked this mismatch.
Cycle V2 now follows that current/future ownership. MIDI 48, 60, and 72 all
align at zero lag with correlations of at least `0.9999999919` and normalized
residuals from `5.6e-5` to `1.27e-4`; the captured MIDI 48 pitch-clocked cycle
has the same frontier and length in both engines. Artifact:
`/tmp/cycle-filter-saw-future-frame-control16/comparison.json`.

Current status: scratch and spectral output scheduling boundaries resolved;
remaining deterministic numeric residual tracked under parity TDD slice 24.

Update: the magnitude-raster residual came from logarithmic harmonic sampling
positions, not output gain. Cycle 1 reads a contiguous, precomputed all-note
`LogRegions` bank. Cycle V2 regenerated a separately aligned position vector;
Accelerate's vector logarithm differed by one ULP at five positions. Cycle V2
now reuses the authoritative default bank. Filter Saw MIDI 48/frame 32 is
byte-identical through magnitude rasterization, range shaping, and post-layer
spectrum. The inverse FFT is now the first unequal stage.

Update: the inverse-FFT residual exposed a bin-index boundary error. Cycle 1's
legacy magnitude and phase arrays omit DC, whereas Cycle V2's full-polar arrays
include DC at index zero. Cycle V2 cleared the spectrum above the legacy active
harmonic count without translating it, erasing the final active harmonic. The
renderer now retains one additional full-polar slot, with a focused regression
test proving that the last legacy harmonic survives and the following harmonic
is cleared. The current Filter Saw MIDI 48/frame 32 reconstructed-frame residual
is `2.6e-7`; the remaining `5.6e-5` output residual is introduced primarily by
pitch-clocked Hermite resampling. Artifacts:
`/tmp/cycle-filter-saw-final-harmonic/comparison.json` and
`/tmp/cycle-filter-saw-final-harmonic-notes/comparison.json`.

Current status: spectral reconstruction boundary resolved; remaining
deterministic output residual is tracked at pitch-clocked cycle resampling.

Recheck 2026-09-15: the grouped `[oscillator-region]` run again fails
`Prepared spectral reconstruction retains the final active harmonic` because
the captured final magnitude is zero. The same run also contains missing
preset-fixture failures and the known split-block tolerance failure. The Spy
traversal fix does not alter `SpectralOscillatorFrameRenderer`, and its focused
PWM Lead regression passes; treat this as an open baseline audit rather than
changing the established harmonic contract. Command:
`build/tests/cycle-v2/CycleV2_tests "[oscillator-region]"`.

Resolved 2026-09-15: `Bundled FFT diagnostic graph preserves its sawtooth probe
through IFFT` reconstructed sample zero as `3.17889` from `-0.999597` (maximum
error `4.17849`) because `GraphAudioExecutor` treated every processor inside an
oscillator region as its materialization step. Restricting materialization to
the compiled region's `materializationStepIndex` preserves both FFT outputs and
the IFFT round trip. A follow-up also restored the oscillator boundary's
zero-DC contract before Unison composition; the diagnostic traversal now
matches the DC removal already used by Cycle 1 visual transforms and Cycle 2's
realtime spectral renderer. It also converts Cycle 2's full-bipolar runtime
grid to Cycle 1's half-bipolar visual scale before lane composition. The
focused bundled and direct FFT/IFFT regressions pass with the expected centred,
half-scale reconstruction.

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

## Resolved: Icycle pitch-clocked Unison reconstruction and repeatability

Context:

- Icycle was regenerated from a direct Cycle 1 canonical export while retaining
  its hand-authored Cycle V2 node presentation and three signal probes.
- With waveshaper, IR, and delay disabled, MIDI 48 reaches `0.99548`
  correlation and `0.0949` gain-matched residual at a five-sample diagnostic
  lag.
- The stage capture is byte-identical through time raster/frame and every
  magnitude/phase operand. Forward FFT and reconstructed-frame differences are
  only `8.8e-8` and `5.2e-6`; pitch-clocked cycle reconstruction increases the
  residual to about `0.056`.
- Unison group layout and jitter come from shared `UnisonCore`. All assigned
  Guides have zero noise, offset, and phase, so lifecycle seed mapping does not
  explain this preset's difference.
- Cycle 1 changes from frame 40 across fresh processes even with Unison and all
  effects disabled. Cycle V2 repeats exactly. This independently blocks fixture
  admission until the Cycle 1 startup instability is localized.

Artifacts:

- `/tmp/cycle-icycle-unison-baseline/comparison.json`
- `/tmp/cycle-icycle-no-unison/comparison.json`
- `/tmp/cycle-icycle-unison-stages/comparison.json`

Update: Cycle V2 had treated the 129-point Unison preview trajectory as an
audio-time pitch buffer. Prepared oscillator regions now resolve the pitch
Envelope into the existing cycle-envelope bank and advance one mature playback
cursor per lane. At MIDI 48, every captured stage through reconstructed frames
is byte-identical; pitch-clocked residual falls to `2.6e-5–4.6e-5`, final
alignment becomes zero-lag, and the full effect graph reaches `0.99825`
correlation with `0.0592` residual.

Update: Cycle 1 latches its current reconstructed frame into past-frame storage
after each successful oscillator render call. Cycle V2 retained the older past
frame across calls. Restoring the mature boundary raises the effect-free MIDI
36–72 matrix to `0.98602–1.00000` correlation and lowers residuals to
`0.0011–0.1667`. The full graph reaches `0.98425–0.99997` correlation with
`0.0076–0.1768` residual. The stage capture now includes the complete composed
cycle, confirming that the earlier frame-8 divergence entered before Hermite
resampling. The neutral shared-frame clock also retains Cycle 1's float
frequency precision and fractional lane-cycle starts.

Final update: the remaining Cycle 1 variation came from the live device
advancing effect and master parameter smoothing by a timing-dependent amount
before offline capture. The capture boundary now settles the existing
waveshaper, IR, EQ, and master parameters to their authored targets after the
device is suspended and prepared. Realtime smoothing is unchanged. Three fresh
waveshaper-only renders now match byte-for-byte, as does the complete two-render
MIDI 36–72 matrix in both engines. Icycle is admitted as a verified fixture;
artifact: `/tmp/cycle-icycle-full-settled-matrix/comparison.json`.

## Resolved: preserve Cycle 1's effective Envelope cross-section

Context:

- `dynamic=false` applies to live rerasterization, not to the red/blue grammar.
  Removing the explicit zero source was therefore structurally plausible, but
  it did not preserve the mature renderer's audible behavior.
- Cycle 1's `EnvRasterizer::updateValue()` updates smoothed targets. Its
  `SynthesizerVoice::updateSmoothedParameters()` is empty, so the current
  red/blue values consumed by rasterization remain at their initialized zero.
- Cycle V2's general Envelope inputs retain their intended absolute Voice
  Context modulation. Imported factory graphs represent the Cycle 1 defect
  explicitly with one `legacyEnvelopeMorph` constant-zero source.

One-note diagnostic reruns after the correction produced:

- Icycle MIDI 48: zero lag, `0.97464` correlation, `0.2238` gain-matched
  residual, `1.64 dB` spectral error, and `0.1009` cyclogram difference.
- Guitar 3 G MIDI 48: `-451` sample candidate lag, `0.30399` correlation,
  `0.9527` residual, `10.51 dB` spectral error, and `0.9325` cyclogram
  difference.

Those failing artifacts are `/private/tmp/cycle-icycle-envelope-ownership-rerun-fresh/comparison.json`
and `/private/tmp/cycle-guitar-envelope-ownership-rerun-fresh/comparison.json`.

After migrating all 191 affected graphs, Guitar 3 G MIDI 48 is zero-lag at
`1.00000` correlation, `0.0008` residual, `0.03 dB` spectral error, and
`0.0006` cyclogram difference. Icycle is zero-lag at `0.99996` correlation,
`0.0087` residual, `0.15 dB` spectral error, and `0.0117` cyclogram difference.
Cycle V2 repeats exactly; Cycle 1 retains its separately documented
process-level nondeterminism. Current artifacts are
`/private/tmp/cycle-guitar-legacy-envelope-rerun/comparison.json` and
`/private/tmp/cycle-icycle-legacy-envelope-rerun/comparison.json`.

Current status: graph/runtime semantics corrected. Icycle is close but below
its declared correlation/residual thresholds; Guitar 3 G has a material open
parity gap. Neither prior parity claim is readmitted.

Product update (2026-09-13): the factory `legacyEnvelopeMorph` compatibility
nodes described above are intentionally removed. Normal implicit Voice Context
modulation now takes precedence over exact preservation of Cycle 1's stuck
Envelope cross-section.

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

## Resolved: preset-port manifest source location

Context:

- The Cycle 1 `saw.cyc` and `organ-2.cyc` fixtures moved under the preset
  library's `old/` directory.
- Manifest tests now resolve those tracked fixtures at their current location.

Current status: resolved; the full converter test module passes.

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

## Open: normal JUCE comparison run trips reconstructed-frame amplitude guards

During the 2026-11-03 user comparison run, normal JUCE Cycle repeatedly emitted
`JUCE Assertion failure in SynthFilterVoice.cpp:214` and `:215`. These guard
`fabsf(accumBufs[0].front()) < 1000` and the corresponding right channel after
ReconstructedFrame capture. Log: build/cycle-normal-user-play-20261103.log,
lines 1118-1125. Exact preceding preset/edit is not established; the app later
closed normally. Status: open original realtime/DSP finding. No waveform-value
fix or causal link to the separate Qt stack-smash abort is claimed.


## Addressed: Cycle v1 Waveshaper Undo leaves the audio transfer at the dragged shape (2026-11-05)

Independent original pointer traces at RT0/RT1 restore mesh coordinates and the
FX waveform after Undo, but the full real linInterpTable lookup remains exactly
the post-drag table. Entry0 remains -0.999183893203735 instead of the original
-0.99770200252533. Four first/repeat receipts match byte-for-byte (4,286,329 bytes).
This observes the live transfer cache; no physical audio recording is claimed.

WaveshaperUI lacked VertexTransformReplay preparation, while queued SourceWaveshaper
updates FX and its DSP node has no target. The bounded authored-point slice now
reuses the existing replay seam and real owner.updateDspSync through one admitted
source facade, retaining the original graph cadence. Status: shared replay
correction verified. Corrected first/repeat receipts match 4,286,197 bytes, and
all 2048 transfer samples restore exactly on Undo/Redo.
Forward input, frames, coordinates and graph phases remain unchanged. No general
audio refactor. Evidence: build/qt-waveshaper-points-integrated/
original-replay-analysis.json and c1-{first,repeat}; original source and binary hash
are preserved separately from the corrected reference gate.

## Addressed: low device rates undersize internal-rate effects and use a fallback resampler ratio

The native Audio settings integration on 2026-11-13 selected the actual ALSA
8000 Hz entry after an ordinary buffer-size change. All UI assertions completed,
but the process exited SIGABRT with repeated `Buffer.h:165` (`newSize <= sz`)
and `corrupted size vs. prev_size`. GDB stops in the actual audio callback at
`ReverbEffect::processBuffer:56`: a 512-frame device block becomes 2822 internal
44.1 kHz frames while Reverb capacity was prepared from device frames. The same
source boundary sizes active IR from raw device frames. Separately, the existing
Arithmetic rate table falls back to 1:1 for 8000 Hz, while block conversion uses
44100/8000; these disagree at the existing Hermite/ring boundary. Reverb mixing
also passes full capacity to an equal-size VecOps multiply with an actual-block
view, which is invalid for varying internal block lengths.

Evidence: `build/qt-settings-integrated/audio-native-integration/audio-main-dpr1/`
and `audio-assert-diagnosis/gdb-trap.log` (audio thread stack). This is a shared
source path present before the Audio page. The bounded fix stays in the existing
internal-rate/preparation and convolution owners; no advertised rates are hidden.
Safe capacity/partition guards fail before old unsafe writes. Current real-Synth
8000→44100→48000→8000 notes with Reverb/IR pass 986 assertions; actual native Audio
DPR1/2 runs exit cleanly. Original Release C1 at 8000 Hz captures two progressing
stereo 800-frame callbacks without assertions (`build/as-c1-audio-post-8000`); those
silent captures do not claim nonzero authored output or a pre-fix original crash.
The old ideal-convolution FFT endpoint discrepancy remains separately open.
Design and final evidence are in `cycle-v1-native-settings.md` and
`build/qt-settings-integrated/audio-native-integration/verification.json`.


## Open — frozen morph 48 kHz audio reference predates later DSP corrections

The unchanged cold-source morph test stops at `audio/filter/48000`, first
differing audio byte 12 of 1,048,576. Both historical morph corpora contain the
same old audio. A later shared Reverb/internal-rate correction (`2d59123a`)
explicitly permits changed 48 kHz wet output; this is a relevant historical
boundary, not proof of the specific byte's cause.

A bounded attribution build retains current DSP, dependencies, SDK and class
layout, replacing only the morph owner/panel cpp bodies with `bd258636`. Current
and baseline both retain the strict failure. Their complete captured trace JSON
and all 1,048,576 PCM bytes match exactly at both 44.1 and 48 kHz. For this cold-source path, the morph
changes are excluded by this comparison. The remaining two audio scenes
after the first failure were not exercised; no audio tolerance or golden was
changed. The wider original suite remains 13 pass/1 fail, while the thirteen
non-audio-reference morph cases separately pass 1,180 assertions.

Evidence: `build/qt-morph-endpoint-integrated/audio-reference-attribution/run-first/`
contains sealed compile/link/run receipts and full JSON/PCM. Its original worker
returned 1 because a final Python predicate compared tuples with lists; the
separate `independent-qualification.json` revalidates all files, full payloads and
strict failures. Temporary objects/binaries/maps were removed after hash checks,
reclaiming 1,258,057,835 bytes. Reference maintenance remains open; this finding
does not require another DSP project before continuing frontend parity.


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

## Resolved: scoped preview preparation could retain a freed Envelope source

2026-10-25: the complete-tail test alternates a full demo-graph capture with a
scoped volume-envelope capture, then disables its scratch envelope and captures
the full graph again. LLDB stopped in `PreparedCycleEnvelopeBank::adopt` while
calling a freed source's `cycleEnvelopeConfiguration`. Region cache eligibility
compared mesh configuration revisions but did not compare preparation scope;
the scoped pass could evict a source while retaining its oscillator bank.
Region reuse now requires matching scoped step membership. The full/scoped,
disabled-envelope and cancelled-capture contracts pass in
`TestPlaybackCursors.cpp`. Evidence: `.context/full-tail-crash-lldb.log` and
`.context/full-tail-ctest-fixed.log`.

The wider Unison/grid follow-up retains eight failing cases (nine assertions),
including empty factory-mesh expectations, missing preset fixtures and a frame
latch tolerance. All reproduce with the prior DSP baseline binary. Exact cases
and comparisons: `.context/full-tail-regressions.xml`,
`.context/full-tail-baseline-cases.json`, `.context/full-tail-baseline.xml`.

## Open: empty Guide fixtures emit SignalBuffer assertions in passing tests

2026-10-25: the focused `[detail],[release-timing]` selection passes all twelve
cases but logs three `SignalBuffer.h:123` assertions after empty
`CycleV2GuidePreparationRasterizer` meshes. These are incidental to Spy header
painting; no app assertion or crash was observed in the isolated annotation
fixture. Evidence: `.context/spy-adsr-tests.log`. Investigate empty Guide input
materialization separately from the passing release-duration assertions.

## Resolved: Trombone without an IFFT phase input played at callback cadence

The factory Trombone graph connects spectral magnitude to IFFT without a phase
input. Ordinary `FftBlockwiseDsp::inverse` supplies zero phase in that case, but
`SpectralOscillatorFrameRenderer` required both inputs. Its rejection reproduced
in the factory preparation regression and allowed ordinary callback-block output
instead of pitched oscillator reconstruction.

The prepared renderer now accepts an absent phase input and zeros its existing
phase scratch buffer. Connected phase inputs must still come from the region.
Factory preparation and rendered periodicity regressions cover Trombone, including
127/256/512-frame host partitions. Live 44.1 kHz/512 captures of MIDI 60 and 72
showed median normalized period correlations of 0.9969 and 0.9972 at the expected
169- and 84-sample periods. Evidence: `.context/trombone-live-pitch.json` and
`scripts/fixtures/cycle-v2-agent-trombone-pitch.json`. This fixes optional-phase
preparation; the general unsupported-region fallback follow-up above remains open.
Status: resolved 2026-11-11.

## Resolved: output waveform overflow did not indicate device-output clipping

2026-11-14: ten working-tree presets at MIDI 60/full velocity have default-output
waveform peaks 1.134–4.896, but actual single-note audio peaks only 0.074–0.327.
Live callback captures confirm Subbass 0.262, Fuzz Square 0.196 and Bright Lead 4
0.302. The pre-wet waveform sums stereo channels and precedes the renderer's
fixed 0.125 output gain (-18.06 dB). Its +/-1 viewport therefore crops signals
well below final output unity. This is a display calibration/semantics mismatch;
removing attenuation would hit the final limiter for nine of the ten captures.
Method, complete table and ownership: cycle-v2-output-amplitude-validation.md.
Raw evidence: .context/output-amplitude/results.json and live-results.json.
No production audio/gain changes made.

Resolution 2026-11-14: at the user's direction, live/offline output now defaults
to unity and continuous waveform capture averages stereo L+R. All ten measured
waveform peaks halve exactly; new default WAVs equal the prior explicit-unity
captures byte for byte. Three live callback checks reach the final 1.0 clamp.
The pre-wet tap and final +/-1 clamp are retained.

The broader offline checks retain eight pre-existing failing cases (missing
legacy preset fixtures and the spectral secondary-value expectation). The same
eight reproduce in the independent b87afb37 binary; evidence:
.context/output-amplitude/offline-baseline-tests.log. Focused gain and waveform
regressions pass. No workaround for unrelated baseline failures was added.

### Cycle VST3 discovery

Opening build/plugin-debug/cycle/Cycle.vst3 in the DAW scan worker crashed in
DocumentLibrary::getSize from PluginProcessor::getNumPrograms. The processor
initialised an empty repository. A separate debug JUCE StringHolder release
abort on module load disappeared when the macOS host stopped exporting symbols.

State synchronisation then crashed in XmlElement::writeElementAsText. Settings
gave the plugin a dangling child and attempted to serialize transient settings
with empty keys (juce_Identifier.cpp:61). Transfer ownership and skip unnamed keys.

A restored VST3 sometimes crashed in EnvRasterizer::renderWaveformOnly on the
first note. The embedded document header overwrote the plugin settings at
offset zero. Direct document restore also skipped FileManager mesh rebinding.
Use a separate preset stream and the normal preset load lifecycle.

### DAW startup device discovery

One debug session on 2026-12-22 logged CoreMIDI error 580 and two
juce_CoreMidi_mac.mm:595 assertions before the first plugin loaded.
Project reopen and offline render continued. The DAW now creates its audio
device manager on first live play or audition so editing and offline work do
not initiate host device discovery. The OS error may recur on a live device.

### DAW first-play pitch

On first play with a 44.1 kHz device the host let its 48 kHz graph run
during an asynchronous reload. That ratio lowers pitch by 1.47 semitones.
The host now prepares the graph in place before playback. On 2026-12-24
the release Happy Arp session reported 44.1 kHz for all three Cycle instances
immediately after Play and a second later with programs unchanged. The
first-buffer fixture checks sample offsets at both rates and silence without
transport advance while an off-thread device change awaits preparation.

### Cycle fixture headroom

With SimpleBass and Plucked summed at unity, the two-track test reported
441 over-range samples at 48 kHz and 415 at 44.1 kHz. The test now sets
the master to -9 dB and requires zero clipped samples for this preset pair.
The five-track Low Orbit mix already had independent gain staging.

### Happy Arp preset checks

Rendering Happy Arp with the debug Cycle VST3 triggered empty srcBuffer
assertions at CycleBasedVoice.cpp:574. SimpleBass on bass triggered 34
in beats 64–80 at both 44.1 and 48 kHz. Epiano on the counterline
triggered 24 in beats 0–16 at 48 kHz. With Subbass, Plucked2 and Plucked
the full 32 bars rendered at 48 kHz without assertions or clipping.

Cycle's internal 44.1 kHz oscillator needs 2,141 samples per period at
adjusted note 28. The next power of two is 4,096. The FFT and fade tables
stopped at 2,048, so a missing map entry selected the eight-sample table.
Extending both tables through MaxCyclePeriod removed all 34 voice assertions
in the same passage. The host fixture now renders note 28 with SimpleBass
soloed to check for actual output.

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
