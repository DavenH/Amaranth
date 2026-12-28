# Cycle v1 native About window

Status: implemented and verified on Ubuntu, native standalone. Overall frontend
parity remains in progress. Evidence: `build/qt-about-integrated/manifest.json`.

## Authority and ownership

`HelpDialog.h`, `Dialogs::showAboutDialog` and `SynthMenuBarModel::About` own the
original content, layout and menu ID1. Shared `AboutPresentation` now supplies
both frontends with those exact facts; the old C1 layout/string recipe is deleted.
The original logo and stretched blackground assets remain unchanged. Version uses
the existing generated `CycleVersion.h`; build uses `AppConstants::BuildNumber`.
The presentation target has its own private generated-header include directory.

Qt's immutable `AboutModel` translates facts and emits an open request. It has no
session subscription, document/undo state or DSP path. Nine constant property
readers are static, matching the existing native model pattern. C1 retains its
self-deleting desktop component. Qt owns one reusable child `Window` per Main:
nonmodal, transient, frameless, temporary Tool and always on top. It recentres on
open; Close/Escape return focus to a visible owner. Main retires it after accepted
close and during destruction, suppressing focus restoration during that retirement.
Escape is a bounded toolkit dismissal addition to the original Close workflow.
Show/close is O(1) plus the local window render.

## Presentation and input

The original window is 350×300 logical pixels. The 160×65 logo is centred without
resizing inside [50,20,250,120]. Version and attribution rows are [70,140,210,25] and
[70,185,210,25]; Close is [115,252,120,36]. Text is 16px, grey0.75. Native text remains
within the user's legibility exception; original wording and 2024 attribution stay.

Help uses the existing opaque black striped popup. Six menu titles use their
actual Qt text width with 6px edge padding. This removes Basic's unrelated 40px
background minimum so Help fits the original 260px compact header allocation.
Text size, existing title paint and console allocation are preserved. C1's menu
font/width implementation remains authoritative for C1; this is Qt typography
and hit geometry, not a copied domain algorithm.

## Verification

Actual Main normal 1920×1016 and minimum 880×540 About workflows pass at DPR1/2:
physical Help→About, original geometry/content, nonmodal Main menu interaction,
Close, Escape, reopen, accepted Main close and direct destruction. Preset revision,
dirty/history/editing and all graphics preparation counts remain exact. Real
QObject lifetime is checked with `Qt.isQtObject`, not an unexposed QML destroyed
signal. Initial keyboard focus is awaited through the ordinary event loop.
The existing six-menu regression also passes normal/minimum 880×700 at both scales,
including title containment, non-overlapping hit targets, popup attachment and rows.
These are eight behavior rows, sixteen reported QtTest checks and 96 saved PNGs.

Debug CycleQt/QuickTest and Release CycleQt/Cycle build. Native presentation
exclusion passes in both profiles; the broad Debug boundary set also passes.
LLVM 18 checks both new C++ units with no user-source warnings after refactoring.
Source sizes, hot-loop check, architecture audit and diff check are recorded.

Preserved failed recipes include missing-Help RED; initial focus checked too early;
QML destroyed SignalSpy; compact title overflow; and the missing generated-header
include. No product focus change or numeric tolerance was introduced to satisfy
those tests. A broad Release boundary selector included unbuilt test executables;
the correct CycleQt-only check is recorded separately. The first Release shell
ended 143 after target completion; zero-byte objects were absent and its incremental
resume completed normally. Do not substitute that interrupted command for exit 0.

## Remaining scope

This slice completes About only. Settings remains separate. Original Online Help
has no dispatch handler; tutorial content/integration is not supplied by this
slice. No inactive sample/tutorial controls or engine behavior were invented.
