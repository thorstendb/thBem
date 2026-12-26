#include "core/model/outline.hpp"
#include "tests/check.hpp"

using namespace thbem;

TEST(corners_of_the_trough) {
  const std::vector<Complex> points = corners(RectangleTrough{10, 6, {1, 2}});
  CHECK(points[0] == Complex(-4, -1) && points[1] == Complex(6, -1) && points[2] == Complex(6, 5) && points[3] == Complex(-4, 5));
  const Bounds size = bounds(PolygonTrough{{{0, 0}, {4, 1}, {1, 7}}});
  CHECK_NEAR(size.width, 4, 0);
  CHECK_NEAR(size.longer_side(), 7, 0);
  CHECK(size.center == Complex(2, 3.5));
}

TEST(place_of_an_electrode_on_its_side) {
  const Trough rectangle = RectangleTrough{10, 6};
  // To the right on the bottom is forwards, on the top backwards. Up is forwards on the right, backwards on the left.
  CHECK_NEAR(edge_interval(rectangle, {1, 2, 1}).from, 6.5, 1e-15);
  CHECK_NEAR(edge_interval(rectangle, {3, 2, 1}).from, 2.5, 1e-15);
  CHECK_NEAR(edge_interval(rectangle, {2, 1, 1}).from, 3.5, 1e-15);
  CHECK_NEAR(edge_interval(rectangle, {4, 1, 1}).from, 1.5, 1e-15);
  CHECK_NEAR(edge_interval(rectangle, {3, 0, {}}).to, 10, 1e-15);
  CHECK_NEAR(edge_interval(PolygonTrough{{{0, 0}, {4, 0}, {4, 4}}}, {3, 1, 1}).from, std::sqrt(32) / 2 + 0.5, 1e-15);
}

TEST(outlines_run_counterclockwise_with_the_right_area) {
  const auto area = [](const Shape& shape) { return signed_area(outline(shape, 0.01).curves); };
  CHECK_NEAR(area(RodShape{{1, 2}, 3, 0.2, 77}), 0.6, 1e-14);
  CHECK_NEAR(area(RectangleShape{{1, 2}, 3, 2, -20}), 6, 1e-14);
  CHECK_NEAR(area(ArcShape{{1, 2}, 1.5, 0.2, 20, 200}), pi * 1.5 * 0.2, 1e-14);
  CHECK_NEAR(area(ArcShape{{1, 2}, 1.5, 0.2, 300, 30}), pi / 2 * 1.5 * 0.2, 1e-14);  // passes 0 degrees
  CHECK_NEAR(area(PolygonShape{{{0, 0}, {2, 0}, {0, 2}}}), 2, 1e-14);
  CHECK_NEAR(area(PolygonShape{{{0, 0}, {0, 2}, {2, 0}}}), 2, 1e-14);  // given clockwise
}

TEST(circles_and_points) {
  const Outline circle = outline(CircleShape{{1, 2}, 0.5}, 0.01), point = outline(PointShape{{1, 2}}, 0.01);
  CHECK(circle.is_circle() && point.is_circle());
  CHECK_NEAR(circle.circle.radius, 0.5, 0);
  CHECK_NEAR(point.circle.radius, 0.01, 0);
  CHECK(is_inside(circle, {1.3, 2.3}) && !is_inside(circle, {1.4, 2.4}));
}

TEST(position_and_angle_of_shapes) {
  const Outline rod = outline(RodShape{{1, 0}, 2, 0.5, 90}, 0);
  CHECK(is_inside(rod, {1.2, 0.9}) && !is_inside(rod, {1.9, 0.2}));
  const Outline arc = outline(ArcShape{0, 2, 0.4, 0, 90}, 0);
  CHECK(is_inside(arc, std::polar(2.1, 1.0)) && !is_inside(arc, std::polar(2.3, 1.0)) && !is_inside(arc, std::polar(2.0, -0.1)) && !is_inside(arc, std::polar(2.0, 1.6)));
}

TEST(distances_between_bodies) {
  const Outline square = outline(RectangleShape{0, 2, 2, 0}, 0), circle = outline(CircleShape{{3, 0}, 0.5}, 0);
  CHECK_NEAR(distance(square, circle), 1.5, 1e-15);
  CHECK_NEAR(distance(circle, square), 1.5, 1e-15);
  CHECK_NEAR(distance(circle, outline(CircleShape{{3, 2}, 0.5}, 0)), 1, 1e-15);
}
