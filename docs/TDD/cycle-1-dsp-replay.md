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

## Voice ownership and invalidation

- Magnitude and phase layers only read ordered intervals. Pass their harmonic
  counts to the shared bake policy, skip integrals and use validated segment
  hints. Keep two integer arrays per voice, one per domain. Their size is
  bounded by half the maximum cycle period. The dense path stays available.
  Reserve geometry for the largest mesh per domain at voice preparation.
- The synth audio lock already serializes all callers of its private transform
  bank. Give those transforms exclusive access. Leave the outer synth lock and
  the modulation routing locks intact.
- Prepare guide resolutions at table rebuild. For an individual edit, stage
  the changed table and its downsampled products before taking the audio lock
  to publish them together. The shared sampler still applies the current
  noise, phase, vertical offset and gain. Each prepared guide uses at most
  8192 × H(256) floats, about 196 KiB. One extra staging set serves the panel.
- Each local envelope owns a key sized during voice preparation. Cycle 1
  meshes are mutable. Compare the routed morph, ordered cube identities,
  vertex values and loop/sustain membership. The scan is linear in cubes
  plus marker set lookups. It avoids slicing and baking on an exact hit.
  Changed topology outside prepared capacity, dynamic modulation, guided
  cubes, invalid waveforms and rebinding bypass or invalidate reuse.
  Playback and random draws still run at each note. Grow envelope playback
  state with Unison order or mesh binding before MIDI starts.

## Release results

Compared 1e067d97 with the production changes through 31cd633e on one M3 Pro.
Eleven alternating pairs per preset, eight voices, 48 kHz, 256 frames and
8,448 callbacks per build per row. Each cell shows before → after in µs.
The workload includes repeated hard resets and overrepresents note starts.

| Preset | Mean | p99 | Maximum | First chord median | Changed chord median |
| --- | ---: | ---: | ---: | ---: | ---: |
| Acoustic2 | 174.5 → 115.4 | 619 → 390 | 948 → 697 | 793 → 586 | 520 → 305 |
| BaroqueFlute | 119.1 → 94.8 | 499 → 321 | 1,208 → 788 | 707 → 620 | 412 → 257 |
| Saxophone3 | 108.5 → 90.0 | 687 → 489 | 1,091 → 1,011 | 952 → 876 | 580 → 384 |
| BrightLead | 206.5 → 200.1 | 529 → 467 | 961 → 1,862 | 800 → 793 | 412 → 347 |
| Padder | 150.9 → 137.9 | 712 → 598 | 1,155 → 1,184 | 1,021 → 922 | 579 → 476 |

The pooled mean fell from 151.9 to 127.6 µs. Neither build missed a 256-frame
deadline. The two higher maxima warrant follow-up. Across the five separate
768-callback probes, measured C++ allocations fell from 642,696 to zero,
with zero measured frees or condition waits on the new build. Acoustic2
retained 4,123 spectral frames and 16,492 harmonic rasters. Mutex calls
fell from 17,553 to 5,184. Every candidate PCM capture matched a complete
baseline capture byte for byte. Both builds produced two variants per preset.

At 32 frames (667 µs), Acoustic2 p99 fell from 618 to 387 µs and misses
from 24 to 1 of 8,448. The first chord missed 11 times before and once
after. BrightLead p99 fell from 554 to 437 µs and misses from 44 to 13.
Its first chord still missed 10 of 11 deadlines. These are offline wall
times, sensitive to scheduling. They do not establish live polyphony.

## Cycle 2 follow-up

Measured the Release SpectralFrameTransformStage in isolation with the same
Accelerate backend. At 48 kHz with zero detune the lowest supported pitch
requires a 16,384-sample maximum. Across 15 batches the median preparation
time was 1.62 ms for one bank and 13.19 ms for eight. Each bank reserves
393,416 bytes in float buffers before vDSP setup storage. Sharing one saves
2.63 MiB of these buffers per eight-voice region.

RealtimeGraphRenderer mixes voices sequentially. The executor also creates
offline and traversal renderers. The [Cycle 2 follow-up](cycle-v2-oscillator-region-performance.md#sharing-spectral-transform-storage-across-voices)
scopes scratch to the executor, preserves per-voice held spectra and measures
whole-graph preparation and peak process memory.

For equal buffers the existing identicalSpectrum check took 95 ns per
512-bin magnitude/phase pair and 339 ns at 2,048 bins (15 batches of
100,000 calls). Source equality alone cannot guarantee identical results
after panning or a channel-dependent transfer. Prioritize FFT setup over
adding graph-wide mono metadata solely to avoid these comparisons.

## Preset mix replay

Run `build/standalone-release/cycle/Cycle1Bench cycle/content/presets/Acoustic2.cyc 256 8 mix .context/tmp/mix.f32`
from the repository root. This offline mode keeps preset effects and gain.
Inspect planar float samples numerically before listening. The dry timing
and probe modes still disable effects and fix gain at 0.1.

On 2026-12-28, eight voices at 48 kHz produced a minimum of −695.90 during
the 64 hard resets. Disabling only reverb gave −3.40. The reverb's unipolar
noise added a DC component when Highpass was zero. The shared kernel now
removes DC at every setting, preserving the shaped low bins. That alone
reduced the minimum to −17.12. The remaining accumulation was in Cycle 1's
stereo mix. It passed a full wet buffer and a shorter 235/236-frame
destination to VecOps, so the multiply returned without overwriting scratch.
Using the shared reverb mixer on active spans removed that failure and the
duplicate width law. Changing only the mixer left mean levels of −1.80 and
−1.37. With both changes the means were −0.058 and −0.031.

| Block | Preset minimum | Preset maximum | Dry absolute peak |
| ---: | ---: | ---: | ---: |
| 32 | −5.15 | 4.47 | 0.335 |
| 256 | −3.47 | 3.80 | 0.335 |
| 512 | −3.41 | 3.69 | 0.335 |

This stress mix still exceeds unity. No output gain, limiting or voice
reset behavior was changed. The regression compares a stereo impulse and
its silent tail across full and alternating short callbacks.
