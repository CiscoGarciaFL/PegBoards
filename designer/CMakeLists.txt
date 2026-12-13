cmake_minimum_required(VERSION 3.24)

project(PegBoardsDesigner
    VERSION 0.1.0
    DESCRIPTION "Cross-platform board design tools for Peg Boards"
    LANGUAGES C CXX
)

set(CMAKE_C_STANDARD 90)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Concurrent Core Gui Qml Quick QuickControls2 Test)
qt_standard_project_setup(REQUIRES 6.8)

include(CTest)

add_subdirectory(
    ${CMAKE_CURRENT_SOURCE_DIR}/../shared/runtime
    ${CMAKE_BINARY_DIR}/shared/runtime
)

add_subdirectory(app)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
