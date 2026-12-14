# Cycle V2 DSP benchmarks

Implemented and verified with Xcode 26.6. See [the workflow](../cycle-dsp-benchmarks.md).

## Design

- Exercise NodeAudioProcessorFactory, configuration publication and prepared block
  processing directly. Use the offline renderer once per rate for identical preset
  input. Keep scheduling, error analysis and revision history in host tooling.
  Delete private executor test allocation and mutex hooks in favor of shared test
  diagnostics. Never link these probes to the product.
- Extend AudioPerformanceMetrics and the existing SPSC handoff. Sample prepared
  execution steps with bounded storage and constant work per invocation. Group
  by graph revision and step off-thread. Preserve existing phase metrics and
  measure incremental instrumentation cost on a fixed preset.
- Accept with Release A/B replay, automation and partition checks, safety and
  operation guards, timing warnings, graph attribution tests and an optional
  Instruments capture/export path. Keep benchmark adapters outside DSP.

## Ownership review

In the prototype, GraphAudioExecutor.cpp grows from 1321 to 1327 lines. The existing dispatch
around process and oscillator materialization is the sole place that sees
both branches, their prepared node key and the executed step. Keep only the
conditional clock reads and handoff there. Preparation, mixing and cache
ownership remain unchanged. RealtimeGraphRenderer.cpp grows from 830 to
833 lines to pass a pointer with existing operation counts. NodePerformance
owns bounded accumulation, revision changes and presentation. The audio
thread writes one step slot in constant time. The consumer scans at most
128 slots per sampled block. No executor or DSP is duplicated.

The positive mutex control exposed the previous same-image probe blind spot.
A separate macOS test library now interposes calls. BlockConvolver owns its
Transform and all associated scratch exclusively. Its mutable overlap and
input history already require a single caller. Use the existing exclusive FFT
mode to remove eight mutex calls seen on a prepared 512-frame Acoustic 2 block.
Keep the lock for independently shared transforms. Test convolution identity,
full graph replay and the scoped counter.

## Prototype verification

Release cd2f084b against 8d3ab36f used the same Apple Clang 21 standalone
preset on arm64. All 120 compressor cases had zero peak error against both
their reference and their largest partition. Gain automation failed the
partition gate on both revisions. The three-voice Acoustic 2 comparison
reported 1120 reference mutex calls and zero candidate calls in 128 blocks.
Captured A/B samples matched. Independent launches varied by up to 3.58e-7.
Sampled timing added an estimated 2.05% over stage timing in that run
(one-sided sign test p = 0.113). There was no significant slowdown signal.

The eight-voice run reported eight calls per sampled block at oscillator
materialization and one at each global effect. Time Profiler recorded the 12-second
workload and exported a hotspot report. XML tests cover tagged stacks,
named frames, repeated references and missing symbols.

## Where to investigate first

The factory sweep used prototype e8bc1e09, Release, 48 kHz stereo and
256-frame blocks. Notes start at MIDI 48 and advance in minor thirds.
After 16 warmup blocks, each run measured 128 blocks. Times are medians
of five batch means with telemetry disabled. The last sampled replay
supplied the oscillator share of timed node work. The oscillator step
includes the whole synthesis region, including interpolation and mixing.

| Factory preset | One voice, µs/block | Eight voices, µs/block | Oscillator share at eight voices |
| --- | ---: | ---: | ---: |
| Acoustic 2 | 112 | 649 | 96% |
| Bright Lead | 81 | 605 | 97% |
| Saxophone 3 | 68 | 321 | 86% |
| Padder | 43 | 262 | 88% |
| Acid Stab | 15 | 122 | 85% |

Acid Stab exceeded the 1e-6 replay tolerance at both voice counts. Treat its
figures as timing observations only. Use live callback telemetry to assess
deadline risk. Stage durations can overlap and come from instrumented runs.

1. **Spectral rasterization and sampling.** At eight voices Acoustic 2
   rendered 128 spectral sources per block. Rasterization averaged 297 µs
   and sampling 129 µs. In a separate three-voice trace, 18% of samples
   included `WaveformSampler::sampleAtIntervals`, 16% included
   `WaveformBakePolicy::finalizeBuffers` and 13% included `bakeGuideCurve`.
   Investigate repeated interval validation, slope passes and guide work.
   Preserve out-of-range handling, random guide variation and morph updates.
2. **Unison interpolation and pitch.** At eight voices Bright Lead spent
   46% of profiler samples inside frame composition, including 29% in
   six-point Hermite interpolation. Pitch increment calculation accounted
   for another 13%. Investigate sharing phase indices and coefficients across
   channels and frame pairs. Verify detuning and sample-accurate pitch changes.
3. **Frame refresh and transforms.** Check which spectral stages can reuse
   unchanged inputs at each control update. On Saxophone 3, forward and
   inverse transforms together averaged 90 µs per eight-voice block. Inspect
   conversions and copies around the transforms before replacing FFT code.

### Sensitivity checks

Temporary preset variants isolated one parameter at a time. Seven runs
alternated the order of variants with eight voices. Bright Lead took 220,
389 and 606 µs per block at Unison orders 1, 5 and 10, with 32 recipe renders
per block throughout. Acoustic 2 took 646 µs at a 64-sample control interval
and 235 µs at 256 samples, with recipe renders falling from 32 to 8.
These settings change the sound. Keep factory settings fixed when evaluating
an optimization and repeat the audio and operation-count checks.

### Grid units in small callbacks

An absent traversal unit no longer constructs a JUCE string for each of the
four axes of a signal payload. Present units remain owned by the metadata.
On this arm64 build the optional tag costs eight bytes per axis.

Five alternating Release replays of eight Saxophone 3 voices at 48 kHz
reduced median callback time from 28.8 to 26.4 µs at 16 samples and 70.4 to
68.9 µs at 64. At 256 samples the four-preset medians were within 1%.
At 16 samples p99 improved from 74.7 to 72.1 µs, but deadline misses rose
from 2 to 7 in 61,440 callbacks. At 64 samples p99.9 rose from 124 to
177 µs without a miss. Repeat the tail measurements before inferring a
polyphony limit from this throughput result.
