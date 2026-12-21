# Builds the FreeStick C API library for the Python package (through
# scikit-build-core; see pyproject.toml).
cmake_minimum_required(VERSION 3.21)
# Python ships without the C++ runtime DLL: link it into the library.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
project(FreeStickPython LANGUAGES C CXX)

# In the FreeStick repository, its own sources; in a source distribution, the
# copy that tool/prepare_package.py put in native/.
set(_freestick "${CMAKE_CURRENT_LIST_DIR}/../..")
if(NOT EXISTS "${_freestick}/bindings/python/CMakeLists.txt" OR NOT EXISTS "${_freestick}/build/CMake/CMakeLists.txt")
    set(_freestick "${CMAKE_CURRENT_LIST_DIR}/native")
endif()
if(NOT EXISTS "${_freestick}/build/CMake/CMakeLists.txt")
    message(FATAL_ERROR "The FreeStick sources are missing: run tool/prepare_package.py before making a source distribution")
endif()
set(FREESTICK_BUILD_HARNESS OFF CACHE BOOL "" FORCE)
set(FREESTICK_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(FREESTICK_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory("${_freestick}/build/CMake" freestick EXCLUDE_FROM_ALL)
# What the wheel needs of it. Through a target of this folder: Visual Studio's
# solution has no excluded targets that nothing depends on.
add_custom_target(FreeStickPythonLibrary ALL)
add_dependencies(FreeStickPythonLibrary FreeStickCShared)

# One plain file name: the package loads its own copy by path.
install(PROGRAMS "$<TARGET_FILE:FreeStickCShared>" DESTINATION .
        RENAME "$<IF:$<PLATFORM_ID:Windows>,,lib>freestick_c${CMAKE_SHARED_LIBRARY_SUFFIX}")
