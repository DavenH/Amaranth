# Cycle V2 Global Compressor

Status: Implemented

## Contract and ownership

Add a global-only, linked-stereo compressor node that can be placed between the
last global effect and Global Out. Existing presets retain their routing. No
Cycle 1 compressor exists; reuse JUCE's dsp::Compressor peak envelope, attack,
release and hard-knee gain law. A mono maximum-channel detector applies one gain
to both channels. No lookahead, allocation, or latency is introduced in processing.
Configuration publication owns parameter translation; the processor owns envelope
history. The global audio stream is authoritative, not a cyclic traversal grid.

## Presentation and interaction

Use existing expanded chrome, semantic property bindings, precise sliders, editable
readouts, fine adjustment and undo. A 520 x 600 editor gives the transfer plot
202 px height, 18 px opposing outer insets, and compact aligned property rows.
Threshold/ratio precede attack/release/makeup. The same curve serves the canvas
preview; grid and unity reference are subdued, the transfer curve teal. The plot
is a static response, not a live level meter. Ordinary threshold steps are 0.1 dB,
fine steps 0.01 dB; numeric entry supplies exact values beyond pointer precision.

## Completion

- Register palette, persistence, global runtime, expanded editor and canvas preview.
- Verify compression, bypass, unity ratio, makeup, stereo linking, sample rates,
  streaming block continuity and parameter gesture undo through existing owners.
- Build exact app, inspect production-size screenshot and run architecture audit.
- No replacement path or temporary implementation remains to delete.

## Responsibility review

New DSP, preview and editor live together under Nodes/Compressor; existing large
catalogue, preview and factory files gain only registrations or delegation.
NodeGraph retains model ownership and adds only an appended enum value. No new
mutation or publication owner is introduced. Preview response is a dB piecewise
line, not a second envelope/DSP implementation. Existing presets are deliberately
not rewritten; users wire the new node before Global Out.

## Verification

- Exact CycleV2 and CycleV2_tests standalone-debug targets build successfully.
- Compressor and definition tests pass: 14 cases, 18,578 assertions, including
  persistence, stereo law at 44.1/48/96 kHz, partition continuity and UI geometry.
- Native compressor fixture passes all 25 commands: connected global routing,
  two live threshold updates, commit, undo, bypass click and undo.
- Acid Stab native render at 48 kHz: RMS 0.39197 bypassed versus 0.03321 at
  threshold -36 dB. The same linked stereo node runs before Global Out.
- Production-size screenshot: `.context/compressor.png`; build, test and native
  automation reports use `.context/compressor-*` and the coordinator run folders.
- Architecture audit, code-map check and diff whitespace check pass. New source
  owners remain below 200 lines; large existing files gain registrations only.

An initial edit during compilation left mixed enum-dependent objects. Rebuilding
all affected objects resolved the apparent startup/preset validation failures;
these were build artifacts, not a separate graph bug.
