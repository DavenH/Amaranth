# Cycle v1 native Vertex Point Size menu

Status: implemented and verified against original Cycle after `682c8871`. The
broader View menu and frontend remain incomplete. Detailed receipts and logs:
`build/qt-vertex-point-size-integrated/manifest.json`.

## Bounded visible workflow

Deliver View → Vertex Point Size → 1x / 2x / 4x through the original global
preference. Update authored points, depth endpoints, Spectrum captions, Envelope
duration captions, IR length captions and surface Guide tags. Preserve current,
selection, moving frames, pointer/capture, source settlement and prior Undo/Redo.
Do not include Draw scales, processing stage, detail reduction or sample display.

## Original authorities and command contract

`cycle/src/UI/Panels/SynthMenuBarModel.{h,cpp}` owns the exact submenu title
`Vertex Point Size`, rows `1x`, `2x`, `4x`, in that order, without shortcuts.
The original ViewItem IDs are 16/17/18 (`PointSize1x/2x/4x`); their stored scale
values are 1/2/4 (`ScaleSizes::ScaleSmall/ScaleMed/ScaleLarge` in CommonEnums).
Keep those two identities distinct. The submenu follows Displayed Processing
Stage and precedes Detail Reduction. Native supported rows retain that relative
order, without placeholders for unsupported commands.

Ticks compare the raw global PointSizeScale with each exact scale value. An
unknown saved value ticks none; do not display a normalized/effective tick.
Settings::initialiseSettings defaults to 1 and retains global-file/plugin-settings
persistence. This is not a preset field. Preserve existing settings initialization.

The actual menu branch assigns only when different, then calls
`SingletonRepo::resizeVertices()` followed by `Updater(SourceAll, Repaint)`.
Same-size selection performs neither call. No branch sets editedSomething,
marks the preset dirty, adds history, clears Redo or prepares raw/canonical/DSP.
Invalid IDs are outside this command; shared admission accepts only scales 1/2/4.

SingletonRepo::add/addExternal really register VertexSizeListener instances.
Panel inherits that listener; Panel::vertexSizeChanged updates existing
PointOverlayPresentation::sizes, then schedules scales and Guide-tag refresh.
Panel::handlePendingUpdates rebuilds/uploads those local text textures on paint.
This is local presentation work, not numeric source preparation.

## One font-selection authority

`lib/src/UI/MiscGraphics.cpp::getAppropriateFont` selects small/medium/large
resources for exact scales 1/2/4. Their actual heights are 7.4/12/16: init resets
the small font to JustifiedTextPresentation::captionHeight. Unknown raw values
delegate to Extension::getAppropriateFont when installed, otherwise return the
small font. Repository search finds no shipping extension installation; retain
that public extension branch rather than silently removing it.

Extend the existing neutral PointOverlayPresentation with a small FontStyle fact:
`{ FontKind kind, float height, bool standardSize }` and `fontStyle(int raw)`.
Exact 1/2/4 choose their existing resources/heights; unsupported values return
small 7.4 plus standardSize=false. MiscGraphics uses the fact to choose its actual
Font resource and retains its extension-first unsupported branch. Qt consumes
the same height fact. Initialization also takes heights from this owner; no
second raw-size selector or numeric font table remains in either toolkit.

EnvelopeCurvePresentation::durationStyle and IrModellerPresentation::lengthAxisStyle
delegate only height selection to this fact. Preserve their existing raw-size
offset and brightness formulas. SurfaceOverlayItem::prepareMetrics replaces its
current invented +2-per-doubling caption height with this shared fact. Preserve
the actual tag strings, atlas widths, rounding, clipping and projection recipes.
PointOverlayPresentation::sizes already owns the iterative radius rule, including
unknown raw values; reuse it unchanged rather than scaling a Qt diameter directly.

## State, menu and publication ownership

Extend VertexDisplayOptions with rawPointSize and a validated selection result
distinguishing accepted from changed. Valid repeats are handled successfully and
remain quiet; invalid values reject. Settings alone owns persistence. Extend
VertexDisplayPresentation with the title and three ordered scale/label descriptors;
C1 adopts metadata and the command, retaining resizeVertices/repaint delivery.

Add a narrow VertexPointSizeMenuModel, composed like VertexHoverMenuModel:
title, rows, checkedActions, openingValid, captureOpening and trigger(scale).
Capture the existing FileContext once at root View opening; nested popup rows
use that opening/model. Reject stale file/model activations, including same-path
reload or Save identity replacement. Qt owns dismissal and keyboard traversal.
Set all cached facts before signals, guard signal reentry/deletion, and make
successful command publication terminal. Valid same-size triggers emit nothing.

A changed size reuses PresetSessionPublication::vertexDisplayChanged. Do not add
StateChanged, another listener registry, Session command API or saved mirror.
The existing six point/surface consumers use the five facade hooks from hover:
Time/Guide/Spectrum cached metadata and Envelope/two Surface dynamic products.
They must not call refreshFacts, prepare frames, locate, adopt numeric data or
publish canonical work. Their existing display receipts/prepared gaps remain.

TimeDepthLineModel and EnvelopeDepthLineModel add only this listener override,
delegating their existing refreshPresentationMetadata/state update. Spectrum's
retained depth publication already takes scale from its point metadata. Keep all
Panel2D depth lines visible under the existing always-draw policy.

EnvelopeCurveModel and IrModellerCurveModel publish readMetadata with their
already-owned NumericCurveSource layers/state. Do not call raw preparation or
IR refreshCurve merely to rebuild text. NumericCurveSource metadata/generation
may change legitimately; every sample/layer product and vertical-view identity
must remain retained. In Envelope, existing queued Metadata is duration-gated,
so it cannot alone deliver a size-only change. Do not change settlement/admission
or trigger a new fit/viewport reset to bypass that gate.

## Spectrum numeric publication correction

Spectrum2DModel::prepareSpectrum currently includes point size in its numeric
cache key, then recreates Prepared and copies column/current+selected ramps.
Prepared.textHeight remains default 7.4; Spectrum2DItem consequently measures 2x/4x
labels with the wrong height. These are correctness/complexity gaps in this slice.

Move pointSizeScale from Spectrum2DPresentation::Prepared to its existing small
State; remove Prepared.textHeight and derive height from the shared font fact.
State equality includes size. Keep the existing source State/hover transport;
pointer updates preserve its other fields. A metadata-only listener updates State
and emits its existing notification, without queueRefresh/prepareSpectrum or
changing numeric Prepared, columns, ramps, hover epoch or selected harmonic.

scaleAtlas receives State explicitly; Builder::labels uses the same State for
the existing brightness/top-offset formulas. Builder::project already receives
State. C1 Spectrum2D writes the fact into presentationState in refreshPresentation
and createScales, retaining actual Font measurement and draw arithmetic.
Spectrum2DItem keys atlas/projection on State size plus the existing numeric/view
facts, measuring with the shared font height. No Prepared clone, const_cast,
new renderer, shader or sample-equality scan is needed. Local atlas/projection
work on a changed size is permitted; a repeated size must leave it quiet.

## Responsibilities, deletion and cost proof

The new state/metadata are small additions to existing owners. Baselines:
Spectrum2DModel 516cpp, Spectrum2DItem 379cpp, Spectrum2DPresentation 369cpp,
MiscGraphics 206cpp. Existing large gesture owners receive no new behavior.
The point menu owns only captured-opening admission and Qt projection;
Options owns the setting mutation, PointOverlayPresentation sizes/font facts,
domain views their immutable paint metadata, and painters their local text work.

Delete C1 inline size assignment/mapping/labels after shared adoption, duplicate
font-height selection, SurfaceOverlayItem's invented height loop, and Spectrum's
numeric size key/Prepared fields. Do not move these decisions into QML or retain
a broad-refresh fallback. No new source-family switch/coordinator is planned.

Menu open/query/dismiss and repeat are O(1), independent of mesh/history/Guide
data. Changed activation updates the fixed display-subscriber set; C1 dispatch
is O(number of registered listeners), with each listener's sizing work O(1).
Required local paint/text projection may consume existing visible products.
No raw/canonical/Guide prep, target scan, mesh copy, serialization, height/palette
upload or numeric column/ramp/path/geometry copy is permitted. Text textures and
point/endpoint render data may update; owning selection/frame/source products
and semantic input receipts must retain identity and values.

## Bounded independent gates and completion

Before production, freeze source/executable and first/repeat original evidence.
Use one cohesive actual menu case for exact rows/IDs/ticks 1→2→4→1, same-size
quiet behavior, unknown raw value, global field codec and prior real Delay Redo.
Reuse original panel/scale/tag recorders for literal point diameters and measured
font/caption/tag facts; do not copy a sizing/formatting algorithm into tests.
Preserve the hover gate and all older Spectrum source/render capsules unchanged.

Establish Main RED at the missing submenu. Native proof couples the real menu to
six point/surface products, both depth products, Spectrum State and Envelope/IR
axis metadata. Assert retained numeric identities and existing work counters,
with one unrelated Guide/history expansion rather than a large matrix. Include
held-opening reload/Save, signal deletion/reentry, unchanged current/selection
and valid repeat. GUI normal/minimum DPR1/2 uses real rows, representative points,
rails/captions/tags and screenshots; retain width-settlement/close ACK discipline.

Finish implementation, deletion/refactor/style review, architecture audit and
proportionate original/native/GUI regression proof before marking implemented.
This design authorizes no production before the original/UI gates and root GO.


## Current checkpoint

The original 310-line fixture and 295 source inputs (1,088,514 bytes) were frozen
before production edits. Original first run passes 2 cases / 601 assertions;
repeat and post-extraction runs pass 2 / 607. Both JSON receipts, 18,444 bytes,
remain byte-identical across all three runs. The first/repeat executable hash is
unchanged; no redundant binary copy was created. This proves registered-field
Settings codec behavior and actual CPU Panel submission/resize callbacks, not a
successful full-host preferences restart or a GL image/upload result.

Actual Main initially failed only at the missing submenu in normal/minimum
layouts. The unchanged 379-line GUI fixture now passes 8 checks at each DPR 1/2,
including physical and keyboard choices, repeated-choice quiet behavior, visible
point/rail/Guide-tag/caption changes, numeric/GPU retention, prior Delay Redo and
held-opening preset replacement. Production-size popup and surface captures were
reviewed. The native Point Size/Hover suite passes 6 cases / 3,147 assertions,
including nonempty Time selection, a real 64-sample IR import, unrelated Guide/
history growth, and load/Save/reentrant-deletion boundaries. Existing Hover test
bodies remain byte-identical after extracting their shared fixture.

Spectrum numeric preparation no longer keys on display size. Its small State
carries the raw scale; local text atlas/projection updates use the shared font
fact. No numeric oracle was regenerated. Spectrum model/hover passes 19 cases /
14,646 assertions, shared presentation 6 / 12,298 and Qt rendering 6 / 198.
Hover GUI passes 10 checks at each DPR 1/2, Color 8 at DPR 1, and application menus
5 at each DPR 1/2, all with zero skips. All 11 no-legacy checks pass.

The six integrated targets build with Ubuntu Standalone Debug / GCC 11 / Qt 6.5.3,
using a memory-safe six parallel jobs. The initial moved test-header include
failure and corrected successful build logs are retained. Five focused tidy
units exit successfully; diagnostics are classified against the preceding commit.
No new preparation algorithm, renderer, source-family branch or coordinator was
added. Shared font choice replaces the duplicate selectors; C1's inline point-size
mapping/mutation and Qt's invented Guide-tag height loop are deleted. Spectrum
Prepared loses its display fields and size cache key. The production menu model
is 86 cpp / 64 header lines; Spectrum model is 530 cpp and presentation 369 cpp.

Full-host preferences saving still has the existing unnamed-runtime-key XML
writer defect. The earlier Qt 6.5 teardown crash has an observed null context
receiver but no proven universal fix. Neither issue is attributed to this display
slice. Remaining View preferences, settings/help, 3D topology, Envelope3D, effect
editors, matched repaint performance and text review remain active frontend work.
