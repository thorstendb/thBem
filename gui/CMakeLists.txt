# Translates the TypeScript with Node.js and turns the finished page into a C++ file.
# The library thbem_page contains it.
find_program(NPM NAMES npm.cmd npm REQUIRED)
find_program(NODE NAMES node REQUIRED)

file(GLOB_RECURSE sources CONFIGURE_DEPENDS src/*)
set(installed ${CMAKE_CURRENT_SOURCE_DIR}/node_modules/.package-lock.json)
set(html ${CMAKE_CURRENT_BINARY_DIR}/index.html)
set(page ${CMAKE_CURRENT_BINARY_DIR}/page.cpp)

add_custom_command(OUTPUT ${installed}
  COMMAND ${NPM} ci --no-audit --no-fund
  DEPENDS package.json package-lock.json
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
  COMMENT "Installing the tools for TypeScript")
add_custom_command(OUTPUT ${html}
  COMMAND ${NODE} build.mjs ${html}
  DEPENDS ${installed} build.mjs tsconfig.json ${sources}
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
  COMMENT "Translating the GUI")
add_custom_command(OUTPUT ${page}
  COMMAND ${CMAKE_COMMAND} -D INPUT=${html} -D OUTPUT=${page} -P ${PROJECT_SOURCE_DIR}/cmake/embed.cmake
  DEPENDS ${html} ${PROJECT_SOURCE_DIR}/cmake/embed.cmake
  COMMENT "Embedding the GUI")
add_library(thbem_page STATIC ${page})
target_include_directories(thbem_page PRIVATE ${PROJECT_SOURCE_DIR})
