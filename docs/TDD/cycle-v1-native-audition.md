# Native keyboard audition and accepted-preset playback

Status: implemented and verified in the standalone native application.
Complete the existing native keyboard's real synth output and safe preset loads;
retain C1's preparation/UI interleaving through one shared playback owner.
Device-settings UI, plugin hosting and a new DSP parity project are out of scope.

## Authorities and ownership

`CycleKeyboardInput` already drives `AudioHub::getKeyboardState()`;
`AudioHub::processBlock` injects its MIDI and invokes the selected real processor.
`AudioSourceRepo::setAudioProcessor(SynthSource)` owns synth selection and its
existing preparation/pending-action boundary. `CyclePresetPreparation` owns
padding migration, voices, effect meshes and sample-period preparation unchanged.
`AudioHub` owns JUCE devices, callbacks, sample rate, block size and live capture.

Compose one `CycleAudioPlayback` in `CycleEngineBootstrap`, borrowing those
services plus `Document` and `Settings`. C1 `FileManager` and native
`PresetSession` supply their original phase timing; neither repeats playback
policy. Keep the owner small and free of DSP, mesh traversal, codecs and Qt types.
Actual own-synth selection and physical-device readiness are separate facts:
null stays cold, own synth permits replacement, native foreign processors reject.

## Fixed phase API

- `startOutput() -> Result{running,error}` ensures the saved/default real device,
  prepares the accepted preset through existing phases and selects/resumes it.
- `stopOutput()` stops callbacks, own notes and queued indirect keyboard events,
  then unselects the own processor; ordinary stop permits a newer request.
- `shutdown()` closes admission before stopping; engine quiescence cannot be
  undone by an unready observer starting another output operation.
- `canReplacePreset()` admits null or the actual owned synth, never a foreign one.
- `requestPresetLoad(SelectSynth)` preserves C1's explicit switch-to-synth intent
  and its outer pause position; native accepted loads preserve actual selection.
- `currentLoad() -> LoadTicket` captures operation serial, document identity and
  resolved `SelectSynth` / `PreserveSynth` intent.
- `beginPostLoad(ticket)` delegates padding migration, then voices when required.
- `prepareEffects(ticket)` delegates existing effect preparation exactly once,
  including cold native inspectors which already require these bindings.
- `prepareSamples(ticket)` delegates sample-period work when playback is required.
- `resumePrepared(ticket)` selects/resumes only current completed work; cold
  preserve remains null and this method never implicitly opens an output device.

Each phase checks its ticket before work and after foreign callouts. This is a
fixed accepted-load sequence, not a general callback or nested-load framework.

## Pause before resource mutation

Register the playback Document listener **before `constructGuides()`**: C1's slot
is `Initializer::instantiate`'s APP section; native's is `initialiseCold` after
runtime Document construction. Defer synth/source-repo lookup until backend
construction finishes. The early constructor must not access unbuilt services.

`GuideCurveRuntime::documentAboutToLoad` sets `loading` and clears prepared mesh
identities under its resource lock. A later render then sees unavailable, zero
or empty tables. Its scoped access protects a running render, not the next block
before a later listener pauses. Mesh bookkeeping and graphics-cache listeners
must also run after the shared pause. Native Session pause-last is insufficient.

Stop/wait for callbacks with **no source/audio/model/render locks held**, then
stop voices and discard pending indirect keyboard events while preserving held
keyboard state. Use the existing keyboard-state operation, not private JUCE
access or a second MIDI queue. Original note-off-before-suspend permits a final
callback to consume queued note-on and restart a voice after voices were stopped.
Only after callbacks stop may input targets and audio-visible resources retire.

AboutToLoad captures the new identity and advances the load serial; an earlier
C1 explicit pause is idempotent. HasLoaded records readiness only. Native's later
Session listener invokes the fixed phases after Guide/Mesh/Modulation completion;
C1 invokes them after `Document::open` returns at the original interleaved slots.

Document increments identity before AboutToLoad and decrements loading depth
before HasLoaded. Capture identity during load; require depth-zero/current file
context at completion. AboutToLoad's empty accepted file is not the final path.
A successor request retires the old ticket, preventing old preparation/resume.
Native decoding/admission remains before acceptance, so refused files retain
valid playback. Do not redesign Document's general reentrant codec semantics.

## Exact replacements and shutdown

In `FileManager::openCurrentPreset`, replace all-notes-off plus standalone
suspend with the shared request at the same pre-unload/pre-UI-lock position.
Keep plugin suspension unchanged. In `doPostPresetLoad`, replace direct
migration/voice, effects and sample calls with the corresponding guarded phases
at their current positions, and final select-synth/resume with `resumePrepared`.
Keep combo, scratch, background, zoom, morph, envelope, controls and plugin work
between those slots; abort remaining old phases when the ticket retires.

Native Session replaces its blanket active-processor refusal with shared own-
source admission. Keep input/history retirement and model publication there;
delete direct migrate/effect calls when shared phases replace them. Cold loads
retain their existing migrate/effect cost. Native main requests output after its
initial accepted preset and stops it before session/models/engine destruction.
Engine quiesce delegates callback/note stopping before taking source locks for
sink/effect unbinding. Remove the playback subscription before borrowed services
die; preserve C1 plugin teardown. Add no foreign callback under write exclusions.

## Device and controller facts

Preserve Settings' initialization order and native automatic-device suppression.
Centralize idempotent configured-output readiness in AudioHub, shared by the
original Settings request and explicit playback start. Implement the declared
`Settings::getMidiSettingsElement()` using its existing DEVICESETUP child lookup
and remove that inline lookup duplication; add no parser or device-settings UI.
AudioHub's ready notification also occurs on error: running requires an actual
valid device/rate/block size. Report its real failure without disabling editing
or silently selecting an invalidly prepared source; repeated start is idempotent.

Initialize the actual source's `ModwRouteAction` value to `0.f` **once at source
construction** before initial voice preparation triggers it. Preserve genuine
controller values on reload; do not inject test CC1 or change the unrelated
`PendingActionValue<T>` template's value semantics. Dropping indirect keyboard
events must neither restart an old note nor clear another input's held state.
Root verified `/dev/snd` and the Pulse default sink **SteinbergUR12**. Subagent
device-query restrictions are not device absence. Root runs live proof using
existing device selection; do not change system audio preferences.

## Proof, costs and completion

Reuse real engine fixtures: genuine `AudioHub::prepareToPlay`, source selection
and processBlock prove offline output without a fake device/startWithoutDevice.
Test keyboard press/two-key movement/release with finite nonzero real audio,
first activation without fabricated CC, active accepted/rejected load, queued
notes, held state, own/foreign admission, stop/restart and normal teardown.
Root must also capture actual native device callback output and truthful failure.
Per-note work adds no history, mesh copy, serialization, Guide/table preparation
or graphical DSP rebuild. Device/load preparation stays at existing boundaries.
Completion requires shared C1/native delegation and deletions, focused semantic
and operation-count proof, live application evidence, style/refactor review and
a coherent commit; then continue the remaining migration slices.


## Implementation responsibility review before verification

The owner is 225 cpp / 63 header lines: one fixed serialized
playback protocol over original collaborators, with no DSP or MIDI algorithm.
AudioHub remains approximately 260 lines of device/callback transport. Its actual
output-device check includes an active output channel, rate and block size.
Construction through the phased Guide entry also installs the pause listener
first, so manual phased clients obey the same ordering as cold/C1 startup.
Original source selection remains observable: stopping must call allNotesOff even
if the owner last considered itself paused, because AudioSourceRepo can genuinely
select/process the synth independently. Voice.stop retains quiet idempotence.
Complete source unselection and ticket retirement before the device's unready
notification, which may start a successor; the old stop must do no later cleanup.
Engine shutdown closes owner admission before that same callout; the native
DeviceRestart case proves both ordinary restart and permanent quiescence.

PresetSession grows 1205→1215 cpp lines, retaining construction, event batching,
authoring-service routing, history and publication. This change deletes its
local resource preparation and active-source decisions in favor of one playback
collaborator; the extra lines are fixed phase/lifetime delegation. Its large
facade still needs the recorded composition review before another authoring
workflow. A focused next extraction should own subscription/delivery, mutation
batching and pending typed source refreshes together, deleting DeliveryState,
Mutation, Delivery and the parent flush/subscribe queue machinery. Keep command,
resource and playback policy in their existing owners; do not make a partial-class
helpers dump or another all-domain switchboard. Audio activation adds no domain
algorithm to this parent and does not require that unrelated extraction first.

Native main requests output once after the first accepted file, including a
later successful Open after a refused initial CLI path. It does not sound seeded
inspection content for a failed open. The startup connection is disconnected
before local teardown; aboutToQuit cancels keyboard pointers and quiesces before
models or the borrowed console sink die. Console construction still precedes
activation, and its runtime sink remains control-thread-only.


## Verification and remaining frontend scope

Three real-source native cases pass 682 assertions, including genuine AudioHub
keyboard processing, own/foreign admission, both Session/direct Document loads,
queued note rejection with held-state/CC preservation, stale phases, restart and
terminal quiescence. The 33 related native cases pass 2,604,579 assertions using
captured Pencil baselines. Root's live Qt case passes all 3 phases without skips:
44100-Hz stereo callbacks return 4410 frames/channel per capture, nonzero finite
press/glissando/release data, no old voices after a held load, and new-preset sound
on subsequent movement/press. Actual application captures are under
`build/qt-native-audio-integrated/manifest.json`; the final live log is
`build/native-audio-live-final.log`.

Unavailable output is tested with a deliberately empty **process-local** ALSA
configuration, without changing system/user device preferences or providing a
fake device. Actual native main showed its real console error and exited0.
The focused editing check then reproduced a real failure: AudioHub overwrote
44100/offline block metadata with zero setup values on unsuccessful device open.
`build/native-audio-unavailable-before.log` fails at 0 vs44100. The implementation
now publishes rate/block changes only after a valid output opens. The targeted
failure/edit/undo/load case passes 25 assertions. Refreshed actual-main captures
cover working output, unavailable output and a refused initial file; all exit0
at 1920×1016. The refused initial file does not start seeded inspection audio.

Caller review found C1 automation's raw Document.open bypass. It now delegates
FileManager's existing complete path; internal open methods return the exact
Document acceptance result, avoiding same-file false positives. The standalone
IR reference fixture requests SelectSynth before its direct load/post-load
capture; original expected numeric records remain strict. Plugin timing remains
unchanged. Existing C1 CLI fixtures are the automation entry; no private test seam
or timed report framework was added.

Final Ubuntu Standalone Debug builds pass with explicit parallel6:
`build/native-audio-verified-build.log`, `build/native-audio-c1-caller-build.log`
and `build/native-audio-source-regression-build.log`. Six original real-source
cases pass 8,775 assertions against the frozen explicit-controller PCM oracle.
Five regular preset-preparation cases pass 872 assertions; the initially skipped
sealed reference is supplied and passes separately (one case / 77 assertions).
The original C1 IR reference remains exact (one case / 2,003 assertions). Both
native application/document no-legacy link boundaries pass.

Refactor/style review confirms fixed phase orchestration in the shared owner;
rendering, MIDI processing and preparation recipes stay in their existing owners.
C1 automation delegates FileManager instead of bypassing the accepted-load phases;
its 4,649-line source has no growth or new policy in this slice. Device callback
attachment/readiness lives only in AudioHub; pause/load admission and phase
retirement live only in CycleAudioPlayback. The modified visualization paths add
no scalar sample/bin/pixel math. `git diff --check` and the architecture audit
pass; clang-tidy is unavailable. Final model, GUI and app logs contain no JUCE
assertion/leak reports or Qt runtime errors. Expected unavailable-device driver
warnings and the deliberately displayed Console error are retained as evidence.

Device-settings UI, plugin hosting and sample spectral workflows remain outside
this slice. Full frontend parity remains incomplete; continue Envelope authored
selection/Loop/Sustain next, with the bounded Session composition review above.
