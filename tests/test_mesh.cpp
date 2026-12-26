#include "core/mesh/corner_exponent.hpp"
#include "tests/check.hpp"
#include "tests/models.hpp"

using namespace thbem;
using namespace thbem::test;

static double degrees(double angle) { return angle * pi / 180; }

TEST(corner_exponents_of_the_specification) {
  CHECK(corner_exponent(degrees(90), false) == 1);   // corner of the trough
  CHECK(corner_exponent(degrees(90), true) == 1);
  CHECK(corner_exponent(degrees(180), true) == 2);   // end of an electrode on a straight wall
  CHECK(corner_exponent(degrees(270), false) == 3);  // corner of a free electrode
  CHECK(corner_exponent(degrees(165), false) == 1);  // almost straight
  CHECK(corner_exponent(degrees(195), false) == 1);
  CHECK(corner_exponent(degrees(240), false) == 4);  // mu = 3/4
  CHECK(corner_exponent(degrees(60), false) == 1);   // mu = 3
  CHECK(corner_exponent(degrees(130), false) == 4);  // no whole number, so the largest value
  CHECK(corner_exponent(degrees(30.5), false) == 1);  // mu > 4
}

TEST(panels_cover_every_edge_exactly_once) {
  for (const Example& example : examples()) {
    const Geometry geometry = make_geometry(example.model);
    const Mesh mesh = make_mesh(geometry);
    std::vector<Complex> position(geometry.edges.size());
    for (std::size_t i = 0; i < geometry.edges.size(); ++i) position[i] = geometry.edges[i].curve.a;
    for (const Panel& panel : mesh.panels) {
      const Complex begin = panel.shape.s > 0 ? panel.shape.a : panel.shape.b, end = panel.shape.s > 0 ? panel.shape.b : panel.shape.a;
      CHECK_NEAR(std::abs(begin - position[panel.edge]), 0, 1e-15);
      for (double t : {0.0, 0.3, 1.0}) CHECK_NEAR(distance(zeta(panel.shape, t), geometry.edges[panel.edge].curve), 0, 1e-15);
      position[panel.edge] = end;
    }
    for (std::size_t i = 0; i < geometry.edges.size(); ++i) CHECK_NEAR(std::abs(position[i] - geometry.edges[i].curve.b), 0, 1e-15);
  }
}

TEST(panels_are_short_near_other_parts) {
  for (const Example& example : examples()) {
    const Geometry geometry = make_geometry(example.model);
    const Mesh mesh = make_mesh(geometry);
    for (const Panel& panel : mesh.panels) {
      const double panel_length = std::abs(panel.shape.b - panel.shape.a);
      for (double t : {0.0, 0.5, 1.0}) {
        const Complex P = zeta(panel.shape, t);
        for (const CircleEdge& circle : geometry.circles) CHECK(panel_length <= 2.001 * (std::abs(P - circle.circle.center) - circle.circle.radius));
        for (std::size_t i = 0; i < geometry.edges.size(); ++i) {
          const Curve& other = geometry.edges[i].curve;
          const bool touches = std::min({std::abs(panel.shape.a - other.a), std::abs(panel.shape.a - other.b), std::abs(panel.shape.b - other.a), std::abs(panel.shape.b - other.b)}) < 1e-9;
          if (static_cast<int>(i) != panel.edge && !touches) CHECK(panel_length <= 2.001 * distance(P, other));
        }
      }
    }
  }
}

TEST(number_of_panels_of_simple_models) {
  CHECK(make_mesh(make_geometry(examples()[0].model)).panels.size() == 4);
  CHECK(make_mesh(make_geometry(examples()[1].model)).panels.size() == 10);  // 100 unknowns
}

TEST(waves_of_circles) {
  const auto waves = [](double gap) {
    const Shape first = CircleShape{{-0.5 - gap / 2, 0}, 0.5}, second = CircleShape{{0.5 + gap / 2, 0}, 0.5};
    return make_mesh(make_geometry(trough(10, 6, {supply("a", 30, first), supply("b", 0, second)}))).waves[0];
  };
  CHECK(waves(3) < waves(0.3) && waves(0.3) < waves(0.02));
  // d = R + g/2 = 1 for the gap 1: M = ceil(7.5 ln 10 / ln(2 + sqrt 3))
  CHECK(waves(1) == static_cast<int>(std::ceil(7.5 * std::log(10) / std::log(2 + std::sqrt(3)))));
}

TEST(too_many_panels_are_reported) {
  // A spiral-like comb with thousands of corners
  std::vector<Complex> points;
  for (int i = 0; i < 300; ++i) points.push_back({-4 + i * 0.026, i % 2 ? 2.0 : -2.0});
  points.push_back({3.9, -2.5});
  points.push_back({-4.1, -2.5});
  const Model comb = trough(10, 6, {supply("a", 30, full(Bottom)), supply("b", 0, Shape(PolygonShape{points}))});
  CHECK_ERROR("too_fine", make_mesh(make_geometry(comb)));
}
