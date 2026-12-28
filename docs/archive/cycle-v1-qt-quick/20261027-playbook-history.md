# Archived playbook history — not default session guidance

Preserved on 2026-10-27 from `docs/chats/1792344852.md`. The historical body below
is unchanged; it contains stale implementation checkpoints and superseded next-step
instructions. Preserve it for provenance, not as an active backlog.

**Do not load this file by default after compaction.** Read the concise
[current user direction](../../chats/1792344852.md) and
[active plan](../../TDD/cycle-v1-qt-quick-migration.md). The priority is **rendering
and operating Cycle v1's actual frontend in Qt Quick**, not accumulating backend
proof or status documentation.

---

# Host-aware builds and low-DPI typography

Date: 2026-10-18

## Context

Ubuntu UI investigation exposed a fixed build-parallelism rule and persistent
softness in JUCE text on non-Retina displays.

## Decisions

- Build parallelism should follow the current host's available logical CPUs,
  not a number copied from the MacBook. Query the host; allow a lower
  memory-safe limit. This Ubuntu host currently reports six available CPUs.
- The user's typography target is the clarity of ordinary text editors at
  native non-Retina resolution. Fuzzy text is a product-quality issue, not an
  acceptable consequence of using JUCE.

## Generalized Rules

- Evaluate text at actual display size, not only on Retina or enlarged crops.
- Distinguish font selection from hinting, antialiasing and cache resampling.
  Do not claim renderer parity from a font-family swap or hide softness by
  indiscriminately increasing weight or size.

## Qt Quick direction

- The native Pango LCD comparison was strongly preferred over JUCE text. The
  Qt Quick workbench experiment also received positive feedback for appearance
  and smoothness; this does not establish identical Pango/Qt text rendering.
- The user wants to explore replacing Cycle v1's UI with Qt Quick on a dedicated
  integration branch, not redesigning it as Cycle v2 and not wrapping, embedding,
  or retaining hidden JUCE Components behind Qt. Preserve/extract authoritative
  domain behavior rather than copying it into a new UI or building a compatibility
  layer. A Qt-facing API forwarding to old panels would violate that direction.
- Clarification: a minimal new JUCE `AudioProcessorEditor` shell is explicitly
  acceptable for native plugin hosting, sizing/focus and lifecycle. This does
  not allow retaining the old component tree or its state/policies. Qt should
  own presentation, input and GPU rendering within that native boundary.
- Use the main branch or existing Cycle binaries as visual/behavioral baselines;
  a parallel legacy UI inside the migrated runtime is not needed.
- `experiments/` is the monorepo home for isolated framework demos, without
  mandatory dependencies in production builds.

## Pixel-for-pixel frontend parity (2026-10-23, supersedes diagnostic UI direction)

- The user wants a faithful Cycle v1 reimplementation, not redesigned or
  simplified intermediate editing controls. **Clarified 2026-10-24: “pixel for
  pixel” means roughly 95–98% recovery of the original UI, not byte-identical
  rendering; native font antialiasing is explicitly excepted.** Qt replaces the
  UI technology without changing the product's composition or workflow.
- The N1 viewer layout and N6 authored-vertex sidebar were agent-designed test
  surfaces, not approved replacement UI. Their passing tests establish only
  domain/integration behavior, not visual migration progress or product acceptance.
- The user then explicitly said to keep going until implemented. Treat this as
  continuous faithful implementation, not permission to stop after another
  backend extraction or diagnostic UI milestone. Genuine architecture/external
  blockers must be recorded; passing a bounded slice alone is not completion.
- Reproduce the original panel arrangement, dimensions, spacing, assets, colors,
  control placement and interaction semantics. Establish same-platform, same-size,
  same-scale/preset/state Cycle v1 captures and source geometry before implementing
  each Qt region; use screenshot overlays/diffs and complete interaction sequences
  as parity gates. Do not substitute newly invented controls when extraction is
  incomplete or spend more effort polishing the diagnostic layout.
- Preserve useful shared domain extractions and tests. Replace the diagnostic
  presentation with faithful original sections as their real behavior becomes
  available; do not weaken parity tests to bless the temporary UI. Keep the
  no-hidden-JUCE-tree/no-behavior-copying boundary. Any proposed visual/interaction
  deviation needs explicit user approval; rendering differences must be measured,
  not treated as permission to redesign.

## Current implementation checkpoint (2026-10-24)

- The user caught a CPU-only reference screenshot missing OpenGL. It has been
  replaced by an actual displayed X11 capture with the surfaces/editors verified.
  A bounded capture script verifies PID/foreground/bounds/overlays and records
  state/metadata. Never accept a Component-only snapshot as a whole-UI baseline.
- Recovered exact original PNGs; extracted original complete layout, split
  geometry, viewport/grid/zoom and linked selection resolution into shared
  Component-free owners. Original callers delegate; no duplicate native algorithms.
  User accidentally reverted ZoomPanel's validation delegate; only that hunk was
  restored and the focused suites pass. All original UI composition/gesture work
  remains incomplete; these extractions are not the completed port.
- Delay/Reverb/EQ, Unison and Waveshaper now have engine-owned state/resources,
  no corresponding audio-to-UI back-links, and independent frozen numeric/state
  parity. Serialization uses detached snapshots; Unison capture progress and
  view-target correspondence, Waveshaper subscription/writer lifetime and locking
  received explicit review/sequence tests. Current combined 52 cases / 1,258,758
  assertions pass without runtime assertion lines. TDD records artifacts, counts,
  APIs, deletion targets and remaining source responsibilities.
- Original HSlider rendering is shared and has a frozen pre-extraction 120-image
  oracle. Qt restores integer label anchors and exact fill/interior geometry.
  Historical byte-equality fails in 107/120 images, but the user has explicitly
  excepted native font antialiasing and clarified a 95–98% visual-recovery target.
  Replace the excessive literal equality gate with region-aware fidelity proof;
  keep original geometry/state/interactions high fidelity. Do not spend further
  migration time recreating blurry glyph coverage or chasing imperceptible byte
  differences instead of reproducing the instrument. Small rendering-kernel
  differences are acceptable within the visual target, not a license to redesign.
- HSlider now passes a calibrated 120/120 regional fidelity gate with plain
  native painting. Knob (50/50) and base IconButton (624/624) retain shared original
  geometry/policy and independently frozen original oracles; native glow/filtering
  differences are measured, not silently called exact. Canonical wiring now
  includes all three and shared native text. They remain presentation-only.
- Six-slider property semantics are extracted with ordered aliases, original float
  baselines, collision/exact rollback and inverse packets. Full gesture/history/
  downstream publication is still open; canonical shared and original-callback
  suites pass (8 / 45,316 and 6 / 5,323).
- IR ownership and parent wiring are verified against an independently frozen
  64-record original baseline. Review repaired actual dialog loader ownership,
  import scale invalidation and 64-sample coordinates. Canonical 28 / 12,300 and
  fresh headless 17 / 9,969 pass without runtime assertions; all phases remain exact.
- Native control sources/resources/test target are integrated, but Main.qml is
  still the diagnostic harness. Full-engine preparation and native session integration,
  complete original input/history/topology and Qt panel composition/render products
  remain open. Full migration is explicitly in progress. Plugin-host integration
  stays deferred; its previous lifecycle failures are not resolved by native work.
- Continuation extracted and independently reviewed original layer eligibility,
  ordered envelope-document restoration and aggregate effect persistence. The old
  EffectGuiRegistry class is deleted, with only its wire/export alias retained.
  Envelope restoration deliberately keeps two ordered applications: coalescing
  first would change modulation mapping acceptance. No hidden old panels are used.
- Real SynthAudioSource/voices now construct without Cycle panels and retain
  exact defined-input processBlock output at 44.1/48 kHz. Explicit MIDI CC defines
  the proof because original cold mod-wheel pending state is uninitialized; that
  unrelated production bug remains recorded. Core repository now discovers a
  VertexSizeListener interface rather than Panel; actual host-implementation link
  gates, including positive symbol witnesses, pass without stripping. Opaque
  declarations and unrelated JUCE nested types are not old host implementations.
- Incremental checkpoints now include runtime/shared foundations (`46d57736`),
  native Qt harness/presenters (`c798ed11`), and model-authoritative oscillator
  persistence (`df1e2545`). The independent construction/default slice now shares
  original cube mechanics and one 7/2/2 recipe with exact 49-phase evidence;
  original caller bodies are deleted/delegated, not copied into a native generator.
- Production preparation proof uses actual MainAppWindow/Initializer/FileManager,
  not fixture configuration. Its Catch-host Xlib threading omission is fixed;
  fresh real GL windows now show, but first dispatch stops at the known VisualDsp
  NaN before the real startup openFile callback. No full load/drain/audio baseline
  or completed native startup is claimed; evidence and risks are logged.
- Shared production cold bootstrap now moves exact configuration/seeds/effect
  defaults/backend composition out of Initializer into cohesive non-UI owners.
  Actual old cold state matches before/after; native cold construction uses the
  same authorities, preserves production's 11 groups/10 layers and 7/8 discrepancy,
  and requires a stable live position source. Shared Curve leases cover enrolled
  Cycle 1/native/fixtures; 48 two-viewer/two-engine teardown sequences pass. It is
  not a completed native load/audio path or permission to use fixture seeding.
- The natural queued startup still hits the known VisualDsp NaN, but a separately
  named synchronous-command profile now proves the actual FileManager protocol
  before dispatch, without copied logic/GL ablation/assertion continuation. Eight
  fresh model/audio runs complete real loads/activations and repeat exactly;
  scheduled-startup acceptance stays open. A1/A2 Unison/model/audio carry is logged,
  preserved and not forcibly reset to make a round-trip equality claim.
- Phased production preparation is now extracted into a 79-line service; old
  FileManager bodies and padding/cleanup duplication are deleted/delegated. The
  actual synchronous old command's 4 model/4 audio matrices and twelve traces
  remain exact. Per-load count gates reject duplicate cleanup/activation, OFF
  diagnostics explicitly skip, and loaded-sample delegation compares every field
  against the unchanged generator. Old/current surface-grid NaNs both recur;
  no NaN-clean UI or scheduled-startup fix is claimed. See ui-bugs and active TDD.
- Live morph ownership is now extracted and independently re-reviewed. The
  bootstrap saves/restores/queries one owned document (external overload removed).
  Immediate control acceptance uses detached deferred projection notifications,
  weak lifetime tickets and generations to avoid callback-delete UAF/stale input;
  actual peer cube/depth caches refresh. Headless commands still publish normally.
  Final 15-scenario corpora repeat exactly with nine approved model/projection
  deltas; full source audio, eight sample-range returns and 33 frozen artifacts /
  13 prior references remain exact. Latest authority is
  `build/morph-document-review/review-manifest.json`, not the earlier manifest.
  Keep target/current offset quirks and zero-cost Yellow reads; quiet/feedback/
  restored edits must never route live Blue. Native one-model session enrollment
  is next: delete diagnostic meshes/guide/midpoint authority rather than attach
  an engine alongside it. Preserve rejected-load gesture/history safety through
  shared admission; do not advertise inactive document loading as native audio.
- All four original native control presenters pass canonical regional checks;
  TwoStateButton has its own preserved recipe. They remain presentation-only,
  and the Main.qml replacement/completed interaction state machines are still open.
- **Resolved 2026-10-25:** the user explicitly says save the parameter's model
  value, not its view value. Latest accepted commands are the oscillator save and
  missing-value-fallback authority; delayed display is only a consumer. The
  reproduced stale-view save/fallback edge is an approved correction, not a
  behavior to preserve for parity. The normalized owner is now verified with
  queued saves, raw sparse fallbacks, two live projections, unchanged DSP counts,
  sample-length no-controller behavior and frozen full-source audio. No font-
  antialiasing question is reopened.
- **Workflow clarified 2026-10-25:** incremental commits are explicitly allowed.
  Commit coherent verified slices on the integration branch, keeping unrelated
  work and `.codex` out. Earlier uncommitted checkpoints are history, not a current
  prohibition. Preserve independent frozen artifacts; do not regenerate baselines.
- The user will be away for the day and directed autonomous continuation. Log
  additional bugs/ambiguities in the appropriate markdown files for later review,
  rather than waiting for answers. Preserve known mature semantics or record
  blocked architecture and proceed on independent faithful slices; absence of a
  reply never justifies copied behavior, fake controls or approximate DSP.

## First hosting experiment (updated 2026-10-21)

- The user authorized parallel experimentation and a review of real Qt plugin
  precedents. Use JUCE's unchanged SDK AudioPluginHost as a practical sandbox,
  with a real VST3—not merely our editor instantiated in a custom application.
- The shared Qt Quick scene now renders and accepts real native X11 input inside
  a minimal JUCE VST3 shell. The focused SDK host test passes typing, gestures,
  controls, animation, WM editor close and graceful host shutdown. This is not
  arbitrary-DAW, cross-platform or unload proof.
- Repeated real-loader lifecycle remains blocked by intermittent teardown:
  captured JUCE AsyncUpdater assertion under VST3 GUI shutdown, and a later
  SIGSEGV despite a native passed report. Keep assertion-aware full-process
  evidence; exit 0/native JSON alone must not establish lifecycle correctness.
- Do not patch vendor sources silently, copy native embedding mechanics, suppress
  assertions or leak Qt to claim success. Actual Qt GUI affinity is distinct
  from JUCE's fallback message-thread identity. The prototype rejects host Qt
  coexistence and does not support arbitrary-thread teardown.
- Research found Qt's direct `jucexqt` demo and maintained Qt Widgets LV2 examples,
  but no convincing maintained public production JUCE+Qt Quick reference.
  Source/license/platform limits and the blocked hosting status are recorded in
  `docs/TDD/qt-plugin-ui-precedents.md` and `qt-quick-plugin-hosting.md`.
- The hosting experiment originally remained uncommitted on
  `fix/ubuntu-ui-issues`; the subsequent explicit native-first direction below
  supersedes the earlier instruction not to start the integration branch.

## Native-first integration (2026-10-21)

- The user explicitly requested a dedicated Qt integration branch and directed
  work toward the native application first, leaving plugin-host lifecycle for
  later. Do not make plugin feasibility the gate for native frontend progress.
  Preserve its failure evidence without treating it as an insurmountable problem.
- Created `integration/cycle-v1-qt-quick` from `fix/ubuntu-ui-issues`, preserving
  existing uncommitted work. Native target lives in `cycle-qt/`, outside the
  experiments project. Qt owns its normal application loop and window.
- The first implemented native slice reads real presets and displays the authored
  time mesh via extracted shared decoding and the mature rasterizer. It is
  deliberately read-only/no-audio, with explicit guided/empty states, not a
  complete synth or hidden legacy frontend. Tests and native launch passes are
  recorded in the migration TDD. Continue by extracting real domain/engine owners,
  not by adding placeholder controls or calling the viewer the completed port.
- Continuation completed shared guide resources/padding extraction (legacy and
  native callers share ownership/DSP) and engine-owned duration/gain targets.
  Real native Cello output exactly matches a pre-extraction legacy artifact;
  reference-index/default/empty/migration semantics must not be approximated.
  Engine targets are not a completed normalized parameter document or full
  zero-Component synth. Modulation/effect/layer/load ownership remains open.
- Lifecycle/concurrency reviews should inspect live sequence behavior, not just
  fixed-fixture parity: guide density across reorder/preview/shrink, duplicate
  work during live updates, atomic command targets versus smoothing state, and
  queued display updates superseded by newer programmatic changes all needed
  explicit sequence tests during this extraction.
- Shutdown checkpoint (2026-10-22): user requested a pause before workstation
  power-down. N4 modulation core/service and legacy consumer source changes are
  saved but **not compiled or tested**; do not infer success from their presence.
  The migration TDD's N4 shutdown checkpoint records exact resume tasks, baseline
  artifacts and outstanding proof. Everything remains uncommitted on the
  integration branch. Resume only when the user requests continuation; no build
  or application launch was started during the shutdown pause.
- Resumed at the user's request. N4 now builds; all 32 baseline phases match
  exactly, allocation/sequence/real UI removal checks pass, and native domain,
  Qt interaction and launch checks pass. Matrix policy/state is now headless;
  mutation notifications originate in the shared library, not three UI handlers.
- User clarification supersedes the initial immediate-envelope-effect diagnosis:
  `EnvRasterizer` serves audio consumers, so target-based assignment is correct.
  Graphic instances must explicitly resolve to target or render target values;
  do not globally snap shared rendering/updateValue or invent audio smoothing
  cadence. Correct tests to distinguish those consumer contracts rather than
  changing production to satisfy an incorrect immediate-audio assumption.
- Implemented the boundary in `VisualDsp`: resolve graphic targets, direct sweep
  coordinates, restore complete parameter state. Authored output tests fail
  before/pass after; explicit owner-advanced audio tests and direct-source parity
  pass. All 32 baseline phases match. Broader semantic suites/Qt checks pass.
- N4/full native instrument remain in progress at the separate audio-owner
  advancement/rematerialization gate (empty voice smoothing hook, overlapping
  cycle/block/unison call sites); do not equate target-assignment correctness or
  routed/direct parity with full audible-effect proof. TDD records that gate
  and next N5 guide-runtime ownership. Live legacy screenshot attempt hit an
  OpenGL preset-replacement null-property crash, recorded separately. Native app
  is still read-only/no audio; plugin lifecycle remains deferred and all work is
  uncommitted.
- N5 is complete within guide-runtime scope: stable non-Component owner now holds
  guide resources/persistence/preparation; old panel has neither provider nor
  Savable ownership. Engine consumers bind before construction and the owner
  outlives repository consumers. Full render scopes protect mutable guide scratch
  and buffer views, not per-sample locks. Guide-only preparation occurs before
  dependent envelope publication at document completion.
- N5 proof includes exact equality with both immediate and older independent
  guide artifacts, all 32 modulation phases, headless owner sequences, bounded
  access/rebind tests, two constant-work panel fills, preview/cancel timing and
  real local/global consumer reconstruction. Broader 46 legacy / 95 shared /
  18 native-domain cases and Qt interactions pass. The legacy VisualDsp NaN
  assertion remains separately open; test-case success is not clean-runtime
  evidence. Native viewer is still read-only/no audio. Next boundaries are layer
  eligibility, effect ownership and whole-engine preparation; N4 audio cadence
  remains independent. No commit or unrelated-work cleanup was performed.
- N6 now targets the first visible authored edit: explicit vertex amplitude,
  live mature waveform, scalar gesture history and undo/redo. This is not an
  approximation of cross-section dragging or full legacy interaction parity.
  Cache visited meshes so layer navigation retains edits; keep history in the
  domain and confirm discarding modified session work at UI replacement.
- N6 completed its bounded edit milestone: explicit authored amplitude, retained
  visited meshes, scalar gestures/history, exact cancel/undo/redo, dirty replace/
  close confirmation and production-size inspector. Shared finite arithmetic is
  preserved; nonfinite rejection/exact rollback corrections are documented rather
  than called identical old behavior. This is still no-audio/no-save, not a full
  editor or direct cross-section dragging.
- N6 verification: 34 native / 66,519 assertions, 59 shared / 52,802, 45 legacy /
  4,438 plus five parity / 92,603, seven focused V2 / 381 and 15 routed Qt cases
  pass. Actual history pruning/stashed-redo lifetime and native copy/serialization
  counters are measured. Diagnostics default OFF and compile away in production;
  current debug checkout is ON for proof. New callback tests exercise the real
  legacy scalar path, not a reconstructed loop. Build/capture logs and exact
  limitations are in the migration TDD.
- Broader checks retain the separate VisualDsp assertion and expose a V2 hosted
  initial-point selection failure before any edit, plus a legacy absent-GL grab
  texture assumption in the test harness. These remain documented, not hidden or
  fixed outside scope. Next engine/layer/effect/audio boundaries and N4 cadence
  remain open. No commits, old-app replacement or unrelated cleanup was done.
