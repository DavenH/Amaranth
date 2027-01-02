# Semantic Code Map

Use this index to choose the first directory or interface to inspect.

Run `python3 scripts/check_code_map.py` after editing this file.

## Maintenance Contract

- Map source boundaries, entry points, reusable cores, and canonical workflows.
- Do not add every implementation sibling, test, fixture, asset, preset, or generated file.
- Update the map in the same change that alters a mapped role or path.
- Replace stale entries and merge overlapping entries before adding new ones.
- Keep at most 100 mapped entries and 240 total lines; the checker enforces both budgets.
- Prefer a feature route below when several files collaborate on one behavior.

## Root And Build

- `CMakeLists.txt`, `CMakePresets.json` — Root build graph, platform flags and canonical build and test presets.
- `cmake/AmaranthVersion.cmake`, `scripts/plugin_build.py`, `scripts/deploy_plugins.py` — VST3 versions, provenance, publication and rollback.
- `.clang-tidy` — Repository lint policy for handwritten C++; exclude generated JUCE sources.
- `README.md` — Product overview, dependency setup, builds, tests, and packaging entry point.
- `AGENTS.md` — Compact always-loaded agent router; keep detailed or conditional guidance elsewhere.

## Strata (DAW)

- `daw/src/Import/`, `daw/src/Import/FlpSamples.cpp`, `daw/src/Import/FlpSlides.cpp`, `daw/src/Import/FlpSytrus.cpp`, `daw/src/Hosting/FlStudioState.cpp` — FLP score, Inlay sample maps, slide curves, insert matches, Cycle recall and Sytrus pitch routing.
- `daw/src/Main.cpp`, `daw/src/UserSettings.h`, `daw/src/Hosting/` — Strata startup, settings, sessions, scans, build selection, relinking, probes and shared-memory plugin helpers.
- `daw/src/UI/PluginMenu.cpp`, `daw/src/Hosting/EditorWindow.cpp`, `daw/src/UI/ParameterEditor.cpp` — Plug-in and build menus, Inlay discovery, hosted views, local preferences and grouped parameter controls.
- `daw/src/UI/StepEditor.cpp`, `daw/src/UI/StepView.cpp`, `daw/src/Project/Kit.h`, `daw/src/Playback/StudioKit.cpp` — Steps gestures, velocity, drum lanes, timing, clip previews, built-in voices and per-lane samples.
- `daw/src/Hosting/VoiceTargets.h`, `daw/src/Hosting/VoiceTargets.cpp`, `daw/src/Hosting/Automation.h`, `daw/src/UI/Automation.cpp` — VST3 state requests, per-voice target discovery, hosted parameter menus and slot-bound automation lanes.
- `daw/src/UI/AutomationRecorder.h`, `daw/src/Project/AutomationTake.h` — Cursor-synced CC fader, touch recording, reduction and curve splicing.
- `daw/src/Project/AutomationFit.h`, `daw/src/UI/Simplify.cpp` — Error-bounded rational quadratic fitting and automation preview.
- `daw/src/UI/XYRecorder.h`, `daw/src/Project/AutomationLane.h` — Track volume, pan and CC curves, XY audition and recording across clips and gaps.
- `daw/src/UI/Trackpad.h`, `daw/src/UI/Trackpad_mac.mm` — Trackpad axis detection for independent time and pitch zoom.
- `daw/src/Playback/OutputClock.h`, `daw/src/UI/AudioSettings.cpp`, `lib/src/Midi/PlaybackCursor.h` — Output preferences, monitoring and audible cursor timing.
- `daw/src/UI/Ruler.cpp`, `daw/src/UI/ClipSelection.cpp`, `daw/src/Project/ClipPlacement.cpp` — Scrubbing, snapping, loops, lane selection and collision-free group movement.
- `daw/src/UI/`, `daw/src/UI/Automation.cpp`, `daw/src/UI/SpectrumLane.cpp`, `daw/src/UI/Versions.cpp`, `daw/src/UI/NoteReview.cpp`, `daw/src/UI/MidiTransferView.cpp`, `daw/src/UI/HistoryTimeline.cpp`, `daw/src/UI/EditHistory.cpp`, `daw/src/UI/HistoryTree.cpp`, `daw/src/UI/HistoryChange.cpp` — Arrangement, automation, channel signals, edit history sidebar, score comparisons and MIDI retrieval.
- `daw/src/UI/TrackHeader.cpp`, `daw/src/UI/Mixer.cpp`, `daw/src/UI/ConnectionMenu.cpp`, `daw/src/UI/ConnectionPanel.cpp` — Channel layout, gain, meters, inserts, routing editors and playhead CC values.
- `daw/src/UI/Icons.cpp`, `lib/src/UI/ToolbarIcons.cpp`, `daw/src/UI/Surface.cpp`, `lib/src/UI/InstrumentTheme.h` — Shared rotary and fader drawing, toolbar icons, Fold and Mesa themes.
- `daw/AGENTS.md`, `daw/README.md`, `scripts/daw_happy_arp.py` — Composition, mixing, scripting, builds, tests and a linked MIDI pattern demo.
- `daw/src/Commands/`, `daw/src/Commands/Recovery.cpp`, `daw/src/Commands/HistoryAudition.cpp`, `daw/src/Commands/MidiTransfer.cpp`, `daw/src/Project/`, `daw/src/Project/Connection.h`, `daw/src/Project/RevisionStore.cpp`, `daw/src/Project/History.cpp`, `daw/src/Project/NoteComparison.cpp`, `daw/src/Project/MidiMerge.cpp`, `daw/src/Project/MidiLineage.cpp` — Commands, routing validation, archives, recovery, version history, isolated audition and MIDI comparison and merge.
- `daw/src/Commands/PluginEdits.cpp`, `daw/src/Project/EditJournal.h`, `daw/src/Project/EditJournal.cpp`, `daw/src/Project/JournalFile.cpp`, `daw/src/Project/HistoryFile.cpp`, `daw/src/Project/HistoryExport.cpp` — Hosted edit capture, per-variation undo, verified local history and export.
- `daw/src/Project/AudioAsset.h`, `daw/src/Playback/AudioClips.h`, `daw/src/Playback/SampleAudition.h` — Shared recordings, overlap playback and live cues.
- `daw/src/UI/AudioPreview.h`, `daw/src/UI/ClipEditor.h`, `daw/src/UI/AudioEditing.cpp`, `daw/src/UI/SampleLibrary.h`, `daw/src/UI/SampleBrowser.h`, `daw/src/Hosting/SampleTransfer.cpp`, `sdk/sample-editor/ISampleEditor.h`, `inlay/SampleEditor.cpp` — Clip gain, trims, waveforms, audition, kit picker, insertion and native VST3 file, region and folder transfer.
- `daw/src/Playback/`, `daw/src/Playback/Nodes.cpp`, `daw/src/Playback/Routing.cpp`, `daw/src/Playback/ChannelLink.cpp`, `daw/tests/` — Clip schedules, channel routing, sidechains, Room returns, timing and VST3 tests.
- `daw/src/Playback/Engine.cpp`, `daw/src/Playback/Render.cpp`, `daw/src/Playback/InstrumentGraph.cpp`, `daw/src/Playback/RenderPool.h`, `daw/src/Playback/DeviceRenderPool.cpp` — Mixer routing, WAV export, independent instrument graphs, batch dispatch and device workers.

## Inlay

- `inlay/Patch.h`, `inlay/Processor.cpp`, `inlay/Instrument.cpp`, `inlay/Playback.cpp`, `inlay/Editor.cpp`, `inlay/EnvelopeEditor.cpp`, `inlay/KeyMap.cpp`, `inlay/Waveform.cpp`, `inlay/Tests.cpp`, `scripts/run_inlay.py` — VST3 sampler, shared patch format, pitch analysis, cycle playback, editable ADSR, key map, native editor tests and launch in Strata.

## Stereo Effects

- `effects/`, `effects/Processor.cpp`, `effects/Editor.cpp`, `effects/EditorFonts.h`, `effects/MixedInsert.cpp`, `scripts/check_effects.py`, `effects/tests/EffectBenchmark.cpp` — Nine stereo VST3 inserts, shared typography, wet/dry processing, presets, A/B, Strata checks and benchmarks.
- `effects/Chorus.cpp`, `effects/ChorusEngine.h` — Selectable 2–8 voices per side, cross-channel feedback and mono return.
- `effects/Processor.h`, `effects/MaximizerEditor.cpp`, `effects/GainEditor.h`, `effects/TailEnvelope.cpp` — Dial groups for Chorus, Reverb and Distortion, Maximizer band layout, gain overlays and dB envelopes.
- `effects/Reverb.cpp`, `effects/reverb/`, `effects/reverb/State.cpp`, `effects/reverb/Impulse.cpp`, `effects/reverb/Session.cpp`, `effects/reverb/Editor.cpp`, `effects/reverb/EnvelopeEditor.cpp`, `effects/reverb/SpectralMesh.cpp`, `effects/reverb/Rails.cpp`, `effects/reverb/SpectralEditor.cpp` — Cached Reverb synthesis, stereo linking, offline EQ, paired vertex rails, envelope timing, undo and audition.
- `lib/src/Algo/AutoModeller.cpp`, `lib/src/Algo/AutoModellerInteractor.cpp`, `effects/DistortionModel.cpp`, `effects/DistortionEditor.cpp`, `effects/DistortionControls.h`, `effects/ImpulseLoadDialog.cpp`, `effects/ShaperInputMeter.h` — Distortion stages, shaper meters, IR import, curve fitting, Cycle interactor adapter and worker publication.

## Shared Library

- `lib/src/Automation/SessionTransport.h`, `lib/tests/Support/SocketClient.h` — Local JSON-lines server and test client for Cycle 2 and DAW.
- `lib/src/UI/GrainWash.h`, `lib/src/UI/PlotGrid.h` — Shared plot grids, cached pigment and trace fills for Inlay and effects.
- `lib/src/UI/Properties/`, `lib/src/UI/Properties/RotaryDial.h` — Property rows, precision sliders, value editing, segmented choices and the Cycle 2, Strata and effects dial.
- `lib/src/UI/DialogLookAndFeel.h`, `lib/src/UI/ButtonPainting.h`, `lib/src/UI/HeadingFont.h`, `lib/src/UI/HeadphonePan.h` — Shared dialogs, buttons, Avenir Next font weights with system fallback and pan display.
- `lib/src/Midi/` — Shared MIDI editor, edit history, palette, playback order and controller interpolation.
- `lib/src/Midi/VectorKey.cpp`, `lib/src/UI/Widgets/AmaranthMidiKeyboard.h` — Shared key faces, cutout lighting, strip layout and note state for keyboards and piano rolls.

- `lib/CMakeLists.txt` — Builds AmaranthLib and its tests; reuse its dependency and platform configuration.
- `lib/src/Array/Buffer.h` — Primary numeric buffer abstraction; reuse transforms and reductions before scalar loops.
- `lib/src/Array/VecOps.h` — Platform-vectorized primitives; reuse for bulk math and normalization.
- `lib/src/Algo/`, `lib/src/Algo/PolyphaseSinc.h`, `lib/src/Algo/ConvReverb.h` — FFT, polyphase sinc for Cycle and Inlay, streaming FIR decimation and partitioned convolution.
- `lib/src/Algo/StreamingStft.h`, `lib/src/UI/SpectrumHistory.h`, `lib/src/UI/SignalPreview.h` — Live and offline waveform density, shared Soft Alum colours and STFT views.
- `lib/src/Algo/Pitch/` — Pitch detection and tracking; reused by Oscillo and available to synth features.
- `lib/src/Audio/`, `lib/src/Audio/StereoGain.h`, `lib/src/Audio/SampleStream.h`, `lib/src/Audio/SampleStream.cpp`, `lib/src/Audio/PreparedSlots.h` — Stereo gain and pan, paged playback, audio publication and shared WavePeriodFolding and WavePeriodSpectrum analysis.
- `lib/src/Audio/CycleDsp/`, `lib/src/Audio/CycleDsp/CompressorCurve.h`, `lib/src/UI/CompressorTransfer.h` — Periodic sinc playback, spectral frame interpolation, linked compression and shared gain law.
- `lib/src/Audio/CycleHostControls.h`, `lib/src/Audio/HostParameters.h` — Shared JUCE controls, gestures and block delivery.
- `lib/src/Audio/Filters/` — Filters and delay primitives for node processors.
- `lib/src/Curve/HarmonicCurveTable.h` — Time-domain oscillator projection and sharpness-dependent knot spacing for both Cycle versions.
- `lib/src/Curve/Mesh/`, `lib/src/Curve/Mesh/RailBends.h` — Mesh topology, morph projection and cube-axis rail interpolation.
- `lib/src/Curve/Rasterization/` — Mesh/curve preparation and sampling, including sparse intervals in Sampling/WaveformSampler.cpp.
- `lib/src/Curve/Rasterization/Rasterizer/`, `lib/src/Curve/Rasterization/Builders/CurveWaveformBuilder.h` — Rasterizer interfaces and shared mesh, point-list and envelope baking.
- `lib/src/Curve/Rasterization/EnvelopePlaybackEngine.h` — Shared envelope playback semantics; reuse across apps.
- `lib/src/Inter/` — Mature mesh/curve interaction and collision behavior; reuse or extract, never copy.
- `lib/src/UI/Panels/` — Shared panels/renderers; GLSurfaceCache owns baked 3D surfaces and framebuffer read bounds.
- `lib/src/UI/Widgets/` — Shared controls and display widgets; check here before adding app-local controls.
- `lib/src/App/Doc/` — Shared document and serialization support; reuse for persistent app state.
- `lib/tests/` — Shared library contracts for buffers, DSP, mesh, rasterization, interaction, and UI support.
- `lib/JuceLibraryCode/` — Generated JUCE amalgamations; compile as vendored code and never refactor or format.

## Cycle 1

- `cycle/README.md` — Technical model of Cycle's mesh synthesis, layers, envelopes, effects, and signal path.
- `cycle/CMakeLists.txt` — Cycle standalone/plugin targets and tests; reuse its plugin-client build wiring.
- `cycle/src/App/`, `cycle/src/App/CyclePlugin.cpp` — Startup, automation, files, presets and grouped DAW parameters.
- `cycle/src/App/Initializer.h` — Main Cycle composition root; inspect for service ownership and app wiring.
- `cycle/src/Audio/` — Synth source and product audio orchestration; authoritative Cycle 1 signal behavior.
- `cycle/src/Audio/Effects/` — Mature effect implementations; reuse/extract for Cycle 2 parity rather than recoding.
- `cycle/src/Audio/Voices/` — Voice rendering and state; authoritative oscillator and per-voice behavior.
- `cycle/src/Curve/` — VoiceEnvelopeInputs checks mutable note geometry before reusing an envelope waveform.
- `cycle/src/Inter/` — Product interactors for waveform, spectrum, and envelope editors.
- `cycle/src/UI/VisualDsp.h` — Visual DSP coordination used throughout Cycle 1 panels.
- `cycle/src/UI/VertexPanels/` — Mature waveform, spectrum, envelope, effect, and guide editor behavior.
- `cycle/src/Updating/` — Cycle 1 update propagation for morph, scratch, envelope, and spectrum changes.
- `cycle/src/UI/` — Cycle 1 presentation and widgets; authoritative mature editor behavior and look.
- `cycle/JuceLibraryCode/` — Generated JUCE and plugin-client sources; do not edit or use as app code examples.

## Cycle 2

- `cycle-v2/README.md`, `cycle-v2/CMakeLists.txt` — App, VST3, migrator, tests and automation workflows.
- `cycle-v2/Plugin/`, `sdk/state-provider/` — VST3 playback, editor, parameter binding and the public versioned state provider API.
- `cycle-v2/src/App/WorkspaceAudioEngine.h` — Shared renderer, MIDI, meters and audition. StandaloneAudioEngine owns devices.
- `cycle-v2/src/Main.cpp` — App composition root; App/ owns audio engine, graph files and library lifecycle.
- `cycle-v2/src/App/SpyMovieExport.h`, `cycle-v2/src/UI/SpyMovieExportWindow.h`, `scripts/test_cycle_v2_movie_export.py` — Native movie settings, isolated job worker, cancellation, ffmpeg and executable acceptance checks.
- `cycle-v2/src/App/Automation/` — Session binding, input, inspection, command routing and semantic authoring adapters.
- `cycle-v2/src/Reference/` — Five-second reference loads, cycle-resolution analysis, session view modes, numerical exports.
- `cycle-v2/src/Graph/NodeGraph.h` — Durable graph data model; read through dispatcher-owned edit views in UI code.
- `cycle-v2/src/Graph/GraphDocument.h` — Committed graph, undo, publication and journal transactions.
- `cycle-v2/src/Graph/DocumentHistory.h`, `cycle-v2/src/Graph/JournalDelta.h` — Session events, bounded replay and retained storage estimates.
- `cycle-v2/src/Graph/DocumentReport.h`, `cycle-v2/src/Graph/PatchDiff.h`, `scripts/test_cycle_v2_document_history.py` — Automation and VST3 history reports, shared comparisons and two-client regression.
- `cycle-v2/src/Graph/GraphCommandDispatcher.h` — Semantic values, topology, Guides, gestures and staged undoable publication.
- `cycle-v2/src/Graph/GraphDelta.h` — Ordered semantic deltas for atomic graph edits, rollback, undo, and redo.
- `cycle-v2/src/Graph/GraphSerializer.h` — Graph persistence; OutputStageRepresentationMigration splits legacy Gain and Global Out.
- `cycle-v2/src/Graph/GraphCompiler.h`, `cycle-v2/src/Graph/GraphValidator.h` — Graph validation and compilation to executable runtime structures.
- `cycle-v2/src/Graph/NodeDefinition.h` — Node types, ports, defaults, constraints, and synthesis capability metadata.
- `cycle-v2/src/Runtime/GraphRuntime.h`, `cycle-v2/src/Runtime/NodePerformance.h` — Compiled graph lifecycle and sampled per-step CPU costs for audio telemetry and benchmarks.
- `cycle-v2/src/Runtime/GraphAudioExecutor.h`, `cycle-v2/src/Runtime/SpectralFrameTransformStage.h` — Serial voices share executor FFT scratch. Audio cursors, delay tempo, pre-wet monitoring and PreviewTraversal timing.
- `cycle-v2/src/Runtime/OscillatorGuideRandom.h`, `cycle-v2/src/Runtime/PreparedCycleEnvelopeBank.h`, `cycle-v2/src/Runtime/SpectralOscillatorFrameRenderer.h` — Note seeds, noise and shared Unison frames. Oversampled time sources feed the original harmonic grid and padded IFFT.
- `cycle-v2/src/Runtime/GraphPreviewExecutor.h` — Scoped preview extraction, full-band spectrum sizing and view-specific row reduction.
- `cycle-v2/src/Runtime/SignalProbeWaveformCapture.h` — Snapshot-scoped continuous Spy audition reuse and compatible multi-probe capture.
- `scripts/test_cycle_v2_gain_spies.py` — Native Gain-to-Spy amplitude and undo regression with exported frames.
- `cycle-v2/src/Runtime/NodeModuleRegistry.h` — Registration boundary for node model, DSP, preview, and view modules.
- `cycle-v2/src/Runtime/NodeUpdateGraph.h` — Dependency-driven invalidation and preparation scheduling.
- `cycle-v2/src/Nodes/Trimesh/`, `cycle-v2/src/Nodes/Trimesh/Editor/TrimeshLayout.h`, `cycle-v2/src/Nodes/Trimesh/Editor/TrimeshControlTarget.cpp`, `cycle-v2/src/Nodes/Trimesh/Dsp/TrimeshVoiceRasterizer.h`, `cycle-v2/src/Nodes/Trimesh/Panel/TrimeshRailEditor.h` — Trimesh hit targets, control routing, rail capture and collisions, shared voice preparation and unison guide offsets.
- `cycle-v2/src/Graph/MeshDimensionality.h` — Shared axis eligibility and projection; GraphMeshGuideRemap preserves rail targets.
- `cycle-v2/src/UI/Editors/`, `cycle-v2/src/UI/PanelOverlayIconButton.h` — MeshEditorLayout and MorphControlLayout share Trimesh and Envelope geometry, rail links and property controls.
- `cycle-v2/src/Nodes/Curve/` — Curve codecs, identities and panel/zoom/GL hosts; snapshots for curves, direct GL for prepared surfaces.
- `cycle-v2/src/Nodes/Envelope/` — Playback, PreparedKeyEnvelopes for shared pitch slices, surfaces and EnvelopeEditCore for panel and headless edits.
- `cycle-v2/src/Nodes/Guide/`, `cycle-v2/src/Nodes/Guide/PhaseBendConversion.cpp` — Guide attachments, snapshots, heatmaps and checked phase bend conversion.
- `cycle-v2/src/Nodes/Compressor/` — Global linked-stereo dynamics, JUCE detector, shared transfer preview and editor.
- `cycle-v2/src/Nodes/ImpulseResponse/` — Canonical IR import/analysis; effect processors prepare playback-rate kernels.
- `cycle-v2/src/UI/NodeWorkspace.h`, `cycle-v2/src/UI/NodeWorkspacePatterns.cpp` — Workspace layout, factory audition choices and compatibility with saved phrases.
- `cycle-v2/src/UI/NodeCanvas.h` — Canvas orchestrator; delegate interaction, scene, presentation, and commands.
- `cycle-v2/src/UI/NodeCanvasNodeMenu.cpp`, `scripts/test_cycle_v2_daily_usability.py` — JUCE node menu bar, hover switching, placement and the canvas context menu share one catalogue.
- `cycle-v2/src/UI/NodeCanvasInteraction.h` — Pointer/gesture routing; preserve semantic command and cost boundaries.
- `cycle-v2/src/UI/NodeCanvasPresentation.h`, `cycle-v2/src/UI/NodeCanvasNodeLayerCache.h`, `cycle-v2/src/UI/SignalProbePreviewTileCache.h`, `scripts/fixtures/cycle-v2-agent-canvas-zoom.json` — Graph presentation, legend, console and reference footer, zoom tile reuse and display-scale refresh.
- `cycle-v2/src/UI/NodeCanvasScene.h` — Retained node scene and geometry used by hit-testing and rendering.
- `cycle-v2/src/UI/NodeEditorHost.h` — Expanded editor lifecycle and factory-owned placement; PanelPlaybackOverlay draws bounded audio cursor frames.
- `cycle-v2/src/UI/NodeCanvasExplanations.cpp` — Preset/node/group explanations, shared editor and attached card orchestration.
- `cycle-v2/src/UI/SurfaceAppearanceDialog.h`, `cycle-v2/src/UI/WaveformColourStyles.h`, `scripts/test_cycle_v2_surface_appearance.py` — Modal palette selectors, waveform gradient identity, and UI verification.
- `cycle-v2/src/UI/NodePreviewRenderer.h`, `cycle-v2/src/UI/ComparisonSurfaceView.h`, `cycle-v2/src/UI/SignalProbeDetailPanel.h`, `cycle-v2/src/UI/SpyFrameRenderer.h`, `cycle-v2/src/UI/SpyPlaybackRipple.h` — Preview plots, expanded Spy capture and palette-preserving saturation playback ripples.
- `cycle-v2/src/UI/SignalProbeCanvas.h`, `scripts/test_cycle_v2_spy_refresh.py` — Spy views; refresh-count, tray update and retained-waveform regression checks.
- `cycle-v2/src/UI/PresetBrowserSidebar.h`, `cycle-v2/src/UI/PresetLibraryIndex.h`, `cycle-v2/src/UI/PresetPacks.h`, `cycle-v2/src/UI/PresetPackMenu.h`, `cycle-v2/src/Graph/PresetMetadataStore.h` — Preset search, tag filters, nested pack picker, undo and staged metadata writes.
- `cycle-v2/src/UI/NodePalette.h`, `cycle-v2/src/UI/PresetStepper.h`, `cycle-v2/src/UI/GuideCurveShelf.h`, `cycle-v2/src/UI/PresetBrowserPage.h` — Node menus, curve strip, tagged preset menu and modal Presets and Samples tabs in app and plug-in.
- `scripts/test_cycle_v2_console_sidebar.py`, `scripts/test_cycle_v2_curve_transport_polish.py`, `scripts/test_cycle_v2_pattern_loop.py` — Native menu switching, repaint isolation, node placement, curve strip, browser and audition checks.
- `cycle-v2/src/UI/ReferenceAssetBrowser.h`, `cycle-v2/src/UI/LibraryThumbnailCache.h`, `cycle-v2/src/UI/SidebarMediaRow.h`, `scripts/test_cycle_v2_asset_previews.py` — Sample folders, shared card layout and visible waveform preview requests.
- `lib/src/Algo/WaveformDensity.h`, `lib/src/UI/WaveformImage.h`, `cycle-v2/src/UI/ReferenceWaveformPreview.h`, `cycle-v2/src/UI/ReferenceWaveformView.h` — Paired waveform density, live colour mapping, soft backing, exact trace masks and cached previews.
- `scripts/fixtures/cycle-v2-agent-spy-waveform-reuse.json` — Checks unchanged tray analysis and presentation invalidation.
- `cycle-v2/src/UI/WaveformHeatRenderer.h`, `scripts/fixtures/cycle-v2-agent-waveform-zoom-performance.json` — GPU waveform coverage/heat composition and zoom performance workload.
- `cycle-v2/src/UI/NodePortGeometry.h`, `cycle-v2/src/UI/OutputMeterPresentation.h`, `lib/src/UI/Properties/VerticalDialDrag.h` — Side port offsets, gain dial, peak arc and continuous Shift precision for Gain, MIDI and effect knobs.
- `lib/src/Automation/CurveSegment.h`, `lib/src/Automation/ControlBend.h`, `lib/src/Automation/RailOrdering.h` — Shared rational bends, grips, gestures and monotone rail separation.
- `lib/src/Midi/ControlCurve.h`, `lib/src/Midi/ControlCurveView.h`, `lib/src/Midi/PresetMidiEditorAutomation.cpp` — MIDI editing and incremental previews.
- `lib/src/Midi/VoiceModulation.h`, `lib/src/Midi/ExpressionLane.h`, `lib/src/Midi/ExpressionLane.cpp`, `lib/src/Midi/ExpressionLaneView.cpp`, `lib/src/Midi/ExpressionLaneEdit.cpp`, `lib/src/Midi/ExpressionClipboard.cpp` — Strata expression targets, voice events, visibility modes, linked edits and cross-project curve transfer.
- `lib/src/Midi/MidiPatternMiniMap.h`, `lib/src/Midi/PresetMidiEditor.h`, `lib/src/Midi/PresetMidiEditor.cpp`, `lib/src/Midi/PresetMidiEditorSelection.cpp`, `lib/src/Midi/PresetMidiEditorView.cpp`, `lib/src/Midi/NoteExpression.h`, `lib/src/Midi/NoteTools.cpp`, `lib/src/Midi/NoteToolsPitch.cpp`, `lib/src/Midi/NoteToolsView.cpp`, `scripts/fixtures/cycle-v2-agent-midi-editor-layout.json` — Piano roll, CC lanes, overview, shared pitch contours for editing and history, group timing, length and velocity brush.
- `cycle-v2/src/UI/PerformanceKeyboard.cpp`, `cycle-v2/src/UI/PerformanceKeyboardKeys.cpp`, `cycle-v2/src/UI/PerformanceKeyboardChrome.cpp`, `cycle-v2/src/UI/NodeCanvasAuditionControllers.cpp`, `lib/src/Midi/PatternPlaybackSchedule.h`, `cycle-v2/src/UI/PerformanceWaveformPreview.h`, `scripts/test_cycle_v2_performance_waveform.py` — Keyboard, waveform, transport, canvas MIDI node layout and note and pattern playback.
- `cycle-v2/tests/` — Graph, runtime, node, UI, serialization, operation-count, and automation contracts.
- `cycle-v2/tests/fixtures/editor-interactions.cyclegraph`, `cycle-v2/tests/fixtures/presets/`, `cycle-v2/tests/AudioPresetFixture.h` — Frozen editor and audio inputs for tests, automation and parity checks.
- `cycle-v2/content/`, `scripts/align_cycle_v2_scratch_envelopes.py` — Factory assets and single-consumer scratch alignment.

- `lib/src/Midi/MidiEditHistory.h`, `lib/src/Midi/MidiEditHistory.cpp` — Local MIDI event deltas and JUCE undo transactions at edit commits.

## Other Products

- `oscillo/README.md` — Oscillo purpose, source landmarks, build, tests, and packaging.
- `oscillo/src/` — Standalone pitch-analysis UI and audio processor over shared pitch/DSP infrastructure.
- `oscillo/tests/` — Oscillo pitch trace, audio processor, and utility regressions.
- `installer/README.md` — Installer manifest schema, product boundaries, build, and packaging workflow.
- `installer/src/Main.cpp` — Product-neutral installer application and artifact-copy flow.

## Design, History, And Operations

- `docs/engineering-policy.md` — Detailed architecture, graph, complexity, hot-path, UI, and test rules.
- `docs/style-guide.md` — Authoritative C++ formatting and code-shaping conventions; do not inline into AGENTS.md.
- `docs/juce.md` — JUCE integration rules and capability checklist; consult before generic framework code.
- `docs/ADR/` — Accepted architectural decisions; use to understand stable direction and ownership.
- `docs/TDD/` — Feature designs, active status and evidence/acceptance rules; start with README.md.
- `docs/TDD/cycle-automation-coordinator.md` — Exact-instance ownership and cross-workspace GUI automation design.
- `docs/TDD/refactors.md` — Shared refactor backlog; check before adding another architectural wish.
- `docs/TDD/ui-bugs.md` — UI/runtime incident ledger for incidental failures and focused repro evidence.
- `docs/TDD/audio-bugs.md` — Realtime audio incident ledger and unresolved pipeline failures.
- `docs/cycle-agent-runbook.md` — Focused fixtures, native gestures, screenshots, state assertions, IPC, GL, and crash workflow.
- `docs/chats/` — Durable user preferences and workflow decisions; not a substitute for architecture docs.
- `scripts/cycle_automation.py` — Local Cycle automation, fixtures, capture and live Strata session discovery and attachment by PID.
- `scripts/cycle_automation_support/` — Product profiles, identity, leases, lifecycle, and persistent JSON-lines session/REPL.
- `scripts/fixtures/cycle1-smoke-suite.json` — Cycle 1 smoke fixture catalog and optional visual check.
- `scripts/fixtures/cycle-v2-smoke-suite.json` — Cycle 2 smoke fixture catalog and optional visual checks.
- `scripts/launch_cycle_app.swift` — Exact-PID NSWorkspace launch and native window activation for parallel workspaces.
- `scripts/capture_cycle_screenshot.swift`, `scripts/capture_cycle_window.swift` — PID-window screenshot, region crop, and video helpers.
- `scripts/run_cycle_agent.sh`, `scripts/run_cycle_v2_agent.sh` — Product aliases for fixture runs.
- `scripts/capture_cycle_ui.sh`, `scripts/capture_cycle_v2_ui.sh`, `scripts/export_cycle_v2_spy_sequence.py` — Screenshot aliases; Spy PNG/audio/MP4 exports with preset consistency checks and saturation cursors.
- `scripts/cycle_v2_architecture_audit.py` — Report CycleV2 file-size review triggers for touched production code.
- `scripts/check_code_map.py` — Validate semantic-map paths, description lengths, and fixed size budgets.
- `scripts/compare_cycle_audio.py`, `scripts/analyze_cycle_curves.py` — Compare Cycle 1/2 presets or study oscillator curves and sampling offline.
- `scripts/fixtures/` — Stable automation scenarios; reuse a focused fixture before running broad smoke suites.

## Feature Routes

| Need | Start here | Reuse/ownership rule |
| --- | --- | --- |
| Numeric/DSP bulk work | `lib/src/Array/Buffer.h`, `VecOps.h`, [Optimizing DSP](engineering-policy.md#optimizing-dsp) | Preserve state update order and vectorize independent math. |
| Mesh geometry or traversal | `lib/src/Curve/Mesh/` | Shared mesh types own topology; do not clone logic in UI. |
| Rasterization or sampling | `lib/src/Curve/Rasterization/` | Compose policies/builders/samplers before adding algorithms. |
| Mature editor interaction | `lib/src/Inter/`, `cycle/src/Inter/` | Reuse/extract Cycle 1 behavior and preserve phase costs. |
| Cycle 2 semantic edit | `GraphCommandDispatcher.h`, `scripts/create_cycle_v2_candidates.py` | `applyNodeEdits` authors atomic candidates; dispatcher owns validation, undo, and publication. |
| Synthesis discovery | `Graph/SynthesisCapabilities.h` | Export metadata, physical conversions and canonical spectral authoring coordinates. |
| Cycle 2 audio execution | `cycle-v2/src/Runtime/GraphAudioExecutor.h`, `cycle-v2/src/Runtime/RealtimeGraphRenderer.h`, `cycle-v2/src/Runtime/VoiceNoteState.h`, `cycle-v2/src/Runtime/OfflineGraphAudioRenderer.h`, `cycle-v2/src/Runtime/VoicePlayback.h` | Graph execution, timed voices, offline PCM and bounded sample-time voice observation. |
| Cycle 1 DSP replay | `cycle/bench/` | Dry voice and preset mix replay, safety counters and PCM comparisons. |
| DSP benchmarks | `scripts/cycle-bench`, `cycle-v2/bench/` | Release processor replay, safety probes, audio comparisons and JSON history. |
| Factory preset levels | `scripts/measure_cycle_levels.py` | Compare solo and chord peaks, RMS and headroom across both Cycle libraries. |
| Performance suites | `scripts/render_cycle_v2_performance_suite.py` | Reuse captureAudio and coordinator; keep scheduling outside DSP. |
| Cycle 2 node feature | matching `cycle-v2/src/Nodes/<Domain>/` | Keep model, DSP, editor, panel, and rendering responsibilities local. |
| Canvas interaction/rendering | `cycle-v2/src/UI/NodeCanvas*.{h,cpp}` | Keep `NodeCanvas` orchestration-only; reuse scene and policy collaborators. |
| UI regression | `docs/cycle-agent-runbook.md`, `scripts/test_cycle_v2_native_edit_smoke.py` | Check pointer feedback, revision/publication and preparation costs; inspect filtered logs first. |
| Explained examples / sax studies | `scripts/create_cycle_v2_saxophone_articulation.py`, `scripts/create_cycle_v2_saxophone_anchors.py`, `scripts/create_cycle_v2_reed_saxophone.py` | Author expressive, measured-anchor and compact pulse/spectrum/body studies through canonical edits and capture. |
| Audition comparisons / reference listening | `scripts/report_cycle_auditions.py`, `scripts/create_saxophone_reference_audit.py`, `scripts/cycle_saxophone_reed_audit.py`, `scripts/cycle_study_artifacts.py` | Reuse saved metadata, declared levels, provenance and immutable study boundaries. |
| Sidebar icons | `cycle-v2/src/UI/LibraryIconRenderer.h`, `cycle-v2/resources/ui-icons/` | Reuse embedded SVGs and shared control geometry for tabs and library actions. |
| Wave-reference workflow | `cycle-v2/src/UI/ReferenceAssetBrowser.h`, `cycle-v2/src/UI/ReferenceTrayBar.h`, `cycle-v2/src/UI/ReferencePitchEditor.h`, `cycle-v2/src/UI/ReferenceSurfaceCache.h`, `cycle-v2/src/Reference/` | Assets/tray; linked cycle-resolution views; per-reference mode pills; cached Cycle 1 harmonic analysis. |
| Labelled reference / pitch evidence | `scripts/cycle_reference_study.py`, `scripts/cycle_reference_pitch_evidence.py`, `scripts/cycle_saxophone_anchor_analysis.py` | Reuse cached analysis; retain confidence and effective pitch-path provenance. |
| Preset/graph persistence | `GraphSerializer.h`, product `content/` | Preserve migrations and canonical on-disk formats. |

## Fast On-Demand Discovery

```sh
rg --files cycle-v2/src/Graph
rg -n 'GraphCommandDispatcher|editingGraph' cycle-v2/src cycle-v2/tests
rg -n 'class .*Rasterizer|struct .*Rasterizer' lib/src/Curve cycle/src/Curve
rg -n 'Buffer|VecOps' lib/src cycle/src cycle-v2/src
git log -S'<symbol>' --all -- <areas>
rg --files cycle/src | rg '/tests/'
```
