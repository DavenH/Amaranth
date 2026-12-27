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

## Two-axis segment edits

Keep the exponential in ControlCurve and apply a monotone rational time map before it.
Zero skew preserves existing projects. The inverse uses the opposite skew, so drawing
can sample uniformly in exponential progress and dragging can place the grabbed value
directly. Limit skew to ±0.8 to keep endpoint time scaling within 9×. Preserve the
existing hit test, constant work per drag update and single linked edit at release.
Carry skew through playback, archives, preview paths and touch splices. Pin both ends
of skewed segments in Simplify since its error proof assumes exponential edges.
Verify horizontal and diagonal gestures, undo, scheduling and retained subranges.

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
