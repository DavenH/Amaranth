# Deterministic Guide-curve Seed Ownership

## Status

Implemented, including the Cycle v2 audio lifecycle boundary.

## Problem

Rasterizers create guide-curve offsets from wall-clock milliseconds. Identical
documents therefore render different visualization geometry depending on call
timing. Consecutive bongo panel captures differ materially in waveform and
spectrum panels, making the documented PSNR regression gate ineffective.

## Goals

- Give every seed an explicit semantic owner.
- Make document and panel visualization reproducible.
- Preserve intentional per-voice variation where required.
- Remove wall-clock reads from rasterizer domain code.

## Seed Policy

- Visualization seeds derive from stable document/layer/guide identity or
  persisted state.
- Voice seeds are supplied by the voice engine and scoped to the intended note
  or voice lifecycle.
- Cycle v2 note events mix their producer-captured clock timestamp with the
  queue sequence. The allocated voice carries that seed into Trimesh blockwise
  and gridwise rasterization; the audio thread does not read the wall clock.
- Tests supply ordinary production seed inputs; no test-only randomness branch
  is permitted.

## Semantic Tests

- Repeated rendering of one document produces identical results and OS panel
  captures.
- Save/reload preserves visualization output.
- Reordering unrelated renders does not change a layer's visualization.
- Two intentionally distinct voices receive the specified distinct seeds.
- No rasterizer source references wall-clock time.

## Completion Criteria

- Dynamic rasterizer panel baselines satisfy the established PSNR threshold
  across consecutive runs.
- Seed derivation and lifecycle are documented at every call site.

## Implementation Notes

- `GuideCurveSeed` distinguishes stable visualization identity from explicit
  voice-lifecycle entropy. Rasterizers derive offsets from that value with a
  deterministic integer mixer and never read wall-clock time.
- Cycle v1 visualization call sites use stable purpose/layer identities.
  Audio voices supply their own lifecycle seeds when notes and voice caches are
  initialized, preserving intentional variation without hiding ownership in a
  rasterizer.
- Cycle v2 preview call sites retain stable domain identities, while every
  allocated note voice receives event-time lifecycle entropy. Repeated renders
  within one voice are stable, and note retriggers receive distinct offsets.
- Envelope one-sample-per-cycle playback derives per-voice offsets from the
  same explicit lifecycle seed contract.
- Guide-curve noise storage and missing/persisted-seed fallbacks are stable by
  guide index. New documents therefore remain reproducible, and saved guide
  seeds retain their existing authority.
- Repeated bongo preset loads were captured through the macOS OS-capture panel
  workflow. All eight waveform, spectrum, guide, and waveshaper crops were
  pixel-identical (`inf` PSNR), exceeding the 48 dB gate. Artifacts were
  written to `/tmp/cycle-panel-seed-a` and `/tmp/cycle-panel-seed-b`.
- CMake source discovery now uses `CONFIGURE_DEPENDS`, preventing newly added
  rasterizer implementation files from silently appearing only in a freshly
  configured test build while remaining absent from an older standalone
  build tree.

## Guide slots and bake inputs

Cycle 1 audio used layer counts or one slot and Cycle 2 overrode the count
with assignments or one slot. Both consumers index offsets by provider slot.
Five bake paths populated the same policy independently. The chained path dropped
offsets between geometry and component baking.

The shared rasterizers ask each provider for its guide slot count. A lane
uses a disjoint range of the same deterministic sequence, with two draws per
slot. Lane zero preserves the single-voice mesh offsets. Decoupled envelope
playback keeps phase, vertical and noise offsets per voice, including the
first audio voice. The bank no longer allocates its own noise array. Ordinary
prebaked envelopes keep their existing materialization lifecycle.

The bake policy now requires the request and offset table by reference.
`CurveWaveformBuilder` handles the common resolution, storage and bake for
meshes, point lists and envelopes. The chained rasterizer retains voice
resolution and bounded storage and supplies the same offsets to slicing and
baking. The advancing source noise and scratch-based FFT sharing rules stay
unchanged. Offset preparation is bounded by 128 slots per prepared lane.
No additional sample-loop draws or audio-thread allocations are needed.

`TrimeshVoiceRasterizer` replaces two preparation sites in 46 lines.
The chained source shrank from 123 to 93 lines and the spectral source from
511 to 490. The curve builder went from 188 to 132, envelope materialization
from 432 to 389 and EnvRasterizer from 528 to 493. Cycle 1 VisualDsp
(1,706 to 1,694) and CycleBasedVoice (1,040 to 1,037) keep their existing
visualization and note orchestration and shed the slot-count decision.

Only Guide 4 is assigned in the sparse fixture. Component and amplitude
guides change across notes and distinct chained lanes, repeat under the same
seed and remain stable across source noise draws in time, magnitude and phase
frames. The scratch test exercises noise-only replay and retrigger on lane
zero. The prepared voice allocation test with three hidden dimensions
measured two allocations before the depth guard and zero after it.

## Cycle 2 note initialization

The two oscillator renderers independently selected replay, live and preview
seeds, cached note identity and advanced the source noise stream. Move these
decisions into one runtime owner. Leave the renderer responsible for routing
the resulting offsets to its prepared sources. Replay must preserve Cycle 1's
filter and chained stream offsets. Check the first two oscillator noise draws
and retrigger behavior in both strategies, including an intervening call to
prepare within the same note.

`OscillatorGuideRandom` now owns that lifecycle in 79 lines. Chained recipe
rendering shrank from 351 to 332 lines and spectral frame rendering from
635 to 603. The live and deterministic stream tests pass on both strategies,
including same-seed retriggers. Source noise still advances independently of
the offset translation. Both renderers pass the same bank used for playback.
