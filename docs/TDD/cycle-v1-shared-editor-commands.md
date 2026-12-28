# Share Cycle v1 editor commands

Status: point/Pencil, scalar phase and membership dispatch extractions implemented
and verified. The [coordinate gesture-history follow-up](cycle-v1-sparse-coordinate-history.md)
is also implemented with one shared sparse numeric inverse.

## Contract and scope

Both C1 and Qt must call the same mature domain algorithms. The user's current
maintenance request also covers repeated command sequences around those
algorithms. Share a substantive sequence with both consumers and delete the old
paths; do not move Qt-only code into lib or build a generic gesture framework.
Keep toolkit lifetime, thread exclusion, history dispatch and paint ownership at
their actual boundaries. Retain the numerical/complex-algorithm test policy in
`cycle-v1-qt-test-maintenance.md`; no new UI/model/pixel suites or routine app
launches.

The selection audit found existing single owners for marquee merging, hit
geometry, moving/selected frames, pivots, collision rollback and release bounds.
Remaining short selection wrappers supply source facts and toolkit lifetimes;
another callback owner would add abstraction without removing a responsibility.

## Hidden Pencil and point insertion

Authorities: `MeshCubeConstruction::point` (original point construction),
`MeshVertexMovement::normalizeLinePhases` (original normalization),
`MeshCubeRemovalPlan::range` (original half-open removal rule),
`MeshCubeInsertion` and `MeshCubeReplacement` (owning staged inverse).
The shared command owns allocate → construct → normalize → source adjustment →
insert. Sorted single Create and tail-appended Pencil are explicit placement
facts. Source adjustment remains the existing quiet hook (Envelope spans full
time); it does not publish or change source targets.

`HiddenPencilCreate` prepares the range-removal packet before any host preparation
callback, then applies removal and fitted point insertions as one owning
replacement. The host keeps the fitted path and immutable rasterizer snapshot
alive through both phases, including any removed single-intercept source used
by construction. Both callers supply literal dimensions, morph, insertion box,
wrap policy and source adjustment. The command owns no UI, history, rasterizer,
lock, DSP preparation or notification policy. Existing host locks exclude all
storage writes. Qt retains checked source/history admission on each side of its
preparation callback. C1 retains its two queued preparation roles and original
initial selection clear. The original WavePitch specialized virtual creation
path is fenced separately; this extraction does not add unsupported Qt editing.

Deletion targets:

- C1 hidden Pencil's `UndoableMeshProcess` aggregate pointer-vector snapshots,
  raw remove/virtual-insert loop for ordinary hidden sources.
- Qt `appendPencilCube`, `appendPencilPath`, local replacement staging/rollback
  and range planning decisions.
- Repeated normal point allocation/construction/normalization/insertion sequence
  in `Interactor::addNewCube` and `MeshPointMembership::create`.

Keep `removeLinesInRange`: AutoModeller has another original caller. Do not claim
its deletion. C1 normal fitted construction now rejects atomically on failure,
matching Qt's existing owning replacement, instead of silently keeping a partial
path. This is an ownership correction, not claimed parity with the old ignored
failure. Placement, source interpolation and normalization order stay unchanged.
The old C1 pointer-array inverse also failed to restore normalization changes to
surviving cubes. The shared owning packets correct that inverse; this is not a
claim of unchanged legacy Undo. PathRepo's original pre-write removed-cube
notification remains in the C1 host, outside the quiet detachment hook.

Cost: pointer movement still only accumulates/fits the existing stroke; this
command runs at Create commit. The original removal scans and per-insertion
normalization/construction costs remain; no second fit, rasterizer preparation,
mesh clone, serialization or whole-document undo capture is introduced. The
inverse stores only detached membership and changed normalization values, not
copies of every vertex or owner. Existing staged replay restores its completed
prefix on conflict. Verify this at the shared algorithm boundary and compile
both apps. No interaction harness is needed.

## Scalar inspector phase effects

Authority: `VertexPropertiesPanel::sliderDragStarted`, `sliderValueChanged` and
`sliderDragEnded` define the original scalar phase effects. Numeric summaries,
ordered offsets, float baselines, collision rejection and rollback are already
owned by `VertexPropertyEditing`; `VertexValueEdit`/`VertexValueBatch` remain its
write authority. Extend that existing owner with named Down/Value/End effect
facts, consumed by both the C1 panel and Qt `VertexPropertiesEditor`.

The shared policy is: Down reduces detail only when realtime graphics is on;
accepted Value (including equal/empty writes) requests realtime refresh and
preparation; accepted or collision-rejected Value completes the source value
phase; End always restores detail and requests preparation. Invalid/nonapplicable
values request none of these effects. Envelope eligibility stays a literal C1
view fact; Qt retains its captured domain completion callback. Neither scalar
path gains an undo action. Cancel keeps the existing End behavior.

Use a fixed effect value with named reduce/refresh/restore/value-completion/
preparation fields, not a callback dispatcher or new gesture state machine.
Hosts retain their locks, context epochs, binding/history-operation fences,
control correction/feedback, selection/cube refresh, dirty tracking and toolkit
publication. Read the realtime option at its existing boundary: C1 after accepted
selection/cube feedback, Qt after accepted-value/domain completion callbacks.
Computing completion facts before those callbacks must not move that setting
read earlier. End needs no realtime setting read. Qt may read the side-effect-free
option on a rejected Value at this same late boundary; it requests no effect.

Deletion targets are the parallel realtime Down/Value and unconditional End
policy decisions in the two hosts, plus Qt's accepted-or-collision completion
condition. Both callers instead consume `VertexPropertyEditing` effect facts;
their source-specific preparation calls remain boundary translation. No Qt type,
SessionHistory, interactor, UI, updater or callback enters the shared core.

Cost remains O(1) for Down/End and the existing O(k) ordered target writes plus
collision work for Value. Effects add fixed boolean work only: no mesh/frame
copy, owner scan, serialization, DSP preparation or scalar sample loop. Existing
shared numeric algorithm cases and the eight retained coordinate inverse cases
remain; do not resurrect UI/model/pixel fixtures. Review the phase truth table,
compile both consumers and record the production diff/size/hot-loop review.

## Owning membership dispatch

Authorities are the six existing quiet owning deltas: MeshCubeInsertion,
MeshRemovalOperation, SurfaceAxeOperation, MeshSurfaceConnection,
SurfaceExtrusion and MeshCubeReplacement. Their algorithms, ancillary Envelope
membership, staged conflict rollback and absent-object custody remain unchanged.
MeshMembershipChange is a closed sum of shared ownership of exactly these
operations. It owns common applied/readiness/write dispatch, history descriptions
and literal preparation/replay facts. It retains no Mesh, collider, source,
callback, lock, session, UI or history manager. Copying the
small command value shares the same owning inverse; it does not copy geometry.

Keep distinct meanings explicit. Qt replacement replay has removal=true even
for an append-only replacement; C1's Vertex role clears only for a negative net
vertex change. Replacement history uses the net vertex difference and publishes
the Vertex canonical role when cube counts are equal. Existing Axe/Connect/
Extrude labels use their created vertex counts, rather than a new net formula.
Axe and Extrude retain initial selection; ordinary insertion/replacement do not.
Pencil retains its named transaction. These facts move once into the shared
owner without changing their values.

C1 retains sorted render/vertex lock exclusion, weak target admission, two queued
preparation actions, updater calls and document/history registration. Its one
special insertion registration entry remains a thin host adapter: historically
it records directly while other already-applied commands use registration
rollback. This extraction must not silently unify those host failure semantics.
Qt retains source/history generation fences, audio exclusion, preparation
callbacks and its existing retired-inverse history-consumption behavior.

Deletion targets: both typed write/description visitors; Qt's typed retirement
and removal lists plus templated Action/record dispatch; C1's mutation variant,
per-type preparation branches, changed-object vectors and all adoption flattening
loops. C1 needs only counts/empty facts from those vectors, never their objects,
so remove the vectors instead of moving them to the new shared owner.
The Qt action becomes one concrete target/history adapter around the common
command. Original operation-count access remains stable through a shared replay
counts base; semantic counter fields are not removed.

Collider retirement now follows the existing MeshBeforeDetaching contract
instead of another per-operation variant list. Qt composes retirement of the
actual affected cubes before its existing quiet source callback, capturing the
collider by shared ownership. Every initial/replay/rollback writer passes that
hook, and registration rollback captures it before moving the collider into
history. C1 already retires aliases at this same boundary. This intentionally
moves native cache cleanup from after a successful write to before each admitted
detach, including rollback; it changes no source preparation or notifications.
A later rejected staged write may leave its cache retired, never stale aliases;
the owning geometry is restored by the existing inverse.

No movement phase changes. Readiness still invokes one existing delta preflight
at the same host boundary, and writes invoke the same owning operation and its
existing internal admission. There is no additional common preflight. Collider
retirement visits only the exact identities reported by the existing delta.
History facts use packet sizes; Extrude sums its actual accepted children, as
the old C1 adoption loop already did, without allocating pointer lists. There
are no mesh copies, serialization, snapshots, DSP/rasterization passes or new
generic gesture/transaction framework. Existing owning-delta algorithm tests
remain the semantic coverage; no UI adapter metadata suite is added.

The refactor also removes the redundant unlocked C1 Pencil rollback: the
history adapter already owns admitted rollback under its write exclusion.
Qt consumes obsolete no-undo-conflicted rows to preserve unrelated earlier
history; C1 returns replay failure to its manager. Keep those distinct host
failure/publication contracts rather than silently merging their lifecycles.

## Whole-train source review

Against `0b2ab79b`, the Qt membership implementation shrinks 675 -> 487 lines,
its header 197 -> 190, and the C1 membership adapter 359 -> 253. The scalar Qt
adapter grows 476 -> 482. Qt production therefore has 189 fewer lines in this
train. Including all three shared owners and C1's owning Pencil integration,
the repository has 125 more production lines. This is removal of parallel
command/policy implementations and a bounded inverse correction, not a claim
of a net repository-wide line-count reduction. Exact sizes are in
`build/shared-editor-commands/sizes.json`.

The new production owners are cohesive and small: MeshPointCreation 21/25 h/cpp,
HiddenPencilCreate 36/58, MeshMembershipChange 72/97. The closed six-operation
variant dispatches only mesh membership inverses and their metadata; it contains
no toolkit/client domain types, node kinds, routing state or domain algorithm
copies. It replaces both client lists. Exact affected objects now come solely
from the existing owning delta's pre-detach boundary, rather than another typed
retirement list. The two toolkit adapters retain only their distinct source,
locking, scheduling and history lifetimes.

The original Interactor.cpp remains large at 1,602 rather than 1,607 lines; this
change removes its point-construction sequence and adds no new policy there.
Its remaining responsibilities are original input orchestration, selection and
movement routing, source preparation and toolkit publication. Existing shared
selection/movement/refresh cores remain its stable collaborators. Do not count
this bounded delegation as complete decomposition of that legacy class.

The [coordinate gesture-history migration](cycle-v1-sparse-coordinate-history.md)
now enrolls C1 movement, corner, Pencil, normalization and implicit Envelope
packets into the same sparse numeric owner used by Qt. C1's whole-Vertex/owner
snapshots and Qt's local numerical accumulator are deleted. Curve/no-undo and
toolkit history/source policies remain explicit. C1 still performs one
pointer-only ordinal-admission pass at qualifying commit; a prepared point index
could remove that pass. This does not claim all frontend orchestration or the
two distinct toolkit history transports have been unified.

## Verification of the initial command train

Ubuntu GCC 11 / Qt 6.5.3 standalone Debug and Release build both CycleQt and
original Cycle successfully, with stable source/SDK inputs. Debug also builds
AmaranthLib_tests and the retained CycleNativeDocument_tests. The focused shared
mesh insertion/removal/replacement and scalar algorithm filter passes 22 cases
(48,266 assertions); the retained sparse coordinate inverse filter passes eight
cases (629 assertions). No GUI, preset, profiler or UI suite is launched.

The one added headless replacement case checks removed-source construction,
original host-side reciprocal-owner canonicalization, exact fitted values and
membership identity/order through undo/redo. Construction still uses the mature
copied-corner recipe; its guard rejects deep mesh clones/serialization, while
the stricter zero-copy guard surrounds inverse replay. The existing staged
normalization/conflict cases now construct appended points through the shared
creation owner. No parity tolerance or production algorithm is weakened.

Five changed shared implementations pass LLVM 18 clang-tidy with no reported
user-code warnings. Production diff/style/hot-loop checks and independent
ownership/cost reviews pass. The final locking review confirms that Pencil
already enters commit with its recursive vertex lock, like initial Axe/Connect/
Extrude, on the supported single authoring thread. Retirement only clears quiet
aliases; queued replay keeps the existing sorted paired exclusion. This is not
a claim of unrestricted concurrent editing.

Evidence: `build/shared-editor-commands/debug-verified/receipt.json`,
`build/shared-editor-commands/release/receipt.json`, `algorithms.log`,
`coordinate.log`, `tidy/`, `sizes.json` and `engineering-review.json` beneath the
same evidence directory. A prior test compilation missing its direct Intercept
include is corrected before the passing build; it is not a passing test result.
