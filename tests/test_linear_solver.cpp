#include <random>

#include "core/solver/linear_solver.hpp"
#include "tests/check.hpp"

using namespace thbem;

TEST(solves_a_small_system) {
  LinearSystem system(2);  // 2x + y = 5, x − 3y = −8
  system.at(0, 0) = 2, system.at(0, 1) = 1, system.right_side[0] = 5;
  system.at(1, 0) = 1, system.at(1, 1) = -3, system.right_side[1] = -8;
  const std::vector<double> x = solve(system);
  CHECK_NEAR(x[0], 1, 1e-14);
  CHECK_NEAR(x[1], 3, 1e-14);
}

TEST(residual_of_a_large_system_is_tiny) {
  const int n = 600;
  std::mt19937 random(1);
  std::uniform_real_distribution<double> value(-1, 1);
  LinearSystem system(n);
  for (double& x : system.matrix) x = value(random);
  for (double& x : system.right_side) x = value(random);
  const std::vector<double> x = solve(system);
  double residual = 0, size = 0;
  for (int row = 0; row < n; ++row) {
    double sum = -system.right_side[row];
    for (int column = 0; column < n; ++column) {
      sum += system.at(row, column) * x[column];
      size = std::max(size, std::abs(x[column]));
    }
    residual = std::max(residual, std::abs(sum));
  }
  CHECK_NEAR(residual / size, 0, 1e-12);
}

TEST(reports_an_unsolvable_system) {
  LinearSystem system(2);
  system.at(0, 0) = 1, system.at(0, 1) = 2;
  system.at(1, 0) = 2, system.at(1, 1) = 4;
  CHECK_ERROR("unsolvable", solve(system));
}
