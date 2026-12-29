#include "core/model/body_checks.hpp"

#include <algorithm>
#include <cmath>

#include "core/error.hpp"
#include "core/settings.hpp"

namespace thbem {

std::string quoted(const std::string& id) { return "\"" + id + "\""; }

void BodyChecks::set_area(const std::vector<Complex>& corners) {
  check_polygon(area_, corners);
  walls_ = closed_polygon(corners);
  if (signed_area(walls_) <= 0) throw Error("clockwise", "The corners of the " + area_ + " must be listed counterclockwise.", {area_});
  size_ = bounds(PolygonTrough{corners}).longer_side();
}

// --- Single objects ---

void BodyChecks::check_numbers(const std::string& id, std::initializer_list<double> numbers) const {
  for (double number : numbers)
    if (!std::isfinite(number)) throw Error("invalid_value", quoted(id) + " contains an invalid number.", {id});
}

void BodyChecks::check_new_id(const std::string& id) {
  if (id.empty()) throw Error("invalid_value", "Every object needs an id.");
  if (!ids_.insert(id).second) throw Error("duplicate_id", "The id " + quoted(id) + " is used twice.", {id});
}

void BodyChecks::at_least(const std::string& id, const char* what, double value, double part_of_size) const {
  if (value >= part_of_size * size_ * (1 - 1e-9)) return;
  throw Error("too_small", "The " + std::string(what) + " of " + quoted(id) + " must be at least 1/" +
              std::to_string(std::lround(1 / part_of_size)) + " of the longer side of the " + area_ + ".", {id});
}

void BodyChecks::check_polygon(const std::string& id, const std::vector<Complex>& points) const {
  if (points.size() < 3) throw Error("invalid_value", quoted(id) + " needs at least three corners.", {id});
  for (Complex P : points) check_numbers(id, {P.real(), P.imag()});
  const std::vector<Curve> curves = closed_polygon(points);
  double largest = 0;
  for (const Curve& curve : curves) largest = std::max(largest, length(curve));
  for (const Curve& curve : curves)
    if (length(curve) <= settings::same_point * largest) throw Error("invalid_value", quoted(id) + " has two corners in the same place.", {id});
  for (std::size_t i = 0; i < curves.size(); ++i) {
    const Curve& next = curves[(i + 1) % curves.size()];
    const Complex bend = tangent_at(next, 0) / tangent_at(curves[i], 1);
    if (std::abs(std::abs(std::arg(bend)) - pi) < 1e-6) throw Error("self_intersection", "The outline of " + quoted(id) + " runs back on itself.", {id});
    for (std::size_t j = i + 1; j < curves.size(); ++j) {
      const bool neighbours = j == i + 1 || (i == 0 && j + 1 == curves.size());
      if (!neighbours && distance(curves[i], curves[j]) <= settings::same_point * largest)
        throw Error("self_intersection", "The outline of " + quoted(id) + " crosses or touches itself.", {id});
    }
  }
}

void BodyChecks::check_shape(const std::string& id, const Shape& shape) const {
  if (const auto* point = std::get_if<PointShape>(&shape)) {
    check_numbers(id, {point->position.real(), point->position.imag()});
  } else if (const auto* circle = std::get_if<CircleShape>(&shape)) {
    check_numbers(id, {circle->center.real(), circle->center.imag(), circle->radius});
    at_least(id, "radius", circle->radius, settings::minimum_radius);
  } else if (const auto* rod = std::get_if<RodShape>(&shape)) {
    check_numbers(id, {rod->center.real(), rod->center.imag(), rod->length, rod->thickness, rod->angle});
    at_least(id, "length", rod->length, settings::minimum_thickness);
    at_least(id, "thickness", rod->thickness, settings::minimum_thickness);
  } else if (const auto* rectangle = std::get_if<RectangleShape>(&shape)) {
    check_numbers(id, {rectangle->center.real(), rectangle->center.imag(), rectangle->width, rectangle->height, rectangle->angle});
    at_least(id, "width", rectangle->width, settings::minimum_thickness);
    at_least(id, "height", rectangle->height, settings::minimum_thickness);
  } else if (const auto* arc = std::get_if<ArcShape>(&shape)) {
    check_arc(id, *arc);
  } else if (const auto* polygon = std::get_if<PolygonShape>(&shape)) {
    check_polygon(id, polygon->points);
  }
}

void BodyChecks::check_arc(const std::string& id, const ArcShape& arc) const {
  check_numbers(id, {arc.center.real(), arc.center.imag(), arc.radius, arc.thickness, arc.start, arc.end});
  at_least(id, "thickness", arc.thickness, settings::minimum_thickness);
  at_least(id, "inner radius", arc.radius - arc.thickness / 2, settings::minimum_radius);
  const std::vector<Curve> curves = outline(arc, 0).curves;
  at_least(id, "length", length(curves[2]), settings::minimum_radius);
  if (std::abs(curves[0].sweep) > 1.5 * pi && distance(curves[1], curves[3]) < settings::minimum_gap * size_)
    throw Error("too_close", "The ends of " + quoted(id) + " are too close to each other.", {id});
}

// --- Bodies and their surroundings ---

void BodyChecks::check_gap(double gap, const std::vector<std::string>& ids) const {
  if (gap >= settings::minimum_gap * size_ * (1 - 1e-9)) return;
  const std::string other = ids.size() > 1 ? quoted(ids[1]) : "the wall of the " + area_;
  throw Error("too_close", quoted(ids[0]) + " and " + other + " must be at least 1/500 of the longer side of the " + area_ + " apart.", ids);
}

double BodyChecks::check_inside(const Body& body) const {
  double gap = size_;
  for (const Curve& wall : walls_) gap = std::min(gap, distance(wall, body.outline));
  if (gap == 0 || !is_inside(walls_, any_point(body.outline))) throw Error("outside", quoted(body.id) + " extends beyond the " + area_ + ".", {body.id});
  return gap;
}

void BodyChecks::check_apart(const Body& first, const Body& second) const {
  const double gap = distance(first.outline, second.outline);
  if (gap == 0 || is_inside(first.outline, any_point(second.outline)) || is_inside(second.outline, any_point(first.outline))) fail_overlap(first.id, second.id);
  check_gap(gap, {first.id, second.id});
}

void BodyChecks::check_point_inside(const std::string& id, Complex P) const {
  check_numbers(id, {P.real(), P.imag()});
  if (is_inside(walls_, P)) return;
  double gap = size_;
  for (const Curve& wall : walls_) gap = std::min(gap, distance(P, wall));
  if (gap > settings::probe_tolerance * size_) throw Error("outside", quoted(id) + " is outside the " + area_ + ".", {id});
}

void BodyChecks::fail_overlap(const std::string& first, const std::string& second) const {
  throw Error("overlap", quoted(first) + " and " + quoted(second) + " overlap or touch.", {first, second});
}

}  // namespace thbem
