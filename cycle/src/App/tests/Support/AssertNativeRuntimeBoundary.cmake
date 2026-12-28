if(NOT NM OR NOT EXISTS "${BINARY}")
    message(FATAL_ERROR "Pass an nm executable and an existing native-runtime binary")
endif()

execute_process(
    COMMAND "${NM}" -C "${BINARY}"
    RESULT_VARIABLE status
    OUTPUT_VARIABLE symbols
    ERROR_VARIABLE diagnostic
    TIMEOUT 30
)
if(NOT status STREQUAL "0")
    message(FATAL_ERROR "Cannot inspect native-runtime symbols: ${status}: ${diagnostic}")
endif()

if(BINARY MATCHES "CycleMorphDocument_tests")
    if(NOT symbols MATCHES "CycleMorphDocument::getYellow\\("
            OR NOT symbols MATCHES "CycleEngineBootstrap::initialiseCold\\(int\\)")
        message(FATAL_ERROR "Missing real owned morph/cold-bootstrap implementation witnesses")
    endif()
endif()

include("${CMAKE_CURRENT_LIST_DIR}/ValidateNativeRuntimeSymbols.cmake")
validate_native_runtime_symbols("${symbols}" diagnostic)
if(diagnostic)
    message(FATAL_ERROR "${BINARY}: ${diagnostic}")
endif()
message(STATUS "Native runtime contains no legacy panel, interaction-host, parameter-widget or bootstrap implementations")
