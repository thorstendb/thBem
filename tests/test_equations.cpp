#include "tests/check.hpp"
#include "tests/models.hpp"

using namespace thbem;
using namespace thbem::test;

TEST(solution_fulfils_the_equations) {
  for (const Example& example : examples()) {
    const Geometry geometry = make_geometry(example.model);
    const Mesh mesh = make_mesh(geometry);
    const Unknowns unknowns = number_unknowns(geometry, mesh);
    LinearSystem system = make_equations(geometry, mesh, unknowns);
    const std::vector<double> x = solve(system);
    double residual = 0, size = 0;
    for (int row = 0; row < system.size; ++row) {
      double sum = -system.right_side[row], terms = std::abs(system.right_side[row]);
      for (int column = 0; column < system.size; ++column) {
        sum += system.at(row, column) * x[column];
        terms += std::abs(system.at(row, column) * x[column]);
      }
      residual = std::max(residual, std::abs(sum));
      size = std::max(size, terms);
    }
    CHECK_NEAR(residual / size, 0, 1e-12);
  }
}

// A constant voltage without any flux is always a solution, so the contributions D_0 of a closed boundary add up to 0.
TEST(constant_voltage_is_a_solution) {
  for (Example& example : examples()) {
    for (Electrode& electrode : example.model.electrodes)
      if (electrode.is_supply()) electrode.voltage = 12.5;
    const Solved solved(example.model);
    for (Complex P : points_in(solved.geometry, 15)) {
      const FieldPoint point = solved.potential.at(P);
      if (point.place.has_voltage()) CHECK_NEAR(point.voltage, 12.5, 1e-8);
    }
    for (std::size_t i = 0; i < example.model.electrodes.size(); ++i)
      if (i < solved.potential.boundary().electrode_voltage.size() && !example.model.electrodes[i].probe())
        CHECK_NEAR(solved.potential.boundary().electrode_voltage[i], 12.5, 1e-9);
  }
}

TEST(measuring_electrodes_carry_no_current) {
  for (const Example& example : examples()) {
    const Solved solved(example.model);
    std::vector<double> current(example.model.electrodes.size());
    for (std::size_t j = 0; j < solved.mesh.panels.size(); ++j) {
      const Edge& edge = solved.geometry.edges[solved.mesh.panels[j].edge];
      if (edge.electrode >= 0) current[edge.electrode] += solved.potential.boundary().panels[j].q[0];
    }
    for (std::size_t i = 0; i < current.size(); ++i)
      if (!example.model.electrodes[i].is_supply()) CHECK_NEAR(current[i], 0, 1e-11);
  }
}
