# Amaranth DAW

Use the repository dependency setup and a full JUCE checkout in the parent
of JUCE_MODULES_DIR. Build the host and Cycle separately on macOS.

```sh
cmake --preset standalone-debug -DBUILD_DAW=ON
cmake --build --preset standalone-debug --target AmaranthDaw --parallel 10
cmake --preset plugin-debug
cmake --build --preset plugin-debug --target Cycle --parallel 10
daw="build/standalone-debug/daw/AmaranthDaw_artefacts/Debug/Amaranth DAW.app/Contents/MacOS/Amaranth DAW"
"$daw" --probe "$PWD/build/plugin-debug/cycle/Cycle.vst3"
```

The probe scans one explicit candidate in a child, creates it asynchronously,
round trips its state, plays middle C into memory and opens the editor. A
silent result or scan failure exits nonzero. Run from the repository root so
the development build of Cycle finds its factory content. Scans update
the per-user Amaranth DAW plugin cache. Repeating an explicit scan retries
a failed candidate. Live plugin code runs in the host process.

## Scripted session

Use `python3 scripts/cycle_automation.py repl --product daw` or start the
binary with `--agent-session /absolute/private/session.sock --headless`.
Use a fresh socket in a directory accessible only to your user. Commands can
load native code and write files. Use only trusted plugins and projects.
Send JSON lines with an id and nested command. Read result.data on success.

```json
{"id":1,"command":{"type":"capabilities"}}
{"id":2,"command":{"type":"addTrack","trackId":"bass","name":"Bass"}}
{"id":3,"command":{"type":"createClip","trackId":"bass","clipId":"riff","startBeat":0,"lengthBeats":4,"notes":[{"beat":0,"duration":1,"pitch":48,"velocity":92}]}}
```

Run scanPlugins with an absolute VST3 path or AU identifier. Poll getScanStatus
with the returned jobId, then loadInstrument with trackId and plugin (path or
listPlugins ID). Poll inspectProject until loading is false and check errors.
Use renderAudio with an absolute WAV path and poll getRenderStatus with jobId.
Times use quarter notes. Pan ranges from -1 to 1, gain is dB, parameters are
normalized. For multiple edits send batch with a commands array.

Run `python3 scripts/test_daw_host.py` for a two-instance composition, undo,
project round trip, two render rates and orderly shutdown. Pass additional
instrument paths as positional arguments to run a separate process per case.
Artifacts live under `.context/tmp/daw-tests`.

## Working in the app

Run the binary without arguments for a blank arrangement. Click the project
name for file commands and plugin scans. Drop a VST3 bundle to scan it.
Right-click a track to load an instrument, rename it or change its colour.
Click a populated slot to show its editor. Double-click an empty lane to
create a clip, then drag to move or trim. Hold Option to bypass snapping.
Use Space for transport, L for loop, Command-D to duplicate, Command-E to
split at the playhead, and Escape to return to the docked editor.

### Low Orbit demo on macOS

Build Cycle and the host first. From the repository root, launch a visible
session and populate its empty arrangement once the window opens.

```sh
work=$(mktemp -d /tmp/daw.XXXXXX)
"$daw" --agent-session "$work/session" &
python3 scripts/daw_low_orbit.py "$work/session"
```

This uses two Cycle VST3 instances, three Apple DLS instruments and Apple
effects. The loop covers bars 9 through 12. Click Render and choose Loop
with a one-second tail for a nine-second example.

Use `listPrograms` with a trackId or slotId to obtain the names in program
index order. Pass a zero-based index to `selectProgram`. Use `editNotes` or
`editCCPoints` to update individual events in the order returned by
`inspectClip`. Each patch includes its index and only the fields to change.

```json
{"id":4,"command":{"type":"editNotes","clipId":"riff","edits":[{"index":0,"velocity":110}]}}
```

The test runner uses a temporary plugin catalog. Each fixture checks that
unavailable plugins preserve their original binary state on resave.
Interactive new, open and quit actions prompt before discarding edits.
Automation commands perform these operations directly.

Run deterministic graph and editing checks without third-party plugins.

```sh
cmake --preset tests
cmake --build --preset tests --parallel 10 --target AmaranthDaw_tests
ctest --preset tests -R '^AmaranthDaw_playback$' --output-on-failure
```
