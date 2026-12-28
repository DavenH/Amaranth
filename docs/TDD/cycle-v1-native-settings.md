# Cycle v1 native Settings

Status: the supported standalone Audio, Visual and Quality pages are implemented
and verified on Linux. Full frontend parity and the morph-performance comparison
remain in progress. Sample modelling remains outside supported scope. Positive
ControlPanel/Bluetooth capabilities still need their platform/hardware proof;
this Linux device exposes neither. Do not add placeholder tabs or make global
restart-persistence repair a prerequisite for runtime settings.

## Authority and end state

QualityDialog owns the original choice IDs, fallback display selections,
oversampling coupling, resampling, control-frequency preparation, smoothing,
dirty decisions and geometry. Extract that policy into CycleQualityOptions and
the layout into QualitySettingsPresentation, used by both C1 and Qt. Delete the
old C1 switches and layout decisions. Qt translates owning values/strings and
events, captures existing preset/file context for delayed choices, and owns its
window lifecycle. It must not copy quality policy or prepare a second DSP path.

Preserve the original asymmetric behavior: realtime factors 1/2/4/16 can raise
render factor/subsampling; render may subsequently be lowered. Realtime changes
and smoothing have no explicit dirty/Undo publication. Changed render factor,
resampling and control order mark edited without Undo. Smoothing uses the
original integer XOR. Control labels 40/180/500/3000 Hz map to orders 10/8/6/4 and
call the existing SynthAudioSource::controlFreqChanged. BSpline is a stored legacy
choice but has no visible menu row. Native refresh must not create a new
malformed-setting recovery policy.

C1's callback receives its existing asynchronous dirty publisher at the original
mutation points. Native applies the same operation then uses PresetSession's
existing no-Undo publication. Preserve the original plugin latency expression's
actual left-associative meaning and call order; this does not add plugin hosting
or certify a plugin build.

One Quality operation has bounded fixed-size choice lookup and existing source
effects. No graph, mesh or sample traversal, snapshot, serialization or unrelated
graphics preparation belongs in this UI adapter. Saving/reopening uses the
existing complete preset writer. Existing standalone global/device persistence
issues remain separate.

## Concrete visual and interaction contract

The original Release app's real Edit → Settings window was captured before the
Quality extraction. Evidence: `build/qs-original-fourth/` (closed page) and
`build/qs-original-popup/` (actual Resampling popup). Both have unchanged inputs
and clean filtered logs. Earlier capture attempts are retained: expected nominal
client dimensions were wrong, WM_NAME is used by this JUCE peer, and the first
physical tab click missed the actual tab. Only the confirmed Quality images are
reference evidence.

JUCE declares 620×500 content but its window setup order produces a 622×528
client. Native preferred client size follows those actual pixels, with the
30-pixel top tab band and original shared control layout. Realtime/Render choices
are 104×30 at x317/453; Oversampling y156, Resampling y202, rate y248. Label ink
uses the original 5/1 insets. The smoothing tick is a small grey outline/fill,
not a large orange check. Closed bodies reuse IndexedComboItem without indexing;
popups reuse the existing black-striped background/row presentation and original
ideal row-size calculation. Extract only the absent tick paint facts for both
toolkits. Qt ComboBox and CheckBox retain their actual event/state handling.

The native utility dialog has working Visual and Quality tabs, normal/short layouts,
modality/transient Main ownership, centering, Escape/close/reopen and focus return.
Minimum width preserves readable paired columns; a shorter view may scroll. No
Apply/Cancel transaction or unused footer is introduced. Accepted changes remain
when the window closes, as in C1. Sample placeholders are omitted; the concrete
Audio page is composed separately.

Every closed-popup key intent, including printable search, captures fresh preset
context. Unused no-op-key intent retires on settled focus loss. An open popup
keeps its original context until completion/cancellation; it must never capture
a fresh context during late activation. Test H/S search and the two-no-op
Home(A) → Home(B) → return A/Down sequence. Also test actual open-popup preset
replacement, cancellation and focus transfer. Source review caught and corrected
the initial keyboard lease defects before application; runtime remains required.

## Verification checkpoint

Actual Edit→Settings Audio workflows pass all six reported QtTest checks at
DPR1/2, including current/no-op choices, keyboard channel/MIDI activation,
retained rows, label double-click, Test dispatch, rate/buffer changes, None/start
recovery, close/reopen/tab retirement and normal/400px-short layouts. Each scale
retains twenty PNGs. Quality passes six checks at both scales; Visual passes five
at both scales. See `build/qt-settings-integrated/audio-native-integration/`,
especially `popup-fit-audio-final-dpr1`, `popup-fit-audio-green-dpr2`,
`popup-fit-quality-dpr2` and the earlier unchanged Visual acceptance runs.

The stationary-cursor keyboard failure is retained before/after its narrow
hover-arbitration fix. Physical mouse-open/Home/Return, first row-center movement,
outside-popup movement followed by entry, and keyboard→mouse→keyboard pass after
the final popup geometry change (three reported checks per sequence). The earlier
uninstrumented DPR2 failure remains in its receipt; passing traces do not establish
its cause. Current public activation/model/history assertions remain strict.

Actual over-width popup containment fails before the layout fix. Current output
popup width 618 has measured 2px left/right gaps in the 622px client; all controls
retain at least their configured positive margins. The long actual device label
uses the existing cached ellipsis paint and remains fully inside the viewport.
Default/fitting labels retain exact pixels. Five relevant rendering cases pass 602
assertions, including the new seven-assert overflow contract. The bounded width is
an explicit native geometry/text adaptation; C1's separate popup peer can extend
outside Settings. No menu navigation or focus state machine is copied.

Actual manager/no-op/recovery/external-MIDI cases pass 88 assertions in two cases.
Native Audio/Quality/Visual regressions pass 3537 assertions in eleven cases; Save
adds 93 in three. Internal-rate contracts pass 4478 assertions in two cases, and the
complete legal-minimum convolution stream passes nine assertions. The real Synth
case includes 986 assertions across 8000→44100→48000→8000, enabled minimum-size Reverb
and IR, finite nonzero notes, stable working storage and zero VecOps size errors.
The shared graphics suite passes 99 cases/293975 assertions; two external-reference
cases are explicitly skipped. The old ideal-FFT Dirac failure stays unchanged and
separately tracked; this is not a claim that the entire convolution group passes.

Debug and Release Qt plus original Release Cycle build. Both native applications
pass NoLegacyPresentation. The SDK forward/reverse/idempotence protocol preserves
unrelated modifications. Fresh original C1 Audio is RGB byte-identical to the old
closed-page reference (`build/as-c1-audio-post-closed`). Its actual 8000 Hz selection
and two progressing stereo 800-frame callbacks complete without assertions
(`build/as-c1-audio-post-8000`); those silent captures do not claim authored nonzero
output. The first post-extraction channel snapshot still shows the old tick; the
later same-output snapshot shows the intended second pair. Preserve that phase
qualification rather than infer manager masks or exact no-op image equality from
the first frame. Independent actual-owner tests establish those mask/default rules.

Final LLVM18 checks ten production units with no new findings. Sixteen unchanged
DSP sites are qualified against the exact old source. Refactor/style review,
source/SDK stability, touched-file sizes and visual/hot-loop checks are recorded
in `audio-native-integration/verification.json`. The temporary resize-discriminator
hooks were removed after retaining their exact source and readback evidence.
Their clean later frame does not establish the earlier intermittent artifact's cause.

A bounded actual Release idle comparison records old 2.0%/new 2.6% of one CPU core
(medians of three 5s windows after startup). Both own the same 44100 Hz stereo stream,
OpenGL/threaded backend and 1920×1016 Main; both close cleanly. The preserved old
binary's historical source provenance is unverified and an unrelated browser
stream shares the audio server. This is an as-built process-CPU observation, not
unique pump attribution, input-stall/GPU measurement, morph speed or a C1 ratio.
Full morph latency remains in the performance TDD. Detailed receipts retain failed
attempts, exact source/binary hashes and SDK-header qualification: the first Release
seal omitted .hh/.hpp; final legitimate popup builds seal all SDK module files.

## Refactor, style and continuation

CycleQualityOptions owns fixed quality choices, coupling, source effects and dirty
ordering. QualitySettingsPresentation owns original geometry and popup metrics;
TickBoxPresentation owns pure original tick facts. C1 and Qt perform toolkit paint
and routing. C1 QualityDialog shrinks 337→120 cpp lines; its old switches/layout
are deleted. The shared policy is 165cpp/74h, Qt model 165cpp/74h and E3's independent
read-only owner 230cpp/80h. No generic Settings framework, coordinator or hidden
JUCE selector is introduced. Semantic delta work stays bounded and does not
prepare unrelated graphics, scan meshes, serialize or create history.

Main.qml grows 786→802 lines across both slices. Responsibilities remain model
aliases (1–91), feedback/event/lifecycle routing (92–245), concrete utility-window
composition/shortcuts (246–383), and layout/control/canvas composition (384–802).
Its stable collaborators own state and algorithms. The sixteen new lines are
composition/routing only; there is no new domain policy or control state machine
in Main. Retain this explicit cohesion review before adding further settings;
Audio/Visual page ownership belongs in separate concrete page components.

SettingsWindow uses one repeated choice delegate and existing Qt controls, with
the original shared painters. Geometry, event/context capture, domain mutation
and toolkit paint remain separate. Style review expands C1's adjacent member
declarations; `git diff --check`, touched-file sizes and visualization hot loops
are inspected. Detailed receipts and the ordered completion checklist are in
`build/qt-settings-integrated/manifest.json`.

Continue remaining Envelope authoring, measured repaint work and full-frontend
criteria. Supported Settings pages alone do not complete the frontend;
sample modelling and plugin hosting remain outside supported scope.

## Implemented bounded Visual page

The real Visual page exposes the original five global preferences: Snap to grid,
Prevent line collisions, Update graphics during drags, Select with right click
and Use native file dialogs. CycleSettingsComponent in Dialogs.cpp is authority
for raw==1 checked display, accepted bool writes, labels and fixed row geometry.
CycleVisualOptions and VisualSettingsPresentation are the shared owners; both C1
and Qt delegate. Keep all existing snap/collision/right-select/realtime algorithms
and MeshDefaults' temporary collision override unchanged. No preset dirty/Undo,
Session notification, global repaint, source preparation or persistence repair
belongs in the five-setting boundary.

CycleOpenFileDialog is a narrow Qt factory/lifecycle boundary for the existing
preset and IR file callers. The actual Qt6.5.3 helper is cached after first use,
so a persistent dialog cannot switch native/non-native implementation merely by
rebinding options. Recreate the concrete FileDialog for each opening and capture
the shared original native request/directory exception before opening. Only
instance ownership/options/transient parent/browsing state belongs in this
component. Existing preset and IR owners retain all file/context/destructive-close
admission and accepted commands; no family switch, epoch, registry or decoder is
added. Late old-instance signals cannot retire/submit a newer opening. Retire
before close/destroy and exercise successor/teardown sequences through real dialogs.

Move the existing Quality body without changing its input/context behavior into
QualitySettingsPane before adding VisualSettingsPane. SettingsWindow stays outer
window/tab/focus composition. PresetOpenDialog holds the existing concrete menu/
shortcut chooser wiring, reducing Main802→798 lines. Shared geometry and toolkit
paint remain separate; C1's direct preference writes, row algorithm, local labels
and duplicate chooser-eligibility expressions are deleted.

Visual verification is recorded in
`build/qt-settings-integrated/visual-candidate/verification.json`. Six combined
Visual/Quality semantic cases pass 334 assertions, including all raw-value and
accepted-write quirks, unchanged history/dirty state and no preparation. Actual
Visual click/Space, five preferences, fresh preset/IR helper openings, retained
options, stale acceptance and approved close pass five reported checks/four images
at each DPR. The backend option proves the native request and its existing
fallback, not two different available desktop providers. Quality's extracted
pane passes six checks/ten images at each DPR. The real Guide snap preference,
two pointer movements and Escape restoration pass three checks.

Six focused preset/IR/toolbar workflows pass sixteen reported Qt checks. Three
existing realtime/right-selection rows pass seven checks. Exact IR overlay
comparison initially found only42 changed pixels: the retained yellow current
ring had moved after hover. Normalizing the same physical hover then leaving
keeps every authoring pixel and exact comparison. Its old standardButton lookup
and unapproved dirty-close expectation were also stale; the fixture now uses the
existing scoped Don't Save button and actual approval token. Failed attempts and
pixel diagnostics remain beside the green receipts. No domain behavior changed
to satisfy these fixture corrections.

Native normal/short pages are reviewed at stored resolution. Original C1 Visual
before/after extraction is RGB byte-identical at622×528; both actual captures
have stable inputs and clean filtered logs (`build/vs-original` and
`build/vs-shared-final`). DPR2 native normal is622×521 logical after OS fitting,
not a nominal528px capture. Debug and Release Qt/normal C1 apps and QuickTest
build; both newly built native apps pass exact NoLegacyPresentation exclusion.
LLVM18 checks nine production units: fourteen exact old sites and no new sites.

Refactor/style review keeps the shared policy57cpp/36h, native model97cpp/53h,
layout24cpp/29h and factory91QML lines. SettingsWindow374→145, Main802→798 and
C1 Dialogs779→777. The moved Quality pane owns its existing choice input;
SettingsWindow only composes concrete panes and lifecycle. The chooser factory
owns toolkit instances/options/browsing state; existing domain callers own file
admission. Old C1 preference writes, layout and chooser request expressions are
deleted. No scalar hot-loop math, mirrored render algorithm, new coordinator,
Undo/persistence repair or global repaint is introduced. The full Settings scope
is covered by the separate Audio boundary below.

## Audio page — technical design

The verified standalone page uses AudioHub's existing manager and playback source.
The checkpoint above records the bounded Linux acceptance and remaining limits.

Authority: Dialogs constructs the SDK AudioDeviceSelectorComponent with
0,0,2,2,true,false,true,false. Share those literal selector facts with the native
owner. The SDK owns device names/types/rates/buffers, Test tone, control-panel
restart and MIDI enumeration/enabling. Its private channel pairing, checked-bit
and min/max edits must move unchanged into juce_audio_devices and be used by both
the original SDK selector and Qt. No hidden selector, copied mask/name algorithm,
second manager/player/source or device-policy fallback is permitted. Repo-held
JUCE8.0.4 patch/manifest/check-apply-revert script pins SDK51d11a2b and five exact
pre/postimages with CRLF; preserve the two pre-existing unrelated SDK edits.
A later upstream export replaces this patch/guard, not a family of version paths.

Original capture now exists in build/as-c1-audio-closed and
build/as-c1-audio-popup. The clean 622×528 closed image is byte-identical to the
historical Audio reference (b3cecd4e…38a6b). Actual PulseAudio exposes many output
aliases and stereo channel rows plus Midi Through Port; never infer a two-row
inventory from the one selected name. Output starts at218,45 with Test alongside;
channels at218,75 (372×90), sample rate at218,184, buffer at218,214, MIDI at218,254.
Original popup extents can exceed the Settings client and need actual native
review. Native typography may improve legibility, but row/order/hit relationships
must follow these measured facts. Supported tabs are Audio/Visual/Quality;
Sample modelling is omitted rather than represented by a placeholder.

The original channel workflow (build/as-c1-audio-channels) visibly switches to
pair3+4; reselecting the same output preserves that image byte-for-byte. Restoring
pair1+2 and repeating it produce identical images. This is visible-state proof,
not a manager mask/default catalog RPC. Earlier End and one-Down None attempts
did not establish None: End is unsupported; Down selected the second real alias.
The separate Up-wrap/highlight/Return sequence is observed before SDK application.
All original captures seal the actual C1 target/link/object/archive/.d/source,
configuration and current SDK/library closure, with private child preferences.
SDK equality during capture is not backdated SDK compile-time provenance.

CycleAudioDeviceOptions owns actual manager observation, owning facts and typed
commands; AudioHub retains manager/callback/source ownership. AudioSettingsModel
owns Qt projection, one immutable opening snapshot/token, page activity and queued
notifications. Device choices never edit presets, mark dirty, create Undo or
request graphics. Snapshot work scales with actual device/MIDI/row lists, as the
original local presentation; opening/no-op key capture retains one shared State
in O(1). Actual activation revalidates relevant current facts. Current-item
activation must preserve C1 ComboBox's no-change notification behavior: reselecting
an output cannot reset manual masks/useDefault flags or reopen audio. Skip a
snapshot only when the backend reports no-op AND the current Qt projection already
matches; pending external A→B with stale A must still show chosen B immediately.

The existing Quality ComboBox delegate moves to SettingsChoice and is deleted
from the old pane; its ten input/lifetime handlers remain exact after literal
owner/data/commit substitutions. Audio supplies typed choices, actual channel/MIDI
rows and capability-backed actions. Keep row focus/selection stable, label/tick/
Return/double-click behavior, popup-first Escape, tab/close retirement and original
fresh-open Audio. No page registry, private Qt popup API or control implementation
belongs in Main; it gains only composition bindings.

External manager/MIDI notices need JUCE's real message dispatch. JUCE8 defaults
JUCE_MODAL_LOOPS_PERMITTED to0, while the repository's standalone presets already
enable it globally. Make that same requirement explicit for the native target
profile, including non-preset configurations: declare the existing native option
before lib and make macro1 PUBLIC on AmaranthLib. A private Qt-only define would
mix conditional SDK virtual interfaces. Rebuild linked consumers consistently;
do not describe the existing preset binaries as macro0. One app-owned JuceEventPump invokes the existing
public runDispatchLoopUntil(0) every20ms, with reentry/QPointer and explicit stop
before quiescence. It may sleep1ms idle or drain a Linux callback batch: this is
not a hard wall-time budget. No private Linux FD dispatch, per-page polling,
modal Cycle component or new event framework. Actual idle/morph overhead, external
notifications and frontend exclusion must pass before acceptance.

An explicitly failed output start retains a bounded receipt in CycleAudioPlayback,
which alone owns source/resource start and preset readiness. Real device selection
may retry that intent through existing startOutput; ordinary reconfiguration and
no-op choices must not restart/prepare another source. Consume the receipt before
foreign callbacks, guard current load/readiness, and clear it before explicit
stop/shutdown. None and closed/retired settings cannot resurrect output. Use an
actual no-device configuration to test recovery without disrupting the global
audio server. Existing restart-persistence defects remain separately scoped.

The SDK postimage guard and new options cpp are native-profile-only. Qt-off
C1/plugin builds retain their original selector without an export prerequisite;
the shared constexpr constructor facts remain available. Preserve unrelated root
optional-experiment changes and stage only this slice's hunks.

Candidate design, growth/responsibility/deletion review and exact normalized
Quality handler proof are in build/qt-settings-integrated/audio-page-candidate;
current-choice corrections are separately frozen in audio-page-noop-v2/v3.
Required runtime gates: guarded SDK forward/reverse/idempotence with unrelated
bytes preserved; actual manager masks/defaults and callbacks; Test tone/rate/
buffer/MIDI/channel commands; current-item no-op and stale projection; unavailable
start recovery; real external notice delivery through the pump; shutdown/reentry;
normal/short DPR1/2 images and text; existing Quality/Visual regression; both
profiles and NoLegacyPresentation. No source review marks these complete.

### Audio integration corrections

Actual Qt loading exposed inherited FINAL-property collisions (`availableHeight`
and `action`) and a fractional value assigned to integer `font.pixelSize`.
Use page-specific names and integer native text metrics; C++ compilation alone
cannot verify QML type loading. The first channel keyboard test then exposed
ListView selection resetting on replacement of the owning QVariantList snapshot.
Keep one QML ListModel inside DeviceRows and translate only the three primitive
row roles through set/append/remove. Qt retains delegates for value-only changes;
selection follows the existing row identifier across catalog replacement. This
is toolkit ownership/representation, not another channel/MIDI policy. Existing
SDK commands, exact mask rules and admission remain unchanged. Work is O(rows)
only when the page receives a snapshot, with no source/DSP or sample work.

### Internal-rate capacity safety gate

The actual 8000 Hz device entry exposed a shared unsafe source boundary; see
`audio-bugs.md` and the first audio-thread GDB stack. The authoritative
InternalRateBlockAdapter already owns 44100/deviceRate, phase and MIDI conversion.
Add a const maximumBlockSize bound and ratio read there; never query preparation
capacity by advancing its live convertBlockSize counter. SynthAudioSource resets
that adapter for every prepared rate, including returning to 44100. It uses one
maximum of host frames and internal-frame bound for control-side temporary/effect
capacity. Reuse existing Reverb and IR preparation queues; overwrite IR's existing
buffer-size notification with the actual processing capacity after AudioHub's raw
device notice, rather than preparing a discarded raw block and a second scaled
block. AudioHub's public device rate/block facts remain unchanged.

HermiteState consumes the same prepared adapter ratio instead of the incomplete
integer-rate table. Reuse the existing interpolation/ring algorithm. Preallocate
internal temporary storage at prepareToPlay, and preserve common 44100/48000
capacity/partition sizing. Reverb must use actual-block left/right/merge views for
all existing vector operations; changing capacity alone leaves mismatched VecOps
lengths. Correcting that pre-existing 48000 mix error may change formerly invalid
wet output; do not call it bit-identical DSP parity. No per-sample scalar math,
second renderer/resampler, new device owner or Audio-settings-specific DSP branch.

Required proof: a capacity assertion fails before the unsafe overwrite in an
existing real-source fixture; low-rate notes/effects, alternating internal block
lengths and low→44100→48000 reconfiguration remain finite with zero VecOps size
errors. The bound must be nonmutating. Re-run the exact actual Audio page sequence
and actual C1 at the same supported device rate. Record responsibilities/cost,
review the production diff, run targeted lint and commit only after this gate is
clean. The full frontend/performance goal remains incomplete.

The legal minimum Reverb kernel (4096) exposes one further invariant when the
working capacity grows: ConvReverb reduces its tail to fit the kernel, but left
its head larger than both tail and the neck convolver's half-tail block. Fix the
invariant in that existing shared init after tail reduction: head chunks must
stop at every neck boundary. Do not duplicate partition choices in Synth/Reverb.
Existing valid partitions and the streaming scheduler stay unchanged. A focused
existing-lib test compares the complete 2822/2823/short-block stream with the
mature VecOps convolution reference; the real-Synth test checks the partition
before processing so the old implementation fails without overwriting storage.

The complete convolution diagnostic distinguishes the repaired scheduler from
the old FFT endpoint defect: actual vs unchanged direct BlockConvolver differs
by max4.77e-7 / L2 5.36e-6, while both have the same0.0133489 L2 difference from
ideal convolution. Keep the original failing Dirac case unchanged and tracked.
The new scheduler test retains its ideal absolute guard and uses a stricter
mature-stream maximum/L2 oracle. This changes the test boundary with measured
evidence; it does not relax the old FFT contract or introduce a gain correction.


### Settings choice keyboard/hover arbitration prototype

The physical DPR2 Space/Home/Return probe with the cursor on the actual output
combo activates row 2 after Home selected row 0. A delayed stationary-pointer
hover replaces Qt's keyboard highlight. The explicit delegate hover binding from
Qt Basic is retained; its isolated physical run still fails. These are runtime
failures, separate from direct QtTest key synthesis.

Qt ComboBox remains authoritative for navigation, searching, popup lifetime and
activation. SettingsChoice reuses its existing public Keys.onPressed routing
before native dispatch to snapshot QCursor::pos and suppress delegate hover.
SettingsChoiceInput owns only the target/window lifetime and a public window
event filter. A nonsynthesized MouseMove whose global coordinate and current
QCursor position both differ from that snapshot restores hover before Quick
routes the same movement. Hover/layout entry alone cannot override keys. No key
or pointer event is consumed, except when notification deleted its receiver.
No device command, selection token, channel policy or domain behavior changes.

One helper belongs to each SettingsChoice; QPointer and connection teardown
bound its lifetime. Window/target replacement resets only this toolkit intent.
Work/storage are constant per helper/event; no rows, products or samples are
copied. Existing authored pointer helpers have different domain ownership and
are not reused as a menu facade. The stable end state is this narrow Qt boundary
or deletion of the helper and hover binding when a verified upstream ComboBox
fix preserves keyboard highlight until real pointer movement. No cloned menu
navigation or private Qt API is admitted.

The unchanged physical failure and first row-center movement, outside-popup entry
and keyboard-again sequences are verified at the checkpoint. Preserve these real
event contracts alongside strict activation, Escape, text-search and choice-token
checks. Building and source review alone do not establish them.

### Choice popup width and readable overflow

Actual Audio device names expose an additional toolkit boundary: the original
separate popup peer can display a 787px menu beyond its 622px Settings client,
whereas Qt6.5's public ComboBox Popup lives inside that client. Keep Qt's native
positioner, navigation, searching, focus and activation. Bound SettingsChoice's
preferred width to the actual owning Window content width with positive side
margins; no copied placement algorithm or new popup-window controller.

Settings rows may opt into the existing NativeControlText::FittedText at minimum
scale1 for overflow. PopupMenuRowItem retains its original default and exact
fitting-label draw operations. Only an over-width opted-in label uses the cached
ellipsis path. One initial overflow may shape text once more; no cache API,
per-sample work or DSP preparation is introduced. The original separate-peer
width is an explicit geometry/text adaptation under the authorized legibility
exception, not an exact original-popup raster claim. Full row/model text and
device identities remain intact.

Before accepting it, retain a real-window containment RED against the existing
over-width popup, then verify ordinary/fitting pixels exactly, overflow against
the existing fitted-text owner, and actual long-choice visibility/viewport bounds
at normal/short sizes and DPR1/2. Repeat the unchanged keyboard/physical mouse
selection gates after the popup geometry changes.
