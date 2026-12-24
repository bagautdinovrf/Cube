cmake_minimum_required(VERSION 3.25)
project(Cube VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    add_compile_options(/utf-8 /permissive- /Zc:__cplusplus)
    set(CMAKE_CXX23_STANDARD_COMPILE_OPTION "/std:c++latest")
endif()

find_package(Qt6 6.11 REQUIRED COMPONENTS Core Widgets OpenGLWidgets)
qt_standard_project_setup()

add_library(model STATIC src/geometry.cpp src/modelio.cpp)
target_include_directories(model PUBLIC src)
target_link_libraries(model PUBLIC Qt6::Core)

add_library(editor STATIC
    src/colorbar.cpp
    src/icons.cpp
    src/viewport.cpp
    src/mainwindow.cpp
)
target_link_libraries(editor PUBLIC model Qt6::Widgets Qt6::OpenGLWidgets)
qt_add_executable(Cube WIN32 src/main.cpp)
target_link_libraries(Cube PRIVATE editor)
if(WIN32)
    configure_file(src/version.rc.in version.rc @ONLY)
    target_sources(Cube PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/version.rc")
endif()

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.11 REQUIRED COMPONENTS Test)
    foreach(test IN ITEMS geometry modelio editor)
        qt_add_executable(${test}_test tests/${test}_test.cpp)
        target_link_libraries(${test}_test PRIVATE Qt6::Test)
        if(test STREQUAL "editor")
            target_link_libraries(${test}_test PRIVATE editor)
        else()
            target_link_libraries(${test}_test PRIVATE model)
        endif()
        add_test(NAME ${test} COMMAND ${test}_test -o ${test}.txt,txt -o -,txt)
    endforeach()
endif()
