if(NOT TARGET juce::juce_dsp)
    get_filename_component(JUCE_ROOT "${JUCE_MODULES_DIR}" DIRECTORY)
    add_subdirectory("${JUCE_ROOT}" juce EXCLUDE_FROM_ALL)
endif()

set(core "${CMAKE_CURRENT_SOURCE_DIR}/../lib/src")
add_custom_target(AmaranthEffects)
function(add_effect target code category)
    set(${target}_VERSION "1.0.0" CACHE STRING "Release version for ${target}")
    set(release "${${target}_VERSION}")
    cmake_parse_arguments(EFFECT "" "DISPLAY_NAME" "" ${ARGN})
    if(NOT EFFECT_DISPLAY_NAME)
        set(EFFECT_DISPLAY_NAME "${target}")
    endif()
    juce_add_plugin(${target}
        VERSION "${release}.${AMARANTH_BUILD_NUMBER}"
        BUILD_VERSION "${AMARANTH_BUILD_NUMBER}"
        PLIST_TO_MERGE "<plist><dict><key>CFBundleShortVersionString</key><string>${release}</string></dict></plist>"
        PRODUCT_NAME "Amaranth ${EFFECT_DISPLAY_NAME}"
        PLUGIN_NAME "${EFFECT_DISPLAY_NAME}"
        COMPANY_NAME Amaranth
        BUNDLE_ID com.amaranth.${target}
        PLUGIN_MANUFACTURER_CODE Amth
        PLUGIN_CODE ${code}
        VST3_CATEGORIES Fx ${category}
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_COPY_DIR "${CMAKE_CURRENT_BINARY_DIR}/VST3"
        FORMATS VST3)
    amaranth_vst3_metadata(${target}_VST3 "${release}")
    juce_enable_copy_plugin_step(${target})
    juce_generate_juce_header(${target})
    # Preserve the XML root used by existing sessions and .amfx presets.
    target_compile_definitions(${target} PRIVATE AMARANTH_EFFECT_STATE_TYPE="Amaranth${target}")
    target_compile_definitions(${target} PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(${target} PRIVATE juce::juce_audio_processors juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)
    target_include_directories(${target} PRIVATE "${core}")
    target_sources(${target} PRIVATE Processor.cpp Editor.cpp ${target}.cpp
        ${core}/UI/Properties/PropertyControls.cpp ${core}/UI/Properties/PropertyControlLookAndFeel.cpp
        ${core}/UI/Properties/PropertySegmentedSelector.cpp
        ${core}/UI/GrainWash.cpp ${core}/Binary/Gradients.cpp ${core}/Array/VecOps.cpp ${core}/Array/ScopedAlloc.cpp ${EFFECT_UNPARSED_ARGUMENTS})
    if(APPLE AND CMAKE_SYSTEM_PROCESSOR STREQUAL "arm64")
        target_sources(${target} PRIVATE ${core}/Array/BufferMac.cpp)
        target_link_libraries(${target} PRIVATE ${ACCELERATE_FRAMEWORK})
    else()
        target_sources(${target} PRIVATE ${core}/Array/Buffer.cpp)
        target_link_libraries(${target} PRIVATE IPP::ipps IPP::ippvm IPP::ippcore)
    endif()
    add_dependencies(AmaranthEffects ${target}_VST3)
    if(APPLE)
        install(DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/VST3/Amaranth ${EFFECT_DISPLAY_NAME}.vst3"
            DESTINATION Library/Audio/Plug-Ins/VST3/Amaranth
            USE_SOURCE_PERMISSIONS CONFIGURATIONS Release COMPONENT AmaranthEffects EXCLUDE_FROM_ALL)
    endif()
endfunction()

juce_add_binary_data(DriveIcons NAMESPACE DriveIcons HEADER_NAME DriveIcons.h SOURCES
    ../cycle-v2/resources/node-icons/waveshaper.svg ../cycle-v2/resources/node-icons/impulseResponse.svg
    icons/gainEnvelope.svg icons/autoGain.svg icons/route.svg icons/loadIR.svg icons/resetIR.svg icons/fitIR.svg)
add_effect(Balance AmBa Tools)
add_effect(RingModulator AmRm Modulation MixedInsert.cpp DISPLAY_NAME "Ring Modulator")
add_effect(Bitcrusher AmBc Distortion MixedInsert.cpp)
add_effect(Chorus AmCh Modulation)
add_effect(Delay AmDl Delay ${core}/Audio/CycleDsp/CycleDelay.cpp)
set(view_icons "${CMAKE_CURRENT_SOURCE_DIR}/../cycle-v2/resources/ui-icons")
juce_add_binary_data(ReverbAssets NAMESPACE ReverbAssets HEADER_NAME ReverbAssets.h SOURCES Ping.wav icons/ping.svg
    ${view_icons}/referenceCyclogram.svg ${view_icons}/referenceSpectrogram.svg)
set(curve_sources
    ${core}/Inter/CurveReshapeStrategy.cpp
    ${core}/Curve/Curve.cpp ${core}/Curve/HarmonicCurveTable.cpp
    ${core}/Curve/Mesh/Mesh.cpp ${core}/Curve/Mesh/VertCube.cpp
    ${core}/Curve/Mesh/Vertex.cpp ${core}/Curve/Mesh/MorphDimensions.cpp
    ${core}/Curve/Mesh/EnvelopeMesh.cpp ${core}/Audio/SmoothedParameter.cpp
    ${core}/Curve/Rasterization/PreparedMeshSlice.cpp ${core}/Curve/Rasterization/Sampling/WaveformSampler.cpp)
add_effect(Distortion AmDs Distortion DistortionModel.cpp DistortionEditor.cpp TailEnvelope.cpp ${core}/Midi/ControlBend.cpp
    ${curve_sources} ${core}/Audio/WaveshaperTransfer.cpp ${core}/Audio/CycleDsp/IrModel.cpp
    ${core}/Algo/AutoModeller.cpp ${core}/Algo/FirDecimator.cpp ${core}/Algo/Oversampler.cpp ${core}/Algo/FFT.cpp ${core}/Algo/Resampling.cpp)
target_link_libraries(Distortion PRIVATE DriveIcons)
add_effect(Reverb AmRv Reverb TailState.cpp TailEditor.cpp TailEnvelope.cpp TailMesh.cpp TailMeshEditor.cpp
    ${curve_sources}
    ${core}/UI/SignalPreview.cpp
    ${core}/Audio/CycleDsp/ReverbKernel.cpp ${core}/Algo/FFT.cpp ${core}/Algo/ConvReverb.cpp
    ${core}/Midi/ControlBend.cpp ${core}/Algo/StreamingStft.cpp ${core}/Algo/WaveformDensity.cpp ${core}/Algo/Resampling.cpp
    ${core}/UI/SpectrumHistory.cpp)
target_link_libraries(Reverb PRIVATE ReverbAssets)
add_effect(Maximizer AmMx Dynamics MaximizerEditor.cpp ${core}/Audio/CycleDsp/LinkedCompressor.cpp
    ${core}/Audio/CycleDsp/CompressorCurve.cpp ${core}/Midi/ControlBend.cpp
    ${core}/UI/CompressorTransfer.cpp)
add_effect(Equalizer AmEq EQ ${core}/Audio/CycleDsp/EqualizerCore.cpp
    ${core}/Audio/Filters/Biquad.cpp ${core}/Audio/Filters/Butterworth.cpp
    ${core}/Audio/Filters/Cascade.cpp ${core}/Audio/Filters/PoleFilter.cpp)

function(add_editor_test name source effect)
    add_executable(${name} EXCLUDE_FROM_ALL tests/${source}.cpp)
    target_link_libraries(${name} PRIVATE ${effect})
    target_include_directories(${name} PRIVATE $<TARGET_PROPERTY:${effect},INCLUDE_DIRECTORIES>)
    target_compile_definitions(${name} PRIVATE $<TARGET_PROPERTY:${effect},COMPILE_DEFINITIONS>)
endfunction()

foreach(effect IN ITEMS Balance Bitcrusher RingModulator)
    add_editor_test(${effect}EditorTest CompactInsertTest ${effect})
endforeach()
add_editor_test(ChorusEditorTest ChorusTest Chorus)
add_editor_test(EffectEditorTest EditorTest Delay)
add_editor_test(ReverbEditorTest TailTest Reverb)
add_editor_test(MaximizerEditorTest MaximizerTest Maximizer)
add_editor_test(EqualizerEditorTest EqualizerTest Equalizer)
add_editor_test(DistortionEditorTest DistortionTest Distortion)

add_custom_target(EffectBenchmarks)
foreach(effect IN ITEMS Balance Bitcrusher RingModulator Chorus Distortion Delay Equalizer Maximizer Reverb)
    add_editor_test(${effect}Benchmark EffectBenchmark ${effect})
    add_dependencies(EffectBenchmarks ${effect}Benchmark)
endforeach()
