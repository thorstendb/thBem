#include "core/evaluation/electrodes.hpp"
#include "core/evaluation/field_lines.hpp"
#include "tests/check.hpp"
#include "tests/lines.hpp"
#include "tests/models.hpp"

using namespace thbem;
using namespace thbem::test;

static bool at_electrode(const Geometry& geometry, Complex P, bool only_floating = false) {
  const auto fits = [&](Condition condition) { return condition == Condition::Floating || (!only_floating && condition == Condition::Supply); };
  for (const Edge& edge : geometry.edges)
    if (fits(edge.condition) && distance(P, edge.curve) < 1e-5) return true;
  for (const CircleEdge& edge : geometry.circles)
    if (fits(edge.condition) && std::abs(std::abs(P - edge.circle.center) - edge.circle.radius) < 1e-5) return true;
  return false;
}

TEST(lines_run_from_electrode_to_electrode) {
  for (const Example& example : examples()) {
    const Solved solved(example.model);
    const std::vector<Path> lines = field_lines(solved.potential, 20);
    CHECK(lines.size() >= 20);
    for (const Path& line : lines) {
      CHECK(line.size() % 3 == 1);
      CHECK(at_electrode(solved.geometry, line.front()));
      CHECK(at_electrode(solved.geometry, line.back()));
    }
  }
}

TEST(lines_follow_the_field_downhill) {
  for (const Example& example : examples()) {
    const Solved solved(example.model);
    for (const Path& line : field_lines(solved.potential, 20)) {
      double before = INFINITY;
      for (std::size_t i = 0; i + 3 < line.size(); i += 3) {
        const double voltage = solved.potential.at(line[i]).voltage;
        CHECK(voltage < before);
        before = voltage;
        const Complex middle = point_on_piece(line, i, 0.5), along = point_on_piece(line, i, 0.51) - point_on_piece(line, i, 0.49);
        const FieldPoint point = solved.potential.at(middle);
        if (distance_to_boundary(solved.geometry, middle) < 0.01 || std::abs(line[i + 3] - line[i]) < 1e-4) continue;
        CHECK_NEAR(std::arg(-along / point.gradient), 0, 0.03);
      }
    }
  }
}

TEST(start_model_has_evenly_spaced_vertical_lines) {
  const Solved solved(start_model());
  const std::vector<Path> lines = field_lines(solved.potential, 20);
  CHECK(lines.size() == 20);
  for (int i = 0; i < 20; ++i)
    for (Complex P : lines[i]) CHECK_NEAR(P.real(), -0.5 + (i + 0.5) / 20, 1e-7);
}

// Two neighbouring lines enclose the same current everywhere. Checked on a circle around a point electrode.
TEST(same_current_between_lines) {
  const Solved solved(examples()[5].model);
  const CircleEdge& electrode = solved.geometry.circles[0];
  const double radius = 0.05, total = 2 * pi * electrode.circle.radius * solved.potential.boundary().circles[0].q[0];
  std::vector<double> angles;
  for (const Path& line : field_lines(solved.potential, 12)) {
    for (std::size_t i = 0; i + 3 < line.size(); i += 3) {
      if (std::abs(line[i + 3] - electrode.circle.center) < radius) continue;
      double low = 0, high = 1;
      for (int step = 0; step < 50; ++step) (std::abs(point_on_piece(line, i, (low + high) / 2) - electrode.circle.center) < radius ? low : high) = (low + high) / 2;
      angles.push_back(std::arg(point_on_piece(line, i, low) - electrode.circle.center));
      break;
    }
  }
  CHECK(angles.size() == 12);
  std::sort(angles.begin(), angles.end());
  angles.push_back(angles.front() + 2 * pi);
  for (std::size_t line = 0; line + 1 < angles.size(); ++line) {
    double current = 0;
    for (int i = 0; i < 200; ++i) {
      const Complex outwards = std::polar(1.0, angles[line] + (i + 0.5) / 200 * (angles[line + 1] - angles[line]));
      current -= dot(solved.potential.at(electrode.circle.center + radius * outwards).gradient, outwards) * radius * (angles[line + 1] - angles[line]) / 200;
    }
    CHECK_NEAR(current / total, 1.0 / 12, 2e-3);  // the step error counts most at tiny electrodes
  }
}

TEST(measuring_electrodes_get_their_own_lines) {
  const Solved solved(examples()[2].model);  // rod
  int leaving = 0, arriving = 0;
  for (const Path& line : field_lines(solved.potential, 20)) {
    leaving += at_electrode(solved.geometry, line.front(), true);
    arriving += at_electrode(solved.geometry, line.back(), true);
  }
  CHECK(leaving > 3);
  CHECK(std::abs(leaving - arriving) <= 1);  // as much current leaves as arrives
}

TEST(no_lines_without_voltage_or_on_request) {
  const Solved solved(start_model());
  CHECK(field_lines(solved.potential, 0).empty());
}
