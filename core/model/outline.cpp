#include "core/model/outline.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace thbem {
namespace {

double radians(double degrees) { return degrees * pi / 180; }

std::vector<Curve> box(Complex center, double width, double height, double angle) {
  const Complex turn = std::polar(1.0, radians(angle));
  const Complex half(width / 2, height / 2);
  return closed_polygon({center - turn * half, center + turn * std::conj(half), center + turn * half, center - turn * std::conj(half)});
}

/// Angle from start to end counterclockwise, more than 0 and at most 360 degrees.
double sweep_degrees(const ArcShape& arc) {
  const double sweep = std::fmod(arc.end - arc.start, 360.0);
  return sweep > 0 ? sweep : sweep + 360;
}

struct Translate {
  double minimum_radius;

  Outline operator()(const PointShape& s) const { return {{}, {s.position, minimum_radius}}; }
  Outline operator()(const CircleShape& s) const { return {{}, {s.center, s.radius}}; }
  Outline operator()(const RodShape& s) const { return {box(s.center, s.length, s.thickness, s.angle), {}}; }
  Outline operator()(const RectangleShape& s) const { return {box(s.center, s.width, s.height, s.angle), {}}; }

  Outline operator()(const ArcShape& s) const {
    const double start = radians(s.start), end = start + radians(sweep_degrees(s));
    const Curve outer = make_arc(s.center, s.radius + s.thickness / 2, start, end);
    const Curve inner = make_arc(s.center, s.radius - s.thickness / 2, end, start);
    return {{outer, make_line(outer.b, inner.a), inner, make_line(inner.b, outer.a)}, {}};
  }

  Outline operator()(const PolygonShape& s) const {
    std::vector<Curve> curves = closed_polygon(s.points);
    if (signed_area(curves) < 0) curves = closed_polygon({s.points.rbegin(), s.points.rend()});
    return {curves, {}};
  }
};

}  // namespace

Outline outline(const Shape& shape, double minimum_radius) { return std::visit(Translate{minimum_radius}, shape); }

std::vector<Curve> closed_polygon(const std::vector<Complex>& points) {
  std::vector<Curve> curves;
  for (std::size_t i = 0; i < points.size(); ++i) curves.push_back(make_line(points[i], points[(i + 1) % points.size()]));
  return curves;
}

bool is_inside(const Outline& body, Complex P) {
  return body.is_circle() ? std::abs(P - body.circle.center) < body.circle.radius : is_inside(body.curves, P);
}

Complex any_point(const Outline& body) {
  return body.is_circle() ? body.circle.center + body.circle.radius : body.curves.front().a;
}

double distance(const Curve& curve, const Outline& body) {
  if (body.is_circle()) return distance(curve, body.circle);
  double smallest = std::numeric_limits<double>::infinity();
  for (const Curve& other : body.curves) smallest = std::min(smallest, distance(curve, other));
  return smallest;
}

double distance(const Outline& first, const Outline& second) {
  if (first.is_circle() && second.is_circle()) return distance(first.circle, second.circle);
  if (first.is_circle()) return distance(second, first);
  double smallest = std::numeric_limits<double>::infinity();
  for (const Curve& curve : first.curves) smallest = std::min(smallest, distance(curve, second));
  return smallest;
}

}  // namespace thbem
