# Cycle v1 native Draw scales and tags

Status: implemented and verified after Point Size commit `d37495bf`. This
completes the command for existing genuine native paint; missing 2D Guide tags
and the broader View menu remain explicit follow-up work. Detailed evidence:
`build/qt-draw-scales-integrated/manifest.json`.

## Exact original command

`cycle/src/UI/Panels/SynthMenuBarModel.{h,cpp}` owns the caption
`Draw scales and tags`, ViewItem DrawScales=8, without a shortcut. The row follows
Waveform waterfall and precedes Draw verts only on hover. Preserve that order.
Its tick compares raw DrawScales==1; activation XORs the existing integer with
true. Raw 3 therefore changes to 2 and back 3, while both values remain visible
and neither ticks. Do not replace XOR with normalized boolean assignment.

The branch has no explicit repaint/Updater request, resizeVertices, pending
scale/tag rebuild, editedSomething, dirty mark, history or DSP preparation.
The changed preference is read by the next real panel render. Native binding
notification is necessary, but must not become a broad numeric refresh.
Settings::initialiseSettings defaults this global preference true and retains
its existing settings-file/plugin-settings codec. It is not a preset field.
Keep the existing full-host unnamed-runtime-key XML writer defect qualified;
a registered-field codec control does not prove full restart persistence.

## Paint policy and existing exceptions

`lib/src/UI/Panels/Panel.cpp::render` has one late gate:
mouseOver && DrawScales!=0. It draws the current name texture, calls the virtual
drawScales, then calls drawGuideCurveTags. These are the only affected passes.

| Existing original paint | Behavior while hovered |
| --- | --- |
| Every Panel name/title | Follows DrawScales |
| Spectrum2D labels | Follows DrawScales; bars, grid and harmonic highlight remain |
| Envelope2D duration labels | Follows DrawScales; cursor and curve remain |
| IrModellerUI length labels | Follows DrawScales; authored/processed curves remain |
| Panel2D/Panel3D Guide tags | Follows DrawScales; existing source/admission rules remain |
| Time2D/Guide/Waveshaper/surfaces | Base drawScales is empty; names/tags still follow the gate |

Outside the panel, these name/label/tag passes are already hidden regardless of
the setting. Background and graph grid, curves/bars/surfaces, intercept lines,
all point/depth passes, outline, final selection, Pencil and selection rectangle
remain independent. Hover-only and Point Size retain their own policies.
There is no active-source gate on this preference and no selection/focus change.

Native WaveformCanvas already groups title and numeric axis text inside its
hovered && viewport.drawScales item. Spectrum2DCanvas separately applies the same
existing gate to Spectrum2DItem.scaleLayer. MeshSurfaceOverlay::product reads
DrawScales for tagsVisible, and SurfaceOverlayItem retains its paths/metrics.
Do not add another overlay, pointer handler or title visibility rule.

Native currently has surface Guide tags, but no counterpart for
Panel2D::drawGuideCurveTags. That existing gap is not fixed by a menu checkbox.
Immediately after this command slice, plan a separate visible extraction of the
roughly 66-line original recipe: admitted curve.b/tp.d and ordered channels,
owning preparation/projector, then native paint. Preserve the mature placement,
spacing, colors and rounding; do not approximate it using 3D tag geometry.
This slice must not claim all-tag or whole-View parity.

## Cohesive menu ownership and deletions

Extend the existing shared VertexDisplayOptions with rawScales, scalesChecked
and toggleScales; preserve exact raw XOR/tick policy. Add the one caption/ID to
VertexDisplayPresentation. C1 delegates label/tick/mutation and retains its
original lack of an explicit repaint call. Settings remains the only saved owner.

Replace VertexHoverMenuModel and VertexPointSizeMenuModel with one concrete
ViewDisplayOptionsModel for these three global display choices. It owns one
VertexDisplayOptions, subscription, FileContext opening, validity and cached facts.
Use explicit properties hoverOnlyText/hoverOnlyChecked, scalesText/scalesChecked,
pointSizeTitle/pointSizeRows/pointSizeCheckedActions/pointSizeScale and openingValid.
Use explicit toggleHoverOnly(), toggleScales(), selectPointSize(int) and
captureOpening(), without an action registry or generic captured-command framework.

Set all facts before a shared displayOptionsChanged signal (or equally narrow
dedicated signals), guard subsequent notifications against deletion/reentry and
publish commands terminally. Preserve raw ticks, valid quiet size repeats and
stale same-path load/Save/model replacement rejection. The engine and Session
continue to outlive this borrowed control-thread projection.

Baseline old models are 56h/58cpp and 64h/86cpp. Delete both source/header pairs,
their registrations/instances and duplicate receipt/subscription/refresh sites.
Expected combined owner is roughly 85h/115cpp; improvement is one opening/admission
owner, not merely redistributed lines. Keep Colour separate: it is a preset edit
with different dirty/repeat semantics. Waterfall retains its existing owner.

Extract Main's complete View popup into ViewMenu.qml (currently about 69 lines;
Main 796 lines). It owns root popup composition, captured options model, original
row order, Colour/Point Size submenus and feedback forwarding. Capture the
consolidated model and Colour once at root opening. VertexPointSizeMenu consumes
the same opening/model and no longer captures a second FileContext. Keep existing
object names and real black-menu components; Qt owns dismissal/key/mouse lifecycle.

## State-only native handoff

Reuse PresetSessionPublication::vertexDisplayChanged and existing subscription
fences. Do not add a canonical GraphicProducts relay, another bus, StateChanged,
EnvelopeChanged, GeometryChanged or a new Session command/state mirror.
Existing point/surface hooks keep metadata products and update surface tag visibility.

NumericCurveSource already owns layers, CurveState and metadata. A narrow
publishState(CurveState) boundary can update only state/generation and emit its
existing changed signal, retaining layers and metadata in place. This avoids
publishLayers copying HorizontalGrid vectors merely to change drawScales. Keep
source publication and viewport lifecycle semantics; no new signal framework.

Time Waveform2DModel, GuideCurveModel, Spectrum2DModel and WaveshaperCurveModel
update only current CurveState.drawScales from raw!=0, preserving active/metadata.
Keep any retained Publication.drawScales consistent so later ordinary publication
cannot restore a stale flag. Do not call refreshFacts, refreshCurve, prepareCurve,
prepareSpectrum, inspect a different source or rebuild NumericWaveformSnapshot.

EnvelopeCurveModel and IrModellerCurveModel already receive this event for font
metadata. Their handler publishes existing layers, the new drawScales state and
readMetadata together. This bounded descriptor/grid-metadata copy is permitted;
coalesced font-size and visibility changes must both apply. Do not add metadata
caches/dirty flags or an early state-only return that loses one changed field.
Spectrum must likewise publish both existing small size State and source visibility
if coalesced, guarding callback deletion/reentry between its two notifications.

SpectrogramModel and WaveformSurfaceModel currently receive only canonical-product
notifications. Add required borrowed PresetSession& constructor dependencies and
their own checked subscriptions, with mechanical composition/test constructor
updates. Their display handler publishes retained source state only. Do not call
Spectrogram::publishMetadata (it fetches a ramp/recomputes minor grid), publishColumns,
WaveformSurface::refresh, scalar/fallback preparation or a new canonical relay.

WaveformViewportModel already observes NumericCurveSource and carries drawScales
in its immutable snapshot. Preserve all sample, curve, background, ticks, zoom,
vertical-view and grid identities. A local state publication may advance source
generation; it must not create a false input/preparation gap, move current or
retire held input. Surface metadata must not emit scalarSurface/column changes.

## Complexity and bounded proof

Original command open/toggle is O(1), with no resize listener dispatch. On the
next actual render, enabled name/label/tag paint has its existing local cost;
disabling skips those passes. Native changes notify a fixed subscriber set and
repaint existing products. No mesh/frame/target scan, sample/column/ramp/path copy,
raw/canonical/Guide/DSP prep, serialization, atlas rebuild or scalar height/palette
upload is required. Envelope/IR may copy their small presentation descriptors;
no numeric samples/ramps are copied. Visibility retains atlas/text/geometry products.
Source metadata generation may change; numeric identities and work counts do not.

Before production, seal original source/executable plus first/repeat evidence.
Use one actual menu case for caption/ID/order/ticks, false→true→false and raw 3→2→3,
with prior real edit/Redo and dirty state retained. Capture zero explicit Updater/
resize requests. A second cohesive recorder case invokes real panel paint inside
and outside: name/scale/tag pass changes, retained independent passes and products.
Reuse existing original recorders and field-codec control; no new paint algorithm.

Main RED must fail only at the missing row. Native proof couples the consolidated
menu to real six point/surface owners, eight existing numeric title/scale sources,
retained prepared/viewport products and prior Redo. Reuse old hover/size tests by
mechanical API adaptation, preserving their assertions. Include held opening
reload/Save, callback destruction/load and one unrelated-data cost expansion.
GUI normal/minimum DPR1/2 uses real menu rows and pointer enter/leave to prove
names, Spectrum/Envelope labels and actual surface tags disappear/reappear;
all eight numeric sources, including IR/Waveshaper, receive native state proof;
grids/curves/points/rails remain. Keep width/close ACK and isolated-paint discipline.

Complete implementation, meaningful old-owner deletion, refactor/style review,
static audit and focused original/native/GUI regressions before marking done.
Then continue the explicitly missing 2D Guide-tag visible slice.

## Current checkpoint

The original 382-line fixture and 309 source inputs / 1,171,415 bytes were frozen
before production at `d37495bf`. First run passes 1 case / 3,315 assertions;
repeat and post-extraction pass 1 / 3,318. The single 11,733-byte receipt remains
byte-identical across all three. First/repeat use the same hashed executable;
no redundant binary copy is stored. It observes actual CPU Panel name, duration
caption and Guide-tag submissions, not GL uploads or font antialiasing. The global
field read control does not establish full-host preferences restart saving.

Actual Main initially failed solely at the missing row in normal/minimum layouts
(two lifecycle passes, two missing-row failures, zero skips). The archived initial
fixture is 315 lines. Only scene-mapped screenshot calls were subsequently added;
final full GUI runs pass 8 checks at each DPR 1/2, with zero skips and clean exits.
Actual names, Spectrum/Envelope labels and nonempty surface tags disappear and
return; independent grid/curve/point/intercept/rail paint, GPU uploads, selection
and prior Delay Redo stay retained. Menu and shown/hidden production-size captures
were inspected. The packaged app starts audio, captures 1920×1016 and exits zero.

Native Draw Scales/Hover/Point Size passes 8 cases / 5,027 assertions. Eight real
numeric sources and viewports retain their products, with a real 64-sample IR
import, nonempty Time selection, two-update Delay history, unrelated 0/6 data
scaling, exact raw 3/2/3 behavior and actual Save admission. The old menu tests
receive API-only adaptation, with all expectations preserved. Source regressions
pass 75 cases / 59,864 assertions. Hover GUI passes 10 and Point Size 8 at each
DPR 1/2; Color passes 8 at DPR 2 and application menus 5 at each DPR 1/2.
All 11 no-legacy checks pass. No old numeric/rendering oracle was regenerated.

All six targets build on Ubuntu Standalone Debug / GCC 11 / Qt 6.5.3, with six
parallel jobs. Six focused tidy units pass: three surfaced advisories are
preexisting, none new. Independent production review and the architecture audit
find no slice blocker; 22 Cycle V2 size triggers are unrelated. No new math loop,
source-family switch, coordinator or numeric preparation was introduced.

The two old menu model pairs are deleted: 264 lines become one 181-line owner
(76 header / 105 cpp), with one subscription, opening receipt and refresh policy.
Main shrinks 796→745 lines; ViewMenu owns its 78-line popup composition. Point Size
no longer captures a second opening. NumericCurveSource's 10-line state boundary
retains layer/metadata storage; all eight consumers publish existing state only,
with the documented bounded Envelope/IR metadata exception. Both surfaces now
subscribe directly through their explicit Session constructor dependency.

The existing unnamed-runtime-key preferences XML defect and earlier Qt 6.5 null
context teardown observation remain qualified. No universal SDK/product fix or
successful full-host restart save is claimed. Next: original 2D curve Guide tags,
then remaining View/settings/help and editor/workflow parity.
