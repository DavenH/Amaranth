# Qt Quick in a JUCE VST3 host

**Status: partial experiment; not production-ready.** This opt-in experiment
embeds the shared Qt Quick workbench in a real VST3 editor on **Linux/X11 with
Qt 6.5.3 and JUCE 8.0.4**. It is not a Cycle port, a production frontend, or
proof of arbitrary DAW compatibility.

Start with the [plugin UI precedent research](../../docs/TDD/qt-plugin-ui-precedents.md)
for primary-source links, licensing and limits. The
[hosting TDD](../../docs/TDD/qt-quick-plugin-hosting.md) defines the intended
ownership and completion boundaries; the [standalone workbench](../qt-quick/README.md)
is the presentation baseline, not plugin-hosting evidence.

## Observed results and open failure

These are recorded experiment results, not a claim that every repeat passes:

| Test boundary | Observed result | Limit |
| --- | --- | --- |
| Unmodified SDK `AudioPluginHost` | Built and loaded the actual VST3 with its Qt Quick scene embedded in the host editor. | One Linux/X11 SDK host, not a DAW/platform matrix. |
| `tests/run_sdk_host.py --close-method wm` | Native typing, two-movement orbit drag, annotation drag without orbit leakage, height slider, wireframe, animation start/stop, WM editor close while animating, surviving host main window, and native host Ctrl+Q with exit 0 passed. | Real X11/XTest input at DPR 1; not Qt event injection. WM close does not prove Alt+F4. |
| `QtHostingLifecycle`, using JUCE's real VST3 loader | Individual runs passed all 21 checks: two instances, five first-editor reopens, second-editor reopen, offline gain/audio and saved-state restoration, delivery of queued work/timers/deferred deletion, owned Qt application shutdown and reinitialization. | Property-driven lifecycle tests are not native-input tests, realtime audio tests, or module-unload proof. |
| Repeated lifecycle stress | **Intermittent teardown assertion/crash remains unresolved.** The final five-run request stopped at run 2 with SIGSEGV after run 1 passed. | Do not promote individual passes or native `passed` reports to a clean process-lifecycle result. |

The captured assertion is at `juce_AsyncUpdater.cpp:67`, during the plugin's
`Desktop::MouseInputSourceImpl` shutdown under the VST3 `VST3ScopedRunLoop`
library initializer. Debugger evidence: `/tmp/qt-hosting-assert-gdb-1.log`.
An earlier run also encountered one SIGFPE before the final parenting path;
that failure is not established as resolved by later passes.

**Exit 0 and a `result.json` reporting `passed` are insufficient lifecycle
verification.** Inspect the complete process log, including shutdown, for JUCE
assertions and Qt/crash/fatal messages. An assertion-aware
`tests/run_lifecycle.py` wrapper rejects such apparent exit-0 passes, malformed
or contradictory reports, wrong plugin identity and relevant Qt thread-affinity
warnings. Nine non-GUI regression tests cover this gate. This does not fix the
underlying shutdown failure.
The SDK-host runner already rejects actionable assertion/fatal log findings.

## Architecture and runtime constraints

- `HostingProcessor` is a minimal real stereo/mono gain effect with one host
  parameter and float state. Workbench sliders control the synthetic scene,
  **not** the audio gain; lifecycle tests set the gain through the host API.
- `HostingEditor` is a new minimal JUCE `AudioProcessorEditor` shell. Qt owns
  presentation, control input and GPU rendering; no legacy Cycle component
  tree, DSP visualization or mesh interaction is retained or copied.
- Linux parenting uses **JUCE's unmodified, host-initiated `XEmbedComponent`**.
  Qt wraps that container with `QWindow::fromWinId()` and parents the
  `QQuickView` to the foreign window. The adapter supplies native ownership,
  geometry, visibility and mouse-press-to-container keyboard focus; JUCE owns
  XEmbed mechanics. The earlier raw foreign-parent path rendered but failed
  native keyboard delivery in AudioPluginHost and is not the final path.
- Rendering reuses `../qt-quick/qml/Workbench.qml` and `QtQuickSurface` rather
  than maintaining a plugin-only scene. This is a synthetic OpenGL surface,
  not Cycle behavior. QML imports `QtQuick.Controls.Basic` for local control
  choice. The plugin does **not** call the standalone demo's process-global
  `QQuickStyle::setStyle("Basic")` setup.
- The first editor acquires a shared, **plugin-owned `QGuiApplication`**.
  Processors retain it across editor closure; multiple instances share it.
  A pre-existing host Qt application is explicitly rejected, not borrowed.
  The plugin does not run a second blocking Qt `exec()` or quit the host.
- A host-driven **JUCE timer**, nominally every **8 ms**, calls Qt
  `processEvents(AllEvents, 2)` and explicitly services `DeferredDelete`.
  A reentrancy guard prevents nested pumping. The 2 ms argument is not a hard
  execution bound on arbitrary callbacks, and this pump is **not a universal
  QtQuick/VST3 event-loop solution**. The lifecycle host does not call Qt
  `processEvents()` to conceal missing integration.
- Qt callbacks must run on the **actual Qt GUI thread**. JUCE's Linux fallback
  message thread can replace the host's message-thread identity after editors
  close; a JUCE message-thread check or `MessageManagerLock` alone does not
  establish Qt thread affinity. The runtime callback guard checks Qt's owning
  thread. This prevents wrong-thread pumping, not arbitrary-thread teardown.
- Teardown is limited to the owned Qt GUI thread. After all our views/engines
  are destroyed, cleanup calls the **Qt-global** `qmlClearTypeRegistrations()`
  before releasing the owned application. That closed-world cleanup supports
  the observed reinitialization sequence; it is **not Qt coexistence proof**.
  Off-thread processor destruction/library unload remains a blocker.

## Configure and build

Run from the repository root. Use CMake 3.29+, GCC 11, the complete JUCE SDK
source root (including `extras/AudioPluginHost`), and Qt Quick, Quick Controls 2
and OpenGL. The default standalone tests also require Qt Quick Test; use
`-DBUILD_TESTING=OFF` if that test dependency is not wanted. A working X11
desktop and OpenGL 3.2 core driver are required for the validated path.

For this checkout's isolated Qt SDK and installed JUCE source tree:

```sh
CC=/usr/bin/gcc-11 CXX=/usr/bin/g++-11 CMAKE_BUILD_PARALLEL_LEVEL=6 \
cmake -S experiments -B build/experiments \
    -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_CXX_COMPILER=/usr/bin/g++-11 \
    -DCMAKE_PREFIX_PATH="$PWD/build/qt-sdk/6.5.3/gcc_64" \
    -DEXPERIMENT_QT_HOSTING=ON \
    -DEXPERIMENT_QT_HOSTING_LIFECYCLE=ON \
    -DAMARANTH_JUCE_SOURCE_DIR=/home/daven/SDKs/JUCE

cmake --build build/experiments \
    --target QtHostingLifecycle AudioPluginHost --parallel "$(nproc)"
```

Replace `CMAKE_PREFIX_PATH` with your Qt 6 prefix and the JUCE path with your
SDK source root. The configure-time `CC`/`CXX` environment is intentional:
JUCE's nested `juceaide` configuration otherwise selected the system GCC 9 on
this machine despite the outer C++ compiler selection, causing a build failure.
The literal configure-time parallel limit of 6 matches the recorded machine;
adjust it for the current host or a lower memory-safe limit. The build command
queries the current host rather than assuming six CPUs everywhere.

`QtHostingLifecycle` builds the VST3 as a dependency; the command also builds
the SDK's `AudioPluginHost`. Neither target installs the plugin. Debug artifacts
with the default single-configuration build are:

```text
build/experiments/qt-hosting/QtQuickHostingPlugin_artefacts/Debug/VST3/Amaranth Qt Hosting Lab.vst3
build/experiments/qt-hosting/QtHostingLifecycle_artefacts/Debug/QtHostingLifecycle
build/experiments/qt-hosting/AudioPluginHost/AudioPluginHost_artefacts/Debug/AudioPluginHost
```

Hosting switches default OFF and belong to the independent experiments build;
production builds gain no mandatory Qt/JUCE hosting SDK discovery. This work
uses the existing SDKs without vendor patches, SDK-root modifications, or
system-package changes. Local SDK resolution/build RPATH is **not** a deployment
or redistributable packaging test; Qt/JUCE licensing and runtime bundling need
separate review.

## Reproduce the focused lifecycle sequence

Use the assertion-aware gate for repeatable verification (requires the same
idle X11 desktop as the native-input test):

```sh
QT_QPA_PLATFORM=xcb python3 experiments/qt-hosting/tests/run_lifecycle.py \
    --host build/experiments/qt-hosting/QtHostingLifecycle_artefacts/Debug/QtHostingLifecycle \
    --plugin "$PWD/build/experiments/qt-hosting/QtQuickHostingPlugin_artefacts/Debug/VST3/Amaranth Qt Hosting Lab.vst3" \
    --output build/experiments/lifecycle-proof --repeat 5

PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover \
    -s experiments/qt-hosting/tests -p 'test_run_lifecycle.py' -v
```

The raw loader command below generates the SDK host graph as well as lifecycle
evidence. It is useful for diagnosis, **not an assertion-aware pass gate**:

```sh
QT_QPA_PLATFORM=xcb \
build/experiments/qt-hosting/QtHostingLifecycle_artefacts/Debug/QtHostingLifecycle \
    --plugin "$PWD/build/experiments/qt-hosting/QtQuickHostingPlugin_artefacts/Debug/VST3/Amaranth Qt Hosting Lab.vst3" \
    --output build/experiments/qt-hosting/lifecycle-artifacts \
    > build/experiments/qt-hosting/lifecycle.log 2>&1
```

Read `lifecycle.log` through process shutdown, then inspect
`lifecycle-artifacts/result.json`. The loader also writes `embedded-window.png`,
`plugin-description.xml` and `hosting.filtergraph`. Its audio check processes
64-sample stereo blocks at 48 kHz offline; it does not exercise an audio device
or establish realtime safety. Window image changes prove that edits reached
rendering, not golden-image visual correctness.

The saved graph must identify the **canonical `.vst3` bundle**, not its internal
`Contents/x86_64-linux/*.so`. It contains the absolute bundle path and requests
an open editor (`uiopen_Normal=1`). Regenerate it if the build moves.

## Launch the actual SDK host

After generating the graph, a basic manual launch is:

```sh
QT_QPA_PLATFORM=xcb \
build/experiments/qt-hosting/AudioPluginHost/AudioPluginHost_artefacts/Debug/AudioPluginHost \
    "$PWD/build/experiments/qt-hosting/lifecycle-artifacts/hosting.filtergraph"
```

No plugin installation or global scan is required: the graph loads the absolute
plugin bundle. For the recorded native-input sequence, close manual test hosts
first and run:

```sh
python3 experiments/qt-hosting/tests/run_sdk_host.py \
    --host build/experiments/qt-hosting/AudioPluginHost/AudioPluginHost_artefacts/Debug/AudioPluginHost \
    --graph build/experiments/qt-hosting/lifecycle-artifacts/hosting.filtergraph \
    --output build/experiments/qt-hosting/sdk-host-artifacts \
    --close-method wm
```

This needs Python 3, `libX11`, `libXtst`, `gnome-screenshot`, and an unlocked,
**idle X11 desktop at DPR 1**. Pillow is optional for a native-size crop.
The runner takes foreground focus and types real keys: do not use the keyboard
or mouse, and do not run other focus-sensitive GUI tests concurrently.
It reads plugin diagnostics via `AMARANTH_QT_HOSTING_TRACE`, not by injecting
Qt input events.

Inspect `sdk-host-artifacts/result.json` and `sdk-host.log`. The bounded runner
verifies the native WM close, surviving visible host main window, native Ctrl+Q
exit 0, log cleanliness and cleanup; SIGTERM/SIGKILL cleanup is a failure, not
graceful-shutdown proof. `--close-method alt-f4` is a separate reproduction
path with known failed runs; a WM-close pass does not validate that shortcut.

**Privacy:** full-desktop captures can include unrelated private windows.
Keep screenshots, logs and traces under ignored `build/` output; the runner
also adds artifact-local ignore rules. Do not display these captures inline,
upload them, or commit them without deliberate review.

## Final verification artifacts (2026-10-21)

- `build/experiments/sdk-host-final/result.json`: native SDK-host sequence passed,
  including WM editor close while animating and native Ctrl+Q exit 0; log gate clean.
- `build/experiments/lifecycle-final/result.json`: stress gate failed. Run 1 passed;
  run 2 exited with signal 11 after both runtime cleanup messages. Its native
  report nevertheless says `passed`, demonstrating why the process gate matters.
- `build/experiments/lifecycle-gdb-final.log` and `lifecycle-gdb-stress-{1..4}.log`:
  five subsequent debugger runs did not reproduce the crash; no crash stack was
  obtained. The earlier AsyncUpdater assertion stack remains separate evidence.
- Standalone `QtQuickWorkbenchInteractions` CTest and all nine lifecycle-wrapper
  unit tests passed after the shared-scene extraction and final runtime guard.

Editor destruction forces one final diagnostics snapshot. After detachment the
JUCE timer may move to its fallback thread and Qt polling deliberately stops.
The SDK close test requires a fresh close snapshot, then accepts that final
snapshot while independently checking the PID-owned main window and live host.
It does not force wrong-thread Qt pumping to keep diagnostics fresh.

## What remains unproved

The shutdown assertion and off-thread unload must be resolved before treating
this as a reliable runtime boundary. A host already running compatible Qt
could potentially offer lower-latency native event-loop integration than this
periodic pump, but that case is currently rejected and no latency benefit has
been measured here. It would not remove the unload/thread-affinity blocker.

Also unproved: realtime audio operation, arbitrary DAWs and other Qt plugins,
mixed/high DPI, IME and host-shortcut arbitration, pointer capture outside the
editor, lost/recreated graphics contexts, native Wayland, macOS, Windows, and
redistributable packaging. The standalone workbench and the successful native
SDK-host run do not close those gaps or authorize a Cycle migration.
