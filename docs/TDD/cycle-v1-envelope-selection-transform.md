# Cycle v1 Envelope marquee selection and five handles

Status: implemented and verified. Original cumulative
marquee/Cmd removal, final box/grip and five handles now work through real Qt
input. Original 129 phases / 387 files repeat byte-exactly and remain exact after
shared extraction. Final model proof passes 62 cases / 7,062,325 assertions;
Qt Envelope passes 15 checks, controls 9, Guide 7; focused rendering passes 12 /
67,466, with zero failures/skips. Evidence:
build/qt-envelope-selection-transform-integrated/manifest.json.

## Bounded scope

Restore cumulative marquee selection, Cmd removal, the retained final box/grip,
all four edge handles and the interior Move handle for Volume/Pitch/Scratch.
Reuse current point/Curve gestures, inspector, marker commands, source lifecycle,
history and renderer products. Creation/deletion, Pencil, chooser and 3D input
remain separate. Keep WavePitch group transformation unavailable while its
sample-period regeneration/save path is unsupported.

## Exact C1 authority

- `lib/src/Inter/Interactor.cpp`:
  `mouseDown`, `updateSelectionFrames`, `setMovingVertsFromSelected`,
  `setMouseDownStateSelectorTool`, `doBoxSelect`, `doDragCorner`,
  `resizeFinalBoxSelection`, `mouseDrag`, `mouseUp`, `deselectAll`.
- `cycle/src/Inter/EnvelopeInter2D.cpp`:
  `getVertexPhaseLimits`, `getLinesToSlideOnSingleSelect`,
  `shouldDoDimensionCheck`, `doExtraMouseDrag`, `syncEnvPointsImplicit`,
  `doExtraMouseUp`.
- `lib/src/Inter/Interactor2D.cpp`:
  `getVertexPhaseLimits` / `adjacentVertexPhaseLimits` retain inherited Alt policy.
- `lib/src/Inter/Mesh2DSelection.{h,cpp}`:
  `interceptsInBox`, `prepareSelectedFrames`, `prepareMovingFrames` already own
  the hidden 2D hit/frame recipes.
- `lib/src/Inter/SelectionTransform.{h,cpp}`:
  `marquee`, `mergeSelection`, `pivotPoint`, `pivots`, `frame`,
  `proposal`, `limitPosition`, `transformCorners` own existing geometry/math.
- `lib/src/Inter/MeshSelectionTransform.{h,cpp}`:
  `apply` owns ordered proposed writes, contextual limits, collision validation,
  lastValid rollback and the applied inverse packet.
- `lib/src/Inter/EnvelopePointConstraints.{h,cpp}` and
  `EnvelopeMarkerEditing.{h,cpp}` already own Envelope limits/sliding and
  implicit marker direction/synchronization, including ordered marker packets.
- `lib/src/Inter/VertexTransformUndo.cpp` records original broad vertex history;
  native `VertexCoordinateEdits` / `SessionHistory` own minimal inverses.

## Required event and numeric order

Down updates world/start and calls `updateSelectionFrames` BEFORE classifying
the action. That prepares moving frames, ordered selected frames, press-time
selection corners and logical pivots, then notifies selection. Universal focus
and refresh precede one trailing locate. Do not reclassify from a new hit first.

Use existing `PointListInteraction::selectorAction` unchanged. With the default
SelectWithRight=false, Shift-right starts a marquee; Shift-left remains point
selection. Cmd removal is a live marquee-movement fact. Highlighted handle
precedence and alternate SelectWithRight behavior remain the shared policy.

Marquee movement uses `Mesh2DSelection::interceptsInBox`: round projected prepared
intercepts, require a non-null admitted cube, choose its closest corner using
the adjusted interaction morph. Envelope forces interaction Time to zero and
does not distort Scratch time. Preserve intercept order. Do not substitute an
all-mesh/free-point scan. `mergeSelection` is cumulative: shrinking does not drop
previous hits; Cmd removes current hits. `doBoxSelect` refreshes the final box
but sends no per-move selectionChanged notification. There is no Envelope
implicit marker-sync hook for BoxSelecting.

Handle targets are the original ordered `selectedFrame`, expanded from logical
selection with raw owner morph, Envelope owner policy and existing link settings.
Keep aliases. Do not use singleXY/singleHorz, so point-drag release-line targets
are not silently applied to handles.

Pivots instead use logical selected vertices. The original
`updateSelectionFrames` gets each vertex's closest owner using raw morph, reads
its Time pole, then calls `SelectionTransform::pivotPoint` with
includeInCentre=false only for an Envelope Time-pole corner. All logical points
still contribute to extrema. Envelope does not wrap Phase, including release
points above one. Do not average expanded linked frames, exclude Time poles from
bounds, or invent a different zero-included mean. Characterize an all-excluded
selection if an actual supported workflow exposes it.

`doDragCorner` starts transform undo on the first move and calls the shared
SelectionTransform/MeshSelectionTransform pipeline. Keep handle indices 0..3 and
interior Move=4 as defined by the existing shared implementation. Cmd uses the
logical centre pivot; otherwise existing edge pivots apply. Limits are queried
AFTER proposed coordinates are written. Reuse inherited Alt limits against the
live proposed Phase, then shared Envelope marker caps. This differs from a
pre-write point-drag limit query.

Group motion only validates the existing source collider and restores complete
frame lastValid values on rejection. It has no point-drag bisection/refinement
or phase normalization. Do not add collider setup at group begin: existing Time
proof explicitly distinguishes a fresh collider from prior point/scalar edits.
Accepted nonempty clamped/net-zero frames still request local preparation and
LoweredRes; inverse changes and preparation intent remain separate.

For edges, transform cached corners; for Move, recompute selected bounds.
Then `EnvelopeInter2D::doExtraMouseDrag` performs implicit marker synchronization
before effects/coordinates/refresh. Handles have no unconditional per-move
selectionChanged notification; do not import ordinary point dragging's callback.
Marker writes may touch corners outside selectedFrame. Adopt their ordered
packet into the SAME inverse gesture, including valid no-net-change/empty-frame
updates when the original marker hook still runs. Do not let completion-only
writes invent movement preparation intent. Keep the pre-sync box/corner phase;
a prepared product refresh must not silently recompute it after marker sync.

Physical up for BoxSelecting/DraggingCorner first rebuilds selected frames and
sends focus when selection is nonempty, then refreshes the final box. Transform
history commits BEFORE Envelope marker inspection/RT0 intercept calculation;
shared release/detail effects follow. Quiet ungrab/tool finish retains accepted
handle writes and completes their action/effects without inventing the physical
RT0 calculation. Capture Escape/continued held behavior from actual C1 input;
do not assume Guide's inverse-cancel policy.

## Reuse and smallest shared gaps

1. Add one small shared pivot-fact assembly operation, preferably to
   `Mesh2DSelection`, used by C1 `updateSelectionFrames` and native Envelope.
   It delegates closest-owner/Time-pole facts and existing pivot arithmetic.
   Delete the original C1 assembly loop. No second centre/pivot algorithm.
2. Reuse `cycle-qt/src/domain/SelectionGesture.{h,cpp}` for marquee/handle
   state, box/corners, checked frame admission, inverse lifetime and overlay.
   Its Surface currently has a fixed group. Add an explicit idle source-group
   bind/reset contract so Envelope can switch groups safely; retire the old
   gesture/box before rebinding. Keep dimensions/wrapping literal, without a
   source-family switch or an Envelope copy of this state machine.
3. Give SelectionGesture the same narrow applied-completion adoption contract
   now used by MeshPointDrag. Existing adoption only resolves its initially
   checked frame map; marker completion needs first-touch capture through the
   supplied source captureTarget for additional corners. Reuse
   VertexCoordinateEdits and ordered VertexValueBatch rollback; no new history
   owner or external action registry.
4. EnvelopeEditSource supplies SelectionGesture::Binding/HandleCapture facts:
   intercept hits; prepared selected frames; shared pivots; checked coordinate
   targets; shared transform write using its persistent collider and limits.
   Reuse current durable LayerTarget replay and captured Scratch-channel refresh.
   Preserve current selected raw preparation and single canonical coordinator.

## Composition and paint boundary

Measured during research: EnvelopePointSelection 998 cpp,
EnvelopeEditSource 490 cpp, EnvelopeSelectionView 113 cpp,
SelectionGesture 312 cpp. Do not append another state machine to the parent.

Before adding group routing, extract the existing Envelope receipt/token and
point/Curve/group input coordination into a cohesive Envelope input collaborator.
It composes the existing neutral children and owns one input lifetime/receipt
authority. Move the existing bodies/fields rather than copy them. Keep numeric
facts, marker completion, collision and source preparation in EnvelopeEditSource;
keep certified geometry/publication orchestration in the parent. Recheck after
foreign callbacks through one authority, not parallel parent/child policies.

EnvelopeSelectionView currently keeps its own private selection box and hit
logic. Replace that box ownership with SelectionGesture delegation for handle,
contains, refresh/reset and view tagging. Retain pointer/near-curve facts in the
view. Delete superseded box fields/math; do not retain two authoritative boxes.

Use existing SelectionOverlayPresentation::State and
`cycle-qt/src/presentation/SelectionOverlayItem.{h,cpp}` unchanged. Publish the
state through EnvelopePointSelection::Product and EnvelopePointSelectionModel's
existing PointOverlayProduct. Enable PreparedMeshSelection's existing logical
world coordinate product for box reprojection. Add SelectionOverlayItem as a
direct EnvelopeCanvas child at z4, like `Time2DCanvas.qml` / `GuideCanvas.qml`,
using drawableRect, current viewport and editor source. It must remain above
points/scales, outside plot clipping and independent of point hover-only hiding.
No new QML affine, grip paint or hit algorithm is needed.

## Original traces before implementation

Extend the existing real Envelope fixture only after the point slice is sealed.
Use a dedicated selection-transform prefix/environment pair with no fallback to
older selection/scalar/point evidence. Keep V1 primary capsules unchanged and add
a compact actual recipe: pointer/buttons/keys, hit/edge, pivots and inclusion
facts, selected-frame aliases/origins/lastValid, limits, box/corners/grip,
notifications, marker direction/writes, intent/detail and source/count phases.
Store actual original outputs; no modeled affine/marker oracle.

Two cohesive cases are enough for a first useful matrix:

- Actual Cello marquee expand -> shrink -> Cmd removal -> release, plus real
  existing multi-selection and an alternate-button admission check. Prove
  cumulative order, final grip and source work in RT0/RT1.
- Real multi-selection, all five handles with two moves/release/undo/redo;
  include Cmd centre, links/aliases, a pressured/clamped move, prior unrelated
  Delay history, and SimpleBass Loop/Sustain synchronization. Include fresh versus
  prior point/scalar collider state. Combine distinct contracts rather than
  repeat all established Time/Guide affine permutations.

Capture down, each move sync/UI, release before/after action completion and
undo/redo. Repeat must preserve every primary/recipe file before shared changes.
Native proof then adds fast consecutive updates, quiet capture loss, Escape,
Prepare retirement, load replacement and hidden Volume/Scratch replay. Reuse
the current point/Curve scalar and unrelated-resource complexity regressions.

## Cost contract

Let I be source intercepts, S logical selection, H hit count, K expanded selected
frame entries including aliases, and V vertices of the edited mesh. Report
intrinsic collision work and required source rendering separately.

- Down: original O(I + selected owner/link work + K + S) plus hit/hover work;
  preserve original preparation phases and source-generation admission.
- Marquee move: O(I) projection/eight-corner queries, original O(H*S) membership
  merge in the worst case, and O(S) bounds. No motion DSP, dirty or inverse action.
  Physical RT0 up still has the original explicit intercept/index work.
- Handle move: O(K) proposal/write/adoption work. X-affecting handles additionally
  have original O(K*I) phase-limit scans; Y-only handles do not query Phase limits.
  Add existing collision validation/rollback, O(S) marker-direction work and fixed
  eight-corner synchronization. Zero phase-normalization cube visits.
- First move/up: C1 has O(V) vertex snapshots/comparison; native retains only
  affected coordinate/marker inverses. No live Mesh clone or serialization.
- Replay: resolve/write recorded affected identities, then existing role-qualified
  source completion. No unrelated layer/resource/history scans.

Prove counters for hit/limit/frame visits, collision, rollback, marker/inverse
writes, source preparation, copies and serialization. Scale unrelated guides,
Envelope groups and history while holding the edited delta/intercepts fixed.
Do not mislabel required source-render or edited-intercept work as unrelated.

## Dependency sequence

1. Point-drag slice is verified and committed as 94fa2a5e.
2. Seal independent original group captures/repeat and manifest.
3. Refactor existing Envelope input ownership with point/Curve behavior unchanged;
   establish the single receipt/lifetime authority before adding another input.
4. Extract shared pivot facts; add neutral group-binding/completion adoption;
   rerun original-equivalence and existing Time/Guide tests.
5. Supply Envelope source facets, route real group input and reuse overlay paint.
6. Verify exact supported phases, complete inverse/source behavior, Qt two-move
   input, lifecycle/costs and real panel capture. Review deletion targets, after
   sizes, dependencies and style before one coherent visible-slice commit.

This stays a frontend slice. Record unrelated assertions/source deficiencies;
do not grow it into a generic interaction framework or DSP/undo parity project.

## Concrete composition contract

The pre-group refactor splits the 998-line parent into retained
EnvelopeSelectionState and EnvelopeInput beneath its unchanged public facade.
State owns cache, neutral coordinates and SelectionGesture, View, EditSource,
revisions and the single continuation lifetime/serial. Construct coordinates and
SelectionGesture before View, then Source, then Input. Input owns mode, physical
and marker receipts, sequence, Curve target and Point/Curve children; it borrows
the typed state and shared inverse/selection owners. No late attach, State-to-Input
callback, parallel readiness flag, second source/history owner or renamed giant
input class is accepted.

Move the existing prepared/cache/paint and context/phase operations to State;
move press/move/up/quiet finish, middle capture, marker receipt and physical
routing to Input. The facade orchestrates producer adoption, literal retirement
and product merging. Source admission remains EditSource's policy; durable
history identity remains VertexCoordinateEdits/SessionHistory's policy. The
existing external completion and persistent-acceptance callbacks remain typed
outputs, not per-gesture service bundles.

Producer admission returns one small owning classification/fact plan under the
same continuation guard. The facade abandons old Input before retiring Source,
then applies the plan only while its guard remains current. Same-snapshot reads
preserve held input and original serial behavior; a newer bound read refreshes
paint without redoing cached transformed corners. Actual Prepare, replacement
and retired storage invalidate the old lease. Every foreign prepared/context or
completion callback is fenced before another old-source/gesture access.

Deletion proof must include the old parent receipt/token/serial fields and
physical routing bodies, old View box/corner fields and duplicated selectionBox
calls, the original C1 pivot assembly loop, fixed neutral group binding and the
initial-frames-only completion resolver. State, Input and facade sizes are
measured after implementation; the parent must materially shrink. Target sizes
are facade 220–300 cpp, State 300–380, Input 500–600 before group routing, with
review before any component approaches 800. A small increase in declarations is
acceptable only with removed responsibilities and duplicate policy sites.

The shared SelectionGesture completion, like MeshPointDrag, owns preparation for
requested movement or an actual recorded action; releaseIntent retains only
original movement intent. Delete the redundant Time handle prepare OR at its
caller. Guide already consumes prepareLocal, releaseIntent and History effects
separately. No forced detail restoration is inferred from recording an action.

## Current implementation checkpoint

The shared logical pivot assembly replaces the C1 loop and serves original,
Time and Envelope callers. Neutral SelectionGesture supports checked idle group
binding and ordered completion-packet adoption beyond initial frames. Envelope
Source supplies literal hits, frames, pivots, persistent collider and one shared
Phase/Alt/marker-limit query. Original transform/collision and marker algorithms
remain unchanged. Source restoration, graphics and history retain their existing
owners; no second coordinator or copied projection/movement algorithm is added.

The former 998-line parent is now a 132-line facade over retained State (369/122
cpp/header) and Input (775/82). State owns cache, Source, View, revisions, neutral
coordinates/selection and one continuation guard; Input owns the sole physical/
marker receipts, sequence, gesture children and focus/commit ordering. Stable
collaborators are typed, with no per-gesture callback bundle. View (117/55) delegates
its sole box/corner owner and directly tags cached pixels during middle navigation.
The old private box/math and mixed parent bodies are deleted. Source is 537/137,
neutral SelectionGesture 336/143; no new production header reaches 300 lines.
Input is deliberately one ordered physical-input orchestrator, with all math,
constraints, inverse composition, prepared scene retention and source phase
mechanics elsewhere. Review this responsibility boundary before adding later
gestures; do not simply grow it beyond 800 lines.

The refactor pass centralizes Point/Group post-commit source release in State.
Original frames -> focus -> box -> history -> markers order is retained for Group;
Point keeps its different history-before-marker order. Receipt GroupCompleting
owns precommit observer publication, so nested quiet completion consumes that
phase without recursively republishing it. An unconditional prepared observer
and a focused observer/tool change each close one action, preserve accepted
values, skip physical RT0 calculation and fence stale outer continuations.

Marquee movement publishes logical paint without per-move frame/context/source
work. PreparedMeshSelection explicitly acknowledges the current logical selection
while retaining its original moving frames; normal explicit press/up phases own
frame rebuilding. This preserves C1's retained-frame paint after Cmd removes the
last logical point. Right-click dismissal resets the original highlighted corner.
The prior middle-navigation test now checks original point-versus-Move admission
using work counters, replacing its obsolete unsupported-handle rejection.

Exact proof covers nine real handle recipes, aliases, centred pivots, clamping,
fresh versus previously initialized colliders, both realtime modes and prior
Delay history. Loop+ordinary-point movement changes eight Amp values outside
initial frames on each update; the one inverse restores all six fields. Six
phase-specific counter vectors stay identical with four unrelated Guide layers;
there are no Mesh/owner copies, serialization or Guide preparation in the gesture.
Routed Qt proof covers cumulative/shrinking/removing marquee, all five handles
with two actual updates, visible mapped ink, inverse history, A/Escape continuation,
quiet focus/tool finish and load retirement. Shared point/Curve/scalar/depth,
Time/Guide selection and inspector regressions remain passing.

Final evidence (all log paths retained in the manifest):

- Standalone Debug, GCC 11 and Qt 6.5.3, explicit `--parallel 6`.
- C1 original/repeat 2 / 2,248 and 2 / 2,326; after extraction 2 / 2,326, all
  129 phases / 387 files exact. Superseded weak marker recipes are preserved in
  a separate historical receipt and excluded from acceptance.
- Strict native original comparison 2 / 226,407; cost/callback/publication 4 /
  228,257; final broad models 62 / 7,062,325. No tolerance was relaxed.
- Qt Envelope points 15, controls 9, Guide 7; rendering 12 / 67,466, all zero
  failures/skips. Both shipped native no-legacy boundaries pass.
- Actual app `native-final.png` is 1920x1016; audio output starts. Full window,
  orange marquee and transformed handle/grip panel captures were inspected.
- Architectural audit reports 22 existing Cycle V2 review triggers; no Cycle V2
  production change belongs to this slice. Changed hot loops contain no new
  scalar std math, whitespace is clean and clang-tidy is unavailable.

### Original RT0 authored-curve publication boundary

Sealed original captures have 384 X/Y samples before and during marquee, then
zero at both RT0 release-sync and release-ui while retaining nine intercepts.
`calcIntercepts()` runs geometry-only preparation, clearing waveform arrays
without baking them; the original source section therefore paints no curve.
The focused model case proves that same empty owning/rendered publication and
a subsequent real Red preparation restoring exact numeric samples. No production
sampling-eligibility or DSP change is needed.

Undo subsequently prepares a drawable source. Its visual restoration compares
the same prepared authored state captured before the unchanged-geometry RT0
marquee setup, preserving this original phase distinction. The original behavior
is documented in ui-bugs rather than silently changed by the frontend port.

Continue with Envelope point/cube creation and deletion, then Pencil and chooser,
followed by the other unfinished frontend families. This bounded visible slice
does not complete the full parity goal.
