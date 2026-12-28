# Cycle v1 native processing-stage menu

Status: implemented and verified as a bounded View submenu. Whole frontend parity
remains incomplete; Detail Reduction is next.

## Current checkpoint

The real C1 first/repeat/post receipts match byte-for-byte (two files, 95,085 bytes).
The accepted original fixture is416 lines, SHA256
`aa5a8f02ef1f0e71d937c20e9bd80025fe4167a05cfab69a965f0f798609523d`.
Its frozen source closure has962 inputs /5,467,459 bytes including actual compiler
dependencies. First run passes2 cases /795 assertions; repeat passes2 /801.
The preproduction executable hash and rejected attempts remain in the evidence
package; there is no binary copy. Postproduction passes against both literal files.

Native passes3 cases /2,706 assertions, including exact active C1 stage/history
facts, inactive current authored inputs and terminal failed-width/lifetime behavior.
An initial test incorrectly equated canonical generation with completed input work:
inactive Empty columns keep their product identity while authored-input revision
advances. The original test/log and explicit diagnosis are archived before the
correction; exact active C1 assertions remain unchanged. A first surface/GL run
omitted its optional reference environment; the final run supplies the original
trace and passes6 /209,948 plus1 /92 without skips.

Actual Main RED failed solely at the missing submenu in normal/minimum layouts.
Final Main passes8 checks at each DPR1/2: physical/keyboard choices, rows/order,
checks, dismissal/repeat quiet, representative processed/surface paint differences,
selection/Redo retention and held stale activation after real replacement.
Reviewed the black striped attached menu at1920x1016 and880x540, plus wireframe and
post-FX surfaces/outlines. Adjacent stages are allowed identical representative
pixels. Application-menu5 checks and Guide-tag9 checks pass at DPR2. The packaged
1920x1016 app starts audio, captures and exits0.

Related model regressions pass81 cases /58,000 assertions. The shared graphic
suite passes98 cases /293,748 assertions, with two explicit unchanged optional
reference skips (selected-stage Time and width493 frame). All11 no-legacy checks
pass. Twelve tidy units pass; two were rerun after the listener-delivery/POD-copy
refactor with no new diagnostics and all other10 source hashes unchanged.

Refactor/style review inspected all28 production files and hot loops: no copied
DSP, extra coordinator, mesh clone/serialization, Guide bake or source-kind switch.
Session grows1449→1453 lines solely through a terminal typed publication delegate;
its existing session/history/lifecycle responsibilities remain in their owners.
Publication is234→241 after extracting checked delivery; source models are
382/615/448, View158/98 and GraphicProductsSource593. The unchanged V2 audit reports
22 existing triggers; this slice changes no V2 production file. Full sizes and
policy review are in the package, along with clean scoped whitespace checks.

Evidence: `build/qt-processing-stage-integrated/manifest.json` links exact source,
binary hashes, logs, rejected attempts, reviews, final captures and qualifications.
Shared deletion targets are complete: C1 literal rows/local stage assignment now
use the common descriptors and changed-only setting command. Continue remaining
frontend criteria rather than treating this submenu as whole-View completion.

The unrelated inactive original cache issue is recorded in ui-bugs: retained
post-envelope columns may contain uninitialized owned samples. Its count is not
an active sample oracle. All active canonical samples and valid inactive raw and
Envelope facts remain exact; native canonical Empty remains honest.

## Visible scope and authority

Complete View → Displayed Processing Stage using the original four rows:

| C1 menu ID | Stored ViewStages value | Label |
| --- | --- | --- |
| ViewStageA = 9 | PreProcessing = 0 | 1. Just wireframe |
| ViewStageB = 10 | PostEnvelopes = 1 | 2. After envelopes |
| ViewStageC = 11 | PostSpectrum = 2 | 3. After spectral filtering |
| ViewStageD = 12 | PostFX = 3 | 4. After effects |

`cycle/src/UI/Panels/SynthMenuBarModel.cpp::getMenuForIndex` owns the labels,
ordering and ticks. The submenu follows Time Surface Colour and precedes Vertex
Point Size. Ticks compare the stored global ViewStage to the row value. The first
row is disabled when DrawWave is nonzero; the remaining rows are enabled. The
numbered labels are not keyboard shortcuts. Do not invent 1–4 shortcuts.

`menuItemSelected` assigns ViewStage only when different, then calls the existing
`doUpdate(SourceMorph)`. It does not set editedSomething, capture an inverse or
invoke audio enablement. A repeated choice has no update request. Preserve clean
state, existing dirty state and prior Undo/Redo availability.

The branch does not write noise seeds itself. Its actual SourceMorph dependency
path owns graphical morph/Scratch/seed preparation. Characterize and retain that
path; do not substitute a synthetic morph movement, force a fixture seed or claim
that all downstream seeds remain unchanged without original runtime evidence.

ViewStage is global Settings state, not preset content. Retain existing field
codec behavior. The recorded full-host unnamed-runtime-key XML defect means a
registered-field codec test alone does not prove restart persistence.

## Reuse and deletion targets

Extend `cycle/src/App/WaveformViewState` with the current processing-stage fact
and one validated selection operation that reports accepted/changed separately.
Valid repeats are accepted and quiet; invalid values cannot mutate the setting.
Settings remains the only owner. The command does not own toolkit repaint,
history, a rasterizer or a second preparation coordinator.

Add shared stage descriptors beside the existing original waveform presentation
metadata: title, ordered values, original menu IDs, labels and the first-row
sample-display restriction. Both C1 and Qt consume that order and state policy.
Delete C1's four literal row definitions and local menu-ID-to-stage assignment
chain after delegation. Retain its original SourceMorph dispatch only when changed.
Preserve `SynthMenuBarModel::triggerClick` and tutorial command compatibility.

Native extends the existing ViewDisplayOptionsModel with stage facts and a
WaveformViewState command, sharing its one root opening/context and subscription.
It remains a setting/publication projection; it never references the graphics
coordinator. The submenu uses the existing black striped components. Capture one opening owner/context when root View opens; nested opening
must not capture a replacement. Reject held activation after load, Save or model
replacement using the established FileContext pattern. Tick bindings remain
authoritative after repeated choices. No placeholder Sample Display rows belong
in this slice.

Keep this command's preparation policy separate from the retained metadata-only
Hover/Point Size/Scales policy. Reuse ViewMenu composition without broadening
ViewDisplayOptionsModel into a graphic coordinator.

## One preparation and publication boundary

`GraphicProductsSource::prepare`, `planPreparation`, `prepareStages`, `captureTime`
and `captureFrequency` already implement all four stages over the original
VisualDsp. `GraphicProductsModel` is the one native coordinator. Its existing
Refresh::All request, source locks, owning products and settlement mechanism remain
the preparation path; the menu cannot prepare or copy columns itself.

The missing boundary is an explicit accepted stage-change notification. Session
composes the shared setting command and publishes that narrow fact through its
existing checked publication mechanism. The coordinator queues its existing full
refresh once. Raw curve producers receive the required original SourceMorph
intent through their existing intent/settlement machinery. All 32 unsigned flags
are occupied: add one dedicated Listener method and coalesced publication boolean
using the existing checked delivery pattern, not another mask bit.

SourceMorph does not invoke Playback or primary-position seeding. Time/Spectrum
must retain current noise seeds and pull current morph/Scratch without snapping.
Canonical restoreInputs already performs C1's pre-grid raw pull. The stage raw
entry must consume that established state without pulling a second time after
Scratch preparation. Factor the established-state performUpdate primitive below
existing target/binding/Guide admission; keep the older established-primary API's
intentional post-grid pull and accepted-progress guard unchanged. A narrow source
intent preserves already queued stronger source/seed decisions. Do not use
sourceChanged(), whose CrossSection path snaps to target. Envelope queues
its existing checked prepared-binding read before the canonical round, waits for
its real preparation revision, and adopts that completed source without another
prepare or fit.

Inactive canonical columns can be Empty before generic All establishes inputs.
The original inactive gate must decide this boundary. Proposed bounded reuse:
Request::requireAuthoredInputs() idempotently adds All and an explicit required
input product. After existing width/DrawWave/source/Guide validation, restore once
for All when requested even without active canonical content, then publish Empty.
Ordinary All retains its current inactive early return. Expose completion through
existing restoreInputs work.envelopeGrids as authoredInputPreparationRevision();
no separate revision registry or preparation producer. Raw consumers capture that
receipt and current target before the command, then certify its advancement before
consuming the stage intent. Settled unavailable/unsupported/invalid-width rounds
cannot certify inputs. Target replacement or stronger pending intent retires the
stage wait. An uncertified settled stage attempt terminates with a non-admitted
source status and retained owning paint, normal completion and no automatic retry.
Preserve Spectrum's UnsupportedDrawWave status exactly; canonical Empty without
an input receipt cannot be relabeled raw Empty, which permits input. Retry comes
only from existing real owner/source events. Record final facts from the
independent active/inactive original gate before implementing this plan.

Do not use `markModified(GeometryChanged)` as a production adapter. Existing
WaveformSurface/Processed numeric tests use that shortcut to drive fixtures, but
it changes dirty/history semantics compared with the actual original command.
Do not create a new generic settings event bus or duplicate the refresh planner.

Publish the accepted setting before notifications. Preserve current target,
selection and retained immutable paint through preparation gaps; existing owning
products replace it at the completed round. Source/viewport admission, raw seeds,
depth/Scratch applicability, surface visibility and processed outlines must settle
together through their current owners. No source-family switch belongs in QML.
Use checked lifetime/continuation guards across callbacks and stale opening input.

## Responsibility review before production edits

The existing Session implementation exceeds the size trigger. This slice adds
only a terminal forwarding method to its publication owner; it adds no setting
policy, raw-source preparation or node/source dispatch to that file. Settings
and WaveformViewState own selection; PresetSessionPublication owns checked,
coalesced listener delivery; GraphicProductsModel owns canonical preparation;
Time/Spectrum source intents own their existing raw lifecycle; Envelope owns
completed binding adoption. ViewDisplayOptionsModel supplies checked UI context
and small facts only. Record before/after sizes and policy sites during review.

The C1 menu's viewStageChanged graph-rewire call is commented out; the production
call occurs at initialization only. Preserve the actual startup graph in the
reference. SourceMorph traverses that graph while processor bodies read current
stage: FX returns below stage 3, whereas an Env callback can still execute at 0
with the PostFX startup graph. Do not manually rewire the reference or claim equal
callback counts for native prepareStages, which already skips unused Env work at
0. Exact required products/seeds and real work remain the comparison boundary.

## Phase cost and negative boundaries

Opening, dismissal, invalid selection and valid repeated selection are O(1), with
no source preparation, sample copies, scalar-height upload or history work.
A changed stage legitimately requests the original selected graphic pipeline;
its work may scale with the required grid/source inputs and stage preparation.
It is not a visibility-only option. Do not demand zero preparation or unchanged
surface textures across materially different stages.

Require one coalesced canonical preparation round per accepted changed choice,
matching original required raw preparation. Menu/model handling must not add mesh
copies, serialization, Guide baking, duplicate stages, unrelated editor rebuilds
or audio effects work beyond that mature pipeline. Measure actual counters, not
wall time alone. Prior unrelated history size must not increase command overhead.

Detail Reduction 1x/3x/5x remains a separate next family: its original changed
branch uses SourceMorph/RestoreDetail and its factor affects reduced preparation.
Sample Display Interpolate/Wrap remains unsupported with the sample workflow.
Settings/device/quality dialogs, Help/Tutorials/About and other View gaps remain
outside this bounded submenu.

## Gates and completion

1. Freeze preproduction C1 source, fixture and executable. Run first/repeat through
   the real menu: 0→1→2→3→repeat→0, with one prior real two-update edit and Redo.
   Capture exact labels/order/ticks, accepted/repeated update requests, raw and
   canonical stage facts, graphical morph/seeds, dirty/history and no audio hook.
   Characterize DrawWave row admission without claiming native sample support.
2. Establish actual Main RED solely at the missing stage submenu before any future
   model API. Use real normal/minimum layouts and current width settlement.
3. Reuse existing `TestWaveformSurfaceModel` and `TestWaveformProcessedModel`
   all-stage numeric assertions plus the shared graphic-source suites. Add focused
   native command/notification tests for one round, repeat quiet, prior Redo and
   stale opening/reentrant lifetime. Do not build another all-grid renderer oracle.
4. Actual Main DPR1/2 proves physical choices, exact ticks, keyboard menu traversal,
   visible processed/surface differences, source/depth applicability and settled
   state, retained selection, unchanged dirty/history and prior Redo. Cover quiet
   repeated choice/dismissal and held activation after a real preset replacement.
   Capture whole Main and representative stage crops at production size.
5. Complete shared C1 deletion, refactor/style review, operation-count checks and
   proportionate regressions before marking implemented and committing. Then
   continue the remaining visible frontend work; this is not whole-View parity.
