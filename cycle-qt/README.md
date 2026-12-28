# Cycle v1 frontend in Qt Quick

**Goal: render and operate the original Cycle v1 frontend in Qt Quick**, with
95–98% visual/workflow recovery and native font antialiasing excepted.

The native app uses the original JUCE instrument, DSP, document and shared
presentation/interaction services. It supports real preset loading/saving, audio,
keyboard and synth transport, the original workspace regions, and the implemented
2D/3D authoring workflows. Qt owns toolkit input, windows and GPU lifecycle.

The supported synth frontend is implemented and verified against the approximate
parity goal. The migration plan records the specific compact/rendering limits and
unmeasured physical latency/FPS; this is not a claim of perfect platform parity.
General sample spectral workflows and plugin hosting remain outside current scope.

The [active migration plan](../docs/TDD/cycle-v1-qt-quick-migration.md) is the single
source for current status, verification limits and priorities.

## Build

Use the root `.env`/SDK setup. Qt 6.5+ Quick, Quick Controls 2, Quick Dialogs and ShaderTools are
required; algorithm tests also need Catch2. Qt remains opt-in.

Current Ubuntu configuration (GCC 11, isolated Qt SDK):

```sh
cmake --preset standalone-debug \
    -DCMAKE_C_COMPILER=/usr/bin/gcc-11 \
    -DCMAKE_CXX_COMPILER=/usr/bin/g++-11 \
    -DAMARANTH_BUILD_CYCLE_QT=ON \
    -DBUILD_TESTING=ON \
    -DCMAKE_PREFIX_PATH="$PWD/build/qt-sdk/6.5.3/gcc_64"
cmake --build --preset standalone-debug \
    --target CycleQt \
    --parallel "$(nproc)"
```

Agents must query `nproc` first and pass its literal result when shell substitution
is unavailable. Query each host; on macOS use `sysctl -n hw.logicalcpu`.

## Run and capture

```sh
build/standalone-debug/cycle-qt/CycleQt
build/standalone-debug/cycle-qt/CycleQt cycle/content/presets/Epiano2.cyc
build/standalone-debug/cycle-qt/CycleQt --capture build/cycle-native.png
build/standalone-debug/cycle-qt/CycleQt --quit-after 1500
```

Default preset: `SimpleBass.cyc`. Ctrl+O opens another preset; File provides
New, Open, Save, Save As and Revert through the real document owner. The browser
supports local metadata/search, selection and preset navigation. The keyboard and
synth transport use the original engine and available audio device.

Time/Red/Blue/Pan and source/effect controls edit production state. Shared semantic
history supplies Ctrl+Z/Ctrl+Shift+Z where the original command has an inverse;
original no-undo commands preserve unrelated history. The implemented authored
canvases expose the shared selection, scalar inspector and gesture owners, with
checked input retirement on load, replacement, preview and closure.

In curve views, wheel zooms horizontally, Ctrl/Command+wheel zooms vertically and
Shift+wheel pans. Navigation reuses prepared owning products. Waveform/spectral
views share one graphics coordinator; the original surface material and ragged
strip fallback retain their shared preparation rules. Workspace grips use the
original split constraints without document/history edits.

IR supports real WAV load/unload separately from its authored mesh and loaded
source. General sample spectral/modelling/deconvolution workflows remain unsupported.
Guide and the supported authored surfaces include their real editing workflows.
Local C/E and Edit→Extrude use the shared owning topology operations. See the
migration plan for exact source-family coverage and compact/rendering/performance
qualifications.

`--capture` captures the Qt window and exits. Do not globally force a graphics
backend; the views use native Qt scene-graph geometry, not the experiment's FBO.

## Current ownership

- The application composes one production `CycleEngineBootstrap`, one borrowing
  `PresetSession`, and borrowing `PresetViewModel` projections. No hidden Cycle
  panels/interactors/Initializer or independent native mesh/morph/guide model.
- Production Document/MeshLibrary/guide owners retain persistence and resources;
  the mature rasterizer creates the raw selected cross-section.
- `SessionHistory` owns the shared semantic coordinate, membership and parameter
  stack; no actions retain view widgets. Original no-undo policies remain explicit.
- `PresetViewModel`, `WaveshaperCurveModel`, and `IrModellerCurveModel` publish owning
  `NumericCurveSource` layers. One viewport/renderer reuses shared grid/curve geometry,
  independently caching source/sample layers and sample-axis metadata. Effect pulls
  run after the current notification round; static backgrounds remain cached.
- `IrModellerGraphicItem` translates the shared original prepared-IR underlay, not FFT
  or filter logic. Its immutable frame changes only with real products or viewport.
- `EffectPanelModel` and `EffectRow.qml` share direct-effect projection/composition;
  concrete effect models supply owner/presenter facts, not kind branches. EQ uses
  shared original staggered geometry; dynamic names do not repaint the backdrop.
- `UnisonPanelModel` borrows the session's shared `UnisonEditorState`; indexed voice
  edits use the real owner without aggregate voice snapshots or undo actions.
- `KeyboardPanelModel` borrows AudioHub MIDI state and uses `CycleKeyboardInput`,
  shared with the original caller. Qt paints immutable geometry/state snapshots
  using the shared original atlas presentation; audio callbacks only mark state dirty.
- `ConsoleModel` borrows the repository sink and delegates priority/fade behavior
  to `ConsoleState`. `ConsoleItem` paints shared original geometry/atlas with native
  glyphs from immutable snapshots; actual error events are delivered once.
- `ModulationPanelModel` borrows the real routing service; shared matrix presentation
  supplies geometry, labels and menus. Menu caches follow membership/layout changes,
  not mapping-only clicks. Utility updates retain the table/background.
- `Main.qml` places the migrated regions through the original `CycleLayout`.
  Morph/cube/master/effect-row geometry and formatting are shared with original callers;
  the old diagnostic control/sidebar QML is deleted. The delivered inventory names
  supported interactions and the intentionally excluded original unfinished tools.

## Algorithm validation

The established migration UI, view-model, pixel-comparison and QuickTest corpus
is retired. Tests cover shared numerical/BLAS operations and complex algorithms;
do not recreate per-panel UI suites or event/lifecycle matrices. UI changes can
use source review and a targeted manual capture when useful.

The one retained Qt-local test file checks sparse coordinate inverse composition,
alias refinement, atomic conflict rejection and net-zero cancellation. It creates
no application window and needs no preset or frozen reference:

```sh
cmake --build --preset standalone-debug --target CycleNativeDocument_tests --parallel "$(nproc)"
build/standalone-debug/cycle-qt/CycleNativeDocument_tests '[coordinate-history]'
```

BLAS, buffers, transforms and shared mesh/DSP algorithms remain tested at their
authoritative `lib/` and `cycle/` boundaries. For example:

```sh
build/standalone-debug/lib/AmaranthLib_tests '[vecops]'
```

Do not run an unfiltered suite or launch multiple application windows for an
ordinary UI edit. The generic `scripts/run_cycle_qt_isolated.py` launcher remains
available for nondisruptive manual app captures; it has no test-host dependency.

Optional mesh/copy diagnostics: configure `-DAMARANTH_ENABLE_MESH_DIAGNOSTICS=ON`
consistently before building operation-count tests. Do not use instrumented builds
for realtime performance measurements.

Keep validation totals and historical launch reports out of this README. The
active plan links current logs; older detailed proof is archived for targeted lookup.
