#include "tests/check.hpp"
#include "tests/models.hpp"

using namespace thbem;
using namespace thbem::test;

TEST(start_model_becomes_four_edges) {
  const Geometry geometry = make_geometry(start_model());
  CHECK(geometry.edges.size() == 4 && geometry.loops.size() == 1 && geometry.circles.empty());
  CHECK_NEAR(geometry.scale, 0.1, 0);
  CHECK_NEAR(geometry.height, 0.6, 1e-15);
  CHECK(geometry.edges[0].condition == Condition::Supply && geometry.edges[0].voltage == 30);
  CHECK(geometry.edges[1].condition == Condition::Insulated);
  CHECK(geometry.edges[2].condition == Condition::Supply && geometry.edges[2].voltage == 0);
  CHECK_NEAR(std::abs(geometry.edges[0].curve.a - Complex(-0.5, -0.3)), 0, 1e-15);
}

TEST(sides_are_divided_at_the_ends_of_electrodes) {
  const Geometry geometry = make_geometry(trough(10, 6, {supply("a", 1, on_edge(Bottom, -3, 4)), supply("b", 2, on_edge(Bottom, 2, 1)), measure("c", on_edge(Top, 4, 2))}));
  std::vector<Condition> conditions;
  for (const Edge& edge : geometry.edges) conditions.push_back(edge.condition);
  using enum Condition;
  CHECK(conditions == (std::vector<Condition>{Supply, Insulated, Supply, Insulated, Insulated, Floating, Insulated, Insulated}));
  CHECK_NEAR(length(geometry.edges[1].curve), 0.25, 1e-15);
  CHECK(geometry.edges[5].electrode == 2);
}

TEST(boundaries_are_closed_and_have_the_water_on_the_left) {
  for (const Example& example : examples()) {
    const Geometry geometry = make_geometry(example.model);
    for (std::size_t i = 0; i < geometry.loops.size(); ++i) {
      const Loop& loop = geometry.loops[i];
      std::vector<Curve> chain;
      for (int j = 0; j < loop.count; ++j) {
        const Edge &edge = geometry.edges[loop.first + j], &next = geometry.edges[loop.first + (j + 1) % loop.count];
        CHECK_NEAR(std::abs(edge.curve.b - next.curve.a), 0, 1e-15);
        chain.push_back(edge.curve);
        const Complex left = point_at(edge.curve, 0.4) + 1e-4 * Complex(0, 1) * tangent_at(edge.curve, 0.4);
        CHECK(locate(geometry, left).place == (Place{Place::Kind::Region, 0}));
      }
      CHECK((signed_area(chain) > 0) == (i == 0));
    }
  }
}

TEST(kinds_of_bodies) {
  const Geometry geometry = make_geometry(examples()[8].model);  // "everything"
  CHECK(geometry.conductivity == (std::vector<double>{1, 8}));
  CHECK(geometry.loops.size() == 3);
  CHECK(geometry.loops[1].inside == Loop::Inside::Electrode && geometry.loops[1].index == 3);
  CHECK(geometry.loops[2].inside == Loop::Inside::Region && geometry.loops[2].index == 1);
  CHECK(geometry.circles.size() == 2);
  CHECK(geometry.circles[0].condition == Condition::Interface && geometry.circles[0].conductivity == 0.2);
  CHECK(geometry.circles[1].condition == Condition::Insulated);
}

TEST(places) {
  const Model model = examples()[8].model;
  const Geometry geometry = make_geometry(model);
  const auto place = [&](double x, double y) { return locate(geometry, geometry.to_scaled({x, y})); };
  using Kind = Place::Kind;
  CHECK((place(-4, -2).place == Place{Kind::Region, 0}));
  CHECK((place(-2, 0.5).place == Place{Kind::Region, 1}));
  CHECK((place(1.5, -1).place == Place{Kind::Electrode, 3}));
  CHECK((place(3, 0.8).place == Place{Kind::Circle, 0}));
  CHECK(!place(0.3, 1.4).place.has_voltage());  // insulated
  CHECK(!place(5.1, 0).place.has_voltage());
  CHECK(!place(0, 0).on_boundary);
  CHECK(place(5, 0).on_boundary && (place(5, 0).place == Place{Kind::Region, 0}));
  CHECK(place(0.3, 0.9).on_boundary && (place(0.3, 0.9).place == Place{Kind::Region, 0}));  // wall of the insulated circle
  CHECK(place(3, 1.5).on_boundary && place(3, 1.5).place.has_voltage());
}
