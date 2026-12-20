# FreeStick C API. Added by build/CMake/CMakeLists.txt (FREESTICK_BUILD_C_API),
# after the FreeStick target exists.
#
#   FreeStick::C        static library (define FREESTICK_C_STATIC is set for users)
#   FreeStick::CShared  shared library freestick_c (.dll with an import .lib on Windows)
#   FreeStickCWeb       on Emscripten: freestick_c.js + freestick_c.wasm, a
#                       browser module exporting the C API
set(_c_dir "${CMAKE_CURRENT_LIST_DIR}")

add_library(FreeStickC STATIC "${_c_dir}/src/freestick_c.cpp")
add_library(FreeStick::C ALIAS FreeStickC)
target_include_directories(FreeStickC PUBLIC "${_c_dir}/include" PRIVATE "${_c_dir}/src")
target_compile_definitions(FreeStickC PUBLIC FREESTICK_C_STATIC)
target_link_libraries(FreeStickC PUBLIC FreeStick::FreeStick)
set_target_properties(FreeStickC PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON
                                            OUTPUT_NAME freestick_c_static)

if(NOT EMSCRIPTEN)
    add_library(FreeStickCShared SHARED "${_c_dir}/src/freestick_c.cpp")
    add_library(FreeStick::CShared ALIAS FreeStickCShared)
    target_include_directories(FreeStickCShared PUBLIC "${_c_dir}/include" PRIVATE "${_c_dir}/src")
    target_compile_definitions(FreeStickCShared PRIVATE FREESTICK_C_BUILDING)
    target_link_libraries(FreeStickCShared PRIVATE FreeStick::FreeStick)
    set_target_properties(FreeStickCShared PROPERTIES CXX_EXTENSIONS OFF OUTPUT_NAME freestick_c
                          CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES
                          VERSION ${FREESTICK_C_VERSION} SOVERSION ${FREESTICK_C_VERSION_MAJOR})
    # Export only the C API, not the FreeStick core linked into it.
    if(APPLE)
        target_link_options(FreeStickCShared PRIVATE "LINKER:-exported_symbol,_freestick_*")
    elseif(NOT WIN32)
        target_link_options(FreeStickCShared PRIVATE "LINKER:--version-script=${_c_dir}/src/freestick_c.map")
        set_property(TARGET FreeStickCShared APPEND PROPERTY LINK_DEPENDS "${_c_dir}/src/freestick_c.map")
    endif()
else()
    set(FREESTICK_C_WEB_ENVIRONMENT "web" CACHE STRING "Emscripten ENVIRONMENT for FreeStickCWeb (web,node for tests)")
    add_executable(FreeStickCWeb "${_c_dir}/src/freestick_c.cpp")
    target_include_directories(FreeStickCWeb PRIVATE "${_c_dir}/include" "${_c_dir}/src")
    target_compile_definitions(FreeStickCWeb PRIVATE FREESTICK_C_BUILDING)
    target_link_libraries(FreeStickCWeb PRIVATE FreeStick::FreeStick)
    set_target_properties(FreeStickCWeb PROPERTIES CXX_EXTENSIONS OFF OUTPUT_NAME freestick_c)
    target_link_options(FreeStickCWeb PRIVATE
        -sMODULARIZE=1
        -sEXPORT_NAME=createFreeStickModule
        -sENVIRONMENT=${FREESTICK_C_WEB_ENVIRONMENT}
        -sALLOW_MEMORY_GROWTH=1
        -sEXPORTED_FUNCTIONS=_malloc,_free
        -sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAP32,HEAPF32,UTF8ToString)
endif()

if(FREESTICK_BUILD_TESTS)
    add_executable(FreeStickCTests "${_c_dir}/tests/freestick_c_tests.cpp")
    target_include_directories(FreeStickCTests PRIVATE "${_c_dir}/src" "${FREESTICK_ROOT}/tests")
    target_link_libraries(FreeStickCTests PRIVATE FreeStickC)
    add_test(NAME FreeStick.c_api COMMAND FreeStickCTests)
    # The header must compile as C on its own, and link against the shared library.
    add_executable(FreeStickCHeaderTest "${_c_dir}/tests/freestick_c_header_test.c")
    target_link_libraries(FreeStickCHeaderTest PRIVATE FreeStickCShared)
    add_test(NAME FreeStick.c_header COMMAND FreeStickCHeaderTest)
    # For language binding tests: the C API with hooks that drive test
    # controllers (FREESTICK_C_LIBRARY=<this library>).
    if(NOT EMSCRIPTEN)
        add_library(FreeStickCTestHooks SHARED "${_c_dir}/src/freestick_c.cpp" "${_c_dir}/tests/freestick_c_test_hooks.cpp")
        target_include_directories(FreeStickCTestHooks PRIVATE "${_c_dir}/include" "${_c_dir}/src" "${FREESTICK_ROOT}/tests")
        target_compile_definitions(FreeStickCTestHooks PRIVATE FREESTICK_C_BUILDING)
        target_link_libraries(FreeStickCTestHooks PRIVATE FreeStick::FreeStick)
        set_target_properties(FreeStickCTestHooks PROPERTIES CXX_EXTENSIONS OFF OUTPUT_NAME freestick_c_test_hooks)
    endif()
endif()

if(FREESTICK_BUILD_EXAMPLES)
    add_executable(FreeStickCExample "${_c_dir}/examples/minimal.c")
    target_link_libraries(FreeStickCExample PRIVATE FreeStickCShared)
    if(APPLE)
        find_library(FREESTICK_C_CoreFoundation_LIBRARY NAMES CoreFoundation REQUIRED)
        target_link_libraries(FreeStickCExample PRIVATE "${FREESTICK_C_CoreFoundation_LIBRARY}")
    endif()
endif()
