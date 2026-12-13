# Inject the same driver into revisions that predate the benchmark.
function(cycle_benchmark_target)
    set(driver "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    add_library(CycleBenchRuntime STATIC EXCLUDE_FROM_ALL
        ${GRAPH_SOURCES} ${RUNTIME_SOURCES} ${NODE_SOURCES})
    target_compile_definitions(CycleBenchRuntime PUBLIC
        ${BASE_DEFINITIONS}
        CYCLE_V2_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
        JUCE_APP_CONFIG_HEADER="${CMAKE_CURRENT_SOURCE_DIR}/src/incl/JucePluginDefines.h")
    target_include_directories(CycleBenchRuntime PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src ${SVG_DATA_DIR} ${JUCE_MODULES_DIR} ${IPP_DIR}/include/ipp)
    target_link_libraries(CycleBenchRuntime PUBLIC AmaranthLib)
    add_executable(CycleBench EXCLUDE_FROM_ALL
        "${driver}/GraphRun.cpp" "${driver}/Main.cpp" "${driver}/RealtimeDiagnostics.cpp")
    target_link_libraries(CycleBench PRIVATE CycleBenchRuntime)
    if(APPLE)
        add_library(CycleBenchLocks SHARED EXCLUDE_FROM_ALL "${driver}/MacLockDiagnostics.cpp")
        target_link_libraries(CycleBench PRIVATE CycleBenchLocks)
    endif()
endfunction()
cmake_language(DEFER CALL cycle_benchmark_target)
