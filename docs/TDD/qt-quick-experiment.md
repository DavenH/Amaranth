# Qt Quick GPU composition experiment

Status: implemented and validated as an isolated demo (2026-10-18).
This is a framework evaluation, not a Cycle UI port.

## Contract and boundaries

Create an independently configurable `experiments/` project in the monorepo.
It must not require JUCE, IPP, VST SDKs, `.env`, or production application builds.
Root-project integration is optional and OFF by default. Individual experiments
have explicit dependency switches; normal builds never discover Qt.

Authoritative implementations are Qt Quick Controls for interaction, layout,
text editing and focus; Qt Quick for scene composition; and Qt OpenGL for a
small synthetic GPU surface. No Cycle graph, mesh, interaction, rasterization,
or DSP behavior is copied or approximated. The procedural sample is explicitly
not a synth, mesh editor, product port, or domain-parity test.

A QQuickFramebufferObject owns the custom viewport. Its renderer owns its FBO,
shader and immutable geometry on Qt's render thread. `synchronize()` copies only
small scalar UI parameters while Qt blocks the GUI thread. Uniform-only updates
must not recreate geometry, shaders or framebuffer resources; resizing may
recreate the framebuffer. The viewport draws to its own depth-tested target,
and Qt Quick composites ordinary interactive 2D items above it. OpenGL state
is reset at the Qt boundary. Resources are destroyed with renderer/context
lifecycle, not arbitrary GUI callbacks.

This deliberate first slice forces Qt Quick's OpenGL backend. It evaluates
reuse of existing OpenGL renderers, not Metal/Vulkan portability. It requires
neither Qt Quick 3D nor a proprietary 3D module. A later backend-neutral
experiment can evaluate Qt RHI separately.

## Visual and interaction specification

A roughly 1200x800 dark workbench allocates most width to a GPU viewport and
about 300 px to an inspector. Compact header and status rows identify the
experiment and actual backend. Opaque typography panels and native/distance-
field toggles allow text review at real 1x display size; native mode is not
claimed to guarantee Pango LCD coverage. Controls use Qt Quick Controls rather
than hand-drawn imitations. Match the repository's restrained dark palette,
12–14 px labels, 18 px headings, and 8/16/24 px spacing rhythm.

Viewport interaction: drag to orbit, wheel to zoom, reset view; sliders change
height and animation phase; an explicit switch enables animation. Keyboard-
editable text and focusable controls exercise Qt's actual editing machinery.
A draggable 2D annotation demonstrates composition and event routing above the
GPU item. It is a demonstration annotation, not copied mesh-selection logic.

## Slices and completion

1. Isolated experiment CMake project, optional root integration, dependency
   setup documentation and no production SDK discovery.
2. Small C++ GPU item with stable geometry and uniform-driven rendering.
3. QML workbench with actual controls, text modes, overlays and interaction.
4. Focused Qt Quick sequence tests, timed screenshot launch, native-size visual
   review and resize checks. Tests must replay events, not merely getters.
5. Refactor/style/diff review and record measured validation below.

Completion proves a runnable Qt Quick composition demo on this Ubuntu host.
It does not prove production audio integration, Cycle interaction parity,
DAW embedding, accessibility completeness, macOS behavior or renderer migration.
No experiment is added to shipping targets and no production code is deleted.

## Implementation and validation evidence

All five demo slices above are complete. Build/run/setup instructions live in
`experiments/README.md` and `experiments/qt-quick/README.md`.

- Independent Debug configure and build succeeded using GCC 11 and Qt 6.5.3.
  Explicit build parallelism was six, matching the current host's `nproc`.
  The optional SDK/installer is confined to ignored `build/qt-sdk/` (~672 MB);
  no system packages or production SDK configuration were changed.
- Native screenshot: `build/experiments/qt-quick-demo.png`, 1200x800 at 1x.
  `QSG_INFO=1` confirms the threaded Qt Quick scene graph and OpenGL 3.2 on
  NVIDIA GeForce GTX 1080 Ti. Logs: `/tmp/qt-quick-demo.log`. Native-size review
  found and corrected initial surface cropping by moving the default camera
  back; reviewer-found loop discontinuity was corrected in the shader period.
- `ctest --test-dir build/experiments --repeat until-fail:3 --output-on-failure`
  passed three consecutive runs. Qt Quick checks cover two orbit updates,
  zoom limits/reset, overlay event isolation, keyboard editing/focus traversal,
  uniform-driven viewport image changes, wireframe, animation start/stop,
  text-mode changes and 960x680 / 1200x800 / 1440x900 layouts.
- A resize test initially waited for a new rendered frame when dimensions had
  not changed. It now waits for layout polish and observable content geometry.
  No product interaction was weakened to accommodate the test.
- An empty `EXPERIMENT_QT_QUICK=OFF` independent configuration builds without Qt
  or production dependencies. Reconfiguring the normal standalone preset
  leaves `AMARANTH_BUILD_EXPERIMENTS=OFF` and discovers no Qt SDK.
- Review separated application setup/capture, QML composition, controls,
  viewport interaction and render-thread ownership. Largest C++ file is
  `SurfaceViewport.cpp` at 297 lines; it owns one item/renderer pair. No graph,
  runtime, audio, or mature Cycle policy was added here. CPU grid generation
  has no scalar `std` math transforms; nonlinear surface math is in GLSL.
- `git diff --check` passes. `clang-tidy` is unavailable. No production
  renderer or application behavior changed as part of the experiment.

## Remaining evaluation, outside the demo's completion

- Actual Cycle command/model/undo integration without copied domain behavior.
- DAW-hosted native windows, editor reopen/multi-instance lifecycle and deployment.
- macOS and backend-neutral Metal/Vulkan/RHI composition.
- Controlled Qt-versus-Pango LCD text comparison, mixed-DPI movement, accessibility
  and production rendering/interaction cost measurements.

These remain open; a successful OpenGL demo is not a completed migration design.
