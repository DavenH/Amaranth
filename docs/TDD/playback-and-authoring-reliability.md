# Playback and authoring reliability

In progress. Keep unresolved observations in the [audio](audio-bugs.md) and
[UI](ui-bugs.md) logs. Git history retains completed investigations.

1. Exercise incremental insert creation, save, reload and wet/bypassed PCM
   in isolated Strata hosts. Check Organ4 and Cello through normal document
   loading. Compare Acoustic2 with authored effects against dry hard resets.
   Require finite, audible output and isolate any instability before changing
   processor lifetime or shared filters.
2. Replay identical gain events across block partitions and compare the next
   block. Remove dependence on callback-sized linear interpolation in Cycle 2.
   Keep realtime work allocation-free and vectorized. Check the shared release
   contract against [M08](cycle-v2-preset-modelling-feature-queue.md#m08--gain-factoring-changes-release-shape-below-the-sustain-floor)
   and preserve compatibility with authored presets.
3. Verify first insertion at different phases on a new Trimesh through the
   hosted interactor. Leave gesture movement and publication costs unchanged.
   Remove partial mutations on rejected Guide commands and conditional cable
   suppression when the canvas cannot draw a merged route.
4. Replace empty test inputs where the assertion requires authored audio or
   vertices. Preserve empty defaults and existing signal assertions. Run the
   focused regressions and record any outstanding broad-suite failures.

## Cycle 1 file replacement

Two clean runs crashed on Organ4 in the deferred Unison phase rendering
pass when the pitch rasterizer read a freed mesh. The automation command
called Document directly. FileManager already suspends audio, rebinds
rasterizers and completes the post-load update. Route the existing command
through that owner and propagate its result. CycleAutomation remains the
command adapter with no added lifecycle policy or growth. Relative fixture
paths use the Cycle source root. Absolute paths still work.

After rebuilding, isolated Organ4 and Cello, nine successive loads including
BaroqueFlute and the committed Organ4 → Cello → Organ4 fixture completed
without crashes or logged assertions. Cello's older assertion did not
reproduce in isolation before the fix.

## Hosted playback and analysis

OohAah dropped to a peak of 3.05e-18 on two of three fresh five-insert
reloads. Both note-ons reached the voices, which produced zeros before
the volume envelope or effects. Tracing a failing render showed a blue
morph coordinate of 90.6648 on both spectral layers. FileManager retriggers
CC1 at load even before any controller message. PendingActionValue held an
uninitialized float. Its unused sibling lastBlueLevel was initialized to
zero. Remove the sibling and value-initialize the action, retaining the last
received value when retriggered. No host lifetime changes are required.

With nonzero backing storage the first triggered value now reads zero and a
later retrigger preserves 0.75. Three SimpleBass and three OohAah incremental
reloads produced audible wet and bypassed PCM. Run
`python3 scripts/check_effects.py --chain --incremental` for the batched
six-insert SimpleBass and original five-insert OohAah paths. Both passed
at 44.1 and 48 kHz with no clipping, nonfinite samples or assertions.

The separate postEnvCols assertion occurred on all six initial incremental
six-insert reloads even with valid PCM. VisualDsp skipped destination columns
when increasing detail. Its copy helper now fills every column and clears
unused rows. The NaN-filled buffer test and six fresh reloads passed. The
Linux startup report still needs platform verification.

The [Acoustic2 replay](cycle-1-dsp-replay.md#preset-mix-replay) isolates
two reverb defects. Keep the remaining headroom observation open.
