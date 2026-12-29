# Live channel spectrum

Implemented. Opt in from a track header. Keep the note editor above a separate time-aligned
lane with no legend. Retain the last heard output across scrolling, stopping, seeking
and looping. Replace replayed intervals, including silence.

- Capture after the track Level in the live graph. Copy stereo into a bounded single-producer
  FIFO, with sample positions. Drop on overflow. Never wait, allocate or transform in processBlock.
- Share the input, windowed power transform and logarithmic spectrum image in lib. A VST editor
  can drain its own input without a Strata clock or project. Reuse Transform and Buffer. Use a
  transparent floor and theme-specific colour tables. The offline pitched Spectrogram depends on a
  SingletonRepo and variable sample periods and cannot serve as a streaming analyzer.
- Display frames drain active inputs, with a timer fallback. Preserve stereo power under phase cancellation.
  Cache bounded history, repaint only changed strips and measure zoom rebuilds before adding
  pyramid levels. No serialized analysis, session edits, second FFT implementation or audio
  callback instrumentation in shipping paths.
- Verify discontinuities, silence, peak frequency, stereo, timing, zoom, controls and clip
  interaction. Compare Release disabled and enabled capture, analysis and rendering with
  ordinary and scaled channel counts. Remove the unused ShortTimeFT placeholder.

## Reuse and lifetime

Own one StftInput per source outside processBlock. Pass mono or stereo buffers and
the first sample position to push. Set reset on transport discontinuities. Drain with
one StreamingStft on a single consumer thread. Each column contains mean stereo
power in bins 1 through N/2 − 1, normalized for a bin-centred sine. The sink borrows
the bins for the callback. Feed SpectrumHistory on the UI thread for a time-aligned
image or use the power directly. Create new instances for format changes.

Strata requests a 4096-sample Hann window with 1024-sample hops and left padding.
Centre the first hop on the first half-hop of real audio. At 48 kHz the trailing
edge of a completed column is 32 ms behind playback, plus hop and UI scheduling.
Use 72 logarithmic bands from 31 Hz to the lesser of 20 kHz and Nyquist. Map the
top 84 dB to 512 entries. Fold spectra use the full Burnt Alum gradient with the
original low-power fade. Quiet blues give way to darker reds before the gold peaks.
Mesa uses Iron Oxide, moving from translucent ochre through rust to ink blue.
Each lane retains up to 4096 columns of 16-bit indices (576 KiB of band data plus
index and container overhead) and a 129-slot queue (about 260 KiB). Each enabled
lane keeps its tap and analysis active throughout playback. Fully silent windows
write transparent columns without running the FFT. Scrolling away releases only
the viewport ARGB image (297 KiB at 1056 px). Rebuild that image from the latest
columns when the lane comes back. Explicitly switching
the lane off, removing the track, changing engine, project, tempo or sample rate
clears the cache.

For waveform colour, use the paired ±0.25 time and amplitude sampling in
`Algo/WaveformDensity` shared with Cycle 2. Sample the current hop with
context from the same unwindowed STFT buffer. Keep the hop's own coverage
to exclude neighbouring peaks, silent lanes and stereo gaps. Combine raw
counts before normalization. No additional audio capture or queue latency.

Fold's live master and track waveforms share the eight-stop Soft Alum gradient
with Cycle 2's keyboard. History uses transparency at index zero for empty
pixels. Mesa keeps its amber-to-plum waveform gradient and offline previews
keep Burnt Alum.

For the waveform, store the crossing heat and one byte per sample for its
vertical position. Identical channels share geometry, and silent hops omit
it. At 4096 hops of 1024 samples this costs up to 8 MiB of geometry per
enabled stereo channel. Reduce each trace over the physical pixel interval
and use the cached heat for the covered rows. Whole hops need no sample scan.
At close zoom, interpolate heat between consecutive hop centres only on
covered rows shared by both hops. Stop interpolation across revisions and
gaps. Include the adjoining half hops in the dirty strip and translate back
to logical bounds before requesting repaints.

A new input, a transport discontinuity or a dropped packet resets the window
overlap. The UI stores intervals independently from that analysis state. Write
each completed hop at its sample position, trimming overlaps at both edges.
Time order supports a single ordered walk over the visible intervals. Write order
evicts the oldest remaining interval at capacity. Repeated passes over the same
loop reuse the same time range. Never infer silence from missing packets or a seek.

## Waveform freshness

Stop and return to beat zero dim previously heard waveform density on the master
and tracks using the same 40% palette as edits. The engine records the first
pass of the new run. Only audible replay restores full intensity, including
after scrolling or switching views. Loop wraps and seeks within playback keep
the current run. Spectrum freshness still depends solely on channel edits.

## Edit freshness

Each live track has a revision counter. Advance it for sequence edits, gain,
pan, insert bypass, changes in effective mute (including solo), program changes
and plugin gesture or state notifications. Ignore names, colors, selection and
continuous playback parameter notifications. Opaque plugin edits that never
notify the host cannot be detected. Revisions cover the whole channel because
synth and effect state can carry across clip boundaries.

Stamp each packet at capture and restart FFT overlap on a revision boundary.
Keep that stamp on completed columns, even if they were queued before an edit.
Older columns use a second lookup table at 40% opacity. At coarse
zoom, reduce current columns alone where available so a loud old peak cannot
mask fresh silence. Returning from scroll or re-rasterizing at a new scale
uses the same revision comparison.

A two-instance Cycle check changed Bass pan during stop and replayed the
first half. Only Bass history dimmed and the replayed prefix returned to full
opacity. A Release rerun with four channels measured 1.75 µs p95 for incremental
raster and 0.41 ms p95 for a full zoom rebuild.

## Offscreen playback measurements

On the M3 Pro Release harness below, enable 32 lanes, display four and drain
every eight blocks for 900 ticks. With all channels audible, analysis and
image updates took 0.71 ms p95. With the 28 offscreen channels silent the
same work took 0.23 ms p95. Level processing and capture for all 32 channels
took under 9 µs p95 per 256-frame block in both cases. These measurements
exclude other workspace updates, plugin processing and screen compositing.

The workspace regression scrolls a track out of view before playback. Its note
starts beyond the FIFO capacity. After stopping and scrolling back the note
must appear over a previously empty grid while the earlier rest remains clear.

## Release measurements before edit dimming

Apple M3 Pro, arm64 Release, 48 kHz stereo, 256 frames, 120 BPM. A local harness
linked the Strata Release objects and drove Level with deterministic noise at unity.
Each row reports aggregate microseconds for the given number of simultaneous channels,
median / p95. Capture includes gain and meters. Timings exclude plugin processing,
host scheduling and OS compositing.

| Stage | 1 channel | 4 channels | 32 channels |
| --- | ---: | ---: | ---: |
| Level disabled, 2400 blocks | 0.08 / 0.08 | 0.21 / 0.29 | 1.58 / 1.63 |
| Level enabled, 4800 blocks | 0.13 / 0.17 | 0.38 / 0.71 | 4.83 / 8.50 |
| Two stereo transforms and band reduction per channel per tick | 17.6 / 19.0 | 76.7 / 79.3 | 642 / 673 |
| Incremental raster | 0.29 / 0.38 | 1.46 / 1.79 | 12.9 / 15.5 |
| Software draw clipped to 13 px | 5.08 / 5.54 | 17.1 / 20.8 | 126 / 179 |
| Full zoom rebuild | 86.2 / 99.0 | 383 / 445 | 3446 / 4101 |

Drain every eight blocks for 600 ticks at 1056 × 72 and 96 beats. For zoom,
fill all 4096 columns then alternate 192 and 512 beats for 100 redraws. The
32-channel case forces all channels visible to stress the shared classes.
A separate native workspace check used two hosted Cycle VST3 instances. The
first lane was pixel-identical after scrolling out and back while stopped.
Restarting from zero changed the played prefix and preserved the untouched suffix.

Keep one image per visible lane. Peak reduction across the hops intersecting
each pixel preserves narrow attacks. Incremental draws revisit just the new
and expired intervals. With four channels the retained timeline increased p95
zoom rebuild time from 0.31 to 0.45 ms and incremental raster from 1.13 to 1.79 µs.
Revisit peak mipmaps for longer histories or if profiling identifies horizontal
reduction as the bottleneck. The steady-state cost here is predominantly analysis.

## Audible presentation

Tag timed captures with the same transport pass as the output clock. Analyze
the bounded FIFO promptly, then hold completed hops in bounded UI storage.
Publish only the audible prefix on each display frame. Preserve heard history
on both sides of a seek, discard unheard data from abandoned passes and
finish earlier passes when the audible clock crosses a loop. Keep untimed
analysis immediate. Test waveform and spectrum at sub-hop zoom, including
a pending loop, stop, and redraw after a viewport change.
