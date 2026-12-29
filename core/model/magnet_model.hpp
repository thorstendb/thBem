// The model of the magnetic field: magnets, wires, iron and probes in a window, exactly what the user
// edits. Lengths are in cm. Section "Objekte im Magnetfeld" of the specification.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "core/model/model.hpp"

namespace thbem {

struct Magnet {
  std::string id;
  Shape shape;
  double remanence = 0;  // in tesla
  double direction = 0;  // from S to N in degrees, relative to the angle of the shape; not used for arcs
};

/// Iron and everything else that changes the field without being magnetic itself.
struct MagnetObstacle {
  std::string id;
  Shape shape;
  double permeability = 1;  // relative to air; 0 is a superconductor
};

/// A wire at right angles to the plane.
struct Wire {
  std::string id;
  Complex position;
  double radius = 0;
  double current = 0;  // in ampere, positive towards the viewer
};

struct FieldProbe {
  std::string id;
  Complex position;
};

struct MagnetModel {
  RectangleTrough window;  // the part of the plane that is shown
  std::vector<Magnet> magnets;
  std::vector<MagnetObstacle> obstacles;
  std::vector<Wire> wires;
  std::vector<FieldProbe> probes;
  std::optional<int> lines;  // approximate number of field lines
};

/// Angle of a shape in degrees, 0 for shapes without one.
double angle_of(const Shape& shape);

/// A bar magnet in front of a block of iron.
MagnetModel start_magnets();

}  // namespace thbem
