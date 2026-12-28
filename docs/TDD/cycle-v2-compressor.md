# Cycle V2 Global Compressor

Status: Implemented

## Contract and ownership

Add a global-only, linked-stereo compressor node that can be placed between the
last global effect and Global Out. Existing presets retain their routing. No
Cycle 1 compressor exists. Reuse the JUCE BallisticsFilter peak envelope
and the shared CompressorCurve with zero knee width and a straight bend.
A mono maximum-channel detector applies one gain to both channels. No lookahead, allocation, or latency is introduced in processing.
Configuration publication owns parameter translation; the processor owns envelope
history. The global audio stream is authoritative, not a cyclic traversal grid.

## Presentation and interaction

Use existing expanded chrome, semantic property bindings, precise sliders, editable
readouts, fine adjustment and undo. A 520 x 600 editor gives the transfer plot
202 px height, 18 px opposing outer insets, and compact aligned property rows.
Threshold/ratio precede attack/release/makeup. The same curve serves the canvas
preview; grid and uncompressed reference are subdued, the transfer curve warm amber.
A subtle response fill and copper attenuation wedge show the transfer shape and
gain reduction. Compact and expanded plots share the same palette; no cyan. The plot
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

## Visual refinement

Use a warm ivory/amber response and icon with a soft vertical response fill.
The copper wedge between the makeup-adjusted uncompressed line and the compressed
response represents gain reduction; fine vertical rules expose its changing span.
A dashed uncompressed reference, quieter grid and outlined threshold marker keep
hierarchy consistent with the other FX. Bypass desaturates the complete plot.
The editor and canvas retain their existing geometry and interaction bindings.

Refinement verification: exact app build, the existing 25-command interaction
fixture, and native strong-compression/makeup and bypass captures pass. Screenshots
are `.context/compressor-polished.png`, `.context/compressor-strong.png`, and
`.context/compressor-bypass.png`. Architecture and whitespace checks pass.

## DSP performance review

At `193193c0`, the processor asks JUCE to compress a peak and divides the
result by that peak to recover gain. An experimental version kept JUCE's
`BallisticsFilter` in sample order and applied the hard-knee gain curve to
the envelope with `Buffer::mul`, `threshLT` and `pow`. It also skipped the curve
for unity ratio and blocks whose envelope stayed below threshold.

Two Release runs on an Apple M3 Pro replayed a 48 kHz stereo Acid Stab render
through the prepared node at −36 dB threshold and 4:1 ratio. Each result is
the median time per 512-frame block across 51 warmed batches, with variant
order shuffled each round.

| Variant | Run 1 | Run 2 |
| --- | ---: | ---: |
| Current processor at the reviewed commit | 3.80 µs | 3.84 µs |
| Write absolute values directly to scratch | 3.75 µs | 3.80 µs |
| Direct scratch writes plus vectorized gain and curve skips | 2.81 µs | 2.81 µs |

The combined prototype saved about 1 µs per active 512-frame block. At 64
frames it was slower on quiet input in one run and faster in the other.
Peak absolute sample error was at most `1.19e-7` across the tested
active, quiet, unity and alternating stereo inputs. These measurements cover
the isolated prototype on macOS.

The shared maximizer work subsequently moved the linked detector to
BallisticsFilter and blockwise dB conversion. Its bend lookup and quadratic
knee are optional. Cycle 2 retains the hard-knee law. The prototype timings
above do not measure this implementation.
