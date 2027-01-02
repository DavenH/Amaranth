# Strata plug-in isolation and local settings

Implemented on macOS. Open FL Studio projects from a normal Strata launch.
Each isolated instrument or insert runs in a separate copy of Strata
started with `--plugin-child`. The child skips the normal session, device
and workspace. On macOS, headless sessions and plug-in, scan and render
children hide their Dock icons. The main app keeps its Dock icon.
The [shared instrument](strata-instruments.md) owns one
proxy, so all its MIDI tracks reach the same child and keep their own
stereo returns. Isolation contains process failures. The child still runs
with the user's privileges.

## Settings and resources

Strata seeds `~/Library/Application Support/Strata/plugin-hosting.xml`
if absent. JUCE reads this file separately from the scan cache. See the
[configuration example](../../daw/README.md#isolated-plugins-on-macos).
The first matching plug-in identifier or path selects the rule at
instantiation. Unlisted plug-ins stay in-process. A matching invalid
rule or a missing configured FL installation produces a load error.
Settings and resource paths stay out of the project.

The installed FL Studio 2026 AU looked up its engine and data relative to
the process working directory even with the vendor engine path set.
The parent creates a private temporary directory for each helper. The
FL profile links the installed engine under `Libs` and the installed
data under `Resources/FL`. A second link under `Resources/Resources`
supports FL's repeated lookup after a directory change. Only the child
enters `Libs`. The parent removes its directory and links on teardown.

## Playback, recovery and export

The child restores state and prepares all output buses before publishing
readiness. FL gets two extra seconds of message-loop time to load its rack.
This allowance is empirical, as described in [audio bugs](audio-bugs.md).

A memory-mapped ring holds eight packets of playhead, MIDI and audio
data. Each packet supports 8192 frames, 32 output channels and 32 KiB
of MIDI. A semaphore wakes the worker audio thread. Live playback never
waits for the child. The host reports two blocks of buffering plus the
plug-in latency. Sample offsets handle split blocks, drop late samples
and silence any missing range. Only stereo effects and MIDI instruments
without audio inputs are supported. Use the child editor for plug-in
controls. Program lists and host plug-in parameter automation are not
forwarded. Track automation and MIDI CCs still work.

Editor and state commands run on the message threads with a 1.5 second
timeout. A stopped child or roughly three seconds without progress marks
its returns failed. Opening the editor starts a replacement using the
last captured state and swaps it into the existing graph. Later plug-in
edits can be lost.

Offline export starts a fresh helper and waits up to three seconds for
each packet, without the live buffering delay. If the helper fails, the
export reports failure and discards the temporary output. In-process
shared or multi-output instruments still require a separate render host.

## Verification

- The playback suite covers rule selection, invalid rules, split blocks,
  stalled playback and stale audio. The optional Three Glass test in
  `scripts/tests/test_strata_sessions.py` checks save and recall, shared
  routing, opening audio in the WAV, editor restart after a forced exit
  and continuity on an unrelated track.
- A regular launch with Three Glass at 44.1 kHz and 128 frames reported
  256 samples of latency and zero underruns during the playback check.
  All three returns had signal. The WAV began at about 11 ms.
- Suspending the live helper silenced the returns. Opening the editor
  restored all three. Killing the export helper preserved a pre-existing
  destination and produced an explicit failure.
