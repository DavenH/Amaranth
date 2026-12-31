# Performance waveform and textured keys

Status: Complete (2026-11-07).

Completed follow-up: remove the performance preview's enclosing
border, reserve five 44 px controller slots (including MOD) independent of preset
mapping count, and scroll additional mappings within that viewport. Constrained
windows still shrink the viewport to protect key width. Right-align a stable
384 px waveform, stepping down to 256/192/128 px before hiding; derive widths from
the shared 768-column density grid. At 2x scale these are 1:1, 3:2, 2:1 and 3:1
grid-to-pixel ratios. Keep the existing density cache and physical-pixel coverage
renderer. Remove the default white JUCE keyboard backing that leaks through
rounded antialiased key corners, preserving the grain and washes.

Replace the keyboard's progress strip with a right-hand ReferenceWaveformView.
Use the Soft Alum density palette on the same grey background as
the bar. Let the keys use that vertical space within the 56 px bar. Keep the layout
and mapped-controller behavior. Add stable, subtle grain and broad tonal washes
to keys; retain dark-natural/near-black-accidental contrast and readable states.

Reuse SignalProbeWaveformCapture on the prepared snapshot's default output
observation point. A cohesive PerformanceWaveformPreview owns a worker for the
existing private-audition capture and the shared waveform child; no new DSP or
density algorithm. Compare immutable source identities before scheduling, copy
the prepared plan only when accepting a changed source after a gesture, retain
the previous image until publication and reject stale jobs. Never capture or
analyze from paint, cursor updates, or the audio thread.

Reuse PlaybackCursorExchange for independent bounded voice timeline positions
alongside the existing editor-specific cursor data. NodeWorkspace reads once
and distributes that frame to both consumers. Preserve editor selection and
rendering. Positions come from real audio voices, including releases and voice
retirement; no UI timer approximates playback. Only the overlay repaints during
ordinary playback. Curve/mesh/controller gestures keep the cached waveform
until release. Reference and Spy palettes are independent of the keyboard
preview. Expose waveform diagnostics for cache/publication/cursor assertions.

Verify polyphony, release/retirement, unchanged editor cursor behavior, waveform
capture reuse, stale rejection, no waveform rebuilds on cursor-only frames,
commit/undo refresh, density identity on resizing and fixed palette behavior.
Build the exact app/tests, run focused and in-app checks sequentially, inspect
normal/compact and playing captures, run architecture/code-map/style checks,
and commit the completed slice.

## Implementation and ownership review

PerformanceWaveformPreview owns asynchronous capture handover and the shared
waveform child; its worker delegates the full audition to the prepared snapshot's
SignalProbeWaveformCapture. Source identity, pitch and controller values gate
requests. A changed prepared plan is copied once at the accepted post-gesture
audition boundary for worker lifetime safety. Cancelled requests cannot publish,
and readiness includes both capture and density publication. Old pixels remain
visible until their replacement is ready. Below 128 px available preview width,
the view hides and keeps the cached source for its return.

ReferenceWaveformView has a performance appearance, leaving ordinary reference
and Spy behavior unchanged. The preview uses the Soft Alum palette over
the toolbar's existing grey. Waveform and voice overlays remain separate children.
RealtimeGraphRenderer adds two scalar clocks per existing bounded voice and
publishes those positions through the existing atomic PlaybackCursorExchange;
DSP control clocks, editor cursor selection and synthesis are unchanged. Release
positions map to the audition's release region and retire with their voices.

The progress drawing and bounds API are deleted; transport progress remains only
as playback state. Keys use 3 px opposing vertical insets instead of 6 px, giving
50 px keys in the same 56 px bar. Their deterministic grain/wash image is prepared
once per keyboard, clipped over the existing vector keys with low opacity, and
varied by note. No noise generation occurs in paint or on the audio thread.

NodeWorkspace remains over the file-size review threshold (1,057 lines); its
addition only routes the existing cursor frame and eligible prepared source to
the widget. Capture, analysis, rendering and overlay policy stay in their owners.
NodeCanvas gains only a named source-eligibility query in the existing audition
translation unit. RealtimeGraphRenderer remains below 800 lines. The new preview
implementation is about 150 lines; key presentation stays below 300 lines. Broader
canvas/workspace decomposition remains recorded in refactors.md.

## Verification

Exact standalone and test targets build. The focused waveform, playback-cursor,
keyboard and status selection passes 138,265 assertions in 67 cases. It covers
polyphony independent of editor selection, release/retirement, retained density
under cursor updates, fixed keyboard colours despite global palette changes, resizing without
source analysis, and rejection of superseded captures.

`scripts/test_cycle_v2_performance_waveform.py --no-build` passes in an isolated
exact app instance. During two-voice playback, capture requests/publications and
source/heat/geometry build counts stay unchanged. Commit and Undo refresh the
preview; resizing preserves source analysis. A real held MOD drag keeps capture
requests fixed until mouse-up, then publishes the refreshed waveform. Normal
and narrow-window layout checks preserve 50 px keys and the 56 px band.

Evidence: `.context/performance-waveform-tests.log`,
`.context/performance-waveform/results.json`,
`.context/performance-waveform/performance-waveform-playing.png`, and
`.context/performance-waveform/performance-waveform-idle.png`.
Normal-size native captures were inspected, including the final grey backing.
Architecture audit, semantic code-map, production style/diff and whitespace checks
pass. No new incidental assertions or runtime crashes were observed.

## Border, controller buffer and density alignment follow-up

The shared view's border remains enabled by default; only the performance view
disables it. Controller viewport width no longer depends on mapping count:
five slots stay reserved, and more mappings use the existing horizontal scroll.
The waveform is right-aligned at the largest fitting grid-derived width, so
preset changes cannot move it. Rendering/analysis owners and cache lifetimes
are unchanged. The largest touched production file is 406 lines; all additions
stay in the existing layout, key presentation and waveform owners.

Before the fix, the pixel regression found two bright edge pixels at 210 px
keyboard width and 1.25x scale; the controller geometry regression found only
44 px reserved instead of 220 px. Afterward, all 137,419 assertions in the 60
focused keyboard/waveform/status cases pass. Pixel coverage includes four key
widths at 1/1.25/1.5/2x scales, and border rendering preserves the ordinary
reference frame while blending this preview into the toolbar. Geometry tests
cover changing mapping counts, overflow, grid ratios and compact widths.

The exact app build and `test_cycle_v2_performance_waveform.py --no-build`
pass. On the Retina capture the displayed 768 physical columns match the 768
density columns. Polyphonic playback leaves capture/source/heat/geometry counts
unchanged; edit/undo and native held-MOD release still publish correctly.
Native captures were reviewed with the frame removed and clean key edges.
Code-map, architecture audit, production diff/style and whitespace checks pass.
Evidence: `.context/keyboard-refinement-before.log`,
`.context/keyboard-refinement-tests.log`, and `.context/keyboard-refinement/`.

## Mainline integration

Merge origin/master (#202) while retaining the three-octave performance bar.
Incoming MIDI authoring, continuous playhead seeking and timestamp-ordered CC
seeds stay with their existing editor/transport/scheduler owners. Keep toggle
state for the new Play icon instead of restoring the old STOP text.

Use the incoming RealtimeGraphRenderer voicePlaybackFrame as the authoritative
voice clock for both Spy exports and the performance preview. Remove the two
redundant accumulated waveform clocks; translate shared age/release timestamps
to the existing normalized waveform positions only when publishing cursor data.
Rename the small waveform-position carrier to avoid colliding with the incoming
voice telemetry type. No realtime allocation or additional DSP rendering.
Tests retain both branches' voice telemetry/retirement cases and compare the
waveform positions with the common clock. RealtimeGraphRenderer is 827 lines:
event/voice lifecycle, realtime mixing and bounded telemetry remain cohesive;
the merge adds no new clock or scheduler owner. The panel stays at 643 lines
and its header 286, retaining the extracted key/chrome responsibilities.

The branch had 14 tracked patterns; mainline adds 25 saved patterns. Bright Lead8
already referenced user-491e097a01694be28b5e650838472c2d before this UI work, but
the file was absent until #202. None of this branch's toolbar commits modified
the pattern files. After merging, all 223 preset links resolve against 39 pattern
files. Local uncommitted Bright Lead8/Itch edits are backed up before merging and
will be restored without replacing upstream preset changes.

Verification: exact Debug/Release apps and tests build. The focused MIDI,
pattern, authoring, cursor and Spy-movie selection passes 23,888 assertions in
82 cases. The incoming playhead fixture passes all 22 commands after filtering
Keys to keep its factory row visible in the larger library. The native waveform
check passes terminal-key input, CC gesture deferral, polyphony, cache stability,
edit/undo and resizing with the shared voice clock. Its process lookup now uses
the coordinator's exact scoped PID/socket record. The broader 137-case run has
seven failures, all reproduced with the unmodified upstream renderer and recorded
in audio-bugs.md. Source restoration was hash-verified and the merged test binary
rebuilt before the passing focused run.

Code-map, architecture size review, production style/diff and whitespace checks
pass. Evidence is in `.context/merge-mainline/`, including pattern-history and
reference audits, focused/baseline logs and waveform native results.

## Keyboard waveform contrast and bloom

The keyboard preview uses the eight-stop Soft Alum sRGB gradient selected in
the waveform colour lab. WaveformPreviewSource uses the existing trace sampler
and normalizes each time slice with WaveformDensity. The coverage mask owns
transparency. At the outer edge a covered pixel can sample zero density from
the higher-resolution grid. Keep that stop dark (#303030) to avoid bright tips.
The toolbar always renders density, including low notes with fewer zero
crossings than display pixels. Verify Bass 6 at MIDI note 48 after resizing.
Standard references and Spies retain adaptive line rendering, global
normalization and their user-selected palette. Strata’s live Fold waveforms
share the keyboard’s Soft Alum lookup table and clear the zero entry in their own copy.

ReferenceWaveformView's render job derives a black shadow from the published
coverage shape. Expand the mask by one logical pixel, apply a Gaussian
blur with a 2.5 px radius, then cache the black backing at 65% opacity.
Reserve four pixels from the keyboard gap on each side for the spread and
blur to fade past both endpoints. Use the inner trace bounds for the device
resolution, GPU and software painting, and the playback cursor overlay.
Publish both layers together after the revision check. Keep the soft image at
logical resolution to bound worker cost. Drawing a cached texture avoids
rebuilding an alpha mask on each repaint.

Check that the foreground stays sharp while the shadow fades into
the toolbar above and below the trace. Verify palette isolation, resize,
two simultaneous voices without image rebuilds, and hosted rendering. All
changes are presentation-only. No audio-thread work or DAW dependency.

## Shared paired density sampling

Cycle 2's fixed heat grids, Strata's detailed audio tiles and the shared
live waveform history use the density study's four phases. Offset full bins
by ±0.25 on each axis. Project counts into the two overlapping destinations
per axis with weights 0.75 and 0.25, average all phases, then normalize and
sample the heat at a point. Do not area-average the display rows. Keep the
original trace coverage, palettes and normalization scopes. A time bin is a
grid column in Cycle, a physical pixel in a clip and a centre hop in history.

Keep the accumulator in Algo/WaveformDensity. Adjacent tiles must see the
same phase bins at their common boundary. A live hop borrows the existing
unwindowed analysis buffer for context without delaying transport. Restrict
its colours to rows traversed by the current hop. Do not store additional
history per hop. Silence, seeks, stereo gaps and the peak fallback stay intact.
Cost remains linear in contributing samples and grid size with constant phase
count. Calculate off the audio thread. Verify against the study, tile splits,
silent hops, existing reference and history tests and hosted rendering.
