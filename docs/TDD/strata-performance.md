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

## Proposed audio clip waveforms

Start with gain, source offset, duration and root note. Leave clip loop
boundaries and fades outside the first slice. Preserve density for small
edits and settled views. Keep source previews independent of live post-fader
history. A change to root note metadata should require no waveform work.

### Release feasibility measurements

On an M3 Pro at e27e78d4, link a temporary standalone fixture with the Strata
Release objects in place of Main. Use 48 kHz resident stereo, two independent
filtered noise channels with repeating decays, and four warmups. Shuffle cases
and rotate stage order for 60 trials each. Times below are median / p95 wall
milliseconds for each stage separately. The 2× viewport is 1024 logical points
wide with 36 points of waveform per row, or 2048 × 72 physical pixels per row.

- Rebuild each column with WaveformDensity using both channels, including the
  shared endpoint, then normalize and write a white ARGB mask.
- For peaks, combine aligned 32-frame min/max summaries from both channels,
  include the endpoint and write the mask in row order. Check the top and bottom
  nonempty pixel of every column against density. Interior gaps may be filled.
- Repaint prepared density masks at native size using JUCE software Graphics
  over an RGB destination. Each row uses one image unless otherwise specified.

| Rows | Seconds per row | Density rebuild | Peak rebuild | Cached repaint |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 2.73 | 1.13 / 1.25 | 0.09 / 0.11 | 0.16 / 0.19 |
| 1 | 10.92 | 2.71 / 2.92 | 0.09 / 0.11 | 0.16 / 0.18 |
| 1 | 32.77 | 6.91 / 7.41 | 0.15 / 0.18 | 0.16 / 0.18 |
| 4 | 2.73 | 4.51 / 4.79 | 0.37 / 0.48 | 0.64 / 0.70 |
| 4 | 5.46 | 6.53 / 7.07 | 0.42 / 0.51 | 0.64 / 0.71 |
| 4 | 10.92 | 10.77 / 11.68 | 0.37 / 0.46 | 0.64 / 0.71 |
| 4 | 32.77 | 27.46 / 29.51 | 0.61 / 0.76 | 0.64 / 0.71 |
| 8 | 2.73 | 8.94 / 9.42 | 0.80 / 1.19 | 1.30 / 1.41 |
| 8 | 10.92 | 21.47 / 24.44 | 0.77 / 0.88 | 1.31 / 1.45 |
| 8 | 32.77 | 54.84 / 60.91 | 1.24 / 1.54 | 1.30 / 1.42 |

At fixed total height of 288 physical pixels and 128 frames per column,
2, 4, 8 and 16 stacked sources cost 5.01, 7.07, 13.36 and 27.75 ms p95
to rebuild. Cached redraw stayed within 0.71–0.74 ms. Splitting four
72-pixel rows into 256 images each raised native repaint to 1.49 ms.
These isolate source traversal and draw calls, excluding clip layout.

For a 128-pixel exposed strip across four 72-pixel rows, 128, 512 and 2048
frames per column cost 0.39, 1.23 and 4.62 ms p95 to rebuild density.
Peak masks took at most 0.05 ms for these strips. At 10% horizontal zoom
with eight prepared images per row, JUCE medium-quality scaling took 0.61,
2.49 and 5.10 ms p95 for one, four and eight rows over 100 trials.

### Initial interaction policy to validate in the app

Budget 2 ms of foreground waveform work per frame at 60 Hz and 1 ms at
120 Hz. These are proposed shares of the frame, subject to end-to-end tests.
Base the decision on visible dirty regions and cache reuse. Ignore offscreen
placements. Count each uncached overlapping source, even at reduced height.

- Reuse native density tiles on moves and trims. Clip to the dirty rectangle.
- During zoom, reuse a nearby scale if drawing it fits the budget. Otherwise
  draw cached peaks or build peak masks for the newly exposed area only.
- Schedule density outside paint, prioritize selected and visible regions,
  and cancel obsolete work. For a rough M3 Pro worker estimate in milliseconds,
  use 0.25 times the total uncached stereo seconds at 48 kHz plus 5 times the
  uncached physical megapixels. Recalibrate from observed times. Keep jobs
  small enough to yield quickly when zoom changes. Restore detail as tiles arrive.
- Check readability separately for very short rows. There is no measured
  reason to discard prepared density solely because of the number of tracks.

The fixture excludes file reads, decoding, summary construction, allocation of
images, layout, effects, device playback and display presentation. Retest the
integrated renderer under playback, including cold loads, contention, zoom
reversals and high-DPI scrolling, before setting shipping limits.

### Integrated clip rendering

Run `build/tests/daw/tests/AmaranthDaw_tests '[.audio-clip-performance]'`
for the opt-in fixture. It generates a 20-second stereo WAV by default.
Set STRATA_BENCH_SAMPLE to an absolute path for a different recording.
Compare timings only within the same build type and machine.

A standalone Release probe linked with the Strata objects exercised the
same workload on the M3 Pro using FL Studio's installed FX Long Metal.wav.
Place 32 copies per track at 24-beat intervals, reuse the same source,
vary gain across four values and zoom to 96 beats. Warm up 32 frames.
Draw the 1032 × 260 logical arrangement region at 2× using JUCE software
graphics. Alternate 120 redraws with horizontal scrolls, then drive 120
pinch updates. Process 256-frame blocks concurrently at 48 kHz on a paced
thread. The probe excludes device IO, display presentation, initial decode
and the source detail panel.

| Tracks | Placements | Audio block p95 | Redraw p95 | Scroll p95 | Zoom p95 |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 4 | 128 | 0.016 ms | 3.26 ms | 3.22 ms | 4.14 ms |
| 32 | 1024 | 0.045 ms | 4.98 ms | 3.54 ms | 3.69 ms |

The 32-track run had a 12.83 ms worst scroll and a 0.20 ms worst block.
These are whole arrangement timings. A separate control with clip waveform
painting skipped still took about 2 ms median. For four tracks, caching
coloured density images reduced median redraw from 3.77 to 2.92 ms.
The initial policy retains cached detail, draws peaks for uncached tiles
during zoom, and requests density 90 ms after the last scale change for
waveforms at least 20 points high. The 256-tile cache leaves overflow at
peak quality. There is no project-wide track cutoff.

## Sample library scale

On 2026-12-27, a Release probe at 3e63a0e5 on the M3 Pro with 18 GiB
opened the browser in a 1392 × 872 offscreen workspace during Metal Study
playback. The first row uses the installed FL Studio Packs folder. Larger
trees used 500 local WAV filenames per leaf, hard-linked to a short test
recording per leaf. Filesystem caches were left warm. The smaller synthetic
runs overlapped fixture creation elsewhere on the same disk.

| Files | First results | Publish turn | Search p95 | Added footprint |
| ---: | ---: | ---: | ---: | ---: |
| 3,371 | 0.24 s | 0.4 ms | 0.8 ms | 5 MiB |
| 10,000 | 0.78 s | 1.4 ms | 2.2 ms | 5 MiB |
| 50,000 | 3.85 s | 5.9 ms | 9.6 ms | 21 MiB |
| 100,000 | 7.78 s | 14.7 ms | 24.2 ms | 43 MiB |
| 250,000 | 17.14 s | 30.1 ms | 55.9 ms | 103 MiB |

Opening the panel took under 0.5 ms. Results appeared together after the
recursive scan and natural sort. Publish turn measures the event-loop
iteration that exposed the list. Search measures 40 synchronous search
callbacks per tree, alternating broad, narrow and missing matches, excluding
display presentation. Footprint is the process delta 100 ms after results,
including the initial preview. Folder size mainly affected filtering and
publication. Median browser snapshot time stayed below 2 ms at 1×.

At baseline, the scanner indexed all matches with no limit, and closing
the panel retained the library and selected recording. The format cache
grew with the rows visited.

A separate warm import probe held a decoded preview and its conversion
while inserting 480 samples into an existing audio track. Stereo 44.1 kHz
PCM at 48 kHz output took 0.7 ms for one second, 31 ms for one minute and
312 ms for ten minutes on first insert. The ten-minute preview and inserted
recording together added 844 MiB. Inserting the same source again took
under 0.2 ms. The loader rejected 601 seconds.

The paced audio thread ran Engine::process on 128 samples at 48 kHz.
Across library sizes the slowest measured block took 1.16 ms, within
the 2.67 ms period. This measures processing time only. It excludes
device I/O and wakeup delays. See ui-bugs.md for the five-second delay
during workspace destruction with an unfinished scan.

### Paged browser and preview reuse

The same Release probe now keeps the UI free while a worker filters the
index. Each new search supersedes any pending one. The first timings below
were taken with paged scanning and asynchronous search. Search p95 measures
the input handler. Results p95 includes the wait for publication on the
browser timer, excluding final display presentation.

| Files | First page | Search p95 | Results p95 | Added footprint after all pages |
| ---: | ---: | ---: | ---: | ---: |
| 3,371 | 0.22 s | 0.62 ms | 22 ms | 5 MiB |
| 10,000 | 0.61 s | 0.72 ms | 18 ms | 5 MiB |
| 50,000 | 2.91 s | 0.42 ms | 30 ms | 24 MiB |
| 100,000 | 5.73 s | 0.31 ms | 42 ms | 48 MiB |
| 250,000 | 5.85 s | 0.36 ms | 69 ms | 131 MiB |

At 250,000 matches, Continue added 100,000 files in 5.62 seconds and the
last 50,000 in 2.84 seconds. Refresh returned in 0.02 ms. Destruction
100 ms into a scan took 12–13 ms. A repeat with concurrent compilation
took 9.19 seconds to the first page, 0.78 ms p95 for input and 122 ms p95
to results. Its slowest measured audio block took 2.47 ms.

A page bounds matching entries per request. Explicit continuations grow
the index, and a sparse tree may require walking many unrelated entries.
Cancellation checks between entries cannot interrupt a stalled filesystem
call. These local measurements give no upper bound on remote storage.

With a synthetic ten-minute stereo WAV, the browser's Return action inserted
a 480-sample selection into an existing track in 0.18–0.20 ms. The probe
verified shared recording identity. The browser and clip added about 425 MiB
together. The initial decode and conversion still cover the entire source
on a worker. Direct imports and opening projects can still block the UI.

With recursive folder counts enabled, the 250,000-file run used 132 MiB
above baseline. Input p95 was 0.36 ms and result p95 was 73 ms. The
first page took 8.90 seconds with compilation in progress and 5.50 seconds
on refresh. Folder rows read their totals by index. The worker accumulates
direct counts and adds each folder's new matches to its ancestors once per
page. Searching never recomputes the counts.

## Parallel mixer worker pool

Start with an independent batch executor. Keep Engine and Routing as the
authorities for tracks, signal dependencies, plugins and latency. JUCE's
AudioProcessorGraph executes a serial render plan and reuses temporary
buffers. Dispatching its individual operations concurrently would race.
Keep each JUCE render plan serial and dispatch only independent graphs.

Prepare the pool off the callback for a specific device configuration.
The callback submits one batch of independent chains and participates
in rendering. Workers claim pending jobs from the same counter. A late
wake can find no work. Never wait for an idle worker or use the mutex in
Thread::notify on the callback. The host can do unrelated work until
completion. Keep batch storage alive and exclusive until completion,
then sum the outputs in fixed order. Do not start a second batch over
unfinished work. Quiesce the caller before tearing down the pool.

The platform owns thread launch, workgroup membership, wake and join.
Use the JUCE device workgroup and realtime thread support on macOS.
Limit the total including the caller. Retain only started workers. Fall
back to caller-only rendering if none start or the platform has no backend.

To add Ubuntu support, implement RenderPool::Worker and select it in
DeviceRenderPool.cpp. Each worker calls renderAvailable() on wake and
joins before its destructor returns. Keep priority, wake primitives and
device policy local to the backend. RenderPool.cpp needs only C++17.
submit() reserves index zero for the caller. A true return means accepted,
including when worker jobs are still outstanding. Only consume outputs or
reuse a batch after finished() succeeds.

Verify serial output, exact-once dispatch, delayed wake, overlap rejection,
output visibility and repeated shutdown. Keep the scheduler independent of
native handles and device policy.

### Live instrument scheduling

Give each hosted instrument its own JUCE graph and scratch space. Put its
MIDI sources and independent stereo inserts there, stopping before the
first detector. Keep a shared instrument together across routing edits and
process its output pairs and their inserts in the parent graph. Route
kit taps, sends, detectors, returns, levels and master in the existing mix
graph. Publish child latency before rebuilding the parent. Retain flat
offline export as a reference.

Submit eligible graphs after applying automation for each segment. Wait
for completion before consuming buffers and advancing the shared timeline.
Use serial execution for a lone instrument or an unavailable worker pool.
Compare samples against serial playback and measure actual callback time
at 128 frames, including synchronization.

Session creates the pool on the message thread when matching the open
output device. It swaps pools while the callback is quiescent, and joins
the previous workers outside the session lock. History playback uses the
same pool. The default limit is three threads including the callback,
capped by the device workgroup. macOS chooses the cores.

Time each eligible source and smooth its elapsed ticks with a weight of
1/16 for the newest sample. One reverse pass over adjacent jobs after
each batch brings the most expensive job to the front. The callback takes
that job immediately, before other workers finish waking. The next jobs
converge toward descending cost over successive buffers. This changes no
JUCE connection or summing order.

The playback tests force two instruments to overlap, then compare samples
with serial playback across loop splits and with flat export outside loops.
The fixture includes compensation, parameter automation, bypass, a ducker
between inserts, two sends, a wet return, master delay, device changes,
live audition and low-latency monitoring. Offline export ignores transport
loops. The existing multi-output test also checks instrument identity
when a private instrument becomes shared.

### Afterglow worker measurements

One headless release pass per setting through bars 85–96 of the optimized
project, starting at beat 336 on the same Mac. Each pass covered 7,752
callbacks at 44.1 kHz and 128 frames, with a 2.902 ms deadline. Measure
elapsed time around transport rendering and audition mixing, then clear
output before sending it to the device. All five passes had zero blocks
over budget and zero reported device overloads. Times include scheduling
and waiting. CPU time summed across cores can grow even as elapsed time
falls.

| Total threads | Mean ms | P99 ms | Peak ms | Mean wait µs |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 0.628 | 1.072 | 1.746 | 0 |
| 2 | 0.413 | 0.686 | 1.138 | 5.7 |
| 3 | 0.330 | 0.584 | 0.948 | 7.3 |
| 4 | 0.319 | 0.565 | 0.781 | 5.7 |
| 6 | 0.314 | 0.534 | 0.783 | 2.7 |

At three threads, the second job started about 18 µs after submission on
average. Ordering by cost reduced mean time waiting for the last worker
from 46 to 7 µs and P99 wait from 180 to 65 µs. Three threads captured
most of the improvement. Six saved another 51 µs at P99 in this trial
while waking three more workers per block.

A complete three-thread pass through all 108 bars recorded 69,768
callbacks. Mean elapsed time was 0.326 ms, P99 was 0.556 ms (19.2% of
the deadline) and the longest callback took 0.981 ms in bar 88. No
callback exceeded the deadline and the device reported no overloads.
The earlier serial pass with per-processor instrumentation measured
1.061 ms at P99. Use the matched excerpt above for the direct comparison.
The earlier idealized estimate of 0.445 ms assumed eleven independent
chains, unchanged processor speed and no wake or synchronization cost.
This implementation dispatched eight stereo synth chains.
