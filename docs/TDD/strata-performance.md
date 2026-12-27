# Strata editing performance

Keep the existing project format, immutable published event arrays, linked patterns and sample-accurate
playback. No validation, fitting, drawing or schedule preparation belongs on the audio callback.

- Simplify retains the shortest path among verified candidates between mandatory anchors and
  minimises worst continuous error as a tie-break. Turns split the input into monotone runs.
  Only changing intervals and their ends can be extremal. A run crosses at most 127 MIDI levels.
  Keep every knot as a candidate, including knots inside short holds. Compare with the original
  fitter and exercise curved sources and cancellation.
- Repaint moving cursors and changed meter values. A stationary cursor stays visible. A box selection
  overlays cached automation without invalidating the grid or curve. Preserve precise hit testing.
- Local edits and history should carry the affected scope through validation and schedule preparation.
  Keep full validation at load and across structural changes. Preserve atomic batch rollback, linked
  updates, stable simultaneous events, tempo changes and note continuity on controller edits.
- Use existing vector operations for dense audio reductions. Keep control decisions and continuous
  extremum checks in double precision. Compare export reports and audio semantics.

Check Release CPU time on a warm 1392 × 872 workspace, a 4096-point lane, identical one-point edits
on 4 and 32 tracks with 32 clips each, and smooth eight-beat rises sampled at 32 through 256 knots.
Check idle process time with and without a selected clip. Use native tests for correctness and operation
counts for scaling. Timing varies with the machine and is not a CI gate.

## Release observations

On an M3 Pro, paired runs of the same in-memory workload against 35e222a4 and the optimized build
gave the following median thread CPU times. Paint used a warm 1× offscreen image. Playback used
silent test instruments, with 120 BPM and 16 points per eight-beat clip in the track scaling cases.

| Work | Baseline | Updated |
| --- | ---: | ---: |
| Simplify a 256-knot half-cosine rise | 194 ms | 27.8 ms |
| Paint a box selection over 4096 points | 23.9 ms | 2.46 ms |
| Edit one point, 4 tracks | 1.53 ms | 0.19 ms |
| Edit one point, 32 tracks | 9.79 ms | 0.20 ms |
| Undo or redo that edit, 32 tracks | 18.17 ms | 0.19 ms |
| Process 128 samples, 32 tracks | 5.58 µs | 5.58 µs |

The rise retained six points. Source interval inspections fell from 22.1 million to 2.2 million.
Bisection can discard a direction using a previous extremum, but accepting a bend requires checking
all changing intervals. This version used at most 32 passes over 127 intervals per candidate.
The predecessor search considers quadratically many pairs with linear auxiliary space.
A long densely sampled monotone run can still be costly.

A local edit regenerates one changed clip in the scaling fixture. The engine still merges and sorts
events and rebuilds checkpoints for the affected track. Remaining work includes full validation on
structural changes and arrangement layout on publication.

## Dense lane updates

For a one-point edit, measure dispatch, editor publication, arrangement preview, lane raster and
full repaint separately. Include a 4096-point 16-beat ramp and a lane with frequent direction
changes. Preserve source indices even for unsorted and linked clips. Share decoded data between
the arrangement, recorder and roll. Only the recorder sorts its own input.

Redraw the affected time interval with its neighbouring segments and handle margins. Unchanged
pixels should match a fresh render. Layout, viewport and scale changes discard stale layers.
Check point drags and commits, linked placements, trim boundaries, history and cancellation.

A second paired Release run against 1fbd19e4 used the same display and audio setup. Each row
reports median / 95th percentile thread CPU milliseconds over 25 iterations after three warmups.
An edit alternates the middle point between 60 and 61, publishes the change and paints the entire
workspace. A drag moves the active point and paints the roll before mouse-up.

| Work | Before | After |
| --- | ---: | ---: |
| Edit, Happy Arp | 6.53 / 6.67 | 4.61 / 5.02 |
| Drag, Happy Arp | 3.22 / 3.26 | 1.32 / 1.38 |
| Edit, 4096-point ramp | 15.42 / 15.94 | 3.45 / 3.49 |
| Drag, 4096-point ramp | 8.50 / 8.83 | 1.29 / 1.34 |
| Edit, 4096-point oscillating lane | 18.09 / 19.14 | 4.05 / 4.88 |
| Drag, 4096-point oscillating lane | 9.53 / 9.65 | 1.37 / 1.42 |

For both dense edits the roll rebuilt 128 of 1358 columns and the clip preview rebuilt 64 of 164.
Fixed 64-pixel strips keep JUCE path tessellation consistent with a fresh render. Comparing source
points and finding neighbours still costs a linear scan of the affected lane. Drawing uses binary
search per strip on time-ordered vertices, with a stable sort for unsorted inputs. Changing region
layout still requires a full render. Rebuilding the entire 4096-point roll layer
alone took 8.15 ms for the ramp and 9.25 ms for the oscillating lane.

## Inserting and removing points

Compare each region using its own old and new offsets. When counts differ, match the unchanged
suffix from the end so shifted indices do not turn a local edit into a lane-wide change. During
insertion the temporary point stays outside the published ranges until mouse-up. Repaint the
neighbours at both ends of a drag, including when the point crosses a clip boundary.

Paired Release measurements against d8ec11ab include the mouse or keyboard action, publication
and a full workspace paint. Numbers are median / 95th percentile thread CPU ms over 25 samples.
The drag moves a newly inserted point before release. Backspace removes the selected point.

| Work | Before | After |
| --- | ---: | ---: |
| Insert, Happy Arp | 6.16 / 7.50 | 3.76 / 3.87 |
| Insert, 4096-point ramp | 10.45 / 10.61 | 3.44 / 3.83 |
| Insert, 4096-point oscillating lane | 13.37 / 13.46 | 3.92 / 3.99 |
| Drag, 4096-point oscillating lane | 10.86 / 10.97 | 2.45 / 2.53 |
| Backspace, 4096-point oscillating lane | 13.25 / 13.56 | 3.76 / 3.83 |

Both dense inserts and deletions went from 1358 roll and 164 preview columns to 128 and 64.
Edits spanning distant linked placements can still cover the intervening columns.

## Large box deletions

Combine selected indices in a bit mask per affected pattern, then copy retained events in source
order. For one pattern this takes linear time in the number of source events and selected indices.
Reject stale selections if a replacement lane arrived before the UI update. A batch remains one
undo step across linked placements.

Paired Release runs against 8def8d3d measured median thread CPU ms over 11 repetitions. The
selection already existed. Times include deletion, UI publication and a full workspace paint.

| Selection | Before | After |
| --- | ---: | ---: |
| Middle 2048 of 4096 | 5.80 | 3.99 |
| Middle 8192 of 16384 | 33.14 | 6.38 |
| Every other point of 16384 | 43.39 | 16.87 |

Deleting the middle 8192 previously shifted 4096 survivors for each removal. The new path copies
each survivor once. Deleting alternating points still redraws nearly the entire curve.

## Playback cursor

Drive the arrangement, master output and fixed piano roll from one display frame.
Target 60 updates per second during playback, retaining fractional pixel positions
and limiting repaint requests to the old and new cursor strips. Centre the tab
and line on the same coordinate. Keep meter, recording and spectrum work at
their own rates. Audio remains authoritative for edits and recording. Smooth
block timing only for display, resetting on seeks, loops, pauses and stalls.

Check partial repaints against a fresh render. Measure visible arrangement
updates on 4 and 32 tracks with 32 clips each at 120 BPM in a 1392 × 872 window.

In a short standalone Debug run on a 120 Hz display with 32 MIDI clips per
track and no plug-ins, distinct cursor positions painted per second went from
22.0 to 59.6 on four tracks and from 22.3 to 58.8 on 32 tracks. Median time
between updates fell from 41.7 ms to 16.7 ms in both sessions. These figures
measure arrangement paint calls with a changed position, not GPU presentation.

## Symmetric automation grips

Use one rational quadratic per segment. Remove exponential and skew fields,
their evaluation, edit and recording paths, and the exponential fitter.
Simplify pins both ends of shaped segments. On remaining runs, try the
anti-diagonal at default sharpness first, then fit both elbow coordinates
and vary sharpness if needed. Check each changing input edge at both ends
and at its unique interior tangent match, if present.
Keep the grip clear of endpoints along the curve, with no horizontal snap.
Check reflected gestures through the editor, persistence, drawing and scheduling.
Project the original elbow plus pointer delta into the unit square.
Use 12% sharpness by default and keep wheel edits local to the
grip or active drag. Use a closed-form time inverse for scheduling and bounded
parametric tessellation for drawing. Keep interpolation allocation-free, commit
a drag once and preserve the two retained conics on recording.
Compare Release evaluation, schedule expansion, full painting
and warm drag paints on both ordinary and dense automation.

### Simplify with independent elbow coordinates

The distance from a bend to its chord is concave. Reject conflicting
constraints on that distance before iterating. When default bisection fails,
fit seven samples with up to five damped Gauss-Newton steps at each of
12%, 0%, 40%, 70% and 100% sharpness. The samples only propose candidates.
The continuous error check still decides acceptance. This bounded search can
miss a feasible bend. The route search keeps every original knot available.

Run the opt-in Catch2 filter `[simplify-benchmark]` in Release. The table
compares 66affeaa with the expanded search using the same standalone Strata
objects and benchmark driver. Each sweep spans eight beats at a two-unit CC
tolerance. Times are medians of three paired runs of 31 calls after ten warmups.

| Sweep | Input | Retained before → after | Median ms before → after | p95 ms before → after |
| --- | ---: | ---: | ---: | ---: |
| Off-centre, 82% sharpness | 33 | 3 → 2 | 0.237 → 0.005 | 0.277 → 0.006 |
| Half cosine | 32 | 6 → 5 | 0.321 → 0.160 | 0.384 → 0.183 |
| Half cosine | 64 | 6 → 5 | 1.368 → 0.531 | 1.530 → 0.664 |
| Half cosine | 128 | 6 → 5 | 6.087 → 1.704 | 6.342 → 1.892 |
| Half cosine | 256 | 6 → 5 | 21.554 → 3.836 | 22.255 → 4.004 |
| Wavy rise | 256 | 10 → 10 | 5.167 → 5.099 | 5.369 → 5.282 |

An independent scan at 16,385 times on the 256-point half cosine measured
peak error falling from 1.12 to 0.83 CC. Both end holds remain intact.
For a separate synthetic check, sweep each elbow coordinate from 0.05
through 0.95 in steps of 0.05, excluding the diagonal, at sharpness
0%, 12%, 35%, 65% and 100%. Round 33 evenly spaced samples over one beat
to integer CC values. Exclude end holds and cases where the generating bend
exceeds two CC units of error against the linear input at 1,025 evenly
spaced times. The old search reduced 526 of 1,482 such sweeps to their
endpoints. The expanded search reduced all 1,482 to their endpoints.

### Release measurements

Repeat with the opt-in Catch2 filter `[.automation-performance]` in a Release
build of AmaranthDaw_tests. The comparison used the same standalone Release
objects as Strata, before (41a89086) and after (86f4d803), with a local driver and the
same workload as TestAutomationPerformance. Each run warms up ten iterations.
Each cell is the median of three runs' p50 / p95 in milliseconds.

| Workload | Points | Previous | Symmetric bend |
| --- | ---: | ---: | ---: |
| Expand 8 s | 32 | 0.077 / 0.099 | 0.050 / 0.053 |
| 100k interpolations | 32 | 0.775 / 0.914 | 0.437 / 0.481 |
| Full repaint | 32 | 5.969 / 6.178 | 5.638 / 6.064 |
| Drag and repaint | 32 | 2.417 / 2.504 | 2.474 / 2.589 |
| Expand 8 s | 4096 | 0.085 / 0.092 | 0.067 / 0.076 |
| 100k interpolations | 4096 | 0.752 / 0.789 | 0.417 / 0.467 |
| Full repaint | 4096 | 244.482 / 252.661 | 21.408 / 22.166 |
| Drag and repaint | 4096 | 12.711 / 13.249 | 3.273 / 3.351 |

The 8 s lane alternates CC values 19 and 108. Compare the previous exponential
(curve 2, skew 0.3) against elbow (0.8, 0.18) at 12% sharpness. These shapes
exercise different interpolators and can emit different counts of distinct CCs.
Measure 300 schedule expansions, 80 interpolation batches, 40 full paints
and 120 drag updates with software painting at 1392 × 600. For dragging,
reserve two seconds for the first segment and put the rest in the remaining
six seconds. Each drag commits once on release, outside the timed loop.
These timings exclude device output, GPU presentation and project publication.

A sorted lane now skips the redundant stable sort. Unsorted data retains the
original stable ordering. Dense bends narrower than a pixel draw one chord
instead of up to 96 lines. This accounts for much of the dense repaint win.
A full dense repaint still exceeds 16.7 ms. Incremental dragging reuses the
unaffected cached strips.

After removing the old interpolation path, another Release run of the opt-in
test measured median drag and repaint times of 2.42 ms (32 points) and 3.29 ms
(4096 points). The corresponding p95 times were 2.55 ms and 3.41 ms.

## First playback and Retina clip previews

Start the standalone output before opening a project. Load the graph at the
device format so the first Space does no device discovery or plugin preparation.
Keep headless sessions lazy. While a replacement graph loads, retain one play
request for that graph, including its beat. Stop or another Space cancels it.
Keep the old graph silent on opening a project and keep edits guarded. Measure
first callback advancement separately from plugin creation, targeting under
50 ms from Space on a ready graph.

Give the three signal segments the 3-point header radius. Cache automation
previews at the drawing context's physical resolution. Keep curve coordinates
and 64-point invalidation strips in logical space. Check edits against a clean
redraw at 1× and 2× and verify a scale change without resizing. Preserve Fold
waveform and Mesa spectrum and compare alternatives on identical live data.

With Happy Arp Automation and three hosted instruments in the Release app,
the first Play request through the socket to the first observed beat took
215 ms before and 43 ms after opening the device at launch. The instrument
rate now starts at 44.1 kHz instead of changing from 48 kHz on Play. A local
probe from the Space handler until the first completed block observed 6.8,
12.5 and 14.8 ms with a 512-frame buffer and the master muted. This excludes
physical output latency and the roughly 1.1 s to load the plugins on open.
