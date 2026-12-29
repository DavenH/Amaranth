# Strata channel connections

Keep the arrangement mixer and the approved Fold and Mesa layout. A named
native effect slot owns one directed connection by stable track ID. Ducker
and Gain listen to another channel or a raw Studio Kit lane. Room branches
at the channel tap and feeds a shared wet return with its own inserts and
level. Send order in the strip does not move the tap. Reject feedback before
publishing. Retain missing references silently so undo reconnects them.

Use the existing project tree, command history, archive and engine graph.
Build edges after all chains exist, including after latency rewiring. Respect
mute, keep detector audio when soloing the destination and share the graph
with offline export. Use the kit's actual one-shot mix, separate from its
stereo output. A kit lane is always pre-fader. Use a stereo peak envelope
with sample hold, attack and release, applying gain independently of automation.
The legacy block-end follower has neither hold nor sample resolution.
Use JUCE Reverb wet only for Room. No new hosted plugin protocol.

Expose a movable editor, tap and source menu, adjustable response, live
feedback and filterable overview. Reuse strip bypass, drag, gain gesture
and menu conventions. Preview one slot during a drag, commit once without
rebuilding the graph. Check feedback, archive, undo, missing sources, sends,
kit separation, gain, editor gestures, both palettes and playback tests.
Remove any dependence on hosted instance lookup for native insert actions.

## Verification

The native workspace fixture drags a track title onto a destination,
previews a dial without advancing the session revision, commits once and
undoes the change. Set DAW_CONNECTION_REVIEW to an absolute directory and
run the [connections][ui] test to capture the panel, overview and editable
gain curve in Fold and Mesa.

The playback fixture checks a 6 dB cut from a quarter-scale detector,
solo isolation, pre/post fader changes, bypass, offline agreement, kit
lane separation and wet output. The archive fixture covers feedback
rollback, a missing peer and Room recreation through undo. A standalone
headless run reopened a saved three-track kit project and exported it
with each connection bypassed in turn. All four exports produced distinct
levels without clipping or non-finite samples.
