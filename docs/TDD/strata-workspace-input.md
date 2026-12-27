# Strata menus, keys and shortcuts

Workspace owns Fold and Mesa colours. Apply them on each theme change and
pass the workspace look and feel to detached JUCE menus. Combo boxes inherit
the same style. Keep native menus under macOS control.

The shared MIDI editor draws seven equal white keys per octave. Keep black
keys and note events on the chromatic grid. Remove the neighbour-dependent
white key extensions. Check rendered seams at fractional row heights.

Workspace owns project transport regardless of roll focus. Forward note-only
shortcuts to the visible MIDI clip through the existing editor handler. Keep
shared editing operations scoped to their target and let text fields and
modal controls handle input first. Remove the focus guard that loses Return.
Check selection, transpose, empty selections and seek during playback.
