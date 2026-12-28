if(NOT NM OR NOT EXISTS "${BINARY}")
    message(FATAL_ERROR "Pass nm and the existing envelope construction executable")
endif()

execute_process(
    COMMAND "${NM}" -C "${BINARY}"
    RESULT_VARIABLE status
    OUTPUT_VARIABLE symbols
    ERROR_VARIABLE diagnostic
    TIMEOUT 30
)
if(NOT status STREQUAL "0")
    message(FATAL_ERROR "Cannot inspect envelope construction symbols: ${diagnostic}")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/ValidateEnvelopeConstructionSymbols.cmake")
validate_envelope_construction_symbols("${symbols}" diagnostic)
if(diagnostic)
    message(FATAL_ERROR "${BINARY}: ${diagnostic}")
endif()
message(STATUS "Real shared envelope construction/rendering linked without legacy presentation implementations")
