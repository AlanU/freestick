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
if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "14.0" CACHE STRING "")
elseif(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin" AND NOT CMAKE_SYSTEM_NAME)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "")
endif()
# godot-cpp links the C++ runtime into Windows libraries; FreeStick must match.
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
project(FreeStickGodot LANGUAGES C CXX)

if(EMSCRIPTEN)
    # A web extension is an Emscripten side module, which Emscripten's CMake
    # toolchain has no shared library for.
    set_property(GLOBAL PROPERTY TARGET_SUPPORTS_SHARED_LIBS TRUE)
    set(CMAKE_SHARED_LIBRARY_CREATE_CXX_FLAGS "-sSIDE_MODULE=2") # export only what is asked for
    set(CMAKE_SHARED_LIBRARY_SUFFIX ".wasm")
    # Must match the export's "Thread Support".
    set(GODOTCPP_THREADS OFF CACHE BOOL "Build for web exports with thread support")
    if(GODOTCPP_THREADS)
        add_compile_options(-pthread) # FreeStick too: threads share the memory.
    endif()
    set(FREESTICK_WEB_SIDE_MODULE ON CACHE BOOL "" FORCE)
endif()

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
set(FREESTICK_ANDROID_SHARED OFF CACHE BOOL "" FORCE) # one library for the addon
set(FREESTICK_BUILD_HARNESS OFF CACHE BOOL "" FORCE)
set(FREESTICK_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(FREESTICK_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory("${_freestick}/build/CMake" freestick EXCLUDE_FROM_ALL)

if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    set(_platform ios)
elseif(APPLE)
    set(_platform macos)
    set(_architecture universal)
elseif(WIN32)
    set(_platform windows)
    if(CMAKE_GENERATOR_PLATFORM STREQUAL "ARM64" OR CMAKE_SYSTEM_PROCESSOR MATCHES "^(ARM64|arm64)$")
        set(_architecture arm64)
    else()
        set(_architecture x86_64)
    endif()
elseif(ANDROID)
    set(_platform android)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(_platform linux)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
        set(_architecture arm64)
    else()
        set(_architecture x86_64)
    endif()
elseif(EMSCRIPTEN)
    set(_platform web)
    set(_architecture wasm32)
    if(NOT GODOTCPP_THREADS)
        set(_architecture wasm32.nothreads)
    endif()
else()
    message(FATAL_ERROR "FreeStick for Godot builds for macOS, iOS, Windows, Linux, Android and the web")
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
if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    # A framework for the device or the simulator; tool/package.py joins them
    # in the XCFramework the addon has. Godot finds it by this name.
    set(_name "libfreestick.ios.${GODOTCPP_TARGET}")
    set_target_properties(FreeStickGodot PROPERTIES
        FRAMEWORK TRUE OUTPUT_NAME "${_name}"
        LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}/framework>"
        MACOSX_FRAMEWORK_IDENTIFIER "org.freestick.godot"
        MACOSX_FRAMEWORK_INFO_PLIST "${CMAKE_CURRENT_LIST_DIR}/src/ios-Info.plist.in"
        MACOSX_FRAMEWORK_BUNDLE_VERSION "1" MACOSX_FRAMEWORK_SHORT_VERSION_STRING "0.1.0"
        INSTALL_NAME_DIR "@rpath" BUILD_WITH_INSTALL_NAME_DIR YES)
endif()
if(ANDROID)
    target_include_directories(FreeStickGodot PRIVATE "${_freestick}/bindings/c/src")
    # The same file name for every architecture and target: the Android plugin
    # (android/) loads the library by it.
    string(REPLACE "template_" "" _android_target "${GODOTCPP_TARGET}")
    set(_name "libfreestick.android")
    set_target_properties(FreeStickGodot PROPERTIES OUTPUT_NAME "${_name}"
        LIBRARY_OUTPUT_DIRECTORY "$<1:${_folder}/android/${_android_target}/${ANDROID_ABI}>")
endif()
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
elseif(ANDROID)
    # Also FreestickDeviceManager's native methods, and 16 KB pages (Android 15).
    target_link_options(FreeStickGodot PRIVATE "LINKER:--version-script=${CMAKE_CURRENT_LIST_DIR}/src/freestick_godot_android.map"
        "LINKER:-z,max-page-size=16384")
elseif(EMSCRIPTEN)
    # The C++ library too: Godot's own is as old as the Emscripten that built
    # the export template, and lacks functions newer compilers call.
    target_link_libraries(FreeStickGodot PRIVATE c++ c++abi)
    target_link_options(FreeStickGodot PRIVATE -sEXPORTED_FUNCTIONS=_freestick_godot_init "LINKER:-Bsymbolic")
endif()
