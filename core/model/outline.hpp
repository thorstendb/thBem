// Translates every shape into its outline of lines, arcs or a circle. A new shape only needs an entry
// here, everything behind it stays the same. Section "Rechengeometrie" of the specification.
#pragma once

#include <vector>

#include "core/model/curve.hpp"
#include "core/model/model.hpp"

namespace thbem {

/// Either a closed chain of curves, counterclockwise, or a circle (then `curves` is empty).
struct Outline {
  std::vector<Curve> curves;
  Circle circle;

  bool is_circle() const { return curves.empty(); }
};

/// `minimum_radius` is the radius of a point electrode.
Outline outline(const Shape& shape, double minimum_radius);

std::vector<Curve> closed_polygon(const std::vector<Complex>& points);

bool is_inside(const Outline& body, Complex P);
/// A point on the outline.
Complex any_point(const Outline& body);
double distance(const Outline& first, const Outline& second);
double distance(const Curve& curve, const Outline& body);

}  // namespace thbem
