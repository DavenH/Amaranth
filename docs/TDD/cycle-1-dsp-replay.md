# Cycle 1 voice performance

Use the standalone engine with device startup suppressed and the ordinary file
manager, MIDI and synth callback. Keep timing, spectral counters and the shared
realtime probes in a separate executable. Compare 1 and 8 voice runs with fixed
seeds. Distinguish first chord, sustained callbacks, retriggers and pitch changes.
Measure callback tails and deadline misses, operation counts, and compare PCM.
These are offline measurements. Track existing locks separately from regressions.

1. Establish Release replay, including safety and audio controls.
2. Reuse interval-only sampling in magnitude and phase layers. Preserve the dense
   fallback and inactive layers. Reuse prepared guide products on stable tables.
3. Audit FFT ownership and note-start envelope invalidation. Keep note, guide,
   loop and release state independent of reusable geometry.
4. Investigate propagating mono state and sharing FFT resources in Cycle 2.
   Only adopt changes with evidence of a benefit and safe lifetimes.

Delete redundant slope, integral and guide passes where eligible. Retain mutable
editor behavior and avoid introducing callback allocations or locks.

## Reproducing

Build with `cmake --preset standalone-release` and
`cmake --build --preset standalone-release --parallel 10 --target Cycle1Bench`.
Run `python3 cycle/bench/replay.py cycle/content/presets/Acoustic2.cyc`.
Save a copy of the executable on this machine before edits and add
`--reference .context/tmp/c1base` for alternating runs. Keep the build directory
for the probe library. Use `--block 32 --voices 8 --pairs 9` for short blocks.

The driver disables the five mix effects, retains Unison and fixes gain at 0.1.
Each fresh process runs 16 idle blocks at 48 kHz before MIDI 37 upwards at
velocity 0.8. The chord lasts 256 callbacks. Then 16 repeats and 48 changing
chords last eight callbacks each. The hard voice stop occurs outside timing.
The first callback after each start includes MIDI processing. Sustain includes
all other active blocks. The JSON pools callback times by phase and counts
elapsed times above the block budget. Report variation against each build's
first probe, including every timed process. With a reference, require every
candidate to match a complete reference capture within 1e-6, identical frame
and raster counts, and no increase in measured realtime operations. Without a
reference the audio check tests repeatability alone. See the [two observed
variants](audio-bugs.md#cycle-1-dry-replay-has-two-repeatable-variants). A separate run counts left-channel
spectral stage events, C++ new/delete and on macOS pthread mutex locks and
condition waits. Counts exclude idle and setup. These probes cannot establish
freedom from all allocation or contention. The executable also emits raw CSV
and planar native float stereo when run directly. Keep the probe out of products.

## Removing lookup allocations

In a diagnostic Acoustic2 run 1,644 of the first 1,700 allocation stacks
constructed a JUCE string, especially in modulation routing. Keep owned copies
of registration names in the repository. Lookup accepts JUCE StringRef and
hashes a non-owning view of the same native characters. Registration remains
off the audio thread. Expected lookup cost stays constant in service count.
An intermediate ordered map removed allocations but increased callback time.
