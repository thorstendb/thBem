// Reading and writing parts of the JSON format that several kinds of models have in common: fields with
// messages that name the place, shapes and paths.
#pragma once

#include <algorithm>
#include <cmath>
#include <limits>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "core/error.hpp"
#include "core/evaluation/line.hpp"
#include "core/model/model.hpp"

namespace thbem {

using Json = nlohmann::ordered_json;

inline constexpr int format_version = 1;

// --- Reading ---

[[noreturn]] inline void invalid(const std::string& where, const std::string& what) { throw Error("invalid_model", where + ": " + what); }

/// A JSON object whose fields are taken out one after the other. Whatever is left in the end is an error,
/// so that spelling mistakes do not go unnoticed.
class Fields {
 public:
  Fields(const Json& json, std::string where) : json_(json), where_(std::move(where)) {
    if (!json.is_object()) invalid(where_, "expected an object {…}");
  }

  const std::string& where() const { return where_; }

  /// nullptr if the field is missing.
  const Json* find(const std::string& name) {
    used_.push_back(name);
    const auto found = json_.find(name);
    return found == json_.end() ? nullptr : &*found;
  }
  const Json& get(const std::string& name) {
    const Json* value = find(name);
    if (!value) invalid(where_, "\"" + name + "\" is missing");
    return *value;
  }

  double number(const std::string& name) { return to_number(get(name), name); }
  double number(const std::string& name, double otherwise) {
    const Json* value = find(name);
    return value ? to_number(*value, name) : otherwise;
  }
  int whole_number(const std::string& name) {
    const double value = number(name);
    if (value != std::floor(value) || std::abs(value) > std::numeric_limits<int>::max()) invalid(where_, "\"" + name + "\" must be a whole number");
    return static_cast<int>(value);
  }
  std::string text(const std::string& name) {
    const Json& value = get(name);
    if (!value.is_string()) invalid(where_, "\"" + name + "\" must be a text");
    return value.get<std::string>();
  }
  Complex position() { return {number("x"), number("y")}; }

  std::vector<Complex> points() {
    const Json& list = get("points");
    if (!list.is_array()) invalid(where_, "\"points\" must be a list");
    std::vector<Complex> result;
    for (const Json& point : list) {
      if (!point.is_array() || point.size() != 2 || !point[0].is_number() || !point[1].is_number()) invalid(where_, "every point must be a pair [x, y]");
      result.emplace_back(point[0].get<double>(), point[1].get<double>());
    }
    return result;
  }

  void finish() const {
    for (const auto& [name, value] : json_.items())
      if (std::find(used_.begin(), used_.end(), name) == used_.end()) invalid(where_, "unknown field \"" + name + "\"");
  }

 private:
  double to_number(const Json& value, const std::string& name) const {
    if (!value.is_number()) invalid(where_, "\"" + name + "\" must be a number");
    return value.get<double>();
  }

  const Json& json_;
  std::string where_;
  std::vector<std::string> used_;
};

inline Shape read_shape(Fields& fields) {
  const std::string shape = fields.text("shape");
  if (shape == "point") return PointShape{fields.position()};
  if (shape == "circle") return CircleShape{fields.position(), fields.number("radius")};
  if (shape == "rod") return RodShape{fields.position(), fields.number("length"), fields.number("thickness"), fields.number("angle", 0)};
  if (shape == "rectangle") return RectangleShape{fields.position(), fields.number("width"), fields.number("height"), fields.number("angle", 0)};
  if (shape == "arc") return ArcShape{fields.position(), fields.number("radius"), fields.number("thickness"), fields.number("start"), fields.number("end")};
  if (shape == "polygon") return PolygonShape{fields.points()};
  invalid(fields.where(), "unknown shape \"" + shape + "\"");
}

/// Calls read(element, where) for every element of an optional list.
template <class Read>
void read_list(Fields& fields, const std::string& name, Read read) {
  const Json* list = fields.find(name);
  if (!list) return;
  if (!list->is_array()) invalid("model", "\"" + name + "\" must be a list");
  int number = 0;
  for (const Json& element : *list) read(element, name + "[" + std::to_string(number++) + "]");
}

// --- Writing ---

inline Json point_list(const std::vector<Complex>& points) {
  Json list = Json::array();
  for (Complex P : points) list.push_back({P.real(), P.imag()});
  return list;
}

struct WriteShape {
  Json& json;

  void head(const char* shape, Complex P) const { json["shape"] = shape, json["x"] = P.real(), json["y"] = P.imag(); }
  void operator()(const PointShape& s) const { head("point", s.position); }
  void operator()(const CircleShape& s) const { head("circle", s.center), json["radius"] = s.radius; }
  void operator()(const RodShape& s) const { head("rod", s.center), json["length"] = s.length, json["thickness"] = s.thickness, json["angle"] = s.angle; }
  void operator()(const RectangleShape& s) const { head("rectangle", s.center), json["width"] = s.width, json["height"] = s.height, json["angle"] = s.angle; }
  void operator()(const ArcShape& s) const {
    head("arc", s.center);
    json["radius"] = s.radius, json["thickness"] = s.thickness, json["start"] = s.start, json["end"] = s.end;
  }
  void operator()(const PolygonShape& s) const { json["shape"] = "polygon", json["points"] = point_list(s.points); }
};

/// Rounds coordinates to a millionth of `size`.
class PathWriter {
 public:
  explicit PathWriter(double size) : digits_(std::pow(10, 6 - std::floor(std::log10(size)))) {}

  Json operator()(const Path& path) const {
    Json list = Json::array();
    for (Complex P : path) list.push_back({round(P.real()), round(P.imag())});
    return list;
  }

 private:
  double round(double value) const { return std::round(value * digits_) / digits_ + 0.0; }

  double digits_;
};

}  // namespace thbem
