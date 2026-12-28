# Cycle v1 Time editor ownership

Status: behavior-preserving extraction implemented and verified in `a4bd87b3`.
No staged point publication or new editing feature is part of this slice.
Baseline: `a36d5775`; `TimePointEditor.cpp` 1,204 lines,
`TimePointSelection.cpp` 235 lines. Existing Time interaction, membership, scalar,
Guide, retained-paint and full original-source tests remain the semantic authority.

## Authority and current responsibilities

The original `Interactor`, `Interactor2D` and `Waveform2D` decide Time interaction
semantics. Native `MeshPointDrag`, `SelectionGesture`, `MeshPointMembership`,
`MeshPencil`, `CurveReshapeGesture` and `PreparedMeshSelection` already reuse their
extracted algorithms. This refactor changes ownership and delegation only.

The baseline parent mixed three boundaries:

- Source identity, admission and detail/rasterizer operations; collision lifetime;
  inspector context capture, publisher ownership and durable coordinate targets.
- Cached prepared selection, owning point geometry/selection/revisions; physical
  pointer feedback, hover/current, selector hit facts, cursor and retained box view.
- Gesture dispatch, history operations, topology sequencing, input receipts,
  source/local/global effect ordering and callback continuation fences.

`TimePointSelection` was an incomplete boundary: it owns the cache and pointer but
also captures source scalar callbacks and history targets while the parent still
owns the source and the paint product. It is deleted, with no compatibility alias.

## End state and interfaces

`TimeAuthoredView` owns `PreparedMeshSelection`, the owning Product and revisions,
physical pointer/retained view, hover/current/near-curve/highlight facts and cached
selection-overlay paint. It takes the existing `SelectionGesture` as a stable
collaborator. Its domain-specific operations bind/retire, adopt geometry, refresh
selection coordinates, locate/hover, classify selector actions and retain/reproject
the existing box. Shared mesh selection and presentation algorithms remain in
`PreparedMeshSelection`, `MeshSelectionGeometry` and presentation owners. The
editor's public Product becomes an alias to this one owning product definition.

`TimeEditSource` owns `TimeGraphicSource`, admitted binding/readiness,
`CollisionDetector` and `VertexScalarContextPublisher`. It references the view's
cache, inspects/adopts the current Time source, revokes readiness without retiring
same-binding scalar contexts, captures durable coordinate targets and prepares
inspector contexts through `SurfaceScalarSources::time`. Its `TimeAccess` source
contract defaults to captured-layer admission; Time uses `RenderRole` to preserve
its original mesh-only preparation admission, role-wide detail restoration and
Target graphic completion route. Both reuse one prepare algorithm and keep each
scalar callback's value-captured provider counters. It supplies Time morph,
link, drag/group capture and raw/detail operations to existing gesture owners.
Source capture and scalar publisher callbacks remain outside toolkit adapters.

`TimePointEditor` retains orchestration: gesture and transaction owners, topology
preflight/completion, history replay, input token and continuation checks, and the
original phase/callback ordering. It composes source and view operations rather
than keeping parallel target/mesh/paint/collision/scalar aliases. Parent
reduction is 254 lines across source/header. The new collaborators own complete
boundaries rather than partial-class dumps or source-family switches.

## Required unchanged contracts

- Selector vertex hit uses the existing integer-rounded local pixel. The box's
  actual `contains` result remains a separate fact from near-curve proximity.
- Cached-current versus trailing locate order, Shift selection, frame preparation,
  focus/selection callbacks and selected-frame retention are unchanged.
- Ready/Empty admit input. A same-binding wait retains owning paint and the exact
  durable scalar context while point-hit admission is false. True layer/preview/
  load/topology retirement clears or revokes the appropriate existing owners.
- Scalar capture reuses `SurfaceScalarSources::time`; no second clamp, collision,
  rasterizer or gain policy is introduced. Captured callbacks retain their source
  and checked storage lifetimes; a current hover is not a durable edit target.
- Detail restoration precedes source/collision destruction. Scalar notification
  retirement keeps its current foreign-callback position; quiet teardown remains
  quiet. Existing operation and pointer-sequence fences remain at callback sites.
- One accepted gesture creates the existing one inverse. Create/delete ordering,
  replay of noncurrent targets, no-move completion and physical release intent
  remain with the existing gesture/membership owners.

## Cost and negative boundaries

Cache/index preparation occurs only at the existing binding/topology/publication
boundaries. Pointer movement reuses existing indices/frames and prepares only the
original required local render product. Navigation and metadata retain numeric
and prepared products. No mesh copies, serialization, second coordinator, extra
DSP preparation, additional selection scans, global source-family registry,
NodeKind switch or generic editor base is allowed. This slice does not alter the
completed numeric cohort, input settlement policy or publication scheduling.

## Deletion and verification

`TimePointSelection.{h,cpp}` and its CMake registration are deleted. Parent-owned
source binding, collider, scalar publisher, pointer/hover/cursor/box paint and
product/revision fields now have their single source/view owner.
Root owns build-manifest changes. Keep public Time editor APIs and operation-count
meaning stable; do not add debug-only getters to satisfy a refactor test.

Before accepting: inspect baseline/after sizes and policy sites; review production
diff, hot loops, style and tidy. Run existing focused Time point/selection/group/
reshape/Pencil/membership/scalar/retained-paint and original-source regressions,
then actual Main Time and linked surface workflows. Record final counts and any
remaining responsibility threshold explicitly. No completion claim until these
checks and the coherent commit are complete.

## Implementation checkpoint

The extraction passes the existing semantic suites and full actual Main checks. Parent sizes are
1,204→976 lines (cpp), 135→109 (header); source and view add 303/107 and 193/114
lines respectively. The 235/100-line TimePointSelection pair is deleted. The
parent remains over the 800-line review threshold because it composes all existing
point/group/reshape/Pencil and topology gestures; those mature owners remain its
stable collaborators. This slice removes source/scalar/collider and owning-paint/
pointer responsibilities instead of moving a gesture switchboard into another
facade. Further gesture orchestration extraction is not a prerequisite for this
behavior-preserving ownership boundary.

Normal retirement still calls scalar retirement before gesture abandonment,
detail restoration, selection retirement, cache clear and collider reset. Await
retains exact scalar/source storage and owning paint. The view's ready paint fact
is installed before scalar prepared callbacks, matching the former parent field.
Parent destruction quietly revokes the source publisher at entry; the child
source destructor is defaulted. The publisher destructor then performs its normal
retirement. This preserves the original two quiet revocations and at most one
retirement notification without an extra child-destructor epoch increment.
Durable coordinate targets retain library/index identity and a shared count only,
so replay does not retain a deleted source/view pointer. Borrowed storage views
remain one-call borrows. The default captured-binding SurfaceScalarSources policy
is unchanged; the explicit RenderRole contract preserves all old Time callbacks.

Static diff/style, self-overlap and hot-loop checks pass. The architecture audit
is in `build/qt-time-editor-ownership-integrated/architecture-audit.log`. The
original wrappers and preparation bodies are deleted; no copied domain algorithm,
new source-family switch, duplicate binding owner or new state registry remains.
Peer review found no source lifetime, scalar count or pointer-order mismatch.

Verification evidence lives in `build/qt-time-editor-ownership-integrated/`:

- `build-final.log`: final Debug build completed for CycleQt, model tests, actual
  view tests and control-rendering tests. The earlier include-order compile failure
  is retained in `build.log`; `build-header-fixes.log` records the successful
  header-corrected build before the final destructor cleanup.
- `focused-first.log`: 38 cases / 6,962 assertions passed; `gestures-surface.log`:
  52 cases / 3,748,442 assertions passed. These retain the existing exact numeric,
  selected/current, history, scalar, lifecycle and operation-count contracts.
- `qt-time-native-segv.log`: full actual Main Time suite passed 36 phases, zero
  failures/skips, 80.8 seconds with libSegFault enabled. `qt-time-full-gdb.log`
  independently passed all 36 in 80.1 seconds and exited normally; the focused
  handles GDB run passed 3 phases and exited normally.
- Two earlier direct native launches (`qt-time-points.log` and
  `qt-time-points-final.log`) ended with exit 139 after 25 passing rows and no
  assertion failure. No crash stack was captured. They remain unclassified;
  successful diagnostic reruns do not establish a Qt or source-owner root cause.
- `rendering-final.log`: 4 cases / 2,079 assertions passed.
  `no-legacy-final.log`: the legacy-frontend exclusion check passed in 8.23 seconds.
- `debug-final.png` / `app-final.log`: actual Debug Acidic1 capture exited 0,
  1920×1016 at DPR1; root visually reviewed it against the earlier application.
- `tidy-verified-final.json`: all four LLVM18 units passed, zero new diagnostics
  after exact moved-site attribution. Two preexisting parent warnings remain
  (the unchanged morph copy and linked-pointer value parameter). Source, view and
  shared scalar policy are warning-free. Final source/header/config hashes are
  stable; the clean factory check is retained with identical dependencies.

`sources.json` records final production hashes/sizes; `manifest.json` links the
verified evidence and preserves the unclassified launch limitation. The coherent
extraction is committed. Staged decoration publication is a separate slice in the
morph performance design; it is not claimed as part of this extraction.
