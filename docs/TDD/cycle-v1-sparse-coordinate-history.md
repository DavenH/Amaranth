# Shared sparse coordinate gesture history

Status: implemented and verified in both C1 and Qt.

## Authority and boundary

The user explicitly requested the coordinate-history follow-up identified by
`cycle-v1-shared-editor-commands.md`. Extract the existing Qt
VertexCoordinateEdits numerical accumulator into one shared
VertexCoordinateChange used by both C1 and Qt. Keep VertexValueEdit composition,
VertexValueBatch atomic application, mature movement/selection/Pencil algorithms
and EnvelopeMarkerEditing synchronization authoritative. Do not copy them into
either history adapter or replace them with snapshots.

The common owner holds only affected point identities and scalar before/after
deltas. It owns dimension validation, ordered alias composition, first-before /
last-after accumulation, net-zero detection and checked all-or-nothing replay.
It retains no Mesh, owner lists, source callbacks, toolkit, document or history
manager. Callers must admit every raw point identity before reading/applying an
inverse. Qt retains its checked Target/binding/retirement and SessionHistory
transport; C1 retains captureMeshMembershipTarget, source preparation,
ResponsiveUndoableAction scheduling and its original gesture start boundaries.

## Write-site enrollment

Keep C1's existing starts: Pencil Edit down, first vertex movement and first
corner movement. Create/Axe continuation starts its separate coordinate gesture
only after membership has its own inverse. Commit at release, including Pencil's
last release segment, or before Erase. Packet adoption must not auto-start a
gesture or create an undo row for unrelated commands.

- Interactor vertex movement adopts the whole MeshVertexMovement packet,
  including collision refinement/rollback and off-selection phase normalization.
- Corner movement adopts MeshSelectionTransform's packet.
- Interactor2D hidden Pencil Edit adopts PencilInteraction::hiddenEdit's packet;
  flat Edit applies one VertexValueBatch built from the existing proposals.
- Envelope synchronization uses the existing optional packet output from
  EnvelopeMarkerEditing::synchronize. Adopt its changed Amp/Curve writes after
  the primary packet, including unselected Loop/Sustain corners and repeated
  aliases. Preserve synchronization after rejected or unchanged primary motion.

Adopt successful writes before observers/publication. The C1 gesture-history
adapter owns the complete rejection sequence: restore the exact rejected packet
once, clear that capture and quietly stop only its captured-current source's
transient action/frames. Callers only gate subsequent feedback; they must not
inverse it again. The common core and Qt retain their existing rejected-packet
contract, leaving restoration with their callers. This removes parallel C1
rollback/stop policy from Interactor, Pencil and Envelope wrappers.

Pending target retirement clears the
capture quietly before detachment; it must not dereference removed points or
perform history/publication from a MeshBeforeDetaching hook. Source replacement
also fences adoption/commit through the captured target. Replay restores the
recorded implicit values and then performs original source preparation; it must
not rerun implicit synchronization.

Direct reshape never starts C1's transform, and Qt's reshape intentionally has no
coordinate undo action. Marker buttons, scalar completion, standalone phase
shift, legacy merge/glue and new-object initialization retain their existing
no-start/no-undo policies. Creation normalization already belongs to membership
history and must not be captured twice. E3 canvas does not run E2 implicit sync;
its actual storage target is the E2 envelope group, not the logical selection
group.

## Curve and conflict semantics

C1's original Vertex::operator== compares Time through Blue, ignoring Curve.
Use that same field mask to decide whether a gesture creates a row, while
retaining secondary Curve deltas in any qualifying coordinate inverse. Qt
retains its existing all-coordinate commit predicate. A pure Curve change must
not acquire a C1 row by moving into the shared owner.

The old C1 action copied all Vertex values and owner lists back, potentially
overwriting unrelated/no-undo changes. The new action restores only its admitted
scalar deltas and rejects an expected-value conflict atomically, as the existing
Qt algorithm does. It never restores topology owners. Record this as the intended
affected-only inverse correction, not unchanged whole-snapshot behavior. Keep
retired-row and conflict delivery policy explicit in the toolkit history adapter.

## Cost and admission

Baseline C1 start copies V complete Vertices and their owners; commit copies V
after values, compares V, and copies both arrays into the action. Replay assigns
V complete Vertices. The new start captures only source facts in O(1). Each
update stores/composes only the gesture's affected scalars and the emitted
packet; no model clone, serialization, owner copy or mesh-wide history lookup
is allowed on movement. Core work is O(G + W), matching Qt's existing checked
sparse composition, where G is coordinates enrolled in this gesture and W is
the emitted batch. The existing numeric algorithms retain their costs: moved
frames plus bounded collision refinement, original wrapping cube normalization,
selected corner frames, or Pencil's original point/intercept scan.

C1 has no reusable prepared point-to-ordinal cache. At commit, one pointer-only
mesh pass matches an O(G) affected map to retain only affected {ordinal, pointer}
admission facts. This is O(V + G), within the original O(V) commit boundary, and
does not retain/copy unrelated point values or pointers. Replay then validates
the captured mesh and those O(G) ordinals before dereferencing the common
inverse. Do not turn this into a per-movement scan or introduce a global Vertex
registry. A future canonical prepared point index could remove the remaining
commit admission pass; that is not required to remove the whole-value snapshots.

## Deletion and verification

Delete C1's beforeVerts/afterVerts and TransformVerticesAction whole-Vertex
storage/assignment loops. Delete Qt's local initialDeltas, composeInto,
collapse/merge-applied, packet construction and numeric replay logic after the
shared owner is used. Source/history/lifetime adapters must remain narrow.
Inspect production sizes, policy sites and modified hot loops after behavior
works; no file move or second unused accumulator counts as completion.

Keep the eight existing headless coordinate inverse cases and focused shared
movement/selection/Envelope algorithm cases. Add only a small shared numeric
contract for sparse accumulation, atomic conflict, field-mask eligibility and
unrelated-data operation counts. Do not recreate UI/model/pixel suites, launch
apps routinely or run broad matrices. Build both consumers, review/style check
and commit the coherent migration, then inspect remaining deletion targets.

## Source and responsibility review

Both callers use VertexCoordinateChange. Qt's local initial-delta construction,
alias collapse/composition/merge, packet validation/application and numerical
changed predicate are deleted. C1's before/after Vertex vectors, whole-Vertex
action writes and unused singular TransformVertexAction are deleted. No source
copies or restores owner arrays for coordinate history.

The refactor pass puts C1's complete failed-adoption lifecycle behind its
existing VertexTransformUndo: inverse once, clear capture, quiet-stop only the
captured-current source. All five callers lose their duplicate inverse branches;
Interactor loses the stop method and retirement before/after policy. Its public
entry is now one delegation. No-pending writes remain untouched. Detachment only
retires capture/aliases and never inverses values or publishes.

C1 retired rows still consume without writing retired points and retain original
responsive feedback. Live scalar conflicts reject atomically. Source preparation
follows a successful write and precedes responsive extra work, as originally;
the action owns the callback across callout and uses a WeakReference to avoid
subsequent access if preparation retires it. No new lock framework or gesture
state machine is introduced.

Before/after physical source lines against `c14f00b6`:

| Owner | Before h/cpp | After h/cpp |
| --- | ---: | ---: |
| Shared VertexCoordinateChange | 0/0 | 52/219 |
| Qt VertexCoordinateEdits | 109/411 | 97/259 |
| C1 VertexTransformUndo | 28/74 | 37/137 |
| C1 UndoableActions | 263/339 | 261/362 |
| C1 Interactor | 272/1602 | 275/1603 |

Interactor2D is 381 -> 386 lines; EnvelopeInter2D is 720 -> 728. Qt production
shrinks by 164 lines; all affected production, including the new common owner
and C1 admission/lifetime guards, grows by 217. This is a single numeric behavior
owner and deletion of unsafe aggregate inverses, not a net repository line-count
reduction. `build/sparse-coordinate-history/sizes.json` records the exact scope.

The shared unit has only sparse scalar algebra and atomic replay. C1's adapter
owns the original history/source/input lifecycle; Qt's adapter owns its checked
targets and SessionHistory transport. None contains a copied domain algorithm,
node/source-family switchboard or second DSP/preparation path. The large original
Interactor retains input routing, source-context assembly and toolkit refresh;
its only net new implementation line is retirement delegation. This is not a
claim that the legacy class has been fully decomposed. Stable numerical
collaborators remain MeshVertexMovement, MeshSelectionTransform, PencilInteraction
and EnvelopeMarkerEditing. No Cycle V2 production code is changed.

## Verification checkpoint

Both Debug and Release apps build with stable source/SDK inputs; Debug also
builds the two headless targets. The ten focused common coordinate/movement/selection/Pencil algorithm
cases pass 728 assertions; all eight unchanged Qt coordinate cases pass 630.
The two added tests are pure scalar inverse/owner-preservation and Curve-mask
contracts, with no UI, session fixture, preset or display. The existing growth
case still checks equal work with 4,096 unrelated vertices and unrelated history.
The native binary boundary check passes: sharing this core imports no legacy
panel, interaction host, parameter widget or bootstrap into CycleQt.

Shared core and C1 capture implementation pass LLVM 18 clang-tidy without
reported user-code warnings. Changed action code is reviewed; that translation
unit retains four advisories in untouched legacy vector actions (narrowing and
declaration names). Diff whitespace, changed-file style, hot-loop and independent
numeric/host ownership reviews pass. No scalar std math or sample/bin/pixel
loop is introduced. No GUI app, UI suite, profiler or broad test matrix is run.

Current checkpoint: all write sites enrolled, both numeric implementation
deletion targets satisfied, whole-value/owner snapshots removed, and refactor,
style, focused algorithm checks and both app profiles verified. The optional
prepared ordinal-index improvement is recorded in refactors.md; the remaining
pointer-only commit pass does not retain unrelated authored state.

Evidence is under `build/sparse-coordinate-history/`: `debug-verified/receipt.json`
and `release/receipt.json` seal source/SDK inputs; `algorithms.log`,
`coordinate.log`, `native-boundary.log`, `tidy/`, `sizes.json` and
`engineering-review.json` record the focused results and review sequence.
