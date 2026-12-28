# Archived migration evidence — not the current plan

Preserved on 2026-10-27 from `docs/TDD/cycle-v1-qt-quick-migration.md` before
condensing the active plan. The historical body below is unchanged and contains
superseded statuses, schedules and source line references. It does not describe
the current worktree or authorize another backend implementation train.

**Do not load this file as default session/compaction context.** Consult only the
section needed for a specific contract, oracle or provenance question. Current
goal, priorities and status live in the
[active plan](../../TDD/cycle-v1-qt-quick-migration.md): **get the original Cycle v1
frontend rendering and working in Qt Quick**.

---

# Cycle v1 Qt Quick frontend replacement

Status: **native-first implementation in progress**, authorized 2026-10-21.
Integration branch: `integration/cycle-v1-qt-quick`, based on
`fix/ubuntu-ui-issues`. Existing uncommitted work is preserved. The first native
slice is preset/mesh inspection, not a complete instrument or finished port.

## User direction

Target Cycle v1, not a Cycle v2 node-graph redesign. Use a dedicated integration
branch for a wholesale frontend replacement. Do not embed, wrap, mirror or keep
hidden legacy JUCE Components to make a Qt frontend work. The end state has one
Qt presentation tree and one authoritative engine/document implementation.
Keeping JUCE audio infrastructure is acceptable; retaining the old UI behind a
compatibility layer is not.

**Visual acceptance clarification, updated 2026-10-24:** the user requires a
faithful reimplementation of Cycle v1, not an intermediate UI redesign.
**“Pixel for pixel” means roughly 95–98% recovery of the original UI, not literal
raster/byte equality. Native font antialiasing is explicitly excepted.**
Qt replaces the implementation technology, not the panel arrangement, dimensions,
spacing, colors, assets, control placement or interaction model. The N1 viewer
composition and N6 authored-vertex sidebar below are diagnostic test surfaces;
they are not approved product UI and their completion is not visual port progress.
This supersedes their earlier visual contracts and the agent's interpretation of
permission to continue as approval for new editing controls.

Before the next presentation implementation, capture the original Cycle v1 at
matched platform/window size/display scale/preset/UI state and inventory its
actual layout and control geometry. Reproduce original sections in their original
composition, using the source/assets as authority and side-by-side/overlay/pixel
diffs as evidence. Preserve complete gesture/selection/linking/undo behavior via
shared domain extraction, not new substitute workflows. Preserve native hinted
text quality rather than reconstructing JUCE's blurry glyph coverage. Measure
same-state region/layout/asset fidelity, but do not mistake a changed antialiasing
pixel for a redesigned control. Small native sampling/edge differences may fit
within the 95–98% recovery target; missing/moved controls, large style changes or
simplified interactions do not. No further text-antialiasing approval is needed.
Do not build fake inactive panels, approximate original interactions or polish a
new diagnostic UI while the required domain boundary is missing. Useful domain
proof remains valid; the replacement frontend itself remains unfinished.

Clarification: the user explicitly accepts a minimal new JUCE
`AudioProcessorEditor` outer shell for plugin/native-host integration. This is
the sole presentation exception, not permission to retain old panels, controls,
widget-owned state, rendering, interaction or update policies. Compare against
the main branch or existing Cycle binaries for baseline evidence.

Ordinary native Qt-facing engine APIs are necessary, but must own or call
extracted non-UI behavior directly, not forward calls into old panels. A new
QObject facade over legacy Component-owned state would violate this direction.

## Pixel-parity implementation train (authorized 2026-10-23; in progress)

The user explicitly directed continuation until the faithful replacement is
implemented, rather than stopping after diagnostic/backend milestones. Preserve
all existing work and leave `.codex` untouched. On 2026-10-25 the user explicitly
authorized incremental commits of coherent, verified migration slices. Preserve
unrelated changes rather than sweeping the worktree into those commits. The
existing diagnostic window is not a visual acceptance target.

Design/ownership and ordered work:

1. **Reference evidence:** capture the existing original Cycle binary and its
   real component tree/state at matched size/DPR/preset, including collapsed and
   unified modes. Read filtered logs first; assertions/crashes remain failures,
   not successful proof. The checked-in capture wrapper is macOS-specific;
   Ubuntu uses bounded original-app automation plus an X11 window capture.
2. **Authoritative presentation foundations:** recover exact original PNG assets
   (no transcoding, V2 replacement atlas or runtime JUCE-image adapter); extract
   `PanelPair` split arithmetic and `MainPanel`'s original composition into shared
   Component-free geometry/specification. Original callers must delegate and
   delete their duplicated definitions. Keep Qt a literal rectangle/asset/event
   consumer, not another owner of layout or interaction policy.
3. **Original control rendering:** extract original presentation geometry/pass
   ordering where shared rendering is needed; preserve original sizes, labels,
   gradients, sprites, focus and enabled states. Do not replace original filled
   HSliders/compact control strips with stock Qt sliders/comboboxes.
4. **Shared interaction owners:** extract original viewport/grid and selection/
   linked-target/drag/collision/property behavior from `Panel`/`Interactor`,
   deleting old bodies. Generic JUCE input hosts still construct Components and
   are not the native boundary. One semantic history records the complete real
   mutation; no full-mesh movement snapshots or copied state machines.
5. **Headless instrument owners:** first extract Delay/Reverb/EQ state/codecs
   from UI into the existing processors, preserving numeric DSP and constructor/
   load semantics against an independently captured original-output artifact.
   Remove processor UI back-links and presentation-owned persistence. Follow with
   Unison, mesh-effect resources, domain layer locks/eligibility, envelope/oscillator
   state and whole-engine prepare/load/save ownership. Do not make one large
   adapter for unrelated effects or construct `Initializer` inside Qt.
6. **Faithful native composition:** replace diagnostic QML with original sections
   in their original composition as their complete behavior is available. Feed
   immutable pointer-free render products to Qt. Same-state overlays/pixel diffs
   and complete routed input/edit/downstream/undo sequences guard every region.
7. **Completion/deletion:** native audio, full preset persistence, original
   editors/controls/menus/dialogs and required lifecycle behavior must work; all
   prohibited legacy presentation dependencies and diagnostic replacement paths
   must be removed. Full replacement is still **in progress** until these gates
   are met. Plugin hosting remains sequenced after the native application.

Complexity: shared split/layout evaluation is bounded by the fixed original
panel tree, not graph/audio/mesh size. Original input/render costs must be
characterized per phase; do not falsely describe the existing selected-mesh
collision/rasterization as O(changed vertices). History itself must avoid the old
whole-Vertex owner-array copies. Resource preparation belongs to its domain
owner, not a Qt movement callback. Production-size and responsibility review is
required after every extraction; unexpected new switchboards are design failures.

Parallel lanes have disjoint write sets: original asset recovery; split/layout
extraction; direct-effect state/codecs; parent-owned baseline/build/integration.
No fake inactive panels or simplified stand-in behavior are acceptable progress.

### Pixel-parity train checkpoint (2026-10-24; replacement still in progress)

Reference recovery:

- The first `Component::createComponentSnapshot` image omitted GL surfaces and
  is **not** valid full-UI evidence. The user caught this omission. Both
  `build/cycle-v1-parity-component.png` and `build/cycle-v1-parity-os.png` now
  contain the verified X11 framebuffer (all surfaces/editors visible), SHA-256
  `ffa8bd5d0753005a2d6f1d29adb525baa806b3d82333766d2e261427696d8649`.
- `scripts/capture_cycle_v1_reference.py` now launches only its own original app,
  loads the preset at startup, exports real tree/state, verifies foreground PID,
  bounds and overlays, then captures the displayed framebuffer. It rejects
  focus/stacking changes, does not reuse or signal unrelated applications, and
  emits metadata/logs/report beside the image. CPU screenshot commands were
  removed from its fixture. **21 Python tests pass**; actual GL-inclusive proof
  is `build/cycle-v1-reference-workflow-proof/reference.png` with metadata/state.
  Crop is 1920×1016 at (320,64); DPR is not reported and was not inferred. The
  separately open `VisualDsp.cpp:73` assertion required `--allow-assertions`;
  this is usable visual evidence, not an assertion-clean runtime certificate.
- Exact generated PNG extraction via `scripts/extract_cycle_v1_ui_assets.py`
  produces original assets plus SHA/dimension/font/cursor provenance manifest in
  `cycle-qt/resources/cycle-v1/`. **18 Python tests pass**. Qt resources now embed
  them; the original 288×216 atlas is not replaced by V2's different atlas.

Completed shared boundaries (not completion of the frontend):

- **Layout:** `PanelSplitGeometry` now owns original rounding/clamp/dragger
  arithmetic; both old algorithm bodies were removed. Six cases / **133,528**
  assertions pass. `CycleLayout` owns all **44** original pair definitions,
  nine ratios/draggers, frame threshold/inset and child resolution. Legacy
  `MainPanel` consumes it, deleting numeric layout duplicates and 44 individual
  pair-pointer fields. Three cases / **79,996** assertions pass. Original
  collapsed/unified/tab behavior remains the reference; no placeholder Qt panels
  were added. `MainPanel.cpp` **1,228→1,185**, header **325→290**; new spec **196cpp/
  182h**. Remaining host lifecycle/focus/visibility responsibilities still need
  extraction, not relocation into a large Qt facade.
- **Viewport/grid:** `ViewportGeometry` owns exact original scalar/Buffer
  transforms, grid generation, zoom constraints/anchors/pan/range fit. Both old
  hosts delegate; native callers need no Components. Eleven cases / **983,378**
  assertions pass, including real ZoomPanel sequences/listener ordering and
  original Interactor snapping against the same buffers. Found/fixed the original
  inclusive 257th vertical-minor endpoint storage overrun by one extra float;
  partition placement preserves original SIMD alignment and bit-exact ramps.
  The user accidentally reverted only `validateRect`'s delegation; it was restored
  without reintroducing duplicate predicates. `Panel.cpp` **1,307→1,229**,
  `ZoomPanel.cpp` **431→343**, new core **304cpp/94h**. Existing broad `[panel]`
  tests separately reproduce Linux messaging teardown assertions, recorded below.
- **Selection geometry:** `MeshSelectionGeometry` owns ordered linked-target
  expansion, authored corner/owner resolution and projection facts. Old numerical/
  topology bodies were removed from Interactor; no new Qt selection algorithm.
  Ten cases / **182,331** assertions pass with diagnostics enabled, every link/
  corner, null-pattern/alias cases, ties/sentinel/range arithmetic and real caller
  provenance. `Interactor.cpp` **2,560→2,457**, new core **154cpp/51h**. Full
  input/drag/box/topology/history state machines are still unextracted.
- **Delay/Reverb/EQ:** existing DSP now owns normalized commands, enablement,
  version/default policy and persistence through `EffectParameterState` and the
  shared extracted `ParameterValueCodec`; old UI and ParameterGroup delegate.
  Removed three UI back-links in Initializer. The separately frozen original
  `build/direct-effects-before.json` has **32 exact state/sample phases**; baseline
  SHA `5838313fc4818f36b2ff10186d71c22041109a6fe179410e60ccb572c93acad7`.
  Integrated **12 cases / 983,485** and isolated headless **7 / 491,737** pass.
  Review's serializer-contention defect was fixed: bounded stack snapshots under
  a short gate, allocation/encoding outside; deterministically blocked encoders
  do not hold commands. No unrestricted realtime-safety claim for DSP sinks.
- **Unison:** existing owner now owns group/individual/order/indexed-voice command
  and codec/load-reconciliation policy; `UnisonCore` is unchanged. Initializer
  binds order publication directly to SynthAudioSource, not UI. Read-only selected
  voice values keep recreated/deferred controls aligned with their actual target;
  original compact labels are preserved. Save capture uses one registered point,
  monotonic per-voice copying and preallocated before-write preservation—not
  indefinite revision retries or whole-voice critical sections for indexed edits.
  Tests command before every capture step at 3/1,024 voices: one registration,
  3/1,024 copies, one preservation, constant indexed-edit work. Structural removal/
  reset/replacement may preserve the affected old range at that structural boundary.
  **80 frozen phases** remain exact; baseline SHA
  `dd7709a9b0511f5ebc87dfe87caea1a221541cad3c82554ed95b6bb0c1d168df`.
  Combined Unison/direct-effects tests **26 / 989,715**, isolated Unison **9 / 3,706**
  pass. `UnisonUI.cpp` **483→291**, DSP **647cpp/214h**, state **316cpp**; source/
  callback locks and snapshot lifecycle independently reviewed without blockers.
- **Waveshaper:** engine owns FXRasterizer, transfer/resources, selected/preview
  mesh notifications, enablement/gain/factor codecs. Original UI borrows the
  mature engine rasterizer via EffectPanel's optional supplied-resource boundary;
  it no longer supplies or prepares the engine waveform. FileManager's post-padding
  calls target the owner. No WaveshaperTransfer/Oversampler mathematics changed.
  `MeshLibrary::subscribe` is a lifetime-only RAII translation of the unchanged
  ListenerList notifications, used by effect and view; weak library lifetime
  supports both destruction orders. Engine virtual rasterizer writers—including
  the real CycleUpdater graph target—are gated audio→resource and delegate to
  FXRasterizer unchanged. The legacy mutable borrow is a deletion target when
  removing the old presentation, not a new native adapter. Review found and fixed
  dangling subscriptions and unguarded updater writes; tests notify after
  destruction, clear repository in both orders, and use real graph/Interactor
  writer paths with held locks. **44 frozen phases** remain byte-exact, SHA
  `a3c6fc1769cfd4e52a4a1cd6cdd8a963186e8763e50402580ce9ef48783071ba`.
  **20 cases / 188,260** and isolated headless **12 / 187,396** pass; related effect/
  guide-runtime tests **40 / 991,110** pass. UI **423→358cpp**; DSP **243cpp/100h**,
  state **154cpp/63h**; MeshLibrary **773cpp/237h**. Independent follow-up review
  confirms both ownership blockers resolved. EffectPanel configures dimensions
  only for its owned fallback, never the borrowed engine resource.

Control rendering and unresolved acceptance:

- Extracted HSlider's original immutable position/geometry/pass products into
  shared `HSliderPresentation`, deleting the old numerical geometry. Constructor,
  physical input/timer/lifecycle and MorphSlider insertion order remain unchanged.
  A **pre-extraction** real-HSlider oracle captures 20 variants × 2 scales × 3
  passes (120 images plus ARGB arrays) under `build/hslider-legacy-oracle/`.
  Legacy **4 cases / 673,997 assertions** match the frozen oracle exactly.
- Qt `HSliderItem` is a literal native image/text/paint backend, registered and
  resource-wired but not used as a substitute workflow in diagnostic Main.qml.
  It has no input handler; full original gesture ownership is still required.
  It reuses existing SDK gradient/blending policy rather than copied rasterizer
  algorithms. Fractional native font shaping restores every tested integer label
  anchor and glyph count at the original 7.4-height role. Shared **6 / 202** pass.
- Canonical native rendering target builds. With the frozen oracle, **6 contract
  cases / 238,324 assertions pass** (exact fills/interiors, scanline/disabled
  pass, anchors and value-change bounds). However **the zero-tolerance whole-image
  gate FAILS: 107/120 images differ**. Text coverage/antialiasing and native texture/
  edge sampling remain different; the gate is not weakened or called passed.
  Evidence: `build/parity-foundation-{controls,pixel-gate}.log`,
  `build/hslider-native-proof/{comparison.png,fractional-font-comparison.png,
  gap-analysis.json,receipt.json}`. Qt item **365cpp/82h**, shared **152cpp/119h**.
- **Resolved by the user on 2026-10-24:** native font antialiasing is explicitly
  excepted, and the intended fidelity target is 95–98% original-UI recovery, not
  zero changed raster pixels. The zero-tolerance gate above is historical evidence
  of an overly literal acceptance interpretation, not the current requirement.
  Replace it with region-aware fidelity checks plus original geometry/assets/
  state/interaction tests. Preserve the diagnostic comparisons, but do not spend
  further effort matching blurry JUCE coverage or imperceptible sampling bytes.
  This approval does not permit redesigned controls or incomplete fake sections.

Post-clarification control and property slices (2026-10-24):

- HSlider now uses ordinary QPainter/QLinearGradient and shared native text,
  removing the excessive literal pixel-compositor/cache scaffolding. Calibrated
  regional gates accept **120/120 captures** while rejecting missing fill/text/
  feedback and shifted geometry. Worst measured background/fill/border/feedback
  similarities are **99.90/99.72/97.24/99.78%**. Shared **5 / 195**, isolated native
  **8 / 125,351** pass. Historical raw-byte differences above are not the target.
- Original Knob geometry/pass products are shared in `KnobPresentation`; the old
  widget delegates while retaining input/lifecycle/formatting. `KnobItem` uses
  shared `NativeControlText` and measured native glow, not a copied blur kernel.
  Frozen real-Knob oracle: **50 captures / 100 images**; legacy **212,616 exact
  assertions**, shared **4 / 102**, combined isolated native **13 / 145,418** pass.
  Knob **50/50** regional captures pass. Evidence: `build/knob-native-proof/`.
- Original base IconButton policy is shared in `IconButtonPresentation`, including
  state/effect priority, fixed atlas placement, highlight, power and outline.
  Original IconButton/MiscGraphics helpers delegate and keep SDK caches. Native
  backend uses original images; semantic input remains a separate open
  boundary. Frozen original **624 captures**, legacy **882,042 exact assertions**,
  shared **50**, isolated native **28,155** pass; **624/624** regional captures
  accepted. Evidence: `build/icon-button-native-proof/`. Native glow/shadow sampling
  is measured approximation within the visual target, not whole-UI completion.
- `VertexPropertyEditing` owns the original six-slider summary, float baseline,
  ordered linked-target scalar edits, clamp/collision and exact rollback; original
  `VertexPropertiesPanel` delegates and shrinks **931→811cpp**. Inverse packets
  preserve aliases but are not yet product history. New **8 shared / 6 legacy**
  cases pass canonically: **45,316 shared / 5,323 legacy assertions**. Full
  routed gestures, publication and collision/preparation operation-count proof
  remain open. Core **139cpp/84h**; guide assignment/gain remains with old caller.

IR ownership integration (2026-10-25; bounded slice verified):

- Frozen original **64 records**: `build/ir-modeller-runtime-before.json`, SHA
  `d429059c247ffe7fa1ca7180e799557b01027c7d0d72ec1c1a632855aaa459dc`.
  Engine now owns parameters/codecs, rasterizer, file loading/preparation and
  detached display products; old view borrows resources with lifetime-safe
  subscriptions. Initializer binds audio lock, removes `setUI`; FileManager's
  post-padding preparation calls engine. Canonical suite **28 / 12,300** and
  fresh DISPLAY-unset headless suite **17 / 9,969** pass without assertion lines;
  all **64 phases** remain byte-identical to the frozen artifact. Independent
  follow-up review accepts the repaired ownership boundary. Summary-energy proof
  compares its original JSON encoding while native audio sample bytes stay exact.
- Independent review found actual dialog decode bypassing resource ownership,
  import-driven scale invalidation loss, and clamped 64-sample axis labels. Source
  fixes route real dialog callbacks through guarded loading, invalidate on raw
  quantized Length changes, and use commanded length for coordinates. Regression
  tests include contention/storage invariance and 64↔128 import sequences.
- Existing Length A→B→A scheduling loss remains recorded in `audio-bugs.md` and
  unchanged. Normalized maximum owns 32,768 oversampling samples. Mutable legacy
  rasterizer borrow and pointer-based dialog overload are explicit deletion
  targets; full native interaction must not inherit them. No unbounded raw-value
  safety or realtime-allocation claim is made. Engine **648cpp/193h**, UI **748cpp**,
  Dialogs **786cpp**; owner/state/product responsibilities remain separate.

Final refactor/style/validation checkpoint:

- CMake now builds `CycleNativeControlRendering_tests` with its own QGuiApplication
  main, native resources and Catch2 (not Catch2WithMain); old domain and Quick
  tests still pass **34 cases / 66,519** and **15 interactions**. Logs:
  `build/parity-foundation-{native-build,document,quick}.log`. This is regression
  proof, not original-interface acceptance.
- Repeated source responsibility review, `wc -l`, `git diff --stat`, architecture
  audit, hot-loop and whitespace checks ran. High-level originals shrink, mature
  behavior has one owner, and no UI-kind switchboard or native DSP fork is added.
  Remaining oversized original Interactor/Panel/MainPanel responsibilities still
  require extraction; `clang-tidy` is unavailable. All builds use `--parallel 6`.
- Current combined tests after the final borrowed-resource constructor guard
  pass **52 cases / 1,258,758 assertions**, with no assertion/crash/leak findings
  in that run (`build/parity-train-checkpoint-tests.log`); build/audit logs share
  that prefix. All work remains uncommitted; `.codex` is untouched.

**Still incomplete:** original Qt panel composition, full original interactions/
semantic history/topology, other control families, processed/spectral/envelope/3D
render products, complete semantic parameter gesture/history ownership,
whole-engine production preparation/save/native-audio integration and final deletion targets. Layer
eligibility, envelope document and aggregate effects ownership are now extracted
and independently reviewed in their named sections below. Do not
present the current diagnostic window or these passing extraction slices as the
implemented pixel-for-pixel instrument. Resume the active train after resolving
actual design ambiguities; no migration completion status is set.

### Repository presentation-notification boundary (2026-10-25; bounded slice verified)

The real-source binary still retains generic Panel/ZoomPanel/Interactor symbols
through SingletonRepo's concrete Panel RTTI discovery and vertex-size loop. The
repository is authoritative for object registration/insertion order; Panel is
already authoritative for radius calculation and graphic dirty flags. Replace
that concrete dependency with a narrow nonvisual `VertexSizeListener` contract.
Panel consumes the same notification and executes the unchanged three operations
in their original order. No component discovery, geometry, rendering or state is
copied into an adapter, and no linker stripping/stubs are acceptance mechanisms.
The stable end state is repository lifecycle/notification routing independent of
presentation types; the native composition need not register a visual listener.

Registration remains O(1) amortized, broadcasts O(registered visual listeners),
with no new mesh scans/copies/serialization/preparation. Test actual Panel radii
and scale/resource invalidation, owned/external registration and broadcast order;
relink the real-source executable and require no implementation-symbol dependencies
on Panel/ZoomPanel/Interactor or ParameterGroup/Initializer/concrete Cycle panels.
Unrelated qualified JUCE classes and opaque pointer declarations are not concrete
host implementations; the gate distinguishes them and rejects missing/stripped
symbol tables using positive runtime/repository witnesses. Existing exact source
sample traces must remain unchanged. All original rendering algorithms remain
inside Panel; this does not port those algorithms into Qt or complete the UI.

Canonical build and focused tests pass. Real Panel radius/dirty-state and
registration-order coverage accompanies the callback cut. New parser tests reject
actual host members, template members, RTTI/vtables/construction vtables, thunks,
local guards, undefined host calls and unusable symbol tables. All three CTest
boundary checks pass against the actual synth/effects binaries without linker
stripping. The six exact full-source runtime cases pass **8,775 assertions**;
logs use `build/parity-native-boundary-*`. `clang-tidy-18` completed for the two
changed production cpp files with inherited warnings; no new DSP/hot-loop math.
Original Panel remains oversized and mixed rendering/lifecycle policy; this slice
removes repository coupling, not those separately recorded responsibilities.

### Latest native-control and integration verification (2026-10-25)

- Canonical Qt control target now includes original HSlider, Knob, base IconButton
  and TwoStateButton plus shared native font shaping. All **21 cases / 201,119
  assertions** pass with every frozen oracle supplied. Regional captures accepted:
  **120 / 50 / 624 / 984** respectively. The distinct TwoStateButton centering,
  source extent and nonzero-state choice are shared, not approximated as a base
  IconButton; original state methods remain unchanged. Native items still accept
  no input, and Main.qml remains the unapproved diagnostic presentation.
- Shared property/control/notification checks pass **25 / 45,714**. Native document
  tests pass **34 / 66,519**; routed Qt checks **17 including setup/cleanup**, with
  zero failures/skips. Frozen aggregate effects are rerun with their reference;
  earlier missing-reference skip is not counted as parity evidence. Final
  headless aggregate run passes **5 / 26,971** without assertions; preset migration
  regression suite passes **6 / 156** after removal of the duplicate default table.
- Supplied envelope/layer frozen oracles and property sequences pass **27 / 12,225**.
  That combined run still logs the separately open SynthFilterVoice assertions;
  test success is not assertion-clean whole-runtime certification. Missing-oracle
  tests now explicitly report two skips rather than pass weaker comparisons
  (Catch returns status 4 when both selected tests skip).
- Core/Qt builds use `--parallel 6`; production diffs were reviewed for size,
  responsibilities and hot loops. `git diff --check` passes. Changes remain
  uncommitted and `.codex` is untouched. The instrument replacement is unfinished.

### Incremental foundation checkpoint (2026-10-25)

Before the normalized oscillator slice, rebuilt the actual standalone Cycle and
six relevant test targets with `--parallel 6`. **203 focused Catch executions /
5,899,677 assertions** pass with no failures/skips and all frozen references
supplied; **3/3** runtime-boundary CTests pass. Repeated integrated/headless
coverage is included in those totals. The layer suite still emits the six known
SynthFilterVoice assertions; it is not assertion-clean whole-runtime proof.
Logs/commands/reference fingerprints: `build/foundation-checkpoint-summary.md`
and `build/foundation-checkpoint-results.json`. Architecture audit retains
22 review triggers; size/responsibility plans remain in the named slices.

The audited prerequisite commit includes runtime/shared-domain implementations,
original caller delegation, their tests/support and the shared V2 scalar caller.
Native Qt sources/resources/tooling form the next checkpoint. Earlier font and
hosting experiments, generated captures and `.codex` stay outside these commits.
This is accumulated foundation work, not a completed frontend replacement.
Foundation checkpoint: **`46d57736`**. The following native checkpoint rebuilds
all four native targets and passes **21 / 201,119** control assertions with all
four oracles, **34 / 66,519** document assertions, **17** routed Quick passes
including setup/cleanup, and **39** reference/asset Python tests. Logs use
`build/native-checkpoint-*`. Its root CMake change enables only the opt-in native
Qt subtree; the earlier independent experiments option remains outside the commit.

### Approved model authority: pending oscillator saves (2026-10-25)

A source investigation and **actual original-caller characterization** demonstrate
that OscControlPanel/ParameterGroup encode the displayed value, not the latest
command, while automation waits for UI delivery. Queue Volume `0.23`: physical
DSP/cache immediately receive it, but both JSON and XML save visible `0.5`.
`readJSON` with `knobs:[{}]` then falls back to `0.5` and changes the physical gain.
`TestOscillatorTargets.cpp` records the sequence and queued flush; no production
behavior has been changed. Logs: `build/oscillator-queue-characterization.log`.

The user explicitly approved saving the parameter's **model value, not its view
value**. `CycleOscillatorDocument` therefore owns latest accepted commands for
save and missing-value fallback; deferred display is strictly a consumer. This
intentionally fixes the legacy pending-save edge and must be tested as an approved
semantic change, not presented as exact stale-view parity. All other normalized
mappings, raw Octave behavior, repeated controller dispatch, constructor-versus-
applied defaults and programmatic length without held-voice retargeting retain
their existing contracts. No font/visual or oscillator-authority decision is open.

The user will be away and explicitly directed continued autonomous work. Record
new bugs and ambiguities in the relevant bug/TDD markdown files rather than
waiting for replies. Preserve mature semantics where a decision is unresolved;
do not use absence of a reply to authorize copied or approximate behavior. Work
on independent faithful slices when a genuine architectural boundary is blocked.

### Next native-bootstrap boundaries (2026-10-25; in progress)

Authoritative production preparation is FileManager's phased post-load protocol,
not the test-only `HeadlessRealSource`/`prepareSource` setup. Next extraction keeps
named effect-padding, voice-state, effect-resource, loaded-sample-period and
layer-dependency phases; original callers must delete those bodies and delegate.
Do not auto-prepare on Document completion or move the full mixed UI reset into a
service. Production activation prepares and drains pending actions before return;
helper-prepared audio references are not a full production-load oracle.

The new opt-in proof uses actual MainAppWindow/Initializer and FileManager paths.
Canonical compilation is repaired after removing protected Logger API use from
its observer. The Xlib failure was a proof-host omission: this SDK initializes Xlib threads
only when a JUCE application factory is installed, unlike Catch. A proof-local
XInitThreads call now precedes first XOpenDisplay; **8/8** fresh runs prove that
order and show the actual GL-enabled window without XCB aborts/timeouts.
Production code and vendor code are unchanged. The next dispatch stops at the
known `VisualDsp.cpp:74` postEnvCols NaN assertion before the queued real openFile
callback. No preset load/drain or audio is reached, and no complete baseline is
frozen. Evidence: `build/preset-preparation-xlib-cut-20261025/`. The preparation
production extraction is explicitly gated; no body was moved without its proof.

Source and repeated uncommanded production snapshots confirm group 7
(GroupOscPhase) is TypeEnvelope with zero layers, while group 8 (GroupWavePitch)
is TypeMesh with one. The headless fixture seeds these differently. Preserve that
existing discrepancy until explicitly resolved; do not promote fixture seeding or
its captured configuration into production defaults. Separate construction work
extracts original cube initialization/full-Time-span mechanics before moving the
one authoritative envelope default recipe out of MeshDefaults.

Other source-level questions are recorded, not silently changed: direct automation
openPreset/plugin Document restore bypass FileManager preparation; FileManager
continues preparation after a failed Document::open; loaded-wave flags and
selection publication have distinct owners. These remain outside the current
normalized oscillator contract correction. Any native integration must preserve
or explicitly resolve them before claiming full preset/load/audio behavior.

### Normalized oscillator document slice (2026-10-25; implementation verified)

`CycleOscillatorDocument` is the sole normalized Volume/Octave/Speed command and
preset authority. It reuses existing CycleDsp gain/duration mapping and shared
ParameterValueCodec; original panel delegates, SampleUtils publishes sample length
to the owner, and document binding retains `oscControls` / `OscControlPanel` at the
original ordered slot. Owner construction is cold; explicit once-only startup
applies defaults after real voices exist. Recreating a view never reapplies DSP.

Bounded snapshots copy three values under the source audio gate; allocation and
encoding occur outside it. Model commands retain raw values for original mapping
and sparse fallback, while normalized serialization remains the existing unit
projection. Programmatic sample length supersedes only pending Speed, dispatches
no controller and leaves unrelated queued Volume alone. Callbacks run outside the
audio gate. An originating subscription excludes only its own projection; peer
views and nonvisual observers still receive the accepted command. Restore batches
use a private apply path and publish their consolidated touched mask afterward.

Original independent evidence: `build/oscillator-document-baseline/`, SHA-256
`7f6c95d8df10ce461e403c9f2bc2eea7da2870d5b506fa775619151fe5891c5e`.
Ten corpus cases include twelve codec subcases and eight full-source audio scenes.
Ordinary values/stages/audio bytes remain exact; twelve approved pending-save
witnesses and JSON/XML latest-value fallback scenes are checked separately against
genuine original latest-command runs, not regenerated desired output.

Independent review found and reproduced two sequence gaps, now fixed: sparse
fallback had clamped raw Octave before redispatch; legacy commands had suppressed
peer subscriptions. Regressions assert raw `1.25` retained through JSON/XML/duplicate
fallbacks (controller 508 twice), and real ParameterGroup edits refresh two views
plus an observer without changing DSP dispatch counts or unrelated pending state.
Canonical tests now build; the unrelated preparation observer's protected Logger
call was repaired in its own proof source, not excluded from the manifest.

Final focused results: **13 / 17,206** headless oscillator, **20 / 38,524** original
projection/proof, unchanged real-runtime **6 / 8,775**, aggregate effects
**5 / 26,971**, and **29/29 CTests** including actual binary implementation-symbol
gates. Actual standalone Cycle builds with `--parallel 6`. The deliberate original
negative-input proof still records its inherited ParameterGroup assertion; other
listed suites are assertion-clean. Artifacts: `build/oscillator-document-implementation/`
and `review-fixes/`. Source DSP, seed/order, generic ParameterGroup/shared codecs
and effect/envelope/layer policies remain unchanged. Owner **209cpp/91h**, original panel **192→175cpp**, header **88→84h**.
The owner applies only oscillator command/persistence and projection policies;
source voices retain DSP/controller semantics and the original panel owns layout,
formatting and frontend refresh. No unrelated parameter/effect switchboard added.
This completes only the oscillator model boundary, not native audio/composition.

### Envelope construction/default authority (2026-10-25; bounded implementation verified)

Reuse Interactor's constrained insertion-box and cube point initialization,
VertCube's corner/owner construction and EnvelopeInter2D's complete Time-span rule.
Shared `MeshCubeConstruction` and EnvelopeMesh policy own those exact mechanics;
old bodies delegate and are deleted. One/multiple-intercept interpolation,
interactive collision admission, topology undo and publication remain with their
existing authorities rather than being copied into a new bootstrap adapter.

The next complete recipe owner moves volume/pitch/scratch defaults out of
MeshDefaults into one domain implementation consumed by both original and future
native callers. Move, do not duplicate, the 7/2/2 cube recipes, negative-curve leave-
unchanged rule, ordered owner/corner references, sustain placement, empty guards
and per-point insertion-position query cadence. The old wrapper may retain only
its original UI/rasterizer setup/reset/two-update lifecycle; native code calls the
Component-free owner with real domain facts, not a hidden interactor or zero-depth
substitute MorphPositioner. No post-load default filling or V2 recipe substitution.

Expected construction cost remains O(generated cubes), eight fresh vertices per
cube; no new collision/mesh/document scans, serialization or unrelated resource
preparation. Original local rasterization/publication costs are measured separately.
Freeze actual old entry points before changing them, including raw float bits,
corner/owner order and pre-serialization markers (decoding can clamp sharpness),
state/reset/hooks, sampled products and work at 0/64 unrelated layers. Isolated
core linkage must exclude legacy panel/interactor implementations. The full
native bootstrap, event/history and final UI remain separate completion gates.

Implemented `MeshCubeConstruction`, `EnvelopeMesh::spanFullTime` and one compiled
`CycleEnvelopeDefaults` recipe. Removed Interactor's obsolete initialization member
and old MeshDefaults recipes; original callers delegate. The direct domain overload
uses the same recipe and fresh-point primitives, not copied interpolation. Original
wrapper setup/reset/two-publication order and multiple-intercept/collision/undo bodies
remain unchanged. Negative curves, owner/corner order, sustain timing, empty guards
and the per-point position/depth query cadence are preserved.

The genuine pre-deletion 699-file source/executable checkpoint and two assertion-
clean original runs freeze **49 phases**, SHA-256
`becee3e628007ea250ad6d28ba9110c8bf8043090526a96327613c8b3f558019`.
Original/repeat/core-after/defaults-after/final/instrumented data remain identical.
All **22** source query rows match, including real source/hook state and undo/redo.
Proof: `build/envelope-construction-proof/handoff.md` and `verify-extraction.py`.
Final legacy **1 / 27,004**, headless **5 / 4,006**, library **58 / 219,725**, Cycle
semantics **20 / 9,637**, Python evidence safety **5**, initial focused CTest **6/6**
pass without assertions/NaNs/skips. Actual standalone builds with `--parallel 6`.
Independent production review accepts the boundary. Its symbol-gate omission
for EnvelopeInter2D is closed: **57 parser fixtures** cover genuine class/member/
vtable/thunk dependencies, unrelated nested types and unusable/undefined witness
tables. Final focused CTest is **7/7**, including the actual linked binary; no
production C++ or frozen payload changed for that review fix.

New core **34cpp/10h**, defaults **74cpp/22h**; original Interactor **2457→2430cpp**,
EnvelopeInter2D **1274→1268cpp**, MeshDefaults **317→302cpp**. Construction remains
O(8) per point / O(7/2/2 recipe points), with zero measured model/owner copies or
serialization at 0/64 unrelated data. Existing large hosts shrink and retain only
previous responsibilities outside the extracted mechanics; no new orchestration
switchboard or sample-loop math is introduced. Topology pointers in raster
snapshots remain mesh-lifetime-bound; only owned numeric buffers survive teardown.

### Shared production cold bootstrap (2026-10-25; bounded implementation verified)

Authoritative sources are Initializer's production constants/settings, exact
11-group/10-layer seeds and backend construction/bindings, plus SingletonRepo's
runtime service registration and the extracted domain defaults. Extract a shared
cold bootstrap with cohesive configuration/mesh-seed/effect-default collaborators;
Initializer delegates and deletes its moved bodies. Native construction must use
those same production authorities, never the test fixture's captured JSON or
simpler group table. Stop this boundary before preset activation/source selection.

A repository runtime-foundation path must not acquire legacy factories merely
through its translation unit. Preserve old registration/initialization ordering,
including equal-order peers and document endpoints at their original slots;
backend composition coordinates existing owners and contains no DSP/codec/topology
algorithms, native/legacy policy switchboard or retained panel factory. Guide
provider binding precedes consumers, all real effects/callback gates precede voice
initialization, oscillator defaults follow voices, and mesh completion attaches
after guide/modulation observers. Cold envelopes remain post-initialization and
are not applied to empty loaded state.

Introduce shared synchronized Curve-table leases for participating Cycle 1/native
owners while leaving numerical generation unchanged. Separate instance/seed IDs
from table ownership; quiesce producers, detach/unbind and destroy consumers before
releasing the last lease. Enroll the native viewer and participating fixture scopes
and prove overlap/both destruction orders. Unconverted V2/raw-table ownership is a
separate compatibility boundary, not implicitly supported by the lease.

Native startup insertion facts must come from the production morph-default
authority used by the old caller; an all-zero MorphPosition or diagnostic viewer
midpoint is not equivalent. A startup-only positioner must not become the live
multisample provider. Full morph persistence, native session/model replacement and
complete preparation remain independent gates, not approximations in bootstrap.

Before deleting production bodies, freeze actual MainAppWindow/Initializer cold
state before showing/dispatch: typed configuration/settings, section/order facts,
raw mesh/properties/markers, effect cold/applied state and actual voice/provider
bindings. Compare original delegation and an isolated production-native owner with
no test configuration/seeding. Preserve group 7/8 facts, prove construction/init
counts and no extra copying/serialization/preparation, retain current frozen audio
regressions, and apply actual binary implementation-symbol gates. The known
VisualDsp pre-load assertion remains logged and is not bypassed for this slice.

Implemented shared production configuration, exact mesh seeding, effect defaults
and `CycleEngineBootstrap`, with runtime/legacy repository factories separated
without changing tied initialization or Savable insertion order. Original
Initializer delegates at the original slots and shrinks **557→340cpp / 56→51h**;
MeshDefaults **302→263cpp**. Bootstrap is **211cpp/65h**, configuration **99cpp/11h**,
seed **50cpp/19h**, effect defaults **40cpp/8h**, lease **38cpp/12h**. Moved policies
are deleted from old owners; no numerical Curve, synth/voice or codec algorithm
was copied or changed. New composition coordinates stable collaborators only.
Total relevant production C++ **1706→2019**; source responsibilities and complete
per-file review are in `build/cold-bootstrap-20261025/production-review.json`.

Actual MainAppWindow cold state before showing/dispatch repeats before/after with
only isolated HOME prefixes normalized. All three snapshots preserve full typed
configuration, settings, order arrays, raw geometry/markers and cold effect/source
state. Isolated production-native bootstrap (no captured configuration/fixture
seeding or old UI) preserves **11 groups / 10 layers**, the exact group 7/8 facts,
12 real voices, provider/six-effect bindings and no selected audio processor.
The native caller supplies its stable **live MorphPositioner**; it is not populated
from invented startup values or attached beside the diagnostic viewer's model.

Teardown clears source-capturing callbacks and retires borrowed IR/Waveshaper locks
to an engine-owned gate before repository consumers die; provider/layer owners,
tables and that gate outlive them. Shared CurveTableLease enrolls Cycle 1/native
viewer/participating fixtures, leaving numerical Curve.cpp untouched. Tests cover
an externally raw-owned table that survives final lease release, two viewers plus
two engines in **48** construction/teardown sequences with genuine rerenders and
resource updates, and independent Waveshaper resource work while the former source
gate is held after quiesce. Raw deletion during leases, unenrolled V2 sites and
arbitrary hot source replacement are not claimed supported.

Independent production review found no blocker; targeted lifetime coverage was
strengthened afterward with no production change. Final **7 / 741** isolated cold,
**9 / 134,442** integrated/overlap (also randomized), real-source **6 / 8,775**,
effects **5 / 26,971**, oscillator **13 / 17,206**, envelope construction
**5 / 4,006**, native document **34 / 66,519** and **8/8** symbol/parser CTests pass
with positive references and no skips/assertions. Actual Cycle/CycleQt build using
`--parallel 6`; diff/style/audit review completed. Detailed manifests/results:
`build/cold-bootstrap-review-20261025/owned-manifest.json` and `review-summary.json`.
Cold bootstrap still ends before full preparation/activation/native audio.

### Production preparation proof scope clarification (2026-10-25)

The natural scheduled-startup path still reaches the known pre-load VisualDsp
assertion. A separately named **synchronous-command** profile now isolates the
actual FileManager command protocol: construct/show the original native window,
supply explicit CC and host rate/block, then call the real openPreset path before
first message dispatch. Source inspection establishes no first-dispatch precondition
for that synchronous API. It copies no load/preparation/reset/activation logic and
does not disable GL or continue through assertions. This is a scoped command proof,
not a repair or certification of scheduled startup.

Fresh 44.1/48 kHz first/repeat model captures **4/4**, followed by audio captures
**4/4**, complete actual default/A→B→A loads, four activations per run and normal
window teardown with zero dispatches, assertions or NaN diagnostics. Twelve audio
traces repeat exactly, as do phase/model/work records; genuine CC precedes first
activation drain in **8/8** runs. GPU shader-recompile performance warnings remain
in diagnostics. Before artifacts and retained sources/executable are frozen at
`build/preset-preparation-command-cut-20261025/`; scheduled-startup failure evidence
is preserved separately. This profile can gate a phased preparation extraction,
without claiming the original interactive startup bug is resolved.

A1 and A2 are not identical within the original sequence: exported Unison
Phase/Pan/Fine and output audio differ, while the entire sequence repeats exactly.
Preserve this fact and record it as an open state-carry investigation; do not add
resets to manufacture A→B→A equality or change the frozen whole-sequence oracle.

### Live authored morph authority (2026-10-26; bounded implementation verified)

Move authored positions/Pan/view and insert depths, MIDI-range conversion and
morph codecs out of MorphPanel into `CycleMorphDocument`, with original panel
projection/delegation and one backing Settings store for axis/link/range flags.
Native/bootstrap uses that stable live owner, not a fixed startup-only positioner.
Graphic scratch distortion, feedback indicators, selection and interpolation remain
outside the document with their mature authorities. Model-value save/fallback
is approved; do not route restores, quiet setters, feedback or playback as live Blue
edits. Repeated live Blue commands still route through ModulationService unchanged.

Preserve original MorphPosition semantics: ordinary position construction has
depth 1, offset(false) has depth 0, and offset(true) uses **view** depths gated by
range flags—not insertDepth. Offset assignments set smoothed targets while current/
past remain zero. Multisample's conversion of these fields is observable; replacing
it with a direct-value constructor would change import ranges. Preserve and test
that quirk. Yellow has an audio-reader boundary and needs lock-free scalar
publication; fixed snapshots/control mutation may synchronize off the hot path.

Actual old evidence is frozen at `build/morph-document-baseline/`: fifteen fresh
cases repeated and independently replayed (45 processes, 34,363 assertions), with
all corpora equal. It includes four full-source filter/unison 44.1/48 kHz scenes,
eight debugger-observed actual sample ranges, async/coercion/codec/migration/
graphic-scratch products and pointer-phase work at 0/64 unrelated guides. All
825 existing inputs and thirteen prior references remain unchanged. The original
binary and approved model-authority deltas have independent hashes. Do not repin
those artifacts after the extraction.

Delete panel model arrays/defaults/codecs/authored query bodies and direct flag
writers; keep original event/render ordering as named delegation. First implement
domain/projection and cold-owner binding. Native session integration must then
retire PresetSession's separate diagnostic morph and mesh/document ownership;
never attach another authoritative engine beside them. Full UI/history remains
unfinished until that one-model cut and original interaction extraction complete.

The shared `CycleMorphDocument` now owns authored coordinates/Pan/depths, Settings-backed
axis/link/range commands, MIDI conversion and persistence. `MorphPanel` delegates and
retains only projection, existing GUI coordination and actual graphic-distortion
hosting; its model arrays/defaults/codecs are deleted. VisualDsp's four Pan reads
consume the accepted model. The bootstrap has only `initialiseCold(int)` and installs
its exact persisted morph document as the live runtime positioner; no external
positioner overload, mirrored authority or Qt enrollment remains in this slice.

Independent review found and then verified fixes for three blockers: split cold
save/runtime identity; reentrant destruction of the initiating view from within a
JUCE value setter; and stale peer cube/depth caches. Control intent is accepted
immediately; the projection transport queues detached publications with weak
owner/origin identities and per-control generations. Ordinary headless commands
still publish synchronously outside the gate. Actual callback-deletion, origin/owner
retirement, stale-ticket and two-projection rendered-cache sequences pass. Yellow
reads are one lock-free float load; quiet/restored/depth changes never deliver live
Blue. Equal live Blue commands still route through unchanged ModulationService.

Final evidence: `build/morph-document-review/review-manifest.json` supersedes the
prior implementation manifest. Two final fresh corpora each pass **15 scenarios /
11,575 assertions**, match one another, and retain exactly nine independently
approved model-authority/shared-projection leaf differences; every ordinary leaf
is exact. Four full 44.1/48-kHz source traces (**1,048,576 PCM bytes each**) and eight
actual debugger-observed sample-range returns match. All **33 frozen artifacts /
13 previous references** are unchanged. No frozen oracle was regenerated.

Canonical tests pass: isolated morph **9 / 11,804**, legacy **13 / 11,891**,
image-enabled **13 / 11,903**, source **6 / 8,775**, effects **5 / 26,971** and
**4 / 27,045**, oscillator **13 / 17,206** and **16 / 17,385**, cold **7 / 611** and
**7 / 606**, preparation **6 / 949** and **6 / 931**, envelope **5 / 4,006**, native
document **34 / 66,519**, overlap **2 / 133,708**, and **10/10** symbol/parser gates.
Callback-delete passes normal, allocator-perturbed and debugger runs (**1 / 38**);
randomized projection sequences **4 / 112**, headless range debugger **1 / 604**.
Read-only follow-up review independently reran morph, randomized legacy and cold
suites and approved all three fixes. Builds use explicit `--parallel 6`.

Owner **449cpp/162h**, panel **778→704cpp / 145→152h**, bootstrap **224cpp/67h**.
The owner coordinates Document, Settings and ModulationService; no rendering,
gesture or topology algorithms moved into it. Existing large MainPanel/CycleTour/
VisualDsp hosts receive only semantic delegation or literal model Pan reads.
Pointer-down/movement/commit copy, codec and guide-preparation counts remain zero
at 0/64 unrelated guides. Style/diff/hot-loop and architecture checks pass;
clang-tidy is unavailable. Unsupported persisted axes remain raw, but querying
their formerly uninitialized primary depth safely returns zero. Real Reverb's
JUCE event-service requirement and original undefined cold ModwRouteAction remain
explicitly outside the model-only claim.

Next is the **one-model native session cut**, not attaching an engine beside the
diagnostic `PresetState`. Retire the independent meshes/guide provider/midpoint
morph and consume the production Document/MeshLibrary/morph. Reuse existing ordered
load admission/application while preserving rejected-load gesture/history safety;
record the exact admission guarantee rather than promise general rollback. Native
source activation and full FileManager reset/update/UI protocol remain a separate
uncompleted gate. Diagnostic QML and original interaction/history/topology work
remain unfinished; this is not full frontend or playable-native acceptance.

### One-model native session design (2026-10-26; in progress)

Authoritative loading remains PresetFileReader (archives/header/gzip/XML migration),
Document's ordered section application, MeshLibrary/MeshLayerCodec and the actual
virtual Mesh decoder, EnvelopeDocumentCodec's existing four-group traversal, and
GuideCurveRuntime's production resource completion. PresetSession will borrow one
production cold engine rather than retain `PresetState`, independent meshes,
PresetGuides, midpoint morph or its own Curve-table lease. Qt projections borrow
one session; they never construct a second engine/history per view.

The bounded loading cut is detached reader input/details → shared admission →
retire native scalar gesture/history → existing ordered Document application →
completed immutable numeric publication. Read/admission rejection preserves live
details, gesture, undo/redo and waveform; allocation exceptions or arbitrary codec
failures after application begins are **not** advertised as transactional rollback.
Archive/header/body details precedence stays unchanged. Legacy open entry points
retain their tolerant valid-input behavior; native admission is explicit.

Admission may decode temporary unpublished typed mesh probes with the real virtual
reader and compare cube counts to detect its lossy mapping rejection. Probes have
no repo registration/resources/notifications and die before application. This
bounded double decode at file-open avoids a second topology validator and a much
larger prepared-payload installation framework; movement/navigation never decode.
Shared structural/numeric/reference checks replace the native copies. Envelope
inspection uses its codec's own mapping rather than another Cycle traversal.

Unsafe guide input must be quarantined at the shared loading boundary with explicit
availability and preserved slot numbering/source diagnostics, never narrowed into
an apparently valid channel or silently treated as a valid empty mesh. Production
guide completion skips unsafe migration/preparation; native rendering refuses a
referenced unavailable slot. Valid empty guides still use the exact Bulk minus-half
table with density zero. Ordinary valid guide numerics/preparation order stay exact.
This is shared parser/resource safety, not a second native guide inventory.

Responsibilities/write lanes: detached reader/Document and focused tests; shared
mesh inspection/guide availability and focused tests; native session replacement;
Qt projection injection/per-axis commands/publication; parent integration/CMake/
proof/docs. Each implementation must delete the superseded authority and keep
all existing independent oracles unchanged. Native scalar history continues to
use its existing inverse edits against actual library vertices, with cancellation
before owner retirement. It is not full linked-selection/topology/history parity.

This cut explicitly keeps AudioHub's selected processor null and starts no device.
FileManager's remaining reset/update/envelope/host protocol and playable activation
are still unextracted; do not copy them into the session or call a raw authored
cross-section the processed waveform. Full faithful Qt composition remains open.

### Phased preset preparation extraction (2026-10-25; bounded implementation verified)

`CyclePresetPreparation` now owns six named domain phases only: effect padding,
voice preparation, scratch validation, effect resources, loaded-sample periods and
layer dependencies. Original FileManager deletes its moved bodies and delegates
at the same UI/host interleaving points. No auto Document observer, device start,
pending drain, reset or blanket lock is added. RealSourceTrace delegates **only**
its existing voice/effect phases, retaining its host/RNG/CC inputs and distinct
clear-null versus legacy preserve-null binding contract.

Padding mathematics/version/tolerance policy moved into CycleEffectMeshDefaults;
MeshDefaults delegates and retains guide migration separately. Exact negative/
out-of-range scratch-channel cleanup belongs to OscillatorLayerState; original
panels keep selector population/selection timing and invoke cleanup once. Sample
period math and MeshLibrary dependency algorithms are unchanged authorities.
Service **79cpp/22h**; FileManager **475→437cpp**, MeshDefaults **263→117cpp**;
relevant production C++ **2061→2046**. Review confirms removed responsibilities,
not migration into another UI switchboard or copied DSP.

Fresh final model **4/4** and audio **4/4** command matrices exactly match the
sealed BEFORE model/work/protocol and all twelve audio traces. Per-load entry and
return gates require each used phase once, spectral/time cleanup once, aggregate
scratch zero, and four activation/drain cycles plus separately recognized destructor
unbind. Seven collector regressions reject duplicate/redistributed/missing/unknown
calls and extra activation. The new loaded-sample contract checks every period,
offset and atonal field for three distinct 11/31/84-frame samples against independent
calls to the unchanged generator, with **3 generator calls / 1 sample update** per
invocation and **0/0** while unloaded. This is exact delegation-contract evidence,
not a claim that the original zero-sample FileManager matrices cover that branch.

Final headless **6 / 949**, integrated/logger/guard **8 / 948**, collector **7**,
preparation CTests **7 passed / 1 intentional OFF-mode skip**, runtime symbol/parser
gates **5/5** pass. Diagnostics-OFF and absent-reference proof cases explicitly skip,
never certify all-zero counters. Existing real-source/effects/oscillator/layer
references remain exact. All builds use `--parallel 6`; style/hot-loop/audit/tidy
checks pass within scope. Original **1069** and earlier after **1209** evidence
files remain unchanged. Latest manifest/readiness:
`build/preset-preparation-proof-review-20261025/`.

UI NaN cleanliness remains unaccepted: the sealed before binary and final command
profile each report surface-grid NaNs in 4/8 runs, with an additional grid-location
variant in the latter; see ui-bugs. Natural scheduled startup still asserts before
its queued load. Neither issue is suppressed/fixed/certified by this **synchronous
command-protocol** parity slice. A1/A2 carried Unison/audio differences stay intact.
Full native session/activation and original Qt UI still remain unfinished.

## Source-grounded extraction targets

- `cycle/src/Audio/Voices/SynthesizerVoice.cpp:110–116` obtains oscillator
  duration from `OscControlPanel` and routes key/velocity through
  `ModMatrixPanel`. Actual mapping/routing behavior lives in
  `cycle/src/UI/Panels/ModMatrixPanel.cpp:1204`. Extract it unchanged into a
  non-Component domain service; do not recreate routing in QML.
- Effect processing depends on UI-owned enabled/parameter state; for example
  `cycle/src/Audio/Effects/Delay.cpp:42–44` calls `ui->isEffectEnabled()`.
  `GuilessEffect` also constructs Components despite its name. Extract effect
  state and preparation ownership before deleting these presentations.
- Panels own synchronization consumed by audio: `Waveform3D.h:101–115` owns a
  layer lock used by voices. Render resources and data locks must move to their
  actual domain/resource owners; Qt's render thread must consume published
  data, not assume ownership of mutable audio state.
- `cycle/src/App/Initializer.cpp:108–129` constructs engine and UI together;
  `:189–193` installs `GuideCurvePanel` as a rasterizer provider. Split headless
  engine/document lifecycle from Qt presentation lifecycle. Existing
  `MorphPositioner` and `GuideCurveProvider` contracts are useful domain seams.
- `lib/src/App/Doc/Document.cpp:52–101` maps UI class names to preset sections.
  Move section ownership while preserving saved schemas/defaults/migrations.
  `lib/src/UI/ParameterGroup.cpp` also serializes Slider values.
- `lib/src/Inter/UndoableActions.h:147–160` stores a `Slider*` in an undo action.
  Extract authoritative semantic edit targets and gesture transactions rather
  than maintaining an old-widget undo stack beside a Qt stack.
- `cycle/src/Updating/CycleUpdater.cpp` is a dependency/preparation pipeline,
  not simply repaint delivery. Preserve preparation order and behavior while
  separating visual refresh and visible-resolution decisions.

## Replacement and retained responsibilities

Rebuild the visual tree, layout, controls, dialogs, focus/input routing, text,
menus, tooltips and render-host lifecycle in Qt Quick. Do not perform a mechanical
one-JUCE-class-to-one-QML-class translation. Keep UI composition in QML and
existing complex mesh/curve/edit semantics in extracted C++ domain cores.

Retain authoritative mesh/rasterization/envelope/DSP algorithms and file formats.
`lib/src/Audio/CycleDsp/` already contains mature shared DSP implementations.
Preserve gesture complexity per pointer-down, movement and commit; do not
introduce full-model copying, serialization, or resource preparation during
live pointer updates.

The icon data is comparatively straightforward: `MiscGraphics.cpp` loads an
embedded PNG sprite atlas and extracts 24x24 cells. Recover/package ordinary
assets through Qt resources, preserving transparency and cursor hotspots.
Do not introduce a runtime juce::Image-to-QImage compatibility layer. Dynamic
images should be published as owned Qt/native presentation resources, never
allocated on the audio thread.

`CommonGL.cpp` uses fixed-function calls including `glColor*` and `glVertex*`.
That code cannot run unchanged in the demo's OpenGL 3.2 core context. Preserve
render products and semantics, but replace the old draw/context boundary with
modern buffers/shaders. Decide upfront whether the target is OpenGL-specific
Qt Quick integration or backend-neutral RHI/scene-graph rendering for Metal
and Vulkan. The current FBO demo proves only the former.

## Early decisions and evidence gates

1. **Native first:** Qt owns the application/event loop, native window, input
   and graphics. Plugin-hosting feasibility is no longer a prerequisite to
   frontend work. Retain the hosting experiment and its teardown evidence;
   revisit it after the native application is working.
2. Begin with real preset decoding and authored time-mesh inspection using the
   existing mesh/rasterizer implementation, then extract the engine/document
   owners needed for audio and semantic editing. Construct and run modulation,
   preset roundtrip and audio rendering with zero legacy UI Components. The
   inspection slice does not satisfy this full-engine gate.
3. Enable authored edits only against extracted authoritative behavior with
   complete update/commit/undo sequences and unchanged operation counts. Do not
   copy mature semantics into Qt or call a synthetic demo the product.
4. Expand within the integration branch until every legacy frontend dependency
   and deletion target is removed. A polished demo or partially replaced window
   is not completion.
5. Verify preset compatibility, automation IDs/gestures, offline audio parity,
   resource/thread lifetime, both desktop platforms, real low-DPI text, and
   plugin behavior where required.

## Minimal native-host shell contract

JUCE keeps its plugin-wrapper/native parent, host sizing/scaling notifications,
and editor lifecycle. Qt owns the entire visual/input tree and scene graph;
the engine owns parameters, undo, persistence and audio independently of editor
presence. `cycle/src/UI/PluginWindow.cpp` currently constructs `MainPanel` and
performs old-panel resize/update routing; it cannot be retained unchanged.

The shell may translate native parenting, size/scale, activation/focus and
lifetime events only. Host parameter highlighting or parameter-under-pointer
queries need explicit Qt-control mappings if those features are supported;
`AudioProcessorEditor` cannot infer them from QML items.

Do not call a second blocking `QGuiApplication::exec()` inside a DAW, nor assume
that periodic `processEvents()` calls are a complete integration. Establish a
platform-aware dispatch strategy on the actual GUI/message thread, including
posted events, timers, deferred deletion and reentrancy. No audio/render-thread
QML access. Account for an existing host-owned Qt application/runtime and avoid
unilateral changes to global styles, graphics backend, environment or plugin
search paths.

Prefer one Qt-owned native child presentation surface, with no JUCE OpenGLContext
attached to that surface and no framebuffer readback loop. Qt handles custom
rendering through its own render-thread hooks. Prove native-child clipping,
visibility, DPI and focus independently on each platform. Hardware/render API
configuration and Qt runtime coexistence in a host remain feasibility risks.

Qt owns pointer grabs/cursors inside its view; the outer JUCE shell must not
forward duplicate mouse events. Prove releases outside the editor, focus loss,
text entry/IME, host shortcut handoff, popup parenting and closing mid-drag.

Editor close must cancel input/gestures, disconnect callbacks and quiesce the
scene graph before destroying its native surface. It must neither stop the
processor nor quit the host's application loop. Multi-instance runtime ownership,
module unload and callbacks/render jobs after destruction need explicit tests;
process-exit-only cleanup is not an acceptable plugin lifecycle policy.

## Native implementation contract (2026-10-21)

The user explicitly moved the priority to the native application, accepting that
plugin lifecycle problems can be solved later. This supersedes the earlier
hosting-first gate and discovery-only status. It does not relax the wholesale
replacement/no-hidden-panels boundary or establish that teardown is solved.

### Slice N1: real preset / authored time-mesh inspection

- Authoritative decoder: extract file/header/ZIP/GZIP/XML/JSON handling from
  `Document` to `PresetFileReader`; both old `Document` and native code call it.
  Remove the original decoding bodies rather than maintain two codecs.
- Authoritative model/rasterization: `Mesh::readJSON`, `CycleLayerGroups`, and
  `TrilinearMeshRasterizer::renderWaveform` with explicit Phase/Amp dimensions,
  Time/Red/Blue coordinates, cyclic semantics and unipolar output. No copied
  curve evaluation, interpolation, topology or preset migration.
- New domain session owns the decoded document, selected materialized mesh and
  rasterizer. Only the selected layer is materialized. Morph movement renders
  that local product; it never rereads the file, rematerializes mesh JSON,
  scans unrelated meshes or prepares audio. Complexity remains selected-mesh
  slicing plus generated waveform size, like the core-backed old raw-mesh view.
- Immutable owned waveform coordinates cross to Qt; no borrowed rasterizer
  buffers or mutable mesh/cube pointers reach the render thread. Session and
  curve-table lifetime are deterministic. GUI-thread calls are serialized.
- A QObject boundary translates values/notifications only; it does not forward
  to old panels or contain domain algorithms. Its stable end state is a narrow
  Qt binding to non-UI services. Qt scene geometry performs affine display
  transforms and clipping, not curve generation.
- Native target `CycleQt` lives in `cycle-qt/`, outside experiments. Root opt-in
  `AMARANTH_BUILD_CYCLE_QT` keeps Qt optional elsewhere. Initially link the mature
  static `AmaranthLib`; no Cycle v1 panel/interactor/Initializer sources or plugin
  wrapper enter the native source list. Shared library source isolation remains
  a later build-boundary extraction, not a second implementation of its core.
- No synth/audio, full-preset save, undo, authored edits, fake spectrum/effects
  rack or keyboard is claimed in N1. Unsupported guided meshes show an explicit
  unavailable state, never an unguided approximation; empty meshes stay empty.

Historical diagnostic visual contract (superseded by the pixel-for-pixel user
clarification above): N1 used a 1100×700 preset/layer band, one waveform and three
morph controls to prove native decoding/rendering. That agent-designed composition
is not the Cycle v1 layout and must not be carried forward as the product UI.
Its render ownership/geometry tests remain useful implementation evidence only.

Evidence gates: real SimpleBass/Epiano2 XML and Cello JSON plus archive decoding;
core-output parity; two morph updates with zero file/mesh reload counts; retained
geometry lifetime; failed-open document preservation; guided/empty states; Qt
routed input, resizing, screenshot and native shutdown. Test fixture globals may
initialize tables, never the legacy component tree.

### Subsequent work / deletion targets

N1 is only the first replacement slice, not a product completion criterion.
Extract modulation/oscillator state, guide resource preparation, layer locks and
eligibility, effect state and preset preparation into domain owners shared with
the old authoritative implementation until its callers are deleted. Then prove
offline/full native instrument parity and rebuild semantic editors, surfaces,
effects, envelopes, menus, settings and audio-device controls in Qt. Preserve
existing automation IDs, persisted schemas and gesture complexity.

End-state deletion targets remain the old `PluginWindow`/`MainPanel` frontend,
JUCE panel/widget-owned model state, UI-bound undo targets, legacy renderer and
UI-driven preparation/lifecycle dependencies. Do not call retaining the old
source as an external baseline an in-process bridge. Plugin-host integration
and platform/DPI/deployment proof follow native behavior; they remain required
before shipping the corresponding formats.

### N1 verification and refactor review

Implemented/verified on Ubuntu/X11 with Qt 6.5.3 and GCC 11. `CycleQt`,
`CycleNativeDocument_tests`, `CycleNativeView_tests`, `AmaranthLib_tests` and
`Cycle_tests` build in `build/standalone-debug` with explicit `--parallel 6`.

- 8 native domain tests passed (8,044 assertions): real-mesh core parity, two
  morph changes, one authoritative morph state/clamping boundary, nonfinite
  rejection, snapshot ownership, unsupported/empty states, selected-layer
  loading, and unchanged movement counts at 1 versus 64 unrelated layers.
- 5 shared-reader tests passed (179 assertions), including real XML/JSON,
  archive metadata, embedded streams/header offsets and malformed inputs.
  Existing five `PresetMigrator` CTests also passed.
- `CycleNativeQuickInteractions` passed all seven cases (plus setup/cleanup):
  routed Qt pointer/keyboard input, two movement updates with changed rendered
  image, .001 steps/endpoints, resizing/grid geometry, failed-open preservation,
  guided/empty replacement and geometry lifetime. Not OS-level X11 input proof.
- Three rebuilt legacy preset CTests passed: canonical shipped default,
  standalone migration and Cycle 1.8 envelope/master-volume restoration.
- Five fresh native application processes exited 0 cleanly using the ordinary
  Qt application loop (`build/cycle-native-launch-proof/`). Plugin shutdown is
  not exercised or implied by this result.
- Captured/reviewed `build/cycle-native-first.png` at 1100×700, DPR 1; log
  `build/cycle-native-first.log` has no assertion/QML failure. This is real
  SimpleBass source geometry, not the synthetic experiment surface.

Extraction evidence: `Document.cpp` shrank from 341 to 259 lines and its header
from 137 to 113. Header/file/archive/stream decoding decisions now have one
owner (`PresetFileReader`, 125-line cpp / 14-line header), called by both old
Document and the native session. Native code introduces no alternative preset
migration, mesh interpolation or DSP algorithm.

Responsibilities reviewed: session owns document/morph/selection/render product;
Qt binding owns value/notification translation; scene item owns display geometry;
entry point owns native application lifetime. The review removed mirrored Qt
morph values and duplicate clamping decisions: the domain alone accepts values,
and bindings supply facts and publish notifications. Largest new production cpp
is the 312-line session; native production headers are each under 70 lines.
Movement's only size-dependent work is the required selected-mesh render product;
resize performs no domain render. No per-bin/sample/pixel scalar math additions;
the sole `std::isfinite` usage checks three control values outside a hot loop.
`git diff --check` passed; `clang-tidy` is unavailable locally. A separate
read-only architecture review found no blockers within N1's stated scope.

**N1 is complete; the native instrument remains in progress.** The full-engine,
audio parity, guide-resource and semantic-edit gates above remain unfinished.
Do not treat a read-only mesh view as a complete Cycle port. Native work is
prioritized over plugin hosting; no commitment to reliable plugin shutdown is
inferred from the five native launch passes.

### Slice N2: shared guide resources (implemented)

Authoritative sources: `GuideCurvePanel` owns persisted guide levels/seeds,
8192-sample table/noise/scratch storage, FX table preparation and provider calls;
`GuideCurveTableDsp` owns the existing sampling/noise math; `MeshDefaults` owns
post-load guide phase-padding migration. Extract ownership/preparation to
`lib/src/Curve/GuideCurveResources` and guide-only geometry bootstrap/migration
to `GuideCurveMesh`. Old panel and native session call the same implementations.
Delete the panel's table/property/storage implementation and the guide branch's
geometry algorithm from MeshDefaults; retain only presentation, controls, locking
and literal delegation. Keep mature `FXRasterizer` and `GuideCurveTableDsp`
unchanged. No new Qt renderer or copied guide math.

Compatibility contract: ordered guide slots, stored DSP-domain levels (not
squared again), explicit seed preservation and stable index defaults for -1;
initial first-slot seed 0 remains distinct from deserialization defaults.
Absent properties retain prior values, unlike an explicitly empty section.
Preserve table density as source vertex count and bulk versus single-table empty
fallbacks (-0.5 versus +0.5). Use 0.05 start, 0.9/8191 interval and subtract 0.5
for prepared tables. Padding migration remains geometry-based/idempotent,
not version-based; do not call blanket Mesh::updateToVersion on canonical JSON.

Boundary/lifetime: legacy callers keep their existing synth/render lock order;
resource preparation and scratch consumption require externally serialized use,
not a newly claimed realtime/concurrent provider contract. Native candidate
state owns its resources and referenced guide meshes; prepare only selected
mesh dependencies and retain them across morph changes. Render with explicit
provider binding, clear it before the candidate can die, then publish owned
coordinates only. No resource preparation or document scan per movement.

Baseline proof captured before production extraction:
`build/guide-resources-before.json` and `.log`, using
`[cycle][guide-resource-proof]`. The legacy-only harness records Cello's ten
full tables, densities, stored parameters, scalar/block sampling and direct
core time/phase waveforms at fixed coordinates/seeds. Compare after extraction
with that independent artifact; Cello alone does not exercise the unpadded
migration branch, so add geometry/default/fallback tests as well. Full native
instrument/audio/editing and plugin lifecycle remain unfinished.

### Slice N3: engine-owned oscillator playback targets (implemented)

Remove engine/visualization reads of JUCE oscillator sliders without inventing a
new synth or a parameter bridge. `SynthAudioSource::paramChanged` already owns
output-gain targets and dispatches scaled duration to voices; make it retain the
exact pre-quantized duration as an atomic control target as well. Existing
`CycleDsp::voiceLengthSeconds`/`outputGain` mappings remain authoritative. The
source supplies duration/gain to note startup, global envelope timing and visual
processing; no consumer calls `OscControlPanel` for these engine facts.

Legacy controls still submit parameters through the existing DSP command path.
The programmatic sample-length setter must publish its mapped/clamped duration
to the engine target while preserving its existing no-controller-dispatch
behavior. ParameterGroup UI automation/undo/normalized persistence remains a
later extraction: do not claim N3 completes the oscillator document model.
Do not duplicate codecs/mappings or create QObjects accessed by audio. Default
duration remains the .5-normalized mapping, later commands publish exact mapped
seconds before existing MIDI-style dispatch quantization. Gain smoothing and
host IDs remain unchanged. O(1) atomic reads replace O(1) widget reads; no audio
allocation or wider graph/model traversal. Test preset/default targets, two
updates and programmatic length, derived tempo effects, and legacy preset/audio
contracts. Full zero-Component synth composition is still a later gate.

### N2 / N3 verification and responsibility review

N2 removes guide properties, table/noise/scratch storage, codecs, table filling
and provider sampling from the panel into `GuideCurveResources` (215-line cpp,
66-line header). `GuideCurveMesh` (47-line cpp / 11-line header) owns the one
bootstrap/padding implementation. `GuideCurvePanel` shrank from 628/154 to
491/94 cpp/header lines; `MeshDefaults.cpp` from 340 to 317. Its guide branch
now delegates and returns; no copied guide migration remains. The old panel
retains controls, display rendering, existing lock order and literal provider
translation; it does not retain a second guide resource implementation.

The refactor review caught and removed a duplicate FX bake in live updates:
`fillPreparedTable` samples an already-prepared caller product without baking
or retaining it. Legacy single/bulk preparation therefore retains its original
bake counts; native preparation owns its own FX rasterizer and uses the same
fill operation. Separate counters verify table fills versus actual owner FX
bakes across two updates. Legacy density deliberately reads durable live layer
facts (including reorder/preview/shrink); native owned resource density is
prepared metadata. Tests cover that distinction without rebaking for metadata.

Native `PresetGuides` (164-line cpp / 37-line header) owns decoded guide references
and only selected mesh dependencies. `PresetSession` grows from 312 to 342
lines but remains selection/lifecycle/render orchestration; guide decoding,
materialization, padding and caching live below it. Stage a new document before
replacement; scoped provider binding clears on success/exception; publication
owns coordinates only. Missing/damaged/float-overflow guide coordinates are
unavailable, not clamped/substituted. Empty loaded guide meshes retain Bulk
-0.5 tables and density zero; bootstrap is not applied during preset loading.

A previously undefined shared-core edge was found: zero-density component guides
produced infinity then converted it to int during resolution selection.
`WaveformBakePolicy` now explicitly uses the minimum supported 32 samples in
that case, preserving guide application and the empty table. This is the bounded
limit of the existing maximum downsample ratio, not claimed parity with undefined
behavior. Positive-density arithmetic is unchanged. Regression tests cover
low/high detail and two morph positions; note recorded in `audio-bugs.md`.

N3 makes the source's physical command targets authoritative. Duration and gain
are relaxed atomic publications, preserving default mappings and existing
controller quantization. Audio alone advances the unchanged gain smoothing:
it loads the command target at block processing before the existing update/ramp.
Testing settle/direct-set paths synchronize command and execution state too.
No new audio-thread allocation, lock or scalar hot-loop math was introduced.
Engine/visualization consumers no longer fetch duration/gain from OscControlPanel.
A native normalized parameter document/semantic undo is **not** implemented by
this target extraction and remains a deletion gate.

Review also found queued display automation could overwrite a later programmatic
sample length. `ParameterGroup::setKnobDisplayValue` centralizes the existing
cache/display mechanics without semantic/DSP dispatch; old `setKnobValue` reuses
it, and the programmatic setter publishes the latest value through it. Tests
queue duration A and unrelated volume automation, publish duration B, flush the
queue and assert B persists in widget/cache/serialization/engine while no extra
voice controller is dispatched. Gain-ramp output is not independently measured;
the existing interpolation algorithm remains unchanged.

Test composition was refactored rather than growing a preset test switchboard:
`TestPresetRoundTrip.cpp` shrank from its temporary 901 lines to 404; shared
legacy harness/lifecycle lives in `tests/Support/CycleTestHarness`, with guide
and oscillator sequence tests in separate files. The harness is an external
legacy baseline only and is not linked into the native application.

Final evidence (Ubuntu/X11, Qt 6.5.3, GCC 11, explicit --parallel 6):

- 32 focused shared tests passed, 48,031 assertions: guide state/codecs/filling/
  density/scalar+block DSP, padding/bootstrap, waveform/empty-component behavior
  and shared preset reading.
- 18 native domain tests passed, 33,787 assertions: real guide-backed parity,
  selected dependency caching, empty/missing/overflow cases, persistence defaults,
  failed-open/snapshot lifetime and fixed movement work with unrelated data.
- 13 legacy preset/guide/oscillator-target cases passed, 89,827 assertions.
  No JUCE assertion findings in the verification logs.
- `CycleNativeQuickInteractions` passed all seven cases after the guide update,
  including opening Cello and two routed pointer movements without resource
  reload/preparation. Cello's authored time endpoints are equal; its test does
  not require artificial shape changes, and the independent nonidentical Epiano
  gesture/image regression remains in place.
- Pre-extraction `build/guide-resources-before.json` equals final
  `build/guide-resources-final.json` exactly, including all ten tables, stored
  parameters, density, scalar/block output and time/phase waveforms. Actual native
  published X/Y arrays (`build/native-guide-proof.json`) exactly equal the old
  legacy time-mesh output at morphs (.5,.25,.5) and (.5,.75,.5).
- Captured/reviewed `build/cycle-native-cello.png` at 1100×700, DPR 1; its bounded
  native process exits 0, with no QML/assertion/Qt affinity findings.
- Five fresh bounded launches (Cello three times, Epiano2 and SimpleBass) exited
  0 cleanly after the extraction; logs: `build/guide-native-launch-proof/`.
- Commands/logs: `build/native-migration-verified-build.log`,
  `native-migration-verified-{legacy,shared,domain}.log`; `git diff --check`
  passes. `clang-tidy` unavailable. The build reports the existing unrelated
  enum-mismatch warning at `CycleAutomation.cpp:1128`; that source is untouched.

New production files are all below review size thresholds. Existing
`VisualDsp`/voice orchestration files only replace widget lookups with engine
accessors; no algorithms or responsibilities were added to those large files.
Dependency direction improves from audio/visualization → UI parameter getters
to audio/visualization → source command targets. Mature guide DSP/FX/rasterizer
sources remain authoritative; only the explicitly defined empty-component guard
changes their edge behavior. Source formatting, changed hot loops and the full
production diff were reviewed; a focused second architecture review found no
remaining N2 blockers.

N2/N3 are complete within these boundaries; the full native instrument remains
in progress. Next are modulation ownership/routing, effect state, guide-provider
injection into the full engine, layer synchronization/eligibility and preset
preparation. No plugin-lifecycle work is required before continuing native work.

### Slice N4: authoritative modulation model/routing (in progress)

Baseline: `ModMatrixPanel` is 1370 cpp / 264 header lines and owns ordered
mapping/header state, utility values indirectly via widgets, codecs, numeric
output layout, defaults/conflicts/layer policy, routing and GUI feedback.
Audio constructors and note/controller callbacks depend on that Component.
Before extraction, `[modulation-proof]` passes 2982 assertions and records
`build/modulation-before.json`. The frozen legacy test binary and HEAD/dirty
state/preset+binary hashes are in `build/modulation-baseline/`.

Extract a specifically Cycle-domain, non-UI `CycleDsp::ModulationModel` module
under `lib/src/Audio/CycleDsp/`, shared by the legacy runtime, native callers and
legacy default migration. This is not generic graph infrastructure: its raw
input/output IDs, dimensions and target group numbers are the existing Cycle
preset/routing protocol, not C++ UI client types. Split numeric layout/types,
model commands/routing and codecs into cohesive files rather than moving the
panel wholesale into another switchboard. `PresetMigrator` keeps XML schema
migration but delegates default wiring to the same owner; no second converter
or default mapping implementation is added.

The core owns ordered inputs/outputs/mappings and twenty command utility values;
UI headers, labels, menus and control caches are derived presentation only.
Preserve alias output decoding (no modulo alignment), accepted loaded None and
duplicate mappings, first-pair lookup, same-output/dimension conflict replacement,
weak programmatic assignment versus interactive yellow/VoiceTime eligibility,
and exact-ID layer add/remove without renumbering. Preserve missing-section
retention, malformed/empty reset distinctions, XML's lack of utilities, short
utility prefix retention, missing utilities zero reset and raw routing values.
No hidden panels, QObject callbacks or serialized snapshots on live routes.

A non-Component `ModulationService` composes the core with MeshLibrary/Document
facts and the existing audio sink. It alone owns model synchronization and
registers the modMatrix section/listener. Audio and legacy UI both call it;
no service calls back into the old panel. Routing scans M mappings as before,
delivers matching entries in stored order, prunes invalid entries without new
per-event allocation and preserves voice/broadcast/global-scratch fanout in
SynthAudioSource. Input inversion/normalization and renderer-specific updates
remain unchanged. Output decoding is a shared O(1) protocol operation.

Control-originated routing acquires the existing audio lock before the model
lock; audio-origin routing reuses the recursive lock. Layer callbacks under
MeshLibrary's lock acquire only model synchronization, never audio. Route
validation consumes cached six-group facts, never acquires the mesh lock or
copies a model. Binding/unbinding sinks occurs at quiescent lifecycle boundaries.
Red/blue observations use atomic value+generation publication (identical values
still refresh visibility). Presentations consume feedback on their GUI threads;
telemetry never mutates editable morph coordinates or reroutes CC1.

Explicit corrections, not hidden parity claims:

- Output stride comes from the current preset's details.productVersion before
  validation, not the previous document's post-load audio field. Schema version
  is not product version. Add 1→2→1 transition coverage; normal legacy baseline
  fixtures retain exact output.
- Utility persistence reads the authoritative latest command (clamped for saved
  unit-value representation), not a potentially stale async slider. Raw command
  routing/getters retain existing semantics; normalized UI values remain derived.
  Add delayed-display/serialization sequence coverage rather than preserving
  stale-document behavior as a second widget-owned model.
- Layer removal notifications now originate in `MeshLibrary::removeLayerKeepingOne`
  after an actual erase, with its original index. Sole-layer replacement retains
  the slot/wiring. Remove three UI-owned eligibility/notification sites; the
  guide-reference repair method `MeshLibrary::layerRemoved` retains its existing
  repair work but no longer emits this structural event. This fixes spectral
  two→one cached validation and scratch post-removal-index mistakes rather than
  preserving stale/out-of-range delivery. Constrain the selected index before
  notifying listeners after erase: actual two→one UI tests exposed the legacy
  out-of-bounds selected-layer crash. Do not renumber surviving raw IDs.
- Raw utility commands use one shared unit-value projection for saved and display
  values, avoiding negative/NaN display assertions without changing raw routing.
  Programmatic assignment retains its weaker legacy contract; popup/cycle edits
  validate interactive eligibility atomically in the model command.

Legacy panel presentation refreshes structure only when structural revision
changes; a utility movement must not clone the mapping arrays, rebuild headers,
serialize, read files or touch unrelated meshes. Codecs may allocate at explicit
load boundaries. Future native semantic editing/undo is not claimed by this
extraction: N4 proves headless model/persistence/routing and removes the engine's
ModMatrixPanel dependency while the full engine/effect/layer/load gates remain.

#### Shutdown checkpoint (2026-10-22; unverified implementation)

Paused at the user's workstation-shutdown request. N4 source extraction is on
disk, but has **not been configured, compiled or tested**. Do not treat it as a
completed slice. All migration work remains uncommitted on
`integration/cycle-v1-qt-quick`; preserve unrelated work and leave `.codex` alone.

- Added shared modulation types/model/codecs and fourteen core test cases;
  `PresetMigrator` delegates default wiring to the shared owner.
- Added `ModulationService`, engine sink integration, document registration and
  atomic feedback. Legacy matrix/morph panels now consume service state; matrix
  cpp reduced from 1370 to approximately 673 lines (review still pending).
- First resume task: adapt `TestModulationProof.cpp` and
  `TestPresetRoundTrip.cpp` to panel `getMappings()`, `getInputs()`,
  `getOutputs()`; send layer notifications to the service and call
  `refreshPresentation()` for deterministic UI synchronization.
- Reconfigure `build/standalone-debug` so new globbed sources are discovered;
  build `AmaranthLib_tests`, `Cycle_tests`, `CycleQt`,
  `CycleNativeDocument_tests`, `CycleNativeView_tests` with `--parallel 6`.
- Run `[modulation]` and `[modulation-proof]`; compare stable phase output with
  `build/modulation-before.json` and its frozen pre-extraction binary. Current
  product-version ordering and latest-utility persistence corrections above
  require explicit separate sequence assertions, not blanket parity claims.
- Still required: service/source routing integration tests, 1→2→1 product-version
  transitions, delayed utility display/persistence and no-structural-rebuild
  sequences, and allocation-free valid/pruning route proof. Existing allocation
  instrumentation is in `lib/tests/TestVoiceRasterizer.cpp`; reuse/extract it
  rather than introduce conflicting global allocation overrides.
- Then run prior shared/native/legacy/Qt interaction suites, focused legacy UI
  fixtures where practical, responsibility/refactor/style review, size/diff/hot
  loop checks, and update this status with actual results. Native app remains
  read-only/no-audio; plugin-host lifecycle work remains deferred.

#### N4 implementation and verification (2026-10-22)

This supersedes the unverified shutdown checkpoint. The extraction builds and
its routing/codec/ownership checks pass, but **N4 remains in progress**: complete
source/voice envelope smoothing advancement still needs owner-level proof. The
initial immediate-effect test assumptions were corrected after the user's
clarification below; current tests do not require audio to snap. No native
playable-instrument completion or plugin lifecycle correctness is implied.

Implementation/refactor review:

- `ModulationModel` is the only mapping/default/conflict/layout/routing owner;
  codecs are cohesive separate source. `PresetMigrator` reuses its defaults.
  Legacy audio/automation uses `ModulationService`, never the matrix Component.
- Service owns command synchronization, cached layout facts and atomic feedback;
  source retains authoritative per-voice/global-scratch fanout. Audio→model lock
  order and quiescent sink binding remain explicit. Mesh mutation callbacks take
  model synchronization only. No route copies/snapshots or GUI callbacks.
- `ModMatrixPanel` shrinks 1370→672 cpp / 264→185 header lines. It owns controls,
  menus and revision-derived caches, not document/DSP state. The feedback timer
  in the existing 778-line `MorphPanel` consumes generations, not editable morph
  commands. Utility refresh never rebuilds table headers or redispatches DSP.
- Core sizes: model 286/88 cpp/header, codec 173 cpp, protocol types 87 header;
  service 273/121. Existing source 620/233 retains fanout with no copied DSP.
  `MeshLibrary` is 754/215; its added responsibility is publishing the actual
  structural mutation, not deciding modulation eligibility. Three UI removal
  decision sites are deleted. Source/provider/rendering policy owners remain
  explicit; no multi-client adapter or new node-kind switchboard was added.
- Review corrected programmatic versus interactive assignment and shared
  display/persistence normalization. Popup eligibility is checked atomically
  when submitted, not trusted from an earlier menu state. Review found the
  spectral removal stale-facts regression and tests exposed/fixed the legacy
  invalid selected-index crash; both are covered through actual UI handlers.
- Test code is split into core, legacy proof, service/UI sequences and envelope
  delivery files. Existing allocation hooks are shared through test support,
  with one global allocation override definition, not competing instrumentation.

Verification on Ubuntu/X11, GCC 11, Qt 6.5.3, explicit `--parallel 6`:

- Configured and built `AmaranthLib_tests`, `Cycle_tests`, `CycleQt`,
  `CycleNativeDocument_tests`, `CycleNativeView_tests`, and actual `Cycle`.
  The initial timed-out compile left a zero-byte Waveform object; deleting that
  build artifact and resuming resolved the linker error. App build later timed
  out at link; incremental rerun completed. No source workaround was needed.
- All **32 pre-extraction baseline phases match exactly** in
  `build/modulation-before.json` and `build/modulation-after.json` (real presets,
  defaults, XML, utilities, ordered conflicts/cycles/layers and alias IDs).
- **65 shared cases / 49,603 assertions** pass: `[modulation]`, voice rasterizer,
  preset, guide/guide-mesh and waveform filters. The 17 modulation cases include
  calibrated exact C++ allocation counting, zero-allocation valid/pruning routes,
  retained storage, stable work under unrelated headers/layer-count growth, and
  actual visited/delivered/pruned counts. Direct malloc/over-aligned allocations
  are outside that existing allocation hook's scope.
- **28 legacy cases / 4,261 assertions** pass in
  `build/modulation-legacy-final.log`: service tests excluding the documented
  `[envelope-effect]` failures, baseline proof, direct-source envelope parity,
  presets (now retaining modMatrix in roundtrip comparison), guide and oscillator
  targets. This includes product-version 1→2→1 loads, latest utility persistence
  before GUI dispatch, nonfinite/raw projection, no header rebuild or rerouting,
  weak/interactive assignment, actual index-0/1 removals in four UI domains,
  sole-layer replacement, and exact shared listener publication contract.
- **18 native domain cases / 33,780 assertions** pass; CTest
  `CycleNativeQuickInteractions` passes its seven interaction cases. Native
  Cello capture exits 0 without assertion/QML errors:
  `build/modulation-native-cello.png`, `build/modulation-native-launch.log`.
- Real legacy menu fixture executes eight successful commands but times out
  during exit; dialog/capture executes three successful commands and exits 0.
  Reviewed `build/modulation-matrix.png`. Startup VisualDsp NaN and one
  intermittent missing-singleton assertion are recorded in `ui-bugs.md`; these
  runs do not establish clean legacy lifecycle. The supplied capture/runner
  shell scripts are macOS-only, so Linux uses the same in-app fixture CLI.
- `git diff --check` passes; changed production code and hot loops reviewed.
  No new per-sample/bin/pixel scalar math. `clang-tidy` is unavailable. Independent
  ownership review found no additional extraction blockers after corrections.

**Clarified render boundary (user direction):** audio-consumer `EnvRasterizer`
updates are intentionally target-based. Do not globally snap `updateValue`,
`renderWaveformOnly`, or `renderToBuffer`, and do not label the standalone
unchanged current value as a DSP defect. Graphics must explicitly resolve their
targets (or use a resolved target-position copy). The previous immediate-endpoint
standalone/audio-effect tests conflate these contracts and require correction,
not production changes to satisfy that assumption.

Small graphic fix design: `VisualDsp::rasterizeEnv` resolves its graphic instance's
morph to target before preparing output, uses `setValueDirect` for each Red/Blue
sweep coordinate, and restores the selected coordinate afterward. The same
mature renderer/sampler/normalization is retained; no audio consumer calls this
visualization boundary. Complexity remains O(number of requested local slices)
with O(1) coordinate publication per slice and no unrelated model/resource work.
Tests compare real authored graphic products at successive targets and each
sweep coordinate to explicit resolved-position oracle output, while a distinct
consumer proves target/current separation and explicit elapsed-sample smoothing.

A separate owner-level audio gap remains: local/global consumers do not advance
private rasterizer morph coordinates or rematerialize as smoothing advances;
`SynthesizerVoice::updateSmoothedParameters` is empty. Its call sites overlap
cycle/unison and block phases, so simply filling every hook could over-advance.
Record that independently in `audio-bugs.md`; do not invent a cadence, weaken an
intended smoothed-effect contract, or treat routed/direct no-op parity as audible
effect proof. N4's complete downstream audio-effect gate remains open.

#### Graphic target resolution verification (2026-10-22)

Implemented the clarified graphic boundary only. `VisualDsp::rasterizeEnv`
resolves its instance to target, writes each Red/Blue sweep coordinate directly,
and restores a full saved `SmoothedParameter`. Shared `EnvRasterizer`, smoothing,
playback, local voices and global audio consumers are unchanged. The full saved
parameter restores target/current/past values and smoothing configuration; a
float assignment would restore only the target and leave the last graphic slice
as current.

Replaced the three invalid immediate-audio-endpoint assertions with a real
standalone consumer contract: target 0.75 then explicit 128-sample advance gives
current 0.375; retarget 0.25 then 256-sample advance gives 0.28125. Both authored
scratch/volume outputs must match independently positioned oracles and differ
from unchanged envelopes. Comparing oracle elapsed-time suffixes guards playback
continuity, not merely restarting equivalent blocks. Real-source routed/direct
sequence parity remains separate. No hidden/expected-failure tags or no-op-as-
correct expectations were introduced. This corrects the test boundary to user
intent; it does not establish missing full-engine owner advancement.

- Two `[graphic-envelope-morph]` tests fail without the production fix and pass
  after restoration. They use real `31BMI` scratch and `AcidStab` volume meshes,
  successive targets, Time and Red/Blue views, both restoration modes, explicit
  authored-position output, and an independent audio rasterizer with pending
  target/current separation. Four focused cases pass **1,124 assertions**.
- Built `Cycle_tests`, `Cycle`, and `AmaranthLib_tests` using `--parallel 6`.
  Final legacy filters include all modulation cases (no failure exclusion),
  graphics, presets, guide and oscillator targets: **31 cases / 5,283 assertions**.
  Shared envelope/modulation/guide/preset/waveform filters pass **81 / 49,676**;
  native domain tests pass **18 / 33,780**. Qt interaction CTest passes all seven
  cases. No assertion findings in these test logs.
- All **32 modulation baseline phases still match exactly** using
  `build/graphic-envelope-modulation-proof.json`. Logs:
  `build/graphic-envelope-{before-tests,tests,final-build,final-tests,shared-tests,native-tests}.log`.
- Live envelope screenshot attempt failed before the envelope controls: the
  OpenGL renderer dereferenced null current-layer properties during preset
  replacement in `Waveform3D::getLayerScratchChannel`. Stack/logs are recorded
  in `ui-bugs.md`; no screenshot or clean runtime proof is claimed. The supplied
  capture wrapper is macOS-only; the attempt used the existing in-app Linux CLI.
- Refactor/style review: the production fix adds three lines net in existing
  1,926-line `VisualDsp`, without a new rendering algorithm or dependency.
  Responsibilities remain spectrum/time/effect presentation and envelope-product
  preparation; the latter's policy collaborators are `EnvRasterizer`, sampler,
  and morph parameters. The existing oversized visual-DSP ownership is recorded
  in `refactors.md`, not expanded by a new helper/adapter. A read-only review found
  no blockers. `git diff --check` passes; the changed sweep performs coordinate
  writes and mature sampler calls, with no scalar std math or new allocation.
  `clang-tidy` is unavailable.

The graphic fix is complete. N4/full native instrument remain in progress at
the separate audio-owner cadence/rematerialization gate; plugin lifecycle work
remains deferred and no audio smoothing behavior was changed.

#### N5 engine guide-runtime ownership (implemented within the boundaries below)

Authoritative numerical owners already exist: `GuideCurveResources`,
`GuideCurveMesh`, `FXRasterizer`, and `GuideCurveTableDsp`. Extract a non-Component
runtime that owns those resources, guide persistence, preparation and the stable
`GuideCurveProvider` consumed by voices. Bind it before voice construction;
keep it alive through local/global envelope reconstruction and preset changes.
Panel code submits guide edits and consumes rendering, never becomes a callback
dependency of the runtime. Preserve durable live-layer density semantics and
reuse `fillPreparedTable` when an FX presentation product already exists;
do not replace it with cached density or introduce duplicate bakes.

Deletion targets: guide panel resource ownership and serialization, panel-backed
provider lookups in `CycleBasedVoice`, `SynthFilterVoice`, `SynthesizerVoice` and
`SynthAudioSource`, panel `tableSize` references, provider composition wiring and
`FileManager`'s panel-specific guide preparation. Keep layer eligibility, effect
state/resources and whole-preset preparation in separate later slices; moving
`doPostPresetLoad` wholesale would only relocate its UI-bound switchboard.

Proof: owner operates without a panel; independent guide baseline equality;
unchanged bake/fill counts; two live edits with work independent of unrelated
resources; preview/cancel and missing-section transitions; provider lifetime
through preset replacement and local/global envelope reconstruction. Full engine
and native audio gates remain open, as do normalized parameters/semantic undo.

N5 implementation contract:

- `GuideCurveRuntime` is a non-Component Cycle owner of existing
  `GuideCurveResources`, persistence and preparation. Provider/sample math and FX
  preparation remain unchanged. Parameter values cross the UI boundary by value;
  no mutable resource reference or runtime→panel callback escapes.
- The Initializer owns the runtime separately, registers it externally with the
  repository and binds its provider before consumers are constructed. It detaches
  document observation after quiescing producers, destroys repository consumers,
  then destroys the runtime. No assumption about repository array deletion order
  is needed. Panel-free clients may own the same runtime against mesh/document
  collaborators; the native Qt viewer is not wired to old panels.
- `GuideCurveProvider::ScopedAccess` serializes complete provider consumption at
  mature rasterization entry points. Existing immutable/single-owner providers
  default to no-op access. Runtime mutations/preparation use the same recursive
  resource gate; provider scalar reads add no per-sample lock. Borrowed tables
  remain valid only within scoped access. Lock order for the legacy client is
  audio→panel render→resource; graphics may take render→resource. Runtime never
  acquires an audio or panel lock and never calls back into them. Mesh callbacks
  are not runtime preparation/command boundaries. Live mesh mutations retain
  existing audio/render protection; this extraction does not solve whole-model
  replacement/OpenGL lifecycle races.
- Explicit document sections decode through the existing codec. During a valid
  document application, preparation is deferred until completion: migrate only
  guide padding, reconcile capacity, then prepare current durable guide meshes
  once. Missing sections retain parameters/seeds/surplus entries while preparing
  the new live mesh set. Rejected roots cause no guide preparation. Direct codec
  calls outside document application retain immediate prepare semantics. Remove
  the guide-specific migration and panel-preparation call from FileManager.
- Single interactive fills synchronously consume the panel's already prepared FX
  sampler with zero additional owner bakes. Headless bulk preparation uses the
  existing resources' FX path. The panel restores its own presentation product
  separately, never asks the runtime to render a Component. Reorder/preview/live
  density and index-zero/nonzero resource removal semantics remain unchanged.
- Movement cost remains selected local FX preparation + fixed 8,192-sample fill,
  not unrelated resources. Control entry may reconcile structural capacity; a
  live fill must not scan all meshes, serialize or allocate storage. Counters
  distinguish actual headless FX bakes, reused prepared fills and UI restoration.
  Independent baseline before this ownership change is `build/n5-guide-before.json`.

N5 implementation/refactor review and evidence:

- `GuideCurveRuntime` is 188 cpp / 67 header lines. It alone owns the existing
  resource object, guide persistence, capacity/buffer reconciliation and load
  preparation. The public API returns parameters by value, accepts physical
  levels and prepared waveforms, and owns nonzero-index removal/buffer rebinding.
  The panel no longer decides storage rebinding or implements provider/codecs.
- `GuideCurvePanel` shrinks **491→387 cpp / 94→70 header**. It retains controls,
  existing editing/selection/preview and its FX presentation. Single edits reuse
  that prepared sampler: one fill, zero runtime FX bakes, unchanged storage and
  unrelated tables at 0 versus 64 extra guide layers. No interaction or sampler
  algorithm is copied. Preview/cancel deliberately retains its last published
  table until explicit refill, while density always follows the durable layer.
- Provider identity is bound before consumers are constructed. Constructor and
  reconstruction paths use the repository's engine provider; all audio and
  visualization `GuideCurvePanel::tableSize` references are replaced with the
  provider constant. No `GuideCurvePanel` reference remains in `cycle/src/Audio`
  or FileManager. Initializer owns the runtime externally, detaches observation
  after quiescing audio, destroys repository consumers, then destroys resources.
- Shared scoped access covers trilinear geometry/waveforms, **chained voice
  rendering**, envelope geometry/materialization, and deferred envelope playback.
  The first review caught the chained path bypass; its full entry is now scoped.
  Scalar reads acquire no individual lock. Borrowed tables and mutable sampling
  scratch are protected across complete consumption; default owned/immutable
  providers keep no-op access. `GuideCurveProvider` is 14 cpp / 36 header lines.
- A second review finding exposed synchronous dependent rendering inside
  `Envelope2D::readJSON` while guide decoding had replaced unbound tables.
  Envelope codecs now restore model/settings during document application and
  defer rebind/render/enablement to completion after guide migration/preparation.
  Direct codec calls outside loading still refresh immediately; missing sections
  also refresh against restored mesh state. Tests inspect the **first** published
  guided envelope, without a repair render. No lazy preparation or fake fallback
  was added to provider getters.
- Document completion does not establish valid input by itself; only a handled
  section schedules guide work. Present/absent/empty sections, shrink/growth,
  failed decoding/rejected roots and retained surplus entries/seeds are covered.
  Guide-only padding migration precedes preparation. FileManager keeps effect
  migration and whole-engine/UI orchestration; no new switchboard replaces it.
- Document application still requires producer quiescence and existing mesh/render
  protection. The resource gate is not a solution for arbitrary concurrent preset
  replacement, editor host teardown or OpenGL layer-pointer lifetime. Existing
  bug notes remain open rather than being hidden by this extraction.

Verification (Ubuntu/X11, GCC 11, Qt 6.5.3, `--parallel 6`):

- Built `AmaranthLib_tests`, `Cycle_tests`, actual `Cycle`, `CycleQt`,
  `CycleNativeDocument_tests`, `CycleNativeView_tests`. Logs:
  `build/n5-final-build.log`, `build/n5-final-incremental-build.log`.
- **46 legacy cases / 96,243 assertions pass** across guide-runtime/proof,
  modulation/proof, presets, guide, oscillator targets and graphic-envelope
  regression filters (`build/n5-legacy-final.log`). The existing VisualDsp NaN
  assertion at the shifted line 73 is emitted once during a factory-load update;
  passing Catch assertions are not an assertion-clean whole-runtime claim.
- Headless runtime tests use only mesh/document/constants/edit-watcher
  collaborators, not `CycleTestHarness` or a hidden panel. They prove real Cello
  prepared FX/scalar/block parity, staged load behavior, seed/removal/density
  semantics, two fixed-cost fills and a bounded read/rebind exclusion sequence.
- Parent integration tests cover Cello→31BMI→Cello local/global reconstruction,
  stable provider identity and real output matching independent production voices
  backed by separately prepared resources; a no-provider voice is a nontrivial
  guided-effect control. Note-on is preceded by the actual `prepNewVoice` and
  global-buffer preparation lifecycle, not approximated voice initialization.
- Guide-backed envelope load tests use a high slot/component guide and A→B→absent
  carry. First published volume/scratch buffers match independent mature-renderer
  oracles and differ from unguided output. Sampling stays within the authored
  domain; out-of-range fallback cannot manufacture this proof.
- **95 shared cases / 49,957 assertions pass** (`build/n5-shared-final.log`),
  including five access cases / 211 assertions for scalar/component reads,
  chained priming and subsequent cycles, direct envelope materialization and
  deferred playback. Scopes are balanced on empty/interrupted paths; counts are
  bounded per operation, not per guide/sample. Existing voice allocation proofs
  still pass.
- **18 native domain cases / 33,780 assertions pass**
  (`build/n5-native-final.log`); `CycleNativeQuickInteractions` passes its seven
  cases. Bounded native Cello capture exits 0 with no QML/assertion findings:
  `build/n5-native-cello.png`, `build/n5-native-launch.log`.
- `build/n5-guide-final.json` equals both `build/n5-guide-before.json` and the
  older independent `build/guide-resources-before.json` exactly, including all
  tables, parameters, densities, scalar/block output and guided waveforms.
  `build/n5-modulation-final.json` retains all 32 baseline phases exactly.
- Independent review finds no remaining N5 blocker after chained access and
  dependent-load fixes. Style/hot-loop review and `git diff --check` pass;
  `clang-tidy` is unavailable. The architecture audit ran and reports existing
  Cycle V2 size-review entries (`build/n5-architecture-audit.log`); no Cycle V2
  production file was added or enlarged by N5.

Responsibility/size review: source/runtime ownership and guide preparation are
removed from the old panel, not duplicated. Initializer 542/52 owns composition
and lifetime; shared Trilinear header 395 lines retains its existing geometry,
waveform/capacity collaborators with only access scopes added. `Envelope2D`
811/120 crosses the cpp review threshold; its only added responsibility is its
own load-refresh lifecycle. Its existing model codec duplicates MeshLibrary
restoration and remains an explicit later envelope-ownership extraction, recorded
in `refactors.md`, not expanded into a new preparation policy. No new generic
adapter, domain-kind branches, interpolation or sampling implementation exists.

**N5 is complete within this owner/provider/preparation scope.** N4's separate
single-authority audio morph cadence/rematerialization gate and full native
instrument completion remain open. The native app is still read-only/no audio;
plugin lifecycle work remains deferred. Next independent engine extractions are
layer eligibility/synchronization and effect-state/resource ownership, followed
by authoritative whole-engine preset preparation and native audio integration.

### N6: native authored amplitude editing (domain proof implemented; replacement UI not accepted)

The user confirmed proceeding toward visible editing, but the authored-vertex
sidebar was the agent's chosen diagnostic UI, not an approved redesign. After
trying it, the user explicitly required pixel-for-pixel Cycle v1 reproduction and
rejected spending effort on intermediate reimagined editing controls. Preserve
N6's shared scalar/history/lifetime proof; replace its presentation with faithful
original editing regions rather than describing this sidebar as the product port.

Authoritative behavior and shared extraction:

- Cycle 1 `VertexPropertiesPanel::sliderValueChanged` owns relative offset,
  contextual range clamp and rollback for its expanded targets. Keep its target
  expansion/collision/publication policy unchanged; extract the scalar offset/
  clamp step and exact inverse rollback below it.
- V2 `TrimeshVertexEditCore` already owns scalar expected-before deltas,
  inversion/composition and direct index lookup. Extract scalar value mechanics
  to `lib/src/Curve/Mesh/VertexValueEdit`; both callers delegate instead of leaving
  copied scalar implementations. No V2 domain types enter shared mesh code.
  V2 guide-gain/cube-average behavior is not the same policy and stays separate.
- The shared core accepts a caller-supplied dimension/range and a `Vertex&`.
  A target-independent delta stores only dimension/before/after. Absolute and
  relative preparation, expected-value validation, apply, inverse and composition
  have one owner. No mesh scan, model serialization, collision approximation or
  owner-array copy is introduced.
- Intentional validation correction: the shared scalar boundary rejects nonfinite
  requested/current values and bounds rather than propagating NaN or treating
  infinity as a clamped request. Finite Cycle 1 offset arithmetic still adds in
  double, stores to float, then clamps; rollback now restores the exact original
  scalar instead of subtracting a rounded difference. Tests distinguish those
  corrections from unchanged finite-value behavior.
- Native editing permits only one explicit authored vertex's Amplitude `[0,1]`.
  It does not claim linked-target, Phase/Time/Red/Blue/topology, curve-average,
  guide editing or legacy canvas-drag parity. Amplitude does not change collision
  geometry; mature rendering remains the sole waveform generator.

Native ownership/lifecycle and cost:

- The GUI-thread domain session owns authored meshes and edit history. Retain
  lazily materialized visited layers so switching views cannot discard an edit;
  do not serialize mesh JSON on gesture commit. Clear history before replacing
  document-owned meshes on a successful open; failed opens preserve authoring
  state/history. Raw mesh pointers never reach Qt/render threads.
- Capture one scalar target at begin, apply/compose two or more updates in place,
  record the already-applied delta once at commit, inverse on cancel/undo, and
  forward on redo. Domain-owned JUCE UndoManager may provide the history host;
  actions target domain data, never a Slider/Component or a Qt widget stack.
- Begin/update/history payload scale with the one changed scalar. No deep Mesh
  or whole-vertex snapshots, JSON/string equality, graph copies, unrelated guide
  preparation or vertex lookup scans occur in movement/commit. Required local
  selected-mesh rendering remains separately O(selected mesh + waveform), as in
  N1; do not describe that entire product as O(1).
- Navigation cancels an uncommitted gesture; committed edits remain in retained
  layers and undo/redo can return to the affected layer. Explicit file replacement
  must confirm discarding modified work in the Qt UI. Full-preset save and audio
  are not claimed by this slice.

Historical diagnostic visual contract, **not accepted as replacement UI**:
at 1100×700, retain one dominant waveform with native text/grid/morph bands;
place a 240–260px authored-vertex inspector alongside it.
Clearly identify the authored vertex and its corner coordinates, show precise
amplitude and live waveform change, and provide ordinary Undo/Redo plus Escape
cancel and keyboard adjustment. Reuse the existing color/type/control family.
Thin visual tracks retain generous hit targets; .001 keyboard/direct numeric
entry supplies precision that a roughly 220px track cannot. No placeholder
instrument controls or false draggable-curve affordance.

Proof: shared legacy/V2 scalar parity; real native preset begin→two movements→
commit→observable authoritative waveform change→undo→redo; cancel/net-zero,
clamping/nonfinite rejection, failed-open preservation, layer-switch retention,
and replacement lifetime. Scale unrelated layers/guides/vertices while asserting
unchanged edit/copy/serialization/lookup/preparation counts apart from the named
local render. Routed Qt events, actual-size before/after capture, resize/focus/
keyboard and unsaved-replacement behavior are completion gates.

#### N6 implementation, review and proof (2026-10-23)

Ownership is now split explicitly: `PresetSession` retains visited meshes and
owns selection/navigation/publication; `AmplitudeEdits` owns the scalar gesture,
history identity and dirty policy; `VertexValueEdit` owns scalar preparation,
validation, apply, inverse and composition. The Qt view model only translates
properties/events. It queries domain-owned amplitude eligibility rather than
repeating Ready/selection policy. The new QML inspector is explicit authored
vertex selection, not a second legacy interaction implementation.

History uses already-applied scalar actions: the first JUCE `perform()` validates
the final value without writing it again; undo/redo apply inverse/forward and
publish one local waveform. Net-zero/no-op gestures preserve redo. Tokens track
modified state even after actual oldest-history pruning. Review found that
JUCE `clearUndoHistory()` leaves an abandoned redo stash; document reset now
reconstructs the entire history host before destroying cached target meshes.
A live-action gauge proves A/B/undo-B/C/reset releases all three actions while
their targets are still alive. Successful file replacement clears all history;
failed opens retain active edits and both sides of history.

Refactor/style review:

- `PresetSession.cpp` grows **342 → 489 lines**, header **69 → 96**. Its policies
  are native document lifetime/selection and publication; shared decoder,
  `PresetGuides`, mature rasterizer and `AmplitudeEdits` remain stable domain
  collaborators. No layer-kind switchboard, cloned graph, model JSON equality,
  owner-array snapshots or old UI calls were added.
- `AmplitudeEdits` is **178cpp / 73h**, `VertexValueEdit` **98cpp / 41h**;
  view model **130 → 189cpp / 94h**. QML separates the 250px inspector from its
  amplitude control. Domain scalar state never crosses the render thread;
  immutable waveform snapshots retain the original ownership contract.
- V2 scalar core is **336cpp** and adds no kind branches; it delegates scalar
  preparation/application/validation/inversion/composition while retaining its
  unrelated guide-gain/cube-average policies. Cycle 1 inspector remains **931cpp**
  and now delegates scalar offset/clamp/exact reverse rollback. Its remaining
  composition/extraction plan is recorded in `refactors.md`; its mature linked
  target/collision/publication policy was not copied to native code.
- Reviewed the production diff and `git diff --stat` (the full worktree contains
  earlier uncommitted migration work). Shared diagnostics are **opt-in OFF** via
  `AMARANTH_ENABLE_MESH_DIAGNOSTICS`, exported PUBLIC consistently to callers.
  Original inline Vertex copies are retained; normal builds preprocess away
  vertex hooks/argument evaluation and have no telemetry atomic storage. A
  compiled OFF-mode probe confirms no atomic/external telemetry references.
  This checkout uses ON only for counter proofs, not realtime measurements.
- `python3 scripts/cycle_v2_architecture_audit.py`, touched-file `wc -l`, production
  diff responsibility review and `git diff --check` pass. Audit reports existing
  size triggers; no N6 V2 file crosses them. `clang-tidy` is unavailable.
  Modified rendering loops remain indexing/lookup/write only; finite checks are
  scalar command validation, not new per-sample/per-pixel math. Editor diagnostics
  still report missing JUCE/project includes despite successful target builds;
  generated the local ignored compilation database and root symlink rather than
  altering correct source to silence a missing compile context. Language-server
  reload/compile-context adoption is not yet verified.

Validation on Ubuntu/X11, Qt 6.5.3, GCC 11, **`--parallel 6`**:

- Fresh configure with `-DAMARANTH_ENABLE_MESH_DIAGNOSTICS=ON` and builds of
  `CycleQt`, `CycleNativeDocument_tests`, `CycleNativeView_tests`,
  `AmaranthLib_tests`, `Cycle_tests` and `CycleV2_tests` complete. Bounded builds
  were resumed incrementally after timeouts; no compiler errors were reported.
  Logs: `build/n6-diagnostic-{configure,build}.log`, `build/n6-v2-build.log`,
  `build/n6-native-final-build.log` and `build/vertex-property-test-build.log`.
- **34 native domain cases / 66,519 assertions pass**
  (`build/n6-native-final.log`), including full two-movement semantic waveform
  change/commit/undo/redo, exact cancel/net-zero, one-ULP/clamp/nonfinite behavior,
  cross-layer retention/history, failed/successful replacement and snapshot
  lifetime. Direct history tests execute **3,101 transactions**, verify actual
  pruning/dirty identity, abandoned redo reset and reuse. Native diagnostic
  calibration observes real mesh deep copy, Vertex copies/owners and XML/JSON
  writes. Scaling 1→64 unrelated layers/guides with enlarged unrelated meshes
  leaves edit, copy, serialization, lookup and preparation counts unchanged.
  Required selected-mesh rendering remains explicit rather than claimed O(1).
- **59 shared cases / 52,802 assertions pass** for
  `[vertex-value-edit],[meshrasterizer],[voice],[guide],[waveform]`
  (`build/n6-shared-final.log`). Five scalar cases independently preserve finite
  legacy slider arithmetic, exact rollback, composition and validation.
- **45 legacy cases / 4,438 assertions pass** for callback/preset/guide-runtime/
  oscillator/modulation/graphic-envelope contracts (`build/n6-legacy-final.log`),
  plus **5 guide/parity cases / 92,603 assertions**
  (`build/n6-parity-regression.log`). Three new callback-level regressions alone
  pass **790 assertions**: real linked/aliased target expansion, contextual Phase
  above one, clamp/collision exact rollback, valid continuation and partial-prefix
  rollback on invalid second target. The fixture binds the real cyclic geometry
  and detaches only its unavailable GL display canvas. The separately open
  `JUCE Assertion failure in VisualDsp.cpp:73` remains in the broader run; no
  assertion-clean legacy runtime claim is made.
- **7 V2 scalar/gesture/curve-average cases / 381 assertions pass**
  (`build/n6-v2-scalar-final.log`). The broader collision selector additionally
  finds a hosted initial-selection failure (`selected.size()==0` before dragging
  or scalar edits); isolation with the display and build-directory working
  directory reproduces. Recorded in `ui-bugs.md`, not silently weakened/fixed
  as part of native amplitude editing.
- **15 Qt interaction cases pass** (17 QtTest passes including setup/cleanup)
  through `DISPLAY=:1 ctest --test-dir build/standalone-debug
  -R '^CycleNativeQuickInteractions$' --output-on-failure`
  (`build/n6-qt-final.log`). Actual routed two-move drag creates one command and
  visibly changes the waveform; commit does not fake another waveform revision.
  Escape restores the scalar and handle even if the held pointer then moves or
  releases; subsequent gestures still work. Numeric Return/focus-loss/Escape,
  .001 arrows, endpoints, selection stability, Undo/Redo, dirty replacement and
  protected close all pass. No Qt warnings/assertions in the final capture/test.
- Actual-size 1100×700 before/after captures:
  `build/n6-native-{before,after}.png`. Routed authored before/after and enabled/
  disabled 880×540 captures are under `build/standalone-debug/cycle-qt/n6-*.png`.
  Waveform remains dominant, inspector is 250px with balanced 16px insets, small
  hairline thumb has a 32px hit row. About 182px travel cannot place 1,000 values
  intentionally; .001 keyboard/direct input is the explicit adjustment budget.

**N6's domain proof is complete only for session-owned single-authored-vertex
amplitude; its UI does not satisfy the user's replacement requirement.** No save,
audio, original cross-section dragging, linked selection or other dimensions/
topology are claimed. The overall migration and N4 audio cadence remain in
progress. Next presentation work must establish original Cycle v1 screenshot/
layout/state baselines and implement faithful original sections, not expand this
sidebar or invent more substitute controls. Required engine/layer/effect and
interaction extractions remain prerequisites for their corresponding sections;
record blocked boundaries rather than approximating them. Plugin hosting stays
deferred. All work remains uncommitted on the integration branch.

## OscillatorLayerState slice (2026-10-25)

Status: **owner extraction implemented and semantically verified within the
boundaries below; whole-UI/lifecycle acceptance remains open**. This section
alone records the layer slice; other migration sections and parallel envelope/
property/effect work are not changed by it. No QML or replacement-UI acceptance
is part of this slice.

Design: MeshLibrary remains the durable layer/property/codec owner. Extract the
Waveform3D/Spectrum3D active counts and spectral eligibility into a non-Component
OscillatorLayerState, with stable MeshLibrary/audio-gate collaborators. Queries
take MeshLibrary only; active/mode commands take audio then MeshLibrary and never
call listeners, renderers or audio while holding the library gate. Structural
notifications must leave arrayLock before consumer callbacks, preserving event
order, original removal indices, current clamping and sole-layer replacement.
No cached eligibility/group pointers, copied meshes or new document section.
Voice stop/steal/selection, render-stage policy and preparation stay with their
existing owners. Live topology and whole-document/GL replacement still require
existing producer quiescence; this is not arbitrary topology concurrency safety.

Deletion targets: both panel layer locks/accessors and their count/eligibility
bodies; waveform/spectrum voice references; panel-owned spectral mode/scaling
vocabulary in DSP. Retain envelope ownership and the remaining VisualDsp width,
scale and repaint boundaries for their own slices. Pointer-returning panel lock
helpers must not become a native owner API. Composition keeps the owner alive
through repository consumer destruction, following the existing external-owner
pattern. Query work is short-circuit T+M+P at worst; raw counts scan one group;
indexed active/mode commands are constant work. No movement-time preparation or
aggregate history is introduced.

Independent original evidence (captured before extraction):

- `build/oscillator-layer-original-v5.json`, SHA-256
  `f5158bd22d64ebba1740ff986580708e96d7691056f2018516cf54fac654559e`.
  Includes 864 original decision combinations and 16 real audio/column phases,
  held-note voice transitions and fresh notes. Two separate original reruns
  compare exactly. Original proof source is frozen separately at
  `build/oscillator-layer-original-proof.cpp`; source hashes and parent diff are
  `build/oscillator-layer-original-sources.sha256` and
  `build/oscillator-layer-parent-before.diff`. Earlier diagnostic artifacts are
  retained, never overwritten. Builds use the tests preset and --parallel 6.
- Original-only findings, **open / not fixed by this slice**: at PostSpectrum
  with no valid time layer, post-envelope time columns contain uninitialized or
  stale data; the proof instead compares the defined PreProcessing product.
  Fresh additive/no-time audio (with and without phase) changes across original
  processes and can emit `SynthFilterVoice.cpp:215/216` assertions. Examples:
  `build/oscillator-layer-original-v3{,-repeat}.log` and v4 equivalents; retained
  v2/v3/v4 JSON artifacts show the unstable samples. Those two fresh sample cases
  are excluded from byte-parity evidence, not declared passing or repaired.
  Their eligibility is covered by the full decision matrix. The final v5
  original runs are assertion-clean. Broader audio completeness remains open.

Implementation and refactor result:

- `cycle/src/Audio/OscillatorLayerState.{h,cpp}` is the shared owner (41 header /
  87 cpp lines). Exact public operations: `availability(ScanWork*)`,
  `hasTimeLayer()`, `activeCount(group, visits*)`, `layerCount(group)`,
  `setActive(group,index,bool)`, `setMode(group,index,int)`. `Mode` preserves
  Additive=0/Subtractive=1. Optional visit counts measure actual scans; no fake
  preparation/copy counters are added to production. No new Savable, cache,
  listener, domain copy or UI callback. Private property access stays inside the
  command's audio→library scope; public results are values only.
- MeshLibrary owns the shared basic `Layer::hasActiveCrossSection` predicate,
  short-circuit `hasAnyValidLayers` and `countActiveLayers`, under its own gate.
  Add/remove/move notifications run after that gate is released, in the original
  order with original arguments and post-mutation selection. Sole replacement
  still emits no removal event. The single serialized control producer contract
  remains; callers must not wrap notifying calls in an outer library lock.
- Both panel locks/accessors, spectral eligibility/count bodies, both raw count
  loops, Spectrum's lock-returned property helper and its unused pan/range
  conveniences are deleted. Existing slider/scratch/selection behavior is not
  moved into the owner. Four voice implementations no longer include/look up
  Waveform3D/Spectrum3D. VisualDsp uses the owner directly for counts; mode IDs
  and the existing SpectralLayerCore scales no longer come from a panel.
  Existing numeric expression ordering is retained. Initializer registers the
  external owner before voice construction and destroys it after consumers;
  the parent's IR audio-lock binding and all other existing work are preserved.
- `CycleOscillatorLayerState` is a PIC static target shared by callers and the
  isolated test target. Its source is removed from recursive app compilation.
  `CycleOscillatorLayerState_tests` links no Cycle presentation/harness symbols
  (nm evidence `build/oscillator-layer-headless-final-symbols.txt`) and its full
  create/query/mutate/remove/destruct lifecycle never creates a JUCE message
  manager. JUCE/library infrastructure remains linked; no hidden old panel is
  constructed to satisfy this boundary.
- Size/responsibility review: Waveform3D 553→545 cpp / 121→119 header,
  Spectrum3D 642→602 / 141→136, CycleBasedVoice 1039→1032 / 179→177,
  SynthesizerVoice 608→594, SynthUnisonVoice 194→183, SynthFilterVoice 540→539.
  VisualDsp 1928→1932 / 198→201 only gains delegation and a test access friend;
  its remaining column/FFT/envelope/effect/presentation responsibilities remain
  covered by the existing refactor note, not relocated here. MeshLibrary
  773→797 / 237→242 remains cohesive durable layer ownership, codecs, basic
  queries and mutation notifications; Cycle-specific eligibility is not added
  to lib. Initializer 540→544 / 52→54 adds composition/lifetime only.
  Existing-file production delta is 152 added / 185 removed lines, plus the
  small new owner. No new kind switchboard or copied DSP/render algorithm.

Verification (Ubuntu/X11, GCC 11, canonical presets, --parallel 6):

- `tests` builds `CycleOscillatorLayerState_tests` and `Cycle_tests`;
  `standalone-debug` builds actual `Cycle`. Final logs:
  `build/oscillator-layer-tests-final-build.log` and
  `build/oscillator-layer-standalone-final-build.log`. Bounded initial builds
  required incremental resumes. Attempting actual Cycle in the tests preset
  failed because BUILD_TESTING suppresses main; a timed-out compiler also left
  an empty MorphUpdate object there. Standalone configuration builds successfully;
  no production workaround or unrelated source fix was made.
- Isolated owner: **9 cases / 5,332 assertions**, including all 864 combinations,
  true 0/1/2-cube boundaries, raw counts versus spectral eligibility, unknown mode
  carry, empty groups, preview/current/durable replacement, XML/JSON A→B→A,
  missing defaults/rejected roots, last/sole-layer semantics and stable identity.
  `build/oscillator-layer-headless-final2.log`.
- Legacy integrated layer/proof: **10 cases / 5,960 assertions** in the final
  rerun (`build/oscillator-layer-integrated-final2.log`). Matrix and all 16
  defined original audio/column phases are exact. Captured final JSON
  `build/oscillator-layer-owned-final.json` has the same SHA-256 as the frozen
  original above. Assertions require real audible time/filter/phase products,
  changed samples/columns, phase-only stopping and return to unison, not only
  matching booleans. Two direct engine off/on sequences publish empty/restored
  columns and refresh original control highlighting, with unchanged layer/mesh
  storage and zero additional guide bakes/fills at 0 versus 64 extra guides.
- Contention tests hold audio while querying, and model while commanding;
  commands demonstrably hold audio before waiting for model. Callback tests
  acquire model from another thread (not recursive same-thread tryEnter), and
  hold audio inside a real layerAdded callback while a query completes. Added,
  effective, changed and removed event order/index/selection are asserted.
- Deterministic work proof checks first/last/no-match scans at 1/32 layers,
  fixed two-layer scans with 0/128 unrelated resources and extra vertices,
  zero observed mesh copies/JSON reads/writes and ordinary C++ allocations in
  queries/indexed edits. Preparation stays outside the owner. No claim about
  direct malloc/IPP allocation, lock-free note-on, arbitrary topology mutation,
  or full-engine realtime safety is made.
- CTest: **19/19** selected integrated/isolated tests pass
  (`build/oscillator-layer-ctest.log`). Related modulation/guide/Waveshaper/IR/
  preset run: **74 passed, 11 skipped / 5,779 assertions**, no failures
  (`build/oscillator-layer-related-regression.log`). A separate initial exact
  proof run emitted the already-observed original SynthFilterVoice assertions;
  final integrated/isolated/related runs are assertion-clean. Passing sample
  comparisons do not close those original undefined-output cases.
- Refactor/style review and `git diff --check` pass. No scalar std math was
  introduced in visualization/DSP loops. clang-tidy is unavailable. The
  architecture audit ran and reports 22 existing V2 size triggers; no V2 file
  is edited by this slice. Layer-only production diff is preserved at
  `build/oscillator-layer-review/production-final.diff`.

Additional live-runtime evidence and open limitations:

- X11 GL-inclusive capture/state/report at `build/oscillator-layer-reference.*`
  preserves the original composition, but startup logs the previously recorded
  `VisualDsp.cpp:74` NaN assertion. Capture correctly refuses clean-baseline
  certification. The image also contains a desktop update notification; it is
  not a new pixel-parity certificate.
- Existing `cycle-agent-layer-buttons.json` completes all six commands and
  reports the retained single layer after add/remove
  (`build/oscillator-layer-buttons.agent.json`), then exits 139 during teardown.
  GDB reproduces SIGSEGV on OpenGL Renderer in `VertCube::getPortionAlong` →
  guide offsets → `Panel::createLinePath` → `Panel3D::drawInterceptLines` while
  shutdown is underway (`build/oscillator-layer-buttons-gdb2.log`). Attribution
  to this extraction is not established; no owner appears in that stack.
  The first debugger run stopped at the known startup assertion; the second
  ignored debugger SIGTRAP stops only to reach the later crash. This is an open
  GL/model teardown boundary, not successful clean UI/lifecycle proof. No
  unrelated teardown fix is included and no topology safety is overstated.

Final handoff rerun: `build/oscillator-layer-handoff-{build,headless,integrated,
ctest}.log` confirms the same 9 / 5,332 isolated, 10 / 5,960 integrated and 19/19
CTest results, with no assertion lines in those reruns. Frozen and final JSON
SHA-256 values remain identical; `git diff --check` is clean.

No commits, envelope/property/effect/QML/.codex edits, baseline overwrites or
changes to other migration-TDD sections are part of this slice. Full native
instrument, whole-engine preparation and lifecycle acceptance remain unfinished.

## Envelope document authority slice (2026-10-25)

Status: **implemented and verified for ordered persistence ownership**; the
frontend and whole-engine migration remain in progress. Scope is shared
envelope/layer codecs and one non-Component mesh/envelope document participant.
Preserve the two ordered
applications: base `meshLibrary`, then named `envelopeProps` replacement at its
original registration slot. Modulation loads between those applications and
must keep seeing the base cardinalities. One-pass materialization remains an
open optimization requiring semantic review, not a completion target here.

Authoritative behavior: MeshLibrary owns durable meshes/properties and existing
notification/eligibility boundaries; Mesh/EnvelopeMesh and Properties/EnvProps
own their numerical/field codecs. Extract the panel's four-group wire schema,
minimum-one/index/current-group rules and the migrator's structural legacy join.
Translate only section registration/export identity, group IDs, and completion
events. Retain the Settings current-group slot, not a mirrored scalar or second
mesh repository. GuideCurveRuntime remains the sole guide preparation owner;
its completion precedes the envelope consumer's first publication. Whole-engine
post-load, envelope rendering/interaction, Qt composition, effects, property
editing and audio/GL teardown remain outside this slice.

The owner exposes two literal section endpoints at the original slots,
with `MeshLibrary` / `Envelope2D` export names unchanged. The old panel loses
Savable/document observation/restoration and keeps only a lifetime-bound domain
completion subscription plus its existing graphic consumer. Direct XML must
release displaced layer ownership; the old leak is a lifetime fix, not behavior
to freeze. No copied rasterization, fake native controls or UI back-pointer.

Before production changes, the real original callers captured **22 phases**,
including four shipped presets, conflicting/sparse/invalid/missing sections,
direct versus migrated XML, and both cardinality/modulation counterexamples.
Independent repeated artifacts `build/envelope-document-before{,-repeat}.json`
are byte-identical, SHA-256
`1f138d79a586f6ce367732a8e3832e05f935801056391ba22786263ebf34cfb3`.
Source hashes, original proof source and pre-existing production diff are frozen
at `build/envelope-document-sources-before.sha256`,
`build/envelope-document-original-proof.cpp` and
`build/envelope-document-production-before.diff`. Cello measures **29** mesh
read attempts (23 base + 6 replacements), not a claimed one-pass 23. The actual
first-publication guide regression also ran before extraction. Verification
must retain those counts/outputs, add no-GUI owner/lifetime/sequence proofs,
then review production responsibilities, style and scoped parity again.

Implementation / responsibility review:

- `CycleMeshDocument` (126 cpp / 87 header) owns section binding, envelope
  persistence and handled-section/completion lifecycle. Its base endpoint delegates
  the existing MeshLibrary codec at the original MeshLibrary slot; its envelope
  endpoint is externally registered at the former Envelope2D insertion position.
  Document stores explicit slot/source/key/export identity. Rebinding preserves
  position, including an already-registered self endpoint; detach restores the
  generic library endpoint and removes the owner endpoint. No global new loader,
  stricter validation, atomic rollback or section-return-value policy is added.
- `EnvelopeDocumentCodec` (233 cpp / 22 header) owns the single four-group schema,
  direct XML/JSON replacement/default/index/selection policy and structural legacy
  join. `MeshLayerCodec` (72 cpp / 13 header) owns shared layer encoding/decoding
  and the unchanged double-precision XML property translation. The migration's
  mesh decoder is supplied as a function pointer: no duplicate mesh parser,
  interpolation, loop/sustain evaluator or numerical fallback is introduced.
  Historical legacy layer-object sharing and `sync`/`log` precedence are retained.
- MeshLibrary remains the one durable mesh/property repository and constructor/
  destruction/notification owner. This slice changes only its codec delegation;
  the completed layer lane's out-of-lock notifications, eligibility helpers and
  owner wiring remain intact, as do IR and other effect bindings. Ten original
  production files were reconstructed from HEAD plus the frozen pre-existing
  diff and verified against the original source hashes. The envelope-only delta
  is `build/envelope-document-slice-production.diff`; unchanged layer mutation/
  query bodies, the entire MeshLibrary header and layer/IR owner bindings are
  checked in `build/envelope-document-preservation-audit.log`. Envelope
  replacement emits no new layer mutation notifications or edit-watcher changes.
- The existing Settings current-group slot is referenced directly. GuideRuntime
  remains the preparation owner, observed before this owner's completion. The
  old panel consumes a lifetime-bound domain event and retains only its existing
  rebind/render/enablement/switch sequence. No owner includes or calls a UI class.
  Static assertions prohibit Savable/document-listener inheritance on Envelope2D
  and Component inheritance on the owner. Subscription handles tolerate either
  owner/subscriber destruction order; completion callbacks demonstrably run after
  releasing MeshLibrary's structural lock.
- Direct XML now destroys displaced meshes and properties, tested using tracked
  real authored EnvelopeMesh/EnvProps objects. This is the authorized lifetime
  fix, not a frozen leak requirement. Document/model producers still must be
  quiescent during restoration; detach precedes collaborator destruction. This
  does not solve live-preview/model/GL teardown races or realtime safety.
- Measured original-to-after sizes: Envelope2D **811→605 cpp / 120→108 header**,
  MeshLibrary **797→766 / 242 unchanged**, PresetMigrator **1084→904 cpp**,
  Document **259→298 / 114→126**, Initializer **544→552 / 54→56**. High-level
  owners read as routing/lifecycle; the largest new production source is 233
  lines. PresetMigrator still exceeds the review trigger: it retains general
  XML mesh, effect, settings/morph and root-schema translation, with stable
  DocumentDetails / modulation-model / shared-codec collaborators. No behavior
  is added there. Remaining general XML mesh/effect translators can be extracted
  at their own boundaries; do not add envelope policy back or make a switchboard.

Operation-count proof (two applications deliberately retained):

- Original and extracted Cello loads both execute **29 Mesh::readJSON attempts**
  (23 base + 6 replacements); no one-pass 23 claim. The frozen artifact includes
  per-phase read counts and mapping diagnostics. A middle document endpoint
  observes base scratch cardinality/current index before replacement; completion
  observes the replacement. Growth rejects and shrink accepts the second scratch
  mapping at the original temporal point, exactly as the original artifact.
- Both wire sections remain on save. Source-derived original Cello encoding count
  is 29; the extracted writer measures **29 mesh JSON writes**, with no mesh copy.
- With mesh diagnostics enabled, two direct single-volume replacements each
  perform **one** mesh read and zero deep mesh copies / mesh JSON/XML writes at
  **0 versus 64** unrelated time layers. Actual authored amplitude changes are
  observed; unrelated mesh identity/storage remains unchanged. This is codec work,
  not a claim that interactive envelope dragging or rendering has been extracted.
- The existing actual first-publication test retains **10 guide bakes/fills per
  Cello replacement**, stable provider identity, guided-versus-unguided controls,
  and A→B→absent carry without a repair render. No extra guide preparation is
  introduced by this owner.

Verification (Ubuntu/Linux, canonical builds, explicit --parallel 6):

- Configured `tests` with `AMARANTH_ENABLE_MESH_DIAGNOSTICS=ON`; built
  `CycleMeshDocument_tests`, `CycleOscillatorLayerState_tests`, `Cycle_tests` and
  `AmaranthLib_tests`. Configured `standalone-debug` and built actual `Cycle`.
  Logs: `build/envelope-document-{final-build,final-refactor-build,
  standalone-build}.log`. Initial implementation compile mistakes were corrected;
  final builds succeed. Final post-style rebuilds and focused reruns are recorded
  in `build/envelope-document-verified-{build,standalone-build,focused,headless}.log`.
  No plugin/macOS/Qt frontend acceptance is claimed.
- Final focused owner + frozen-original + first-publication run: **10 cases /
  577 assertions**, `build/envelope-document-verified-focused.log`, assertion-clean.
  Frozen/final artifacts remain byte-identical with the SHA above.
- Isolated owner: **8 cases / 299 assertions**,
  `build/envelope-document-final-headless.log`. Complete construction/load/direct
  read/save/lifetime paths create no MessageManager. `nm` contains no Envelope2D,
  Initializer, VisualDsp or CycleTestHarness symbols
  (`build/envelope-document-final-headless-symbols.txt`). Shared library linkage
  still includes broad JUCE infrastructure; this is not full build isolation.
- Shared preset/guide/modulation: **53 cases / 48,255 assertions**,
  `build/envelope-document-final-shared.log`. Isolated layer owner retains
  **9 / 5,332**, `build/envelope-document-final-layer.log`. Original layer audio/
  column proof also reruns against `oscillator-layer-original-v5.json` in
  `build/envelope-document-layer-preservation.log`.
- Related envelope/guide/modulation/preset/layer/effect runs with all four frozen
  effect references supplied: **132 cases / 1,199,535 assertions**, no skips or
  Catch failures (`build/envelope-document-final-regression.log`). This broader
  run emits the already-recorded **VisualDsp.cpp:74 NaN assertion**. It remains
  open/outside this slice; passing assertions are not an assertion-clean runtime
  certificate. No new effect/property/voice/VisualDsp fix is included.
- Focused CTest: **10/10** (`build/envelope-document-final-ctest.log`). Refactor
  and style passes inspect every changed production file and deletion target;
  `git diff --check` and hot-loop self-check pass, with no added scalar std math
  in hot loops. clang-tidy is unavailable. Architecture audit ran and reports
  22 existing V2 size triggers; no V2 source is edited by this slice.

Remaining boundaries: one-pass coalescing is explicitly **open and requires
semantic review**, because accepting/pruning modulation and load-time deliveries
against final cardinalities changes historical behavior. Whole-engine post-load,
canonical native-session integration, original envelope interaction/history and
render products, Qt panel composition, audio/GL teardown and plugin hosting remain
unfinished. No cycle-qt, layer-panel, voice, VisualDsp, effect/property or .codex
files are changed by this slice. No commits or playbook updates are made.

## Real-source construction and processBlock parity (2026-10-25)

Status: **in progress**. This slice removes the unused Envelope2D construction
lookup and replaces the real oscillator's Initializer instance-ID lookup with an
immutable source construction fact. SynthAudioSource, Synthesizer, real voices,
rasterizers, modulation, guides, envelopes and all effect algorithms remain the
existing implementations. The Initializer supplies its existing instanceId;
headless callers supply the same fact explicitly. Preserve exactly the seed
expression, evaluation point and random-call order. No normalized oscillator,
effect aggregate document, Qt, envelope-policy or layer-policy work belongs here.

Build boundary: one explicit production runtime source target, shared by the
legacy executable/tests and an isolated headless test executable. Remove those
sources from recursive app compilation; do not duplicate implementations or
link Cycle UI, ParameterGroup, Initializer or CycleTestHarness into the isolated
client. Keep generated JUCE sources/flags intact. Runtime configuration, mesh,
document, guide provider, modulation, effect and layer collaborators are real;
test input profiles are explicit fixtures, not a new engine loader/facade.

Construction keeps its existing voice/buffer preparation cost. Note-on/block
rendering, controller fan-out, locks and preparation cadence are unchanged. No
new per-sample math, copies, serialization, guide bakes/fills or movement work.
The provider and referenced owners outlive consumers; producers quiesce before
whole-composition teardown. Retained AudioHub listener/source bindings and
Reverb timers are separate lifecycle boundaries, not permission to claim hot
source replacement or a MessageManager-free engine.

Pre-cut evidence is retained under `build/real-runtime-cut/`: original production
source trees, 685 source/config hashes, pre-existing diff, original proof/trace
sources and the original Cycle_tests executable. Genuine full processBlock traces
include original Epiano2 controls/envelopes/guides/effects, filter and explicit
three-voice unison configurations, held/fresh notes, two duration/gain updates,
no-controller duration publication, note-offs/tails and 44.1/48 kHz output. Four
fresh-process original cases repeat exactly; merged `original.json` and
`original-repeat.json` have SHA-256
`559c71b188c19f9478466422cc0809beb6cacaff89c9025bbf9ea0d528dcc91f`.

Original-only limitation, **open**: multi-composition runs can produce silent,
near-silent, very large or nonfinite output despite identical serialized inputs
and fixed voice RNG seeds. Cello/AcidStab diagnostic v1 and SimpleBass/Epiano2
v2/v3 logs/artifacts are retained; v3 emits SynthFilterVoice.cpp:214/215 assertions.
The debugger observes nonzero internal and resampled buffers in the unchanged
48 kHz path. In v2, only the first captured reconstructed-frame stage differs for
SimpleBass/48 kHz while preceding captured primary operands match. This does not
establish the root cause. No allocator poisoning/zeroing, blanket smoothing
settle, geometry replacement or DSP repair is used to manufacture determinism.
The exact oracle gate is explicitly fresh-process; repeated live-instance audio
parity and general original startup correctness remain unproven.

### Recovery closure: defined-input proof and blocked library boundary

Status update: **construction/API cut and defined-input audio proof complete;
strict no-Panel static linkage blocked**. The provisional cold-start gate above
is not a startup-correctness certificate. No Qt, normalized oscillator state,
aggregate effect document, envelope-document policy or layer-policy extraction
is included in this slice.

Authoritative source paths and deletion results:

- `Initializer::instantiate()` now supplies its existing `instanceId` to
  `SynthAudioSource(SingletonRepo*, int voiceSeedSalt)`. The source stores a
  private `const int` and exposes `getVoiceSeedSalt() const`; no default or new
  seed-generation policy exists. `SynthAudioSource::init()` constructs the real
  `SynthesizerVoice` instances, which construct real Unison/Filter voices.
  `CycleBasedVoice` still constructs its time-seeded Random at the same point
  and calls `random.combineSeed(parent->voiceIndex * 100 *
  audioSource->getVoiceSeedSalt())` at the original point/order. The construction
  fact is the old Initializer instance ID, not a replacement RNG seed. The
  existing fixed-seed test hook remains a separate explicit proof input.
- Deleted the unused `CycleBasedVoice` Envelope2D lookup/member/declaration and
  both voice Envelope2D includes; removed the source's unused DelayUI/ReverbUI
  and AudioSourceRepo includes. No panel forwarding, substitute voices, DSP
  algorithms or domain-policy branches were introduced.
- Actual preparation remains source `setEnvelopeMeshes` / `enablementChanged` /
  `controlFreqChanged` / pending global/modulation actions / `prepNewVoice`,
  original effect mesh preparation, AudioHub rate/block preparation and source
  `prepareToPlay`. Voices consume MeshLibrary, Settings/AppConstants,
  OscillatorLayerState, the real guide provider, ModulationService, LogRegions,
  the audio owner and Unison. `processBlock` consumes those existing owners,
  internal-rate conversion, real voices, original effect processing and output
  gain/resampling. It does not call OscControlPanel, MorphPanel, PlaybackPanel,
  ParameterGroup, Envelope2D or Initializer. The commented-out AudioSourceRepo
  reference inside `initResampler` is not an executable dependency. Plugin-only
  tempo access still uses PluginProcessor; this proof is Standalone/Linux.
- The source text of the complete `processBlock` definition is byte-identical
  to the frozen source, SHA-256
  `79efe024e430c65483710f50da7f25c5b86c6280fcd34213f98dc2cbb2fbf15b`.
  Final source sizes against the saved baseline: source cpp 621→619/header
  233→235, CycleBasedVoice cpp 1032→1027/header 177→175, SynthesizerVoice cpp
  594→593, Initializer 552→552. The large cycle voice remains the authoritative
  oscillator preparation/rendering implementation with stable source, layer,
  mesh/guide, Unison and rasterizer collaborators; no new algorithm/policy is
  added to it. The focused production diff is retained as
  `build/real-runtime-cut/slice-production.diff`, not confused with other lanes'
  already-uncommitted changes against HEAD.

Build/API boundary: `cycle/CMakeLists.txt` defines the PIC static
`CycleSynthRuntime` from 20 explicit existing source/voice/rasterizer/modulation/
guide/effect implementations and removes them from recursive app compilation.
Both `Cycle` and `Cycle_tests` link that one target; the compilation database has
one entry per real source/voice implementation. Its public dependencies remain
`AmaranthLib` and `CycleOscillatorLayerState`. `CycleSynthRuntime_tests` links it,
`CycleMeshDocument` and Catch main, with only the new focused test/trace/composition
support. The test composition binds real named collaborators and original codecs,
not an aggregate production loader or compatibility bridge. All six effect owners,
IR and Waveshaper preparation, guides, modulation and the layer/envelope owners
are real. Original Epiano2 enablement is retained: Reverb is audible; IR and the
other post-effects are constructed/prepared but bypassed. Unison is explicitly
three-voice in its profile. This is not an all-effects-active source proof.

Defined-input original evidence:

- The frozen executable is unchanged, SHA-256
  `4e8bad07a2b55186b7ce459e976bf03e79c88ee85782211e9b0156e7c2892a82`.
  `Support/CaptureRealSourceOriginal.py` verifies its identity, the frozen trace
  identity and 682 copied source/config files against the pre-cut 685-entry
  manifest. Supplementary captures are taken after edits **from that frozen
  original executable**, not represented as chronologically pre-edit captures.
- Confirmed original defect: `setPendingModRoute()` triggers a
  `PendingActionValue<float>` whose value the source constructor does not
  initialize. `doAudioThreadUpdates()` reads it through ModwRouteAction. Original
  first-frame Blue was `2.35098856e-38`; a headless layout exposed `852317760`.
  This production initialization defect stays **open**, not repaired/zeroed here.
  The defined profile invokes real `Synthesizer::handleController(1, 1, 32)`
  after preparation and before rendering, setting the pending value to `32/127`.
  The capture helper verifies that value and normal original process completion.
  Earlier failed debugger virtual-member calls are retained and not accepted
  as runtime evidence; the helper invokes the exact existing function symbol.
- Also fixed a **test capture**, not DSP, defect: encoding an external stream
  MemoryBlock before finalization captured 1,572,896 allocated bytes for
  1,048,576 written audio bytes. The combined-run first mismatch was exactly
  byte 1,048,576. Both sides now call existing `MemoryOutputStream::flush()`
  before encoding; the frozen executable does so only at the capture boundary,
  after every production block. Tests require the exact written byte count and
  compare every audio byte, not allocation padding, tolerances or rounded output.
  All unfinalized raw artifacts remain unchanged for inspection.
- Final reference/repeat and raw logs live in
  `build/real-runtime-cut/explicit-cc-finalized/`; the merged files share SHA-256
  `343bddbb5614bf1d2c8b58f7eaa4a41ecc04f234050445be4ea21354f29cef2a`.
  `provenance.json` records exact debugger commands, identities, boundaries and
  the sole merged input annotation (`initialModWheel=32`). Each of the four
  original filter/Unison × 44.1/48 kHz cases repeats in a fresh process. All
  512 × 256 stereo sample blocks, first filter spectral stages, held/fresh note
  checkpoints, two duration/gain commands, no-controller duration publication
  and note-off/tail intervals match the headless and rebuilt legacy source.
  The same headless cases also pass sequentially in one process; this does not
  certify arbitrary live engine replacement or unspecified cold-start inputs.
- The original final checkpoint retains note 60. Tests compare that observation,
  do not invent a natural-release guarantee, and separately assert `allNotesOff`
  deactivates every voice followed by finite nonzero effect tails. Its underlying
  note/release behavior is not changed or diagnosed by this construction cut.

Costs/lifecycle: passing/copying the salt is O(1); source/voice construction and
preparation retain their existing costs. Gain publication and no-controller
length publication remain O(1); SpeedParam retains the original O(voice count)
controller fan-out. The full render traces have zero mesh/owner copies, JSON/XML
writes, JSON reads and guide fills/bakes. Two live duration/gain updates with a
real held voice and 0 versus 64 unrelated guide resources retain those zero
counts. Providers, layer state and effect owners outlive source consumers;
modulation, Unison callbacks and effect locks detach/rebind before teardown.
AudioHub is quiescent and the complete test composition is destroyed together.
Real Reverb timers require JUCE event infrastructure; no MessageManager-free or
hot source-replacement claim is made.

Verification (canonical presets, explicit `--parallel 6`, diagnostics ON):

- `CycleSynthRuntime_tests`, rebuilt `Cycle_tests`, and Standalone Debug `Cycle`
  all build. Configure `tests` with `AMARANTH_ENABLE_MESH_DIAGNOSTICS=ON` for the
  mandatory operation-count test. Set `AMARANTH_REAL_SOURCE_ORACLE` to the absolute
  finalized reference path for exact parity; absent references explicitly skip
  the four oracle cases, not fabricate expected output.
- Focused CTest **6/6**; same-process runtime **6 cases / 8,829 assertions**;
  rebuilt legacy source **1 case / 8,438 assertions** comparing all four profiles.
  These runs are runtime-assertion-clean. Logs are
  `headless-style-{ctest,combined}.log`, `legacy-style-combined.log`,
  `runtime-style-build.log`, `standalone-style-build.log` under the checkpoint.
- Related existing envelope/guide/modulation/preset/layer/effect regressions with
  all four original effect references: **133 cases / 1,200,053 assertions**, no
  skips/Catch failures. `related-runtime-regression.log` emits the previously
  observed SynthFilterVoice.cpp:214/215 and VisualDsp.cpp:74 assertions. These
  remain open/outside this slice; Catch success is not an assertion-clean claim.
- Refactor/style pass separates test preparation, document attachment, audio
  payload comparison and stopped-voice tail checks. `git diff --check` and hot-loop
  inspection pass; no scalar std math or domain algorithms were added to runtime
  loops. `clang-tidy-18` completes on all three runtime cpp files with existing
  member-initialization/narrowing/slicing/style warnings, not a clean-warning claim.
  No generated/vendor source, Qt, parent-owned effect document/registry,
  playbook or .codex files are edited; no commits are made.

**Blocked deletion target / next dependency extraction:** ordinary linkage
(no function/data section or dead-strip workaround retained) succeeds, but
`nm` still contains generic Panel code/RTTI from AmaranthLib. The ordinary link
map proves `HeadlessRealSource → SingletonRepo.cpp.o → Panel::updateVertexSizes`
(and its registration dynamic_cast RTTI), then Panel/ZoomPanel/Interactor and
other generic UI objects. Constructor/destructor/registry functions share that
object with `instantiate`, `add`, `addExternal` and `resizeVertices`; avoiding
those methods at runtime does not remove their static dependencies. The isolated
binary has no ParameterGroup, Initializer, CycleTestHarness, concrete Cycle panel,
EffectGuiRegistry or VisualDsp symbols, but it does **not** pass the strict no-Panel
gate. Evidence: `headless-ordinary.map`, `headless-final-symbols.txt` in the
checkpoint. Do not restore dead stripping or supply stubs to declare completion.
A separately owned nonvisual repository/composition extraction must remove those
UI-registration/resize dependencies from the runtime link boundary, preserving
legacy registration/lifecycle behavior unchanged and auditing subsequent library
retention. Moving four methods alone is not asserted to finish that extraction.
Whole-engine post-load/native-session integration, parent-owned effects/document
persistence, undefined initial pending modulation, general cold-preset robustness
and plugin/macOS acceptance remain outside this slice.

## Effects-document ownership slice (2026-10-25; bounded slice complete)

**Authority and deletion:** replace the persistence-only `EffectGuiRegistry`
with `CycleEffectsDocument`; delete the old class/files and route no aggregate
codec through presenters. Reuse all six mature owner codecs unchanged, in exact
IR → Unison → Waveshaper → Delay → Reverb → EQ order. JSON retains non-short-
circuit accumulation; XML retains immediate failure/early return. The direct
three retain their per-effect audio-lock scope and read product version from
`Document`, not an application-version substitute. Saves retain the owners'
detached snapshot contracts; no aggregate serializer/command gate is added.

**Binding/composition:** self-bind the new source through `Document::bindSection`
to key `effects` and external export name `EffectGuiRegistry`, and add it at the
old registry's exact Initializer registration position. Native composition may
construct/register this owner without any panel or old registry. The headless
real-source fixture must register the owner and delete its copied six-codec
restore list; source preparation, seeds, voice algorithms, envelope and layer
owners are unchanged. The document and engine collaborators outlive the endpoint;
Initializer detaches it before repository teardown.

**Presentation boundary:** publish only effect identity, read format and codec
acceptance after each attempted section read. Presenters own lifetime-safe
subscriptions and refresh directly from engine state, at their original boundary
and with their original XML/JSON success conditions. Notifications translate
lifetime/results only: no UI selection, rendering, preparation or codec policy
moves into the owner. Unison's selected voice remains presentation-only; IR
labels retain raw commanded Length. The existing DirectEffectUI refresh body
must be reused once, not copied into three consumers.

**Independent pre-cut gate:** `TestCycleEffectsDocumentProof.cpp` captures all
six states, physical control displays, selected Unison voice, XML/JSON return and
missing/version behavior, export alias/section and real full-source MIDI/audio.
Thirteen original-registry scenarios pass, including pre-1.5 Reverb handling,
XML early return, missing direct child and real WAV decoding. Before and repeat
artifacts are byte-identical, 25,408,534 bytes, SHA256
`4497a9e4e6a166b1f60d91df6eb6a63a376a1635b32e11b1d64915a84252ca48`:
`build/effects-document-before.json`, `build/effects-document-repeat.json`.
Capture/repeat: 27,014 / 27,029 assertions, one case each, zero JUCE assertion
lines. Existing independent effect artifacts were not regenerated.

**Implementation/deletion closure:** `cycle/src/App/CycleEffectsDocument.{h,cpp}`
now owns aggregate persistence and binds itself to the existing Document section.
The old `UI/Effects/EffectGuiRegistry.{h,cpp}` class/files are deleted. All typed
registry lookups/includes use the new owner; remaining old-name strings are the
intentional external export alias and its assertions. The six calls are literal
owner-codec delegation, not an effect-kind router or a second state writer.
`Initializer` registers the endpoint between QualityDialog and CycleGraphicsUtils,
at the old registry slot, and detaches it before repository teardown.

The public construction boundary is:

```cpp
CycleEffectsDocument(SingletonRepo*, Document&, juce::CriticalSection& audioLock,
                     IrModeller&, Unison&, Waveshaper&,
                     CycDelay&, ReverbEffect&, Equalizer&);
```

`subscribe(Listener&)` returns an owned `Subscription`; the callback is
`effectRestored(const Effect*, Format, bool accepted)`, with `Format::JSON` or
`Format::XML`. Weak-owner RAII handles cover consumer-first and endpoint-first
destruction. Restore, notification, subscription and teardown share the serialized
control lifecycle; this is not a claim of arbitrary concurrent UI-lifetime
safety. Document and engine collaborators outlive the endpoint, or `detach()` is
called before document teardown. The endpoint owns no DSP resources or controls.

**Policy owners/refactor check:** per-effect codecs still own defaults, missing
fields, normalized/raw state, version translation and restore preparation.
The aggregate owns only fixed section order, XML early return/JSON continuation,
the existing direct-effect audio-lock scope, binding and result notification.
DirectEffectUI and Unison consumers refresh on XML attempts or accepted JSON;
IR/Waveshaper refresh after every attempted read. Individual presenter codec
entrypoints and aggregate notifications reuse the same presenter handler, and
DirectEffectUI retains one shared refresh body. No selection or rendering policy
was copied into the document. Selected Unison voice remains a presentation fact;
IR labels read raw commanded Length.

`Support/HeadlessRealSource` registers the real endpoint and removes its copied
six-codec `restoreEffectInputs` sequence. Document load is the only aggregate
route; source preparation, seed policy, layer/envelope ownership and voice/DSP
algorithms are unchanged. CMake provides `CycleEffectsDocument` (publicly linked
to `CycleSynthRuntime`) and the isolated `CycleEffectsDocument_tests` target.
Generated-version include paths/configuration match the existing runtime target;
restore version still comes from the supplied Document.

**Final semantic evidence:** `build/effects-document-after.json` is byte-identical
to both frozen pre-cut artifacts by `cmp` and SHA256; all thirteen state, physical
presenter display, acceptance/order/version, XML/JSON/export and genuine
full-source MIDI/audio scenarios remain unchanged. The frozen artifacts were not
overwritten. The canonical build completed with:

```sh
cmake --build build/standalone-debug --target Cycle_tests CycleEffectsDocument_tests CycleSynthRuntime_tests --parallel 6
```

- `build/effects-document-after.log`: 4 cases / 27,045 assertions, including the
  original-presenter proof, post-load selected-voice/display/edit correspondence,
  raw 64-sample IR labels and presenter destruction followed by restore.
- `build/effects-document-headless-final.log`: 5 cases / 26,971 assertions with
  DISPLAY unset and `AMARANTH_EFFECTS_DOCUMENT_REFERENCE` pointing at the frozen
  artifact. Includes all thirteen original state/source traces, ordered section
  binding/export alias, failure/version behavior and both subscription destruction
  orders. The real restore-path contention test reaches the first three attempts
  while the source lock is held, cannot finish until release, then attempts all
  six: no accidental whole-restore lock was introduced.
- `build/effects-document-regressions.log`: 78 cases / 1,217,315 assertions with
  the frozen aggregate and all four direct-effect/Unison/Waveshaper/IR references
  enabled. No reference or sample/state equality contract was weakened.
- `build/effects-document-real-source-final.log`: the independent runtime smoke
  executable passes 2 cases / 123 assertions with DISPLAY unset; 4 additional
  oracle cases explicitly skip because `AMARANTH_REAL_SOURCE_ORACLE` was not set.
  Those four skips are not counted as parity passes. Aggregate full-source audio
  parity is exercised independently in the thirteen-scenario headless proof.

All four final logs above contain zero JUCE assertion lines.

**Size/style/negative-boundary review:** the new owner is 128 cpp / 74 header
lines; the deleted registry was 81 / 17. The increase is bounded binding and
subscription lifetime translation, not copied codec, preparation or DSP policy.
Reviewed collaborators remain orchestration/presentation: Initializer 554 cpp,
DirectEffectUI/GuilessEffect 295 / 108, UnisonUI 298 / 92, WaveshaperUI 366 / 108,
and IrModellerUI 756 / 144. The latter retains its existing control/mesh-editor
presentation responsibilities; this slice adds a narrow restore-consumer hook,
not resource ownership or preparation. No new processing/math loop, kind branch,
shadow state or UI backlink was added. Production diff/refactor and hot-loop
checks were completed; `git diff --check` is clean. clang-tidy is unavailable on
this host, so no clang-tidy success is claimed.

`nm -C` evidence is saved at `build/effects-document-headless-symbols.txt`.
The isolated executable has zero concrete six-effect presenter, GuilessEffect,
DirectEffectUI, EffectGuiRegistry, Initializer, ParameterGroup or CycleTestHarness
symbols. It still retains generic global Panel methods from the parent-owned
library boundary; it does **not** pass a strict no-Panel symbol gate. No stubs,
dead-stripping workaround or hidden presenter construction was introduced.

**Remaining parent integration:** native CMake/composition must link and construct
`CycleEffectsDocument`, register it at the intended document slot and respect the
collaborator/teardown contract above; native construction does not need the old
registry or any effect panel. Generic Panel/library extraction and the whole
native engine preparation/session lifecycle remain separate parent-owned work.
This bounded effects-document ownership slice is complete, not the whole native
instrument. No commit was made; the canonical build slot is released.
