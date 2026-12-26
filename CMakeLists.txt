cmake_minimum_required(VERSION 3.24)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# The only place where the version number is written.
project(thbem VERSION 0.1.0 LANGUAGES CXX)

option(THBEM_USE_OPENBLAS "Solve with OpenBLAS instead of Apple's Accelerate" OFF)
if(NOT APPLE)
  set(THBEM_USE_OPENBLAS ON)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")
find_package(Threads REQUIRED)

include(cmake/dependencies.cmake)

# Options for our own code only. -ffast-math stays off: the formulas rely on the sign of zero and on nan.
add_library(thbem_options INTERFACE)
target_compile_options(thbem_options INTERFACE -Wall -Wextra -Wpedantic -Wshadow -fcx-limited-range)

add_subdirectory(core)
add_subdirectory(bem)
add_subdirectory(gui)
add_subdirectory(app)

enable_testing()
add_subdirectory(tests)
