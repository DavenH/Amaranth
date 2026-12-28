# Spectrum2D point creation and deletion

Status: implemented and verified for the bounded Selector creation/deletion
workflow. The pre-change receipt seals 102 production files at `8a6a9d61`. Fresh
original first/repeat pass 3 cases (79,123 / 79,858 assertions), with all 245 files /
5,343,462 bytes exact. Fixture SHA is
`07c9a56f2e299faf0dd7e93b1ca97653030a9c4d6ed9dfe5938c56e0e420359a`;
the frozen executable SHA is
`474d84ec10ba8977f966b3d5ca39d9b09a48769e551beff001af3f7e3914104b`.
Evidence and precise phase qualifications live in
build/qt-spectrum-point-membership-integrated/manifest.json. Broader Spectrum
keys, 3D topology and full frontend completion remain open.

## Bounded visible workflow and authority

Restore Selector opposite-button cube creation on Magnitude and Phase, two held
point movements, physical up and separate membership/coordinate inverse replay.
Add focused Delete/Backspace and real empty-layer recovery through first/second
cube creation. Preserve collision rejection and continued existing-point dragging.
Keep extrusion, splitting, 3D topology and sample/DrawWave editing gated.

`cycle/src/Inter/SpectrumInter2D.{h,cpp}` overrides neither doCreateVertex nor
eraseSelected. The authorities are `lib/src/Inter/Interactor2D.cpp::doCreateVertex`,
`Interactor.cpp::mouseDown/mouseDrag/mouseUp/addNewCube/eraseSelected`,
`CubeMembershipActions.cpp` and `cycle/src/App/KeyboardInputHandler.cpp`.
Spectrum supplies its existing active-source rule, frequency margin, harmonic
locate side effect and physical-up sparse-mesh audio hook. Its two rasterizers
are noncyclic; do not copy Time's wrapping or Envelope's spanFullTime/marker policy.

Selector classification remains PointListInteraction::selectorAction, including
cached point/box/handle priority, Shift marquee, reshape and right-clear. The
opposite button is not unconditional Create. Real fixtures must find a valid
Create location instead of clearing cached facts to force that classification.

doCreateVertex clears logical selection, calls addNewCube, selects the resulting
current corner and rebuilds frames. MeshCubeConstruction owns empty/one/multiple
intercept recipes, constrained insertion box and eight-corner defaults. Ordinary
point creation uses raw-owner-morph sorted insertion and the existing collider;
it does not use fitted Create's unsorted/no-collision append path. Prepared raw
snapshot, adjusted Scratch-aware interaction morph and raw owner/offset morph
remain distinct inputs. Normalize through MeshVertexMovement unchanged: the
noncyclic Spectrum call performs no wrapping of existing Phase values.

Current C1 CubeMembershipActions already owns insertion/removal and its two
queued preparation roles. Capture synchronous down separately from their actual
drain: Vertex then Cube on perform/redo, Cube then Vertex on undo. Preparation
can clear selection/current before a later locate restores the live hit. First
CreatingVertex movement re-admits current even when the selection button is not
held. A rejected duplicate can therefore drag an existing point and produce only
a coordinate action; rejection alone must not add membership/history/dirty work.
Pin Spectrum's actual result rather than assuming the prior Time trace is its oracle.

## Shared services and missing transport seam

Extend the session-long `cycle-qt/src/domain/SpectrumTopology` narrowly with
create and eraseSelected around its existing MeshPointMembership. That service
already supplies create(Context), eraseSelected(Binding,collider), owning
MeshCubeInsertion/Removal, checked storage, collision rollback and replay counts.
Deletion uses MeshCubeRemovalPlan::selected: every selected owner, orphaned
corners and selected free points. Do not substitute link-filtered targets or the
Pencil range planner. No new construction, collision or removal algorithm is needed.

The missing point-continuation boundary is through SpectrumEditGestures →
SpectrumPointDrag → SurfacePointDrag → MeshPointDrag. Transport the existing
Origin::{Selection,Created,RejectedCreation} and actual post-preparation current
vertex/cube; do not copy MeshPointDrag's pendingCreation/addCurrent/first-touch
state machine into the Spectrum parent. Preserve the retained XY/horizontal/all
frame vectors and their public lifetime. A narrow origin argument on the retained
capture path may share the existing core origin initialization with begin;
setCurrent should delegate to that same numeric owner. The captured original
settled down-cube phase has empty XY/horizontal/all/selected frames in both
domains; Phase current changes between synchronous down and settled preparation.
Native coalesces those queued-down products: existing Before retires frame aliases
before storage writes, retained capture borrows those empty vectors, and actual
post-preparation locate supplies current through the numeric owner. Do not add a
second frame-clearing API or rebuild an intermediate frame batch. C1 synchronous
creation notification packets are not claimed by that coalesced-down comparison;
held movement callbacks and actual settled inspector facts remain exact. Existing Selection
capture, coordinate editor and SurfaceEditEffects defaults must remain unchanged.

SpectrumTopology returns literal created/rejected facts. The parent only routes
press/focus/trailing locate and checked origin/current handoff. Created-origin
completion must not accidentally invoke ordinary zero-move point-click frame/box
reconstruction. Before adding code, measure the current parent (1,002 cpp lines
during Create verification), identify reusable named completion and keep topology
policy in the stable collaborator. Do not add another receipt, resolver, inverse
editor or preparation coordinator to reduce a line-count metric.

The concrete deletion targets are SpectrumPointSelection's unsupported Selector
Create admission/dispatch and SpectrumPointInputItem's missing focused Delete/
Backspace route. Replace them with named service delegation. Existing capture
wrappers gain literal origin/current transport only. There is no remaining C1
construction/removal body to extract: both hosts already use the shared cores.

The scoped transport review identifies trailing Origin=Selection on the retained
capture chain and quiet setCurrent/creationOrigin delegates as sufficient. Move
the existing pendingCreation/creationOrigin/requestedPreparation initialization
into MeshPointDrag's one private capture operation, shared by begin and retained
capture. The creation-origin fact lasts for the whole receipt: bypass Spectrum's
selection-button movement gate throughout it, and exclude ordinary point-click
release reconstruction. The queued-down phase supplies actual admitted current
through setCurrent without frame or DSP preparation. No parent pending-creation
state machine is needed. This remains a plan until the fresh reference gate.

SurfacePointDrag currently gates release effects on wasMoved and ignores the
numeric completion's creationOrigin/releaseIntent. Characterize zero-move Create
before changing that boundary; do not seed effects from accumulated preparation
flags and silently alter proven Selection release behavior. Origin/current
transport is O(1), retained down preflight scans only its frame batch, and first
creation re-admission keeps the existing linked-frame preparation cost.

## Lifecycle, preparation and history

Reuse Create's current Before/detach/PostStorage protocol. Finish accepted held
coordinate input before Delete, capture its binding first, then recheck the
parent Continuation/source after callbacks. Retire inspector and prepared frame
aliases outside storage exclusion; quiet detachment retires collider/opposite
borrows and PostStorage reindexes only the matching cache. Never change a layer
slot stamp for in-place membership or invalidate older point/Pencil inverses.

Reuse one existing source-effects completion path and its target replay helper;
do not prepare both in SpectrumTopology and the parent. A successful creation
needs the original queued-down source phase before the first held movement.
That phase's local adoption can clear selection, so pass the actual re-located
current into the captured creation continuation. Further movement uses the
existing point numeric/source effects. Physical up alone invokes
SpectrumGraphicSource::completeSelectionRelease; quiet completion and Delete do
not synthesize that hook. Independent original traces decide exact raw/detail/
canonical phase counts; listener hooks do not count direct performUpdate work.

Keep membership replay ahead of coordinate replay through prepareTargetReplay.
Current-target completion adopts fresh geometry before any authorized forward
relocation; replacement/removal inverse completion retains safety-cleared aliases. Ordinary
cube inverse follows C1's Cube-before-Vertex preparation order: first locate with
new live-storage admission against the retained old raw snapshot, then prepare new
raw without relocating again. Removal's Vertex preparation clears current/frame
borrows a second time while retaining the cached intercept/free indices. Fitted
Pencil replacement keeps its separately proven inverse route. The membership
owner publishes a literal replacement fact from its concrete delta type; there
is no copied hit-selection, collision or pointer-repair algorithm. Deletion also
resets final box/highlight as C1 eraseSelected does. Noncurrent replay refreshes
the durable captured source without changing current layer, inspector or box.
Use the existing typed topology completion receipt, not a blanket adopt/locate rule.
Preserve prior Delay, point and fitted-Create rows. Quiet tool/domain/layer/save
completion retains accepted coordinate edits; load retires borrows before storage
and clears document history. A late old up cannot finish a successor or recreate
an action after deletion. Failed packet admission remains atomic and consumes
only an obsolete inverse row rather than clearing unrelated history.

## Keys, costs and independent gate

KeyboardInputHandler maps Delete/Backspace to focused nonempty eraseSelected;
its final editedSomething flag also sets the original untracked-dirty latch.
Retain the existing native action-owned dirty qualification used by Time rather
than adding that permanent latch. A is Deselect All, not Select All. Escape exits
the tour or calls focused deselectAll(true); it does not inherently inverse-cancel
the held action. Spectrum now routes 4/5 and focused Delete/Backspace. Any A/Escape
addition must be an explicit focused source command preserving held continuation,
text-input/modifier guards and stale receipts, not a claim of universal key parity.

Down costs original O(intercepts + local insertion/storage/collision) with eight
new points; structural reindex/render work stays at that boundary. The inverse
owns those points/cube and actual normalization fields, not a mesh snapshot.
Held movement retains existing O(affected frames + required local render) costs,
with zero membership reconstruction. Delete/replay may scan selected owner edges
and required local storage/compaction; unrelated Guides/history must not affect
counts. Use actual membership, frame/collider, copy/serialization and source counts.

Seal source/fixture hashes and executable at the Create commit `8a6a9d61`. Reuse
unchanged OriginalSpectrumTrace writers and a small factual topology sidecar with
safe ForeignCache observations. Two or three cohesive original cases should cover
accepted Mag/Phase creation with two moves/two undo-redo rows, real collision
rejection with held continuation, selected deletion/held-delete old-up, and a real
empty source's first/second cube recovery. Use actual KeyboardInputHandler focus
for keys and real app layer commands, fixed source/morph/seed/EQ context and exact
storage IDs/order/owners/guide fields, current/frame/box facts, raw/paint/opposite
and displayed-column data. Record distinct sync/action boundaries; do not force
owner cleanup or clear legacy aliases to satisfy a diagnostic writer.

Require isolated first/repeat equality before production GO. Then prove native
numeric/storage parity, prior-history replay, inspector/opposite alias safety,
callback retirement, operation-count scaling, existing Create/Edit/point/group
regressions and actual Main creation/Delete/recovery at DPR1/2. Review architecture,
style and completion/deletion targets before marking implemented or committing.

## Responsibility review and completed refactor

Baseline SpectrumPointSelection is 1,002 cpp/116 header lines. Its input receipt
and ordered press/move/up routing are cohesive, but source readiness, epoch
admission, scalar facets and source preparation callbacks are separate ownership.
After the behavior passed, those responsibilities moved together into
SpectrumEditSource; remove the parent source epoch and full resolver policy,
prepareScalar/editSource/captureContext bodies and corresponding graphics,
prepared, collider, ready and scalar storage. Keep input serial/token and
Continuation in the parent, and preparation/effect decisions in SurfaceEditEffects.
The child receives only existing local-adoption, owning-paint publication, opposite
and completion callouts. It must guard callbacks with one source epoch and
translate no numeric/topology behavior. Reuse the already-existing
SurfaceScalarSources Spectrum limits/captions/detail/gain policy through a neutral
VertexScalarSource record rather than depending on the 3D client. Measure actual
parent reduction and source decision sites; a callback dump does not satisfy this
plan. No production changes precede the fresh first/repeat reference gate.

## Integration findings

- The public hover borrow is intentionally unavailable during a queued native
  prepared gap. Explicit synchronous movement observations require invalid
  borrow/control admission while keeping owning current paint, frame IDs, raw
  data, morphs and canonical columns exact. Settled observations require valid
  admission and exact live storage identity. Do not expose borrows through gaps
  merely to satisfy a test.
- Direct Delete uses the existing completing phase through checked source
  preparation. GDB proved that otherwise its own idle adopt advances the parent
  serial (13 to 14) and reports failure after successfully deleting. Guard phase
  cleanup by the original receipt, including history invalidation; a successor
  press initializes its own completion mode. No readiness relaxation is needed.
- Reset the cached box only after direct Delete's checked preparation. Replaying
  deletion retains a box made later, as C1 does; semantic removal kind is not
  permission to reset bounds on every adoption.

## Final verification and engineering checklist

1. Technical design: original input, construction, removal, inverse/source phases
   and per-phase costs were identified before production edits. The independent
   first/repeat reference and explicit missing-admission native/QML failures
   preceded implementation. Rejected fixture assumptions remain separately
   archived; no reference writer or original production behavior was changed.
2. Implementation: the existing owning membership, numeric Origin continuation
   and SurfaceEditEffects paths supply the complete visible workflow. Topology
   replay publishes a literal replacement fact from the actual delta type.
3. Refactor: the controller grew 1,002→1,089 for behavior, then shrank to 936 cpp /
   114 header lines. SpectrumEditSource is 291 cpp / 117 header lines. Source
   publication/readiness/epoch/collider/scalar storage and callback assembly leave
   the parent; scalar policy is shared with 3D through VertexScalarSource and
   SurfaceScalarSources. The parent retains physical receipts, ordered gesture
   delegation and topology completion. Its remaining size warrants review before
   further growth; another source-policy switchboard was not introduced.
4. Style: all changed production files were reviewed, diff-check and hot-loop
   scalar-math checks pass. Clang-tidy covers 15 touched cpp files; eight warnings
   in unchanged HEAD lines are recorded as preexisting, with no new diagnostics.
   The architecture audit reports the same 22 unrelated V2 size triggers.
5. Verification: four focused cases / 1,982,767 assertions, 69 related cases /
   29,105,997 and 13 rendering cases / 61,471 pass without skips. Actual Main
   checks two rows (Magnitude normal RT0/default button; Phase minimum RT1/
   alternate button), with five captured workflow states each at DPR1/2. Create,
   two movements, separate replay, held deletion, text-input isolation, first/
   second-cube recovery and Backspace are real user routes. All eleven no-legacy
   checks pass; the actual Cello app starts audio, captures 1920×1016 and exits 0.
6. Continue: the next bounded visible slice is File New/Revert; the migration
   checkpoint and inventory keep remaining source/3D/effect/menu/performance/text
   work explicit. This completes neither Spectrum's universal keys nor the app.
