# Cycle v1 native Waveform3D Axe

Status: Waveform3D Cut/NoHit, continued input, owning replay and tool UI verified.
Volume/Red marked Cut/Erase custody and Pitch/Scratch click membership are
verified against their own source workflows. Whole frontend and final release/
composition/responsiveness work remain in progress.
Part of the existing Qt frontend migration, not a new topology or input framework.

## Authority and next gate

Original Interactor3D::doExtraMouseDown/doAxe/sliceLines implements a real click
cut followed by ordinary selected-vertex dragging. Its slicing, intersection,
float interpolation, duplicate matching, shared faces, corner/property transfer
and closest-point selection are authoritative. Reuse TrilinearMeshSlicer,
SurfaceLine and the existing transform/selection cores. Do not copy those recipes
into Qt. The original white vertical Axe overlay is a separate visible requirement.

First establish one actual Cello/Time prefix through the original CommandAxeTool
and key6, down, two held movements, up and ordered replay. Use existing
OriginalSurfaceFixture/TestSurfaceCreate evidence, with no app window, alternate
point sweep, preset matrix or manufactured legal mesh. Record the down state
before asserting reciprocal current storage. Append-only test identities may name
off-storage aliases; they must never repair Mesh or normalize a failing outcome.

Source review identifies an unsafe ordering concern: sliceLines calls duplicate
cleanup before appending its children/removing old cubes. That helper validates
against the still-current old cube vector and removes free points. New split-face
points leave mesh storage before children are attached, with owner links rebuilt
for the wrong topology. The one actual Cello/Time click confirms this: 40 points /
5 cubes becomes 40 points / 6 cubes, whose child corners refer to absent points
40..43. The case fails reciprocal/storage membership at down (661/662 assertions
pass), with sixteen VertCube.cpp:382 assertions. Evidence is
`build/axe-original-window-atoms/receipt.json` and
`build/qt-axe-next-design/original-run-window-atoms/`.
Preserve that first rejection. Do not enable Axe, bless invalid membership or tune
the input point to hide a storage invariant failure.

The bounded original correction moves the existing child append/old removal
loops before the unchanged duplicate cleanup. Its one validation then sees final
membership; no additional scan, interpolation, history policy or Glue change is
needed. The unchanged witness confirms valid positive membership after that
correction, then fails its first held movement: selected IDs0/40 survive the down
but are cleared by the queued cube-vector role. Evidence:
`build/axe-original-order-fix/receipt.json` (1583/1584 assertions pass).

The initial action really queues that role: NamedUndoableAction::perform calls
performExtra, and the responsive implementation triggers its async updater.
Preserve the fixture drain. Axe now supplies an opt-in fact to retain selection
for the initial completion phase; other callers retain their existing defaults.
The cube action still clears during Undo/Redo because haveUndone is set before
Undo publication and remains true on Redo. The unchanged witness now passes its
cut, both movements, release and exact ordered replay: 6,453 assertions in one
case, exit0, stable inputs, 5.309 seconds and 36 recorded phases. Evidence:
`build/axe-original-retained-selection/receipt.json` and
`build/qt-axe-next-design/original-run-retained-selection/`.
It still reports one legacy VertCube leak at teardown, not a clean diagnostic
run. The retained raw-history allocation must be resolved by owning extraction.
Two earlier attempts stopped before the feature in WM-less X11 peer startup;
the isolated wrapper now interns the standard ICCCM/EWMH atoms JUCE queries.
Their startup crashes/leak diagnostics are not Axe runtime evidence.

## Shared extraction and ownership boundary

Extract the mature cut and duplicate-matching mechanics below Interactor3D into a
toolkit-free MeshSurfaceCut boundary. Inputs are the actual mesh, dimensions,
morph/offset position and segment/radius facts. Return exact ordered cube/point,
selection and ownership facts. Delete the moved sliceLines and duplicate-matching
bodies from Interactor3D; existing public delegates and glue callers retain their
contract. Keep toolkit locking, tool/action state and source completion above it.
If the original ordering defect is confirmed, correct it at the shared/original
boundary before native integration, with the failing membership witness retained.

Reuse existing SurfaceTopology/MeshPointMembership for durable target admission,
before-detach retirement and history, MeshPointStorage for indexing, and
SurfacePointSelection/SurfacePointDrag for the retained drag. Qt translates input
and presents the result. Axe must respect 3D applicability; unsupported 2D panels
must not claim a working cut.

The accepted owning inverse composes two existing MeshCubeRemoval packets. Axe
reuses outer corners and shares four split-face points; do not clone them to fit
MeshCubeInsertion's eight-unique-points assumption. Undo detaches additions then
restores old cubes; Redo removes old cubes then restores additions. Each second
stage validates its actual intermediate state and restores the first on rejection.
Ordered storage and owner-edge replay stay in Removal, with no copied loops.

Prepare the old packet before writes. Its point set contains only originally
ownerless points, preserving all reused outer corners. A scoped initial writer
owns newborns and detached old objects, with transient shallow pointer vectors
only for rejection rollback. Prepare the new packet against completed membership.
A private friend-only custody transfer checks identities, corners, absence and
unique staged ownership before moving any unique_ptr. After that handoff all
construction/commit is noexcept. Accepted packets retain no Mesh reference.
Rollback uses existing validation for canonical source ownership; arbitrary
permuted invalid owner arrays and allocation-failure injection remain unproven.

C1 replays the same owning Cut through CubeMembershipActions and its two existing
queued preparation roles. Delete the positive cut's raw vector/ownership actions;
do not pin a new owner next to independently replayed raw pointers. Initial Cut
selection survives the shared preparation rule, while Undo/Redo clear it.
EditWatcher's existing before-load listener retires history before Mesh storage
replacement. Explicit attachment plus Document's existing JUCE weak-reference
mechanism permits either destruction order and headless watchers without a Doc.

The shared coalescer also serves Glue with its original delete=false semantics.
C1 and Qt now use the shared MeshSurfaceNoHit owner for no crossing: an honest
identity command, or an existing Removal packet for already-free points. The
command keeps one history row and unchanged held geometry; it does not auto-select
an old point. Both original preparation roles remain; native coalesces only an
equal already-delivered source completion. Direct successful sliceLines becomes
an atomic owned cut transaction; its only caller outside Axe is the conditional
tour.
History registration now precedes selection callbacks so retargeting cannot lose
an applied Cut. Immediate owner repair/retirement and callback timing must be
compared explicitly, not described as unchanged whole-JSON parity. Preserve the
existing Envelope const-overload mismatch in property transfer during extraction.

Readiness and ownership notes are in
`build/qt-axe-next-design/positive-extraction-readiness.md` and
`build/qt-axe-next-design/shared-corner-inverse-review.md`. The reviewed source
packets are kernel `b24c9645` and C1 bridge `e75d0172`; subsequent integration
corrections and actual evidence are recorded below.

The actual shared positive sequence now passes 6,542 assertions without
diagnostics, including the same two moves/two inverses and a real Cello reload.
The reload observes retired history while the old mesh still exists. Its first
run had valid membership but lost movement: retiring the old cube made the
post-cut frame rebuild collapse eight live outer points to one. C1 now retains
the mouse-down-prepared moving frames while updating selection/inspector frames;
it never re-admits the detached cube. The corrected capture matches all held
geometry, values, frames, products, source roles and history, with four additional
Vertex copies in the initial read-only scan. Replay repairs stale owner links and
current aliases; those immediate/settled highlight differences remain explicit.
Evidence is `build/axe-retained-frame-original/receipt.json` and
`build/qt-axe-next-design/original-retained-frame-diff.json`.

The first focused NoHit witness failed initial-role frame preservation
(1,081/1,082 assertions), without diagnostics. It requires two delivered moves
with unchanged geometry and exactly one real command row; empty selection must
not auto-select an old point. Complete this through a shared owning NoHit outcome
before committing/exposing the integrated Axe path. It may own removed free
points through Removal or represent an honest identity command without snapshots.

E3 intentionally keeps logical Volume selection while its mesh comes from E2's
selected storage group. Shared durable-target capture must receive that actual
storage group while retaining E3's own lifetime/epoch, and admit the target before
any cut write. The factored base overload and E3 override fix that boundary;
native Pitch/Scratch membership remains gated pending positive source witnesses.

Native integration uses existing SurfaceTopology/MeshPointMembership for storage
and history and SurfacePointSelection for retained frames/coordinate capture.
Shared tool metadata, legality/cycling, cursor applicability, radius/wheel and
white preview recipes replace the old C1 literals. Qt translates those products
through existing toolkit input and PointOverlayItem's post-point paint pass;
wheel/preview-only changes prepare no source or geometry. The 47-path UI packet's
grouped ownership/deletion audit is
`build/qt-axe-next-design/visible-tool-candidate/responsibility-audit.md`.
Physical hover/world facts now remain separate from numeric admission. The
shared preview-only publisher replaces only the immutable preview, preserving
geometry/selection identities and avoiding preparation. The existing real chooser
unavailable-gap case covers rejected edits and leave/reentry; runtime acceptance
is pending. Inherited GL pen state remains qualified; one named Main workflow
is planned with no display matrix.
The two strict native C1-capsule comparisons are explicitly opt-in `[.]` cases,
following existing original-proof conventions; their public focused tags remain.
They never silently skip missing data or weaken the comparison. The self-contained
real-orphan ownership check remains in ordinary discovery.

The repaired Interactor3D is 935 lines. It still combines input orchestration,
cut/dedup mechanics and other tools; this repair adds only ordering and one
initial-completion fact. The planned extraction removes its cut/dedup responsibility
into the shared owner, rather than adding another large adapter. UndoableActions
is 351 cpp / 265 header lines; the initial phase flag introduces no tool-kind
branch. LLVM18's eleven findings reproduce from the exact previous source; none
is introduced by these changes. The current repair's focused evidence is
`build/qt-axe-next-design/original-repair-verification.json`.

## History, lifecycle and cost

The original cut and changed continued drag use two transactions: cut on down,
transform after movement. Undo restores coordinates then topology; redo restores
topology then coordinates. A click without changed coordinates has only the cut.
Preserve observable replay/selection/products rather than freezing internal raw
action scaffolding if the shared ownership correction replaces it.

For C cubes, V points and N newly cut points, original down already includes
O(C+V) shallow history capture/scans and O(N²) duplicate matching. First movement
also captures O(V) vertex values; later movements use the existing local transform,
collision and render work. Native may retain a smaller semantic coordinate inverse,
but must not reslice, copy a mesh, serialize or rebuild unrelated products on a
movement. Commit/replay reuse existing source completion and alias retirement.

Completion requires a valid positive original cut, shared extraction/deletions,
explicit inverse ownership, one native cut/two-move/replay comparison and one
focused isolated-window tool/overlay workflow. No broad suite/profile matrix is
scheduled. Conditional design/evidence references:
`build/qt-axe-next-design/next-positive-axe.md`,
`build/qt-axe-next-design/shared-corner-inverse-review.md` and
`build/qt-axe-next-design/original-candidate/README.md`.

## Envelope marker custody and input boundary

This slice uses `SurfaceAxeOperation` to compose the existing owning
Cut/NoHit with affected Envelope marker membership. It removes
both dead transfer overloads, delegates both hosts to one command and keeps
membership nodes out of absent-cube history custody. Marker work follows actual
cut mappings; replay allocates before topology mutation and restores exact
source membership on rejection. It adds no copied cutter or preparation pass.
See build/qt-axe-next-design/marker-operation-candidate/README.md.

The original real SimpleBass sustain-cut witness and canonical recorder
supplement were applied first, with the marked-cut guard intact. That focused
run stopped earlier at a missing public keyboard-focus prerequisite (188/189
assertions), not at the guard; it is not a marked-cut rejection proof. A genuine
Selector click now establishes focus before the recorded Axe baseline. The
native live E3 case reuses its recorded grid/mesh/marker/canonical products and
public replay/Save As; direct shared-command coverage alone is not host
acceptance. No new Main window or display/profile matrix is needed. Marked Erase
uses the same affected-membership primitive in its own sparse removal command.

The marker operation, alternate logical-selection/preparation receipt and the
right-button continuation correction are applied together and verified through
narrowly selected cases. Pitch/Scratch admission uses the same
existing Create/Erase owners and source hooks; their own source capsules certify
click creation and created-point erasure, not marked Erase or held creation.

The first batched build passes with stable source/SDK inputs. One hidden original
host passes both marked Cut/history-clear and right-button continued/replayed
Cut (9,319 assertions). Native's six selected cases pass Waveform NoHit, right
Axe and the shared marker-command conflict/pruning checks; three cases fail.
Pitch/Scratch each perform two extra E3 preparations after release versus the
source's one. Live Volume stops before Cut because a tool change destroys the
source binding without scheduling replacement. These are not passing native
membership claims. Receipts: build/axe-marker-{source,native}-run/receipt.json.

The tool fix retains the unchanged source while finishing existing point/view
capture. Ordinary marked Erase now composes MeshCubeRemoval with the same
affected marker membership owner, and extends the same existing source/native
workflow after history clear. It adds no cases or fixture family. Existing E2
Pencil retains its explicitly source-qualified lossy marker policy: its owning
replacement prunes missing memberships before publication/history-owner release,
so this Erase inverse must not be installed in the raw geometry kernel.
See build/qt-axe-next-design/marker-erase-candidate/README.md.

Final review found a separate established ordinary E2 Delete contract, not only
Pencil: deleting a Loop/Sustain assignment loses it on Undo. Its sealed native
regression fails with the unqualified new inverse ({0} versus an empty set at
Loop Undo). The shared removal command now owns one view-qualified policy:
3D Envelope removal captures affected markers; 2D removal retains original
pruning/loss. C1 supplies is3DInteractor and native surface bindings supply their
literal view fact. Other bindings default to 2D. No test/reference expectation
changes or general undo-policy preference is introduced. See the existing
cycle-v1-envelope-point-membership.md contract and
build/qt-envelope-removal-scope-candidate/README.md. Its one existing regression
and the live marked E3 workflow pass together in one selected two-case run
(246,973 assertions, stable inputs and no diagnostics). The earlier missing-env
attempt was skipped; the resolved-reference RED remains recorded separately.
Existing source expectations are unchanged.

The release fix reads the existing SurfaceEditEffects restoration intent through
two bounded delegation getters. E3 holds its owning paint and defers full numeric
preparation while that current source still owns queued restoration. Input stays
withheld through the pending product boundary. The existing deferred flush
consumes that intent before its canonical notice; the completed round then
prepares once. No parallel receipt/cache state, copied preparation, blanket
acceptance of unprepared E2 notices or new scheduler is introduced. Existing
prepared-product equality and invalidation remain authoritative. The original
one-preparation bound and exact numeric assertions remain unchanged.

The extended original marked Cut/Erase/replay/history-clear workflow now passes
6,906 assertions with clean normal teardown. Both native alternate-group cases
also pass, including the one-preparation release bound and hidden Pitch replay.
The live marked case first reached a real cut but could not capture its input:
the checked scalar context rejected new child owners through E3's old cube index.
The source already refreshes vertex ordinals at post-storage. It now refreshes
the same authoritative cube index there, before selected-owner capture, without
changing admission or source readiness. This adds one O(C_after) boundary index
pass; existing later preparation still reindexes. It adds no movement scans,
slice/Guide preparation or new index algorithm. Only that failed native case
was rerun; original and alternate-group evidence is retained.

The index repair now admits capture and its checked scalar context. The same
case next exposed an Axe input-fact mismatch: C1 passes getOffsetPosition(true),
where current and target values intentionally differ; native had supplied the
ordinary interaction morph. Axe now delegates that exact original position
fact. Selection order/geometry assertions remain strict, with no normalization
or local morph formula. The existing source capsule remains authoritative.

Refactor/style review removes Axe's redundant geometry preflight (the raw
operations still own validation), passes Segment by const reference and uses
the standard all-of predicate for affected marker eligibility. No new movement
work, copied algorithm or broader adapter is introduced. Existing large-host
responsibility reviews still apply; the new removal owner is 40h/71cpp.

Verification remains focused: original one extended marked workflow and the
three failed native workflows only. Previously passing Waveform right/NoHit and
direct marker-core cases are retained. No Main, Release or display-scale matrix
is repeated. A reviewed build-dependency change is included in that necessary
batch: custom standalone common JUCE config receives only the stable generated
version code; explicit CycleDefs/About consumers and all plugin/default/ARA
configurations retain the full revision. It narrows the confirmed revision-only
SDK/common-config fanout, not the remaining explicit CycleDefs consumers. See
build/axe-marker-build-efficiency-review/custom-standalone-candidate/README.md.

The owning extraction exposes an existing E3 Envelope marker defect: the legacy
property-transfer signature does not override the const base method, leaving
removed marked cubes in loop/sustain identity sets. Current consumers iterate
live cubes rather than dereferencing stale set entries, but history retirement
can free those identities and later allocation can reuse them. The shared cutter now rejects the complete cut before storage mutation if an
actual crossing is marked. NoHit and unmarked cuts remain unchanged. Native
rejected attempts restore their retired source through the existing target
completion. This is a temporary marked-Envelope gate; full Envelope Axe acceptance
requires its marker inverse. Fixing the signature alone does not establish Undo/Redo. The
current Time/Cello proof is unaffected; no Envelope parity is claimed from it.

The first named Main run failed at an incorrect test/button mapping: original
Axe is ID 3 while its toolbar position is 2 (Nudge is ID 2). The toolbar now
translates positions through the shared command tool IDs. The original L cycle
includes all four enum states; its inactive Nudge state is preserved without a
Nudge button. One existing idle tool-selection case must replace its old Nudge
rejection with the actual invalid-ID boundary and cover the newly admitted tool
metadata. The failed hidden run remains at build/axe-main-surface-first/.

The owning NoHit correction now passes with the original registration case:
3,619 assertions in two cases, stable inputs, 4.06 seconds and no diagnostics.
Its accepted25-phase capsule is in original-run-nohit-owned; the full receipt is
build/axe-nohit-owned-original/receipt.json. The focused seven-case native run
passes five cases; Cut and NoHit stop only on source-stage counts at settled
down (7 versus8, and7 versus9). Numeric/mesh checks before those counts pass;
continued moves/replay are not yet established by that failed run. Any redundant
C1 work qualification must compare literal products and operation effects.

Both named hidden Main workflows pass without warnings: Axe tool/preview/radius
and local typing (one function plus setup/cleanup), and the existing workspace
shortcut function extended for Additive/Filter and Phase disabled-button policy.
See build/axe-main-surface-second/receipt.json and
build/axe-mode-main-first/receipt.json. Four captured Axe stages show actual
white preview ink and its retirement; geometry preparation and texture uploads
stay unchanged. The model-only unavailable-source extension passed in the
five-case subset. These results do not certify marked Envelope cuts or latency.

## Current verified checkpoint

Volume/Red's original marked Cut/Erase/replay/history-clear workflow passes
6,906 assertions in one case. Its native live counterpart passes 219,738 in one
case, including admitted split-child capture, exact selection/frames/geometry,
grids and canonical sample products, separate public Undo/Redo and two public
Save As/history retirements. Native Pitch/Scratch click creation, created-point
Erase and exact replay pass their individual source comparisons; hidden Pitch
replay preserves current Volume selection. The initial partial runs remain
failed evidence, not full-suite passes. Scope and receipts are centralized in
build/axe-envelope-integrated-verification.json. This proves click workflows;
it adds no Envelope Axe held-movement or alternate held-creation claim.

The final fixes retain valid E3 source readiness across tool changes, defer full
surface work through the existing restoration intent, refresh checked cube
ordinals before split-child context capture, and supply C1's exact Axe offset
position. Six production units and the two final changed units pass focused
LLVM 18 checks without user-source warnings. Only the failed workflows are
rerun; original, P/S and unaffected Waveform/Main proof is retained. Debug builds
pass; no Release or display-scale matrix is repeated for this slice.

Final Cut and NoHit comparisons pass 149,368 assertions in two cases, including
accepted input/capture through both movements and exact ordered geometry,
sample bytes, frames, pivots and replay. The earlier five selected model cases
also passed; they were not rerun after the two targeted repairs. Three existing
shared refresh cases pass 60 assertions, covering source scope, callback ordering
and lifetime fences. Build/evidence scope and all qualifications are centralized
in build/axe-frontend-verification.json.

The repairs preserve two distinct C1 contracts. clearSelectedAndCurrent clears
frames/current without recalculating the previous pivots. Initial Axe refresh
consumes its global change flag before movement; the shared remaining-change
rule now supplies the same result to both hosts, preserving inactive/local-only
behavior. Create deliberately retains its different initial change. No new
movement copy, preparation pass or type-based release heuristic was introduced.

Source accounting preserves one genuine completion per semantic action. Literal
immutable bytes and unchanged copy/guide/detail effects qualify six duplicate
deliveries: positive down/release; NoHit's two down roles and final Undo/Redo
roles. The first replay role remains a real completion, including its original
local selection transition. Earlier attempts that coalesced both replay roles
are failed test evidence, not an additional production defect.

Original Pitch and Scratch Create/Erase/replay witnesses now pass independently
(4,391 and 3,386 assertions), with actual storage distinct from logical Volume
selection. Their complete capsules and normal teardown are clean. Native
alternate membership admission is now verified as described above.

The optional checkpoint recorder writes small entered-operation progress
sidecars instead of repeatedly rewriting full capsules. Completed checkpoints,
explicit failure observations and final payloads keep their original schema and
data. This eight-line test-only change and single-case execution replaced an
incomplete 120-second four-case capture. It does not change app/DSP behavior.

Responsibility review: Interactor3D is 839 lines and now delegates slicing and
duplicate matching to the shared owners; its remaining responsibilities are C1
input, locks, source completion and the older tools. CubeMembershipActions (305 lines)
owns C1 history/source roles and durable admission. SurfacePointSelection (1,053 lines)
owns capture, selection-frame orchestration and completion over existing cores;
its new Axe methods contain no intersection, interpolation, ownership replay or
DSP algorithm. PresetSession (1,629 lines) retains routing/publication orchestration; the
mode helper delegates semantic policy to OscillatorLayerState. Their existing
composition plans remain applicable; no new node-kind switchboard was added.
The cut owner (351 lines), NoHit (59) and coalescer (67) lines keep geometry/custody below both
frontends. Hot-loop review found no introduced scalar std math. Final new-unit
lint findings are either corrected or the explicitly documented Qt instance
meta-method exemption; pre-existing C1/mode advisories remain qualified.

The remaining original Interactor is 1,678 lines; this slice changes only its
ordinary removal factory call/include, without growing its responsibilities.
The next Connect/Extrude extraction remains the existing composition boundary.
EnvelopeSurfaceAuthoring is 522 lines of current-source, storage and preparation
orchestration over the existing cores. MeshPointMembership is 559 lines of
storage/history routing. New command/marker modules own the ancillary policy;
no geometry, shader or DSP body moved into those orchestrators.

The compact utility-row audit found the same inherited C1 clipping under the
shared band recipe, not a demonstrated Qt placement regression. Preserve the
limitation rather than adding an independent responsive layout. Evidence:
build/qt-compact-utility-row-audit/review.md. Full frontend, original positive
Connect/Extrude ownership, final release composition and hardware responsiveness
remain open.
