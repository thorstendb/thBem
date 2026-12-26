// The model: trough, electrodes and obstacles with their measures, exactly what the user edits.
// Section "Modell" of the specification.
#pragma once

#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "core/numbers.hpp"

namespace thbem {

// --- Shapes. Angles are in degrees, counterclockwise, 0 points to the right. ---

struct PointShape {
  Complex position;
};
struct CircleShape {
  Complex center;
  double radius = 0;
};
struct RodShape {
  Complex center;
  double length = 0, thickness = 0, angle = 0;
};
struct RectangleShape {
  Complex center;
  double width = 0, height = 0, angle = 0;
};
struct ArcShape {
  Complex center;
  double radius = 0;  // of the center line
  double thickness = 0, start = 0, end = 0;
};
struct PolygonShape {
  std::vector<Complex> points;
};
using Shape = std::variant<PointShape, CircleShape, RodShape, RectangleShape, ArcShape, PolygonShape>;

// --- Trough ---

struct RectangleTrough {
  double width = 0, height = 0;
  Complex center = 0;
};
struct PolygonTrough {
  std::vector<Complex> points;  // counterclockwise
};
using Trough = std::variant<RectangleTrough, PolygonTrough>;

/// Corners counterclockwise, for a rectangle from the lower left. Side n runs from corner n to n+1, starting
/// with 1, so the sides of a rectangle are 1 bottom, 2 right, 3 top, 4 left.
std::vector<Complex> corners(const Trough& trough);

struct Bounds {
  Complex center;
  double width = 0, height = 0;
  double longer_side() const { return width > height ? width : height; }
};
Bounds bounds(const Trough& trough);

// --- Electrodes and obstacles ---

/// A piece of a side of the trough.
struct EdgePlacement {
  int side = 1;
  double center = 0;             // distance from the middle of the side, see edge_interval
  std::optional<double> length;  // empty: the whole side ("full")
};

/// Start and end of a placement as distances from the start of the side, in the running direction.
/// `center` counts to the right and upwards for a rectangle, otherwise in the running direction.
struct Interval {
  double from = 0, to = 0;
};
Interval edge_interval(const Trough& trough, const EdgePlacement& placement);

enum class Role { Supply, Measure };

struct Electrode {
  std::string id;
  Role role = Role::Supply;
  std::optional<double> voltage;  // only for supply electrodes; may be missing after an import
  std::variant<EdgePlacement, Shape> place;

  bool is_supply() const { return role == Role::Supply; }
  const EdgePlacement* edge() const { return std::get_if<EdgePlacement>(&place); }
  const Shape* free_shape() const { return std::get_if<Shape>(&place); }
  /// A measuring electrode without size, which does not influence the field.
  const PointShape* probe() const;
};

struct Obstacle {
  std::string id;
  Shape shape;
  double conductivity = 1;  // relative to the water
};

// --- Model ---

struct Display {
  std::optional<double> spacing;   // voltage between equipotential lines
  std::optional<int> field_lines;  // number of field lines
};

struct Model {
  Trough trough;
  std::vector<Electrode> electrodes;
  std::vector<Obstacle> obstacles;
  std::optional<std::string> reference;  // id of the electrode all voltages refer to
  Display display;
};

/// Trough 10 x 6 with 30 V along the bottom and 0 V along the top.
Model start_model();

}  // namespace thbem
