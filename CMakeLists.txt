cmake_minimum_required(VERSION 3.24)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

project(thbem LANGUAGES CXX)

# Everything that is not a release is 0.0.0-dev. For a release the CI passes the name of the Git tag, for
# example -D THBEM_VERSION=0.5.0. Numbers follow https://semver.org.
set(THBEM_VERSION "0.0.0-dev" CACHE STRING "Version of the program")

option(THBEM_USE_OPENBLAS "Solve with OpenBLAS instead of Apple's Accelerate" OFF)
if(NOT APPLE)
  set(THBEM_USE_OPENBLAS ON)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
  set(CMAKE_CXX_FLAGS_RELEASE "/O2 /DNDEBUG")
  set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)  # part of the program, nothing has to be installed
else()
  set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")
endif()
find_package(Threads REQUIRED)

include(cmake/dependencies.cmake)

# Options for our own code only. -ffast-math stays off: the formulas rely on the sign of zero and on nan.
add_library(thbem_options INTERFACE)
if(MSVC)  # clang-cl, where -Wall means every warning there is
  target_compile_options(thbem_options INTERFACE /W4 -Wshadow /clang:-fcx-limited-range)
else()
  target_compile_options(thbem_options INTERFACE -Wall -Wextra -Wpedantic -Wshadow -fcx-limited-range)
endif()

add_subdirectory(core)
add_subdirectory(bem)
add_subdirectory(gui)
add_subdirectory(app)
add_subdirectory(package)

enable_testing()
add_subdirectory(tests)
