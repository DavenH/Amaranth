# Cycle v1 Time2D Curve reshape in Qt Quick

Status: implemented and verified bounded slice. The independent original C1 reshape trace
passes 2 cases / 1008 assertions and is frozen before extraction in
`build/qt-time-curve-reshape-integrated/original-baseline.json`.
Time point dragging is committed as `d9a871e1`. This slice restores
the existing Time waveform's near-curve/Cmd reshape gesture and its visible hover
feedback. Creation, deletion, Pencil, marquee/handles and 3D input remain separate
slices. It does not introduce Curve undo where the original has none.

## Authority and exact input order

`Interactor::mouseDown`, `setMouseDownStateSelectorTool`, `mouseDrag` and `mouseUp`
own the original phase ordering. Shared `PointListInteraction::selectorAction`
already owns selector precedence. Shared `MeshSelectionGeometry::curveProximity`
owns the seven-pixel near-curve test; `vertexHit` independently owns the eight-pixel
point test. A near curve away from a point or Cmd with the selecting left button
dispatches Reshape after existing box/handle precedence. Do not replace this with
a generic nearest-Phase press or a new proximity approximation.

Time retains its existing cached hit while classifying a press, then performs the
original trailing `Mesh2DSelection::locate` after press setup. That trailing hit's
current vertex, cube and intercept are the gesture's targets. Unlike the Guide's
point-list lookup, hidden Time selection must retain its cube/corner query and
adjusted interaction morph. Do not seed a new hidden current vertex from a
no-hidden fallback before that original phase.

`Interactor2D::doReshapeCurve` is authoritative for each movement:

1. Read the current prepared snapshot and `CurveReshapeStrategy::frame`. The
   current intercept plus padding selects its Curve; the existing nearest-Phase
   fallback applies only when that intercept is absent. Read controlY and
   `Curve::tp.scaleY` again after every local preparation.
2. Set LoweredRes, replace logical selection with the current vertex, rebuild
   original moving/selected frames, and reset the cached final selection box.
3. Expand write targets from the fixed current cube/current vertex through live
   `getVerticesToMove`. Preserve order and aliases. This is not the separate
   corner query used to calculate movement scale.
4. Compute original hidden-axis compensation, then shared `sharpnessDelta` using
   gesture-start Y, previous/current Y, vertical zoom and the live Curve scale.
5. Add that one delta to each target's stored Curve, clamp with the existing
   `applySharpnessDelta`, and accumulate actual changed-value intent. Notify
   selection only after the quiet write; reuse original movement/release effects.

There is no `vertexTransformUndoer.start` in this path. Preserve the original
no-undo workflow and unrelated history. Mark persisted Curve writes dirty through
the native no-undo owner; this is the same
bounded dirty-state correction already used for Guide reshape.

## Hidden scale: adjusted query, raw compensation

`Interactor::getDragMovementScale` independently selects a near corner from the
current pointer and current cube on every movement. It delegates the mature
`MeshSelectionGeometry::closestCorner` query, using adjusted interaction morph
from `getModPosition(true)` and the original display-normalized selection viewport.
Visible Amp is intentionally excluded from that corner query. A pure Y movement
on Cello may therefore retain the same scale corner; tests must not manufacture
a different identity just to prove the two roles exist.

For each hidden dimension in `Dimensions::hidden` order, obtain the opposite cube
corner and multiply `CurveReshapeStrategy::hiddenDimensionScale`. The factor uses
the **raw** `positioner->getValue(dimension)`, not the Scratch-distorted value used
by the corner query. A linked axis contributes one. Preserve the existing float
multiplication order, maximum-distance threshold and near/far formula. Do not snap
`SmoothedParameter`, substitute graphical-role morph, or merge the written corner
with the independently queried scale corner.

This operation changes Curve only. C1 performs no collision detection, Phase
wrapping, midpoint refinement, cube normalization or geometry admission scan.
Reusing the point-drag movement pipeline would add incorrect policy and work.

## Shared boundary and deletion targets

Extend the existing `CurveReshapeStrategy` rather than copying the mature loops:

- `ScaleContext` borrows dimensions, pointer, adjusted interaction morph, the
  existing numeric selection viewport, and pure `rawValue(int)` / `linked(int)`
  facts. `movementScale(cube, context)` owns the existing closest-corner lookup
  and ordered hidden-factor multiplication. A null cube returns one.
- `applyDelta(orderedTargets, delta)` applies the original per-target Curve
  addition/clamp and returns an optional **already-applied** `VertexValueBatch`.
  It retains ordered aliases and restores its own applied prefix on an invalid
  target/scalar. Hosts consume actual changed writes; an empty valid packet is a
  clamped/no-change result, not failed admission. No foreign callbacks occur.
- Existing `frame`, `sharpnessDelta`, `applySharpnessDelta` and
  `hiddenDimensionScale` retain their arithmetic unchanged.

The packet needs no new generic storage API. Reserve its k entries before writing,
compute the original float addition/clamp once, and apply explicit before/after
Curve deltas through `VertexValueEdit`. Record changed writes only, retaining
aliases' sequential values. Existing `VertexValueBatch::apply(Inverse)` restores
an accepted prefix in reverse order on failure. Do not use `prepareOffset` here:
its widened addition belongs to another established contract. Target resolvers
must validate ownership before passing borrowed pointers; this numeric helper
cannot establish durable mesh membership from a raw pointer.

Delete the numeric body of `Interactor::getDragMovementScale`, leaving its live
virtual facade as a shared-core delegate. Delete `doReshapeCurve`'s ordered write
loop and delegate it to `applyDelta`. Keep C1 selection/frame/publication policy
at its established boundary. Retain the live `getVerticesToMove` virtual expansion:
Cycle V2 Envelope has an actual Time-pair override, so bypassing it with a literal
Time-only link policy would regress another caller. No V2 edits are required.

Shared implementation ownership is limited to
`lib/src/Inter/CurveReshapeStrategy.{h,cpp}`, those two C1 delegate bodies in
`Interactor.cpp` / `Interactor2D.cpp`, and focused
`lib/tests/TestCurveReshapeStrategy.cpp` coverage. Before sizes are 59/40 lines for
the strategy, 1,888/278 for Interactor and 371/44 for Interactor2D. The expected
addition is a small numeric boundary, not another editor framework.

## Native ownership and preparation

Generalize the existing `GuideCurveReshape` no-undo gesture lifecycle into one
cohesive native Curve-reshape owner used by Guide and Time. Supply literal checked
target expansion and movement scale; do not add node-family switches or duplicate
begin/update/finish/retirement state machines. Guide supplies one point and scale
one. Time supplies the shared linked expansion and live scale helper above.

The native parent retains durable layer/mesh admission, checked vertex identity,
input token, current hit, owning render products and shared selection publication.
Validate the captured layer and points before dereferencing them. A borrowed cube
must remain tied to the admitted mesh/corner; replacement/load/preview retirement
cannot write through or rebind a successor. Read accepted stored values, not a
projected control. Record dirty state before preparation/publication callbacks.

Time prepares through the existing `TimeGraphicSource::prepareBoundEdit`: retain
the selected role's binding, morph and seed, perform one raw Update, then publish
the existing Prepared read. Reuse canonical `GraphicProductsSource` routing and
Time active/realtime eligibility; no Guide Single/bulk work or second coordinator.
Do not infer actual canonical reduced-detail state from pre-hook counts: the
certified point-drag trace established four false C1 canonical processor flags.

Original Escape deselects and clears the box while leaving an active reshape
gesture able to continue. Native input retains that token. Actual capture loss
finishes accepted no-undo values rather than inverse-editing them. A retired target
ends ownership without writes or preparation against replacement storage.

## Visible feedback and proof

Expose the existing real near-curve cursor and current-point feedback
through shared cursor facts. Keep authored intercept/free/selected overlays and
live waveform updates in their original paint order. Do not add a new tool button,
inert handle or diagnostic editor as a substitute for the existing gesture.

First certify actual C1 on real Cello with near-curve and Cmd entry, linked and
unlinked axes, two movements and release for realtime off/on. Capture all six
coordinates, written/scale corner identities, raw versus adjusted morph facts,
live controlY/scaleY, exact raw output, selected frames, actual detail flags and
per-phase preparation. Preserve no new undo row and an unrelated prior action.
Do not force a scale-corner difference absent in real data. Shared numeric tests
can use a valid small cube to prove a query-X change and alias write ordering.

Native tests then prove the same outputs and original event order, Escape
continuation, capture-loss finish, stale selection/preview/load retirement and
unrelated history preservation. Actual routed Qt tests and production-size captures
must show hover feedback and the changed authored waveform. C1 delegate tests must
remain exact against the pre-extraction baseline.

## Complexity and completion

Press retains existing cached-hit classification, selected-frame work and trailing
locate: O(intercepts + viewable points + relevant corner/selection work), with no
numeric preparation, full mesh snapshot, serialization or undo row. Each movement
does O(k + relevant owners + eight-corner query + hidden axes) quiet work, followed
only by the required local render product and eligible existing canonical chain.
Target lookup must use the existing prepared identity map rather than an O(n)
scan per linked point. Release performs O(k) no-undo completion and the original
required preparation/restore boundary. No work scales with unrelated guides,
resources, vertices or history beyond an explicitly required local render.

Completion requires the shared extraction and C1 deletions, neutral native gesture
reuse, working Time reshape/hover feedback, exact original/native sequence proof,
operation-count checks, refactor/style review, routed UI evidence and a coherent
commit. This design alone does not mark the slice implemented.

## Implementation and refactor review

The original scale and ordered Curve write bodies are removed from Interactor and
Interactor2D. The shared strategy is 97cpp/64h (59/40 before); Interactor shrinks
1888 to 1880cpp and Interactor2D 371 to 364cpp. Existing virtual scale and expansion
facades remain for actual Envelope/3D callers. No new mesh snapshot, collision
operation or coordinate normalization enters Curve reshaping.

The 85cpp/75h Guide-only child is deleted and replaced by the 91cpp/85h
CurveReshapeGesture. It owns checked no-undo history exclusion and accepted Curve
writes. Guide supplies its singleton; Time supplies admitted original linked
targets and live scale. Both prepare through their existing domain source owners.
The child contains no panel-family branches, publication or DSP policy.

TimePointEditor remains the admitted source/input/selection orchestrator, with a
common movement-effects helper for point and Curve gestures. Shared cores own
numeric edits; the neutral child owns Curve lifetime. GuidePointEditor grows
799 to 807cpp only for literal metadata/target translation, an accepted no-frame
movement and clearing the
original reshape hover flag on leave. This crosses the 800-line review trigger:
its stable collaborators already own point motion, membership, Pencil, selection
transforms and Curve lifetime; no additional gesture algorithm or branch was added
to the parent. Future substantive parent growth requires another ownership review.

An actual GPU probe found that the RHI's aliased 0.65/1.3-pixel line requests
produce identical pixels at DPR1. That path did not complete hover feedback.
Extracted CurveLayerItem (134cpp/45h) and SmoothLineItem (36/31) now reuse the
processed waveform's existing Qt painter stroke and ordered curve item. The
original local class bodies are deleted: WaveformItem shrinks 153 to 136cpp and
WaveformProcessedItem 312 to 236cpp. Each projected uniform-RGB product uses the
standard antialiased opaque outline, with the exact original density/DPR factor;
nonuniform products retain the existing vertex-color renderer. Each outline stays
after its own fill and before the following layer. Processed/history width policy
remains unchanged. There is no new line tessellator or family switch.

Hover updates the cached stroke's pen width without source copies, curve
preparation, CPU vertex updates or rebuilding projected points. A shared owned
atomic retains the cumulative update count across child retirement. That counter
does not claim visibility into opaque driver buffer uploads; changing stroke
coverage legitimately repaints its Qt-owned texture. The actual GPU comparison
now changes 834 pixels for width 1 to 2 (C1 changes 709), with both directions of
occupied support within one physical pixel. Maximum channel differences are 64
far and 92 near from native AA coverage; exact pixel identity is not claimed.

The original trace pins an intentional native difference inherited from Guide:
stored Curve writes mark the native document modified without adding undo. C1
neither adds undo nor marks dirty. Original horizontal no-op Reduce-only behavior
is retained and recorded in ui-bugs; it causes no canonical numeric Update.

## Verified evidence

The original C1 baseline passes 2/1008 and is frozen with executable/source hashes.
Post-extraction C1 passes 2/1152 while exporting and comparing all 72 captures;
an independent byte comparison also matches every capture. A deliberately corrupted
reference fails at its changed word, confirming the comparison is active. Original
Time point-drag regressions pass 3/2161. Shared reshape tests pass 9/112.

Native reshape passes 2/1959405 against the frozen payloads, including all 58 Time
columns, both realtime modes, links 0/7, prior Delay history, Escape continuation,
capture/load retirement and accepted missing-frame continuation. Existing exact
point-drag capsules pass 3/2022756. Numeric fixtures retain the explicit EQ-bypassed
context; actual app and routed Qt keep saved enabled EQ.

Routed Time passes 14 phases, including near/Cmd entry, realtime modes and held
Curve Escape continuation. Guide passes 15 phases; the focused near/Cmd hover and
cache assertions pass 4 phases with screenshots. Actual Cello launches/captures/exits
cleanly at 1920×1016; Time and Guide production-size crops were reviewed. Native regressions pass 34/32142 and rendering passes 20/7078 after updating
obsolete unsupported-Cmd and fully-opaque authored-line test expectations. The complete
frontend remains unfinished; the next visible region is Vertex Params scalars for
focused Time and Guide selections.
