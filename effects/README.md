# Amaranth Effects

Five stereo VST3 inserts share Cycle DSP and a compact editor. Drag a track
horizontally or hold Shift before dragging for ten times finer adjustment.
Arrow keys step a focused control. Return edits its number. Double-click a
track to restore the default.

- **Equalizer** has two shelves and three bells. Positive Q selects the
  parametric response in EqualizerCore. The frequency and Q controls refer
  to the peak and its bandwidth. Drag a dot for frequency and gain, scroll
  on a bell for Q, or right-click to reset a band. Dots show each band's
  settings. The response includes all five bands and input and output gain.
- **Delay** adds echoes to the dry signal. Choose Free for milliseconds or
  a note division to follow host tempo. T means triplet and a dot adds half
  the note length. The interval is capped at four seconds. Until the host
  provides tempo, sync uses 120 BPM. Spin alternates the stereo emphasis
  over four repeats. Leave output headroom.
- **Distortion** pairs an 8× oversampled waveshaper with an editable short
  impulse. Use IR first to change which frequencies drive the distortion.
- **Reverb** synthesizes a stereo noise impulse from a repeatable seed.
  Density and Spectrogram show the same generated impulse. Length, Room,
  Damping and Low cut shape the noise. The curve sets gain before convolution
  normalization. The response rebuilds asynchronously.
- **Maximizer** applies Drive before three linked stereo compressors. Attack
  and release are shared. Each band has threshold, ratio and makeup. A linked
  sample-peak limiter adds 2 ms of reported lookahead. Inter-sample peaks
  can exceed the ceiling.

## Presets and comparison

The arrows step through factory programs. Click the name to choose one,
open a saved preset or save the active sound as an `.amfx` file. An asterisk
marks edits. Each bank has at most ten entries including Default. Neutral
sets Delay and Reverb dry, disables both Distortion stages or sets all
Maximizer ratios to unity with a 0 dB ceiling. Default is flat for Equalizer.

Click B to copy A the first time. Edit B or load a different sound, then
switch between A and B to compare. Projects remember both sounds and the
active side. A preset file holds one sound, including the editable curves
and any imported impulse. Preset files are specific to each plugin.

## Editing Distortion

- Shaper and Impulse each switch their stage on or off. With both active,
  the signal passes through the shaper first unless IR first is selected.
  Auto gain trims the shaped signal against a −12 dB reference. Output
  adjusts the final blend. The dry signal accounts for oversampling latency.
- The left plot edits the positive transfer curve. Cycle mirrors it for
  negative input. Drive scales the input, Bias moves the operating point
  and Asymmetry changes the relative drive of the two polarities.
- Click to add a point and drag to move it. Shift gives fine movement.
  Scroll over a point or Option-drag vertically to change sharpness.
  Right-click to delete an interior point.
- Draw a short impulse on the right. The lower plot shows its magnitude
  after the IR low cut. Load IR or drop an audio file to use up to 16,384
  frames mixed to mono. The contour then controls the sample envelope.
  Reset IR returns to the drawn model.
- Strata's low-latency monitoring skips inserts with reported latency.
  Turn it off to hear Distortion and Maximizer during live playback.

## Editing the maximizer

Each graph shows input dB horizontally and output dB vertically, before the
final limiter. Its orange points share parameters with the sliders below.

- Drag the middle orange point horizontally to set threshold.
- Drag the lower line up or down for makeup gain, or the right point for ratio.
- Scroll over the threshold point to set the transition width from 0 dB
  (hard) to 36 dB. The default is 12 dB.
- Drag the white grip or upper curve in two dimensions to bend the response.
  Scroll for sharpness. The grip appears when there is at least 32 px of
  horizontal travel above threshold and the ratio exceeds 1.
- Hold Shift when starting a drag for fine movement. Right-click resets the
  targeted control. On the upper curve it restores a straight segment.

The bend keeps the response and gain reduction monotone. The indicated ratio
sets the upper endpoint and continues above 0 dB input. Knee width and bend
coordinates are automatable in the host.

## Editing the reverb tail

Click **Play ping** for a single short test sound through the current Mix
and the inserts downstream. In Strata the transport can stay stopped.
The sample is embedded in Reverb and is independent of the track's clips.
Set Mix to 100% to hear the wet response alone.

Drag the orange points to set Early, Body and Tail. Body starts one quarter
of the way through the impulse and can also move in time. Click empty space
to add points. Drag a segment or white grip to bend it, and scroll over the
grip to adjust sharpness. Right-click to remove an added point, reset an
anchor level or straighten a segment.

Log mode interpolates in dB. A straight line from 0 to −40 dB reaches
−20 dB (10% amplitude) halfway through. Linear mode interpolates amplitude,
reaching 50.5% on the same segment. The lowest level is −48 dB. Natural mode
keeps the original built-in decay and applies linear amplitude trim.
Presets from before the curve editor open in Natural mode. New instances
start in Log mode.

Use **Mesh** to shape the spectrum as the impulse decays. The upper strip
shows the same response as the Gain view. Use the two icons to switch
between waveform density and the spectrogram.

![Reverb mesh and spectrogram in Strata](images/reverb-mesh.png)

- Select a time marker or click between markers to add a slice. Drag an
  interior marker to move it. Right-click it to delete it.
- Drag a lower point horizontally for frequency and vertically for gain
  (±18 dB). The two outer frequencies stay at 31.25 Hz and 16 kHz.
- Drag the curve near a point to change its sharpness. You can also
  Option-drag the point, use the scroll wheel or use the Sharpness slider.
- Click empty space to add a frequency point. Right-click an interior
  point to delete it or an endpoint to reset its gain and sharpness.
  Adding or deleting a point changes the mesh topology across all slices.
- Cycle morphs frequency, gain and sharpness between up to 16 time slices.
  Both Gain and Mesh stay active when switching views. A flat 0 dB mesh
  bypasses the filter.

## Build and check on macOS

Use the repository dependency setup with a full JUCE checkout. From the root:

```sh
cmake --preset plugin-debug -DBUILD_EFFECTS=ON
cmake --build --preset plugin-debug --target AmaranthEffects EffectEditorTest DistortionEditorTest EqualizerEditorTest ReverbEditorTest MaximizerEditorTest Cycle --parallel 10
cmake --preset standalone-debug -DBUILD_DAW=ON
cmake --build --preset standalone-debug --target AmaranthDaw --parallel 10
build/plugin-debug/effects/EffectEditorTest
build/plugin-debug/effects/DistortionEditorTest
build/plugin-debug/effects/EqualizerEditorTest
build/plugin-debug/effects/ReverbEditorTest
build/plugin-debug/effects/MaximizerEditorTest
python3 scripts/check_effects.py --chain
```

Drag a bundle from `build/plugin-debug/effects/VST3/` into Strata to scan
it, then click an empty insert slot. The build copies only to that local
directory. The checker uses an isolated catalog, opens editors sequentially
and tests impulses, tones and parameter recall. Omit `--chain` to skip
the Cycle instrument, project reload and dual-rate offline renders.
