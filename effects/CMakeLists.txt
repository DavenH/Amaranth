if(NOT TARGET juce::juce_dsp)
    get_filename_component(JUCE_ROOT "${JUCE_MODULES_DIR}" DIRECTORY)
    add_subdirectory("${JUCE_ROOT}" juce EXCLUDE_FROM_ALL)
endif()

set(core "${CMAKE_CURRENT_SOURCE_DIR}/../lib/src")
add_custom_target(AmaranthEffects)
function(add_effect target code category)
    juce_add_plugin(${target}
        PRODUCT_NAME "Amaranth ${target}"
        COMPANY_NAME Amaranth
        BUNDLE_ID com.amaranth.${target}
        PLUGIN_MANUFACTURER_CODE Amth
        PLUGIN_CODE ${code}
        VST3_CATEGORIES Fx ${category}
        COPY_PLUGIN_AFTER_BUILD TRUE
        VST3_COPY_DIR "${CMAKE_CURRENT_BINARY_DIR}/VST3"
        FORMATS VST3)
    juce_generate_juce_header(${target})
    target_compile_definitions(${target} PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(${target} PRIVATE juce::juce_audio_processors juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)
    target_include_directories(${target} PRIVATE "${core}")
    target_sources(${target} PRIVATE Processor.cpp Editor.cpp ${target}.cpp
        ${core}/Binary/Gradients.cpp ${core}/Array/VecOps.cpp ${core}/Array/ScopedAlloc.cpp ${ARGN})
    if(APPLE AND CMAKE_SYSTEM_PROCESSOR STREQUAL "arm64")
        target_sources(${target} PRIVATE ${core}/Array/BufferMac.cpp)
        target_link_libraries(${target} PRIVATE ${ACCELERATE_FRAMEWORK})
    else()
        target_sources(${target} PRIVATE ${core}/Array/Buffer.cpp)
        target_link_libraries(${target} PRIVATE IPP::ipps IPP::ippvm IPP::ippcore)
    endif()
    add_dependencies(AmaranthEffects ${target}_VST3)
endfunction()

add_effect(Delay AmDl Delay ${core}/Audio/CycleDsp/CycleDelay.cpp)
add_effect(Reverb AmRv Reverb ${core}/Audio/CycleDsp/ReverbKernel.cpp ${core}/Algo/FFT.cpp)
add_effect(Maximizer AmMx Dynamics ${core}/Audio/CycleDsp/LinkedCompressor.cpp
    ${core}/UI/CompressorTransfer.cpp)
add_effect(Equalizer AmEq EQ ${core}/Audio/CycleDsp/EqualizerCore.cpp
    ${core}/Audio/Filters/Biquad.cpp ${core}/Audio/Filters/Butterworth.cpp
    ${core}/Audio/Filters/Cascade.cpp ${core}/Audio/Filters/PoleFilter.cpp)

add_executable(EffectEditorTest EXCLUDE_FROM_ALL tests/EditorTest.cpp)
target_link_libraries(EffectEditorTest PRIVATE Delay)
target_include_directories(EffectEditorTest PRIVATE $<TARGET_PROPERTY:Delay,INCLUDE_DIRECTORIES>)
target_compile_definitions(EffectEditorTest PRIVATE $<TARGET_PROPERTY:Delay,COMPILE_DEFINITIONS>)
