#include "core/geometry/region.hpp"

#include <cmath>

#include "core/settings.hpp"

namespace thbem {
namespace {

constexpr Place water{Place::Kind::Region, 0};

Place place_inside(const Loop& loop) {
  switch (loop.inside) {
    case Loop::Inside::Water: return water;
    case Loop::Inside::Electrode: return {Place::Kind::Electrode, loop.index};
    case Loop::Inside::Region: return {Place::Kind::Region, loop.index};
    default: return {};
  }
}

Place place_inside(const CircleEdge& circle, int index) {
  if (circle.electrode >= 0) return {Place::Kind::Electrode, circle.electrode};
  if (circle.condition == Condition::Interface) return {Place::Kind::Circle, index};
  if (circle.condition == Condition::Wire) return water;  // the field of all others passes through it
  return {};
}

struct Test {
  bool inside = false, on_boundary = false;
};

Test test(const Geometry& geometry, const Loop& loop, Complex P) {
  const double tolerance = settings::on_boundary;
  if (P.real() < loop.low.real() - tolerance || P.real() > loop.high.real() + tolerance ||
      P.imag() < loop.low.imag() - tolerance || P.imag() > loop.high.imag() + tolerance) return {};
  Test result;
  for (int i = loop.first; i < loop.first + loop.count; ++i) {
    result.inside ^= ray_crosses(geometry.edges[i].curve, P);
    result.on_boundary |= distance(P, geometry.edges[i].curve) < tolerance;
  }
  return result;
}

/// Points on the boundary of an insulating body belong to the water.
Location location(Place inside, Test result) {
  if (result.inside && inside.has_voltage()) return {inside, result.on_boundary};
  if (result.on_boundary) return {water, true};
  return {inside, false};
}

}  // namespace

Location locate(const Geometry& geometry, Complex P) {
  for (std::size_t i = 0; i < geometry.circles.size(); ++i) {
    const CircleEdge& circle = geometry.circles[i];
    const double depth = circle.circle.radius - std::abs(P - circle.circle.center);
    const Test result{depth > 0, std::abs(depth) < settings::on_boundary};
    if (result.inside || result.on_boundary) return location(place_inside(circle, static_cast<int>(i)), result);
  }
  for (std::size_t i = 1; i < geometry.loops.size(); ++i) {
    const Test result = test(geometry, geometry.loops[i], P);
    if (result.inside || result.on_boundary) return location(place_inside(geometry.loops[i]), result);
  }
  const Test trough = test(geometry, geometry.loops[0], P);
  if (trough.inside || trough.on_boundary) return {water, trough.on_boundary};
  return {};
}

}  // namespace thbem
