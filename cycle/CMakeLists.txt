# cycle/CMakeLists.txt
project(Cycle VERSION 1.9.0)

set(JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../lib/JuceLibraryCode")
set(CYCLE_JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/JuceLibraryCode")
set(AAX_SDK_DIR "${JUCE_MODULES_DIR}/juce_audio_plugin_client/AAX/SDK")
set(CYCLE_VERSION_BASE_REVISION 2603)
set(CYCLE_VERSION_SOURCE_REVISION 503)

find_package(Git QUIET)
if(Git_FOUND)
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-list --count HEAD
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        OUTPUT_VARIABLE CYCLE_GIT_COMMIT_COUNT
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )

    if(CYCLE_GIT_COMMIT_COUNT MATCHES "^[0-9]+$")
        set(CYCLE_VERSION_SOURCE_REVISION "${CYCLE_GIT_COMMIT_COUNT}")
    endif()
endif()

math(EXPR CYCLE_VERSION_REVISION "${CYCLE_VERSION_BASE_REVISION} + ${CYCLE_VERSION_SOURCE_REVISION}")
set(CYCLE_VERSION_SHORT "${PROJECT_VERSION}")
set(CYCLE_VERSION_STRING "${PROJECT_VERSION}.${CYCLE_VERSION_REVISION}")
set(CYCLE_VERSION_CODE "0x10900")

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/CycleVersionCode.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/CycleVersionCode.h"
    @ONLY
)

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/CycleVersion.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/CycleVersion.h"
    @ONLY
)

if(AMARANTH_BUILD_CYCLE_QT)
    # Configure checks reviewed SDK profiles; installation remains explicit.
    include("${CMAKE_SOURCE_DIR}/cmake/ValidateJuceSdkPatch.cmake")
    amaranth_validate_juce_patch(
        "${CMAKE_SOURCE_DIR}/patches/juce/8.0.4/audio-device-channel-selection-core.json"
        "scripts/apply_juce_audio_channel_core.py")
    amaranth_validate_juce_patch(
        "${CMAKE_SOURCE_DIR}/patches/juce/8.0.4/control-drag-core.json"
        "scripts/apply_juce_control_drag_core.py")
endif()

file(GLOB_RECURSE APP_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
    "${JUCE_DIR}/*.cpp"
    "${JUCE_DIR}/*.c"
)

list(REMOVE_ITEM APP_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/App/CycleAudioDeviceOptions.cpp")

set(APP_TEST_SOURCES ${APP_SOURCES})
list(FILTER APP_TEST_SOURCES INCLUDE REGEX ".*/tests/.*\\.cpp$")

if(BUILD_TYPE STREQUAL "Standalone")
    # These compile to empty objects in standalone/test builds, which only adds ranlib noise.
    list(FILTER APP_SOURCES EXCLUDE REGEX ".*/include_juce_audio_processors_(ara|lv2_libs)\\.cpp$")
endif()

list(FILTER APP_SOURCES EXCLUDE REGEX ".*tests/.*\\.cpp$")

set(CYCLE_SYNTH_RUNTIME_SOURCES
    src/Audio/SynthAudioSource.cpp
    src/Audio/Synthesizer.cpp
    src/Audio/ModulationService.cpp
    src/Audio/GuideCurveRuntime.cpp
    src/Audio/Voices/CycleBasedVoice.cpp
    src/Audio/Voices/SynthesizerVoice.cpp
    src/Audio/Voices/SynthUnisonVoice.cpp
    src/Audio/Voices/SynthFilterVoice.cpp
    src/Curve/Rasterization/Rasterizer/VoiceMeshRasterizer.cpp
    src/Audio/Effects/EffectParameterState.cpp
    src/Audio/Effects/Delay.cpp
    src/Audio/Effects/Equalizer.cpp
    src/Audio/Effects/Reverb.cpp
    src/Audio/Effects/Unison.cpp
    src/Audio/Effects/UnisonState.cpp
    src/Audio/Effects/WaveShaper.cpp
    src/Audio/Effects/WaveshaperState.cpp
    src/Audio/Effects/IrModeller.cpp
    src/Audio/Effects/IrModellerState.cpp
    src/Audio/Effects/IrModellerProducts.cpp
)
list(TRANSFORM CYCLE_SYNTH_RUNTIME_SOURCES PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
list(REMOVE_ITEM APP_SOURCES ${CYCLE_SYNTH_RUNTIME_SOURCES})
list(REMOVE_ITEM APP_TEST_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestEnvelopeGraphicSource.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestEnvelopeCurvePresentation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestSpectrogramGraphicSource.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestSpectrogramRefreshRouting.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestSpectrogramPresentation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestSpectrumGraphicSource.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestTimeGraphicSource.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestSourceLayerMembership.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestSpectrum2DPresentation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestSpectrumPointerInteraction.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestAuthoringCoordinatePresentation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestWaveformProcessedPresentation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestWaveformWaterfallPresentation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestWaveformViewState.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestMeshPresetCatalog.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestSourceMeshChooserSession.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestSourceMeshCommands.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestGuideCurveFrontend.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestGuideLayerMembership.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestGuideMeshChooser.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestCycleLayoutDocument.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestGeneralControlsPresentation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestPresetFileChooserPresentation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestCyclePresetFileCommands.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/tests/TestVisualDspPreparation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/TestRealSourceRuntime.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/Support/HeadlessRealSource.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/Support/EnvelopeConstructionProofTrace.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/Support/ColdBootstrapState.cpp"
)

list(REMOVE_ITEM APP_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Audio/OscillatorLayerState.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/CycleMeshDocument.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/CycleEffectsDocument.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/CycleOscillatorDocument.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/CycleMorphDocument.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/CycleLayoutDocument.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/Layout/CycleLayout.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/CycleEnvelopeDefaults.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/CyclePresetPreparation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/CycleEffectMeshDefaults.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/App/UnisonEditorState.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UI/Widgets/CycleKeyboardInput.cpp"
)

add_library(CycleLayoutDocument STATIC
    src/App/CycleLayoutDocument.cpp
    src/UI/Layout/CycleLayout.cpp
)
set_property(TARGET CycleLayoutDocument PROPERTY POSITION_INDEPENDENT_CODE ON)
target_include_directories(CycleLayoutDocument PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(CycleLayoutDocument PUBLIC AmaranthLib)

set(CYCLE_FRONTEND_PRESENTATION_SOURCES
    src/UI/Presentation/AboutPresentation.cpp
    src/UI/Presentation/QualitySettingsPresentation.cpp
    src/UI/Presentation/VisualSettingsPresentation.cpp
    src/UI/Presentation/AudioMenuPresentation.cpp
    src/UI/Presentation/FileMenuPresentation.cpp
    src/UI/Presentation/EditMenuPresentation.cpp
    src/UI/Presentation/GeneralControlsPresentation.cpp
    src/UI/Presentation/AuthoringToolPresentation.cpp
    src/UI/Presentation/TransportMenuPresentation.cpp
    src/UI/Presentation/PlaybackPresentation.cpp
    src/UI/Presentation/PresetFileChooserPresentation.cpp
    src/UI/Presentation/GuideCurvePresentation.cpp
    src/UI/Presentation/ModMatrixPresentation.cpp
    src/UI/Presentation/PresetBrowserPresentation.cpp
    src/UI/Presentation/PresetBrowserLayout.cpp
    src/UI/Presentation/PresetBrowserJucePainter.cpp
    src/UI/Presentation/WorkspacePresentation.cpp
    src/UI/Presentation/MorphPanelPresentation.cpp
    src/UI/Presentation/WorkspaceShortcutPresentation.cpp
    src/UI/Presentation/MorphSliderPresentation.cpp
    src/UI/Presentation/CubeDisplayPresentation.cpp
    src/UI/Presentation/OscillatorPanelPresentation.cpp
    src/UI/Presentation/OscillatorLayerParameterPresentation.cpp
    src/UI/Presentation/EffectRowPresentation.cpp
    src/UI/Presentation/DelayPresentation.cpp
    src/UI/Presentation/EffectKnobPresentation.cpp
    src/UI/Presentation/ReverbPresentation.cpp
    src/UI/Presentation/EqualizerPresentation.cpp
    src/UI/Presentation/UnisonPresentation.cpp
    src/UI/Presentation/WaveformPresentation.cpp
    src/UI/Presentation/WaveformSurfacePresentation.cpp
    src/UI/Presentation/WaveformProcessedPresentation.cpp
    src/UI/Presentation/WaveformWaterfallPresentation.cpp
    src/UI/Presentation/MeshSelectorPresentation.cpp
    src/UI/Presentation/WaveshaperPresentation.cpp
    src/UI/Presentation/IrModellerPresentation.cpp
    src/UI/Presentation/IrModellerGraphicPresentation.cpp
    src/UI/Presentation/EnvelopeCurvePresentation.cpp
    src/UI/Presentation/EnvelopeSurfacePresentation.cpp
    src/UI/Presentation/EnvelopeControlsPresentation.cpp
    src/UI/Presentation/SpectrogramPresentation.cpp
    src/UI/Presentation/Spectrum2DPresentation.cpp
    src/Inter/SpectrumPointerInteraction.cpp
    src/Inter/TimePointerInteraction.cpp
    src/Inter/EnvelopePointerInteraction.cpp
)
list(TRANSFORM CYCLE_FRONTEND_PRESENTATION_SOURCES PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
list(REMOVE_ITEM APP_SOURCES ${CYCLE_FRONTEND_PRESENTATION_SOURCES})
add_library(CycleFrontendPresentation STATIC ${CYCLE_FRONTEND_PRESENTATION_SOURCES})
set_property(TARGET CycleFrontendPresentation PROPERTY POSITION_INDEPENDENT_CODE ON)
target_include_directories(CycleFrontendPresentation
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src"
    PRIVATE "${CMAKE_CURRENT_BINARY_DIR}"
)
target_link_libraries(CycleFrontendPresentation PUBLIC CycleLayoutDocument AmaranthLib)

set(CYCLE_GRAPHIC_DSP_SOURCES
    src/App/WaveshaperGraphicSource.cpp
    src/App/IrModellerGraphicSource.cpp
    src/UI/VisualDsp.cpp
    src/UI/VisualDspTime.cpp
    src/UI/VisualDspEnvelopes.cpp
    src/UI/VisualDspSpectrum.cpp
    src/UI/VisualDspEffects.cpp
    src/UI/VisualDspSamples.cpp
    src/Curve/Rasterization/Rasterizer/GraphicRasterizer.cpp
    src/Updating/GraphicRefreshPlan.cpp
    src/Updating/GraphicPreparationObservation.cpp
    src/Curve/Rasterization/Policies/Graphic/GraphicPlaybackPreparation.cpp
)
list(TRANSFORM CYCLE_GRAPHIC_DSP_SOURCES PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
list(REMOVE_ITEM APP_SOURCES ${CYCLE_GRAPHIC_DSP_SOURCES})
add_library(CycleGraphicDsp STATIC ${CYCLE_GRAPHIC_DSP_SOURCES})
set_property(TARGET CycleGraphicDsp PROPERTY POSITION_INDEPENDENT_CODE ON)
target_include_directories(CycleGraphicDsp PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(CycleGraphicDsp PUBLIC CycleSynthRuntime CycleMorphDocument AmaranthLib)

set(CYCLE_COLD_BOOTSTRAP_SOURCES
    src/App/CycleEngineBootstrap.cpp
    src/App/CycleGraphicPositioner.cpp
    src/App/CycleAudioPlayback.cpp
    src/App/CycleTransport.cpp
    src/App/CyclePresetAdmission.cpp
    src/App/CycleEngineConfiguration.cpp
    src/App/CyclePresetBrowserSettings.cpp
    src/App/CyclePresetFileCommands.cpp
    src/App/CycleAudioOptions.cpp
    src/App/CycleQualityOptions.cpp
    src/App/CycleVisualOptions.cpp
    src/App/VertexDisplayOptions.cpp
    src/App/EnvelopeGraphicSource.cpp
    src/App/EnvelopeSurfaceGraphicSource.cpp
    src/App/EnvelopeEditorState.cpp
    src/App/GraphicProductsSource.cpp
    src/App/SpectrumGraphicSource.cpp
    src/App/TimeGraphicSource.cpp
    src/App/MeshDepthLineSource.cpp
    src/App/TimeDepthLineSource.cpp
    src/App/GuideCurveGraphicSource.cpp
    src/App/GuideLayerMembership.cpp
    src/App/GuideMeshChooserSession.cpp
    src/App/GuideMeshCommands.cpp
    src/App/WaveshaperMeshChooserSession.cpp
    src/App/WaveshaperMeshCommands.cpp
    src/App/IrModellerMeshChooserSession.cpp
    src/App/IrModellerMeshCommands.cpp
    src/App/EnvelopeMeshChooserSession.cpp
    src/App/EnvelopeMeshCommands.cpp
    src/Audio/GuideCurveLevelState.cpp
    src/App/SourceLayerMembership.cpp
    src/App/MeshPresetCatalog.cpp
    src/App/MeshPreviewLease.cpp
    src/App/SourceMeshChooserSession.cpp
    src/App/SourceMeshCommands.cpp
    src/App/MeshPresetSaveFile.cpp
    src/App/Directories.cpp
    src/App/WaveformViewState.cpp
    src/App/AuthoringToolState.cpp
    src/App/CycleMeshSeed.cpp
    src/Audio/AudioSourceRepo.cpp
    src/Audio/WavAudioSource.cpp
)
if(AMARANTH_BUILD_CYCLE_QT)
    list(APPEND CYCLE_COLD_BOOTSTRAP_SOURCES src/App/CycleAudioDeviceOptions.cpp)
endif()
list(TRANSFORM CYCLE_COLD_BOOTSTRAP_SOURCES PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
list(REMOVE_ITEM APP_SOURCES ${CYCLE_COLD_BOOTSTRAP_SOURCES})

add_library(CycleEngineBootstrap STATIC ${CYCLE_COLD_BOOTSTRAP_SOURCES})
set_property(TARGET CycleEngineBootstrap PROPERTY POSITION_INDEPENDENT_CODE ON)
target_include_directories(CycleEngineBootstrap
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src"
    PRIVATE "${CMAKE_CURRENT_BINARY_DIR}"
)
target_compile_options(CycleEngineBootstrap PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-include>
    $<$<COMPILE_LANGUAGE:CXX>:App/CycleLayerGroups.h>
)
target_compile_definitions(CycleEngineBootstrap PRIVATE CYCLE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(CycleEngineBootstrap PUBLIC
    CycleSynthRuntime CycleMeshDocument CycleEffectsDocument CycleOscillatorDocument CycleEnvelopeDefaults
    CycleEffectMeshDefaults CycleMorphDocument CycleLayoutDocument CycleGraphicDsp CycleFrontendPresentation
    CyclePresetPreparation
)

add_library(CycleKeyboardInput STATIC src/UI/Widgets/CycleKeyboardInput.cpp)
set_property(TARGET CycleKeyboardInput PROPERTY POSITION_INDEPENDENT_CODE ON)
target_include_directories(CycleKeyboardInput PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(CycleKeyboardInput PUBLIC AmaranthLib)

add_library(CycleUnisonEditor STATIC src/App/UnisonEditorState.cpp)
set_property(TARGET CycleUnisonEditor PROPERTY POSITION_INDEPENDENT_CODE ON)
target_include_directories(CycleUnisonEditor PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(CycleUnisonEditor PUBLIC CycleSynthRuntime)

add_library(CyclePresetPreparation STATIC src/App/CyclePresetPreparation.cpp)
set_property(TARGET CyclePresetPreparation PROPERTY POSITION_INDEPENDENT_CODE ON)
target_include_directories(CyclePresetPreparation PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(CyclePresetPreparation PUBLIC CycleSynthRuntime CycleEffectMeshDefaults)

add_library(CycleEffectMeshDefaults STATIC src/App/CycleEffectMeshDefaults.cpp)
set_property(TARGET CycleEffectMeshDefaults PROPERTY POSITION_INDEPENDENT_CODE ON)
target_include_directories(CycleEffectMeshDefaults PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(CycleEffectMeshDefaults PUBLIC AmaranthLib)

add_library(CycleMeshDocument STATIC src/App/CycleMeshDocument.cpp)
set_property(TARGET CycleMeshDocument PROPERTY POSITION_INDEPENDENT_CODE ON)
target_include_directories(CycleMeshDocument PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(CycleMeshDocument PUBLIC AmaranthLib)

add_library(CycleEnvelopeDefaults STATIC src/App/CycleEnvelopeDefaults.cpp)
set_property(TARGET CycleEnvelopeDefaults PROPERTY POSITION_INDEPENDENT_CODE ON)
target_include_directories(CycleEnvelopeDefaults PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(CycleEnvelopeDefaults PUBLIC AmaranthLib)

add_library(CycleOscillatorLayerState STATIC src/Audio/OscillatorLayerState.cpp)
set_property(TARGET CycleOscillatorLayerState PROPERTY POSITION_INDEPENDENT_CODE ON)
target_include_directories(CycleOscillatorLayerState PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(CycleOscillatorLayerState PUBLIC AmaranthLib)

add_library(CycleSynthRuntime STATIC ${CYCLE_SYNTH_RUNTIME_SOURCES})
set_property(TARGET CycleSynthRuntime PROPERTY POSITION_INDEPENDENT_CODE ON)
target_include_directories(CycleSynthRuntime
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src"
    PRIVATE "${CMAKE_CURRENT_BINARY_DIR}"
)
target_link_libraries(CycleSynthRuntime PUBLIC AmaranthLib CycleOscillatorLayerState)

add_library(CycleEffectsDocument STATIC src/App/CycleEffectsDocument.cpp)
set_property(TARGET CycleEffectsDocument PROPERTY POSITION_INDEPENDENT_CODE ON)
target_include_directories(CycleEffectsDocument
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src"
    PRIVATE "${CMAKE_CURRENT_BINARY_DIR}"
)
target_link_libraries(CycleEffectsDocument PUBLIC CycleSynthRuntime)

add_library(CycleOscillatorDocument STATIC src/App/CycleOscillatorDocument.cpp)
set_property(TARGET CycleOscillatorDocument PROPERTY POSITION_INDEPENDENT_CODE ON)
target_include_directories(CycleOscillatorDocument
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src"
    PRIVATE "${CMAKE_CURRENT_BINARY_DIR}"
)
target_link_libraries(CycleOscillatorDocument PUBLIC CycleSynthRuntime)

add_library(CycleMorphDocument STATIC src/App/CycleMorphDocument.cpp)
set_property(TARGET CycleMorphDocument PROPERTY POSITION_INDEPENDENT_CODE ON)
target_include_directories(CycleMorphDocument
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src"
    PRIVATE "${CMAKE_CURRENT_BINARY_DIR}"
)
target_link_libraries(CycleMorphDocument PUBLIC CycleSynthRuntime)

target_compile_options(CycleSynthRuntime PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-include>
    $<$<COMPILE_LANGUAGE:CXX>:App/CycleLayerGroups.h>
)

if(APPLE)
    file(GLOB JUCE_OBJCXX_SOURCES
        "${JUCE_DIR}/*.cpp"
        "${JUCE_DIR}/*.mm"
        "${CYCLE_JUCE_DIR}/include_juce_audio_plugin_client_*.cpp"
        "${CYCLE_JUCE_DIR}/include_juce_audio_plugin_client_*.mm"
    )

    set_source_files_properties(
        ${JUCE_OBJCXX_SOURCES}
        PROPERTIES
        COMPILE_FLAGS "-x objective-c++"
    )
endif()

set_source_files_properties(
    "${JUCE_DIR}/include_juce_graphics_Harfbuzz.cpp"
    PROPERTIES
    COMPILE_OPTIONS "$<$<COMPILE_LANG_AND_ID:CXX,AppleClang,Clang>:-Wno-nontrivial-memcall>"
)

# Define different targets based on build type
if(BUILD_TYPE STREQUAL "Standalone")
    add_executable(${PROJECT_NAME} MACOSX_BUNDLE ${APP_SOURCES})
    set(TARGET_TYPE "Standalone")
else()
    if(APPLE)
        set(PLUGIN_CLIENT_SOURCES
            "${CYCLE_JUCE_DIR}/include_juce_audio_plugin_client_AAX.mm"
            "${CYCLE_JUCE_DIR}/include_juce_audio_plugin_client_AAX_utils.cpp"
            "${CYCLE_JUCE_DIR}/include_juce_audio_plugin_client_AU_1.mm"
            "${CYCLE_JUCE_DIR}/include_juce_audio_plugin_client_AU_2.mm"
            "${CYCLE_JUCE_DIR}/include_juce_audio_plugin_client_LV2.mm"
            "${CYCLE_JUCE_DIR}/include_juce_audio_plugin_client_VST3.mm"
        )
    else()
        set(PLUGIN_CLIENT_SOURCES
            "${CYCLE_JUCE_DIR}/include_juce_audio_plugin_client_AAX.cpp"
            "${CYCLE_JUCE_DIR}/include_juce_audio_plugin_client_AAX_utils.cpp"
            "${CYCLE_JUCE_DIR}/include_juce_audio_plugin_client_LV2.cpp"
            "${CYCLE_JUCE_DIR}/include_juce_audio_plugin_client_VST3.cpp"
        )
    endif()

    add_library(${PROJECT_NAME} MODULE ${APP_SOURCES} ${PLUGIN_CLIENT_SOURCES})
    set(TARGET_TYPE "Plugin")
endif()

if(APPLE AND BUILD_TYPE STREQUAL "Standalone")
    set(CYCLE_INFO_PLIST ${CMAKE_CURRENT_BINARY_DIR}/CycleInfo.plist)
    set(CYCLE_ICON ${CMAKE_CURRENT_SOURCE_DIR}/resources/Cycle.icns)

    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/Info.plist.in"
        "${CYCLE_INFO_PLIST}"
        @ONLY
    )

    if(EXISTS ${CYCLE_INFO_PLIST})
        set_target_properties(${PROJECT_NAME} PROPERTIES
            MACOSX_BUNDLE_INFO_PLIST ${CYCLE_INFO_PLIST}
        )
    endif()

    if(EXISTS ${CYCLE_ICON})
        set_source_files_properties(${CYCLE_ICON} PROPERTIES
            MACOSX_PACKAGE_LOCATION "Resources"
        )
        target_sources(${PROJECT_NAME} PRIVATE ${CYCLE_ICON})
        set_target_properties(${PROJECT_NAME} PROPERTIES
            MACOSX_BUNDLE_ICON_FILE "Cycle.icns"
        )
    endif()
endif()

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${JUCE_DIR}
    ${CYCLE_JUCE_DIR}
    ${JUCE_MODULES_DIR}
    ${JUCE_MODULES_DIR}/juce_audio_plugin_client/AU
    ${JUCE_MODULES_DIR}/juce_audio_processors/format_types/LV2_SDK
    ${JUCE_MODULES_DIR}/juce_audio_processors/format_types/LV2_SDK/lv2
    ${AAX_SDK_DIR}
    ${AAX_SDK_DIR}/Interfaces
    ${AAX_SDK_DIR}/Interfaces/ACF
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    CYCLE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    JUCE_APP_CONFIG_HEADER="${CMAKE_CURRENT_SOURCE_DIR}/src/Incl/JucePluginDefines.h"
)

target_compile_options(${PROJECT_NAME} PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-include>
    $<$<COMPILE_LANGUAGE:CXX>:App/CycleLayerGroups.h>
)

# Base definitions for both builds
set(BASE_DEFINITIONS
    JUCE_PROJUCER_VERSION=0x80004
    JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1
#    JUCE_STRICT_REFCOUNTEDPOINTER=1
#    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_USE_MP3AUDIOFORMAT=1
)

if(BUILD_TYPE STREQUAL "Plugin")
    list(APPEND BASE_DEFINITIONS
        JUCE_STANDALONE_APPLICATION=0
        JucePlugin_Build_VST3=1
        JucePlugin_Build_AAX=1
        JucePlugin_Build_LV2=1
    )

    if(APPLE)
        list(APPEND BASE_DEFINITIONS JucePlugin_Build_AU=1)
    endif()
else()
    list(APPEND BASE_DEFINITIONS
        JUCE_STANDALONE_APPLICATION=1
        JucePlugin_Build_Standalone=1
        JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1
    )
endif()

# Platform-specific definitions
if(UNIX AND NOT APPLE)
    list(APPEND BASE_DEFINITIONS LINUX=1)
elseif(APPLE)
    list(APPEND BASE_DEFINITIONS MAC=1)
endif()

target_compile_definitions(${PROJECT_NAME} PRIVATE ${BASE_DEFINITIONS})
target_compile_definitions(CycleSynthRuntime PRIVATE
    ${BASE_DEFINITIONS}
    JUCE_APP_CONFIG_HEADER="${CMAKE_CURRENT_SOURCE_DIR}/src/Incl/JucePluginDefines.h"
)
target_compile_definitions(CycleEngineBootstrap PRIVATE
    ${BASE_DEFINITIONS}
    JUCE_APP_CONFIG_HEADER="${CMAKE_CURRENT_SOURCE_DIR}/src/Incl/JucePluginDefines.h"
)
target_compile_definitions(CycleEffectsDocument PRIVATE
    ${BASE_DEFINITIONS}
    JUCE_APP_CONFIG_HEADER="${CMAKE_CURRENT_SOURCE_DIR}/src/Incl/JucePluginDefines.h"
)
target_compile_definitions(CycleOscillatorDocument PRIVATE
    ${BASE_DEFINITIONS}
    JUCE_APP_CONFIG_HEADER="${CMAKE_CURRENT_SOURCE_DIR}/src/Incl/JucePluginDefines.h"
)
target_compile_definitions(CycleMorphDocument PRIVATE
    ${BASE_DEFINITIONS}
    JUCE_APP_CONFIG_HEADER="${CMAKE_CURRENT_SOURCE_DIR}/src/Incl/JucePluginDefines.h"
)

if(BUILD_TYPE STREQUAL "Plugin")
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/JuceLV2Defines.h.in"
        "${CMAKE_CURRENT_BINARY_DIR}/JuceLV2Defines.h"
        @ONLY
    )
endif()

if(APPLE AND BUILD_TYPE STREQUAL "Plugin")
    set(PLUGIN_FORMAT_LOWER "vst3")
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/PluginInfo.plist.in"
        "${CMAKE_CURRENT_BINARY_DIR}/CycleVST3Info.plist"
        @ONLY
    )

    set(PLUGIN_FORMAT_LOWER "aax")
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/PluginInfo.plist.in"
        "${CMAKE_CURRENT_BINARY_DIR}/CycleAAXInfo.plist"
        @ONLY
    )

    set(PLUGIN_FORMAT_LOWER "au")
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/PluginInfo.plist.in"
        "${CMAKE_CURRENT_BINARY_DIR}/CycleAUInfo.plist"
        @ONLY
    )

    set(AAX_BUNDLE_DIR "${CMAKE_CURRENT_BINARY_DIR}/Cycle.aaxplugin")
    set(AU_BUNDLE_DIR "${CMAKE_CURRENT_BINARY_DIR}/Cycle.component")
    set(LV2_BUNDLE_DIR "${CMAKE_CURRENT_BINARY_DIR}/Cycle.lv2")

    set_target_properties(${PROJECT_NAME} PROPERTIES
        BUNDLE TRUE
        BUNDLE_EXTENSION vst3
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_BINARY_DIR}/CycleVST3Info.plist"
        OUTPUT_NAME "Cycle"
        PREFIX ""
        SUFFIX ".vst3"
        XCODE_ATTRIBUTE_GENERATE_PKGINFO_FILE YES
        XCODE_ATTRIBUTE_LIBRARY_STYLE Bundle
        XCODE_ATTRIBUTE_WRAPPER_EXTENSION vst3
    )

    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E remove_directory "${AAX_BUNDLE_DIR}"
        COMMAND "${CMAKE_COMMAND}" -E remove_directory "${AU_BUNDLE_DIR}"
        COMMAND "${CMAKE_COMMAND}" -E remove_directory "${LV2_BUNDLE_DIR}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${AAX_BUNDLE_DIR}/Contents/MacOS"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${AAX_BUNDLE_DIR}/Contents/Resources"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${AU_BUNDLE_DIR}/Contents/MacOS"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${AU_BUNDLE_DIR}/Contents/Resources"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${LV2_BUNDLE_DIR}"
        COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:${PROJECT_NAME}>" "${AAX_BUNDLE_DIR}/Contents/MacOS/Cycle"
        COMMAND "${CMAKE_COMMAND}" -E copy "${CMAKE_CURRENT_BINARY_DIR}/CycleAAXInfo.plist" "${AAX_BUNDLE_DIR}/Contents/Info.plist"
        COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:${PROJECT_NAME}>" "${AU_BUNDLE_DIR}/Contents/MacOS/Cycle"
        COMMAND "${CMAKE_COMMAND}" -E copy "${CMAKE_CURRENT_BINARY_DIR}/CycleAUInfo.plist" "${AU_BUNDLE_DIR}/Contents/Info.plist"
        COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:${PROJECT_NAME}>" "${LV2_BUNDLE_DIR}/Cycle"
        COMMAND "${CMAKE_COMMAND}" -E copy "${CMAKE_CURRENT_SOURCE_DIR}/resources/lv2/manifest.ttl" "${LV2_BUNDLE_DIR}/manifest.ttl"
        COMMAND "${CMAKE_COMMAND}" -E copy "${CMAKE_CURRENT_SOURCE_DIR}/resources/lv2/Cycle.ttl" "${LV2_BUNDLE_DIR}/Cycle.ttl"
        VERBATIM
    )

    add_custom_target(${PROJECT_NAME}_AAX DEPENDS ${PROJECT_NAME})
    add_custom_target(${PROJECT_NAME}_AU DEPENDS ${PROJECT_NAME})
    add_custom_target(${PROJECT_NAME}_LV2 DEPENDS ${PROJECT_NAME})
endif()

target_link_libraries(${PROJECT_NAME} PRIVATE
    AmaranthLib
)

# might be redundant
if(UNIX AND NOT APPLE)
    target_link_libraries(${PROJECT_NAME} PRIVATE
        pthread
        rt
        dl
    )
elseif(APPLE)
    target_link_libraries(${PROJECT_NAME} PRIVATE
        ${COCOA_FRAMEWORK}
        ${CORE_AUDIO_FRAMEWORK}
        ${CORE_MIDI_FRAMEWORK}
        ${AUDIO_TOOLBOX_FRAMEWORK}
        ${ACCELERATE_FRAMEWORK}
        ${OPENGL_FRAMEWORK}
        ${WEBKIT_FRAMEWORK}
        ${IOKIT_FRAMEWORK}
    )
endif()

target_link_libraries(${PROJECT_NAME} PRIVATE
    CycleSynthRuntime CycleOscillatorLayerState CycleMeshDocument CycleEffectsDocument CycleOscillatorDocument
    CycleEnvelopeDefaults CycleEngineBootstrap CyclePresetPreparation CycleFrontendPresentation CycleUnisonEditor CycleKeyboardInput
)

target_link_directories(${PROJECT_NAME} PRIVATE
)

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_options(${PROJECT_NAME} PRIVATE -g -ggdb -O0)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -O3)
endif()

if(NOT APPLE)
    target_include_directories(${PROJECT_NAME} PRIVATE
        ${IPP_DIR}/include/ipp
    )

    target_link_directories(${PROJECT_NAME} PRIVATE
        ${IPP_DIR}/lib
    )

    target_link_options(${PROJECT_NAME} PRIVATE -fvisibility=hidden)
endif()

if(BUILD_TESTING)
    add_library(CycleEnvelopeConstructionProofSupport STATIC
        src/App/tests/Support/EnvelopeConstructionProofTrace.cpp
    )
    target_link_libraries(CycleEnvelopeConstructionProofSupport PUBLIC AmaranthLib Catch2::Catch2)

    add_library(CycleColdBootstrapProofSupport STATIC src/App/tests/Support/ColdBootstrapState.cpp)
    target_link_libraries(CycleColdBootstrapProofSupport PUBLIC
        CycleEngineBootstrap CycleEnvelopeConstructionProofSupport Catch2::Catch2
    )

    # Add test executable only for explicit test builds.
    add_executable(${PROJECT_NAME}_tests ${APP_TEST_SOURCES} ${APP_SOURCES}
        src/App/tests/Support/HeadlessRealSource.cpp
    )

    target_include_directories(${PROJECT_NAME}_tests PRIVATE
            "/usr/local/include"
            ${CMAKE_CURRENT_BINARY_DIR}
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${CMAKE_CURRENT_SOURCE_DIR}/tests
            ${JUCE_DIR}
            ${JUCE_MODULES_DIR}
            ${ALSA_INCLUDE_DIRS}
            ${FREETYPE_INCLUDE_DIRS}
            ${FONTCONFIG_INCLUDE_DIRS}
            ${OPENGL_INCLUDE_DIRS}
            ${CURL_INCLUDE_DIRS}
            ${GTK3_INCLUDE_DIRS}
            ${WEBKIT_INCLUDE_DIRS}
    )

    target_compile_definitions(${PROJECT_NAME}_tests PRIVATE
        BUILD_TESTING=1
        CYCLE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
        JUCE_APP_CONFIG_HEADER="${CMAKE_CURRENT_SOURCE_DIR}/src/Incl/JucePluginDefines.h"
    )

    target_compile_options(${PROJECT_NAME}_tests PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-include>
        $<$<COMPILE_LANGUAGE:CXX>:App/CycleLayerGroups.h>
    )

    target_link_libraries(${PROJECT_NAME}_tests PRIVATE
        AmaranthLib
        Catch2::Catch2WithMain
        CycleSynthRuntime
        CycleOscillatorLayerState
        CycleMeshDocument
        CycleEffectsDocument
        CycleOscillatorDocument
        CycleEnvelopeDefaults
        CycleEnvelopeConstructionProofSupport
        CycleEngineBootstrap
        CycleColdBootstrapProofSupport
        CyclePresetPreparation
        CycleFrontendPresentation
        CycleUnisonEditor
        CycleKeyboardInput
    )

    if(AMARANTH_BUILD_CYCLE_QT)
        target_link_libraries(${PROJECT_NAME}_tests PRIVATE CycleNativeDocument)
        target_compile_definitions(${PROJECT_NAME}_tests PRIVATE CYCLE_COLD_WITH_NATIVE=1)
    endif()

    if(NOT APPLE)
        target_include_directories(${PROJECT_NAME}_tests PRIVATE
            ${IPP_DIR}/include/ipp
        )
    endif()

    include(Catch)
    catch_discover_tests(${PROJECT_NAME}_tests)

    add_executable(CycleEnvelopeConstruction_tests src/App/tests/TestEnvelopeConstructionCore.cpp)
    target_compile_definitions(CycleEnvelopeConstruction_tests PRIVATE CYCLE_CONSTRUCTION_HEADLESS=1)
    target_link_libraries(CycleEnvelopeConstruction_tests PRIVATE
        CycleEnvelopeDefaults CycleEnvelopeConstructionProofSupport Catch2::Catch2WithMain
    )
    catch_discover_tests(CycleEnvelopeConstruction_tests TEST_PREFIX "Headless/")
    add_test(NAME EnvelopeConstructionBoundaryParser
        COMMAND "${CMAKE_COMMAND}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/Support/TestEnvelopeConstructionSymbols.cmake"
    )
    add_test(NAME "CycleEnvelopeConstruction_tests/NoLegacyPresentation"
        COMMAND "${CMAKE_COMMAND}"
            "-DNM:FILEPATH=${CMAKE_NM}"
            "-DBINARY:FILEPATH=$<TARGET_FILE:CycleEnvelopeConstruction_tests>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/Support/AssertEnvelopeConstructionBoundary.cmake"
    )

    add_executable(CycleOscillatorLayerState_tests src/App/tests/TestOscillatorLayerState.cpp)
    target_link_libraries(CycleOscillatorLayerState_tests PRIVATE
        CycleOscillatorLayerState CycleFrontendPresentation Catch2::Catch2WithMain
    )
    target_compile_definitions(CycleOscillatorLayerState_tests PRIVATE CYCLE_LAYER_HEADLESS=1)
    catch_discover_tests(CycleOscillatorLayerState_tests TEST_PREFIX "Headless/")

    add_executable(CycleMeshDocument_tests src/App/tests/TestEnvelopeDocument.cpp)
    target_link_libraries(CycleMeshDocument_tests PRIVATE CycleMeshDocument Catch2::Catch2WithMain)
    target_compile_definitions(CycleMeshDocument_tests PRIVATE
        CYCLE_ENVELOPE_HEADLESS=1
        CYCLE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    )
    catch_discover_tests(CycleMeshDocument_tests TEST_PREFIX "Headless/")

    add_executable(CycleSynthRuntime_tests
        src/App/tests/TestRealSourceRuntime.cpp
        src/App/tests/Support/HeadlessRealSource.cpp
        src/App/tests/Support/RealSourceTrace.cpp
    )
    target_link_libraries(CycleSynthRuntime_tests PRIVATE
        CycleSynthRuntime CycleMeshDocument CycleEffectsDocument CycleOscillatorDocument CyclePresetPreparation Catch2::Catch2WithMain
    )
    target_compile_definitions(CycleSynthRuntime_tests PRIVATE
        CYCLE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    )
    catch_discover_tests(CycleSynthRuntime_tests TEST_PREFIX "Headless/")

    add_executable(CycleEffectsDocument_tests
        src/App/tests/TestCycleEffectsDocument.cpp
        src/App/tests/Support/HeadlessRealSource.cpp
        src/App/tests/Support/RealSourceTrace.cpp
    )
    target_compile_definitions(CycleEffectsDocument_tests PRIVATE
        CYCLE_EFFECTS_HEADLESS=1
        CYCLE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    )
    target_link_libraries(CycleEffectsDocument_tests PRIVATE
        CycleEffectsDocument CycleMeshDocument CycleOscillatorDocument CyclePresetPreparation Catch2::Catch2WithMain
    )
    catch_discover_tests(CycleEffectsDocument_tests TEST_PREFIX "Headless/")

    add_executable(CycleMorphDocument_tests
        src/App/tests/TestCycleMorphDocument.cpp
        src/App/tests/Support/MorphDocumentTrace.cpp
        src/App/tests/Support/OscillatorDocumentTrace.cpp
        src/App/tests/Support/RealSourceTrace.cpp
    )
    target_compile_definitions(CycleMorphDocument_tests PRIVATE
        CYCLE_MORPH_HEADLESS=1
        CYCLE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    )
    target_link_libraries(CycleMorphDocument_tests PRIVATE
        CycleEngineBootstrap CyclePresetPreparation Catch2::Catch2WithMain
    )
    catch_discover_tests(CycleMorphDocument_tests TEST_PREFIX "Headless/")

    add_executable(CycleOscillatorDocument_tests
        src/App/tests/TestCycleOscillatorDocument.cpp
        src/App/tests/Support/OscillatorDocumentTrace.cpp
        src/App/tests/Support/HeadlessRealSource.cpp
        src/App/tests/Support/RealSourceTrace.cpp
    )
    target_compile_definitions(CycleOscillatorDocument_tests PRIVATE
        CYCLE_OSCILLATOR_HEADLESS=1
        CYCLE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    )
    target_link_libraries(CycleOscillatorDocument_tests PRIVATE
        CycleOscillatorDocument CycleEffectsDocument CycleMeshDocument CyclePresetPreparation Catch2::Catch2WithMain
    )
    catch_discover_tests(CycleOscillatorDocument_tests TEST_PREFIX "Headless/")

    # Compile the same test guard with counters genuinely disabled, without a runtime library exporting ON.
    add_executable(CyclePresetPreparationCostOff_tests src/App/tests/TestPresetPreparationCostGuard.cpp)
    target_include_directories(CyclePresetPreparationCostOff_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../lib/src"
    )
    target_compile_definitions(CyclePresetPreparationCostOff_tests PRIVATE AMARANTH_ENABLE_MESH_DIAGNOSTICS=0)
    target_link_libraries(CyclePresetPreparationCostOff_tests PRIVATE Catch2::Catch2WithMain)
    catch_discover_tests(CyclePresetPreparationCostOff_tests TEST_PREFIX "DiagnosticsOff/")

    add_executable(CyclePresetPreparation_tests src/App/tests/TestCyclePresetPreparation.cpp)
    target_link_libraries(CyclePresetPreparation_tests PRIVATE
        CyclePresetPreparation CycleEngineBootstrap Catch2::Catch2WithMain
    )
    target_compile_definitions(CyclePresetPreparation_tests PRIVATE
        CYCLE_PREPARATION_HEADLESS=1
        CYCLE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    )
    catch_discover_tests(CyclePresetPreparation_tests TEST_PREFIX "Headless/")
    add_test(NAME "CyclePresetPreparation_tests/NoLegacyPresentation"
        COMMAND "${CMAKE_COMMAND}"
            "-DNM:FILEPATH=${CMAKE_NM}"
            "-DBINARY:FILEPATH=$<TARGET_FILE:CyclePresetPreparation_tests>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/Support/AssertPresetPreparationBoundary.cmake"
    )

    add_executable(CycleSpectrogramGraphic_tests
        src/App/tests/TestSpectrogramGraphicSource.cpp
        src/App/tests/TestSpectrogramRefreshRouting.cpp
        src/App/tests/TestSpectrumGraphicSource.cpp
        src/App/tests/TestTimeGraphicSource.cpp
        src/App/tests/TestSpectrum2DPresentation.cpp
        src/App/tests/TestSpectrumPointerInteraction.cpp
        src/App/tests/TestAuthoringCoordinatePresentation.cpp
        src/App/tests/TestWaveformProcessedPresentation.cpp
        src/App/tests/TestWaveformWaterfallPresentation.cpp
        src/App/tests/TestSourceMeshChooserSession.cpp
        src/App/tests/TestSourceMeshCommands.cpp
        src/App/tests/TestGuideCurveFrontend.cpp
        src/App/tests/TestGuideLayerMembership.cpp
        src/App/tests/TestGuideMeshChooser.cpp
        src/UI/tests/TestVisualDspPreparation.cpp
        src/App/tests/TestSpectrogramPresentation.cpp
    )
    target_link_libraries(CycleSpectrogramGraphic_tests PRIVATE
        CycleEngineBootstrap CyclePresetPreparation CycleFrontendPresentation Catch2::Catch2WithMain
    )
    target_compile_definitions(CycleSpectrogramGraphic_tests PRIVATE CYCLE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    catch_discover_tests(CycleSpectrogramGraphic_tests TEST_PREFIX "Headless/")

    add_executable(CycleEnvelopeGraphic_tests
        src/App/tests/TestEnvelopeGraphicSource.cpp
        src/App/tests/TestEnvelopeCurvePresentation.cpp
    )
    target_link_libraries(CycleEnvelopeGraphic_tests PRIVATE
        CycleEngineBootstrap CycleFrontendPresentation Catch2::Catch2WithMain
    )
    target_compile_definitions(CycleEnvelopeGraphic_tests PRIVATE CYCLE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    catch_discover_tests(CycleEnvelopeGraphic_tests TEST_PREFIX "Headless/")

    add_executable(CycleColdBootstrap_tests
        src/App/tests/TestCycleEngineBootstrap.cpp
        src/App/tests/TestCycleLayoutDocument.cpp
        src/App/tests/TestGeneralControlsPresentation.cpp
        src/App/tests/TestPresetFileChooserPresentation.cpp
        src/App/tests/TestCyclePresetFileCommands.cpp
        src/App/tests/TestSourceLayerMembership.cpp
        src/App/tests/TestWaveformViewState.cpp
        src/App/tests/TestMeshPresetCatalog.cpp
    )
    target_link_libraries(CycleColdBootstrap_tests PRIVATE
        CycleEngineBootstrap CycleColdBootstrapProofSupport CycleFrontendPresentation Catch2::Catch2WithMain
    )
    target_compile_definitions(CycleColdBootstrap_tests PRIVATE
        CYCLE_COLD_HEADLESS=1 CYCLE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    )
    catch_discover_tests(CycleColdBootstrap_tests TEST_PREFIX "Headless/")
    add_test(NAME "CycleColdBootstrap_tests/NoLegacyPresentation"
        COMMAND "${CMAKE_COMMAND}"
            "-DNM:FILEPATH=${CMAKE_NM}"
            "-DBINARY:FILEPATH=$<TARGET_FILE:CycleColdBootstrap_tests>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/Support/AssertNativeRuntimeBoundary.cmake"
    )

    add_test(NAME OscillatorRuntimeBoundaryParser
        COMMAND "${CMAKE_COMMAND}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/Support/TestOscillatorRuntimeSymbols.cmake"
    )
    add_test(NAME NativeRuntimeBoundaryParser
        COMMAND "${CMAKE_COMMAND}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/Support/TestNativeRuntimeSymbols.cmake"
    )
    foreach(runtime_target IN ITEMS CycleSynthRuntime_tests CycleEffectsDocument_tests CycleOscillatorDocument_tests CycleMorphDocument_tests CycleEnvelopeGraphic_tests CycleSpectrogramGraphic_tests)
        add_test(NAME "${runtime_target}/NoLegacyPresentation"
            COMMAND "${CMAKE_COMMAND}"
                "-DNM:FILEPATH=${CMAKE_NM}"
                "-DBINARY:FILEPATH=$<TARGET_FILE:${runtime_target}>"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/src/App/tests/Support/AssertNativeRuntimeBoundary.cmake"
        )
    endforeach()
endif()

if(UNIX AND NOT APPLE)
    install(TARGETS ${PROJECT_NAME}
        RUNTIME DESTINATION bin
        LIBRARY DESTINATION lib
    )
elseif(APPLE)
    if(BUILD_TYPE STREQUAL "Standalone")
        install(TARGETS ${PROJECT_NAME}
            BUNDLE DESTINATION Applications
        )
    else()
        install(TARGETS ${PROJECT_NAME}
            BUNDLE DESTINATION "Library/Audio/Plug-Ins/VST3"
            LIBRARY DESTINATION "Library/Audio/Plug-Ins/VST3"
        )
        install(DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/Cycle.aaxplugin"
            DESTINATION "Library/Application Support/Avid/Audio/Plug-Ins"
        )
        install(DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/Cycle.component"
            DESTINATION "Library/Audio/Plug-Ins/Components"
        )
        install(DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/Cycle.lv2"
            DESTINATION "Library/Audio/Plug-Ins/LV2"
        )
    endif()
endif()

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_FOUND)
    add_custom_target(${PROJECT_NAME}_installer_zip
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_SOURCE_DIR}/build/packages"
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/scripts/package_installer_zip.py"
            "--manifest" "${CMAKE_CURRENT_SOURCE_DIR}/installer.json"
            "--artifact-root" "${CMAKE_SOURCE_DIR}/build/standalone-release/cycle"
            "--artifact-root" "${CMAKE_SOURCE_DIR}/build/plugin-release/cycle"
            "--artifact-root" "${CMAKE_CURRENT_SOURCE_DIR}"
            "--output" "${CMAKE_SOURCE_DIR}/build/packages/Cycle.zip"
        COMMENT "Packaging Cycle installer zip"
        VERBATIM
    )
endif()
