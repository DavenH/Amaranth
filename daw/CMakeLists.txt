get_filename_component(DAW_JUCE_ROOT "${JUCE_MODULES_DIR}" DIRECTORY)
add_subdirectory("${DAW_JUCE_ROOT}" juce EXCLUDE_FROM_ALL)

juce_add_gui_app(AmaranthDaw
    PRODUCT_NAME "Strata"
    COMPANY_NAME Amaranth
    BUNDLE_ID com.amaranth.daw
    PLUGINHOST_AU ${APPLE})
juce_generate_juce_header(AmaranthDaw)
if(TARGET Inlay)
    add_dependencies(AmaranthDaw Inlay)
endif()
target_compile_definitions(AmaranthDaw PRIVATE
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_AU=$<BOOL:${APPLE}>
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_HOST_CROSS_PLATFORM_UID=1)
target_link_libraries(AmaranthDaw PRIVATE juce::juce_audio_utils juce::juce_cryptography juce::juce_recommended_config_flags)
target_include_directories(AmaranthDaw PRIVATE src ../lib/src)

# The standalone presets select Cycle's plugin-client main. The host owns its own main.
set_source_files_properties(src/Main.cpp PROPERTIES COMPILE_OPTIONS "-UJucePlugin_Build_Standalone")
if(APPLE)
    target_sources(AmaranthDaw PRIVATE src/UI/Trackpad_mac.mm)
    # Keep the executable's JUCE globals private when loading another JUCE binary.
    target_link_options(AmaranthDaw PRIVATE "-Wl,-no_exported_symbols")
endif()

# Use the shared vector kernels without linking a second JUCE runtime.
if(APPLE AND CMAKE_SYSTEM_PROCESSOR STREQUAL "arm64")
    target_sources(AmaranthDaw PRIVATE ../lib/src/Array/BufferMac.cpp)
    target_link_libraries(AmaranthDaw PRIVATE ${ACCELERATE_FRAMEWORK})
else()
    target_sources(AmaranthDaw PRIVATE ../lib/src/Array/Buffer.cpp)
    target_link_libraries(AmaranthDaw PRIVATE IPP::ipps IPP::ippvm IPP::ippcore)
endif()

target_sources(AmaranthDaw PRIVATE
    ../lib/src/Algo/FFT.cpp
    ../lib/src/Algo/Resampling.cpp
    ../lib/src/Algo/WaveformDensity.cpp
    ../lib/src/Algo/StreamingStft.cpp
    ../lib/src/Binary/Gradients.cpp
    ../lib/src/UI/SpectrumHistory.cpp
    ../lib/src/Array/ScopedAlloc.cpp
    ../lib/src/Array/VecOps.cpp
    ../lib/src/UI/DialogLookAndFeel.cpp
    ../lib/src/UI/InstrumentTheme.cpp
    ../lib/src/UI/ToolbarIcons.cpp
    ../lib/src/UI/GrainWash.cpp
    ../lib/src/Midi/VectorKey.cpp
    ../lib/src/Midi/ExpressionLane.cpp
    ../lib/src/Midi/ExpressionLaneView.cpp
    ../lib/src/Midi/ExpressionLaneEdit.cpp
    ../lib/src/Midi/ExpressionClipboard.cpp
    ../lib/src/Midi/NoteTools.cpp
    ../lib/src/Midi/NoteToolsView.cpp
    ../lib/src/Midi/NoteToolsPitch.cpp
    ../lib/src/Midi/PresetMidiEditor.cpp
    ../lib/src/Midi/PresetMidiEditorSelection.cpp
    ../lib/src/Midi/PresetMidiEditorAutomation.cpp
    ../lib/src/Midi/PresetMidiEditorView.cpp
    ../lib/src/Midi/PatternPlaybackSchedule.cpp
    ../lib/src/Automation/ControlBend.cpp
    ../lib/src/Midi/PatternControlScheduler.cpp
    ../lib/src/Midi/MidiPatternMiniMap.cpp
    ../lib/src/Midi/MidiEditHistory.cpp
    ../lib/src/Automation/SessionTransport.cpp)

file(GLOB_RECURSE DAW_SOURCES CONFIGURE_DEPENDS src/*.cpp)
target_sources(AmaranthDaw PRIVATE ${DAW_SOURCES})
