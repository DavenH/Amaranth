# JUCE / Qt Quick plugin hosting experiment

Status: **partial / blocked on reliable teardown**, verified 2026-10-21.
Authorized first hosting experiment, not a Cycle migration. No production branch
or frontend replacement is part of this slice. Native SDK-host interaction works;
repeated process lifecycle is not reliable.

## Authoritative implementations and boundaries

Reuse Qt's `jucexqt` BSD-3-Clause example for the narrow native window parenting,
peer-change and visibility pattern, not a copied control or renderer system.
Source: https://github.com/torarnv/jucexqt (QtComponent.cpp, 2023 example).
The initial raw QWindow foreign-parent path rendered correctly but failed native
keyboard delivery in SDK AudioPluginHost despite Qt visual focus. On Linux,
reuse JUCE's mature `XEmbedComponent` unchanged for native reparenting, key-focus
proxy, peer changes and embedded geometry instead of copying those mechanics.
The boundary supplies the Qt native window ID and translates a Qt mouse press
to native-container focus; Qt still owns control input and GPU rendering.
Remove the raw-parent implementation rather than maintaining parallel paths.
The stable end state for this first-platform adapter is literal XEmbed hosting,
not a new focus/event state machine.
Qt's QWindow/QQuickView remains authoritative for Qt input and graphics. JUCE's
plugin wrappers and unmodified AudioPluginHost example own plugin loading and
DAW-like native parent/editor contracts. The existing experiment's SurfaceViewport
and QML workbench own the synthetic presentation; extract a reusable QML item
instead of copying the scene. No Cycle graph, DSP, mesh editing or state is copied.

The allowed native shell translates native parenting, geometry, visibility and
lifetime only. The stable end state for this experiment is one Qt view under a
minimal JUCE AudioProcessorEditor, not a hidden legacy Component tree. Root
builds must not gain mandatory JUCE/Qt SDK discovery; hosting is opt-in inside
the independent experiments project. SDK example/vendor files remain unchanged.

## First-platform scope and event processing

First prove Linux/X11 with the installed Qt 6.5.3 and JUCE 8.0.4 SDKs. Do not
claim macOS, native Wayland, arbitrary DAW coexistence or module-unload correctness
from this result. Investigate real Qt audio plugin examples in parallel and
record licensing, toolkit/version and platform limits.

The first Linux host-loop prototype may use the established LV2-style
host-driven Qt event dispatch pattern. It must explicitly service posted events
and deferred deletion, guard reentrant pumping, and test queued calls and timers.
A simple periodic pump is not declared a universal production event-loop solution.
No second blocking Qt exec loop and no GUI/QML access from the audio thread.
Qt application ownership must distinguish created versus borrowed runtimes; no
quitting the DAW, deleting host-owned Qt, or creating an application per editor.
Lifetime must support editor close/reopen and multiple processor instances.
Outstanding dispatch/unload risks must be recorded, not masked by process-exit
leaks or calling Qt processEvents from the test host itself.

## Small coherent slices

1. Review public Qt-based plugin precedents and record concrete usable boundaries.
2. Extract the existing QML workbench into one reusable Qt Quick item, retaining
   the standalone demo and its interaction tests unchanged in meaning.
3. Opt-in real VST3 test plugin with minimal JUCE shell, Qt-owned native child,
   synthetic GPU UI, and a simple real audio parameter whose value survives editor
   recreation. Lifecycle ownership is separate from rendering.
4. Build the SDK's AudioPluginHost without editing vendor sources. Load the VST3
   in that real host. Add a focused automated loader using JUCE's real VST3 loader
   for repeatable editor reopen/multi-instance/audio-state tests where necessary;
   distinguish it from actual AudioPluginHost evidence.
5. Capture native parented GPU rendering; exercise input, resizing, animation,
   close/reopen and two instances. Verify continued processing/state after editor
   close. Record exact proof, failures and remaining platform/thread/unload limits.
6. Refactor/style/review all new code; keep native runtime/shell, processor and
   test orchestration separate. Do not promote this experiment to production.

## Completion boundaries

A real loaded-plugin test and AudioPluginHost capture, not merely instantiating
our own editor class, establish the first-platform hosting result. Production
readiness additionally needs required DAWs/platforms, Qt runtime coexistence,
plugin unload from other threads/host shutdown, mixed DPI, focus/IME/shortcuts,
pointer capture outside window bounds and lost native context tests. These are
not silently considered proved by the standalone workbench or a screenshot.

## Implemented slice and review

The standalone and plugin share `qt-quick/qml/Workbench.qml` and the existing
`QtQuickSurface`. `Main.qml` is only the standalone window. The plugin adds a
real gain processor, a 23-line `HostingEditor`, a 74-line `QtNativeView`, and a
113-line `QtRuntime`; the remaining production diagnostics file is 88 lines.
The largest production header is 35 lines. Native-host tests live separately
(357-line C++ lifecycle host plus Python native input/evidence runners).

Responsibilities and policy owners:

- Processor: audio gain/state and lifetime reference, never presentation logic.
- Editor: native shell layout/lifetime, delegating all rendering/input to Qt.
- Native view: literal Qt/JUCE window ownership, geometry, visibility and focus
  translation; JUCE XEmbed owns the native embedding mechanics unchanged.
- Runtime: shared application ownership, Qt-thread eligibility and event dispatch.
  Editor creation rejects a retained runtime on the wrong actual Qt GUI thread;
  JUCE message-thread identity alone is insufficient.
- Diagnostics/test runners: opt-in observation and bounded evidence collection;
  no test-host Qt event pump or native input state machine in production code.

The raw-parent path is deleted. No vendor source, legacy Cycle controls or domain
algorithms were copied, and there is no per-node/type switchboard. Root production
builds do not require Qt. Configuring both experiment switches OFF succeeds without
Qt/JUCE SDK discovery. All work remains uncommitted on `fix/ubuntu-ui-issues`.

## Verification, 2026-10-21

Environment: Ubuntu/X11 `DISPLAY=:1`, NVIDIA GTX 1080 Ti, DPR 1, Qt 6.5.3,
JUCE 8.0.4, GCC 11. Built the plugin, lifecycle loader, SDK AudioPluginHost,
standalone workbench and tests with `cmake --build build/experiments --target
QtHostingLifecycle AudioPluginHost QtQuickWorkbench QtQuickWorkbenchTests --parallel 6`.

- **SDK native sequence passed:** real VST3 loaded by unmodified AudioPluginHost;
  native keyboard typing, orbit movement sequence, annotation drag without orbit
  leakage, height/wireframe controls, animation advancing/stopping, WM close while
  animating, surviving PID-owned host main window, native Ctrl+Q and exit 0.
  Report: `build/experiments/sdk-host-final/result.json`; process log:
  `build/experiments/sdk-host-final/sdk-host.log`. Cropped editor image:
  `build/experiments/sdk-host-final/sdk-host-view.png`. Full-desktop evidence is
  private, ignored output and must not be displayed or committed unreviewed.
- **Lifecycle stress failed:** `run_lifecycle.py --repeat 5` passed run 1 then
  stopped at run 2 with return code -11 (SIGSEGV), despite the native report
  having passed its semantic checks. Report: `build/experiments/lifecycle-final/result.json`.
  Log: `build/experiments/lifecycle-final/run-2/host.log`. No crash stack was
  obtained: the next five debugger runs exited normally. Their logs are
  `build/experiments/lifecycle-gdb-final.log` and `lifecycle-gdb-stress-{1..4}.log`.
- Individual real-loader runs exercised two editors, five close/reopen cycles,
  second-instance survival, queued calls/timers/deferred deletion, offline gain
  and saved state, editorless runtime ownership, application release/reinitialization.
  This does not make the failed stress sequence a pass or establish realtime audio.
- `ctest --test-dir build/experiments -R '^QtQuickWorkbenchInteractions$'
  --output-on-failure` passed. Nine focused non-GUI wrapper tests passed; they
  reject exit-zero shutdown assertions, Qt affinity warnings, contradictory or
  malformed native reports, wrong plugin identity and stale pass artifacts.
- `git diff --check` passed. Production source responsibilities and sizes were
  reviewed; no hot-loop scalar-math additions. `clang-tidy` is not installed.

Close diagnostics now force a final atomic snapshot after native-view destruction.
The SDK test requires that fresh close snapshot, but does not demand a subsequent
periodic write once the JUCE timer has moved off Qt's thread. It still independently
requires a visible PID-owned main window, live process and graceful host shutdown.

## Blocking lifecycle evidence and next decision

An earlier debugger capture (`/tmp/qt-hosting-assert-gdb-1.log`) traced
`JUCE Assertion failure in juce_AsyncUpdater.cpp:67` through the plugin's VST3
`ScopedRunLoop` / `ScopedJuceInitialiser_GUI` / `DeletedAtShutdown` / `Desktop`
/ `MouseInputSourceImpl` destruction. JUCE's Linux VST3 event handler can restart
a fallback message thread after final editor detachment, changing JUCE's thread
identity before subsequent wrapper/library GUI shutdown. The captured failing
stack ran on the main thread. A processor-local message lock cannot cover later
wrapper destruction. The newer SIGSEGV's root cause is not established; do not
assume it is identical. An earlier SIGFPE is also not proved resolved.

This is a blocker under the experiment's unmodified-wrapper boundary. Do not
suppress assertions, keep Qt leaked until process exit, marshal destruction via
JUCE's potentially different fallback thread, or silently patch vendor sources.
Teardown assertions document the supported actual-Qt-thread contract; they do
not implement safe arbitrary-thread destruction in release builds. Existing
host-owned Qt is rejected, and global QML cleanup is closed-world only.

The user's subsequent native-first direction explicitly parks this hosting
blocker rather than making it a prerequisite to frontend migration. Native
work proceeds on `integration/cycle-v1-qt-quick`; see
`cycle-v1-qt-quick-migration.md`. Before shipping plugin formats, investigate/fix
the Linux wrapper lifecycle (prefer an upstreamable minimal reproduction), and
prove reliable shutdown/unload. Other incomplete checks remain: dispatch latency,
backlog/reentrancy stress, native resizing/mixed DPI, IME/shortcuts, pointer capture,
context recreation, other DAWs/platforms, Qt coexistence and deployment/licensing.
Do not call the hosting TDD implemented or treat these results alone as plugin
readiness. Native migration is separately authorized; it does not resolve this
hosting boundary. The reviewed public examples and their licensing/platform
limits are in `qt-plugin-ui-precedents.md`.
