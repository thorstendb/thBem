// Short ways to write down models, and the example models used by several tests.
#pragma once

#include <string>
#include <vector>

#include "core/evaluation/potential.hpp"
#include "core/model/model.hpp"
#include "core/model/validation.hpp"

namespace thbem::test {

enum Side { Bottom = 1, Right = 2, Top = 3, Left = 4 };

inline Electrode supply(std::string id, double voltage, std::variant<EdgePlacement, Shape> place) { return {std::move(id), Role::Supply, voltage, std::move(place)}; }
inline Electrode measure(std::string id, std::variant<EdgePlacement, Shape> place) { return {std::move(id), Role::Measure, {}, std::move(place)}; }
inline EdgePlacement on_edge(int side, double center, double length) { return {side, center, length}; }
inline EdgePlacement full(int side) { return {side, 0, {}}; }

inline Model trough(double width, double height, std::vector<Electrode> electrodes, std::vector<Obstacle> obstacles = {}) {
  Model model;
  model.trough = RectangleTrough{width, height};
  model.electrodes = std::move(electrodes);
  model.obstacles = std::move(obstacles);
  return model;
}

/// Everything from the model to the potential, kept together.
struct Solved {
  Geometry geometry;
  Mesh mesh;
  Potential potential;

  explicit Solved(const Model& model, int p = settings::polynomials, double length_per_distance = settings::panel_length_per_distance)
      : geometry(checked_geometry(model)), mesh(make_mesh(geometry, p, length_per_distance)), potential(geometry, mesh, solve_boundary(geometry, mesh)) {}
  Solved(const Solved&) = delete;

  /// Voltage at a point of the model.
  double voltage(Complex P) const { return potential.at(geometry.to_scaled(P)).voltage; }

 private:
  static Geometry checked_geometry(const Model& model) {
    validate(model);
    return make_geometry(model);
  }
};

struct Example {
  std::string name;
  Model model;
};

/// Different arrangements that together use every kind of object, place and shape.
inline std::vector<Example> examples() {
  const auto shape = [](auto s) { return Shape(s); };
  Model turned = trough(1, 1, {supply("a", 30, full(1)), supply("b", 0, full(3))});
  PolygonTrough square;
  for (int i = 0; i < 4; ++i) square.points.push_back(Complex(20, -7) + std::polar(6.0, pi / 6 + i * pi / 2));
  turned.trough = square;

  Model hexagon = trough(1, 1, {supply("a", 30, on_edge(2, 0.5, 2)), supply("b", 0, full(5)), measure("m", on_edge(4, 0, 1.5))},
                         {{"s", shape(PolygonShape{{{-1, -1}, {1.5, -0.8}, {0.2, 1.3}}}), 4}});
  PolygonTrough six;
  for (int i = 0; i < 6; ++i) six.points.push_back(std::polar(4.5, i * pi / 3));
  hexagon.trough = six;

  return {
      {"start", start_model()},
      {"edge electrodes", trough(10, 6, {supply("a", 30, on_edge(Bottom, 0, 4)), supply("b", 0, on_edge(Top, 0, 4))})},
      {"rod", trough(10, 6, {supply("a", 30, on_edge(Left, -1.5, 2)), supply("b", 0, on_edge(Top, 2.75, 2.5)), measure("m", shape(RodShape{{0.513, -0.407}, 3, 0.2, 20}))})},
      {"edge probe", trough(10, 6, {supply("a", 30, on_edge(Left, -1.5, 2)), supply("b", 0, on_edge(Right, 1, 2)), measure("m", on_edge(Top, 0, 1))})},
      {"circles", trough(10, 6, {supply("a", 30, shape(CircleShape{{-2.513, -1.007}, 0.4})), supply("b", 0, shape(CircleShape{{2.513, 1.207}, 0.4})), measure("m", shape(CircleShape{{0.5, -1}, 0.6}))})},
      {"points", trough(10, 6, {supply("a", 30, shape(PointShape{{-2.513, -1.007}})), supply("b", 0, shape(PointShape{{2.513, 1.207}}))})},
      {"block", trough(9, 9, {supply("a", 15, full(Bottom)), supply("b", -15, full(Top))}, {{"s", shape(RectangleShape{0, 4, 4, 0}), 8}})},
      {"arc", trough(10, 6, {supply("a", 30, full(Bottom)), supply("b", 0, shape(ArcShape{{1, 0.5}, 1.5, 0.2, 20, 200}))})},
      {"everything", trough(10, 6, {supply("a", 30, on_edge(Bottom, -1, 4)), supply("b", 0, on_edge(Top, 2.5, 3)), measure("m", on_edge(Right, -0.5, 1)), measure("n", shape(RodShape{{1.5, -1}, 2, 0.2, -40}))},
                            {{"s", shape(RodShape{{-2, 0.5}, 1.5, 1, 30}), 8}, {"t", shape(CircleShape{{3, 0.8}, 0.7}), 0.2}, {"i", shape(CircleShape{{0.3, 1.4}, 0.5}), 0}})},
      {"turned square", turned},
      {"hexagon", hexagon},
  };
}

/// Points spread over the enclosing rectangle of the trough, in scaled lengths.
inline std::vector<Complex> points_in(const Geometry& geometry, int across = 41) {
  std::vector<Complex> points;
  for (int i = 0; i < across; ++i)
    for (int j = 0; j < across; ++j)
      points.push_back({((i + 0.5) / across - 0.5) * geometry.width, ((j + 0.5) / across - 0.5) * geometry.height});
  return points;
}

}  // namespace thbem::test
