# Amaranth State Provider 1.1

## Optional session history

Use the [1.0 interface and transport](../v1/README.md) unchanged. Discover the three
methods individually in `capabilities.methods`. Cycle reports `minor: 1`, uses
`api: 1`, and retains full-state schema 1. Absence of history has no effect on normal
save, recall, comparison or audition. All reads run serially on the component's
main thread, including while its editor is closed. Each consumer owns its cursor.

Cycle also accepts the three method names as standalone automation commands.
Use `command` in place of `method` and read the provider envelope from `data`.

## readDocumentEdits

Start with `{"api":1,"method":"readDocumentEdits"}`. The response includes an
opaque session `epoch`, exclusive lower bound `oldestCursor`, inclusive high-water
mark `through`, the corresponding `head` point, ascending `events`, `next` and
`hasMore`. IDs and cursors are strings. Cycle uses canonical unsigned decimal
strings for points and sequences. The integer `limit` defaults to 50 and accepts
1 through 200. The first page begins just after the oldest available cursor.

Pass the same epoch, `after` equal to the previous `next`, and the original
`through` to finish that page series. Omit `through` to see newer commits. A
current cursor yields an empty array, unchanged cursor and `hasMore:false`.
Repeating a bounded read returns the same events while retained. Retention
status can change. `oversized` indicates that the newest transaction alone
exceeds the budget. Cycle retains both endpoints.

```json
{"api":1,"method":"readDocumentEdits","epoch":"e","after":"1","through":"5","limit":2}
```

```json
{"api":1,"ok":true,"epoch":"e","oldestCursor":"0","through":"5","head":"6","next":"3","hasMore":true,"oversized":false,
 "events":[
  {"seq":"2","operation":"undo","of":"1","before":"2","after":"1","created":"2026-12-29T22:10:00Z","label":"Undo delay · wet","changes":[{"id":"node/delay/parameter/wet","kind":"parameter","owner":"delay","field":"wet","label":"delay · wet","operation":"replace","before":0.83,"after":0.5}]},
  {"seq":"3","operation":"redo","of":"1","before":"1","after":"2","created":"2026-12-29T22:10:01Z","label":"Redo delay · wet","changes":[{"id":"node/delay/parameter/wet","kind":"parameter","owner":"delay","field":"wet","label":"delay · wet","operation":"replace","before":0.5,"after":0.83}]}
 ]}
```

The [branch fixture](branch.json) shows the complete sequence with illustrative
timestamps. An event is one committed `edit`, undoable `replace`, `undo` or
`redo`. The latter two identify the original sequence in `of`, even after
eviction. Preserve branches via point identity and directed endpoints. Metadata
that survives undo may yield a new point. Saved previews and library pack
synchronization can advance the head point without a new sequence. Never infer
an edit from a point change alone.

## describeDocumentAt

```json
{"api":1,"method":"describeDocumentAt","epoch":"e","point":"2"}
```

Returns `provider`, `epoch`, `point`, `documentSchema` (Cycle graph format
version) and `document` (the detached graph including optional
`presetPresentation`). Fetch the first event's `before`, or `head` when empty,
for a baseline. Retain detached documents before shutdown or eviction if
needed. A summary cannot recover a mesh. Host parameter automation, performance,
transport and selection are outside this document. Never send one to `composeState`.

## compareDocumentEdits

```json
{"api":1,"method":"compareDocumentEdits","epoch":"e","before":"2","after":"6"}
```

Returns `changes` in the graph vocabulary of `compareStates`. A row's ID
identifies its owner and field within that comparison. Parameter rows also supply
the raw node ID in `owner` and the parameter ID in `field`. Reverse the two point
IDs to reverse the comparison. Equal content yields an empty array. Compact
display rows can omit large values and never include replay indices.

## Gaps and errors

Use the 1.0 error envelope. Invalid limits, non-string IDs, missing epoch on
continuation, malformed cursors and out-of-range high-water marks yield
`invalidRequest`. An absent or evicted point yields `unknownPoint`. Replacing
the processor document yields `epochMismatch` for its prior epoch. A cursor
older than `oldestCursor` yields `cursorExpired`.

```json
{"api":1,"ok":false,"error":{"code":"cursorExpired","message":"Read a fresh baseline"},"epoch":"e","oldestCursor":"64","head":"70"}
```

Close the segment with a visible gap. Start again with no cursor, fetch the
new baseline and deduplicate by processor instance, epoch and sequence.
Oversized VST3 replies yield `tooLarge` at the 64 MiB transport boundary.
Retry a smaller page with the same cursor. Never skip a transaction or split
a compound. If a single result cannot fit, expose the gap to the user.

## Save association

`describeState` can include a sibling `documentPosition` with `epoch`, `point`
and `seq`. For `source:"lastCapture"` the position belongs to that exact save
even after further edits or replacement. A missing position means no proven
association. Preserve the normal processor bytes and digest as the recall
authority. The full-state schema and ordinary host bytes contain no journal.
