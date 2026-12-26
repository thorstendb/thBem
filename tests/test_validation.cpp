#include "tests/check.hpp"
#include "tests/models.hpp"

using namespace thbem;
using namespace thbem::test;

/// Trough 10 x 6 with a supply electrode at the bottom and one more object.
static Model with(Electrode electrode) { return trough(10, 6, {supply("a", 30, full(Bottom)), std::move(electrode)}); }
static Model with(Obstacle obstacle) { return trough(10, 6, {supply("a", 30, full(Bottom))}, {std::move(obstacle)}); }
static Shape circle(double x, double y, double radius) { return CircleShape{{x, y}, radius}; }

TEST(examples_are_valid) {
  for (const Example& example : examples()) validate(example.model);
}

TEST(trough) {
  Model model = start_model();
  model.trough = RectangleTrough{0, 6};
  CHECK_ERROR("too_small", validate(model));
  model.trough = RectangleTrough{NAN, 6};
  CHECK_ERROR("invalid_value", validate(model));
  model.trough = PolygonTrough{{{0, 0}, {1, 0}}};
  CHECK_ERROR("invalid_value", validate(model));
  model.trough = PolygonTrough{{{0, 0}, {0, 1}, {1, 1}, {1, 0}}};
  CHECK_ERROR("clockwise", validate(model));
  model.trough = PolygonTrough{{{0, 0}, {3, 3}, {3, 0}, {0, 3.1}}};
  CHECK_ERROR("self_intersection", validate(model));
  model.trough = PolygonTrough{{{0, 0}, {3, 0}, {3, 0}, {3, 3}}};
  CHECK_ERROR("invalid_value", validate(model));
  model.trough = PolygonTrough{{{0, 0}, {3, 0}, {1, 0}, {1, 3}}};
  CHECK_ERROR("self_intersection", validate(model));
}

TEST(ids_and_voltages) {
  Model model = start_model();
  model.electrodes[1].id = "bottom";
  CHECK_ERROR("duplicate_id", validate(model));
  model.electrodes[1].id = "";
  CHECK_ERROR("invalid_value", validate(model));
  model = with(Obstacle{"a", circle(0, 0, 1), 2});
  CHECK_ERROR("duplicate_id", validate(model));
  model = start_model();
  model.reference = "nobody";
  CHECK_ERROR("unknown_reference", validate(model));
  model.reference.reset();
  validate(model);
  model.electrodes[0].voltage.reset();
  CHECK_ERROR("no_voltage", validate(model));
  CHECK_ERROR("no_supply", validate(trough(10, 6, {measure("m", circle(0, 0, 1))})));
}

TEST(electrodes_on_the_wall) {
  CHECK_ERROR("too_long", validate(with(supply("b", 0, on_edge(Left, 0, 7)))));
  CHECK_ERROR("outside", validate(with(supply("b", 0, on_edge(Left, 2, 3)))));
  CHECK_ERROR("unknown_side", validate(with(supply("b", 0, on_edge(5, 0, 1)))));
  CHECK_ERROR("too_small", validate(with(supply("b", 0, on_edge(Top, 0, 0)))));
  CHECK_ERROR("corner", validate(with(supply("b", 0, full(Left)))));
  CHECK_ERROR("corner", validate(with(measure("b", full(Left)))));
  validate(with(supply("b", 30, full(Left))));  // the same voltage may meet in a corner
  CHECK_ERROR("too_close", validate(with(supply("b", 0, on_edge(Left, 0.0, 5.99)))));
  validate(with(supply("b", 0, on_edge(Left, 0.0, 5.96))));
  Model two = trough(10, 6, {supply("a", 30, on_edge(Top, -1, 2)), supply("b", 0, on_edge(Top, 0.5, 2))});
  CHECK_ERROR("overlap", validate(two));
  two.electrodes[1].place = on_edge(Top, 1, 2);  // touches
  CHECK_ERROR("overlap", validate(two));
  two.electrodes[1].place = on_edge(Top, 1.01, 2);
  CHECK_ERROR("too_close", validate(two));
  two.electrodes[1].place = on_edge(Top, 1.02, 2);
  validate(two);
}

TEST(bodies) {
  CHECK_ERROR("outside", validate(with(supply("b", 0, circle(4.8, 0, 0.5)))));
  CHECK_ERROR("outside", validate(with(supply("b", 0, circle(20, 0, 0.5)))));
  CHECK_ERROR("outside", validate(with(supply("b", 0, circle(0, 0, 50)))));  // larger than the trough
  CHECK_ERROR("too_close", validate(with(supply("b", 0, circle(4.49, 0, 0.5)))));
  validate(with(supply("b", 0, circle(4.48, 0, 0.5))));
  CHECK_ERROR("too_small", validate(with(supply("b", 0, circle(0, 0, 0.009)))));
  CHECK_ERROR("too_small", validate(with(Obstacle{"s", RodShape{0, 2, 0.05, 0}, 2})));
  CHECK_ERROR("too_small", validate(with(Obstacle{"s", ArcShape{0, 0.1, 0.2, 0, 90}, 2})));
  CHECK_ERROR("too_close", validate(with(Obstacle{"s", ArcShape{0, 1, 0.2, 0, 359.5}, 2})));
  CHECK_ERROR("invalid_value", validate(with(Obstacle{"s", PointShape{0}, 2})));
  CHECK_ERROR("invalid_value", validate(with(Obstacle{"s", circle(0, 0, 1), -1})));
  CHECK_ERROR("self_intersection", validate(with(Obstacle{"s", PolygonShape{{{0, 0}, {1, 1}, {1, 0}, {0, 1.1}}}, 2})));
  CHECK_ERROR("invalid_value", validate(with(Obstacle{"s", PolygonShape{{{0, 0}, {1, 1}}}, 2})));
}

TEST(two_bodies) {
  Model model = trough(10, 6, {supply("a", 30, circle(0, 0, 1))}, {{"s", circle(1.5, 0, 1), 2}});
  CHECK_ERROR("overlap", validate(model));
  model.obstacles[0].shape = circle(0.2, 0, 0.3);  // inside the electrode
  CHECK_ERROR("overlap", validate(model));
  model.obstacles[0].shape = RectangleShape{0, 4, 4, 0};  // around the electrode
  CHECK_ERROR("overlap", validate(model));
  model.obstacles[0].shape = circle(2.01, 0, 1);
  CHECK_ERROR("too_close", validate(model));
  model.obstacles[0].shape = circle(2.02, 0, 1);
  validate(model);
  try {
    model.obstacles[0].shape = circle(1.5, 0, 1);
    validate(model);
  } catch (const Error& error) {
    CHECK(error.objects == (std::vector<std::string>{"a", "s"}));
  }
}

TEST(probes_may_be_anywhere_in_the_trough) {
  const auto probe = [](double x, double y) { return measure("m", Shape(PointShape{{x, y}})); };
  validate(with(probe(5, 3)));             // in the corner
  validate(with(probe(5 + 1e-9, 0)));      // rounded
  validate(with(probe(0, -3)));            // on an electrode
  CHECK_ERROR("outside", validate(with(probe(5.01, 0))));
}

TEST(display) {
  Model model = start_model();
  model.display.spacing = 0;
  CHECK_ERROR("invalid_value", validate(model));
  model.display.spacing = 0.14;
  CHECK_ERROR("too_many_lines", validate(model));
  model.display.spacing = 0.15;
  model.display.field_lines = 200;
  validate(model);
  model.display.field_lines = 201;
  CHECK_ERROR("too_many_lines", validate(model));
  model.display.field_lines = -1;
  CHECK_ERROR("invalid_value", validate(model));
}
