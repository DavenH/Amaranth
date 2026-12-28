# Native Waveshaper mesh chooser and commands

Status: **implemented and verified**. The overall frontend parity train continues with IR chooser/authoring.
Pencil is committed at `ea799829`. This is the next visible Waveshaper slice under
the continuing frontend parity goal. Freeze the unchanged original commands before
production extraction. The captured source/dirty/clipboard facts and intentional
native corrections and integrated verification are recorded below.

## Scope and original owners

Deliver Waveshaper's existing selector, live mesh preview, accept/revert, Copy,
Paste, padded Double and Save as one complete visible slice. `WaveshaperUI::init`
constructs `MeshSelector<Mesh>(repo, this, "waveshaper", "mesh", false, true, true)`:
folder `waveshaper`, extension `mesh`, vertical pullout, commands above the catalog,
version updates, Double enabled. `WaveshaperPresentation::Frame::selector` already
owns its original 22px slot; native controls currently reserve but omit it.

The inventory's “chooser/model/deconvolve” wording combines separate owners.
Waveshaper has no model or deconvolve button. `Waveform3D::buttonClicked` routes
model to `WaveformInter2D::modelAudioCycle`, and deconvolve to
`IrModellerUI::deconvolve`; both require WaveLoaded and DrawWave. IR's separate
Model Audio Impulse action routes a loaded impulse through
`IrModellerUI::modelLoadedWave`. Native Time controls reserve model/deconvolve
slots without drawing actions; native IR draws Load/Unload but reserves its third
wave slot. General sample/DrawWave remains unsupported. Do not add fake actions or
make that larger sample workflow a prerequisite for Waveshaper chooser progress.

## Existing shared route and ownership

| Existing boundary | Reuse unchanged | Literal Waveshaper facts/new boundary |
| --- | --- | --- |
| `MeshPresetCatalog<Mesh>` | Directory merging, eager gzip/XML decode, version migration, cube property reset, fresh selected-file reread, owning decoded meshes | `waveshaper`/`mesh`, version updates; no alternate catalog or loader |
| `MeshChooserModel::OwnerFacet` | Qt catalog/menu token transport, timer, command dispatch, Save facts/errors, lifecycle invalidation | Thin Waveshaper facet; no family branches in Source/Guide facets |
| `MeshSelector.qml`, `MeshPresetMenu`, `MeshSavePopup` | Captured owner/token, category hover/accept, attached popup, Save UI, teardown | Supply existing frame selector rectangle and the new chooser model |
| `MeshPreviewLease` | Durable target/token, expected-preview retirement, revert revision, original 50ms leave, owning replacement lifetime | Waveshaper admission and source binding/preparation facts |
| `MeshLibrary` | Current target stamps, preview pointer, atomic replacement, clipboard deep copies and compatibility | GroupWaveshaper only; audio then model exclusion; no second clipboard |
| `Mesh::twin` / `MeshPresetSaveFile` | Mature structural transform / file locate, validation and write | Both twin paddings are Constants::WaveshaperPadding; user `waveshaper` Save root |
| `Waveshaper` | FX rasterizer, transfer generation, audio/resource locks, effective-source listener | Keep source policy with this owner, exposed through its existing GraphicSource seam if needed |

Use a narrow Waveshaper session/command owner. Guide's in-place Paste/Double and
Before/Prepared/Finished contract is the closest existing route. Envelope Paste
clones a typed marker-bearing mesh and replaces storage; that would change
Waveshaper's original identity and does not fit. Reuse the shared lease rather than
copying its token, preview, stale-ticket or retirement state machine. Do not add
effect branches to SourceMeshChooserSession or copy Guide selected-Single work.

Native Session owns input completion/retirement and history/publication. Before
replacing or mutating storage, finish admitted point/Pencil/group input and pending
source work; retire current/scalar selection while old vertices are valid; recheck
load generation, target and owner after callouts. The command owner owns audio/model
exclusion, storage and source completion. Toolkit callbacks run outside model
exclusion. Keep the incoming/retired mesh and catalog alive across foreign observers.

## Source semantics that must not be flattened

`WaveshaperUI::getCurrentMesh` calls `Interactor::getMesh`, which reads the durable
current mesh, including while preview is active. Original Copy and Save therefore
read durable storage; do not copy Guide's effective-mesh reads for those operations.

Original preview calls `MeshLibrary::beginPreviewMesh`; revert calls endPreview;
the effect's `effectiveMeshChanged` calls `Waveshaper::setMeshAndUpdate`. That method
binds the effective mesh and prepares both raw FX and transfer even when disabled;
empty geometry clears the transfer. This differs from point-edit
`updateDspSync`, which keeps the disabled transfer unchanged.

Original plain accepted selection calls `WaveshaperUI::setCurrentMesh`: mark edited
without undo, install current mesh, clear selected/current, post update. Base Paste
deep-copies into the durable current mesh and calls the same set-current path.
Double calls `Mesh::twin(padding,padding)` then `postUpdateMessage`. Same-pointer
Paste/Double's post-update calls updateDspSync and retains disabled transfer;
it must not be replaced with unconditional setMeshAndUpdate. Preserve actual
callback/preparation phases after capturing them; updater hooks do not count
synchronous preparation calls.

The old untargeted accept has an ownership defect: `setCurrentMesh(int, Mesh*)`
does not clear group.previewMesh. If accepted with a hover preview active, that
borrowed catalog candidate remains effective, while the durable slot becomes the
freshly reread selection. The inherited empty retirePreview cannot protect it from
the next catalog clear. Correct this with the already-proven targeted
MeshPreviewLease::replacePrepared path, which consumes the preview and installs the
owning incoming mesh atomically. Preserve original plain-accept numeric facts
separately; prove corrected preview-to-accept ownership and preparation explicitly.
Do not dereference a stale borrowed pointer or certify the unsafe alias as parity.

The current GraphicSource's prepareBoundEdit is already the correct same-pointer
Paste/Double source operation after the durable target is stamped and preview is
retired: it checks the prepared owner binding and delegates updateDspSync. Add only
the missing quiet bindMesh and full bindAndUpdate chooser operations, backed by
the existing effect owner. A prepared replacement completes binding/raw/transfer
before native consumers claim bindingPrepared. Do not prepare in both a command
and its effective-mesh listener, add a cache, or use edit preparation for disabled
preview/binding changes. Detailed completion/deletion proposal follows below.

Two literal old-policy facts need an original receipt before implementation:
the base Waveshaper `canPasteMesh` returns true even for empty/incompatible clipboard,
and Waveshaper Double has no explicit dirty call. Do not quietly import Guide's
ready-only menu gate or dirty result. Any intentional correction belongs in the TDD
with before/after behavior; neither is an unresolved product-design dependency.

## Bounded shared owner and source completion proposal

Choose a `WaveshaperMeshChooserSession` using the existing lease, with only
Waveshaper admission/audio/source facts, and a `WaveshaperMeshCommands` using the
mature clipboard, twin and Save functions. The session's result should carry
accepted/currentTarget/canonicalRefresh/bindingPrepared, as Envelope already does.
Native Session/C1 client supply Before/Prepared/Finished; they retain toolkit input,
selection, dirty and publication policy. No callback reaches back from GraphicSource
to an owning native editor, and no new mesh, source cache or transaction owner is added.

To avoid a third copy of Guide's in-place mutation lifecycle, the existing
MeshPreviewLease can gain one `mutatePrepared` companion to replacePrepared. It owns
captured target/lease admission, retiring an expected preview, checked Before,
rechecking after callouts, applying one nonthrowing local mesh write under the
model gate, stamping its target, then source completion outside the model gate. Publication remains a caller
policy: Guide emits its existing PreparedContent; Wave in-place commands emit none. The caller keeps its existing audio exclusion;
the domain write supplies only clipboard deepCopy or twin, and source completion
supplies only its owner-specific preparation/result facts. Finished balances the
toolkit gate on every exit. Keep the captured lease revision as well as target
currentness so a same-target successor cannot admit the old callback after retirement.
This method extracts GuideMeshCommands::Mutation/releaseTarget; delete those local
lifecycle decisions when Guide calls the shared path. Source's distinct voice and
publication policy stays untouched. No registry, family enum or strategy hierarchy.

The exact facade additions/delegations are:

| Operation | Existing authority and required completion |
| --- | --- |
| Quiet prebind/retire | Extract `waveform.cleanUp(); waveform.setMesh(mesh);` from `Waveshaper::setMeshAndUpdate` into an owner `bindMesh` method with the same audio/resource locks. Expose GraphicSource::bindMesh and isBoundTo; the facade never writes its borrowed legacy rasterizer directly. Lease BindDurable uses this before a closing observer can destroy the catalog. |
| Binding replacement | GraphicSource::bindAndUpdate delegates the existing setMeshAndUpdate body. The typed replacement's Prepared hook clears logical selection and completes the real source before releasing toolkit gates and notifying clients. This retains unconditional transfer preparation and empty-table clearing. |
| Preview/revert | Preserve ordinary MeshLibrary Preview listener completion through setMeshAndUpdate. Quiet prebind contains no sample pass; the subsequent effective-pointer notification performs the one binding preparation. Expected-pointer/revision retirement must leave a successor untouched. |
| Same-pointer Paste/Double | Cancel/retire preview first, perform mature in-place write and stamp target, then call the **existing** GraphicSource::prepareBoundEdit(newTarget, sameMesh). This reuses checked updateDspSync and disabled-transfer retention. It is not a new binding operation. |
| Prepared raw publication | Add the existing three-argument MeshLibrary listener overload to Waveshaper. Skip certified PreparedContent only when its owner is already bound to the notified effective mesh; otherwise retain ordinary setMeshAndUpdate. Keep the two-argument entry for current callers/tests and all normal/load/Preview behavior. GuideCurvePanel already uses this cause-aware listener contract. |

Do not infer that one method invocation means exactly one raw sample pass in the
old plain-accept path: setCurrentMesh and its later postUpdate have separate phases.
Capture their callback-visible source states and real updater hooks before deciding
which source completion the extracted command certifies. Use existing diagnostics and exact original products; no pointer-address equality
or JSON normalization substitutes for semantic proof.

Exact old decision sites removed from WaveshaperUI are setCurrentMesh's direct
dirty/library/clear/post-update sequence; previewMesh/previewMeshEnded's raw library
calls; and doubleMesh's direct twin/post-update. MeshSelectionClient inheritance,
its default Paste/Copy/Save path and selector's pointer-retirement ownership move to
one `WaveshaperMeshSelectionClient` with weak toolkit framing, as Guide does. Retain
only thin preview delegates where existing runtime proofs use them. The new client
returns durable storage for Copy/Save, declares retiresReplacedMesh, overrides
retirePreview and captures Save tokens. Destroy selector before client. Retire its
active preview at the same Initializer free-UI/engine-quiesce boundaries already
used for Guide, while the audio/source services live. WaveshaperUI's parameter,
authored painting and independent source-repaint listener remain its responsibilities.

Baseline review sizes: WaveshaperUI 356/111 cpp/header, GuideMeshCommands 215 cpp,
GuideMeshChooserSession 136 cpp, MeshPreviewLease 201/71 cpp/header. The extraction
must remove the named UI and Guide lifecycle sites, not merely move another copy
behind callbacks. Review resulting line counts/interfaces before adding behavior.

## UI boundary

Expose `selectorRect` from `WaveshaperControlsItem` as a translation of
`m_frame.selector`; wire one `MeshSelector` in the existing controls QML and close
its transient UI at the existing application cleanup boundary.

`HoverSelector::paint` uses atlas `(7, horizontal ? 6 : 7)`. Native
`MeshSelectorItem` currently hardcodes `(7,6)`, so add a literal orientation
property to that shared renderer/QML and select `(7,7)` for Waveshaper. Keep Source,
Guide and Envelope orientation unchanged. Reuse existing menu/Save geometry and
text/ink; do not draw an effect-specific popup or resize recipe.

## Required proof before closure

Freeze original full source/compiler/binary and capture actual GUI/core lifecycle
before extracting its C1 client. Compare exact storage order/six coordinates,
raw FX, transfer, selection/current/frames/paint, callback order, dirty/history and
updater cadence for enabled and disabled preview A/B, delayed leave/reentry,
cancel, preview-to-accept, Copy/mutate/Paste, padded Double and saved-file reload.
Include empty mesh/recovery and stale load/target/owner destruction so borrowed
catalog storage cannot survive as an active rasterizer pointer.

Pointer-down/catalog open may enumerate/decode the catalog once. Hover changes
perform only the required selected Waveshaper render/transfer; repeated same preview
and stale tickets should be quiet according to actual C1 behavior. Accept rereads
one selected file and transfers ownership. Copy/Paste retain one affected-mesh deep
copy each; Double retains twin's one copy/transform; Save retains one selected-mesh
serialization/write. Count operations and scale unrelated Guides/history while the
edited mesh stays fixed. No unrelated preparation, serialization or mesh copies.
Navigation only reprojects owning products. Exact original/native counts are verified in the final checkpoint below.

Add one physical GUI workflow at both supported sizes/DPRs: selector/popup placement,
category hover and restoration, accept, commands and Save. Render the original
vertical pullout. Prove existing source/Guide/Envelope chooser regressions stay green
and CycleQt remains free of legacy UI allocation. Preserve rejected evidence.

## Deletion and negative boundaries

Move mature behavior behind one C1/native-shared owner; replace WaveshaperUI's old
selector client mutation/preview delegates with a thin lifetime-aware client, as
Guide does. The selector must be destroyed before its client and retire active
previews while services live. Delete the old mutation/preparation decision sites;
do not leave fallback clients in parallel. Review added responsibilities/line counts
before growing the parent editor or PresetSession again.

No Wave model/deconvolve, IR authoring/chooser, general sample importer, new DSP,
new undo policy/inverse, alternate twin/fitter, or duplicate preview coordinator.
There is no known user-facing ambiguity for the Waveshaper-only slice. Its owner source-completion boundary and original-gated Paste/Double/callback
facts are implemented and verified below.

## Current characterization and integration checkpoint

The original pair is sealed at
`build/qt-waveshaper-points-integrated/chooser/receipt.json`: enabled/rt0 has19
phases, disabled/rt1 has14; first/repeat each pass2 cases/855 assertions and both
files are byte exact. A separate selected-current Double case adds six phases,
first/repeat1/282, without changing the earlier files. Its receipt is
`chooser/selected-double/receipt.json`. All fourteen earlier point, membership,
Curve, group and Pencil reference files remain exact. Derived facts are in
`chooser/original-observations.json`; raw files remain untouched.

Actual Main RED is established at both DPRs in
`build/qt-waveshaper-mesh-chooser-integrated/qt-main-red-receipt.json`: normal-enabled
and minimum-disabled each physically click the original visible23x24 reserved slot,
then fail only because no shared menu opens. Each process has two setup/cleanup
passes, two expected failures, no skips and normal exit. Source/binary hashes are
fixed; sixteen screenshots show the blank slot and existing controls. Production
wiring and the complete actual-Main workflow are verified below.

Original preview preserves the durable current, selected vertices, all four moving
packs and idle box while prepared geometry comes from the effective preview.
Native preview must retain that single durable cache/input snapshot and use the
existing pure prepareGeometry/currentPoint cores for owning preview paint. It
must not install preview geometry as admitted input or clear durable frames merely
because the resource is temporarily bound to a preview. Copy/Save use durable
storage; direct core Copy/Save retain the preview, while common QObject popup
teardown is a separate retirement phase.

The selected Double gate proves retained original vertex identities as the storage
prefix, current/selected index2, all packs[1,0,1,1], every frame origin/lastValid and
sticky hit indices while the actual geometry moves. There are no new selection or
effective-mesh callbacks. Enabled/rt1 action drainage adds one Wave and one FX
Update; other stages/detail remain quiet. Native restamping must preserve these
live retained frames/current rather than treating Double as replacement storage.

Paste's selection notification occurs after the in-place copy with new storage
and empty current/frames, but with the preceding raw FX/transfer. Conditional
post-update preparation follows. Plain replacement instead publishes Content with
already prepared new raw/transfer, then clears/notifies. Its old Content callback
has foreign current=-2 and old live frames relative to the incoming storage; the
shared owner must retire those aliases quietly before invalidating storage and
label that correction explicitly. Keep the safe numeric source phases and normal
notification order exact; do not manufacture foreign native aliases.

## Native ownership and command-phase design

PresetSession is1513/282 lines. Add no fourth chooser command block there. A native
WaveshaperAuthoring collaborator will own its existing point editor and shared
Wave chooser/commands, with explicit stable references to history, inspector and
publication. Existing waveshaperPoints() remains a thin getter; a new
waveshaperAuthoring() getter supplies the chooser facet. Move the existing Wave
point-source callback out of the session. Move the existing generic vertexChanged
publication formatting into PresetSessionPublication and delegate unchanged,
including other existing callers. This removes responsibilities from the large
session rather than introducing another parent callback bundle or family switch.

The shared Wave command owner retains original stage order. Its per-call phase
facts distinguish storage-written/document feedback, selection notification and
completed post-update preparation; toolkit clients translate those events to their
existing frame/dirty/repaint owners. Replacement binds/prepares before raw typed
publication, then selection feedback precedes the existing postUpdate pass.
Paste notifies selection after writing but before conditional preparation. Double
retains vertices/frames and emits no selection notification. Reuse
MeshInteractionRefresh::postUpdate for preparation/active/realtime eligibility;
do not recreate that policy in Qt or the client.

The generic lease must not publish every in-place mutation. Original Wave Paste
and Double emit no effective-mesh callback. Guide's completion helper retains its
existing Single -> Finished -> Prepared -> PreparedContent publication; Wave omits
that library publication and reports its completed local/canonical source facts
through its domain completion. No generic source-family branch is introduced.

Core canPaste/clipboard and clean-Double metadata need explicit policy labels.
The original client reports Paste enabled with an Empty clipboard, and clean
Double leaves dirty=false despite changed geometry. Native command availability
must use the real compatible clipboard state, and successful native Double must
mark the document modified without adding Undo, matching the already established
real-write saving correction. Preserve the original captured facts and qualify
these UI/persistence corrections rather than rewriting the reference silently.


## Native composition and final verification

`WaveshaperAuthoring` owns the existing point editor and the shared chooser/commands.
Its only policies are finishing native point/inspector input, framing the per-call
storage/selection/source phases, real-write document feedback and issuing the
existing source refresh product. Shared effect/lease/clipboard/twin/file owners
remain authoritative. Its library subscription adopts owning point paint after
the pre-existing effect listener has prepared a changed effective source; it does
not prepare DSP or install a preview as admitted point input.

Per-command history scopes and a checked lifetime cell survive callbacks without
owning the service. The editor retains its own checked input ticket: quiet alias
withdrawal precedes destruction, Written restamps the single cache, Selection
retains the original notification phase and Prepared adopts the source. Input
completion cannot suppress required durable source publication merely because a
newer input receipt exists. Stale history/load/service state suppresses all native
callbacks; shared source completion still checks accepted durable binding.

The existing generic `vertexChanged` refresh formatting moves unchanged from
PresetSession to PresetSessionPublication. The native Wave service uses that same
owner, including its publication scope. Its StateChanged feedback does not change
any MorphDragState fact (load generation, primary axis or sample mode); those facts
remain reconciled by the session's document/morph/settings paths. No second morph
invalidation policy is introduced. PresetSession falls from 1513 to 1501 lines and
loses its Wave callback/observer ownership; its other incomplete boundaries remain
outside this slice. Review the editor's command/input composition and final file
sizes before closure; no size reduction alone establishes architectural parity.

## Applied C1 command client and source seam (verification pending)

The shared WaveshaperMeshChooserSession/Commands now own the captured preview
lease, durable Copy/Save, checked in-place clipboard/twin write and literal
Written/Selection/Prepared source phases. Their per-call callbacks are copied
before cancellation or other foreign boundaries and are never stored by the
session. Before consistently receives the old durable mesh, including replacement;
the Wave wrapper translates the generic lease's incoming-mesh callback fact.
The shared mutation owns Paste's quiet logical-selection clear before deepCopy;
replacement clears logical selection before source observers. Adapters retire
their borrowed current/frame state and deliver the selection notification.

WaveshaperGraphicSource delegates quiet binding to the effect owner and reuses
MeshInteractionRefresh::postUpdate for conditional raw preparation and original
active/realtime global eligibility. It returns preparation/dispatch facts rather
than calling a toolkit or adding another source pass. Quiet binding is extracted
from the existing setMeshAndUpdate body; raw/transfer code is unchanged. The effect
listener recognizes certified PreparedContent when already bound, so typed
replacement does not prepare again during raw publication. Preview/revert retain
the original full binding listener, including disabled transfer preparation.
In-place Wave edits publish no library content callback.

WaveshaperMeshSelectionClient is the sole C1 selector client. Its weak toolkit
callbacks retire detached identities through the existing retireMeshElements core,
balance audio/render gates, mark the original dirty policy, clear/notify at the
shared source phase, and translate completed local/global refresh facts. Double
keeps its live current/frames and originalMarkEdited=false; the separate native
real-write dirty correction remains explicit. Copy and Save retain the core token
and preview until toolkit exit. Save captures that token and reads durable storage.

WaveshaperUI no longer implements MeshSelectionClient or its direct setCurrentMesh,
preview-library, twin, default clipboard or Save mutation path. It owns the client
before the selector so the selector retires catalog previews through a live client.
Thin preview/availability delegates remain for existing integration proofs.
Preview retirement occurs on effect restoration and at both existing Initializer
free-UI/engine-quiesce boundaries while source services live. Empty-token cleanup
does not acquire borrowed audio resources or create new weak references after
client retirement. UI size is356/111 to350/109 cpp/header; its extracted client is
195/51. The shared session/commands are200/77 and95/33, and GraphicSource is83/36;
final review must remeasure after integration changes. These sizes are review
facts, not proof of completed parity.

The frozen pre-extraction chooser pair remains at
`build/qt-waveshaper-points-integrated/chooser/first`, and selected Double at
`chooser/selected-double/first`. Their source/compiler/binary recipes and raw
receipts are untouched. Live C1 cases now use `waveshaper-chooser-post-extraction`
and `waveshaper-chooser-post-selected-double` tags, schema
`WaveshaperChooserPostExtraction.v1`, distinct output names and
`CYCLE_WAVESHAPER_CHOOSER_POST_{ORIGINAL,EVIDENCE}_DIR`. They assert corrected
Ready-only Paste availability and owned preview-to-accept behavior instead of
expecting removed bugs. The original selected-Double `canPasteClient=true` field
also changes under the availability correction; numeric/storage/frame/paint and
source cadence remain its exact comparison target. Do not describe these new
receipts as byte-identical old chooser files. The fourteen older point/membership/
Curve/group/Pencil files retain their original exact-byte gate.

Final C1 verification passes16 cases/8,347 assertions under one frozen
source/compiler/binary closure, with corrected chooser/Double byte repeats and
all 14 earlier raw files exact. All 61 safe phase/callback snapshots match; only
explicit availability, typed-alias/cause and non-drawing Width retained-ink metadata
qualifications apply. Every actual draw command remains exact. Failed first
recipes and superseded closures remain preserved. The post-accept Paste recipe
opens a real second menu rather than reusing a consumed popup token.
Evidence: `build/qt-waveshaper-mesh-chooser-integrated/post-c1-reopened/receipt.json`.

Native focused checks pass 8 cases/327,180 assertions; related models pass 98 cases/
1,240,247, shared choosers 12/1,275, rendering 7/61,104 and publication 3/30, with no
skips. Publication tests use CycleNativeDocument_tests; the earlier model run's
unmatched publication tag is explicitly covered by this dedicated run. The final
cost case compares 17 phase vectors for enabled/disabled sources at 0/6 unrelated
Guides/history, covering mesh copy/serialization, catalog, cache/index/frame/hit,
source/notification and canonical counters. Guide preparations remain unchanged.
Existing stage/callback/durable Save and selected-Double identities remain exact.

Actual Main passes the complete normal-enabled/minimum-disabled workflow at DPR 1/2
(4 passes each, no skips), with 64 PNGs and stable inputs: preview/cancel exact
owning paint, accept, real Copy/Double/Paste, actual Save form, saved-category
hover/reload and prior Delay Undo/Redo. Repeat the same physical hover route for
image/current equality: popup closure can legitimately deliver a fresh canvas
hover beneath its last pointer position. Direct callback-clear/retained-input
parity stays separately exact. The zero-height compact Time chooser is an existing
layout limitation; real Guide-tab Copy supplies the incompatible clipboard setup.
No fixture seeds source/current/selection. Initial fixture lifetime/setup failures
and diagnostic pointer facts remain preserved in the evidence folder.

The full workflow retains the reserved-slot opening, orientation, containment and
command assertions. The redundant 151-line menu-only source is archived unchanged
under `red-proof/tests/`; its RED/GREEN receipts and exact hash remain preserved.
It is not added as another source-suite test. Shared pullout rendering now checks
both original atlas orientations within the existing rendering case.

The 20-unit LLVM18 production review has zero new/unresolved advisories; all 16 old
sites are reproduced against exactea799 source. Audit exits0 with the same 22 V2
warnings, whitespace is clean and no visualization hot-loop violation was added.
The controller is978/108 (+139cpp), service179/63, shared session202/77; the named
policy/deletion/composition review is in
`build/qt-waveshaper-points-integrated/chooser/tidy-review/final-review-receipt.json`.
All 39 watched production hashes match the checked sources. PresetSession drops
from 1513 to 1501 lines by delegating Wave ownership and publication formatting.

Debug and Release CycleQt build; legacy UI exclusion passes. The full Guide window
regression passes 20 tests. Actual Release Cello starts audio, captures 1920x1016 at
DPR 1 and exits0; normal/minimum menus, compact Save/category and Release scenes are
visually reviewed. Dark effect titles remain unchanged. No compiler/cache/version
wrapper or placeholder UI was added. Final evidence is
`build/qt-waveshaper-mesh-chooser-integrated/manifest.json`.
