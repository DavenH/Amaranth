# Strata editing performance

Keep the existing project format, immutable published event arrays, linked patterns and sample-accurate
playback. No validation, fitting, drawing or schedule preparation belongs on the audio callback.

- Simplify retains the shortest path between mandatory anchors and minimises worst continuous error
  as a tie-break. Turns split the input into monotone runs. Only changing intervals and their ends
  can be extremal. A run crosses at most 127 MIDI levels. Keep every knot as a candidate, including
  knots inside short holds. Compare with the original fitter and exercise curved sources and cancellation.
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
all changing intervals. Per candidate this takes at most 32 passes over 127 intervals. The predecessor
search is quadratic with linear auxiliary space. A long densely sampled monotone run can still be costly.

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
layout or point count still requires a full render. Rebuilding the entire 4096-point roll layer
alone took 8.15 ms for the ramp and 9.25 ms for the oscillating lane.
