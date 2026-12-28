find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 OpenGL)
set(CMAKE_AUTOMOC ON)

add_library(QtQuickSurface STATIC
    src/SurfaceViewport.h
    src/SurfaceViewport.cpp
    src/DemoSetup.h
    src/DemoSetup.cpp
)
set_target_properties(QtQuickSurface PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(QtQuickSurface PUBLIC src)
target_link_libraries(QtQuickSurface PUBLIC Qt6::Quick Qt6::QuickControls2 Qt6::OpenGL)
target_compile_features(QtQuickSurface PUBLIC cxx_std_17)

qt_add_executable(QtQuickWorkbench src/main.cpp)
target_link_libraries(QtQuickWorkbench PRIVATE QtQuickSurface)
qt_add_resources(QtQuickWorkbench workbench_qml
    PREFIX "/"
    FILES
        qml/Main.qml
        qml/Workbench.qml
        qml/DemoLabel.qml
        qml/SurfacePanel.qml
        qml/WorkbenchInspector.qml
)

if(BUILD_TESTING)
    find_package(Qt6 6.5 REQUIRED COMPONENTS QuickTest)
    qt_add_executable(QtQuickWorkbenchTests tests/main.cpp)
    target_link_libraries(QtQuickWorkbenchTests PRIVATE QtQuickSurface Qt6::QuickTest)
    target_compile_definitions(QtQuickWorkbenchTests PRIVATE
        QT_QMLTEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests"
    )
    add_test(NAME QtQuickWorkbenchInteractions COMMAND QtQuickWorkbenchTests)
    set_tests_properties(QtQuickWorkbenchInteractions PROPERTIES
        TIMEOUT 90
        RUN_SERIAL TRUE
        ENVIRONMENT "QSG_RHI_BACKEND=opengl"
    )
endif()
