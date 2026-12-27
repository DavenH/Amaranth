# Amaranth Effects

Four stereo VST3 inserts share Cycle DSP and a compact editor. Drag a track
horizontally or hold Shift before dragging for ten times finer adjustment.
Arrow keys step a focused control. Return edits its number. Double-click a
track to restore the default.

- **Equalizer** has two shelves and three bells. Positive Q selects the
  parametric response in EqualizerCore. The frequency and Q controls refer
  to the peak and its bandwidth. The plot includes input and output gain.
- **Delay** adds echoes to the dry signal. Time is in milliseconds and Spin
  alternates the stereo emphasis over four repeats. Leave output headroom.
- **Reverb** synthesizes a stereo noise impulse from a repeatable seed.
  Length, Room, Damping and Low cut shape it. Early, Body and Tail set
  relative amplitude at the start, quarter point and end before convolution
  normalization. The plot shows the generated peak envelope. Changes rebuild
  asynchronously, so allow the new impulse to settle before auditioning.
- **Maximizer** applies Drive before three linked stereo compressors. Attack
  and release are shared. Each band has threshold, ratio and makeup. A linked
  sample-peak limiter adds 2 ms of reported lookahead. Inter-sample peaks
  can exceed the ceiling.

## Build and check on macOS

Use the repository dependency setup with a full JUCE checkout. From the root:

```sh
cmake --preset plugin-debug -DBUILD_EFFECTS=ON
cmake --build --preset plugin-debug --target AmaranthEffects EffectEditorTest Cycle --parallel 10
cmake --preset standalone-debug -DBUILD_DAW=ON
cmake --build --preset standalone-debug --target AmaranthDaw --parallel 10
build/plugin-debug/effects/EffectEditorTest
python3 scripts/check_effects.py --chain
```

Drag a bundle from `build/plugin-debug/effects/VST3/` into Strata to scan
it, then click an empty insert slot. The build copies only to that local
directory. The checker uses an isolated catalog, opens editors sequentially
and tests impulses, tones and parameter recall. Omit `--chain` to skip
the Cycle instrument, project reload and dual-rate offline renders.
