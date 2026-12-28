# Cycle v1 Time2D point dragging in Qt Quick

Status: implemented and verified as a bounded frontend slice; full frontend parity remains incomplete. This is
one bounded visible slice after the authored Time points/selection and depth lines.
It adds real Phase/Amp dragging of existing Time corners and free points, with the
original linked targets, collision prevention, phase wrapping and one inverse
history action. Creation, deletion, reshape, marquee/handles, Pencil and 3D input
remain later slices. Unsupported press intents still reject before selection or
writes; this does not install a partial horizontal/vertical drag substitute.

## Authority and reused collaborators

The existing implementation is authoritative:

- `Interactor::mouseDown`, `doClickSelect`, `updateSelectionFrames`, `mouseDrag`,
  `doDragVertex` and `mouseUp` own event/selection/frame/phase ordering.
- `Interactor::moveSelectedVerts`, `translateVerts`, `updateLastValid` and
  `validateLinePhases` own the remaining hidden-dimension movement algorithm.
- `PointListInteraction` already owns drag axis modifiers, snapping, candidate
  motion, clamping, coordinate translation and phase preparation effects.
- `MeshSelectionGeometry::linkedTargets`, `closestOwner`, and
  `adjacentPhaseLimits` own topology expansion, raw-morph owner selection and Alt
  neighbor limits. `Mesh2DSelection` already owns hit/selection geometry.
- `CollisionDetector` owns the existing geometry comparison and validation. Its
  `setCurrentSelection` and `validate` bodies use Mesh/cube/vertex arrays and local
  numeric storage, not repository services, UI callbacks or a rasterizer. Its
  SingletonAccessor/InteractorListener bases do not require a hidden Interactor;
  existing `TestCollisionDetector` constructs it with a null repository.
- `VertexValueBatch` is the ordered scalar inverse/rollback packet already shared
  with `VertexPropertyEditing`. The latter establishes the accepted, already-
  applied packet contract after collision validation.
- Native `VertexCoordinateEdits`/SessionHistory own checked coordinate capture,
  composition, replay and transaction retirement. Existing Guide point/group/
  Pencil edits and the Time amplitude facade continue using this same owner.
- `TimeGraphicSource` owns the original selected Time rasterizer. The canonical
  `GraphicProductsSource` remains the only preparation coordinator; point input
  cannot install another Time rasterizer, Guide preparation or graphics chain.

Do not reuse `GuidePointDrag` as the Time movement algorithm. Guide has no hidden
cube topology or collision refinement. Reuse its stable history/phase boundaries
and shared low-level math, while extracting the mature hidden path for both C1 and
native callers.

## Exact event and frame semantics

C1 builds `singleXY`, `singleHorz`, `singleAll` separately from `selectedFrame`.
The selected frame drives selected overlays and group tools; it is not an
interchangeable point-drag target set. `singleXY` expands the cached current cube/
vertex through the link settings. `singleHorz` comes from the existing virtual
`getLinesToSlideOnSingleSelect` policy; it is empty for WaveformInter2D, but remains
live for Envelope. `singleAll` preserves XY-then-horizontal order and aliases.

Extract that quiet construction into `Mesh2DSelection::prepareMovingFrames`, with
borrowed destination vectors and literal current cube/vertex, dimensions,
adjusted interaction morph, supplied sliding lines and a pure `TargetExpansion`
callable. C1 forwards its live virtual `getVerticesToMove`; native Time forwards
`MeshSelectionGeometry::linkedTargets` with literal dimensions/link facts and no
sliding lines. Keep selected-frame gathering through the existing shared method.

A full-tree search found `CycleV2::EnvelopeCurvePanel::getVerticesToMove`, which
always includes a Time-pair policy before its Red/Blue links. Bypassing that live
virtual would change existing C1-hosted Envelope behavior. The same class calls
`Interactor::addToArray` from its selected-frame override. Retain that method as a
thin delegate to shared `Mesh2DSelection::appendFrames`. This is a required stable
polymorphic boundary, not a leftover numeric copy; no V2 edits or family switches
are needed.

Mouse-down builds frames before action dispatch, then click selection rebuilds
frames from the same cached hit. Only afterwards does the trailing locate select
the current hit at the new press coordinate. On a later drag event, if that current
vertex is not selected, C1 adds it and rebuilds frames before transformation. A
cached A/press B sequence can therefore select A, retain an A frame, then add B and
replace the moving frame on the first movement. Pin this with the original trace.
Do not impose Guide's no-hover fallback seeding: its correction explicitly applies
only when `dims.numHidden()==0`.

Time Phase limits remain [0,1.9999]; Amp is [0,1]. Pointer input uses the existing
rounded local pixel/inverse viewport path. Snap origin and Cmd/Shift axis rules
remain in `PointListInteraction`. Point dragging queries Alt limits before the
write, using the existing viewport xMaximum for its adjacent-query maximum and
the full [0,1.9999] fallback; do not substitute the distinct proposed-Phase query
used by group handles. Owner lookup uses raw positioner morph; interaction/corner lookup uses the existing
adjusted morph, preserving SmoothedParameter current/target behavior.

The existing selection-only native action facts have no final-box/highlight input.
Before allowing point writes, preserve the original persistent box/hit fact needed
to reject unsupported DragCorner precedence after multiple selection. Use existing
shared selection-box/handle math and the original update/reset boundaries; do not
recompute a fresh box on every press or silently reinterpret group intent as point
drag. Full visible working handles remain a later slice; this admission fact does
not authorize adding inert grip controls.

## Quiet movement extraction

Add one `MeshVertexMovement` module under `lib/src/Inter`. Its responsibility is the
complete existing numerical movement/constraint pipeline, not events, input tokens,
selection, history, preparation or publication. The planned public boundary is:

- `Frames`: borrowed XY, horizontal and all VertexFrame vectors, preserving order
  and aliases and allowing original `lastValid` updates.
- `Context`: admitted Mesh, visible dimensions, existing CollisionDetector,
  literal hidden-dimension/3D/wrap/collision flags, raw owner-morph/reduction
  workspace, per-point phase-limit accessor and Amp limits.
- `apply(context, motion) -> Result`: performs the original quiet translation,
  validation/refinement and wrapping, returning original preparation intent and
  an ordered **already-applied** `VertexValueBatch` plus work counts.
- `normalizeLinePhases(mesh, wraps)`: shared original cube-order normalization;
  the existing C1 wrapper remains for its live non-drag callers.

C1 computes existing `PointListInteraction::Motion` from factual input/current
coordinates and delegates. Shared motion has one owner; neither native Time nor
C1 gets another clamp/snap recipe. The phase-limit accessor preserves live
Interactor2D/Envelope/Trimesh overrides without putting their domain types in the
core. Owner lookup delegates `MeshSelectionGeometry::closestOwner`.

The pipeline must retain these less obvious original choices:

1. Initial XY/horizontal translations retain alias order. The 3D opposite-pole
   0.001 proximity guard remains used by existing C1 3D callers.
2. CollisionDetection defaults on. `setCurrentSelection(mesh,singleAll)` runs
   after the initial candidate writes; CollisionDetector sees live candidates.
3. Rejected candidates use at most eight original midpoint refinement steps,
   lastValid values, original stopping threshold and pass/fail order.
4. For 2D, collision refinement constrains Phase while Amp has its original
   separate post-refinement addition. Do not silently fix that arithmetic while
   extracting it; characterize an actual pressured movement first.
5. Passed frames update lastValid before phase normalization. Normalization scans
   cubes in durable order; all phases >=1 shift by -1, any negative phase shifts
   by +1. All eight endpoints are written, including shared aliases. Do not
   normalize only the selected point or change the <=/>= predicates.
6. Original preparation intent follows the final candidate comparison, separately
   from actual/net scalar changes. A clamped/no-action movement may still prepare
   the required local product. Any bounded correction needs a concrete failing
   trace and an explicit note, not an approximation blessed by a new test.

The core emits no foreign callbacks. It records every applied scalar transition,
including intermediate refinement and normalization writes, so inverse rollback
can retain alias order. No topology mutation, Mesh copy or serialization occurs.
Packet/preflight failures must restore the quiet packet before returning; callers
cannot publish a partially applied batch. A normal collision rejection/refinement
result is not such a failure: retain its original final Phase/Amp/intent behavior,
including the independent 2D Amp rule.

## Native history, ownership and preparation

A concrete `TimePointDrag` child owns press origins, actual single moving frames,
checked point identities, phase flags and quiet gesture lifetime. TimePointEditor
retains the established cached hit/selection/owning publication and routes input.
It must remain below an all-gesture switchboard: current parent is about 377 cpp
lines; a roughly 180–230 line child plus narrow routing is the expected scale.

Collision validation requires live candidate coordinates. Reuse the established
`VertexPropertyEditing::Result` applied-packet boundary rather than invent a
second collision evaluator. Extend the existing `VertexCoordinateEdits` with one
narrow applied-batch adoption path, sharing its capture, resolve, compose and
history mechanics. Preflight the captured durable layer, expected Mesh and every
known moving identity before the core writes. After the quiet core returns, resolve
its affected identities and adopt their ordered inverse changes **before** raw
preparation, dirty notification or any foreign callback. Normalization can touch
additional cube endpoints; use the index map already built during required Time
geometry preparation to capture those identities in O(1) per point, not repeated
whole-mesh searches.

The original C1 transform snapshot owner can remain initially: it already copies
all vertices at first movement/commit. Native must not port those snapshots. Its
history stores only changed scalar inverses, including normalized endpoints, and
no MeshLibrary slot stamp is changed by a coordinate edit. A layer/expected-Mesh/
vertex identity mismatch retires the captured gesture without retargeting or
writing a successor. One invalid member consumes the old action as a whole under
the existing retired-target policy, preserving unrelated history.

MeshLibrary will own the existing repeated durable-slot/index/expected-vertex
lookup through `resolveVertexTarget`. GuidePointSelection and TimeAuthoringState
will delegate their replaced lookup bodies, and Time point dragging supplies its
captured target/index facts. Each caller retains its own history admission and
lookup counters. The query owns no gesture, callback, selection or preparation;
this prevents a third copy of the same storage-identity policy.

Native mutation uses the existing serialized audio/model exclusion. Required raw
preparation follows audio -> calculation -> Guide access, with no toolkit callbacks
inside those scopes. Retire a held edit before destructive source replacement,
load, removal, or preview; admission and old ownership remain valid through the
retirement boundary. Same-binding publication from the drag must retain the child
lease and frame origins; existing selection-only awaitPrepared currently clears
its press state and needs a narrow distinction for the accepted active gesture.

Local authored refresh must use the original performUpdate-only operation on the
already-bound Time role, retaining morph/seed. `prepareCrossSection` pulls/snaps
morph and is not an interchangeable movement refresh. Expose at most a narrow
TimeGraphicSource bound-refresh/read boundary and consume the existing typed
prepared-source fact, avoiding a second local rasterization when canonical work
settles. Use the existing canonical Time scope and shared phase-effects requests
for eligible realtime/release/history work. Undo on a noncurrent durable Time layer
must update its stored coordinates and required canonical products without binding
the selected authored role to the old layer.

The concrete source boundary is `prepareBoundEdit(const Mesh* expected)`. Its host
has already admitted the captured durable target; the source checks current
effective identity and its existing RenderState binding in O(1), then performs
only the original update under audio/calculation/Guide access. It neither binds,
pulls morph, reseeds nor scans Guide references. A Time `bindingPrepared` event
lets Waveform2DModel copy that prepared role after canonical settlement. Pending
selection/morph/content intents still take precedence and prepare their own later
state; the prepared-read request cannot overwrite them.

The live raw GraphicRasterizer registers its DynamicDetailUpdateable listener and
its detail state must be preserved through the existing source boundary. In
contrast, VisualDspUpdater::GraphicProcessor does not register its inherited
DynamicDetailUpdateable listener. Its four stage flags therefore stay false despite
Reduce/Restore graph callbacks. Preserve that actual C1 behavior through the
existing canonical Preparation flags; do not silently enable an intended-but-dead
stage-detail feature in native code. This is an independent recorded backend/UI
issue. The graph itself reaches Time/FFT, plus Env at PostEnvelopes and FX at
PostFX, rather than all four stages unconditionally.

Exact local/raw/canonical detail counts, async coalescing and Escape/capture-loss
finish behavior remain baseline proof, not assumed equivalence to Guide. Do not
choose an inverse/commit policy by copying Qt capture behavior into domain code.

The original KeyboardInputHandler CommandEscape delegates to `deselectAll(true)`;
it clears selection and its box without ending/inverting the held point gesture.
Time input therefore retains that gesture and its accumulated inverse deltas on
Escape. A later movement can re-add current and rebuild moving frames through the
original Add path. Capture loss finishes accepted values at the toolkit release
boundary. Guide's distinct point Escape cancellation is not imported into Time.

## Phase costs and proof

Let n be current Time mesh vertices, c its cubes, k the actual linked moving-frame
entries including aliases, s the selected owner cubes, o corner-owner degree, and
r the required local authored/depth render product.

- Press: original selected-frame/owner/link work is O(k*o*8) per frame build, with
  the already-characterized locator cost. No local rasterization or canonical
  preparation is implied by selection alone. Native captures checked targets in
  O(k) from the existing geometry index map.
- First movement: C1 additionally captures n Vertex values for its old undo
  snapshot. Native captures O(k+q) scalar state, where q is additional normalized
  endpoints, through an invertible packet instead.
- Movement without collision checking retains O(k) translation plus original
  O(c*8) phase-normalization scan and required r preparation. Do not advertise the
  complete hidden path as O(k) while dropping that scan.
- With collision checking, the existing detector builds comparison coordinate
  arrays over current-mesh cubes, then validates selected owner cubes against
  comparison cubes over its fixed 11×11 slices. Refinement repeats validation at
  most eight times. This required current-mesh work is original behavior; it must
  not spread to other layers/meshes/guides/history. Numeric collision-buffer copies
  and any existing owner/intercept reduction scratch copies are counted separately
  from forbidden whole-Mesh/whole-vertex-vector snapshots and serialization.
- Commit: original C1 builds/compares/copies n after-values for its action. Native
  composes one O(k+q) inverse action and requests only original phase products.
- Hover/navigation still do no movement, collision, history, raw/canonical or
  Guide preparation. Navigation reprojects the existing owning products.

Baseline first: extend the actual Time C1 fixture with cached A/press B, no-hover,
linked Time/Red/Blue corners, two movements/release, Undo/Redo/noncurrent replay,
Snap/axis/Alt, collision pressure, and >1 phase wrap. Capture all changed vertex
values, actual moving/selected frame order, raw seed/morph, raw/canonical detail
callbacks and diagnostic copies. Do not replace this with a synthetic locator or
use the extracted core as its only oracle.

After extraction, compare exact final coordinates and required products to the
frozen baseline and actual C1 host. Use one high-signal native sequence in both
realtime modes, then collision/wrap and retirement sections. Scale unrelated
Guide layers and history while keeping the edited current mesh fixed; assert
unchanged candidate/validation/frame/preparation counts, zero aggregate snapshots
and serialization. Preserve and identify any mature bounded reduction scratch
copies rather than asserting a false zero Vertex-copy counter. Routed Qt tests must drag a real saved corner, observe curve/colored
depth/selection feedback, release, undo/redo and retire held input safely.

## Scope, deletion and composition plan

1. Record original baseline before modifying Interactor or collision numerics.
2. Extract shared moving frames and MeshVertexMovement; delegate/delete the mature
   Interactor move/refinement/translation bodies and phase normalization body.
   Keep thin live C1 virtual-provider/phase-limit/normalization wrappers.
3. Add the narrow checked applied-packet history path and concrete native child;
   wire existing Time input movement/capture, bound-source preparation and typed
   canonical publication. No second interaction or preparation framework.
4. Refactor/style review, semantic/operation-count/UI proof, coherent commit.

The final shared core is 232 cpp / 53 header lines, dominated by moved mature
numerics. Interactor shrinks by 192 lines while retaining its live facades.
Public `moveSelectedVerts` remains for its actual CycleTour caller. Envelope's
sliding-line and phase-limit overrides and Trimesh's phase-limit override remain
live adapter facts; do not change unrelated Envelope/3D/native feature scope.

Shared/C1 ownership for the extraction is new
`lib/src/Inter/MeshVertexMovement.{h,cpp}`, existing
`lib/src/Inter/Mesh2DSelection.{h,cpp}`, `Interactor.{h,cpp}`, and focused shared
movement tests. Native source/session/history/input files are separate owners.
The pre-extraction gate was satisfied after the depth commit and original Time
movement baseline were confirmed; the frozen sources remain independent evidence.

## Original baseline and observed preparation facts

The independent actual C1 trace passes 3 cases/2153 assertions without runtime
assertions before movement delegation. Frozen executable, source hashes and exact
version-2 payloads are indexed by
`build/qt-time-point-drag-integrated/original-baseline.json`. The fixture installs
shipping group bindings and uses the actual 58-pixel drawable width for both
initial canonical preparation and later original graph updates. An earlier
hardcoded-width fixture was invalid and is not the certified baseline.

The numeric Cello capsule explicitly bypasses EQ in both hosts. Context diagnostics
showed that the original harness already had EQ bypassed while native restoration
loaded the saved enabled EQ. Time, Envelope and Spectrum arrays matched exactly;
only FX differed with that input. The controlled capsule retains strict full-cell
comparison against its unchanged frozen values. Routed Qt tests load the full
saved preset with EQ enabled. This capsule does not establish full-preset EQ parity.

The trace proves cached A/press B retargeting, separate linked axes, the original
collision-refinement/2D Amp post-addition and a full-cube phase wrap. Raw sample
updates are measured independently of Updateable pre-hook counts: local
`performUpdate` bypasses those observers. Exact owning Time columns and actual
raw/Time/Envelope/FFT/FX detail flags are recorded at each phase.

All four C1 VisualDspUpdater processor flags stay false: those processors do not
register their inherited DynamicDetailUpdateable listener. The raw rasterizer
does register its listener. Preserve the existing native `Preparation { width }`
stage facts; adding intended stage reductions would change current behavior.
The C1 issue is recorded in ui-bugs.md and is not repaired in this frontend slice.

For ordinary flows, release-UI and history-action Time matrices are bit-identical.
Red/Blue collision cases have real Amp writes with candidateChanged false; local
raw and canonical products remain stale until the recorded action requests the
first update. Native completion must include the existing History effects when
an actual inverse action is recorded, even when releaseIntent is false. One
coalesced completion refresh preserves the recorded final product; literal old
pre-hook event counts are not claimed as numeric preparation counts.


## Shared extraction and responsibility review

The shared code is now saved. MeshVertexMovement owns the original translation,
refinement, lastValid and phase-normalization bodies and returns an already-applied
ordered packet. Public normalization and drag preparation share one internal
normalization body and write directly into the same packet. There is no temporary
normalization packet copy. Mesh2DSelection owns array-to-frame append and complete
single-frame construction. C1 retains only factual Motion/context capture and its
live virtual expansion/phase-limit wrappers, plus the existing snapshot undo host.
No CollisionDetector algorithm, C1 update graph, V2 source or native stage-detail
policy was changed by this extraction.

| Shared/C1 production file | Before | After | Responsibility |
| --- | ---: | ---: | --- |
| Interactor.cpp | 2080 | 1888 | Existing input/preparation orchestration; movement math delegated |
| Interactor.h | 280 | 278 | Existing live facade; translation/lastValid internals removed |
| Mesh2DSelection.cpp / .h | 129 / 63 | 156 / 80 | Quiet selection and ordered moving-frame construction |
| MeshVertexMovement.cpp / .h | — | 232 / 53 | One original movement/constraint recipe and applied scalar packet |

Interactor remains an existing oversized orchestration owner, but this slice
removes approximately 190 lines and complete numeric responsibilities rather than
adding another mode switch. Its collaborators are shared point/selection math,
CollisionDetector, the original phase-limit/expansion policies, existing C1 history
and Time preparation. New native gesture/history/source routing belongs to the
separately owned concrete child and existing transaction/coordinator boundaries.

Refactor/style checks passed for the shared scope: no copied numerical policy,
source-family switch, Mesh snapshot, serialization or scalar standard-math hot
loop was introduced. The original topology-dependent proximity guard remains
scalar. `git diff --check` is clean; the architecture audit reports its existing
22 unrelated V2 size triggers. Three focused new shared cases cover ordered
aliases/two updates/inverse replay, real collision pressure and the 2D Amp rule,
and normalization after lastValid in one reversible packet. Integrated results
are reported below.


## Native responsibility, refactor and style review

TimePointEditor grows 377→637 cpp lines. The growth is reviewed: it owns cached
hit/selection paint, persistent box admission, target/token routing and source-phase
orchestration. Its stable collaborators own the actual policies: Mesh2DSelection
and MeshSelectionGeometry provide queries, TimePointDrag owns the quiet captured
movement, MeshVertexMovement owns numeric constraints, PointListInteraction owns
phase effects, TimeGraphicSource owns raw updates, and SessionHistory owns inverse
transactions. No copied movement math or whole-Mesh undo snapshot enters the parent.
Unsupported group handles still reject through the original cached-box facts.

TimePointDrag is 254/102 cpp/header lines; VertexCoordinateEdits grows 281→398 cpp
and is 104 header lines. Adoption composes only affected scalar transitions and
shares existing capture, compose and inverse preflight. A caller owns rollback
until successful adoption; no write is replayed during adoption. Per-gesture
collision storage retires every borrowed topology pointer with its lease.

The model/input adapters are 238/70 and 235/57. They transport literal context and
an accepted token before foreign callbacks, consume it before completion, and
handle focus/destruction without retargeting a successor. Escape retains the
original Time behavior: clear selection, continue the held gesture and keep one
inverse action. The routed test reads durable coordinates after inspector clearing.

PresetSession grows 1137→1167 cpp lines; it adds only typed publication, save/input
completion and a quiet audio gate around history replay. It still delegates domain
policy. Chooser open finishes held Time input while the old target is valid, then
rechecks lifetime/admission before opening. Pending source admission finishes a
quiet edit without numeric work; explicitly unavailable sources retire input
without bypassing their rejection. Source locks and preparation precede callbacks.

Waveform2DModel is 297 cpp lines. A prepared-role read advances its publication
revision without another rasterization; stronger queued intents retain precedence.
TimeGraphicSource grows 220→237, with one bound-role update preserving morph/seed.
MeshLibrary grows 1105→1118, centralizing the storage-identity lookup formerly
repeated in Guide/Time callers. The oversized existing Session/library owners were
reviewed for responsibilities: no new source-family switches, model algorithms or
unrelated orchestration were moved into them. This slice removes duplicated policy
and leaves future decomposition at their existing domain boundaries.

The post-behavior refactor/style pass reread production changes, retained live V2
virtuals, removed temporary context diagnostics, and checked hot paths. No Mesh
clone, serialization or new scalar standard-math sample/bin/pixel loop is added.
The original sparse topology proximity arithmetic remains scalar. Whitespace and
architecture checks pass; the audit reports 22 existing unrelated V2 triggers.
clang-tidy is unavailable on this host.

## Integrated verification and remaining scope

Ubuntu standalone-debug, GCC11, Qt6.5.3, six explicit build jobs:

- Original pre-extraction: 3 cases/2153 assertions, no runtime guards. Current C1
  matches all frozen v2 words in 3/2345, including frames, morph/seed, raw curves,
  detail facts and all selected Time columns.
- New native gesture/lifecycle/complexity cases: 3/2022756, with exact frozen
  comparison enabled. Named Cello capsules cover cached retargeting, RT0/1,
  separate links, actual collision refinement/double-Amp behavior, full-cube wrap,
  snapping and no-hover. Real multi-layer Downfall covers noncurrent/retired undo,
  actual Delay history, chooser preview/load retirement and quiet navigation.
- Existing native Time/Guide/depth/producer regressions: 50/70307. All native
  domain history/session tests: 14/31061, including applied-packet adoption.
- Shared movement/selection: 6/420. C1 selection/Guide/layer: 36/39707.
  Related renderer regressions: 12/7827. Both rebuilt native no-legacy checks pass.
- Routed Qt: Time10 phases and Guide15, including setup/cleanup. Saved EQ stays
  enabled in the actual RT0/1 Time workflows. Two live moves, release, exact
  undo/redo, rendered curve/depth/selected-point changes and Escape continuation
  pass through real input.

The actual app captures/exits cleanly at 1920×1016. Production-size edited Time
crops and the actual Cello workspace were visually reviewed. Evidence/log index:
`build/qt-time-point-drag-integrated/manifest.json`. No whole-panel pixel-identity,
all-preset, exhaustive 3D or all smoothing-ramp claim follows from these named
capsules. C1's ineffective canonical detail listeners remain recorded/open; normal
full-preset EQ reference parity is outside the controlled numeric capsule.

The bounded point-drag slice is complete. Creation/deletion, Curve reshaping,
marquee/group handles, Pencil, remaining vertex/loop/3D workflows and native audio
remain frontend work. Continue with original Time Curve reshaping, reusing shared
curve math and a no-undo gesture rather than copying Guide behavior.
