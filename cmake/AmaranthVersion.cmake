# Shared local revision, preserving Cycle's historical numbering. Only the
# publisher supplies a reserved number in its own build directory.
if(DEFINED AMARANTH_BUILD_NUMBER)
    if(NOT AMARANTH_BUILD_NUMBER MATCHES "^[1-9][0-9]*$")
        message(FATAL_ERROR "Expected a positive AMARANTH_BUILD_NUMBER")
    endif()
else()
    execute_process(COMMAND git rev-list --count HEAD WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        OUTPUT_VARIABLE commits OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(NOT commits MATCHES "^[0-9]+$")
        set(commits 503)
    endif()
    math(EXPR AMARANTH_BUILD_NUMBER "2603 + ${commits}")
endif()

function(amaranth_version_code version output)
    string(REPLACE "." ";" parts "${version}")
    list(GET parts 0 major)
    list(GET parts 1 minor)
    list(GET parts 2 patch)
    math(EXPR code "(${major} << 16) + (${minor} << 8) + ${patch}" OUTPUT_FORMAT HEXADECIMAL)
    set(${output} "${code}" PARENT_SCOPE)
endfunction()

function(amaranth_vst3_metadata target release)
    if(APPLE)
        find_package(Python3 REQUIRED COMPONENTS Interpreter)
        set(writer "${CMAKE_SOURCE_DIR}/scripts/plugin_build.py")
        set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${writer}")
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND "${Python3_EXECUTABLE}" "${writer}" "$<TARGET_FILE:${target}>"
                "${release}" "${AMARANTH_BUILD_NUMBER}" "$<CONFIG>"
            VERBATIM)
    endif()
endfunction()
