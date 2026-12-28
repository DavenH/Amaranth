if(NOT NM OR NOT EXISTS "${BINARY}")
    message(FATAL_ERROR "Pass nm and an existing preparation test binary")
endif()
execute_process(
    COMMAND "${NM}" -C "${BINARY}"
    RESULT_VARIABLE status
    OUTPUT_VARIABLE symbols
    ERROR_VARIABLE diagnostic
    TIMEOUT 30
)
if(NOT status STREQUAL "0")
    message(FATAL_ERROR "Cannot inspect preparation binary: ${status}: ${diagnostic}")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/ValidateNativeRuntimeSymbols.cmake")
validate_native_runtime_symbols("${symbols}" diagnostic)
if(diagnostic)
    message(FATAL_ERROR "${diagnostic}")
endif()
foreach(witness IN ITEMS "CyclePresetPreparation::prepareVoices\\(" "CyclePresetPreparation::prepareSamplePitchPeriods\\(" "CycleEngineBootstrap::initialiseCold\\(")
    if(NOT symbols MATCHES "${witness}")
        message(FATAL_ERROR "Missing actual production implementation witness: ${witness}")
    endif()
endforeach()
if(symbols MATCHES "(^|[^A-Za-z0-9_:])(FileManager|MeshDefaults|MorphPanel|SampleUtils|MainAppWindow|CycleAutomation)(::|-in-|$)")
    message(FATAL_ERROR "Preparation binary includes a legacy command, presentation or morph-codec implementation")
endif()
message(STATUS "Actual preparation/cold/runtime implementations present without legacy presentation, command host or morph codec")
