# Cycle V2 UI Bug Notes

## Trimesh fixture crashes on empty geometry

On 2026-12-28, running the Debug `CycleV2_tests` cases individually
reproduced two SIGSEGVs with both the Harmonic default and the renderer
from `fb6e5e3c`. In `TestTrimeshNodeDsp.cpp`, run `Trimesh link parameters
drive mature linked-vertex interaction` or `Trimesh node model preserves
live mesh pointers for equivalent publications`. Both tests access the
first cube or vertex after syncing a factory node without supplying any
geometry. Check the fixture before investigating gestures or publication.

## Resolved. Triple cable test required three active morph axes

On 2026-12-28, `Matching triple routes coalesce into one canvas cable`
failed at TestModulationSource.cpp:579. It asked a default zero-dimensional
Trimesh to accept three modulation routes. Explicitly enabling all three
axes restores the fixture and its existing connection and display assertions.

## Cycle 1 keyboard automation needs a foreground window

On 2026-12-28 a clean background run of the live keyboard fixture returned
note -1 and zero peak at normalized position (0.5, 0.85) on the visible
492 × 82 keyboard. JUCE checks native window containment. Focusing the
coordinator-owned PID with the launch helper under `exec --foreground`
before sending the same gesture returned note 71 and audible output.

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
The 2026-12-28 host automation run reproduced the three canvas failures and
the interaction complexity failure. All three host automation cases passed.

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
`/tmp/cycle-v2-reverb-kernel-logs.txt.raw`. Status: open and unrelated to the
Reverb kernel calculation fix; inspect Linux font discovery/fallback separately.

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

The Strata transport test reproduced the same assertion on 2026-12-27
during an offscreen label capture. The final test mounts the workspace on a
temporary peer and exercises Return and Escape without assertions.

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

The 2026-12-28 Strata parameter grid probe of unmodified Cycle VST3
logged VisualDsp.cpp:75 during preset load, postEnvCols column 0, row 148,
MIDI key 60. The probe returned a peak of 0.15758. The separate two-instance
host test passed its non-finite checks at both rates.

### DAW timeline focus in an offscreen test

Calling Workspace::mouseDown on an offscreen component asserted at
juce_Component.cpp:2694. Guarded the focus request with isShowing().
The drag parity test now runs without the assertion.
Opening the Simplify callout from an offscreen test also triggered this
assertion. The fixture now creates a temporary desktop peer before opening
the modal preview and checks that the preview still exists after dispatch.
The temporary peer test can still intermittently lose the callout while the
fit is pending. In a macOS debug run with seed 2241935636, the Apply safe
pointer cleared at TestAutomationFit.cpp:140 in the selection section.
The full suite passed on rerun. No interactive repro confirmed.
The same temporary peer lost Apply at TestAutomationFit.cpp:181 with seed
468165814 while a separate Strata launch overlapped the test run. The
sequential rerun passed. Seed 2466607226 reproduced the selection failure
at line 181 during a standalone build. The isolated test and full suite
both passed on rerun.

### Synthetic macOS touch events

A standalone test harness passed mock touches through NSWindow routing
and raised an AppKit exception on missing native event fields. Consuming
the simulated event in a second local monitor after the DAW observer
verified direction, axis lock, lift and teardown. The release app ran cleanly.

### Strata audio settings test harness

A background test waited through JUCE's 200 ms callout dismissal timer and
then called Slider::setValue on a deleted control (SIGSEGV). Check the
callout lifetime and exercise controls before background dismissal.

### Strata shutdown waits for an active sample library scan

Release 3e63a0e5, M3 Pro. Point the browser at 100,000 local WAV files,
open it, wait 100 ms, hide it and destroy the workspace. Hiding took about
0.03 ms. Destruction took 5,019 and 5,017 ms on two runs, compared with
20 ms after scanning finished. SampleLibrary owns the pending index past
worker pool destruction. The loop checks thread exit, while JUCE first
requests job exit and waits up to five seconds before stopping threads.
Cancel the pending index before pool teardown and check job cancellation
during traversal. Sorting also needs a cancellation strategy.

Resolved by cancelling the scan before pool teardown, checking every entry
and sorting in bounded runs. Repeating the release probe took 12 ms.

### Strata Backspace after a track change

On 2026-12-27 the workspace navigation test failed at TestWorkspace.cpp:502
with seed 4065952396. Pressing Up and then Backspace before the pending UI
update deleted clip B even though the session had selected clip A. The
shortcut used the clip still bound to the piano roll. It now uses the session
selection. The fixture exercises both immediate and delayed Backspace.

### Distortion toolbar

Resolved while testing Distortion. Constructing the icon title with
  an 8× narrow string triggered juce_String.cpp:327. The accessible title
  now uses ASCII and the debug editor test runs cleanly.

## Strata • FL Studio AU native editor teardown

On 2026-12-28 a stress probe opened Image-Line FL Studio AU 1.154.40,
switched to Strata, then created and destroyed the native view within one
message callback. Both runs crashed on the main thread in MacVclCocoa_x64
during autorelease pool cleanup. The AU exposed no parameters. Three runs
with 650 ms between creation and replacement exited normally. Keep native
view changes on separate UI events in automated lifecycle checks.

### VST3 automation probes, 2026-12-28

The Cycle 1 Strata probe reproduced the existing VisualDsp.cpp:75
spectrogram assertion during preset load. Render reports remained finite.
The first Cycle 2 VST3 probe hit JUCE AudioProcessor bus assertions with
the old effect layouts. Declaring a stereo instrument with no inputs cleared
them. The native editor also hit juce_String.cpp:327 with a non-ASCII
literal. The load button now uses ASCII and graph text is read as UTF-8.
The graph test fixture initially logged juce_Timer.cpp:376 and shutdown
assertions. It now initializes JUCE before creating a processor.

### Cycle 2 VST3 editor teardown (fixed)

Creating an editor without a desktop peer and closing it logged
`juce_OpenGLContext.cpp:1501` once per workspace in `[plugin-workspace]`.
Comparison cleanup now checks for a live GL context before scheduling a
blocking GL call. Hidden canvases already release resources on context close.

The direct window probe also logged `juce_AudioProcessorEditor.cpp:54` when
it omitted the host's `editorBeingDeleted` call after `createEditorIfNeeded`.
Correcting that probe cleared the assertion. The VST3 host closed cleanly.
