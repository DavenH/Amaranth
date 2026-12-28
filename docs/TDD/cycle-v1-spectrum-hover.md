# Cycle v1 Spectrum harmonic hover and console feedback

Status: implemented and verified for harmonic hover and coordinate feedback.
Full frontend parity remains in progress. Independent original baseline at
`6964680e` passes one case / 144 assertions; the extracted run passes one / 162,
with all six binary and six JSON phases unchanged. The stripped original binary,
source snapshots and local evidence are indexed under
`build/qt-spectrum-hover-integrated/manifest.json`.

## Visible scope

Restore the existing Spectrum2D harmonic hover highlight and coordinate readout
in both Magnitude and Phase domains. Moving to a second position changes the
highlighted processed harmonic and the actual console text; leaving removes the
highlight without changing source data. The native Spectrum canvas already emits
local pointer positions, but its model explicitly leaves `closestHarmonic` unset.

This slice does not add authored point selection, dragging, creation, Pencil,
connected selection, spectral sampling, 3D input, another graphics coordinator or
native audio activation. Existing spectral domain controls remain their owner.
Guide's own controls and Selector/Pencil editing workflows already exist; its
missing coordinate readout and inherited middle-button zoom are separate bounded
follow-ups, not reasons to reopen Guide storage or DSP.

## Original authorities and exact facts

- `SpectrumInter2D::locateClosestElement` first performs the existing authored
  `Interactor2D` lookup. Its harmonic tail selects the processed frequency column
  with `(columns.size() - 1) * PlaybackPanel::getProgress()`, obtains that column's
  `LogRegions` ramp, and preserves `Arithmetic::invLogMapping`, float expression
  order, integer truncation and final range clamp.
- `SpectrumInter2D::showCoordinates` formats the original harmonic number,
  MIDI-minus-twelve fundamental/frequency, magnitude decibels, or scaled Phase
  value followed by pi. It currently guards against the first column's size;
  characterize this existing behavior rather than inventing new ragged-column
  rules in the toolkit.
- `Interactor::mouseMove`, `setHighlitCorner` and `mouseExit` determine when a
  coordinate message is written and which hover flags clear. Leaving retains
  the cached harmonic and last console message while clearing `MouseOver`.
  A selection-box message may take precedence over ordinary coordinate feedback.
  The fixture also records the original enter keys/mouse hints; an original hint
  is not authorization to expose an unsupported editing command in native UI.
- `Spectrum2D::refreshPresentation` supplies the actual processed column, ramps,
  key, scale and hover facts to `Spectrum2DPresentation`. Its `highlight` body
  already owns the original blue fill and two blue outlines, alpha, baseline,
  first-harmonic offset and ordering before ordinary bars/dense tail.

No Qt nearest-harmonic formula, coordinate formatter or highlight recipe is
permitted. Retain the existing scalar numerical query and mature formatting once
behind a small shared boundary used by C1 and native callers.

## Bounded shared and native design

Extract the harmonic-only query and readout formatting into a cohesive shared
Spectrum pointer owner/recipe receiving literal processed column/ramp, key,
progress, world pointer and phase-scale facts. Keep authored mesh hit lookup out
of this numerical query. The C1 wrapper retains its current authored lookup and
delegates the extracted tail/formatting; delete the replaced bodies.

Separate `mouseOver` and `closestHarmonic` into a small shared presentation State
passed alongside the immutable Spectrum `Prepared` product to the existing
builder. Both C1 and Qt must consume this same separation. Do not clone owning
column/ramp vectors on every pointer event or mutate an already published const
product. No source-family switch or generic gesture framework is needed.

Native composition is `Spectrum2DCanvas.pointerPositionChanged` -> literal
viewport conversion -> shared numerical query -> small owning state/readout ->
existing `Spectrum2DItem`/`ConsoleModel`. Read the settled canonical column owner;
never call `prepare`, `prepareCrossSection`, guide admission or source seeding
from pointer movement. Real publication, MIDI/progress changes and domain changes
invalidate the query's input facts through the existing model. Pointer leave
clears only the hover gate; it must not fabricate a selection/history command.

Planned production touch points are `SpectrumInter2D`, one shared pointer recipe,
`Spectrum2DPresentation`, native `Spectrum2DSource`/`Spectrum2DModel`/`Spectrum2DItem`,
and the existing Spectrum canvas/Main wiring. Keep console formatting below the
Qt adapter and numeric samples below immutable source publications.

## Cost contract

The original hover path includes its existing authored hit lookup plus an O(1)
harmonic query and one short formatted message. This slice's added native query
is O(1), independent of other layers, history, vertices and columns. Reuse cached
processed/ramp storage; movement performs zero sample/column/ramp copies, source
cross-sections, guide fills, canonical stages, mesh clones or serialization.

Original Spectrum painting prepares/projects its local visible harmonic product.
Keep that required local rendering cost separate from source preparation and
pointer metadata. Repeated movement within the same harmonic may update coordinate
feedback but should preserve unchanged geometry/material publications where their
actual facts are equal. Navigation reprojects the retained numeric product only.

## Original characterization and proof

One actual C1 fixture, `TestSpectrumHover.cpp`, uses the real `SpectrumInter2D`,
`Spectrum2D`, `Spectrum3D`, `PlaybackPanel`, canonical `VisualDsp` columns and an
observing `IConsole`. It drives two positions in Magnitude, leaves, switches through
the original display-domain command, then repeats Phase and leave. Initial setup
prepares real Cello resources at a controlled 600x260 canvas and original 64-pixel
surface. EQ is disabled only in this numerical reference; actual native app
verification must retain saved EQ.

Test-only member access invokes the original `Spectrum2D::refreshPresentation`
without GL submission and reads its actual `Prepared`/`Frame`; it does not recreate
the harmonic query or paint algorithm. Compact capsules retain the original
pointer/viewport/progress, selected column/key/sample/ramp, exact console string,
and first three actual highlight commands plus drawing counts. They also retain
the processed column and selected harmonic ramp for independent native comparison.

`CYCLE_SPECTRUM_HOVER_EVIDENCE_DIR` writes the live six binary/JSON phase captures.
`CYCLE_SPECTRUM_HOVER_ORIGINAL_DIR` optionally compares live binary bytes against a
separate frozen original directory. Never overwrite that frozen input while
verifying extracted C1 or native behavior. Root freezes the source/binary/payload
manifest before authorizing the production extraction.

After implementation, require exact frozen C1 query/readout/numeric-paint parity,
native two-position Magnitude/Phase/leave routes, unchanged preparation/copy/history
counts, and production-size screenshots with real blue harmonic ink. Reuse the
existing spectral renderer proof for primitive submission; add a bounded actual
GL comparison only where a changed rendering boundary needs it. Do not claim
whole-window pixel identity or add a new GL test framework.

## Completion and review

Characterization, shared extraction, native behavior, refactor, style, verification
and commit remain incomplete. Before completion record actual before/after sizes,
deleted C1 bodies, stable collaborators and each remaining policy owner. Run the
existing relevant Spectrum/domain/source/rendering routes, and review hover/leave,
domain changes, unavailable columns and navigation without a broad widget matrix.

## Verified integration and responsibility review

SpectrumPointerInteraction owns the original harmonic lookup and formatter;
CurvePresentation::pointerCoordinates owns the original generic XY fallback.
C1 delegates both and the replaced bodies are deleted. The normal integer-key,
first-row eligibility, double-tension multiplication, truncation, phase math and
frequency/decibel strings remain exact. A chosen-row span guard prevents the
formerly unchecked shorter-ragged-row read; defined captured output is unchanged.

The independent C1 fixture's PlaybackPanel remains at progress0 while Cello stores
primary Time=.082758620381355. Native playback is represented by primary position,
so its initial display selects record4. The numeric reference explicitly navigates
the native primary position to0 after restoration, asserts canonical column pointer
and preparation counts unchanged, and then compares the same displayed record0.
This is controlled display-position alignment, not a DSP/output adjustment. Actual
app verification retains its saved Time, EQ and domain configuration. MIDI key53
is stored as an integer in capsules/JSON; old stdout prints that char as ASCII5.

Native State is scalar and separate from immutable Prepared vectors. The model
caches raw selected-key harmonic count during publication, preserving original
LogRegions clipping separately from the renderer's fallback-key ramp. Pointer
movement performs no region lookup, sample/ramp/column copy, source preparation or
history mutation. Item hover synchronization reads only State, retains Prepared
identity/sourceReads, and projects the original required local paint product only
when the harmonic/hover facts change. Unchanged State preserves frame identity.

The native owner gates input on producer settlement, pending source work and the
publication's load generation. Pointer sequence/epoch, library generation and
QPointer fences suppress obsolete feedback after synchronous observer restoration
or deletion. A pending query does no query/readout work; settled unavailable data
uses the shared XY formatter. Leave clears only the hover gate and retains cached
harmonic/console text. The typed invokable explicitly names its Qt namespace and
uses Q_MOC_INCLUDE for complete Qt6 metadata; no QObject cast fallback is added.

Main/Canvas deliver literal input and actual readouts. Existing working navigation
hints precede the first coordinate write, and the generic enter-only title message
is disabled for Spectrum so it cannot overwrite coordinates. Other canvases and
wheel feedback retain their original behavior. Original unsupported a/del hints
remain characterized without advertising them as working native commands.

Verification: native original comparison and lifecycle/cost contracts pass two
cases / 3,807 assertions; related Spectrum model contracts 17 / 14,399, domain
contracts five / 5,829. Shared query/format/presentation passes eight / 12,310 and
source contracts 15 / 2,306. Rendering passes six / 209 with existing pixel bounds
unchanged, retaining numeric publication identity and source-read counts through
hover/leave. Full Spectrum Quick routes pass eight phases, including four real
Magnitude/Phase readouts, original blue ink, leave restoration and quiet counters.
The view test inspects the published highlight rectangle: near a frequency margin
that harmonic can be away from the cursor, so a cursor-neighborhood assumption was
incorrect. No original geometry or tolerance is changed to satisfy that assertion.

Default, Magnitude and Phase production-size captures were reviewed. Actual Cello
startup/capture/exit is clean at 1920x1016, with saved EQ retained. The native
no-legacy boundary passes. Frozen numeric references bypass EQ. Full-window pixel
identity is not claimed and native font antialiasing remains the explicit exception.

Responsibility sizes: SpectrumInter2D125→103cpp, with query/format bodies removed;
new pure core39cpp/27h. Spectrum2DPresentation remains369cpp with only State routing;
header160→167. CurvePresentation186→190cpp adds the one generic formatter. Native
model362→432cpp/132h owns source/publication routing and O(1) pointer admission; the
pure core owns all numeric/formatting policy. Item359→379cpp/63h translates existing
paint commands and owns Qt lifecycle; it contains no harmonic-selection math.
No source-kind switch, second graphics coordinator or copied domain algorithm.
Shared tests use literal/boundary facts and independent captures, with copied
algorithm oracles removed. Refactor/style/hot-loop checks and architecture audit
pass; the audit reports existing V2 size reviews. Clang-tidy is unavailable.
