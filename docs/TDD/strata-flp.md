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
used two hand-selected Cycle piano replacements. The generic importer
keeps those missing sample parts unassigned.

A private FLP with a scaled inverse link retained its Ducker target and
trigger across a save and reopen. A second project with an absent trigger
track produced a routing warning. Both retained their whole-song loops.
