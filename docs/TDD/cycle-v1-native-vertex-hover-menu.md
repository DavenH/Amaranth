# Cycle v1 native vertex-hover View option

Status: implemented and verified after Time Surface Colour475b788a. The named
hover option is complete; the broader original View menu/frontend remain incomplete.

## Bounded visible delivery

Complete the original View → Draw verts only on hover option across the four
authored 2D editors and both authored 3D surfaces. Preserve retained current and
selection, the original 2D depth-rail exception, and opposite-panel hover
linking. Existing Waterfall and Time Surface Colour remain with their owners.

Do not include Vertex Point Size, Draw scales and tags, processing stage, detail
reduction, sample display, new interaction tools or a general settings framework.
Point size has separate text/tag/endpoint consumers and preparation questions;
it is not required to deliver this boolean display option.

## Original authority and stored policy

`cycle/src/UI/Panels/SynthMenuBarModel.cpp` builds the exact label
`Draw verts only on hover`, using `VertsOnHover` from `ViewItem` in the matching
header. It follows Draw scales and tags and precedes the separator before the
Time Surface Colour submenu. No shortcut is defined. Preserve relative original
order among supported View rows without inventing disabled placeholders.

The menu tick is `ViewVertsOnlyOnHover == 1`; activation XORs the existing global
setting and requests `Updater.update(SourceAll, Repaint)`. This branch does not
set `editedSomething`, create an Undo action, clear Redo, prepare audio, or request
a source/Scratch/DSP update. It does not call `resizeVertices`.

`lib/src/App/Settings.cpp` owns the existing global setting and its default false.
Global settings use the existing settings-file/plugin-settings serialization;
this field is not a preset document setting. CycleEngineConfiguration also
initializes the value false in its existing configuration path. Preserve current
startup/settings ordering rather than adding a new persisted or preset field.
Preset Save/reopen is not the persistence proof for this preference.

`PointOverlayPresentation::visible(hoverOnly, mouseOver)` already owns the rule
`!hoverOnly || mouseOver`. `PointHoverLink` already owns opposite-panel eligibility
and pointer translation. Reuse both unchanged; neither belongs in QML.

## Exact paint and interaction behavior

The mature `Panel::render` reads the display rule once for its paint passes:

| Product or action | Hover-only enabled, panel outside | Panel inside |
| --- | --- | --- |
| Current/intercept/viewable/selected points | Hidden | Existing points drawn |
| Intercept connecting line | Hidden | Existing line drawn |
| All Panel2D depth rails/endpoints, including Time and Envelope | Still drawn | Still drawn |
| Authored Waveform3D/Spectrum3D paths and points | Hidden | Existing overlay drawn |
| Guide tags, scales, names, selection box | Keep their existing independent hover/DrawScales rules | Unchanged rules |
| Local locating, selection, drag, Pencil and keyboard edits | Remain available through existing input | Unchanged |

`Panel2D` sets `alwaysDrawDepthLines = true` in its constructor, overriding the
base Panel default false for Time, Envelope, Guide and other 2D panels. Spectrum
also records this inherited fact in SpectrumAuthoringPresentation::Style.
Do not turn point visibility into a depth-rail visibility gate.

Changing the setting does not clear selection, replace moving frames, recompute
the current hit, move a pointer, focus an editor, or repair a retained current.
`Interactor::mouseMove` links the opposite 2D/3D panel only through
`PointHoverLink::shouldLink(changedVertex, hoverOnly)`. Enabling hover-only stops
that linkage; disabling it restores eligibility on a later real changed hover.
It must not immediately run a synthetic opposite locate.

Original mouse exit retains current storage/index facts and repaints; hiding
points must not retire an otherwise admitted source. Existing enter/focus and
pointer-capture behavior remain owned by the mature interaction paths.

## Existing native consumers and missing propagation

The following native owners already read the global option and call the shared
display rule:

| Native owner | Existing owning product/metadata path |
| --- | --- |
| TimePointEditor | `metadata()` publishes point/intercept-line visibility |
| GuidePointEditor | `refreshMetadata()` publishes point/intercept-line visibility |
| SpectrumAuthoredView | `publish()` reads pointer mouse-over and publishes visibility |
| EnvelopeSelectionState | `product()` derives point/intercept-line visibility |
| MeshSurfaceOverlay, Waveform and Spectrum | `product()` derives path/point visibility; tags remain independent |
| SurfaceAuthoring | `linkCurve`/`linkSurface` reuse PointHoverLink |

`PointHoverHandler.qml` supplies real enter/move/leave to the typed input owner.
PointOverlayItem retains projected geometry/selected coordinates on a visibility
change. SurfaceOverlayItem changes visibility without rebuilding projected paths.
Do not add another hover handler, cursor owner or mouse-area interaction layer.

EnvelopePointSelectionModel's session mask ignores a plain StateChanged. Its
existing point product therefore needs a direct metadata publication when this
option changes, including while the pointer is outside. Complete that propagation
rather than hiding it behind a broad numeric refresh.

TimeDepthLineModel, EnvelopeDepthLineModel and SpectrumOverlayModel already retain
the inherited always-draw depth policy. Leave their visibility and prepared lines
unchanged; no depth-model adapter is required. Keep source admission/settlement
separate from point display visibility. Existing own-prepared gaps retain owning
paint; do not infer mouse-over from a null current or retire the source to hide it.

## Proposed shared boundary and native publication

Extract a small neutral `VertexDisplayOptions` beside existing Cycle app options.
It holds Settings, reads the existing hover-only value and toggles that one value.
It owns no history, toolkit object, observer, document codec or preparation.
Expose the one original row's label/action identity through narrow shared
presentation metadata. C1 adopts both and retains its original Updater repaint
delivery; Qt translates metadata and command ownership only.

Use a narrow `VertexHoverMenuModel` for checked state and the captured opening
receipt. The root View popup captures its model and existing FileContext once;
activation checks that receipt before toggling. A changed document or replacement
model rejects a held old activation. Nested Colour popups retain their existing
receipt and owner. The new leaf can be an OriginalMenuItem in Main; no new popup
implementation or QML component is required for a single row.

After the neutral command accepts, publish one purpose-specific native display
notification. A default `PresetSession::Listener::vertexDisplayChanged()` with
coalescing in PresetSessionPublication fits its existing checked subscription and
reentrant-delivery machinery; the unsigned change flags are already exhausted.
This is metadata delivery, not a second settings bus or graphic coordinator.
The session does not own another saved boolean or decide the toggle policy.

Time/Guide/Spectrum/Envelope point facades refresh their existing facts and owning
paint metadata; surface facades publish their dynamically read product. Existing
2D depth facades retain their state. Do not send GeometryChanged,
EnvelopeChanged or a canonical invalidation merely to reach a listener. Avoid a
StateChanged route that needlessly queues Spectrum bars or unrelated products.

All calls remain on the existing control thread. Use the publication's captured
state and subscription fences when listeners retire or destroy the menu/session
synchronously. Cache checked/opening facts before emitting; do not dereference
the facade after a command notification that can destroy it. Qt continues to own
Escape, outside dismissal, physical cancellation and keyboard menu traversal.

SourceMeshChooserSession already temporarily disables hover-only for preview and
restores it on its own completion paths. Keep that authority and its existing
preview notifications; do not introduce a second override stack, fake pointer
movement or a menu command inside chooser preview. Existing Guide/Envelope/source
chooser presentation tests remain regressions.

## Cost contract

The C1 command is one setting read/write plus repaint delivery to the fixed panel
set. It does not traverse mesh storage or prepare any numeric/render source.
Painting may consume the existing local overlay, as it already does. Native menu
open/query/dismiss and each toggle must preserve that separation.

On a toggle, retain raw/canonical/Guide publications, mesh and frame packs, depth
Prepared objects, surface paths, point geometry and selected-coordinate identities.
No rasterization, FFT, effect preparation, Guide preparation, mesh copy, target
scan, source sample copy, JSON/XML write, scalar height/palette upload, frame preparation or
geometry/path projection is required. New owning metadata objects are bounded.
Work must not grow when unrelated layers, mesh vertices, Guide samples or history
entries grow.

A later real hover keeps its existing local hit-search cost and current-point
publication. Hover-only merely suppresses existing opposite work. Enter/leave,
toggle, menu dismissal and physical/quiet input completion must not add another
locate or prepare. A real coordinate edit while enabled retains its existing
local/canonical effects and exactly one inverse; that is a separate edit boundary.

## Original, native and actual Main sequence gates

Before production, seal the original menu/settings/Panel/hover-link authorities
and a bounded new fixture. Capture the actual row label/ID/tick and real menu
dispatch through false → true → false with a prior real two-update edit and
Undo/Redo. Record dirty/history unchanged by the option. First/repeat must match.

Reuse mature panel recorders to characterize outside → enter → changed hover →
leave for Time2D, Spectrum2D Magnitude/Phase, Guide, Envelope and both surfaces.
Observe pass presence/absence, retained current/selection and the inherited 2D
rails exception. Reuse existing original numeric products; do not write another curve
or expected-geometry algorithm. Existing TestSurfaceAuthoring hover/link capsules
and native point/navigation tests already establish substantial shared behavior.

The native model proof should couple menu activation to these owning products,
including the Envelope outside update and unchanged Time/Envelope depth visibility. Keep
one bounded unrelated-data expansion with operation/pointer-identity assertions;
do not add a large numeric oracle matrix. Cover source replacement, listener
deletion/load during notification, stale held activation and retained prior Redo.

Establish actual Main RED at the missing View row before using a future model.
Green normal/minimum DPR1/2 uses the real menu, representative selected points,
enter/leave screenshots, the 2D rail exception, opposite hover linkage and
one actual two-update edit/Undo/Redo while enabled. Menu opening/dismissal is
quiet after width settlement. Use existing read-only facts and counters; do not
extend setGuidePointOption into a production command substitute.

## Recommended files, deletion targets and completion

Production scope is the new neutral VertexDisplayOptions and one-row metadata;
SynthMenuBarModel adoption; new VertexHoverMenuModel; Main/composition/CMake wiring;
PresetSession/Publication's narrow notification; existing Time/Guide/Spectrum/
Envelope point facades and SurfaceOverlayModel. Depth-line model changes are not
planned: Panel2D's inherited always-draw policy is already represented. No DSP,
rasterizer, mesh interaction algorithm or shader edit is planned.

Delete the old C1 inline hover toggle and label after shared adoption. Delete any
new Qt-local visibility/link decision or broad refresh workaround. Keep Settings,
PointOverlayPresentation and PointHoverLink as the authoritative state/algorithms;
keep source chooser temporary override behavior. Do not change unrelated test
fixtures that deliberately set their initial display preference directly.

Complete implementation, refactor/style review, proportionate original/native/UI
verification, screenshot inspection and a coherent commit before marking this
slice complete. Remaining View rows and the broader parity goal stay open.


## Metadata seam and responsibility review

Baseline TimePointEditor133h/1,200cpp, GuidePointEditor118h/970cpp and
SpectrumPointSelection114h/945cpp own their respective admitted input/gesture
lifecycle and delegate geometry, transforms, hit testing and edits to existing
shared collaborators. The menu needs only their already-existing metadata routines:
Time Impl::metadata, Guide Impl::refreshMetadata and Spectrum Impl::publish. Add
one public presentation-only wrapper each; do not call refreshFacts, prepared
adoption, selection/frame preparation or pointer feedback. Envelope/Surface products
already derive display facts at publication, so their facades need publication only.
These wrappers introduce no new domain decisions into the oversized implementations;
extracting another input coordinator is not a prerequisite for this display option.

PresetSession267h/1,445cpp owns document/history routing and delegates notification
to PresetSessionPublication55h/216cpp. Add one terminal notification forwarder and
default listener hook; the publication owner alone decides batching, load clearing,
subscriber fences and reentrant delivery. No history, preference storage or repaint
policy moves into Session. Existing facade responsibilities remain toolkit input/
owning-product translation. The unchanged point/rail/GPU consumers retain projection
and resource ownership. Record final sizes and measured operation proof at verification.


## Original preflight qualification

The full Cycle-host preferences writer is already broken: CycleEngineConfiguration
inserts unnamed runtime globals through Settings::getGlobalSetting's map operator;
Settings::saveGlobalSettings writes those empty names and creates invalid XML.
The initial menu gate reaches correct raw3→2→3/ticks/history, then fails fresh-load
roundtrip3 with0. Actual Panel/rail/hover-link checks pass. Preserve the failed
source, logs and three paint receipts under build/qt-vertex-hover-integrated/
failed-original; build/vertex-hover-preferences-diagnostic.log contains the invalid
XML. This unrelated existing writer defect is recorded in ui-bugs, not repaired or
blessed as the new preference behavior.

The accepted fixture retains actual host menu/read/XOR checks and uses a normally
initialized Settings owner with its registered shared fields for the field-codec
roundtrip control. That establishes exact integer encoding for this field, not a
full Cycle-host preferences save. The native slice claims global retention across
preset replacement and unchanged storage ownership; restart preferences saving
remains qualified by the existing host defect. No fabricated native save path is
added. Initial fixture compilation also required retaining SnapshotView before
querying its deliberately deleted rvalue accessor; preflight source/log is retained.


## Current checkpoint

Sealed308inputs/1,152,896bytes at475b788a precede production. Original first2cases/
456assertions, repeat2/468 and post2/468 pass; all four receipts/30,529bytes are
exact. The corrected registered-field codec gate leaves all three original paint
receipts/23,767bytes unchanged from the failed host-writer observation. Binary hash,
source and fault qualifications remain under build/qt-vertex-hover-integrated;
no redundant binary copy is stored.

Main RED is2lifecycle pass/2sole missing vertexHoverAction failures, zero skips.
Initial427line source SHA256474b5c068b5442194a85cfaea9226e3869296bd3ec1cb6fef88f29767a3ea4ec
is archived. Native3cases/801assertions and existing publication3cases/16 pass.
The latter generalizes the prior two metadata tests across Inspector/Display;
no duplicate event harness or numeric oracle is added. Actual Main10checks each
DPR1/2 pass at normal/minimum sizes, including nonempty selection, real2-update
Time/Delay edits and inverses, opposite-link phases, held source replacement,
actual isolated paint and exact retained rail pixels. Final GPU counters prove
unchanged scalar height/palette uploads and allocations.

Menus5eachDPR1/2, Audio10, Surface authoring19 and source chooser6 pass. Color
passes four crop-free8/0 runs at alternating DPR1/2 after the capture correction
below. All11 no-legacy checks pass. Three tidy units exit0 with no new diagnostics;
five old Publication advisories are classified against475b788a. Packaged app starts
audio, captures1920×1016 and exits0. Normal/minimum/DPR1/2 point/popup evidence is
reviewed. Manifest, exact original comparisons, source hashes and all preserved
preflights live in build/qt-vertex-hover-integrated.

Refactor/style review confirms one owner each for raw setting intent, metadata,
opening identity, notification lifetime and mature point/link policy. New shared
Options18h/21cpp, descriptor7h, menu56h/58cpp and Publication56h/234cpp remain narrow.
Time135h/1,204cpp (+4cpp), Guide120h/975cpp (+5), Spectrum116h/946cpp (+1) add only
existing-metadata delegates; Session270h/1,449cpp (+4) only forwards notification.
Main788 and QuickTestMain1,585 changes are composition; the test-only item grab
helper12h/63cpp owns actual readback, not a renderer. No domain algorithm, depth
model, DSP producer or shader changes. Diff/style/hot-loop checks pass. Deletion
targets for this slice are complete; V2 production and unrelated user dirt remain
untouched. Existing pending-source admission/paint policy remains authoritative;
the display event does not force preparation or admit a stale borrowed snapshot.


## Integrated GUI capture correction

The first integrated GUI run fails7/10 despite native owning-model3cases/801assertions
and unchanged C1post2/468 passing. It exposes fixture assumptions, not an attributed
product defect. Qt6.5.3 QuickTestResult::grabImage calls grabWindow and crops using
item-local x/y: alpha tests see the opaque backdrop and nested crops can sample the
window origin. Primary source/local SDK proof and failed captures are retained in
build/qt-vertex-hover-integrated/qt-item-grab-boundary.txt and gui-first-failed.

Use a bounded test-only QuickItemPaintFacts helper over standard grabToImage for
actual item-only pixels, alpha presence and normalized RGBA hash. It never changes
visibility, context or sources. Original source/counter/selection assertions stay;
all2D rail pixels must hash identically and actually paint while outside points
have no alpha. Full-window/canvas evidence keeps the existing correctly mapped
captureViewport helper. Initial427line RED source remains archived.

Other fixture setup corrections restore Waveform through the real compact tab
before Time editing, admit actual edge-pole coordinates inside the surface plot,
and dismiss a still-open retired popup before a genuine new opening. No point hit,
original hover/selection/undo expectation or production visibility behavior is
changed to accommodate the fixture. Item captures are explicit measurement work;
changed overlay visibility still repaints through the toolkit. The no-upload
contract concerns unchanged scalar height/palette textures, not changed overlay
paint contents. Matched general repaint performance remains separate open work.
