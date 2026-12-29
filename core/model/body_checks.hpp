// Checks that the trough and the magnetic field have in common: numbers, shapes, and bodies that must lie
// inside an area and must not overlap. Section "Ungültige Modelle" of the specification.
#pragma once

#include <initializer_list>
#include <set>
#include <string>
#include <vector>

#include "core/model/outline.hpp"

namespace thbem {

/// An object with a size.
struct Body {
  std::string id;
  Outline outline;
};

std::string quoted(const std::string& id);

class BodyChecks {
 protected:
  /// `area` is what the messages call the surrounding area: "trough" or "window".
  explicit BodyChecks(std::string area) : area_(std::move(area)) {}

  /// Sets walls_ and size_. The corners must be listed counterclockwise.
  void set_area(const std::vector<Complex>& corners);

  void check_numbers(const std::string& id, std::initializer_list<double> numbers) const;
  void check_new_id(const std::string& id);
  void check_shape(const std::string& id, const Shape& shape) const;
  void check_polygon(const std::string& id, const std::vector<Complex>& points) const;
  void at_least(const std::string& id, const char* what, double value, double part_of_size) const;

  void check_gap(double gap, const std::vector<std::string>& ids) const;
  /// Returns the gap to the wall.
  double check_inside(const Body& body) const;
  void check_apart(const Body& first, const Body& second) const;
  /// Points may miss the wall by settings::probe_tolerance.
  void check_point_inside(const std::string& id, Complex P) const;
  [[noreturn]] void fail_overlap(const std::string& first, const std::string& second) const;

  std::string area_;
  std::vector<Curve> walls_;
  double size_ = 0;  // longer side of the area
  std::set<std::string> ids_;

 private:
  void check_arc(const std::string& id, const ArcShape& arc) const;
};

}  // namespace thbem
