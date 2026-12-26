// Helpers for tests of equipotential and field lines.
#pragma once

#include <algorithm>
#include <limits>

#include "core/evaluation/line.hpp"

namespace thbem::test {

/// Point of the Bézier curve that starts at path[i], t from 0 to 1.
inline Complex point_on_piece(const Path& path, std::size_t i, double t) {
  const double s = 1 - t;
  return s * s * s * path[i] + 3 * s * s * t * path[i + 1] + 3 * s * t * t * path[i + 2] + t * t * t * path[i + 3];
}

/// Angle in radians by which the direction changes at the point path[i] between two pieces.
inline double bend_at(const Path& path, std::size_t i) {
  const Complex before = path[i] - path[i - 1], after = path[i + 1] - path[i];
  if (std::abs(before) == 0 || std::abs(after) == 0) return 0;
  return std::abs(std::arg(after / before));
}

inline double distance_to_boundary(const Geometry& geometry, Complex P) {
  double nearest = std::numeric_limits<double>::infinity();
  for (const Edge& edge : geometry.edges) nearest = std::min(nearest, distance(P, edge.curve));
  for (const CircleEdge& edge : geometry.circles) nearest = std::min(nearest, std::abs(std::abs(P - edge.circle.center) - edge.circle.radius));
  return nearest;
}

}  // namespace thbem::test
