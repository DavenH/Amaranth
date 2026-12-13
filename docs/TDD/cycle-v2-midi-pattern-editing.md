# MIDI pattern editing lifecycle

PatternBrowser owns assignment and explicit editor opening; row deletion reuses
preset trash rendering and the existing user-pattern deletion confirmation.
Edits belong to the preset until its normal save/discard boundary. Library
originals remain unchanged; explicit Save copy remains available. Remove row
click-to-edit and close-to-save prompting, and immediate library writes per edit.

PresetMidiEditor owns local gestures. A right-edge drag adjusts every selected
note by the same duration delta, clamping each note independently to its minimum
and the sequence cap. Movement visits selected notes only. Undo uses JUCE's
UndoManager with MIDI event deltas captured at publication, never on movement;
one completed gesture is one transaction. Graph publication stays behind the
existing setPresetSequence command. Preserve CC, velocity, tempo, clear, delete,
and creation edits in history; shortcuts are Cmd/Ctrl Z and Shift Z (also Ctrl Y).

Verify routed row assignment, user-only trash, multi-note grow/shrink and minimum
lengths, gesture undo/redo, branching, CC and tempo restoration, close without
save prompt, and preset save/reload. Build exact app and focused tests; run the
architecture audit, code-map validation and diff checks.

Implementation review: library edits become embedded preset sequences through
GraphCommandDispatcher (the existing command clears the library reference).
This uses the existing preset dirty/save/replacement prompt rather than adding
another deferred persistence state machine. Explicit Save copy still creates a
reusable library entry. Closing and reopening the keyboard editor retains the
embedded draft; local edit history lasts for the editor session.

MidiEditHistory owns JUCE transactions and stores changed event ranges plus
scalar metadata. A committed local phrase is retained for diffing; capture is
O(phrase events) at publication only. Drag movement remains O(selected notes),
with no graph snapshots or history allocations. Note/control insertion, deletion,
clear, velocity, tempo and duration pass through the same publication boundary.

Size review: PresetMidiEditor.cpp remains below 700 lines; PatternBrowser below
450; history service is 131 lines across its header/implementation. NodeWorkspace.cpp remains 955 lines and its
only change routes the existing sequence callback to the preset draft owner;
pattern/library policy remains in NodeWorkspacePatterns, history in the domain
service, and persistence/replacement in existing graph authoring services.

Verification completed:
- CycleV2 standalone-debug and CycleV2_tests build with --parallel 10.
- 873 assertions / 36 focused MIDI editor, history and browser cases pass.
- Actual app fixtures verify assignment without opening, MIDI undo/redo,
  closing without prompting, preset dirty state, saved embedded MIDI reload,
  original library preservation, and explicit Save copy.
- User-pattern trash icon reviewed at production size in
  `.context/midi-pattern-trash.png`; row click/confirmation routing is covered
  by the browser test. The icon uses the preset trash glyph and 22 px target.
- Code-map, architecture audit and diff checks pass. Existing size warnings
  remain; no new file reaches a review threshold. Factory-reference test and
  obsolete sidebar Guide/visibility assumptions are recorded in ui-bugs.md.
