project(Inlay VERSION 1.0.0)

set(client "${CMAKE_SOURCE_DIR}/cycle/JuceLibraryCode/include_juce_audio_plugin_client_VST3")
if(APPLE)
    set(client "${client}.mm")
else()
    set(client "${client}.cpp")
endif()

add_library(InlayCore STATIC Instrument.cpp Playback.cpp Processor.cpp SampleEditor.cpp Editor.cpp EnvelopeEditor.cpp KeyMap.cpp Waveform.cpp)
set_target_properties(InlayCore PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(InlayCore PUBLIC AmaranthLib)
amaranth_version_code("${PROJECT_VERSION}" version_code)
target_compile_definitions(InlayCore PUBLIC
    AMARANTH_VERSION_CODE=${version_code}
    AMARANTH_VERSION_STRING="${PROJECT_VERSION}.${AMARANTH_BUILD_NUMBER}"
    JUCE_APP_CONFIG_HEADER="${CMAKE_CURRENT_SOURCE_DIR}/PluginDefines.h"
    JUCE_VST3_CAN_REPLACE_VST2=0)

add_library(Inlay MODULE ${client})
target_link_libraries(Inlay PRIVATE InlayCore)
set_target_properties(Inlay PROPERTIES PREFIX "" SUFFIX ".vst3")
if(APPLE)
    amaranth_vst3_metadata(Inlay "${PROJECT_VERSION}")
    set_target_properties(Inlay PROPERTIES BUNDLE TRUE BUNDLE_EXTENSION vst3
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/PluginInfo.plist")
endif()

add_executable(InlayTests EXCLUDE_FROM_ALL Tests.cpp
    ${VST3_DIR}/pluginterfaces/base/coreiids.cpp ${VST3_DIR}/pluginterfaces/base/funknown.cpp)
target_link_libraries(InlayTests PRIVATE InlayCore)
