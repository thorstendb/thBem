#include "tests/check.hpp"
#include "tests/models.hpp"

using namespace thbem;
using namespace thbem::test;

TEST(gradient_agrees_with_differences) {
  const double step = 1e-6;
  for (const Example& example : examples()) {
    const Solved solved(example.model);
    for (Complex P : points_in(solved.geometry, 25)) {
      const FieldPoint point = solved.potential.at(P);
      const FieldPoint right = solved.potential.at(P + step), left = solved.potential.at(P - step);
      const FieldPoint above = solved.potential.at(P + Complex(0, step)), below = solved.potential.at(P - Complex(0, step));
      if (!(right.place == point.place && left.place == point.place && above.place == point.place && below.place == point.place) || !point.place.has_voltage()) continue;
      const Complex difference((right.voltage - left.voltage) / (2 * step), (above.voltage - below.voltage) / (2 * step));
      CHECK_NEAR(std::abs(point.gradient - difference), 0, 1e-4 * (1 + std::abs(difference)));
    }
  }
}

TEST(voltage_continues_across_every_boundary) {
  for (const Example& example : examples()) {
    const Solved solved(example.model);
    for (const Edge& edge : solved.geometry.edges) {
      for (double fraction : {0.0, 0.123, 0.5, 0.871, 1.0}) {
        const Complex P = point_at(edge.curve, fraction), left = Complex(0, 1) * tangent_at(edge.curve, fraction);
        // Exactly on the boundary the formulas jump. This must not show.
        const double on = solved.potential.at(P).voltage;
        CHECK(std::isfinite(on));
        if (fraction == 0 || fraction == 1) continue;
        CHECK_NEAR(on, solved.potential.at(P + 1e-7 * left).voltage, 2e-3);
        CHECK_NEAR(solved.potential.at_probe(P), on, 3e-4);  // between the collocation points
        const bool of_trough = &edge - solved.geometry.edges.data() < solved.geometry.loops[0].count;
        if (!of_trough && edge.condition != Condition::Insulated) CHECK_NEAR(on, solved.potential.at(P - 1e-7 * left).voltage, 2e-3);
        if (edge.condition == Condition::Supply) CHECK_NEAR(solved.potential.at_probe(P), edge.voltage, 0);
      }
    }
    for (const CircleEdge& edge : solved.geometry.circles) {
      for (double phi : {0.0, 1.1, 4.0}) {
        const double on = solved.potential.at(edge.circle.center + std::polar(edge.circle.radius, phi)).voltage;
        CHECK_NEAR(on, solved.potential.at(edge.circle.center + std::polar(edge.circle.radius + 1e-7, phi)).voltage, 2e-2);
        if (edge.condition != Condition::Insulated) CHECK_NEAR(on, solved.potential.at(edge.circle.center + std::polar(edge.circle.radius - 1e-7, phi)).voltage, 2e-2);
      }
    }
  }
}

TEST(current_across_an_interface_is_continuous) {
  const Solved solved(examples()[6].model);  // block with conductivity 8
  for (const Edge& edge : solved.geometry.edges) {
    if (edge.condition != Condition::Interface) continue;
    for (double fraction : {0.2, 0.35, 0.7}) {  // 0.5 is a seam between two panels, where the flux is less accurate
      const Complex P = point_at(edge.curve, fraction), left = Complex(0, 1) * tangent_at(edge.curve, fraction);
      const FieldPoint water = solved.potential.at(P + 1e-6 * left), block = solved.potential.at(P - 1e-6 * left);
      CHECK_NEAR(dot(water.gradient, left), 8 * dot(block.gradient, left), 5e-3);
      CHECK_NEAR(dot(water.gradient, Complex(0, 1) * left), dot(block.gradient, Complex(0, 1) * left), 1e-3);
    }
  }
}

TEST(probe_that_misses_the_wall_a_little) {
  const Solved solved(start_model());
  CHECK_NEAR(solved.potential.at_probe({0.5 + 5e-7, 0.1}), 10, 1e-4);
  CHECK_NEAR(solved.potential.at_probe({0.5, -0.3}), 30, 0);  // the corner belongs to the electrode
  CHECK_NEAR(solved.potential.at_probe({0.2, 0.3 + 5e-7}), 0, 0);
}

TEST(result_does_not_depend_on_the_size_or_place_of_the_trough) {
  Model model = examples()[2].model;
  const Solved original(model);
  const double factor = 1.6946 / 10;
  const Complex shift(1000, -400);
  Model moved = trough(10 * factor, 6 * factor, {supply("a", 30, on_edge(Left, -1.5 * factor, 2 * factor)), supply("b", 0, on_edge(Top, 2.75 * factor, 2.5 * factor)),
                                                measure("m", Shape(RodShape{Complex(0.513, -0.407) * factor + shift, 3 * factor, 0.2 * factor, 20}))});
  std::get<RectangleTrough>(moved.trough).center = shift;
  const Solved other(moved);
  for (Complex P : {Complex(1, 2), Complex(-3, -2), Complex(4, 1)}) CHECK_NEAR(other.voltage(P * factor + shift), original.voltage(P), 1e-9);
}
