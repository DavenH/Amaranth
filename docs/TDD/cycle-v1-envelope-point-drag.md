# Cycle v1 Envelope point dragging in Qt Quick

Status: implemented and verified; coherent commit pending. Existing Volume,
Pitch and Scratch points now use the shared original drag/frame/constraint path
through real Qt input. Original capture/repeat seals 112 phases / 336 files;
V2's literal minor-grid additions preserve every prior primary/JSON and recipe
payload byte. Native focused proof passes 8 cases / 172,542 assertions and routed
Qt Envelope input passes 12 checks, with zero failures/skips. Evidence:
build/qt-envelope-drag-integrated/manifest.json. This bounded slice does not
complete frontend parity.

## Scope and authority

Add real Phase/Amp dragging of existing Volume, Pitch and Scratch Envelope points,
with original linked corners, Loop/Sustain restrictions, following release-line
movement, collision behavior, source completion and one inverse history action.
Reuse the committed selection, depth rails, middle navigation and the current
reshape source/readiness extraction. Creation/deletion, group handles, Pencil,
mesh chooser and 3D input remain separate slices. WavePitch dragging stays
explicitly unavailable: its required sample-period regeneration/save hooks are
not implemented by the normal Envelope source path.

The authoritative implementations are:

- `lib/src/Inter/Interactor.cpp`: `mouseDown`, `doClickSelect`,
  `updateSelectionFrames`, `mouseDrag`, `doDragVertex`, `moveSelectedVerts` and
  `mouseUp` own event, frame, selection, movement and release order.
- `lib/src/Inter/Interactor2D.cpp`: `getVertexPhaseLimits` and
  `adjacentVertexPhaseLimits` own the inherited Alt/single-selection limit.
- `cycle/src/Inter/EnvelopeInter2D.cpp`: `getVertexPhaseLimits`,
  `getLinesToSlideOnSingleSelect`, `doExtraMouseDrag`, `syncEnvPointsImplicit`,
  `doExtraMouseUp` and `shouldDoDimensionCheck` supply Envelope facts/hooks.
- `PointListInteraction`, `MeshSelectionGeometry`, `Mesh2DSelection` and
  `MeshVertexMovement` already own modifiers, snapping, linked targets, frame
  construction and the complete translation/collision/refinement algorithm.
- `EnvelopeMarkerEditing` already owns first-owner implicit synchronization,
  marker Amp/Curve writes and release inspection/repair.
- `VertexTransformUndo` records the actual C1 before/after vertex-array history.
  Native `VertexCoordinateEdits` and `SessionHistory` already provide minimal
  composed inverses, checked replay, dirty state and transaction retirement.
- `EnvelopeGraphicSource`, native `EnvelopeEditSource` and the existing
  `GraphicProductsSource` own selected raw preparation and canonical scheduling.
  Point dragging must not install another rasterizer or preparation coordinator.

The boundary remains `C1 / Qt -> shared cores -> toolkit input / paint`. Qt
translates pixels, input ownership and immutable products. Neither QML nor its
facade may reproduce constraints, movement, marker policy or undo mechanics.

## Original characterization precedes production

First extend the real original fixture in
`cycle/src/App/tests/TestEnvelopePointSelection.cpp` with a focused
`[original-envelope-drag]` capture. Use separate `drag-*` names and dedicated
`CYCLE_ENVELOPE_DRAG_ORIGINAL_DIR` / `CYCLE_ENVELOPE_DRAG_EVIDENCE_DIR` paths;
never fall back to sealed selection, scalar, middle or reshape evidence.
Proposed evidence root: `build/qt-envelope-drag-integrated/`, with independently
produced `c1-before` and `c1-repeat` directories and a provenance manifest. The sealed original directories and
source/executable provenance are recorded in the manifest.

Keep the current V1 mesh/six-value/owner, selected/current frame, marker/control,
raw waveform, morph and history captures. A small recipe sidecar records actual
rounded pointer pixels, cached and trailing hit/cube indices, XY/horizontal frame
identities/order, phase-limit outputs, effective marker indices and available
detail/intent/source counters. Record authoritative outputs, not an independently
modeled movement or marker algorithm. Counters whose pre-hooks omit direct
`calcIntercepts`/`performUpdate` do not prove absence of local preparation.
EnvRasterizer's unavailable raw-detail getter remains qualified as unavailable;
use owning raw products and actual canonical stage flags for observable results.

Use a small cohesive real-preset matrix rather than every option permutation:

- Ordinary Cello point: two movements and release, linked and unlinked corners,
  snapping, Cmd/Shift axes, Alt limits and realtime off/on. Include cached-A /
  trailing-B down behavior and a clamped/no-net-change movement.
- Real SimpleBass Loop and Sustain: horizontal and vertical movement, subsequent
  release lines, inherited Alt limit, marker Amp/Curve synchronization and
  realtime off/on. Compare all scalar fields, not only the dragged corner.
- A real collision/refinement case with original limits, final coordinates and
  preparation intent. Reuse the already shared core; do not fabricate a simpler
  collision rule to fit the fixture.
- Complete changed gesture with prior unrelated Delay history, then undo/redo.
  Characterize group/layer-switch replay separately from current-source replay.

Seal numeric and event/count behavior from the actual executable before changing
the original methods. Repeat must preserve every primary capture and sidecar.
Source hash, executable identity, recipe and command belong in the manifest.
No native approximate baseline or broad whole-preset DSP project substitutes for
these original phases.

## Exact frames, limits and movement

Envelope dimensions are visible Phase/Amp and hidden Red/Blue. Its interaction
morph ignores Time, forcing it to zero, and does not apply Scratch distortion.
Hidden-owner compensation still uses the raw positioner morph. Preserve existing
link-setting expansion, closest-owner behavior and collision dimension
`CollisionDetector::Key`. Normal Envelope point dragging checks dimensions and
does not wrap Phase. Amp remains [0,1]; the base Envelope Phase end is `sqrt2`.

Down builds moving/selected frames before dispatch. Click selection can rebuild
them again from the cached hit. Universal focus precedes one trailing locate at
the actual press pixel. First movement adds the trailing current point if the
original selection-button rule requires it and rebuilds frames then. If it was
already selected, retain the earlier cached moving frames; do not silently
replace them with a fresh hit-derived frame. `selectedFrame` is presentation and
group-tool state, not the ordinary point-drag target set. Preserve the existing
final box and unsupported handle precedence instead of turning a handle press
into ordinary point dragging.

Extract the two remaining Envelope decisions into one small shared Envelope
point-constraint module, callable from both C1 and native Envelope source code:

1. Phase limit receives the inherited/base range, vertex, intercepts and effective
   Loop/Sustain indices. Preserve the **last** matching owned intercept. Only the
   recognized effective Sustain is capped at 1; recognized Loop is capped at
   `sustain.x - .001` when the original `sustainIndex > 0` condition holds. Intersect
   with the inherited range. The current comment describes a broader restriction
   than the actual implementation; the code is authoritative. Alt with one
   logical selected point still uses shared `adjacentPhaseLimits` and the current
   viewport xMaximum before this Envelope intersection.
2. Sliding-line selection receives current cube, intercepts and effective marker
   indices. Encountering the current cube at Loop or Sustain starts collecting
   subsequent non-null cubes; encountering it at an ordinary intercept stops the
   scan. Preserve order, only the original adjacent duplicate suppression and
   possible aliases. The method name does not imply a new selected-count gate.

Delete those original loop bodies after C1 delegates to the shared functions.
Do not move inherited Alt policy into the Envelope helper or duplicate it in Qt.
This extraction is required reuse, not a malformed-file recovery project.

`Mesh2DSelection::prepareMovingFrames` already accepts sliding lines, expands them
into horizontal frames and appends XY before horizontal in the combined list.
`MeshVertexMovement::apply` already accepts dimensions, limits, Envelope owner
selection, wrapping and collision facts. Retain its complete ordered writes,
refinement, lastValid handling and distinct 2D Amp rule unchanged. A no-net-change
result is not equivalent to no original preparation intent.

## Gesture composition and deletion targets

Current measured sizes before this slice are EnvelopePointSelection 796 cpp /
117 h, EnvelopeEditSource 440 / 125 and TimePointDrag 264 / 108. The parent is at
the architecture review threshold. Its next point-drag state machine belongs in a
separate collaborator; do not append frames, packet composition or movement math
to the parent or move them into anonymous helpers in the same file.

Generalize the existing native `TimePointDrag` into a narrowly named shared mesh
point-drag owner, for example `MeshPointDrag`. It retains checked captured points,
start/previous coordinates, moving-frame storage, quiet inverse adoption and
gesture intent/lifetime. Replace only its fixed Time dimensions,
`envelope=false` and empty sliding lines with literal stable domain facts. Query
the supplied pure sliding-line fact only when frames are prepared, not on every
Context construction or movement. Time supplies its existing dimensions, false
and no lines; Envelope supplies its dimensions, true and the extracted policy.
No source-family switch, nullable family services or copied Envelope drag class
is needed. Existing Time behavior and operation counts must remain unchanged.

EnvelopePointSelection keeps receipt/selection/focus routing and delegates the
gesture. EnvelopeSelectionView keeps pointer/box/hover facts. EnvelopeEditSource
keeps checked source readiness, constraint facts, collision ownership, marker
completion, local preparation and role effects. Session keeps publication and
history orchestration; the Qt facade/input item keeps physical capture. The
neutral movement owner has no toolkit dependency or raw/canonical source policy.

Remove the Envelope rejection of supported ordinary DraggingVertex intent.
Remove Time-only assumptions from the shared gesture while retaining creation
origin support used by Time. Do not add another history/gesture host or clone
TimePointEditor. Measure after sizes, removed policy sites and dependencies;
unexplained parent growth or duplicate preparation/admission decisions require a
refactor before acceptance.

## Ordered completion writes and inverse history

Original first movement starts `VertexTransformUndo`, copying every vertex once;
release compares/copies every vertex again. That broad snapshot includes the
Amp/Curve writes made by later implicit marker synchronization. Native must keep
the established O(affected scalar fields) inverse model instead of copying the
whole vertex array.

On first-touch addition, preserve the original pre-write selection/frame
notification: C1 updateSelectionFrames calls selectionChanged before doDragVertex,
and the current TimePointDrag invokes onSelectedAdded before applyMovement.
Recheck history operation, source binding and physical ownership after this
callback before writing. Ordinary movement then applies the shared movement
packet and adopts it through VertexCoordinateEdits before doDragVertex's
unconditional post-write selection notification. Revalidate after that second
notification too. Only an admitted continuation performs
the original implicit marker synchronization, followed by movement effects,
coordinates and refresh. There is no new hit search during the captured drag.

Extend `EnvelopeMarkerEditing::synchronize` with an optional ordered applied-write
output, using the existing `VertexValueBatch` representation. Record the actual
before/after transitions at the existing assignment sites, including changed
writes that later cancel; do not reconstruct them by copying cubes before/after.
C1 and scalar/reshape callers can ignore this output and retain their behavior.
Its existing changed-write counters and legacy result keep their meanings.
The native source returns this packet without publishing foreign callbacks; the
mesh drag adopts it into the same coordinate gesture before publication. On
adoption failure, inverse the still-owned completion packet before abandoning or
publishing. Do not introduce a second transaction for marker writes.

Marker sync copies eight Amp corners and can force Curve to one on either marker
cube, including points outside the initial moving frames. Capture/resolve these
first-touched identities through the owning prepared index map in O(1) per point.
This completion can run even for an ordinary movement with no final scalar delta.
Its writes affect the inverse/dirty result but do not independently set original
movement preparation or changed-intent flags. Keep these two contracts separate.

One changed gesture produces one composed inverse action; net-zero deltas produce
no invented action. Undo/redo includes every synchronized field and preserves
unrelated history. Each applied packet keeps alias order and the existing checked
adoption/rollback contract. No mesh, document, audio asset or serialized state is
captured at down, move or commit.

## Durable targets and source lifecycle

Live admission and durable history resolution are different contracts. Live drag
requires the captured current source and checked receipt. Replay uses captured
MeshLibrary generation/slot/group/layer, expected mesh and vertex/index identity
without requiring that source to remain displayed. `MeshLibrary::resolveVertexTarget`
already owns storage identity validation; delegate to it. Do not use
EnvelopeEditSource's current-source/epoch-bound `vertexResolver` for durable undo.
Resolver lifetime must expire safely when the domain owner dies, while an ordinary
group/layer display switch must not retire valid recorded storage.

The existing coordinate replay target carries only layer/index plus its resolver.
Add optional complete captured `MeshLibrary::LayerTarget` metadata to
`VertexCoordinateEdits::Target` and retain it through the existing
`Action::replay` / `takeReplayedTarget` mailbox. Capture/adoption must reject
mixed complete bindings within one action, including equal numeric layer indices
from different groups. Mesh point dragging supplies this fact; callers without a
mesh replay binding need no new policy. `TimePointSelection::coordinateTarget`
supplies its already captured binding, and `TimePointEditor::prepareReplay`
consumes that fact instead of reconstructing it with
`library.layerTarget(library.currentLayerTarget(group), replayed->layer)`.
Delete that layer-only reconstruction from the mesh point replay path. Its owner
remains VertexCoordinateEdits/SessionHistory; do not introduce an external history
registry or infer group from current UI settings.

Add a durable coordinate-target capture to EnvelopeEditSource, separate from its
live `vertexResolver`. It captures the prepared point index, expected vertex/mesh
and complete binding once. Its weak owner lifetime must survive source epoch and
display switches; resolution delegates storage validation to
`MeshLibrary::resolveVertexTarget`, without reading the replacement selection
cache or requiring `checked`/`admitted` on the displayed source. Owner destruction
expires it. The existing all-target preflight and skip-retired replay contract
remain authoritative; no new per-Envelope history action is needed.

Replay restores the captured storage without changing the displayed group/layer.
Prepare the current raw product only when the replayed binding is its binding;
add `EnvelopePointSelection::prepareReplay` to consume the mesh drag's existing
replay mailbox and publish its captured `Change` through the current completion
callback. `PresetSession::Impl::replay` invokes it beside the existing Guide/Time
completion calls, after the quiet history write releases the audio gate. Preserve
operation/owner fences before further preparation or publication. Do not call the
no-undo persistent-accepted callback: SessionHistory owns replay's dirty state.
`EnvelopeEditSource::prepare` currently requires the displayed checked source and
`EnvelopeGraphicSource::prepareBoundEdit` uses `currentGroup()`. Reuse them only
for that matching raw binding. If characterization proves a separate role-bound
raw preparation necessary, add a narrow group-qualified entry point using the
existing role rasterizer and complete binding; never temporarily retarget UI
state or build another coordinator. Dormant-layer edits need no unrelated raw
preparation and must appear correctly when selected.

Canonical eligibility needs one explicit correction for captured Scratch replay.
Currently `GraphicProductsModel::sourceLayerRefresh` forwards Target refreshes
only for `library.isCurrentLayerTarget(target)`, and
`GraphicProductsSource::planPreparation` queries
`getMeshTypesAffectedByCurrent(GroupScratch)`. Those facts describe ordinary
current-layer edits. `VisualDsp::rasterizeEnv(GroupScratch)` prepares all Scratch
channels before restoring the selected one, so a nonselected edited Scratch
channel can still affect routed sources. Merely queueing Scratch while retaining
the current-channel dependency query would refresh the wrong downstream stages.

Extend the existing `GraphicProductsSource::Request` with a captured-binding
Envelope request, for example `addEnvelope(const MeshLibrary::LayerTarget&)`.
Retain complete targets until planning, not bare channel indices that could name
replacement storage when asynchronous work runs. GraphicProductsModel forwards
the owning Envelope refresh fact without imposing its current-layer equality
test. The existing shared planner validates generation/slot and owns current-role
eligibility for Volume/Pitch and captured-channel handling for Scratch. Use
`MeshLibrary::getMeshTypesAffectedByLayer(GroupScratch, captured.layer)` as the
dependency authority; coalesced captured channels contribute their union of
required stages. Existing group-only requests retain their original current-role
meaning. Pending-request emptiness and `changesScratchInputs` must retain these
facts without performing dependency queries in the UI. Delete the current-channel
assumption for captured Scratch requests; do not add UI-owned channel policy, a
second dependency planner, a new family dispatcher or another coordinator.

Characterize the original group-switch replay limitation explicitly rather than
treating an old current-source refresh bug as a desired retargeting rule.

Any retired member invalidates the old action as a whole under the established
skip-retired replay policy, preserving unrelated undo entries and preventing
partial writes or writes to replacement storage. Use the current serialized
audio/model admission and original source lock order; no toolkit callback runs
inside a quiet shared mutation or source preparation gate.

Before each movement, reuse the reshape slice's O(1) read of a newer already-
prepared bound raw snapshot. That is a completed read, not another DSP pass.
Preserve the same token across its own completed-read handoff; an actual Prepare
invalidation, source retirement or document replacement ends the old write lease.
Revalidate after every foreign notification. No successor source may inherit old
frames or receive old writes/preparation.

Physical point release commits coordinate history **before** Envelope
`finishMarkers`, matching `Interactor::mouseUp`; then apply the shared release
effects/detail restoration. This order differs from the no-undo Curve child.
RT-off retains its explicit intercept/index calculation on physical release.
Quiet capture loss/tool finish retains accepted point values, commits their one
inverse action and completes accepted effects without inventing that physical
calculation. Source/document retirement cannot resume or prepare detached targets.
Pin Escape/selection behavior from the original sequence rather than inheriting
Curve re-selection assumptions without evidence.

## Phase cost contract

Let I be prepared source intercepts, F expanded moving frames including following
release lines/aliases, S logical selected points and V vertices in the edited
mesh. Required selected-source rendering/preparation is reported separately from
interaction bookkeeping. Original cost is:

| Phase | C1 work and native limit |
| --- | --- |
| Down | Original hit/intercept, selected-frame and linked/sliding-frame work; frame construction may occur twice. Native stores only needed frames/identity facts and an empty checked gesture, without vertex snapshots or a history entry. |
| First move | C1 additionally snapshots V vertices once and may rebuild frames on first-touch selection. Native captures only first-touched scalar inverses. |
| Each move | Original per-frame intercept limits and owner expansion, O(F * I + affected owner work), original collision candidate work and at most eight refinement steps; implicit direction scans S first owners, followed by fixed eight-corner marker work. Native adds only O(affected writes/identities) checked adoption. |
| Physical up | C1 compares/copies V vertices for undo, then runs marker/intercept completion and changed-intent source effects. Native composes/commits only affected inverses, then retains required original source work. |
| Undo/redo | Native resolves/writes only recorded affected identities/scalars, then refreshes the captured eligible role. It cannot scan unrelated domains/resources or serialize state. |

Envelope `wrapsPhase=false` means the shared normalization path returns before
its whole-cube traversal. Do not import Time's whole-mesh phase scan. Existing
collision work intrinsic to the edited mesh remains attributed to the mature
CollisionDetector, not silently replaced with a simpler implementation.

Use deterministic counts for frame preparation/visits, phase-limit intercept
visits, owner/target lookups, collision/refinement, normalization cube visits,
marker writes, inverse writes, local/canonical preparation and copies/serialization.
Hold the edited preset/frame/intercept delta fixed while scaling unrelated Guide
layers, other Envelope groups and unrelated history; counts must remain unchanged.
Enlarging the edited intercept set may increase the original O(F * I) work and
required source render product; do not mislabel that intrinsic work as unrelated.
Native movement must have zero Mesh deep copies, serialization and durable
resource rebuilds, and zero phase-normalization cube visits for Envelope.

## Acceptance and completion

- Original capture/repeat is sealed before production extraction, with truthful
  provenance and distinct count/raw-product qualifications.
- Both C1 and native use the extracted Envelope constraints/sliding policy and
  unchanged MeshVertexMovement; original loop bodies and fixed-Time gesture
  assumptions are deleted, with no duplicate drag/history state machine.
- Exact supported primary/recipe comparisons cover two uninterrupted updates,
  limits, aliases/sliding, collision, both realtime modes, marker synchronization,
  final source results and release order. No tolerance is added to bless a port.
- One inverse action restores/reapplies all moved and synchronized scalar fields;
  no-op/net-zero, prior unrelated history, group/layer switch, retired member and
  document replacement behave under the recorded ownership contract.
- Routed Qt input proves capture, immediate second movement during its own raw
  handoff, visible points/rails/curve updates, physical release, quiet capture
  loss, tool change, Escape and strong preparation retirement. Include an actual
  application screenshot/filtered launch log and inspect the affected panel.
- Operation counters satisfy the phase contract with unrelated data scaled;
  relevant Time drag/creation/Pencil, Envelope scalar/reshape/middle/depth and
  rendering/source regressions still pass.
- Refactor review records after sizes, removed responsibilities/decision sites,
  dependencies and production diff. Style/hot-loop review, proportionate lint,
  `git diff --check` and focused semantic tests complete before the coherent
  commit. Apply the repository architecture audit where applicable.

No item above is established by this design document. Append actual evidence and
remaining limitations only as the implementation train completes each gate;
continue the active frontend migration after this bounded slice is committed.

## Current implementation checkpoint

MeshPointDrag replaces TimePointDrag, retaining the mature frames, movement,
collision and minimal inverse owners. Stable dimensions/envelope facts and a
frame-only sliding query admit Envelope. C1's two original scans are deleted and
both callers use EnvelopePointConstraints. Marker synchronization reports its
ordered actual writes into the same inverse; complete storage bindings and
captured Scratch dependency facts stay in the existing request/planner.

Physical point history commits before marker-up. Quiet completion retains writes
and one inverse without inventing RT-off's physical intercept calculation.
Recorded-action refresh is owned by the shared gesture completion, separately
from original movement/release intent. The snapped Cello case writes but retains
false incremental preparation intent; compare settled native release to C1's
`release-action`, immediate replay values to `*-sync`, settled raw replay to
`*-action`. C1 async-only raw snapshots are not a native shadow state.

Exact original comparisons cover cached/trailing point identities, linked/sliding
frames, snapped axes/Alt limits, collision/refinement, both realtime modes,
Loop/Sustain synchronized Amp, raw products and prior Delay undo/redo. SimpleBass
already has Curve=1: these routes do not establish changed-Curve inverse. The
shared packet sequence separately proves changed Curve adoption/rollback and its
inverse. Pitch has its own visible raw-curve update and exact undo/redo case.

Lifecycle checks cover immediate second input before the prepared read settles,
callback retirement at a prepared read, click release focus, empty Shift removal,
quiet capture loss, Escape continuation, tool/load/Prepare retirement and obsolete
receipts. Captured Volume replay while Pitch is displayed and Scratch 0 replay
while Scratch 1 is displayed restore all six scalar values and exact canonical
Time samples without retargeting the UI. Real membership routes Time to Scratch 0.
Movement counters remain identical with four unrelated Guide layers: no Mesh deep
copies, serialization, unrelated resource rebuilds or phase-normalization visits.

After-size/responsibility review (cpp/header lines): EnvelopePointSelection
796/117 -> 998/122; EnvelopeEditSource 440/125 -> 490/132; shared MeshPointDrag
264/108 -> 273/117; VertexCoordinateEdits 410/109; GraphicProductsSource 583/204.
The parent owns one physical receipt, selection/focus, callback fences and phase
completion; stable collaborators are the prepared cache/view, EditSource,
MeshPointDrag, CurveReshapeGesture and SessionHistory. Movement, topology,
constraints, packet composition and dependency planning remain below it. The
refactor pass consolidated click-release context and detail/prepare/owning-paint
handoff. Its 202-line growth is mostly routing and lifecycle fences, not a copied
drag algorithm. Before adding marquee/handles, extract complete input/receipt and
gesture coordination into a cohesive collaborator and remove these parent bodies;
merely appending another gesture to this 998-line parent is not the end state.
TimePointEditor remains 1,141 lines (baseline 1,124); changes here are shared rename,
replay facts and first-touch callback fences, not added domain responsibilities.
Original EnvelopeInter2D is reduced to 826 lines by deleting the two policy scans.

Final evidence:

- Standalone Debug, GCC 11, Qt 6.5.3; four active targets rebuilt with `--parallel 6`.
- Focused native 8 / 172,542 (`envelope-drag-native-absolute-final.log`); broad
  models 99 / 695,530 (`envelope-drag-native-regressions-final.log`).
- Strict Time drag 4 / 2,022,870 and Time reshape 2 / 1,959,405; correct Time
  create/delete/Pencil Create tags 14 / 1,101. Native documents 16 / 31,239;
  shared graphics 98 / 307,830. Detailed log paths remain in the manifest.
- Full Qt Envelope points 12 / zero failures/skips, including two physical moves,
  changed curve pixels/rails, inverse history and all physical quiet endings.
- Envelope controls pass 9 Qt checks; focused Guide display passes 7, with zero
  failures/skips. Both no-legacy boundaries pass. Architecture audit reports 22 existing Cycle V2
  review triggers; this slice changes no Cycle V2 production code. Clang-tidy is
  unavailable. Whitespace and changed hot-loop/scalar-math checks are clean.
- Actual application capture `native-final.png` is 1920x1016 with audio output
  started. Full window and mapped Envelope drag crop were inspected; Guide stays
  visible. Existing shared collision assertion is recorded in ui-bugs, not fixed
  or accepted through looser numeric parity.

Continue next with original Envelope marquee and five handles, followed by the
remaining Envelope authoring/chooser and the other unfinished panel families.
