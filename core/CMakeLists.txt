add_library(thbem_core STATIC
  parallel.cpp
  magnet_simulation.cpp
  simulation.cpp
  model/body_checks.cpp
  model/curve.cpp
  model/magnet_model.cpp
  model/magnet_validation.cpp
  model/model.cpp
  model/outline.cpp
  model/validation.cpp
  geometry/builder.cpp
  geometry/geometry.cpp
  geometry/magnet_geometry.cpp
  geometry/region.cpp
  formulas/circle.cpp
  formulas/far_field.cpp
  formulas/legendre.cpp
  formulas/panel.cpp
  mesh/corner_exponent.cpp
  mesh/mesh.cpp
  solver/equations.cpp
  solver/linear_solver.cpp
  solver/surface_current.cpp
  evaluation/accuracy.cpp
  evaluation/electrodes.cpp
  evaluation/equipotential.cpp
  evaluation/field_lines.cpp
  evaluation/line.cpp
  evaluation/magnetic_field.cpp
  evaluation/potential.cpp
)
target_include_directories(thbem_core PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(thbem_core PRIVATE thbem_options thbem_lapack Threads::Threads)
