add_executable(AmaranthDaw_tests
    TestAudioClips.cpp
    TestHistory.cpp
    TestMidiTransfer.cpp
    TestConnections.cpp
    ../src/Project/Connection.cpp
    TestOutput.cpp
    TestPlayback.cpp
    TestRenderPool.cpp
    ../src/Playback/RenderPool.cpp
    ../src/Playback/DeviceRenderPool.cpp
    TestSpectrum.cpp
    ../src/UI/SpectrumLane.cpp
    TestAutomationFit.cpp
    TestAutomationPerformance.cpp
    TestPluginHost.cpp
    TestPluginHosting.cpp
    TestWorkspace.cpp
    ../src/Playback/SampleAudition.cpp
    ../src/Playback/AudioClips.cpp
    ../src/Playback/Engine.cpp
    ../src/Playback/InstrumentGraph.cpp
    ../src/Playback/ChannelLink.cpp
    ../src/Playback/Routing.cpp
    ../src/Playback/OutputClock.cpp
    ../src/Playback/Nodes.cpp
    ../src/Playback/StudioKit.cpp
    ../src/Hosting/Catalog.cpp
    ../src/Hosting/BridgeTransport.cpp
    ../src/Hosting/PluginHosting.cpp
    ../src/Hosting/PluginLoader.cpp
    ../src/Hosting/EditorWindow.cpp
    ../src/UI/ParameterEditor.cpp
    ../src/UI/ParameterControl.cpp
    ../src/Project/AutomationTake.cpp
    ../src/Project/AutomationFit.cpp
    ../src/Project/AutomationLane.cpp
    ../src/Project/ClipPlacement.cpp
    ../src/Project/AudioAsset.cpp
    ../src/Project/Project.cpp
    ../src/Project/Archive.cpp
    ../src/Project/RevisionStore.cpp
    ../src/Project/History.cpp
    ../src/Project/HistoryExport.cpp
    ../src/Project/HistoryFile.cpp
    ../src/Project/JournalFile.cpp
    ../src/Project/EditJournal.cpp
    ../src/Project/NoteComparison.cpp
    ../src/Project/MidiMerge.cpp
    ../src/Project/MidiLineage.cpp
    ../src/Commands/Versions.cpp
    ../src/Commands/HistoryAudition.cpp
    ../src/Commands/MidiTransfer.cpp
    ../src/Commands/Recovery.cpp
    ../src/Playback/Render.cpp
    ../src/Commands/Session.cpp
    ../src/Commands/Edits.cpp
    ../src/Commands/Inspection.cpp
    ../src/UI/SampleLibrary.cpp
    ../src/UI/SampleBrowser.cpp
    ../src/UI/SampleBrowserView.cpp
    ../src/UI/AudioPreview.cpp
    ../src/UI/AudioEditing.cpp
    ../src/UI/ClipEditor.cpp
    ../src/UI/ClipEditorView.cpp
    ../src/UI/ClipSelection.cpp
    ../src/UI/Automation.cpp
    ../src/UI/AudioSettings.cpp
    ../src/UI/Simplify.cpp
    ../src/UI/AutomationRecorder.cpp
    ../src/UI/XYRecorder.cpp
    ../src/UI/XYView.cpp
    ../src/UI/StepEditor.cpp
    ../src/UI/StepView.cpp
    ../src/UI/Workspace.cpp
    ../src/UI/Versions.cpp
    ../src/UI/NoteReview.cpp
    ../src/UI/MidiTransferView.cpp
    ../src/UI/EditHistory.cpp
    ../src/UI/HistoryTree.cpp
    ../src/UI/HistoryTimeline.cpp
    ../src/UI/HistoryChange.cpp
    ../src/UI/Surface.cpp
    ../src/UI/Trackpad.cpp
    ../src/UI/Actions.cpp
    ../src/UI/PluginMenu.cpp
    ../src/UI/Icons.cpp
    ../src/UI/Shortcuts.cpp
    ../src/UI/TrackHeader.cpp
    ../src/UI/Arrangement.cpp
    ../src/UI/Ruler.cpp
    ../src/UI/ConnectionMenu.cpp
    ../src/UI/ConnectionPanel.cpp
    ../src/UI/Mixer.cpp)
target_include_directories(AmaranthDaw_tests PRIVATE ../src)
target_link_libraries(AmaranthDaw_tests PRIVATE AmaranthLib Catch2::Catch2WithMain)
add_test(NAME AmaranthDaw_playback COMMAND AmaranthDaw_tests)

# Use the same VST3 host runtime as Strata. AmaranthLib only builds the plug-in client.
if(BUILD_DAW)
    add_executable(CycleAutomation_tests TestCycleAutomation.cpp)
    target_link_libraries(CycleAutomation_tests PRIVATE juce::juce_audio_processors Catch2::Catch2WithMain)
    target_compile_definitions(CycleAutomation_tests PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_VST3_HOST_CROSS_PLATFORM_UID=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    if(APPLE)
        target_link_options(CycleAutomation_tests PRIVATE "-Wl,-no_exported_symbols")
    endif()
endif()
