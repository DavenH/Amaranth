# Cycle v1 native workspace shortcuts

Status: H/slash, platform Command+F/R and Additive/Filter commands verified.
The original four-state tool cycle is verified with the real Axe toolbar/preview;
Nudge remains an inherited inactive cycle state without a native button.

The authoritative command registration and dispatch are in
`KeyboardInputHandler`. Extract the three existing registration rows into
`WorkspaceShortcutPresentation`, deleting their original literal metadata. Both
frontends use the same JUCE KeyPress equality, labels and modifier facts. C1's
command bodies and command list remain unchanged.

Qt's stateless WorkspaceShortcutInput translates keys through QtInputModifiers
and emits one matched intent. It owns no document, history, selected source,
preparation or command registry. Main delegates H/slash to SpectrumDomainModel
and Command+F/R to CycleLayoutItem's bottom Effects/Waveform tabs. Their existing
owners retain input retirement, source publication, splitter lifecycle and quiet
repeat behavior. Dispatch is O(1) over three fixed commands; callbacks may destroy
the adapter, so the matched result must not read it afterward.

Route after local item handling, preserving Main's TextInput/TextEdit exclusion.
Exact modifiers matter: do not accept Shift+H or silently discard unknown flags.
No WindowShortcut route may bypass local typing or dialogs.

Acceptance extends the existing original registration case, adds one focused
native routing sequence and one named compact Main keyboard/local-typing case.
Use a hidden display; no broad suite, preset/profile/display-scale matrix or
physical desktop automation is required by this slice.

The original registration case passes 184 assertions and native routing passes
56, with no diagnostics. The one Main function passes on hidden X11 at 1000×700,
including actual bottom tabs, quiet repeat, exact modifiers, the readonly Unison
TextInput and the real Save As filename. Its setup/cleanup yield three reported
QtTest passes, not three Main sessions. Both host windows stay unmapped on the
desktop; software GL proves routing/scene delivery, not hardware latency or pixel
parity. Debug CycleQt and the three needed test hosts build with stable inputs;
Release and established rendering proofs were not rerun. LLVM18 reports no
warnings in the two new units. Evidence is
`build/workspace-shortcuts-verification.json`.

Responsibility review: the shared recipe is 33 cpp/25 header lines, the Qt
translator 40/21, KeyboardInputHandler 550, and the app entrypoint 541.
Main grows from 813 to 825 lines with composition of one input object and existing
source/layout owners; it acquires no domain algorithm, history or lifecycle
policy. Its existing TextInput guard and routing priority stay authoritative.
The production diff has 164 additions/16 deletions across ten files. New loops
only search the fixed metadata table; no scalar sample/bin/pixel math is added.

Additive/Filter needs a shared shortcut-specific layer operation: the original
keyboard admits Phase where its visible buttons are disabled, and repeated Filter
publishes where repeated Additive is quiet. Do not weaken native button admission
or copy that policy into Qt. L must retain C1's actual four-state Selector/Pencil/Nudge/Axe cycle and waits
for the actual native Axe implementation. Nudge has no working movement dispatch;
it remains absent from the native toolbar. Sample overlay shortcuts remain outside
the supported synth-only migration scope.

The accepted next slice uses OscillatorLayerState::commandMode's owning
`accepted/changed/publish` outcome under its existing audio/model gates. Both
frontends consume it; the magnitude-only native button API stays unchanged.
Repeated Additive is quiet, repeated Filter publishes, Phase keyboard commands
remain admitted and Phase buttons remain disabled. Session alone owns native
dirty/enablement/graphics publication and marks dirty only for changed content.
The original C1 spectral dirty omission remains explicitly qualified.

The shared key recipe gains the original +/- entries. Installed JUCE8.0.4's X11
and KeyPress sources preserve Shift, map keypad Add to ASCII+ and keypad Subtract
to soft hyphen. The Linux boundary only translates that keypad-Add location fact;
it never normalizes Shift+plus or changes general modifier mapping. Delivered-event
checks do not certify a physical keyboard/layout. Source review is in
`build/qt-workspace-mode-shortcuts-candidate/qt-boundary-review.md`.
Extend the same selected model cases and Main function for visible mode changes,
Phase button admission and local text ownership; no new fixture or matrix.

The selected native mode/routing cases passed in the five-case successful subset
of build/axe-focused-native/receipt.json. The same Main shortcut function extended
for actual Magnitude/Phase +/- changes, quiet Additive/repeated Filter policy,
disabled Phase buttons, exact modifiers and local readonly/SaveAs text ownership
passes without warnings on the hidden display. Receipt:
build/axe-mode-main-first/receipt.json. Root's first Axe Main check exposed that
toolbar position 2 is tool ID 3; the toolbar now translates through the shared
command facts. The tool test preserves the actual C1 L cycle 0/1/2/3/0, and that
separate one named Main workflow passes. New tool/keyboard state changes prepare
no numeric data during idle source use. No physical keyboard portability or
hardware latency claim follows from delivered-event tests.
