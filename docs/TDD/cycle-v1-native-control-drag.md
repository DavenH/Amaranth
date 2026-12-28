# Cycle v1 native control dragging

Status: bounded knob and linear slices implemented for xcb. The original numeric
record is unchanged; each native control family passes a focused X11 workload.
Debug and Release apps build. Complete physical parity and the overall frontend
migration remain in progress.
Scope: existing Cycle v1 sliders and drag-style knobs, first on the supported
Linux xcb backend. This is part of the existing frontend parity migration.

## Authority and boundary

JUCE 8.0.4 Slider::Pimpl owns the current numerical drag behavior, mode switching,
raw desired values and cursor restoration. MouseInputSourceImpl owns unbounded
monitor-edge/offset arithmetic. Existing Cycle Knob/HSlider/MorphSlider supply
button priorities, ranges, geometry and parameter callbacks. ParameterEditScope
and the native domain edit owners retain begin/update/commit/cancellation/history.

Extract the mature numerical/state and pointer-offset recipes into narrow SDK
cores used by both original JUCE and Qt. Delete the moved recipes from their old
callers. Keep platform cursor operations, component eligibility, popup/text UI,
notifications and unsupported polar behavior with their existing hosts. No hidden
JUCE widget, copied algorithm, alternate undo owner or general input framework.

Qt translates toolkit events, coordinates, lifetime and pointer effects. One
native control-input item owns the full ordinary pointer gesture; mode changes
must not replace its grab or create another semantic gesture. Existing wheel,
keyboard, Morph right-depth and knob middle-reset behavior stay with their owners.
Remove CycleKnob's local fixed-relative value calculation and CycleSlider's
ordinary toolkit value-drag route when their shared replacement is complete.

## Semantic and cost contract

- Match any configured Ctrl/Alt/platform-Command mode-swap bit, including Shift
  combinations. Preserve held modifier changes and the coarse-interval override.
- Keep original float pointer differences and double raw desired values. Hosts
  retain value/proportion conversions, legal-value snapping and notifications.
- Preserve operation order: unbounded intent follows nonzero pre-transfer
  displacement; last pointer commits after synchronous value notifications.
- Fresh rotary drag uses the SDK region size of one. Preserve rotary restoration
  offsets, reduced-four-pixel bounds and rebasing; linear restoration only warps
  to its displayed thumb.
- Down, each delivered move and release use fixed-size state and O(1) arithmetic,
  plus existing parameter effects. Do not copy meshes, documents or unrelated
  resources, serialize, or create a second preparation/history coordinator.
- Cancellation, focus/window loss, hide/disable, replacement and destruction retire
  capture before callbacks can admit a successor. Restore owned cursor effects
  once and retain existing semantic lease retirement.

## SDK packaging and ownership

Use a separately annotated patch pinned to the existing JUCE 8.0.4 commit, with
pre/post hashes, explicit check/apply/revert and preservation of unrelated SDK
edits, following the current audio-channel extraction package. Generated
JuceLibraryCode files remain untouched. Public declarations come through the
normal JUCE module header; do not copy declarations into a client or hide an
include/build dependency to avoid recompilation. Keep a minimal explicit feature
guard for native builds that require the extraction.

Stable end: C1 and Qt call the same mature cores; toolkit hosts execute effects.
An upstream equivalent may eventually replace the pinned patch. Keep SDK and
adapter responsibilities separate and inspect actual deletions and file sizes
before accepting implementation.

## Qt pointer lifecycle

Use public Qt capture during event delivery, with retained capture across mode
changes. On xcb, QCursor can execute warp effects. A balanced application cursor
override handles hidden movement outside the control; retire it before callbacks
can start another gesture. Reuse extracted monitor-edge/offset decisions rather
than recreating them in the adapter. Warp-generated events must preserve the
virtual pointer and must not introduce a numerical jump.

Public API feasibility is source-reviewed. The focused xcb/DPR1 workload verifies
native event delivery and restoration on an isolated X11 display with software GL.
It does not establish hardware rendering or cross-frontend physical parity.
This design makes no Wayland global-warp claim. Do not
substitute bounded or fixed-multiplier dragging for unsupported pointer behavior.

## Targeted implementation and verification

Start with one real normalized effect knob, then use the same path for linear
controls. Preserve a bounded original record before changing its SDK route.
Cover modifier-at-down, entering/leaving during a hold, two movements, small and
large/reversed steps, interval/clamp behavior, physical release, capture loss and
cursor restoration. Reuse existing semantic edit scopes for observable values,
one gesture, commit and Undo where applicable.

Use focused core/model checks for numerical/state behavior. Use one bounded C1
and native physical workload when pointer behavior needs proof, with one window
per frontend. Do not run broad model suites or repeated profile/DPR matrices for
each revision. Additional scale/backend checks belong at an affected integration
milestone. No complete physical parity or frontend completion is claimed.

## Current implementation checkpoint

The eight-file SDK profile now exports SliderDragState and MouseInputSource's
unbounded edge/offset and disable-target recipes. Original Slider replaces its
four raw fields with the shared state and deletes the moved numeric bodies.
The complete original peerless down/two-move/up records, including accepted
double words and listener phases, are byte-identical before/after extraction.
This proves numerical extraction parity for those records, not physical warps.
The corrected first package passed an actual guarded revert/apply roundtrip;
the final disable-target API used a separately guarded three-file delta and then
passed the final full postimage/reverse-dry-run check. These are distinct proofs.
Evidence: `build/qt-native-velocity-next-audit/sdk-original-results.json` and
`build/qt-native-velocity-next-audit/control-disable-final-check.json`.

QtControlPointerItem owns ordinary physical capture and delegates all numeric
decisions; QtControlCursorProvider applies the shared effects with Qt objects.
The pending capture precedes focus feedback, numeric initialization follows it,
and movement snapshots the delivered point before feedback. The existing
ParameterEditScope retains semantic admission/history. ControlPointerBinding
pins pointer, serial, scope and lease; CycleKnob removes its local drag formula
and unpinned edit callbacks. Effects and vertex Guide gain controls reuse this
same path. Wheel, keys, middle reset and paint stay with their existing owners.

The item is 468 cpp / 112 header lines, the effect provider 132 / 47, and the QML
binding 121. These responsibilities stay separate: no model, preparation,
history or rendering policy enters physical capture. The shared QtInputModifiers
mapper deletes the duplicate literal conversion from PointInputAdapter without
making scalar input depend on mesh interaction. CMake validates both reviewed
SDK profiles through one checker. The existing Audio installer and new control
installer share the original guarded patch implementation.

Two permanent core cases live in the Qt model test target, whose configure guard
requires these SDK exports. The normal non-Qt library test target retains its
unchanged wheel test and does not acquire a new SDK dependency. Those two cases
pass 167 assertions without diagnostics. The Debug app and focused model/window
test hosts build with stable source/SDK inputs; two new native units have no
remaining clang diagnostics. Release was deferred to the shared linear-control
integration milestone below rather than rebuilding every profile for this slice.

The one selected real Main case passes 23 stages: fresh hover, two ordinary
effect moves and Undo, two Ctrl moves, key-release restoration and ordinary
continuation under one lease, unchanged release, disabled-input rollback, and
the existing vertex gain's two moves/no-new-Undo and begin-time retirement.
It produces three QtTest passes including setup/cleanup, with no skips or warnings.
The isolated Xephyr display keeps its host window unmapped and uses software GL;
this is input/scene acceptance, not a rendering, latency or complete C1 physical
comparison. No broad suite or DPR/profile matrix was run.

The first desktop run caught a reactive lease-validity cancellation loop. The
binding now observes the scope's leaseChanged signal directly, retaining
synchronous physical retirement without mutating a binding's own dependencies.
The first run and its close failure remain failed evidence. A later hover-only
failure exposed a missing leave/enter precondition, and another run includes
uncontrolled desktop pointer motion; neither is counted as passing. The isolated
run supplies the final result. The opt-in helper has no test_ prefix until the
driver's two exact source-copy substitutions, so normal discovery adds no window.

Current evidence: `build/qt-native-velocity-next-audit/verification.json`.
Reproduction uses `scripts/run_cycle_qt_isolated.py` with
`scripts/test_cycle_qt_control_drag.py`; see the agent runbook. Continue with the
same item/binding for linear controls and remove their old ordinary publishers.

## Implemented linear slice

CycleSlider's ordinary T.Slider value publisher is replaced once; its four
direct clients supply existing scopes: ParameterSlider, Morph, oscillator and
modulation utilities. ParameterSlider's source/Guide/IR/vertex clients keep their existing
captured tokens and discrete setters. The old onMoved ordinary writes,
per-client pressed-driven transactions, edited/pointerEdited signals and manual
middle-position arithmetic are deleted. Wheel/key routing, middle reset and the
separate standalone Morph right-depth handler are retained. Guide's original
plain-HSlider Middle forwarding is restored through its middlePositioning fact.

The same native item supplies a post-update notification for HSlider's original
accepted-value console phase; Knob retains its prior-value hook. A literal blocked
button fact preserves HSlider's Right suppression without losing physical capture
or platform completion. Original non-right Middle forwarding remains a client
button fact. Qt Slider clears its own pressed property on every key release, so
consume that release only while native input holds the pointer, after the window
filter's modifier restoration. Do not repair pressed reactively or introduce
another input state machine.

OscillatorPanelModel exposes the existing oscillator edit owner's active flag and
observes existing session publications, notifying only a boolean transition.
ParameterEditScope reconciles optional valuesChanged/editingChanged notifications
in one nonreactive helper. Utility scopes keep their existing custom commands.
No new semantic edit service, DSP preparation or history coordinator is needed.
Use current geometry for linear restoration only while the captured style, mirror
and range still match; configuration retirement retains its old facts.

Down/move/up retain fixed capture state and O(1) boundary work plus unchanged
domain effects. The pointer item is 503 cpp / 120 header lines; the oscillator
projection is 83 / 58. Twelve production files change by +186/-151; four separate
ordinary publishing sites become one input/binding path. There is no new SDK
change, domain edit owner, sample copy, serializer or preparation scheduler.

One existing oscillator gesture case now observes both projections' editing truth
and notifications through two updates, commit/replay and external peer retirement.
It passes 167 assertions with no skips/diagnostics. One opt-in Main workload on
the hidden X11 display passes 25 stages: fresh hover/feedback, Morph Ctrl updates
and restoration under the same lease/pressed state, ordinary continuation,
unchanged-release detail publication, standalone Right depth, Tab retirement,
vertical two-move commit/Undo, external commit retirement and Guide Middle input.
It passes on the first run: three reported QtTest passes including setup/cleanup,
zero failures/skips/warnings, 4.606 seconds. No default test/window is added.

All three Debug targets build with stable source/SDK inputs; Release CycleQt alone
also builds after the guarded configure. No Release test executable, profile/DPR
matrix, broad suite or SDK-case repeat was scheduled. LLVM18 finds no new sites:
the pointer unit is clean; oscillator layout/describe's two existing static-method
advisories are reproduced from the exact previous cpp/header. Painter bodies are
unchanged, so their established evidence is reused. Mixed-button depth, screen-edge
physical recentering and complete platform/hardware parity remain unestablished.
Evidence: `build/qt-native-velocity-next-audit/linear-verification.json`.
