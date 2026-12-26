#include "core/evaluation/line.hpp"

#include <cmath>

namespace thbem {

void add_piece(Path& path, Complex start_direction, Complex end, Complex end_direction) {
  const Complex start = path.back();
  const double third = std::abs(end - start) / 3;
  path.push_back(start + third * start_direction);
  path.push_back(end - third * end_direction);
  path.push_back(end);
}

std::optional<Complex> boundary_ahead(const Geometry& geometry, Complex P, Complex direction, double limit) {
  double nearest = limit;
  bool found = false;
  const auto consider = [&](std::optional<double> hit) {
    if (hit && *hit <= nearest) nearest = *hit, found = true;
  };
  for (const Edge& edge : geometry.edges) consider(ray_hit(P, direction, edge.curve));
  for (const CircleEdge& edge : geometry.circles) consider(ray_hit(P, direction, edge.circle));
  if (!found) return std::nullopt;
  return P + nearest * direction;
}

}  // namespace thbem
