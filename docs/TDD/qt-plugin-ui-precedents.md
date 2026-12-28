# Qt plugin UI precedents

Status: reviewed research, 2026-10-20. Source/documentation inspection only;
these plugins were not built or run for this review. This note records evidence
and experiment constraints, not production readiness or authorization to extend
runtime code.

No convincing maintained, public-source production JUCE + QtQuick plugin example
was found. A direct, DAW-tested demonstration exists, but its limitations matter.
Standalone Qt applications and Qt-based plugin hosts do not establish that their
own Qt interfaces work as plugins inside arbitrary DAWs.

## What the precedents prove

| Precedent | What it proves | What it does not prove / constraints |
| --- | --- | --- |
| **JUCE x Qt / `jucexqt`** [J1] [J2] [J3] [J4] | Direct **QtQuick `QQuickView`** inside a JUCE plugin editor. The author's 2023 report verifies macOS AU/VST3 operation in Logic Pro/Ableton Live and testing with AU Lab; this is reported upstream evidence, not our validation. JUCE retains the host-facing editor; `ComponentMovementWatcher` tracks peer/geometry/visibility and `QWindow::fromWinId(peer->getNativeHandle())` supplies the native parent. | A 2023 hackathon demo, not a maintained production reference. Documented configuration needs Qt 6.5 Cocoa patches; current Qt patch status was not established. Conditional `QGuiApplication` creation sets `AA_PluginApplication` but explicitly leaves ref-count/disposal unfinished. The adapter/editor provides no explicit Qt `exec()`/`processEvents()` pump: macOS success is not a Linux event-loop recipe. Fallback is `QRasterWindow`, **not Widgets**. Example license: BSD-3-Clause; Qt/JUCE licenses are separate. |
| **synthv1** [S1] [S2] [S3] | Real maintained **Qt Widgets LV2 synthesizer**, with 2026 activity and Qt 6 preference/Qt 5 fallback. Linux/X11 embedding reads `LV2_UI__parent`, creates `winId()`, reparents the widget's `QWindow` through `fromWinId()`, and negotiates size. Host-called LV2 idle runs `QApplication::processEvents()`. Owned application is reference-counted at **DSP plugin instantiation/cleanup**; an existing application is borrowed. | Not QtQuick or JUCE, nor AU/VST3/macOS evidence. Source also has a Windows LV2 path, not a verified Windows host matrix. UI requires LV2 `instance-access`, constraining independent-process UI bridging. Its external-UI variant is not evidence of a separate Qt process. Runtime creation sets `QT_NO_GLIB=1`; this process-global choice is not a universal prescription. GPL-2.0-or-later: study contracts, **do not copy code into our implementation**. |
| **QMidiArp LV2 modules** [Q1] [Q2] [Q3] | Real maintained **Qt Widgets LV2 MIDI** arpeggiator/sequencer/LFO plugins, with 2026 activity and Qt 5/6 builds. X11 native parenting uses `winId()`/`fromWinId()`; host idle calls `QApplication::processEvents()`. Owned application is reference-counted at **UI instantiation/cleanup**; cleanup sends UI-down before widget destruction/runtime release. | MIDI processing, not an audio effect or QtQuick example. No cross-platform AU/VST3 result. Runtime helper explicitly credits synthv1: these are related precedents, not independent solutions to Qt coexistence. RobTk/OpenGL alternatives are not QtQuick. GPL-2.0-or-later: **no code copying**. |
| **Carla Rack/Patchbay** [C1] [C2] [C3] [C4] | Real LV2/VST2 host-as-plugin with an **external PyQt Widgets process**, pipe-driven communication, and its own Qt application loop. Optional Linux/X11 VST embedding passes `CARLA_PLUGIN_EMBED_WINID`; frontend forces `xcb` and reparents its native widget. PyQt5/PyQt6 frontend branches exist. | **Not in-process JUCE + Qt**, not QtQuick. LV2 UI follows external-UI/show-interface handling, not proof of the same embedded path. Carla's hosted VST3/AU formats are not its exported plugin formats. Linux/X11 reparenting does not establish Windows/macOS/native-Wayland embedding. GPL-2.0-or-later, plus separate binding/runtime licensing considerations. |
| **DISTRHO/DPF examples** [D1] [D2] [D3] | Maintained framework exposes native-parent and external-element/process lifecycle boundaries. `ExternalUI` documents experimental KDE `kdialog`/D-Bus IPC; current source enables MPV testing instead. `EmbedExternalUI` demonstrates native-parented **webview** create/resize/idle/destroy. | Neither is a maintained embedded Qt/QtQuick runtime implementation. KDE branch is disabled in current example. Source warns about fixed FIFO naming, locale-sensitive encoding and blocking FIFO open. Framework format support is not a tested Qt compatibility matrix. Inspected example code is ISC-style permissive; hypothetical Qt frontend licensing is separate. |

LMMS's internal `PluginView`/`QWidget*` API [L1] lives inside its own Qt host;
it does not demonstrate exporting those editors as Qt-backed VST3/AU plugins.

## Design consequences for the first Linux experiment

1. **Keep the boundary narrow.** JUCE owns VST3 loading/editor contracts; Qt owns
   `QQuickView`, input and rendering. Reuse the BSD example's native parenting,
   peer-change and visibility pattern, not its unfinished runtime lifetime.
   Reparent the Qt child before releasing an old foreign-parent wrapper. The
   stable experiment boundary is one Qt view under a minimal JUCE editor; no
   copied controls, rendering/domain algorithms or hidden legacy UI tree.
2. **Bound the claim and the pump.** First target Linux/X11, Qt 6.5.3 and JUCE
   8.0.4, as scoped in `qt-quick-plugin-hosting.md`. A host-driven GUI-thread pump
   is an experiment informed by the LV2 Widgets precedents, not a validated
   QtQuick/VST3 runtime. Specify dispatch cadence and a per-tick budget; measure
   callback duration, queue backlog and overruns. A Qt deadline is not a hard
   bound on arbitrary callback execution. No second blocking Qt `exec()` loop,
   audio-thread GUI access, or test-host calls to Qt `processEvents()` that hide
   missing plugin integration.
3. **Probe event semantics explicitly.** Exercise posted events, queued calls,
   repeating/single-shot timers and timer drift under input/render load. Enqueue
   more work from callbacks and check queue progress after editor close/reopen.
   Test `deleteLater()`/`DeferredDelete` delivery with destructor counters and
   define posted-event/deferred-delete servicing explicitly: Qt warns that a
   local `processEvents()` loop alone can leave deferred deletion unprocessed
   [E1]. Force nested dispatch attempts, verify a reentrancy guard, and check for
   teardown/use-after-free during callbacks. Count deliveries/destructions and
   record timing/backlog; a responsive screenshot is insufficient evidence.
4. **Make lifetime ownership observable.** Distinguish owned from borrowed Qt
   application; never delete host-owned Qt, create one application per editor,
   quit the host, or use a process-exit leak as lifecycle proof. Test two
   processors/editors, repeated close/reopen, continued audio/state with editors
   closed, and dispatch cancellation/draining before destruction. Qt GUI-thread
   and object-destruction rules remain binding [E2]. Coexistence and module
   unload/shutdown on other threads remain unresolved until separately tested.
5. **Use real plugin loading.** First test host is the **SDK's unmodified JUCE
   AudioPluginHost**, loading an actual VST3 artifact. Also use a focused
   repeatable loader through JUCE's real VST3 loader for lifecycle, multi-instance
   and audio/state sequences. Record host/SDK/plugin versions, display backend,
   commands and results separately for both; constructing our editor directly
   or running the standalone Qt demo does not satisfy this boundary.
6. **Do not generalize a pass.** Native parenting can fail or return null [E3].
   Widgets pumping does not prove QtQuick scene-graph scheduling; `QQuickWidget`
   also has distinct offscreen-render/threaded-loop limitations [E4]. Linux/X11
   success would not prove native Wayland, macOS, Windows, arbitrary DAWs,
   mixed-DPI/focus/IME behavior, Qt coexistence, or production unload correctness.
   Confirm Qt/JUCE/module/deployment licensing separately [E5].

## Primary sources

Repository source links below are pinned to the reviewed revisions. Upstream
articles and Qt API documentation are primary references, not execution results.

[J1]: https://www.qt.io/blog/juce-x-qt
[J2]: https://github.com/torarnv/jucexqt/blob/be9c5e24c1ad35c691a8fd59500ffa7dfcb7c23b/README.md
[J3]: https://github.com/torarnv/jucexqt/blob/be9c5e24c1ad35c691a8fd59500ffa7dfcb7c23b/QtComponent.cpp
[J4]: https://github.com/torarnv/jucexqt/blob/be9c5e24c1ad35c691a8fd59500ffa7dfcb7c23b/PluginEditor.cpp
[S1]: https://github.com/rncbc/synthv1/blob/92142b32a17dd9f11b0c336858a75e13834b51e7/src/synthv1_lv2ui.cpp
[S2]: https://github.com/rncbc/synthv1/blob/92142b32a17dd9f11b0c336858a75e13834b51e7/src/synthv1_lv2.cpp#L406-L444
[S3]: https://github.com/rncbc/synthv1/blob/92142b32a17dd9f11b0c336858a75e13834b51e7/CMakeLists.txt
[Q1]: https://github.com/emuse/qmidiarp/blob/8ae828a92ddd90a16d479785b37c372570961974/src/arpwidget_lv2.cpp#L512-L725
[Q2]: https://github.com/emuse/qmidiarp/blob/8ae828a92ddd90a16d479785b37c372570961974/src/CMakeLists.txt#L197-L317
[Q3]: https://github.com/emuse/qmidiarp/blob/8ae828a92ddd90a16d479785b37c372570961974/CMakeLists.txt
[C1]: https://github.com/falkTX/Carla/blob/97a9e0740baf6df2df942495c02532a624c44682/README.md
[C2]: https://github.com/falkTX/Carla/blob/97a9e0740baf6df2df942495c02532a624c44682/source/backend/engine/CarlaEngineNative.cpp#L1236-L1259
[C3]: https://github.com/falkTX/Carla/blob/97a9e0740baf6df2df942495c02532a624c44682/source/frontend/carla-plugin#L397-L628
[C4]: https://github.com/falkTX/Carla/blob/97a9e0740baf6df2df942495c02532a624c44682/source/plugin/carla-lv2-ui.cpp
[D1]: https://github.com/DISTRHO/DPF/blob/4238e1c7f0351bbe488d79f0899c540543ac7583/examples/ExternalUI/README.md
[D2]: https://github.com/DISTRHO/DPF/blob/4238e1c7f0351bbe488d79f0899c540543ac7583/examples/ExternalUI/ExternalExampleUI.cpp
[D3]: https://github.com/DISTRHO/DPF/blob/4238e1c7f0351bbe488d79f0899c540543ac7583/examples/EmbedExternalUI/EmbedExternalExampleUI.cpp
[L1]: https://github.com/LMMS/lmms/blob/4fde529fb37115c327daadac8506870e92724f3a/include/Plugin.h
[E1]: https://doc.qt.io/qt-6/qcoreapplication.html#processEvents
[E2]: https://doc.qt.io/qt-6/threads-qobject.html
[E3]: https://doc.qt.io/qt-6/qwindow.html#fromWinId
[E4]: https://doc.qt.io/qt-6/qquickwidget.html#performance-considerations
[E5]: https://doc.qt.io/qt-6/licensing.html
