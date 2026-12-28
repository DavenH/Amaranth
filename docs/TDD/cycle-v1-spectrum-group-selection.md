# Spectrum2D marquee and working selection handles

Status: implemented and verified as a bounded Spectrum authoring slice. Full
Spectrum authoring and frontend parity remain incomplete.

## Scope and authority

Restore Magnitude/Phase cumulative marquee, the final selection box/grip, all five
handles and literal right-click ClearSelection. Keep topology, Pencil, middle
capture, sample/DrawWave editing, connected selection and keyboard deselection
outside this slice. Existing notifying viewport changes still update the box.

SpectrumInter2D inherits Interactor's box and handle behavior. Interactor owns
down/release ordering and cached action/basis facts; PointListInteraction owns
button/modifier priority. SpectrumInter2D::doExtraMouseUp delegates to
SpectrumGraphicSource::completeSelectionRelease, including audio enablement for
meshes with fewer than six cubes.

| Concern | Authoritative shared implementation |
| --- | --- |
| Hidden 2D marquee hits | Mesh2DSelection::interceptsInBox |
| Moving/selected frames and pivots | Mesh2DSelection::prepareMovingFrames, prepareSelectedFrames, selectionPivots |
| Cumulative merge and affine proposals | SelectionTransform |
| Limits, ordered writes and rollback | MeshSelectionTransform::apply |
| Bounds, handles and grip | MeshSelectionGeometry, SelectionOverlayPresentation |
| Affected-field inverse and replay | VertexCoordinateEdits, SessionHistory |
| Capture and source effects | SelectionGesture, SurfaceEditEffects |
| Selected frames → focus → bounds | MeshSelectionRelease::prepare |

Reuse these algorithms unchanged. Qt translates events, owning paint products
and toolkit lifetime; it adds no marquee, transform, collision or history math.

## Phase contract

Down prepares the cached current's three moving-frame lists and logical selected
frames, then captures cornersStart and pivots before selectionChanged. Capture
also precedes scalar.prepare because its observer is foreign code. Classifying
the action, focus and the trailing physical-pointer locate follow. Keep cached
hover identity distinct from the trailing hit. Left-handle, Command, Shift and
SelectWithRight priority remain shared selector decisions; default Shift-right
starts marquee, and alternate preference uses the opposite button.

Marquee scans prepared intercepts, rounds their projected positions and asks each
admitted hit cube for its closest corner using adjusted Scratch interaction
morph. Preserve intercept order and aliases before cumulative merge. Shrinking
retains earlier additions; Command removes the current hit set. Movement updates
marquee/bounds without rebuilding frames/pivots, notifying the inspector,
preparing raw data or recording history. Do not substitute 3D pair queries,
Guide's all-point scan, FFT harmonics or free depth points.

Handles borrow ordered selectedFrame, including aliases and mutable lastValid.
Expansion and logical-selection pivots use raw owner morph and original wrapping
rules, not expanded-target means or box midpoints. Indices are Left0, Bottom1,
Right2, Top3, Move4. Command selects the original arithmetic-mean pivot. Proposals
remain absolute from press origins and the expanded pixel box; edges transform
cached cornersStart, while Move recalculates bounds. Do not add Shift locking,
grid snap, point-drag refinement or phase normalization.

Spectrum supplies actual frequencyMinimum/frequencyMaximum as X fallback and
[0,1] for Y, plus snapshot.wrapsVertices. With Alt and one logical point, the
shared adjacentPhaseLimitsAt query uses the already-written proposed phase.
Alt comes from global snapModifiers; centred Command comes from the event.
Marquee/closest-corner lookup use adjusted interaction morph, while selected
frame expansion and pivots use raw owner morph.

Group collision validates the existing source-owned collider; point/scalar
editing may have warmed it. Begin must not perform collider setup. Preserve
ordered accepted writes and whole-frame lastValid rollback. A nonempty clamped
or net-zero attempt can retain preparation/detail intent without an inverse.
Preparation, persistent changes and final inverse fields are separate facts.

Nonempty marquee/handle physical up seals movement before replacing borrowed
frames, prepares selected frames only, focuses while the old box is observable,
then resizes bounds. It does not rebuild the three point-frame lists or recapture
pivots/cornersStart. Empty selection skips that block. Commit the inverse before
the Spectrum physical hook and shared source effects.

Right-clear chooses Idle. It clears logical selection, selectedFrame, box/corners
and highlight, retaining the three point-frame lists, pivots and cornersStart.
Down still publishes its original pre-dispatch selection callback, empty focus
and trailing locate. Idle up skips click reconstruction but invokes the physical
hook. Default held right remains Idle; alternate SelectWithRight can continue
that receipt through actual point dragging. Do not turn every stationary receipt
into ClickSelecting or add keyboard deselection as a fixture shortcut.

## Ownership and shared deletions

SpectrumEditGestures owns one long-lived SelectionGesture beside its point and
Curve children, sharing stable VertexCoordinateEdits and SurfaceEditEffects.
Idle domain changes update literal group/dimension/wrapping facts; they do not
reconstruct the inverse owner. One captured replay consumer serves all gestures.
SpectrumPointSelection retains source admission, current hit/logical selection,
tokens, focus, source callbacks and owning point/depth publication.

PreparedMeshSelection retains storage indices, prepared geometry and selected
frames. Its captureHandle(GroupHandleFacts) assembles the existing shared
transform context from supplied pivots, optional cornersStart, collider, limits,
phase-limit facet, enabled fact and checked captureTarget factory. FrameRetention
Copy preserves Time's existing owned vector; Borrow exposes Spectrum's real
selected-frame storage. Its selectionBinding delegates hits to
Mesh2DSelection::interceptsInBox using existing index/admission maps and queries
interaction morph once per movement. No source effects or source-kind switch
belong in this owner.

TimePointSelection's former captureSelection/write and selectionBinding/hit
assembly is deleted; its wrappers now supply the original facts to the prepared
owner. Time retains its late pivot query against current library selection;
Spectrum queries before down observers. This extraction changes neither timing
nor durable resolution/lookup counters for the existing Time caller.

Spectrum's local box field, refreshBox body and direct handle/contains/selectionBox
mechanics are deleted. SelectionGesture owns them. Its optional
HandleCapture::cornersStart preserves Spectrum's pre-notify corners without
replacing beginHandle's live box bounds. Existing callers retain their initial
box default. Same-receipt callback changes cannot retarget earlier pivots/corners;
retirement/rebind revokes the receipt.

MeshSelectionRelease::prepare shares selected-frame → focus-with-old-box → bounds
ordering across C1 and both native group owners. Callers keep action eligibility,
sealing, inverse commit and physical/source hooks. SelectionGesture also owns the
cached-box eligibility guard formerly duplicated in SurfaceSelectionFrames:
opposite logical selection cannot manufacture corners before an explicit bounds
phase. Invalid shared bounds clear logical selection/reset the box without
clearing retained frames or completion flags.

SurfaceSelectionFrames is only a sequencing reference. Its 3D query, wrapped
primary-Y restoration and [0,1] X limits do not fit Spectrum2D; reuse the neutral
cores rather than adding a 2D/3D kind switch.

## Lifetime, navigation and replay

Use checked source-epoch receipts through own preparation gaps. Seal/release the
borrow before frame replacement or structural retirement. Quiet capture/tool/
domain completion commits accepted writes without a physical-up hook. During a
release-focus callback, quiet completion of the same bound receipt commits once
and revokes the outer continuation; unavailable storage is abandoned while old
storage still lives. Stale events cannot finish or mutate a successor.

SurfaceEditEffects alone owns activity, realtime/detail, opposite-update and
canonical scheduling policy. Composition supplies actual prepared/lowered/
release/recorded facts. Noncurrent replay prepares its captured target through
the existing effects boundary without selecting or resizing a successor.

Coordinate undo/redo restores raw/point/depth products but DOES NOT refresh cached
selection bounds. Original point and handle inverses both use
TransformVerticesAction; Spectrum's inherited captureTransformReplay is empty,
and deferred Interactor::performUpdate updates depth/repaints without resizing.
C1 retains its transformed box even after the undo UI drain. Keep literal cached
pixels until an explicit bounds phase, such as notifying zoom, selection/group
movement or nonempty physical completion. Ordinary hover does not resize them.
The added replay bounds decorator was deleted; no receipt-kind exception is needed.

Native inverse publication prepares owning raw/point paint synchronously, while
C1 defers those products. Only those numeric/point products use the exact
corresponding C1 UI capsule at inverse-sync. Selection overlay, frames, callbacks
and history keep their literal phase references; no epsilon or skip applies.

Spectrum inherits Interactor::doZoomExtra, unlike Time's explicit no-op override.
Existing view-listener facts retain pointer/modifiers, replace bounds/zoom,
refresh bounds on notifying changes and retag on direct navigation. No hit search,
raw preparation or sample copy belongs here; guard unbound/invalid views.

Qt forwards owning SelectionOverlayPresentation::State through domain and facade
point products. Existing SelectionOverlayItem shares the authored drawable
rectangle and appears above points/depth/scales. Box visibility is independent
of point hover-only visibility. AuthoredPointInputItem retains toolkit capture;
each button's availability comes from the shared selector, including alternate
marquee, handles and right-clear.

## Complexity and test boundaries

Down costs the original prepared hit and affected current/logical-frame/owner
work. Marquee movement is O(intercepts + fixed eight-corner hit queries), with
O(1) indexed admission per hit. Handle movement is O(ordered frames + existing
collider validation), plus required local rendering. Movement must not rebuild
indices, search nearest hits, normalize phase, set up collision, clone Mesh or
serialize state. Indices are built only with required source geometry.

C1 captures the whole mesh on first transform movement; native adopts the
already-applied VertexValueBatch into the stable affected-field inverse. Commit
captures no complete mesh/owner snapshot. Count frame/hit/index/phase/collision/
rollback visits, inverse work and raw/local/opposite/canonical preparation per
phase. Scale unrelated Guide geometry and prior history independently; the
edited source/delta remain fixed. No Guide table/resource preparation belongs to
navigation or marquee. Reuse existing affine/Time/3D primitive proofs.

The literal matrix covers four Mag/Phase button-preference marquee/Clear routes
and seven handle routes: all five handles, Command mean, linked aliases,
reciprocal-realtime Move, point/scalar-warmed collision, zero-first, clamp and
net-zero. Each transform has two events, completion and composed Delay replay.
Warm setup establishes its box through real marquee and inside-box Clear.
Separate native cases cover stale/reentrant completion, hidden-source replay,
prior point/Curve inverse retention and deterministic unrelated-work counts.
Actual Main covers real orange/magenta pixels, projected handles, capture,
release elsewhere, exact undo/redo, navigation and normal/minimum DPR1/2 layouts.

The immutable inspector packet matches the last recorded C1 callback snapshot;
C1's live selectedFrame.lastValid mutates between notifications. Exact two-event
mesh results, alias/rollback behavior and fresh release callbacks prove live
frame consumption. Do not add private shadow getters or duplicate frame products.
C1-only transform pending/action descriptions and toolkit stage-detail flags are
diagnostics; compare native canonical stage work at its actual boundary.

The sidecar's frequency column is compared at its exact recorded C1 ordinal,
including metadata/sample bytes. Headless transport projections differ, so this
authored gate does not claim equal displayed-column choice or new full-grid
parity. Existing pipeline/point tests retain full-grid proof. Optional opposite
Null/CurrentMesh/ForeignCache facts never authorize dereferencing foreign aliases.
C1's setup-only watch reset has no native imitation: real Delay clears warm-point
redo; native retains persisted no-undo scalar dirty state explicitly.

## Responsibility review

Measured cpp/header sizes after the current correction (before final commit):

| Owner | Baseline | Current | Responsibility/deletion |
| --- | --- | --- | --- |
| SpectrumPointSelection | 904/121 | 1033/127 | Admission/routing/publication; local box mechanics removed |
| SpectrumEditGestures | 128/64 | 225/100 | Stable point/Curve/group/inverse/effects composition |
| PreparedMeshSelection | 194/98 | 253/125 | One shared storage/frame/hit capture assembly |
| TimePointSelection | 245 cpp | 235 cpp | Old handle/write/hit assembly deleted |
| SelectionGesture | 362/155 | 373/158 | Neutral box/capture/transform sequencing |
| SurfaceSelectionFrames | 190/87 | 184/87 | Duplicate cached-box guard deleted |
| MeshSelectionRelease | absent | 17/19 | Shared checked release phase |

The parent remains above the 800-line review threshold: its collaborators own
numeric transforms, inverse/history, effect policy, box lifecycle, storage and
render preparation. Its remaining growth is explicit spectral input/source
orchestration; do not add another algorithm/cache owner or source-family branch.
The production diff spans 15 tracked C++ files, 495 insertions/113 deletions,
plus the new 36-line shared release pair and six QML composition lines. The
refactor/style pass removed duplicate assembly, cached-box policy and the wrong
replay refresh. No scalar math was added to hot loops. Targeted clang-tidy reports
only the pre-existing locateLinked by-value parameter suggestion. The Cycle V2
audit reports 22 existing size triggers in 560 files; this slice changes no V2
production. Whitespace and measured-size review pass. Review the parent composition
before adding the next Pencil route rather than appending another gesture owner.

## Current verification checkpoint

The source receipt seals 46 pre-implementation production files at
build/qt-spectrum-group-integrated/c1-source-before/receipt.json. The matched
shipping-viewport original gate passes 11 cases: 380,866 first / 382,864 repeat
assertions, retaining all nine previous Spectrum cases. Its 222 phases produce
666 byte-identical files totaling 15,457,199 bytes. Fresh c1-shared replays after
the release extraction preserve all 666 files exactly. Source/executable and
capsule provenance remain in build/qt-spectrum-group-integrated/manifest.json.

Intended native RED is recorded: two cases / 287,767 assertions, nine token-zero
failures after exact before-state checks. Final native integration passes all
21 cases / 16,989,761 assertions with no skips after deleting the extra replay
bounds refresh. Literal cached-box comparisons remain strict. The final build
also exits successfully. The preceding 20/21 run is retained as the failing
diagnosis, not described as a pass.

Actual Main passes 10 phases each at DPR1/2 without skips, covering seven group
routes and navigation plus setup/cleanup. Normal Magnitude and minimum Phase held
states, selected pixels, grip/box and navigation screenshots were visually reviewed.
The actual Cello application captures at 1920×1016, starts audio and exits cleanly.
The broad related run passes 67/75 cases with eight missing-oracle environment
skips; corrected focused Envelope/Guide verification passes 36 / 430,765 and
membership passes 6 / 142,907, both without skips. All 11 no-legacy boundary checks
pass. Existing actual-Main 3D group regressions pass 22 Qt phases without skips.
Shared Spectrum/surface/selection/Guide rendering passes 12 / 61,443 without
skips. Its initial two component-load failures were the standalone rendering
fixture's missing SelectionOverlayItem registration; the existing fixture now
registers the real component. No product workaround was required.

Evidence package: build/qt-spectrum-group-integrated/manifest.json. Primary logs:
build/spectrum-group-native-complete.log, build/spectrum-group-final-build.log,
build/spectrum-group-original-c1-shared.log,
build/spectrum-group-view-dpr1-complete.log,
build/spectrum-group-view-dpr2-complete.log,
build/spectrum-group-envelope-guide-regression.log,
build/spectrum-group-membership-regression.log,
build/spectrum-group-rendering-complete.log,
build/spectrum-group-surface-view-regression.log,
build/spectrum-group-clang-tidy.log and build/spectrum-group-no-legacy.log.
Retained diagnostics document rejected fixture setup, viewport/column observation,
immutable inspector packets, wrong replay bounds refresh and initial renderer
registration. None is reported as a passing run. The existing temporary Qt pipeline
cache warning remains recorded in ui-bugs.md; it did not prevent final rendering.
