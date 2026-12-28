# Cycle v1 Time authored cube creation

Status: implemented and verified. Native Time accepts original opposite-button
creation, continued movement and separate membership/coordinate history. Rejected
creation retains existing-point dragging; empty-layer recovery preserves the
original two-cube sampling threshold. Full frontend parity remains incomplete.
Evidence: `build/qt-time-create-integrated/manifest.json`.

The independent original passes 3 / 301 and strict repeat 3 / 415 with all 38
capsules identical. Initial 2-case sources/binary remain in original-baseline.json;
extended-original-provenance.json records the supplemental fixture's independent
link against untouched original archives. All initial 29 payloads are unchanged.

## Complete visible scope

Restore Selector opposite-button creation on Time2D: with SelectWithRight off,
right-down creates the original hidden cube, two held movements continue existing
Time point dragging, release commits the transform, and two undo/redo steps replay
the membership and coordinate actions. Preserve normal collision rejection.
Time deletion, connected selection, Pencil and 3D topology remain later slices.

## Authority and source facts

`Interactor2D::doCreateVertex` clears selection, reads original Yellow, calls
`Interactor::addNewCube`, selects the current corner and updates moving frames.
The common add path owns these mature operations:

- `getCube` reads the original offset/depth morph and delegates existing
  `MeshCubeConstruction::constrainInsertionBox` with MinLineLength.
- Empty intercepts use existing `initialisePoint`; one intercept copies/shifts
  the first mesh cube when its adjusted interaction morph overlaps, otherwise it
  uses the same initializer. Multiple intercepts retain the original ordered
  neighbor/wrap/weighted-eight-corner recipe and its final phase correction.
- The 2D span branch writes Time/Red/Blue endpoints from the insertion box.
  `finishPoint` adds owners and sets Curve. Cube defaults include its original
  six guide assignments/gains; do not substitute a Guide point constructor.
- `validateLinePhases` delegates `MeshVertexMovement::normalizeLinePhases` on
  existing mesh cubes before inserting the new cube. `adjustAddedLine` is a live
  Envelope override; the outer C1 3D/Envelope virtual boundaries must remain.
- `commitCubeAdditionIfValid` orders the new cube using **raw owner morph**,
  initializes the existing collider for that cube and validates it. The corner
  lookup uses existing `MeshSelectionGeometry::closestCorner` with the adjusted
  interaction morph and original viewport.

Raw owner morph, adjusted interaction morph and constrained insertion box are
distinct facts. The prepared intercept view belongs to the existing authored Time
role. Do not pull/snap morph, reseed, copy a mesh, or prepare Guides to obtain them.

Original membership is already applied when NamedUndoableAction first performs.
One transaction contains UpdateVertexVectorAction plus UpdateCubeVectorAction;
the later transform is another transaction. Their asynchronous prechecks prepare
raw data, validate owners and publish original graphics. The press's trailing
locate may still see the previous prepared intercepts until those actions drain.
Characterize both sync and action phases rather than assume an immediate new hit.
Drain the two original membership AsyncUpdaters in their actual posting order:
Vertex then Cube on initial perform/redo, Cube then Vertex on undo (UndoManager
replays the transaction's actions backwards).

## Shared extraction and inverse ownership

Extend existing MeshCubeConstruction with the remaining original one-/multiple-
intercept and 2D span recipe; C1 delegates and deletes those old numerical bodies.
Preserve its 3D/Envelope hooks instead of adding a source-family switch.

Add a narrow single-cube insertion delta shared by C1/native storage, owning only
the new cube and its eight points while absent. Reuse the existing allocation,
initialization and owner primitives. Preserve appended vertex order, sorted cube
index, exact pointer identities and all actual pre-existing Phase writes through
the existing VertexValueBatch returned by normalizeLinePhases. This is not a
general topology engine or a reuse of PointListMutation, which rejects cubes.
No existing V2 factory provides reversible insertion; PreparedTrimeshTopology
owns complete meshes and is not this boundary.

The C1 normal-addition path replaces only its two pointer-vector actions with two
small cube-specific preparation adapters sharing this packet. The cube adapter
owns structural undo/redo; both retain the original asynchronous preparation
roles and posting order. This keeps the nine detached objects owned after undo
without retaining full pointer-vector snapshots. Other vector-action callers and
the suspended-undo Pencil boundary remain unchanged. C1 still supplies its original
3D opposite-view branch choice, helper snapshot, Envelope adjustment and collision
eligibility; numerical helpers preserve the original expression order/precedence.

The native Time membership owner resolves one captured LayerTarget/expected Mesh,
applies and records the quiet delta under the original audio exclusion, then
reuses existing Time preparation/publication. Its drag continuation reuses
TimePointDrag/VertexCoordinateEdits. Slot stamps must remain unchanged: coordinate
history before creation must remain usable across create undo/redo. Explicit
structural completion refreshes the existing identity products and retires held
input before detaching points; it is not a fake whole-mesh replacement.

Two source-identified rejection defects require bounded ownership treatment:
VertCube(mesh) attaches eight allocated points immediately, but old rejection
restores the pointer vectors and only orphans/deletes the cube; its destructor
does not delete those absent points. Also phase normalization can change existing
vertices before rejection, while pointer-vector rollback does not inverse those
fields. The new delta must release detached rejected points and reverse its
normalization packet. Preserve defined accepted geometry and prove these safety
corrections at the shared storage boundary, not by copying the original leaks.

## Costs and proof

Original down scans intercepts O(i), normalizes existing cubes O(c), finds the
insertion index/moves storage O(c), runs the original collider, and copies full
pointer vectors for history. Only eight new authored points are created. Native
persistent undo retains O(8 + actual normalized fields), not whole mesh snapshots;
replay may perform O(n+c) stable storage/owner work. Existing drag movement costs
remain unchanged; no membership reconstruction occurs per movement.

`TestTimePointCreation.cpp` uses real Cello, Time layer zero, 600x260 authored
canvas, actual 64-pixel surfaces/preparation width, Selector/right-create, snap
off, all three links on, seed 713 and controlled EQ bypass. It captures press,
queued membership actions, two moves, release and two complete undo/redo actions
for realtime off/on. A second real create at the same prepared pixel exercises
ordinary duplicate-line collision rejection; no fake intercepts or validator are
introduced. The native product test also adds/selects a real empty Time layer,
then creates its first and second cubes and replays both. Shared numeric tests
cover empty/one/multiple dispatch and retained 3D reduction facts; independent
Cello capsules certify the multiple-intercept shipping path.

Versioned capsules contain stable cube/point IDs, durable order, every corner and
owner, six point values and cube guide fields, current/moving selection, existing
Phase changes, raw/adjusted-interaction/graphical current+target morph, the actual
constrained insertion box's current/target/depth fields, raw plus all four canonical
detail flags, seed/canonical data and history/preparation facts. Test-only protected
member access invokes original getModPosition/getCube; it does not rebuild their
recipes. A before-press capture retains the initial topology and prepared inputs.
`CYCLE_TIME_CREATE_EVIDENCE_DIR` writes them; `CYCLE_TIME_CREATE_ORIGINAL_DIR`
optionally compares a separate immutable original directory. Root owns builds,
baseline freezing and routed/visual/native proof.

## Characterized behavior

The original real Cello gap accepts the new cube (40 -> 48 vertices, 5 -> 6 cubes)
and ordinary duplicate creation rejects it. Original synchronous down may retain
current vertex 0; queued membership preparation locates new corner 40 and clears
logical selection. The first CreatingVertex movement therefore re-admits current
even when the selection button is not down. Reuse that captured creation intent
in TimePointDrag rather than preselecting merely to make right-drag work.

Both realtime modes prepare the bound raw source on accepted moves. Direct
performUpdate bypasses Updateable prehooks, so the old listener counters alone do
not count that work. Realtime-off retains canonical products until completion;
realtime-on uses the original reduced-detail canonical movement boundary. Membership and
transform remain separate undo steps. Existing normalization is zero in this
preset; dedicated shared-storage tests must cover a real normalization packet and
its inverse on rejection. Strict reference repeats use declaration order because
the original diagnostic copy counters are process-cumulative.

A rejected duplicate press also retains CreatingVertex. Two held right movements
then move the existing point without adding membership, and release creates only
one coordinate action. Undo/redo restores the same existing storage. Native must
accept that continuation without adding a dirty/history row for the rejection.
Its test retains the legitimate prior membership history rather than adding a
history-clear test API merely to imitate EditWatcher.reset in the old fixture.

## Native composition and review

TimePointMembership owns checked target resolution, shared recipe/storage dispatch,
collision admission and one owning history action (199/88 cpp/header before final
small guard changes). TimePointSelection owns explicit in-place identity-map
reconciliation (298 -> 315 cpp); TimePointDrag owns the captured Creating intent,
first-touch admission and separate coordinate completion (255 -> 264). Metadata
updates carry the captured LayerTarget to TimeAuthoringState so noncurrent replay
never writes the selected layer's remembered index. PresetSession remains 1186
lines with only that callback translation.

TimePointEditor grows 854 -> 949 lines. This triggers the composition review:
its policies remain source admission, binding/publication and named gesture routing;
math, topology, storage and history stay in the existing/new collaborators. New
beforeTopology/beginCreation/completeCreation and replay branches contain no
numerical recipes. Future topology operations belong in the membership owner.
Interactor shrinks 1843 -> 1635 by deleting its old construction recipes and normal
addition pointer-vector capture. Extrusion retains its pre-existing legacy overload
and suspended-undo Pencil retains its existing outer history boundary; neither is
claimed as a completed native topology workflow here.

Initial context retirement occurs before quiet audio exclusion and revalidates the
captured binding plus interactive source admission. Replay uses the installed
internal inspector-domain callback within the existing batched session operation;
Qt notifications remain deferred until the quiet mutation finishes. The replay
then revalidates its durable target before writing. No new general history hook is
introduced. Source slot stamps remain unchanged, and creation continues through
the original TimePointDrag without a synthetic GeometryChanged cancellation.

Owning cleanup also retires collider raw aliases. CollisionDetector::retireCube
invalidates its cache only when it contains the retiring cube, preserving another
layer's existing selection cache. It compares identities without dereferencing the
retired object. C1 and native use this same boundary on rejection and undo. C1
admitted replay conflicts return failure, while retired targets are consumed
without touching replacement storage; console/async completion follows success.
Its two preparation handlers share pinned completion framing, and adoption fences
foreign console/listener publication before using the added cube.

The independent capsules retain original four-stage detail flags as characterization
facts. Native has no C1 DynamicDetailUpdater instances; tests do not import those
legacy objects or assert constants as native proof. They compare the actual raw
detail flag, exact raw/canonical floats and owned preparation counts. The first
mature movement legitimately copies 111 local Vertex/owner entries in either
realtime mode, then zero on the second move. These local linked-frame/reduction
copies are distinct from forbidden whole-mesh cloning and serialization.

The existing native release owner coalesces the old release UI/action duplicate
into one completed raw/canonical publication. Tests state that count boundary
explicitly while retaining exact final data and separate membership/coordinate
history. The verified outcome below records the completed native/routed/lifecycle and
style checks.

The absent insertion packet retains internal Cube-to-Vertex owner links while
removing those objects from live Mesh membership. It still owns all nine objects;
stripping those links prematurely makes an old prepared C1 snapshot fail its
closest-corner ownership invariant before the host can quarantine the absent hit.
The host retires raw aliases before the packet can be destroyed. A real quiet
create/undo test covers this path, and the shared inverse asserts the retained
internal edges. A separate C1 admitted storage-conflict case requires failure
without consuming the inverse or queuing preparation.

A real empty Time layer accepts its first cube while retaining Empty raw status;
Mesh::hasEnoughCubesForCrossSection requires more than one cube. The second cube
produces the actual waveform. Tests preserve that authoritative boundary rather
than invent a one-point sampled curve. Entry mouse-usage hints now show the real
selection/create buttons, with tool/source admission supplied by Main.

## Verified outcome and next slice

Shared construction/ownership/collider tests pass 9 / 1459. Extracted C1 passes
4 / 434, including admitted storage-conflict reporting, without runtime assertions;
all 38 original numeric capsules remain byte-identical. Native strict creation,
rejection/continuation, empty-layer and noncurrent/older-history checks pass
4 / 1072724. Related native checks pass 65 / 1137705; separate vertex-guide checks
5 / 436, cold session 3 / 59, Time source 10 / 1006 and sealed Envelope construction
5 / 3978 pass. The related run includes the first three creation cases; totals are
not additive. Its two unmatched tag names were subsequently run in their actual
vertex-guides/document targets.

Full Time Qt passes 19 phases, Guide 17. Focused new routed creation passes both
realtime rows (4 phases including setup/cleanup), updates real magenta authoring
ink and processed output, and replays both history steps. Production-size captures
were reviewed; the actual Cello app captures at 1920x1016 and exits cleanly. Both
actual-app and cold-document no-legacy symbol boundaries pass. Final diff/style,
hot-loop and responsibility reviews pass; architecture audit exits zero with the
existing unrelated V2 size reports. Clang-tidy is unavailable.

Retired old source-test assertions that declared right creation unsupported, and
updated entry usage assertions to the now-real selection/create capabilities.
No broad unchanged widget rendering matrix was rerun; actual canvas rendering is
covered by the routed production-size flows.

Next visible slice: original A-deselect plus Time Delete/Backspace with owning
hidden-cube removal, undo/redo and delete-all recovery. A is Deselect All, not
Select All. Cmd-right connected expansion is implemented only by Interactor3D;
do not invent a Time2D connected-selection workflow. The new removal storage can
later serve Time Pencil's distinct range-removal planner.
