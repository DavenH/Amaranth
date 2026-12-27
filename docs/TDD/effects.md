# Dedicated VST3 effects

Implemented. Build four independent stereo inserts with JUCE's VST3 client.
Keep CycleDelay's additive repeats and spin, EqualizerCore's five Butterworth
bands, ReverbKernel's stereo noise and the Cycle 2 linked peak detector.
Share the detector in lib and remove the graph-local implementation. Reserve
delay history and EQ stages before playback. Build new IRs on a worker, hand
them to JUCE convolution, and preserve the old response during replacement.
Use three phase-compensated Linkwitz-Riley bands followed by linked sample
peak limiting. Keep product parameters and plots outside graph and host code.

Use Fold's dark slate surface and compact horizontal tracks with ivory reading
marks. Sample Burnt Alum for response data. At 680 px width use 20 px margins,
a dominant response view, aligned columns of 52 px rows and editable values.
Use a 300 px relative drag, Shift for fine movement, arrows and numeric entry
for values finer than one pixel. Restore state through host parameters.

Verify the actual bundles in Strata with stereo stimulus, editor creation,
state recall, characteristic response and tail checks. No duplicate graph
implementations or installed global bundles are required.

## Verification

The Strata probe checks quarter-second repeats, centred bell gain, repeatable
noise edits, late energy, linked stereo gain and the driven ceiling. The chain
test reloads the project and renders a single Cycle note at 44.1 and 48 kHz.
EffectEditorTest delivers JUCE mouse events to the component at the fader
coordinates and checks host parameter movement, endpoints and keyboard steps.
See effects/README.md for the build and usage. Cycle retains first-order
shelves and its original band mapping. The insert opts into second-order
shelves and centred Q. The delay uses milliseconds and four spin positions.
