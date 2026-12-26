#include "core/model/model.hpp"

#include <algorithm>

namespace thbem {

std::vector<Complex> corners(const Trough& trough) {
  if (const auto* polygon = std::get_if<PolygonTrough>(&trough)) return polygon->points;
  const auto& rectangle = std::get<RectangleTrough>(trough);
  const Complex half(rectangle.width / 2, rectangle.height / 2);
  return {rectangle.center - half, rectangle.center + std::conj(half), rectangle.center + half, rectangle.center - std::conj(half)};
}

Bounds bounds(const Trough& trough) {
  const std::vector<Complex> points = corners(trough);
  if (points.empty()) return {};
  double left = points[0].real(), right = left, bottom = points[0].imag(), top = bottom;
  for (Complex P : points) {
    left = std::min(left, P.real()), right = std::max(right, P.real());
    bottom = std::min(bottom, P.imag()), top = std::max(top, P.imag());
  }
  return {Complex((left + right) / 2, (bottom + top) / 2), right - left, top - bottom};
}

Interval edge_interval(const Trough& trough, const EdgePlacement& placement) {
  const std::vector<Complex> points = corners(trough);
  const double side_length = std::abs(points[placement.side % points.size()] - points[placement.side - 1]);
  if (!placement.length) return {0, side_length};
  // The top of a rectangle runs to the left and its left side runs downwards.
  const bool backwards = std::holds_alternative<RectangleTrough>(trough) && placement.side >= 3;
  const double middle = side_length / 2 + (backwards ? -placement.center : placement.center);
  return {middle - *placement.length / 2, middle + *placement.length / 2};
}

const PointShape* Electrode::probe() const {
  const Shape* shape = free_shape();
  return shape && role == Role::Measure ? std::get_if<PointShape>(shape) : nullptr;
}

Model start_model() {
  Model model;
  model.trough = RectangleTrough{10, 6};
  model.electrodes = {
      {"bottom", Role::Supply, 30, EdgePlacement{1, 0, {}}},
      {"top", Role::Supply, 0, EdgePlacement{3, 0, {}}},
      {"reference", Role::Measure, std::nullopt, Shape(PointShape{Complex(0, 3)})},
      {"probe", Role::Measure, std::nullopt, Shape(PointShape{0})},
  };
  model.reference = "reference";
  return model;
}

}  // namespace thbem
