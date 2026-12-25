# Strata editing performance

Keep the existing project format, immutable published event arrays, linked patterns and sample-accurate
playback. No validation, fitting, drawing or schedule preparation belongs on the audio callback.

- Simplify retains the shortest path between mandatory anchors and minimises worst continuous error
  as a tie-break. Turns split the input into monotone runs. Only changing intervals and their ends
  can be extremal. A run crosses at most 127 MIDI levels. Keep every knot as a candidate, including
  knots inside short holds. Compare with the original fitter and exercise curved sources and cancellation.
- Repaint moving cursors and changed meter values. A stationary cursor stays visible. A box selection
  overlays cached automation without invalidating the grid or curve. Preserve precise hit testing.
- Local edits and history should carry the affected scope through validation and schedule preparation.
  Keep full validation at load and across structural changes. Preserve atomic batch rollback, linked
  updates, stable simultaneous events, tempo changes and note continuity on controller edits.
- Use existing vector operations for dense audio reductions. Keep control decisions and continuous
  extremum checks in double precision. Compare export reports and audio semantics.

Check Release CPU time on a warm 1392 × 872 workspace, a 4096-point lane, identical one-point edits
on 4 and 32 tracks with 32 clips each, and smooth eight-beat rises sampled at 32 through 256 knots.
Check idle process time with and without a selected clip. Use native tests for correctness and operation
counts for scaling. Timing varies with the machine and is not a CI gate.
