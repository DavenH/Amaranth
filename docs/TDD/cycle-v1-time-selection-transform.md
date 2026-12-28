# Cycle v1 Time marquee selection and working handles

Status: implemented and verified for this bounded Time selection workflow.
The full Qt frontend replacement remains in progress. Independent C1 baseline is
frozen at `554b8589`: three cases / 1,945 assertions without runtime assertions.
The baseline manifest hashes the original executable, source snapshots and 203
numeric phase capsules. Fresh group pressure accepts; preceding point/scalar setup
rejects both movements. Escape clears selection/frame/corners but retains accepted
writes and the action until release; subsequent movement has no frames to write.
Native ungrab completes accepted writes without Guide's inverse-cancel policy.

## Scope and existing gap

TimePointEditor currently accepts only Selector Select and Reshape. It already
keeps the original final box/corners for hit classification but rejects BoxSelect,
DragCorner and ClearSelection. Time2DCanvas paints authored/depth points and lines,
but has no SelectionOverlayItem. Restore one complete workflow: cumulative marquee
selection, final box/grip, five working handles, right-click clearing and existing
selection/focus feedback. Keep point creation, connected selection, Pencil and
middle-button zoom outside this slice. Do not display inert handles.

This is smaller than Time creation/Pencil: those paths create/delete hidden cubes,
transfer topology and use UndoableMeshProcess/vector history. Guide's point-only
membership packet is not a substitute for those cube operations. Group selection
already has shared geometry, paint, affine math and invertible batch history.

## Authority and bounded extraction

Authorities are Interactor::doBoxSelect, updateSelectionFrames, doDragCorner,
resizeFinalBoxSelection, setMouseDownStateSelectorTool and mouseUp; shared
Mesh2DSelection::prepareSelectedFrames, SelectionTransform, MeshSelectionGeometry,
SelectionOverlayPresentation and VertexCoordinateEdits already own much of the
required behavior. Reuse the current Time input adapter, source/seed lifecycle and
prepared vertex-index map. No hidden Interactor or second graphics coordinator.

Time's marquee uses the **hidden 2D intercept branch**, not Guide's all-point scan:
round projected snapshot intercept positions; for hits with a nonnull cube select
cube->findClosestVertex(getModPosition()). Preserve intercept order and cumulative
SelectionTransform::mergeSelection semantics, including Cmd removal and shrinking
the marquee without removing earlier hits. Ownerless depth/viewable points are not
silently added by substituting pointsInBox(mesh.getVerts()). The morph here is the
existing adjusted interaction morph, including Scratch, not the raw owner morph.

Extract this small 2D intercept-hit recipe into Mesh2DSelection or
MeshSelectionGeometry and delegate the original C1 branch. Keep its live 3D
intercept-pair path and virtual hooks unchanged. Native resolves hit point indices
through the existing O(1) index product; it must not scan the mesh once per hit.

Handle transforms consume the original **ordered selectedFrame**, expanded through
Mesh2DSelection::prepareSelectedFrames with raw owner morph and linking facts.
Keep aliases. Pivots instead use logical selected positions, wrapped Phase display
and the original include-in-centre rule. The existing SelectionTransform owns
expanded pixel-box/noZoom denominators, Cmd arithmetic-mean pivot, absolute
press-origin proposals, affected axes and corner transformation. Handle indices
remain Left0, Bottom1, Right2, Top3, Move4.

Move the remaining doDragCorner mutation/limit/collision/lastValid body into a
quiet shared mesh selection-transform operation, reused by C1. Preserve proposed
Phase being visible to the adjacent-limit query, contextual [0,1.9999] Time Phase
limits, Amp [0,1], per-point fallback and alias order. It returns an already-applied
VertexValueBatch so the existing checked batch history can adopt/rollback before
foreign preparation. Do not use MeshVertexMovement::apply as a substitute: ordinary
point dragging adds collision refinement and phase normalization that the original
corner body does not perform. Group rejection restores frame.lastValid rather
than applying point-drag bisection or an invented partial motion.

Collision validation consumes the original collider state. The current corner
body only calls validate; its setup can have come from prior scalar/point edits.
The original trace must establish fresh-group versus prior-point-edit behavior
before adding any new setup call. If that exposes a normal unsafe selection-cache
bug, record a bounded feature-blocking correction explicitly; do not silently
change collision semantics or open an unrelated DSP parity project.

## Native composition and paint

Reuse/refine GuideSelectionTransform's stable box/marquee/handle lifecycle only
after separating its concrete GuidePointSelection dependency. A neutral small
selection gesture may receive prepared hit/frame/checked-target facts and quiet
domain write facets; do not copy its entire state machine into a Time-specific
switchboard or mix hidden/no-hidden algorithms behind source-kind switches.
Guide keeps its existing point scan and behavior. Time supplies the extracted
intercept selection and mesh-transform operation. Source preparation remains with
the existing Time graphic owner and typed completion route.

The parent remains input classification, child composition and source publication.
TimePointEditor is already above the 800-line review threshold; do not append a
second group state machine there. Reuse the prepared index cache and captured
contexts; slot identity stays unchanged for coordinate edits. One history action
stores affected Phase/Amp fields, not a complete Mesh or a serialized document.

Use SelectionOverlayPresentation/SelectionOverlayItem and the existing grip asset.
Preserve cached box phases: Shift-selection, marquee, viewport changes and relevant
release refresh it; ordinary point movement does not recompute it continuously.
Edge drags transform cached corners; Move recomputes actual selection bounds.
Paint the same final box and marquee in the original foreground order.

## Cost and proof contract

Let i be prepared intercepts, s logical selected points and k expanded frame
entries. Original down includes existing nearest-hit/frame/pivot work O(i+s+k).
Marquee movement scans O(i) with constant eight-corner lookup per hit, plus original
selection merge and O(s) box publication; it performs no raw/canonical prep, dirty
mark or history action. Handle movement is O(k) proposals/limits plus the existing
collision comparison and required local render. Original first-move/commit history
copies the whole mesh; native must retain only O(k) checked field deltas and avoid
adding an O(n) mesh scan to target capture. No per-move clone, serialization,
dependency rebuild, Guide fill or unrelated resource preparation.

Record actual C1 Time expand/shrink/Cmd marquee and all five handles before
delegation. Include linked/unlinked selected-frame alias order, two updates,
collision pressure, clamp/net-zero, raw versus adjusted morph, RT off/on, release,
undo/redo and Escape/capture-loss semantics. Keep all six point coordinates and
raw/canonical output strict; reuse the current original Time fixture's prepared
width and explicit EQ context. Measure actual detail flags rather than assume
canonical Reduce is active. Native/routed tests must use real selection, preserve
unrelated Delay history, and exercise retired/noncurrent targets. Scale unrelated
layers/history while checking target visits, mesh/serialization counts and local
preparation. Current source seeds and producer settlement remain unchanged.


## Prepared ownership and view boundary

The next child should neutralize GuideSelectionTransform into SelectionGesture,
retaining its box/marquee/handle/history/overlay lifecycle. Surface facts supply
group, dimensions and wrapping. Sources supply two quiet operations: ordered
marquee hits and prepared handle facts (expanded frames, logical pivots, checked
target capture and the shared write operation). The child returns hit IDs/removal
facts so Guide's existing selected-ID owner remains authoritative. Time retains
its existing full index product. No source-kind switch or copied group lifecycle.

Collider state is part of the original semantic contract: C1 has one detector per
Interactor, scalar and point writes initialize it, and group writes only validate
its existing cache. Native's point detector currently lives inside each gesture;
its scalar detector is a separate global owner. Introduce a stable source-owned
shared detector for Time, supplied to point/scalar/group contexts, and a distinct
Guide source detector. Preserve enabled=true; point/group apply their existing
CollisionDetection gate and scalar retains its unconditional validation. Group
begin must not add setup work. Retire the holder on source binding/storage epoch
before old Cube pointers can be reused; stale contexts fail admission before use.
That storage-retirement correction is explicit, not a new movement policy.

The toolkit boundary is literal: TimePointEditor::Product publishes the existing
SelectionOverlayPresentation::State shared pointer; TimePointEditorModel forwards
it unchanged. Add the existing SelectionOverlayItem as a direct Time2DCanvas child
at z4, above depth/points/input z2 and shared scales z3. Its drawable rectangle and
viewport remain the existing models. Do not hide final selection with the point
hover-only gate or clip it inside the plot child. Existing token-qualified point
input already transports the event sequence; domain code owns cursor, cached box,
limits, collision, preparation and Time completion policy.

## Verified integration and responsibility review

Original three cases / 1,945 assertions and extracted three / 2,351 pass; all 203
phase capsules have identical SHA256 before/after and no runtime assertions. The
independently run graphical source regression passes 90 cases / 281,993 assertions,
with two existing optional skips. Shared affine/marquee/scalar contracts pass
13 cases / 10,986 assertions. Logs and local references are indexed by
`build/qt-time-selection-integrated/manifest.json`.

Native strict comparison passes five cases / 6,146,039 assertions: all coordinates,
ordered selected frames at press, raw samples, raw/adjusted/graphic morph, detail
flags, canonical cells and original cached corners. Additional cases preserve
noncurrent/retired-layer and unrelated Delay history; unrelated Guide resources do
not increase frame/phase/collision counts. Each accepted update performs one bound
preparation; RT0 defers canonical work, RT1 coalesces it once per settled movement;
release prepares once and publishes canonical output once. No Mesh/Vertex clones
or serialization occur during these gestures. Related Time/Guide/scalar/gain
regressions pass 44 cases / 33,121 assertions.

Actual Qt Time routes pass 16 phases, including marquee/removal/clear, all five
handles, Cmd pivots, two updates, undo/redo, real pixels and held-load retirement.
Focused Guide routes pass five phases after neutralization. Three renderer cases /
61,042 assertions pass, including actual Time marquee and edge products against
frozen C1 coordinates and original TextureGL. Grip channel error is at most two;
occupied bounds differ by at most one pixel, preserving the established original
GL versus QPainter aliased-border allowance. A covering marquee tints underlying
gray in both hosts; the style check compares the composited original rather than
requiring uncovered gray. No tolerance is loosened. Actual Cello startup/capture/
exit is clean at 1920x1016; the no-legacy presentation boundary passes.

The original Time Escape raw-detail latch is recorded in ui-bugs.md. This slice
preserves accepted writes/continued empty-frame input; native ungrab completes the
action without an invented inverse. A Qt pipeline-cache lock warning occurs only
when the rendering fixture removes its temporary cold-bootstrap directory during
teardown; the actual app capture has no warnings.

TimePointSelection owns cached prepared geometry/depth/current-hit facts, selected
frames, O(1) vertex/cube indices and source-specific scalar/handle preparation. It
delegates all policy/math to Mesh2DSelection, MeshSelectionGeometry and the shared
quiet cores; it owns no history or DSP scheduling. SelectionGesture owns the
source-neutral marquee/box/handle/history/overlay lifecycle; source facets supply
hits and frames/writes, with no source-kind switch. The concrete
GuideSelectionTransform files are deleted (326cpp/120h); the neutral replacement
is 287cpp/130h. GuidePointSelection is 301cpp/103h; TimePointSelection is 258cpp
with a 99-line header after the public-interface cleanup.

TimePointEditor shrinks 852 to 796 cpp lines. GuidePointEditor is 854 to 860,
adding only hit-return routing after removing its Guide-specific child dependency;
its source frame/binding math lives in GuidePointSelection. The remaining parent
responsibilities are admission/classification, composing existing point/reshape/
group/Pencil children, source preparation/publication and toolkit-neutral facts.
Further inherited gestures must compose a child/facet rather than add domain
algorithms to either parent. Interactor shrinks 1880 to 1848 cpp lines, preserving
its live 3D branch and virtual phase-limit hooks. The quiet shared core is 98cpp/
46h; phase proposals, limits, collision rollback and ordered alias writes have one
authoritative implementation. Collider setup/eligibility remains with the mature
point/scalar owners; group only validates the existing cache.

Refactor/style review, hot-loop search and architecture audit pass (the latter
reports existing V2 file-size reviews); clang-tidy is unavailable. A first C1 build
also reached native dependencies while an agent was editing; all touched native
translation units were subsequently forced fresh after freeze before verification.
The final API-only cleanup removes unused source accessors; both app and native
semantic targets rebuild successfully.

The reused shared/Guide cases retain the established zero/net-zero/clamp and
inverse-cancel lifecycle matrix. The new independent Time captures add hidden
intercept selection, linked frame/alias order, raw/adjusted morph, persistent
collision-cache history and Time's distinct Escape behavior without repeating
another identical affine test matrix. Final combined native run passes 49 cases /
6,179,160 assertions after the public-interface cleanup.
