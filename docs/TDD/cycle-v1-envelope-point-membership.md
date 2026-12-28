# Cycle v1 Envelope point creation and deletion

Status: implemented and verified. Real Qt creation, continued dragging,
Delete/Backspace, Empty recovery and captured inverse history are complete for
this bounded slice. Full frontend parity remains incomplete. Evidence:
build/qt-envelope-membership-integrated/manifest.json.

## Product scope

Restore Selector opposite-button point/cube creation, two-update continued
point dragging, and selected Delete/Backspace for Volume, Pitch and Scratch.
Preserve shared input classification including alternate selection button,
Shift/Cmd, retained handles and right-click dismissal. Support normal empty
recovery through the original construction recipe. Keep WavePitch, Pencil,
splitting/extrusion, chooser and 3D editing outside this slice.

## Authority and boundary translation

C1 Interactor::mouseDown and Interactor2D::doCreateVertex own the original
input ordering: press frames before classification, clear logical selection,
construct, select actual current vertex, frames, focus/refresh and trailing hit.
Interactor::addNewCube delegates MeshCubeConstruction::point, phase normalization,
virtual adjustAddedLine, raw-owner-morph insertion ordering, owning
MeshCubeInsertion and collision/adoption. EnvelopeInter2D::adjustAddedLine already
calls EnvelopeMesh::spanFullTime. Reuse that primitive unchanged after construction
and normalization and before insertion ordering/collision; no copied corner loop.
The existing MeshPointDrag Created/RejectedCreation origins own continuation.

Interactor::eraseSelected and CubeMembershipActions reuse
MeshCubeRemovalPlan::selected and MeshCubeRemoval. They finish coordinate history
before structural deletion and retire aliases before detachment. Native code
must use the same planner/storage and retain only affected topology, with no
Mesh/document snapshot. Preserve one coordinate action followed by a separate
membership action and prior unrelated history. Deletion uses all selected owners,
not a link-filtered or Pencil range planner.

TimePointMembership already owns native structural actions, replay, collision
and Time Pencil replacement around these shared cores. Neutralize it as
MeshPointMembership with captured LayerTarget group, stable dimensions and a
quiet constructed-cube adjustment. Remove fixed Time assumptions at resolution,
selection and closest-corner sites; existing Time and Pencil callers supply their
facts. No Envelope types or source-family switch belongs in this owner. Its stable
session lifetime must preserve stored action references and existing history
ownership; do not create it per press or group switch.

EnvelopeInter2D::validateMesh owns ordered topology marker completion:
base mesh validation, prune missing Loop/Sustain cube pointers, calcIntercepts,
evaluate effective markers, prune Loop memberships later than the actual prepared
Sustain index minus loopMinSizeIcpts, and reevaluate/repaint if changed. Extract
only the two quiet pruning decisions to EnvelopeMarkerEditing for both callers,
deleting the original loops. Keep calculation, evaluation, source checks and
publication with the original host and EnvelopeEditSource. Scalar implicit sync
and physical marker-up inspection are separate contracts.

## Original evidence gate and marker history decision

Archive original input, construction, storage, marker and preparation authorities
before changing production. Extend the existing original fixture under a dedicated
membership namespace; leave older sealed capsule bytes unchanged. Register new
and detached object identities persistently across replay. Capture all six fields,
topology order/owners, raw/prepared/owning presentation, current/selected aliases,
full Time poles, Loop/Sustain sets/effective indices and actual queued preparation
roles. Run and repeat the original normal sequences before native acceptance.

First characterize actual Loop/Sustain delete/undo. Structural packets currently
contain no marker inverse, and original validation appears to prune membership
permanently. This is a hypothesis until executed. If confirmed, preserve and
explicitly document that original limitation for parity; do not turn it into an
unrequested general undo rewrite. Any necessary memory-safety correction must be
bounded, shared and independently evidenced. Do not temporarily switch displayed
Envelope group/layer to prepare hidden replay or overwrite independent no-undo
marker changes. Creation undo also detaches a cube that may have acquired a
no-undo Loop/Sustain assignment. Even a creation-only slice must quietly prune
all detached marker pointers on the captured mesh, including hidden-target replay,
before absent packet storage can be destroyed. Reuse a narrow quiet post-storage
hook owned by the Envelope source; generic membership owns no marker types or DSP.
The hidden-target safety boundary is an explicit qualification to original C1's
current-only asynchronous validation, not a reason to change displayed source.
If this exposes a genuine unresolved ownership ambiguity, finish and commit the
independent creation workflow before the deletion follow-up.

## Ownership and event lifecycle

The facade composes State, then a stable EnvelopeTopology(state), then
Input(state, topology). Topology owns only the neutral membership service,
pre/post-storage alias hooks and named source-reconciliation commands. It borrows
State's Turn and owns no receipt, sequence, continuation flag or source cache.
Input retains physical press/focus/trailing-locate and PointDrag begin/setCurrent;
Topology returns literal insertion/rejection facts plus actual vertex/cube.
Source-only marker execution can move to State while token validation remains
in Input, avoiding further growth of its ordered physical state machine.

EnvelopeInput remains the sole physical receipt/mode/sequence owner. Retained
selection, box, source, shared coordinates and continuation Turn stay in
EnvelopeSelectionState. EditSource owns source admission, stable collision,
prepared context leases, marker completion and preparation. The neutral membership
owner owns structural inverses. New topology routing must delegate cohesive work;
do not paste TimePointEditor's bodies into the 775-line Input class or add a
second receipt, preparation coordinator or transaction owner.

Before mutation, quiet-finish accepted input and scalar leases, recheck the
captured source, history operation and Turn after callbacks, then retire prepared
selection/scalar aliases. Creation rejection re-locates the original source and
continues through existing rejected-creation drag behavior; it must not fabricate
successful topology. Accepted creation reindexes once and begins the existing
point gesture with its real new vertex/cube. Movement never recreates topology.
After creation, focus, refresh and trailing locate retain original ordering.

Delete captures its source before quiet finish, discards stale physical receipts,
retire aliases before detach, reconciles identities once and performs ordered
Envelope validation/preparation. A stale physical up cannot touch removed storage.
Replay uses captured durable target and Scratch channel dependency facts without
changing the displayed source, inspector or box on a noncurrent target. In-place
membership changes do not increment layer slot generation.

Keep publication owning. Original asynchronous Vertex and Cube preparation phases
are captured separately; compare settled numeric/visible semantics and report
native action/publication boundaries honestly. Original keyboard's permanent
editedWithoutUndo latch remains the documented action-owned native qualification.

## Complexity contract

Let I be prepared intercepts, C live cubes, V live points, S selected points,
A selected owner edges and R/D removed cubes/points. Creation down retains shared
O(I) interpolation, fixed eight-point construction, O(C) insertion order and
original collision. Envelope normalization visits zero existing cubes because
Phase does not wrap. A topology boundary may reindex O(V+C) and prepare its
required local render product once. Its inverse retains new objects and actual
normalization transitions only.

Each continued move retains existing Envelope point/marker complexity, with no
new topology construction, whole Mesh copy, serialization, unrelated resource or
Guide preparation. Deletion uses shared stable compaction/planner cost
O(V+C+A+affected owner/corner work), owning R+D and removed owner links. Existing
marker validation scans live cubes/markers/intercepts and is counted honestly.
Replay performs touched topology plus required identity/local-source work.

Compare deterministic phase counters with zero versus four unrelated real Guide
layers: construction, normalization visits, removal scans/owner visits, collision,
packet replay, identity rebuild and local/canonical preparation. Assert zero deep
Mesh copies, serialization and unrelated Guide preparation.
The shared accepted extrapolation intentionally copies eight source vertices and
sixteen owner entries before clearing those owners (sealed original down facts).
The rejected interior interpolation copies twenty-four temporary vertices and
zero owner entries. Pin both bounded original construction costs; subsequent
movement, replay and deletion add no vertex/owner copies. Do not rewrite mature
construction just to assert a false zero.

## Verification and deletion targets

Use a few complete original/native sequences: Cello accepted creation with two
moves/up, RT0/default-right and RT1/alternate-left; demonstrated collision-rejected
creation and continuation; ordinary, Loop and Sustain selected deletion; delete
all then first/second creation. Preserve prior Delay history and separate
coordinate/membership undo/redo. Cover held movement interrupted by Delete,
stale up, quiet focus/tool finish, source/group/load retirement, captured Scratch
replay and unsupported WavePitch rejection. Keep unsafe incidental legacy probes
separate from normal source evidence and record findings rather than expanding scope.

Delete fixed GroupTime/dimensions decisions from the neutral membership owner,
original duplicate Envelope validation loops, unconditional native Create rejection
and missing key route. Keep mature virtual hooks, shared construction/storage,
spanFullTime and future split marker transfer. Render original authored output and
actual markers through existing owning Qt products; no preview approximation.

After behavior works, inspect production diff, responsibility boundaries and sizes,
run style/whitespace/hot-loop checks, relevant shared/model/Qt/render regressions
and actual production-size app capture. Commit the coherent verified slice and
continue the inventory. Original source archives/capsules and compact receipts
are evidence; do not retain redundant large executable copies.

Baseline sizes: TimePointMembership 386 cpp; EnvelopeInput 775;
EnvelopeSelectionState 369; EnvelopeEditSource 537; MeshCubeConstruction 214;
MeshCubeRemoval 316. Record after sizes, removed responsibility sites and exact
semantic/operation proof here before declaring implementation complete.

## Current implementation checkpoint

Original characterization is sealed: 2 cases / 2,350 assertions, repeat 2 /
2,515, all 150 phases / 450 files byte-exact. After sharing the two marker-pruning
decisions, original 2 / 2,515 and all 450 files remain exact. Weak initial recipes
and their observed failures remain separately retained and excluded from acceptance.
Evidence: build/qt-envelope-membership-integrated/manifest.json.

Accepted Cello creation uses Phase1.2/Amp.35 beyond the existing authored corners;
fresh .47/.65 supplies actual collision rejection and two vertical continuation
updates. A single Cello marquee does not cover its hidden Red slab; the bounded
Empty recovery uses actual SimpleBass instead. It stays empty after normal delete
preparation, then produces one cube / eight vertices / one intercept without a
sampled curve, and two cubes / sixteen vertices / two intercepts with a sampled
curve. No interactive default seeding occurs.

Actual original deletion confirms the bounded limitation: deleting Loop loses
that Loop assignment on undo; deleting Sustain loses that Sustain assignment.
Topology identities and all scalar values restore. This behavior is documented
in ui-bugs and retained. Native early missing-pointer retirement, including hidden
replay, is an explicit safety/queue boundary; it does not invent a marker inverse.

Native implementation now composes stable EnvelopeTopology between State and
Input and neutralizes TimePointMembership as MeshPointMembership. Original
construction, storage, collision, markers and point motion remain shared. Input
uses the existing Point receipt for creation continuation; Delete/Backspace quietly
finish held motion before a distinct structural inverse. Source-only marker
execution moved out of Input, which remains 785 lines. Creation focus sees the
actual selected new point, then native completion coalesces original queued
CubePreparation's selection clear before trailing locate. Inverse membership
completion retains C1's cleared current hit; forward completion relocates. The
neutral replay mailbox carries actual write direction rather than inferring it
from insertion/removal family. No C1 queue bookkeeping is synthesized.

## Refactor, style and verification

Stable composition is facade 142/70 cpp/header, Input 785/86, Topology 149/40,
State 404/129 and Source 582/144. Neutral membership is 396/128 versus the old
Time-only 386/117; the two old TimePointMembership files and every fixed-Time
membership decision are deleted. Original Envelope validation loses its two
policy loops and delegates the shared quiet functions (217/77). The topology
owner contains structural orchestration only: no receipt/Turn state, rasterizer,
second inverse, geometry algorithm or copied interaction. Scalar command
execution moves from Input to retained State; receipt checks stay in Input.
All production files were reviewed for responsibilities, callback fences,
style and hot-loop scalar math; whitespace is clean. clang-tidy is unavailable.
The architecture audit reports 22 existing Cycle V2 triggers, with no owned
Cycle V2 production changes.

The two source completion callbacks are fenced before further View/source use.
A prepared observer can destroy the session during erase. Hidden undo of a
newly marked Volume cube removes its detached marker while preserving Pitch
focus/context and earlier Delay. Two accepted original no-undo scalar updates
are quietly retained before one structural inverse; stale scalar tokens cannot
write even the absent, action-owned points. A real group command in retirement
rejects the obsolete deletion. No scalar history row was invented.

Final verification (commands/logs in the manifest):

- Standalone Debug, GCC 11, Qt 6.5.3, explicit --parallel 6.
- Original first 2 / 2,350, repeat and post-extraction 2 / 2,515; all 150 phases /
  450 files exact. Strict native comparison 3 / 141,010 with no relaxed tolerance.
- Cost case 1 / 376: twelve phase vectors equal with zero/four unrelated Guide
  layers, bounded original construction copies only, no extra motion/replay
  copies, deep Mesh copies, serialization or Guide preparation.
- Callback/scalar/hidden replay 2 / 1,521; final broad model 68 / 7,205,231;
  Time creation/deletion/Pencil regressions 18 / 4,447,979.
- Routed membership 5, existing Envelope points 15, controls 9 and Guide authored
  input 20, all zero failures/skips. Rendering 12 / 67,466 with no skips, and
  both shipped native no-legacy boundaries pass.
- Actual app capture native-final.png is 1920x1016 and starts audio. Complete
  window including Guide, created linked points/release curve and recovered
  two-point Envelope crops were visually inspected at production size.

The old source-retirement case's unsupported-Create assertion was removed now
that creation is implemented; its quiet Command reshape, owning-paint, prior
history and stale receipt checks remain. A mistyped controls fixture path did
not execute tests; the real tst_envelope.qml suite subsequently passed all nine.
These are test maintenance/command corrections, not production parity exceptions.

Continue with Envelope Pencil Edit/fitted Create, then chooser and the remaining
spectral/3D/effect/menu workflows. This slice does not complete the full goal.
