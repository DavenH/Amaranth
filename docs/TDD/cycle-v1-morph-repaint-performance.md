# Cycle v1 morph repaint performance

Status: bounded frontend corrections verified; physical latency/FPS unqualified.
Completed-publication starvation, Envelope/Time paint blanking, original morph
input lifecycle and owning curve/point/rail publication are corrected. Scalar
work uses the render handoff; unchanged resources and static paint remain cached.
The supported frontend train is complete as qualified in the migration checkpoint.
This record does not certify an application-wide speed ratio or physical display.

Latest Release MutedTrumpet passes one existing untimed held-Blue continuity
workflow with real idle audio callbacks: five sampled static controls retain
exact scene pixels, Envelope point/rail leaves retain visible ink, and one scalar
recipe/height upload occurs without texture reallocation. Evidence:
`build/qt-final-blue-continuity-run2/receipt.json` and `continuity.json`.
No full suite, DPR/profile matrix or new observation framework was added.

The earlier paired Release recordings no longer reproduce the reported lower Qt
Waveform3D cadence. Those b5c8ce49 rates remain historical panel-change evidence:
core DSP/scalar rendering is unchanged, but later shared ordinary-input and
Envelope restoration boundaries prevent inheriting a current-binary FPS/latency
claim. Physical input-to-photon timing and continuous physical frame continuity
remain unmeasured. See
`build/qt-final-completion-readonly-review/performance-disposition.md`.
Further profiling should start from a concrete current reproduction, using the
existing tools, rather than reopening the completed investigation by default.

The dated sections below preserve investigation evidence and rejected hypotheses;
their historical next-step wording does not schedule new backend work.

## Original responsiveness investigation — 2026-11-14

Fresh user comparison on the latest Release identifies MutedTrumpet: Blue feels
about 1.5–2× slower in Qt than JUCE. This is the user's observation, not a measured
ratio, and is the primary next reproduction; the Acidic1 checks below do not
close it. User has finished auditioning and requests established profiling tools
(VTune familiar from Windows). Prioritize matched sampled C++ stacks and Qt
pipeline traces before further guards or custom observation infrastructure.
Qt 6.5 qmlprofiler is installed; perf_event_paranoid=4.
Ubuntu 20.04 needs an appropriate VTune version; user-local 2024.2.1 setup through the configured signed Intel repository is
complete. The CLI runs, but actual software-sampling collection refuses current
yama.ptrace_scope=1; sudo is unavailable noninteractively. No kernel permission
was changed. The first stock call-stack comparison therefore uses user-local
gperftools/pprof in-process sampling, with QML profiler as toolkit complement.
No SDK or application flags have changed. This first stock baseline predates
the verified DepthLine guard described below.

The first actual standalone stock profiles are collected in
`build/performance-sync-attribution/stock-muted-01/comparison.json`. Both Release
apps loaded identical MutedTrumpet bytes and received 360 physical XTest movements
over 18 seconds at 50 ms cadence, with startup excluded and no IPC or capture
inside the held gesture. Both owned apps closed normally afterward. Original C1
inspection establishes Time/PostFX and **641** preparation columns for this
preset's actual 1920×1016 layout; do not reuse Acidic1's 493-column expectation.
Qt's same visible layout, Time primary, stopped transport and started audio are
established by its OS captures/log. Shipping Qt numeric width/device/voice state
was not introspected. The final accepted values differ (C1 .75, Qt .77), so the
common physical workload is not an equal accepted-value or update-count proof.

At 100 Hz, Qt collected 2,407 samples and C1 2,776. These totals do not establish
latency or throughput. The concrete scheduling difference is that **all 365 Qt
scalar evaluator samples** are below GUI `GraphicProductsModel::refresh` /
`GraphicCompletion::prepare`, while **all 419 C1 evaluator samples** are below
`GLScalarSurfaceRenderer::uploadTexture` on the original GL rendering path.
Qt's refresh has 1,250 recognized samples, including 840 canonical and 373 cohort
samples; 365 of the cohort samples are scalar preparation. Thus the same original
material work occupies roughly 29% of this observed Qt GUI refresh path. C1's
953 stage samples occur separately from its GL scalar preparation. This supports
reviewing render-thread placement before another paint guard; it does not prove
the user's 1.5–2× latency estimate or justify changing DSP, detail, or material math.

Third-party DWARF errors and orphan stacks prevent complete per-thread accounting.
Named application call chains above resolve, but unknown/nearest system symbols
must not be interpreted literally (for example `__nss_database_lookup` is not
evidence of DNS work). Independent collapsed-stack analysis is retained beside
the raw profiles. Actual C1/Qt processed 2D plots also differ in these captures;
that fidelity issue remains open and prevents a numeric-match claim for this
cohort. Next: preserve owning immutable scalar input and the shared evaluator,
review deferring evaluation to Qt's render preparation **after** scenegraph sync,
then prove original pixels, lifecycle/navigation costs and actual GUI placement.
Moving work only into `updatePaintNode` would still block the GUI during sync.

### Current profiler checkpoint — 2026-11-15

After scalar offload and the transport-selection correction (`faafe460`), a fresh
actual Release Muted run collects 3,002 samples over the same 360-move physical
trajectory, 18 seconds at 50 ms cadence inside a 22.968-second signal-defined
ROI. Audio starts; startup is excluded; no build, lint or other owned app runs
inside collection. The owned app closes normally. All 265 named scalar evaluator
samples remain under render texture commit, with none in GUI completion or sync.
The named GUI refresh partition is 1,001 canonical / 8 cohort / 56 other samples.
Source preparation remains the largest named GUI cost. SurfaceOverlay and
Spectrum paint remain the largest identifiable painted classes. Counts are
weighted CPU samples, not calls, accepted inputs, frames or speed ratios.
DWARF/partial-stack qualifications remain. Evidence:
`build/performance-sync-attribution/stock-muted-selection-01/`.

The existing real-Main ToolkitSyncProbe separately passes its exact isolated
0.25→0.50 pulse, CPU20/scalar7, ownership/resource and upload-association guards.
Its 44 stable targets produce 22 complete base-sync spans with no drops. One
instrumented pulse sums 12.069 ms across these spans: Spectrum BeforeTail 2.145,
Waveform3D authored lines 2.074, Spectrum3D authored lines 1.994, Time depth 0.607,
and Spectrum depth 0.342 ms. These identify concrete items; base sync also covers
Qt work and is not uniformly a paint call. This is a separate stream, not an
uninstrumented timing result or expected saving. Its canonical phase takes
49.640 ms, mostly Time 12.601 and FFT 34.005; audio/calculation lock acquisition
is below 0.001 ms each in this pulse. Evidence is
`transport-display-selection-integration/muted-current-toolkit/attribution.json`.

An untimed parent-GDB observation of the actual original Release reads the real
Waveform3D upload arguments during a physical held 0.25→0.50 Blue move:
641 columns × 1,024 rows, 656,384 values, Time/PostFX, MIDI key 48. The confirmed
GL upload caller and actual callsite ABI avoid inferior calls or reconstructed
object layouts. This matches Qt's held upload dimensions; it does not establish
every internal stage/detail flag or equal timing. The button is released and
the app exits normally. A failed initial IPC connection probe is preserved
separately. Evidence: `build/performance-sync-attribution/c1-release-held-shape/`.

The common driver's final C1 value equals its penultimate point to reported
precision. C1 release retains the last drag value; Qt also consumes the release
coordinate. The receipts do not prove which final C1 motion was delivered.
Keep accepted-value/coalescing qualifications; do not invent an inset correction
or call this a control bug. Inspect effective unchanged paint facts before any
further invalidation guard, and retain Source work as the principal measured GUI
cost. No new framework or GPU-port project is justified by these samples alone.

### Established pipeline profiling — current evidence

The actual shipping Release now has a standard Qt 6.5.3 QML Profiler trace for
the same 360-move Muted workload, without simultaneous CPU sampling. Its input
producer records one press, 240 held moves and one release over 18.062 seconds.
Those are delivery-agent entries, not accepted backend values. Valid threaded
scenegraph records fully inside the held interval report median total 75.680 ms,
including rendering 50.105 ms; GUI blocked-for-sync is 29.775 ms. The intervals
overlap and do not identify fresh texture content or physical presentation.
Qt's documented dummy renderer timestamp gives negative individual bins;
21,457 ordinary Binding/HandlingSignal ranges are also negative. Preserve these
limitations and reject aggregate binding-cost conclusions. Exact tagged source
decoding and independent arithmetic accompany
`build/performance-sync-attribution/stock-qml-muted-current-01/`.

Verified user-local Nsight Systems 2023.2.1 CLI extraction adds actual OpenGL API
and query-timed GPU batches without CPU sampling, context-switch tracing, GPU
Metrics or changed kernel permissions. Both actual Release apps have separate
API-only and query-enabled captures. In Qt's injected held interval, the main
reported GPU-batch group has median 1.159 ms (p95 2.191), rather than a 50 ms
batch. Its swap-call end cadence is 75.257 ms, without fresh-content attribution.
Original contexts 4–8 remain separate and unmapped to panels. Qt collection
exclusivity has unresolved offline-analysis overlap uncertainty, so this is no
clean matched timing comparison. Exact clock mapping and independent arithmetic
are in `build/performance-sync-attribution/nsight-muted-gpu-joint-audit-01/`.
The CLI has a fixed API set: absence of texture-upload/map calls is a coverage
limit. Original Cycle multiplexes panels on one GL thread, so aggregate swap
counts are not its frame rate. These traces are supporting evidence, not a new
profiler framework or a measured responsiveness-completion claim.

A finite real-preset, full-detail Spectrum observation retains both canonical
owners at width 641 and real transport progress zero. All selected products
match the mature source, but the selected harmonic vector actually changes
between ordinary Blue .25 and .50 (first difference at index 7); ramps and render
metadata remain equal. No equal-value Spectrum cache is justified. Its hidden
test-only packet was run and removed from live source; evidence is the
`depth-line-paint-integration/spectrum-selected-observation-01` receipt. Direct
ordinary updates are not held-detail/audio/render parity evidence.

### Scalar upload ownership — verified bounded correction

The existing Muted Toolkit pulse separately records 41.883 ms in the unchanged
shared evaluator and 4.235 ms in the vector-to-QByteArray copy for 10,502,144
bytes. The new Nsight query capture has no corresponding 50 ms GPU batch; keep
CPU material preparation and storage handoff as the supported narrow targets.
This is not a before/after timing result or a C1 ratio.

Authority is unchanged ScalarSurfacePresentation::prepare and its owning float
vector. Qt 6.5.3 supports a full QImage RGBA32FPx4 upload with compatible stride
and a cleanup callback whose typed owner survives every shared image copy. QRhi
retains the image through backend command/staging consumption. Move ownership
of the prepared result into that image, preserving width=rows, height=columns,
four float channels, const access, filtering and native resource lifecycle.
No data conversion, cropping, mutable image operation or borrowed fromRawData
storage is allowed. Backend staging remains owned by QRhi; only the extra
application payload copy is deleted. Exact pinned Qt backend/ownership evidence:
`build/performance-sync-attribution/scalar-upload-ownership-readonly/`.

Keep this as a private storage adapter with O(1) ownership translation. No shared
math extraction, worker, second preparation or renderer policy is needed. Preserve
the original PayloadCopy observation kind for historical records; append a
truthful PayloadRetain kind for the new handoff. Existing packet/round counts,
dimensions and after-sync association remain strict. Prove pointer identity and
last-image-owner lifetime, all original saved-style pixels, navigation/cache,
pending source/observer retirement and basic/threaded DPR1/2 RHI lifecycle.

The actual prior-path pending-upload control fails only the two new no-copy
assertions (184/186 pass). The retained-image implementation passes those
handoffs and the new pointer/full-byte/last-image-owner contract. DPR1 scalar
rendering passes all ten cases in both loops. At DPR2, all other cases pass but
four fractional saved-style comparisons exceed the existing original-GL limit.
A separately compiled control uses the exact HEAD upload member with current
unchanged surrounding code and reproduces the same four failures. All 28 native
saved-style images are pixel-identical between control and candidate. Keep this
pre-existing discrepancy open in ui-bugs; no tolerance is relaxed.

LLVM18 reports eleven exact unchanged HEAD sites and one new intentional
unused-return diagnostic on the successful cleanup-owner release. QImage already
retains the pointer passed through `.get()`; only after successful construction
does `.release()` disarm local RAII. Its returned pointer has no further consumer.
The explicit void cast documents intent, but the configured check still warns.
Independent review accepts this existing repository adoption idiom (also used
by CycleAutomation's stream-to-writer handoff); do not invent a branch or release
early to satisfy lint. This is one reviewed new diagnostic, not zero findings.

Final Debug/Release app and QuickTest builds, native exclusions and actual Main
isolated-pulse guards pass. The Release burst also passes and its captured Main
image is reviewed. The final threaded DPR1 run passes 1,288 assertions/10 cases;
the other basic DPR2 cases pass 559 assertions/9 cases, with the full
matrix's original-pixel failures preserved above. One Release pulse records
0.003086 ms for the O(1) retention handoff, with exactly one recipe, evaluation
and upload and unchanged allocations/palette. This supports the deleted-copy
contract, not a matched whole-frame speedup. Production is a 568-line renderer,
16-line private helper declaration and one appended observation kind; no V2
production change. Evidence:
`build/performance-sync-attribution/scalar-payload-retain-integration/verification.json`.

### Envelope marker appearance during preparation — verified bounded correction

The profiler identifies frequent marker-button binding reevaluation, and source
inspection establishes an actual applicability true/false/true sequence during
ordinary same-binding morph preparation. Existing owning marker facts persist,
but the Qt facade derives appearance from temporary input readiness. The shared
icon presenter dims inapplicable icons and suppresses their highlights. This is
not yet proof of a physically presented flicker frame or a timing saving.

Authority remains EnvelopeSelectionState's existing envelope/bound marker facts,
EnvelopeCurveModel::retainedDisplayCurrent for owning display validity, and the
unchanged domain marker receipt and settlement checks for input. Derive marker
appearance from those existing display facts instead of `m_valid`; no cached
eligibility bit, new interface, domain rule or coordinator is needed. The exact
deletion target is input-readiness gating of the marker painter. Capture and
commands must remain rejected while preparation is pending. O(1) facts only;
no marker evaluation, mesh copy, canonical preparation or new paint work.

The actual real-window RED fails the retained-appearance check on the first held
Blue update after delivering the complete gesture. The one-line facade change
now retains both controls' applicability, enabled state and checked painter facts
through two distinct updates and release. Synchronous invalidation callbacks
still observe invalid input, zero capture tokens and rejected old commands with
zero marker/preparation work. Diagnostic maps are explicitly detached before
comparing operation counts. These prove a stable UI state, not a census of
physically presented flicker frames or a measured latency saving.

Actual group and document replacement still disable obsolete controls and reject
the old token before posted preparation drains. Fresh flags follow the current
domain product; the legitimate non-envelope WavePitch group and null UI owner
remain unavailable. This is not fabricated MissingMesh coverage. Existing C++
retirement/retained-paint and original marker tests pass 2,082 assertions/6 cases.
The older retained-paint test now captures positive settled marker availability
and checks pending equality, while retaining all input, history and work guards.
Debug/Release new-window tests, the existing save/reload/stale-release workflow
and the DPR2 appearance sequence pass without diagnostics/skips. Both native
exclusions and builds pass; one production LLVM18 unit has zero findings. The
437-line facade gains no state, type, cache or interface. Its settled Main image
is reviewed. Evidence:
`build/performance-sync-attribution/envelope-marker-appearance-integration/verification.json`.

### Current Release visible waveform comparison — verified

Four sequential normal Release recordings alternate Qt/C1, then C1/Qt, using
MutedTrumpet at 1920×1016, DPR1, Time/PostFX and the unchanged physical Blue
driver: 360 injected moves over 18 seconds at 50 ms cadence. The Qt runnable is
from `b5c8ce49`; C1 remains the qualified original Release. No CPU/QML/Nsight
profiler, build, lint or owned offline analysis runs during these intervals.
Every owned app closes normally. Qt logs started audio output; C1's empty Release
log does not certify its current audio callback/device state.

The five-second FFV1 recorder pilot costs 95% of one core and misses a 128 ms
interval despite zero encoder drop/duplicate counts. It is rejected for paired
comparison. Raw BGR0 stream copy costs 14% of one core in the idle Qt pilot and
8–9% during the motion runs. Both apps' idle pilots have 300 identical RGB samples.
X server/compositor effects remain outside those resource counts; observer cost
is not zero. Each 26-second motion recording has 1,560 actual samples, 1,080 in
the held interval. Maximum sample gap is 22.187 ms; no resampling is used.

| Run | Exact interior changes/s | >2 channel steps across ≥1024 pixels/s |
|---|---:|---:|
| Qt first | 12.166 | 10.944 |
| C1 first | 9.500 | 8.944 |
| C1 second | 8.555 | 8.055 |
| Qt second | 12.278 | 11.000 |

The earlier Qt cadence disadvantage is not reproduced in this current recorded
workload. This does not establish input latency, an unrecorded speed ratio,
application FPS or full responsiveness parity. X11 timestamps precede image read;
pre/post scene guards are not continuous focus monitoring. Both mean and endpoint
clock mappings select the same 1,080 held samples, with offset spread at most
2.535 microseconds. Accepted values/coalescing are not equalized; C1 again ends
at its penultimate reported value. Idle stability does not prove absence of
redraw-dependent noise. Exact changes, threshold sensitivity, fixed spatial tiles,
raw videos, clocks and resources remain available. Original-size samples from
both recordings show the populated surfaces and retained authored lines.

Independent source/packet/JSON arithmetic accepts the calculation. Evidence:
`build/performance-sync-attribution/visible-muted-release-comparison/comparison.json`,
`report.md` and `independent-review/`. No production change or new recurring test
is introduced by this measurement. Return to the preserved visible E3 coordinate
work; retain the limitations above before claiming overall parity.

### Depth paint cache — verified bounded correction

The current Main Time/Spectrum depth items have measured sync work. A previously
prepared real Acidic1 rendering case also replaces nonempty owning depth products
while emitting identical commands/pixels, yet still repaints. That case alone
does not establish the current Muted Main context. Before a production guard,
reuse the existing test-only MorphFrameProbe owner-retention and ToolkitSyncProbe
streams for one untimed actual-Main 0.25→0.50 pulse. Retain Prepared and Frame
owners independently, require unchanged visibility/geometry/DPR, compare every
painted field, and preserve a forced-repaint pixel control. No new recorder,
production inspection API or schedule is needed.

Authority is the unchanged shared DepthLinePresentation projection and
DepthLineItem's literal painter: ordered primitive/positions/endpoint colours,
line width, point diameter, plus separate toolkit visibility/DPR. If the Main
witness proves redundancy, a Qt-only guard may retain the new Frame, projection
counters and notifications while skipping equal paint-cache reconstruction and
image invalidation. Changed commands, visibility, navigation, retirement and
native geometry/DPR work must still paint/clear. Equality work may scale with
this required local render product; it must not inspect mesh/document state or
prepare/copy canonical data. No domain math, GL/RHI material, lifecycle owner,
coordinator or backend parity project is added. Source timing remains the larger
open cost; a skipped paint is not an inferred whole-frame improvement.

The actual Muted Main witness now establishes the Time leaf: new Prepared/Frame
owners, 102 strokes/endpoints, exact paint fields, visibility, bounds and DPR,
and byte-identical isolated subtree pixels. It submits one base painted sync
before the guard and zero after. Spectrum's 108-stroke frame changes and retains
its one required sync. Separate forced-update streams produce one sync per leaf,
unchanged owners/projection/source counters and exact isolated/composite pixels
in both Debug and Release. The original and forced streams are detached before
grabs. Initial QML parse failures and an incorrect whole-window crop oracle are
preserved; the corrected witness uses the existing isolated `grabToImage` RGBA
hash and size. Whole-window crops include the changing waveform underneath.
The actual RED fails only the redundant Time sync assertion after every other
guard and both positive controls execute.

DepthLineItem now compares complete projected paint facts and separate model
visibility, retains the new owning Frame and all counters/notifications, and
skips only equal paint-cache reconstruction/image invalidation. Its source,
projection, raster rules, toolkit lifecycle and native DPR behavior stay with
their existing owners. Comparison is O(this local render product), with no mesh
or canonical-data inspection/copy. The one production cpp grows 198→220 lines;
there is no new production type, API or deletion target. The finite test-only
probe reuses its existing retention/Toolkit streams; it is 612cpp/99h.

The Acidic1 rendering regression's baseline has one failure among 371 assertions,
at `paintedCalls == 0`, with exact nonempty commands/pixels and a positive forced
paint. Its measured equality is now an explicit fixture precondition. The final
three-case depth rendering suite passes 7,556 assertions in each basic/threaded
DPR1/2 configuration, with existing original command references enabled. New
owners with changed visibility clear and restore the actual RHI image; forced
pixels remain exact. Existing navigation/lifecycle, Red scratch and normal/short
DPR2 point-size windows pass. Debug/Release builds and native exclusions pass;
one production LLVM18 unit has zero findings. Actual Main and restored/hidden
RHI images are reviewed. Evidence is
`build/performance-sync-attribution/depth-line-paint-integration/verification.json`.
This proves avoided redundant work; no new whole-frame latency/FPS saving or C1
speed ratio is inferred. Continue the larger measured Source/graph paint work.

### Scalar render preparation: bounded implementation design

Authority remains `ScalarSurfaceMaterialEvaluator::createHeightScales`, invoked
by C1's `GLScalarSurfaceRenderer::uploadTexture`. Qt will invoke the unchanged
shared `ScalarSurfacePresentation::prepare` from its texture commit hook, after
scenegraph synchronization. GUI orchestration will publish an immutable scalar
recipe retaining an aliasing shared owner of the existing canonical Time samples,
dimensions, saved material, value scale/offset and domain extent. No samples are
copied to construct that recipe. Shared quad/sampling projection reads the same
metadata and retains the recipe; it does not evaluate heights. The eager owning
`Prepared` result remains a render-private numeric product, never fake empty
heights or a lazy GUI accessor.

The RHI material's sync step retains the latest owning frame and ensures native
texture storage. Its texture commit performs the one evaluator call and packed
byte copy for changed recipe identity, then enqueues upload. Navigation reuses
that identity; unchanged height textures do not evaluate or upload again. Context
recreation may evaluate/upload once for the recreated native resource. Destruction
or rebinding must retain the pending recipe independently of GUI source lifetime.
Basic render-loop correctness remains required; only the threaded loop offers
GUI/render overlap. There is no worker, extra coordinator, queued DSP preparation,
copied material algorithm, borrowed engine access on render, or changed detail.

Deletion targets are GUI height evaluation, eager height ownership in
`ScalarSurfaceSource`/Frame, and packed payload copying during item synchronization.
Model counters will name retained recipes/values; render atomics will count actual
height preparations/values. Existing observation spans must distinguish cheap
GUI recipe creation from render evaluation and must not label evaluation as byte
copy. Preserve captured round/frame identity; do not add a recorder framework.

Baseline production sizes: shared presentation 130cpp/92h, WaveformSurfaceModel
344cpp/103h, ScalarSurfaceItem 501cpp/78h, ScalarSurfaceSource 25h. Policy owners
remain the material evaluator (math), shared presentation (numeric metadata and
projection), existing graphic completion (canonical publication), model (owning
recipe selection), and Qt material/texture (render-resource lifetime). Required
proof: all saved styles against original GL, owning/coalesced publication and
retirement, navigation without re-evaluation/uploads, actual threaded evaluation
after synchronization, existing native boundary checks, then fresh Release stock
profiles and isolated timing with truthful changed phase boundaries. Do not claim
latency parity from removed GUI work alone.

### Verified scalar render handoff; whole-frame latency remains open

The bounded recipe transfer is implemented. GUI retains the canonical immutable
sample vector through an aliasing shared owner; it selects material and projects
the original numeric metadata. Texture commit invokes the unchanged eager
preparer and copies its packed bytes after scenegraph synchronization. No worker,
second coordinator, DSP pass, mutable cross-thread cache or new shader is added.
The old GUI height getter/frame path is deleted. Model counters now count recipes;
render atomics count actual height calls/values. `ScalarRecipe` and `Scalar`
observation phases distinguish their actual work and locations.

Fresh actual Release sampling on the same 18-second physical workload confirms
all **438/438** evaluator samples below texture commit/render preparation, and
none below GUI completion or scenegraph sync. Before, all 365 samples occurred
inside GUI completion. Recognized GUI refresh samples partition as 871 Source +
5 cohort + 30 other = 906, versus 840 + 373 + 37 = 1,250 before. Total process
samples increase from 2,407 to 3,048; neither total nor named subset counts are
calls, complete thread CPU, throughput or physical latency. Independent analysis
retains incomplete stacks and the actual input/context qualifications.

Five valid isolated MutedTrumpet 641×1024/Time/PostFX/live-idle-audio pulses each
retain exact owning packet, stage order, one upload, one evaluation and resource
guards. Median GUI drain falls **97.505→64.350 ms**; Source is 57.733→59.365 ms.
Recipe capture takes 0.0023 ms; actual evaluation now takes 40.113 ms on render,
versus the former GUI scalar span's 32.722 ms. The isolated upload-associated-swap
median is **140.328→147.214 ms**, with ranges 120.941–142.576 and 124.694–150.934.
This demonstrates reduced GUI blocking, not a whole-frame latency improvement or
a C1 speed ratio. Keep the original responsiveness report open.

Shared presentation passes 4,302 assertions/5 cases; affected model coverage is
40 cases (two initial optional references skipped), then 18 sealed original/
morph cases pass 8,941 assertions with no skips. The completion/surface/morph
regression passes 227,069/25. Original scalar pixels, ownership, navigation and
pending-recorder/GUI handoff pass all nine cases in basic/threaded DPR1, including
Release. The pending-render test proves GUI publication can proceed while the old
owning recipe remains retained and before its evaluator starts. Both builds and
native presentation exclusions pass; LLVM18 has zero new findings and 14 exact
unchanged HEAD sites. Final renderer bytes match the originally qualified lint
input after reverting the ineffective diagonal experiment.

Expanded DPR2 coverage retains one open fractional original-pixel comparison:
four styles differ by at most 5–6 channel steps on one physical row. Both loops
reproduce it; a changed diagonal does not resolve it and is reverted. The strict
two-step bound remains unchanged. All other DPR2 cases pass. A separate clipping
oracle now converts logical sample points to actual physical DPR coordinates.
The material-window test also now awaits the changed upload rather than allowing
an earlier queued swap to satisfy its wait. Its initial failure is preserved;
the corrected full normal/minimum fixture passes. These qualifications remain in
ui-bugs and the evidence manifest; full rendering/latency parity is not closed.

Offline final review bounds that fractional difference more precisely: the four
998×784 images have 292, 13, 297 and 136 pixels over two channel steps, all on
physical row 369 (at most 0.038% of an image). The saved diagonal control's entire
fractional native/reference image set is pixel-identical across its two native
triangulations; all payload-control images are also unchanged. Flat style 3
still differs, excluding relief as the sole cause. Actual clip/UV/sample values
were not captured, so an exact coordinate correction is not established.
See `build/qt-scalar-fractional-closure-review/review.md`, its source/image hashes
and original-resolution 25×25 crops. The root visual review finds this a minor
localized rendering deviation within the approximate 95–98% visual goal for
this fixture. It does not convert the four strict tests to passes, score the
whole application, or close hardware latency. Keep the two-step guard intact;
no speculative shader change or repeated matrix is required for product closure.

After sizes are shared presentation 163cpp/111h, WaveformSurfaceModel 346cpp/103h,
ScalarSurfaceItem 542cpp/82h and ScalarSurfaceSource 25h. Eight production files
retain the responsibilities above; most test churn replaces eager-height identities
with recipes and makes numeric evaluation explicit at the test oracle. There are
no new per-sample math loops. Evidence:
`build/performance-sync-attribution/scalar-render-preparation-integration/`,
`stock-muted-after-01/independent-analysis/` and its actual raw profile/captures.

The post-change profile identifies SurfaceOverlayItem and Spectrum2D painted
layers as the largest named sync paint contributors (132/285 sampled sync stacks),
without proving unchanged commands or per-update cost. Separately, the processed
2D context difference has a concrete source lead: C1 selects by actual transport
progress, while native selects restored primary morph position. Resolve that
ordinary-load/transport context before claiming a matched 2D comparison. Continue
measured responsiveness work; text/E3 semantics and the DepthLine guard remain
paused.

### Bounded transport display selection

Status: scoped display-selection boundary verified; matched whole-frame
responsiveness remains open.
C1 Waveform2D and Spectrum2D select processed columns from
`PlaybackPanel::getProgress()` / shared `CycleTransport::progress()`. Native's
baseline used the restored primary morph value. Those are separate states;
authored curves must continue to use their original morph facts. Existing
transport fixtures explicitly align the two, so they do not prove ordinary load.
Extend the original PlaybackPanel fixture without its optional alignment, using
real FileManager loads, retained nonzero progress, axis restore and two actual
primary/Blue pointer updates. Preserve observed failures; never force Time0.

The first real FileManager observations confirm 0 and nonzero 0.37 retained across
Muted loads while authored Time restores to 0.80100894. The later Red acceptance
after repeated replacement crashes in the original Phase rasterizer path; GDB
and the partially observed sequence are preserved in ui-bugs. Do not repair or
force-bind that backend to finish this frontend gate. Characterize quiet load
scalars in independent fresh compositions and normal pointer policy in the
existing correctly prepared fixture, with distinct evidence names; this does
not certify that the failing post-replacement input chain is safe. The fresh
original cases pass 131 assertions in two cases: initial progress 0, public
progress 0.370000005 and accepted Red progress 0.315984994 survive an ordinary
Muted load restoring Time to 0.80100894. A separately prepared Muted fixture
passes primary down/two moves/up and Blue down/two moves/up without extra primary
canonical work. Native's unchanged production fails eight checks in one case:
both quiet contexts instead report progress 0.80100894 and select the wrong
processed waveform values/alpha and spectrum column. The other 46 assertions
pass, including restored authored state and owning products. Evidence is
`transport-display-selection-integration/{original-fresh-scopes,native-load-red}`.

The adapter binds a quiet optional-float reader after construction to
the existing native PlaybackModel HostState via weak ownership and QObject
lifetime. It reads the real shared core, not the later Qt snapshot, once into
the existing completed graphics round. Both processed consumers use that copied
fact. Binding/retirement uses the existing authored completion queue, never a
canonical request or progress setter. No second transport, callback registry,
epoch, DSP algorithm or morph-derived fallback is introduced. Provider object
destruction clears processed products while independent canonical/authored owners
remain. Ordinary transport stop/loading does not remove the reader.
Ordinary document loading retains the shared core's progress; it no longer calls
`setXAndUpdate` merely to reflect restored authored morph state.

WaveformProcessedModel reuses the existing Source prepare/publish handoff,
replacing its separate latest-columns/morph read and global-idle retry. Local
waterfall/settings updates retain existing shared builders and required local
history cost. Exact owning notices fence nested publication like the neighboring
models; no new coordinator is needed. Capture/binding is O(1); selection and
current-column interpolation/copy retain C1's required local cost. Add no mesh,
document or canonical sample-matrix copy, serialization or extra grid preparation.
The existing GraphicCompletion owns a separate prepared certificate: its
`current` receipt still admits in-flight callbacks, while `completed()` becomes
available only after both Source/Decoration phases finish. Invalidation and
retirement clear both; outer preparation cannot overwrite a nested completed
successor. Local metadata may reuse a certified round while a successor is
queued, and requests the existing queue while preparation is in flight.
WaveformSurface's constructor queue follows the same missing-certificate guard;
provider destruction still clears its products. No consumer owns a second
last-published-round eligibility policy.

Production scope is existing completion/coordinator, playback and two processed
facades. Baselines: GraphicProductsModel 655cpp, PlaybackModel 427cpp,
WaveformProcessedModel 207cpp, Spectrum2DModel 695cpp. Delete the two morph-derived
processed selectors and the waveform's global-settlement publication path.
Required proof includes original ordinary-load observations, real transport
fixture composition, two primary/Blue updates, first owning cohort before idle,
provider absence/replacement/destruction, independent numeric arrays and unchanged
canonical/copy/history counters. The boundary design is at
`build/performance-sync-attribution/transport-display-selection-candidate/native-design/`;
original test candidate is adjacent. Keep this tied to the matched comparison;
text/E3 work and GPU paint changes remain outside this gate.

The implemented boundary passes 56 focused model cases / 423,885 assertions with
the existing original Playback and Spectrum-hover references enabled, without
skips or diagnostics. Native ordinary loads now retain exactly 0, 0.370000005 and
0.315984994 in the three original contexts while authored Time remains
0.80100894; selected waveform/alpha and spectral columns match their independent
original recipes. Another 13 completion cases pass 13,850 assertions, including
processed curves visible to the first canonical observer through two queued
Blue successors, real provider replacement/destruction and a missing provider.
The prior completion body fails five of 24 checks in the new nested certificate
case; the final body is restored byte-exact and the complete cohort suite passes.
Binding/retirement retains canonical owners and exact upstream work counts.

Actual processed-window workflows pass seven reported checks. Playback has six
passes and one explicitly opt-in audio skip; the opt-in Release case separately
passes three checks with finite nonzero live output and scoped transport keys.
Its first run read the keyboard snapshot before the existing MIDI poll; the
assertion now awaits the actual note-off snapshot, as the later same-case checks
already do. No playback implementation was changed for that test observation.
The first Spectrum window run has eight passes and one hover-console failure,
also reproduced with the previous Release binary. Actual Main screenshots show
the test's `(2, 2)` exit enters Playback and correctly publishes that control's
hint. Exiting instead through the noninteractive console, with an outside-plot
geometry guard and unchanged strict readout/pixel assertions, passes all nine
reported checks. The failed receipts and classification remain in ui-bugs.

Debug app/model/QuickTest and Release app/QuickTest builds pass with stable
source/SDK inputs. Both native-presentation exclusions pass. Six touched C++
translation units pass LLVM18 with zero new findings and five exact unchanged
HEAD sites. Production is nine existing paths, +165/-46; maximum cpp/header
sizes are 694/189 lines. The completion owner gains one prepared certificate;
the largest growth is 38 lines in the processed facade. Review finds no copied
domain math, new coordinator, type switch or scalar hot-loop math. Evidence:
`build/performance-sync-attribution/transport-display-selection-integration/`.
This closes the identified ordinary-load display discrepancy. It supplies no
new latency/FPS result; continue the existing matched profilers and concrete
Surface/Spectrum paint attribution before considering further rendering work.

Text and E3-coordinate candidates remain unfinished in the working tree. Current
Release app/C1 and QuickTest builds completed with stable source inputs. A fresh
Acidic1 1920×1016/Time/PostFX/493-wide native fast-drag run advances prepared
height products roughly every 30–35 ms and upload-associated swaps every 30–50 ms.
The previous few-FPS scalar starvation is not reproduced in this short current
run. Five isolated held pulses retain all original CPU20/scalar6, context and
resource guards: source preparation median 17.848 ms (13.953–30.270), whole sync
11.043 ms (9.886–11.762), input to new-upload-associated swap 60.697 ms
(43.416–61.914). This is a new baseline, not a historical speedup, physical latency
or C1 ratio. Existing C1 component-pointer drags complete, but their extra IPC
inspections and generic render counts do not establish matching fresh-frame FPS.
Evidence: `build/performance-sync-attribution/empty-curve-tags-integration/`
`responsiveness-current-baseline.json` and `responsiveness-current-drag`;
`build/performance-sync-attribution/responsiveness-c1-current-drag`.

SurfaceOverlayModel now adopts certified Wave/Spectrum mesh and point products
in the existing Decoration phase, after each corresponding raw Source receipt.
Display no longer waits for global queue idleness; new input still does. Original
SurfaceAuthoring algorithms, local metadata and retirement handling remain. There
is no new epoch, DSP preparation, interaction algorithm or coordinator. The four
production files remain orchestration (SurfaceOverlayModel 470cpp/131h; producer
headers 136/182 lines). Refactor, style, size and hot-loop checks are complete.

The three-successor regression fails before the change (47 of 122 assertions)
and passes afterward, proving per-round owning point/path adoption, one slice per
round, no extra idle preparation, no mesh copy/serialization and withheld input.
The relevant 25-case surface/completion/morph regression passes 227,069 assertions,
including sealed C1 final numeric comparisons. Original GL coverage passes 86
assertions. Actual Main Release shows both authoring owners installed at every
observed columns publication (4 and 8 coalesced rounds); the before run showed
both one round behind at that boundary (4 and 6 rounds), then catching up at idle.
These differing coalesced counts are not a rate comparison. They prove corrected
adoption order, not a scalar-latency improvement or persistent starvation.

Actual surface interaction passes 19 reported checks; morph lifecycle passes six.
The first captured surface run had one minimum Magnitude priming-click failure
before dragging (selected 0 versus 1); the unchanged focused row and complete
no-capture rerun pass. Cause remains open in ui-bugs; the failed run and all 122
images remain preserved. Debug/Release app and QuickTest builds and both native
exclusions pass. LLVM18 reports zero new sites and two unchanged recursion sites
reproduced from exact HEAD. Five post-change isolated pulses retain CPU20/scalar6
and resource/context guards: source median 29.848 ms (13.663–32.282), sync 10.205 ms
(9.957–10.468), upload-associated swap 63.470 ms (43.756–72.926). Overlapping,
variable source/timing distributions establish no overall speedup or C1 ratio.
Evidence: `build/performance-sync-attribution/surface-overlay-completion-integration/`
`verification.json`. Continue responsiveness work; the next small intervention
removes Release-only diagnostic sample scans from the shared VisualDsp helpers,
with Debug diagnostics and all numeric algorithms unchanged.

## Verified Release diagnostic-scan cleanup

VisualDsp's two NaN reporting helpers previously scanned complete columns even
when DBG/jassert were compiled out. Their five external callers discard the
return value. The existing bodies now remain literal under JUCE_DEBUG; Release
returns false without diagnostic traversal or label allocation. Header/callers,
DSP math, sample data and publication are unchanged. One cpp grows from 500 to 510 lines;
the 205-line header is unchanged. Actual Release object code contains only return-false
instructions in both helpers, with no loops, calls or sample reads. Existing
trivial per-column caller overhead may remain. The 493×512/493×169 full FFT recipe
avoids a source-derived 1,092,981 comparisons; this is a work-count claim.

Existing preparation contracts pass in Debug (1,037 assertions/3 cases) and Release
(1,009/3); sealed morph numeric/lifecycle comparisons pass 3,307/7. Release actual
Main fast drags pass four reported checks. Both application profiles, original
Release Cycle and shared test targets build; native exclusions pass both profiles.
LLVM has zero new findings and 22 exact unchanged baseline sites. The preserved
baseline wrapper initially retained the old unit's hardcoded two-site total; separate
qualification rechecks all 22 matched diagnostics without changing source or
suppressing warnings. The first preparation invocation used the wrong test binary
and ran zero cases; the correct shared binary supplies the two actual passes.

Five identical isolated pulses remain within all CPU20/scalar6/resource guards.
Before/after upload-associated-swap medians are 63.470/64.952 ms; ranges are
43.756–72.926/43.033–66.807. Source medians 29.848/32.304 ms have wide overlapping
ranges. These samples show no latency benefit; do not turn removed diagnostic
work into a speedup claim. Evidence/design/style/checklist is under
`build/performance-sync-attribution/release-nan-scan-integration/verification.json`.

## Actual audio and transport reproduction context

Earlier timing probes used the real Main/engine with audio output stopped;
shipping main.cpp starts output after accepted preset load. Fresh artifact-only
probe variants invoke that existing startOutput route before measurement and
require advancing real callbacks. At 44.1 kHz/512 frames through PulseAudio/ALSA, both
idle output and a real transport-driven active voice pass each short two-cadence
drag (four reported checks each). Playing progress/callbacks advance normally;
fresh scalar products remain about 30–37 ms apart during held movements. These
short runs do not reproduce the historical few-FPS starvation, and neither is a
matched C1 FPS or physical-latency claim. Do not apply isolated one-round timing
attribution to the playing run's extra timer rounds. See `live-audio-first-drag`,
`playing-first-drag`, their exact fixture manifests and `playing-drag-summary.json`.
Continue the remaining repaint/latency work; establish actual equal nonempty
paint commands before skipping further backing-image submissions.

## Active nonempty depth-line paint invalidation

Actual Acidic1 Blue 0.25→0.50 at width 493 produces distinct owning raw/columns,
Prepared and projected Frame products, with 36 strokes/36 endpoints. All emitted
Frame fields and both 2,486-ink-pixel hardware-RHI images are exactly equal.
Current native code still performs one backing-image sync. The focused diagnostic
fails that sole skip assertion (376/377 pass); forced paint performs one positive
sync and yields exactly the same pixels. This is real nonempty Source evidence,
not an assumed unchanged enum/owner/generation or an audio/physical-latency result.

DepthLinePresentation owns ordered strokes/positions/colors/endpoints/width and
diameter; Qt owns its backing image and toolkit lifecycle. Compare these literal
emitted fields before dirtying that image. Always adopt the new owning Frame and
preserve source reads, projections and frameChanged. Rebuild native paint caches
and request update only if commands or visibility changed. Keep original paint,
null clearing, reentrant source guards and Qt geometry/DPR/node invalidation.
Comparison is O(emitted primitives), bounded by existing projection/paint work;
no DSP, source samples, topology or source-admission policy is added or copied.
Require changed-command, hide/show, clear/rebind, forced-paint and two-scale/two-loop
controls plus actual Main leaf activity before making a work-saving claim. Any
latency claim needs a separate matched current Release cohort. Candidate/evidence:
`build/performance-sync-attribution/depth-line-equality-{candidate,integration}`.
User is currently reviewing Release f06af0d1 on Acidic1; no builds or automated UI
runs will interfere. Production implementation remains artifact-only pending that
review's completion.

## Current Release synchronization attribution

The fresh `release-initialized` cohort passes one untimed observer lifecycle check
and five independent exact held Blue 0.25→0.50 pulses in actual Release Main:
six invocations, 18 Qt results, zero failures/skips. All 18 isolated association
guards and strict backend checks pass. The 2,233 source/configuration/binary inputs
remain identical after every invocation. Context is Acidic1, 1920×1016, DPR 1,
Time/PostFX, width 493, one disabled grouped Unison voice, NVIDIA GTX 1080 Ti/OpenGL
4.6 compatibility, threaded loop, swap interval 1 and one sample. Each pulse
prepares 252,416 height samples and submits one 4,038,656-byte RGBA32F upload,
with one geometry upload and no texture allocation or palette upload.

| Shared-clock observation | Median ms | Range ms |
| --- | --- | --- |
| Input callback | 2.303 | 1.303–2.439 |
| Input to observed height publication | 34.153 | 29.201–36.592 |
| Callback return to observed height | 31.713 | 27.897–34.316 |
| Matching whole scene-graph synchronization | 12.048 | 11.811–12.621 |
| Synchronization end to upload-associated swap | 15.057 | 14.486–22.367 |
| Input to new-upload direct swap | 63.331 | 59.620–64.020 |

No recorded synchronization interval overlaps the input/callback-return to
observed-height span in any of the five samples; the matching synchronization
begins after height observation. This excludes observed whole-sync occupancy
from that 31.713 ms median pre-height interval in this controlled pulse. It does
not measure DSP compute time: scheduling, canonical/source work, model preparation
and GUI observation remain unresolved. Whole-sync duration covers every scene-graph
item, not the individual 4 MB copy. The direct swap follows upload submission;
it does not certify GPU completion, physical presentation, sustained fresh FPS
or a C1 ratio.

The completed Release build 22141 compiled the 528e7dcb working tree with the final
Console and frozen probe sources; their exact hashes are in the selected
[build provenance](../../build/performance-sync-attribution/parent-build-provenance-current.json).
Measurement followed Console commit 9e12b79e. Source-to-binary provenance is the
completed build receipt, not runtime hash equality or the later HEAD alone.
Generated version 1.9.0.4811 remains qualified; no SHA-only rebuild or version
override occurred. Release exports no compile DB; actual generated recipes/flags/
link/configuration files are hashed. Observer, GUI callback and backend diagnostic
overhead remains in this timing cohort, with no subtraction.

The earlier `release-first` cohort remains separate: its
[receipt](../../build/performance-sync-attribution/release-first-review.json),
[individual results](../../build/performance-sync-attribution/release-first/summary.json)
and [exact archived tools](../../build/performance-sync-attribution/release-first/tools/archive-review.json)
are preserved. Neither a comparison between these cohorts nor the font/style
changes establishes an optimization speedup. Earlier 0.22→0.54/basic/default
distributions also remain separate.

Current evidence: [six-run receipt](../../build/performance-sync-attribution/release-initialized-review.json),
[individual samples and intervals](../../build/performance-sync-attribution/release-initialized/summary.json)
and [readable summary](../../build/performance-sync-attribution/release-initialized/summary.md).

## Bounded CPU attribution — verified

One lifecycle and five fresh Release pulses pass, with unchanged source, recipe
and binary windows. Each pulse has exactly twenty accepted CPU rows, independently
revalidated from raw timestamps. Evidence:
`build/performance-sync-attribution/release-cpu-spans/cpu-attribution/summary.json`.

| Inclusive CPU span | Median ms | Range ms |
| --- | ---: | ---: |
| Source preparation | 28.879 | 23.473–32.149 |
| Time stage | 8.108 | 4.513–9.142 |
| FFT stage | 14.156 | 12.829–16.018 |
| FX stage | 5.306 | 4.983–5.530 |
| Quiet cohort | 1.490 | 1.399–1.953 |
| Scalar heights | 1.302 | 1.219–1.774 |
| Publication | 2.128 | 2.124–2.401 |

Stage spans are inside Source; Scalar is inside Cohort. Do not sum nested rows.
Queue delivery is 2.002 ms median; Time/frequency captures are 0.118/0.049 ms.
Lock-acquisition intervals are below 0.002 ms including observation overhead.
The remaining whole scenegraph synchronization is 12.407 ms median, followed by
14.580 ms to the swap callback. Input→new-upload-associated swap is 64.094 ms in
this instrumented cohort. No optimization, C1 ratio, continuous-drag FPS or physical
screen latency is established. The next bounded measurement is the actual scalar
RHI copy/projection/enqueue seam inside synchronization, not more subscriber timing.

Three focused tests pass 638 assertions over exact products/counts and recorder
retirement; 38 relevant publication/surface regressions pass 16,674 assertions.
Debug model/QuickTest/app and Release QuickTest/app build. LLVM18 reproduces
24 old diagnostics and zero new findings with unchanged exact baseline inputs.
Recorder scope and rejected-ambiguity policy remain below.
Waveform's quiet `prepareScalar` runs inside `GraphicCompletion::prepare` before
`columnsChanged`, so GUI signal differences cannot time that preparation.
Existing source/restoration/stage/capture calls remain authoritative; native
coordinator scopes observe queue delivery, detail, source, whole quiet cohort and
publication. The shared `VisualDsp::prepareStage` accepts an optional observation
handle; original callers retain its empty default. No numeric algorithm, lock,
callback order, detail policy, scheduler or completed-round DTO changes.

The toolkit-neutral recorder owns a fixed 512-row POD buffer and shares the existing
MorphFrameProbe steady-clock anchor. Scopes retain only recorder ownership and
their reserved cell, never the originating model. Append/completion allocate
nothing, invoke no observer and acquire no engine lock. Work scales with actual
instrumented calls, never samples, bins or pixels. Setup/detach and snapshots are
outside measurement. Input ordinal and actual morph/load/width/stage/axis facts
are observations, not guessed completed-content revisions.

The first accepted measurement is deliberately one isolated held Blue 0.25→0.50
pulse in the existing Acidic1/Time/PostFX/width 493 Release recipe. Keep every prior
input/resource/prepared-upload/backend guard. Require exactly 20 complete CPU rows:
one queue/drain/detail/source/canonical/restore/cohort/scalar/publication and each
acquire/capture, plus four ordered stage 0–3 rows with actual detailMask 0. Require
equal actual context, expected parent containment and disjoint ordered siblings,
input return before drain and drain end before matched new-upload synchronization.
Scalar's actual callback Round facts must match the sole source context. Any
extra, reentrant, retired, unfinished or ambiguous sequence rejects attribution.
This supports only bounded isolated source/cohort timing, not general round mapping.

Report inclusive spans without double-counting parents/children. Entry-to-acquire
includes surrounding observation/control overhead; it is not pure mutex wait.
RHI spans, subscriber labels and general identity machinery are deferred until a
measured residual justifies them. No source copies, forced queued work, extra
coordinator/readiness epoch or GPU-completion claim. C1's separate FX-lock content
receipt, fresh-frame FPS and matched C1/Qt ratio remain open. Design/evidence work:
[CPU observation candidate](../../build/performance-sync-attribution/candidate/review.md)
and [strict isolated acceptance](../../build/performance-sync-attribution/candidate-isolated-association.md).

## Active bounded render attribution

The Quality settings and read-only E3 visuals are now committed. Resume the next
measured seam: scalar GUI projection/publication, actual item synchronization,
material publication, packed-height QByteArray construction and upload enqueue.
Keep the original fixed-capacity recorder/clock and old CPU twenty-row selector
unchanged; append six render phase labels only. The authoritative implementation
is ScalarSurfaceItem's existing shared preparation/projection, material ownership
and texture pending/upload path. Observe those exact operations; do not change
numeric algorithms, source admission, scheduling, allocation or texture policy.

GUI captures actual Prepared/Frame identities and the existing projection ordinal.
Synchronization copies the recorder and POD context while GUI execution is blocked;
material/pending bytes retain that copied context and do not read QObject/model
state on the render thread. Packet context retains no Frame/Prepared/sample owner.
Explicit GUI observer detach remains required before item/window teardown. The
lifecycle gate must exercise an old pending packet after detach/reattach through
real beforeRendering ordering in both basic and threaded loops, not a private
packet test seam. Preserve a failed public-order precondition as evidence.

Require one diagnostic pulse, then five independent fresh Release invocations
with the same Acidic1/Time/PostFX/width 493/Blue 0.25→0.50 recipe and strict backend,
resource, original CPU20 and new exact-six-render-row guards. Preserve historical
cohorts unchanged. A small sibling driver/report adapter may reuse their validators;
this fresh binary cannot retrospectively decompose the old 12.407ms median or
establish a speedup. Compute residuals per invocation before aggregation: Material
contains PayloadCopy, ItemSync contains Material. If enqueue is inside whole sync,
subtract it from the outside-item remainder before separately reporting it; if
after sync, it cannot explain synchronization. Reject negative, straddling,
unfinished or ambiguous rows. GPU completion/scanout/FPS/C1 ratio remain open.

Candidate SHA256 `9b2816b659edbe9ecf69d99400591a825887f34de44a1628b3bf9e6740a37351`
passes read-only apply/whitespace checks and exact old-selector/CPU20 body audits.
No source or runtime verification is implied by that static review. Apply only
its seven owned paths, then build, run focused lifecycle/exact-product tests and
measure under the exclusive idle runtime lease. Evidence and peer review:
`build/performance-sync-attribution/render-candidate/final-static-review.md`.
Current bounded verification: the three recorder/pending-packet cases pass 255
assertions in each of the actual basic and threaded render loops, with unchanged
pixels/uploads/allocation and honest old/new pending recorder ownership. Five
existing uninstrumented lifecycle/cache/interpolation/clip cases pass 186
assertions. Source/runnable windows remain stable and there are no JUCE assertion
diagnostics. The initial lifecycle invocation ran no test because its completed-
target precondition preceded the link; the subsequent two-loop run is the proof.
LLVM18's scalar TU has eleven exact unchanged baseline diagnostics and zero new
sites. Production sizes are 501cpp/78h plus the 125-line recorder declaration;
no sample/bin/pixel-loop math or domain type branch is added. Debug app/model/render/probe and Release app/probe targets complete. Six focused CPU/height model
cases pass 1,035 assertions; actual Debug Main passes its new packet guard with
three Qt checks (compiler active, excluded from latency). Native presentation
exclusion passes both profiles.

One idle diagnostic and then one untimed lifecycle plus five fresh Release pulses
pass every old CPU20, resource/backend/association guard and the new exact six-row
render contract. All 2,287-input source/recipe/binary closures remain identical.
The independent reviewer recomputes every raw integer-nanosecond residual without
importing the producer validator; each decomposition closes exactly. Normal
CMake metadata is 1.9.0.4819. Source-to-binary provenance:
`build/performance-sync-attribution/parent-build-provenance-render.json`.

| Fresh render observation | Median ms | Range ms |
| --- | ---: | ---: |
| Whole synchronization | 12.366873 | 12.086599–12.547780 |
| Scalar item synchronization | 0.379429 | 0.365505–0.383214 |
| Packed-height copy (inside item/material) | 0.370238 | 0.356094–0.374219 |
| Material outside copy | 0.003255 | 0.002772–0.003364 |
| Item outside material | 0.006156 | 0.005643–0.007028 |
| Other synchronization | 11.983659 | 11.705207–12.176656 |
| Upload enqueue, after synchronization | 0.001219 | 0.001102–0.001502 |

Enqueue is after synchronization in all five invocations. Every individual
nonoverlapping decomposition closes; aggregate medians need not add exactly.
Source preparation is 33.538311ms and input→upload-associated swap 68.483602ms in
this fresh instrumented cohort. These are not a comparison with the older
source/whole-task distribution. No speedup, C1 ratio, GPU completion or physical
presentation is established. Retain the required owning copy: its measured cost
cannot explain the approximately 12ms residual, and borrowing bytes would change
pending-upload lifetime without a justified benefit.

Evidence: `release-render-diagnostic` and `release-render-spans` under the same
performance root; independent arithmetic and the next seam are in
`render-candidate/other-sync-{raw-review.json,next.md}`. The old selector/CPU20
bodies remain byte-exact and all historical cohorts/tools are untouched. The
small sibling report adapter passes eleven pure Python guards, including actual
Debug raw rows; it is artifact-only and frozen in the measurement closure.

Two external GDB attempts to enable stock Qt profiling fail symbol resolution
before running the GUI; their logs are preserved. A separate two-line SDK
QT_QML_DEBUG preload successfully enables the stock profiler for one process,
with no project source/build/flag changes. App and profiler exit zero and save
`render-candidate/qml-profiler-preload/trace.qtd`. It provides aggregate
SceneGraph events, not per-leaf paint attribution, and is excluded from the plain
timing cohort. No cause is inferred from that diagnostic alone.

The capped passive debugger census is complete. Its accepted second run observes
one paired selected sync with33 painted base calls/33 nested painter calls,
two Column calls and one Scalar call. A first run is rejected for debugger return
hook bookkeeping and preserved. Counts establish participants, not duration.

## Verified bounded toolkit synchronization attribution

The next slice observes those actual graph-painted leaves and Column updates.
Qt 6.5.3 QQuickPaintedItem::updatePaintNode, each unchanged concrete paint override
and ColumnSurfaceItem's existing retained-geometry body are authoritative. A
small ObservedPaintedItem forwarding base adds only an optional recorder scope;
Column adds the same copied handle/scope. No new renderer, copied paint algorithm,
shader, projection, resource/upload policy or scheduling decision is introduced.
One scope isO(1); original pixel/stroke/vertex complexity is unchanged. GUI writes
handles outside sync; render copies POD/recorder while GUI is blocked and reads
no new QObject/model/source state. No extra product/sample owner is retained.

A concrete test-only ToolkitSyncProbe walks actual visual children once before
the pulse, records class/item/path/window/bounds, then rechecks identity and
bounds at explicit detachment before window teardown. No observer forces update.
Reuse the512-row recorder/clock and append two labels only. The old CPU20/scalar6
selector/exporters/validators remain byte-exact; a new opt-in selector invokes
the unchanged held pulse. Timed graph leaves match the accepted census's26 graph
painted calls plus two Column calls. Other controls/Qt remain explicit residual.

Require basic/threaded real-window pixel/count/ownership/retirement parity before
measurement, fresh completed Debug/Release build provenance, then one diagnostic
pulse before five new Release pulses. Validate same actual leaf identities,
complete unique containment and per-invocation interval unions; never add nested
inclusive totals or subtract medians. Keep all backend/CPU20/scalar6/input guards.
Candidate: `render-candidate/toolkit-candidate/toolkit-sync.patch`, SHA256
cbfd6a5bcdd9bf7a265aeccc4db3da1f38054e7684a8dd809fcd8b3b445cc094.
The two new real-window noninterference/retirement cases pass161assertions in
each basic/threaded RHI loop. The four adapter guards pass. Thirteen existing
renderer/ownership/coverage cases pass3,105assertions with explicit original
references. Actual Main navigation/authoring/empty recovery and Guide-tag
channels pass ten reported Qt checks. Both builds and native app exclusions
pass. LLVM18 checks eight production TUs: three exact old sites and no new
findings; all dependency windows are stable.

The diagnostic and five fresh Release pulses pass every old CPU20/scalar6,
backend/resource/association check plus28 unique toolkit leaves among44 stable
GUI targets. All source/build/binary closures remain unchanged during these runs.
Independent raw endpoint-sweep arithmetic agrees for every invocation.

| Disjoint synchronization component | Median ms | Range ms |
| --- | ---: | ---: |
| Scalar item |2.035988 |0.372900–2.391319 |
| Column outside scalar |0.467165 |0.458282–0.488938 |
| Painted outside scalar/Column |10.210339 |9.726383–10.417287 |
| Other synchronization |1.117711 |1.005647–1.205556 |

Whole synchronization is13.240157ms median. Individual components close exactly;
aggregate medians are not additive. Spectrum's three painted passes total
3.684097ms inclusive median; its first pass is2.142910ms, scale leaf0.962186ms,
and after-tail leaf0.549022ms. Scalar payload copy varies0.364365–2.382223ms in
this fresh cohort with no assigned cause. Enqueue remains after sync in allfive,
about0.0011ms. These are observations with overhead, not an optimization,
C1 ratio, fresh FPS, GPU completion or physical presentation claim.

Evidence: `build/performance-sync-attribution/release-toolkit-{diagnostic,spans}`,
`parent-build-provenance-toolkit.json`, and
`render-candidate/toolkit-candidate/{raw-review.json,verification.json}`. The
source-test pruning afterward changes no app production body; preserve the
recorded pre/post runtime closure and its generated1.9.0.4824 qualification.
Next prove which Spectrum scale/after-tail owning paint commands remain exact,
then avoid only their redundant native repaint. Do not introduce a second
invalidation algorithm or numeric renderer. Diagnostic off is the stable rendering state; retain
useful scopes only through measured optimization proof, not a profiling framework.
Continue to that optimization and full frontend criteria; latency parity remains
open. Do not rewrite scalar ownership or static controls from a window-wide span.

## Verified Spectrum paint invalidation optimization

Authority remains the original shared Spectrum2DPresentation owning Frame and
its exact native QPainter submission. The private PaintLayer owns only its Qt
backing image. Its current publish always dirties all three images for every
new Frame. Compare literal Line commands for AfterTail and all literal Label
fields for Scales before deciding whether to dirty those two images; always
replace the owning Frame. BeforeTail, TailSource, preparation/projection,
formatting, colors and every paint body remain unchanged. This is toolkit cache
invalidation, not a second spectral policy, frame hash or prepared-key heuristic.
Null transitions clear retained ink. Qt geometry/DPR/node invalidation remains
under Qt ownership. No compatibility adapter, domain kind or new coordinator.

C1 repaints emitted commands and pixels on movement. This changes no pointer-down
or commit behavior. Native movement adds at most O(emitted commands) exact
comparisons, bounded by its existing projection/paint work, and avoids the
rasterization/upload of equal images. No sample/bin math, mesh traversal,
serialization, JSON equality, model clone, source lookup or extra preparation
belongs in this path. Changed bar outlines normally still repaint on Blue;
only observed exact unchanged commands justify saved work.

Require a focused failing-before/passing-after real-window case using the
existing optional leaf recorder: hover changes, a genuine new prepared column,
changed text/geometry, null clearing and rebind. Cached pixels must equal a
forced repaint of those same owning commands, while skip counts, owner handoff
and source-read counts remain exact. Preserve all four existing Spectrum
renderer cases. No public production counter or test-only drawing algorithm.

The before cohort `release-spectrum-before` passes one lifecycle plus five fresh
old render-six pulses with Toolkit observation OFF. Its matched whole-sync median
is 13.943959 ms, OtherSync 11.815651 ms and upload-associated swap 68.641002 ms. This is
an optimization baseline, not a comparison with older observer cohorts. Its
fresh app provenance preserves completed build 65402 / normal 1.9.0.4824 and excludes
only the separately pruned standalone RHI test TU, which the app/QuickTest never
links; all application inputs still match. After implementation, rebuild the
actual changed sources, run the same old selector/validators/configuration with
Toolkit OFF and five fresh pulses. Keep historical toolkit 28-leaf guards exact;
no relaxed count validator is needed for this comparison. Qualify noise and
unchanged numeric/operation contracts; full latency/FPS parity remains open.

The focused failing-before run catches the unnecessary scale call (1 versus 0).
After the one-TU change, the new case passes 996 assertions in each basic/threaded
loop, including a new prepared column and exact forced-repaint comparisons.
All 13 existing renderer cases pass 3,105 assertions; actual Main navigation,
authoring/source retirement and empty recovery pass seven reported Qt checks.
An untimed actual Acidic1 Blue pulse confirms two Spectrum bar passes remain and
the scale leaf has zero calls. The old toolkit 28-leaf validator is preserved;
this activity report reuses strict CPU20/scalar6 guards without treating a lower
intentional paint count as a historical parity pass.

Both application profiles build from unchanged input windows. LLVM18 finds one
missing nodiscard annotation during style review; it is corrected before the
final builds, and the final TU has zero project diagnostic sites. The annotation
changes no executable test behavior. The changed renderer finishes at 413 C++ lines;
no public counter, shared-header change or new family branch was needed.

| Matched five-pulse statistic | Before ms | After ms |
| --- | ---: | ---: |
| OtherSync median |11.815651 |10.852261 |
| OtherSync range |11.603317–11.953083 |10.695635–11.734545 |
| Whole synchronization median |13.943959 |13.083405 |
| Scalar copy median |2.115573 |2.372630 |
| Source preparation median |34.180730 |34.171368 |
| Input to upload-associated swap median |68.641002 |67.207654 |

OtherSync's median is lower by 0.963390 ms (about 8.2%) in the controlled independent
cohorts. Source work is essentially unchanged; scalar copy remains variable with
no assigned cause. These are not paired samples or additive median changes.
The wider whole-task distributions do not establish a C1 speed ratio, fresh FPS,
GPU completion or physical latency. No theoretical saved leaf median is added
to claim a gain. All ten pulses pass exact original CPU20/scalar6/context/packet
association and per-invocation closure; independent raw arithmetic agrees.
Evidence: `release-spectrum-{before,after}`, their separate completed parent
provenance files, and `render-candidate/toolkit-candidate/spectrum-invalidation`
(red/pixel/count/activity/build/style/verification and independent review).
Continue remaining measured repaint and frontend criteria; this modest gain
alone does not close latency parity.

## Established Spectrum composition test pruning

Two old partial-registry Spectrum2D composition tests are superseded by actual
Main navigation/both-bar/scale/authoring/retirement checks and real empty-mesh
recovery. The focused actual Main rows pass four and three reported Qt checks.
An unchanged rendering run exposed their stale missing CurveGuideTagItem registry;
this is not a product paint defect. Remove the two synthetic composition cases,
unused type-registration table/MOC properties and includes. All four direct
renderer/ownership/navigation/clip test bodies remain byte-identical; the rebuilt
focused renderer regression passes13cases/3,105assertions without JUCE assertions. This follows the
user's source-test pruning request. Audit and rejected receipt:
`render-candidate/toolkit-candidate/spectrum-composition-prune/audit.json`.

## Immediate evidence and bounded design

Separate delivered canonical preparation, completed immutable publications,
per-panel adoption, height preparation, texture upload and presented frames.
Do not infer that static icons are recreated: code review finds stable delegates,
cached atlases and guarded equal-value setters. Broad inspector/Guide signals
exist but their timing contribution is unmeasured.

Two concrete boundaries have focused failing-before/passing-after contracts. Envelope's
domain already separates input admission from retained immutable paint, while its
Qt point facade recombines visibility with unsettled input validity; its depth
facade explicitly hides the retained rails on invalidation. Preserve same-binding
paint while still revoking input and clearing retired/load/group/preview products.
Use the source owner's checked display-binding fact; add no separate registry.

WaveformSurfaceModel waits for global coordinator idleness, whereas Spectrogram
adopts completed owning columns directly. A three-round successor test and the actual Acidic1 Release probe both confirm
that this guard suppresses completed surface adoption. Completed TimeColumns already own
their samples; publish/adopt only certified completed products, preserve canonical
source correctness and final numeric parity, and do not start another DSP pass.
Current gesture-detail/throttle gaps below remain separate measurement questions.

Keep actual user sessions undisturbed. The exact preset is now Acidic1; runtime
measurement began after the user explicitly finished their audition. QuickTest forced MetaCall
flushes and generic frameSwapped waits are semantic checks, not fresh-panel latency
measurements. Match Release builds, width, stage and accepted values; distinguish
steady-state cold resources and qualify unavailable fresh-frame data.

## Existing authority and concrete gaps

`cycle/src/UI/Panels/Morphing/MorphPanel.cpp` owns the original gesture policy.
`sliderDragStarted` requests reduced detail for synth Pan or a non-primary morph
slider; `sliderDragEnded` requests restoration for the same cases. Sample mode
returns without those requests. Pan's drag eligibility does not depend on view
stage. `applyLivePosition` and `CycleMorphDocument::requiresGraphicGridRefresh`
separately decide whether a changed coordinate requires a complete graphical
grid: non-primary coordinates do, and Pan does from PostEnvelopes onward.
Primary-coordinate movement uses the existing playback/raw cross-section path.

`lib/src/UI/AsyncUIUpdater.cpp` coalesces the reduction/restore and refresh
requests. MorphPanel forwards them to `Updater::update(SourceMorph, type)`.
`lib/src/Design/Updating/Updater.cpp` defaults to throttling with a 10ms threshold,
queues pending work, and optimizes duplicate/request sequences. Its actual
delivered phases must be observed; requested callbacks are not execution counts.

The pre-slice Qt `MorphPanel.qml` forwarded `CycleSlider.edited` to coordinate
or Pan assignment without morph drag begin/end lifecycle. It now uses the existing
ParameterEditScope and token-checked pointer forwarding. Discrete and right-depth
routes remain separate original operations.
`GraphicProductsModel` merges intents within a queued delivery round; it has no
matching elapsed-time throttle. These are source-backed policy differences,
not measured explanations of the user's latency report.

## Effective detail qualification

Do not assume C1 reduces all columns by ReductionFactor (configured default 5).
`VisualDspUpdater::GraphicProcessor` inherits `DynamicDetailUpdateable`, but its
constructor does not register itself as an Updateable listener; no other
registration was found in this review. Its four stage flags therefore are not
established as active by the drag callbacks. `VisualDsp::Preparation::reduced`
controls stage column counts and sampling increments, so actual flag/column
capture is required before selecting native preparation facts.

The Time GraphicRasterizer does register its own listener. SourceMorph's graph
delivers `update(ReduceDetail/RestoreDetail)` to that role, affecting its detail
flag and the interpolation choice in `VisualDsp::processFrequency`. Conversely,
SpectDelegate forwards to `SpectrumGraphicSource::setParameterDetail`, which
calls `performUpdate` directly; that bypasses the listener, and the shared base
Rasterizer implementation handles only Update. Preserve these actual semantics
until characterized. Repairing inert C1 listeners or enabling additional stage
reductions would be a separate behavior change, not a parity optimization.

## Ownership work and preparation

Qt uses one existing canonical preparation coordinator. No second canonical DSP
pass was identified by this review. Every full `GraphicProductsSource` capture
packs owning frequency and Time matrices. A changed Time owner then invokes the
shared scalar-height preparation in `WaveformSurfaceModel`, and a changed scalar
prepared owner uploads its height texture in `ScalarSurfaceItem`. These are real
ownership/translation passes to count, not evidence of duplicate DSP.

Primary movement and navigation retain matrix ownership and reuse the existing
projection/upload caches. Measure preparation, owning copies, height preparation
and GPU uploads separately; do not infer one from a repaint or publication count.
No live phase may add Mesh deep copies, serialization, unrelated preparation or
another coordinator. Existing C1/Qt numeric algorithms remain authoritative.

## Matched measurement gate

Use identical preset bytes, active layers, effective Unison voices, view stage,
primary axis, synth/sample mode, realtime settings, visible panels and DPR.
Match actual preparation width: C1 `Waveform3D::getWindowWidthPixels` and Qt
`CycleLayoutItem::graphicPreparationWidth`/producer width. Equal window sizes do
not by themselves establish equal drawable dimensions or work.

Capture actual down, at least two accepted moves and up. Compare accepted values
before timing: identical pixel paths need not imply identical coordinate values.
Include a primary-coordinate reuse control, an off-axis full-grid drag and Pan.
Use a fixed event cadence, such as 8ms and 16ms. Retain default C1 throttling for
the user-facing comparison; any disabled-throttle semantic baseline must be
reported separately. Keep preset load, first resource upload and steady-state
drag measurements distinct.

For each phase retain requested/delivered Reduce/Restore events, actual raw-role
and four stage detail flags, executed stages and column sizes, immutable product
identities, copiedSamples/timeCopiedSamples, scalar values prepared, texture
uploads and final restored output. Record input-to-fresh-frame latency with an
actual new frame boundary, not merely event dispatch or queued settlement.
Updateable hooks do not observe direct performUpdate calls; qualify unavailable
counts and use actual owning revisions or explicit preparation instrumentation.

## Smallest implementation after characterization

The next slice uses one session-owned `MorphDragState` for the pointer receipt
and the existing `AsyncUIUpdateIntent`. It captures only token, load generation,
coordinate and primary/sample facts; it does not enter SessionHistory, copy a
mesh or change accepted morph values. The shared `MorphSliderUpdatePolicy`
predicate replaces both original eligibility bodies after the original receipt
is sealed. C1's AsyncUpdater and graph remain the scheduling authority there.

Native publication carries only a gesture-state notification. The existing sole
GraphicProductsModel consumes the one intent before its ordinary preparation,
applies the observed Time-role detail effect and maps the original restore's
refresh to the existing All request. It owns cleanup of its physically applied
detail flag. No second coordinator or elapsed-time scheduler is introduced.
Provider retirement clears the session lease/pending request and restores only
that provider's applied flag; replacement starts clean. Document retirement
cannot deliver old detail work into a new document. A stale token cannot update
or finish a successor. Selected-layer changes do not retarget a global morph
control. Policy/mode changes retire the old pointer receipt.

MorphPanel reuses ParameterEditScope for focus/window/visibility/destruction
retirement. The C++ model installs its receipt before callback publication,
translates compact coordinates and forwards token-checked pointer writes to the
existing document commands. Wheel/key edits retain their discrete route; right
depth input retains its separate original route. Begin/finish bookkeeping is
O(1), and movements retain the existing value/required-render cost. Release with
no last delta, same-round down/up and quiet retirement are explicit proof gates.

The new actual-Main pointer regression has a sealed Release RED: Blue and Pan
miss the final publication after an identical integral-pixel release, and Tab
focus loss leaves the pointer live. The primary-axis control passes. It loads
the retained binary's resource Main, so the RED does not depend on missing new
APIs or the changing source QML. Evidence is in the gesture slice's red-gui
receipt and qt-release-red.log.

Review found two callback boundaries requiring explicit proof before acceptance:
detail dispatch may accept a new load/policy while the coordinator survives, and
provider-retirement observers may install a successor before old cleanup ends.
Drain detail before taking canonical/playback requests; fence that synchronous
callback and retain the consumed final-refresh transport until the completed
round. Retire the old input/pending state before terminal physical cleanup and
deliver its input notification afterward. Old continuations must never restore
over a successor's reduction or replay captured playback seeds into a new load.

Production responsibility review: MorphDragState is a small lease/intent owner;
MorphPanelModel translates axes, ownership and QObject callbacks; GraphicProductsModel
retains the sole preparation/publication role. Numeric stages, source seeds,
column ownership, curve algorithms and throttle policy remain with their mature
owners. PresetSession was already 1,491 cpp/278 header lines; its added constructor,
accessor and retirement/reconciliation delegations keep the new state machine in
the 147 cpp/66 header service. Its broader existing preset-command/composition
responsibilities remain an extraction concern; this slice adds no algorithm there.
New policy has one predicate and two frontend callers; no repeated node-family
switch or sample math is added. Recheck final sizes and dependency direction at
the refactor/style gate rather than treating test success as that review.

First seal actual C1 phase/detail/column facts. Then extract only the mature
morph gesture eligibility/effects into a shared policy used by C1 and Qt. Add
bounded native begin/end and quiet-retirement forwarding with document/source
lifetime guards, and supply the observed detail facts to the existing graphics
owner. Preserve accepted document values and the final restore/refresh even
when no final coordinate delta occurs. Do not make the native model simulate
Updater's graph or put domain policy into QML slider handlers.

Deletion targets are duplicate C1/Qt eligibility decisions and missing native
gesture forwarding, not mature DSP, immutable product ownership or toolkit
input. Treat a new throttle or C1 listener repair as a separate, explicitly
characterized choice. Complete this slice only after refactor/style review,
per-phase semantic/cost proof, matched fresh-frame measurements, full-detail
restoration/lifecycle regressions and a coherent commit. Record remaining
findings without blocking other visible parity work.

## Time point paint retention — verified

Authority: TimePointEditor already retains owning geometry/selection when
awaitPrepared withdraws same-binding input. Its metadata incorrectly requires
current.valid for visibility. SpectrumAuthoredView already paints its retained
geometry independently of admitted input. Reuse the same shared hover/point
presentation rule with Time's existing checked storage binding and owning geometry.
Keep live hit, pointer, view-target and Erase admission separate. The scalar audit
confirms an independent existing contract: C1's inspector edits durable selected
frames/mesh without a raw-ready gate, and VertexScalarContext admission checks
its source epoch and storage. Same-binding morph preparation deliberately retains
that scalar context, as Spectrum does. The rejected zero-token test assumption
is preserved; no scalar retirement policy changes. No source readiness guard or numeric
preparation is removed. True load/preview/topology retirement still clears paint.

The focused regression composes the real TimePointEditorModel and changes Blue
through the document, then observes the pending interval before its existing
queued preparation. It preserves geometry/selection identities, demands visible
paint, rejects stale input, counts quiet preparation/copies and requires a fresh
completed product afterward. Actual layer/preview/load checks cover retirement.
The initial rejected recipe constructed the projection before prior selection
work settled; that setup and hash are preserved. The corrected recipe drains
that real setup work before taking its baseline.

Paint eligibility is O(1); it must not copy geometry, scan mesh topology, serialize
state, prepare a Guide or start another canonical round. Down/move/release costs
remain with their existing interaction services. TimePointEditor is already
1,204 cpp/135 header lines: its Impl coordinates source/binding, owning point and
selection caches, pointer/edit lifecycles and scalar publication over separate
selection/drag/Pencil/reshape/membership services. This narrow metadata correction
adds no interaction algorithm. The composition review calls for extracting its
source/admission/scalar and authored-view ownership, following Spectrum's typed
collaborators, during the completed-cohort work; do not grow another interaction
switchboard or substitute a large facade. Record actual final size and semantic
proof before committing this slice.

Terminal output is a separate composition fact. A regular failed raw read clears
the curve, while the established-stage failure path deliberately retains the old
publication. Status alone and a non-null waveform alone cannot express this:
valid Empty publications can contain free-point paint without a waveform. The
authoritative clear/retain decision already belongs to Waveform2DModel. Expose a
cached accepted-display-publication fact there and let TimePointEditorModel
combine it with the domain's retained geometry/hover/binding eligibility. Capture
sets the fact for Ready/Empty and clears it for ordinary failed output/provider
retirement; the existing retained-failure branch preserves it. This is literal
ownership/presence translation, with no new source preparation or readiness scan.
Its stable end state is the same fact on the future owning raw cohort, not a
second validation registry or approximation of source status.

The final real-source cases pass: pending Blue retains paint while hit/View/Erase
admission is withdrawn; genuine Guide-provider retirement clears point paint
alongside the curve; an admitted Empty display retains eligibility and owning
identities through an uncertified width-one stage round. Empty eligibility is not
claimed as visible point ink. The failed fixture assumptions (current Guide layer
dependency versus any referenced Guide, unattached/selected first-cube points)
are archived. C1's independent scalar-storage admission is unchanged.

Removing only the producer-availability composition produces exactly one stale
visibility failure in the real Guide-retirement case (43/44 assertions pass).
The original pending-Blue RED remains sealed separately. Final focused Time
3/451 and related models30/27,979 pass. Actual Main Time6 and morph-drag6 checks
pass. Rendering8/2,180 passes with one explicit optional frozen-reference skip;
CycleQt's no-legacy boundary passes. Three LLVM18 units emit zero new source-site
diagnostics; five sites map to unchanged baseline source. No numeric loops or
math changed. Production is +8/-2 across four files; the reviewed large domain
remains1,204 lines, with its ownership extraction plan above. Evidence:
`build/qt-time-morph-paint-integrated/manifest.json`. The ordinary Release target
builds; actual Acidic1 opens, captures1920x1016/DPR1 and exits zero. The capture is
reviewed with authored panels visible and the darker effect titles retained.
The precommit embedded version is389e60de; no version/cache wrapper is used.
This proves the slice's integration, not full elapsed-time performance parity.

## Completed Waveform3D height publication — verified

WaveformSurfaceModel now uses the Source phase of the existing GraphicCompletion.
It prepares the owning round.timeColumns with cached style/active-layer facts and
DrawScales before the first canonical observer. The former canonical changed →
queued pull is deleted. Startup, provider-retirement clearing and direct display
metadata retain their local routes. prepareSurface/prepareScalar, effective saved
material/visibility caches and ScalarSurfacePresentation math remain unchanged.
Ragged fallback binding is quiet; its existing Builder and live detail/navigation
policy are unchanged. No scheduler, second DSP pass or new projection is added.

Numeric metadata is installed silently and notified through a copied checked
receipt. Pending surface/fallback/model notifications survive a quiet successor;
each flag clears before callbacks and further notifications check QObject life,
provider and current round. Subscriptions retire at destructor entry. The model
remains335 cpp/100 header lines, with completion/ownership orchestration separated
from existing height and projection algorithms. Peer review, diff/style/hot-loop
checks and LLVM18 report no new source diagnostics; the architecture audit reports
only existing Cycle V2 size triggers outside this slice.

The original first-observer gate fails15/169 assertions on unchanged4f83f837:
three nested Blue rounds expose old heights, and a quiet successor replaces the
already-observed owner. The same two cases now pass169 assertions, comparing exact
Acidic1 packed heights/metadata against sequential original-material controls,
canonical work and retained owners. There is at most one height preparation per
changed owner, no extra settlement work and no Mesh copies/serialization. The
complete surface model suite passes18/2,227. Related models pass64/48,857 with one
optional reference skip; rendering13/2,823, actual Main surface5/morph6 and the
legacy-frontend exclusion pass. Existing saved styles, ragged layouts, navigation,
effects/history and lifetime tests remain unchanged.

Release CycleQt and Main fixture build. The unchanged timed probe passes6 phases;
requested8/16ms bursts deliver5/7 canonical, height and Envelope preparations with
4/7 height uploads. Two owners can coalesce into one rendered frame. Forced
settlement adds no work. The separate untimed row retains five pixel-exact static
scene controls and positive Envelope point/rail ink before/after. Actual Acidic1
starts audio, captures1920x1016/DPR1 and exits normally; the scene is reviewed.

With compilers idle, five matched isolated submission observations before/after
have ranges52.35–86.10ms and48.91–73.43ms, medians53.65ms and70.70ms. Every sample
passes the single changed-height/upload association guards with identical493-wide
preparation, Time primary, PostFX, disabled one-voice Unison and1920x1016/DPR1.
The unchanged probe hash is retained. A driver-parser trial is preserved separately
with its46.77ms result. The overlapping small samples do not establish a latency
improvement; retain the slower after median rather than claiming a speedup. These
are host swap-submission observations, not GPU completion, physical latency, FPS
or a C1 speed ratio. First-observer correctness is independently proven above.

Evidence: `build/qt-waveform-height-cohort-integrated/manifest.json`. C1's existing
render/upload ordinals do not identify fresh content: unstable surfaces upload
unchanged data, render counts precede drawing, and the driver lacks a post-swap
endpoint/live Unison guard and adds an inspection roundtrip per input. Its10ms
throttle differs from Qt queued coalescing, but no measured regression establishes
that adding a scheduler is the next fix. Keep whole-task latency/FPS attribution
open and return to the remaining visible authoring workflows.

## Completed authored frame publications — verified

GraphicProductsModel remains the sole canonical queue/DSP/seed owner. Its
GraphicCompletion delivery captures owning matrices, accepted morph, generation,
source revisions and participant lifetimes before any external notification.
Source preparation precedes Decoration preparation regardless of registration
order. Participants installed during a delivery join the next one. Nested
successors invalidate old continuations; subscriptions retire at destructor entry.
No source policy, second scheduler or domain-family switch lives in the transport.

Source participants install Time, current Spectrum and Envelope curves, bars,
metadata and Guide tags without notifying. NumericCurveSource's original publish
wrappers delegate to install/notify. Pending numeric/tag notifications survive a
quiet successor and clear before foreign callbacks. AuthoredSourceIntent and the
original source methods retain ordered seeding, established-state no-pull/failure
retention, local Prepared reads, RT0 cleared arrays and all Scratch/Guide gates.
Cheap metadata/tag operations stay local: routing them through global preparation
previously broke the ordinary Envelope deselect/next-click sequence. The fixed
fixture retains its real sequence without an added settle or weaker admission.

Decoration participants install owning points/intercepts/current/selected paint
and depth rails before the first canonical observer. The one original
PreparedMeshSelection.copyGeometry body is split into prepareGeometry and
installGeometry, with the former public method preserved as their wrapper. The
move-only packet owns its snapshot, numeric geometry/ranges and temporary free
point aliases. Capture changes no input sampler, hit, index, moving frames,
source readiness, scalar epoch, marker state or Envelope Turn. Installation
validates live library/target/mesh and the caller's snapshot/receipt, then moves
products without a second traversal. Retired/topology/superseded packets are
discarded before aliases can be used.

Current paint uses shared currentPoint over fresh numeric indices; selected paint
retains C1's existing moving-frame basis. A numeric publication alone does not
recapture those frames. Genuine frame/scalar/gesture/source work stays at normal
semantic adoption, consuming the matching geometry once. TimeEditSource,
SpectrumEditSource and EnvelopeEditSource remain the admission authorities.
Time depth accepts the completed owning publication; Spectrum reuses its depth
source and Envelope its color-point Builder. Failed Time depth still clears,
independently of Time curve's intentional established-failure retention.

Foreign inspector retirement can complete a newer round without advancing a
semantic gesture serial. Final adoption therefore rechecks source facts and the
caller's completion receipt after callouts. A narrow Spectrum regression proves
this boundary before queued B adoption can mask stale A; the controlled unfenced
version fails there. Live hover, size, box and pencil metadata remain current while
numeric paint waits for adoption; scheduler idleness cannot discard that paint.
A pending notification also cannot re-retire already withdrawn Time input and
throw away a newly captured load packet. Envelope defers old-snapshot range copying
only while its producer is unsettled, preserving standalone quiet-control work.

The prerequisite ownership extraction is committed as a4bd87b3: TimePointSelection
is deleted, and TimeEditSource/TimeAuthoredView remove complete source and paint
responsibilities from the parent. Final TimePointEditor/SpectrumPointSelection
are 1,005/975 lines and retain gesture/topology/history orchestration. Their typed
source/view collaborators own paint/admission. Headers stay below300 lines; the
shared geometry/range/current recipes have one owner. No DSP, topology or rendering
algorithm was copied. Detailed ownership evidence remains under
build/qt-time-editor-ownership-integrated and its linked design.

The real RED receipts remain reproducible: raw curves/bars fail32 freshness checks
against4030ad8c; decorations fail144 againsta36d5775. The unchanged decoration case
now passes all1,037 assertions for actual Acidic1 Blue and Cello Red, including real
Time selection and positively changing Time geometry/rails. Rejected setup
assumptions and callback event-drain recipes are archived, not accepted as proof.
The new quiet-round/cost/load/provider cases pass without extra geometry copies,
indexing, depth preparation, DSP, Mesh copies or serialization at settlement.

Broader verification exposed an existing Envelope topology lifetime defect: an
audio lock guard covered a prepared callback that destroys its session. GDB records
same-address CriticalSection destruction followed by a late unlock; allocator
failure in the next fixture was only detection. The excessive scope also exists
in a4bd87b3. Limit the lock to index/raw preparation and release it before owning
scene/context callbacks. The existing test now checks another thread can tryEnter
before destruction: old scope fails deterministically; the corrected whole case
passes58 assertions. Original Turn/source/history fences remain. This is a narrow
UI ownership fix, not an Oversampler or DSP rewrite.

Final Debug proof: related126 cases pass with12 explicit optional reference skips
and78,792 assertions; gesture49/3,748,269; rendering24 cases/9,392 assertions plus
one optional reference skip; actual Main morph6/Time36/Envelope15/Spectrum9 phases
all pass and exit normally. The app's legacy-frontend exclusion passes. LLVM18
checks all18 changed units with zero new diagnostics; six exact baseline sites
remain. The earlier unclassified Qt Main teardown exits are retained; this run
does not establish a universal Qt teardown fix. Collision assertion205 is already
recorded and also appears in the earlier passing source-oracle run.

Release app and Main fixture build. The opt-in probe passes6 phases at real
Acidic1/1920x1016/DPR1, width 493, Time primary/PostFX/one disabled Unison voice.
Requested8/16ms bursts produce5/7 canonical, scalar and Envelope preparations and
copies, with5/7 height uploads. Forced settlement adds no canonical work. One
isolated input has exactly one preparation/upload and every association guard,
with a changed-height swap at77.308284ms on this host. This single observation is
not physical display latency, FPS, a speedup claim against the earlier54.75ms
sample, or a C1 speed ratio.

The timed probe bodies remain byte-identical. A separate untimed row samples five
actual icon scene crops and isolated leaves exactly before/after a held pulse;
all static pixels match and both Envelope point/rail samples retain visible ink.
Actual scene PNGs are reviewed. These sampled frames do not certify every
intermediate physical display frame. The actual Release app starts audio,
captures1920x1016/DPR1 and exits zero; the complete workspace is reviewed.
Evidence: build/qt-decoration-cohort-integrated/manifest.json, including raw data,
source hashes, negative controls, lock-lifetime proof and final pixel gates.

Remaining: matched whole-app latency/throttle attribution and other frontend
workflows. No elapsed-time scheduler or inert C1 detail listener was changed to
improve a benchmark. Keep this TDD partial and continue the frontend train.

## Verified morph lifecycle slice

The original actual-widget Acidic1 fixture seals Blue, primary Time and Pan at
stage zero: down, two changed moves, repeated final position and unchanged up.
Eligible strokes change only the Time role's detail flag; Spect/Phase and all
four processor flags remain false, with 58 Time/frequency columns throughout.
Sample-mode callbacks are observed without reading unprepared sample columns.
Same-round begin/end cancels the detail request and retains one refresh. C1's
10ms throttle is unchanged; this deterministic recipe explicitly disables it.

First/repeat/post-extraction receipts match all 6,702,213 bytes. Both existing
Detail Reduction cases and both processing-stage cases pass. The native oracle
replays the accepted widget values through real session/playback/model commands
and compares every final raw X/Y value, canonical sample and column metadata for
all three strokes exactly. No seeds or source facts are forced.

Native ordinary strokes, unchanged release, history/Redo, primary/sample quiet
paths, all-stage Pan, same-round coalescing, source/policy/mode retirement, peer
tokens and callback destruction pass. Two additional REDs reproduced stale
playback seeds after a load inside detail dispatch and old provider cleanup
clearing a successor's reduction. They pass with the fenced handoff and terminal
cleanup order. The final focused run is 7 cases/3,301 assertions.

The load numeric control initially compared different accepted inputs: this
preset omits morph coordinates and retains the caller's values. A diagnostic
ordinary queued-supersession control proves that callback and ordinary loads
have identical full products. The final test pins matching authored values and
keeps exact metadata/sample assertions; the rejected fresh-state comparison and
temporary diagnostics are preserved under reentry-diagnostic. No production
change or approximate tolerance was used to satisfy that incorrect precondition.

Other Debug proof: two related model filters pass 30/11,367 and 54/44,172;
scalar/Envelope/depth rendering passes 16/9,041; actual Main drag checks pass six,
stage/detail menu checks twelve; Document passes 18/31,267; shared graphics passes
98/293,748 with two explicit optional skips. All 11 no-legacy checks pass. Nine
LLVM18 units produce no new diagnostic sites (11 unchanged sites), with source
hashes stable. The pre-existing pipeline-cache lock warning recurs in the rendering
fixture; its existing ui-bugs entry remains the authority.

The test-only direct frame observer records existing atomic upload counters at
swap emission, with input/preparation marks on the same steady clock. The Debug
isolated cohort has exactly one preparation/upload and unchanged allocation,
palette, item, rectangle and zoom. This proves an attributable submitted surface
frame, not GPU completion, compositor scanout or a C1 latency ratio. Bursts retain
their achieved cadence/coalescing qualifications. The Release isolated cohort has
the same guards and observes its changed-height swap about 73.55ms after the input
mark on this host. Requested 8/16ms bursts deliver four/nine completed canonical
publications, four/nine scalar preparations and three/seven frame-coalesced height
uploads. The counts and direct receipts establish adoption; they are not a measured
C1 speed ratio or proof that every intermediate input receives a frame.

Release actual-Main drag checks pass six; the direct probe passes five. The real
Release CycleQt opens Acidic1, starts audio, captures 1920x1016/DPR1 and exits zero.
The capture has been reviewed. Both standalone frontends and the opt-in Qt test
binary are rebuilt with GCC11/Qt 6.5.3/O3/NDEBUG. Standard precommit embedded version
is based on 542782f1; no version/cache wrapper is used. The old user-owned audition
window is left intact and must be restarted to use a rebuilt executable.

Final responsibilities/sizes: shared policy 10 header lines, C1 MorphPanel
656→651 cpp/152→153 header; MorphDragState 151/67; MorphPanelModel 147→204 cpp
and 82→91 header; GraphicProductsModel 465→542 cpp/137→146 header. Numeric math,
height preparation, texture code, source admission and raw settlement guards are
unchanged. The coordinator's extra bit transports a consumed release refresh
through callback deferral; it duplicates no eligibility or intent decision.
Evidence: build/qt-morph-gesture-integrated.

## Verified publication/paint slice

WaveformSurfaceModel keeps its one QObject-scoped queued latest-product consumer,
but no longer waits for unrelated global idleness or retries from a separate
settled signal. Completed owning TimeColumns and their cached display facts are
installed before any producer signal; this removes a misplaced readiness gate,
not an authoring or DSP guard. Canonical preparation/seed/input paths are unchanged.

EnvelopeCurveModel owns one checked retained-display receipt: captured expected
mesh, durable target, effective mesh and real role binding. Both point and depth
paint use that fact. Same-binding pending work retains immutable geometry/paths;
input, marker and gesture admission stays invalid. Group/load/preview/producer
retirement remains checked. Changed-binding Prepared delivery notifies existing
consumers; same-binding live edits gain no new invalidation. Production totals
are +26/-20 lines across six files, with no numeric loop, second coordinator,
additional canonical preparation or source-kind branch.

| Check | Result |
| --- | --- |
| Failing-before Envelope | 8 visibility failures; owning/input/lifecycle checks pass |
| Failing-before Waveform | 3 completed rounds, only 1 surface adoption |
| Focused after | 20 cases /3,786 assertions |
| Related models after | 80 /608,275 |
| Real Main Waveform /Envelope points /chooser | 5 /15 /5 checks |
| Scalar/Envelope/depth rendering | 16 /9,041 |
| Rebuilt Document publication/boundary | 6 /89 |
| No legacy presentation | 11 pass; app/Document newly built, other witnesses qualified |
| LLVM18 tidy | 4 units; no new sites, two exact unchanged baseline sites |

The old standalone scalar QML composition smoke test was already stale after
authored-canvas migration: its partial local type registry cannot load the real
canvas. It is superseded by actual Main canvas/bar/input/float-upload checks and
shared viewport rectangle tests. Remove that one case and its unused registration
scaffolding; all seven scalar GL/pixel/interpolation/cache/clip/lifetime case
bodies remain byte-identical. Preserve the rejected receipt and coverage audit.
This follows the user's source-test pruning instruction, without fake overlays.
The existing temporary Qt pipeline-cache warning recurs in the rendering fixture;
its already-recorded resource-lifetime issue remains separate from production.

Actual Release Acidic1 probes use 1920x1016, DPR1, Time primary, PostFX, preparation
width 493 and one disabled Unison voice. At requested8ms cadence, baseline six
completed Time publications produce one scalar preparation/upload; after, all
six are adopted with four frame-coalesced uploads. At16ms, baseline nine produce
one, while after ten completed publications are all adopted with seven uploads.
Different coalesced round totals follow actual event delivery; the adoption ratio,
not an invented wall-FPS comparison, establishes the fixed starvation. Envelope
rails remain visible during pending intervals; input remains fenced. Five sampled
static controls retain their identities, visibility, size and opacity; actual icon
recreation was not observed. Broad point/inspector notifications remain unoptimized.

The current JUCE Release was rebuilt from the same shared source/compiler. Its
real component-pointer session validates Time/PostFX/preparation493/DPR1 and
records accepted values plus passive GL context/render counters, all error-free.
Its extra socket/inspect roundtrips differ from Qt's in-handler observations;
float accepted values also differ at float rounding scale. Neither these timings
nor generic frameSwapped are represented as fresh-panel latency or measured FPS.
No C1 throttle/detail listener was altered to improve a benchmark.

Evidence: build/qt-morph-performance-integrated, including production-before,
red-fixture, qt-release-before-matched-data.json, qt-release-after-data.json,
c1-release-before/report.json, after-captures, proof/tidy and the obsolete-scalar
composition audit. The opt-in probe lives under scripts/fixtures so it does not
inflate the normal regression suite. The later lifecycle slice above supplies
original begin/end/detail/restore. Next address Time's retained point-paint gap,
completed authored-curve cohorts, remaining UI latency and the still-distinct
elapsed-time throttle policy. Do not mark this overall TDD complete at this slice.


## Empty processed-history publication — verified

When waterfall is disabled, a new main waveform frame used to republish the
unchanged null history into SmoothLineItem and dirty its full painted image.
WaveformProcessedItem now compares the owning history frame before moving either
owner and publishes that layer only when its product changes. Main fill/outline,
projection, source preparation and frameChanged behavior remain unchanged.
Null→non-null and non-null→null still publish/clear; Qt owns geometry, DPR and
scenegraph recreation. This is one O(1) boundary comparison, with no new renderer,
algorithm, equality framework, policy branch or sample copy. The implementation
is 239 lines versus 236; no extraction/deletion target is introduced.

Both actual baseline gates fail precisely on one history paint instead of zero.
The actual Main witness has null history before/after, changed independently held
main owners, stable geometry/44-target inventory, one main publication and no
waterfall preparation; only its no-history-sync guard fails. The first RHI soft
failure allows forced-paint and enable/disable pixel controls to execute; the
later fatal zero assertion leaves its clear tail unexecuted in RED. Preserve
that distinction in `null-line-integration/red-evidence-review.md`.

After the guard, actual Main reports zero history paints with every other guard
retained. The exact leaf covers 989×314 at DPR1. The focused RHI case passes all
119 assertions in each basic/threaded DPR1/2 configuration, including its full
source-clear tail and positive forced repaint with byte-identical pixels.
Existing processed rendering passes 652 assertions in six cases; processed
models pass 819 assertions in eleven cases; the actual processed Main workflows
pass seven reported QtTest checks without diagnostics or skips. Debug rendering,
QuickTest/app/model and Release app builds pass with stable source/SDK inputs.
Both native runtime boundaries pass. One-unit LLVM18 has zero findings.

Existing timed/CPU/render selectors and validators remain literal. A separate
untimed witness observes this leaf; its forced settling and counter collection
supply ownership/work evidence. Current latency, GPU completion, C1 ratio and FPS
remain separate measurement goals; historical leaf timing is not a predicted
saving. Tests and captures overlap compilation/lint only in untimed verification.
The observer include was already present in the pinned test source, so no direct
include amendment was needed. One early wrong model tag matched no cases and is
preserved separately from the eleven-case actual model regression.

Evidence: `build/performance-sync-attribution/null-line-integration/verification.json`.
The original proposal remains frozen at `null-line-candidate`; only the coherent
history change/tests and this checkpoint belong to the commit. The in-progress
original Envelope Curve reference is separate. Continue matched repaint
measurement and remaining frontend authoring, compact layout and text work.

## Verified empty Curve Guide tag paint guard

CurveGuideTagItem currently projects a new owning shared tag Frame and submits
its backing image even when both old and new tag vectors are empty. The shared
CurveGuideTagPresentation/GuideTagPaint owners remain authoritative for geometry
and glyphs. Before any production change, the actual Acidic1 fixed-extent Blue
pulse must prove empty Time/Spectrum/Envelope tag vectors, changed owning products,
one projection each, unchanged items/geometry/point sizes and positive redundant
paint calls. Historical 0.402 ms aggregate tag-leaf time is not a saving estimate.

The proposed boundary is an O(1) empty-vector guard only around the toolkit image
update. Owning projection, preparation, counters and notifications remain literal;
visible mapping, nonempty-to-empty clearing, retirement and Qt geometry/DPR work
remain tested. No preparation, rasterizer, material, scheduler or source policy
changes. Existing RHI/Toolkit observation and the separate untimed Main witness
are extended in four test/support paths. Frozen tests and design are under
`build/performance-sync-attribution/empty-curve-tags-candidate`; actual build/runtime
receipts belong under `empty-curve-tags-integration`. The tests-only build passes.
The actual Main baseline now proves all five non-paint guards and exactly one
painted submission for each of the three empty leaves; only noEmptyTagSync fails.
The RHI baseline executes all positive/clear/retirement controls: 130/132 assertions
pass, with only the two empty-to-empty paint checks failing. The narrow one-file
paint guard is implemented (+4/−1), retaining all projection/publication work.
The final actual Main witness passes three reported Qt checks: all three empty
leaves submit zero painted images while all five ownership/projection/geometry
checks remain true. Basic/threaded DPR1/2 each pass 124 assertions in one RHI case,
including forced-paint pixel equality, visible remapping, clearing and retirement.
The RED's 132 assertions include eight per-record checks for its two redundant
paints; GREEN has zero such rows and executes the same complete test body.
Toolkit rendering regression passes 285 assertions in three cases. Existing visible
Guide-tag normal/minimum DPR2 passes four reported checks with 24 images; two
actual-size plots are reviewed. Debug/Release builds and native exclusions pass;
one-unit LLVM18 reports no findings. Source remains a 123-line cohesive toolkit
projection/painter with no added math, lifecycle owner or deletion target.

The unchanged broader Guide GUI run has seven passes and two navigation counter
failures. An isolated same-profile original-paint build reproduces both; the
restored guarded build yields exactly equal actual/expected scalar counter maps.
Only publicationPulls differs by +1, with scalar preparations/values and canonical
work unchanged. The strict assertion remains; the exact pending authored notice
is untraced and recorded in ui-bugs.md. The guard is restored byte-exact and its
final Main witness passes. Do not describe the entire broader suite as passing.
Evidence is `empty-curve-tags-integration/verification.json`; this establishes
three avoided image submissions, not an observed latency/FPS saving or C1 ratio.
