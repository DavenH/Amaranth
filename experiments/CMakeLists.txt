cmake_minimum_required(VERSION 3.29)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(AmaranthExperiments VERSION 0.1.0 LANGUAGES C CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    include(CTest)
endif()

option(EXPERIMENT_QT_QUICK "Build the Qt Quick GPU workbench experiment" ON)
if(EXPERIMENT_QT_QUICK)
    add_subdirectory(qt-quick)
endif()

option(EXPERIMENT_QT_HOSTING "Build the opt-in Linux JUCE/Qt Quick VST3 hosting experiment" OFF)
if(EXPERIMENT_QT_HOSTING)
    add_subdirectory(qt-hosting)
endif()
