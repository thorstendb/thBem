// What equipotential and field lines have in common: smooth curves through calculated points, and the
// last step to the boundary. Sections "Äquipotentiallinien" and "Feldlinien" of the specification.
#pragma once

#include <optional>
#include <vector>

#include "core/geometry/geometry.hpp"

namespace thbem {

/// Connected Bézier curves of third degree: the start, then two control points and an end per piece.
using Path = std::vector<Complex>;

/// Continues the path to `end` with the given directions (length 1) at both ends of the new piece.
void add_piece(Path& path, Complex start_direction, Complex end, Complex end_direction);

/// First point of any boundary on the ray from P, if it is not farther away than `limit`.
std::optional<Complex> boundary_ahead(const Geometry& geometry, Complex P, Complex direction, double limit);

}  // namespace thbem
