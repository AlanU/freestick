# FreeStick for Godot: a GDExtension on FreeStick's C API.
#
#   cmake -S bindings/godot -B build/CMake/out/godot -DCMAKE_BUILD_TYPE=Release
#   cmake --build build/CMake/out/godot --config Release
#
# writes the library into project/addons/freestick/bin, where the demo project
# and tool/package.py find it. Configuring downloads godot-cpp, Godot's C++
# binding, unless FREESTICK_GODOT_CPP_DIR names a copy; FreeStick itself does
# not use it.
cmake_minimum_required(VERSION 3.21)

# One set of libraries for Apple silicon and Intel; must be set before project().
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "")
endif()
# godot-cpp links the C++ runtime into Windows libraries; FreeStick must match.
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
project(FreeStickGodot LANGUAGES C CXX)

option(FREESTICK_GODOT_TESTS "Build the library of the test project (tests/), with test controllers" OFF)
set(FREESTICK_GODOT_CPP_DIR "" CACHE PATH "A copy of godot-cpp, instead of downloading it")

find_package(Python3 3.4 REQUIRED) # for godot-cpp's code generators
set(GODOTCPP_TARGET "template_release" CACHE STRING "template_debug or template_release")
set(GODOTCPP_API_VERSION "4.3" CACHE STRING "The oldest Godot the extension works with")
set(GODOTCPP_BUILD_PROFILE "${CMAKE_CURRENT_LIST_DIR}/build_profile.json" CACHE PATH "")
if(FREESTICK_GODOT_CPP_DIR)
    add_subdirectory("${FREESTICK_GODOT_CPP_DIR}" godot-cpp EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(godot-cpp
        GIT_REPOSITORY https://github.com/godotengine/godot-cpp.git
        GIT_TAG 7d69bf214ce5f4bd2a75ce9047f606bdd536e679) # 10.0.1-stable
    FetchContent_MakeAvailable(godot-cpp)
endif()

set(_freestick "${CMAKE_CURRENT_LIST_DIR}/../..")
set(FREESTICK_BUILD_HARNESS OFF CACHE BOOL "" FORCE)
set(FREESTICK_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(FREESTICK_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory("${_freestick}/build/CMake" freestick EXCLUDE_FROM_ALL)

if(APPLE)
    set(_platform macos)
    set(_architecture universal)
elseif(WIN32)
    set(_platform windows)
    if(CMAKE_GENERATOR_PLATFORM STREQUAL "ARM64" OR CMAKE_SYSTEM_PROCESSOR MATCHES "^(ARM64|arm64)$")
        set(_architecture arm64)
    else()
        set(_architecture x86_64)
    endif()
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(_platform linux)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
        set(_architecture arm64)
    else()
        set(_architecture x86_64)
    endif()
else()
    message(FATAL_ERROR "FreeStick for Godot builds for macOS, Windows and Linux")
endif()

add_library(FreeStickGodot SHARED src/freestick_node.cpp src/register_types.cpp)
target_link_libraries(FreeStickGodot PRIVATE godot-cpp FreeStick::C)
target_compile_features(FreeStickGodot PRIVATE cxx_std_17) # for godot-cpp
if(GODOTCPP_TARGET STREQUAL "template_debug")
    # The class reference, for the editor's help.
    target_doc_sources(FreeStickGodot "${CMAKE_CURRENT_LIST_DIR}/doc_classes/FreeStick.xml")
endif()
set(_folder "${CMAKE_CURRENT_LIST_DIR}/project/addons/freestick/bin")
set(_name "libfreestick.${_platform}.${GODOTCPP_TARGET}.${_architecture}")
if(FREESTICK_GODOT_TESTS)
    # Kept apart from the addon, in the test project.
    set(_folder "${CMAKE_CURRENT_LIST_DIR}/tests/bin")
    set(_name "libfreestick_tests.${_platform}.${_architecture}")
    target_sources(FreeStickGodot PRIVATE src/test_controllers.cpp
        "${_freestick}/bindings/c/tests/freestick_c_test_hooks.cpp")
    target_include_directories(FreeStickGodot PRIVATE "${_freestick}/bindings/c/src" "${_freestick}/tests")
    target_compile_definitions(FreeStickGodot PRIVATE FREESTICK_GODOT_TESTS)
endif()
set_target_properties(FreeStickGodot PROPERTIES
    PREFIX "" OUTPUT_NAME "${_name}"
    CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES
    # $<1:...>: no folder per configuration.
    LIBRARY_OUTPUT_DIRECTORY "$<1:${_folder}>" RUNTIME_OUTPUT_DIRECTORY "$<1:${_folder}>")
# The notices the addon needs: godot-cpp is compiled into the library.
if(NOT FREESTICK_GODOT_TESTS)
    configure_file("${_freestick}/LICENSE" "${_folder}/../LICENSE" COPYONLY)
    configure_file("${godot-cpp_SOURCE_DIR}/LICENSE.md" "${_folder}/../LICENSE.godot-cpp.md" COPYONLY)
endif()
# Export only the entry point, not the FreeStick core linked into it.
if(APPLE)
    target_link_options(FreeStickGodot PRIVATE "LINKER:-exported_symbol,_freestick_godot_init")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_options(FreeStickGodot PRIVATE "LINKER:--version-script=${CMAKE_CURRENT_LIST_DIR}/src/freestick_godot.map"
        -static-libgcc -static-libstdc++)
endif()
