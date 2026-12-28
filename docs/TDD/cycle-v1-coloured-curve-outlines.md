# Coloured authored-curve outlines

Status: implemented and verified for this bounded paint slice. Full Envelope
authoring and frontend parity remain incomplete. Evidence:
`build/qt-envelope-outline-integrated/manifest.json`.

## Visible result and authority

Envelope attack/Loop/Sustain outlines retain their original ordered RGB and now
visibly change width near the curve. Hover reuses the same prepared curve, source
samples and geometry. C1 and native Envelope delegate width policy to the already
shared `CurvePresentation::outlineWidth`; C1 uses its inherited `curveLineWidth`.

`Envelope2D::drawCurves`, `EnvelopeCurvePresentation::colours` and
`CurvePresentation::segmentedCurve` remain authoritative for samples, section
transitions, clipping, positions and fill alpha. `CommonGL::fillAndOutlineColoured`
submits fill then the same ordered RGB vertices as an opaque `GL_LINE_STRIP`.
Its density factor remains shared through PointOverlayPresentation. Existing
`TestEnvelopeCurveRecipeRendering` preserves exact numeric/RGBA agreement with
the independent original recipe. Painting does not sort, deduplicate, evaluate or
reconstruct source curves.

## Reuse, toolkit boundary and deletion

CurveLayerItem retains each layer's fill → own outline → following layer order.
The explicit Native/CurveGeometryNode path remains available for established
vertex-material callers and exact recipe tests. Authored Antialiased mode now
handles both uniform and colored products; its previous uniform-only gate and
ineffective QRhi wide-line fallback are deleted.

A new immutable Product is converted once to cached Qt strokes. Adjacent
identical-RGB segments become one ordinary polyline. Each color-changing endpoint
pair becomes an endpoint-local `QLinearGradient` with ComponentInterpolation.
The conversion forces outline alpha one, preserves all positions/order and uses
standard FlatCap for authored strokes. A single horizontal gradient is invalid:
vertical or backward segments can have different colors at the same X. No
monotone-X assumption, new tessellator, evaluator or rendering framework is added.

SmoothLineItem accepts literal QBrush, Line/Strip and cap facts; it owns only Qt
painting/texture lifecycle. Existing processed/history callers translate the
same QColor to QBrush and keep their prior SquareCap/default width behavior.
DepthLineItem's established endpoint-local gradient idiom is reused; no mature
rasterization body is copied.

Width remains `requested * densityScale(DPR) / DPR` in logical painter units.
The immutable Product, cached endpoints and brushes survive width-only changes.
Such changes repaint the changed Qt texture; they do not rebuild/upload CPU
geometry or copy/prepare samples. Conversion/painting is O(N) over the already
projected local product, matching original strip submission cost.

## Independent evidence and measurement qualifications

The before comparison uses a real Cello Volume product at Red0.9. Actual
selection/Loop/Sustain commands configure valid first-owner vertices2/50. The
full product is retained, then a test-only copy removes fill alpha to isolate
outline coverage; its positions/RGB/order remain exact. OriginalDepthLineGL
submits every ordered vertex color through literal compatibility GL. This extends
the existing reference helper rather than introducing another GL framework.

The original native colored strip produced zero width-change pixels; original
GL changed1,512. The candidate now changes1,704 at DPR1 and4,483 at DPR2. Native
and original occupied support agree bidirectionally within the unchanged
cardinal one-physical-pixel footprint gate at both widths/DPRs. Actual definite
attack/Loop/release color support also passes in both directions. The additional
ordered-strip case covers steep, reversed, vertical/duplicate-X and coincident
endpoints against actual per-vertex GL colors.

These are footprint/section-color proofs, not pixel-identical antialiasing.
Actual real-product maximum channel differences remain recorded: DPR1 far67 /
near63, DPR2 far69 / near83. Near occupied-pixel counts are native/original
1,704/1,512 and4,491/4,162 respectively. Blank-background percentages are not used
as a fidelity measure.

An initial hue metric compared raw RGB ranks against a blue-tinted background,
misclassifying faint red AA pixels as blue attack. The corrected metric subtracts
the exact background. A source hue claim requires both channel differences>1
code, because two independently rounded8-bit channels have ±0.5 code error; a
nearby reference must retain the same positive ordering. The symmetric support
test preserves the original cardinal distance and definite-section population
requirements. No renderer colors, positions or tolerances were adjusted to
compensate for the flawed metric. Stored before images remain valid evidence of
width and occupied coverage; old raw-RGB hue counts are not valid hue evidence.

The first DPR2 run also exposed two excess pixels for the preexisting uniform
SquareCap submission. Its introduction was not established. Standard FlatCap
now applies to all authored strokes and passes both original footprint gates;
DPR1 uniform maximum differences improve from64/92 to29/54. Processed/history
cap behavior is retained. No gate was widened.

## Routed app proof and verification

- Ubuntu standalone Debug / GCC11 / Qt6.5.3 builds renderer, QuickTest, actual app
  and C1 tests with `--parallel 6`.
- All4 outline cases pass281 assertions at each DPR1 and DPR2, with zero skips.
  This includes immutable source/build/upload counters, original section support,
  per-layer ordering/retirement and general ordered segment coverage.
- Actual Envelope hover/selection/middle/marker routing passes7 Qt checks;
  retained Envelope controls/source/navigation pass9. No failures/skips. The
  hover test waits for a fresh swapped frame, maps a crop into the actual window,
  excludes title/scales and temporarily hides sibling overlays to observe only
  the curve/grid region. Width changes pixels and returns exactly; source copies,
  geometry builds/uploads, history and preparation counters stay unchanged.
- The first routed diagnostic grabbed a nested item's local rectangle and
  captured the main window's top-left instead. The mapped crop reuses the
  established Envelope capture pattern. No production paint change was needed
  for that test defect.
- C1 selection, scalar, middle and reshape reference regressions pass7 /10,777
  against their sealed original directories. The C1 width delegation retains
  those exact products. Retained Envelope/depth/Guide/layer/processed/history
  rendering passes19 /14,208. The combined waterfall proof waits until the
  native content size matches the requested resize before the existing fresh
  frame/grab; strict reload pixel equality is unchanged. The app exits0 and its
  full-size capture was inspected. Evidence is in the manifest.

Refactor/style review: prepareOutline is publication/visibility/width delegation;
pure file-local helpers own literal stroke grouping and Qt conversion.
CurveLayerItem144cpp/44h and SmoothLineItem42cpp/35h remain cohesive toolkit
leaves. No source coordinator, domain family switch, scalar math hot loop or new
production file is added. The original C1 ternary is removed. Whitespace/style
checks and the existing no-legacy boundaries pass; architecture-audit findings
are preexisting V2 size triggers. clang-tidy is unavailable.

Next: original Envelope curve reshape, then remaining authored gestures/chooser
and the still-incomplete spectral/3D/effect overlays and workflows.
