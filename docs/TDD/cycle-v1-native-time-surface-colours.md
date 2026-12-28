# Cycle v1 native Time Surface Colour menu

Status: implemented and verified after Audio35c5e39b. This completes the named
colour workflow; the broader original View menu and frontend remain incomplete.

## Bounded visible delivery

Complete the original View → Time Surface Colour submenu, including every
Canonical, Experimental and Legacy style. Keep the existing working Waveform
waterfall entry and its WaveformViewState owner. This completes one visible View
workflow; it does not complete the entire View menu or the frontend.

Use the existing OriginalMenu rows, Qt-owned submenus, opaque striped background
and captured opening-model/document ownership. No custom popup/input mechanism,
generic settings framework or replacement renderer is required.

## Original authority, grouping and stable identity

`TimeSurfaceStyles::entries/menu` owns the labels, order and grouping.
`ScalarSurfaceTimeStyle` owns stable saved integer values. They deliberately have
different orders; never use the visual row index as a saved style value.
`SynthMenuBarModel::TimeSurfaceFirst` is 2000 and C1 item IDs are 2000 + saved value.

| Group/order | Exact label | Stable string ID | Saved value | C1 menu ID |
| --- | --- | --- | ---: | ---: |
| Canonical 1 | Greyscale | greyscale | 7 | 2007 |
| Canonical 2 | Icy Hot | icy-hot | 5 | 2005 |
| Canonical 3 | Blues | blues | 2 | 2002 |
| Canonical 4 | Bullion | bullion | 13 | 2013 |
| Experimental 1 | Recipe 19 | recipe-19 | 12 | 2012 |
| Experimental 2 | Recipe 18 | recipe-18 | 11 | 2011 |
| Experimental 3 | Recipe 17 | recipe-17 | 10 | 2010 |
| Experimental 4 | Recipe 16 | recipe-16 | 9 | 2009 |
| Experimental 5 | Recipe 15 | recipe-15 | 8 | 2008 |
| Legacy 1 | Icy-hot 14 | recipe-14 | 6 | 2006 |
| Legacy 2 | Bipolar + Detail | bipolar-detail | 0 | 2000 |
| Legacy 3 | Bipolar (Colour Only) | bipolar | 3 | 2003 |
| Legacy 4 | Bipolar Shaded | bipolar-shaded | 4 | 2004 |
| Legacy 5 | Blue Depth + Directional Detail | blue-detail | 1 | 2001 |

The root submenu contains the four Canonical choices, a separator, Experimental
and Legacy submenus in that order. Each nested group contains its five choices.
No shortcut is defined. All fourteen original choices are active, not placeholders.
The optional default row supported by TimeSurfaceStyles::menu for other callers
is not present in this View submenu and must not be invented here.

## Same-style dirty policy and saved state

`SynthMenuBarModel::menuItemSelected` accepts only entries found by
TimeSurfaceStyles::find. Every valid choice writes DocSettings::TimeSurfaceStyle,
marks edited without undo, calls Waveform3D::updateTimeSurfaceStyle and requests
Waveform3D repaint. This includes selecting the already-selected style.

Preserve that distinction: repeated selection is a persistent edit for dirty
policy, while Waveform3D::updateTimeSurfaceStyle returns before gradient/bake work
when the effective material is unchanged. Do not copy Audio's different-value-only
policy, add a history entry, clear an existing Undo/Redo branch, finish unrelated
authoring input or make an older inverse restore this no-undo option.

Settings remains the sole preset storage/codec. CycleEngineConfiguration registers
TimeSurfaceStyle with default 2 and reset-when-missing enabled. Existing JSON/XML
save/load already carries it. ScalarSurfaceMaterial::timeSurfaceStyleFromIndex
maps unknown stored values to BlueDepth for rendering; retain that fallback and
the original effective checked style without adding a second saved field.

Do not broaden the slice into malformed-file recovery. One bounded cost edge
needs review at the gate: WaveformSurfaceModel currently keys preparation by raw
saved index, whereas C1 compares validated effective styles. An unknown raw value
followed by selecting Blues may therefore cause a redundant local preparation.
Characterize this independently of normal saved styles; preserve effective-style
cost if a narrow cache-key correction is needed, with no new validation algorithm.

## Existing shared and native rendering path

The actual original path is ScalarSurfaceMaterial/GLScalarSurfaceRenderer, not
the spectrogram palette. Waveform3D updates the shared material, regenerates its
gradient and marks its existing texture bake. Preserve that C1 lifecycle.

Qt already implements all fourteen saved materials:

1. GraphicProductsModel observes StateChanged and a changed TimeSurfaceStyle.
   Its existing queued refresh can have an empty DSP Request. It updates cached
   time-surface state and publishes after its normal settlement boundary.
2. WaveformSurfaceModel reads the same owning TimeColumns. A changed style calls
   shared ScalarSurfacePresentation::prepare with ScalarSurfaceMaterial::forTimeStyle
   and the existing original scale/offset facts.
3. ScalarSurfaceItem consumes that immutable Prepared product and owns QRhi/QSB
   texture/uniform lifetime. Navigation projects the same product; it does not
   prepare another height field or upload unchanged textures.
4. Genuinely ragged products retain the original ColumnSurfacePresentation Builder
   and shared palette generation. Their existing counted local projection/scratch
   work is not a zero-work path and must not be replaced by another algorithm.

Existing TestWaveformSurfaceModel coverage exercises every saved style and asserts
unchanged canonical TimeColumns/sample values, unchanged GraphicProducts work,
no Guide preparation or Mesh copies, correct evaluated output and one local scalar
preparation per changed effective style. That cost matches the active C1 baked
surface path described below. Keep this proof and its numerical/render references;
add only the effective-equivalent cache edge, without another evaluator.

## Smallest missing command and metadata boundaries

There is no user-facing native style command yet. Extract the existing validated
Settings write into a tiny Cycle-specific style state/command boundary consumed
by both C1 and native hosts. Its accepted-valid result must distinguish acceptance
from a changed effective material so same-style dirty behavior stays explicit.
It owns no history, toolkit object, GPU context, canonical preparation or observer.

Keep TimeSurfaceStyles as the one descriptor owner. If Qt needs neutral grouped
rows/group captions, expose those facts there and make its JUCE menu builder use
them too; do not copy fourteen labels or Experimental/Legacy grouping into QML.
C1 retains its existing Waveform3D update/repaint and EditWatcher dirty delivery.
Native retains its existing guarded markModified/StateChanged publication, which
already reaches GraphicProductsModel's style-only path. No new broad View event
bus or parallel coordinator is needed for this submenu.

Qt translates static grouped descriptors once and binds authoritative checked
facts. Capture the model and existing document FileContext at root View opening;
nested style groups use that same receipt rather than recapturing on submenu open.
Model/document replacement invalidates held activation. Copy delegated command
facts before callbacks that may destroy the facade; Qt owns physical cancellation,
Escape, outside dismissal and keyboard traversal. Do not use local checkable
auto-toggle state as the persistent selection owner.

## Exact invalidation and cost contract

Open/query/dismissal and valid same-style selection add no canonical preparation,
height rebuild, Guide work, source sample copy, layer/mesh scan or texture upload.
Same-style selection still performs the original dirty publication.

A different visible rectangular effective style prepares/uploads its local scalar
height/material product, proportional to this surface's values. This includes
palette-only transitions in the active C1 path. Reuse canonical TimeColumns and
harmonic/dependency caches, leave the spectral surface/raw curves unchanged and run
no envelope/FFT/effects/Guide preparation. The canonical generation must not advance
just for colour. Invisible/empty surfaces retain their visibility policy.

No deep Mesh copy, XML/JSON serialization, history scan or work proportional to
unrelated mesh/Guide/audio content belongs in menu capture or activation. Explicit
Save/reopen is the existing serialization boundary for persistence verification.

## Gates, deletion targets and remaining View work

Before production, freeze the original descriptor/material/menu dispatch and a
small actual C1 fixture. Record literal fourteen labels/IDs/group order/ticks,
all choices, same-style dirty behavior, prior real edit Undo/Redo retention and
Save/reload behavior. First/repeat receipts must match. Do not regenerate old
waveform/render oracles to accommodate a new menu implementation.

Establish actual Main RED at missing Time Surface Colour before reading a future
model. Green normal/minimum DPR1/2 checks use physical canonical/nested choices,
actual visible material changes and checked ticks, quiet opening/dismissal,
same-style dirty/no-rebuild, retained earlier inverse, private Save/reopen and
stale held release after replacement. Use existing preparation/upload counters
to distinguish local material work from forbidden canonical work.

Delete C1's local style write/validation decision after both callers share it;
delete any duplicated Qt labels/grouping or direct QML Settings writes. Keep the
existing renderer/preparation owners and Waterfall route. Refactor/style review,
focused original/native/UI checks and a coherent commit remain required.

Other genuine View options remain separate: scales/tags, hover-only vertices and
point sizes need precise metadata notifications across existing consumers; stage
selection needs the existing canonical coordinator and source/Scratch lifecycle;
detail reduction affects real reduced drag preparation, not ordinary quiescent
rendering. Sample Display Interpolate/Wrap cycles feeds VisualDspSamples and stays
unsupported with native sample workflows. Commented OpenGL/dead enum-only entries
are not active rows to recreate. Do not add placeholders or claim full View parity.

## Verified active C1 cache boundary and narrow correction

The active provider and panel cache must be traced together. A conditional reuse
test of the GL key does not establish the work of the shipping Waveform3D path.

Waveform3D.cpp407 supplies VisualDsp::getTimeArray(). VisualDsp.cpp203 returns the
existing wave/preEnv/postEnv/postFX buffer according to DrawWave and ViewStage.
A pure style command changes neither selector nor those arrays: E3Rasterizer.cpp24
ignores non-Update requests; VisualDspUpdater.cpp30 prepares stages only for Update;
Interactor.cpp1127 handles Repaint by requesting the panel repaint. With no
coincident numeric/resize work, the source address and values therefore stay put.

However, Waveform3D does not override DataRetriever's scalar revision methods.
Panel3D.h35–36 supplies revision 0 and hasStableScalarSurfaceRevision=false;
Panel3D.cpp532–547 passes those actual facts into GLScalarSurfaceRenderer.
ScalarSurfaceUploadState::needsUpload immediately returns true for unstable data,
even when source, dimensions and material's height recipe happen to match.

The decisive outer boundary is Panel3D's baked surface cache. A different effective
style makes Waveform3D::updateTimeSurfaceStyle regenerate the gradient and request
a surface bake. Panel::render260 calls Panel3D::bakeTextures/drawSurface, so the next
actual GL scalar draw prepares/uploads heights. This includes 2↔7↔3 and 0↔1 palette
transitions. A same/equivalent effective style returns before requesting the bake;
the later Updater Repaint draws the existing surface cache, without another scalar
draw or height upload. Every valid selection still delivers the original dirty
notification. Pending unrelated updates can legitimately require their own bake.

The shared GL key still supports finer reuse for genuinely stable providers:
source address/revision, dimensions, value scale/offset, relief and blur radii are
the height key; palette/lighting/bounds are not. Blues 2, Greyscale 7 and Bipolar
Colour Only 3 have equal height keys, as do Bipolar Detail 0 and Blue Directional 1.
That conditional reuse is exercised by the opt-in V2 Trimesh provider, which
actually overrides the stable-revision methods. It must not be attributed to the
unstable C1 Waveform3D provider. No shared-height/Builder/Prepared/RHI refactor is
required or authorized for this menu slice.

The required native correction is only effective-equivalent saved indices:

- WaveformSurfaceModel's rectangular key and FallbackSource's ragged key must
  compare ScalarSurfaceMaterial::timeSurfaceStyleFromIndex results, using the
  existing validator. Do not add another validation or sample-equality algorithm.
- GraphicProductsModel continues exposing raw saved style and settling its empty
  canonical request. Raw 99 stays 99 until an explicit valid command stores 2.
  Once both map to the same effective BlueDepth material, retain the rectangular
  Prepared identity, local preparation counts and GPU texture; retain the ragged
  palette and strip product until another real viewport/data change requires it.
- Actual effective changes retain existing local preparation, material/uniform
  publication, height upload and ragged gradient/strip work. ScalarSurfaceSource,
  ScalarSurfacePresentation, ScalarSurfaceUploadState and ScalarSurfaceItem keep
  their current ownership/API/cache contracts unchanged.

Preserve existing fourteen-style numerical and image references and their actual
changed-effective-style counters. Add a compact raw 99→Blues 2 proof for rectangular
and genuine ragged data: raw fact changes and dirty publication occurs, but owning
local products, preparation/upload counts and canonical/Guide/Mesh-copy work stay
unchanged. Retain same-style, navigation, empty and lifecycle coverage. Do not
regenerate references to accommodate a new menu or infer work from the key alone.

## Neutral descriptor linkage

TimeSurfaceStyles.cpp currently combines find/id metadata with PopupMenu building
in one archive object. A native call to find would therefore pull that GUI menu
implementation. Move Entry, the one table, find/id helpers and group captions/order
into `UI/Presentation/TimeSurfaceStylePresentation.{h,cpp}`, retaining their
TimeSurfaceStyles namespace. Keep `UI/Panels/TimeSurfaceStyles.{h,cpp}` as the JUCE
menu adapter; its header includes the neutral descriptor header and declares menu,
and its implementation contains only that menu translation. Native/Core include
the neutral header directly. Existing C1/V2 includes and calls remain compatible
without changing their menu API. Delete the moved definitions from the old pair;
there is one descriptor owner, no forwarding registry or duplicate table.

Relevant baseline sizes are WaveformSurfaceModel77h/284cpp and
TimeSurfaceStyles45h/52cpp. Expected production growth is only the accepted style
command, small grouped metadata/menu projection and effective-key correction;
file size alone does not establish correct authority or completion.

## Original gates

The original289line fixture is frozen, SHA256
d7787a3299f3575f95829a7929f5e4bbe02e8d49734671875359b94be85deacf.
Its234source dependencies/942,265bytes are frozen at35c5e39b before production.
First3cases/6,602assertions and repeat3/6,611 pass. Three files/160,287bytes are
exact; frozen binary SHA256
7792191ef9e9172a7ea483566fa1a68a89ccd6a1224d6de43ea0b4f3251f23bc.
This proves actual menu/dirty/cache-request/history/codec behavior, with no claim
of a headless GL upload measurement. The active provider/cache cost trace above
qualifies that protocol observation.

Actual Main normal/minimum RED reaches missing timeSurfaceColourMenu before the
future model:2lifecycle checks pass,2sole missing-submenu failures,zero skips.
Frozen368line fixture SHA256
756d7196017606ce26565a61028ff148cfcb659c2cf0305ceb97e6463b31fb18;
its original changed-effective-style preparation/upload expectations remain.
No proposed palette-only cost calibration was applied after the source authority
correction above. Logs/source/binary/receipts and driver live in
build/qt-time-surface-colours-integrated.

Shared implementation owns only neutral descriptor linkage, accepted display
setting intent and effective-equivalent rectangular/ragged cache keys. A narrow
TimeSurfaceColourMenuModel is exported as nativeViewMenuModel for this submenu;
its UI timeSurfaceStyle is the effective checked value. Settings/GraphicProducts
retain raw saved values. Root View captures the one menu context; descendants
inherit it. Session, Waterfall and GPU ownership remain with existing owners.


## Current integrated checkpoint

The app/view/model/C1 build succeeds. Native menu plus surface17cases/1,760assertions
pass, including all14 original numeric styles and effective-equivalent rectangular/
ragged identity/cost. C1post3/6,611 passes against unchanged original files. Main's
first8checks at each DPR1/2 pass, and all11 no-legacy checks pass. Four tidy units
have no new diagnostics; two unchanged WaveformSurfaceModel getter diagnostics
are classified against35c5e39b in the evidence package.

A repeated Main run hit SIGSEGV139 during deferred QML teardown after private Save/
reopen minimum. GDB identifies QQmlElement<QQuickApplicationWindow> destruction →
QQmlContextData::emitDestruction, not a source/model/renderer frame. One of five
further debugger runs reproduced it. Preserve the
[failed fixture](../../build/qt-time-surface-colours-integrated/qt-crash-fixture/tst_time_surface_colours.qml),
[attempt receipts](../../build/qt-time-surface-colours-integrated/teardown-attempts.json)
and [destructor identification](../../build/time-surface-colour-teardown-attempt-5.log).

Cleanup now waits for Main's qualified second close: confirm pending Discard,
await visiblefalse, then release the temporary window. This independently repairs
the fixture's previously abandoned close continuation, but
[close-ACK alone still reproduced the crash](../../build/time-surface-colour-view-close-settled-dpr1.log).
Removing Main's redundant Save-window Qt.callLater also
[failed to eliminate it](../../build/time-surface-colour-view-retire-fix-dpr1.log);
that production experiment was restored exactly. It is not an attributed fix.

The controlled fixture change replaces inline Component{Main{}} with a retained
Qt.createComponent('../qml/Main.qml'), preserving createTemporaryObject, close ACK,
all assertions, actual popup captures and product code. Qt6.5 installContext links
document-root contexts onto a shared QObject; its
[composite creator](https://raw.githubusercontent.com/qt/qtdeclarative/v6.5.3/src/qml/qml/qqmlobjectcreator.cpp)
instantiates the composite type and then installs the wrapper's context. Loading
Main.qml directly removes that fixture wrapper layer and is closer to production's
engine.load(Main.qml). It can still have other linked/caller contexts; this is a
verified creation-path distinction, not proof of an exact Qt defect or application
cause. Main's nested composite-context lifetime remains the working hypothesis.

The first direct-component normal DPR1 run
[passes8/0 with all captures](../../build/time-surface-colour-view-direct-main-dpr1.log).
Five normal repeats at DPR 1, 2, 1, 2, 1 each exit 0 with 8 passed/0 failed/0 skipped;
the exact logs/results are in the
[receipt](../../build/qt-time-surface-colours-integrated/direct-main-repeats.json).
This establishes repeated proof for the direct-component fixture, while retaining
the failed wrapper recipe and qualified cause above. No SDK or production lifecycle
change is retained from this diagnosis. See Qt6.5
[dynamic object lifetime/deletion guidance](https://doc.qt.io/qt-6.5/qtqml-javascript-dynamicobjectcreation.html).


Final verification: menu/Audio each DPR1/2 pass5/0 and10/0 respectively; File12/0,
Save7/0, Erase16/0 and surface-authoring19/0 pass. Packaged app starts actual audio,
captures1920×1016 and exits0. Normal/minimum/DPR1/2 canonical, Experimental and
Legacy popups and representative material captures are reviewed. See
build/qt-time-surface-colours-integrated/manifest.json and regressions.json.
The original three receipts remain byte-exact after extraction. No new semantic
expectation, numerical/render oracle, shader, DSP preparation or Session API was
introduced to make the menu pass.

Refactor/style review finds one owner for metadata, accepted setting intent,
menu context and existing cache decisions. Neutral descriptors49h/42cpp replace
JUCE metadata45h/52cpp with adapter15h/27cpp; WaveformViewState24h/39cpp,
Qt model64h/110cpp, QML76 and WaveformSurfaceModel77h/289cpp remain cohesive.
Main762, QuickTestMain1573 and existing C1 menu459 are wiring-only changes; the
larger native Session is unchanged. No V2 production change or scalar math in hot
loops is added. Four tidy units exit0; two old getter advisories are preserved
with their baseline classification. Diff/style checks pass. Deletion targets for
this slice are complete; the remaining View preferences are separate visible work.


Later verification qualification: the hover-slice regression reproduces the deferred
Main teardown crash despite direct component construction. Current GDB confirms a
null QQmlContextData::emitDestruction receiver through invalidate and Main's
QQmlElement destructor; no exact callback/Qt cause is established. Color's image
comparison now reuses standard item-only grabToImage hashes and deletes its
unnecessary temporary crop QObject/context. Original material-change, one-height-
preparation/upload, history, Save/reopen and held-context assertions remain.
The first crop-free8/0 pass and subsequent repeat receipts live in
build/qt-vertex-hover-integrated. Existing five direct-wrapper passes were limited
proof, not a universal fix. No product lifecycle or SDK change is retained.
