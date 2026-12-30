project(CycleV2 VERSION 0.1.0)

set(SVG_DATA_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${SVG_DATA_DIR}")

# The wordmark uses SVG masks and blur filters. Embed the transparent render
# so standalone and plugin builds can share it without a runtime asset path.
set(WORDMARK_FILE "${CMAKE_CURRENT_SOURCE_DIR}/resources/cycle-2-wordmark.png")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${WORDMARK_FILE}")
file(READ "${WORDMARK_FILE}" WORDMARK_HEX HEX)
string(REGEX REPLACE "(..)" "0x\\1," WORDMARK_BYTES "${WORDMARK_HEX}")
file(GENERATE OUTPUT "${SVG_DATA_DIR}/CycleWordmark.h" CONTENT
    "#pragma once\nnamespace CycleV2 { constexpr unsigned char cycleWordmark[] = { ${WORDMARK_BYTES} }; }\n")

function(generate_svg_data SET_NAME SOURCE_DIRECTORY DATA_NAMESPACE DATA_HEADER_NAME)
    set(ICON_NAMES ${ARGN})
    set(ICON_FILES)
    set(DATA_HEADER "${SVG_DATA_DIR}/${DATA_HEADER_NAME}.h")
    file(WRITE "${DATA_HEADER}"
        "#pragma once\n\nnamespace CycleV2::${DATA_NAMESPACE} {\n\nstruct SvgSource {\n    const char* name;\n    const char* svg;\n};\n\n"
    )

    foreach(ICON_NAME IN LISTS ICON_NAMES)
        set(ICON_FILE "${CMAKE_CURRENT_SOURCE_DIR}/resources/${SOURCE_DIRECTORY}/${ICON_NAME}.svg")
        file(READ "${ICON_FILE}" ICON_SVG)
        file(APPEND "${DATA_HEADER}"
            "inline constexpr char ${ICON_NAME}[] = R\"svg(${ICON_SVG})svg\";\n\n"
        )
        list(APPEND ICON_FILES "${ICON_FILE}")
    endforeach()

    file(APPEND "${DATA_HEADER}" "inline constexpr SvgSource sources[] = {\n")
    foreach(ICON_NAME IN LISTS ICON_NAMES)
        file(APPEND "${DATA_HEADER}" "    { \"${ICON_NAME}\", ${ICON_NAME} },\n")
    endforeach()
    file(APPEND "${DATA_HEADER}" "};\n\n}\n")

    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${ICON_FILES})
    set_source_files_properties(${ICON_FILES} PROPERTIES
        HEADER_FILE_ONLY TRUE
        MACOSX_PACKAGE_LOCATION "Resources/${SOURCE_DIRECTORY}"
    )
    set(${SET_NAME}_FILES ${ICON_FILES} PARENT_SCOPE)
    set(${SET_NAME}_DATA_HEADER ${DATA_HEADER} PARENT_SCOPE)
endfunction()

generate_svg_data(
    NODE_ICON
    node-icons
    NodeIconData
    NodeIconData
    genericProcessor voiceContext scratchDefaultOverride waveSource imageSource trilinearMesh
    modulationSource modulationTriple
    fft ifft fourier inverseFourier envelope add multiply guideCurve componentCurve impulseResponse waveshaper
    spectralLayer unison reverb delay compressor equalizer stereoSplit stereoJoin globalInput voiceOutput output gain
)

generate_svg_data(
    ENVELOPE_PURPOSE_ICON
    envelope-icons
    EnvelopePurposeIconData
    EnvelopePurposeIconData
    control volume pitch scratch
)

generate_svg_data(
    UI_ICON
    ui-icons
    UiIconData
    UiIconData
    effectEnable zoomAttack zoomFull
    referenceCyclogram referenceSpectrogram
    envelopeLoop envelopeSustain envelopeZoomFit envelopeZoomFull
    envelopeScaleLinear envelopeScaleLogarithmic
    spyEnvelopeNormal spyEnvelopeRelease
    libraryCurves libraryPresets libraryPatterns libraryNodes libraryAssets libraryImport libraryAddReference libraryTray
)

file(GLOB_RECURSE APP_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h"
)

file(GLOB FACTORY_REFERENCE_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/content/references/*"
)
set_source_files_properties(${FACTORY_REFERENCE_FILES} PROPERTIES
    HEADER_FILE_ONLY TRUE
    MACOSX_PACKAGE_LOCATION "Resources/References"
)
list(APPEND APP_SOURCES ${FACTORY_REFERENCE_FILES})

list(APPEND APP_SOURCES
    ${NODE_ICON_FILES}
    ${ENVELOPE_PURPOSE_ICON_FILES}
    ${UI_ICON_FILES}
    "${NODE_ICON_DATA_HEADER}"
    "${ENVELOPE_PURPOSE_ICON_DATA_HEADER}"
    "${UI_ICON_DATA_HEADER}"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/Automation/CycleV2Automation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/Automation/CycleV2Automation.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/Automation/OfflineAudioCaptureAutomation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/Automation/OfflineAudioCaptureAutomation.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeCanvasGlRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeCanvasGlRenderer.h"
)
list(REMOVE_DUPLICATES APP_SOURCES)

set(GRAPH_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/MeshDimensionality.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/MeshDimensionalityMigration.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphMeshCommands.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphMeshGuideRemap.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphMeshTopologyEdits.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphTrimeshEdits.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphEnvelopeEdits.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/EnvelopeMeshEditPreparation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/DefaultOutputProbeResolver.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GlobalAudioGraphMigration.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GlobalAudioGraphRepresentationMigration.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/OutputStageRepresentationMigration.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphAudioScope.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphAudioScopeCompiler.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphAudioScopeValidator.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphAudioValidationFacts.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphDelta.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphCandidateEdits.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/SharedAudioSamples.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/NodeDefinition.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/SynthesisCapabilities.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/NodeGraph.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/NodeGraphDemo.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/NodeGraphEditing.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/NodeModelEnvelopeCodec.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/NodeParameterMap.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/PresetPresentation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/PresetMetadataStore.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphConnectionValidator.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphDomainResolver.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphEdgeIndex.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphEdgeValidator.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphGuideIndex.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphGuideValidator.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphRenderSemanticResolver.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphSpliceValidator.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphValidationContext.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphValidator.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphVoiceContextAssignments.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphCompiler.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphCommandDispatcher.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphCurveStateCommands.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphGuideCurveEdits.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphDocument.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/PatchDiff.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/DocumentHistory.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/JournalDelta.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/DocumentReport.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphExplanationCommands.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphEditor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphNodeStateEditor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphNodeFactory.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphSerializer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphTopologyValidator.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/TrimeshSignalSemantics.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/TrimeshSemanticRepresentationMigration.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Guide/GuideGraphEditor.cpp"
)

set(RUNTIME_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/NodePerformance.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/AudioPerformanceMetrics.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/DefaultOutputPreview.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/BasicNodeAudioProcessors.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/BinarySignalMath.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/ChainedOscillatorRecipeRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/ChainedOscillatorRegionRuntime.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/CurvePreviewProcessors.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/EffectNodeAudioProcessors.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/GraphAudioExecutor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/GraphPreviewTiming.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/ProbeExecutionScope.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/GraphAudioProcessorCache.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/GraphInvalidation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/MidiControlState.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/RealtimeMidiEventQueue.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/RealtimeGraphRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/PlaybackCursor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/PanelPlaybackOverlay.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/VoiceNoteState.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/ReverbLocalPreview.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/GraphPreviewExecutor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/GraphPresentationFacts.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/GraphPresentationModel.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/GraphPresentationPerformanceMetrics.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/LegacyOutputRateAdapter.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/PerformanceDistribution.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/GraphRuntime.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/NodeUpdateGraph.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/PresentationRefreshPolicy.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/PresentationGestureSession.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/PresentationPreviewRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/SignalProbeWaveformCapture.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/PresentationRefreshScheduler.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/PresentationUpdateRequestBuilder.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/NodeAudioProcessor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/NodeAudioProcessorSupport.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/NodeDspConfiguration.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/NodeModuleRegistry.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/NodePreviewProcessor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/OfflineGraphAudioRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/OscillatorRegionPlanView.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/OscillatorRegionTraversalRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/PreparedCycleEnvelopeBank.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/PreparedOscillatorRegion.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/PreparedTrimeshMorphBinding.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/PreviewPitchContextIndex.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/PreviewPitchResolver.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/PreviewMorphBinding.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/PreviewContrastNormalization.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/MonitorPreviewProcessors.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/SourcePreviewProcessors.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/SpectralFrameGraphCombiner.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/SpectralFrameSourceRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/SpectralFrameTransformStage.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/SpectralOscillatorFrameRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/SpectralMagnitudeTransfer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/SpectralLayerNodeAudioProcessor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/SpectralOscillatorRegionRuntime.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/TransformNodeAudioProcessors.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/TrimeshNodeAudioProcessor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime/TrimeshNodePreviewProcessor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Control/ModulationTriple.cpp"
)

set(CANVAS_ARCHITECTURE_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/Editors/EditorMorphPosition.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Envelope/Rendering/EnvelopeMorphSurfacePreview.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Envelope/Rendering/EnvelopeSurfacePanel.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/Editors/MorphControlLayout.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/Editors/MorphSpaceLayout.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/Editors/MeshEditorLayout.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/Editors/MeshDimensionOptions.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/EffectEnableButton.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/Editors/MorphKeyboardShortcutHelp.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/Editors/PropertyHoverTracker.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/Editors/PropertyControls.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/Editors/ProcessingScopeSelector.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/Editors/NodePropertyControlBinding.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/VoiceContext/Editor/VoiceContextNodeEditor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/CanvasPerformanceMetrics.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/CanvasUtilityDock.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/EnvelopePurposeIconRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/EnvelopePurposeSelector.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/ExpandedEditorChrome.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/GraphEndpointNodeRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/ModulationCableBundle.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/ModulationNodeEditors.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/ConcreteNodeEditors.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeCanvasAuthoring.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeInputQuickCreate.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeCanvasAutomationController.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeCableRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeCanvasAutomationInspector.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeCanvasInteraction.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeCanvasChromePresentation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeCanvasEditorCoordinator.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeCanvasGlRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeCanvasHitRouter.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeCanvasCableLayerCache.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeCanvasNodeLayerCache.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeCanvasPresentation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeCanvasQueryModel.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeCanvasScene.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeGroupPresentation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/GroupInformationCardPresentation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeGroupRenameCallout.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/ExplanationEditor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeCanvasViewport.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodePalette.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodePortLayout.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeIconRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodePaletteEntryIconRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/PerformanceKeyboard.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/PerformanceKeyboardKeys.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/PerformanceWaveformPreview.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/PerformanceKeyboardChrome.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/MidiPatternEditorWindow.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/PatternLibrary.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/PatternBrowser.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/ReferenceAssetBrowser.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/ReferenceWaveformPreview.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/WaveformColourStyles.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/ReferenceWaveformView.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/WaveformHeatRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/ComparisonSurfaceView.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/ReferenceTrayBar.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/SidebarMediaRow.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/SidebarTagCloud.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/SidebarLibraryToolbar.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/PresetMetadataEditor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/LibrarySearchField.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/LibraryIconRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/PresetBrowserComponents.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/PresetBrowserSidebar.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/PresetBrowserLookAndFeel.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/PresetLibraryIndex.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/PresetPreviewGenerator.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/PresetThumbnailCache.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/LibraryThumbnailCache.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodePreviewResources.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodePreviewRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/OutputMeterPresentation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/GuideCurveShelf.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/GuideRelationshipPresentation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/WorkspaceSidebar.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/TransformCompactEditor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/VoiceContextCompactEditor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeEditorHost.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeEditorCommandService.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeEditorModelCommands.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/NodeViewModule.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/RenderInvalidationAccumulator.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/SpyPlaybackRipple.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/SpyFrameRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/SignalProbeDetailView.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/SignalProbeDetailPanel.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/SignalProbePreviewTileCache.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/SignalProbeCanvas.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/WorkspaceDock.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/WorkspaceDockInteractionController.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/WorkspaceDockKeyboardNavigation.cpp"
)

set(NODE_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Compressor/CompressorAudioProcessor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Compressor/CompressorPreviewPainter.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Compressor/CompressorNodeEditor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Envelope/EnvelopeEditCore.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Control/ModulationSource.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Curve/Editor/CurveEditorPrimitives.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Curve/Editor/CurveNodeEditorFactory.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Envelope/Editor/EnvelopeAxisScaleSelector.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Envelope/Editor/EnvelopeEditorComponent.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Envelope/Editor/EnvelopeMorphControls.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Curve/Panel/FlatCurvePreparation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Guide/Editor/GuideCurveEditorComponent.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/ImpulseResponse/Editor/ImpulseResponseEditorComponent.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/ImpulseResponse/ImpulseResponseAnalysis.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/ImpulseResponse/ImpulseResponseResourcePreparation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Waveshaper/Editor/WaveshaperEditorComponent.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Envelope/Editor/EnvelopeCurvePanel.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Curve/Panel/FlatCurvePanels.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Curve/Model/CurveNodeModels.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/ModelAuthoringValidation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Envelope/Editor/EnvelopePanelAdapter.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Curve/Panel/FlatCurvePanelAdapter.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Curve/Panel/CurvePanelInfrastructure.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Curve/Editor/CurveExpandedEditorComponent.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Curve/Model/FlatCurveMeshState.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Curve/Panel/CurvePanelController.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Curve/Editor/CurveEditorWidget.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Delay/DelayPreviewPainter.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Delay/DelayNodeEditor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Delay/DelayAudioProcessor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Delay/DelaySignalProcessor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Equalizer/EqualizerPreviewPainter.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Equalizer/EqualizerNodeEditor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Reverb/ReverbPreviewPainter.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Reverb/ReverbNodeEditor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Unison/UnisonPreviewPainter.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Effects/EffectSignalProcessors.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Envelope/EnvelopeMeshState.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Envelope/EnvelopePitchPreview.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Envelope/EnvelopePurpose.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Envelope/EnvelopeSignalProcessor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Envelope/PreparedKeyEnvelopes.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/FFT/FftBlockwiseDsp.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/FFT/FftGridwiseDsp.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/FFT/FftSignalProcessor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Guide/GuideCurveSnapshotProvider.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Guide/GuideAttachmentTarget.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Guide/GuideCurveMeshPreparation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Guide/GuideCurvePreparation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Guide/GuideHeatmapAsset.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Guide/GuideHeatmapLoader.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Guide/GuideHeatmapSampler.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Dsp/TrimeshBlockwiseDsp.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Dsp/TrimeshOscillatorCycleRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Model/PreparedTrimeshTopology.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Editor/TrimeshControlsComponent.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Editor/TrimeshExpandedEditorComponent.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Dsp/TrimeshGridwiseDsp.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Dsp/TrimeshGuidePreparation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Editor/TrimeshGuideAttachmentMenu.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Editor/TrimeshGuideAttachmentTarget.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Model/TrimeshInvalidation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Panel/TrimeshInteractor2D.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Panel/TrimeshInteractor3D.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Model/TrimeshMeshFactory.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Model/TrimeshMeshState.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Model/TrimeshNodeModel.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Rendering/TrimeshGridRenderService.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Rendering/TrimeshGuideRailRenderService.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Model/TrimeshMeshDeltaOverlay.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Model/TrimeshVertexEditCore.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Panel/TrimeshPanelBridge.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Panel/TrimeshPanelDataSource.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Panel/TrimeshPanelEnvironment.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Panel/TrimeshPanelHosts.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Panel/TrimeshPanelRasterizer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Panel/TrimeshPanel2D.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Panel/TrimeshPanel3D.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Rendering/OutputScaleControlRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Rendering/TrimeshRenderProfile.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Rendering/TrimeshSidePanelRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Rendering/TrimeshReducedMorphPreview.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Rendering/TrimeshSliceRenderer2D.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Rendering/TrimeshSurfaceRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Editor/TrimeshWidget.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Unison/UnisonNode.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Unison/UnisonNodeEditor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Waveshaper/WaveshaperSignalProcessor.cpp"
)

if(BUILD_TYPE STREQUAL "Plugin" OR BUILD_TESTING)
    set(default_patch "${CMAKE_CURRENT_SOURCE_DIR}/content/presets/ooh-aah.cyclegraph")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${default_patch}")
    file(READ "${default_patch}" PATCH_JSON)
    configure_file(Plugin/DefaultPatch.h.in "${SVG_DATA_DIR}/DefaultPatch.h" @ONLY)
    set(PLUGIN_SOURCES Plugin/CycleV2Plugin.cpp Plugin/PatchControls.cpp
        Plugin/PatchState.cpp Plugin/StateProvider.cpp)
endif()

if(BUILD_TYPE STREQUAL "Plugin")
    set(client "${CMAKE_CURRENT_SOURCE_DIR}/../cycle/JuceLibraryCode/include_juce_audio_plugin_client_VST3")
    if(APPLE)
        set(client "${client}.mm")
    else()
        set(client "${client}.cpp")
    endif()
    list(FILTER APP_SOURCES EXCLUDE REGEX "/src/(Main|App/Automation/CycleV2Automation(Capabilities)?)[.]cpp$")
    add_library(CycleV2 MODULE ${APP_SOURCES} ${client} ${PLUGIN_SOURCES})
    option(CYCLE_V2_HISTORY_TEST "Include the hosted document gesture test fixture" OFF)
    if(CYCLE_V2_HISTORY_TEST AND CMAKE_BUILD_TYPE STREQUAL "Debug")
        set_source_files_properties(Plugin/CycleV2Plugin.cpp PROPERTIES COMPILE_DEFINITIONS CYCLE_V2_HISTORY_TEST=1)
    endif()
    target_link_libraries(CycleV2 PRIVATE AmaranthLib)
    target_include_directories(CycleV2 PRIVATE src ${SVG_DATA_DIR})
    amaranth_version_code("${PROJECT_VERSION}" version_code)
    target_compile_definitions(CycleV2 PRIVATE
        AMARANTH_VERSION_CODE=${version_code}
        AMARANTH_VERSION_STRING="${PROJECT_VERSION}.${AMARANTH_BUILD_NUMBER}"
        CYCLE_V2_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
        JUCE_APP_CONFIG_HEADER="${CMAKE_CURRENT_SOURCE_DIR}/src/incl/JucePluginDefines.h"
        JUCE_VST3_CAN_REPLACE_VST2=0)
    set_target_properties(CycleV2 PROPERTIES PREFIX "" SUFFIX ".vst3")
    if(APPLE)
        foreach(library presets patterns)
            file(GLOB factory_files CONFIGURE_DEPENDS
                "${CMAKE_CURRENT_SOURCE_DIR}/content/${library}/*.cyclegraph"
                "${CMAKE_CURRENT_SOURCE_DIR}/content/${library}/*.cyclepattern")
            set_source_files_properties(${factory_files} PROPERTIES
                HEADER_FILE_ONLY TRUE MACOSX_PACKAGE_LOCATION "Resources/${library}")
            target_sources(CycleV2 PRIVATE ${factory_files})
        endforeach()
        amaranth_vst3_metadata(CycleV2 "${PROJECT_VERSION}")
        set_target_properties(CycleV2 PROPERTIES BUNDLE TRUE BUNDLE_EXTENSION vst3
            MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/resources/PluginInfo.plist")
    endif()
    return()
endif()

if(BUILD_TESTING)
    add_executable(CycleV2GraphMigrator
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GlobalAudioGraphMigration.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GlobalAudioGraphRepresentationMigration.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/OutputStageRepresentationMigration.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/DefaultOutputProbeResolver.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphAudioScope.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphAudioScopeValidator.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphAudioValidationFacts.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphDomainResolver.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphEdgeIndex.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphEdgeValidator.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphGuideIndex.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphGuideValidator.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphNodeFactory.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphSerializer.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphTopologyValidator.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/TrimeshSignalSemantics.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/TrimeshSemanticRepresentationMigration.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/MeshDimensionality.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/MeshDimensionalityMigration.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphValidator.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/GraphVoiceContextAssignments.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/NodeDefinition.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/NodeGraph.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/NodeGraphEditing.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/NodeModelEnvelopeCodec.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/NodeParameterMap.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/PresetPresentation.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/PresetMetadataStore.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Graph/SharedAudioSamples.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Curve/Model/CurveNodeModels.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/ModelAuthoringValidation.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Curve/Model/FlatCurveMeshState.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Envelope/EnvelopeMeshState.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Envelope/EnvelopePurpose.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Guide/GuideHeatmapAsset.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Guide/GuideCurveMeshPreparation.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Guide/GuideCurveSnapshotProvider.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Guide/GuideCurvePreparation.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Guide/GuideHeatmapSampler.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Curve/Panel/FlatCurvePreparation.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Guide/GuideAttachmentTarget.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Editor/TrimeshGuideAttachmentTarget.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Model/TrimeshMeshFactory.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Trimesh/Model/TrimeshMeshState.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Nodes/Unison/UnisonNode.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/GraphMigrationMain.cpp"
    )
    target_compile_definitions(CycleV2GraphMigrator PRIVATE
        JUCE_APP_CONFIG_HEADER="${CMAKE_CURRENT_SOURCE_DIR}/src/incl/JucePluginDefines.h"
    )
    target_include_directories(CycleV2GraphMigrator PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${SVG_DATA_DIR}
        ${JUCE_MODULES_DIR}
        ${IPP_DIR}/include/ipp
    )
    target_link_libraries(CycleV2GraphMigrator PRIVATE AmaranthLib)
endif()

set(BASE_DEFINITIONS
    JUCE_PROJUCER_VERSION=0x80004
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_STANDALONE_APPLICATION=1
    JucePlugin_Build_Standalone=1
    JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
)

if(UNIX AND NOT APPLE)
    list(APPEND BASE_DEFINITIONS LINUX=1)
elseif(APPLE)
    list(APPEND BASE_DEFINITIONS MAC=1)
endif()

if(NOT CMAKE_PROJECT_CycleV2_INCLUDE)
    include(bench/Target.cmake)
endif()

add_executable(${PROJECT_NAME} MACOSX_BUNDLE ${APP_SOURCES} ${NODE_SOURCES})
set_property(SOURCE src/Main.cpp APPEND PROPERTY COMPILE_DEFINITIONS
    AMARANTH_VERSION_STRING="${PROJECT_VERSION}.${AMARANTH_BUILD_NUMBER}")

target_compile_definitions(${PROJECT_NAME} PRIVATE
    ${BASE_DEFINITIONS}
    CYCLE_V2_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    JUCE_APP_CONFIG_HEADER="${CMAKE_CURRENT_SOURCE_DIR}/src/incl/JucePluginDefines.h"
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${SVG_DATA_DIR}
    ${JUCE_MODULES_DIR}
    ${IPP_DIR}/include/ipp
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    AmaranthLib
)

if(APPLE)
    set_target_properties(${PROJECT_NAME} PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/resources/Info.plist
    )
endif()

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_options(${PROJECT_NAME} PRIVATE -g -ggdb -O0)

    if(BUILD_TESTING)
        file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.h"
        )

        add_executable(${PROJECT_NAME}_tests
            ${PLUGIN_SOURCES}
            src/UI/ComparisonDock.cpp
            src/UI/NodeCanvas.cpp
            src/UI/NodeCanvasAuditionControllers.cpp
            src/UI/NodeCanvasComparison.cpp
            src/UI/NodeCanvasExplanations.cpp
            src/UI/NodeCanvasGuideAutomation.cpp
            src/UI/NodeCanvasGuideEditorCoordinator.cpp
            src/UI/NodeCanvasNodeMenu.cpp
            src/UI/NodeCanvasShapeAuthoring.cpp
            src/UI/NodeWorkspace.cpp
            src/UI/NodeWorkspacePatterns.cpp
            src/UI/ReferencePitchEditor.cpp
            src/UI/SurfaceAppearanceDialog.cpp
            bench/RealtimeDiagnostics.cpp
            ${GRAPH_SOURCES}
            ${RUNTIME_SOURCES}
            ${NODE_SOURCES}
            ${CANVAS_ARCHITECTURE_SOURCES}
            "${CMAKE_CURRENT_SOURCE_DIR}/src/App/GraphDocumentReplacement.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/App/SpyMovieExport.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/SpyMovieExportWindow.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/App/GraphFileHistory.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/App/LibraryFavorites.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/App/Automation/CycleV2AutomationCommand.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/App/Automation/NodeAuthoringAutomation.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/App/Automation/GuideCurveAutomation.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/App/Automation/TrimeshAuthoringAutomation.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/App/Automation/EnvelopeAuthoringAutomation.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/App/Automation/MeshTopologyAutomation.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/App/Automation/CycleV2AutomationAssertions.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/App/Automation/CycleV2AutomationProtocol.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/App/Automation/OfflineAudioCaptureAutomation.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/App/Automation/PatternScheduleAutomation.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/App/Automation/SpyFrameAutomation.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/App/Automation/ImpulseResponseImportAutomation.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/App/StandaloneAudioEngine.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/App/WorkspaceAudioEngine.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/Reference/ReferenceSampleAnalysis.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/Reference/ReferenceLibrary.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/Reference/ReferenceAutomation.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/PresetBrowserPage.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/PresetPacks.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/PresetPackMenu.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/ReferenceSurfaceCache.cpp"
            ${TEST_SOURCES}
        )
        add_dependencies(${PROJECT_NAME}_tests CycleV2GraphMigrator)

        if(APPLE)
            add_library(CycleTestLocks SHARED bench/MacLockDiagnostics.cpp)
            target_link_libraries(${PROJECT_NAME}_tests PRIVATE CycleTestLocks)
        endif()
        target_compile_definitions(${PROJECT_NAME}_tests PRIVATE
            BUILD_TESTING=1
            CYCLE_V2_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
            CYCLE_V2_TEST_OUTPUT_DIR="${CMAKE_CURRENT_BINARY_DIR}/test-output"
            JUCE_APP_CONFIG_HEADER="${CMAKE_CURRENT_SOURCE_DIR}/src/incl/JucePluginDefines.h"
        )

        target_include_directories(${PROJECT_NAME}_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${SVG_DATA_DIR}
            ${JUCE_MODULES_DIR}
            ${IPP_DIR}/include/ipp
        )

        target_link_libraries(${PROJECT_NAME}_tests PRIVATE
            AmaranthLib
            Catch2::Catch2WithMain
        )

        include(CTest)
        include(Catch)
        catch_discover_tests(${PROJECT_NAME}_tests)
    endif()
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -O3)
endif()

if(UNIX AND NOT APPLE)
    install(TARGETS ${PROJECT_NAME}
        RUNTIME DESTINATION bin
    )
elseif(APPLE)
    install(TARGETS ${PROJECT_NAME}
        BUNDLE DESTINATION Applications
    )
endif()
