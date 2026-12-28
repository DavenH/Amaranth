# Spectrum2D existing-point dragging

Status: implemented for existing-point Selector dragging. Independent original,
native capsule/lifecycle/complexity and actual-Main checks pass. Remaining
Spectrum reshape/Pencil/group/topology workflows stay separate and open. Spectrum authored overlays, cached click/Shift selection,
inspector edits and opposite 3D feedback already work. This slice enables the
actual Selector press, two held updates, physical release and coordinate
undo/redo for Magnitude and Phase. It does not enable Create/Delete, Pencil,
Curve reshape, marquee/five handles, sample/DrawWave input or new menu commands.

## Authority and exact event order

`SpectrumInter2D` inherits `Interactor::mouseDown`, `mouseDrag`, `doDragVertex`,
`moveSelectedVerts` and `mouseUp`; it supplies no separate point-movement
algorithm or post-drag synchronization. Reuse `PointListInteraction` for action,
modifiers, snapping and motion; `Mesh2DSelection::prepareMovingFrames` and
`MeshSelectionGeometry::linkedTargets` for ordered frames; and
`MeshVertexMovement::apply` for translation, collision/refinement, rollback,
last-valid coordinates and normalization. Native inverse/history authority stays
`VertexCoordinateEdits` and `SessionHistory`.

Down first converts the rounded local pixel through the current viewport,
clamps visible X with the actual frequency limits and sets current/start world
coordinates. It does **not** assign `lastMouse`. It prepares singleXY,
singleHorz, singleAll and selectedFrame from the cached current hit before
dispatch. Click selection can prepare them again, performs its opposite local
update, and is followed by focus and the trailing locate at the physical press.
The trailing vertex/cube can differ from the frame basis. Preserve that order
and the existing accepted-token callback/reentry checks.

Single-point moving lists are not selectedFrame. Spectrum inherits an empty
sliding-line query; still call the shared frame constructor with an explicit
empty list, original dimensions and adjusted interaction morph. Preserve XY,
horizontal and all-list ordering/aliases, origins and mutable lastValid values.
At the first movement C1 adds the trailing current and rebuilds frames only if
that current is absent from logical selection. An already-selected trailing B
can therefore move through retained A frames. Do not reconstruct from B or from
the complete logical selection on every move.

Every drag event assigns lastMouse from the previous current world point before
inverting the new pointer. Thus the first delta starts at the physical down,
not at the hover pixel or selected vertex. `MeshPointDrag::captureRetained`
already captures that start/previous coordinate and adopts the exact retained
frame lists without opening history. Its first update performs any first-touch
selection callback, then activates the coordinate batch before writes. C1 starts
its transform capture on that first movement. Each later movement uses the last
accepted input position, including zero, clamped and collision attempts.

After a point drag, physical up ignores its event coordinates, commits the
transform, skips click-style frame/focus/box reconstruction, invokes
`SpectrumGraphicSource::completeSelectionRelease`, then runs release effects.
The existing sparse-mesh hook calls audio enablement when cube count is below
six. A click without movement retains its existing release preparation/focus/box
behavior and records no coordinate action. Do not make cached bounds follow a
moving point; preserve original refresh/reset boundaries and reject unsupported
box/handle/reshape precedence before selection or writes.

## Literal Spectrum facts

Use Phase/Amp with hidden Time/Red/Blue, envelope=false, is3D=false and
dimensionCheck=true, matching `Interactor::shouldDoDimensionCheck()` for hidden
dimensions. Visible Phase limits come from the certified
publication, `[-FreqMargin, 1+FreqMargin]`; Amp remains `[0,1]`. Obtain wrapping
from the actual prepared source, not from Time or the noncyclic intercept-line
paint flag. Global Alt from `PointInteractionContext::snapModifiers`, with one
current logical point, queries the shared `adjacentPhaseLimits` against the
current prepared intercepts before the write, using the original viewport
xMaximum and full frequency fallback. Event Cmd/Shift still controls axis
locking. This is not the proposed-Phase lookup used by group handles.

Interaction morph uses the existing Spectrum Scratch-adjusted Time query;
owner/visibility/collision morph uses the raw positioner values. Do not snap
smoothing, pull new graphical morph, reseed rasterizers or approximate hidden
corner interpolation. Event Cmd/Shift locking and global-modifier snapping are
distinct facts in the shared context; preserve their original lookup timing.

## Receipt composition and one policy owner

There is no existing point numeric receipt to extract from SpectrumPointSelection:
its current frame cache is selectedFrame and its held input is selection-only.
Compose the existing `SurfacePointDrag` with `SurfaceEditEffects` and a stable
`VertexCoordinateEdits`. Despite the surface name, this wrapper supplies no 3D
algorithm: it forwards literal dimensions/context to retained `MeshPointDrag`
with envelope=false, which is also correct for Spectrum2D. Reuse its methods,
not a copied Time/3D event body. A naming change, if needed, must rename existing
callers together and cannot introduce a second implementation.

Keep the receipt, its three moving-frame buffers, effects and coordinate editor
in one narrow `SpectrumPointDrag` companion. Its frame preparation delegates to
Mesh2DSelection; capture/move/finish/abandon/flush delegate to the existing
gesture/effects owners. It may assemble literal Spectrum contexts and checked
source callbacks, but owns no hit algorithm, selection disposition, inspector,
canonical coordinator or second target-admission policy. SpectrumPointSelection
continues owning prepared storage/current hit, source epochs, logical selection,
focus and owning publications. It calls the companion at its actual down-frame
boundaries, captures after trailing locate, and supplies first-touch callbacks.
Borrowed frame lists outlive capture and remain mutable through shared movement.
The first-touch callback prepares only selectedFrame, scalar context and its
notification: `MeshPointDrag::addCurrent` has already rebuilt the three retained
moving lists. Calling full frame preparation there would repeat affected-frame
work and could replace the retained basis. A read-only moving-frame view exposes
the actual ordered buffers for independent capsule assertions.

The reviewed companion boundary uses existing domain types rather than a second
source or interaction protocol:

```cpp
SpectrumPointDrag(SessionHistory&, Settings&, const Dimensions&);
void prepareFrames(const Mesh2DSelection::Current&, const MorphPosition&,
                   MeshSelectionGeometry::Links);
static MeshPointDrag::Context context(const PointInteractionContext&,
        const SpectrumGraphicSource::Publication&, std::vector<Vertex*>& selected,
        const MorphPosition& interaction, const MorphPosition& owner,
        MeshSelectionGeometry::Links);
bool capture(MeshPointDrag::Binding, const Mesh2DSelection::Current& trailing,
             const MeshPointDrag::Context&, SurfaceEditEffects::Source,
             const std::function<bool()>& captureCurrent);
MeshPointDrag::Movement move(const MeshPointDrag::Context&,
                            const std::function<bool()>& firstTouch);
bool refreshMovement(const MeshPointDrag::Movement&);
bool finish(const std::function<bool()>& physicalUp = {});
bool prepareReplay(SurfaceEditEffects::Source,
                   const std::function<void(const MeshLibrary::LayerTarget&)>&);
void flushPending();
void abandonQuiet();
```

Capture receives trailing current/cube while borrowing the already prepared
moving lists. The parent supplies one checked binding resolver reused by scalar
and source-effect callbacks. `Source::current` admits that captured source epoch
through its own paint-preparation gaps; the separate `captureCurrent` callback
also checks the input receipt after effects capture flushes foreign cleanup.
The companion supplies captured/moved state, aggregate existing operation counts
and the read-only frame view without owning another admission policy.

Construct the coordinate editor once with the session-owned Spectrum domain.
Do not recreate it on Magnitude/Phase, layer, primary-axis or source changes:
history actions retain that owner, and its destructor clears history. Gesture
retirement abandons only its active receipt. Captured inverse targets keep
LayerTarget/index/expected-pointer checks independently of the live input epoch.
Allocate a fresh shared collider when the existing admitted binding changes,
matching `SurfacePointSelection::adopt`; retained scalar/source contexts keep
their captured collider instead of sharing a successor binding's mutable state.
Same-binding prepared adoption retains the collider and held moving lists.

| Decision | Sole owner |
| --- | --- |
| Durable/effective/source admission and current hit | SpectrumPointSelection + existing SpectrumGraphicSource checks |
| Ordered moving-frame construction | Mesh2DSelection, supplied literal Spectrum facts |
| Point receipt, first-touch activation, write packets | SurfacePointDrag / MeshPointDrag |
| Coordinate composition, dirty/history and replay | Stable VertexCoordinateEdits / SessionHistory |
| Sync raw/local/opposite and queued detail/global phases | SurfaceEditEffects / MeshInteractionRefresh |
| Spectral rasterizer/detail/sparse-up behavior | SpectrumGraphicSource |
| Canonical grid and dependency preparation | Existing GraphicProductsSource coordinator |
| Physical capture, cursor and toolkit translation | AuthoredPointInputItem / SpectrumOverlayModel |

## Source effects, prepared gaps and replay

Supply existing `SurfaceEditEffects::Source` callbacks for the captured target.
Raw uses `SpectrumGraphicSource::prepareBoundEdit`, which retains bound graphical
morph and seeds. Local/opposite callbacks reuse the existing Spectrum/3D owning
publication route and retain its coordinate-frame phase. Active eligibility
comes from the original Spectrum property; detail uses
`setParameterDetail(group, reduced)`, including its existing ViewStage-dependent
Magnitude/Phase dispatch. Do not substitute Time's four-stage assumptions.

`MeshInteractionRefresh` remains the authority: changed input prepares selected
raw/local products even with realtime off; inactive input also follows the
opposite local path. Active realtime input queues canonical refresh and the
first-movement reduction. Physical completion runs the sparse-up hook before
release restoration/refresh; a recorded inverse independently requests its
existing source refresh. Net inverse writes, event intent and queued effects
are separate facts. Characterize exact sync/UI counts before fixing assertions;
direct performUpdate is not fully observed by Updateable pre-hooks.

An own bound update temporarily makes paint unready. Existing new hover/press
must remain settled-only, but its captured input uses checked binding/epoch
through that gap. Delete the blanket token clearing in the selection-only
prepared-gap path for this qualified own operation. Same-binding prepared
adoption refreshes owning geometry/depth without rebuilding held moving frames,
resetting previous input, or recreating history. External source/domain, preview,
load and destruction boundaries complete or quietly retire before storage dies;
old callbacks and up events cannot mutate a successor receipt.

Finish accepted edits on capture loss without inventing the physical sparse-up
audio event. Preserve the existing Escape deselection/continuation contract only
after its original route is captured; do not inherit Guide inverse cancellation.
Save/tool transitions use existing session completion boundaries. Callback entry
retains SessionHistory::Operation and existing weak source lifetime. Preserve
the proven caller-locking route used by Time and 3D: the first-touch selection
callback runs inside the existing recursive audio exclusion, before coordinate
activation/writes, and must recheck ownership after tool/load reentry. Raw,
local, opposite, detail and canonical source effects run outside that numeric
exclusion and are followed by ownership checks. This slice does not introduce a
new shared movement split or exclusion-hook protocol.
Replay prepares the captured role or emits its typed noncurrent refresh without
selecting that old domain/layer. It does not stamp a whole mesh replacement.

## Costs, baselines and deletions

Original down includes prepared hit searches and affected selection/owner frame
work, plus the existing opposite local update. First movement additionally copies
all mesh vertices in legacy transform capture; later movements do not repeat it.
Native captures only affected coordinate deltas and already-required ordered
frames. Movement preserves affected-frame/collider work, bounded refinement and
the original normalization cube pass when the actual source wraps; no mesh copy,
serialization, unrelated-layer/history scan or durable preparation is permitted.
Commit composes the affected inverse and required local render; canonical work
retains the original coalescing boundary. New target maps are not rebuilt for
coordinate-only source publications with unchanged storage identity.

Specifically, hit lookup scans prepared intercepts/viewable points, with an
O(vertices) fallback only for the original empty prepared lookup. Selection-frame
work scales with selected points, their owners and expanded targets. Each checked
movement visits affected frames/owners; enabled collider setup scans local mesh
cubes and validation compares selected against comparison cubes using the mature
fixed-dimensional slices. Alt limits can scan intercepts for translated frames;
refinement repeats the existing bounded work at most eight times. Wrapping adds
O(local cubes), otherwise that pass returns immediately. These are required
local costs, not a claim that collision-enabled movement is O(changed points).
Native preflight/history capture adds only affected-target work; no extra full
index build, hit lookup or unrelated object scan belongs on movement or commit.

Measured cpp/header baselines: SpectrumPointSelection655/112,
SpectrumOverlayModel304/107, SpectrumPointInputItem16/20,
SurfacePointDrag116/47, SurfaceEditEffects236/101, MeshPointDrag324/133,
PreparedMeshSelection194/98, VertexCoordinateEdits410/109 and
SpectrumGraphicSource308/142. TimePointEditor1191 remains untouched. The new
companion keeps new numeric-receipt/source-effect ownership outside the
selection parent rather than creating another large authoring switchboard.
There is no claimed reduction in pre-existing numeric receipt code, because that
route was absent; the concrete deletions are the admission/sink sites below.
Review actual parent/companion sizes and callback responsibilities before freeze;
800cpp/300h and 200-line growth remain review triggers, not split quotas.

Delete SpectrumOverlayModel::inputMove's held-motion sink and unconditional
own-preparation capture invalidation. Replace them with checked gesture
delegation; retain the existing unsupported-intent rejection at press. Delete
any duplicated live source-effect/frame branch if implementation reveals it.
No mature C1 numeric body needs extraction: these authorities are already shared.
No new QObject/input subclass, generic UI framework or hidden Interactor is needed.

## Independent gate and bounded acceptance

Extend the actual original Spectrum fixture before production, with separate
artifact names/directories and archived source/executable hashes. Reuse real
Cello shipping groups, fixed dimensions/canonical width, established seeds and
EQ/source context; capture actual graphically prepared role before every phase.
Keep processed harmonic readout distinct from authored frequency coordinates.

Use two cohesive cases, not a full modifier/source cross product:

1. Magnitude/Phase, realtime0/1: cached A hover to B press, two held movements,
   physical up, undo and redo. Record all six vertex values/owners/order, current
   IDs, logical selection, XY/horizontal/all/selected frames, pointer/start,
   cached box, raw and opposite numeric products, morph roles, actual available
   detail flags, sync/UI effects and history. Include a same-current control
   section if the real cached route does not exercise retained-frame divergence.
2. One real linked-off pressure/modifier route and one inactive/sparse source
   section: prove collision/clamp or explicitly record unavailable natural
   pressure; actual Cmd/Shift introduced after down, Alt/Snap and saved
   SelectWithRight behavior only where they expose a distinct mature branch.
   Do not manufacture geometry or validators to fill a coverage matrix.

Native tests compare those owning capsules at both updates and completion,
not only final geometry. Preserve prior unrelated Delay history, prove source
switch/load/preview and reentrant focus retirement, retained owning paint,
capture-loss completion and captured-role replay. Scale unrelated real layers
and history while holding the gesture fixed; assert stable copy, lookup, frame,
collision, normalization and preparation counters. A routed actual-Main test
must perform two physical movements, observe source/point changes, release and
undo, with the common input's focus/lifetime guards intact. Rerun existing
Spectrum selection/inspector/rails/harmonic and 3D opposite regressions.
Focused native first-touch tool/load reentry must revoke the accepted receipt
before its first coordinate write; it must not install an orphan history batch
or write the replacement source after the callback returns.

Complete the refactor/style pass, architecture audit and proportionate semantic/
render/input proof before committing. This document is not implementation or
evidence of complete Spectrum authoring; Curve reshape and group tools follow
as separate bounded workflows.

## Original fixture preparation

`TestSpectrumPointDrag.cpp` contains the two actual-C1 cases under
`[original-spectrum-drag]`. It reuses the existing Spectrum fixture, renderer,
authored writer and selection writer through the mechanically extracted
`Support/OriginalSpectrumTrace.h`; old hover/authored/selection/Guide case bodies
and writer field order remain unchanged. The helper body and old case-body hashes,
exact old file and extraction receipt are archived in
`build/qt-spectrum-point-drag-integrated/support-before`. All old Spectrum gates
must pass their sealed payloads after this test-only move.

Dedicated `CYCLE_SPECTRUM_DRAG_ORIGINAL_DIR` and
`CYCLE_SPECTRUM_DRAG_EVIDENCE_DIR` select the new capture directories. Each phase
uses the unchanged authored `.bin` and `.selection.bin` formats plus a V1
`.drag.bin` sidecar for ordered moving frames, current/last/start coordinates,
three morph roles, actual phase limits/wrapping/Scratch facts, intent/detail flags,
collider membership, actual audio availability/voice flags and Time/Freq columns.
No output or source policy is inferred from those facts. Cello Phase0 naturally
has five cubes and covers the sparse physical-release branch; Magnitude0 has
sixty. Direct enablement call counts remain unexposed in the existing writer.
Fixture readiness is not a certified original baseline or production GO.


## Production responsibility review

SpectrumPointSelection grows from 655cpp/112h to 834cpp/119h while the
new SpectrumPointDrag companion owns its stable inverse editor, effect receipt
and three moving buffers in 95cpp/64h. The parent remains one Spectrum binding,
cached hit/selected-frame and owning publication owner. PreparedMeshSelection
owns storage/index/point copies, MeshDepthLineSource owns depth preparation,
SpectrumPointDrag and the existing shared point/movement/effects owners own
numeric gestures and refresh policy; SpectrumGraphicSource owns raw preparation
and detail. One resolver supplies both scalar and gesture callbacks. No second
admission decision, movement algorithm, or canonical coordinator is introduced.
The 800-line review is addressed by named selection/capture delegation in press; an
arbitrary callback adapter or partial-Impl file would add another ownership
boundary without removing these responsibilities. Further Spectrum interaction
families must compose their own semantic receipts instead of growing this owner
with numeric bodies.

PresetSession grows from 1,349cpp/257h to 1,409cpp/258h. This slice adds only orchestration at
existing source/tool/save/replay boundaries, with source selection still delegated
to OscillatorLayerState and membership/mesh commands to their existing services.
The intended subsequent extraction is a source-edit completion coordinator that
receives the existing Time/Spectrum/surface owners and removes the repeated
finish/revalidate sequence from session commands. It must preserve captured-role
replay and checked reentry rather than introducing group-kind routing or copied
source mutation policy. This extraction is not needed to enable the current
numeric route; inspect final sizes/diff and preserve existing command semantics.


## Native graphic positioner defect exposed by the gate

The first native capsule run matched mesh/raw/owning paint but failed before
movement at Interaction morph Time target: zero instead of the original
VisualDsp Scratch position (.761342883 Magnitude / .968161464 Phase). The original
MorphPanel overrides MorphPositioner::getDistortedTime by delegating directly to
VisualDsp::getScratchPosition. Native bootstrap installed CycleMorphDocument,
which intentionally owns authored coordinates only and inherited the zero stub.
The shared Mesh2DSelection::interactionMorph assignment changes only the target;
forcing current values or freezing expected numbers would conceal the missing
host boundary. The original sidecar remains authoritative and unchanged.

The stable correction is an engine-owned CycleGraphicPositioner, installed by
the existing optional initialiseGraphicServices phase before native authoring
owners borrow the repository positioner. It forwards authored getters to the
existing CycleMorphDocument and only the graphic distortion query to the
existing VisualDsp. No Scratch interpolation, fallback, smoothing, document or
DSP state is copied or moved into this adapter. It does not change the authored
document dependency direction or instantiate graphical services in cold audio
engines. The provider outlives repository consumers and is not recreated for
source or preset changes. C1 keeps its existing MorphPanel provider and phased
initialisation. This is a permanent toolkit-independent host composition seam,
not a transitional second distortion implementation. Re-run related Time and
3D contracts after installing it.


## Verification qualifications

The native main parity fixture keeps the real inspector installed and compares
both the live prepared source and SpectrumOverlayModel's actual owning paint,
synchronously and after settlement. A separate callback-only case checks ordered
notification/frame receipts without replacing the real inspector in the main
matrix. Native SessionHistory marks accepted live inverse writes dirty before
C1's delayed transform commit; this is the established native history contract.
Native inverse replay publishes restored raw/owning paint synchronously, while
the original inverse's queued phase supplies those products; the undo-sync paint
check therefore uses the original undo-UI payload explicitly. Numeric values,
frames, callback order and release semantics are not relaxed.

The original sidecar records four UI updater detail flags; the headless native
fixture does not instantiate those legacy UI processors. It compares the actual
three raw-role detail flags, all processed Time/Frequency column metadata and
sample bytes, and canonical per-stage work instead. Those unconstructed legacy
processor fields are not claimed as directly observed native state.


The held sync paint comparison also found the selection-only prepared-gap path
dropping the current yellow point after each accepted raw publication. Owning
paint now stays certified while its original binding remains prepared; new hit/
press admission still waits for settlement, and binding/load retirement still
clears it. The six original traces guard this at both synchronous updates and
physical completion.

The sidecar's phase limits are the original post-event getVertexPhaseLimits
query, including live global-Alt adjacency, rather than the raw publication's
full frequency domain. Native checks query the actual production Spectrum point
context on that phase's prepared snapshot and global modifiers; mesh and raw
bytes independently prove the movement consumed the correct bounds. The original
sidecar and all numeric expectations are unchanged.


## Verified bounded checkpoint

Linux Ubuntu/GCC11 Debug, Qt6.5.3/OpenGL, six build jobs. The sealed original
gate repeats all 228 files from 76 phases exactly; five previous C1 Spectrum
case bodies and their preserved hover/authored/selection/Guide outputs remain
unchanged. The native point suite passes 6 cases /6,225,621 assertions with no
skips: all original movement configurations, the separate ordered callback
case, actual source/tool/load/capture-loss retirement and first-touch reentry,
and per-phase work invariance under unrelated real Guide geometry and history.

Related Spectrum, selector, Time drag/reshape and 3D authoring regression checks
pass 75 cases /9,945,303 assertions with no skips. Prior Time drag and reshape
proofs share one reader variable; their unchanged files are joined with checked
symlinks in the evidence package, rather than pointing both suites at only one
fixture directory. Shared graphic tests pass 98 cases /293,748 assertions with
two optional pre-existing C1 evidence-directory skips. Relevant numeric/GL/Qt
rendering checks pass 9 /409; the known temporary Qt pipeline-cache diagnostic
remains recorded in ui-bugs.md. Native runtime boundaries pass all 11 checks.

Actual Main performs two held movements, release elsewhere, exact undo/redo and
source/point observation for Magnitude/Phase at normal/minimum layouts: 6 Qt
cases including setup/cleanup at both DPR1 and DPR2. Existing Spectrum
selection/inspector/Guide cases pass 9, and the combined 3D group/Clear/connected
workflows pass 22 after the host correction. Full production-size DPR1 captures
were visually reviewed, including selected point/intercept paint and the Guide
region; the darker original effect titles remain. The final actual CycleQt
launch starts audio, captures 1920×1016 and exits normally: see
build/spectrum-point-drag-final-app.log and the manifest.

Evidence: build/qt-spectrum-point-drag-integrated/manifest.json and its linked
logs/captures. Production math stays in the existing shared cores; new permanent
code only owns the missing Spectrum receipt/source orchestration and graphic
positioner boundary. Targeted clang-tidy and hot-loop/style review accompany the
production diff; existing untouched declaration/override/value-parameter lint
findings are not described as new failures or silently suppressed. The unchanged
V2 audit reports 22 size triggers among 560 files; this slice changes no V2
production. Final measured production sizes are in the package.
