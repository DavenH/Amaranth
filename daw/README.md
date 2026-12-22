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
