# Strata hosted editors

Session keeps one window per slot and destroys it before releasing the engine.
Replace the constructor-only editor fallback in Catalog with a window that
owns exactly one view, notifying JUCE before deleting an active native editor.
Switching never reloads a processor, replays state or edits the graph. Store
explicit mode choices by JUCE plugin identity beside the local audio settings.

Use a narrow selector above the content, one centred row for small effects
and wrapped, scrollable parameter groups for larger ones. Use the clip gain
rotary interaction (300 points full scale, Shift for 10× precision), reset,
keyboard steps and editable values. Keep the active Fold or Mesa palette.
Read visible controls on the message thread and write normalized changes
with one gesture per edit. No editor callbacks on the render thread.
Check AU unit conversion, bounds, missing metadata, external changes, gesture
balance, editor replacement, preferences and both themes. Exercise the seven
Apple inserts, third-party and high-count plugins. Leave specialized views,
metering, DSP and project serialization outside this change.

## Verification

All seven Apple stereo inserts and AUNBandEQ passed the effect probe.
AUPeakLimiter accepted seconds and dB edits, picked up an external gain
change and retained it through all three views while processing stereo
blocks. Checked both themes, grouped rows in AUNBandEQ and the last row
of a 200-parameter editor. Cells are created on first exposure and
only visible cells refresh. Image-Line FL Studio AU returned zero parameters
and opened Native by default. See ui-bugs.md for the stress-test limitation.

Strata omits JUCE's complete trailing VST3 MIDI mapping bank from the grid.
Keep partial matches and ordinary controls visible. Cycle VST3 reports
2,082 parameters to the host and shows Bypass and Program in Strata.
Host indices, MIDI handling, Native and Generic remain unchanged.
