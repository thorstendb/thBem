# All libraries are downloaded in a fixed version and checked against a fixed checksum.
include(FetchContent)

# Only headers are used, so the build files of these three are skipped.
function(thbem_header_library name url hash include_dir)
  FetchContent_Declare(${name} URL ${url} URL_HASH SHA256=${hash} SOURCE_SUBDIR do-not-build DOWNLOAD_EXTRACT_TIMESTAMP ON)
  FetchContent_MakeAvailable(${name})
  add_library(thbem_${name} INTERFACE)
  target_include_directories(thbem_${name} SYSTEM INTERFACE ${${name}_SOURCE_DIR}/${include_dir})
endfunction()

thbem_header_library(cxxopts
  https://github.com/jarro2783/cxxopts/archive/refs/tags/v3.3.1.tar.gz
  3bfc70542c521d4b55a46429d808178916a579b28d048bd8c727ee76c39e2072 include)
thbem_header_library(httplib
  https://github.com/yhirose/cpp-httplib/archive/refs/tags/v0.72.0.tar.gz
  9de44ef21c61ed0ab09d2f3d3ee31fb3d51b7c2926c6da4623f409df8ba2f510 .)
thbem_header_library(json
  https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
  42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa include)

# thbem_lapack provides dgesv.
add_library(thbem_lapack INTERFACE)
if(THBEM_USE_OPENBLAS)
  # Built on its own, because its build files only work as a separate project.
  include(ExternalProject)
  enable_language(C)
  set(openblas_dir ${PROJECT_BINARY_DIR}/openblas)
  set(openblas_library ${openblas_dir}/lib/${CMAKE_STATIC_LIBRARY_PREFIX}openblas${CMAKE_STATIC_LIBRARY_SUFFIX})
  # Without a fixed target the kernels for older processors get AVX-512 instructions, if the computer that builds has them.
  if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
    set(openblas_target -DTARGET=PRESCOTT)
  endif()
  ExternalProject_Add(openblas
    URL https://github.com/OpenMathLib/OpenBLAS/releases/download/v0.3.34/OpenBLAS-0.3.34.tar.gz
    URL_HASH SHA256=cd7e129868320cc2d033afa920e31202dfe0b8066a5b66661900ccc0f197dfed
    DOWNLOAD_EXTRACT_TIMESTAMP ON
    PATCH_COMMAND ${CMAKE_COMMAND} -P ${PROJECT_SOURCE_DIR}/cmake/patch_openblas.cmake
    CMAKE_ARGS
      -DCMAKE_BUILD_TYPE=Release
      -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}
      -DCMAKE_INSTALL_PREFIX=${openblas_dir}
      -DCMAKE_INSTALL_LIBDIR=lib
      -DCMAKE_OSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}
      -DCMAKE_POLICY_DEFAULT_CMP0091=NEW -DCMAKE_MSVC_RUNTIME_LIBRARY=${CMAKE_MSVC_RUNTIME_LIBRARY}
      -DNOFORTRAN=ON -DC_LAPACK=ON            # no Fortran compiler needed
      -DBUILD_WITHOUT_CBLAS=ON -DBUILD_WITHOUT_LAPACKE=ON
      -DBUILD_SINGLE=OFF -DBUILD_DOUBLE=ON -DBUILD_COMPLEX=OFF -DBUILD_COMPLEX16=OFF
      -DBUILD_STATIC_LIBS=ON -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF
      -DDYNAMIC_ARCH=ON                       # otherwise it only runs on processors like the one it was built on
      -DNUM_THREADS=64
      ${openblas_target}
    BUILD_BYPRODUCTS ${openblas_library}
    USES_TERMINAL_BUILD ON)
  add_dependencies(thbem_lapack openblas)
  target_link_libraries(thbem_lapack INTERFACE ${openblas_library} Threads::Threads)
  target_compile_definitions(thbem_lapack INTERFACE THBEM_USE_OPENBLAS)
else()
  target_link_libraries(thbem_lapack INTERFACE "-framework Accelerate")
  target_compile_definitions(thbem_lapack INTERFACE ACCELERATE_NEW_LAPACK)
endif()
