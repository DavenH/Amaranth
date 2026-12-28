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
