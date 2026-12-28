# Spectrum2D fitted Pencil Create

Status: implemented and verified for fitted Pencil Create in Magnitude and Phase.
Spectrum Pencil Edit is committed as `d4ca39fe`. The pre-change
receipt seals 90 production sources at this baseline in
build/qt-spectrum-pencil-create-integrated/c1-source-before/receipt.json. Seal a
fresh original first/repeat capture before changing production code.

## Visible scope and authority

Enable the opposite Pencil button for fitted Create on Magnitude and Phase,
including held path paint, two moves, physical release elsewhere, one structural
inverse and undo/redo. Reuse `PencilInteraction::action` for SelectWithRight.
Point/cube creation, Delete/Backspace, 3D topology and sample/DrawWave remain gated.

Original authority:

- `lib/src/Inter/Interactor.cpp`: mouseDown/mouseDrag/mouseUp,
  doDragPaintTool and doMouseUpPencil (1093). Physical up appends the last drag
  pointer, then commits; it does not use the new release position.
- `lib/src/Inter/Interactor2D.cpp`: commitPath (111), removeLinesInRange (236).
  Create invokes the persistent AutoModeller once with `(path, 1.f, false)`.
  Fewer than two fitted points return without mutation. The hidden branch uses
  UndoableMeshProcess plus suspended addNewCube calls.
- `lib/src/Inter/Interactor.cpp`: addNewCube (1556). Construction, normalization
  and insertion already delegate to shared cores. Suspended additions append
  at the end and skip ordinary sorted insertion and collision validation.
- `cycle/src/Inter/SpectrumInter2D.cpp`: no Create/Pencil override or special
  added-cube adjustment. It supplies the existing active-source rule and
  doExtraMouseUp sparse-mesh audio-enablement hook. Spect and Phase rasterizers
  are noncyclic (`cycle/src/App/CycleEngineBootstrap.cpp`, 213–214).

Range selection is the original `[first fitted x, last fitted x)` rule evaluated
at adjusted interaction morph. Removal retains shared points and removes only
corners that had one owner before detachment. Every fitted cube uses the same
retained pre-removal snapshot, in fitter-returned order, against the progressively
changing live mesh. Each append normalizes that live mesh. Do not sort the fitted
result, synthesize reversed-range behavior, collision-check each fitted cube or
build all cubes independently against the initial mesh. Original event/source
phases still need the fresh gate; Time's fitted counts are not Spectrum oracles.

## Existing reuse and ownership

`cycle-qt/src/domain/MeshPencil.{h,cpp}` already owns Create path capture, persistent
AutoModeller, final endpoint and capture-loss discard. Its CommitCreate callback
receives the captured binding, fitted vector, owning SnapshotView and adjusted
morph. It closes its old reservation/path before calling out. Inject the callback
into the existing long-lived SpectrumEditGestures child, and pass the shared
Pencil action at capture; retain its one coordinate editor/effects owner.

`MeshPointMembership::replaceRange` (353) already composes
MeshCubeRemovalPlan::range, MeshCubeRemoval, MeshCubeConstruction::point,
MeshCubeInsertion and MeshCubeReplacement. These own ordered storage/inverses,
staged normalization rollback and absent-resource lifetime without cloning Mesh.
Use Spectrum dimensions and no Envelope marker/added-cube adjustment callback.
Do not copy Time's fitted loop or EnvelopeTopology's source-family semantics.

Add a session-long `SpectrumTopology` for the membership command, structural
alias retirement, index reconciliation and membership replay receipt. Its narrow
entry is replacePencilRange(binding, fitted, snapshot, morph, stillCurrent), with
operationCounts and replay consumption. It borrows the existing prepared cache
and authored view; it does not own input tokens, a second checked resolver,
another coordinate editor or another source-effects coordinator. History actions
retain the membership owner, so mode/layer changes must not reconstruct it.
Expose the existing MeshPointMembership::Counts through the established typed
domain diagnostics and facade operationCounts. Actual Create can replace two
cubes with two different cubes, so storage size alone does not prove membership;
require one replacement plus changed authored geometry, and exact inverse replay.

SpectrumPointSelection is 930 cpp lines; SpectrumEditGestures is 270/107 and
MeshPointMembership is 416/136 at this baseline. Parent additions must be named
command/receipt delegation, not construction, owner loops or a new callback
switchboard. SpectrumAuthoredView remains the owning paint/depth boundary,
PreparedMeshSelection the sole ID/frame cache, and existing source resolver the
sole admission boundary. Measure final responsibility removal/growth explicitly.

## Lock, completion and lifetime seam

Create finish must run outside SpectrumEditGestures' outer audio write lock.
That existing lock remains for Edit endpoint writes. Fitting and foreign
retirement callbacks require no lock; MeshPointMembership already locks quiet
planning/writes. The existing EnvelopePencilController::finish demonstrates this
distinction, without making Envelope its policy owner.

Before mutation retire inspector aliases and notify the existing
SurfaceAuthoring::beforeTopology(target) boundary outside the write gate; recheck
the operation, captured input/source and target after every callback. During
quiet detachment use SurfaceAuthoring::detaching(target,cubes,vertices), retire
collider aliases and reconcile the prepared cache's indices in place. Do not
replace the LayerTarget stamp or invalidate older coordinate inverses merely
because membership changed. Retain the old snapshot through all append recipes.

Keep one completion path: the Create callback applies/records quiet membership
and reconciles storage; the existing SurfaceEditEffects release path then owns
raw preparation, local owning-product adoption, opposite refresh and queued
canonical publication. Do not also prepare in the membership callback. Consume
the membership replay receipt before coordinate replay, routing selected-source
local preparation and durable noncurrent target refresh through the same existing
source boundary. Preserve the physical sparse-mesh hook before release refresh;
quiet capture/tool/domain/save completion discards Create without fitting/hook.

Extract `SurfaceEditEffects::prepareTargetReplay(const LayerTarget&, Source,
unprepared)` from its existing prepareReplay body after coordinate validation.
The coordinate wrapper keeps its binding/resolve checks, then delegates. A
successful membership replay supplies its checked Binding target directly, even
when its mesh contains no vertices; never manufacture a coordinate Target.
The target helper preserves the existing same-target/current-source decision,
pending flush and Event guards, raw → local → publish(true,true) sequence. A
noncurrent receipt invokes only the existing target-qualified unprepared callback;
it does not select a layer, bind a replacement, run opposite/physical-up hooks or
touch an arbitrary vertex. Keep this body in one effects owner. Parent consumes
membership before coordinate replay and retains the only checked source resolver.

For the cache belonging to the written Binding, pre-mutation clearInteraction
retires current pointers and frames while preserving sticky numeric indices;
the quiet PostStorage callback calls only indexStorage. Mesh::validate rebuilds
owners without changing storage order, so the existing callback order is safe.
Do not copy geometry from the old snapshot or notify observers there. The later
raw preparation produces the new snapshot; existing local adoption then copies
geometry/depth and publishes frames/context through the checked parent. Hidden
target replay does not clear or reindex another currently displayed cache.

MeshPencil pins the finish snapshot/morph before callout. After a reentrant
load/tool/source callback, an old request must not access replaced storage or
clear a successor receipt/path. Public notifications remain under existing
Session publication scopes and outside quiet storage exclusions. Atomic inverse
conflicts consume only the conflicting row, preserving older unrelated history,
as already implemented by MeshPointMembership.

## Complexity and fresh reference gate

Down keeps existing cached-frame/focus/trailing-locate work plus an empty path
reservation. Each held Create update performs bounded path append/owning preview
work, with no fitting, topology scan, raw/canonical preparation or Guide work.
Up fits once, scans the local range, compacts affected membership and performs the
original per-append normalization; this may scale with fitted count times the
changing local cube count. Required local/source rendering is additional. Undo
and redo use owning deltas, not serialization or a whole-mesh snapshot. Scaling
unrelated Guide geometry/history must not change those counts.

Use a new small original fixture at `d4ca39fe` with unchanged
Support/OriginalSpectrumTrace writers. Pin real Cello setup, selected source,
persistent fitter seed713 through the existing private-member technique, raw and
adjusted morph roles, real buttons, two moves and release elsewhere. Two cohesive
cases should cover Mag/Phase and RT0/1 through representative forward/reverse,
zero-span and repeated-X recipes, rather than a full cross product. Record exact
path/fitted order, owning geometry/owners/guide fields, displayed source column,
raw/paint/opposite facts, actual preparation/detail/history/dirty phases and two
undo/redo cycles with a prior Delay row. Preserve explicit ForeignCache encoding
for unavailable opposite legacy aliases; do not clear them to satisfy a writer.

Freeze source/fixture hashes, old executable and all payloads; require isolated
first/repeat byte equality before production GO. Record real legacy leaks or
owner-cleanup differences separately without inventing a failure or weakening
defined numeric comparisons. AutoModeller normally uses wall-clock seeding:
strict native fitter/storage proof uses a concrete MeshPencil with private seed
access and real membership/source collaborators, as Time already does. Do not
expand the parent's PIMPL or add a production test hook to inject the seed.
Then prove integrated unseeded routing/lifetime/conflict behavior, operation counts, existing
Edit/point/Curve/group regressions and real Main path/Create/inverse at DPR1/2.
Review style/responsibilities, complete the documented deletion targets and
update status only after the bounded visible workflow is verified and committed.

## Final responsibility and style review

SpectrumPointSelection grows 930→1,002 cpp / 111→116 header lines. The added
responsibilities are checked topology retirement, one command callback, first-fresh
completion routing and membership-before-coordinate replay. It contains no fitting,
construction, owner traversal, normalization or storage algorithm. It remains above
the 800-line review trigger as the sole spectral source/inspector/input orchestrator;
the separate responsibilities actually live in the existing numeric children and
new SpectrumTopology (68/50). No second source resolver or effects coordinator was
introduced. Topology owns quiet membership/inverse, matching-cache indexing and a
typed completion plus retained old SnapshotView until fresh preparation.

SpectrumAuthoredView grows 188→196 cpp / 118→119 header lines for quiet retained-
position location only. SpectrumEditGestures is 281/113, SpectrumPointDrag 92/60,
and SurfaceEditEffects 248/112. One shared inverse/effects owner remains. PointDrag
owns one three-vector clearing site, guarded against an active borrower; this
retires cached single frames without abandoning Pencil effects or refreshing bounds.
Session grows 1,413→1,421 solely to wire the existing SurfaceAuthoring before/detach
boundaries. MeshPencil grows 209→210 for the retained external-history reference
across a destructive accepted callback. No client-family switches, replacement
numeric algorithm or extra preparation policy site were added.

Independent lifecycle review is clear. Targeted clang-tidy covered eight touched
units; two unnecessary morph copies were replaced with const-reference transport
into the owning membership packet, with corrected units rechecked. Hot-loop review
finds no added scalar std::<math> or local DSP loop. git diff --check is clean.
Architecture audit retains 22 existing Cycle V2 size triggers in 560 files; this
slice changes no Cycle V2 production source. Temporary diagnostic scaffold was
removed from the original fixture before the accepted gate.

## Current checkpoint

The bounded fitted Create workflow is implemented and verified; the frontend and
Spectrum point/cube creation/deletion remain incomplete. Independent original
first/repeat gates pass 351,580 / 352,138 assertions in one case: four scenarios,
74 phases, 186 files and 10,245,866 byte-identical bytes. Ninety production files
were sealed at d4ca39fe. No original production source or existing trace writer
changed. Accepted fixture SHA:
cec3e4233cce15038fb17c91a45ca4c15a5609c548db0a76be77dc6b9fe4aafd.
The old executable, hashes, runner, rejected observations and manifest are under
build/qt-spectrum-pencil-create-integrated.

Native admission RED passed real preceding point/Delay setup and failed only two
Create token-zero admissions (32 assertions). Actual-Main RED failed the four
expected both-button checks. Final focused native coverage passes five cases /
3,270,232 assertions without skips: seeded fitter/order/mesh/owners/Guide/raw/morph/
column and two replays; fixed work with 0/8 unrelated Guide layers and prior Delay
rows; unseeded input/history/quiet lifecycle; hidden-domain membership replay that
leaves the displayed mesh and domain unchanged; actual opposite facade/inspector
and subsequent two-move editing; and destructive accepted completion with a retained
successor plus exact structural/coordinate inverse rows.

Related Spectrum Edit/point/Curve/group/selection, Time fitted Create, Envelope
Pencil and 3D point checks pass 50 cases / 23,677,954 assertions without skips.
Rendering passes 13 / 61,471; all eleven no-legacy checks pass. Actual Main passes
six phases at each DPR1/2, covering both tools/domains, normal/minimum layout,
real toolbar and 4/5, two strictly counted movements, quiet owning gold/blue preview,
one fit/replacement/inverse at release elsewhere and exact undo/redo. Production-
size held and completed captures were visually reviewed. Actual Cello app capture
checks real audio output and normal exit separately from the model fixtures.

Original observation qualifications remain explicit. Created physical-up owners
can reference removed cubes until genuine vector-action validation. Release-sync/UI
therefore preserve exact V2 raw/owner/current facts; full unchanged traces resume at
release-actions. Bare undo/redo UI can retain a main current outside restored
storage. Capture those V2 facts, then send a separately named real hover and assert
identical storage, values and raw Snapshot identity before full trace capture.
There is no manual validate/clear, filtered owner list, new producer or relabeled
observation. Rejected captures/GDB diagnoses and original vector-history leaks are
tracked in ui-bugs.md. The reverse Phase route's existing 1,024-point cap remains
literal. Required construction owner copies match C1 exactly (6,632 for that path);
down/movement remain copy-free, with no Mesh snapshots or serialization. Reference
column checks use the C1 displayed ordinal, not an invented transport equivalence.

Fixture repairs preserve real contracts: cumulative history-entry telemetry does
not reset when live undo rows clear on load; public canUndo/canRedo prove that
retirement. A near-curve click does not select until its actual movement phase, so
the post-replay inspector check completes two real moves. The opposite check composes
the real SurfaceOverlayModel. No production behavior was added to satisfy incorrect
fixture expectations. Existing temporary-home/pipeline-cache and extra-input
automation findings remain open; runtime fixtures are serialized.

Evidence logs: build/spectrum-pencil-create-model-final.log,
build/spectrum-pencil-create-related-model-regressions.log,
build/spectrum-pencil-create-view-dpr{1,2}-first.log,
build/spectrum-pencil-create-rendering-regressions.log and
build/spectrum-pencil-create-actual-app.log. Continue point/cube creation/deletion
through the shared membership and creation-origin transport, then the remaining
frontend inventory. No full-Spectrum or full-frontend completion is claimed.
