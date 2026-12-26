#include <map>

#include "core/evaluation/equipotential.hpp"
#include "tests/check.hpp"
#include "tests/lines.hpp"
#include "tests/models.hpp"

using namespace thbem;
using namespace thbem::test;

static const double spacing = 1.5;

TEST(points_have_the_voltage_of_their_line) {
  for (const Example& example : examples()) {
    const Solved solved(example.model);
    double at_points = 0, between = 0;
    for (const Equipotential& line : equipotentials(solved.potential, 0, spacing)) {
      CHECK(line.path.size() % 3 == 1);
      for (std::size_t i = 0; i + 3 < line.path.size(); i += 3) {
        const FieldPoint point = solved.potential.at(line.path[i]);
        if (i > 3 && point.place.has_voltage()) at_points = std::max(at_points, std::abs(point.voltage - line.voltage));
        // Distance from the exact line, measured in units of the trough
        const FieldPoint middle = solved.potential.at(point_on_piece(line.path, i, 0.5));
        if (middle.place.has_voltage() && std::abs(middle.gradient) > 0) between = std::max(between, std::abs(middle.voltage - line.voltage) / std::abs(middle.gradient));
      }
    }
    std::printf("       %-16s points %.1e V, curves %.1e of the trough beside the exact line\n", example.name.c_str(), at_points, between);
    CHECK_NEAR(at_points, 0, 2e-5);
    CHECK_NEAR(between, 0, 1e-3);
  }
}

TEST(lines_are_smooth_inside_a_region) {
  for (const Example& example : examples()) {
    const Solved solved(example.model);
    for (const Equipotential& line : equipotentials(solved.potential, 0, spacing)) {
      for (std::size_t i = 3; i + 3 < line.path.size(); i += 3) {
        if (distance_to_boundary(solved.geometry, line.path[i]) < 0.005) continue;
        CHECK_NEAR(bend_at(line.path, i), 0, 0.02);
      }
    }
  }
}

TEST(lines_end_at_a_boundary_or_are_closed) {
  for (const Example& example : examples()) {
    const Solved solved(example.model);
    for (const Equipotential& line : equipotentials(solved.potential, 0, spacing)) {
      const Complex start = line.path.front(), end = line.path.back();
      if (std::abs(start - end) < 1e-9) continue;
      CHECK_NEAR(distance_to_boundary(solved.geometry, start), 0, 1e-6);
      CHECK_NEAR(distance_to_boundary(solved.geometry, end), 0, 1e-6);
    }
  }
}

TEST(start_model_has_one_straight_line_per_voltage) {
  const Solved solved(start_model());
  const std::vector<Equipotential> lines = equipotentials(solved.potential, 0, spacing);
  CHECK(lines.size() == 19);
  for (std::size_t i = 0; i < lines.size(); ++i) {
    CHECK_NEAR(lines[i].voltage, spacing * (i + 1), 1e-12);
    for (Complex P : lines[i].path) CHECK_NEAR(P.imag(), 0.3 - lines[i].voltage / 50, 1e-8);
    CHECK_NEAR(std::abs(lines[i].path.front().real() - lines[i].path.back().real()), 1, 1e-8);
  }
}

TEST(voltages_count_from_the_reference) {
  const Solved solved(start_model());
  const std::vector<Equipotential> lines = equipotentials(solved.potential, 10, 4);  // -8, -4, 0, … 16
  CHECK(lines.size() == 7);
  CHECK_NEAR(lines.front().voltage, -8, 1e-12);
  CHECK_NEAR(lines[2].path[0].imag(), 0.1, 1e-8);  // 0 relative to 10 V
}

TEST(line_through_an_electrode_with_a_voltage_in_between) {
  const Model model = trough(10, 6, {supply("a", 30, full(Bottom)), supply("b", 0, full(Top)), supply("c", 15, Shape(CircleShape{{0.1, 0.05}, 0.5}))});
  const Solved solved(model);
  bool left = false, right = false;
  for (const Equipotential& line : equipotentials(solved.potential, 0, spacing)) {
    if (std::abs(line.voltage - 15) > 1e-9) continue;
    for (Complex P : line.path) left |= P.real() < -0.499, right |= P.real() > 0.499;
  }
  CHECK(left && right);
}

TEST(rings_around_point_electrodes) {
  const Solved solved(examples()[5].model);
  std::map<double, int> closed;
  for (const Equipotential& line : equipotentials(solved.potential, 0, spacing)) closed[line.voltage] += std::abs(line.path.front() - line.path.back()) < 1e-9;
  for (double voltage : {28.5, 27.0, 25.5, 4.5, 3.0, 1.5}) CHECK(closed[voltage] == 1);
}
