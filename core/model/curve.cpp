#include "core/model/curve.hpp"

#include <algorithm>
#include <cmath>

namespace thbem {
namespace {

double radius_of(const Curve& arc) { return std::abs(arc.a - arc.center); }

/// Fraction of the arc at which the direction from the center to P points; outside [0, 1] if P is beside the arc.
double arc_fraction(const Curve& arc, Complex P) {
  double angle = std::arg((P - arc.center) / (arc.a - arc.center));  // -pi … pi
  const double tolerance = 1e-12;
  if (arc.sweep > 0 && angle < -tolerance) angle += 2 * pi;
  if (arc.sweep < 0 && angle > tolerance) angle -= 2 * pi;
  return angle / arc.sweep;
}

bool within_arc(const Curve& arc, Complex P) {
  const double fraction = arc_fraction(arc, P);
  return fraction >= -1e-12 && fraction <= 1 + 1e-12;
}

/// Points in which the infinite line P + t d meets the circle, as values of t.
std::vector<double> line_and_circle(Complex P, Complex d, Complex center, double radius) {
  const double a = std::norm(d), b = dot(P - center, d), c = std::norm(P - center) - radius * radius;
  const double root = b * b - a * c;
  if (root < 0 || a == 0) return {};
  return {(-b - std::sqrt(root)) / a, (-b + std::sqrt(root)) / a};
}

}  // namespace

Curve make_line(Complex a, Complex b) { return {a, b}; }

Curve make_arc(Complex center, double radius, double start_angle, double end_angle) {
  return {center + std::polar(radius, start_angle), center + std::polar(radius, end_angle), center, end_angle - start_angle};
}

Curve reversed(const Curve& curve) { return {curve.b, curve.a, curve.center, -curve.sweep}; }

Curve part(const Curve& curve, double from, double to) {
  return {point_at(curve, from), point_at(curve, to), curve.center, curve.sweep * (to - from)};
}

Curve transformed(const Curve& curve, Complex origin, double factor) {
  const auto move = [&](Complex P) { return (P - origin) * factor; };
  return {move(curve.a), move(curve.b), curve.is_arc() ? move(curve.center) : 0, curve.sweep};
}

double length(const Curve& curve) {
  return curve.is_arc() ? std::abs(curve.sweep) * radius_of(curve) : std::abs(curve.b - curve.a);
}

Complex point_at(const Curve& curve, double fraction) {
  if (fraction == 0) return curve.a;
  if (fraction == 1) return curve.b;
  if (curve.is_arc()) return curve.center + (curve.a - curve.center) * std::polar(1.0, curve.sweep * fraction);
  return curve.a + fraction * (curve.b - curve.a);
}

Complex tangent_at(const Curve& curve, double fraction) {
  if (!curve.is_arc()) return (curve.b - curve.a) / std::abs(curve.b - curve.a);
  const Complex outwards = (point_at(curve, fraction) - curve.center) / radius_of(curve);
  return outwards * Complex(0, curve.sweep > 0 ? 1 : -1);
}

double nearest_fraction(const Curve& curve, Complex P) {
  if (curve.is_arc()) {
    if (P != curve.center && within_arc(curve, P)) return std::clamp(arc_fraction(curve, P), 0.0, 1.0);
    return std::abs(P - curve.a) <= std::abs(P - curve.b) ? 0 : 1;
  }
  const Complex d = curve.b - curve.a;
  return std::clamp(dot(P - curve.a, d) / std::norm(d), 0.0, 1.0);
}

double distance(Complex P, const Curve& curve) {
  if (curve.is_arc() && P != curve.center && within_arc(curve, P)) return std::abs(std::abs(P - curve.center) - radius_of(curve));
  return std::abs(P - point_at(curve, nearest_fraction(curve, P)));
}

std::vector<Complex> intersections(const Curve& first, const Curve& second) {
  std::vector<Complex> points;
  if (!first.is_arc() && !second.is_arc()) {
    const Complex d1 = first.b - first.a, d2 = second.b - second.a;
    const double denominator = cross(d1, d2);
    if (std::abs(denominator) <= 1e-14 * std::abs(d1) * std::abs(d2)) return {};  // parallel
    const double t1 = cross(second.a - first.a, d2) / denominator, t2 = cross(second.a - first.a, d1) / denominator;
    if (t1 >= 0 && t1 <= 1 && t2 >= 0 && t2 <= 1) points.push_back(first.a + t1 * d1);
  } else if (first.is_arc() && !second.is_arc()) {
    return intersections(second, first);
  } else if (!first.is_arc()) {
    const Complex d = first.b - first.a;
    for (double t : line_and_circle(first.a, d, second.center, radius_of(second)))
      if (t >= 0 && t <= 1 && within_arc(second, first.a + t * d)) points.push_back(first.a + t * d);
  } else {
    const Complex d = second.center - first.center;
    const double r1 = radius_of(first), r2 = radius_of(second), gap = std::abs(d);
    if (gap == 0) return {};
    const double along = (gap * gap + r1 * r1 - r2 * r2) / (2 * gap), across_squared = r1 * r1 - along * along;
    if (across_squared < 0) return {};
    for (double across : {std::sqrt(across_squared), -std::sqrt(across_squared)}) {
      const Complex P = first.center + d / gap * Complex(along, across);
      if (within_arc(first, P) && within_arc(second, P)) points.push_back(P);
    }
  }
  return points;
}

double distance(const Curve& first, const Curve& second) {
  if (!intersections(first, second).empty()) return 0;
  double smallest = std::min({distance(first.a, second), distance(first.b, second), distance(second.a, first), distance(second.b, first)});
  // Without an intersection the closest points are ends, or they lie on the line through a center.
  const auto try_point = [&](Complex P, const Curve& own, const Curve& other) {
    if (distance(P, own) < 1e-12 * (1 + std::abs(P))) smallest = std::min(smallest, distance(P, other));
  };
  const auto try_center = [&](const Curve& arc, const Curve& other) {
    if (!arc.is_arc()) return;
    const Complex nearest = point_at(other, nearest_fraction(other, arc.center));
    try_point(nearest, other, arc);
    if (!other.is_arc() || other.center == arc.center) return;
    const Complex direction = (other.center - arc.center) / std::abs(other.center - arc.center);
    for (double sign : {1.0, -1.0}) try_point(arc.center + sign * radius_of(arc) * direction, arc, other);
  };
  try_center(first, second);
  try_center(second, first);
  return smallest;
}

double distance(const Curve& curve, const Circle& circle) {
  // On the curve the distance from the center takes all values between its smallest and its largest one.
  const double nearest = distance(circle.center, curve);
  double farthest = std::max(std::abs(curve.a - circle.center), std::abs(curve.b - circle.center));
  if (curve.is_arc() && curve.center != circle.center) {
    const Complex away = (curve.center - circle.center) / std::abs(curve.center - circle.center);
    const Complex P = curve.center + radius_of(curve) * away;
    if (within_arc(curve, P)) farthest = std::max(farthest, std::abs(P - circle.center));
  }
  if (nearest > circle.radius) return nearest - circle.radius;
  if (farthest < circle.radius) return circle.radius - farthest;
  return 0;
}

double distance(const Circle& first, const Circle& second) {
  const double centers = std::abs(first.center - second.center);
  if (centers > first.radius + second.radius) return centers - first.radius - second.radius;
  return std::max(0.0, std::abs(first.radius - second.radius) - centers);
}

std::optional<double> ray_hit(Complex P, Complex direction, const Circle& circle) {
  for (double t : line_and_circle(P, direction, circle.center, circle.radius))
    if (t >= 0) return t;
  return std::nullopt;
}

std::optional<double> ray_hit(Complex P, Complex direction, const Curve& curve) {
  if (curve.is_arc()) {
    for (double t : line_and_circle(P, direction, curve.center, radius_of(curve)))
      if (t >= 0 && within_arc(curve, P + t * direction)) return t;
    return std::nullopt;
  }
  const Complex d = curve.b - curve.a;
  const double denominator = cross(direction, d);
  if (denominator == 0) return std::nullopt;
  const double t = cross(curve.a - P, d) / denominator, along = cross(curve.a - P, direction) / denominator;
  if (t < 0 || along < 0 || along > 1) return std::nullopt;
  return t;
}

bool ray_crosses(const Curve& curve, Complex P) {
  // One sign decides everything, so that the parts agree even if P lies exactly on the chord.
  const bool left_of_chord = cross(curve.b - curve.a, P - curve.a) > 0;
  const bool upwards = curve.b.imag() > curve.a.imag();
  const bool at_height = (curve.a.imag() > P.imag()) != (curve.b.imag() > P.imag());
  bool crosses = at_height && left_of_chord == upwards;
  // An arc crosses once more or once less than its chord if P lies between the two.
  if (curve.is_arc() && std::norm(P - curve.center) < std::norm(curve.a - curve.center) && left_of_chord != (curve.sweep > 0)) crosses = !crosses;
  return crosses;
}

bool is_inside(const std::vector<Curve>& closed_chain, Complex P) {
  bool inside = false;
  for (const Curve& curve : closed_chain) inside ^= ray_crosses(curve, P);
  return inside;
}

double signed_area(const std::vector<Curve>& closed_chain) {
  double area = 0;
  for (const Curve& curve : closed_chain) {
    area += cross(curve.a, curve.b) / 2;
    if (curve.is_arc()) area += std::norm(curve.a - curve.center) * (curve.sweep - std::sin(curve.sweep)) / 2;
  }
  return area;
}

}  // namespace thbem
