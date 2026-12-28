# Cycle v1 Envelope mesh chooser in Qt Quick

Status: implemented and verified. Supported Volume/Pitch/Scratch chooser commands
and shared C1 integration are complete; full frontend parity remains incomplete.
Deliver the missing original Envelope selector icon and working catalog hover,
load, cancel/revert, Save as, Copy and Paste for Volume/Pitch/Scratch. Full frontend
parity remains incomplete. Preserve unsupported WavePitch, absent Double/Open-file
commands and deferred 3D work. This is a chooser delivery, not a new generic framework.

## Authority and visible acceptance

Envelope2D::init creates MeshSelector<EnvelopeMesh> with folder envelope, extension
env, horizontal=true, saveAtTop=false, updateVersions=false, doubleApplicable=false.
EnvelopeControlsPresentation::frame.meshChooser owns the original 24px geometry.
HoverSelector owns screen-rectangle popup targeting; MeshSelector owns catalog
entry/leave/50ms revert and Save/Copy/Paste selection. Existing catalog ordering,
black popup background, row painting and Save warning/field presentation remain.

Catalog categories contain all envelope presets, independent of selected kind.
Default Save subfolder comes from EnvelopeInter2D::getDefaultFolder:
volume/pitch/scratch. User root is Directories::getUserMeshDir()/envelope/ and
extension env. Do not filter the load catalog to the default save subfolder.
MeshOpen is an unused legacy enum; Double is omitted. Add neither as a placeholder.

Qt must expose the existing meshChooser rectangle from EnvelopeControlsItem and
place the existing MeshSelector there. It is currently a missing property/widget.
Keep original short-height clipping. Main/app construction supplies a thin
EnvelopeMeshChooserModel owner facet; do not add chooser policy to QML controls.

## Existing shared algorithms and exact translations

MeshPresetCatalog<EnvelopeMesh> already owns eager gzip/XML decode, categories,
original property reset order, candidate ownership and one-file fresh reread on
accept. EnvelopeMesh's virtual read/write retain MainMesh and Loop/Sustain index
sets, sharpness clamping and missing-Sustain fallback. These bodies remain
unchanged. MeshPresetSaveFile already owns path/extension normalization and save.
MeshLibrary owns clipboard deepCopy/typed codec, captured slot replacement/stamp
and effective notifications. No adapter may copy these algorithms.

MeshChooserModel currently fixes Catalog=MeshPresetCatalog<Mesh>. Add a narrow
mesh factory fact at the existing decode/allocation boundary (or equivalently a
small typed catalog facet) so Envelope allocates EnvelopeMesh before virtual
readXML. Preserve the filename-derived object name and use that SAME factory for
preview and fresh selection. Default Source/Guide allocation remains Mesh. No
source-family enum/switch, second discovery loop, custom marker decoder or QObject
template framework. Existing typed C1 catalog and codec tests remain valid.

MeshPreviewLease already owns token, captured generation/group/layer/slot,
expected-pointer retirement, rehover revision and 50ms revert-ticket policy.
Compose it in a concrete EnvelopeMeshChooserSession. Concrete EnvelopeMeshCommands
owns Envelope command admission/completion only; MeshChooserModel's existing
OwnerFacet carries catalog/save facts and callbacks. Keep Source/Guide owners
unchanged except consuming the shared factory/default-folder extension.

C1 consumes the same session/commands through a narrow EnvelopeMeshSelectionClient,
owned by Envelope2D and destroyed after its selector. It reports
retiresReplacedMesh=true. Replace original EnvelopeInter2D preview/revert/raw
replacement bodies with shared delegates; do not append chooser state to that
797-line interactor. Retire active previews while graphical/audio services live.

## Original Envelope preparation and lifecycle

C1 previewMesh/previewMeshEnded take only render exclusion, bind the graphical
EnvRasterizer to candidate/original, perform Update, then refresh panel/depth.
They add no morph pull/reset or noise reseed beyond the original cross-point
update's inherent Time reset, and do not run canonical DSP or fetch voice meshes,
clear logical selection or toggle hover-only vertices. Preserve these distinctions
from Source3D and Guide preview. Capture actual selection ink rather than infer it.

Add an explicit shared Envelope graphical preview operation with an owning numeric
publication. EnvelopeGraphicSource::prepareCrossSection currently rebinds durable
current storage and must not be used unchanged. Candidate marker indices/guide
readiness must describe the bound typed candidate. Incoming/revert binding occurs
before any publication that can release its borrowed catalog. Revert then performs
local original preparation. Authoring remains inadmissible while the rasterizer
borrows a preview; no candidate topology is published as editable durable storage.

EnvelopeCurveModel currently queues Prepare for effective changes; that would
rebind durable storage. Consume the completed preview/revert through its prepared-
read/settlement route using actual current target/expected-binding facts, so queued
reads cannot outlive a candidate or relabel another slot's product. No new
coordinator or extra calculate pass. GraphicProductsModel currently ignores
Preview only for Source/Guide; make that existing cause uniformly local instead
of adding another family branch. PresetSession already ignores Preview.

C1 accepted setCurrentMesh resets input, replaces only selected layer mesh, marks
no-undo dirty, binds it, clears current/selection, refreshes controls, fetches
Envelope pointers via setEnvelopeMeshes, then performs original active global or
inactive local preparation. Native uses MeshLibrary's captured-target replacement
and owning retired object, preserving layer properties and explicit voice fetch.
Do not import Time voice-rasterizer recreation or Guide Single-table preparation.

Before replacement/paste, quiet-finish accepted Pencil/point/group/Curve/scalar
input while old targets exist, recheck Turn/history operation/source after each
foreign callback, then retire aliases before old vertices are destroyed. Prepare
incoming binding and source refresh before raw observers; captured Scratch channel
facts govern downstream refresh. File/paste change persistent state without a
chooser undo row; retain older unrelated Delay history and safely consume retired
Envelope inverses. Copy/Save/cancel create no document edit/history entry.

Save captures target plus default subfolder at open; group/layer/document changes
retire menu and Save form. Extend shared Context/open result/MeshSavePopup with a
literal default folder, empty for current Source/Guide. Preserve existing 300ms
warnings, text input keys and token-captured submit. The original client getter is durable even during preview: Copy and Save consume
the durable selected Envelope, whereas getMesh supplies preview rendering. Preserve
that distinction and verify Save before/after revert through the real codec.

## Bounded shared clipboard correction

All callers pass a layer GROUP into MeshLibrary clipboard methods. Copy stores
Envelope data in envMesh through dynamic type, but clipboardState and Paste select
storage using group==TypeEnvelope(2). Volume0/Pitch1 therefore select plain storage;
Scratch2 works by coincidence. Compatibility itself is same GROUP and must remain
so. The generic C1 Envelope client's canPasteMesh is always true and may call
setCurrentMesh/mark dirty even after a rejected/empty paste.

Characterize the real bug, then select typed clipboard storage once at the
existing MeshLibrary boundary, keeping compatibility/revision and virtual codec.
Do not add a private Qt Clipboard, serialize around the bug, broaden cross-kind
paste, or turn this into a general undo change. Accurate native disabled/rejected
Paste and no-op dirty behavior are explicit bounded qualifications to that old
client default. Confirm normal typed markers round-trip through the actual codec.

## Original characterization gate

Archive current control/input/Envelope/graphics/catalog/clipboard/save/lease sources
and fixture/executable hashes before production changes. Do not copy executables.
Reuse the existing real Envelope Fixture/primary V1/identity ledger/work observers,
with dedicated chooser-* namespace/env/tag and a compact actual-source sidecar.
No separate parity framework. When displayed preview differs from durable mesh,
record BOTH roles explicitly: Fixture.mesh/getCurrentMesh are durable because
EnvelopeInter2D qualifies Interactor::getMesh; its getMesh override and the graphical
EnvRasterizer expose the displayed candidate. Primary V1 combines durable topology
with the bound raw snapshot; the chooser sidecar names both complete roles. Keep pointer identities only in the numeric
ledger; no raw pointer is an exported comparison value.

Two cohesive source cases are enough initially:

1. **Menu/preview/accept.** Use the actual Envelope2D MeshSelector via a read-only
   fixture accessor, existing public prepareForPopup/mouseOverItem/mouseLeftItem/
   revert/itemWasSelected hooks and real catalog labels. Inspect menu rows/flags,
   default folder and disabled/absent command facts. Select two real env files
   such as scratch/brass-decay and volume/fast-attack, ensuring marker-bearing data.
   Capture before/open, preview A sync/UI, leave, rehover B, revert/cancel and fresh
   acceptance sync/UI/source completion. Use a timer callback boundary for exact
   semantic capture and real 50ms delay in routed Qt; do not pump unrelated queues
   merely to manufacture count stability. Repeat active/inactive accepted source
   refresh only where it selects a distinct path. Capture graphical noise/morph,
   raw samples/markers/selection, durable pointer/slot/props, dirty/history, catalog
   reads and existing canonical/Guide work. Preview must not mutate durable data,
   read a file again or fetch voices; prove actual available counters/bindings,
   and do not label an uninstrumented call count as measured zero.

2. **Save/clipboard.** Use a fresh isolated real fixture for Volume, Pitch and
   Scratch so clipboard history cannot hide the bug. Capture empty clipboard,
   copy current typed Envelope, readiness/group/revision, real Paste result and
   actual values/marker sets/dirty/source phases. Preserve same-group versus
   different-group compatibility. Add one small warm-plain clipboard probe:
   copy a real Time mesh, then copy Volume/Pitch, record misleading readiness
   and actual behavior separately from the valid typed oracle. If it asserts or
   destroys geometry, preserve that bug receipt, keep it isolated and fix the
   one shared storage-selection defect; do not weaken normal expected behavior.
   Use actual MeshPresetSaveFile/selected client getter and isolated user mesh
   root to save env with default subfolder; reload through the typed catalog and
   compare the real codec/markers. Probe before/after revert Save timing once.

Each capsule includes actual captured group/layer/slot, bound/durable/candidate
identity ledger, marker memberships/effective indices, all 6 values/topology,
prepared and retained raw samples, graphical morph/noise/flags, catalog read counts,
clipboard status/revision, command return, dirty/history and stage work. Preserve
prior Delay once and leave no borrowed preview active at fixture destruction.
Repeat complete successful sequences byte-exact; bug probes stay separately named.

## Reusable tests and concrete extension points

- TestMeshPresetCatalog.cpp already proves root/category ordering, duplicate files,
  eager read/one fresh reread, no cloning and typed Envelope marker codec parity.
  Extend that test only for the factory transport preserving identical Envelope
  output; do not rewrite its decoder or repeat the entire catalog matrix.
- TestSourceMeshChooserSession.cpp supplies expected-binding checks, frozen owning
  sample retention after catalog.clear, rehover tickets and publication callbacks
  that release a catalog during cancel/accept. TestGuideMeshChooser.cpp adds actual
  local curve comparison, audio/model gate assertions and no canonical/Guide work.
  Reuse these contract shapes for the concrete Envelope owner, with its own
  graphical source facts, not their Time/Guide numerical policies.
- TestSourceMeshCommands.cpp has real clipboard readiness/revision, incompatibility,
  Copy/Paste/Save and retained history checks. Add the small group-versus-family
  regression at MeshLibrary's boundary, then prove concrete Envelope completion.
- TestSourceMeshChooserModel.cpp/TestGuideMeshChooserModel.cpp already use
  NativeGraphicSessionFixture, findEntry, bounded event-loop await and publication
  observers. Compose EnvelopeCurveModel, current point/Pencil models and new thin
  chooser; assert settled preview is the candidate, canonical generation/work is
  unchanged, incoming typed mesh/dirty/binding is ready before publication, old
  timer/model/document callbacks cannot retarget or release successor storage.
- tst_guide_mesh_chooser.qml/tst_mesh_chooser.qml provide actual catalog/submenu
  entry helpers, rehover/revert, captured row owner/token, menu location, popup
  Save fields and no-canonical work. Reuse their high-signal routed scenarios with
  Envelope membership/Pencil tests' fresh-frame mapped image helpers. Main must
  construct/expose nativeEnvelopeMeshChooserModel in app and QuickTest fixture.
  Existing mesh facts cover durable values; add a test-only displayed marker read
  only if actual preview ink/native strict proof cannot establish the assertion.

## Complexity, refactor and completion criteria

Open retains original eager catalog cost; hover/revert performs one required local
Envelope product with zero fresh file reads/canonical DSP/voice fetch. Accept reads
one file, replaces one captured mesh and fetches original Envelope voice pointers.
Copy/Paste/Save may use the mature selected-mesh codec at command boundaries;
none is a live movement loop. Navigation reprojects immutable prepared products.
Operation deltas must not increase with unrelated Guide layers/resources, except
explicit original voice-fetch work on accepted replacement.

Before closeout, compare Source/Guide transport regressions, strict original/native
values/topology/markers/raw and phase costs, callback/catalog lifetime, stale
menu/save/group/load events and held-input retirement. Routed Qt must show the
original icon, black menu, actual candidates/preview/accept/revert and Save/clipboard
commands with visible original curve/marker results. Preserve coordinate/input
history from the completed Pencil slice. Review production diff/responsibilities,
style/size and actual production-size capture, then commit and continue inventory.

Deletion targets: missing chooser rectangle/widget; fixed generic allocation;
old C1 Envelope preview/revert/raw replace bodies; Preview-triggered canonical
work and durable rebinding; duplicated default-folder policy after shared facts;
clipboard group/family conflation. Keep mature codec/catalog/lease/save algorithms
and disabled Double/Open/WavePitch boundaries. Baselines: MeshChooserModel 350 cpp,
Guide session166, Guide commands215, C1 Guide client220, EnvelopeInter2D 797.
Do not mark implemented while any supported command, ownership or deletion target
is unfinished; record a partial checkpoint and continue the next bounded portion.

### Native orchestration size review before acceptance

PresetSession grows from 1,163 to 1,257 cpp lines (header 249). This is a
reviewed bounded orchestration exception: it composes its existing identity,
history, publication scope, inspector and authored child. It contains no chooser
codec, lease/storage algorithm, graphical preparation or canonical planner.
Stable collaborators retain those policies. Open/replacement now share one
finishEnvelopeInput sequence; only replacement retires aliases before storage.
The completion sink captures the existing session identity, so foreign preview
observers cannot cause a trailing call through a destroyed session reference.
Moving these roughly 90 lines into a wrapper requiring private session hooks or
another lifetime would redistribute orchestration without deleting a policy.
Further growth requires another responsibility review; do not append rendering,
persistence or interaction algorithms to this parent.


## Current verified gate

The original pre-fix chooser oracle passes 2 / 862 and repeats 2 / 1,024;
54 phases / 162 files match byte-exactly. Corrected typed clipboard behavior is
separately sealed as c1-fixed: 2 / 2,013 and repeat 2 / 2,181, with all 56 phases /
168 files exact. The numeric native comparison uses that independent pre-adapter
oracle. Getter/identity-ledger observation mistakes and the original clipboard bug
are retained under explicitly failed/pre-fix evidence, never silently replaced.

The actual C1 selector now uses the shared session/commands. Its real popup/token
reopens, captured Save and clipboard route pass 2 / 2,103 and repeat 2 / 2,271;
all 168 adapter files match byte-exactly. This is a separate transport proof,
not a byte comparison of its additional popup lifetimes with c1-fixed. A new
no-preview cancel/destructor fast path retires bookkeeping without touching the
audio service, which may already be destroyed in original fixture teardown.
An actual borrowed preview still retires with audio/render exclusion while
services live. The initial teardown-hang diagnostic is retained separately.

Native typed previews, active/inactive acceptance, durable Copy/Save, all three
Paste groups, stale catalog/selection/load and held Pencil retirement are covered.
Strong pending Prepare/Fit cannot be downgraded by completed preview reads, and
missing/destroyed canonical providers use the existing local preparation route.
The exact native chooser/reference/readiness run passes 10 / 230,891; final
chooser/readiness subset 8 / 25,596. Broader Envelope/Time/Guide selection and
inspector contracts pass 77 / 7,044,445, including strict chooser capsules;
its extra unmatched [envelope-chooser] filter is not claimed as coverage.
Shared typed catalog passes 3 / 1,182, local source preview 1 / 98 and Source/Guide
regressions 11 / 1,048. Unexposed voice-fetch/raw-detail counters remain explicitly
uninstrumented. No full processed-DSP parity claim follows from raw capsules.

Routed Qt selector tests pass 5 checks with zero failures/skips. They show the
original clipped icon rectangle, real candidates, black striped menu, typed
preview/revert/accept and Save/Copy/Paste results. Final original app capture is
1920 x 1016 at DPR1 with actual audio startup; full app and selected curve/menu/
Save crops are visually inspected. Shared overlay rendering passes 12 / 67,466,
and both native frontend boundaries pass. Existing routed Envelope points pass 15, controls 9, Pencil 5, Guide chooser 5
and Source chooser 6, all with zero failures/skips; details are in the manifest.

Deleted paths: missing Qt widget/property, fixed generic allocation, old C1
Envelope preview/revert/raw replacement bodies, preview-induced canonical work
and durable rebinding, duplicate default-folder policy and clipboard group/type
conflation. MeshPreviewLease owns shared Guide/Envelope replacement framing;
Guide's session shrinks 166 -> 136 lines and EnvelopeInter2D 797 -> 730.
MeshLibrary's existing 1,119/390-line implementation adds only one clipboard
storage fact; no second clipboard or domain algorithm. The reviewed
PresetSession exception above remains bounded. Final production/style review
finds no new hot-loop scalar math or remaining architecture blocker; audit
reports the same 22 unrelated Cycle V2 size triggers. clang-tidy is unavailable.

Evidence: build/qt-envelope-chooser-integrated/manifest.json. The independent
preset-load overflow is fixed in 949487fe; its evidence is separate. Unsupported
WavePitch/sample authoring, absent Double/Open commands and 3D remain unchanged.
Full frontend parity is incomplete. Continue the inventory's missing spectral/
3D/effect authored visuals, transport, menus, controls, morph responsiveness and
text-legibility work after the coherent chooser commit.
