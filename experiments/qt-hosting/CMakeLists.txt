if(NOT UNIX OR APPLE)
    message(FATAL_ERROR "The Qt hosting experiment is a Linux-only native embedding prototype.")
endif()

set(AMARANTH_JUCE_SOURCE_DIR "" CACHE PATH "JUCE SDK source root containing CMakeLists.txt and modules")
if(NOT AMARANTH_JUCE_SOURCE_DIR
    OR NOT EXISTS "${AMARANTH_JUCE_SOURCE_DIR}/CMakeLists.txt"
    OR NOT IS_DIRECTORY "${AMARANTH_JUCE_SOURCE_DIR}/modules"
    OR NOT EXISTS "${AMARANTH_JUCE_SOURCE_DIR}/extras/AudioPluginHost/CMakeLists.txt")
    message(FATAL_ERROR
        "Set AMARANTH_JUCE_SOURCE_DIR to a complete JUCE SDK source root containing "
        "CMakeLists.txt, modules, and extras/AudioPluginHost/CMakeLists.txt.")
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 OpenGL)
set(CMAKE_AUTOMOC ON)

if(NOT TARGET QtQuickSurface)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../qt-quick" "${CMAKE_CURRENT_BINARY_DIR}/qt-quick")
endif()

add_subdirectory("${AMARANTH_JUCE_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/juce" EXCLUDE_FROM_ALL)
add_subdirectory("${AMARANTH_JUCE_SOURCE_DIR}/extras/AudioPluginHost"
    "${CMAKE_CURRENT_BINARY_DIR}/AudioPluginHost" EXCLUDE_FROM_ALL)

juce_add_plugin(QtQuickHostingPlugin
    VERSION 0.1.0
    COMPANY_NAME "Amaranth Experiments"
    BUNDLE_ID com.amaranthaudio.experiments.qt-hosting
    PLUGIN_MANUFACTURER_CODE Amrn
    PLUGIN_CODE Qth1
    FORMATS VST3
    PRODUCT_NAME "Amaranth Qt Hosting Lab"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx
)
target_sources(QtQuickHostingPlugin PRIVATE
    src/HostingDiagnostics.h
    src/HostingDiagnostics.cpp
    src/HostingProcessor.h
    src/HostingProcessor.cpp
    src/HostingEditor.h
    src/HostingEditor.cpp
    src/QtRuntime.h
    src/QtRuntime.cpp
    src/QtNativeView.h
    src/QtNativeView.cpp
)
target_include_directories(QtQuickHostingPlugin PRIVATE src)
target_link_libraries(QtQuickHostingPlugin PRIVATE QtQuickSurface juce::juce_audio_utils)
target_compile_definitions(QtQuickHostingPlugin PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    QT_NO_KEYWORDS=1
)

qt_add_resources(QtQuickHostingPlugin hosting_workbench_qml
    PREFIX "/amaranth/qt-quick"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/../qt-quick"
    FILES
        ../qt-quick/qml/Workbench.qml
        ../qt-quick/qml/DemoLabel.qml
        ../qt-quick/qml/SurfacePanel.qml
        ../qt-quick/qml/WorkbenchInspector.qml
)

option(EXPERIMENT_QT_HOSTING_LIFECYCLE "Build the Qt hosting lifecycle automation app" OFF)
if(EXPERIMENT_QT_HOSTING_LIFECYCLE)
    juce_add_gui_app(QtHostingLifecycle
        VERSION 0.1.0
        COMPANY_NAME "Amaranth Experiments"
        BUNDLE_ID com.amaranthaudio.experiments.qt-hosting-lifecycle
        PRODUCT_NAME "QtHostingLifecycle"
    )
    target_sources(QtHostingLifecycle PRIVATE tests/LifecycleHost.cpp)
    target_link_libraries(QtHostingLifecycle PRIVATE juce::juce_audio_utils Qt6::Quick)
    target_compile_definitions(QtHostingLifecycle PRIVATE
        JUCE_PLUGINHOST_VST3=1
        JUCE_PLUGINHOST_VST=0
        JUCE_PLUGINHOST_LV2=0
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        QT_NO_KEYWORDS=1
    )
    add_dependencies(QtHostingLifecycle QtQuickHostingPlugin_VST3)
    if(BUILD_TESTING)
        find_package(Python3 REQUIRED COMPONENTS Interpreter)
        get_target_property(hosting_bundle QtQuickHostingPlugin_VST3 JUCE_PLUGIN_ARTEFACT_FILE)
        add_test(NAME QtHostingVST3Lifecycle
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_lifecycle.py"
                --host "$<TARGET_FILE:QtHostingLifecycle>"
                --plugin "${hosting_bundle}"
                --output "${CMAKE_CURRENT_BINARY_DIR}/lifecycle-test"
                --repeat 3
        )
        set_tests_properties(QtHostingVST3Lifecycle PROPERTIES TIMEOUT 130 RUN_SERIAL TRUE)
    endif()
endif()
