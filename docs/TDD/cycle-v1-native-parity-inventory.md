# Cycle native frontend parity inventory

Status: the supported original frontend is implemented and verified, including
current Release, composition and sampled responsiveness qualification.
The requested 95–98% is an approximate visual/workflow goal, not a measured
weighted score. Assertion counts, rendered area and code size do not establish
an application-wide percentage.

This inventory summarizes delivered scope. Detailed contracts and evidence stay
in [the migration checkpoint](cycle-v1-qt-quick-migration.md) and its linked
slice designs. Historical “next panel” paragraphs do not reopen completed work.

## Delivered supported UI

| Region | Delivered behavior |
| --- | --- |
| Main, controls and layout | Original workspace composition, resize gutters, tabs/collapsed rails, saved layout ratios, morph/depth/link/primary-axis controls, oscillator/master parameters and native control input using shared original slider/knob behavior. Authored meshes, vertex/current/selection ink, rails and intercepts are present in their supported panels. |
| Guide | All three levels; selectors and layer commands; real mesh catalog preview/accept/revert, Copy/Paste/Double/mesh Save; full point, Curve, group/five-handle, membership and 2D Pencil Edit/Create workflows; inspector, navigation, history and captured-source retirement. Guide is delivered. |
| Authored 2D editors | Time, magnitude/phase Spectrum, Envelope, Guide, Waveshaper and IR reuse their mature rendering/input cores. Supported routes include hover/click/Shift, linked two-move dragging, Curve editing, marquee/handles, creation/Erase, Pencil Edit/fitted Create, inspector and checked inverse/replay. Each family retains its original collision, minimum-point, dirty/no-Undo and resource policies. Processed Time/Spectrum products and harmonic hover/readout are present; harmonic editing is not implied. |
| Envelope and E3 | Volume/Pitch/Scratch controls, authored curves, Red/Blue surfaces and Time 2D canvas; rails/points, linked coordinates, Curve/scalar/Guide inspector, middle navigation and real source preparation. Loop/Sustain editing, implicit marker synchronization, chooser/replacement, Create/Erase and marked Axe custody have original/native comparisons and save/reload coverage. Restored WavePitch remains display-only. |
| Waveform and Spectrum 3D | Original scalar materials and spectral/spectrogram products, paired/intercept lines, current/selected points, Guide tags, opposite-2D linking, selection/dragging, group handles, connected selection, inspector and navigation. Selector Create/Erase preserve original rejected/old-point continuation and separate membership/coordinate inverses. The empty original depth pass does not imply a missing full wireframe. |
| Axe, Connect and Extrude | Real Axe Cut/NoHit, held continuation, radius/preview, key6 and four-state L; Envelope Cut/Erase retain affected Loop/Sustain membership through replay and retirement. Local C, local E and Edit→Extrude use shared owning geometry/commands with exact replay and real stored continuation. Positive Connect/E proof is the fixed Waveform Cello gap with the public collision preference off; collision-enabled rejections remain original behavior. |
| Source controls and Vertex Properties | Time/spectral enablement, magnitude/phase and additive/filter mode, Scratch/Pan/range/width, layer lifecycle/reorder and real source choosers/mesh commands. Six scalar rows and Guide assignment/gain pairs serve supported 2D/3D sources, with captured source/focus/inspector lifetime and Envelope marker policy. |
| Effects | Delay, Reverb, EQ, Unison, Waveshaper and IR controls/enablement and real curves. Waveshaper/IR authored workflows and resource-safe replay are delivered, including real IR WAV load/unload, zoom and mesh commands. Original darker effect title labels are restored. |
| Presets and saving | Browser/search/sort/navigation, real Open/New/Revert, unsaved-change routing and original preset cluster. Save/Save As includes metadata, paths, overwrite/new-folder and checked Save/Discard/Close continuation. Cross-region Envelope/Guide/Delay and latest E workflows verify replacement, save/reload and later replay. |
| Playback, audio and modulation | Original keyboard audition/glissando/release, synth device callbacks, Playback strip/depth/zoom, Play/Pause/Rewind/End, scoped keys and Envelope cursor. Modulation Matrix and supported Audio commands are live. Settings Audio exposes the existing device/channel/rate/buffer/MIDI/Test/None recovery path. |
| Menus, Settings and Help | Supported File/Edit/Transport/View/Audio commands, captured command/popup context, anchored opaque black striped menus and compact header targets. Settings Quality/Visual/Audio and Help→About use shared original policies/content. Online Help has no original dispatch and no bundled Tour content was found; no inactive replacement workflow is invented. |
| Text and repaint | Authorized legibility audit covers Source/Guide/IR headings, Master, compact navigation, Waveshaper captions and value extremes while preserving protected controls. Completed owning Time/Spectrum/Envelope curves, points and rails precede canonical observers; pending input retains paint. Scalar preparation moved to the render handoff and redundant image work was removed without changing shared math. |

The latest committed E milestone has exact native acceptance including Save As/
reload, plus one real-window physical C/E/Edit/replay workflow (three reported
checks, sixteen captures). See `build/extrude-integrated-verification.json` and
`build/connect-integrated-verification.json`. This does not claim a separate
Spectrum/Envelope or multi-source positive Extrude matrix.

## Final supported qualification

Current Ubuntu Release CycleQt, original Cycle and the existing GUI host build
with stable source/SDK inputs; native runtime exclusion passes after final relink.
Three named hidden-display Release workflows pass: Envelope/Guide/Delay edits →
Save As → replacement/reopen/replay; minimum six-menu and expanded-Effects checks
including Unison Single/Group; and one held MutedTrumpet Blue continuity pulse.
The compact menu workflow first failed its strict hit-target enclosure guard;
five-pixel symmetric title padding fixes it without changing fonts or layout.
The guard remains unchanged. Normal/compact and popup captures are reviewed.
See `build/qt-final-supported-frontend/verification.json`.

The Blue pulse preserves exact scene pixels for five static controls, nonempty
visible Envelope point/rail paint, and one new scalar recipe/height upload without
reallocation. It is untimed sampled continuity, not a current C1 speed ratio or
continuous physical-frame/latency measurement. Earlier paired MutedTrumpet rates
remain historical evidence; later ordinary-input boundaries changed even though
core DSP/scalar rendering and selected preparation bodies remain unchanged.
The explicit limits below remain part of the approximate assessment.

The 2026-11-21 policy retires the established Qt UI/model/rendering/QuickTest
corpus. Retain numerical/BLAS and complex-algorithm tests at authoritative owners;
use source review or a targeted manual capture for UI changes. The workflow
results above remain historical evidence, not maintained regression requirements.
See [the reduction contract](cycle-v1-qt-test-maintenance.md).

## Explicit small limits and scope boundaries

- Wrong-count Connect currently clears selection/frames and returns false but
  omits C1's “Select exactly two vertices to connect” feedback. This is a small
  wording gap, not an absent Connect implementation.
- Inherited compact limits remain: supported Main Envelope bands stay 150/165,
  above the group/loop collapse thresholds; bottom utilities retain C1's nine-
  pixel band; minimum Unison Single retains 6×7 knobs and overlapping values.
  These are recorded source geometry, not a pending responsive redesign.
- Four fractional-DPR2 style comparisons remain **FAILED/OPEN** at the unchanged
  two-channel-step threshold. The 5–6-step maxima affect one physical row and
  0.00166%–0.03796% of each 998×784 fixture. This localized visual exception is
  not strict GREEN or a whole-app fidelity score. See
  `build/qt-scalar-fractional-closure-review/review.md`.
- Hidden/software-GL composition proves routing and paint, not hardware latency.
  Screen-edge recentering, mixed-button/platform-control parity and continuous
  physical display timing remain unestablished. Existing preference-restart,
  numeric/audio and C1 Debug findings remain separately qualified.
- Plugin hosting, general sample/multisample/DrawWave/spectral modelling,
  deconvolution/sample playback and WavePitch authoring are outside supported
  synth scope; IR WAV loading is delivered. Original 3D Pencil's unfinished
  recorder/Edit stores a hidden free point without a visible stroke or new
  glyph; that persistence quirk is an explicit unported boundary. Working 2D
  Pencil remains delivered. Commented Nudge and unrouted legacy methods do not
  create a new frontend/backend work queue.

The finite read-only review is
`build/qt-final-completion-readonly-review/review.md`; its E and final integration
items are now delivered with the qualifications above.
