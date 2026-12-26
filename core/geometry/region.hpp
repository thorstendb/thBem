// Tells where a point lies: in the water, in an obstacle, in an electrode or in nothing at all.
// Section "Rechengeometrie" of the specification.
#pragma once

#include "core/geometry/geometry.hpp"

namespace thbem {

struct Place {
  enum class Kind {
    Nowhere,    // outside the trough or in an insulating body: there is no voltage
    Region,     // index is the region, 0 is the water
    Circle,     // inside a conducting circle; index in Geometry::circles
    Electrode,  // index in the model
  };
  Kind kind = Kind::Nowhere;
  int index = -1;

  bool has_voltage() const { return kind != Kind::Nowhere; }
  bool operator==(const Place&) const = default;
};

struct Location {
  Place place;
  bool on_boundary = false;  // closer than settings::on_boundary to an edge or circle
};

/// P in scaled lengths.
Location locate(const Geometry& geometry, Complex P);

}  // namespace thbem
