# Cycle v1 Time and Guide coordinate feedback

Status: implemented and verified for the bounded pointer-feedback workflow.
Original C1 passes2/400; extracted C1 passes2/574 with all58 numeric and58 JSON
capsules byte-identical. Native strict proof passes4/732; related contracts49/34655;
shared feedback2/23 and source regressions12/1073. Full Time Qt16 and Guide Qt15
phases pass. Evidence and frozen reference hashes:
`build/qt-authoring-feedback-integrated/manifest.json` and `original-baseline.json`.
The frozen reference package contains128 files. Release/history labels and the
larger frontend remain incomplete as documented below.

## Bounded visible scope

Restore original Time and Guide console feedback during actual hover and two live
drag updates, including selected-box interior versus edge behavior. Reuse their
existing pointer adapters, checked gesture tokens, source publications and native
console. Do not add another interaction framework, change point edits, add middle
button capture, activate audio or turn readouts into another DSP coordinator.

Guide's own controls, creation/deletion, point/group transforms, reshape, chooser
and Pencil already work. This slice supplies their inherited coordinate feedback;
it is not a new Guide mesh-editing implementation.

## Original authority

`Interactor::mouseEnter` sets keys and mouse usage and requests focus/repaint; it
does not write coordinates. `mouseMove` updates/clamps the pointer, locates the
current element, computes the cached selection handle, then writes coordinates
unless the selection-box interior supplied its Dismiss message. Edges still use
coordinates. Pointer X is constrained to the existing dimension limits; Y is not
silently clamped for a readout.

`Interactor::mouseDrag` performs the existing edit/local update and then calls
`showCoordinates` before `refresh` schedules its later update. Down and leave do
not call the coordinate formatter. MouseUp does not call it either, but an actual
`TransformVerticesAction` may write `Transform Vertices` through
`ResponsiveUndoableAction::performExtra`. Capture those action messages separately
from coordinates; do not assume that release leaves the last readout onscreen.

Time's override is `WaveformInter2D::showCoordinates`. It is **not generic XY**:

- With fewer than two Time columns it delegates the existing
  `CurvePresentation::pointerCoordinates` fallback.
- Otherwise its display index clamps `int(PlaybackPanel::getX() * (n - 1))` to
  `[0, n - 2]`. This is not current processed-render column interpolation and does
  not select the final column at progress one.
- It calls the existing cyclic `Resampling::lerpC` on that original column at the
  pointer's phase, prints phase multiplied by two in pi units, and twice the
  sampled value. Do not substitute authored raw samples or copy interpolation.

Guide's override is `GuideCurvePanel::showCoordinates`. It normalizes X using the
original `GuideCurvePadding` and float/double expression order, then uses its
existing two-decimal `String` formatting. The generic formatter alone cannot
represent this mapping. Preserve the exact existing formatter rather than assume
that equivalent-looking printf output has identical edge behavior.

`Interactor::setHighlitCorner` owns the selection-box message. An interior hit
without an edge sets Move4, usage Left/Middle, keys `a`, and attempts CriticalPriority
`Dismiss with right click (without shift)`. The native input already publishes the
checked cached handle; do not recompute containment from Qt rectangles.

The real `ConsoleState` is the priority owner. Its current ordering admits lower
numeric priorities: after a Default0 coordinate write, a Critical3 Dismiss attempt
is rejected on screen. After idle priority10 it is accepted; a subsequent Default0
coordinate can replace it. The original fixture records both attempted writes and
the real Console snapshot, so this quirk cannot be silently replaced with intended
priority semantics.

## Shared extraction and native boundary

Extract only the two source readout recipes from the original overrides and make
C1 delegate them. Guide receives owning pointer/padding facts. Time receives a
read-only view of the original selected processed column/progress facts and reuses
`Resampling::lerpC`; adapt its const read view narrowly if necessary, without
another interpolation body or a sample copy.

Extract the literal selection-interior feedback text/priority/hints into a small
shared presentation fact used by C1 and native. Keep handle lookup in existing
`MeshSelectionGeometry`/selection owners. No source-kind switch belongs in this
shared recipe. Native may consume the owning `selectionOverlay` cached handle.

Existing domain pointer conversion supplies a tiny last-world-position fact so
the facade does not round/invert the same pointer a second time. The Time and
Guide Qt models translate the shared feedback result into console messages after
real hover or owned drag only. A false changed-hit result is not necessarily a
rejected pointer event: hovering another pixel within the same hit still produces
coordinates. Reuse QPointer, input token and source-publication fences so a changed
listener cannot publish old text after retiring the model/document.

The console transport retains text priority and optional hint facts. Main applies
hints and the prioritized text write atomically using the existing native
ConsoleModel; it does not duplicate priority arbitration. Normal entry establishes working
scroll/pan hints before the first readout, using the Spectrum slice's bounded
enter-help ordering. Do not advertise unsupported `a`/delete operations merely
because the original enter hint lists them. Box-specific hints can describe the
actual already-working clear/move workflow.

Readouts use the immutable canonical Time columns available at that exact input
event. Cache new owning columns after settlement, but do not emit fresh text from
`columnsChanged`, raw-source changes or a delayed repaint while the pointer has
not moved. In particular, a drag-sync message can describe the previous canonical
column even though the local authored curve is already updated. Realtime-off/on
and the subsequent queued update are separate characterization boundaries.

## Complexity and exclusions

Guide normalization/formatting and Time column selection/cyclic interpolation are
O(1). Reuse retained column storage; no per-event column/ramp/sample copies,
whole-mesh scans, topology/state clones, serialization, guide fills or extra local
or canonical preparation. Existing edit work remains its original responsibility.
Selection feedback consumes the already-located handle and adds no hit search.

The actual Guide route exposed a toolkit catch-up event: its passive HoverHandler
receives no captured press/move updates, then receives the release position with
no button held. Comparing that position with its pre-press position emitted an
extra coordinate message. Both existing native input items now retain only the
last accepted raw local position, without publishing movement signals. On the
existing pressed transition, PointHoverHandler samples that literal fact to
synchronize its movement comparison. Release remains silent and the next real
hover still produces feedback; no pointer inversion or hit lookup is repeated.

Middle-button zoom is a later slice. Its original ratio uses world-Y delta, then
changes/clamps width before inverting pointer X with that new width; wheel zoom is
not an equivalent implementation. It also needs a new input capture path and
characterization of direct-ZoomRect cached-box phases, so it is larger than this
feedback delivery slice.

## Characterization and completion proof

New original C1 tests use the existing CycleTestHarness, actual Time/Guide panels,
real Cello meshes, processed columns, live pointer input and the real Console.
A forwarding IConsole observer captures attempted writes while the original
ConsoleState records displayed text, priority, keys and mouse hints. No formatter,
padding transform or interpolation algorithm is copied into the oracle.

Use two cohesive cases with realtime off/on sections: ordinary hover, two drag
updates, synchronous versus queued phases, release/action message and leave;
then original selected-box interior versus edge priority and hint behavior.
Time additionally drives the real playhead to one to pin its n-2 endpoint column;
Guide hovers its real padded boundaries to pin displayed 0.00 and 1.00.

The independent fixture aligns C1's separate PlaybackPanel X to the saved primary
Time current value before final canonical/raw preparation, using its real
`setXAndUpdate` command. That command can update/reseed graphical roles, so it runs
before the controlled seed713 and preparation boundary. This preserves native's
existing saved Cello edit morph instead of moving it to C1's unrelated cold
playhead zero. The progress-one endpoint trace remains a separate real command.

The first Guide run exposed a fixture sequencing error: `clearSelectedAndCurrent`
is a storage-retirement helper and intentionally retains cached final-box pixels.
The subsequent point lay inside that stale box and correctly entered an empty
handle transform. The fixture now dismisses through actual right input before
the separate point-drag sequence and asserts ClickSelecting/one selected point at
press. No production box policy or release expectation is weakened.

`CYCLE_AUTHORING_FEEDBACK_EVIDENCE_DIR` writes compact binary/JSON phase captures;
`CYCLE_AUTHORING_FEEDBACK_ORIGINAL_DIR` later reads a separate frozen binary set
for byte comparisons. The capsules contain actual pointer/viewport/source facts,
attempted and displayed messages/hints, relevant preparation counts and the
processed column required for independent Time readout verification. Root must
freeze the original source, executable, payloads and manifest before extraction.

The native proof should reuse existing real Time/Guide routed fixtures, verify
console text and hints alongside two accepted edits, box-interior precedence,
retired-input rejection, and no feedback-induced preparation/copies. Exact C1
readout/phase comparison belongs in focused native tests; full app captures show
the real Console region. No diagnostic panel or new rendering backend is needed.

Release history labels and original priority quirks are characterization facts.
The original captures include the actual `Transform Vertices` action label.
Delivery of release/history labels to the native console is explicitly deferred
from this bounded pointer-feedback slice. Do not grow SessionHistory into a
general console framework to supply that separate workflow.

Before completion record deleted C1 bodies, responsibility owners, source sizes,
refactor/style review and proportional verification. This TDD remains in progress
until the real native workflows, lifecycle, exact text and complexity criteria are
verified and committed.

## Native responsibility and style review

The feedback addition keeps source preparation, point edits and console
arbitration with their existing owners. `TimePointEditor` grows from 796 to 827
lines and `GuidePointEditor` from 860 to 910; these remain explicit composition
review points. Their new work is recording the world value already computed for
an input, accepting its receipt before the existing history-operation flush, and
invalidating that receipt at input, source-retirement and semantic-command
boundaries. No formatter, interpolation, hit algorithm, priority arbitration or
additional preparation decision is added to either parent.

`TimePointSelection` grows from 258 to 260 lines and `GuidePointSelection` from
301 to 303. They retain the small receipt beside existing prepared source facts;
Guide also retains the original double-precision padding constant. The new
29-line `PointPointerFeedback` is owning metadata only: a monotonically sequenced
attempt, its already-converted world position, admission and cached interior hit.
An unchanged Time hit still admits a new event. Numeric paint does not create an
event. Clear/Escape, explicit finish, delete and tool commands supersede an older
receipt without changing their existing edits or preparation.

The Time facade grows from 244 to 287 lines and Guide from 243 to 255. Time
receives the existing `GraphicProductsModel` explicitly, caches its immutable Time
columns after settlement, and pins that owner and progress at input start. It
passes a borrowed selected span to `TimePointerInteraction`, including the
original penultimate-column endpoint. It does not require a settled producer
during a drag event: the preceding completed columns are the original readout
input until queued work finishes. Producer publication alone never emits text.
Provider retirement suppresses delivery while leaving existing edit ownership
unchanged; a live publication with fewer than two columns uses the shared XY
fallback.

The common `PointFeedbackMessage` centralizes receipt matching, lazy
coordinate-versus-interior selection, and the literal Qt representation of shared
console facts. It removes duplicated facade admission branches and avoids calling
the coordinate formatter for an interior message. The subsequent middle-zoom
slice moves native capability translation to Main's single `showAuthoringFeedback`
boundary: it omits unsupported `a`, and admits middle only for Selector.
`PointFeedbackMessage` retains the original usage facts unchanged. `ConsoleState`
continues to own all priority behavior. Each facade retains only its QPointer,
source-identity and exact receipt-sequence fence across its existing `changed`
publication, so nested hover, leave, clear, load or destruction cannot deliver an
older event afterward.

The mature Time and Guide formatter bodies are deleted from their C1 overrides
and delegated to the shared source recipes; the selection-interior literal is
also shared. The facades contain no duplicate inverse mapping, hit search,
padding transform or cyclic interpolation. The modified native paths add no
per-sample math loops, mesh traversal, numeric copies, serialization, guide fill,
or source/canonical preparation. Production compilation, strict native proof, routed input and post-extraction
characterization pass. Scoped diff whitespace checks are clean.

## Final verification and remaining boundary

Both native source workflows match the independent original world positions,
exact formatted text and selected processed column bytes at hover and two live
updates, including realtime off/on, endpoint1, padded Guide boundaries and box
priority. Unchanged-hit movement still emits; settlement, release and leave do
not. Nested hover, semantic box clear, leave, load, deletion and processed-provider
retirement cannot deliver an older receipt. Existing point/selection/history and
preparation-count contracts pass unchanged.

Full Time and Guide Qt runs pass16 and15 phases. Captures of each actual readout
and the full1920x1016 Cello app were reviewed; no rendering tolerance changed.
One transient Guide held-delete Single-count mismatch during concurrent build
load is recorded in ui-bugs. The unchanged focused and full reruns pass; retain
the strict operation-count expectation. The native boundary passes and the
architecture audit reports only the existing V2 review triggers. clang-tidy is
unavailable. The slice removes C1 recipe bodies, adds no domain-kind switches or
math hot loops, and leaves action/history console labels for their own workflow.
