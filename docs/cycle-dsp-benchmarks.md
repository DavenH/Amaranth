# Cycle DSP benchmark workflow

See the [design and measured hotspots](TDD/cycle-v2-dsp-benchmarks.md) for the
baseline and the [standalone workflow](cycle-agent-runbook.md#cycle-v2-performance-regression-loop)
for live callback measurements.

Use the project SDK setup and `.env` from the repository root. The host analysis
requires NumPy. If the current Python already has NumPy, skip the environment
setup. The wrapper prefers the optional workspace environment below.

```sh
python3 -m venv .context/tmp/bench-env
.context/tmp/bench-env/bin/python -m pip install 'numpy>=1.24,<3'
scripts/cycle-bench compressor --quick --compare origin/master
scripts/cycle-bench compressor --compare origin/master
scripts/cycle-bench graph --voices 3 --compare origin/master
scripts/cycle-bench graph --preset cycle-v2/content/presets/acid-stab.cyclegraph --voices 8
scripts/cycle-bench graph --trace
```

The candidate is the working tree including pending edits. The optional reference
is an archived Git commit under `.context/tmp/bench-<sha>` using the workspace SDK
paths. Both builds use the standalone Release preset and the current driver. The
first comparison compiles the runtime twice. Subsequent comparisons reuse build
products. Only compare trusted revisions with compatible processor and graph APIs.
Build logs are under `.context/tmp/cycle-bench-*.log`.

## Factory preset levels

With the NumPy environment above, run both Release drivers on the working
tree. Each row records the source hash, migration name key and one fresh
process render. Pass repeated `--preset` arguments with exact file stems
such as `--preset Acoustic2 --preset acoustic-2` to narrow the sweep.

```sh
cmake --preset standalone-release
cmake --build --preset standalone-release --parallel 10 --target Cycle1Bench CycleBench
.context/tmp/bench-env/bin/python scripts/measure_cycle_levels.py .context/preset-levels-raw.csv
```

The sweep covers top-level factory files, including silent templates. Match
by key for triage and check source identity before diagnosing a migration.
Both drivers retain preset gain and effects. They render at 48 kHz in
256-frame blocks with seed 4721 and 16 idle blocks before capture. Velocity
is 102/127. Each performance lasts 2.56 seconds plus 1.536 seconds after
note-off. Play MIDI 36, 48, 60 and 72 separately, then 48/55/60/64 together,
then 36/43/48/52/55/60/64/67 together. Cycle 1 receives notes an octave
higher to align sounding pitch. The eight-note chord is held once, unlike
the repeated resets in the [Cycle 1 mix replay](TDD/cycle-1-dsp-replay.md#preset-mix-replay).

Peak is the maximum absolute sample across both channels and the entire
capture. The Cycle 2 driver attenuates by 1/16384 immediately before the
output clip, checks for saturation and restores the scale offline. The
Cycle 1 driver reads the synth output directly. Divide `over_frames` by
196608 for the fraction with either channel above unity. RMS averages
channel power over the hold or the strongest sliding 200 ms window.
These measurements describe digital headroom. Assess perceived loudness
separately.

## Processor comparisons

The compressor and gain scenarios prepare a real stereo processor, input views,
output storage and configurations before measurement. A first pass captures
audio and safety counts. Another pass warms the processor. A timed batch replays
the 32,768 frames four times including output handoff and any configuration
changes. Each round reverses execution order between builds. The default is
11 rounds. Use `--runs N` to change it.

- Full runs cover 44.1, 48 and 96 kHz and powers of two from 16 to 2048 frames.
  Quick runs cover 32 and 256 frames at 48 kHz.
- Workloads include silence, transients, sustained tones, automation every
  8192 frames and a seeded offline chord from Acid Stab or `--preset`. Both
  binaries read the same planar float32 files. Preset input comes from the
  candidate once per rate. The graph benchmark exercises both renderers.
- Median and p95 describe batch means per block. Use live callback telemetry
  for deadline spikes. Speedup divides the reference median by the candidate
  median. A warning requires a slowdown over 5% with a one-sided paired sign
  test below 0.01 per case. Treat warnings as leads, especially across many
  cases. Keep power, thermal state, concurrent load and workload constant.
- Each output is checked against its largest partition and the corresponding
  reference if supplied. JSON includes per-channel peak errors, RMS residual,
  null dBFS (`null` for exact cancellation), maximum Hann-windowed 1024-point
  magnitude difference, stereo correlation and the error in left minus right.
  Nonfinite input to a comparison yields a missing comparison and a failure.
- The default absolute sample tolerance is 1e-6. Set `--tolerance 0` for exact
  comparisons. Gain automation follows a 128-sample half-life from each change.
  Identical sample-aligned events should cancel across all block sizes.

Add a prepared single-input stereo effect by registering its production role
and parameter states in `scenarioFor` and adding its CLI choice in `benchmark.py`.
Use a graph preset for processors requiring context, routing or a model.

## Graph and live telemetry

Graph mode plays a seeded three-note chord through Acoustic 2 at 48 kHz, with
16 warmup blocks followed by 128 measured blocks of 256 frames. Set `--voices`
from 1 to 8. Check the observed voice count because presets can be monophonic.
The main timing uses disabled metrics. Two more replays isolate phase timing
and sampled node timing. The graph comparison checks audio across modes and
launches within tolerance. See `maxReplayPeak` for numerical variation.

Live `resetAudioPerformance` starts a generation. `inspectAudioPerformance`
includes `nodePerformance` for the latest graph revision. One callback in 16
is sampled. The step index and hexadecimal node key distinguish repeated kinds.
The oscillator materialization step includes its entire region. Percentages
divide by timed node work. Calls and nanoseconds are summed over voices before
division by sampled blocks including idle blocks. Active-block percentiles use
microsecond bucket upper bounds. Steps with index 128 or greater increment
`omittedCalls`. Callback queue drops appear separately in `telemetryDrops`.

On macOS, `graph --trace` launches a separate 12-second repeated preset workload
with Instruments Time Profiler. Install and open full Xcode first. The command
uses `DEVELOPER_DIR` or detects /Applications/Xcode.app locally. The trace and
exported XML sit beside the JSON. Hotspots count named leaf samples, including
startup work. Use the trace for timeline analysis. The CLI does not measure
device scheduling, cache misses or memory bandwidth directly.

## Regression history

Reports default to `.context/bench-history/<UTC>-<commit>-<processor>.json`.
Use `--output path.json` for CI artifacts. Preserve history outside the workspace
before archival. Compare matching hardware, configuration, compiler, preset and
input hashes. Inspect the dirty flag and binary hash. For example, track a single
workload over time with jq.

```sh
jq -r '. as $run | .cases[] | select(.rate == 48000 and .block == 32 and .signal == "preset")
  | [$run.utc, $run.candidate.commit, $run.hardware.cpu, .inputSha256,
     .candidate.medianUs, .candidate.operations.allocations] | @tsv' \
  .context/bench-history/*-compressor.json
```

A failed guard exits nonzero after saving the report. Guards cover invalid and
subnormal samples, audio mismatches, processor partition dependence, missing
graph telemetry, increases in graph operation totals and candidate realtime
violations. Timing warnings alone pass. Test-only diagnostics count ordinary
C++ new/delete on the measured thread and, on macOS, pthread mutex locks and
condition waits. Direct malloc, aligned allocation, other synchronization and
I/O are outside these probes. Lock counts are attempts, including uncontended
ones. The macOS lock hooks must live in a separate dynamic library for calls
from the executable to be observable.

```sh
.context/tmp/bench-env/bin/python -m unittest discover -s cycle-v2/bench
ctest --preset tests -R 'Node timings retain|Prepared processing diagnostics|Audio performance |Pitch-independent spectral control performs|Prepared realtime voice mixing'
```
