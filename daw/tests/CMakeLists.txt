add_executable(AmaranthDaw_tests
    TestPlayback.cpp
    TestSpectrum.cpp
    ../src/UI/SpectrumLane.cpp
    TestAutomationFit.cpp
    TestAutomationPerformance.cpp
    TestPluginHost.cpp
    TestWorkspace.cpp
    ../src/Playback/Engine.cpp
    ../src/Playback/Nodes.cpp
    ../src/Hosting/Catalog.cpp
    ../src/Project/AutomationTake.cpp
    ../src/Project/AutomationFit.cpp
    ../src/Project/AutomationLane.cpp
    ../src/Project/ClipPlacement.cpp
    ../src/Project/Project.cpp
    ../src/Project/Archive.cpp
    ../src/Playback/Render.cpp
    ../src/Commands/Session.cpp
    ../src/Commands/Edits.cpp
    ../src/Commands/Inspection.cpp
    ../src/UI/ClipSelection.cpp
    ../src/UI/Automation.cpp
    ../src/UI/Simplify.cpp
    ../src/UI/AutomationRecorder.cpp
    ../src/UI/XYRecorder.cpp
    ../src/UI/XYView.cpp
    ../src/UI/Workspace.cpp
    ../src/UI/Surface.cpp
    ../src/UI/Trackpad.cpp
    ../src/UI/Actions.cpp
    ../src/UI/Icons.cpp
    ../src/UI/Shortcuts.cpp
    ../src/UI/Arrangement.cpp
    ../src/UI/Mixer.cpp)
target_include_directories(AmaranthDaw_tests PRIVATE ../src)
target_link_libraries(AmaranthDaw_tests PRIVATE AmaranthLib Catch2::Catch2WithMain)
add_test(NAME AmaranthDaw_playback COMMAND AmaranthDaw_tests)
