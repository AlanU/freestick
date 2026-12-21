cmake_minimum_required(VERSION 3.21)
project(FreeStick VERSION 1.1.0 LANGUAGES C CXX)

get_filename_component(FREESTICK_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR "Use a separate build directory: cmake -S . -B out/debug")
endif()

set(FREESTICK_APPLE_MOBILE OFF)
if(CMAKE_SYSTEM_NAME STREQUAL "iOS" OR CMAKE_SYSTEM_NAME STREQUAL "tvOS")
    set(FREESTICK_APPLE_MOBILE ON)
endif()

set(_harness_default OFF)
if(PROJECT_IS_TOP_LEVEL AND NOT ANDROID AND NOT EMSCRIPTEN AND NOT FREESTICK_APPLE_MOBILE)
    set(_harness_default ON)
endif()
option(FREESTICK_BUILD_HARNESS "Build the desktop command-line harness" ${_harness_default})
option(FREESTICK_BUILD_TESTS "Build the controller-free tests (run with ctest)" ${_harness_default})
option(FREESTICK_BUILD_EXAMPLES "Build the desktop examples" ${_harness_default})
option(FREESTICK_COMMUNITY_MAPPINGS "Bundle the community list of controller mappings (SDL_GameControllerDB)" ON)
option(FREESTICK_BUILD_TOOLS "Build the maintainer tools (tools/)" OFF)
option(FREESTICK_BUILD_C_API "Build the C API (bindings/c): FreeStick::C and FreeStick::CShared" ON)
# The C API's own version (bindings/c/include/freestick_c.h), independent of FreeStick's.
set(FREESTICK_C_VERSION_MAJOR 1)
set(FREESTICK_C_VERSION 1.0.0)
if(FREESTICK_BUILD_TESTS)
    enable_testing()
endif()

# Preserve qmake's shared Android library and static desktop/iOS/tvOS libraries.
option(FREESTICK_ANDROID_SHARED "Build FreeStick as a shared library on Android; OFF to link it into one of your own" ON)
if(ANDROID AND FREESTICK_ANDROID_SHARED)
    add_library(FreeStick SHARED)
else()
    add_library(FreeStick STATIC)
endif()
add_library(FreeStick::FreeStick ALIAS FreeStick)
target_compile_features(FreeStick PUBLIC cxx_std_11)
set_target_properties(FreeStick PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_include_directories(FreeStick PUBLIC "${FREESTICK_ROOT}/inc")
target_sources(FreeStick PRIVATE
    "${FREESTICK_ROOT}/src/FSDeviceInputEvent.cpp"
    "${FREESTICK_ROOT}/src/baseClasses/FSBaseDevice.cpp"
    "${FREESTICK_ROOT}/src/baseClasses/FSBaseEvent.cpp"
    "${FREESTICK_ROOT}/src/baseClasses/FSBaseJoystickInfo.cpp"
    "${FREESTICK_ROOT}/src/baseClasses/FSBaseManager.cpp"
    "${FREESTICK_ROOT}/src/USB/common/FSAutomaticMapping.cpp"
    "${FREESTICK_ROOT}/src/USB/common/FSCommunityMappingData.cpp"
    "${FREESTICK_ROOT}/src/USB/common/FSCommunityMappings.cpp"
    "${FREESTICK_ROOT}/src/USB/common/FSElementLabel.cpp"
    "${FREESTICK_ROOT}/src/USB/common/FSExtensionRegistry.cpp"
    "${FREESTICK_ROOT}/src/USB/common/FSHIDDescriptorParser.cpp"
    "${FREESTICK_ROOT}/src/USB/common/FSHIDReportDecoder.cpp"
    "${FREESTICK_ROOT}/src/USB/common/FSMultJoystickDeviceManger.cpp"
    "${FREESTICK_ROOT}/src/USB/common/FSSpinlock.cpp"
    "${FREESTICK_ROOT}/src/USB/common/FSUSBDevice.cpp"
    "${FREESTICK_ROOT}/src/USB/common/FSUSBDeviceManager.cpp"
    "${FREESTICK_ROOT}/src/USB/common/FSUSBJoyStickInputElement.cpp"
    "${FREESTICK_ROOT}/src/USB/common/FSUSBJoystick.cpp"
    "${FREESTICK_ROOT}/src/USB/common/FSUSBJoystickButton.cpp"
    "${FREESTICK_ROOT}/src/USB/common/FSUSBJoystickDeviceManager.cpp"
    "${FREESTICK_ROOT}/src/USB/common/FSUpdatableJoystickDeviceManager.cpp"
    "${FREESTICK_ROOT}/src/USB/platform/NULL/FSUSBNullDevice.cpp"
    "${FREESTICK_ROOT}/src/USB/platform/NULL/FSUSBNullJoystickDeviceManager.cpp"
    "${FREESTICK_ROOT}/src/3rdParty/EELog/src/EELog.cpp"
    "${FREESTICK_ROOT}/src/3rdParty/EELog/src/EENullStream.cpp"
    "${FREESTICK_ROOT}/src/3rdParty/EELog/src/EEStream.cpp"
)

if(NOT FREESTICK_COMMUNITY_MAPPINGS)
    target_compile_definitions(FreeStick PRIVATE FREESTICK_NO_COMMUNITY_MAPPINGS)
endif()

if(APPLE)
    enable_language(OBJCXX)
    set_target_properties(FreeStick PROPERTIES OBJCXX_STANDARD 11 OBJCXX_STANDARD_REQUIRED YES
        XCODE_ATTRIBUTE_CLANG_ENABLE_OBJC_ARC YES)
    target_compile_options(FreeStick PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
    target_sources(FreeStick PRIVATE
        "${FREESTICK_ROOT}/src/USB/platform/iOS/FSMFIJoystick.mm"
        "${FREESTICK_ROOT}/src/USB/platform/iOS/FSMFIJoystickManager.mm"
    )
    set(_frameworks Foundation GameController CoreHaptics)
    if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
        target_sources(FreeStick PRIVATE
            "${FREESTICK_ROOT}/src/3rdParty/Mac/IOHID/IOHIDDevice_.c"
            "${FREESTICK_ROOT}/src/3rdParty/Mac/IOHID/IOHIDElement_.c"
            "${FREESTICK_ROOT}/src/3rdParty/Mac/IOHID/ImmrHIDUtilAddOn.c"
            "${FREESTICK_ROOT}/src/USB/platform/MacOSX/FSMacOSXJoystickDeviceManager.mm"
            "${FREESTICK_ROOT}/src/USB/platform/MacOSX/FSUSBMacOSXJoystick.cpp"
            "${FREESTICK_ROOT}/src/USB/platform/MacOSX/FSMacUtil.mm"
            "${FREESTICK_ROOT}/src/USB/platform/MacOSX/FSUSBMacOSXJoystickDeviceManager.mm"
        )
        list(APPEND _frameworks IOKit ForceFeedback CoreFoundation)
    elseif(NOT FREESTICK_APPLE_MOBILE)
        message(FATAL_ERROR "Unsupported Apple platform: ${CMAKE_SYSTEM_NAME}")
    endif()
    foreach(_framework IN LISTS _frameworks)
        find_library(FREESTICK_${_framework}_LIBRARY NAMES ${_framework} REQUIRED)
        target_link_libraries(FreeStick PUBLIC "${FREESTICK_${_framework}_LIBRARY}")
    endforeach()
elseif(WIN32)
    target_sources(FreeStick PRIVATE
        "${FREESTICK_ROOT}/src/USB/platform/Windows/FSDirectInputJoystick.cpp"
        "${FREESTICK_ROOT}/src/USB/platform/Windows/FSDirectInputJoystickManager.cpp"
        "${FREESTICK_ROOT}/src/USB/platform/Windows/FSWindowsJoystickDeviceManager.cpp"
        "${FREESTICK_ROOT}/src/USB/platform/Windows/FSXInputJoystick.cpp"
        "${FREESTICK_ROOT}/src/USB/platform/Windows/FSXInputJoystickDeviceManager.cpp"
    )
    target_link_libraries(FreeStick PUBLIC xinput dinput8 dxguid user32 ole32 oleaut32 comctl32)
elseif(ANDROID)
    target_sources(FreeStick PRIVATE
        "${FREESTICK_ROOT}/src/USB/platform/Android/jni/src/FSAndroidJoystick.cpp"
        "${FREESTICK_ROOT}/src/USB/platform/Android/jni/src/FSHIDAndroidJoysickDeviceManager.cpp"
        "${FREESTICK_ROOT}/src/USB/platform/Android/jni/src/FSJNI_Wrapper.cpp"
    )
    target_link_libraries(FreeStick PRIVATE android log)
elseif(EMSCRIPTEN)
    # Browser backend: WebHID (Chrome and Edge) and the Gamepad
    # API. The browser glue is added to whatever module links FreeStick; that
    # module must use FreeStick on the browser's main thread and keep the
    # backend's EMSCRIPTEN_KEEPALIVE entry points.
    option(FREESTICK_WEB_SIDE_MODULE "Build for an Emscripten side module (-sSIDE_MODULE), such as a game engine extension" OFF)
    set(_webhid_glue "${FREESTICK_ROOT}/src/USB/platform/Web/freestick_webhid.js")
    set(_gamepad_glue "${FREESTICK_ROOT}/src/USB/platform/Web/freestick_gamepad.js")
    target_sources(FreeStick PRIVATE
        "${FREESTICK_ROOT}/src/USB/platform/Web/FSWebHIDJoystick.cpp"
        "${FREESTICK_ROOT}/src/USB/platform/Web/FSWebHIDJoystickDeviceManager.cpp"
        "${FREESTICK_ROOT}/src/USB/platform/Web/FSWebGamepadJoystick.cpp"
        "${FREESTICK_ROOT}/src/USB/platform/Web/FSWebGamepadJoystickDeviceManager.cpp"
        "${FREESTICK_ROOT}/src/USB/platform/Web/FSWebJoystickDeviceManager.cpp"
    )
    if(FREESTICK_WEB_SIDE_MODULE)
        # A side module cannot carry --post-js: the glue is compiled in, and
        # runs when the first device manager is made.
        target_sources(FreeStick PRIVATE "${FREESTICK_ROOT}/src/USB/platform/Web/FSWebSideModule.cpp")
        target_compile_definitions(FreeStick PRIVATE FREESTICK_WEB_SIDE_MODULE)
        file(READ "${_webhid_glue}" FREESTICK_WEBHID_GLUE)
        file(READ "${_gamepad_glue}" FREESTICK_GAMEPAD_GLUE)
        configure_file("${FREESTICK_ROOT}/src/USB/platform/Web/FSWebGlue.h.in"
            "${CMAKE_CURRENT_BINARY_DIR}/web-glue/FSWebGlue.h" @ONLY)
        target_include_directories(FreeStick PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/web-glue")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_webhid_glue}" "${_gamepad_glue}")
    else()
        target_link_options(FreeStick INTERFACE "SHELL:--post-js \"${_webhid_glue}\""
                                                "SHELL:--post-js \"${_gamepad_glue}\"")
        set_property(TARGET FreeStick APPEND PROPERTY INTERFACE_LINK_DEPENDS "${_webhid_glue}" "${_gamepad_glue}")
    endif()
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # HID game controllers through hidraw, other joysticks through evdev.
    target_sources(FreeStick PRIVATE
        "${FREESTICK_ROOT}/src/USB/platform/Linux/FSLinuxHIDJoystick.cpp"
        "${FREESTICK_ROOT}/src/USB/platform/Linux/FSLinuxHIDJoystickDeviceManager.cpp"
        "${FREESTICK_ROOT}/src/USB/platform/Linux/FSLinuxEvdevJoystick.cpp"
        "${FREESTICK_ROOT}/src/USB/platform/Linux/FSLinuxEvdevJoystickDeviceManager.cpp"
        "${FREESTICK_ROOT}/src/USB/platform/Linux/FSLinuxJoystickDeviceManager.cpp"
        "${FREESTICK_ROOT}/src/USB/platform/Linux/FSLinuxRumble.cpp"
    )
else()
    message(FATAL_ERROR "Unsupported platform: ${CMAKE_SYSTEM_NAME}")
endif()

if(FREESTICK_BUILD_HARNESS)
    if(ANDROID OR EMSCRIPTEN OR FREESTICK_APPLE_MOBILE)
        message(FATAL_ERROR "CommandLineHarness is a desktop executable; use FREESTICK_BUILD_HARNESS=OFF for mobile and web")
    endif()
    set(_harness_dir "${FREESTICK_ROOT}/build/QT/CommandLineHarness")
    add_executable(CommandLineHarness "${_harness_dir}/main.cpp")
    target_include_directories(CommandLineHarness PRIVATE "${FREESTICK_ROOT}/src")
    find_package(Threads REQUIRED)
    target_link_libraries(CommandLineHarness PRIVATE FreeStick::FreeStick Threads::Threads)
    if(APPLE)
        target_sources(CommandLineHarness PRIVATE "${_harness_dir}/MacOSHUD.mm")
        find_library(FREESTICK_AppKit_LIBRARY NAMES AppKit REQUIRED)
        target_link_libraries(CommandLineHarness PRIVATE "${FREESTICK_AppKit_LIBRARY}")
    endif()
endif()

if(FREESTICK_BUILD_C_API)
    add_subdirectory("${FREESTICK_ROOT}/bindings/c" bindings-c)
endif()

if(FREESTICK_BUILD_TOOLS)
    add_executable(GenerateCommunityMappings "${FREESTICK_ROOT}/tools/community-mappings/generate.cpp")
    target_link_libraries(GenerateCommunityMappings PRIVATE FreeStick::FreeStick)
endif()

if(FREESTICK_BUILD_EXAMPLES OR FREESTICK_BUILD_TESTS)
    add_library(FreeStickExampleExtension STATIC "${FREESTICK_ROOT}/examples/extension/FSInputSummaryExtension.cpp")
    target_include_directories(FreeStickExampleExtension PUBLIC "${FREESTICK_ROOT}/examples/extension")
    target_link_libraries(FreeStickExampleExtension PUBLIC FreeStick::FreeStick)
endif()

if(FREESTICK_BUILD_EXAMPLES)
    if(ANDROID OR EMSCRIPTEN OR FREESTICK_APPLE_MOBILE)
        message(FATAL_ERROR "The examples are desktop executables; use FREESTICK_BUILD_EXAMPLES=OFF for mobile and web")
    endif()
    add_executable(ExtensionExample "${FREESTICK_ROOT}/examples/extension/main.cpp")
    target_link_libraries(ExtensionExample PRIVATE FreeStickExampleExtension)
endif()

if(FREESTICK_BUILD_TESTS)
    if(ANDROID OR EMSCRIPTEN OR FREESTICK_APPLE_MOBILE)
        message(FATAL_ERROR "The tests run on the build machine; use FREESTICK_BUILD_TESTS=OFF for mobile and web")
    endif()
    set(_tests_dir "${FREESTICK_ROOT}/tests")
    add_executable(FreeStickTests
        "${_tests_dir}/FSTestMain.cpp"
        "${_tests_dir}/FSCapabilityTests.cpp"
        "${_tests_dir}/FSExampleExtensionTests.cpp"
        "${_tests_dir}/FSExtensionTests.cpp"
        "${_tests_dir}/FSFallbackMappingTests.cpp"
        "${_tests_dir}/FSListenerTests.cpp"
        "${_tests_dir}/FSMappingProviderTests.cpp"
        "${_tests_dir}/FSMappingTests.cpp"
        "${_tests_dir}/FSNormalizationTests.cpp"
        "${_tests_dir}/FSRawInputTests.cpp"
    )
    target_link_libraries(FreeStickTests PRIVATE FreeStickExampleExtension)
    # One CTest test per group of tests (the test name prefix).
    foreach(_group capabilities example extension fallback listener mapping normalized provider raw)
        add_test(NAME FreeStick.${_group} COMMAND FreeStickTests ${_group}_)
    endforeach()
endif()
