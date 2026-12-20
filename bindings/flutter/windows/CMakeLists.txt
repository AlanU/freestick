# FreeStick for Flutter: Windows. freestick_c.dll is bundled with the app.
cmake_minimum_required(VERSION 3.21)
set(PROJECT_NAME "freestick")
project(${PROJECT_NAME} LANGUAGES C CXX)

add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../src" "${CMAKE_CURRENT_BINARY_DIR}/shared")

set(freestick_bundled_libraries
  $<TARGET_FILE:FreeStickCShared>
  PARENT_SCOPE
)
