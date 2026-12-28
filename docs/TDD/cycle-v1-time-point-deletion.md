# Cycle v1 Time deselection and owning deletion

Status: implemented and verified for this bounded keyboard/membership slice.
Full frontend parity remains incomplete. The independent original keyboard baseline at
`e7d9ed00` is frozen before production changes: normal2/263, strict repeat2/338,
all25 numeric capsules byte-identical. Creation fixture extraction separately
retains all38 sealed capsules (3/415). Full frontend parity remains incomplete.

## Visible scope and authority

Restore plain A (Deselect All), Delete and Backspace on the actual Time canvas.
Remove selected hidden shapes, replay their membership once, delete all and recover
through the already working first/second-cube creation workflow. A clears selection
and its box without dirty/history/DSP changes. An active point gesture must finish
its coordinate action before native deletion; the later physical release must not
write into detached storage. Guide already supports Delete; restore its literal A
shortcut too if exposing the shared original hint requires both sources to work.

`KeyboardInputHandler::getCommandInfo` binds A to CommandDeselectAll and both
Delete/Backspace to CommandEraseSelected. `performCommand` forwards to the focused
Interactor. Do not infer Select All from `a`. Cmd-right connected expansion is
implemented only by Interactor3D; Time2D has no such workflow to reproduce.

`Interactor::deselectAll` clears logical selection, resets the box, updates selection
frames/listeners and repaints while retaining the current hit/action. The
collider implements InteractorListener, but no shipping registration has been found;
do not infer a cache clear or mesh scan merely from that inheritance. The fixture
warms its real cache through a point gesture/undo and records actual before/after
facts. Right-click dismissal has a different notification boundary; do not globally
change its pressure/cache behavior to implement A.

The mature hidden branch of `Interactor::eraseSelected` owns deletion eligibility:
union all owners of logical selected vertices, remove those cubes, decrement owners
while removing newly orphaned corners, validate survivors, then remove selected free
vertices. Cube metadata, survivor values, alias identity and durable vector order
remain unchanged. It updates frames/box and uses UndoableMeshProcess's two queued
preparation roles. Link switches do not replace this owner-union policy.

## Shared storage and domain boundaries

Extract the hidden removal planner into a shared Mesh module used by C1 and native.
A narrow owning MeshCubeRemoval packet should retain only removed cube/point entries
and their original indices, plus affected ownership facts when required. Capture
indices once, compact survivor vectors stably and merge entries back on inverse;
no whole Mesh/value clone, serialization or per-cube child history actions.

Existing PointListMutation rejects meshes containing cubes. MeshCubeInsertion owns
one append-only aggregate with eight exclusive points. Mesh removeCube/removeVert
only erase pointers, VertexOwnershipAction only edits links, and the old pointer
vector actions do not own absent resources. None is a suitable deletion inverse
unchanged. Reuse their mature primitives, not their raw-array lifetime defect.

The absent removal packet may contain cubes sharing points with live cubes. Retire
source input/scalar/collider/raw aliases before those objects can disappear. The
insertion packet's retained internal owner edges are safe for its exclusive nine
objects; they are not a reason to retain absent-cube edges in a live survivor's
owner list. In particular, a C1 stale prepared intercept must not enter
closestCorner with an absent cube after its live shared corner lost that owner.
Use an authoritative source admission/retirement boundary, not copied projection.

Extend TimePointMembership's cohesive topology command/history boundary. Factor its
stable checked-target/action lifecycle when adding removal; do not duplicate a
second action switchboard or the C1 preparation adapter. Keep planner, indexed
storage, source preparation and Qt key transport at their existing abstraction
levels. Preserve source slot stamps so older coordinate history works after removal
undo. Noncurrent replay must retain the selected source/inspector and qualify its
metadata by the captured target, as creation already does.

Pencil may later reuse indexed removal storage, but its planner is different:
remove point-overlapping cubes in a half-open stroke range, and remove only corners
that originally had one owner. Retain removed cubes while the original prepared
snapshot feeds the fitted append recipes. Do not substitute keyboard's orphan
policy, sorted insertion or collision checks for suspended Pencil creation.

## Costs and characterization

Old deletion collects owners in O(a log r), repeatedly finds/erases vectors in
O(r*c + d*n), rebuilds owners in O(n + 8c), and copies n+c pointer arrays into its
two history roles. There is no deletion movement phase. The owning replacement may
improve capture/apply/replay to O(n+c+a), with O(r+d) retained removed objects and
only affected ownership facts. It must not add unrelated graph/resource work.
A refreshes the current moving frames and the empty selected summary, then calls
its actual registered listeners. Characterize that work without inventing an
unregistered collider callback or DSP preparation.

The original fixture uses real Cello Time0, its actual pointer selection/marquee,
KeyboardInputHandler::setFocusedInteractor/keyPressed, fixed 600x260 viewport and
58-column preparation, snap off, links7, seed713 and controlled EQ bypass. Share
the existing test-only Time fixture/V1 state writer rather than copying setup and
binary serialization. Creation's 38 sealed capsules must stay byte-identical after
that test-support extraction. Deletion appends versioned box/corner/flag/keyboard
facts to its owning topology/raw/canonical captures, with separate evidence and
immutable-original directories.

Few complete original sequences should cover A then reselect/Delete, queued role
completion and undo/redo; delete-all and first/second-cube recovery; and a separate
held-two-move/Delete/old-release probe. The hidden original branch does not perform
the no-hidden branch's pending-transform completion. If its held probe asserts or
fails, record the undefined path separately; do not fabricate a successful oracle.
Native must finish the coordinate action before its owning removal.

KeyboardInputHandler::finishSelectionEdit also sets editedWithoutUndo for Delete,
even when its membership actions can undo. Capture the resulting dirty latch via
the actual keyboard route. Native should retain its existing action-owned dirty
contract and preserve any pre-existing unrelated dirty/history state, rather than
copy an unrelated permanent flag merely to match this old omission.

Current decoded Time preset layers use exclusive cube corners. Shared-removal unit
cases may build legal shared-corner meshes using the mature Mesh/VertCube primitives
to prove retained ownership/order/conflicts; do not manufacture a GUI reference
fixture or a new algorithm to obtain that case. Do not rebuild global Guide
Dependency caches as an unrelated cleanup prerequisite: characterize only the
existing completion route and record mature omissions if encountered.

## Completion evidence

Freeze the original executable, fixture/sources and numeric capsules before the
shared extraction. Require exact defined geometry/owner/metadata/raw/canonical
results, bounded ownership cleanup and operation counts, actual A/Delete/Backspace
GUI sequences with undo/redo, held-release safety, noncurrent and older-history
retention, delete-all recovery, production-size captures, relevant regressions,
no-legacy boundaries, composition/style review and an incremental commit. Then
reread the migration TDD and continue Time Pencil and remaining frontend work.

## Frozen original findings

Reference executable, source snapshots, hashes and build provenance are retained
in `build/qt-time-delete-integrated/original-baseline.json`. Captures are in
`c1-before`; strict rerun writes only to `c1-repeat`. Real A retains the warmed
collider pressure set and comparison count, clears selection and box, and changes
no raw/canonical preparation, history or dirty state. Real Delete and Backspace
produce matching geometry and preserve the original untracked dirty latch through
full undo. Normal completion leaks nine removed VertCube objects at teardown;
this is the old raw-pointer removal history's ownership defect, not a clean run.

The separate opt-in held probe passes its trace assertions (1/72), but both
realtime settings assert in `VertexTransformUndo.cpp:44` at the old physical
release, leave the transform pending and leak two removed cubes at teardown.
`build/time-delete-original-held.log` is defect evidence, not a successful undo
oracle. Native will commit the affected coordinate delta before owning removal,
then reject the retired physical input token.

## Composition review

Removal eligibility now has one owner, MeshCubeRemovalPlan::selected; indexed
storage and changed owner edges belong to MeshCubeRemoval. C1 and native supply
only admitted target facts and delegate to those same numeric operations. The
original hidden erase body is deleted. C1's old insertion-only preparation
transport is deleted and replaced by one related membership transport, retaining
the two original queued roles. Native's typed Action<Delta> similarly keeps one
checked-target replay/retirement/history sequence. No toolkit or source group
types enter the numeric deltas.

The shared planner/storage are93/316 cpp lines with45/68 headers; native membership
grows199→264 cpp (102 header). TimePointEditor949→993 retains admission, child
gesture dispatch and source/selection publication; the new methods delegate
removal and reuse one completion path for direct removal and replay. It contains
no removal planner or storage algorithm. GuidePointEditor942→961 adds only the
corresponding literal selection command, using existing children. Their existing
size triggers remain open composition obligations before adding another gesture
family; Time Pencil must have its own cohesive child rather than grow these
parents with fitting or replacement mechanics.

C1 Interactor1635→1749 replaces its erase algorithm with delegation and owns the
retirement of its current/frame/depth aliases. Interactor3D1038→1056 adds literal
source admission to its existing nearest read. Panel903cpp (+5) remains above
the review threshold: its new responsibility is only rejecting a retired line
source before the existing shared line-path policy. Panel2D/3D and the depth
builder receive the same admission predicate before their existing raw-cube reads.
No rasterization/projection/palette decision is copied. Source retirement ends
only after both raw snapshot identity and depth preparation are coherent. Native
uses its existing topology index maps, rebuilt once at the structural boundary.

Numeric source equality remains exact. The old reference's absent current hits,
frames and collider pressure are lifetime defects: compare defined attached
geometry and render samples unchanged, and mechanically filter only aliases to
removed objects. Native retains action-owned dirty behavior after full undo; C1
keyboard dirty-latch evidence remains explicitly separate. Owning removal also
resets the selected target's cached final box; creation retains its existing box
policy. Noncurrent replay must not touch the selected source's box or inspector.

The existing prepareViewable helper deliberately leaves an empty-input destination
untouched. Preserve that primitive's contract; native owning point publication
clears its own destination before preparing a replacement. The enabled authored
rasterizer publishes a fresh snapshot even when empty; retain that existing
publication boundary rather than add an empty-source invalidation protocol. A
real empty-layer/ownerless-storage sequence covers delete/undo/redo through the
actual source, including an empty point paint product after its last point is
removed. No additional DSP pass or global geometry notification is introduced.

## Shared host compatibility boundary

The full caller review found real non-library hosts: V2 Trimesh's existing 2D/3D
interactors override getMesh() and route actual hosted Delete through the shared
Interactor. Applying C1's LayerTarget assumption unconditionally rejects these
commands; the earlier insertion slice also exposed this assumption. Preserve
these callers through one narrow captured MeshMembershipTarget: mandatory
resolve/current callbacks, with no preparation or graph policy. The default C1
capture supplies its real library target; borrowed hosts supply an explicit weak
owner/binding epoch. No fake library layer or node-family switch is introduced.

Trimesh deep-copies replacements into the same Mesh object. Pointer equality is
therefore insufficient. Renew its borrowed epoch at the bridge's existing
clearInteractionPointers replacement boundary, before listener callbacks, and at
the start of bridge destruction. Ordinary movement/morph/rasterizer refresh and
setMesh(samePointer) preserve it. A changed pointer also retires the old binding.
The weak epoch must be checked before dereferencing an interactor, library or
mesh. Existing V2 graph/domain command callbacks and semantic history remain
unchanged; this adapter translates only storage identity and lifetime. The stable
end state is one captured source contract consumed by the shared C1 preparation
transport, replacing its direct assumption about every Interactor's storage.

Validate the actual borrowed 2D/3D delete and point-create paths plus queued
actions across same-address replacement/destruction. This is a compatibility
requirement of the shared extraction, not a new V2 editing or history project.

The caller audit also found the borrowed FlatCurve and Envelope panel owners.
Apply the same explicit captured-source hookup there. Their public resource
rebind/clear boundary renews the epoch; internal selection restoration clears
selection without renewing it. PointListMutationAction's duplicate library-only
admission is replaced by this same contract while retaining its separate
VertexTransformReplay preparation behavior. Actual hosted delete/replacement
tests cover these callers; no node-family fallback or fake library membership
is allowed.

Source review traced one exact repaint difference: old insertion undo briefly
selected the raw detached nearest cube, set SimpleRepaint, then quarantined the
hit. Early admission now rejects the alias before dereference; retain the raw
candidate's pointer-only changed fact so the existing caller requests the same
repaint without publishing the retired hit. No comparator flag exception is
introduced. Snapshot-bound admission must also retain its retired record for
already-borrowed old render snapshots; prune it at the next structural write
under paired render exclusion, after those frames finish. The 3D auxiliary
acknowledgement belongs to actual interceptPairs refresh, not empty depthVerts.

The creation and deletion reference commands must run in separate processes,
matching their frozen invocation contexts. The embedded work receipt includes
process-global mesh diagnostics; combining both filters contaminates the later
baseline even before deletion. Isolated pre-delete pressure/A/marquee capsules
remain byte-identical. Do not compensate for this with arithmetic tolerance or
relaxed source/work comparisons. Native recovery compares press geometry with
the original prepared click receipt: native consumes membership preparation
during press, whereas C1's synchronous pre-queue receipt still selects the newly
created corner. The established creation contract explicitly clears that
selection during queued membership preparation; no preselection is added.

Group A also receives complete continuation proof: two accepted movements, A,
an empty-frame movement, release, inverse and redo. Time preserves its actual
raw/canonical detail state. The Guide proof exposed an existing routing error:
finishSelection used the latest loweredDetail as release intent, losing the
original cumulative changed candidate after A emptied frames. Expose the child's cumulative preparation as an explicit releaseIntent receipt,
matching C1 DidMeshChange. Do not substitute the completion's prepareLocal: an
inverse of an already net-zero gesture writes nothing but still needs its
original Restore phase. The broader net-zero-cancel regression guards that
distinction. The before run passes Time but fails Guide Restore0!=1. Guide's
FXRasterizer has no reduced-detail state; its Reduce/Restore notifications are
phase contracts, not evidence of DSP resolution work. Tests assert those actual
events and Single preparation independently rather than add a fake getter.

## Verified completion and responsibility review

Evidence is indexed by `build/qt-time-delete-integrated/manifest.json` with
commands/logs, independent-original hashes,38 byte-identical creation captures,
actual full-window/canvas images and touched-file sizes. Normal C1 deletion
passes2/1100841 with numeric source/state/work facts exact; only mechanically
identified retired aliases/cache ownership differ. Held release plus old-snapshot
disposal pass2/243 without assertions/leaks. Native strict membership8/1844519,
related52/45036, cumulative group phase2/462, shared12/2943, actual borrowed
host5/152, C1 Guide13/32872, cold3/59, sealed Envelope5/3978 and Time source10/1006
pass. Routed Qt coverage is20 unique Time and17 Guide cases (split processes
include their own init/cleanup). Actual Cello1920x1016 capture/exit and both
no-legacy binary boundaries pass. Clang-tidy is unavailable; diff/style/hot-loop
review and the architecture audit completed. The audit retains existing V2 plans.

The generic Interactor remains1749 cpp/263 header lines: source-target capture
and borrowed-product retirement are the added responsibility; lifecycle policy
is owned by actual source factories and resource-rebind boundaries. No client
node kinds enter that class. PointListMutationAction removes its duplicate
library-only admission and remains162/43; the related cube transport262/13
replaces the insertion-only179/11 implementation. Both transports keep quiet
mutation separate from listener/updater/repaint publication. New captured target
is a15-line value contract, with distinct durable/selected/effective facts.

The caller audit also repaired the pre-existing `setExtraElements` omission from
`7fcf06ee`: closest-corner extraction had removed the hook while V2 overrides
remained. Flat/Trimesh's redundant lookups are deleted. Envelope supplies its
existing morph through one factual selectionMorphPosition input to the shared
query. Envelope1295→1298 remains above its composition trigger, but the change
shrinks obsolete hooks and adds only source lifetime facts; no rendering/loop
math is added. Its existing decomposition wish is in
`refactors.md#cycle-v2-envelope-curve-panel-decomposition` (current file is under
`Nodes/Envelope/Editor`). Curve controller747→755 adds early source retirement
before adapter member destruction; Flat706→716, Trimesh2D149/43 and3D247/40
remain cohesive below review thresholds. Continue the existing decomposition
plan before expanding those panels, rather than start it as a parity prerequisite.

Principal slice deletions are complete: old hidden erase algorithm, raw-array
normal deletion history, insertion-only transport, duplicated source admission
and stale final-corner hooks. Legacy suspended Pencil/extrusion histories and
Envelope marker workflows are separate unfinished frontend slices. This TDD does
not mark those paths or the whole migration implemented. Next is Time Pencil.
