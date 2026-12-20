# FreeStick for Flutter: native build for Android and Windows. Builds the C
# API shared library (freestick_c) from the bundled FreeStick sources in
# ../native (assembled by tool/prepare_package.py).
cmake_minimum_required(VERSION 3.21)
project(freestick_flutter_native LANGUAGES C CXX)

set(_native "${CMAKE_CURRENT_LIST_DIR}/../native")
if(NOT EXISTS "${_native}/build/CMake/CMakeLists.txt")
    message(FATAL_ERROR "The FreeStick sources are missing from ${_native}. "
                        "In the FreeStick repository, run: python3 bindings/flutter/tool/prepare_package.py")
endif()

set(FREESTICK_BUILD_HARNESS OFF CACHE BOOL "" FORCE)
set(FREESTICK_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(FREESTICK_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(FREESTICK_BUILD_C_API ON CACHE BOOL "" FORCE)
add_subdirectory("${_native}/build/CMake" freestick)

if(ANDROID)
    # 16 KB page sizes (Android 15 and later).
    target_link_options(FreeStick PRIVATE "-Wl,-z,max-page-size=16384")
    target_link_options(FreeStickCShared PRIVATE "-Wl,-z,max-page-size=16384")
endif()
