# Live channel spectrum

Implemented. Opt in from a track header. Keep the note editor above a separate time-aligned
lane with no legend. Show playback history through stop, restart on seek, loop, engine or
format change. History covers track output during transport playback, including silence.

- Capture after the track Level in the live graph. Copy stereo into a bounded single-producer
  FIFO, with sample positions. Drop on overflow. Never wait, allocate or transform in processBlock.
- Share the input, windowed power transform and logarithmic spectrum image in lib. A VST editor
  can drain its own input without a Strata clock or project. Reuse Transform, Buffer, the Cycle
  gradient and its transparent alpha curve. The offline pitched Spectrogram depends on a
  SingletonRepo and variable sample periods and cannot serve as a streaming analyzer.
- The workspace timer drains active inputs. Preserve stereo power under phase cancellation.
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
top 84 dB to Cycle’s 512-entry Burnt Alum table with its transparent alpha curve.
Visible lanes store 4096 columns of 16-bit indices (576 KiB), a viewport ARGB
image (297 KiB at 1056 px) and a 129-slot input queue (about 260 KiB) plus FFT
and overlap storage. A full queue drops new input and starts a new run on recovery.
Hiding the spectrum or scrolling it out of view releases the view and its history.
Stop freezes the last completed column. Resume, seek and loop reset on new data.

## Release measurements

Apple M3 Pro, arm64 Release, 48 kHz stereo, 256 frames, 120 BPM. A local harness
linked the Strata Release objects and drove Level with deterministic noise at unity.
Each row reports aggregate microseconds for the given number of simultaneous channels,
median / p95. Capture includes gain and meters. Timings exclude plugin processing,
host scheduling and OS compositing.

| Stage | 1 channel | 4 channels | 32 channels |
| --- | ---: | ---: | ---: |
| Level disabled, 2400 blocks | 0.04 / 0.08 | 0.21 / 0.25 | 1.58 / 1.63 |
| Level enabled, 4800 blocks | 0.13 / 0.17 | 0.38 / 0.50 | 4.83 / 7.33 |
| Two stereo transforms and band reduction per channel per tick | 17.5 / 18.3 | 70.6 / 75.5 | 604 / 632 |
| Incremental raster | 0.29 / 0.33 | 1.00 / 1.13 | 8.00 / 9.71 |
| Software draw clipped to 13 px | 4.67 / 5.13 | 16.6 / 19.9 | 126 / 168 |
| Full zoom rebuild | 72.6 / 85.4 | 287 / 307 | 2413 / 2541 |

Drain every eight blocks for 600 ticks at 1056 × 72 and 96 beats. For zoom,
fill all 4096 columns then alternate 192 and 512 beats for 100 redraws. The
32-channel case forces all channels visible to stress the shared classes.
A separate native workspace check used two hosted Cycle VST3 instances.

Keep one image per visible lane. Peak reduction across the hops intersecting
each pixel preserves narrow attacks. Incremental draws revisit just the new
and expired intervals. A full rebuild costs under 0.31 ms at p95 for four lanes.
Revisit peak mipmaps for longer histories or if profiling identifies horizontal
reduction as the bottleneck. The steady-state cost here is predominantly analysis.
