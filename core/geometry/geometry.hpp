// Turns the model into what is calculated: regions and closed boundaries of lines, arcs and circles,
// each with a boundary condition. All lengths are divided by the longer side of the trough here.
// Sections "Rechengeometrie" and "Skalierung" of the specification.
//
// The magnetic field uses the same geometry. There, voltage means the vector potential A, conductivity
// means 1 / permeability, the water is air and the trough is the window. Section "Magnetfeld".
#pragma once

#include <vector>

#include "core/model/curve.hpp"
#include "core/model/magnet_model.hpp"
#include "core/model/model.hpp"

namespace thbem {

enum class Condition {
  Insulated,  // no current through the boundary
  Supply,     // given voltage
  Floating,   // measuring electrode with a size: the same unknown voltage everywhere
  Interface,  // border between the water and an obstacle
  Magnet,     // edge of a magnet: a known current runs along it, there is air on both sides
  Wire,       // circle with a known current through its area
  Window,     // no boundary at all, only the drawing ends here
};

/// Remanence of a magnet at every point: the same everywhere, or along circles around a center.
struct Magnetization {
  Complex uniform = 0;
  Complex center = 0;
  double circular = 0;  // remanence times distance from the center

  Complex at(Complex P) const {
    if (circular == 0) return uniform;
    const Complex distance = P - center;
    return uniform + circular * Complex(0, 1) * distance / std::norm(distance);
  }
};

/// Line or arc with exactly one condition. The water is always on the left.
struct Edge {
  Curve curve;
  Condition condition = Condition::Insulated;
  int electrode = -1;   // index in the model for Supply and Floating
  double voltage = 0;   // for Supply
  int region = -1;      // region on the right for Interface
  int magnet = -1;      // index in Geometry::magnets for Magnet
};

/// A whole circle in the water.
struct CircleEdge {
  Circle circle;
  Condition condition = Condition::Insulated;
  int electrode = -1;
  double voltage = 0;
  double conductivity = 0;  // of the obstacle for Interface
  double current = 0;       // for Wire
};

/// Closed chain of the edges first … first + count - 1.
struct Loop {
  enum class Inside { Water, Electrode, Region, Nothing };  // the inside of a magnet counts as Water

  int first = 0, count = 0;
  Inside inside = Inside::Nothing;
  int index = -1;     // of the electrode or region inside
  Complex low, high;  // corners of the enclosing rectangle
};

struct Geometry {
  Complex origin;    // center of the trough in the model
  double scale = 1;  // calculated length = model length * scale
  double width = 0, height = 0;  // of the trough, the larger one is 1

  std::vector<double> conductivity;  // of the regions; region 0 is the water
  std::vector<Edge> edges;
  std::vector<Loop> loops;  // the first one is the trough, all others lie inside
  std::vector<CircleEdge> circles;
  std::vector<Magnetization> magnets;

  Complex to_scaled(Complex P) const { return (P - origin) * scale; }
  Complex to_model(Complex P) const { return P / scale + origin; }
};

/// The model must be valid.
Geometry make_geometry(const Model& model);
Geometry make_geometry(const MagnetModel& model);

}  // namespace thbem
