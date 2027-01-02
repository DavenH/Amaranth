# Dedicated VST3 effects

Implemented. Build six independent stereo inserts with JUCE's VST3 client.
Keep CycleDelay's additive repeats and spin, EqualizerCore's five Butterworth
bands, ReverbKernel's stereo noise and the Cycle 2 linked peak detector.
Share the detector in lib and remove the graph-local implementation. Reserve
delay history and EQ stages before playback. Prepare new reverb responses
on a worker with the shared ConvReverb and crossfade on replacement.
Use three phase-compensated Linkwitz-Riley bands followed by linked sample
peak limiting. Keep product parameters and plots outside graph and host code.

Use Cycle 2 property controls and Burnt Alum for response data. Use 680 px
for the standard editor, 800 px for Chorus, 820 px for Delay, 1020 px
for Distortion and 1152 px for Reverb.
Keep 18 px margins, a dominant response view, aligned 46 px rows and editable values.
Use a 150 px relative slider drag, Shift for fine movement, arrows and numeric entry
for values finer than one pixel. Restore state through host parameters.

Verify the actual bundles in Strata with stereo stimulus, editor creation,
state recall, characteristic response and tail checks. No duplicate graph
implementations or installed global bundles are required.

## Verification

The Strata probe checks quarter-second repeats, centred bell gain, repeatable
noise edits, late energy, linked stereo gain and the driven ceiling. The chain
test reloads two Cycle SimpleBass notes and renders at 44.1 and 48 kHz.
It compares the 48 kHz RMS with all six inserts bypassed. Distortion
and Maximizer retain dry audio across host bypass to preserve latency.
EffectEditorTest delivers JUCE mouse events to the component at the fader
coordinates and checks host parameter movement, endpoints and keyboard steps.
See effects/README.md for the build and usage. Cycle retains first-order
shelves and its original band mapping. The insert opts into second-order
shelves and centred Q. Delay offers milliseconds or tempo divisions and
four spin positions.

## Shared controls and editable impulses

Implemented. Move the dependency-free Cycle 2 property rows, slider painters
and metrics into lib. Keep the mesh lock adapter in Cycle 2. Replace the
plugin fader implementation with these controls and host attachments. Use
18 px side insets, a 44 px header and 46 px compact rows. Align three
maximizer plots with their control columns. Put labels and gain reduction
inside each plot. Use subdued subdivisions and stronger scale intervals.
Keep labels and values 16 px above each track, with a 12 px indicator and
the full 30 px drag target. Keep Cycle 2 defaults. Omit descriptive subtitles
across the suite. Reuse the keyboard grain under the plots and clip a cached
watercolour wash to the response fills.

Reuse Strata's StreamingStft, WaveformHistory and SpectrumHistory on the
kernel worker with padded edges. Reuse ControlBend evaluation, path, grip
and segment gestures for editable amplitude over the same time rectangle.
Store added points and bends with the plugin state. Never analyze or allocate
on the audio callback. Check quiet edits, state restore, both views, graph
geometry, host processing and existing Cycle and Strata tests.

Log mode interpolates the envelope in decibels before converting to gain.
Linear mode interpolates in amplitude. A 0 to −40 dB line reaches 0.1 gain
at midpoint in Log and 0.505 in Linear. ReverbEditorTest covers these values and both images, repeated
point edits, bends and state recall. The worker can replace a pending impulse
while playback is stopped. The callback takes the latest one at a block boundary.

On macOS both the old and new Strata projects reopened. The chain rendered
at both rates without clipping or non-finite output. The wider test filter
also matched two existing failures confirmed on 4cfc04cf. The offline capture
test needs the absent spectral-reference.cyclegraph fixture, and the canvas
automation test cannot find expanded:mesh.panel3D.

## Spectral tail editing

Use log-frequency positions and independent time rails. Render non-cyclic
frequency slices through TrilinearMeshRasterizer for both the response line
and the impulse filter. Apply the same real gain to each complex bin pair
with windowed overlap-add on the impulse worker. Bypass flat meshes exactly.
The active interaction and migration rules appear under Reverb time rails
and onset below.

## Editable maximizer transfer curves

Use one dB law in the transfer plot and linked detector. Keep the JUCE
peak envelope, attack and release. Use a symmetric quadratic knee with
a variable width (12 dB on a new maximizer, 0 dB in Cycle 2). Shape the
compressed branch with Strata's rational bend. Constrain its slopes to
keep output and attenuation monotone. Continue the ratio beyond 0 dB.
Keep gain computation allocation-free using block vector maths and a
fixed interpolation table refreshed only when the bend changes.

Each graph edits the same host parameters as its column. Drag threshold
at the knee, makeup on the lower line, ratio at the upper endpoint, and
the bend on the compressed segment. Use wheel input for knee width and
grip sharpness. Keep round-trip state and host gestures for shape edits
without extra slider rows or migration. Exercise all three bands, soft
and hard knees, extreme ratios, stereo linking, state and host output.

Implemented. MaximizerEditor owns the band layout, hit testing and host
gestures. Low, Mid and High each share a subtle background tint and
column bounds with their threshold, ratio and makeup knobs. Match each
knob arc to its band. Centre the bottom corners on the outer
knobs so the inset stays even. Keep the top corners square.
The silver Global row groups input drive, crossovers, compressor timing
and output ceiling in signal order. Keep host parameter order intact.
The shared CompressorCurve owns the transfer law and interpolation table.
The graph and detector both use this law.
MaximizerEditorTest checks the curve at knee boundaries, monotonicity,
stereo linking, graph and knob synchronization, band grouping, host gestures and recall.
The Strata probe compares straight and bent responses on a 1 kHz tone below
the limiter. A saved four-effect project restored all edited parameters
and rendered at both rates. The known Cycle visualizer assertion recurred
during the render with zero non-finite output samples.

## Direct editing and audition

Give the EQ five frequency/gain handles and wheel Q on the three bells.
Use the slider parameters and bracket host automation gestures. Give Delay
a host-synced division choice alongside free milliseconds. Read the host
clock in processBlock and reserve the longest tap before playback.

Use editable phase on Cycle's one-dimensional time mesh. Preserve order,
interpolate all vertex dimensions and use the same
rasterizer for display and filtering. Support direct sharpness gestures.
Audition the latest edited response from silence without saving a trigger.
Check state, timing, real editor gestures, signal output and live Strata
playback with a repeating test clip.

Implemented. Play ping queues the embedded sample after pending impulse
edits. Decode and resample in prepareToPlay. Mix with the stereo input
before the dry split. Strata's master meters registered both channels and
the decaying tail with the playhead stationary. The original demo produced
audio from beat zero but contained only one short note. A second project
reopened with eight beats of looping test hits and a 312.5 ms eighth note
at 96 BPM. Both offline rates rendered cleanly. Editor tests exercise the
five EQ handles, tempo changes, preview brightness, moving mesh peaks,
sharpness, the two-endpoint case, state recall and ping playback.

## Distortion and presets

Implemented. Share the VST program and preset browser code across the six
effects. Give each bank an initial setting and six to eight distinct sounds.
Recall complete APVTS values plus editable models, including imported samples.
Use a compact previous/name/next and A/B group in the existing 44 px header.
Keep the 46 px rows, 150 px slider drag and 10x precision modifier. Check for
header collisions in all views and test host program selection in Strata.

Use Cycle's PointListWaveformRasterizer, WaveshaperTransfer and IrModel in
a two-stage stereo insert. Separate the pool constructor from Oversampler
so an insert can supply its own storage. Keep audio allocation free, reserve
8x oversampling and align the dry path. Prepare edits off the callback.
Put the shaper and short impulse side by side with the frequency response
below the impulse. Keep hit radii larger than the three-pixel points.
Check editing, imports, routing, bypass, sample rates, preset comparison
and persistence through hosted save, reload and render.

The shaper uses the positive half of Cycle's mirrored table. Bias and
asymmetric drive precede lookup. A DC blocker follows downsampling.
The initial drawn impulse is 128 samples at 48 kHz. File imports use up to
16,384 mono samples at the source rate. An editable dB envelope applies to both kinds of impulse. Use the same Cycle prefilter for both. Reverb
and Distortion exchange completed kernels through PreparedSlots.

DistortionEditorTest exercises all ten programs, checks both orders,
checks the neutral signal at reported latency and verifies the editable
curves, A/B recall and a portable preset with embedded audio. Use a 0.145 RMS multitone to check the eight named distortion sounds.
This is a reference-level comparison. Loudness depends on the source.
Strata restored Tube Preamp on A and Guitar Cabinet on B. All ten programs
rendered audible audio from the test ping through the full insert chain.

### Impulse and toolbar revision

Use Cycle's eight impulse lengths for both sources. The frequency response
and highlighted filtered waveform must represent the same kernel as audio.
Keep the original knots editable over the full impulse interval. Importing respects the selected length. Shorter settings trim the
working copy, leaving all embedded samples available for later extension.

Keep both orders on the existing `first` automation parameter. Default
to Shaper first and keep Bass Growl on IR first. Use the same segmented
selector as A/B immediately to its right. Compare the two orders in
rendered audio and verify routing recall in sessions and A/B snapshots.

### Distortion stage controls

Use the approved 1020 × 574 layout. Centre presets, A/B and routing, reserve the
right header for an unlabelled meter, and put Cycle 1 power buttons,
Auto gain and IR actions beside the stages they control. Bypass dims
the plot and associated knobs. Draw two horizontal peak bars outside
the shaper plot using the stereo extrema immediately before lookup.
Retain the 368 px plots, sample ruler and separate spectrum.

Use the same load dialog after opening or dropping a file. Preview
direct samples and Cycle's fitted model for the selected interval
without changing audio until confirmation. Cancel preserves edits and
bypass. Keep waveform editing as the main view, with gain envelope
editing and a separate reset action under the load menu. Remove the
permanent waveform selector, fit and restore actions, and cursor lines.
Verify both choices, cancellation, bypass, meter isolation and recall.

Cycle's AutoModeller fits the active window off the UI thread during import.
Bound candidate points before nonlinear fitting. Separate the legacy
interactor adapter so the plugin links the same engine without Cycle UI.
Save both source audio and edits. Raw playback bypasses curve rasterization.
Apply the shared log envelope after normalizing the filtered IR to keep
gain edits absolute. Reverb and Distortion share GainEditor for insertion,
anchor drag, segment bend and sharpness. Reuse the EQ's logarithmic grid
in the response plot. Verify the first-N boundary, midpoint attenuation,
filter display, marker and arrow geometry, gestures and state recall.

## Processing and repaint review

Use the shared waveshaper table for both the oversampled signal and its
513-point preview. Accelerate's vDSP table interpolation clamps endpoints
and handles partial vectors. Other builds retain scalar interpolation.
Use Buffer for gain ramps, dB conversion and FFT magnitudes. Reuse the
existing spectrum when the envelope is flat at unity. Keep recursive
filters, limiter history and bent-segment evaluation in their existing
engines. Check stereo output against the previous implementation.

Clip meter paints before building the graph. Precompose the paper tile
once. Distortion caches each panel at the physical pixel scale. Changes
to cutoff, sample count or gain update the filtered signal and spectrum
without fitting or redrawing the waveshaper. Check that cached ink matches
the initial capture and only the right plot changes when cutoff moves.

Release on Apple M3 Pro, compared with 1f1c8c65 at 48 kHz. Alternate run
order for five Distortion pairs and three Equalizer and Reverb pairs.
Delay and Maximizer have three current runs each. Each case uses 2,048
timed blocks after 256 warmups or 100 software paints after 10 warmups.
Median full repaint fell from 2.55 to 1.18 ms for Distortion and 2.75 to
2.17 ms for Reverb. EQ meter time fell from 100 to 6.8 µs. Changing cutoff
on a 16,384-sample impulse took 2.00 ms, down from 2.06 ms.

Distortion's active 256-frame median was similar at 77.5 and 77.6 µs,
with p95 increasing from 84.8 to 91.8 µs. Across 64, 256 and 512 frames,
the largest absolute stereo sample difference was 1.2e-7. A one-second
profile at 1 ms intervals put 679 of 806 processBlock samples in JUCE's
8× upsampling and downsampling. Preserve filter quality. These measurements
do not establish live callback deadlines or display frame rates.

## Shared half-band oversampling

Use the shared Oversampler start/stop block contract for Cycle, Cycle 2 and Distortion.
One instance owns one channel. Cascade 2× FIR stages for 2/4/8/16×, bypass
at unity, and reserve history and scratch before processing. Factor changes
must clear stale history without allocating. Derive integer host latency from
the stage delays and align bypass and dry signals. Remove Distortion's local
JUCE oversampler and the zero-stuffed full-rate round trip.

Keep the oscillator and IR sampleDown path separate as FirDecimator. These
sources already supply high-rate samples. Preserve the existing one-way
kernel, phase, wrap and tail conventions, including the IR golden samples.

Use JUCE's half-band designer off the audio thread. Split a delayed phase
from the dense FIR phase. Check impulse timing, partition invariance, factor
changes, channel isolation, passband and folded harmonics. Compare Release
at 48 kHz with the existing 8× JUCE insert, then verify hosted processing.

### Measured tradeoffs

On Apple M3 Pro in Release, the first phase uses 54 taps and subsequent
phases use 16, 12 and 16 taps after alignment. At 8× that is three
interpolations and three decimations per channel. Each direction evaluates
54 + 2 × 16 + 4 × 12 = 134 dense coefficients per input frame. The
previous Cycle 32-tap full-rate FIR evaluated 8 × 32 = 256 per direction.
The delayed phase uses copies and the decimator combines both phases.

Median µs for an isolated stereo round trip, 256 frames at 48 kHz.
Five runs per implementation, 2,048 timed blocks after warmup.

| Factor | Cycle before | JUCE maximum quality FIR | Shared | Shared latency (frames) |
| --- | ---: | ---: | ---: | ---: |
| 2× | 2.25 | 17.79 | 1.33 | 54 |
| 4× | 3.71 | 34.75 | 2.46 | 62 |
| 8× | 6.83 | 61.54 | 4.17 | 65 |
| 16× | 13.04 | 105.79 | 8.25 | 67 |

Cycle's internal waveshaper delay estimate was 16, 8 or 4 frames at 2×,
4× or 8×. Parallel graph paths can therefore have different alignment.
Unity remains zero delay. Distortion keeps its 65-frame latency. For a
9 or 10 kHz sine through a cubic at 48 kHz, 8× folded third harmonics
measured −112 and −96 dBc, compared with −99 and −94 dBc for JUCE.
The new passband and unity interpolation gain change existing sounds.

With Tube Preamp, five alternating runs of DistortionBenchmark against
ff86e621 gave these active stereo processBlock times in µs.

| Frames | Previous median | Shared median | Previous p95 | Shared p95 |
| --- | ---: | ---: | ---: | ---: |
| 64 | 20.79 | 5.96 | 24.63 | 6.38 |
| 256 | 77.54 | 17.42 | 92.13 | 19.17 |
| 512 | 153.29 | 35.17 | 181.08 | 39.88 |

Peak absolute differences against JUCE on the deterministic render were
0.0071 left and 0.0031 right across the three block sizes. Both renders
were finite. Timings measure processor throughput on Accelerate. The IPP
implementation still needs validation on its target platform.

A separate one-way decimation replay checked two kernel sizes, four
factors, seven block sizes up to 1,337 and both wrap modes against ff86e621.
All 112 outputs and delay histories matched exactly on Accelerate.

### Host latency

Cycle's VST3 now registers its waveshaper with PluginProcessor's existing
latency list. Refresh on enable, disable, factor changes and document loads.
The Strata chain check verifies 65 frames for Distortion and transitions
from 54 to 62 to zero for Cycle's AcidStab, Omnius and FilterSquare presets.
Cycle 2 uses the new filter in its signal graph. Its parallel paths do not
automatically compensate for the additional waveshaper delay.

## Chorus listening prototype

Preserve the direct stereo input. Compare a side-only return with a smaller
mid-channel return that also survives mono summing. Cycle's disabled Chorus
uses an integer feedback delay. CycleDelay schedules discrete echoes. Neither
supports a continuously moving fractional tap. Use JUCE Lagrange delay reads
with independent smooth trajectories. Protect attacks
before the delay and high-pass only the wet signal. Allocate in prepare.

Use the shared insert shell, presets, meter and faders. Let the graph show
the same delay trajectories as the processor, with horizontal rate
and vertical drift gestures. Check mono cancellation, stereo motion,
transient suppression, reset and block boundaries, then listen in Strata.
Keep spectral resynthesis out of this prototype. StreamingStft exposes power
for analysis and discards the phase needed for overlap-add synthesis.

### Optional feedback

Keep the first pass and existing presets unchanged at zero feedback.
Give each tap independent history. Mix pairs of delayed voices across
channels with orthogonal transforms, damp the highs on every pass and
limit the return gain to 75%. Inject the dry signal only through the
existing attack protection and low cut. Apply Wet level and Center level
after the loop so neither control changes its decay. Check decay at the
maximum setting, repeatable reset, arbitrary host blocks and the mono
sum. Compare identical inputs and modulation settings in Strata.

At 75% feedback the loop takes about 40 passes to attenuate by 100 dB
at a constant read rate. Allow 1.4 s of host tail for delays up to 31.61 ms.
The impulse check covers 44.1, 48 and 96 kHz. On the 48 kHz Strata
pluck and sustain comparison, the four 0% renders matched their earlier
WAVs byte for byte. Pure Width at maximum feedback folded to within
8 × 10⁻⁹ of the dry input before audition level matching.

### Chorus voice count

Offer 2, 4, 6 or 8 modulated copies per side in the same header selector
as Delay's tempo choices. Keep the dry path outside the count. Each group
of four taps owns its own cross-channel feedback. Preserve the original
motion and gain at two per side. Give every new voice a different centre
delay, phase and speed. Keep histories current, fade group gains on edits
and scale their sum by the inverse square root of the group count.
Plot all selected paths and compare the same input at matched levels.
Verify distinct arrivals, mono summing, preset recall and switching in a
sustained signal. Check both editors after sharing Delay's selector binding.

At two voices per side the Default and Dense Ensemble renders matched the
previous WAVs byte for byte. At eight, Pure Width with maximum feedback
still folded to within 8 × 10⁻⁹ of dry on the same stimulus. A live switch
from two to eight matched a 40 ms crossfade of continuous reference renders.

The original implementation advanced all 16 histories even at the lowest
count. The insert optimization below shares histories at zero feedback. On an M3 Pro
in Release, three runs of ChorusBenchmark at 256 frames and 48 kHz gave
active medians of 23.9–24.3 µs and p95 of 89–91 µs. The earlier four-tap
implementation measured 7.7 µs median. Wall-clock maxima varied widely.

### Width by pitch

Count alone adds voices with similar excursions. Add a detune step in
cents to separate successive pairs. Keep ordinary drift and the stereo
mix independent. Pair opposite delay slopes on each side so the new
motion has no common pitch sweep. Round the reversals and bound the
delay within the existing line. Cycle's UnisonCore controls oscillator
phase directly. An insert has audio history instead, so use the existing
moving taps. Keep a continuous sample clock across callbacks, verify
equivalent output under ragged partitions, and listen at matched levels.

The detune term uses opposing ramps with quadratic reversals. Their slopes
scale by pair number. The step uses the small-shift approximation of
ln(2)/1200 per cent, within 0.3 cent at 32 cents. Faster reversals limit
the outer displacements. The 9.5–24.5 ms centres, ±4 ms drift and at most
3.11 ms additional travel fit the 32 ms line. At every 32nd sample the
processor computes the next lag and interpolates toward it. Both that
countdown and the delay history continue across host calls.

For the 48 kHz five-second listening test, sample the trajectory every
32 frames with Rate 0.19 Hz and Depth 3.8 ms. Convert delay change to
cents using 1200 log₂(1 − Δdelay/Δtime), in matching units. The range
describes individual first-pass voices before the feedback mix.

| Voices per side | Original (ct) | 8 ct step (ct) |
| ---: | ---: | ---: |
| 4 | −12.0 to +10.9 | −28.1 to +26.7 |
| 6 | −12.0 to +12.7 | −35.3 to +35.4 |
| 8 | −12.0 to +12.7 | −43.5 to +43.0 |

The zero-step Strata renders matched the earlier files byte for byte.
At 44.1, 48 and 96 kHz, the processor produced identical samples for
fixed 64-frame blocks and a repeating sequence of 1, 31, 511, 7, 2049,
8192, 17, 32 and 65 frames with maximum modulation and feedback.

### Chorus controls

Reuse Strata's clip gain dial in the shared properties library. Keep its
arc, pointer, reset tick, focus and hover states. Strata provides its own
palette and unity marker. Pilot knobs in Chorus with six controls for
modulation, filtering and feedback. Retain faders for the three blend
controls. Keep the property row's numeric entry, reset and host gestures.
Use 120 px per full vertical turn and 150 px per horizontal slider range
in the effects, with Shift giving 10× finer motion.

## Reverb callback cost

On Afterglow at 44.1 kHz and 128 frames, both standalone reverbs
processed their full tails every fourth callback. The original playback
trace showed mean elapsed costs of 2.95% and 2.29% of one deadline.
Warmth's internal Cycle reverb also processed a full tail in one callback.

Cycle and the insert now share ConvReverb. During each incoming tail
partition, multiply the older spectra in their original order. Only the
newest spectrum depends on the last input sample. At 128 frames the
insert uses a 128-frame head and a 2048-frame tail. A 2.75 s response
has 58 tail partitions. After warm-up each of the 16 input blocks handles
three or four older products per channel. The last block also handles
the current spectrum and transforms. On Apple platforms the products use
vDSP's native split layout. A 2048-bin multiply-add sweep over 121344
bins took 39–48 µs with unit stride and 127 µs with interleaved storage.

Keep the original IR designer, stereo energy normalization and zero added
latency. The impulse worker prepares both channels, publishes the pair
through PreparedSlots and reclaims retired pairs. The callback keeps the
outgoing response during the 50 ms fade. Silent input still advances both
channels until the entire response has played. Reset invalidates the
history ring by clearing its valid count, retaining all prepared kernels.

### Reverb verification

Three alternating Release runs on Apple silicon with active stereo input,
44.1 kHz and 128 frames. Median across runs in µs of thread CPU per call,
after 1024 warm-up and 1024 measured blocks each. One percent is 29 µs.

| Preset | Old mean | New mean | Old P99 | New P99 |
| --- | ---: | ---: | ---: | ---: |
| Concert Hall, 2.75 s | 70.55 | 13.42 | 497.96 | 62.46 |
| Reverse Bloom, 1.8 s | 43.17 | 13.09 | 315.21 | 72.17 |

With identical full-wet input at 64, 128, 256 and 512 frames, including
uneven buffers, silence, restart and reset, the peak absolute difference
from the former JUCE engine was 1.20e-7 or less over 14,749,280 finite
samples. The combined residual was 125.7 dB below the reference. Library
tests check sparse echoes across reset against direct convolution.
ReverbEditorTest replays off-grid impulses separated by a full tail.

## Compact stereo inserts

Implemented. Use the shared Processor, host state, A/B, meter and preset header.
Omit the graph for these direct edits. Gain and Pan return to unity and centre.
Use Strata's stereoGain in lib for both clients, removing the private copy.
Smooth the insert's channel gains independently of track state.

Ring Modulator uses one continuous sine phase for both channels and a skewed
frequency range. Bitcrusher samples both channels on one clock and quantizes
their values independently. Both use a linear wet mix. Carry phase and held
samples across arbitrary host blocks, clear them on reset and allocate only
during preparation. Verify audible endpoints, intermediate mixes, automation,
block boundaries, state recall and editor input in the built targets.

## Unified rotary controls

Use the shared Avenir Next helpers across the nine editors. Demi Bold marks
headings, dial captions, values and selected options. Medium carries controls,
units and scale labels. Regular carries explanatory text. Fall back to JUCE
when a weight is unavailable. Scope the menu, tooltip and selector styling
to the insert editor. Check inline entry, narrow headers, plots and the
impulse dialog at normal and double scale.

Implemented. Share Cycle 2's dial painter and VerticalDialDrag in lib for
Gain, MIDI and the effects. Keep the effects' 120 px throw and 10× Shift
precision, including changes mid-drag. Preserve host gesture boundaries,
double-click reset, arrow steps, Return and inline numeric entry.
Centre the readout inside a 58 px dial using the short pointer from
Cycle 2's audition controls. The number stays draggable. Clicking the
caption opens a wider entry field for precise edits. Keep segmented
choices and direct graph editing. Remove the fader layout, knob opt-in
and per-control span metadata. Retain parameter order in the host while
placing EQ bands in columns and grouping Maximizer by band.
The three graphless inserts use a 388 × 130 window with presets and A/B
in the header and the output meter beside the knobs. The other six keep
the meter in the header and preserve the plots' editing space. Meter
repaints use the bounds of the meter component in either layout.

The shared property row still owns unit placement and editing. Keep the
rotary layout beside the linear one so both use the same value parser,
host gestures and inline editor. The effects editor owns knob placement.
Its visual order is independent of the parameter list. Editor tests cover
all nine effects, range limits, host updates, recall and live Shift changes.

Group Chorus knobs under Motion, Chorus send, Feedback and Mix. Match
the knob arcs to the headings and separate groups with extra space. Keep
the full plot as the only drag target for combined Rate and Depth edits.
The Feedback group labels its first knob Amount. Preserve the Feedback
name in automation lists, parameter IDs, ranges, audio paths and presets.
Explain the feedback filter, note-onset ducking and mono sum on hover.

Share the Chorus headings with Reverb and Distortion. Keep headings
outside the plot hit area and preserve the graph dimensions. Reverb
groups Impulse, Envelope and Output. Align Distortion's Waveshaper
and Impulse controls with their respective plots and put Output on the
right. Shorter captions leave automation names and parameter order intact.

## Reverb time rails and onset

Implemented. Follow the approved 1152 px Reverb mock. Keep the shared preset bar, A/B, dials,
Avenir Next typography and output bars. Replace the slice picker with frequency
rails over time, a vertex inspector and the instantaneous EQ. Pair next moves
adjacent frequencies together. Use ControlBend, its retained subdivision and
ControlCurve grips for time, and Cycle's rasterizer and reshape strategy for EQ.
Keep the EQ map distinct from the actual impulse spectrum. A second tab edits
the gain envelope with pre-delay, attack and a magnified onset.

Build on the existing impulse worker. Evaluate the same rail cross section for
the plot and each 2048-point FFT at a 256-sample hop. Normalize the eight
overlapping squared Hann windows, including both padded edges. Keep playback,
response crossfades and stereo normalization independent of the editor. New
sounds use an undamped source with no implicit ramp. Replace the room and damping
dials with envelope timing and editable EQ. Keep old projects readable.

Start linked. On split, copy the current sound to the other side. Expose separate
envelope automation, share length, variation, low cut and mix, and persist both
meshes, curves and channel linkage. Relinking different sides needs an explicit
source. Scrubbing, pairing and selecting views are editor operations. Capture
undo at gesture boundaries, mutate only affected points during movement and
prepare images outside the audio callback. Verify a fast dip between hops,
stereo isolation, independent time points, paired bends, onset silence, restore,
preset comparison, ping and native snapshots.

Native checks cover the 8 ms dip between the previous hops, wet onsets
at 576 and 1776 samples at 48 kHz, rail subdivision, right-channel automation,
A/B, undo and legacy preset loading. Convert old Room to pre-delay and attack
at a 48 kHz reference and approximate Damping with editable high-band loss.
This changes the sound of older projects and retires the two automation IDs.
Keep the Cycle 1 kernel onset enabled by default. Only this insert opts out.

## Insert processing and edit latency

Compare against a20aa901 in Release on the same machine. Alternate the two
binaries on identical seeded stereo blocks. Check 64, 128, 256 and 512 frames,
silence after tails, control changes, host bypass and variable block sizes.
Keep the sound, latency, parameter IDs, preset format and gain ramps intact.

- Reverb owns the dry noise and filtered impulse on the synthesis worker.
  Envelope edits reuse both. Mesh edits reuse noise and any unaffected side.
  Wake on editor changes, coalesce busy previews and keep all synchronization
  that could block off the audio thread. Check linked and split cold renders
  against repeated edits and time a Body change through preview publication.
- Chorus can share dry histories at zero feedback. Preserve modulation phase,
  voice fades and feedback history across changes. Check a continuous reference
  through automation and time both two and eight voices per side.
- Stop processing flat EQ bands once their previous response settles. Exercise
  the return to zero and reactivation. Use integer latency for the distortion
  dry path and verify both routing orders, dry mixing and host bypass.
- Reuse Delay tap parameters and Maximizer crossover, detector and gain
  coefficients until their inputs change. Preserve sample-rate preparation
  and history. Keep the three compact inserts unchanged.

### Paired measurements

On Apple M3 Pro at 48 kHz stereo, three interleaved Release pairs against
a20aa901 used 1,024 warmups followed by 4,096 timed calls per size. At 128
frames the median fell from 10.92 to 5.50 µs for Pure Width, 4.13 to 1.96 µs
for Remove Mud, 11.13 to 9.25 µs for Tube Preamp and 7.46 to 5.58 µs for
Mix Glue. Reverb playback was similar at 6.50 and 6.46 µs. In ten additional
pairs, Delay and five active EQ bands were effectively unchanged. Chorus
at 75% feedback rose from 10.90 to 11.04 µs. At zero feedback with two
voices per side, only four taps read from the shared stereo history.

For Rising cutoff, the median time from a Body edit to preview publication
fell from 57 to 25 ms at 2.4 seconds and from 81 to 33 ms at six seconds.
The worker renders at most one preview per 50 ms. Editor changes wake the
worker immediately. Host automation outside the message thread uses a
15 ms timed wait to keep JUCE notification locks off the audio thread.

The standard active and quiet stereo captures at 64, 256 and 512 frames
matched byte for byte for five effects. Remove Mud differed by at most
1.29e-6 after correcting host rounding at 0 dB. The flat preset passes the
input exactly. These timings exclude host scheduling and display refresh.
