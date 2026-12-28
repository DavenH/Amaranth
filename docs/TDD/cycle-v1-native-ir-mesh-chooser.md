# Original IR mesh chooser and commands in Qt Quick

Status: **implemented and verified; IR point authoring remains the next slice**.
Waveshaper chooser is committed at `37c9d0fb`. The complete frontend parity goal
remains active; this is the next visible slice, followed by IR point authoring.

## Visible scope and existing owners

Deliver the original IR selector, attached catalog/category preview, delayed
revert, owning accept, durable Copy/Save, same-pointer Paste and padded Double.
`IrModellerUI::init` creates `MeshSelector<Mesh>(..., "ir-modeller", "mesh",
true, false, true)`: horizontal pullout, commands below the catalog, version
updates and Double enabled. Double delegates `Mesh::twin(IRPadding, 0)`.

The shared `IrModellerPresentation::IRFrame.meshChooser` already reserves the
slot. Qt controls expose its parameter/resource rectangles but omit the selector.
Actual Main Cello at 1920x1016 gives a 64x165 control strip and the original
clamped slot `[20,146,24,15]`. A real splitter-5 drag produces 64x236 and the full
`[20,152,24,24]` slot. Preserve this geometry; do not force a new minimum control
height. At 880x540 IR is hidden by the existing layout. Characterize retirement
when hidden rather than inventing a compact popup. Existing actual-Main RED at
both DPRs fails only because the reserved slot opens no real menu:
`build/qt-ir-mesh-chooser-integrated/qt-main-red-receipt.json`.

Reuse these authoritative boundaries:

| Boundary | Behavior reused unchanged | Translation/new literal facts |
| --- | --- | --- |
| MeshPresetCatalog | Merged roots, gzip/XML decode, migration, fresh selected-file read and owning meshes | `ir-modeller`/`mesh`, version updates |
| MeshPreviewLease | Expected-preview retirement, target/token/revision admission, owning replacement and in-place mutation lifetime | IR admission and source binding; no second preview coordinator |
| MeshLibrary | Target stamps, selected vertices, clipboard compatibility, deep copy and atomic storage replacement | GroupIrModeller only |
| Mesh/SaveFile | Twin transform, one-mesh serialization, validation and file write | IR left padding and zero right padding; IR user root |
| IrModeller | Resource locks, both rasterizers, filtering/convolution, imported-wave state and deferred audio work | Narrow binding/preparation/result interface only |
| MeshChooserModel/OwnerFacet | Captured catalog/token, timer, commands, Save form/errors and teardown | Thin IR facet; no new family switches |
| MeshSelector/Menu/SavePopup | Original atlas, command/file rows, containment and attached Save | Horizontal=true, commands below catalog, shared frame rectangle |

Do not copy the Wave point controller or add point-input scaffolding. IR currently
has a real authored curve, filtered graphic impulse/spectrum and supported loaded
IR overlay. Point rails, selection, inspector and editing are the next slice.
Preserve the existing IR wave loader. IR modelling/deconvolution are separate
workflows; general DrawWave/spectral sample workflows and plugin hosting remain
outside the current supported scope.

## Source facts that differ from Waveshaper

`IrModeller::ResourceAccess` acquires audio exclusion, then the IR resource mutex.
`setMeshAndUpdate` cleans/binds the graphic rasterizer, binds the audio rasterizer
through `setMesh`, then calls `setPendingAction(rasterize)` for a nonnull mesh.
That request immediately calls `rasterizeGraphicImpulse` and queues the audio
rasterize action. These are separate facts, not one synchronous transfer product.

When not using a loaded wave, eligible graphic preparation invokes the existing
`rasterizeImpulse` path: `renderWaveformOnly`, owning raw publication, sampling,
filtering and graphic-product publication. When `usingWavFile` is true, it prepares
from the imported wave instead. A newly bound authored raw view may remain empty
even though the imported graphic product is valid. A nonempty graphic product or
pointer identity cannot certify authored raw completion or current audio content.

`Effect::process` invokes `audioThreadUpdate`/`checkForPendingUpdates` before its
enabled test, so a real audio block consumes pending resource work while disabled
too. `updateGraphicConvState` only configures the graphic convolver; it does not
drain audio actions. No chooser implementation may drain pending audio work just
to make a synchronous test pass.

Keep `isWavLoaded` and `isUsingWave` distinct. `audioFileModelled` can leave the
overlay loaded while selecting the authored mesh for actual impulse preparation.
Catalog preview/accept must not unload, model, trim or replace that imported wave.

Empty bindings are also distinct from Wave: null binding does not request
rasterization; a nonnull mesh with insufficient points may queue audio work while
retaining prior graphic/audio numeric data. Do not clear it as a copied Wave
policy or use sampleability as chooser admission. Characterize safe binding and
recovery separately from any retained-data limitation.

Normal impulse import has a second inherited source-completion defect. The actual
C1 route is `Dialogs::LoadIRWave -> IrModellerUI::loadWaveFile -> doPostWaveLoad`,
followed by display refresh and dirty feedback, without `updateDspSync`. The frozen
chooser gate explicitly performs that extra update before `imported-before`; it
therefore characterizes an already-prepared imported source, not normal loader
completion. Actual-Main `integrated-first` and `imported-graphic-diagnosis` preserve
the native failure: all 64 impulse and 32 magnitude values change at the first
chooser preview although the loaded wave and length were already 64. Correct the
shared owner's final import request after `usingWavFile` becomes true: prepare the
graphic from the loaded wave immediately and retain the existing queued audio
action. Do not add a native-only refresh or an audio drain.

Keep the older independent runtime oracle `build/ir-modeller-runtime-before.json`
unchanged (SHA-256 `d429059c247ffe7fa1ca7180e799557b01027c7d0d72ec1c1a632855aaa459dc`).
The actual post-correction capture leaves 59 of its 64 complete phases exact.
Only mono `import-before-explicit-refresh`, JSON `load-keeps-persisted-path-distinct`
and the three XML load/missing/false-loaded phases change. A single test reference
builder used by C1 proof and headless runtime clones only those five phases and
replaces their `graphicRaw`/`graphicFiltered` Float32 payloads and two graphical
output payloads. Sample counts, graphic block size/prefilter, codec state/XML,
authored rasterizer raw, every audio field/output and every other field stay exact.
Mono and JSON take graphical payloads from their independent original `refreshed`
phases. XML uses the frozen mono-refreshed impulse and unchanged XML postamp target
with the mature public `BlockConvolver` over the original six ramp-input blocks,
retaining its history across all three XML phases. It does not seed private IR DSP
or use the new post-correction capture as an oracle. The native real-WAV load
regression independently checks the known normalized 64-sample impulse under a
zero prefilter before any chooser action.

## Original command/global phases and the source gate

Original accepted selection marks edited without undo, replaces the durable slot,
clears/notifies current/selection, then queues `SourceIrModeller` unconditionally.
Same-pointer Paste deep-copies through MeshLibrary and calls that same setter.
Double twins the current mesh, then delegates the mature
`MeshInteractionRefresh::postUpdate` path: synchronous `updateDspSync` preparation
first, followed by a SourceIr request only when the desired effect is enabled and
realtime updates are enabled. Preview/revert use the existing library listener.

The named C1 SourceIr traversal is authored raw rasterizer -> IR UI repaint ->
canonical FX at PostFX. Before PostFX, raw/UI still run and FX is disconnected.
The IR DSP graph node is an empty marker and EffectPanel::performUpdate repaints.
The original runtime gate confirms a same-pointer Paste defect: its authored raw
updates through the graph, but it neither refreshes the graphic impulse nor queues
audio rasterization. Graphic impulse/magnitudes and audio retain the accepted
mesh through graphic-only work and a real 128-sample audio block. This is recorded
in audio-bugs. The shared correction for both clients will call the real owner's
updateDspSync after Paste selection, preserving the selection callback's earlier
source phase. Graphic preparation then occurs immediately and audio stays queued.
Keep the old observation and the focused failing regression; do not normalize old
numeric data or claim unchanged source cadence for this corrected command.

The original untargeted preview-to-accept path can also retain the catalog preview
pointer after replacing durable storage, as Wave did. Capture it only while the
catalog is alive, then retire it explicitly. Typed owning replacement must consume
that preview safely; no test may dereference a freed alias to certify parity.

## Intended shared/native boundaries (original-gated)

Add a narrow IR-specific session/commands/source facade over the existing lease.
Do not branch Wave's session or assume its prepared-height/transfer semantics.
The session owns only IR admission, audio/model/source sequencing and per-call
completion facts; the mature owners retain every numeric/domain algorithm.

Quiet pointer-only binding is extracted from the two existing rasterizer pointer
assignments under ResourceAccess. It preserves owning raw products until the
original full cleanup/bind/request phase; it performs no cleanup or preparation.
Existing `setMesh` alone binds only audio and is insufficient. Full
`setMeshAndUpdate` retains its original cleanup, both bindings and rasterize
request exactly once. `usesMesh` checks both rasterizers. A
cause-aware effective-mesh listener must avoid repeating an explicitly completed
binding during PreparedContent publication, while normal/load/Preview behavior
continues unchanged. Binding completion does not claim deferred audio settlement.

Command results carry acceptance/current target, retained-vertex policy, completed
owner binding/request framing, SourceIr intent and the original dirty-state fact.
Binding completion does not certify fresh raw/graphic output or settled audio.
The separate per-drain receipt certifies accepted raw work, while the original
owner retains graphic/audio requests and their observable pending state. Use only
facts needed by actual consumers; do not introduce a generic readiness framework.
Per-call callback/state copies survive foreign observers. Storage mutations hold
the model gate only for quiet local writes/stamps; callbacks run outside it.
Borrowed catalogs and incoming/retired meshes remain alive until safe retirement.

Keep ordinary C1 SourceIrModeller unchanged, preserving its observable asynchronous
raw/UI/FX boundary. Native typed completion carries a checked IR raw intent through
the one existing products queue. Raw executes under audio exclusion before the
calculation/Guide locks and before canonical early returns, then canonical FX
retains the current-stage PostFX eligibility. Raw intent is separate from ordinary
canonical refresh kinds: a raw-only/pre-FX request cannot promote upstream work to
All. Coalesce the latest current IR target and retain no borrowed mesh pointer.

Return an optional per-drain raw receipt {target, revision, owning raw snapshot},
not a sticky property on cached canonical columns. Legal empty raw and unavailable/empty/DrawWave/zero-
width canonical results still allow a valid raw receipt. GraphicCompletion::Source
only installs owning projection after preparation; it cannot perform the raw DSP
there because canonical FX has already run. IrModellerCurveModel binds the existing
completion service in the actual app, quietly installs layers/graphic data, then
notifies through a checked round/receipt. Keep independent resource-only model use
valid, ordinary Preview pulls immediate, and pending durable raw pulls withdrawn
through exact target/lifetime checks. Earlier queued local pulls need the same
guard; skipping PreparedContent alone is insufficient. Add no second work queue,
audio drain, or projection-side DSP.

Native routing now has a typed IR sourceLayerRefresh path in
GraphicProductsModel and its local consumer in IrModellerCurveModel. These
concrete typed routes preserve the original boundary; generic library content changes do not imply SourceIr
because the corresponding C1 listener only repaints. Keep local source publication
separate from canonical FX eligibility, rather than emitting broad
IrModellerChanged for every command. Add composition only to the
1501-line PresetSession; do not append a fourth large chooser command block.
IR point-editor ownership is deliberately not invented in this slice.

## Deletion targets, size and cost review

Replace IrModellerUI's MeshSelectionClient inheritance and selector-specific
setCurrentMesh/preview/end/getCurrent/double decisions with one thin C1 client.
Keep its externally used setMeshAndUpdate facade and unrelated modelling, controls
and drawing behavior. Destroy selector before client. Retire previews before C1
UI-resource release and engine quiescence, while audio/source services still live.
Native controls expose the existing frame rect and reuse the shared menu/Save
lifecycle, including hiding, preset replacement and window closure.

Baselines (cpp/header): IrModellerUI 690/142, IrModeller 657/199,
IrModellerCurveModel 145/75, GraphicProductsModel 604/172, CycleUpdater 388/91,
PresetSession 1501/284. Measure after values and name removed policy sites and
stable collaborators. Wave's 978-line point editor is not an IR template.

Implemented responsibility review: IrModellerUI is 686/140 and delegates selector
admission, preview retirement, Copy/Paste/Save and padded Double to the shared
session/commands through its 215/50 toolkit client. IrModeller is 678/205; one quiet
pointer-binding helper owns both rasterizer pointers, while the existing full
cleanup/request and graphic/audio algorithms retain their owners. The shared
source/session/commands are 85/35, 215/74 and 95/31. Neither adapter prepares a
convolution/filter itself or drains audio. Generic lease admission and durable
source checks are reused by Wave and IR without domain branches.

PresetSession is 1512/288: it only composes and retires IrModellerAuthoring
(125/59), which owns checked command/history/publication framing. The existing
oversized parent receives no fourth command implementation block. Its stable
collaborators remain the domain owners, history, inspector and publication.
GraphicProductsSource is 619/230 and retains the sole pending preparation policy;
GraphicProductsModel is 621/172 and coordinates its owning completion rounds.
A local shared ownership reference keeps that same source alive if an IR raw hook
retires the Qt products object; it adds no second coordinator or cache.
IrModellerCurveModel is 249/102 and translates owning raw/graphic products into
numeric presentation only. Raw intent, display binding, canonical FX eligibility
and deferred audio remain separate decisions with named owners.

Open may enumerate/decode its catalog once. Hover performs only required selected
IR source preparation. Accept rereads one file and transfers ownership. Copy/Paste
and Double retain their one affected-mesh copy/transform; Save serializes that one
mesh. Raw preparation scales with local authored points, filtering/audio work with
the required impulse. Scale unrelated Guides/history while keeping the IR delta
fixed and compare phase operation counts. No unrelated mesh snapshots, resource
serialization or canonical Time/FFT work belongs in command framing or navigation.

## Required verification and current state

Original gates are test-only `TestIrMeshChooser.cpp` and a narrow ConvTest pending
snapshot reader. All IR production remained untouched through the frozen gate.
Capture both bindings, six-coordinate storage, raw view, graphic impulse/mags,
audio byte products/pending flags, current/selection/four packs/paint, dirty/history,
callbacks and work. Separate immediate, UI, graphic-before-audio, real128 audio and
graphic-after-audio phases; preserve deterministic real timer-body characterization
and actual popup timing separately. Include selected Double and a supported loaded
wave while disabled. Never seed private DSP or force current/selection.

The three original cases pass twice, 265 assertions per run, with all three raw
files byte exact (5,544,227 bytes per run). Source/dependency closure is 4,511 inputs,
54,082,093 bytes and 643 actual compiler recipes, plus compiler/link/archive/object
hashes and the retained runnable binary. Imported loaded/using/resource facts stay
unchanged in every phase and callback. The first fixture failure was an inherited
asynchronous Delay slider notification, fixed only with actual message delivery
around unrelated Undo/Redo; its failed source/log/binary are preserved separately.
See `build/qt-ir-mesh-chooser-integrated/original-gates-receipt.json` and
`phase-summary.json`. The focused Paste source RED precedes its shared correction.

The final native focused suite passes 18 cases/97,784 assertions. Its single
17-phase chooser sequence compares 0/6 unrelated Guides/history separately for
enabled/disabled authored IR, preserves history and exact raw/graphic projection,
and requires zero Time/Envelope/FFT/envelope-grid or unrelated Guide work. Double
queues one raw stage when enabled/realtime and none when disabled. Boundary tests
cover pre-FX, zero width, nonsticky receipts, same-target preview before drain,
numeric reentry and retiring the products object from a real IR raw hook.

Related native 106/1,567,430, rendering 15/61,492, shared choosers 12/1,275,
publication 3/30 and legacy exclusion pass without skips. Actual Main full IR
workflows pass 4 cases per DPR at 1/2 (184 PNGs, stable inputs); 20ms leave samples
retain exact products at 21–23ms and the real delayed revert completes. Physical
mouse input uses delay 0 for the short interval, avoiding QtTest's implicit delay.
Full-size menu/Save/category/imported views, minimum retirement/restore, loaded
preset replacement and active-preview closure are verified and visually reviewed.
The Guide full-window regression passes 20 cases. No redundant narrow chooser GUI
source was added; RED and failed-prefix copies remain only in the evidence tree.

C1/core/Paste gates pass twice 8/689, with all four receipts 6,470,328 bytes exact.
The 101-phase original comparison has 62 whole phases exact and 78 exact apart from
the corrected Ready-only Paste availability. Durable coordinates, current and
selection, four frame packs, history, C1 dirty state, mesh cost and Guide work are
exact across all 101. Remaining owned-accept aliases/Paste source phases and the
fresh-popup route for the disabled Double are explicitly qualified; the original
captures/binary are unchanged. Final combined C1/core/runtime 36/14,191 passes, and
its four chooser receipts still match that sealed gate. Only test reference
qualification changed after the post-C1 source closure; final-c1/source-delta
retains those files. Runtime qualification is described below.

Eighteen actual LLVM18 translation units have zero new/unresolved advisories;
18 old sites uniquely match exact baseline 37c9d0fb source/headers, diagnostic,
column and mapped line. One new nodiscard advisory was corrected. The initial
clang process crash during a concurrent authorized edit is preserved without a
causal assertion; the frozen retry succeeds with all checks intact. Production
source hashes are stable, whitespace/hot-loop checks and architecture audit pass.
The audit retains the same unrelated existing V2 findings. Debug Qt and normal
C1, and Release Qt, build. Actual Release starts audio, captures 1920x1016 DPR 1 and
exits 0. See `build/qt-ir-mesh-chooser-integrated/manifest.json` for commands,
receipts, source identities, the full responsibility review and visual evidence.

## Normal imported-wave graphic correction and reference qualification

Actual FileDialog loading exposed a stale graphic prefix. Normal C1 follows
Dialogs::LoadIRWave -> IrModellerUI::loadWaveFile -> doPostWaveLoad; it does not
call updateDspSync afterwards. The chooser's original imported fixture explicitly
called updateDspSync before imported-before, so that reference certified an already
prepared source rather than the natural dialog prefix. Both old observations stay
unchanged. The GUI diagnosis records all 64 impulse and 32 magnitude values changing
only on the first preview; the focused native RED fails at known sample zero
(0.014425129 rather than0.5), with 42/43 assertions passing and normal exit 42.
Its initial validator's exit 1 assumption is separately corrected in the verified
receipt; no numeric expectation was weakened.

The shared doPostWaveLoad now calls the existing setPendingAction(rasterize) after
usingWavFile is true. It requests graphic recomputation immediately and retains
the normal deferred audio action; no UI-side audio drain was added. Native import
retains its pre-existing inactive-resource preparation. Legal empty-source guards
can still retain earlier products. This shared correction also applies to decoded
JSON/XML wave restoration, with all codec/resource/audio facts preserved.

The complete corrected C1 runtime capture has 64 phases: 59 remain exact to the
immutable original oracle, SHA256 d429059c247ffe7fa1ca7180e799557b01027c7d0d72ec1c1a632855aaa459dc.
Only five named phases differ: mono import before explicit refresh, JSON load
before explicit refresh, XML load without knobs and its missing/false-loaded
successors. Each differs in exactly eight payload paths: graphicRaw and
graphicFiltered nativeFloat32 in beforeAudio/afterAudio/afterGraphics, plus two
graphic output blocks. All other fields, metadata, sample counts, authored raw,
codec, resource and audio observations stay exact.

One test-only IrImportGraphicReference builder serves both runtime consumers.
Mono/JSON use the independent original mono/json refreshed graphic payloads and
output. XML impulse payloads use the same original mono-refreshed source; output
uses the mature public BlockConvolver with that frozen filtered impulse and the
original 128-sample ramp input/postamp. One convolver retains history across all
six XML blocks. Initial XML graphicBlockSize 1 and unchanged prefilter metadata
are preserved, rather than overwritten with a later 128-block phase. The helper
clones only five expected phases and never substitutes the corrected C1 capture
as its own expected result. No old oracle is rewritten; these frozen Float32
comparisons retain exact equality with no tolerance, skip or broad normalization.
The separate analytic known-WAV check uses a 1e-6 margin for the expected
zero-prefilter FFT round trip; it does not weaken an original parity comparison.

Evidence: import-graphic-red/verified-receipt.json,
imported-graphic-diagnosis.json, runtime-proof-import-graphic-comparison.json,
workflow-verified-receipt.json and final-c1/receipt.json under
`build/qt-ir-mesh-chooser-integrated/`.

Commit this coherent slice, then continue
[IR authored input](cycle-v1-native-ir-points.md) and the remaining frontend
completion criteria; this does not complete the frontend replacement.
