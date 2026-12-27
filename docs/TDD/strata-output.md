# Strata output timing

Use the hardware clock for callback cadence and JUCE's total output latency
for presentation. Core Audio's timestamp marks hardware handoff. On AIYIMA
at 44.1 kHz the observed lead was 11.5 ms against 244.8 ms reported overall.
Anchor the first callback to that total once. Fall back to callback time
without a valid stamp. Add graph latency and retain bounded, preallocated
segments across loop wraps and tempo changes. No blocking in the callback.
Keep recording and plugin time on the render clock. Replace the approximate
half-block display correction. Hold the seek target until presentation.

Use File and Cmd-comma for a compact Fold/Mesa panel. Give output selection
the widest field. Align labels with 28 px controls on a 36 px rhythm with
16 px side margins. Group device and graph values under a prominent total.
Allow signed numeric adjustment in 1 ms steps over ±500 ms. Positive delays
the display. Store device preferences outside projects. Live monitoring routes
around latency-producing inserts on tracks and master without changing saved
bypass flags, instrument state or offline exports.

Check delayed start, seek, wrap, rate changes, graph delay and restoration,
unavailable devices, both themes and keyboard entry.
