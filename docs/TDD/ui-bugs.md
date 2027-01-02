# UI bug notes

## Cycle 2 mesh editor checks

2027-01-02, standalone debug, Baroque Flute. In the Trimesh playhead
fixture, waiting for idle after stepping from vertex 56 to 68 intermittently
reported hover index 1 or 2 instead of 4. Selection stayed on vertex 68.
Removing the idle wait also reproduced a mismatch stepping back from 68
to 56. The selected vertex was correct in both directions. At 1400 × 900, three runs
passed, then two later runs reported hover index 3 instead of 4 at step 6.
The subsequent playhead drag assertions passed.

The baseline and updated test binaries both fail the demo graph Trimesh
Guide assignment checks at TestGraphEditor.cpp lines 517 and 727 for
waveMesh component 2, amp.

During the Envelope ruler change, a stale viewport assertion stopped the
surface test before mesh cleanup. JUCE reported eight VertCube instances
at shutdown. Correcting the viewport expectation for the 20 px ruler
restored normal cleanup.

## Cycle 2 invisible FFT mode targets

2027-01-02, standalone debug, Baroque Flute and default graph, 1400 × 900.
Double-click `node:fft`. The snapshot reports expandedNodeId fft, but
the frame shows only the highlighted node and no mode choices.
Click canvas (795, 485).
The FFT mode changes from cycle to fixedWindow. NodeCanvasEditorCoordinator
routes to TransformCompactEditor::modeAt even though the choices are invisible.

## Cycle 2 EQ gain jumps during a horizontal graph drag

2027-01-02, standalone debug, 620 × 550 editor. Set Band 3 Gain to 0.75
and Frequency to 0.6 in normalized units. On `expanded:eq.panel2D`, press
at (0.71, 114/550), drag and release at (0.72, 114/550). The readout goes
from +15 dB to +5.9 dB with zero vertical movement. EqualizerNodeEditor
accepts starts within 36 px of a marker, then maps the pointer absolutely.
The fifth slider pair also extends to y=560, clipping the thumbs at y=550.


## Distortion meter snapshot timing (fixed)

On 2027-01-02 the debug DistortionEditorTest reported a zero-width input
peak once in the nine-editor suite. Both bars in Drive.png were empty
after the fixed 55 ms wait. The test now waits up to one second for
the first lit pixel before checking both peak widths and plot isolation.

## Chorus detune tooltip (fixed)

On 2027-01-01 opening the debug Chorus editor asserted at
`juce_String.cpp:327` when the ASCII constructor received a UTF-8 plus/minus
sign. The tooltip now describes the pitch spread in words.

## Strata track colour picker timing

On 2027-01-02, running AmaranthDaw_tests '[picker]' during a Release
build failed once at TestWorkspace.cpp:3328. After the Blue swatch press
and 60 ms of dispatch, track colour was still empty. JUCE then asserted
at juce_LookAndFeel.cpp:82. The same suite passed on a separate rerun.

## Inlay velocity separator (resolved)

On 2027-01-02, capturing the debug editor with InlayTests triggered
juce_String.cpp:327. A UTF-8 dash was passed to JUCE's ASCII constructor.
Draw the short separator between velocity fields as a line instead.

## Inlay native editor review (resolved)

Rechecked on macOS on 2027-01-01 in the 940 × 635 debug editor.

- Moving MIDI 84 to 83 used to reset the manual lower boundary of MIDI 60
  from 55 to 58. The boundary now stays at 55 until Auto-map.
- The 50 ms unpitched `Short_C3.wav` now proposes replacing C3 (MIDI 60),
  with distinct millisecond ticks, explicit root acceptance and Resample.
  Tonal samples retain the Cycles preference.
- A drag from (210, 175) to (245, 175) now auditions the one-second
  44.1 kHz source without editing. Dragging the left handle by the same
  distance trims 2,280 frames. Command-Z and Shift-Command-Z round-trip it.
- After panning the chromatic map to x=850 and widening to 960, the view
  retains the same notes at x=869. It previously jumped to x=2206.

The initial review harness omitted `editorBeingDeleted` after using
`createEditorIfNeeded`. Correcting the harness cleared the JUCE teardown
assertion on repeat runs.
## FL Studio import report encoding (fixed)

On 2027-01-01 an unmapped Wave Candy insert triggered juce_String.cpp:327 in
the debug importer. Replaced narrow non-ASCII report literals with ASCII.
Reopening the same project now reports the missing effect without asserting.

## Strata mixed incremental build (resolved)

On 2027-01-01 the history suite crashed in EditJournal::Review destruction
during the older recovery job test. EditJournal.h changed during compilation
of EditJournal.cpp. Rebuilding all dependents cleared the failure in repeated
history runs. No recovery code changed.

## Cycle 2 native last key release

On 2026-12-30 the performance waveform smoke test timed out once at
`test_cycle_v2_performance_waveform.py:108` on macOS after the 800 to 1728 px
resize. The last key registered the press, then one cursor still showed
`cursorReleased = false` after the synthetic mouse up. The same build passed
the complete check on rerun. The cause is unconfirmed.

## Cycle 2 isolated gain dial test (fixed)

On 2026-12-30 the isolated gain paint test created JUCE typefaces without
initialising the GUI and asserted on shutdown. A scoped GUI initialiser now
covers the test. The isolated run and combined UI checks exit cleanly.

## Strata Simplify popover closed during the preview test

On 2026-12-30 a full Strata test run with seed 3502650158 lost the
Apply button while waiting for the selected-run preview at
`TestAutomationFit.cpp:181`. The same full suite and seed passed on
rerun. No change to the popover.

## Strata undo descriptions (fixed)

On 2026-12-30 the reopened mixer test asserted at `juce_String.cpp:327`
when a new description passed a UTF-8 separator to the ASCII constructor.
The description now uses an ASCII separator. The copied project, linked
notes and saved redo tests passed without the assertion.

## Cycle 2 preview save with an invalid parent directory (fixed)

On 2026-12-29 the document history preview test tried to save beneath an
existing regular file. JUCE asserted at `juce_TemporaryFile.cpp:126` after
directory creation failed. GraphDocument now returns failure immediately
and preserves the original presentation, dirty state and journal cursor.

## Strata could route consecutive audio drops to different tracks

On 2026-12-29 the playback suite with seed 1678287117 twice saw three
project children instead of two in `Dropped audio shares one track`.
Dropping at (336, 150) then (336, 160) without a message loop turn
reproduced it in isolation. The second drop used stale row geometry.
Drain the pending workspace update before hit testing. The regression
case now delivers both drops back to back.

## Cycle 2 contextual keyboard fixture stops on the yellow axis

On 2026-12-29 a clean standalone-debug run of
`cycle-v2-agent-contextual-keyboard-shortcuts.json` failed at command 23.
After undoing the red link toggle on sitar-pad, Y, Left and Shift+Right
left `magnitudeLayer1.yellow` at 0.5. The fixture expected 0.200.
This occurred before the sidebar shortcut checks.

## Strata connection glyphs (fixed)

The channel drag fixture in Fold and Mesa showed a garbled close button and
arrow with juce_String.cpp:327 assertions. Decode the glyphs as UTF-8.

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
On 2026-12-31 the mesh and envelope bundle connections failed at
TestNodeCanvasAuthoring.cpp lines 728 and 841 on both 4b724b7c and the
utility naming change. The focused hosted workspace tests passed.

## P3: Selected-capture test assumes an older Baroque Flute probe source

On 2026-12-28 TestDefaultOutputProbe.cpp:190 expected volumeMultiply and
received output. Line 228 expected zero executions of output and counted
one. Check the selected capture contract against the current factory graph.

## P3: Browser tag expectations disagree with the factory library

The 2026-12-28 [preset] run returned no results for Distorted plus Bass
in TestInlinePresetBrowser.cpp:364. TestPresetBrowserPage.cpp:282 counted
eight saxophone entries where the fixture expects seven.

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

## P2: Preset sidebar overlaps expanded Spy detail

On 2026-10-19, open Stengah at 1400 × 950 with the Presets sidebar visible,
then double-click `spy:probe`. The sidebar paints over the left portion of
the expanded heatmap (sidebar ends at x=289; the heatmap starts behind it).
The detail itself renders correctly. Reproduced while verifying raw surface
recipe 21; no Spy layout code changed. App-side capture:
`.context/icy-hot-raw-canvas.png`; passing fixture/report:
`scripts/fixtures/cycle-v2-agent-raw-surface.json`, `.context/icy-hot-raw-report.json`.
Status: open; detail/sidebar overlay visibility needs coordinated ownership.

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

## P2: Repeated BaroqueFlute morph controls stall

The 2026-10-07 repeated BaroqueFlute morph-control fixture logged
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

## P2: Canvas navigation slows at high zoom

Reported 2026-10-02: when zoomed in a lot, navigating the Cycle V2 canvas
becomes sluggish. The zoom level, graph size, and affected pan input have not
yet been measured. Reproduce with canvas performance counters and compare
per-move work across zoom levels before changing rendering or interaction code.
Status: open.

## P3: File assertion during Unison automation startup

On 2026-10-05, both recovered Unison gesture fixtures passed all 33 commands
but logged `JUCE Assertion failure in juce_File.cpp:219`. The Live run also
reported the already documented CoreMIDI startup assertion. The Guide gain
fixture passed all 20 commands without assertions. Logs:
`/private/tmp/salvage-unison-live.log` and
`/private/tmp/salvage-unison-release.log` (complete logs have `.raw` suffixes).
Status: open; the source of the File assertion has not been diagnosed.

## Open: Linux automation startup logs a JUCE absolute path assertion

The Acidic ASan fixture completed successfully but also logged
`JUCE Assertion failure in juce_File.cpp:219` during the initial automation
startup load. That assertion is JUCE's guard against constructing `File` from a
non-absolute path. It did not recur on the Acidic load itself and did not
produce a crash. Repro artifact: `/tmp/cycle-acidic-agent.log`.

Current status: open; identify the startup caller that passes the relative path
and use the existing context-aware JUCE path construction.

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

## P3: vertex selection rect doesn't have appropriate hover cursors on edges or center

## P2: Spy node preview content often doesn't agree with its expanded content

## P3: envelope nodes with a component curve do not render that componetn curve on preset load until expanded

## P2: envelope component curves with randomness do not get randomness reseeded based on unison voice

## P2: a graph update causes the playing audio note to stop

## P3: Cycle2's expanded 'out' spy node at C1 takes about 20x longer to render than Cycle 1's comparable DSP grids

## P2: Moving the view-axis' morph slider on trimesh invalidates and repaints the whole grid

But the grid content cannot change moving this slider - only the 2d editor should be updated.

## P3: Cycle 1 emits leaked-object assertions after preset-churn shutdown

The 2026-09-20 scalar-surface preset-churn fixture completed all seven
explicit preset loads, then emitted three `juce_LeakedObjectDetector.h:104`
assertions during application shutdown. No crash report was produced. Log:
`/private/tmp/cycle-surface-preset-churn-v1-logs.txt`.

Current status: open; the shutdown assertions are separate from
the repaired unison scratch-buffer overrun during preset rasterization.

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

## P2: Full Cycle 2 suite still needs a randomized isolation check

Earlier full runs reported order-dependent crashes, including Signal probe
detail with seed 1137522538, graph connection failures and an unavailable
IR stream. Recheck the full suite with seeds 1137522538 and 3643743595.
The 2026-12-28 focused runs cover individual cases and tag selections.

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

Recheck 2026-12-28. Isolated Cello and three rounds of Organ4, Cello and
BaroqueFlute passed after routing automation through FileManager. Cello
also passed before that change. Keep the original failure unconfirmed.

Current status: open; inspect rasterizer snapshot/intercept ownership while
replacing a loaded mesh. This is separate from the repaired Visual DSP
render-only primary-axis selection.

## P3: With-spies Trimesh morph fixture expects a value absent after load

On 2026-09-18, `cycle-v2-agent-trimesh-morph-selection.json` failed its undo
assertion: it expected `waveMesh.yellow` to return to `0.317`, but the loaded
node reports `0` immediately after `openGraph`, before any editor action. The
source `with-spies.cyclegraph` contains `yellow: 0.317`. Diagnostic reports:
`/private/tmp/causal-morph-initial-report.json` and
`/private/tmp/causal-morph-diagnostic-report.json`.

Current status: open; inspect graph load or parameter normalization. The
fixture's undo value should not be changed until that discrepancy is resolved.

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

## P2: Trimesh selected curve value and layout regressions

On 2026-12-28, the [trimesh] selection still reports 0.32 for the selected
vertex curve after the explicit lookup returned 0.88. TestTrimeshNodeDsp.cpp
also reports two surface colour mismatches and four grid, cube or vertex
control bounds mismatches. Check the current design against these expectations.
See [reproduction filters](playback-and-authoring-reliability.md#verification).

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

## P3: Background Cycle V2 comparison GL assertion can precede first render

On 2026-10-19, `cycle-v2-agent-cyclogram-comparison.json` passed its shelf,
card, and capture-count assertions but reported
`comparison.cards.0.surfaceView.contextCreateCount == 0` while the agent app
was in the background. The focused launch gave the same result. A separate
frontmost OS capture then rendered both sample and Spy surfaces correctly
(`.context/shelf-os.png`). The app-side screenshot was black in the background
run. Current status: open as an automation timing/focus issue; no surface
rendering change was made for the elective shelf correction.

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

The 2026-10-21 Volume-only scale review reproduced a false cursor-inspection
failure: `inspectPointerCursor` reported the cached curve/NodeCanvas component
while the contemporaneous native screenshot showed a hand over the scale icon.
Evidence: `.context/volume-scale-native.log` (failed attempt) and
`.context/scale-volume-logarithmic-cursor.png`. The scale smoke now verifies
actual native clicks and captures the native cursor for visual review rather
than gating on that stale cached classification. Other cursor smokes retain
their existing checks; the inspector's cached-source limitation remains open.

## P3: Envelope modulation bundle fixture

The 2026-10-24 playback cursor run failed to connect a modulation bundle
in the Envelope fixture. See `.context/baseline/cases.json`. Check alongside
the other modulation bundle failures.

## Existing spectral preview fixture mismatches confirmed during Spy lane work

On 2026-12-28 the magnitude and phase heatmap tests still disagree with
the expected pixel colours in TestNodePreviewProcessor.cpp at lines 419
and 484. Four assertions failed across the two cases.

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

## P3: Old canvas hover fixture addresses a removed node (fixed)

2026-11-02: `cycle-v2-agent-hover-help.json` cannot resolve
`node:magnitudeLayer1Process` in `old/stengah.cyclegraph`. Synthetic pointer moves
also produced status/hover request totals of 2 instead of 1 while the native
pointer timer remained active. Evidence: `.context/console-canvas-hover-report.json`.
Current focused status/editor cases and real-pointer control-hover checks pass.

The fixture now waits for idle and uses `node:voice` as its second target.
Removing the canvas timer's duplicate graph hover updates restored the exact
repaint counts. The fixture passes.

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

## Existing editor-centering assertion in dock fixture

2026-11-14: `Canvas spies leave the full canvas available` fails the expanded
editor center equality in TestNodeCanvasArchitecture.cpp:179. Independently
reproduced on b87afb37 at the same assertion (line 178 there); evidence is
.context/curve-sidebar-baseline.log. Found during sidebar alignment checks;
no editor-placement workaround added.

## Existing time-Spy contrast fixtures disagree with current material defaults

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

## DAW timeline focus in an offscreen test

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
both passed on rerun. Seed 2950743120 also lost Apply at line 181 on
2026-12-29 with the native connection history test followed by Simplify.
Simplify passed alone and the full suite passed on rerun.

## Strata audio settings test harness

A background test waited through JUCE's 200 ms callout dismissal timer and
then called Slider::setValue on a deleted control (SIGSEGV). Check the
callout lifetime and exercise controls before background dismissal.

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
A headless Strata render with Cycle Unison Detune and master AUPeakLimiter
Release Time automation also logged postEnvCols column 1, row 178 at MIDI
key 60. The three-second export reported zero non-finite samples.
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

### Cycle 2 preset picker string conversion (fixed)

Opening the new picker in a debug build logged `juce_String.cpp:327` and
displayed broken punctuation in the close control and new pack action.
The control now draws a cross and the labels use ASCII punctuation.
The pack tests separately cover UTF-8 names supplied by the user.

### Cycle 2 canvas test failures on the toolbar baseline

Running CycleV2_tests with `[canvas]` on aa2a205c reproduced seven failures
also seen with the centred keyboard. Two modulation bundle connections
return false in TestNodeCanvasAuthoring. TestNodeCanvasQueryModel expects
different scratch inheritance and output help. TestNodeCanvasHitRouter
expects an envelope layout action instead of output rotation.
TestNodeCanvasArchitecture expects different Trimesh editor centring and
a 116 px modulation editor where the registry returns 166 px.

### Reverb toolbar character encoding (resolved)

The first native rail editor snapshot displayed corrupt arrows and raised
juce_String.cpp:327 on editor creation. Button symbols now use explicit UTF-8.

## Strata helper Dock icons (fixed)

On macOS, loading an FLP with many isolated voices showed a Strata Dock
icon for each plug-in child and the headless host. Verified accessory
activation for a headless host and both FL AU children after loading a
two-voice project. Regular windows retain their normal activation policy.

The earlier shared debug log from headless FLP trials also contained five
`juce_String.cpp:327` assertions. The triggering file is unknown. A repeat
save and reopen of the two-voice project produced no new assertions.
