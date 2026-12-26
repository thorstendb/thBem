// Voltage and its gradient at any point, from voltage and flux on the boundary.
// Section "Spannung und Feld an einem Punkt" of the specification. All lengths are scaled.
#pragma once

#include <vector>

#include "core/formulas/far_field.hpp"
#include "core/geometry/region.hpp"
#include "core/solver/equations.hpp"

namespace thbem {

struct FieldPoint {
  Place place;
  double voltage = 0;    // nan where there is no voltage
  Complex gradient = 0;  // the electric field is -gradient
};

class Potential {
 public:
  /// `geometry` and `mesh` must live as long as the potential.
  Potential(const Geometry& geometry, const Mesh& mesh, BoundaryValues values);

  FieldPoint at(Complex P) const;

  /// Voltage for a probe, which may also sit on a wall or miss it by settings::probe_tolerance.
  double at_probe(Complex P) const;

  const Geometry& geometry() const { return geometry_; }
  const Mesh& mesh() const { return mesh_; }
  const BoundaryValues& boundary() const { return values_; }

 private:
  /// A panel as seen from one region.
  struct Source {
    PanelShape shape;
    RealRow u{}, q{};
    FarSeries far;
  };

  VoltageAndGradient sum(int region, Complex P) const;
  Complex moved_off_boundary(Complex P, Place place) const;
  double voltage_on_edge(int edge, Complex P) const;

  const Geometry& geometry_;
  const Mesh& mesh_;
  BoundaryValues values_;
  std::vector<std::vector<Source>> sources_;  // per region
};

}  // namespace thbem
