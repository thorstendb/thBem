// Steps that the geometry of the trough and that of the magnetic field have in common: scaling, closed
// loops of edges and circles. Sections "Rechengeometrie" and "Skalierung" of the specification.
#pragma once

#include "core/geometry/geometry.hpp"
#include "core/model/outline.hpp"

namespace thbem {

class GeometryBuilder {
 protected:
  /// `area` becomes a rectangle around 0 whose longer side is 1.
  explicit GeometryBuilder(const Bounds& area);

  /// Adds a curve of the model with the properties of `kind`.
  void add_edge(Edge kind, const Curve& curve);
  /// Makes a loop of all edges since `first`.
  void close_loop(int first, Loop::Inside inside, int index);
  /// The outline runs counterclockwise around the body, so the water is on the left of the reversed outline.
  void add_body(const std::vector<Curve>& outline, const Edge& kind, Loop::Inside inside, int index);
  void add_circle(const Circle& circle, const Edge& kind, double conductivity);

  Geometry geometry_;
};

}  // namespace thbem
