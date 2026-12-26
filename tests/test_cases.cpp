// The reference values of the specification, section "Testfälle". They do not change any more when the
// mesh is refined, which the last test checks.
#include "core/evaluation/electrodes.hpp"
#include "tests/check.hpp"
#include "tests/models.hpp"

using namespace thbem;
using namespace thbem::test;

static const double tolerance = 1e-4;

static double measured(const Model& model, const std::string& id) {
  const Solved solved(model);
  for (const ElectrodeResult& result : electrode_results(model, solved.potential))
    if (result.id == id) return result.voltage;
  return NAN;
}

TEST(start_model_is_linear) {
  const Solved solved(start_model());
  for (double y : {-2.9, -1.0, 0.0, 2.5}) CHECK_NEAR(solved.voltage({1.7, y}), 15 - 5 * y, 1e-9);
  CHECK_NEAR(measured(start_model(), "probe"), 15, 1e-9);
  CHECK_NEAR(measured(start_model(), "bottom"), 30, 0);
}

TEST(turned_square_is_linear) {
  for (double degrees : {30.0, 200.0}) {
    const Complex turn = std::polar(1.0, degrees * pi / 180);
    Model model = trough(1, 1, {supply("a", 30, full(1)), supply("b", 0, full(3))});
    model.trough = PolygonTrough{{turn * Complex(-4.5, -4.5), turn * Complex(4.5, -4.5), turn * Complex(4.5, 4.5), turn * Complex(-4.5, 4.5)}};
    const Solved solved(model);
    for (Complex P : {Complex(0, 0), Complex(3, -4), Complex(-4.4, 4.4)}) CHECK_NEAR(solved.voltage(turn * P), 15 - P.imag() / 9 * 30, 1e-9);
  }
}

TEST(ends_of_electrodes) {
  const Model model = trough(10, 6, {supply("a", 30, on_edge(Bottom, 0, 4)), supply("b", 0, on_edge(Top, 0, 4))});
  const Solved solved(model);
  const std::vector<ElectrodeResult> results = electrode_results(model, solved.potential);
  CHECK_NEAR(results[0].current, 32.399600, tolerance);
  CHECK_NEAR(results[1].current, -32.399600, tolerance);
}

TEST(conducting_block) {
  const Model model = trough(9, 9, {supply("a", 15, full(Bottom)), supply("b", -15, full(Top))}, {{"s", RectangleShape{0, 4, 4, 0}, 8}});
  CHECK_NEAR(Solved(model).voltage({-0.02486188, -2.01381215}), 1.760542, tolerance);
}

TEST(measuring_rod) {
  const Model model = trough(10, 6, {supply("a", 30, on_edge(Left, -1.5, 2)), supply("b", 0, on_edge(Top, 2.75, 2.5)), measure("m", Shape(RodShape{{0.513, -0.407}, 3, 0.2, 20}))});
  CHECK_NEAR(measured(model, "m"), 11.872564, tolerance);
}

TEST(measuring_electrode_on_the_wall) {
  const Model model = trough(10, 6, {supply("a", 30, on_edge(Left, -1.5, 2)), supply("b", 0, on_edge(Right, 1, 2)), measure("m", on_edge(Top, 0, 1))});
  CHECK_NEAR(measured(model, "m"), 13.910645, tolerance);
}

TEST(arc_electrode) {
  const Model model = trough(10, 6, {supply("a", 30, full(Bottom)), supply("b", 0, Shape(ArcShape{{1, 0.5}, 1.5, 0.2, 20, 200}))});
  CHECK_NEAR(Solved(model).voltage({1, 0.5}), 5.161194, tolerance);
}

TEST(round_obstacle) {
  Model model = start_model();
  model.obstacles = {{"s", CircleShape{{0.7, 0.4}, 1}, 8}};
  const Solved solved(model);
  CHECK_NEAR(solved.voltage({-1, 1}), 10.365946, tolerance);
  CHECK_NEAR(solved.voltage({0.7, 0.4}), 12.753825, tolerance);
}

TEST(narrow_gap_between_circles) {
  const Model model = trough(10, 6, {supply("a", 30, Shape(CircleShape{{-0.51, 0.2}, 0.5})), supply("b", 0, Shape(CircleShape{{0.51, 0.2}, 0.5}))});
  CHECK_NEAR(Solved(model).voltage({0.4, 0.9}), 5.659887, tolerance);
}

TEST(square_of_the_critical_size) {
  for (double side : {1.6946, 1.0, 20.0}) {
    const Model model = trough(side, side, {supply("a", 30, full(Left)), supply("b", 0, on_edge(Bottom, 0.3 * side, 0.4 * side))});
    CHECK_NEAR(Solved(model).voltage(0), 18.956644, tolerance);
  }
}

TEST(finer_meshes_change_nothing) {
  for (const Example& example : examples()) {
    const Solved solved(example.model), reference(example.model, 16, 1);
    double sum = 0, largest = 0;
    int count = 0;
    for (Complex P : points_in(solved.geometry)) {
      const FieldPoint point = solved.potential.at(P);
      if (!point.place.has_voltage()) continue;
      const double difference = std::abs(point.voltage - reference.potential.at(P).voltage);
      sum += difference, largest = std::max(largest, difference), ++count;
    }
    std::printf("       %-16s %4d unknowns, mean error %.1e V, largest %.1e V\n", example.name.c_str(), number_unknowns(solved.geometry, solved.mesh).count, sum / count, largest);
    CHECK_NEAR(sum / count, 0, 1e-6);
    CHECK_NEAR(largest, 0, tolerance);
  }
}
