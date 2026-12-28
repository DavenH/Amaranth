# Cycle v1 Envelope Pencil Edit and fitted Create

Status: implemented and verified. Original inherited 2D Pencil Edit and fitted
Create work for Volume/Pitch/Scratch through the shared neutral gesture and
existing Qt path renderer. Full frontend parity remains incomplete. WavePitch/
sample editing, Envelope chooser, 3D authoring and general history repair remain
outside this bounded slice. Evidence:
build/qt-envelope-pencil-integrated/manifest.json.

## Authoritative behavior and translation

Interactor::mouseDown updates world/start and selected frames before
PencilInteraction::action. Default left is Edit and right Create; SelectWithRight
reverses them. Edit starts coordinate history; Create defers topology until up.
Original focus/refresh/trailing locate remain input phases. Append smoothed
pointer history through PencilInteraction::appendPath with its original bound.
Interactor2D::doExtraMouseDrag commits only PaintingEdit. EnvelopeInter2D delegates
that step but never implicitly synchronizes Loop/Sustain on either Pencil move.
Do not reuse the point/group completeValue hook for Pencil.

Interactor2D::commitPath(PaintingEdit) already delegates HiddenPencilEdit. It
reads the last two smoothed positions, swaps reversed endpoints, includes both
ends in the prepared-intercept range, uses existing Buffer/Resampling::lerp,
subtracts prepared Y and clips Amp deltas on the original closest linked targets
in order, retaining aliases. Touched clamped/net-zero work remains distinct from
an actual inverse. No collision, Phase/sliding constraint or topology policy is
introduced. Native keeps VertexCoordinateEdits' minimal first-touch inverse;
do not copy C1's broad vertex snapshot or infer Curve's no-undo policy.

Physical up appends the endpoint from the LAST STORED world pointer, commits and
clears the path; it ignores a different release-event position. Coordinate history
commits before Envelope marker inspection, RT0 calc/evaluate and release effects.
Pencil Edit does not lower detail by itself. Existing realtime/active effects
own canonical refresh. Quiet Edit finish retains accepted writes; quiet Create
finish discards only its preview. Neither invents the physical endpoint or RT0
marker calculation. Original C1 has no focus/capture-lost Pencil completion hook:
retain that evidence qualification and the established native capture contract,
not a fabricated quiet-up oracle. Retired storage rejects old tokens and replay.

Fitted Create uses the actual AutoModeller::modelToPath(path,1,false) once at up,
rejects fewer than two fitted intercepts, removes the half-open fitted range via
MeshCubeRemovalPlan::range and appends new shared point-construction cubes in
fit order against the frozen pre-replacement source. There is no per-new-cube
collision or sorted insertion under suspended undo. Reuse every expression and
actual fitter result, including legitimately large reversed output; no guessed
fit-size cap or replacement interpolation is permitted.

Envelope full-Time construction is already EnvelopeMesh::spanFullTime through
adjustAddedLine. Thread MeshPointMembership's existing quiet adjustment hook
through appendPencilCube after normalization and before append. This owner already
retains shared MeshCubeReplacement removal/insertion packets and prefix rollback;
it owns the one structural inverse and absent storage needed by the frozen view.
No per-fitted-point history row, whole Mesh copy or new replacement algorithm.
Envelope Phase does not wrap, so normalization visits zero existing cubes.

## Marker and history boundary

Create source completion reuses the membership slice's quiet captured missing-
marker cleanup and ordered current-source calc/evaluate/prune-late/prepare.
Missing-marker cleanup protects hidden replay without changing displayed source.
Preserve confirmed original marker loss on removal/undo; no marker-set inverse
is invented. Physical marker-up inspection is separate and stays ordered after
coordinate history. Original queued Vertex/Cube preparation phases are captured
literally and compared to native's explicit settled completion boundary.

Normal 2D range replacement does not invoke transferLineProperties. Its split
marker-transfer hook belongs to Interactor3D::sliceLines, outside this slice.
A read-only const-signature mismatch in the Envelope split methods is an
unexecuted future-3D finding; do not silently fix it as a Pencil prerequisite.
Keep original no-undo marker/scalar changes independent of Pencil history.

## Native composition and deletion targets

TimePencil already owns captured path/hidden Edit, ordered packet adoption,
coordinate inverse, immutable PencilPathPresentation, actual fitter invocation,
Create callback and quiet cancellation. Its fixed Dimensions are the only Time
numeric assumption. Neutralize it as MeshPencil with stable constructor facts,
retaining one implementation and deleting the old TimePencil files/fixed policy.
Time and Envelope consume shared math; no source-family switch or copied state
machine is acceptable. Envelope supplies Time-zero interaction morph, raw owner
facts, dimensions, links and viewport through the current source boundaries.

EnvelopeInput remains the only physical receipt/mode/sequence/Turn owner. It
owns the stable neutral MeshPencil beside Point/Curve children. A cohesive Pencil
controller borrows that child, State, Topology and the caller's Turn, owning only
named source phases. It must not add a
second token, readiness/lifetime flag or coordinator. The neutral child's
existing coordinate inverse is the sole Pencil Edit owner; do not add another
inverse for the same gesture. Keep physical
admission/focus/trailing locate in Input; math/fitting/storage stay below it.
Baseline sizes before this slice: Input 785 cpp, Topology 149/40 cpp/header,
State 404/129, Source 582/144 and TimePencil 203/108. Do not append a large feature
switchboard or move it into a partial-class helper dump.

Existing PointOverlayProduct::pencilPath and SelectionOverlayItem already paint
shared PencilPathPresentation body/tail with projection caching and original
width. Publish the owning path from the Envelope facade; add no QML stroke math
or separate renderer. Navigation reprojects the immutable path only. Replace
Selector-only admission and missing owning pencilPath output, retaining explicit
WavePitch and other unsupported gates.

## Original gate, costs and verification

Archive current authoritative C1 input/Envelope/HiddenPencilEdit/fitter,
construction/range storage/history sources and fixture hashes before production.
Use dedicated pencil-* namespace/env/tag and persistent original identities;
leave sealed membership/group/drag capsules untouched. Reuse primary V1 and a
compact actual path/fitter/role sidecar. Seed/read the real AutoModeller random
state through the existing test pattern; never substitute a test fitter oracle.

Two cohesive source cases initially cover Edit with two moves/up/inverse in both
realtime modes and actual linked/reversed/Loop/Sustain behavior; Create uses real
Cello shared-owner range and SimpleBass marker replacement, two moves, fitted
output, actual queued roles and undo/redo. Preserve prior Delay once and a raw
release coordinate different from the last drag. Characterize one actual no-op/
vertical case; add Empty/one-cube fallback only if needed by the named normal
recipe. A real tool transition can expose the legacy held behavior, but do not
invent a source quiet-release hook. Repeat and seal before native acceptance.

Down starts only a lease/lazy inverse, without cloning Mesh, serializing or
preparing unrelated resources. Edit movement costs prepared intercepts I plus
touched target work and bounded path publication, with original local/canonical
refresh intent. Create movement only appends/publishes bounded path: zero fitting,
topology or DSP. Physical Create up fits once and retains O(removed+added)
structural state plus required local render work. Count genuine bounded shared
construction copies, as in membership, and zero new motion/replay Mesh/owner
copies, persistence and unrelated Guide preparation. Compare deterministic
phase vectors with zero/four unrelated real Guide layers. No asymptotic increase
or per-move identity rebuild is allowed.

Before completion: strict original/native values/topology/raw/owning path and
visible ink, two updates/up/inverse, marker independence and complete history;
quiet focus/tool/load and stale release; Time/Guide/Envelope regressions and
actual production-size app capture. Reread production diff, responsibilities,
file sizes, callback fences and style; inspect scalar math in hot loops and
whitespace. Commit the coherent visible slice and continue chooser and inventory.
No completed-slice or full-parity claim is made at this gate.

## Verified checkpoint

Original proof covers 122 phases / 366 files across eight configurations:
linked/reversed/marked/no-op/tool-transition Edit and seeded fitted/marked/tool-
transition Create. First run passes 2 cases / 6,282 assertions; repeat and
post-shared-selection extraction each pass 2 / 6,648. All files remain byte-exact.
Both original runs and the post-extraction run report seven leaked VertCube
objects and a teardown assertion after passing numeric checks. This open original
lifetime finding is recorded in ui-bugs; native replacement storage has its
existing owning inverse. No assertion-clean original teardown claim is made.

TimePencil and its fixed dimensions are deleted. One MeshPencil serves Time and
Envelope; fitted append invokes the existing full-Time adjustment. Input owns
the sole physical receipt and neutral child. Controller borrows State/Topology/
MeshPencil and delegates source phases; it owns no readiness, path algorithm,
receipt or inverse. State shares coordinate replay for both coordinate owners.
The existing selection overlay paints the owning immutable path. MeshPencil
centralizes prepareLocal=requested||recorded while retaining original release
intent separately, deleting that repeated decision from both callers.

Physical Create captures only original selected-owner pointer identities before
safe storage retirement, then uses the same shared marker inspection after
replacement. The local capture is fenced before use and never restores global
selection. markerSelectionOwnerCopies counts this bounded commit cost. C1's
queued Cube phase removes retired owner links later than the native safe write;
all final owner links remain exact. Replay comparisons consume the captured
release action receipt, since the current UndoManager transaction after replay
cannot identify queued roles. Original marker loss on removal/undo is retained.

Strict native proof passes 3 / 125,974: exact six-value vertices, topology and
owner order, real seeded fitted output, full-Time faces, raw/source output,
owning paths, marker independence, last-drag endpoint semantics, vertical no-op
and complete inverse/replay. Original second Edit segments advance path/current
without net writes; first moves and physical endpoints provide actual writes.
Routed Qt recipes separately prove two net-changing held Edit moves. Quiet
Edit-retain/Create-discard remains the native capture contract, explicitly
qualified from C1's absent focus/capture-loss hook.

The cost case passes 1 / 3,926 over zero/four unrelated real Guide layers and six
phases for both actions. Create down/movement performs zero fitting, topology,
DSP or identity rebuilding. Release fits once and counts actual bounded shared
construction and marker-owner capture. Movement/replay copies no vertices or
owners; deep Mesh copies, persistence and unrelated Guide preparation stay zero.
Edit retains prepared-intercept/touched-target work and a minimal scalar inverse.

Routed Pencil passes 5 checks; existing Envelope points 15, controls 9, Guide
input 20 and Time input 36, all with zero failures/skips. Broad native models
pass 72 / 7,335,131; Time creation/deletion/Pencil regressions pass
18 / 4,447,979. Rendering passes 12 / 67,466 through xcb/OpenGL with zero skips;
both shipped native presentation boundaries pass. The first offscreen renderer
attempt failed two GPU preconditions under Software and is retained separately.
Broad collision-pressure recipes emit the already documented
MeshVertexMovement.cpp:205 assertion; focused Pencil and actual routed UI do not.

Shared canvas usage hints now refresh on coordinate-only feedback inside an
already hovered plot, preserving text, priority and supplied domain hints without
synthetic hover/re-hit. Actual app capture native-final.png is 1920x1016; the
full app, preview ink, fitted envelope and marked edit crops were inspected.
Audio output starts. All four requested build targets pass in standalone-debug
with GCC 11 / Qt 6.5.3 and --parallel 6.

## Final architecture and style review

Input is 829 lines (+44), a reviewed bounded exception. Its one physical lifetime
owns classification, admission, focus/trailing-hit order, dispatch and retirement.
Math, fitting, topology, rasterizer, readiness and source phases stay with typed
collaborators. No further source-phase bodies may be appended without another
review. If it grows, extract complete Point drag/finish source orchestration
(about 100 lines) into a typed controller borrowing State/MeshPointDrag, retaining
first-touch/reentrant/quiet proofs; a line-count shuffle is not accepted.

Other measured sizes (cpp/header): Controller 122/34, MeshPencil 200/111 replacing
203/108, Source 613/151, State 412/132, Topology 170/45, Marker 235/89. Time editor
stays 1,141 lines with no net growth; this slice only changes the neutral type,
constructor dimensions and delegates its completion decision. No new source-family
switch or second gesture owner appears. Production diff was reread for ownership,
callback fences, responsibility separation and style. No added scalar std::math
hot-loop calls; git diff --check passes. Architecture audit reports the same
22 pre-existing Cycle V2 size triggers. clang-tidy is unavailable on this host.
Continue with the Envelope chooser and remaining visible inventory.
