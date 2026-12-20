cmake_minimum_required(VERSION 3.20)
project(openui_unreal VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(OPENUI_BUILD_TESTS "Build the core conformance tests" ON)
option(OPENUI_BUILD_EXAMPLES "Build the terminal example" ON)

if(OPENUI_BUILD_TESTS)
  enable_testing()
endif()

# Engine-free C++20 OpenUI Lang core. No Unreal dependency.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/core/CMakeLists.txt")
  add_subdirectory(core)
endif()

# Example 1: cross-platform terminal renderer.
if(OPENUI_BUILD_EXAMPLES AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/examples/terminal/CMakeLists.txt")
  add_subdirectory(examples/terminal)
endif()
