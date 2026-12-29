# Strata plug-in isolation and local settings

Proposed. Keep plug-in compatibility choices in a user-editable file beside
Strata's audio and editor preferences. On macOS the proposed location is
`~/Library/Application Support/Strata/plugin-hosting.yaml`. Keep it separate from the
scan cache so a rescan cannot erase edits. Example for the installed FL AU:

```yaml
version: 1
plugins:
  "AudioUnit:Synths/aumu,BNDL,FLAU":
    hosting: isolated
    workingDirectoryProfile: fl-studio-macos
    application: "/Applications/FL Studio 2026.app"
```

Match the format and stable plug-in identifier. Leave unlisted plug-ins
on the existing hosting path. Validate settings off the audio thread and
apply changes on next instantiation. Report malformed rules and missing
resources without silently loading an isolated plug-in into Strata. Keep
helper executables and profile implementations under Strata's control.
Projects retain plug-in state and routing, with no machine paths or commands.

Give each isolated instrument its own helper process. All MIDI tracks
sharing that instrument use the same helper and receive their assigned
stereo returns. Coordinate ownership with `strata-instruments.md`. Reuse
the same settings for offline export in a fresh process. Confirm readiness
before frame zero. See `audio-bugs.md` for the FL Studio reproduction.

For FL Studio, first test the vendor's engine path setting. If needed,
prepare private links to the installed engine and resources for both
relative lookups, including the directory change when opening Sytrus.
Set the helper's initial working directory at launch. Never change Strata's
working directory. Clean up private links when the helper exits.

## Acceptance checks

- Open FL Studio, add Sytrus, save, reopen and render from an ordinary
  Strata launch. Check the opening notes and every routed return.
- Kill or stall the helper during playback with the editor open. Strata
  and unrelated tracks must continue. Bound audio callback work, silence
  failed returns, clear stale audio and offer restart from the last captured
  state. Fail an interrupted export explicitly.
- Measure added latency and underruns at small block sizes. Verify that
  rescanning preserves settings and a bad rule leaves other plug-ins usable.
