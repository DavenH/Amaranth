# Native Waveshaper Curve reshape

Status: **implemented and verified for Curve reshape**. Source baseline is the
completed membership commit `a4af5375`. Group/Pencil and chooser/model/deconvolve
remain separate incomplete workflows.

## Verified checkpoint

Real near-curve and Ctrl/Command entry, two held updates, sparse release and
Curve-only writes now use the existing shared gesture/strategy and one effects
owner. Down keeps the original cached frame/action, focus and trailing-locate
order; no early hit lookup is added. Original frame-prewrite/postwrite selection
packets remain ordered, and physical Curve release adds no point-click rebuilding.
Disabled editing retains the original transfer table; actual no-undo writes keep
the established native modified correction while preserving prior Delay inverses.

The four-row actual Main RED failed only absent Curve values after both moves and
release. It now passes6 phases at each DPR1/2 for normal1920x1016 and minimum880x540,
with real rendered-sample input probes and unchanged Phase/Amp/Time/Red/Blue/cube
membership. Wrong nested-item crop discovery is preserved separately; the accepted
test uses the existing mapped-root crop, with no domain/current/selection setup.

Focused native4/253,652 assertions pass: all32 original phase products, real
inspector outcomes, separate direct publisher callback packets, bounded unrelated
work/retirement and shared owner/gate/successor proof. The publisher spy deliberately
does not claim inspector routing. Related51/4,885,656 pass, including old Wave/
membership/Guide and exact existing Spectrum, Time and Envelope Curve capsules.
Rendering9/451 and legacy exclusion pass. Existing Main Spectrum6 and membership10
phases pass normally. All4 LLVM18 units exit0 with zero new advisories; the sole
loop-style advisory is independently reproduced in baseline. Shared Curve apply
is byte-identical. Refactor/style/hot-loop/size and architecture checks pass;
22 existing Cycle V2 size advisories are unrelated to this slice.

Wave editor710cpp/114h remains source/input/inspector orchestration; shared Core
162cpp/112h owns the no-undo gesture and checked numeric phase. Spectrum gestures
294cpp/117h supplies its existing gate, and its971cpp/119h parent loses the broad
provider lock. Neither client copies Curve evaluation or source scheduling.

Debug and Release CycleQt build; actual Release Cello starts audio, captures
1920x1016/DPR1 and exits normally. Production-size DPR1/DPR2 gesture scenes and the
Release scene are reviewed. Evidence:
`build/qt-waveshaper-points-integrated/reshape/manifest.json`.

## Visible contract and authority

Deliver actual Selector near-curve and Ctrl/Command Curve dragging in the existing
Waveshaper canvas: hover feedback, checked down, two held updates, sparse physical
release, selected/current paint, real FX/transfer preparation and correct history.
Disabled Waveshaper remains editable. This does not include marquee/handles,
Pencil, chooser/model/deconvolve, or additional global keys.

`cycle/src/UI/Effects/WaveshaperUI` inherits this interaction without a reshape
override. Its `EffectPanel` base supplies Phase/Amp with no hidden dimensions,
point-list properties and the real `Waveshaper::ResourceRasterizer`. Do not add a
Guide rasterizer, Single table preparation, cube allocation or collision policy.

`lib/src/Inter/Interactor.cpp::mouseDown` prepares moving frames before deciding
the action. `setMouseDownStateSelectorTool` delegates original grip/Ctrl/near-point
precedence to `PointListInteraction::selectorAction`; cached hover is not replaced
by an early press hit search. The genuine down focus and trailing locate still run.

`Interactor2D::doReshapeCurve` is authoritative. It reads the current prepared
snapshot and delegates frame lookup, control direction, zoom scale, clamping and
Curve writes to `CurveReshapeStrategy`. A valid frame lowers the detail flag,
replaces selection with current, prepares frames, resets the final box, gets the
ordered moving targets and applies the delta. Selection callbacks occur during
frame preparation and after the write. No-hidden targets use the current point
and drag scale1; do not reproduce the formula in an adapter.

`Interactor::mouseDrag` and `MeshInteractionRefresh` own local preparation and
active/realtime global eligibility. `Waveshaper::updateDspSync` updates the existing
FX role and updates the 2,048-value transfer only while enabled. `mouseUp` restores
the original completion intent and refreshes; ReshapingCurve does not enter the
click/box/handle release frame/focus/box block. Sparse up does not introduce a
final coordinate segment.

Curve does not start `VertexTransformUndo`. Capture actual C1 dirty/latch behavior;
do not infer a new action from a changed mesh. The native shared
`CurveReshapeGesture` already records actual no-undo writes as modified, matching
the bounded dirty correction established for Time/Guide/Spectrum. Preserve prior
Delay Undo/Redo and keep the Curve values when that unrelated inverse runs.

## Ownership and stable end state

Compose existing `CurveReshapeGesture` with the Waveshaper editor's one
`SurfaceEditEffects`, stable `VertexCoordinateEdits`, `PreparedMeshSelection`,
`MeshSelectionView`, scalar publisher and checked lifetime/receipt. The current
editor is approximately613 cpp lines after membership, not a reason to copy the
975-line Guide parent or introduce another editor framework.

The parent performs named capture/move/finish orchestration. `MeshSelectionView`
and `PointListInteraction` decide literal input intent; `PreparedMeshSelection`
supplies checked current/index and coordinate-target facts. The mature
`MeshSelectionGeometry::pointListHit` owns point/intercept lookup; Guide's small
`GuidePointSelection::reshapeCandidate` wrapper calls it, but PreparedMeshSelection
has no such method. Adapt its returned vertex/index/intercept facts into the
gesture only after the original gate establishes cached versus trailing-press
lookup order. Do not copy the Guide wrapper as a new selection algorithm.
`CurveReshapeGesture` owns start/previous Y, frame availability, clamped writes
and no-undo gesture lifetime. `SurfaceEditEffects` remains the only local/detail/
global completion owner. Keep the existing source facade, durable target, source
epoch and one accepted input token.

Use the existing `FrameAccepted` overload: after a valid frame, prepare original
selected/moving-frame facts and notify through the editor's checked receipt;
reject tool/load/teardown or a successor before a Curve write. Do not call this
provider for a missing frame. Numeric writes stay under the existing audio gate;
source preparation and normal publication remain outside it.

Capture effects once for Curve. Feed movement facts through the same effects
owner, then finish the no-undo gesture before the physical release/effects phase.
Point-click release reconstruction must remain specific to point captures, even
for a zero-move Curve receipt. Quiet completion retains accepted Curve values;
source replacement/destruction revokes the old receipt without preparing another
source. An older release cannot end a successor. Session retirement/replay remains
delegation, with no second history or source resolver.

The existing model/input/canvas already transport an accepted domain token and
own point/selection paint. Extend their availability only as needed; do not add a
new painter or QML interaction algorithm. The stable end state has one numeric
reshape implementation used by C1 and all native clients. There is no new C1
math body to delete: that extraction already exists. New routing replaces the
current Reshape rejection, with no duplicate Guide lifecycle or preparation path.

### Checked callback and numeric exclusion boundary

Review found that wrapping FrameAccepted in the caller's audio ScopedLock allowed
selection/scalar observers to destroy that borrowed lock's owner before unwind.
The shared CurveReshapeGesture overload now accepts the existing optional numeric
write gate as a fact. It resolves the immutable frame and invokes the checked
selection provider outside that exclusion. Only quiet current/ordered-target
revalidation and the existing apply body acquire the gate. Wave and Spectrum both
pass their existing gate and delete their outer callback-covering lock scopes;
Guide/Time/Envelope's callback-free overload stays unchanged. No Curve math or
source preparation is copied or moved into a toolkit adapter.

A retained owner/capture-serial cell fences the shared callback boundary. Begin,
finish, abandon and history retirement advance its serial; a same-vertex successor
cannot accept a predecessor's update. Owner destruction rejects before acquiring
a possibly retired gate. Host receipts independently qualify source, input token
and publication. Numeric apply and history.markModified are quiet; observer/source
callbacks run after exclusion. Shared owner/capture tests must prove callback-time
gate availability, destruction and abandon→begin successor safety, alongside exact
existing Spectrum Curve phase regressions.

## Phase cost

Down retains the original selected-frame work and checked target capture. Each
held update works on its admitted current target and required FX/transfer product;
frame lookup is O(1) with the captured valid intercept, with the existing shared
fallback only when required. No per-update hit search, storage index rebuild,
whole Mesh/vertex snapshot, serialization, fit, Guide preparation or history scan
is allowed. Commit adds no Curve inverse and no mesh comparison. Metadata and
navigation retain owning products. Count local/detail/global requests and actual
shared Curve writes independently, including valid clamped requests with no write.

## Independent gate before production

The draft is retained at
`build/qt-waveshaper-points-integrated/membership/next-reshape-original.patch`;
current evidence belongs under `build/qt-waveshaper-points-integrated/reshape`.
It extends the existing `TestWaveshaperPointInteraction.cpp` fixture/recorder/capture
and reuses the real Cello host setup and actual owner; no manual seeds, native
coordinator, forced current or manufactured geometry. Freeze the complete new
source/compiler/executable closure at the committed membership baseline.

Use tag `[original-waveshaper-reshape]` and separate
`CYCLE_WAVESHAPER_RESHAPE_ORIGINAL_DIR` /
`CYCLE_WAVESHAPER_RESHAPE_EVIDENCE_DIR`. Preserve the old four point receipts and
four membership receipts byte-for-byte. Two cohesive cases cover enabled RT0 near
and disabled RT1 Ctrl/Command entry, each with two real moves and sparse release.
The disabled case first observes a valid outward clamp on a naturally bounded
Curve, distinguishing a valid frame/no write from missing-frame rejection.
Discovery requires a live point inside the actual configured transfer sampling
window. The first rejected probe selected Phase.0625 outside padding.125..875:
its Curve changed but its transfer correctly did not. Evidence is preserved under
`reshape/rejected-padding-probe`; do not confuse a padding edit with stale transfer.

Capture all-six vertex values/order, current/selected and four moving packs,
prepared FX intercepts/waves, all2,048 transfer values, original paint commands,
detail/graph callbacks, ordered selection/focus observations and real history/
dirty facts. Added frame/scale fields are phase-current observations, not a claim
about an inaccessible consumed pre-event frame. Seed a real two-update Delay
gesture; Curve adds no action, and Delay inverse/replay retains the shaped mesh.
Do not pre-assert dirty correctness or prepare an absent frame to satisfy a test.

Seal first/repeat bytes and old-eight post-gates before production. The actual
Main RED must use the existing input item and fail only absent Curve writes at
normal/minimum sizes, for the real near and Ctrl routes. After implementation,
compare complete defined source/paint/frame phases and prove reentrant pre-write
retirement, quiet completion, stale-up/successor safety and unchanged operation
counts with unrelated Guide/history growth. Run focused native, original post,
Guide/point/membership regressions and actual Main DPR1/2, then review the diff,
style/tidy and production-size captures before committing this visible slice.

## Accepted preproduction checkpoint

The original first run passes2 cases/738 assertions; repeat passes2/744. Both
receipts are byte-exact:32 phases/2,414,453 bytes. Source/compiler closure contains
1,082 inputs/5,830,624 bytes at `a4af5375`, unchanged through all four processes.
The same built executable has SHA256
`7442a24ed0fa1b7e24ea108e70e4bb5c497e02b729e45a72d481edd357154172`;
no binary or library copy was made. The final original fixture has SHA256
`cd3cbc05534cc577007569a7330a8dac28a40045b906502b542446004d1c89f5`.
Evidence lives under `build/qt-waveshaper-points-integrated/reshape`; first/repeat
run reports and the source archive pin the complete receipts. The old point tag
passes2/1,034 and membership passes2/1,378 in separate fresh processes, all eight
receipt files byte-exact against their accepted references. Root's actual Main
RED has four genuine absent-Curve-write failures and two setup/cleanup passes.

Both changing strokes select the actual point/index1 at Phase.125. Curve changes
1→approximately.928045→.820112586; every other coordinate remains unchanged.
Each valid movement prepares selected frames and notifies before and after the
Curve write. Down delivers selection then focus; sparse physical up retains its
frames/box and adds no selection or focus callback. The naturally bounded disabled control has a valid frame,
no Curve writes and no transfer change. Disabled changing updates FX while
retaining its table; the enabled near stroke changes the actual transfer.

After Undo of the prior Delay action, C1 retains shaped coordinates and transfer
but reports dirty=false: the established no-undo dirty omission is confirmed here.
Native must retain the existing CurveReshapeGesture correction, without adding a
Curve inverse or changing unrelated history. Hook counts do not substitute for
direct FX preparation: some direct performUpdate paths do not notify the
registered Updateable observer. Compare owning FX/table products and native
owner-backed operation counts at their actual boundaries.
