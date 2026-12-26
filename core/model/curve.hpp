// Straight lines, arcs and circles: points, tangents, distances and intersections. All outlines,
// boundaries and edges consist of these. Section "Rechengeometrie" of the specification.
#pragma once

#include <optional>
#include <vector>

#include "core/numbers.hpp"

namespace thbem {

/// Straight line or arc that runs from a to b.
struct Curve {
  Complex a, b;
  Complex center = 0;  // only for arcs
  double sweep = 0;    // angle of an arc in radians, positive counterclockwise; 0 for a straight line

  bool is_arc() const { return sweep != 0; }
};

struct Circle {
  Complex center;
  double radius = 0;
};

Curve make_line(Complex a, Complex b);
Curve make_arc(Complex center, double radius, double start_angle, double end_angle);

Curve reversed(const Curve& curve);
/// Part of the curve between two fractions of its length.
Curve part(const Curve& curve, double from, double to);
/// The curve after P -> (P - origin) * factor.
Curve transformed(const Curve& curve, Complex origin, double factor);

double length(const Curve& curve);
Complex point_at(const Curve& curve, double fraction);
/// Direction in which the curve runs, with length 1.
Complex tangent_at(const Curve& curve, double fraction);
/// Fraction of the length at which the curve is closest to P.
double nearest_fraction(const Curve& curve, Complex P);

/// Smallest distances. They are 0 if the curves meet.
double distance(Complex P, const Curve& curve);
double distance(const Curve& first, const Curve& second);
double distance(const Curve& curve, const Circle& circle);
double distance(const Circle& first, const Circle& second);

/// Points in which two curves cross. Curves that lie on top of each other give none.
std::vector<Complex> intersections(const Curve& first, const Curve& second);

/// Distance from P to the first intersection of the ray in the given direction (length 1), if there is one.
std::optional<double> ray_hit(Complex P, Complex direction, const Curve& curve);
std::optional<double> ray_hit(Complex P, Complex direction, const Circle& circle);

/// Whether P lies inside a closed chain of curves.
bool is_inside(const std::vector<Curve>& closed_chain, Complex P);
/// One step of is_inside: whether the ray from P to the right crosses the curve an odd number of times.
bool ray_crosses(const Curve& curve, Complex P);

/// Area inside a closed chain, positive if it runs counterclockwise.
double signed_area(const std::vector<Curve>& closed_chain);

}  // namespace thbem
