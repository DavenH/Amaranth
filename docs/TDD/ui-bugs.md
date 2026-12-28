# Cycle V2 UI Bug Notes

## Open: original IR imported Create continues dragging an older endpoint (2026-11-12)

Real C1 right Create with IR disabled and an active loaded WAV appends and selects
new point12, but its trailing down locate retains old endpoint8 from the authored
raw before queued source preparation. The first movement adds8 to selection and
both movement updates change8 alone;12 stays fixed. The enabled authored route
correctly moves12. Qt's actual-window route has the same storage/selection result.
This is an original source/interaction quirk, not an established Qt regression.

Status: preserved during parity migration; no controller/source correction is
claimed. A dedicated C1 case uses the actual load-only prefix (no chooser preview)
and exact native viewport/pointer recipe. First/repeat match both literal files
byte for byte, including current, four frame packs, coordinates and source phases.
Evidence: `build/qt-ir-points-integrated/create-continuation-original/findings.json`.
The IR GUI test follows these frozen facts and separately reselects the appended
point before exercising focused Erase.

## Resolved: two native model tests retained obsolete publication assumptions (2026-11-12)

The earlier full run failed two assertions also reproduced by its preserved
pre-inspector-fix binary. One required the graphical morph provider to be the
durable document object; the stable production adapter intentionally forwards
authored coordinates and supplies graphical Scratch. The other required every
Spectrum morph to expose an invalid intermediate point notification, although
completed cohorts may publish atomically. Neither failure established bad paint
or a second document. Original receipts remain unchanged under
`build/qt-ir-points-integrated/baseline-incidents/`.

Tests now verify the real provider's stable identity and coordinate forwarding,
and exercise an explicit public preparation gap while genuine Red work is queued.
The gap denies borrowed input, retains owning paint/emphasis without preparation,
then accepts the real successor and binding retirement. Production is unchanged.
Focused checks pass2/102; all established model cases run pass625/6,551,765, with
50 optional reference skips. The new unimplemented surface-Erase case is excluded
and preserved separately as an intentional feature RED. Evidence:
`build/native-model-contract-maintenance/{focused,all-established}-receipt.json`.

## Resolved: legacy WavePitch typed-property and layer binding mismatch

The shared EnvelopeEditorState no longer treats ordinary WavePitch Properties as
EnvProps; both frontends keep its real FX binding. Inapplicable envelope enable/config
commands are rejected. Source-only legacy binding APIs retain their explicit contracts.
Regression: `[envelope-controls][wave-pitch]`; no original runtime crash was claimed.

## Open, non-blocking: inherited Envelope control undo gaps

Envelope enable/options and Scratch membership retain their original no-undo policy.
Qt marks accepted persisted edits dirty without clearing unrelated scalar history;
group/layer navigation stays clean. Vertex/loop editing, mesh chooser, retractable
selectors and selector drag/reorder remain migration work, not fake controls.
Evidence: `build/qt-envelope-controls-integrated/manifest.json`.

## Mitigated: Qt 6.5.3 preset-list reset cancels stale offscreen incubation

Rapid search resets intermittently emitted `DelegateModel::cancel: index out range
39 10` (also `39 3`). A debugger stack and Qt 6.5.3 source confirm that ListView's
reset cleanup cancels an outstanding offscreen incubation using its old index
against the new, shorter delegate model; this path is independent of recycling.
The browser sets `cacheBuffer: 0`, retaining visible-row virtualization and pooling
without asynchronous offscreen requests. Catalog/selection policy is unchanged;
the regression keeps warnings fatal. Evidence: `build/qt-preset-delegate-baseline-1.log`,
`build/qt-preset-delegate-stack-4.log` and `build/qt-preset-delegate-fixed-{1..10}.log`.
Upstream toolkit code is unchanged; this is a scoped composition workaround.

## Open, non-blocking: legacy Preset Browser capture assertion

Opening Presets by its native toolbar button emitted `JUCE Assertion failure in
VisualDsp.cpp:75`; the original modal still rendered at 800×600. No fix attempted
in the presentation extraction. Evidence: `build/preset-browser-presentation/legacy.log`
and `legacy-capture.json` (same directory).
The previously observed NaN guard also fired during the rebuilt Classic SimpleBass
reference launch (`VisualDsp.cpp:32`, formerly `:75`); native launches were clean.
Evidence: `build/qt-spectrum2d-integrated/original-simplebass.log`. No DSP fix was
attempted; comparison uses the earlier clean GL-inclusive capture.
Classic Cello also initially retains playback progress 0 despite restored model Time
≈0.0827586, and an authored snapshot differing from its own fresh update. Native uses
the accepted model value; no initial Cello pixel-parity claim is made. Subsequent
0.4/0.9 updates match bit-for-bit, including guided seeds. Evidence:
`build/spectrum2d-final-app-seed-proof-20261031/comparison.json`.

## Open, non-blocking: native workspace outer-edge compositing

The original outline recipe and all 400 visible grip pixels match focused oracles,
but the GL-inclusive top-border capture at root `(50,1)` is black versus native RGB
`(10,10,10)`. Root-background/edge compositing remains unisolated; do not claim full
pixel parity. Evidence: `build/qt-frontend-workspace-20261029/workspace-evidence-manifest.json`.

## Open, non-blocking: inherited IR display/modeling gaps

IR Length's original hover formatter squares its exponent rather than displaying
the DSP's power-of-two length; retained for parity, while axis ticks use the real
commanded length. Import/unload and scalar edits are native; Model Audio Impulse,
mesh chooser/markers/editing remain unmounted rather than fake. Evidence:
`build/qt-frontend-ir-20261028/`.

## Open, non-blocking: inherited Waveshaper display and editor gaps

Post displays ±30 dB while the unchanged DSP uses ±45 dB. Precision-zero formatters
truncate, including nominal Pre/Post 9/6 dB appearing as 8/5 at normalized 0.6.
Native gain/enable/AA and source navigation work; mesh chooser/markers/editing remain
unmigrated, not dummy controls. Legacy reference state-check shutdown timed out and
GL polling was incomplete; evidence: `build/qt-frontend-waveshaper-20261028/`.

## Resolved: native effect curves missed post-load mesh migration

The transfer curve differed by 28px because native restoration kept version-1 mesh
coordinates. Reusing existing migration/preparation phases before load publication
restores frozen legacy vertices and all 192 samples; no renderer/DSP approximation.
Evidence: `build/waveshaper-rootcause-20261028/` and the Waveshaper load/reload regression.

## Open, non-blocking: inherited matrix routing/menu quirks

Routing/source/destination edits have no undo; Qt preserves unrelated scalar history.
Original menus retain ModWheel/CC1 duplication, unfiltered utility entries and envelope
fallthrough/caption quirks. The paired legacy Cello capture still asserts
`VisualDsp.cpp:75`; do not repair DSP as a prerequisite to this frontend region.
Evidence: `build/qt-frontend-modulation-20261028/original-matrix.log`.

## Open, non-blocking: original Console quirks and native shortcut gaps

Console priorities remain smaller-wins: default 0 can suppress “important” 2 and
“critical” 3; a negative-priority reset updates metadata/usage but rejects its final
blank write. Preserve these inherited policies until deliberately redesigned.
Native morph global PgUp/PgDn shortcuts and keyboard middle-button playback are
not yet migrated; Console hints advertise only implemented inputs. Evidence:
`build/qt-frontend-console-20261028/` (2026-10-28).

## Open, non-blocking: inherited source-viewport presentation edge cases

The extracted original grid retains CommonGfx's right X-domain fill endpoint from
`yLimits.getEnd()`; bipolar curve crossing interpolation still assumes distinct
adjacent X coordinates. Coincident-X crossings can yield non-finite positions.
These are pre-existing presentation policies, not native waveform/DSP regressions;
ordinary source-view recovery does not depend on changing them. Found during the
Qt viewport extraction; evidence: `build/qt-frontend-waveform-20261028/`.

## Open, non-blocking: native keyboard sample retuning and inherited input quirks

Qt keyboard audition selection works; the native host does not yet execute
`SampleUtils::updateMidiNoteNumber` for loaded samples. Right-click reports this
explicitly. Native audio remains inactive; neither gap blocks the visible strip.
Original right-drag note playback, lagged hover feedback and source-index mismatch
are retained as parity, not endorsed as desired behavior. Mouse sequences are
covered; multitouch repair remains open. Evidence: `build/qt-frontend-keyboard-20261027/`.

The frozen original-handler trace used a headless peer and logged
`Invalid MIT-MAGIC-COOKIE-1 key` plus `juce_XWindowSystem_linux.cpp:1739/1727/1630`
assertions (`baseline-peer-run.log`). That infrastructure caveat remains recorded;
normal final Qt/legacy runs do not depend on the peer or certify that baseline's OS routing.

## Open, non-blocking: native Unison undo is not yet migrated

Original slider-bound Unison undo can retarget after selection, mode changes or
voice removal. The Qt row uses real owner commands but does not enqueue Unison undo
or clear other history; dirty tracking is conservative. Resolve scalar/structural
history semantics later, not as a prerequisite to rendering working controls.
User explicitly confirmed this migration priority on 2026-10-27.

## Open: legacy MorphSlider paint fixture lacks the shared morph owner

Running the broad `[cycle][morph][presentation]` filter reaches
`TestHSliderPresentation.cpp:302` and asserts in `SingletonRepo.h:55`, then faults:
its lightweight paint fixture constructs MorphPanel without CycleMorphDocument.
The real native and legacy application owners build; update that fixture's domain
composition rather than adding a production fallback/hidden panel. Evidence:
`build/qt-frontend-morph-20261027/original-presentation-verified.log`.
Still reproduced by the broad HSlider tag: `build/qt-frontend-modulation-20261028/legacy-verified.log`.
Exclude that broken fixture from focused caller checks; do not add production fallbacks.

## Resolved: native master parameter gestures now share session undo

Master and Delay scalar gestures now interleave with authored amplitude in one
session history, without widget pointers or a second stack. Routed two-update/
commit/undo/redo and model/tempo/cancellation checks pass. Evidence:
`build/qt-frontend-delay-20261027/manifest.json` (2026-10-27).

## Open: native Qt control velocity-mode drag parity (2026-10-27)

The original sliders and knobs support JUCE Ctrl/Alt/Command velocity-mode
movement. Native sliders preserve ordinary inset travel, continuous pointer values,
right-depth gestures and precision keys; native knobs preserve ordinary 250-pixel
relative travel. Neither reproduces that modifier-drag mode. Keep this as a frontend interaction follow-up;
do not copy the SDK's private state machine or block visible composition on a
broader framework port.

## Resolved: native morph captions and live routing feedback

The native matrix now supplies the original shared source captions and transient
red/blue indicators. Same-value deliveries rearm the shared 2s feedback lifetime;
expiry does not mutate authored positions. Evidence: `build/qt-frontend-modulation-20261028/`.

## Open: sample-to-mesh growth ignores a refused library add

The guide mutation caller audit found `Multisample::ensureSampleHasMeshLayer()`
can keep attempting growth when `MeshLibrary::addLayer()` refuses a malformed
non-guide group. This malformed-input path is deferred; native admission rejects
those groups. Add refusal must terminate growth without fabricating a sample
layer. Found 2026-10-27 while closing introduced guide-mutation regressions.

## Resolved: introduced Qt-session guide mutation regressions (2026-10-27)

The shared-loading cut initially failed to propagate refused guide adds, invalidated
unrelated prepared tables, and retained rejected persistence after a valid mesh
replacement. Library-owned per-slot stamps, explicit replacement metadata reset,
and propagated add refusal now address those three sequences. Focused tests use
the actual panel button/selector, saved reload, unaffected peer tables and scoped
borrow/rebind exclusion. Independent source re-review found no remaining blocker.

Initial evidence remains at `build/resume-20261026/*-initial.log`. The native-load
assertion wrongly treated absent morph fields as zero; it now checks the real model
fallback. The decoded move test now checks consumability rather than assuming JUCE
var move-assignment empties its source. Focused native, codec and guide/envelope
checks pass in `build/qt-frontend-morph-20261027/verification-results.json`.
Unrelated sample-growth refusal and frontend gaps remain separately open above;
this does not certify every backend path.

## Fixed: Cycle v1 oscillator persistence reads stale queued display values

On 2026-10-25, preparation for normalized oscillator document ownership reproduced
an existing command/display race: queue Volume `0.23` through ParameterGroup;
DSP and the command cache immediately receive it while the visible slider is
still `0.5`. Both oscillator JSON and XML save `0.5` before display delivery.
A subsequent sparse JSON `knobs:[{}]` also falls back to the visible `0.5` and
reapplies that old gain. The focused characterization in
`TestOscillatorTargets.cpp` verifies the physical gain, cache, display, both save
formats, sparse restore and queued flush. All three oscillator-target cases pass
without runtime assertions (`build/oscillator-queue-characterization.log`).

Status: fixed on 2026-10-25 by CycleOscillatorDocument, following the user's
explicit model-value authority decision. JSON/XML read/save and sparse fallback
use owner values while views can remain queued. Raw-command sparse fallbacks,
peer-view notifications and no-controller sample-length supersession have complete
sequence coverage. Canonical owner/projection suites pass 13 / 17,206 and
20 / 38,524; ordinary frozen audio/state remains exact. Evidence under
`build/oscillator-document-implementation/review-fixes/`. No hidden display-
acknowledgement contract or legacy stale-save guarantee is retained.

## Open: production-bootstrap proof aborts or hangs during X11/GL context creation

On 2026-10-25, the preparation proof constructed the actual MainAppWindow and
Initializer, captured production bootstrap, supplied genuine CC1 and announced the
host rate/block. Showing the window then hung or aborted before any preset load
or activation drain. At both 44.1/48 kHz, first runs exceeded a 60-second bound and
repeats aborted with `xcb_io.c:641: _XReply` / assertion
`!xcb_xlib_threads_sequence_lost`. Stacks include NVIDIA GLX,
`glXCreateNewContext`, JUCE render-thread initialization and main-thread XSync.

Artifacts: `build/preset-preparation-owner-cut-20261025/readiness.json` and
`model-blocked-final/provenance.json`; representative stack/log under
`model-blocked-final/model-44100-repeat/launch.log`. Four uncommanded bootstrap
snapshots match exactly, but no load/audio completion is claimed. Status: proof-host Xlib omission fixed and verified. The JUCE application factory
is not installed by Catch; this SDK calls XInitThreads only for standalone identity.
The proof now calls it before any GUI/XOpenDisplay and retains the library through
teardown. Eight fresh 44.1/48 kHz captures prove initialization order, show the real
GL window and no longer abort/time out. They then stop during first dispatch at
`VisualDsp.cpp:74`, `calcSpectrogram input postEnvCols` NaN assertion, before the
real queued openFile callback. Full preparation/audio proof remains blocked by
that separately known production assertion. New evidence:
`build/preset-preparation-xlib-cut-20261025/readiness.json` and
`model-startup-order/model-44100-first/launch.log`. No GL disabling, assertion
suppression, debugger continuation or substitute application was used.

A separate synchronous-command proof now calls the actual FileManager API before
first dispatch after normal window setup. All eight model/audio fresh/repeat runs
complete real loads/activations and teardown without assertions or NaNs; this
isolates that API's protocol and does **not** repair or revalidate the naturally
scheduled startup. Evidence: `build/preset-preparation-command-cut-20261025/`.

## Open: preparation command captures intermittently report NaN surface grids

On 2026-10-25, two final synchronous command-profile runs after the preparation
extraction logged `Panel3D::drawSurface grid contains NaN` for Spectrum3D and
Waveform3D. The messages were absent from the initial frozen command-before runs.
All compared model/work/phase/audio records remain exact and there are no JUCE
assertions in those runs, but that is not NaN-clean UI evidence. Source changes
preserve the original domain ordering and no render algorithm was changed;
attribution to extraction versus existing render/load timing is unresolved.

Artifacts: `build/preset-preparation-extraction-20261025/diagnostics.json` and
its final model/audio launch logs. A bounded replay of the sealed before binary subsequently reproduces grid NaNs
in **4/8** runs; the final extracted profile also reports them in **4/8**, including
one Spectrum3D col=0/row=6/493×169 variant not seen in that old replay. This proves
old-path occurrence, not timing causality or equivalence of every diagnostic.
Evidence: `build/preset-preparation-proof-review-20261025/diagnostics-final.json`.
Do not overwrite matrices, suppress messages or certify whole-window rendering
from the semantic comparison. Status: open investigation, separate from the
deterministic scheduled-startup NaN.

## Open: shared Panel tests report Linux message teardown assertions

On 2026-10-24, viewport extraction's broader shared test filter passed its
assertions but logged `JUCE Assertion failure in juce_Messaging_linux.cpp:175`
and X11 teardown leak messages. Existing `[panel]` tests reproduce when isolated;
the dedicated new `[viewport-geometry]` suite is assertion-clean (11 cases /
983,378 assertions). Artifacts: `build/viewport-geometry-proof/shared-final.log`
and `build/viewport-geometry-proof/panel-isolation.log`. Status: open; inspect
GUI/event-loop lifetime in the shared test fixtures. Attribution to the new
numeric extraction is not established, and no unrelated teardown logic was
changed to suppress it.

## Open: hosted V2 Trimesh collision fixture does not select its initial point

On 2026-10-23, N6 scalar-extraction regression checking found
`Hosted Trimesh 2D point drag stops before the next line` failing at
`TestTrimeshNodeDsp.cpp:2689`: expected `selected.size() == 1`, observed 0.
The rasterizer has at least four intercepts, but routed mouse move/down selects
none; the test never reaches its drag/scalar edit. Reproduces in isolation with
`DISPLAY=:1` from the V2 build directory as well as the broader collision run.
Logs: `build/n6-v2-final.log`, `build/n6-v2-selection-isolation.log`. The seven
focused scalar/gesture/curve-average tests pass. Status: open; attribution to
N6 or to a pre-existing display/input issue is not established. No unrelated
hosted selection code was changed to make the scalar milestone pass.

## Open: Cycle 1 selection resize assumes a prepared GL grab texture

On 2026-10-23, a callback regression fixture without a GL peer crashed on a
successful slider retry in `Interactor::resizeFinalBoxSelection`, dereferencing
`grabTex->rect` while the canvas had not initialized its textures. The stack is
in `build/vertex-property-invalid-gdb.log`. The nonfinite rejection and exact
prefix rollback assertions had already passed; the crash occurred in the
subsequent valid selection refresh. Domain callback tests now detach/restore the
absent-display canvas through its existing binding boundary; three cases / 790
assertions pass (`build/vertex-property-fixed.log`). Status: open pre-display
lifecycle assumption; no GL texture or interaction behavior was changed by N6.

## Fixed: graphic envelope morph sweeps render stale current coordinates

On 2026-10-22, user clarification separated audio target assignment from graphic
rendering. `VisualDsp::rasterizeEnv` assigned targets during Red/Blue sweeps and
rendered without resolving current coordinates; successive graphic targets could
therefore show the old section. Graphics now explicitly call `updateToTarget`
at their preparation boundary, write each sweep coordinate with `setValueDirect`,
and restore the saved parameter afterward. Shared `EnvRasterizer::updateValue`
and all audio smoothing/playback semantics remain unchanged.

`TestGraphicEnvelopeMorph.cpp` uses real scratch/volume presets, explicit-position
oracles, two successive targets, both sweep axes, both restoration modes and an
independent audio instance. The two graphic cases fail before the fix and pass
after; logs `build/graphic-envelope-before-tests.log` and
`build/graphic-envelope-tests.log`. Earlier immediate-audio-effect tests were
corrected to explicit consumer advancement rather than changing production to
satisfy an invalid endpoint assumption. The broader 31 legacy / 81 shared /
18 native-domain cases and Qt interaction CTest pass. Status: fixed.

## Open: legacy OpenGL layer lookup crashes during direct preset replacement

On 2026-10-22, a live envelope capture attempt exited with SIGSEGV before writing
its report or screenshots. The fixture opens `31BMI.cyc` after startup and then
would show scratch envelopes/move Blue. GDB reproduces on the OpenGL Renderer
thread in `Waveform3D::getLayerScratchChannel` at
`getCurrentProperties()->scratchChan`, called by Waveform2D/Panel2D painting.
Layer properties were null during document replacement. Artifacts:
`build/graphic-envelope-capture.json`, filtered
`build/graphic-envelope-capture.log`, and stack
`build/graphic-envelope-capture-crash.log`. The earlier startup VisualDsp NaN
assertion also appears. Status: open; inspect document-replacement/render
synchronization. Attribution to the current graphic-target fix is not
established; no unrelated lifecycle code was changed and this is not successful
visual-validation evidence.

## P1: Cycle v1 selected final-index layer removal leaves selection out of bounds

On 2026-10-22, N4 modulation UI sequence tests reproduced SIGSEGV in
`Spectrum3D::setIconHighlightImplicit` at `props->active` after removing layer 1
from a two-layer magnitude group. GDB: `build/modulation-layer-crash.log`;
fixture: `Magnitude and phase UI layer removal updates routing facts without
renumbering IDs`. `MeshLibrary::removeLayerKeepingOne` erased the slot without
constraining `group.current`, despite callers expecting a valid selection.
Addressed at the mutation boundary by constraining selection to the retained
range before removal listeners run. Focused reruns pass magnitude, phase, time
and scratch UI deletion at indices 0/1 plus sole-layer replacement; a separate
listener test verifies post-erase size/selection and the original removed index.
Status: fixed.

## Open: legacy Linux matrix automation startup/shutdown findings during N4

On 2026-10-22, `cycle-agent-modmatrix-menu.json` completed all eight commands,
but its process exceeded 60 seconds and was killed by the tool timeout. The
matrix dialog/capture subsequently completed all three commands and exited 0,
but logged `JUCE Assertion failure in SingletonRepo.h:54` once, alongside the
already recorded startup `VisualDsp.cpp:72` NaN assertion. Filtered logs:
`build/modulation-menu.log`, `build/modulation-dialog.log`; full logs use `.raw`.
The conditional GDB rerun exited normally without reproducing the missing
singleton assertion (`build/modulation-dialog-missing-singleton.log`), so its
caller and relationship to N4 are not established. Matrix screenshot:
`build/modulation-matrix.png`. Status: open; do not claim assertion-clean legacy
launch/shutdown from semantic reports or exit 0 alone. The native Qt capture
exits cleanly and is not this legacy-runtime path.

## P1: Experimental Qt/JUCE VST3 teardown assertion and intermittent crash

On 2026-10-21, the isolated `experiments/qt-hosting` Linux/X11 experiment
passed native SDK AudioPluginHost input/WM close/shutdown, but repeated real
VST3 lifecycle loading remained unreliable. Earlier debugger evidence traces
`JUCE Assertion failure in juce_AsyncUpdater.cpp:67` through VST3 ScopedRunLoop,
GUI initializer shutdown, Desktop and MouseInputSource destruction; JUCE's
fallback message-thread identity changes after editor detachment are implicated.
Stack: `/tmp/qt-hosting-assert-gdb-1.log`. The final stress gate passed run 1,
then run 2 exited with SIGSEGV (-11) despite a native `passed` report. Artifacts:
`build/experiments/lifecycle-final/result.json` and `run-2/host.log`. Five
subsequent debugger runs exited normally, so the new crash has no captured
stack and must not be equated with the assertion. An earlier SIGFPE is also
not proved resolved. Status: open, blocking reliable plugin hosting; production
Cycle code and SDK sources are unchanged. See `qt-quick-plugin-hosting.md`.

## P3: Existing failures in the broad preview test filter

On 2026-12-24, `CycleV2_tests '*preview*,*Spectral layer*'` failed 8 of
106 cases. Relinking with NodePreviewRenderer from 89333f37 reproduced
the same 16 failed assertions in TestScalarSurfaceReference:66,
TestGraphPreviewExecutor:45/370/904, TestGraphAudioExecutor:1166,
TestInteractionComplexityParity:451, TestGraphSerializer:1172 and
TestTrimeshNodeDsp:2999.

## P3: Factory preset 24-h has no tags

Run `CycleV2_tests "Factory preset references resolve*"`. At revision
`002fe744`, `content/presets/24-h.cyclegraph` has an empty
`presetPresentation.tags` array, so the factory tag check fails. The
separate `[midi-import]` check passes.

## P3: Broad modulation bundle fixtures fail before transport startup

The 2026-11-04 initial-controller broad run fails in TestNodeCanvasAuthoring.cpp
(720, 764, 832), TestModulationSource.cpp (579), and
TestInteractionComplexityParity.cpp (451), while connecting modulation bundles.
These cases do not start MIDI transport and their graph/port production paths
are unchanged by the timestamp fix. Evidence: .context/initial-mod-tests.log.
Focused transport, pattern scheduling, seek and MIDI-control checks pass.

## P3: Broader editor tests fail in existing Trimesh Guide/vertex fixtures

The 2026-11-04 MIDI authoring broad check (`[editor],[editor-audition],[keyboard]`)
fails in TestNodeEditorHost.cpp:4128, 4157 and 4316: the vertex edit cannot begin,
Guide gain assignment fails, and the Guide attachment menu cannot open. These
fail before MIDI interaction and exercise unchanged Trimesh/Guide ownership.
Evidence: `.context/midi-focused-tests.log`. The focused MIDI authoring and
source-isolated audio reset checks are separate from these fixtures.

## P3: Selected-capture test assumes an older Baroque Flute probe source

The broader 2026-11-01 Spy refresh check reaches
TestDefaultOutputProbe.cpp:180, which expects `volumeMultiply`; the current
Baroque Flute probe targets `globalInput`. Full and selected data equality and
selected-node count pass before this hard-coded name assertion. This case uses
the user's currently modified factory preset. GraphAudioExecutor and the selected
capture/extraction path are unchanged by the refresh fixes. Evidence:
`.context/spy-refresh-broad-initial-tests.log` (initial broad run).

## Fixed: Root-note Spy refreshes flashed twice and pinned views stayed stale

On 2026-11-01, old/stengah, expanded and pinned probe2 Waveform, root note59→49:
`.context/spy-refresh-before.json` reports two expanded captures and two source
builds, with a zero-width displayed image during replacement. The key-scale edit
queued a delayed refresh after the synchronous note preview; that first preview
also used the old mapped configurations. The tray capture count stayed1.
One combined configuration/note refresh now produces one opened capture and
one pinned refresh. The waveform retains its completed image through replacement
and invalidates geometry by source identity. Committed sync/async publication
refreshes pinned views, including node edits and undo/redo. Expanded spectrum
capture sizes its time grid from the shared harmonic range and retains it until
FFT, eliminating the unrepresented upper bands. Regression:
`scripts/test_cycle_v2_spy_refresh.py`, `.context/spy-refresh-accepted.json`.

The new waveform component unit test initially omitted ScopedJuceInitialiser_GUI,
leaving Desktop/Timer assertions at process shutdown. The harness now owns GUI
initialization explicitly; the accepted focused run exits cleanly.

## Fixed: Expanded waveform plot swallowed release-line input

On 2026-11-01, `cycle-v2-agent-spy-popup-controls.json` selected Waveform on
the default output Spy, restored the full view and pressed the release line
inside the plot. The routed target was `CycleV2TrimeshPanel3D` and
`probeDetailReleaseDragging` stayed false. The comparison host declined mesh
pointer-down but still intercepted it, preventing the canvas release handler.
The Spy popup now disables interception on the host plot and its ZoomPanel
container while preserving interactive scrollbars. Wheel/pinch continue through
the existing canvas forwarding; comparison cards retain their own click handlers.
The fixture verifies that release-line down/up starts and ends the Spy gesture.

## P2: Pinned comparison Spies remain stale after direct Guide edits

Confirmed in a native Cycle V2 socket session on 2026-10-22: open the reed
preset, select a wave reference, pin the output Spy and open the reed editor.
Change `reedOnsetPhase` point 1 through `editGuideCurve`. Audio capture changes,
but `comparison.captureCount` stays at 1 through the edit and its undo, even
with Live refresh selected. The existing comparison callback was reached by
Trimesh gestures, but not synchronous semantic edits or automation undo/redo.

The fix reuses that callback after the canonical synchronous refresh and
successful audio undo/redo. The workspace continues to suppress captures for a
hidden shelf. `cycle-v2-agent-live-guide-authoring.json` covers commit/undo/redo;
the raw trial and seeded audio proof are in `.context/sax-wave-comparison/`.

## P2: Collapsing a tone group hides the cable segment after its inline pan

On 2026-10-21, native review of the saxophone graph on exact app PID 27415
showed a cable descending from each collapsed tone group to its pan handle,
but the segment from that handle into the stereo Add disappeared. Reproduce
with `.context/sax-anchor-fit/texture-layout-collapsed.cyclegraph`, or open
`.context/sax-anchor-fit/texture-layout-expanded.cyclegraph` and collapse the
existing Left tone and Right tone groups. Each group contains magnitude,
phase and IFFT nodes; its inline `spectralLayer` pan remains outside the group.
The graph still compiles with no validation or compile issues. Expected: one
continuous visible route from the group through the pan into the Add.

Native evidence: `.context/sax-anchor-layout-collapsed.png`, compared with
`.context/sax-anchor-layout-expanded.png`; actual scene targets and document
state are in `.context/sax-layout-{collapsed,expanded}-{inspectPointerTargets,snapshotState}.json`.
The expanded view has all 21 node/pan/spy rectangles visible without overlap.

Source-based hypothesis: `NodeCanvasScene::build` only merges an incoming
IFFT-to-pan route when both edge endpoints are visible, while its separate
outgoing-pan skip still runs because the pan and Add are visible. The collapsed
upstream IFFT prevents the merge but does not prevent the skip. Relevant owners
are `NodeCanvasScene`'s `inlinePanRoute`/`inlinePanSceneEdge` handling and
`NodeGroupPresentation`'s boundary routing. Status: open; the saxophone presets
keep both groups expanded as the verified presentation workaround. No routing
or audio implementation was changed during this layout review.

## P3: Broad automation unit filter assumes a non-Static canvas mesh

On 2026-10-22, folder-only automation relocation verification reached "Canvas
automation inspection is semantic and side effect free" and failed its
`expanded:mesh.panel3D` lookup at TestNodeEditorHost.cpp:1709. The unchanged
fixture uses the factory's Static mesh while expecting a 3D host. The same
aggregate run later crashed while constructing another test's Guide resource;
test-order interference is not yet isolated. The moved production files were
verified identical apart from include paths. Evidence:
`.context/automation-folder-tests-including-canvas.log`.

## P2: Trimesh cursor unit test expects callbacks before render initialization

On 2026-10-22, the full suite reported the cursor assertion in "Trimesh panel
hosts use component cursors and delegated repaint". A narrow run also failed:
the 2D cursor request updates the inner input host, while the test inspects the
ZoomPanel wrapper. CurvePanelHost installs the delegated callbacks through its
render host context; component creation alone does not install them. The test
and these owners are unchanged from origin/master. Current status: baseline
initialization contract unresolved; no production change in live authoring.
Evidence: `.context/live-authoring-cursor-repro.log`,
`.context/live-authoring-full-tests.log`.

## Resolved: Trimesh drag unit fixture dereferenced an empty factory mesh

On 2026-10-22, the full suite and a narrow run crashed with SIGSEGV at
TestNodeEditorHost.cpp in "Trimesh drag keeps movement local and publishes one
commit snapshot". The test was unchanged from origin/master and assumed a
populated GraphNodeFactory model; origin/master's TrimeshNodeModelCodec creates
an empty mesh. The fixture now explicitly authors its populated mesh and checks
it is nonempty before accessing its first vertex. Its local-update, one-copy,
one-undo contracts remain intact. Before evidence:
`.context/live-authoring-drag-repro.log`. The updated fixture passes all 25
assertions in `.context/live-authoring-drag-fixed.log`; the separate cursor
initialization failure still prevents a green aggregate gate.

## Resolved: Pinned comparison Spies remain stale after direct Guide edits

The prior live Guide audit confirmed that addressed Guide commits changed audio
but left pinned comparison Spies stale, including through undo. Synchronous
semantic refresh and successful audio undo/redo now invoke the existing
comparison callback. Hidden shelves retain their no-capture behavior. Native
Guide and comparison fixtures protect the refresh sequence.

## P2: Failed create-and-assign Guide command leaves a new resource

Source review found that the combined Guide command creates its resource before
validating the attachment. Failure can leave an unpublished resource. Separate
create and assign socket operations avoid this path. Validate or roll back the
combined domain operation before exposing it as an atomic command.

## Resolved: Cube drags focus the Blue lock and draw its focus ring

On 2026-10-21, native Trimesh cube dragging showed a cyan outline around the
Blue lock. The cube mouse target did not accept focus, so JUCE climbed to the
controls parent and chose its first focusable child, the Blue lock. The host
regression reproduced `trimesh.link.blue` instead of `trimesh.morphSpace`.
The existing cube target now accepts focus. Native before/after held-drag
captures confirm that the lock ring disappears while both axes continue moving;
genuine lock focus and keyboard/link behavior remain covered by focused tests.
Evidence: `.context/cube-lock-{before,after}/cube-lock-during-drag.png`,
`.context/cube-lock-{before-tests,tests,after-native}.log`. Native fixed run:
`189238dc84d0`; five focused cases / 405 assertions pass.

## P2: Envelope overlay hover can retain the curve's native crosshair

On 2026-10-21, hovering Linear/Logarithmic over a Pitch or Scratch curve showed
its edit crosshair. These purposes intentionally disable logarithmic scaling,
but the tooltip did not explain that restriction. `showNativeCursorForPanel`
queued a native cursor update based only on the underlying panel's screen bounds;
overlay buttons lie inside those bounds. The callback now checks the actual
hit component and resolves an overlay's cursor instead of forcing the panel cursor. Scale buttons use a hand when
available and an arrow with an explanatory tooltip when disabled. The selected
underline is removed and response-curve SVGs replace ambiguous tiny grid bars.

## P2: Cube input fixes Yellow at zero and ignores visible faces

On 2026-10-21, Envelope's entire 3D diagram used its reduced rectangular
Red/Blue mapping, so dragging could not change Yellow. Trimesh's cube had no
input mapping. Shared MorphSpaceLayout now owns face hit-testing and inverse
projection. Editors latch one face and initial position on press, update only
that face's two axes, and retain their existing transaction owners. Three
focused cases / 416 assertions cover all faces, both editors, exact endpoints,
no initial jump, unchanged third coordinate, one Undo, and zero live graph/mesh
copies or model serialization. Native verification is recorded in the active
mesh dimensionality TDD.

## P2: Envelope marker actions target a hovered cube after leaving the curve

On 2026-10-21, native selection of the attack point followed by moving to Loop
left that point highlighted, but the marker action targeted the last hovered
release cube. Validation then removed the invalid loop, making the click appear
ineffective. The marker lookup used `currentVertex/currentCube` instead of the
stable selection used by the inspector and model publication. Status: resolved
by reusing `selectedEnvelopeCubeForModel()` for eligibility, state and toggles;
the duplicate hover-based scan is deleted. Native regression sequence
`envelope-markers` checks selection, pointer departure, both markers, publication
and full model restoration by Undo. Evidence: `.context/marker-overlay-native.log`.

## P2: Envelope surface rebuilds during dragging, uses centred colour data and omits zoom hosts

On 2026-10-21, Envelope editing visibly stalled while its morph surface rebuilt
48 cross-sections for every transient content revision in paint. Its shared E3
rasterizer emits HalfBipolar values (authored value minus 0.5), but the preview
passed these directly to a normalized scalar material. The curve editor mounted
its inner input host instead of its existing ZoomPanel; the software surface had
no zoom wrapper. Envelope also retained a keyboard morph hint after its axis
became inactive. Status: resolved. Surface preparation now follows the existing
editor transaction boundary; its columns use normalized amplitudes and mature
panel/zoom hosts. Framing also refreshes scrollbar ranges without extra slicing.
58 focused cases and native held curve/parameter/morph drags, exact one-rebuild
commit, Undo, zoom/pan and keyboard-focus transitions pass. Evidence:
`.context/envelope-surface-tests.log`, `envelope-surface-native.log`, native run
3e82760a206f and the surface-interaction fixture run 66f767096447.

## P2: Static spectral Trimesh loses harmonic partials

On 2026-10-21, switching a spectral Trimesh to Static removes its partial bars.
TrimeshGridRenderService returns zero columns for Static; TrimeshPanel2D's
existing partial painter consequently cannot obtain a column from the data
source. Prepare one equivalent zero-morph column without a drawable surface.
Status: resolved by one grid-equivalent spectral column at morph zero, without
making a drawable surface. Magnitude/phase parity, guide refresh and fixed/pitch
sampling tests pass, as does the focused Static/3D/Undo fixture. Evidence:
`.context/shared-mesh-layout-tests.log`,
`shared-mesh-static-partials-ui-run.json` and `shared-mesh-static-partials.png`.

## P2: Modulation Triple split profiles hide Constant and MIDI CC controls

On 2026-10-20, UX review reproduced a missing Constant value control and MIDI
controller-number control in the expanded Modulation Triple. Add `modTriple`,
set `yellowSource=constant` and `envelopeYellowSource=midiCC`, then open its
editor. Both source menus render, but their associated value controls are absent.
The exported editor state confirms Constant 0.5 and controller 1 remain selected.

`ModulationSourceRow::resized()` spends each 161 px profile row on the 30 px axis
label and remaining 131 px source menu. The conditional control receives zero
remaining width. Reflow source-specific controls below their selector using the
shared compact property grammar and its usable-travel minimum; verify both
profiles and all conditional source types. Status: resolved by composing
NodePropertySliderRow below the source menu, with compact paired row heights.
Focused tests exercise both profiles and source types, multi-update drags,
keyboard editing and Undo; native Constant drag and CC numeric entry/Undo pass.
Current proof: `.context/inspector-usability-tests.log` and
`inspector-usability-native.log`. Original review artifacts:
`.context/ux-review-modulation-conditional.png`,
`.context/ux-review-modulation-controls.json`, and
`.context/ux-modulation-review.log`.

## Resolved: Vertex property values missed first native hover

On 2026-10-20, the inspector feedback follow-up passed synthetic enter events
but failed its first real macOS hover assertion. The OpenGL-attached peer can
miss mouse-enter notifications, as previously observed for morph shortcut help.
The shared PropertyHoverTracker reconciles pointer position using a 30 Hz JUCE
Timer for visible editors in the foreground process. Trimesh and Envelope reuse
it; drag events retain their original owners. A fresh native run confirms both
editors display values before any property click. Artifacts:
`.context/inspector-usability-native-hover-failure.log` and
`.context/inspector-usability-native.log`. Status: resolved.

## P3: Native verification intermittently fails exact-PID foreground activation

On 2026-10-20, the first vertex-slider native review stopped before dispatching
Cmd-Z: `launch_cycle_app --focus 92424` reported that the PID did not become
frontmost. Mode clicks and the preceding vertex drag succeeded. A fresh complete
run passed all modes, endpoint/intermediate drags and Undo at both window sizes.
No product crash was observed. Status: intermittent automation activation;
retain exact-PID ownership and foreground leases. Artifacts:
`.context/vertex-travel-native-focus-failure.log` and
`.context/vertex-travel-native.log`.

## P3: Collapsed-group cable takes an excessive detour above upper-row nodes

On 2026-10-20, the native group-card acceptance screenshot showed a large purple
arch across the upper canvas for `fft.phase -> phaseOp1.left`. Reproduce by
opening `cycle-v2/content/presets/old/accoustic.cyclegraph`, grouping `voice`,
`morph` and `fft` without moving them, then collapsing the group at fit zoom
(recorded viewport 1728 × 962, zoom approximately 0.4742). The cable starts at
the compact group boundary and bows above the magnitude previews before entering
the phase Add node. Expected: readable obstacle avoidance near the obstructing
nodes, without such a large excursion into otherwise clear canvas.

Evidence from the completed native run: `.context/group-information-native.png`,
`.context/cable-routing-triage.json`, and the preserved expanded graph
`.context/pr3-capabilities/.context/native-group-saved.cyclegraph` (collapse its
existing group). The graph still has 24 nodes and 22 edges with successful
compilation and no validation/compile issues. No new GUI run was performed for
this logging-only triage.

Source-based hypothesis: `NodeCanvasScene::routeObstructedCables` detects the
direct curve crossing `timeLayer1`, then `corridorTop` includes every visible
node overlapping the entire horizontal span, including the much higher
`magnitudeLayer1`. `cableDetourPath` consequently creates an oversized cubic.
This is consistent with the existing limited row-routing heuristic in
`cycle-v2-cable-routing.md`; it is not yet an isolated root-cause proof or
evidence that the information-card change introduced the behavior. Status:
open; compare expanded/collapsed routes and constrain the detour to relevant
obstacles while preserving shared painting/hit-test geometry.

## Resolved: Information-card text lost style and clipped its last line

On 2026-10-20, the group-card app-render regression showed default black text
because font/colour were applied to an empty JUCE AttributedString before text
was appended. A long note also exposed a partial final line and malformed raw
UTF-8 continuation glyphs in the card and existing console. The card now appends
text with its 14-pixel font/palette colour, clips at complete TextLayout line
bounds, and constructs the continuation through JUCE Unicode conversion; the
console uses the same conversion. Glyph-style/eight-line geometry regressions
pass in the 21-case annotation group (588 assertions). Final app-render proof is
`.context/group-information-{normal,long,narrow}.png` in the group-cards worktree.
Native delivery remains separately pending the locked Mac session; no native
claim is inferred from these app renders.

## Resolved: Shipped graph fixtures drifted from canonical serialization

On 2026-10-20, the merged authoring-tools run stopped in "Every shipped graph
is canonical JSON and compiles" at `african-horn.cyclegraph`: one canvas Y
coordinate spelled `422.12049` canonicalized to `422.12048` after float decoding.
The subsequent fixture audit found missing `unisonWidthLayoutVersion` markers
in `alto-sax`, `baroque-flute`, and resources `default`, `fft-sawtooth`,
`with-spies`; the three resources also omitted their existing default
`phaseMode: absolute` fields. Four small `baroque-flute` phase literals needed
canonical scientific notation without changing their numeric values.
Minimal content-only repairs preserve every previously decoded graph/model
value and file layout. The existing GraphMigrator loads and validates all seven
fixtures and emits byte-identical output on the next pass. No test or synthesis
behavior was changed. Evidence: `.context/canonical-content-check/repaired-results.json`
in the exemplar worktree; original test log `.context/merged-next-wave-tests.log`
in the group worktree. Current status: resolved.

## Resolved: Envelope equality depended on allocation order

On 2026-10-20, strict candidate-authoring compatibility tests independently
loaded `electric-1.cyclegraph` / `volumeEnvelope1` twice and found unequal models
with identical loop/sustain membership. `EnvelopeMesh::equals` compared unsorted
logical-cube-index vectors produced by pointer-ordered sets, causing spurious
same-revision model conflicts. The canonical equality owner now sorts the index
vectors. A direct independent-decode/membership regression and all-factory model
comparison pass (`.context/semantic-tests-final.log` in the PR4 worktree; 35 cases,
9078 assertions). No UI overlay or persistence-reader change was used.

## Resolved: Explanation editor test omitted GUI initialization

On 2026-10-20, the combined authoring-tools test run passed its assertions but
printed Component/Timer assertions and GUI singleton leaks. The new editor
draft test constructed JUCE components without `ScopedJuceInitialiser_GUI`.
The test now initializes and shuts down JUCE around its component lifetime.
The seven explanation cases now pass with no JUCE assertions or leak warnings
(`.context/explanation-gui-lifetime-tests.log`). This was a test-harness defect;
native app editing passed independently. Repro log:
`.context/integration-tests.log` in the parent workspace.

## P2: Preset sidebar overlaps expanded Spy detail

On 2026-10-19, open Stengah at 1400 × 950 with the Presets sidebar visible,
then double-click `spy:probe`. The sidebar paints over the left portion of
the expanded heatmap (sidebar ends at x=289; the heatmap starts behind it).
The detail itself renders correctly. Reproduced while verifying raw surface
recipe 21; no Spy layout code changed. App-side capture:
`.context/icy-hot-raw-canvas.png`; passing fixture/report:
`scripts/fixtures/cycle-v2-agent-raw-surface.json`, `.context/icy-hot-raw-report.json`.
Status: open; detail/sidebar overlay visibility needs coordinated ownership.

## Resolved: Morph shortcut help required clicks before hover

On 2026-10-19, the morph shortcut card failed on a fresh native hover and began
working only after mouse clicks. The helper used a zero-delay JUCE
`TooltipWindow`, but that class still polls every 123 ms, suppresses display at
the last mouse-down position, and retains post-dismissal state. Cycle V2 also
had multiple tooltip windows listening over the same editor area, while its
synthetic pointer fixture bypassed the real `MouseInputSource` entirely.

The shortcut card now uses native component enter/exit events with a passive
JUCE `BubbleComponent` plus a target-local 60 Hz reconciliation timer for the
OpenGL-attached peer's missed entry event. The redundant Envelope-local tooltip
window was removed, and `NodeCanvas` remains the single owner of conventional
delayed tooltips. The broader findings and validation rules are recorded in
`docs/TDD/cycle-v2-hover-interaction-audit.md`. Status: resolved; native
pre-click hover and pointer-leave dismissal were verified from a fresh process.
Artifact: `.context/native-morph-hover-final-crop.png`.

## P2: Empty Trimesh test fixture dereferences its first vertex

The 2026-10-23 interaction follow-up seeds the selected-vertex and displayed-slice
fixtures explicitly: those checks require populated 3D geometry, while factory
nodes start Static/empty. The new shared cube test initially queried an unbound
Trimesh widget's render statistics during its Envelope case; LLDB identifies
`TrimeshWidget::panelRenderStatsForAutomation`, not editor binding, as the null
mesh access. Query statistics only for the active Trimesh resource. Evidence:
`.context/trimesh-interaction-regression/cube-crash-lldb.log`. This was a test
setup error, not a reproduced application failure.

On 2026-10-20, the focused `[trimesh],[envelope],[modulation]` run stopped at
`TestNodeEditorHost.cpp:4803`: the mesh-edit fixture calls `getVerts().front()`
on the factory's empty Trimesh model. `TrimeshNodeModelCodec::createDefault()`
already creates an empty mesh in the preceding commit. Tests that need authored
geometry must install an explicit mesh fixture before dereferencing vertices.
Artifact: `.context/dimensions-tests.log`.

The 2026-10-20 property-layout follow-up broad filter
`[nodes][trimesh],[editor][envelope],[mesh-dimensions],[property-controls]`
again crashed in `Trimesh node model preserves live mesh pointers for equivalent
publications` at its empty `getVerts().front()`. Earlier failures in the same
run were the obsolete lower-right-cube layout contract and a bridge fixture
expecting three columns from an empty model. The focused 45-case dimensionality,
property, guide and keyboard selection passes. Artifact:
`.context/morph-properties-tests-broad.log`. Status: existing fixture debt;
the broader run does not establish full-suite success.

## P2: Full CTest run has broad pre-existing Cycle V2 failures

On 2026-10-18, `ctest --test-dir build/tests -V` passed 1,267 of 1,353 tests
while contextual-keyboard work was under verification. The 86 unrelated
failures span previously recorded preset-fixture, Trimesh model/guide, graph
audio, and spectral-reference issues. Four cases ended in `SIGSEGV`, including
`A Trimesh vertex edit has a localized canonical JSON diff` and
`Trimesh node model preserves live mesh pointers for equivalent publications`.
The canonical-JSON case reproduces in isolation at
`TestGraphSerializer.cpp:652` (exit 139).
The four new `[keyboard]` cases pass within the focused 26-case keyboard suite
(454 assertions), and the 45-command UI fixture passes. Artifact:
`build/tests/Testing/Temporary/LastTest.log`; failed-case index:
`build/tests/Testing/Temporary/LastTestsFailed.log`. Status: open and unrelated;
continue tracking the existing broad-suite baseline separately.

## P3: Broad automation suites contain stale fixture expectations

On 2026-10-18, the coordinated Cycle 2 smoke suite passed 10 of 13 fixtures.
`graph-editing` could not connect `env2.env` to `waveMesh.scratch`, `pointer`
failed `expandedNodeId` assertions, and `ported-presets` expected controls and
graph counts absent after opening the saved graph. Report:
`.context/cycle-automation/cycle-v2/31b4903fc578/report.json`. The Cycle 1
suite passed 25 ordinary fixtures plus its expected-failure fixture; nine
fixtures requested archived preset names such as `calming-keys` and
`african-horn`. Report:
`.context/cycle-automation/cycle1/baed9339362f/report.json`. Status: open;
reconcile fixture expectations and preset names separately from coordinator
ownership.

## P2: Factory preset graph tests expect stale saved topology

On 2026-10-17, `[cycle-v2][graph][presets]` reported five failures in nine
cases: Baroque Flute, African Horn, Stengah, Astral, and Accoustic. The first
three assertions expect saved nodes or edges absent from their current preset
files; the latter two attempt to load non-V2 graph roots. The affected tests
and preset files were unchanged by the `origin/master` merge into
`cycle2/cable-management`. CTest reproduces the Stengah failure. Artifact:
`/tmp/merge-preset-tests.log`. Status: open; reconcile these test contracts
with the current factory preset set.

## P2: Direct full Cycle V2 test binary reports failures from repository root

On 2026-10-09, running `build/tests/cycle-v2/CycleV2_tests` directly from the
repository root during cable-routing verification reported 26 failures in 222
cases, including missing graph fixtures and a SIGSEGV at
`TestNodeEditorHost.cpp:4540`. The focused cable scene and cache filters passed.
Artifact: `/private/tmp/cycle-v2-cable-routing-suite.log`. Status: open;
reproduce through CTest before treating these as product regressions.

## P2: Linux headless Cycle V2 automation logs JUCE font assertions

On 2026-10-11, the focused Reverb kernel automation completed its semantic
commands on Ubuntu under `DISPLAY=:1`, but repeatedly logged
`JUCE Assertion failure in juce_Font.cpp:123`, `juce_Font.cpp:211`, and
`juce_SimpleShapedText.cpp:471` while rendering the UI. Artifact:
`/tmp/cycle-v2-reverb-kernel-logs.txt.raw`.

Addressed on 2026-10-18: a desktop launch reproduced 462 assertions each at
`juce_Font.cpp:123` and `:211`, plus 32 at `juce_SimpleShapedText.cpp:471`.
GDB traced the first null typeface to `Panel::createGuideCurveTags` requesting
`Verdana` from `TrimeshPanelEnvironment`; that family is not installed on
Ubuntu. The environment now uses the existing shared UI platform choice:
Verdana on Windows, Helvetica on macOS, Ubuntu on Linux. JUCE font discovery
and rendering remain unchanged. The focused `Shared panel fonts shape visible
guide and scale labels` CTest passes, and a rebuilt 15-second desktop launch
logs no JUCE assertions. Artifacts: `/tmp/cycle-v2-font-before.log`,
`/tmp/cycle-v2-font-gdb.log`, and `/tmp/cycle-v2-font-after.log`. Status: fixed.

Validation build caveat: this checkout's GCC 9 build fails in the unrelated
`GraphSerializer.cpp:441` floating-point `std::to_chars` call. A per-file
GCC 11 workaround produced a mixed-STL startup crash in `GraphSerializer::readJSON`
(`/tmp/cycle-v2-font-startup-crash.log`); discard that intermediate result.
Reconfiguring the local `build/standalone-debug` cache for GCC/G++ 11 and
rebuilding consistently resolves the crash. No tracked compiler configuration
or serializer source changed. Final validation: the app remained alive for
15 seconds with zero JUCE assertions; screenshot `/tmp/cycle-v2-font-after.png`.

## P2: Full native Trimesh smoke misses an amplitude rail click

On 2026-10-07, the full `trimesh` native edit smoke passed curve reshape,
point collision rejection, and the following point move. It then failed at
`scripts/test_cycle_v2_native_edit_smoke.py:1955`: an amplitude rail click
left the value at `0.558` instead of the requested `0.638`. The focused
`trimesh-curve-drag` and `trimesh-point-drag` sequences pass. The earlier
curve and point failures were inspection races; the smoke now waits for mesh
content as well as revision. Log: the runner's
`cycle-v2-native-edit-smoke.log` in its temporary directory. Status: open;
inspect the rail's native hit and settle sequence separately.

Related inspection evidence from 2026-10-21 axis-lock review: a one-shot
post-click or post-L read sometimes returned the previous control flag while
the ensuing capture showed the updated lock. The final native proof waits for
the changed flag within 500 ms without retrying input; it passes all lock and
reduced-diagram gestures. Evidence: `.context/axis-lock-native-final.log`, run
f1f8573cca9a. The amplitude-rail report above remains open.

## P2: Cycle 1 Organ4 preset crashes during visual DSP update

On 2026-10-07, a Cycle 1 `openPreset` automation run for
`cycle/content/presets/Organ4.cyc` crashed with `EXC_BAD_ACCESS` in
`EnvRasterizer::renderWaveformOnly` (`EnvRasterizer.cpp:212`). The stack runs
through `UnisonPhaseColumnRenderer::render`,
`VisualDsp::processFrequency`, and `VisualDsp::calcSpectrogram`.
Artifacts: `/private/tmp/cycle1-grid-organ-log.txt` and its `.ips` file.
Status: open. This occurred during a grid-timing investigation; no visual DSP
behavior was changed.

The same investigation's repeated BaroqueFlute morph-control fixture logged
`JUCE Assertion failure in EnvRasterizer.cpp:217` and
`EnvelopePlaybackEngine.cpp:263`, then did not produce its report within 20 s.
Artifact: `/private/tmp/cycle1-expanded-grid-edits-v2-log.txt.raw`. Status:
open; the earlier single-update timing run completed.

## P2: Native-input video fixture stalled before writing an agent report

On 2026-10-07, an empty-preset Time Trimesh fixture with a concurrent native
`cliclick` right click left the Cycle process alive but wrote no automation
report within 40 seconds. The window video is
`/private/tmp/empty-trimesh-native-video.mp4`; filtered and raw logs share its
stem. No assertion or crash appeared in the log, and the recording shows no
vertex addition. A normal scripted-pointer video fixture completed just before
this attempt. Status: open; isolate native click timing and automation-runner
progress before treating this recording as vertex-interaction evidence.

## P2: Trimesh native curve drag and broader test filter fail during editor investigation

On 2026-10-07, `scripts/test_cycle_v2_native_edit_smoke.py trimesh` stopped at
`scripts/test_cycle_v2_native_edit_smoke.py:1722`: the curve drag did not change
the mesh before the script reached its vertex-add step. The isolated
`Trimesh selection remains empty or explicit while morph position changes`
test also failed at `TestTrimeshNodeDsp.cpp:1470` (`model.selectVertex(selected)`
returned false). The broader `[cycle-v2][nodes][trimesh]` filter reported nine
failures and ended with SIGSEGV during the linked-vertex interaction test.
The later focused `trimesh-curve-drag` sequence passed after the smoke waited
for mesh content as well as revision. The broader Trimesh test-filter failures
remain open; capture an isolated baseline and distinguish fixture assumptions
from product regressions before changing mature interaction code.

## P2: Scratch cable deletion test keeps an unchanged zero spectral Spy preview

On 2026-10-07, `Deleting a scratch cable refreshes an observed spectral
Trimesh` failed at `TestNodeCanvasAuthoring.cpp:231`: the Spy preview values
were zero before and after removing the attachment. The untouched
`build/standalone-debug/cycle-v2/CycleV2_tests` binary fails at the same
assertion, so this predates the cable cascade repair. Logs:
`/tmp/cycle-v2-scratch-preview-baseline.log` and
`/tmp/cycle-v2-scratch-preview-test.log`. Status: open; investigate the
preview fixture and actual scratch effect separately.

## P2: Existing Trimesh editor tests fail in isolation

During the 2026-10-06 phase-velocity work, isolated reruns of `Clicking an
open Trimesh Guide selector dismisses its popup` failed at
`TestNodeEditorHost.cpp:3638` (`showTrimeshGuideAttachmentMenu` returned false),
and `Trimesh drag keeps movement local and publishes one commit snapshot`
crashed with SIGSEGV at `TestNodeEditorHost.cpp:4171`, before the gesture.
Neither test uses the new phase mode. Status: open; reproduce and diagnose
their fixture setup separately.

The 2026-10-07 focused `Hosted Trimesh point drag defers mesh replacement
across publications` test also initially failed before its drag because a
factory node with an empty default mesh produced zero intercepts
(`TestTrimeshNodeDsp.cpp:2145`). Its fixture now seeds the intended default
voice mesh; the hosted test and collision tests pass together (73 assertions).

## P3: Trimesh primary morph test has no selected vertex parameters

During the 2026-10-06 master merge, the focused
`Trimesh primary morph commits refresh graph presentation` test failed at
`TestNodeEditorHost.cpp:3497`: selected vertex index 2 returned zero parameters
where the test expects six. The isolated rerun had the same result; log:
`/private/tmp/cycle-v2-merge-trimesh-test.log`. Status: open; the failure
occurs before the morph gesture begins.

## P3: Astral realtime test references an absent factory fixture

On 2026-10-05, the broader realtime test filter failed at
`TestRealtimeGraphRenderer.cpp:67` because
`cycle-v2/content/presets/astral.cyclegraph` is absent. This is unrelated to
the MIDI scheduler change; the focused timestamp and cancellation tests pass.
Status: open; restore the fixture or update the test to a current preset.

## P2: Canvas navigation slows at high zoom

Reported 2026-10-02: when zoomed in a lot, navigating the Cycle V2 canvas
becomes sluggish. The zoom level, graph size, and affected pan input have not
yet been measured. Reproduce with canvas performance counters and compare
per-move work across zoom levels before changing rendering or interaction code.
Status: open.

## Resolved: Relative agent script path asserted in JUCE File

On 2026-10-01, a direct Cycle V2 automation launch passed a relative
`--agent-script` path and logged `JUCE Assertion failure in juce_File.cpp:219`
at `/private/tmp/cycle-v2-pattern-isolation-logs.txt`. JUCE requires an
absolute path in that constructor. The run was repeated with an absolute
script path at `/private/tmp/cycle-v2-pattern-isolation-logs-2.txt`; it passed
24/24 commands without the assertion. No product failure remains.
## P3: File assertion during Unison automation startup

On 2026-10-05, both recovered Unison gesture fixtures passed all 33 commands
but logged `JUCE Assertion failure in juce_File.cpp:219`. The Live run also
reported the already documented CoreMIDI startup assertion. The Guide gain
fixture passed all 20 commands without assertions. Logs:
`/private/tmp/salvage-unison-live.log` and
`/private/tmp/salvage-unison-release.log` (complete logs have `.raw` suffixes).
Status: open; the source of the File assertion has not been diagnosed.

## P2: Broader Trimesh tests retain a stale control-region expectation

The 2026-09-18 `CycleV2_tests '[trimesh]'` run passed the mapped pitch tests but
failed the control-region count (`28` versus `22`). The compact versus expanded
column equality (`96` versus `450`) was also stale after expanded pixel-width
sampling; its test now checks shared source data at their respective resolutions.
The control-region expectation remains open; log:
`/tmp/cycle-v2-trimesh-tests.txt`.

## Resolved P2: Mod Wheel release published duplicate graph/Spy updates

Reported 2026-09-17. While moving the MIDI keyboard Mod Wheel, the Spy appears
to refresh twice after release, suggesting two graph updates for one movement
or gesture commit. A graph update also appears to cancel a running audition
note. These are observations, not yet an established shared cause; the preview
audio failing to follow the wheel on `filter-saw-2` is tracked separately in
`docs/TDD/audio-bugs.md`.

Current status: focused On Release path resolved 2026-09-17. The Honerism 3
fixture reproduced two preview requests and a canceled held note before the
repair, then one asynchronous request/publication with the held note preserved.
The workspace now skips unchanged audio-plan copies and defers compatible plan
adoption until the current note ends. Live-mode commit deduplication remains in
`docs/TDD/cycle-v2-mod-wheel-refresh-audit.md` and the causal-policy cleanup.

## Resolved: Linux Acidic preset load could corrupt UI and envelope state

Loading the legacy `Acidic1.cyc` preset in the standalone Release app could
crash while the preset browser or post-load UI was settling. AddressSanitizer
found three independent lifetime errors on the load path: `GLPanelRenderer`
stored a pointer to a temporary render context, `SynthesizerVoice` retained
pointers into an envelope vector while that vector grew, and legacy document
loading left the shared envelope rasterizers bound to meshes destroyed by
`MeshLibrary` replacement.

The renderer now owns its active context value, envelope voice contexts reserve
their final capacity before pointers are retained, and `EnvelopeInter2D`
rebinding runs after every document load. The focused fixture
`scripts/fixtures/cycle-agent-acidic-preset-load.json` opens Acidic1, waits for
idle, and verifies the loaded document.

Status: resolved 2026-09-18. ASan direct load and fixture runs completed with no
sanitizer report; Release validation is recorded with the implementation
change.

## Open: Linux automation startup logs a JUCE absolute path assertion

The Acidic ASan fixture completed successfully but also logged
`JUCE Assertion failure in juce_File.cpp:219` during the initial automation
startup load. That assertion is JUCE's guard against constructing `File` from a
non-absolute path. It did not recur on the Acidic load itself and did not
produce a crash. Repro artifact: `/tmp/cycle-acidic-agent.log`.

Current status: open; identify the startup caller that passes the relative path
and use the existing context-aware JUCE path construction.

## P1: Empty trimesh vertex problem

Adding vertices to an empty trimesh node adds them at phase=0 regardless of where is clicked

## P1: the preset page overlays the trilinear mesh 2d editor

let's just hide it along with the rest of the elements that get hidden/dimmed on expand

## P2: Spy tiles remain muted compared with node previews

User clarified 2026-10-07 that the severe click dimming has been fixed, but
the Spy previews are still somewhat dim compared with regular node previews.
With `with-spies.cyclegraph`, a single click on `spy:probe` did not cause any
further brightness drop and left `probeDetailId` empty. Captures:
`/tmp/cycle-v2-spy-before-os.png`, `/tmp/cycle-v2-spy-click-os.png`.
Status: remaining appearance issue open. The current captures establish the
muted appearance but do not isolate whether it comes from probe data, domain
mapping, or tile compositing. Compare the same signal and domain in both views
before changing the shared surface renderer.

A same-grid role experiment on `with-spies.cyclegraph` did not change the
visible first Spy tile: its sampled mean RGB remained 0.1584 before and after,
while the source Trimesh node region measured 0.2417. The experiment was
reverted. `NodePreviewRenderer` paints Trimesh nodes through their authoritative
model path, while Spies paint runtime traversal grids, so matching the runtime
role alone does not establish visual parity. A specific current graph and Spy
label would help isolate the remaining case.

## Resolved: The 'out' Spy cannot be expanded

Checked 2026-10-07 on the default graph. Double-clicking
`spy:default-output` opened `probeDetailId=default-output`; double-clicking
the detail closed it. Status: no longer reproducible.

## P3: vertex selection rect doesn't have appropriate hover cursors on edges or center

## P2: Spy node preview content often doesn't agree with its expanded content

## P3: envelope nodes with a component curve do not render that componetn curve on preset load until expanded

## P2: envelope component curves with randomness do not get randomness reseeded based on unison voice

## P2: a graph update causes the playing audio note to stop

## P3: Cycle2's expanded 'out' spy node at C1 takes about 20x longer to render than Cycle 1's comparable DSP grids

## P2: Moving the view-axis' morph slider on trimesh invalidates and repaints the whole grid

But the grid content cannot change moving this slider - only the 2d editor should be updated.

##  P3: An 'empty' trimesh node starts with a default mesh.

## P3: Cycle 1 emits leaked-object assertions after preset-churn shutdown

The 2026-09-20 scalar-surface preset-churn fixture completed all seven
explicit preset loads, then emitted three `juce_LeakedObjectDetector.h:104`
assertions during application shutdown. No crash report was produced. Log:
`/private/tmp/cycle-surface-preset-churn-v1-logs.txt`.

Current status: open; the shutdown assertions are separate from
the repaired unison scratch-buffer overrun during preset rasterization.

## P1: Opening a graph can discard unsaved edits without confirmation

Context:

- Moving a node now publishes the normal dirty-document presentation, exposing
  the same unsaved state as other semantic graph edits.
- Opening another preset while the current graph is dirty replaces the document
  without a save/discard/cancel decision.
- This branch intentionally fixes dirty-state publication only; the document-open
  confirmation is separate window/document-lifecycle work.

Current status: open; prompt to save, discard, or cancel before replacing a dirty
graph, and clear the dirty state only after a successful save or confirmed
discard.

## P2: Intermittent CoreMIDI endpoint assertion during automation startup

Context:

- A sequential property-control fixture run on 2026-08-27 completed every
  Reverb command successfully but logged CoreMIDI error `580` and three JUCE
  assertions at `juce_CoreMidi_mac.mm:595` during application startup.
- The five adjacent Cycle V2 fixture launches did not report the assertion,
  and the issue was independent of property value formatting or slider paint.
- Original repro artifacts were
  `/private/tmp/cycle-v2-reverb-property-controls-precision-logs.txt` and its
  `.raw` companion.

Current status: open but not reproduced on 2026-09-06 across the native
Envelope smoke, focused Cycle V2 hover-help and Guide-dock launches, or five
consecutive launches of the Reverb property-control fixture. All five Reverb
runs completed with zero failed commands. Capture the initialized endpoint
names and launch sequence if it recurs before changing MIDI initialization or
teardown.

## P2: Broad native Trimesh sequence has intermittent late-step assertions

Context:

- Two native runs on 2026-09-11 completed the focused curve reshape and long
  point-drag checks, then failed at unrelated later steps: once when native
  delete did not reduce the vertex count, and once when graph-edge undo did not
  restore the expected edge count.
- The isolated `trimesh-point-drag` and `trimesh-curve-drag` native sequences
  both pass. No application assertion or crash was logged in these runs.
- The latest shared launch log is
  `/private/var/folders/zx/hdzf3v1s6vvdz7chbz40bbtc0000gn/T/cycle-v2-native-edit-smoke.log`.

Current status: open as broader native-fixture stability work; investigate the
delete targeting and graph-state polling independently of Trimesh drag pointer
lifetime.

## P2: Full Cycle V2 suite retains cross-test graph and Trimesh failures

Context:

- A full randomized `CycleV2_tests` run on 2026-09-12 completed the focused UI
  polish regressions, but reported 16 unrelated failures before a `SIGSEGV` in
  `Clicking an open Trimesh Guide selector dismisses its popup`.
- Other failures included graph compiler/validator connection expectations and
  an unavailable Impulse Response test stream. None of the failing paths
  overlap the segmented controls, Reverb preview profile, Envelope glyph, or
  Output meter presentation changed by the UI polish batch.
- The focused UI tests and native-size automation fixtures pass independently.

Current status: open; reproduce with the recorded Catch randomness seed
`3643743595` and isolate leaked shared Trimesh/graph fixture state before
changing the individual expectations.

Update 2026-09-12: another full run with seed `1137522538` reported 61
order-dependent failures and ended in `Signal probe detail resolves the
attached Voice Context key value` with `SIGSEGV`. Focused tests for Reverb,
node group movement, Trimesh selection/link highlighting, and cable hit routing
all pass independently; this remains an open suite-isolation defect.

Update 2026-09-12: the UI batch verification run with seed `4133085212`
reported three graph-fixture expectation failures, then the existing
`SingletonRepo.h:54` assertion and `SIGSEGV` in `Trimesh Panel3D reads
node-backed columns through lib data retriever`. The focused marquee and live
Reverb regressions pass independently; this remains the same open randomized
suite-isolation defect.

Update 2026-09-12: the focused `[cycle-v2][nodes][trimesh]` group reached a
`SingletonRepo.h:54` assertion and `SIGSEGV` in `Trimesh Panel3D reads
node-backed columns through lib data retriever` (seed `1390489111`). The same
case also fails in isolation before exercising the morph-selection correction.
The new morph-selection, disabled-control, and pointer-interaction cases pass
independently; this remains open as shared test setup/lifetime work.

Update 2026-09-27: seed `3643743595` completed without a crash, with 39 failed
test cases and 41 failed assertions. Most failures now reference archived
factory presets or stale fixture topology; current focused causal and shipped
canonical-graph groups pass. Log: `/tmp/cycle-v2-seed-3643743595.log`.

## P3: Parallel macOS automation launches contend for CoreMIDI

Context:

- Launching two Cycle V2 automation fixtures concurrently produced CoreMIDI
  error 580 and JUCE assertions at `juce_CoreMidi_mac.mm:595`.
- Both fixtures completed their assertions; sequential launches do not report
  the error.

Current status: open harness constraint; serialize native app fixtures on macOS
unless the audio/MIDI device layer is explicitly disabled for automation.

## P2: Loading Cello emits runaway Intercept dangling-deletion assertions

Context:

- A focused Cycle 1 automation run opening `Cello.cyc` reached
  `Document::open returned`, then emitted repeated `*** Dangling pointer
  deletion! Class: Intercept` and `juce_LeakedObjectDetector.h:80` assertions.
- The assertion stream prevented the agent report from completing within 20
  seconds and grew to hundreds of megabytes before the launched process was
  stopped.
- Repro artifacts are `/private/tmp/cycle-agent-cello-red-guide-logs.txt` and
  `/private/tmp/cycle-agent-cello-red-guide-logs.txt.raw`.

Current status: open; inspect rasterizer snapshot/intercept ownership while
replacing a loaded mesh. This is separate from the repaired Visual DSP
render-only primary-axis selection.

## P3: Native authoring smoke inserts a global Delay into the voice graph

Context:

- The 2026-09-13 `authoring` native smoke creates a Delay from the FX palette
  and inserts it between `waveMesh` and `fft` in the per-voice oscillator path.
- The gesture succeeds, but graph validation correctly reports that the global
  Delay is neither reachable from Global Input nor connected to Output, so the
  fixture's `compileSucceeded` assertion fails.
- This is independent of explicit Trimesh signal types and single Voice Context
  inference; the focused Trimesh semantic fixture passes.

Current status: resolved 2026-10-19. The native authoring smoke inserts Delay
between Global Input and Waveshaper, a legal global signal path. The focused
`authoring` sequence passes with graph compilation enabled.

## P3: Archived preset tests still target moved fixtures

Context:

- On 2026-09-17, a full Cycle V2 CTest run passed 1040/1076 tests and failed
  36, predominantly tests still naming root preset files or old Baroque and
  Stengah fixture contents after legacy presets were archived. Examples:
  `Prepared oscillator preset matrix...` cannot load its preset. This is
  distinct from the editor UI repairs, whose focused tests pass.

Current status: open; reconcile test paths and semantic expectations against
the canonical preset set rather than weakening the assertions.

- On 2026-09-18, `cycle-v2-agent-spy-detail.json` opened the probe detail on
  archived `old/stengah.cyclegraph`, but its `probeDetailRows` assertion
  expected 129 and observed 256. The capture-path extraction's focused tests
  passed. Report: `/private/tmp/causal-probe-extract-native.json`. Keep the
  fixture assertion until the intended archived graph and resolution contract
  are reconciled.
## P3: Primary-morph editor test still assumes a populated new Trimesh

Context:

- On 2026-09-30, the focused `Trimesh primary morph commits refresh graph
  presentation` case failed before its gesture assertions because it selects
  vertex 2 from a newly created Trimesh, whose correct default is now empty.
- The live primary- and non-primary-morph gesture cases pass independently.

Current status: open fixture maintenance; explicitly author the mesh topology
needed by the selection-preservation assertions rather than restoring implicit
content to newly added Trimesh nodes.

## P3: Opening an Envelope editor marks the document dirty

The 2026-09-17 `cycle-v2-agent-envelope-link-toggle.json` run opens the saved
`old/vox-1.cyclegraph` clean, but `documentDirty` is already true immediately
after opening the expanded pitch Envelope, before any link click. The focused
link fixture therefore checks session state and reopen behavior, not dirty
state. Report: `/private/tmp/cycle-v2-envelope-link-session2`.

Current status: open; distinguish selection/editor-state publication from a
durable document edit. Envelope link toggles themselves remain session-only.

Incidental 2026-10-24 hosted-test setup failure: the new Envelope selection
fixture accessed null `Panel::grabTex` in `Interactor::resizeFinalBoxSelection`
(`Interactor.cpp:949`) before graphics initialization; its initial pointer also
fell above the fitted viewport. LLDB evidence is in
`.context/envelope-interaction-regression/focused-tests-crash-lldb.log`. The
actual-app selection fixture passes. Keep texture-dependent enclosed-selection
checks in the actual/native app, and hosted pointer checks inside the viewport;
this was not an observed production crash.

The same follow-up's prepared-surface tests also caught `Mesh.cpp:186` assertions
and empty scalar/rail data when plain `Mesh` tried to read an `EnvelopeMesh` XML
container. The surface now preserves the source mesh type through the mature
copy path. Numerical full-range and source-replacement tests retain coverage;
see `cycle-v2-envelope-interaction-feedback.md`.

## P3: With-spies Trimesh morph fixture expects a value absent after load

On 2026-09-18, `cycle-v2-agent-trimesh-morph-selection.json` failed its undo
assertion: it expected `waveMesh.yellow` to return to `0.317`, but the loaded
node reports `0` immediately after `openGraph`, before any editor action. The
source `with-spies.cyclegraph` contains `yellow: 0.317`. Diagnostic reports:
`/private/tmp/causal-morph-initial-report.json` and
`/private/tmp/causal-morph-diagnostic-report.json`.

Current status: open; inspect graph load or parameter normalization. The
fixture's undo value should not be changed until that discrepancy is resolved.

## P3: Reverb preview can remain changed after a second no-op gesture

On 2026-09-18, a diagnostic native sequence dragged Reverb size, committed,
undid, reopened the editor, then dragged damping. The second drag changed the
local spectrogram, but the durable Reverb parameters stayed at their initial
values and a subsequent undo left the changed preview visible. A separate
fresh-graph damping drag/commit/undo fixture passes. Report:
`/private/tmp/causal-reverb-kernel-size-damp.json`.

Current status: open; inspect gesture lifecycle and editor rebind after undo.

## P3: Trimesh expanded control-region count test expects an old layout

On 2026-09-18, the broad Trimesh node test filter passed 64 of 65 cases; one
assertion in `TestTrimeshNodeDsp.cpp` expected 22 control regions and observed
28. The focused vertex delta and guide-gain gesture tests passed. Log:
`/private/tmp/causal-trimesh-delta-tests.log`.

Current status: open; reconcile the control layout contract and its assertion.

## P3: Hosted Trimesh point-drag test retains two selected vertices

On 2026-09-22, the broad `[nodes][trimesh]` test filter failed in
`Hosted Trimesh point drag defers mesh replacement across publications`: the
post-gesture selection assertion expected one selected vertex and observed
two. This occurred while verifying the scalar-surface material; that change
does not touch Trimesh selection or graph publication. The focused surface
renderer test passed in the same build.

Current status: open; inspect selection reset across the hosted drag sequence.

## P3: Cycle 1 FileManager assertion during a mismatched automation launch

On 2026-09-18, the Cycle V2 guide-gain audit fixture was accidentally run
through the wrapper's default Cycle 1 app. The commands were unsupported and
the filtered log emitted `JUCE Assertion failure in FileManager.cpp:174`.
The same fixture passed when `CYCLE_APP_PATH` and `CYCLE_PROCESS_NAME` targeted
Cycle V2. The mismatched-run log was replaced by the successful rerun; use
the wrapper defaults with `/tmp/causal-trimesh-guide-audit.json` to reproduce.

Current status: open in Cycle 1; unrelated to the Cycle V2 gesture change.
It recurred during the 2026-09-20 scalar-surface visual audit because the saved
default preset name `ooh-aah` did not resolve before the fixture opened
`CalmingKeys`; the fixture itself completed and the OpenGL panel reported no
error. Log: `/private/tmp/cycle-scalar-v1-logs.txt`.
It also recurred during the 2026-09-29 Icy-hot program automation; both View menu
switches and GL validation passed afterward. Log: `/tmp/cycle-icy-hot.log`.


## P3: Organ graph load emits legacy Curve endpoint assertions

On 2026-09-20, opening `organ.cyclegraph` and the `timeLayer1` expanded
Trimesh editor emitted repeated `JUCE Assertion failure in Curve.cpp:56` and
`:57` messages. The automation commands completed, the shared OpenGL canvas
remained attached, and the expanded surface rendered. Log:
`/private/tmp/cycle-scalar-v2-expanded-logs.txt`.

Current status: open; unrelated to scalar-surface shader compilation or GL
resource lifetime.

## Resolved P1: Cycle 1 crashed displaying presets with more than ten unison voices

On 2026-12-24, double-clicking SnappySaw in Cycle VST3 crashed Amaranth DAW.
The 21:32:54 report and the isolated 21:35:50 reproduction both show
`EXC_BAD_ACCESS` in the main-thread spectrogram refresh at
`UnisonPhaseColumnRenderer.h:144` (Cycle build 4792). Five earlier Cycle
reports on 2026-09-29 and 2026-09-30 had similar stacks, with unknown presets.

SnappySaw has 12 individual voices. The renderer wrote each voice's phase
and gain into arrays sized for the group slider's maximum of 10. Both views
now use the actual voice count in the existing render allocation. All ten
factory presets with 11–36 individual voices loaded in the release DAW and
standalone Cycle. The editor-open check in `daw/tests/TestPluginHost.cpp`
switches between SnappySaw, AngryLead and Plucked, then back to SnappySaw.

## DAW test harness quit timeout

On 2026-12-24 the disposable debug host remained in its event loop for
15 seconds after the old unchecked quit request. An empty host also
timed out after three seconds. The checked quit command used by the new
fixture returned a successful reply and a clean process exit.

## P3: Direct Cycle V2 agent launch with a relative script path asserted

On 2026-10-04, launching the Cycle V2 executable directly with a relative
`--agent-script` path emitted `JUCE Assertion failure in juce_File.cpp:219` and
exited with code 134 after leaked-object assertions. This occurred while
capturing the sidebar tag cloud; a LaunchServices run through
`scripts/run_cycle_v2_agent.sh` with an absolute fixture path passed all
commands. The direct invocation's stdout was not saved. Current status:
open as a direct-launch harness issue; the product UI capture and tests pass.

## P2: Broad Cycle V2 Trimesh test selection fails in model and guide tests

On 2026-10-08, `CycleV2_tests '[cycle-v2][nodes][trimesh]' --reporter compact`
reported a selected-vertex value mismatch at `TestTrimeshNodeDsp.cpp:1984`
(`0.32` versus `0.88`), zero guide attachment targets at line 2069, then a
`SIGSEGV` in the live-mesh-pointer test at line 2007. The four focused panel
viewport, host, cursor, and box-selection tests passed individually. Current
status: open; the broad failures occur in model/guide paths outside the
frequency viewport change.

## P3: Unipolar magnitude heatmap edge-pixel assertion

On 2026-10-08, `CycleV2_tests` case "Magnitude mesh heatmaps consume the full
unipolar colour scale" failed reproducibly at columns 1, 3, and 4, row 1
(`TestNodePreviewProcessor.cpp:397`). The generated pixel differs from a
per-pixel reference built with `mapGridToDisplay` and `derivativesAt`. The
unipolar material and value mapping were untouched by the concurrent bipolar
palette change. Current status: open; reconcile the heatmap's actual mapping
and derivative sampling with this reference assertion.

The 2026-10-25 reference-spectrum check again failed the same three magnitude
edge pixels and the phase heatmap's midpoint pixel (`TestNodePreviewProcessor`
line 462). Both cases exercise mesh mapping, which is unchanged in this slice.
The broad `[reference],[spectral]` selection also reports the previously recorded
empty-model column-count/pitch/guide expectations. Evidence:
`.context/reference-spectrum-tests.log` (46 of 58 cases pass). The targeted
reference and raw signal-mapping checks pass; this is not a full-suite pass.

## P3: Legacy Stengah Spy cards overlap

On 2026-10-09, opening `cycle-v2/content/presets/old/stengah.cyclegraph`
placed `probe` and `default-output` Spy cards at almost identical bounds near
`(1043, 607)` in a 1728 × 962 canvas. A double-click targeted at `spy:probe`
opened the output Spy because it was painted on top. The automation report is
`/private/tmp/cycle-v2-spy-detail-regression2-report.json`. Current status:
open; assign a non-overlapping fallback position when multiple cards derive
their placement from nearby cable anchors.

## P3: Phase-velocity agent fixture has no source preset

On 2026-10-09, `cycle-v2-agent-phase-velocity-test-preset.json` failed its
first command because `cycle-v2/content/presets/phase-velocity-test.cyclegraph`
does not exist. The report is
`/private/tmp/cycle-v2-phase-velocity-regression-report.json`; later failures
are consequences of that missing graph. Current status: open; restore the
fixture graph or retire the agent fixture.

## P3: Reverb preview appears above its node

On 2026-10-09, opening `cycle-v2/content/presets/old/accoustic.cyclegraph`
showed a Reverb preview tile above the Reverb node in the OS compositor.
It occurs with no node group, as captured at
`/private/tmp/cycle-v2-global-ungrouped-os.png`, and remains visible when a
group containing Reverb collapses in
`/private/tmp/cycle-v2-global-group-collapsed.png`. Current status: open;
trace the preview's drawing bounds and invalidation independently of group
frame geometry.

## P3: CoreMIDI assertion during automated preset open

On 2026-10-11, the standalone Debug agent opened `astral-3.cyclegraph`
successfully, but the filtered launch log recorded `CoreMIDI error: 580 -
fffffed0` and three `JUCE Assertion failure in juce_CoreMidi_mac.mm:595`
messages. The run completed all commands and reported a compiled graph with
zero validation issues. Repro artifacts are
`/private/tmp/cycle-v2-astral3-fixed-report.json` and
`/private/tmp/cycle-v2-astral3-fixed-log.txt`. Current status: open; investigate
MIDI device initialization separately from preset loading.

## P3: Focused compact-node paint test needed JUCE GUI initialization (addressed)

On 2026-10-12, running the isolated zero-octave paint test produced JUCE
`Leaked objects detected` and `juce_Singleton.h:62` assertions at process exit
after the assertion itself passed. The test now uses
`ScopedJuceInitialiser_GUI`; rerunning the compact-editor test group passed
without shutdown assertions. Current status: addressed.

## Open: C1 spectral layer edits omit dirty marking (2026-10-31)

Source inspection during the Qt source-controls slice: `Spectrum3D::buttonClicked`
changes spectral enablement/mode and refreshes graphics/voices without the
`EditWatcher::setHaveEditedWithoutUndo(true)` used by Time-layer enablement.
No separate original-runtime repro was run. Classic remains open; native semantic
commands mark these persisted changes modified, retain the original no-undo policy,
and preserve unrelated history. This does not block frontend migration.

## Open: parallel cold tests can race on temporary homes (2026-10-31)

`ColdBootstrapProof::PrivateHome` reserves a directory with non-atomic
`getNonexistentChildFile("cycle-cold-bootstrap")` then creates/deletes it.
Concurrent native-model/core/shared test processes can choose the same path;
the source-controls broad model run failed `directory.createDirectory().wasOk()`
at `ColdBootstrapTestHome.h:21`. Free disk/inodes were sufficient. Evidence:
`build/source-layer-controls-all-model-temp-collision.log`. Verification isolates
that process with its own `TMPDIR`; the shared fixture's atomic reservation remains
open. No product source-control failure was observed.

### Open: intermittent scalar-surface resize capture mismatch

During source Pan/Range verification on Ubuntu/Qt 6.5.3, the unchanged scalar
rendering resize fixture reported maximum channel error 252 at (210,89), in
`build/source-parameters-all-rendering-first.log`. No scalar production files were
changed. The isolated case subsequently passed 58 assertions, and the serial full
rendering suite passed 94 cases (nine optional skips), 421180 assertions, with its
strict two-step threshold unchanged. Logs: `build/source-parameters-scalar-resize-isolated.log`
and `build/source-parameters-all-rendering-tests.log`; rerun images are under
`build/qt-source-parameters-integrated/scalar-resize` and `scalar-full`.

Status: unreproduced, not fixed. The capture helper waits for any queued frameSwapped
rather than identifying the requested resize frame; a stale swap/size is a diagnostic
lead, not an established cause. Preserve requested/window/capture dimensions and DPR
on another occurrence before changing the renderer or its parity threshold.

### Open: intermittent Preset Browser search availability in full Quick run

The first full source-control regression run passed 191/192 phases; browser navigation
(Return data row) failed with `Unavailable control: presetSearch` at
`cycle-qt/tests/tst_preset_browser.qml:37`. Details:
`build/qt-source-parameters-integrated/all-quick-first-detail.log`. The unchanged
browser fixture subsequently passed all nine phases in isolation
(`build/source-parameters-browser-isolated.log`). No browser production files changed.
Status: unreproduced; preserve window visibility, field enabled state, geometry and
preset-open activity on recurrence. The serial full rerun passed all 192 phases in
188.94 seconds (`build/source-parameters-all-quick-tests.log`) with the availability
assertion unchanged. Its root cause remains unresolved.

### Addressed: event-system lifetime in the mixed Curve overlap proof

Migrating `TestColdBootstrapOverlap.cpp` from the removed session renderer to real
shared graphic sources exposed `JUCE Assertion failure in juce_Timer.cpp:376` and
`:99` in `build/source-parameters-original-focused-tests-first.log`: the proof opened
presets before an event-system lease and could retire its legacy harness while native
owners still lived. Each case now holds the normal application JUCE event lease through
all owner teardown orders. Curve-table and exact numeric restoration assertions remain.
The final eight focused C1 cases pass 6752 assertions with no Timer assertion;
`build/source-parameters-original-focused-tests.log`. No production timer change.

### Addressed: source removal can retain a deleted authored binding

C1 source removal used the reset-last boolean as its only forced selector refresh.
Removing a selected nonfinal row can keep the current integer unchanged while deleting
its mesh, so SelectorPanel::refresh(false) skipped the original layerChanged rebind.
SourceLayerMembership now checks the authoritative selected-slot identity and forces
the original C1 callback when that binding changes. It clears affected authored selected
vertices before destruction, with the short model gate released before publication.

### Addressed: native amplitude history retained removed vertex pointers

Completed amplitude actions retained raw Vertex pointers across source erase/reset or
replacement. Their isApplied/live/replay access now resolves a captured durable slot,
vertex index and expected pointer before dereferencing. Rejected old actions preserve
unrelated scalar history. The new retired-target fixtures pass 154 assertions in two
cases, including real erase/reset/replacement and mixed Delay history.

### Open: intermittent native post-envelope NaN during bulk model regression

The combined source-membership/amplitude run passes 22 cases/31395 assertions but logs
`VisualDsp.cpp:32`, `calcSpectrogram input postEnvCols` NaN at column 5, row 460/512,
key 60, x=.161290 (`build/source-membership-focused-model-tests.log:1522`). The same
guard predates this slice in `build/source-parameters-all-model-tests.log:14688` and
`build/layer-selector-all-model-tests.log:1652`. Exact case/trigger remains unproven.
New normal membership models (3/28850 assertions), GUI (9 phases), and retired-target
fixtures (2/154) are clean in isolation. Existing unavailable-amplitude (1/135) is also
clean alone, so the tentative empty-Time signature does not establish attribution.
See `build/source-membership-isolated-{normal,retired}-tests.log` and
`build/source-membership-existing-empty-amplitude.log`. Status: unresolved intermittent
bulk NaN; no root-cause, fix or assertion-clean bulk claim. No DSP algorithm changed.

### Addressed: spectral reorder omitted persisted dirty notification

The original Spectrum3D mover dispatched SourceSpectrum3D even at boundaries but did
not mark a completed layer swap dirty. Both frontends now mark only Moved dirty; a
Boundary stays clean and retains the original explicit canonical refresh. The owning
completed-move result survives a later same-document selection redirect, while load
generation prevents dirtying a replacement document. A C1 callback regression verifies
cache-before-Selection order and one final client callback; no extra pre-swap raw update.
Evidence: `build/source-order-c1-callback-tests.log` and routed source-control proof.

The source-order bulk model run passes 287 cases/240907 assertions but still logs two
occurrences of the previously recorded intermittent post-envelope NaN. New focused
model/storage/original/C1/UI paths are clean. See `build/source-order-all-model-tests.log`;
this is further evidence for the existing open issue, not a new root-cause attribution.

## Open: full waveform pixels still include editing and coverage gaps

The new waterfall uses exact original numeric traces and original ordering/opacity, but
the unmasked production Epiano2 waveform crop is 88.37% within two channel steps and
90.14% within four (mean max-channel error 2.41). C1-only authored editing overlays and
remaining background/line-coverage differences are visible; their separate contribution
is not isolated. Do not describe the whole panel as 95–98% pixel matched. Continue the
authored interaction/overlay and final visual work; no original numeric contract or
image threshold was weakened. Evidence: `build/qt-waterfall-integrated/manifest.json`,
`waterfall-comparison.png`, `comparison-metrics.json`.

## Addressed: source chooser clipboard allocation and save destination

During the original source chooser extraction, MeshLibrary's two clipboard unique_ptr
buffers were found never allocated before Copy/Paste dereferenced them. SaveItem also
moved its meshFolder argument before deriving savePath from the moved-from argument,
which could put a source mesh outside its intended waveform/spectrum catalog. Both
normal command paths are corrected: initialize the existing typed
clipboard owner with destroy+delete cleanup and reuse its readiness; derive the Save
folder before any move and share the original naming/writer helper. Focused real-resource
Copy→mutate→Paste and Save→catalog reload proofs pass in the six shared source cases/721 assertions and six routed native phases. Evidence: `build/mesh-chooser-final-shared-tests.log` and `build/mesh-chooser-final-quick-tests.log`. These
are bounded prerequisites for the named chooser commands, not a file-recovery project.

## Addressed: Double deleted vertices still referenced by copied cubes

Mesh::twin discarded copied endpoints outside its transform window and transferred
their cubes with dangling pointers. Normal Square resources contain cyclic phase values
beyond one, and padded effect/guide meshes also expose this path. The shared owner now
transfers the complete copied vertex vector with its cubes. Existing window predicates
and phase formulas remain unchanged; this does not redefine global cyclic doubling.
Two focused real-resource cases pass 3603 assertions, including owned topology, metadata,
nonzero padding, one-copy complexity and exact interior raster values. Evidence:
`build/mesh-twin-tests.log`; regression `[twin]`.


### Preset Save failure/continuation and layout restoration (addressed)

The original writer deleted the destination before writing and returned no checked
result, while callers adopted metadata and cleared dirty/undo unconditionally. The
shared Document writer now stages in the destination directory, checks header/body/gzip
tail/output status, and replaces/adopts only after success. File contexts reject stale
forms and synchronous document replacement during serialization. Full Save completes
active native edits before reading the accepted model. Failures/cancel retain dirty
state/history and never continue a pending Open/Close. C1 Quit Yes previously coerced
the modal result to bool without saving; it now actually saves or cancels. Normalized
Save-as destinations receive exact-target overwrite approval. The original New Folder
Cancel returned Ok's result; it now returns zero and performs no filesystem action.

MainPanel's restored ratios previously updated cached fields without applying them to
the live PanelPairs. Both hosts now consume the same nine-ratio document section and
project one restoration. The direct XML reader's CV_SurfEnvDragger versus writer's
CV_EnvSpectDragger mismatch is preserved; normal legacy migration reads the writer key.
Proof: build/qt-preset-save-integrated/manifest.json and preset-save-final-* logs.

### Native Save browser invalid-directory fallback (open parity detail)

Valid typed paths, list navigation, Up and New Folder work. For invalid typed directory
input, the native browser reports the unavailable directory and keeps the current one.
The SDK's private FileBrowserComponent::updateSelectedPath walks to the nearest existing
parent. A shared extraction/adapter is needed to reproduce this edge; no copied QML
traversal or hidden JUCE component was introduced.


### Guide level controls omitted dirty notification (addressed)

Original GuideCurvePanel sliders changed durable GuideCurveRuntime levels without an
undo entry or dirty notification. Both hosts retain the original no-undo behavior and
now mark accepted changed levels untracked dirty. Original pointer realtime/deferred
Single-table phases, key-versus-wheel transport, no-inverse cancellation and square/
sqrt mapping remain. Target-pinned input rejects selection/load retirement, and queued
graphics retain the changed channel if selection changes before preparation.
Evidence: build/qt-guide-curve-integrated/ and build/guide-focused-* logs.

### Existing VisualDsp guard in broad native model verification (open)

The 307-case broad native model run passes but emits VisualDsp.cpp:32 twice, including
the known calcSpectrogram input postEnvCols NaN at column0/row148/key52. Focused Guide,
shared graphics, routed UI and document proofs are clean. Context/log:
build/guide-all-model-tests.log. This extends existing diagnostic evidence; no unrelated
DSP hardening was made a prerequisite to the visible Guide panel.

## Guide membership publication and queued refresh ordering (2026-11-01)

Addressed in the Qt Guide membership slice. C1 storage originally published a new
empty slot before Guide initialization, and an erase before reference/table repair.
The shared target-pinned factory/erase path now completes original domain work
before raw observers. Accepted changes retire held scalar input without an inverse
or final Single fill, and mark untracked dirty in both hosts. Selection listeners
run after C1 render/guide gates are released while audio exclusion is retained.

The first integrated regression exposed a suppressed source waveform refresh when
a removal changed the surviving selection. Source removals now retain their original
content refresh. Pending Guide channel identities use the existing removal-reference
rule, with ordered owning completion facts captured before raw callback delivery;
nested removals must not reverse these transformations or overwrite successor binding
intent. Saved MutedTrumpet and callback fixtures guard these cases. Evidence and final
verification: `build/qt-guide-membership-integrated/manifest.json`.

An incidental broad NoLegacyPresentation run passed ten checks and failed the old
CycleMorphDocument_tests entry because its executable is absent, with `Pass an nm
executable and an existing native-runtime binary`. This is an open local build-artifact
condition, not a failing symbol-boundary result. Log:
`build/guide-membership-final-boundaries.log`. The rebuilt CycleQt and native document
boundaries are independently checked in the slice's final verification.

## Guide chooser preview, popup and shutdown lifetime (2026-11-01)

Found during the Guide chooser slice. Qt mesh submenus each installed a modal
blocker, preventing pointer traversal from an open category to its sibling. The
shared menu now uses the root blocker only; the Guide routed flow traverses real
basic/vibrato and noisiness/wriggle categories. The original target-rectangle popup
intent also needs a Qt above/below anchor at bottom-edge buttons; fixed-point
below placement had clamped the entire Guide menu against the window bottom.

The first C1 teardown run emitted `JUCE Assertion failure in juce_WeakReference.h:182`
and then aborted while destroying GuideCurvePanel/MeshSelector. A new cleanup path
created a weak reference after clearing its master, and inactive Guide-session
cleanup touched borrowed audio state during repository destruction. Cleanup now
returns before creating guards for an empty token, retires active previews at the
existing UI-resource/engine-quiesce boundary, and avoids borrowed services for an
empty lease. Active preview destruction retains original audio exclusion. Initial
repro/backtraces: `build/guide-mesh-chooser-first-c1-tests.log`,
`build/guide-mesh-chooser-c1-teardown-gdb.log`,
`build/guide-mesh-chooser-c1-mutex-gdb.log`. Final seven focused C1 cases/294 assertions pass, with no weak-master crash. The longer actual open/hover/quit trace exits0 but emits493 VisualDsp.cpp:32 guards and one juce_LookAndFeel.cpp:80 teardown diagnostic; these remain open separate diagnostics. The first scripted capture quit timed out; adding the existing transient-UI dismissal/idle phase allowed the repeated trace to exit normally.

Guide Paste adopts the established source-command correction: empty/incompatible
clipboard content is disabled/rejected before stamping, dirtying or preparing an
unchanged slot. The original generic Guide client enabled Paste unconditionally;
this is an explicit bounded behavior correction shared by C1 and Qt. Original
Copy/Save remain clean, and accepted Paste/Double/replacement retain their original
Guide Single/local/global preparation distinctions.


## Addressed: Guide pencil fitter ownership, range mutation and vertical Create

The Guide pencil slice replaces Interactor2D::commitPath's stale unregistered
AutoModeller lookup with explicit ownership, and replaces its invalidating point
range erase with checked ordered membership. Both hosts reuse the numeric fitter;
the three live modelToInteractor callers remain in a C1-only translation unit.

A real vertical (same-X) Create reproduced Rasterizer2D.h:93/94 assertions then
SIGSEGV (`build/guide-pencil-original-create-first.log`). The shared fitter now
rejects exactly its original zero endpoint span before allocation, path mutation
or RNG use. Defined nonzero/reverse fitting and original pre-sort sampling offsets
remain unchanged. Strict seeded valid→rejected→valid tests verify path/RNG
continuity. Original and native Create/Edit, history, save/reopen and capture-loss
proofs pass; evidence: `build/qt-guide-pencil-integrated/manifest.json`.

Open residual issue: the old removeLinesInRange helper still erases during range-for
iteration in the unrelated live IR modelToInteractor adapter. That caller is outside
the Guide correction; replace it at the shared ordered-membership boundary in the
IR workflow rather than reproducing its undefined iteration.


## Open: minimum-width restored workspace clips the general controls

With Cello restored, resizing the real Qt window to its declared minimum880×1016
produces general-controls bounds `[773,33,-1,89]` from the shared layout. The TOOL
callout `[10,34,24,24]` and scene trigger `[783,67,24,24]` lie outside that clipped
negative-width parent, so hover/click cannot reach them. Status: open; root cause
and a C1 runtime comparison at this width are not established. Keep repair in the
layout slice rather than clamping toolbar geometry in its adapter. Evidence:
`build/guide-pencil-collapsed-tool-diagnostic.log` and
`build/qt-guide-pencil-integrated/guide-tool-minimum-width-main.png`.

## Open: rendering proof retains a retired temporary Qt pipeline-cache path

The focused Time/Guide/Envelope rendering run passes 23 cases/7370 assertions but
Qt repeatedly reports `Could not create pipeline cache lock file` under
`/tmp/cycle-cold-bootstrap9/.cache/CycleNativeControlRendering_tests/`. The cold
fixture has already retired that temporary environment while Qt retains the cache
path. Status: open test-fixture resource-lifetime diagnostic; actual CycleQt launch
and routed Time workflows are clean. Repro: `build/time-points-rendering-final.log`.
No warning suppression or unrelated cache refactor was added to this frontend slice.

## C1 VisualDsp processor detail flags never receive their inherited listener

Open, observed 2026-11-01 while recording real Time point drags.
VisualDspUpdater::GraphicProcessor inherits DynamicDetailUpdateable but does not
register that listener; all four actual stage flags remain false across graph
ReduceDetail/RestoreDetail events. The raw GraphicRasterizer registers its listener.
The assertion-free original trace `[original-time-drag]` records these five flags
in `build/time-drag-original-before.log` and the frozen version-2 artifacts under
`build/qt-time-point-drag-integrated/`. Qt retains the actual existing stage flags;
repairing intended reduction behavior is outside this frontend slice.

## C1 horizontal Curve reshape leaves raw detail reduced after release

Open, observed 2026-11-01 in the original Time Curve reshape fixture.
A valid near-curve gesture with two horizontal movements changes no Curve value,
but the first movement dispatches ReduceDetail. With no changed value there is no
raw Update, canonical Update or RestoreDetail at release; the raw detail flag stays
true. The assertion-free original `[original-time-reshape]` trace records this in
`build/time-reshape-original-baseline.log` and frozen `reshape-horizontal-noop-*`
payloads under `build/qt-time-curve-reshape-integrated/`. Native Time keeps this
original no-op behavior; source retirement restores its owned detail state.
The same original trace confirms Curve writes add no undo row and do not mark the
document dirty. Native accepted Curve writes retain the existing Guide no-undo
dirty-state correction so persisted edits remain saveable.

## C1 Guide vertex scalar inspector leaves the provider Single table stale

Open, observed 2026-11-01 in the assertion-free original scalar inspector trace.
After two Guide y-value changes, realtime off refreshes raw FX at release only;
realtime on refreshes it per value and at release. Raw FX then matches an
independent current-mesh oracle, but provider Single/fill/bake counts never change
and the runtime table remains stale even after release. Source authored counters
also stay unchanged because the updater invokes the FX role directly. Evidence:
`build/vertex-scalars-original-baseline.log`, `[original-vertex-scalars]`, and frozen
payloads/package at `build/qt-vertex-scalars-integrated/original-baseline.json`.
The scalar frontend slice records this C1 backend deficiency without repairing it.

## C1 guide assignment skips its first mutation and omits component Curve undo

Open in C1, observed 2026-11-01. VertexPropertiesPanel records
GuideCurveAssignment without applying it. NamedUndoableAction's initial perform
assumes the data was already written, so the first choice only records history
and refresh; redo performs the first mapping write. Component assignment can then
set all eight low-Curve corners to maximum sharpness, but undo restores mappings
only. Frozen real Cello traces: `build/qt-vertex-guides-integrated/original-baseline.json`
(3 cases / 5,211 assertions). Shared extraction preserves those C1 adapter semantics.
Native choices explicitly apply the shared packet before history adoption and
retain the packet's actual Curve writes for a complete inverse; no Mesh snapshot.

## C1 AsyncUIUpdater retains its refresh request after dispatch

Open in C1, observed 2026-11-01 in the same original guide-gain trace.
handleAsyncUpdate resets reductionLevel and forceNextUIUpdate but leaves doRefresh
true. After a drained release, a later Reduce-only down consequently performs an
extra raw/canonical Update at realtime off and on. Pre-update hooks prove graph
work; captured authored waves separately cover direct postUpdateMessage preparation.
Native inspector owners consume pending refresh intents once, preserving current
event detail/value/end semantics without carrying this history-dependent latch.
C1's updater is unchanged. Evidence: `build/vertex-guides-original-certified.log`
and `build/qt-vertex-guides-integrated/original-baseline.json`.

## Cycle v1 Time Escape retains reduced graphic detail after an empty-frame move

Open; recorded during Qt Time selection parity. In the actual Cello C1 fixture,
start a group handle, accept a movement, press Escape, move again and release.
Escape clears logical selection/frames/corners and DidMeshChange while retaining
the accepted coordinate/history writes. The subsequent empty-frame movement clears
LoweredRes, so release does not request RestoreDetail. The raw Time rasterizer
remains `isDetailReduced()==true`; the four canonical stage flags remain false.
Native retains this characterized behavior rather than inventing Guide's inverse
cancel. No audio assertion or crash occurred. Repro: `[original-time-group]`,
`escape-{move1,clear,move2,exit,release}` capsules under
`build/qt-time-selection-integrated/c1-before`;
`build/time-selection-original-baseline.log`.

## Qt Guide held-delete preparation count: intermittent suite failure

Open, not reproduced in the focused run or immediate complete rerun. During the
Time/Guide coordinate-feedback verification, the Guide interaction suite reported
`singleTables == 24`, expected `21`, at `tst_guide_points.qml:564` after two held
point moves and Delete. The preceding +12 checkpoint and final vertex/history
checks passed. A C1 test build was running concurrently. The unchanged focused
case then passed, followed by all 15 Guide phases passing. Keep the strict +16
preparation expectation. Logs: `build/authoring-feedback-guide-routed-final.log`
(failure), `build/authoring-feedback-guide-create-focused.log`, and
`build/authoring-feedback-guide-routed-confirm.log` (passes).

### Cycle v1 Time hidden deletion retains absent resources and pending transform

Addressed for normal shared insertion/deletion in this slice; reproduced in the
frozen original baseline at `e7d9ed00`: real canvas A/Delete/Backspace
characterization passes defined selection/topology/render assertions, but normal
delete/undo/redo and delete-all recovery leave nine VertCube allocations at
teardown (`juce_LeakedObjectDetector.h:104`). The old pointer-vector history does
not own absent removed resources. A separate two-move/held Delete/old-release
probe asserts `VertexTransformUndo.cpp:44` in both realtime settings and leaves
its transform pending. Evidence: `build/time-delete-original-baseline.log`,
`build/time-delete-original-repeat.log`, `build/time-delete-original-held.log`;
frozen sources/capsules: `build/qt-time-delete-integrated/original-baseline.json`.
The verified Time keyboard slice replaces removal ownership, finishes C1/native
coordinate history before deletion, and fences borrowed snapshots and retired
source callbacks. Normal and held source runs now exit without assertions/leaks.
Other legacy hidden mutation paths remain outside this slice; see
`cycle-v1-time-point-deletion.md` for the exact scoped proof and remaining paths.

### Cycle v1 fitted Time Pencil leaves absent cubes in legacy pointer history

Open in C1; reproduced from `cc5c3056` during original Create characterization.
Seeded forward strokes in both realtime modes and a reverse stroke pass their
numeric, ordering, two-role history and repeated undo/redo assertions; all37
payloads repeat byte-for-byte. Teardown reports15 leaked VertCube instances and
`JUCE Assertion failure in juce_LeakedObjectDetector.h:104`. The original
UndoableMeshProcess captures pointer vectors without owning absent cubes.
Logs: `build/time-pencil-create-original-baseline.log` and
`build/time-pencil-create-original-repeat.log`; frozen source/executable/capsules:
`build/qt-time-pencil-create-integrated/original-provenance.json`.
Native fitted creation's owning replacement is in progress. Rewriting C1's
custom insertion/history lifetimes is separate backend work; this existing leak
does not block sharing numeric recipes or completing the visible Qt workflow.

The isolated real single-cube run also confirms an invalid empty-vector front
read at `MeshCubeConstruction.cpp:179`: select an appended empty Time layer,
create one cube, then Pencil-replace a range containing it. The old prepared
view has one intercept after the sole live cube is removed. The run returns0
with25 test assertions but emits that JUCE assertion and leaks one old cube;
two numeric payloads repeat exactly. Logs:
`build/time-pencil-create-original-single-fixed.log` and
`build/time-pencil-create-original-single-repeat.log`. The bounded shared
constructor correction is addressed: both original numeric payloads still match
using the same retained 2D prepared cube and normal live-first precedence, and
the invalid-front assertion is gone. The legacy ownership leak stays open.

### Native Time membership conflict discarded unrelated undo history

Addressed in the fitted Pencil slice. A real restored Time cube at Phase1.25
survives the fitted range and normalizes to0.25. A later actual no-undo vertex
slider edit to0.375 invalidates that inverse. The composite correctly rolls back
its attempted undo, but returning false to JUCE discarded the older Delay undo
entry. The focused regression failed at `fixture.canUndo()` after proving
unchanged geometry/order and raw/canonical preparation counts. Evidence:
`build/time-pencil-create-conflict-before.log`.
The native membership host now follows the existing Guide-assignment policy:
consume only an unchanged, conflicting row, leaving data and unsaved scalar
state intact. Undo/redo stay quiet and older Delay undo works. The regression
passes56 assertions (`build/time-pencil-create-conflict-after.log`); no generic
history manager or global undo policy was rewritten.

### Native Guide tool key cancelled a successor middle drag

Addressed in the Time tool-key slice. During a 5→4 publication, a synchronous
listener could begin a new Guide middle drag. The old key handler compared only
binding and edit model/token; both old/new middle input had null/zero edit facts,
so it cancelled the successor. Cleanup now checks the existing middle serial.
The focused Qt regression fails at the retained-capture assertion on the old
binary (`build/time-tool-keys-guide-before.log`) and passes with movement/visible
zoom, release and unchanged history afterward
(`build/time-tool-keys-guide-final.log`). No navigation algorithm changed.

## Open C1: Envelope marker command cannot find a selected shared vertex's first owner

During original Envelope capture with restored Cello Volume, the normal cached
selection path selected vertex64 with owners[0,8] and current/intercept cube8.
Loop's original candidate scan examines only owners[0]; cube0 is outside this
prepared slice, so `jassert(cube != nullptr)` fires at EnvelopeInter2D.cpp:459
and the command returns without changing marker membership. A second real
selected vertex88 has owners[6,20] and current cube20. This is an original
first-owner/selected-owner mismatch, not a Qt rendering or picker approximation.
Status: open; preserve the mature candidate rule during extraction and reject
unavailable native command targets before mutation. No production correction is
claimed. Repro: `build/envelope-selection-original-controls.log` and the retained
`build/qt-envelope-selection-integrated/c1-before/markers-rt0-*.bin` capsules.
The six group/RT selection traces and the separate valid Red0.9 marker context
now pass, including saved unseen-Sustain preservation. The complete56valid capsules
repeat byte-exactly. Direct calcIntercepts/performUpdate calls bypass Update hooks.

## Open existing Envelope membership continuation under raw-listener reentry

EnvelopeEditorState::addLayer/removeLayer invoke synchronous MeshLibrary storage
notifications, then continue through owner/current-group reads. A raw library
listener that deletes the projection owning that editor or changes its group can
therefore invalidate or retarget the continuation. Native Session batching defers
Session listeners, not raw library listeners. Normal internal Qt observers queue
their view work; this is an existing reentry limit, not a reproduced normal-path
regression in the Envelope selection slice. A future correction should pin the
repository/group/accepted slot across the storage boundary and avoid owner reads
after a destroying callback. Status: open; no correction claimed.

## Qt Quick test capture can use the wrong nested-item rectangle

Observed 2026-11-02 while verifying Envelope colored hover width. Direct
`grabImage(wave)` captured a691×157 top-left main-window rectangle instead of the
Envelope at scene(67,849), so width1/2 appeared identical. The new routed check is
fixed by a top-level invisible crop mapped into window.contentItem, a fresh
frameSwapped wait, and a curve/grid region excluding sibling overlays and labels.
It passes with exact image restoration and unchanged source/build/upload counts.
Existing direct nested-item grabs should be reviewed at their workflow closure;
no blanket claim is made that older checks measured their intended region.
Diagnostics: build/envelope-outline-qt-hover-diagnostic.log,
build/qt-envelope-outline-integrated/qt-diagnostic, and
build/envelope-outline-qt-envelope_points-mapped.log. The production C++ capture
helper and independent GL image comparisons already map/capture correctly.

## Waterfall proof can grab before native resize acknowledgment

Resolved test-capture ordering issue, observed 2026-11-02 in a combined19-case
rendering run at TestWaveformProcessedRendering.cpp:588. A328×248 readback retains
the old208×144 viewport at bottom-left; the reload capture then uses the full
size. All numeric/owning-source assertions pass. Isolated waterfall passes170
assertions and the processed group passes5/554. No paint regression is established.
Qt6.5.3's normal render path recreates the swapchain after native resize, whereas
WM_Grab does not perform that check. The test now synchronizes and waits for the exact native content extent after
the explicit resize, before its existing fresh-frame/grab. The full19-case run
passes14,208 assertions; reload equality is retained. Keep equality
and coverage gates unchanged. Evidence: build/envelope-outline-rendering-regressions-probe.log
and build/qt-envelope-outline-integrated/rendering-regression-probe.

## Open: original Envelope snapped phase pressure can fail its restored collision check

The real Cello Envelope drag with links off, snapping and the oversized second
Alt/Shift movement reproduces `MeshVertexMovement.cpp:205`:
`jassert(!context.checkCollisions || validate(context, result))`. Both original C1
and native shared-core runs emit the same assertion in both realtime modes, after
failed refinement restores lastValid phase. All captured values/results still
match exactly; ordinary routed Qt dragging does not hit it. Repro logs:
`build/envelope-drag-original-v2-repeat.log` and
`build/envelope-drag-native-first.log`; recipes/data:
`build/qt-envelope-drag-integrated/c1-v2/drag-cello-snap-axes-limits-rt*-links0-*`.
Additional programmatic native first-corner lifecycle routes emit this assertion
with collisions enabled; that extra trigger has not been independently replayed
in C1. Those accepted scalar/inverse checks pass.
Status: open collision/topology behavior; no numeric algorithm was
changed or parity tolerance weakened by the frontend slice.

## Original Envelope RT0 selection-up clears the authored curve until preparation

Observed during native group verification, 2026-11-03. RT0 marquee physical up
clears both prepared waveform arrays while retaining nine intercepts; morph,
edit or undo preparation restores drawable samples. Independently present in
sealed C1 captures under build/qt-envelope-selection-transform-integrated/c1-first/:
`group-marquee-rt0-{before,release-sync,release-ui}.bin` (384 -> 0 X/Y samples).
The geometry-only calcIntercepts path clears derived waveform output without
baking it. Status: original behavior documented and retained for parity.
The focused `[paint-eligibility]` model case verifies empty owning/rendered
products and their restoration after real source preparation. Visual inverse
checks compare the same prepared state before and after the gesture.

## Open: original Envelope topology undo does not restore a deleted marker

Original membership characterization on 2026-11-03 confirms that selected Loop
or Sustain cube deletion prunes that marker assignment during CubePreparation.
Undo restores exact cube/vertex identities and all six scalar values, but the
removed Loop or Sustain assignment stays absent. Ordinary-point deletion retains
unaffected markers. Evidence: build/envelope-membership-original-v3-first.log and
build/qt-envelope-membership-integrated/c1-before/,
`membership-delete-simple-bass-{loop-rt0,sustain-rt1}-undo-*`.
Status: original limitation retained for frontend parity. The shared structural
inverse has no marker-set inverse. Native safely retires detached marker pointers
even for hidden captured targets; this does not invent membership restoration.
The strict original/native and hidden marked-insertion replay cases pass.

## Open: original Envelope fitted Pencil fixture reports retired cube leaks

On 2026-11-03, the original Envelope Pencil suite passed 2 cases / 6,282 assertions,
then teardown reported `Leaked objects detected: 7 instance(s) of class VertCube`
and `JUCE Assertion failure in juce_LeakedObjectDetector.h:104`. Log:
build/envelope-pencil-original-first.log; source recipes/capsules:
build/qt-envelope-pencil-integrated/c1-before/. The suite exercises real range
replacement, queued preparation and undo/redo under legacy pointer-vector history;
the exact allocation cause is not established. Status: open original lifetime
finding, separate from numeric parity. The native path reuses existing owning
MeshCubeReplacement; no general C1 history repair is a Pencil prerequisite.

## Fixed: preset loading overruns Unison graphical scratch for valid Single voices

The 2026-11-03 user abort while browsing Nordic 1 -> OctaveLead was reproduced
under GDB in `UnisonPhaseColumnRenderer::render`, ending in `__stack_chk_fail`.
OctaveLead restores twelve valid Single-mode voices; its graphical renderer used
two fixed ten-entry arrays, the separate Group layout maximum. The existing
mixer and cumulative phase storage already support the effective voice count.
The local fix sized scratch before the column loop. The branch now uses the
same voice-count bounds via the existing render allocation from PR #228.
The phase order and mixer are shared across both frontends.

The real preset regression passes 1 / 11,584, including an observable contribution
from voice twelve, owning finite products, stage counts and no domain/Guide copies.
Existing shared Unison contracts pass 10 / 96. The actual Qt browser/opener/GPU
sequence under GDB passes 3 checks with eight loads, idle/held/released notes,
finite device callbacks and normal process exit. Evidence and preset/source hashes:
`build/qt-preset-load-crash-integrated/manifest.json`.

Original logs: `build/cycle-qt-user-play-20261103.log` and
`build/cycle-qt-preset-load-crash-gdb.log`. Apport rejected the first core because
the executable changed after launch; that explained the missing report, not the
overwrite. An earlier debugger-backed user rerun closed normally without reproducing
it. The separate normal JUCE amplitude guards remain in audio-bugs.md.

## C1 playback direct restart overlaps main and release timers (2026-11-03)

Status: fixed in the shared playback-transport slice. The original PlaybackPanel
can retain ReleaseTimerId after stopPlayback(), then startPlayback() registers
MainTimerId before its immediate callback. Direct restart from End repeatedly
emits `JUCE Assertion failure in PlaybackPanel.cpp:496` (both timers running).
The ordinary toolbar toggle stops the release timer first; direct callers lack
that lifecycle step. Actual note/playing observations still pass. Reproduced by
`[original-playback]`, build/playback-original-first.log and
build/playback-original-repeat.log; clock-dependent numeric captures are
qualified separately in build/qt-playback-integrated/manifest.json. Shared
CycleTransport now retires Release before registering Main for every direct
start. The retained pre-fix timer flag is an explicit oracle exception; all other
stable original bytes remain strict. Original, elapsed, retirement and quiet
control checks pass 5 cases / 8,996 assertions (build/playback-core-final.log).

## Qt Time full-suite segfault after Curve reshape (2026-11-03)

Status: investigating; no cause assigned. During Spectrum regression verification,
the full `tst_time_points.qml` process exited with SIGSEGV (-11) after reporting
PASS for `test_originalCurveReshapeAndHoverFeedback(near-realtime-off)`, with no
Qt fatal message or test total. Log: build/spectrum-selection-qt-time_points-regression.log.
The isolated four-row Curve route under GDB passes 6 checks and exits normally
(build/spectrum-selection-time-reshape-gdb.log). A full GDB run reproduces deferred QQmlContextData::emitDestruction → invalidate
→ QtQuickTemplates2 destructor (build/spectrum-selection-time-full-gdb.log). A
further full run passes all 36 checks and exits normally
(build/spectrum-selection-time-context-gdb.log); the filename-dialog plus Curve
route also passes 7. No underlying cause or fix is established. The previously
verified shared-input baseline passed the full fixture.
Guide 20 and Envelope 15 regressions pass. Do not relabel this as a passing full
Time result or attribute it to Spectrum without a stack/reproduction.

## Open: intermittent Envelope full-fixture interaction checks (2026-11-03)

Playback regression first reported Waveform outlineWidth 1 instead of 2 after
near-hover/frame flush (tst_envelope_points.qml:903; build/playback-qt-regression-envelope_points.log).
The isolated check passes 3/3; a diagnostic full repeat passes 15/15 with
owner/canvas/wave all 2 and unchanged hit/preparation counts. A further clean
full repeat instead fails the group-select press admission at line 401
(build/playback-envelope-clean-repeat.log); its hover check passes. No crash,
production cause or correction is established. Retain both failures rather than
claiming uniformly stable full-suite acceptance. The focused Playback workflows
pass at both display scales; do not assign these intermittent failures to the
passive Envelope cursor without a reproducer.

## Addressed: native surface shutdown callback reached a retired owner (2026-11-04)

During the authored-surface integration, a focused Spectrum selection followed by
normal application teardown crashed in SurfaceAuthoring::refreshSelection. GDB
shows SpectrumPointSelection destruction retiring its scalar context through
VertexInspector, whose session callback still captured the session directly after
SurfaceAuthoring had been destroyed. Logs:
build/surface-authoring-native-view-gdb.log and
build/surface-authoring-native-view-gdb-second.log. This is a new integration
failure, distinct from the older deferred QQmlContextData/QtQuickTemplates crash.
The inspector callbacks now use the existing session identity fence, retired at
the start of session destruction. The focused selection/destruction regression
passes with retained owning surface data; actual Main workflow exits normally.
Final acceptance receipts: build/qt-surface-authoring-integrated/manifest.json.

### Native scalar net-zero completion retains untracked dirty state — open

During the 3D group-selection scalar-collider warmup, three real Curve edits
(0.23, 0.67, original) restore all coordinates exactly, but native remains dirty
where C1 is clean. VertexPropertiesEditor::apply marks every accepted scalar
write through SessionHistory::markModified; scalar edits use the established
no-undo contract. Evidence: build/surface-group-first-native-model.log at
`group-magnitude-time-handle4-scalar-warm-warm-ui`. Keep this existing scalar
policy separate from the new coordinate-handle inverse; do not clear unrelated
history as a test setup workaround.

### Qt QuickTest failure-formatting crash during group fixture diagnostics — open

A minimum-layout group test failure with a long counter message crashes in
Qt 6.5.3 QuickTestResult::compare → QTestResult::compare → libc free (invalid
ASCII-like pointer). This was the test executable, not an observed CycleQt app
crash. Stack: build/surface-group-view-minimum-diagnostic-gdb.log, thread 1.
The underlying failed work assertion traces to pending resize debounce; keep
strict per-counter assertions and avoid giant QVariantMap failure messages while
investigating that SDK formatter separately.

### 3D collider aliases survived preset reload before a group drag — addressed

A real 3D point drag warmed CollisionDetector::selectedLines. Preset reload
retired frames and scalar admission but kept that collider in SurfacePointSelection;
a later group handle dereferenced cubes from the freed preset. Combined GUI run:
build/surface-connected-group-view-regressions.log (exit 139); production stack
build/surface-connected-group-view-gdb.log, thread 1 at line 3505,
CollisionDetector::updateSelectedVerts → MeshSelectionTransform::apply.

The focused Time/Magnitude reload regression fails both expired-cache assertions
before the fix: build/surface-collision-cache-red.log, 1 case /112 assertions,
2 failures. The fix reuses TimePointEditor's per-binding collision ownership:
allocate on target/mesh rebound, reset during full retirement, guard unbound
detachment, and preserve warmed state for same-binding edits/navigation.
The complete reload/two-update group/release/undo regression passes 1 /290
assertions in build/surface-collision-cache-green.log. Related native checks pass
42 /4,273,939 and the formerly crashing combined GUI matrix passes 22 at each
DPR, zero failures/skips. Receipt: build/qt-surface-connected-integrated/manifest.json.


## Open C1 reference diagnostic: opposite Spectrum current can belong to a previous domain

Observed while capturing original Cello Spectrum Curve gestures after Phase
setup: SpectrumInter3D's nonnull cached current vertex is absent from its current
Phase mesh. The new recorder's strict membership assertion failed before the
first Curve press; the same run passed all seven preserved Spectrum hover,
authored, selection/Guide and point-drag cases. Repro:
build/spectrum-curve-reshape-original-first.log; exact caller/phase is in
build/spectrum-curve-reshape-first-gdb.log (`phase-command-rt0-links0-before`,
new fixture evidence line204). Mode/pair update code does not clear this cache;
a normal live-UI reproduction is not claimed from this fixture observation.

Status: open original-cache ownership diagnostic. The new reference sidecar
records Null/CurrentMesh/ForeignCache without dereferencing foreign aliases;
main current/target/frame membership remains strict. Native domain retirement
already rejects old-source borrows. No pointer-clearing setup, original behavior
change or reproduction of unadmitted aliases was added to enable Curve editing.


## Addressed Qt application menus: detached popups and mixed row styles

User captures showed menus floating below the compact bar and inconsistent text
and row spacing. Qt Basic title delegates retained 40-pixel hit heights inside
a 28-pixel region; File/View/Audio used Basic rows while Transport used the
original shared row components. The focused actual-Main regression failed both
normal/minimum title bounds before the fix (build/application-menu-geometry-red.log).
Explicit bar-height delegates and existing original popup components correct the
anchors and unify rows. DPR1/2 pass 5 Qt phases each; File Save As, Transport, View
waterfall and Audio Modulation routes remain working. Status: addressed; evidence
in build/qt-application-menu-geometry/manifest.json and cycle-v1-native-menus.md.

### Open: concurrent native fixtures can collide in a temporary preferences home

During Spectrum Pencil verification, two simultaneous CycleNativeViewModel_tests
processes produced a failure at ColdBootstrapTestHome.h:22:
`directory.getChildFile("config").createDirectory().wasOk()` was false. The
fixture chooses a non-existing `cycle-cold-bootstrap` path and then creates it;
that choice and creation are not atomic across processes. One fixture can delete
another process's chosen home. This is test isolation, not an observed app failure.
Log: build/spectrum-pencil-prior-spectrum-first.log. Serialize fixtures sharing
this helper (including GUI fixtures) for current verification. Atomic unique
home creation remains open; no frontend production workaround is added.

### Open: intermittent extra movement during native Pencil GUI automation

One serialized DPR2 Spectrum Pencil run changed held geometry during a publication
drain; a later run also advanced the path-copy counter beyond the two explicit
fixture movements. Only input movement calls MeshPencil::update; source preparation
and paint do not. The event's origin remains unconfirmed. Rejected log:
build/spectrum-pencil-view-dpr2-rejected-opaque-mesh-diff.log. The focused fixture
now checks exact per-field geometry and one path append per explicit movement,
with no additional append during publication or capture. Fresh DPR1/2 gates must
pass those checks. Keep this automation finding open rather than infer a repaint
mutation or weaken numeric equality; no production workaround is added.

### Open C1 reference: fitted Spectrum Create retains removed owner aliases at physical up

Fresh seeded Cello Magnitude/Phase Create characterization fails the unchanged
authored trace writer's live-storage owner check at OriginalSpectrumTrace.h:459.
GDB confirms a live vertex still lists a removed cube immediately after physical
up; this is distinct from the older opposite-current diagnostic. Mesh::validate
rebuilds owners, but the fixture must observe actual action drainage rather than
manually validate or clear pointers. The rejected run also reports 37 leaked
VertCube objects at teardown, in the existing original vector-history category.
Logs: build/spectrum-pencil-create-rejected-release-alias.log and
build/spectrum-pencil-create-release-alias-gdb.log. Still open; no original or
native production change has been made to hide it.

The next capture confirms that action drainage repairs owner links, while Phase
and repeated-X first undo can still retain a main currentVertex outside restored
storage (Trace.h:498; build/spectrum-pencil-create-replay-alias-gdb.log). Bare
undo/redo facts remain sidecar observations; a separate real hover repairs cached
current for full paint capture, with unchanged geometry and raw identity asserted.
The seeded reverse Phase route also reaches the existing fitter's 1,024-point cap;
this costly original behavior is characterized, not sorted or replaced by a new
fitting algorithm during the frontend migration.


## Cycle v1 File New fails to locate bundled Empty on Linux (2026-11-04)

Status: addressed and verified in the current File New/Revert implementation. Original registered New asks for `Empty` while the bundled
asset is `empty.cyc`; configured exact lookup fails and reaches
`JUCE Assertion failure FileManager.cpp:178`, retaining the prior document.
The frozen original run/47-file receipt is in
`build/qt-file-new-revert-integrated/c1-source-before/receipt.json`; log:
`build/file-new-revert-original-c1-first.log`. Shared CyclePresetFileCommands now
preserves every original exact directory match before the reserved Empty fallback;
both C1 FileManager and native New delegate there. No general case folding or
factory-path copy is introduced.


## Native engine-session identity assertion predates graphic positioner composition (2026-11-04)

Status: open stale test assertion, not a new File New/Revert runtime failure.
The wider File regression run reaches TestEnginePresetSession.cpp:152,
`&repo.getMorphPosition() == &engine.morphDocument()`, and fails. The graphic
fixture invokes initialiseGraphicServices, which deliberately installs the
engine-owned CycleGraphicPositioner documented in
`cycle-v1-spectrum-point-drag.md#native-graphic-positioner-defect-exposed-by-the-gate`.
Cold engines still install the document; graphical engines delegate authored
coordinates plus VisualDsp Scratch through that adapter. File changes do not
touch this composition. Retain this failing evidence at
`build/file-new-revert-model-related.log` (38 passed, 1 failed, 1 optional reference
skip); update the obsolete assertion through the intended observable provider
contract separately. The focused File/Open/Save/browser/ViewModel/Transport suite
is run independently with its sealed Transport reference enabled.


## Real Transport audible fixture reaches natural end during Stop check (2026-11-04)

Status: open incidental timing/UI regression observation; not attributed to the
File menu change. With CYCLE_QT_VERIFY_LIVE_AUDIO=1,
`tst_transport_menu.qml:309` sees playing=false and progress=1 rather than the
expected stopped progress=0 after a Play/capture/advance/Stop popup sequence.
Actual device output succeeds: 4,410 frames/channel at 44.1 kHz, finite peak .336
and RMS .092. The default non-audio Transport UI cases pass. Log:
`build/file-new-revert-transport-live-final.log` (4 passed, 1 failed, no skips).
No playback/timer/audio producer changed in this File slice. Keep the exact
failure for the matched morph/repaint performance and Transport follow-up; do not
weaken the clock assertion or claim this audible regression suite passed.


## C1 global Edit keyboard focus has no normal pointer wiring (2026-11-04)

Status: addressed by forwarding VertexPropertiesPanel::focusGained to the existing
KeyboardInputHandler setter. The frozen ordinary-click runtime demonstrated that
Guide focus reached the inspector while the keyboard retained WaveformInter3D;
Erase removed a Time cube instead of a Guide point. Preserve that faulty baseline
in build/qt-focused-erase-integrated/c1-first. The two corrected ordinary workflows
now have explicit v2 receipts and real inverse/replay. Three assigned/held v1
controls remain byte-exact, as do the prior three Edit receipts. No deletion or
eligibility algorithm changed. See focused Erase TDD and manifest for exact evidence.


## Surface GUI resize check precedes width settlement (2026-11-05)

Status: fixture addressed. The older surface authoring GUI test waited250ms after
resize without native acknowledgment or width-debounce drainage, then observed
owner.valid=false at line173 in the waveform-time case (18passed/1failed).
No resize/hover/wheel path invokes the new Inspector finishInput. Use the existing
content-size acknowledgment and flushGraphicWidthPublications before retaining
owner.valid and exact selection assertions. All19 cases then pass. Original failed
log and fixture remain in build/qt-focused-erase-integrated; final log is
build/focused-erase-regression-surface-final.log. Production settlement is unchanged.


## Native colour-menu fixture Main teardown (2026-11-05)

Status: exact Qt cause remains open; fixture capture simplified. Inline-Main tests
intermittently exited139 in QQmlContextData::emitDestruction during deferred Main
destruction. Acknowledged Close and direct Main creation initially pass five repeats,
but the later hover regression reproduces it after both private Save/reopen rows.
Current GDB proves this==nullptr at emitDestruction, through invalidate and the
QQmlElement<QQuickApplicationWindow> destructor. No product/model frame is present;
this does not establish the callback or exact Qt defect that cleared the context.

Color now reuses the standard grabToImage test helper for actual scalar-item pixel
hashes, removing its extra temporary crop object/context. Style, cost, history and
stale-choice assertions remain. First crop-free run8/0 passes; repeat proof is in
build/qt-vertex-hover-integrated/final-regressions.json. Failed source, debugger and
Qt source boundary receipts are preserved in that package. Old evidence is in
build/qt-time-surface-colours-integrated. No SDK or product lifecycle experiment is
retained; repeated fixture passes alone do not establish a universal teardown fix.


## Full Cycle global-preferences writer emits unnamed runtime globals (2026-11-05)

Status: open, reproduced in the original app fixture. CycleEngineConfiguration
inserts Cycle-only runtime IDs through Settings::getGlobalSetting; default entries
have empty Setting.key. Settings::saveGlobalSettings writes those empty names,
triggering juce_Identifier.cpp:61 / juce_XmlElement.cpp:78 assertions and producing
invalid XML. Fresh read leaves the correctly registered hover preference at0 after
saving3. This is not a hover-toggle or Qt projection defect. Evidence:
build/vertex-hover-preferences-diagnostic.log and
build/qt-vertex-hover-integrated/failed-original. The visible hover slice keeps
runtime/preset-replacement behavior; its registered-field codec control is not a
claim of successful full-host preferences saving. No fix in this slice.


## Open: inactive Cycle v1 processing-stage cache is not a current sample product (2026-11-05)

After disabling all Time/Magnitude sources, a real Red-to-Time primary switch and
View stage 0-to-1 command can expose 314 retained post-envelope columns although
pre-envelope columns are empty. The first selected sample varies across identical
source/executable runs (-1.5851527e-21 versus -0.001083341776393); the same value
appears through getTimeArray. No assertion or crash is claimed.

calcTimeDomain clears preEnvCols for no active Time source. Envelope processing
resizes/rebinds postEnv storage before returning on empty preEnvCols; it preserves
that cache for possible spectral destination use. Column count alone does not
certify initialized current samples. Keep inactive cache samples out of the parity
oracle; retain exact active-stage samples and current raw/Envelope facts. Native
GraphicProductsSource already publishes Empty for this canonical-content state.
Backend cache cleanup is outside the menu slice. Evidence and rejected source,
receipts, binary hash and exact two-field diff:
`build/qt-processing-stage-integrated/preflight-inactive-canonical-samples`.


## Native full Time fixture intermittently exits during repeated Main teardown (2026-11-05)

Status: open; no captured native stack yet. During the behavior-preserving Time
source/view ownership extraction, two direct Debug runs of unchanged
`tst_time_points.qml` exited139 after 25 passing rows, last reported
`test_timeFiveHandlesKeepSeparateTwoMoveHistoryAndRetireHeldLoad`. There was no
assertion or failed QML row. The same complete Debug file under parent GDB passes
36/0, and a subsequent direct Debug run with libSegFault preloaded passes36/0
without a signal. The preceding Release build also passes36/0; different build
optimization means that result alone does not establish causality.

Logs: `build/qt-time-editor-ownership-integrated/qt-time-points.log`,
`qt-time-points-final.log`, `qt-time-full-gdb.log`,
`qt-time-native-segv.log`, and `qt-time-release-baseline.log`. The previously
recorded colour-menu QQmlContextData teardown failure is a lead, not a diagnosis
of these exits. Time domain objects persist across Main windows; no product
lifetime fix or universal Qt teardown fix is claimed by this extraction.


## Envelope prepared callback can destroy a borrowed audio lock (2026-11-05)

Status: addressed by narrowing EnvelopeTopology::complete's audio lock to cache
index/source preparation, releasing it before geometry/context publication. An
existing selected-erase test destroys its session inside the prepared observer.
The old guard then unlocked the freed SynthAudioSource CriticalSection, corrupting
the allocator; the later Oversampler allocation only detected the damage. GDB
records destruction followed by unlock of the same address. That excessive scope
also exists in a4bd87b3; no claim that the new staged geometry introduced it.

The existing test now requires another thread to tryEnter/exit the audio mutex
before destroying the session. This deterministic check fails on the old scope
and passes after the fix (58 assertions). Same-seed related union passes126 cases
with12 optional skips and78,792 assertions. Proof and before/after stacks:
`build/qt-decoration-cohort-integrated/heap-diagnosis/verified-receipt.json`. The
separately recorded MeshVertexMovement.cpp:205 collision assertion is unchanged.


## Qt compact information-bar hints overlap (2026-11-12)

Status: addressed. ConsoleItem reserves a six-logical-pixel gap before the actual
cached right-hint glyph ink; the left message elides at full font width. The
880×540 overlap is removed and normal-size console pixels remain identical at
both DPR1/2. Strings, model state, right-hint fitting and C1 rendering are unchanged.
The focused pixel test fails on old paint; final six native cases/673 assertions
and eight actual-window checks pass. Proof:
`build/qt-compact-info-integrated/final-verification.json`.

Evidence: `build/qt-surface-erase-integrated/focused-menu/final-post-regression/`
`dpr1/focused-erase-surface-own-minimum-main.png` (880×540), with the corresponding
DPR2 capture under `dpr2/`. Normal comparison:
`native-dpr1/final-post-regression/erase-waveform-held-delete-normal-erased-main.png`
under the same slice evidence root.


## Existing diagnostics during the Create regression — 2026-11-12

Status: OPEN, previously recorded diagnostic families; no Create-path failure.
The complete native model run passes 641 cases / 10,970,398 assertions with 50
optional reference skips, but logs two `VisualDsp.cpp:32` NaN guards and two
`MeshVertexMovement.cpp:205` collision-refinement assertions. The same diagnostic
sites occur in the pre-Create full-model log; this slice changes neither owner.
The first current NaN is `calcSpectrogram input postEnvCols`, column0, row38/64,
MIDI94. Exact originating broad-suite cases have not been isolated by this note.

Current log: `build/qt-surface-create-integrated/model-complete/run.log`
(lines1658,15087,38390–38391). Earlier log:
`build/qt-surface-erase-integrated/model-complete-final/run.log`. Existing NaN
and Alt/Shift collision entries above retain their own context and qualifications.
The seven focused Create cases and both DPR Create/Erase actual-window runs emit
none of these assertions and exit normally. Keep these broader findings separate
from the verified frontend slice.


## Original Envelope3D interaction cache and rejected drag — 2026-11-13

Status: visibility wiring addressed; collision rollback remains OPEN.
Before the fix, the real Cello Volume/Red/RT-off public lifecycle produced no
cached authoring pairs, movement or Undo action across hover/down/two moves/up/
Undo/Redo.
MainPanel::envelopeVisibilityChanged was empty. Its delegation to the existing
CycleUpdater Time/3D dependency switch now prepares 48 pairs through the normal
lifecycle; the public Red→Time→Blue regression passes11 assertions. Exact baseline
column metadata/sample bytes and owner morph remain unchanged. Actual Release GL
captures are clean. The envelope TDD retains complete verification and limits.

A separately fresh, explicitly labelled EnvelopeInter3D::performUpdate(Update)
populates 48 pairs, but both tested moves are rejected without changing the mesh
and emit `JUCE Assertion failure in MeshVertexMovement.cpp:205` from the original
collision-rollback validation. Process exit0 and complete checkpoints are
observation success, not working-editing certification. This is the previously
recorded collision diagnostic site, now isolated in this particular original
E3 sequence; do not disable collision detection or alter mesh data to bypass it.

Evidence: `build/qt-envelope-surface-integrated/e3-input-candidate/normal-first/`
(6,135 assertions,15 phases) and `explicit-first/` (7,919 assertions,17 phases),
including logs, complete JSON and unchanged source/runnable windows. Neither
trace is a timing benchmark or proof that every E3 editing route is unsupported.

A second public interior-point gesture has the same rejected outcome. Actual
Debug C1 additionally SIGSEGVs in JUCE LinuxComponentPeer::repaintOpenGLContexts
(juce_Windowing_linux.cpp:358) after switching Red. The same-profile control with
the original empty callback reproduces that exact site: `build/e3-wired-gdb/` and
`build/e3-baseline-gdb/`. A failed Debug capture also reports the existing startup
VisualDsp.cpp:32 NaN guard (postEnvCols col280,row165/512,MIDI60). These issues are
OPEN and separate from the clean Release capture at `build/e3-wired-release/`.
No SDK or DSP change is included.

### Open: intermittent Qt DPR2 dialog resize capture retains old rows

During the Cycle v1 native Quality integration, one 521→400 logical-pixel resize
produced duplicated rows in QQuickWindow::grabWindow at DPR2. Evidence:
`build/qt-settings-integrated/native-dpr2/final-border/quality-settings-short-main.png`.
The top 242 physical rows equal old normal rows 242..483 exactly; the paired crop
contains the same artifact. The later `native-dpr2/final` run is clean at all sizes.
No warning/assertion/crash occurred. A physical X11 capture of this particular
artifact is absent; retained GPU readback and visible repaint causes remain
unresolved. Keep it open in the morph/repaint investigation; do not infer a
Quality domain/layout defect or erase the failed image from acceptance history.

### Guide-tag navigation publication-read assertion — open

The unchanged actual `tst_curve_guide_tags.qml` navigation normal/minimum rows
fail their strict scalar counter snapshot with exactly one extra publicationPulls
read; scalar preparations/values and canonical work stay unchanged. The same
Debug profile reproduces both failures after restoring the original tag paint
behavior, so this is independent of the empty-tag update guard. Original-paint
control: `build/performance-sync-attribution/empty-curve-tags-integration/`
`navigation-baseline/{gui.log,receipt.json}`; guarded full run: `tags-main-regression`.
The assertion remains intact. WaveformSurfaceModel::install counts even a
same-columns authored completion before its preparation early return; an inspector/
selection-authored notice is a compatible source route, but the exact triggering
notice is not established. No numeric preparation or visible tag loss was observed.
Keep this bounded regression separate from empty-layer pixel/work-count acceptance.

### Surface minimum priming-click assertion — open, intermittent

The first captured native surface-authoring regression with completed-round
adoption failed at tst_surface_authoring.qml:263: Magnitude/Time minimum initial
click selected 0 vertices, expected 1, before either held movement. Evidence:
`build/performance-sync-attribution/surface-overlay-completion-integration/`
`surface-window-regression/{gui.log,receipt.json}` (18 passed, one failed).
The unchanged focused row passes, and the complete unchanged fixture without PNG
capture passes all 19 checks. No warning/crash occurred; cause and attribution
remain unestablished. Preserve the failed run and keep the assertion intact.

### MutedTrumpet processed 2D output differs between frontends — open

Actual Release standalone stock-profiler captures show similar authored curves
and 3D surfaces, but markedly different processed Waveform2D amplitudes and
Spectrum2D bars/tail before and after a physical Blue drag. Same preset bytes and
1920×1016 clients; C1 inspection establishes Time/PostFX/641 columns. Shipping Qt
numeric recipe/device state was not inspected in that cohort, so cause and exact
numeric equivalence remain unestablished. Evidence:
`build/performance-sync-attribution/stock-muted-01/{c1,qt}/{plan,drag}/`
`{before,after}.png`, context/launch JSON and `comparison.json`. Investigate after
the current measured GUI scalar-preparation scheduling correction; do not alter
shared DSP from screenshots or treat this cohort as exact numeric parity.

### Scalar fractional zoom at DPR2 exceeds strict original-pixel bound — open

Expanded scalar RHI coverage on NVIDIA 535/OpenGL finds four fractional-zoom
styles exceeding the unchanged two-channel-step C1 bound (maximum 5–6). All
differences above two steps lie on physical row 369, ending at the native quad
triangle boundary; default-size DPR2 images and saved RGBA programs pass. Both
basic/threaded runs reproduce it. A native alternate-diagonal control preserves
the same failures and was reverted. Cause and pre-offload attribution remain
unestablished; no shader/math approximation or threshold relaxation was applied.
Evidence: `build/performance-sync-attribution/scalar-render-preparation-integration/`
`rhi-{basic,threaded}-dpr2`, `dpr2-source-diagnosis` and `dpr2-diagonal-control`.
The separate clipping assertion used logical points against physical image
coordinates; converting those test points by actual DPR fixes that oracle and
passes in Release. Keep the fractional comparison intact for follow-up while
continuing the independently verified GUI/render scheduling correction.

### Original Phase rasterizer crashes on input after repeated preset replacement — open

The new original transport characterization reaches two ordinary FileManager
MutedTrumpet loads and observes correct retained transport progress (0, then
0.37, independently of restored Time 0.80100894). A subsequent Red-axis acceptance
segfaults in the existing original harness. GDB shows `VertCube::getFace` with an
invalid cube pointer, through `TrilinearMeshSlicer`, the Phase GraphicRasterizer,
`GraphicPlaybackPreparation::update(Domain::Phase)` and
`PlaybackPanel::doPostCallback`. A stale graphical mesh borrow after replacement
is suspected; full-app attribution/root cause is not established. No DSP,
topology or rasterizer repair is included in the native display-selector work.
Evidence: `build/performance-sync-attribution/transport-display-selection-integration/`
`original-first/{process.log,receipt.json}` (33 passed assertions before fatal
SIGSEGV), and `original-crash-debug` (parent-owned GDB stack). Preserve this failed
sequence. Characterize quiet load retention and fresh, correctly composed pointer
policy separately; do not force/rebind a cached phase mesh to certify that sequence.
### Spectrum hover regression entered the playback bar — test observation corrected

During the transport display-selection slice, the unchanged
`tst_spectrum2d.qml::test_originalHarmonicHoverReadoutMagnitudePhaseAndLeaveStayQuiet`
fails at line 384: after moving outside, the console shows `Set playback position
(left), Set view depth (right)` instead of retaining the last harmonic readout.
The full current Debug window run has eight passes and this one failure; an
isolated run reproduces it. The preceding Release binary reproduces the same
hint replacement with the unchanged HEAD QML (its binary SHA matches the prior
scalar-preparation Release receipt). This establishes an earlier reproduction,
not an exact Debug source A/B. Actual Main captures show that window `(2, 2)`
belongs to the live playback bar, whose hover entry correctly publishes this
hint. The test now exits through the noninteractive console and asserts that
target lies outside the Spectrum plot. The strict last-readout and pixel checks
remain. The complete Spectrum window suite now passes nine reported checks,
without diagnostics or skips; no production hover behavior changed. Evidence:
`build/performance-sync-attribution/transport-display-selection-integration/`
`spectrum-{gui,hover-isolated,hover-prior-release,gui-correct-exit}`, with binary
provenance beside the prior-Release receipt. No test expectation was relaxed.
### C1 automation empty connection raises SIGPIPE — observed, outside frontend scope

A debugger setup probe connected to the owned reference app's agent socket to
read peer credentials and closed without sending a JSON command. The server's
reply hit `SIGPIPE` in `__libc_write`; continuing with normal signal delivery
terminated that owned process. This was a malformed tool-side connection, not a
preset or normal pointer crash. The retry used only the existing valid Session
client, completed the held-source observation and exited normally. Preserve the
failure in `build/performance-sync-attribution/c1-release-held-shape/gdb.log` and
`setup.json`; protocol hardening is not a prerequisite to the Qt frontend work.

### Scalar fractional zoom at DPR 2 exceeds original-pixel tolerance — open, pre-existing

The scalar upload-ownership verification finds four saved-style fractional-zoom
comparisons above the existing two-channel-step limit at DPR 2: styles 0, 1 and 3
reach six steps, and style 4 reaches five. Both basic and threaded render loops
reproduce them. The other nine scalar cases, including ownership and lifecycle,
pass. An artifact-only control restores the exact HEAD texture-upload member
with the same current compilation/link context; it reproduces the same four
failures. All 28 saved-style native images are pixel-identical between the
retained-image upload and that prior byte-copy path. No tolerance was changed.
This establishes a pre-existing original/native fractional-DPR discrepancy;
its cause remains open and no coordinate or shader change is included in the
storage-ownership correction. Evidence:
`build/performance-sync-attribution/scalar-payload-retain-integration/`
`{rhi-basic-dpr2,rhi-threaded-dpr2,byte-copy-basic-dpr2}/process.log`,
`upload-control/receipt.json` and `byte-copy-control-pixel-comparison.json`.

### Surface group reload checks passive context too early — addressed in test

The current reload collider test originally failed `REQUIRE(rebound != nullptr)`
for Wave and magnitude Spectrum after normal Cello reload. A valid retained 3D
overlay does not promise a passive inspector context. Both actual 2D companions
exist; a quiet witness shows current matching storage/mesh/targets, both checked
index callbacks, empty selections/frames and fully settled products before the
first new input. The earlier completion-order hypothesis was source-supported,
but the precise earlier queue transition was not traced.

Every normal press captures checked frames/context before dispatch. The existing
first selection press succeeds and produces a current-generation context with a
collider distinct from the retired warm one and an empty borrow set. The test now
requires those safety facts at that actual capture point, validates any passive
nonnull context too, and rejects the retired warm context. It retains the exact
three existing selections, two changed group updates, one commit and mesh Undo;
no setup event or shipping change is added. The case passes all 298 assertions;
the complete related selection passes 32 cases/3,280,774 assertions without skips.

The temporary 104-line diagnostic is removed from source and retained as an
artifact. Earlier strict failures, a historical passing executable and two
private-access diagnostic compile failures remain recorded. Evidence:
`build/qt-surface-reload-context-integration/verification.json`. Initial reports
remain under the Envelope coordinate integration evidence referenced there.
## Fixed — restored Envelope 3D rail remained masked after Undo

The actual C1 SimpleBass Volume/Red non-marker Delete/Undo probe restored all
32 vertices, four cubes and eight intercepts, but its completed Undo frame painted
only six rail strokes. The stale retirement mask rejected restored cube2. Native
shared projection correctly produced eight, exposing the original defect.

Interactor now owns one constant-time retirement-mask predicate shared by record
replacement and admission. After auxiliary preparation, a raw snapshot with empty
intercepts, curves and color points has no remaining topology borrows. Such an
empty snapshot releases the mask even when its publication identity is unchanged.
Auxiliary-pending and old nonempty snapshots retain their existing protection.

The direct original regression first failed only restored-cube admission, then
passed after the fix. The original Volume Erase, held old nonempty Time snapshot
and existing surface Erase regressions pass 178,692 assertions in four cases.
The new original capture explicitly supersedes only this bug's visual behavior;
the earlier independent reference remains immutable. Native full acceptance is
recorded separately with the frontend slice's final verification.

Evidence: `build/qt-envelope-scratch-coordinate-integration/volume-erase-restored-admission-red`,
`volume-erase-restored-admission-green` and `volume-erase-corrected-reference.json`.
The initial mismatch and independent analysis remain under `volume-erase-full-proof-first`,
`volume-erase-paint-diagnostic` and the Envelope surface topology audit directory.


## Open — original Envelope 3D Create retains the old rail for held movement

The actual SimpleBass Volume/Red public right Create at (256,96) adds cube4 and
eight corners at Phase0.384106, but Down return retains old cube2 / vertex16.
Two held updates move that old rail from Phase0.3205374 to0.3271599 and0.3337824;
the inserted cube does not move. Two public Undo/Redo transactions restore exact
baseline/released membership and values. This is an original behavior observed
before native Create admission. Initial adoption sets the new current, then the
outer mouseDown locates against retained pre-insert pairs and restores old cube2.
The first drag adds that current to selection. Preserve this original ordering;
no select-new repair or collision change is part of the parity slice.

Evidence: `build/qt-envelope-scratch-coordinate-integration/volume-create-original-first`,
3,953 assertions in one actual original case with a 19-phase owning capsule.
`workingCreateGestureObserved=false` records the missing new-cube movement,
while insertion and old-rail updates are explicitly accepted and observable.


## Open — inherited minimum Unison Single layout and original resize capture limitations

The actual original Unison component at 210×49 gives each Single knob only 6×7
pixels, with overlapping value/caption ink. Native Main reproduces those bounds
at 880×540; original standalone Main at its supported 960×650 minimum has the same
210×49 row. Normal 332×72 Single has 34×34 knobs. This is inherited geometry, not a
native font regression. Preserve the original layout during parity work; a usable
minimum Single composition requires a separately scoped responsive layout change.

Original normal OS captures are valid. At the supported minimum, an overlapping
GL/grid surface covers the row in whole-window/OS captures, despite positive
component bounds and no logged assertion. The separately captured actual CPU
Unison component proves its own paint/geometry only; it does not establish clean
whole-window GL composition. An earlier below-supported-minimum resize to 880×540
lost the IPC response; its cause is unestablished and it is not an accepted crash
or minimum-paint proof.

Evidence: `build/us-c1-supported-dpr1/receipt.json` (four states, twelve images,
stable named inputs), `build/us-c1-visible-retry-dpr1` and its saved parent console
`build/qt-text-final-audit/c1-visible-retry-console.log`. Native fresh/long values,
Voice 10 focus and keyboard checks pass at both scales under
`build/us-qt-before-keyboard-dpr1` and `build/us-qt-before-keyboard-dpr2`.

A separate artifact-only selector attempt observed indices9→7 after one physical
decrement click, failing `tst_unison.qml:122`. Its cause is still open; ten voices
had already been added successfully. Keyboard9→8→9 and the unchanged full routed
suite pass. Preserve `build/us-qt-before-voices-dpr1/gui.log`; do not infer a
seven-voice limit or describe keyboard success as a pointer fix.


## Fixed — Envelope group movement used a retired collider after preset reload

The actual Main Envelope/Guide/Delay Save As/reopen sequence exposed a later group
handle crash. GDB reproduced SIGSEGV in `CollisionDetector::updateSelectedVerts:91`,
through `MeshSelectionTransform::apply` and `EnvelopeEditSource::captureSelection`.
The Envelope source retained one point-drag collider across document replacement,
so its cached cube pointers outlived the mesh. Retirement now installs a fresh Key
collider before its final scalar-retirement callback, following the existing
surface-owner lifetime. Checked old contexts remain rejected. No collision math,
movement, mesh copy or preparation algorithm changes.

The focused actual window sequence first crashed, then passed at DPR1/2 and in
Release, including two subsequent group moves and exact Undo/Redo. The model
regression first failed the collider-identity boundary (95/96 assertions), then
passed all139 assertions with fresh empty ownership. The wider model run passes
22 cases/900,393 assertions, with seven occurrences at the already recorded
MeshVertexMovement.cpp:205 rollback-assertion site; it is not diagnostic-clean.

Evidence: `build/cross-region-group-red`, `cross-region-group-green-dpr1`,
`cross-region-group-green-dpr2`, `cross-region-release-green`, and the model RED/
GREEN receipts below `build/`. `build/cross-region-envelope-gdb/process.log`
pins the stack; its wrapper exit0 after the signal and absent test Totals are
explicitly not accepted as a pass. Final proof is collected under
`build/qt-preset-cross-region-closure/verification.json`.

## Open — existing Envelope middle-capture checks fail in the wider window suite

The pristine be162582 fixture reports14 passes/3 failures; the collider-fixed
fixture completes without crashing and reports15 passes/the same3 failures.
The unchanged middle tests fail `input.pressed && !owner.pressed` (one also checks
`owner.pressedToken === 0`), at current tst_envelope_points.qml:1174,1234,1315.
The logs do not identify which operand failed. Their cause remains open; these
runs are not labeled full-suite GREEN. Exact old/current function hashes and
predicates are in `build/qt-preset-cross-region-closure/baseline-middle-qualification`
and its separate `after-fix` addendum. No capture, focus or model fix is inferred
from that comparison.


## Open — legacy MorphSlider paint fixture lacks the morph document owner

A broad C1 `[cycle][morph][presentation]` run stops in
`TestHSliderPresentation.cpp:302` with `JUCE Assertion failure in SingletonRepo.h:56`
then SIGSEGV. Its PaintHarness registers constants, graphics and assets, then
constructs MorphPanel without CycleMorphDocument, which that unchanged constructor
now requires. This is a source-backed fixture dependency finding, not a new native
shortcut or paint defect. No fixture reconstruction or test removal is included
in the shortcut slice. Evidence: `build/morph-policy-original-presentation-regression`.

The explicitly selected four Morph frontend geometry cases and actual C1 command
registration pass 722 assertions in five cases under
`build/morph-policy-original-five-regression`. That narrower result does not
establish a passing broad presentation suite. The rendering-fixture issue remains
open for the authorized redundant-test/fixture maintenance scope.


Disposition — authorized rendering-test pruning: the obsolete instrument-bound
Morph paint case is retired after moving its independent frozen overlay oracle
and all 36 semantic states into the retained native rendering case. Exact numeric
geometry/eye/ink checks and existing cross-toolkit pixel qualifications pass;
the old same-C1-backend exact bitmap calibration is explicitly retired. The two
unchanged C1 base-slider cases pass 86,521 assertions and nine native rendering
cases pass 104,635 assertions without diagnostics. No shipping dependency or
rendering behavior was changed to satisfy the broken fixture. Evidence:
`build/qt-rendering-test-prune/verification.json`.


## Open: native Transport-menu keyboard highlight after capture (2026-11-18)

The separate Release Transport regression reports physical Down leaving popup
currentIndex at0 instead of2 after the menu capture. Result:3pass/1fail/1live-audio
opt-in skip; log `build/nav-release-transport/gui.log` and sealed receipt beside it.
The previous endpoint run passed this case. Current navigation adds no Down
binding; the failure's cause remains unproven. Main or popup activity after capture
is a bounded follow-up, not an established diagnosis. No product fix, assertion
relaxation or broad rerun is introduced for the navigation slice. Repeated GUI
verification was stopped at the user's request for targeted tests.

## Original Waveform3D Axe drops split-face point storage (2026-11-18)

Status: membership and initial-selection defects addressed in the original path;
native Axe extraction remains open. The real Cello /
Time / primary-Time key6 + left-down path changes 5 cubes to 6 while retaining
only 40 stored vertices; child corners reference absent IDs40–43 and owners still
name removed parents. The new original-only witness stops at reciprocal/storage
membership before dragging: 661/662 assertions pass, with sixteen
`JUCE Assertion failure in VertCube.cpp:382` messages and one legacy VertCube leak.
Evidence: `build/axe-original-window-atoms/receipt.json` and
`build/qt-axe-next-design/original-run-window-atoms/wave-primary0-rt1-active-cello-axe.cut.json`.

Cause: `Interactor3D::sliceLines` ran duplicate cleanup/`Mesh::validate` against the
old cube vector before appending children/removing parents. The candidate moves
those existing vector edits before cleanup; geometry/Glue/history grouping stay
unchanged. Qt Axe remains unexposed until a valid original prefix and shared
ownership extraction are verified. See `cycle-v1-native-axe.md`.

The same witness after ordering correction passes valid positive membership, then
fails first movement because the initial queued UpdateCubeVectorAction clears the
new selection (IDs0/40 become empty). Evidence:
`build/axe-original-order-fix/receipt.json` (1583/1584 assertions pass). Axe's new
opt-in initial-phase retention keeps that selection; Undo/Redo still clear it via
existing haveUndone state. The unchanged full witness is the next gate.

The unchanged full witness now passes 6,453 assertions, including two changed held
moves and exact ordered transform/cut Undo/Redo, with stable inputs and exit0:
`build/axe-original-retained-selection/receipt.json`. A single legacy VertCube
leak assertion remains at teardown (raw cut history retains a removed cube). It is
not a clean diagnostic run; checked owning cut/history extraction remains required
before native Axe acceptance.

## Forced Envelope capture teardown diagnostics (2026-11-20)

The isolated four-case source capture exceeded its120-second wrapper limit while
rewriting a21MB Envelope evidence capsule. The wrapper then stopped the nested
X server; the terminated original test process reported leaked JUCE statics and
juce_Singleton.h:62 during forced teardown. This is not a normal app teardown
result or evidence of a new Axe leak. Artifacts: build/axe-focused-original-display/receipt.json
and build/axe-focused-original/process.log. The run is incomplete, not passing.
The separate normal NoHit/registration run passes without diagnostics.

## P3: Trimesh pointer-ownership test cannot resolve its centre vertex

On 2026-10-18, the focused `CycleV2_tests` case "Trimesh controls own expanded
pointer interaction" failed reproducibly at `TestTrimeshNodeDsp.cpp:3353`:
`findVertexSelectionAt` returned false for the centre of the expanded wave
panel. The preceding control-routing assertions pass, and the contextual morph
keyboard suite plus the app fixture pass. Current status: open and incidental
to the keyboard-focus work; stabilize the test mesh/panel selection fixture or
correct the hit-test expectation.

## P3: Background Cycle V2 comparison GL assertion can precede first render

On 2026-10-19, `cycle-v2-agent-cyclogram-comparison.json` passed its shelf,
card, and capture-count assertions but reported
`comparison.cards.0.surfaceView.contextCreateCount == 0` while the agent app
was in the background. The focused launch gave the same result. A separate
frontmost OS capture then rendered both sample and Spy surfaces correctly
(`.context/shelf-os.png`). The app-side screenshot was black in the background
run. Current status: open as an automation timing/focus issue; no surface
rendering change was made for the elective shelf correction.

## P2: Envelope morph gestures did not publish after dimensionality was introduced (resolved)

On 2026-10-20, native keyboard focus selected Red and the Left key changed the
Envelope editor's Red value to 0, while the graph retained 0.5. The complete
curve control publication omitted `dimensionCount`, so graph validation rejected
it. Envelope publications now retain that setting; the editor transaction test
checks the durable morph value, dimensionality, and Undo. Evidence:
`.context/native-keyboard-diagnostic.log`. Current status: resolved in the
mesh dimensionality refinement.

## P3: Extended native morph screenshot scenario has intermittent drag delivery

On 2026-10-20, the `with-spies` native screenshot review sometimes retained Red
at 0.68 after a fast 12-step drag toward 0.25 in Yellow/Red mode, while remembering
Red focus. One identical run completed the drag (0.233), Undo, mode changes and
captures. The isolated native morph, keyboard and point-drag smokes pass, as do
the semantic reduced-gesture fixture and editor tests. Evidence:
`.context/native-morph-full-review.py`, `.context/morph-refinement-native-review.log`,
and successful run identity `a10ee2c48615`. Parallel CycleV2 launches also disrupted
some earlier attempts. Current status: open as native fixture/input timing work;
no full native-suite reliability claim is made.

The 2026-10-24 reference zoom follow-up again missed native baseline selection
and scrollbar gestures in the broad replay. The scoped semantic replay pans the
same scrollbar from 0.4771 to 0.5297, keeps its span and analysis unchanged, and
captures the correct fitted view. Artifacts: `.context/reference-zoom-scroll-native/`,
`.context/reference-pitch-zoom-check/`. The focused retained scrollbar check uses
semantic down/two-drag/up events; native input timing remains a separate limitation.

The 2026-10-24 reference navigation native run passed stable selection, expansion,
vertical pan, pitch drag/commit and exact pitch-path/frame restoration by Undo,
then missed the close-button click after resizing to 1000x760. Semantic close
passes. Evidence: `.context/reference-navigation-native/`; this remains part of
the native event-delivery limitation rather than a full native-suite pass.

The Component-row review also missed one native Static-pill click: the intended
Static screenshots still showed 3D. Its corrected capture preparation uses an
in-app mode click and asserts `dimensionCount=0` before capture. Native acceptance
for the relocated Component menus passes for both families. Artifacts:
`.context/native-component-curve-review.py` and `.context/component-curve-native.log`.
This is separate from the passing 85-command mode/row fixture.

The 2026-10-21 shared mesh-layout native review also missed one mode-pill click;
capture preparation now selects the mode through the semantic pointer fixture
and verifies its state. Native curve, toolbar and morph gestures are exercised
separately. Artifact: `.context/shared-mesh-native-pill-click.log`. An earlier
marker attempt clicked its disabled control after Undo cleared the session
selection; the corrected gesture explicitly reselects the original point and
asserts marker availability before testing it. This is a precondition for the
native check, not a change to marker or selection policy.

Incidental 2026-10-21 focused-test failure: the Envelope preview initialization
case expected four logical moving points for a newly created node. New nodes
are Static, so selection contains one logical point and eight replicated physical
corners. Updated that stale expectation; the 27-case suite passes. Native cube
checks also initially read committed Trimesh parameters during a transient drag
and used Envelope's mesh serialization path for Trimesh. The fixture now checks
committed paired coordinates on release, with live child-target movement covered
by the host test, and uses each model's established serialization accessor.

The final cube/scale combined native run (59a695d3392a) completed all six cube
gestures but initially retained the curve hover target on entry to a scale icon.
The scale fixture now settles hover with native movement before its cursor
assertion; the complete four-purpose replay passes (220204b8f788). Actions are
not retried. Actual screenshots confirm hand cursors for available controls and
arrow cursors plus the explanatory tooltip for Pitch/Scratch.

The 2026-10-21 Volume-only scale review reproduced a false cursor-inspection
failure: `inspectPointerCursor` reported the cached curve/NodeCanvas component
while the contemporaneous native screenshot showed a hand over the scale icon.
Evidence: `.context/volume-scale-native.log` (failed attempt) and
`.context/scale-volume-logarithmic-cursor.png`. The scale smoke now verifies
actual native clicks and captures the native cursor for visual review rather
than gating on that stale cached classification. Other cursor smokes retain
their existing checks; the inspector's cached-source limitation remains open.

## Playback cursor verification: existing UI fixture failures

2026-10-24: the `[probe],[envelope],[realtime],[playback-cursor]` audit also
reproduced the existing zero spectral Spy after scratch-cable deletion. The
comparison morph-capture fixture, canvas Spy editor-centering fixture, and
Envelope modulation-bundle connection fixture also failed. A comparison binary
linked the original HEAD versions of EnvelopeSignalProcessor,
EnvelopePitchPreview, ModulationSource, TrimeshNodeAudioProcessor, and
OscillatorRegionTraversalRenderer against the same test harness: all these
failures reproduced. Evidence: `.context/regression-tests.log` and
`.context/baseline/results.xml`; reproducible case names are in
`.context/baseline/cases.json`. The dedicated playback-cursor fixture and cost
contracts are tracked in `cycle-v2-playback-cursors-and-release-previews.md`.

The 2026-10-25 complete-tail follow-up made the playback fixture wait for the
first audition's release tail to retire before changing Envelope dimensionality.
Without that wait, deferred audio-plan publication can adopt after the next
note-on and clear that new voice, making cursor-count assertions race the edit.
The sequential 27-command fixture now passes; no cursor or audio-clock workaround
was added. Evidence: `.context/full-tail-ui-report.json`.

## Existing spectral preview fixture mismatches confirmed during Spy lane work

2026-10-25: a 27-case spectral/detail/timing selection passes 24 cases. Existing
`Magnitude mesh heatmaps consume the full unipolar colour scale` and
`Phase mesh heatmaps convert bipolar values exactly once` fail four exact-color
assertions. `Compact and expanded Trimesh views sample the same spectral source`
fails `compact.columns < expanded.columns` with 1 < 1 on its empty mesh. All
five assertions reproduce in the prior `.context/baseline/CycleV2_baseline_tests`
binary. Evidence: `.context/spy-harmonics-tests.log`,
`.context/spy-harmonics-baseline.log`, `.context/spy-harmonics-baseline-compact.log`.
The new solid-lane, DC exclusion, contrast and actual-app annotation checks pass.

## Cursor continuity verification: window video recorder failure

2026-10-25: isolated coordinator runs with `--video` exited before producing a
fixture report or video, reporting only `Video recorder failed:` with empty
stderr. The same 129-command fixture runs through `--clean` without video.
Evidence: `.context/cycle-automation/cycle-v2/bc957235467c/run.json` and
`.context/cursor-flicker-before-ui.json`. No app assertion or crash was observed;
the recorder failure remains outside the cursor fix. Temporal verification uses
per-callback regression tests and repeated actual-app state samples.


## Trimesh component snapshots omit the OpenGL surface

2026-10-27: an isolated keyboard-cursor fixture's in-app canvas screenshots
showed a black expanded Trimesh surface and no overlays, despite valid surface
samples and cursor state. Native PID-scoped ScreenCaptureKit captures of the
same Red view show the full waveform/harmonic surface, strip and both diamonds.
Evidence: `.context/trimesh-keyboard-diamonds-red.png` versus
`.context/trimesh-keyboard-diamonds-native.png`, plus
`.context/trimesh-keyboard-diamonds-spectrum-native.png`. State assertions pass;
use native capture for Trimesh visual verification. No app assertion or crash.


## Envelope direct GL surface covered by editor background (fixed)

2026-10-27: removing Envelope 3D snapshot readbacks initially left the editor's
opaque background over the direct GL surface. The user reported invisibility;
an isolated native capture confirmed valid sampled data/texture counters with
no visible surface. The editor now excludes both GL panel regions from its
background. An actual editor paint test protects the transparent 3D region;
normal/compact native captures after zoom/context reload verify visibility.
Evidence: `.context/playback-render-envelope-native.png`,
`.context/playback-render-envelope-compact-reload-native.png` and
`cycle-v2-playback-overlay-render-cost.md`.

The same audit's broader `Spectral Trimesh panels share pitch-dependent
LogRegions coordinates` test expects three columns for a dimension-zero node
and gets one (338 values vs 1,014). This reproduces in the pre-existing baseline
binary. Evidence: `.context/playback-render-existing-test-baseline.log`. The
focused cache, Guide, viewport and playback checks pass.

## P3: Expanded Trimesh top pane crowds out its surface at 1000x700

On 2026-10-23, `cycle-v2-agent-reference-surface-click.json` opened `timeLayer1`
from `baroque-flute` at 1000x700 with two reference cards. The upper Trimesh
surface narrowed to roughly 55 px while its fixed controls occupied the rest
of the row; the Type selector also crowded the dimensionality selector.
Reference selection and both rendered cards passed. The tray and its new
30 px disclosure share the previous 284 px height budget. Evidence:
`.context/reference-small-editor.png`, `.context/reference-surface-report.json`.

Current status: open; inspect the expanded editor's minimum size and control
allocation independently of reference browsing and tray disclosure.

## P3: Pointer automation cannot encode the Command modifier

On 2026-10-24, the reference pitch zoom check sent an unmodified wheel event;
it correctly changed horizontal zoom rather than the expected vertical range.
Vertical wheel zoom requires Command. CycleV2AutomationInput::pointerModifiers
reads a boolean `command` from the same payload whose `command` string selects
the operation, so a request cannot supply both values. Evidence:
`.context/reference-pitch-zoom-wheel-failure/commands.jsonl`. Native vertical
thumb dragging passes. Resolved 2026-10-27: pointer modifiers accept the boolean `cmd` alias; the Spy
waveform fixture verifies amplitude wheel zoom through this encoding. Production
zoom semantics remain unchanged.

## P2: Reference rendering could overwrite pending scrollbar movement

During the 2026-10-24 linked-navigation checks, repeated horizontal scrollbar
movement intermittently kept its old position. The GL preparation hook refreshed
the pitch rasterizer and scrollbar ranges before JUCE delivered the range change.
Reference preparation now runs on loading/history restoration and interaction;
the render hook consumes the already-prepared curve. The focused reference-views
check covers two surface pans, two pitch thumb-drag updates and wheel zoom from
either plot. Evidence: `.context/reference-views/result.json`. Status: resolved.


## Spy waveform verification: existing fixture failures reproduced

2026-10-27: the broader `[probe],[waveform],[canvas][performance][cache]` run
reproduced the three failures already recorded under “Playback cursor
verification: existing UI fixture failures”: unchanged comparison morph capture
(`TestSignalProbe.cpp:403`), zero spectral Spy after scratch-cable deletion
(`TestNodeCanvasAuthoring.cpp:422`), and canvas Spy editor centring
(`TestNodeCanvasArchitecture.cpp:177`). Evidence:
`.context/spy-waveform-focused-tests.log`. The new waveform and release/cache
cases pass in `.context/spy-waveform-verified-tests.log`.


## Output Spy view selection could retain the previous presentation

2026-10-28: switching the default output Spy Spectrum → Cyclogram → Waveform
could retain cyclogram pixels while the Waveform menu item was checked. The
selected output view is presentation metadata, so these changes share a graph
revision. Refresh deduplication omitted that view and skipped the new capture.
Before-fix evidence: `.context/waveform-mode-reproduced-report.json` records
`outputSpyView: waveform` with `waveformSamples: 0`. Resolved: the presentation
request fingerprint includes the output view. The 85-command Spy waveform
fixture verifies repeated changes and actual waveform presence/absence without
a graph edit. Evidence: `.context/spy-waveform-contrast-ui-report.json`.


## Surface appearance verification: inactive native popup menus

2026-10-28: the first 26- and 56-command menu runs passed, but repeated isolated
runs intermittently dismissed popups before keyboard selection. Coordinator
launches deliberately set `activates = false`; JUCE closes background-app menus.
The foreground helper could not raise/activate this session’s window (AX -25206
and foreground-PID failure). Evidence: `.context/surface-appearance-native-ui.log`.
No production focus or launcher workaround is retained. The canonical appearance
fixture selects through the same dialog handler used by popup callbacks, and
checks routed dismissal, saved state, screenshots and unchanged rendering work.
Native menu focus verification remains session-dependent.


## Spy waveform on Global Input falls through to cyclogram (resolved)

2026-11-01: Baroque Flute's authored Spy taps Global Input. Repeated Time /
Waveform / Spectrum switches retain zero raw waveform samples while Waveform is
selected (`.context/waveform-authored-before.json`). Global Input exposes the
mixed signal through prepared output views, which the waveform observer did not
read. Capture now uses that buffer when newly produced outputs are absent; the
continuous-capture test covers nonzero direct and global samples. The focused
actual-app regression is `cycle-v2-agent-global-input-waveform.json`.

## Spy reuse verification: existing broader-test failures

2026-11-02: the broader Spy/presentation selection reproduces the previously
recorded comparison morph-capture failure (`TestSignalProbe.cpp:405`), scratch
spectral-cable deletion failure (`TestNodeCanvasAuthoring.cpp:422`) and Spy editor
centring assertion (`TestNodeCanvasArchitecture.cpp:177`). Evidence:
`.context/spy-reuse-broad-final.log` (111/114 cases pass). The initial fourth
failure was an outdated 44 px detail
plot offset, predating the 32 px mode-selector header; that assertion now checks
76 px. The focused 58-case waveform/presentation selection passes. The same
three incidental empty-Guide `SignalBuffer.h:123` assertions recur in the broader
selection; their existing investigation remains in `audio-bugs.md`.

## Resolved: Hover checks encountered stale native component targets

2026-11-02: native movement over the performance MOD wheel reported the correct
screen coordinates but retained `NodeCanvas` as the component under the pointer.
Console help was empty or retained the previous control. Console lookup now uses
JUCE component hit-testing at the current screen position in the active window.
The same run exposed a stale Trimesh control test fixture: it expected all morph
rows while omitting `dimensionCount`; that fixture now explicitly selects 3D.
Evidence: `.context/check_console_hover.py`, `.context/console-hover-tests.log`.

## Resolved: Startup during an in-progress rebuild used inconsistent layouts

2026-11-02: a first automation build launched after a header changed while that
build was compiling. `MainWindow::updateDocumentPresentation` crashed copying
`workspace->graphFile()` before socket readiness. Completing an incremental
rebuild after the header edit resolved startup; the read-only fixture then passed
all seven commands. Crash: `CycleV2-2026-11-02-121909.ips`; fixture evidence:
`.context/topbar-current-report.json`.

## P3: Old canvas hover fixture addresses a removed node

2026-11-02: `cycle-v2-agent-hover-help.json` cannot resolve
`node:magnitudeLayer1Process` in `old/stengah.cyclegraph`. Synthetic pointer moves
also produced status/hover request totals of 2 instead of 1 while the native
pointer timer remained active. Evidence: `.context/console-canvas-hover-report.json`.
Current focused status/editor cases and real-pointer control-hover checks pass.
Repair the fixture's graph targets and establish one authoritative pointer source
before relying on its exact synthetic repaint counts.


## Intermittent isolated Spy export dispatch rejection

2026-11-03: Bright Lead 7 / Icy Hot (Raw), linked user pattern
`user-491e097a01694be28b5e650838472c2d`, 1080p/30 fps export stopped after 83
completed frames. Request 87 returned `Could not dispatch Cycle V2 session
request`; this is the MessageManager::callAsync false branch in
CycleV2AutomationSessionTransport.cpp. No new CycleV2 crash report or assertion
was found. Completed PNGs/audio and the failed-frame manifest are retained in
`.context/bright-lead-7-icy-hot-raw-1080p`; scoped runner evidence is
`.context/cycle-automation/cycle-v2/f5b456b0e405`. A separate Stengah export
continues through the same API. Cause not established; retry in an isolated
release instance before attributing this to render data or performance.


Release retry result: isolated run `67e7bd389d04` completed the full 150-frame
Bright Lead 7 sequence, including the previously failed frame 83, in about
50 seconds. Its run record confirms the standalone-release bundle. Matching
preset-pattern identity, dimensions, frame times, WAV length and MP4 audio/video
durations pass in `.context/bright-lead-7-release-1080p/verification.json`.
The original dispatch failure remains intermittent and unexplained; no transport
code was changed based on this single occurrence.


## Resolved: editable export window could mix presets into a Spy movie

2026-11-04: Mysterie-2's batch movie visually switched among presets while its
source snapshots and media checks remained valid. A hidden-window rerender from
identical snapshots matched the first nine frames, then differed for 381 of 390;
WAV bytes matched exactly. This supports the user's report of interacting with
the editable render instance, though the old export had no revision journal.

Export now pins the monotonic document revision returned by openGraph and checks
it on each renderSpyFrame before capture/write. A real preset-switch test rejects
the changed document without writing a PNG (`.context/mysterie-guard-proof.json`).
The clean copy `.context/mysterie-2-clean-1080p/sequence.mp4` ran with its owned
PID hidden and revision 2 checked throughout. The original montage is preserved.

## Resolved: MIDI playhead fixture assumed a short pattern library

2026-11-07: after merging #202's 25 saved patterns, the playhead fixture could
not resolve `workspace.sidebar.pattern.factory-basic-keys`: the row was below
the visible list. The fixture now selects the existing Keys tag before choosing
that pattern. Editor scrubbing and Space commands themselves passed in the
initial run. Evidence: `.context/cycle-automation/cycle-v2/e02dcf995ed5/report.json`.

The same merge changes clean exec to own a scoped app session. The waveform
check's persistent-instance lookup returned no identity; it now looks up the
coordinator record by the supplied exact PID and socket, retaining the existing
native helper's identity validation. No application crash occurred.

## Resolved: console partial repaints left a dark rectangular fringe

2026-11-07: the user's crop in `.context/attachments/tLWZUI/` shows dark edges
around the console text region. Status repaint invalidated an expanded two-pixel
margin while filling only the inner rectangle. Both now use the same integer
bounds. The native hover check passes and `.context/console-seam/footer.png`
shows a continuous grey footer without the inset rectangle.


## MIDI editor tempo-entry test focus (2026-11-07, resolved)

The direct-entry unit fixture initially called `Label::showEditor()` without a
visible peer, producing JUCE `Component.cpp:2694` focus assertions. Mounting the
fixture on a temporary desktop peer before editing resolves them; 1,632 focused
assertions and native tempo-entry/cancel verification pass without assertions.
No production focus workaround was added.

## Open: pre-existing empty demo-model graph fixtures fail and one serializer test crashes

During the usability-polish run, `Compiled Output gain changes the graph audio
payload` produced only zeros and `Trimesh guide gain gesture publishes prepared
gain and undoes as one edit` could not attach its Guide. Both reproduce on the
untouched b87afb37 baseline in `.context/polish-baseline-failures.log`.
`A Trimesh vertex edit has a localized canonical JSON diff` independently
reproduces SIGSEGV on that baseline (`.context/polish-baseline-crash.log`).
Several broader graph fixtures also reference missing/changed factory presets.
These fixtures need current populated domain data; new output regressions use
populated factory or mesh-owner fixtures. No production fallback is justified.


### Existing scratch-cable Spy test fixture has empty source data

2026-11-11: `Deleting a scratch cable refreshes an observed spectral Trimesh`
fails at TestNodeCanvasAuthoring.cpp:422 because attached/detached captures both
contain only zeroes. Independently reproduced on b87afb37 with its separate
baseline executable; evidence: .context/gain-spy-baseline-debt.log. Encountered
while checking Gain-to-Spy amplitude; no production workaround added.


### Existing editor-centering assertion in dock fixture

2026-11-14: `Canvas spies leave the full canvas available` fails the expanded
editor center equality in TestNodeCanvasArchitecture.cpp:179. Independently
reproduced on b87afb37 at the same assertion (line 178 there); evidence is
.context/curve-sidebar-baseline.log. Found during sidebar alignment checks;
no editor-placement workaround added.

### Existing time-Spy contrast fixtures disagree with current material defaults

2026-11-14: `Signal spy heatmaps reveal low-amplitude time signals`, `Signal spy
heatmaps normalize time-signal contrast across gain`, and `Signal spy heatmaps
preserve detail above unity gain` fail four assertions with the current default
material. Rebuilt the tests with the exact unchanged HEAD NodePreviewRenderer
and reproduced all three failures before the Spy display-gain change. Evidence:
.context/spy-clarity/exact-baseline-tests.log. Explicit-style display-gain and
spectral mapping coverage is verified separately; no unrelated material-default
change was added.


## P3: Saved PWM Lead reproduction has an unterminated voice path

Kelowna-v1's existing `cycle-v2/content/presets/test/pwm-lead-broken.cyclegraph`
was preserved while integrating local preset edits on 2026-12-13. The built
`CycleV2GraphMigrator <fixture> /tmp/pwm-lead-validation.cyclegraph` rejects it
with `Voice audio path does not terminate at Voice Output`. This is the saved
broken reproduction, outside the top-level factory browser; the regular changed
presets validate successfully. Berlin's merge evidence is in
`.context/kelowna-preset-merge/validation.json`.

## P3: Pattern factory-reference test includes an unreferenced user-named record

The 2026-11-15 MIDI pattern run fails TestPatternLibrary.cpp:162 in
`Factory preset references resolve through the curated pattern library`:
`user-2018b17a6a034c77a16bca4cf61697c4` is present in content/patterns but
is not referenced by a factory preset. The test requires every non-basic record
to be referenced. Content and PatternLibrary are unchanged by the MIDI editing
fix. Evidence: `.context/midi-tests.log`. The focused editor/history/browser
run passes 873 assertions in 36 cases.

The initial pattern-sidebar app fixture also expected `guide1` hover on the
current sitar-pad-2 graph (actual empty), and attempted a Basic Keys row now
below the visible viewport. Evidence: `.context/midi-pattern-sidebar-report.json`
from the first run. The pattern fixture now focuses on visible Basic Bass
assignment; Guide interaction is outside this change.

### Hosted Cycle visual analysis

One debug run of the DAW host test logged VisualDsp.cpp:75 during
post-preset updates for two Cycle VST3s. Spectrogram input postEnvCols had a
NaN at column 10, row 254. Both WAV reports had zero non-finite samples.
Earlier PluginWindow focus and OpenGLContext.cpp:1154 close assertions stopped
after detaching panels before editor teardown.

The two-Cycle program restore fixture also logged VisualDsp.cpp:75 twice
on 2026-12-22 with SimpleBass and Plucked. Both program identities and
the audio reports passed. A subsequent headless run logged the same check
at column 336, row 0. Both WAVs had zero non-finite samples. The visible
debug and release Low Orbit sessions reopened and played without this assertion.

The Happy Arp program-switch checks also hit this spectrogram assertion
twice. The two-instance host fixture logged it at column 0, row 24.
The isolated low note and both mix exports had zero non-finite samples.

The independent automation host test logged the same assertion twice
on 2026-12-22, including postEnvCols column 104, row 0. Reading the float
samples back from both mix WAVs and low.wav found no non-finite values.
The 2026-12-24 device-rate regression run logged column 0, row 24 once
in the debug host fixture. Both mix renders and the low note passed.

### DAW timeline focus in an offscreen test

Calling Workspace::mouseDown on an offscreen component asserted at
juce_Component.cpp:2694. Guarded the focus request with isShowing().
The drag parity test now runs without the assertion.

### Synthetic macOS touch events

A standalone test harness passed mock touches through NSWindow routing
and raised an AppKit exception on missing native event fields. Consuming
the simulated event in a second local monitor after the DAW observer
verified direction, axis lock, lift and teardown. The release app ran cleanly.
