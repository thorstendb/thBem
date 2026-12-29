// Sets up the system of equations from the mesh and the boundary conditions and turns its solution into
// voltage and flux on the whole boundary. Sections "Randbedingungen" and "Gleichungssystem".
#pragma once

#include <vector>

#include "core/geometry/geometry.hpp"
#include "core/mesh/mesh.hpp"
#include "core/solver/linear_solver.hpp"

namespace thbem {

/// Voltage u and flux q on the boundary, seen from the water.
struct BoundaryValues {
  struct OnPanel {
    RealRow u{}, q{};  // factors of the Legendre polynomials
  };
  struct OnCircle {
    std::vector<double> u, q;  // factors of the waves
  };
  std::vector<OnPanel> panels;
  std::vector<OnCircle> circles;
  std::vector<double> electrode_voltage;  // per electrode of the model, nan for probes
};

/// Which column belongs to which unknown.
struct Unknowns {
  std::vector<int> panel;      // first column of every panel: p columns, 2p on an interface (u, then q), 0 on a magnet
  std::vector<int> circle;     // first column of every circle: 2M+1 columns, 0 for a wire
  std::vector<int> electrode;  // column of the voltage of every measuring electrode made of edges, otherwise -1
  int count = 0;
};
Unknowns number_unknowns(const Geometry& geometry, const Mesh& mesh);

/// Throws Error "too_fine" if the matrix would become too large.
LinearSystem make_equations(const Geometry& geometry, const Mesh& mesh, const Unknowns& unknowns);

BoundaryValues make_boundary_values(const Geometry& geometry, const Mesh& mesh, const Unknowns& unknowns, const std::vector<double>& solution);

/// All steps at once.
BoundaryValues solve_boundary(const Geometry& geometry, const Mesh& mesh);

}  // namespace thbem
