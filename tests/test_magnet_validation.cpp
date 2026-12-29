#include "tests/check.hpp"
#include "tests/magnet_models.hpp"

using namespace thbem;
using namespace thbem::test;

/// A magnet 2 x 1 at 0 and one more object in a window 20 x 10.
static MagnetModel with_magnet() {
  MagnetModel model;
  model.window = {20, 10};
  model.magnets = {{"a", RectangleShape{0, 2, 1, 0}, 1, 0}};
  return model;
}
static MagnetModel with(Magnet magnet) { MagnetModel model = with_magnet(); model.magnets.push_back(std::move(magnet)); return model; }
static MagnetModel with(MagnetObstacle obstacle) { MagnetModel model = with_magnet(); model.obstacles.push_back(std::move(obstacle)); return model; }
static MagnetModel with(Wire wire) { MagnetModel model = with_magnet(); model.wires.push_back(std::move(wire)); return model; }
static Magnet bar(double x, double y, double width = 2, double height = 1) { return {"b", RectangleShape{{x, y}, width, height, 0}, 1, 0}; }

TEST(examples_are_valid) {
  for (const MagnetExample& example : magnet_examples()) validate(example.model);
}

TEST(magnets_may_touch_but_not_overlap) {
  validate(with(bar(2, 0)));
  validate(with(bar(2, 0.3)));
  validate(with(bar(0, 1)));
  validate(with(bar(2, 1)));  // only the corners
  validate(with(Wire{"w", {0, 1}, 0.5, 1}));
  CHECK_ERROR("overlap", validate(with(bar(1.9, 0))));
  CHECK_ERROR("overlap", validate(with(bar(0, 0))));             // the same place
  CHECK_ERROR("overlap", validate(with(bar(0, 0, 1, 0.5))));     // inside
  CHECK_ERROR("overlap", validate(with(bar(0, 0, 4, 3))));       // around
  CHECK_ERROR("overlap", validate(with(bar(0.3, 0, 0.2, 5))));   // across
  CHECK_ERROR("overlap", validate(with(Wire{"w", {0, 0.9}, 0.5, 1})));
  CHECK_ERROR("overlap", validate(with(Wire{"w", {0, 0}, 0.1, 1})));
}

TEST(obstacles_need_a_gap) {
  const auto iron = [](double x) { return MagnetObstacle{"i", RectangleShape{{x, 0}, 2, 1, 0}, 1000}; };
  validate(with(iron(2.04)));
  CHECK_ERROR("too_close", validate(with(iron(2.03))));
  CHECK_ERROR("overlap", validate(with(iron(2))));
  CHECK_ERROR("overlap", validate(with(iron(1))));
  CHECK_ERROR("overlap", validate(with(MagnetObstacle{"i", CircleShape{0, 3}, 1000})));
  MagnetModel model = with(iron(3));
  model.obstacles.push_back({"j", RectangleShape{{5.01, 0}, 2, 1, 0}, 1000});
  CHECK_ERROR("too_close", validate(model));
}

TEST(everything_lies_in_the_window) {
  validate(with(bar(8.9, 0)));
  CHECK_ERROR("outside", validate(with(bar(9.5, 0))));
  CHECK_ERROR("outside", validate(with(bar(30, 0))));
  CHECK_ERROR("outside", validate(with(Wire{"w", {0, 5}, 0.5, 1})));
  MagnetModel model = with_magnet();
  model.probes = {{"p", {10, 5}}};
  validate(model);
  model.probes = {{"p", {10.1, 0}}};
  CHECK_ERROR("outside", validate(model));
}

TEST(values) {
  MagnetModel model = with_magnet();
  model.window.width = 0;
  CHECK_ERROR("too_small", validate(model));
  model.window.width = NAN;
  CHECK_ERROR("invalid_value", validate(model));
  CHECK_ERROR("duplicate_id", validate(with(Wire{"a", {5, 0}, 0.5, 1})));
  CHECK_ERROR("invalid_value", validate(with(Wire{"", {5, 0}, 0.5, 1})));
  CHECK_ERROR("invalid_value", validate(with(Wire{"w", {5, 0}, 0.5, INFINITY})));
  CHECK_ERROR("too_small", validate(with(Wire{"w", {5, 0}, 0, 1})));
  CHECK_ERROR("invalid_value", validate(with(Magnet{"b", PointShape{{5, 0}}, 1, 0})));
  CHECK_ERROR("invalid_value", validate(with(Magnet{"b", CircleShape{{5, 0}, 1}, NAN, 0})));
  CHECK_ERROR("invalid_value", validate(with(MagnetObstacle{"b", CircleShape{{5, 0}, 1}, -1})));
  validate(with(MagnetObstacle{"b", CircleShape{{5, 0}, 1}, 0}));
  CHECK_ERROR("self_intersection", validate(with(Magnet{"b", PolygonShape{{{5, 0}, {7, 2}, {7, 0}, {5, 2.1}}}, 1, 0})));
  model = with_magnet();
  model.lines = 201;
  CHECK_ERROR("too_many_lines", validate(model));
  model.lines = -1;
  CHECK_ERROR("invalid_value", validate(model));
}
