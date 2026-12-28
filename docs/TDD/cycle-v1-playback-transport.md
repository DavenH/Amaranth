# Cycle v1 shared playback transport and Qt strip

Status: implemented for the supported native synth frontend. The original strip, transport toolbar, scoped keys and Envelope cursor are integrated and verified. Sample playback, broader menus/settings and wider frontend parity remain incomplete.

## Authority and original evidence

`cycle/src/UI/Panels/PlaybackPanel.cpp` owns the original progress, envelope simulation, MIDI note, clock, scrub/depth, zoom and strip paint decisions. `GeneralControls.cpp` owns Play/Pause, Rewind and End command routing. `GraphicPlaybackPreparation` already owns ordered Time/Magnitude/Phase seed/raw preparation; `EnvRasterizer`/`EnvelopePlaybackEngine` own all envelope simulation. `CycleAudioPlayback` owns the audio device and document-load phases and is separate from transport note ownership.

The pre-extraction authority is archived with SHA256 receipt in `build/qt-playback-integrated/c1-source-before`. `TestPlaybackPanel.cpp` calls the actual original UI handlers and services. First capture passed 2 cases/178 assertions, repeat passed 2/289; all 37 stable `.bin` files are byte exact. `build/qt-playback-integrated/manifest.json` records the evidence. Four `.clock.bin` snapshots per run retain real elapsed numeric data and are explicitly excluded from byte equality. Accepted original Play synchronously calls `timerCallback`, whose `MicroTimer::stop()` reads OS time; this gate does not claim an independent deterministic clock oracle.

Existing active-slice defect, reproduced in both original runs: `PlaybackPanel.cpp:496` asserts because both Main and Release timers are registered. Sequence: toolbar Play, toolbar Pause (Stop starts Release; reset preserves it), End, direct `startPlayback()` (starts Main without retiring Release). Evidence: `build/playback-original-first.log` and `build/playback-original-repeat.log`, phase `playback-direct-start-from-end`. The shared start boundary retires Release before registering Main. This is a deliberate local correction; the sealed pre-fix timer flag remains an explicit exception rather than a silently replaced oracle. No unrelated audio hardening is included.

## Shared boundary and ownership

`CycleTransport(repo, Host&)` owns progress, playing, envelope position, increment scale, the last audition note and timer-role ownership on the serialized control thread. Its start/stop/reset/toggle/scrub/tick body is moved from the original source. It borrows the existing `EnvelopeGraphicSource` to locate the actual selected `EnvRasterizer`, existing library properties, Synth/Multisample voice length, AudioHub keyboard state and VisualDsp Scratch position. It never prepares envelope grids, copies meshes, owns a second graphic coordinator, opens a device or calls `CycleAudioPlayback::stopOutput` for a transport Stop.

The host supplies only toolkit effects: the actual audition key; slider publication; existing position publication; button state; timer registration; clock start and immediate initial callback; release-envelope repaint. For C1, position publication retains `doPostCallback()` followed by `updateView()`, including the original ordered `GraphicPlaybackPreparation` calls, derivative calculation and authored refresh. Qt routes the same semantic boundary through its existing coalescing graphics owner, including existing captured playback source intents. The domain does not import a widget or copy graph scheduling.

Quiet primary acceptance is shared through `CycleMorphDocument::acceptControlValue(dimension, double, origin)`, extracted from the existing C1 `ControlValue` Pan/coordinate branch and delegated to its single existing `accept` implementation. C1 keeps Slider's own clamp/equality gate and origin scheduler. Qt uses a scheduled origin as well, preserving immediate model acceptance with deferred peer notifications and no live Blue delivery. This adds no projection state or duplicate Slider algorithm. `Change.quietControl` carries this provenance through detached publications; it is neither restore state nor persisted content. The Qt keyboard ignores quiet Red writes for audition, matching C1 where only `applyLivePosition` retunes the audition key. Ordinary `setValue`/`setPan` publications keep their original provenance. Tests retain the original Red-primary audition key of 60 and separately prove ordinary live Red still retunes. Equal-coordinate forced source refresh remains an explicit existing-producer request, since a quiet value assignment need not emit a meaningful morph change.

The explicit elapsed seam is `tick(Timer, float delta)`. C1 still stops MicroTimer, converts elapsed to float, and restarts MicroTimer in that order before forwarding. Start still synchronously requests the first host callback after starting the clock and registering Main. Deterministic scheduled spans after extraction exercise this actual moved body and the original host forwarding; they are not described as a pre-extraction elapsed oracle. No test-only clock setter or product API is added.

`PlaybackPresentation` owns the original fixed 64px strip offset, zoom-button rectangles, normalized pointer/depth/attack decisions and numeric frame. The frame uses existing `ViewportGeometry` for the Waveform3D scale/inverse and preserves integer conversions, clips, line/cap order, half-opacity grey band and eye placement. A reference JUCE painter consumes that frame; Qt translates it to toolkit painting. The original constructed gradient is unused and must not become visible in Qt. Meaning, controls and bounds stay faithful; text exceptions follow the separate accepted text-legibility policy.

C1 `PlaybackPanel` remains the timer, component, icon and repaint host. It delegates domain decisions and numeric presentation; its public callers keep their existing signatures. `GeneralControls` remains a command caller and does not gain another transport state. Qt owns a separate instance of the same core with a QTimer/elapsed host. No hidden C1 Component is constructed to operate native transport. The host must retain the core through synchronous calls and defer toolkit/peer notifications until those calls unwind, matching the original queued value-source publication. Native document/source retirement uses `retire()` before mutation: stop both timer roles, send only the captured note-off, retain progress and skip envelope/source lookups or release simulation. The core rejects a timeout whose timer role is no longer active; a compact command epoch also fences every continuation after foreign host/MIDI calls, so retirement followed by a same-role successor cannot admit the old envelope advancement. Start/Stop/Reset share internal routines with the same epoch rather than restarting their ownership through nested public commands; stale queued host callbacks cannot resume retired preparation. Real AudioHub note listeners exercise retirement and same-role restart during both NoteOn in Start and NoteOff in an ending tick, pinning successor state/envelope and retained owning raw snapshot identity/content after the successor publishes. Updateable listener counts do not observe the direct raw preparation calls and are not used as a preparation-count oracle. This lifecycle extension is tested directly and is not described as an independently captured C1 quiet oracle.

## Semantics, cost and deletion targets

Preserve the initial optional slider publication before clamping, followed by unconditional primary publication in the existing post callback. `setXAndUpdate` has no envelope simulation or sample seek. Reset, toggle Stop and direct Stop retain their distinct progress behavior. Scrub reads the current primary per event (the original does not capture the down axis). Right drag changes only that axis's view depth; middle clears it. Attack depth uses original multiply/clamp before progress reset. Sample playback remains unsupported by Qt and must stay gated, rather than becoming synth substitution.

Per-phase cost stays original: normalized pointer/depth calculations and timer/note ownership are O(1); accepted position publication prepares only the existing required local products through the original/shared graph path. No deep Mesh copies, JSON/XML serialization, unrelated Guide preparation or second envelope/DSP pass is introduced. Immutable existing products remain valid. Timer movement does not clone domain state. Tests count actual boundary work honestly; Updateable listener counts do not claim to observe direct `performUpdate` calls.

Deletion targets: remove PlaybackPanel's duplicate x/playing/envPos/increment/note state, start/stop/reset/toggle/tick/audio/envelope algorithms, scrub/depth/attack arithmetic, strip geometry and dead fields/unused gradient. Keep only literal event conversion, existing source-publication/repaint host effects, MicroTimer and toolkit painting. Add the shared source to existing CycleEngineBootstrap and presentation to CycleFrontendPresentation; no new broad bridge library or global service.

## Extraction review checkpoint

Production policy ownership after extraction: CycleTransport owns transport/timer/note/envelope sequencing; PlaybackPresentation owns strip/pointer/depth/attack math; PlaybackPanel owns C1 clocks, components and existing synchronous source/repaint effects. Before sizes: PlaybackPanel.cpp 574 lines, header 100. Current extraction sizes: panel cpp 217/header 75; core cpp 298/header 71; presentation cpp 85/header 65. The original host loses approximately 380 lines and its duplicate domain state. Shared types contain no panel family switch. Timer role switching describes one transport, not unrelated node kinds. Source preparation remains GraphicPlaybackPreparation; envelope math remains EnvelopePlaybackEngine. PlaybackModel (427cpp/130h) owns toolkit clocks, deferred publication, literal pointer/zoom conversion and retirement over stable CycleTransport, document, keyboard, graphics and viewport collaborators. This is a cohesive playback host; domain sequencing/math remain below it. PlaybackItem is 226cpp/72h; the two-vertex Envelope cursor is 85cpp/43h. Shared Style owns both painters' colours/opacity. Original state/algorithm deletion targets are complete. No changed production file crosses the fixed file-size thresholds; the new owners above were reviewed for cohesive responsibilities. The architecture audit ran with 22 existing Cycle V2 triggers; no Cycle V2 source belongs to this slice. Whitespace/style/hot-loop review passes; the only scalar finite check is O(1) extent admission. clang-tidy is unavailable.

## Completion gate

1. Re-run sealed exact non-clock and stable note facts against extracted C1; qualify the one intentional direct-restart timer correction and retain pre-fix artifacts.
2. Exercise at least two deterministic ticks plus end, release completion, restart and note-off against the actual core and C1 host forwarding. No copied timer algorithm/fake fitter.
3. Qt visible strip and transport controls consume shared facts, use actual AudioHub audition services, existing graphical settlement and original layout leaf. Real down/two moves/up, depth clear, zoom, Play/Stop/Rewind/End and keyboard commands must refresh visible/model state without preparation on repaint/navigation.
4. Compare original strip pixels/geometry at production size and DPR1/2; run focused transport, raw/graphic regressions and actual Qt routed workflows. Preserve unsupported sample/hosting boundaries.
5. Review production responsibilities/size/diff, apply style/hot-loop checks, update main checkpoint/inventory with truthful evidence and commit the coherent end-to-end slice. These gates are met for the supported synth slice, with reference qualifications and the open intermittent regression findings below.

## Native reference scope: primary-axis setup

The independent non-clock C1 fixture calls
`MainPanel::setPrimaryDimension(axis, false)`. The false argument deliberately
skips `doUpdate(SourceMorph)`: Playback's subsequent `setXAndUpdate` prepares raw
roles using the retained Time-axis canonical Scratch grid. The native fixture
uses the real document primary-axis command; its existing graphical coordinator
settles the required new-axis canonical grid before the queued playback request.
These are different source inputs on Red, not a float tolerance or a reason to
suppress normal app preparation.

This difference is measured in `build/playback-red-context-probe.log` (line 378):
Magnitude Scratch channel 1 is 0.761343 before the switch, 0.815733 immediately
after the axis changes, and 0.761343 after settlement; Scratch preparations
increase 1→2. Native's final seed 25845 and the sealed false-setup seed 27691 follow
those different grid contexts. Earlier four-ULP Time setup differences came from
using outer width 64 instead of original inner preparation width 58. Corrected
Time phases pass exactly; the Red-before seed diagnosis is retained in
build/playback-native-width-corrected.log.
No IPP initialization defect or approximate parity allowance was established.

Native frozen raw-role equality therefore covers Time. All sealed Red transport,
progress, envelope position, morph current/target/depth, zoom and stable MIDI/timer
facts remain exact. No stored bytes, epsilon or app source policy changed. A
separate focused native Red case retains both actual owning Time/Magnitude raw
products after three real pointer updates, then calls unchanged
`GraphicPlaybackPreparation::update` once for each role in the settled current
context. Seed, morph current/target/depth, sample metadata, X/Y and intercepts
must match exactly. Reference results are not fed back into a native producer.
This is explicitly a post-extraction current-context reference, distinct from
the independent sealed false-setup capsules. Each native pointer update still
asserts one required raw preparation per visible role. The scope-adjusted proof
passes 7 cases / 398,167 assertions (build/playback-native-accepted.log).
No equality tolerance was added.

## Native delivery, rendering and verification

Accepted quiet writes use the existing engine load generation and weak services
for detached delivery: deleting the projection or Save As does not discard them;
a new preset retires both value and explicit raw refresh. Reflecting an already
accepted document double is display-only and never echoes the transport float
back into the document. Envelope and keyboard consume typed quiet provenance;
quiet Red keeps audition and prepared Envelope data. Rewind/End request the
existing producer even when the coordinate is unchanged. Pending source intents
remain in their existing shared owner; a later real playback command retains
original event chronology. Physical press serials and viewport identity checks
fence synchronous successor callbacks without a second capture framework.

C1 original/elapsed/retirement/quiet checks pass 5 / 8,996. Of 37 sealed stable
files, 36 are byte exact; only byte 32 in direct-start-from-end changes 1→0 for the
intentional Release-timer correction. The four OS-clock numeric captures remain
qualified. Headless quiet acceptance passes 1 / 31. Native source/Envelope/keyboard
regressions pass 49 / 64,430; both NoLegacyPresentation boundaries pass.

Actual Main Playback workflows pass 7 checks at each DPR1/2, with zero skips:
Time/Red down/two moves/up, depth/clear, attack/full, minimum layout, load during a
held pointer, actual audition 67 Play/Stop, Home/End/Space/Return/Enter, and filename
text focus. Each audio capture contains 4,410 finite nonzero frames per channel at
44.1 kHz. Primary navigation adds no canonical stages, Envelope preparation,
unchanged scalar texture upload, serialization, Mesh ownership copy or history.
Ragged Red uses the existing column renderer; zero scalar-upload proof is claimed
only where the scalar item is present. Required raw products remain counted.

Rendering and preset-frame checks pass 5 / 49,886. DPR1 compares sealed original
pixels; DPR2 explicitly uses the shared post-extraction C1 painter. All band,
line and eye pixels stay within two channel steps. Native ellipse edge coverage
leaves 6–11 outlier pixels per image, maximum 17 channel steps; checks require
those differences to remain within the numeric cap bounds, maximum 20, and below
0.5% of all pixels. No pixels are skipped. Smooth image filtering fixes the real
DPR2 eye discrepancy. Geometry/zoom/child bounds stay exact. The Envelope cursor
recipe keeps its original layer order and retained two-vertex node.

Guide full regression passes 20 after moving its neutral leave target from (2,2),
now genuinely over the new strip, to the unused (1,1) border. Browser passes 9.
Envelope has a 15-pass full repeat and intermittent hover/press failures on other
runs; no correction or uniformly stable acceptance is claimed. These and the
older deferred Qt Time teardown crash remain open in ui-bugs.md, separate from
the passing Playback acceptance. The final 1920×1016 app capture starts audio and
was inspected, alongside normal/minimum DPR1/2 workflow images. Detailed receipts,
failed diagnostic logs and original qualifications are retained in
build/qt-playback-integrated/manifest.json.
