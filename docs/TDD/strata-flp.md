# FL Studio project import

## Scope

Open a trusted FLP as an unsaved Strata project from File or scripting. Never
write to the source. Decode the first pattern playlist, tempo, rack channels,
notes and pattern MIDI CCs. Keep repeated patterns linked, merge overlapping
placements on a lane and retain missing instruments as silent editable tracks.
Report omissions, replacements and unresolved paths. Preserve Cycle documents
and isolated Sytrus voices when the corresponding scanned plug-ins are available.
Use name-based approximations for active channel and master effects.

## Boundaries

FLP records are little endian. Layout references include the PyFLP Community
2.4.1 event documentation and controlled comparisons of FL 10, 12 and 21
projects. No Python dependency or bundled project data. Decode bounded records
before touching the current session. Group placements by channel and lane,
sort by time, and bound expansion of repeated patterns. Use Strata project
validation and installation, catalog resolution, and the existing AutomationFit
continuous error check with a 2.5/127 maximum deviation. Keep fitting off the
audio thread. Keep host state conversion separate from the score. Cycle's
existing document loader owns legacy migration. The FL AU helper supplies its
own fresh program envelope. Remove the need for scratch archives and external
state injection. Never execute a plug-in path taken from an FLP.

## Loop and sidechain

Set the project loop from zero through the latest imported clip, including
automation, with the minimum valid loop length of 1/16 beat. Preserve any
lead-in before the first pattern.

Pair a mixer controller link (227) with its immediately following formula
(230). Recognize inverse volume and its 0.8-scaled variant on Fruity Balance.
Resolve both effect slots before installing a native Ducker on the target.
Require one active Peak Controller and one direct source track. Skip master,
bypassed, ambiguous, missing and feedback routes. Use Strata connection
validation and default Ducker settings. The whole trigger track replaces the
original mixer tap. Sample-dependent tracks still need their sounds assigned.

## Slide notes

Decode the slide bit and colour in the pattern reader. Follow the
[FL piano roll rules](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/pianoroll.htm)
for held notes of the same colour, top voice as the chord reference and
pitch held after a slide. Resolve source curves before arranging and
clipping, then discard slide markers. Bound expansion across notes and
repeated placements. Reuse NoteExpression interpolation, Project event
serialization, and SequenceNode member playback. Leave portamento and
non-pitch slide properties out of this conversion.

For imported Sytrus use the isolated FL Studio rack to receive member
channels independently. Verify pitch audibly in rendered audio as well as
in the saved score. No original FL playlist, mixer or sample paths enter
the helper.

## Verification

Exercise corrupt and truncated files, repeats, automation accuracy, inactive
effects, unmapped generators and save/reopen. Check the five private trial
projects outside source control. Compare notes, plugin identities, patch state
and renders. No claim of exact FL DSP, sample discovery, send routing, mixer
parameter translation, audio playlist import, standalone automation clips
or support for every FL version.

## Results

The native reader produced 816 playlist scores and 1,025 single-pattern
scores in a read-only sweep of 1,942 standalone projects. A single pattern
is selected only when no supported placement yields events. The reader
tries the current pattern first and reports which one was used. The other
files comprised 98 with no supported notes or controllers and three damaged
headers. This check ran with an empty catalog and did not assess sound.

Reopened six trial projects with the normal catalog, including an FL 6
pattern and two FL 21 Sytrus projects. Eight legacy Cycle voices retained
their expected names in reserialized VST3 state. One arrangement's 2,096
modulation points simplified to 103 with a measured 1.89% peak deviation
at 32 subdivisions per source interval. The separate four-track audition
used two hand-selected Cycle piano replacements. That trial predates the Inlay mapping below.

A private FLP with a scaled inverse link retained its Ducker target and
trigger across a save and reopen. A second project with an absent trigger
track produced a routing warning. Both retained their whole-song loops.

The Bells trial produced 56 sounding notes and seven editable slide curves
across four placements with slides. A separate Sytrus rack entry receives
the wheel via event 226, with the matching range in event 215 at byte 112.
Both copies of the patch matched the prior audition after AU recall.
The isolated render confirmed the upper voice moved while the other held.
The four-track audition reopened and rendered with no clipped samples.

## Pitch editing after import

The isolated FL AU maps MIDI channels to separate rack entries. Verify
Sytrus destinations and their wheel ranges when building the playback graph,
using the raw FLP or the AU's saved program. Reuse the bounded event reader
without importing a second score. Keep this work off the audio thread and
out of the note edit path. SequenceNode owns member allocation, wheel
sampling, channel chase and ordinary note merging. Keep independent bends
on available members. Send overflow through the ordinary gate path and
retain the original curves. Each Sytrus instance sees only its own notes,
so a patch's internal arpeggiator cannot see notes sent to other members.

Test repeated edits, two overlapping curves against a one-member rack,
range conversion, shared-pitch releases, recovered AU state and playback
through the installed bridge. Replace the assumption of 15 available
members for imported Sytrus. Leave other instrument routing intact.

New imports reserve one spare wheel per Sytrus track within the 15-member
limit. Existing projects retain the saved rack. A flat, unmodulated pitch
curve leaves a note on the main channel. Playback scales nonzero bends to
the linked wheel's range, clamping at that range. A saved two-entry rack
reproduced the missing attack before the fix and restored it after. A
fresh import retained its extra voices, wheel links, patch content, clips
and gains across save and reopen. The full render completed without clipping.

## Inlay sample maps

Read FL Sampler root keys and the first populated DirectWave program into
Inlay zones. The FL adapter owns record bounds, key and velocity translation
and file references. Share Inlay's patch and zone writers with its existing
save path. Inlay still owns decoding, streaming, playback and relinking.
An end of zero on an untrimmed missing source means use the full file when
it returns. Existing positive trim ends keep their original semantics.

Use the scanned Amaranth VST3. The workspace can discover it with the same
isolated scan as the instrument menu. Resolve direct files and nearby copies
without a library crawl. Accept the sample collection kit's unambiguous
matches under the selected folder. Preserve unavailable zones, report
omissions and retain the score when Inlay is absent. Verify both DirectWave
layouts, missing and ambiguous paths, full-length relink, project recall
and a real VST3 render with a synthetic sample.

DirectWave layouts 32 and 34 use fixed records. Layouts 36 through 38
nest tagged programs, zones and fields. Limit each imported program to
512 zones. Preserve ranges that fit Inlay's ordered key and velocity map
and report overlapping layers. A standard zero-length FL step gets a
sixteenth-note gate. Imported zones use resampling, zero attack and full
sustain. No pitch analysis or recursive search runs during import.

A single-zone test with a 220 Hz WAV at root 48 played at 440 Hz on key
60 after save and reopen through the VST3. A legacy piano restored 88
zones. The four-track Sytrus trial retained both FL Studio instances,
88 DirectWave zones and the single sampler at root 19 on a second save.
All 89 piano files were absent, so that trial verifies the map and missing
references only.
