// Solves the system of linear equations. This is the only module that uses LAPACK, so the solver can
// be exchanged here. Section "Lösen" of the specification.
#pragma once

#include <vector>

namespace thbem {

struct LinearSystem {
  int size = 0;
  std::vector<double> matrix;  // column by column, as LAPACK expects it
  std::vector<double> right_side;

  explicit LinearSystem(int unknowns = 0)
      : size(unknowns), matrix(static_cast<std::size_t>(unknowns) * unknowns), right_side(unknowns) {}

  double& at(int row, int column) { return matrix[static_cast<std::size_t>(column) * size + row]; }
};

/// Returns the solution. The matrix is overwritten, so the system is taken by value or moved in.
/// Throws Error "unsolvable" if there is no unique solution.
std::vector<double> solve(LinearSystem system);

}  // namespace thbem
