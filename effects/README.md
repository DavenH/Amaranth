# Amaranth Effects

Nine stereo VST3 inserts share Cycle 2's rotary controls. Drag up to increase
a value or down to decrease it. Hold Shift at any point during a drag for
ten times finer adjustment. Arrow keys step a focused knob. Press Return
or click the name above a knob to type a value. Double-click a knob to
restore the marked default.

- **Balance** trims or boosts gain separately from the track fader. The range
  runs from mute at −96 dB to +12 dB. Pan attenuates the opposite channel.
  Both controls start neutral and ramp over 10 ms.
- **Ring Modulator** multiplies both channels by one sine carrier. Set its
  frequency from 0.1 Hz to 20 kHz. Try 5 Hz at 50% wet for tremolo or 100%
  wet at audio frequencies for metallic sidebands.
- **Bitcrusher** quantizes to 2–24 bits and holds each stereo sample for
  1–64 frames. At 48 kHz, 4x reduction gives a 12 kHz sampling rate.
  Use 1x to change only bit depth. Wet mix blends the result with the input.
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
- **Chorus** adds two to eight detuned voices per side. Start with Subtle Double
  for a close blend or Pure Width to preserve the dry mono sum.
- **Distortion** pairs an 8× oversampled waveshaper with an editable short
  impulse. Choose which stage runs first beside A/B.
- **Reverb** synthesizes a stereo noise impulse from a repeatable seed.
  Density and Spectrogram show the same generated impulse. Length, Room size,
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
sets Ring Modulator, Bitcrusher, Chorus, Delay and Reverb dry, disables both
Distortion stages or sets all Maximizer ratios to unity with a 0 dB ceiling.
Default is neutral for Balance and Equalizer.

Click B to copy A the first time. Edit B or load a different sound, then
switch between A and B to compare. Projects remember both sounds and the
active side. A preset file holds one sound, including the editable curves
and any imported impulse. Preset files are specific to each plugin.

## Editing Chorus

![Chorus with six voices per side and the Dense Ensemble preset](images/chorus.png)

Voices per side counts only the delayed copies. The default is four per
side. Try two for the original sound, six for Dense Ensemble or eight for
Velvet Swell. The levels fade between counts over 40 ms. Each doubling
reduces the gain per voice by 3 dB to keep the blend approximately even.

### Motion

The graph previews six seconds of delay movement from the start of the
effect. Gold lines read the left input and teal lines the right. Drag horizontally
for Rate and vertically for Depth. Steeper slopes give larger pitch changes.
The centre delays stay between 9.5 and 24.5 ms. Each voice reads from
continuous history. Shortening the delay raises its pitch until the motion
reverses. Lengthening the delay lowers its pitch and restores that history.

Detune sets the extra pitch separation in cents. At a step of 6 ct,
the first pair on each side adds about ±6 cents, the second ±12, the
third ±18 and the fourth ±24. Each pair glides through a reversal before
it runs out of delay. Rate and Depth still contribute their own pitch
movement. A zero step restores the original motion. Slow Ensemble and
Dense Ensemble use 6 ct. Velvet Swell uses 8 ct. To soften the beating
on sustained notes, try 2–3 ct with 20% feedback. Rate controls the base
drift. The extra detuned pairs reverse independently of Rate.

### Chorus send

These controls shape the copy of the input that feeds the extra voices
inside Chorus. Low cut keeps bass out of those voices. Raise Ducking to
send less of each attack into the chorus, keeping the start of each note
clear. Both controls leave the dry signal alone.

### Feedback

Amount sends each voice through two moving delays on the opposite
channel. Hosts list this knob as Feedback. Lower Damping to soften the
highs on each repeat. At zero feedback, Damping has no effect.

Start with Slow Ensemble and switch to Dense Ensemble to hear 58%
feedback at the same settings. Velvet Swell goes further with 73%
feedback and a 3.4 kHz loop filter. At high settings listen for
ringing on sustained notes.

### Mix

Center level controls how much of the average of the delayed channels returns
to both speakers. At zero only the stereo difference remains, so folding
the result to mono gives the original signal. Raise it for thickness on a
single speaker. Some comb filtering is possible as the voices reinforce or
cancel the dry signal. Try A/B in mono as well as stereo.

Wet level adds the chorus voices to the original signal, so leave headroom.

## Editing Distortion

![Guitar Cabinet waveshaper and impulse response](images/distortion.png)

Use the order selector beside **A/B** to choose which stage runs first.
**Shaper first** lets the impulse filter the harmonics created by the
waveshaper. **IR first** lets the impulse change which frequencies drive
the waveshaper. Try Bass Growl for an IR-first example. The host automation
parameter is **IR first**.

Click the lightning bolt next to either stage to bypass it. For waveshaping
alone, bypass **IR modeller**. Its graph and knobs dim and keep their edits.

### Waveshaper

Pre-gain drives the curve. **Bias** shifts the signal along the curve.
At +10%, both halves move up by 0.10. **Asymmetry** changes the drive on
each half separately. At +20%, the positive half gets 1.2× drive and the
negative half gets 0.8×. Bias is added after that. Hosts list these knobs
as Input offset and Half-cycle balance.

**Auto gain** trims the level when the curve boosts a −12 dBFS reference
signal. It only turns the signal down. Loudness still depends on the input.

**Input peaks** shows the strongest positive and negative excursions across
both channels just before lookup. Each bar reaches the end when that half
of the signal reaches the end of the curve.

Click to add a point and drag to move it on either editable curve. Shift
gives fine movement. Scroll over a point or Option-drag vertically to
change sharpness. Right-click to delete an interior point.

### IR modeller

- **Waveform** shows the impulse in samples. Drag the points to shape
  the light curve. The pink trace shows the processed impulse when
  filtering or gain changes it. The coloured background shows the
  frequency response from low to high vertically. The graph below
  plots that response in dB against frequency.
- High-pass removes bass from the impulse. Set it to zero to bypass the
  filter. Length selects 128 to 16,384 samples in powers of two. Drawn
  impulses use 48 kHz.
- Click **Load IR…** or drop an audio file onto the graphs. Preview
  the selected interval and choose **Use samples directly** to keep the
  recording or **Model as a curve** to fit editable points. Click **Load IR**
  to replace the impulse, reset its envelope and enable the stage.
- The preset embeds up to 16,384 mono samples at the file rate. Length
  trims or pads direct samples and stretches a fitted curve. To fit a
  different interval, change Length and reload the file.
- **Edit gain envelope** lets you shape the level after filtering. Drag
  endpoints, add points or bend a segment as in Reverb. Straight segments
  apply exponential gain. Click **Done** to return to the waveform.
- To restore the default drawn impulse and flat gain envelope, choose
  **Reset impulse** from the arrow beside **Load IR…**.

### Output

Wet mix blends the latency-aligned input with the full processed chain.
Gain adjusts the level of the blend.

Strata's low-latency monitoring skips inserts with reported latency.
Turn it off to hear Distortion and Maximizer during live playback.

## Editing the maximizer

Each graph shows input dB horizontally and output dB vertically, before the
final limiter. The knobs under each graph share its band colour. They set
that band’s threshold, ratio and makeup gain.

The silver knobs in the **Global** row follow the signal from left to right.
Drive sets the input gain. Low split and High split set the two crossover
frequencies. Attack and Release set the timing for all three compressors.
Ceiling limits the combined output.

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

Under **Space**, Length sets the duration and Room size controls how soon
the reflections build up. Variation chooses a repeatable reflection
pattern, listed as Noise seed in the host. **Tone** groups Damping and
Low cut. The **Envelope** knobs follow the three anchors on the Gain graph.

Click **Play ping** for a single short test sound through the current Wet mix
and the inserts downstream. In Strata the transport can stay stopped.
The sample is embedded in Reverb and is independent of the track's clips.
Set Wet mix under **Output** to 100% to hear the wet response alone.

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
  Option-drag the point, use the scroll wheel or use the Sharpness knob.
- Click empty space to add a frequency point. Right-click an interior
  point to delete it or an endpoint to reset its gain and sharpness.
  Adding or deleting a point changes the mesh topology across all slices.
- Cycle morphs frequency, gain and sharpness between up to 16 time slices.
  Both Gain and Mesh stay active when switching views. A flat 0 dB mesh
  bypasses the filter.

## Install for your macOS account

Run `./scripts/deploy_plugins.py effects` from the repository root.
This publishes the nine signed Release builds under
`~/Library/Audio/Plug-Ins/VST3/Amaranth/`. Restart running hosts to load
the new binaries. Use `./scripts/deploy_plugins.py effects --rollback`
to restore the previous set.

For first use in Strata, drag each installed bundle into the window one
at a time, or choose **Scan VST3...** from an empty insert slot. Click an
empty slot to pick an effect. Strata saves scanned paths in
`~/Library/Application Support/Strata/plugins.xml` and reads the catalog at launch.
Install updates at the same paths to preserve saved plugin identifiers.
Keep any older builds referenced by existing projects until those projects
have been migrated.

## Build and check on macOS

Use the repository dependency setup with a full JUCE checkout. From the root:

```sh
cmake --preset plugin-debug -DBUILD_EFFECTS=ON
cmake --build --preset plugin-debug --target AmaranthEffects BalanceEditorTest RingModulatorEditorTest BitcrusherEditorTest ChorusEditorTest EffectEditorTest DistortionEditorTest EqualizerEditorTest ReverbEditorTest MaximizerEditorTest Cycle --parallel 10
cmake --preset standalone-debug -DBUILD_DAW=ON
cmake --build --preset standalone-debug --target AmaranthDaw --parallel 10
build/plugin-debug/effects/BalanceEditorTest
build/plugin-debug/effects/RingModulatorEditorTest
build/plugin-debug/effects/BitcrusherEditorTest
build/plugin-debug/effects/ChorusEditorTest
build/plugin-debug/effects/EffectEditorTest
build/plugin-debug/effects/DistortionEditorTest
build/plugin-debug/effects/EqualizerEditorTest
build/plugin-debug/effects/ReverbEditorTest
build/plugin-debug/effects/MaximizerEditorTest
python3 scripts/check_effects.py --chain
```

The checker loads `build/plugin-debug/effects/VST3/` bundles with an
isolated catalog, opens editors sequentially
and tests impulses, tones and parameter recall. Use `--chain` for a batched
nine-insert SimpleBass project or `--incremental` to add the original five
inserts one at a time after loading OohAah. Both checks reopen the project,
require audible output at 44.1 and 48 kHz and verify bypassed audio. Omit
both flags to skip Cycle.

## Measuring processing and paint time

Build the opt-in Release benchmarks and run them sequentially on an idle machine.

```sh
cmake --preset plugin-release -DBUILD_EFFECTS=ON
cmake --build --preset plugin-release --target EffectBenchmarks --parallel 10
for effect in Balance Bitcrusher RingModulator Chorus Distortion Delay Equalizer Maximizer Reverb; do
    "build/plugin-release/effects/${effect}Benchmark"
done
```

Each executable prints median, p95 and maximum microseconds for 48 kHz
stereo blocks and 1× software repaints. Distortion also sweeps the IR
high-pass at both length limits. An optional output path records raw
float samples in left then right blocks for comparing two builds. Omit
the path when timing. These tests exclude host scheduling and compositing.
