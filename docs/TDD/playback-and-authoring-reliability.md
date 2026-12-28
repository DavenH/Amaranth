# Playback and authoring reliability

Completed the prioritized pass on 2026-12-28. Keep unresolved observations in the [audio](audio-bugs.md) and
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

## Cycle 2 audio and editing

GainAudioProcessor now evaluates the existing 128-sample half-life from the
most recent change, using one prepared vector for both channels. The extra
sample carries the precise value into the next block or retarget. Traversal
grids still reflect the target. The gain benchmark with two runs found zero
partition error across all 120 cases and no reported allocations, frees,
locks or waits. The automated retarget test changes gain after 173 frames.
[M08](cycle-v2-preset-modelling-feature-queue.md#m08--gain-factoring-changes-release-shape-below-the-sustain-floor)
uses the compatibility option. Discovery describes the floor and downstream
gain placement. Playback stays unchanged.

The Guide editor resolves all attachment targets before adding a resource.
Rejected commands leave graph revision, document state and notifications
unchanged. Success is undoable in one step. The canvas now merges inline pan
segments only when both endpoints are visible. The curve host installs its
input callbacks when the component is created and releases them on teardown.

First insertion already worked. The hosted test now dispatches through the
inner input component and checks all corners and the selected parameter at
phases 0.20, 0.65 and 0.84. Collision checks compare points at the same time
pole. Audio and editor fixtures request populated 3D meshes where needed,
leaving production defaults empty. Scratch tests use 64 frames at the normal
44.1 kHz rate. At 64 Hz the oscillator region failed before comparison.
Returning a Guide gesture to baseline preserves redo and makes no new edit.

The December 28 reports on master also covered the two Trimesh crashes
when accessing empty geometry, the silent chained Wave Unison test and
the zero difference in the scratch trajectory comparison. The populated
meshes and normal sample rate above address these fixture failures.
The Strata parameter grid probe of Cycle 1 reported a non-finite value in
postEnvCols at column 0, row 148 on MIDI key 60 during preset load. This
is another reproduction of the skipped visual columns described above.

## Verification

On macOS the focused selections passed 89 Cycle 2 cases, five Cycle 1
cases and 39 shared-library cases. All 16 audio fixture inventory and
comparison script tests passed. The standalone automation capabilities
translation unit compiled separately. No full Cycle 2 app launch was used
to verify discovery.

Broader Catch2 selections on the same workspace still have failures. Use
`build/tests/cycle-v2/CycleV2_tests '<filter>' --order decl -r compact`.

| Filter | Passed | Open evidence |
| --- | ---: | --- |
| `[trimesh],[unison],[oscillator-region],[spectral-frame],[realtime],[realtime-safety]` | 262/270 | Six layout or colour checks, selected curve value, phase velocity Spy |
| `[spectral][transfer],[spectral][parity],[probe],[preset]` | 148/156 | Two output probes, two browser checks, editor centring, three Spy contrast checks |

The second selection also logged three SignalBuffer.h:123 assertions.
A separate 17-case historical regression check with seed 1509597871
passed 15 cases. The two failed heatmaps are recorded in the UI list.
These selections overlap. Full randomized suite isolation remains unverified.

## Responsibility review

The architecture audit reported 28 size triggers. NodeCanvasScene grew
by 12 lines to 822. Keeping visibility next to the route resolver ensures
edge suppression and construction agree during a single scene build.
CurvePanelInfrastructure owns the component and callback lifetime. The large
Cycle 1 automation adapter delegates loading to FileManager. VisualDsp's
existing column copy operation shrank. The shared envelope policy exposes
its existing threshold. No graph copies, serialization or device changes
were added to gestures or processing.
