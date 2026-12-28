# Native Waveshaper marquee and group editing

Status: **implemented and verified**. The fresh original reference baseline is
Curve commit `66c3952b`; final source, original/model/rendering/actual-window,
Release and style receipts are linked by
`build/qt-waveshaper-points-integrated/group/manifest.json`. The larger frontend
migration remains incomplete.

## Visible scope and authority

Complete cumulative marquee, shrinking-box retention, Cmd removal, four edge
handles and interior Move, real inside-box right Clear, source/current/selection
paint and inverse history in the existing Waveshaper canvas. Disabled remains
editable. Pencil, chooser/model/deconvolve and unrelated keys remain separate.

Waveshaper inherits the `EffectPanel` Phase/Amp no-hidden interaction. Original
`Interactor::mouseDown`, `doBoxSelect`, `doDragCorner` and `mouseUp` own event order.
`PointListInteraction::selectorAction` owns actual button/modifier/grip priority:
Shift+right boxes with default left selection; saved right-selection uses
Shift+left. Left grips take precedence over ordinary left action. Plain right
inside the final box clears selection before connected-selection intent.

`doBoxSelect` delegates rectangle and cumulative merge to `SelectionTransform`.
For this no-hidden editor it calls `MeshSelectionGeometry::pointsInBox` over
actual storage, not padded/null-cube intercepts. Shrinking the current rectangle
does not undo earlier additions/removals during that stroke. Moving frames remain
at their original phase until the existing explicit preparation boundary.

`doDragCorner` delegates proposals, limits and ordered write/rollback to
`SelectionTransform` and `MeshSelectionTransform`. It starts transform capture
on first movement; the original cached down basis includes selected frames,
cornersStart and pivots before selection notification/focus/trailing locate.
Cmd selects the existing centred pivot. Edge corners transform from down pixels;
Move recomputes bounds from actual selected points. Do not copy affine math.

Ordinary Phase/Amp limits are0..1. The original adjacent-Phase rule applies only
under its real global-Alt/exactly-one-selected condition. Group transformation
does not call point-drag grid snapping. A flat mesh has no cubes to collide with;
do not fabricate collision rollback by importing hidden-mesh fixtures. Record
actual enabled collision checks and genuine clamping, not a new no-hidden rule.

Release uses `MeshSelectionRelease` for frames → focus → bounds, then commits
the existing transform and runs `PointListInteraction`/`MeshInteractionRefresh`
effects. Sparse up contributes no final drag segment. The real resource owner
prepares FX and, while enabled, its2,048-value transfer. Disabled retains the table.
No Guide table, new rasterizer or alternate canonical producer belongs here.

## Shared seams and one missing adapter

Reuse existing `SelectionGesture`, `PreparedMeshSelection::captureHandle`,
`MeshSelectionView`, stable `VertexCoordinateEdits`/`SessionHistory`,
`SurfaceEditEffects` and `SelectionOverlayItem`. Group writes share the editor's
one inverse owner; do not make another editor/history service for handles.

`PreparedMeshSelection::selectionBinding` currently always calls
`Mesh2DSelection::interceptsInBox`, whose loop excludes every null-cube FX point.
It needs a bounded literal-dimensions branch: no hidden dimensions delegates to
existing `MeshSelectionGeometry::pointsInBox`; hidden dimensions retain the
current intercept path. GuidePointSelection already uses that flat core. No
Wave/Guide kind switch, copied hit loop, duplicated storage index or private
flat-only marquee policy should appear in the parent. C1 continues using the
same mature cores; there is no new numeric body to delete.

Capture original handle facts once before foreign preparation/selection callbacks;
use existing borrowed frame support, checked target capture, retained cornersStart
and pivot helpers. Semantic frame refresh must keep its original timing. Before
release callouts seal the group so a callback cannot overwrite borrowed frames
and resume an old writer. Recheck the existing input/source receipt after every
callback; quiet completion commits accepted values, while load/source retirement
revokes old aliases without preparing a successor. Reuse the same source effects
capture/movement/finish and pending flush as point and Curve input.

## Responsibility review before parent growth

Current WaveshaperPointEditor is710 cpp/114 header lines. Adding roughly150
lines of group routing directly would cross the800-line review trigger. Extract
a complete authored-view owner before adding that routing, subject to review of
the final Curve diff; do not copy Guide's975-line parent or add another facade.

Proposed `WaveshaperAuthoredView` borrows the parent's existing single
PreparedMeshSelection and SelectionGesture. It owns MeshSelectionView, owning
Product/revisions, current/selected/box paint and live cursor/style/input-availability
projection. The cache's numeric aliases and the gesture transaction remain with
their existing owners. It delegates all geometry, hit,
cursor and selection math to the current shared owners. It does not resolve
sources, prepare FX, publish inspector callbacks, finish input or manage history.

Delete parent `editingAvailable`, `metadata`, `publishSelection`, geometry
adoption/revision work (currently110–152 and the projection part of219–230),
and specific product/pointer/hover/navigation forwarding within623–710; retain
source replay and source counters there. Delete the corresponding view/current
fields and Product declaration. Keep source admission/scalar/effects/receipt and
gesture orchestration in the parent. New view publication accepts literal
admitted/token/tool facts; no second source binding check or source callback cell.
The parent keeps its existing cache directly, with no new expose-all child cache
API, shadow index or duplicate current/selection product.

The narrow interface is geometry adoption returning whether content changed,
publication of literal valid/token/tool facts, product read, retained pointer/
group-context/action reads, hover/locate/navigation delegation and quiet view
reset. It does not notify focus/selection/scalar observers, begin/end gestures or
rebuild moving frames during geometry adoption. Original frame capture and checked
foreign callbacks stay explicit parent phases; metadata cannot refresh a cached
box implicitly. Product is a public alias so existing model/input paint consumers
keep their interface. Do not copy Time/Spectrum's depth/cohort branches.

This is the same bounded dependency direction as TimeAuthoredView and
SpectrumAuthoredView, without their hidden-depth/cohort machinery. Target an
approximately90-line net responsibility deletion before group routing; measure
the real after size rather than force a quota. If projection extraction cannot
keep the resulting parent cohesive, record a gesture-composition alternative
before adding more behavior. No new family switchboard or generic UI framework.

## Phase complexity

Marquee scans the actual n flat points, then uses the existing ordered merge:
each of k hits searches the selected vector and removal can compact it. Preserve
that O(n+k(s+k)) bound for s existing selections; do not describe the mature
vector merge as linear or add another membership index for this slice.
Down captures selected frames/checked targets once. Handle updates
work on k selected frames plus required local FX/transfer preparation; they do not
search for hits, index the mesh again, clone storage, serialize or scan history.
Native inverses retain affected fields rather than C1's whole-vertex boundary
snapshot. Release performs original selected-frame/bounds work and one required
source completion; structural membership is unchanged. Metadata/navigation reuse
owning products. Count frame visits, phase/collision queries, preparations, copies
and serialization while scaling unrelated Guide layers/history.

## Original and visible gates

The applied recorder extension is preserved as
`build/qt-waveshaper-points-integrated/reshape/next-group-original.patch`.
Its complete source/compiler/executable closure was frozen before production
under `build/qt-waveshaper-points-integrated/group`.
Extend the existing App Fixture/recorder/capture; no seeds, native coordinator,
forced current/selection or manufactured mesh. Preserve all ten older receipts
byte-for-byte and run old tags separately because copy counters are process-wide.

Use `[original-waveshaper-group]` and separate
`CYCLE_WAVESHAPER_GROUP_ORIGINAL_DIR` / `CYCLE_WAVESHAPER_GROUP_EVIDENCE_DIR`.
Two cohesive cases: enabled RT0/default buttons covers cumulative shrink,
Cmd removal, all five handles and inside-box Clear; disabled RT1/saved right
selection covers alternate marquee and a real Cmd-centred vertical edge clamp.
Each held route has two movements/sparse up and real prior two-update Delay history.
Do not add a source×handle×preference cross-product or fake rollback/snap fixture.

Reuse full all-six values/order/current/four-frame/FX/transfer/paint/history
capture. Add only factual pivots/cornersStart, live callback bounds/frames and raw
input/settings facts not already present. Record down/move-sync/UI/up-sync/UI and
actual transform action drain/replay separately; no pre-assertion substitutes for
observed source work. Natural clamping or invalid-box behavior discovered by the
first run may refine the fixture, preserving rejected evidence before changes.

Seal first/repeat and old-ten bytes before production. Actual Main RED must use
the existing overlay/input and fail only absent selection/transform, with enabled/
disabled normal/minimum routes. Completion includes defined numeric/source/paint/
frame history parity, pre-write/release-focus reentry, quiet/capture/load/successor
retirement, prior coordinate/membership/Delay inverse compatibility, unchanged
Guide/shared regressions, original post-gates, routed DPR1/2, refactor/style/tidy
review and captures. This document remains incomplete until that visible workflow
and the meaningful ownership/deletion targets are delivered.


## Sealed original and GUI evidence

`build/qt-waveshaper-points-integrated/group/original-gates-receipt.json` records
all commands, executable/source/compiler identities and logs. The source closure
has 1,083 inputs/5,845,396 bytes at `66c3952b`; the fixture SHA is
`a5eb378d9a6e4291cad33a11e4732fc93017f616c0a053c607da21485018c674`.
The resumed Debug `Cycle_tests` build passed with parallel 6; the interrupted
build log remains preserved. No numeric implementation or fixture refinement was
needed for the new original gates.

The original first run passed 2 cases/2,469 assertions; repeat passed 2/2,475.
Both new files match byte-for-byte (9,390,666 bytes), covering 87 enabled RT0 and
25 disabled RT1 phases. Fresh separate old point, membership and Curve processes
preserve all ten prior files exactly. The executable SHA is
`8e18c0223b9e677dc18ed886695a0da3147bc728d02cb4e31155b2e4f29d1f45`.

Observed original box movements add four logical points while retaining the old
empty selected frame pack and unchanged callback count. Physical release prepares
the four frames before focus. Five handles retain their down pivots/corners;
first movement alone starts the pending inverse. The disabled centred vertical
route genuinely clamps amplitude while preserving the transfer table. Clear
notifies the old down frames, then clears only selection/selected frames/bounds;
its focus sees empty selection and idle up adds no callback.

`group/qt-main-red-receipt.json` separately seals the pre-implementation actual
Main failure: setup/cleanup pass and four semantic failures at normal/minimum
sizes. Box selection selects no actual points; all five handle routes dispatch
two held updates and sparse up at both sizes but change no coordinates. The
read-only owning group DTO is available before these failures. No missing API or
unsupported setup is used as a RED criterion.

## Shared completion and responsibility review

Completion retains a source-neutral owner/capture receipt before opening history
scopes. It snapshots constant-size completion and box facts, refuses movement
while completing, and rechecks owner, capture serial and history generation after
both scope construction and numeric commit. History separately admits its original
input candidate using a begin serial: retirement and a same-address successor need
not clear durable history. Physical release seals borrowed frames before observers.
These fences add no movement work or alternate numeric path. Marquee down retains
the original empty origin rectangle; the saved initial pointer still anchors its
first real movement.

The mechanical authored-view extraction reduces the parent from 710/114 cpp/header
lines to 656/93. The completed group behavior and named-phase refactor bring it to
802/97; the new view is 119/82. The 800-line review is recorded in
`group/view-extraction/final-architecture-review.json`. This is a responsibility
review, not a line-count claim: Product ownership, geometry revisions/adoption,
retained pointer, styling and paint publication leave the parent. It retains
checked source/scalar/input orchestration over the same cache and numeric owners.
The parent and view share one supported-action predicate. Flat hit eligibility is
one literal dimensions branch in the existing cache; hidden callers retain their
old intercept path. No second cache, copied affine/selection/DSP body, source
resolver in the view, or frontend-family switch is introduced.

`WaveshaperGraphicSource` owns real FX/transfer preparation; `SurfaceEditEffects`
owns preparation/detail/publication cadence; `PointListInteraction` owns input
intent and original selection policy; `SelectionGesture` and shared transforms own
marquee/handles; `VertexCoordinateEdits` owns affected-field inverses. Parent
clear, cached selection and capture phases delegate to those owners. Reentrant
Erase and rejected completion retire their own completion latch without touching
a successor. No further Pencil behavior may grow this parent before the bounded
source/scalar composition review in
`cycle-v1-native-waveshaper-pencil.md` is implemented.

The native shared history intentionally admits a group capture on down and gates
Undo/Redo while held; C1 starts its transform undoer on first movement. The test
qualification is confined to that captured admission interval. Durable labels,
dirty state and the complete stacked transform/Delay replay remain exact. Original
private final-selection rectangles remain in the captured evidence; native tests
assert owning projected corners at every phase/callback, actual marquee rectangles
and routed handle/Clear behavior. No test-only production rectangle API or copied
bounds calculation is added.


## Final verification

Focused native checks pass 9 cases/427,061 assertions, including all 112 original
phases, reentrant Erase with separate membership/coordinate inverses, prepared
callback replacement, quiet completion, held preset-load retirement and unchanged
per-phase work with unrelated Guide layers/history. Related checks pass
97/20,988,808. Rendering passes 12/61,485 with no optional reference skips;
legacy exclusion passes. Five LLVM18 units have no new advisories; four unchanged
History sites are independently reproduced. Final original post-gates preserve
all 12 files byte-for-byte (26,027,868 bytes) in four fresh processes.

Actual Main verifies each requested handle at 1920x1016 with the effect enabled
and 880x540 with it disabled, at DPR 1 and 2, with two held updates, sparse
release, one inverse and exact Undo/Redo. The actual enable button and source flag
are checked before every stroke; forty observations confirm both source states.
Additional source-state evidence is in `group/additional-source-state-proof/`. All four
Waveform crops remain byte-identical across the refactor and test-fixture update.
Prior membership, Curve and Spectrum group GUI workflows pass. Full Guide GUI
passes all 20 test phases after the read-only test fixture distinguishes owning
point-selection paint from group-box paint. An inactive singleton box intentionally
has no group selectedWorld product; no production behavior or old semantic
assertion was weakened. Failed assertions, original fixture bytes and the boundary
audit remain preserved; no compiled-baseline GUI execution is claimed.

Debug and Release CycleQt build successfully. The real Release Cello application
starts audio, captures 1920x1016 at DPR 1 and exits normally. Its untimed backend
metadata confirms NVIDIA GTX 1080 Ti hardware OpenGL, threaded rendering, swap
interval 1 and one swapchain sample. This is runtime identity evidence, not a new
latency/FPS claim. The darker effect-title recipe is retained. Next visible work
and the required composition boundary are in the Pencil design.
