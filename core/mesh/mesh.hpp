// Divides every edge into panels and chooses the number of waves for every circle.
// Section "Vernetzung" of the specification.
#pragma once

#include <vector>

#include "core/formulas/panel.hpp"
#include "core/geometry/geometry.hpp"

namespace thbem {

struct Panel {
  PanelShape shape;  // s is seen from the water
  int edge = 0;
};

struct Mesh {
  int p = 0;                  // polynomials per panel
  GaussRule gauss;            // collocation points of every panel
  std::vector<Panel> panels;  // in the order of the edges
  std::vector<int> waves;     // M for every circle
};

/// Throws Error "too_fine" if there would be more unknowns than settings::maximum_unknowns.
/// A smaller `length_per_distance` gives shorter panels; the tests use this for reference values.
Mesh make_mesh(const Geometry& geometry, int p = settings::polynomials, double length_per_distance = settings::panel_length_per_distance);

}  // namespace thbem
