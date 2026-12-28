# JUCE8.0.4 shared-core extractions

Both explicit entry points use `scripts/juce_sdk_patch.py` for the same pinned
hash/apply/revert checks. Refactoring the existing Audio entry point retains its
complete read-only result, including unrelated SDK fingerprints.
Patch artifacts retain literal upstream whitespace and CRLF bodies through
`.gitattributes`; their manifests validate the exact bytes before use.

## Audio device channel selection

Repository-held extraction for the native Audio settings profile. Upstream SDK51d11a2be6d5c97ccf12b4e5e827006e19f0555a (tag8.0.4). The JSON manifest pins every touched pre/postimage and new-file absence, patch hash, CRLF form and API version1. Its frozen candidate status records the package's state when authored; current application, build and runtime evidence belongs in [the Settings TDD](../../../docs/TDD/cycle-v1-native-settings.md). No generated `JuceLibraryCode` file changes.

The patch moves the original selector's private pair-name, checked-bit and min/max mask computations to a stateless public `juce_audio_devices` core. The original SDK selector UI uses that core; Qt can call the same exported API later. The core accepts names/mask/row/min/max/stereo facts only. It owns no Component, manager, hardware, source, settings or callback lifecycle. Existing widget layout, row input, device API calls and audio callbacks are unchanged. This is needed because actual original Cycle Audio settings displays multichannel output pairs.

`getDisplayNames` consumes a StringArray by value; the existing selector passes std::move(items), so extraction adds no input-array copy. It preserves the exact existing pairing loop/prefix algorithm, then returns the owning result. Masks mutate in place using the literal original flipBit and fixed128 fold/256 expand operations. Do not normalize masks on refresh, replace the policy with clear-all/set-pair or change limits/odd/high-bit behavior.

Use the repo apply/revert script only after root's old-SDK Audio capture and when compile/runtime leases are free. It verifies the exact supported SDK HEAD and all touched bytes before ordinary git apply; it is idempotent only at complete known pre/postimages. It must preserve all unrelated SDK edits. Existing SDK MidiKeyboardComponent private→protected and Component.setBounds virtual edits are separate pre-existing state, deliberately outside this patch. No reset, clean, checkout, network, fuzzy application or three-way merge is allowed. A partial state fails for inspection.

For a supported SDK checkout, apply the profile before configuring with
`AMARANTH_BUILD_CYCLE_QT=ON`:

```sh
python3 scripts/apply_juce_audio_channel_core.py --sdk-root /path/to/JUCE --check
python3 scripts/apply_juce_audio_channel_core.py --sdk-root /path/to/JUCE --apply
```

`--check` reports either complete known state. `--revert` restores the exact
preimages when no compiled native caller is using the profile. Configuration
validates the profile and never changes the SDK itself.

Source body-equivalence and semantic review vectors are in the companion evidence package. Root must perform actual apply/revert checks, SDK/C1/Qt compilation and focused real original channel interactions before accepting runtime parity. The new native page must call this API directly rather than instantiate an invisible selector or retain a project copy. Reversing the SDK export while a project caller still needs it must fail the explicit feature guard; it must never select an approximation. A later upstream replacement removes this patch/guard rather than adding version branches.

## Control dragging — integration in progress

`control-drag-core.json` and its patch share Slider's original nonpolar drag
state, mode/value calculations, linear value-to-pixel position and constrained
rotary restoration. The original Pimpl delegates and retains snapping, value
notifications, thumb/IncDec/polar behavior and platform cursor operations.
MouseInputSource also delegates its original edge/offset decision and ordered
pointer effects; centre geometry remains lazy. Neither shared core contains Qt,
Cycle model state, undo, capture ownership or a preparation scheduler.

```sh
python3 scripts/apply_juce_control_drag_core.py --sdk-root /path/to/JUCE --check
python3 scripts/apply_juce_control_drag_core.py --sdk-root /path/to/JUCE --apply
```

Capture the bounded original reference before applying, with no build/runtime
lease active. The eight-file profile preserves unrelated SDK changes, including
the Audio extraction above. No generated repository amalgamation changes or
implicit SDK mutation are permitted. The installed extraction preserves the
bounded original peerless numerical/listener record exactly; it does not prove
physical pointer behavior. Native configuration checks both reviewed profiles;
the bounded native knob path passes one isolated X11 workload. Linear controls
and complete physical parity remain in progress. See the active
[control-drag design](../../../docs/TDD/cycle-v1-native-control-drag.md).
