# Making music in Strata

Put the song first. When the user asks for a track in Strata, deliver a
listenable bounce and an editable .amr that plays the finished arrangement.
Make creative decisions for the music. There is no quota for effects or lanes.

## Before writing

- Read [Scripted session](README.md#scripted-session) and check the running
  build with `capabilities` and `listPlugins`. Use a separate session for a
  new song. Scripted New, Open and Quit discard unsaved edits without prompting.
- Work through Strata's session commands. Scripts can sequence edits, run
  renders and meter the results. Keep synthesis, routing, processing and
  mastering in the project so changing a note updates the finished sound.
  If a specific limitation warrants external processing, preserve the source
  parts and explain which edits will require a new print.
- Check the user's instruments and sample sources. Scan missing bundles by
  absolute path, poll `getScanStatus`, and verify the loaded build. Check
  `inspectProject` for errors after loading finishes. Confirm the intended
  patch after reopening. Cycle 2 can expose only the current VST3 program.
  A successful render alone cannot identify the patch.

## Arrange and develop the idea

- Identify the motif, tempo, harmony and rhythmic feel. For a Cycle pattern,
  convert both starts and durations with `seconds * sourceBpm / 60`. Set the
  project tempo separately. Preserve pickups, overlaps, velocities and CCs.
- Give phrases a purpose. Try introducing a fragment, withholding the bass,
  changing the harmony underneath the hook or answering it with a second voice.
  Leave space before a return. Check transitions in context.
- Use named MIDI clips, [linked repeats](README.md#scripted-edits) and
  `makeClipUnique` for variations. [Steps](README.md#steps) supports per-lane
  samples, velocity, swing and seeded humanization. [Audio clips](README.md#audio-clips)
  support offsets, trims and gain. Keep referenced files at stable paths.

## Mix and automate

- Balance tracks with `setTrackGain` (dB) and `setPan` (−1 to 1). Check the
  kick, bass and melody together before adding processing. Use the mixer,
  spectrum and meters to investigate masking and excess peaks.
- For [channel connections](README.md#channel-connections), use Ducker to
  make room for the kick, Link gain for level-following movement and Room
  sends for shared space. A Studio Kit kick can drive the bass independently
  of the hats. Set `peerId` to the drum track and `sourceLane` to 0.
- Check installed [Amaranth effects](../effects/README.md). Equalizer shapes
  tone, Distortion adds harmonics, Chorus widens, Delay can sync to tempo,
  Reverb shapes tails and Maximizer controls bands and peaks. Try a dotted
  eighth on a sparse response or Reverse Bloom leading into a downbeat.
- Add inserts with `addEffect`, explicit `slotId` and optional zero-based
  `insertIndex`. Wait for loading. Query `listPrograms` and `listParameters`
  by slot. Select the program before setting normalized parameter values.
  [Hosted effect examples](../scripts/check_effects.py) show the command sequence.
- Write [automation](README.md#scripted-edits) where the performance changes.
  Ride a phrase, open a shelf during a build or raise the delay on the last
  note. Track volume uses controller 128 and pan 129. Points use clip-local
  beats and values from 0 to 127. For a hosted control, create the lane with
  `slotId` and `parameterId`, read its controller with `inspectClip`, then
  write points with `setCCLane`. The master accepts hosted parameter lanes
  only. Isolated plug-ins have [additional limits](README.md#isolated-plugins-on-macos).
- Keep the master fader free for manual overall volume. For a whole-mix dip
  or fade, automate a gain insert after the limiter so the move includes
  effect returns and leaves the limiter response unchanged. A flat Amaranth
  Equalizer provides ±18 dB via Output. Use a gain control with a wider range
  if the move needs to reach silence. Check true peaks after any gain change.

## Finish and verify

- Compare the busiest passage, the quietest passage and their transitions.
  For mastering, target `trackId` `master`. Start gently, compare at matched
  loudness and leave true-peak margin. Maximizer limits sample peaks.
- Save, reopen and check media, patches, automation, routing and the master
  chain. Render from that project with `renderAudio` and poll `getRenderStatus`.
  Include the ending and tails. Check for silence, clipping, non-finite samples,
  loudness and true peaks. Distinguish metering from actual listening.
- Lead with the recording and project. Mention required plug-ins, media or
  printed processing. Record specific obstacles and workarounds in the
  [composition queue](../docs/TDD/strata-composition-feature-queue.md).
  Keep product research secondary to the music.
