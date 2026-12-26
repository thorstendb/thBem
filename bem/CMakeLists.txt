add_library(thbem_bem STATIC document.cpp export.cpp import.cpp table.cpp)
target_link_libraries(thbem_bem PUBLIC thbem_core PRIVATE thbem_options)
