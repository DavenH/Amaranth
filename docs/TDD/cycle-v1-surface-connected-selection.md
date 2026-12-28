# Original 3D connected selection

Status: bounded connected-selection slice implemented and verified. Independent
original first/repeat gates are sealed before extraction.
This follows the completed surface Clear slice and does not include 3D topology
construction, merging, glue, Axe, or general graph traversal features.

## Original authority and admission

PointListInteraction::selectorAction owns the physical input admission. Right
inside the existing selection box without Shift clears before Command is
considered. Command-right outside that box selects connected vertices. Default
Shift-right remains marquee selection; alternate right selection retains its
existing modifier behavior. Do not route every Command-right to connected.

Interactor::mouseDown captures current and logical selection frames, pivots and
cornersStart and emits selectionChanged before dispatch. Interactor3D::
doExtraMouseDown then clears logical selection and uses the previously cached
state.currentVertex. A null cached vertex selects nothing even when the down
pointer is beside a visible endpoint. There is no nearest-point fallback.
After the connected operation, updateSelectionFrames emits the new selection;
focus, refresh and trailing physical-pointer locate follow. The latter can
replace current without changing the newly selected seed.

Interactor::loopBacktrack and selectConnectedVerts are the sole traversal
authorities. Both follow each vertex's owners in their literal array order and
only the other pole along dims.x. They do not visit every cube corner. The loop
search keeps one seen set across backtracking and never removes popped entries.
Closure requires a neighbor equal to the seed at level greater than two: a
triangle does not satisfy this predicate. If the retained result has fewer than
three entries, a fresh seen set drives the whole-component preorder traversal.

The loop routine has a further observable ordering rule: closure sets the shared
exit flag, but ancestor owner loops continue. They may append previously unseen
neighbors whose recursive call immediately returns; those appends remain.
Preserve this literal algorithm, including its asymmetry, rather than replacing
it with a conventional early-return DFS or an unordered connectivity utility.

## Completion, held continuation and history

SelectingConnected does not enter the Box/Click/Corner release block. Physical
up therefore keeps the connected down frames and the old box/corners, including
no box when none existed. It does not focus again or refresh opposite frames.
It still invokes the original unconditional 3D audio-enablement hook. Quiet
finish must not invent that physical hook or a new focus/bounds phase.

With default left selection, two right-held updates remain SelectingConnected
and change no coordinates. With SelectWithRight enabled, the first right-held
event promotes the receipt to DraggingVertex, even at zero displacement. Reuse
the established MeshPointDrag retained-frame/current semantics and source effects
for this continuation. Do not add a second movement or inverse implementation.

A connected click changes logical/editor selection only. It must not create
dirty edits, an undo action, local raw preparation, canonical DSP, or Guide
preparation. A prior Delay inverse remains independently usable. Actual held
point movement retains its existing affected-coordinate inverse and full
two-update/up/undo/redo contract.

## Shared extraction and deletion targets

Repository search found no existing shared primary-pole traversal. Extract one
small quiet lib Inter core used by C1 and native surface selection. Its inputs
are the cached seed and primary dimension; its result is an owning ordered list
of borrowed admitted vertices plus literal loop/fallback work facts if needed.
The caller owns locking, target admission, frame preparation, notifications,
focus, pointer locate, painting and source lifecycle. No source-family switch,
mesh preparation coordinator or general graph service is needed.

Delete the two sole-use Interactor traversal bodies/declarations and their
exitBacktrackEarly member/constructor state when C1 adopts the core. Keep one
authoritative shared algorithm. Native orchestration should call the core then
its existing frame owner without refreshing bounds, opposite frames, or raw
products. Preserve source epoch and event-token fences across frame/focus
callbacks; retire borrowed selection before captured topology disappears.

## Complexity contract

The original recursion visits reachable vertices and their ordered owner links,
with std::set membership cost and at most loop-search plus fallback passes.
Scratch storage and call depth scale with that reachable component. Native
must not scan unrelated meshes/layers, copy a whole Mesh or vertex owner arrays,
serialize the document, or prepare samples to change selection. Down retains
the existing current/selected frame-expansion costs and two notification phases.
Default inert movements and connected up add no geometry/DSP/history work.
Use operation counters alongside complete semantic sequences; wrapper Updateable
hooks do not count direct performUpdate calls and must remain qualified.

## Independent original gate

Archive authoritative Interactor/Interactor3D, PointListInteraction, Mesh2DSelection,
frame/paint policies and physical release sources before extraction, using the
preceding Clear receipt list plus any newly touched traversal sources. Preserve
source/executable hashes. The fixture is NEW TestSurfaceConnectedSelection.cpp;
OriginalSurfaceFixture and OriginalSurfaceInteractionTrace remain unchanged.

Two cohesive cases bound the first characterization. The first runs Waveform
Time/Red and Spectrum Magnitude/Phase with null versus cached current. Cached
hover is at the first pair; physical down is at the last pair. Each route sends
a zero first held event, one moved inert event and physical up/UI. One actual
three-click WaveTime group adds stale-box Command-right outside the old box.
Record all six values/topology, ordered frames, current IDs, pivots/cornersStart,
box, callbacks/focus, inspector, raw samples, paint products, source work,
copy/serialization diagnostics and history.

The second uses explicitly qualified canonical test topology built with
Mesh::addVertex/addCube and VertCube::setVertex/validate. Two original public
connectVertices recipes were rejected with collision detection enabled in
build/surface-connected-original-first.log and
build/surface-connected-original-second-recipe.log. No successful original
Connect command or shipping saved loop is claimed. Unrelated construction
recovery is not a prerequisite; collision detection stays enabled for input.

Append a four-node diamond ring and an off-cycle two-node tail to the real Cello
mesh, with each node represented by a canonical four-corner Red/Blue face. The
literal edge order is 0-1, 1-2, 2-3, 3-0, 0-4, 4-5. This setup exercises genuine
loop closure and the ancestor append quirk: only actual unchanged C1 traversal
produces the expected ordered selection. A real hover at world (.2,.6) obtains
the seed; no current pointer or logical selection is seeded directly. Record
the canonical setup phase and its mature Mesh::writeJSON artifact as
connected-wave-time-loop.mesh.json. Native tests may load this independent
setup through Mesh::readJSON, explicitly as fixture setup rather than a ported
Qt topology workflow. Reset callback/wrapper/diagnostic observations afterward;
monotonic global Guide counters are compared relative to the gesture baseline.
A separate ordinary Cello route covers alternate-right zero-first and two
changed moves, physical up and transform/prior-Delay undo/redo. Source fixtures
capture actual primary-neighbor facts; they contain no expected DFS algorithm.

Write connected-* .connected.json via CYCLE_SURFACE_CONNECTED_EVIDENCE_DIR.
Repeat with CYCLE_SURFACE_CONNECTED_ORIGINAL_DIR and a separate evidence dir,
filter [original-surface-connected]. Optional
CYCLE_SURFACE_CONNECTED_SETTLED_SOURCE=1 invokes the actual original Playback
post callback once against settled source inputs, retaining the established
cold-versus-settled spectral raw qualification. Seal first/repeat plus the owning
construction artifact and preserve all prior Clear/group/drag/click/overlay
outputs before accepting extraction. Production, native/Qt event sequences,
cost/lifecycle proof, refactor/style review and a coherent commit remain pending.

## Sealed reference and active extraction

Before production edits, all 52 archived authority hashes matched. Cold original
first/repeat pass 2 /38,536 and 2 /38,774 assertions. All 118 capsules (117 input
phases plus one canonical setup) and the mesh artifact repeat byte-exactly. The
separate settled-source first/repeat also pass with identical totals and all 119
files exact. Actual loop selection is [40,44,48,52,56]; the terminal tail vertex
60 is excluded. Native setup loads that independently serialized topology through
MeshLibrary::replaceCurrentMesh and the mature codec; no native Connect UI is
claimed. The two rejected construction recipes remain separate exploratory logs.

MeshConnectedSelection::selectPrimary now owns both literal recursive bodies and
a call-local exit flag. C1 keeps its lock and unconditional frame preparation,
deleting its two old methods/declarations and the persistent flag. Optional
counters record calls, owner entries, closure hits and fallback passes only.
Native selection calls this shared core, then its existing frame/notification,
focus, trailing locate and retained point receipt. Its existing click-release
fact keeps connected up out of click-style frame/bounds reconstruction.

Production responsibility review: Interactor shrinks 1711→1661 lines and
Interactor3D 951→931; their retained responsibilities are legacy input orchestration,
not another traversal implementation. The new shared header/cpp are 25/89 lines,
with only borrowed Vertex/owner inputs and the caller-owned ordered output. The
native parent grows 629→644 (header 147), retaining source/input/inspector routing;
clear's small phase is factored without copying source effects or numeric math.
The intended deletion targets are removed. Both recursive helpers retain their
original call/owner order; two narrow misc-no-recursion suppressions document
that intentional parity contract. No scalar math loops are introduced.

## Lifecycle correction and final evidence

The combined real GUI sequence exposed a collision owner defect: point dragging
warmed selected cube aliases, preset reload retired the input/frames but kept the
collider, and the next spectral group handle dereferenced freed cube storage.
The production stack is CollisionDetector::updateSelectedVerts, not the previously
recorded Qt failure formatter. A focused Time/Magnitude sequence fails both
expired-alias assertions before the fix (1 /112, two failures), then passes the
complete reload, two handle updates, release and exact undo (1 /290).

SurfacePointSelection now uses the existing TimePointEditor lifetime pattern:
its existing rebound decision creates a fresh collider; full retirement resets
the owner after point/group/scalar admission is revoked. Same-binding updates,
primary-axis changes and navigation preserve the original warmed collider.
In-place topology still uses exact retireCube facts; unbound detachment guards
only the optional collision access. No additional binding classifier, group
reseed or source-effect policy is added. Old immutable contexts can retain their
non-admitted collider; the new source cannot inherit its borrowed cubes.

The first native run matched 2 /527,230 assertions but revealed a test-setup
Mesh deletion leak. That fixture now uses the existing destroy-aware
MeshPresetCatalog<Mesh>::OwnedMesh for incoming and retired setup storage.
The final related native suite passes 42 /4,273,939, zero skips or runtime/leak
assertions. Adopted C1 passes all 17 connected/Clear/group/point/click/overlay
cases against frozen references: 374,239 assertions. All 117 connected interaction
capsules are consumed; the canonical setup capsule and serialized mesh are
explicit fixture inputs, not a native topology workflow.

Actual Main connected input passes six checks at each DPR; the final combined
Clear/connected/five-handle/marquee matrix passes 22 at DPR1 and 22 at DPR2,
zero failures/skips, including the originally crashing reload sequence. Normal/
minimum screenshots show real selected ink and inspector feedback. The rebuilt
app starts audio, captures at 1920×1016 and exits with code 0. Native presentation
boundaries, whitespace, targeted clang-tidy and the unchanged V2 audit are
recorded with the manifest at build/qt-surface-connected-integrated/manifest.json.
This bounded slice does not complete the frontend; continue with Spectrum2D
point dragging and the remaining original authoring/menu/performance work.
