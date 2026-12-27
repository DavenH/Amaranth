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
  Density and Spectrogram show the same generated impulse. Length, Room,
  Damping and Low cut shape the noise. The curve sets gain before convolution
  normalization. The response rebuilds asynchronously.
- **Maximizer** applies Drive before three linked stereo compressors. Attack
  and release are shared. Each band has threshold, ratio and makeup. A linked
  sample-peak limiter adds 2 ms of reported lookahead. Inter-sample peaks
  can exceed the ceiling.

## Editing the reverb tail

Drag the orange points to set Early, Body and Tail. Body starts one quarter
of the way through the impulse and can also move in time. Click empty space
to add points. Drag a segment or white grip to bend it, and scroll over the
grip to adjust sharpness. Right-click to remove an added point, reset an
anchor level or straighten a segment.

Log mode interpolates in dB. A straight line from 0 to −40 dB reaches
−20 dB (10% amplitude) halfway through. Linear mode interpolates amplitude,
reaching 50.5% on the same segment. The lowest level is −48 dB. Cycle mode
keeps the original built-in decay and applies linear amplitude trim.
Earlier projects open in Cycle mode. New instances start in Log mode.

## Build and check on macOS

Use the repository dependency setup with a full JUCE checkout. From the root:

```sh
cmake --preset plugin-debug -DBUILD_EFFECTS=ON
cmake --build --preset plugin-debug --target AmaranthEffects EffectEditorTest ReverbEditorTest Cycle --parallel 10
cmake --preset standalone-debug -DBUILD_DAW=ON
cmake --build --preset standalone-debug --target AmaranthDaw --parallel 10
build/plugin-debug/effects/EffectEditorTest
build/plugin-debug/effects/ReverbEditorTest
python3 scripts/check_effects.py --chain
```

Drag a bundle from `build/plugin-debug/effects/VST3/` into Strata to scan
it, then click an empty insert slot. The build copies only to that local
directory. The checker uses an isolated catalog, opens editors sequentially
and tests impulses, tones and parameter recall. Omit `--chain` to skip
the Cycle instrument, project reload and dual-rate offline renders.
