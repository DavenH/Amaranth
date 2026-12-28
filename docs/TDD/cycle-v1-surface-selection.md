# Original 3D selection and inspector focus

Status: implemented / verified for the bounded click-selection slice. Original characterization is sealed before
production edits: 214 JSON phases repeat byte-exactly (3 cases / 85,013 and
85,441 assertions), including actual cached/fresh/Shift/alternate clicks,
notification/frame/focus facts, two scalar updates after a foreign same-group
selection, and physical release voice enablement. All thirteen recorded production
sources were unchanged through the original gate. Earlier overlays still pass all
108 independent files exactly (4 / 39,068) after the test fixture extraction.
The initial two fixture-assumption failures and direct-counter limits remain
qualified in build/qt-surface-selection-integrated/manifest.json. Shared click
adoption and detach regression pass 15 cases / 2,880 assertions. All 214 original
click files and 108 earlier overlay files remain exact after adoption (7 cases /
124,293 assertions). Native selection/inspector/lifecycle passes 11 / 658,992,
and existing editor regressions pass 28 / 1,678,006. Actual Main workflows pass
11 at each DPR with zero skips, including Shift bounds and two scalar values.
The final orchestration refactor retains native 11 /658,992 and actual input at both DPRs. This is not full 3D editing completion.

## Next visible result

Select authored surface vertices with an actual cached click or Shift toggle on
Waveform3D and Magnitude/Phase Spectrum3D. Show the original selected frames and
selection bounds, focus the six scalar/Guide inspector rows, and preserve their
real updates. Include fresh presses without prior hover, the alternate selection
button, release and captured source retirement. Held point dragging, connected
selection, creation and topology remain separate work; do not pass them off as
working clicks or silently dispatch a different operation.

## Authoritative sequence

`Interactor::mouseDown` first updates the pointer, prepares moving/selected frames
and emits selectionChanged. Selector action dispatch consumes the cached current
vertex; `doClickSelect` falls back through MeshSelectionGeometry::closestVertex
only when that vertex is null. PointListInteraction already owns logical
replace/keep/add/remove behavior. Shift uses addSelectedVertexOrToggle, preserving
its current-vertex, bounds and frame ordering. Only a point list with no hidden
dimensions seeds a null current from the fallback; these 3D surfaces retain null
until the final locate.

After selecting, C1 rebuilds frames/selectionChanged and performs the opposite
2D interactor's local Update. Focus then occurs before one final 3D locate.
Mouse-up rebuilds selected frames/bounds and focuses if selection remains. Both
WaveformInter3D and SpectrumInter3D unconditionally call SynthAudioSource's
enablementChanged on physical release. SpectrumGraphicSource's existing small
mesh completion gate belongs to Spectrum2D and must not be reused here.

Moving/selected frame expansion, pivots, linked targets, hit and fallback math
remain with Mesh2DSelection, MeshSelectionGeometry and MeshSurfaceSelection.
Scalar summaries/writes and inspector state remain with VertexPropertyEditing,
VertexPropertySpec, VertexScalarContextPublisher and VertexInspector.

## Ownership and extraction boundary

Extract the remaining mature click-selection decision sequence from C1 and use
it in both callers. Reuse PointListInteraction's existing operations; do not
clone the original gesture orchestration in Qt or add selection algorithms to
SurfaceAuthoring. A small surface selection owner holds the input receipt,
moving/selected frames and inspector context. SurfaceAuthoring composes/routes
the two domains and continues to own opposite-panel linkage. Toolkit code only
translates events, viewport facts and owning paint products.

Preserve physical versus quiet completion: a superseding load, layer/domain
change, preview disposal or projection destruction cannot retarget a release or
invent a physical audio-enablement event. Inspector callbacks may synchronously
replace/delete an owner; use existing checked session/source lifetimes before
continuing. A context captured for scalar/Guide work must retain the smallest
affected source and fail after destructive replacement.

Existing 2D source owners already have vertex/cube index products for the exact
effective mesh. Prefer a narrow checked index view over rebuilding a whole-mesh
map on pointer-down. Keep 3D dimensions/frames independent of the 2D paint
coordinates. Do not use the 2D current cube as the 3D selected vertex. Any new
source completion/detail facet must name the actual C1 3D update route and
delegate mature preparation; do not assume the existing 2D scalar route is equal.

## Inspector source identity

The existing native inspector currently distinguishes contexts by layer group and
mesh. This was sufficient with one editable view per group; 2D and 3D now share
that binding. C1 retains an explicit currentInteractor. A foreign 2D prepared
notification must not replace the focused 3D frames or preparation callbacks.
Foreign selectionChanged summarizes the focused owner's global logical selection
without adopting the sender's moving frames. Capture this cross-view sequence in
the original gate, then put source-focus eligibility behind one authoritative
inspector boundary. Do not copy whole contexts/target frames on a live movement
just to update a summary, or duplicate that policy in both inspector editors.

The planned ownership change splits the current immutable context into source
facts/callbacks, scalar target frames/pins, and logical selection/Guide owner pins.
Context composition shares these products in O(1). Const-reference accessors or
aliases may preserve existing read-only consumers. No frame/vector recapture is
permitted merely because a foreign selection becomes smaller or empty.

One stable publisher source slot identifies the authoring owner. VertexInspector
keeps the focused slot and composed context: foreign prepare is ignored; exact-
binding semantic selection adopts only the new logical product; own quiet
prepare updates source/frame products while retaining that logical product;
new focus/binding adopts the whole new context. Retired source-local versus shared
storage events must remain distinct, with every destructive surface hook retiring
the focused source before storage changes. Scalar/Guide leaves consume routed
contexts and retain storage/lease admission, rather than deciding source focus.

Pure summary and Guide checks visit logical pins only, independently of the old
scalar frame count. Writes retain scalar pins; leases, menus and replay keep their
captured products. This also avoids duplicating the same focus/group eligibility
policy in both inspector editors. Baseline ownership is VertexScalarContext.h
(105 lines), VertexScalarContext.cpp (165), VertexInspector.cpp (65), plus scalar
and Guide leaf editors. Review final sizes and removed policy sites with the
captured-source and operation-count tests before accepting this change.

## Complexity and evidence

Implementation boundaries now separate SurfacePointSelection (captured input,
source context and original event phases), SurfaceSelectionFrames (quiet shared
frame/box products), and SurfaceScalarSources (literal checked facade callbacks).
SurfaceAuthoring only composes these with the existing opposite curve owners.
No copied topology, frame expansion, selection transform or fallback algorithm
was introduced. The shared MeshClickSelection sequence replaces C1's old body.

MeshCubeInsertion undo, MeshCubeRemoval redo and MeshCubeReplacement rollback
now accept an optional quiet pre-detach callback at the actual mutation point.
The native membership owner forwards exact removed identities, and the surface
filters only affected cached frames/current pointers. Surviving original frames
and owning paint remain retained. Quiet source retirement revokes a publisher
epoch even for a same-address Mesh; old edit packets cannot acquire the new epoch.
Deferred inspector cleanup uses a separate checked storage binding only when
restoring rasterizer detail, without admitting stale writes.

Inspector source focus is centralized in VertexInspector; scalar/Guide leaves
consume routed contexts. Source/frame/logical products compose in O(1), and
logical summary checks do not traverse retained scalar frames. Targeted inspector
publication avoids an unrelated 2D frame rebuild. The opposite local selection
repaint explicitly acknowledges logical membership while retaining its own
moving/selected frames, current point and scalar source packet.

Source-route audit: both Time views share TimeRasterizer and the same updater
dependencies. Spectrum3D additionally marks the graph's synth node, but that node
has no Updateable attached; it is an ordering marker, not extra audio preparation.
The preserved C1 traces show zero Time raw/processor updates for spectral scalar
edits. A broad native Global route incorrectly rebuilt Time; the actual-app work
assertion caught two extra stages. Spectrum3D now retains Target routing for both
scalar and Guide work, while Time uses its existing full Time route. Captured
preparation carries this actual route without guessing from the current view.
Existing facade raw/detail algorithms are reused unchanged. Native Time-stage
deltas now match the independent C1 counters through all eight scalar sequences;
actual spectral slider/Guide workflows also assert retained Time preparation.

Cached down costs selected points/owners plus the required opposite local render
product and one O(pairs) locate. Only a missing cached vertex permits the
original O(vertices) fallback. Release costs selected frames/bounds plus the
single enablement refresh. Ordinary clicks allocate no mesh snapshot, serialize
nothing, perform no canonical DSP preparation and create no history entry.
Actual held movement enters C1 dragging; it is not a passive hover or an inert
selection policy. Scalar live updates retain the existing per-delta contract.

Before production extraction, record and repeat independent real C1 events for
Time/Red Waveform and both spectral domains: cached/fresh down, Shift add/remove,
alternate button, up, notification order, current/selected identities and ordered
frames. Capture inspector names/limits and at least two real scalar updates.
Measure local raw and canonical work separately. Do not claim an observed
enablement call count without an actual witness: that method is nonvirtual.
Preserve the sealed 108 overlay outputs unchanged.

Native proof then needs the same semantic sequences, reentrant retirement,
owning-paint survival, no added cached-down scans/copies, actual Main input and
inspector updates at normal/minimum sizes and DPR1/2. Run relevant earlier hover,
selection and inspector regressions, review production responsibilities and sizes,
then commit the complete bounded slice and continue the remaining parity work.

## Review and evidence checkpoint

The native original reader checks full stored values/topology, selected/current
identities, all four ordered 3D frame lists and retained opposite scalar frames,
notification totals and six inspector rows, then two actual scalar updates with
foreign logical selection and prior Delay history. It does not claim a complete
native serialization of the original observer tee or the opposite owner's three
private single-frame lists. Shared click phase-order tests, unchanged mature
frame cores and the retained opposite frame product cover those boundaries.
The foreign-selection fixture deliberately mirrors the sealed original protected
toggle + frame-notification seam using MeshClickSelection as an **action**; its
expected values remain independently captured C1 data. A physical opposite-panel
mouseDown would transfer focus and is a different workflow.

Actual source lifetime tests cover quiet projection completion versus physical
release with real voice flags, including Magnitude's six-or-more-cube witness,
metadata/producer loss, in-place erase/undo/redo epochs, reentrant projection
deletion/load and unchanged work after unrelated real Guide mesh growth. The
original ordinary down has no new selection box until release: tests retain
point paint and do not manufacture that later phase during quiet completion.

The first native run exposed Spectrum's missing semantic notification after a
foreign selection. refreshFacts now notifies only an actual logical delta after
preparing that owner's frames, preserving the focused source slot. All existing
Spectrum/Time/Guide/scalar/overlay regressions pass. The first GUI selector probe
incorrectly excluded the original boundary endpoints; correcting its test-only
admission to visible edge points gives real click/Shift/scalar workflows at both
DPRs. Earlier failed logs remain in the manifest.

Responsibility review: VertexScalarContext grows 105h/165cpp to 194h/280cpp to
own three immutable products and one epoch; VertexInspector grows 65cpp to155cpp
and is the only focus/composition policy site. Scalar/Guide leaves remove their
group-as-focus policy (471cpp /714cpp). SurfacePointSelection (353cpp) owns source
receipts/context and delegates phases; SurfaceSelectionFrames (115cpp) owns quiet
frame/box products; SurfaceScalarSources (90cpp) translates source facade facts.
SurfaceAuthoring (251 ->367cpp) composes these with opposite owners; the Qt model
(227 ->363cpp) translates settlement, owning products and typed input. Neither
copies mature selection or rendering algorithms. TimePointEditor (1164 ->1177)
adds only existing-index borrowing, local selected-paint delegation and the quiet
detach callback; no new gesture policy is added to that already large owner.
Its stable collaborators continue to own topology, drag, reshape, box and history
algorithms. Review decomposition before adding further behavior there.

Architecture audit runs without new Cycle V2 changes; its existing 22 size
triggers remain unrelated. Modified hot paths introduce no scalar std math loops.
The versioned clang-tidy-18 is available; focused checks cover the new ownership
and selection cores. New declaration-name, namespace and small-value-copy
warnings are corrected before final verification. This checkpoint does not mark full frontend
parity complete: held 3D movement/handles, topology and Envelope3D remain open.
