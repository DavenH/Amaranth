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

## Hosted automation

The track menu and editor toolbar share one parameter picker. Use JUCE's
automatable flag and hosted ID, grouped by plugin and parameter group.
Bind clips by slot and hosted ID so reordering inserts preserves the target.
Use track-local lanes above pan for the existing curve editor, recording,
undo and archives. Never send these lanes as MIDI. Retain disconnected
curves when a plugin is removed and skip missing targets.

Resolve parameters and prepare AutomationLane curves on the message thread.
Apply normalized values before each live or offline graph block, with touch
overrides and no writes from empty curves. Verify instrument and insert
selection, independent instances, undo, persistence, seeking and output.

Verified the track and wrapper menus with grouped probe parameters, including
two identical inserts, a master insert and a non-automatable meter. Checked
touch monitoring, audio-track routing, undo, removal, reordered slots and
offline playback after archive reload. The standalone smoke test found 32
automatable Cycle VST3 parameters and two on Apple AUPeakLimiter. A render
with both curves produced finite audio. See ui-bugs.md for the existing Cycle
spectrogram assertion.
