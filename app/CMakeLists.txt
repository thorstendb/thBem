# Everything except main(), so that the tests can use it.
add_library(thbem_app STATIC json_format.cpp magnet_json.cpp files.cpp server.cpp)
target_link_libraries(thbem_app PUBLIC thbem_bem PRIVATE thbem_options thbem_page thbem_json thbem_httplib Threads::Threads)
if(WIN32)
  target_link_libraries(thbem_app PRIVATE ws2_32)
  target_compile_definitions(thbem_app PRIVATE _CRT_SECURE_NO_WARNINGS _WIN32_WINNT=0x0A00)
endif()

add_executable(thbem main.cpp)
target_link_libraries(thbem PRIVATE thbem_app thbem_options thbem_cxxopts)
target_compile_definitions(thbem PRIVATE THBEM_VERSION="${THBEM_VERSION}")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_link_options(thbem PRIVATE -static-libstdc++ -static-libgcc)  # nothing has to be installed
endif()
