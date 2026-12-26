#include "app/json_format.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <nlohmann/json.hpp>

namespace thbem {
namespace {

using Json = nlohmann::ordered_json;

constexpr int format_version = 1;
constexpr std::array side_names{"bottom", "right", "top", "left"};

// --- Reading ---

[[noreturn]] void invalid(const std::string& where, const std::string& what) { throw Error("invalid_model", where + ": " + what); }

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

Trough read_trough(const Json& json) {
  Fields fields(json, "trough");
  const std::string shape = fields.text("shape");
  Trough trough;
  if (shape == "rectangle") trough = RectangleTrough{fields.number("width"), fields.number("height"), {fields.number("x", 0), fields.number("y", 0)}};
  else if (shape == "polygon") trough = PolygonTrough{fields.points()};
  else invalid("trough", "unknown shape \"" + shape + "\"");
  fields.finish();
  return trough;
}

Shape read_shape(Fields& fields) {
  const std::string shape = fields.text("shape");
  if (shape == "point") return PointShape{fields.position()};
  if (shape == "circle") return CircleShape{fields.position(), fields.number("radius")};
  if (shape == "rod") return RodShape{fields.position(), fields.number("length"), fields.number("thickness"), fields.number("angle", 0)};
  if (shape == "rectangle") return RectangleShape{fields.position(), fields.number("width"), fields.number("height"), fields.number("angle", 0)};
  if (shape == "arc") return ArcShape{fields.position(), fields.number("radius"), fields.number("thickness"), fields.number("start"), fields.number("end")};
  if (shape == "polygon") return PolygonShape{fields.points()};
  invalid(fields.where(), "unknown shape \"" + shape + "\"");
}

EdgePlacement read_edge(Fields& fields, bool rectangle) {
  EdgePlacement placement;
  if (rectangle) {
    const Json& side = fields.get("side");
    const auto name = std::find(side_names.begin(), side_names.end(), side.is_string() ? side.get<std::string>() : "");
    if (name == side_names.end()) invalid(fields.where(), "\"side\" must be bottom, right, top or left");
    placement.side = static_cast<int>(name - side_names.begin()) + 1;
  } else {
    placement.side = fields.whole_number("side");
  }
  const Json& length = fields.get("length");
  if (length.is_number()) placement.length = length.get<double>();
  else if (length != "full") invalid(fields.where(), "\"length\" must be a number or \"full\"");
  placement.center = fields.number("center", 0);
  return placement;
}

Electrode read_electrode(const Json& json, const std::string& where, bool rectangle) {
  Fields fields(json, where);
  Electrode electrode;
  electrode.id = fields.text("id");
  const std::string role = fields.text("role");
  if (role == "supply") {
    const Json& voltage = fields.get("voltage");
    if (voltage.is_number()) electrode.voltage = voltage.get<double>();
    else if (!voltage.is_null()) invalid(where, "\"voltage\" must be a number");
  } else if (role == "measure") {
    electrode.role = Role::Measure;
  } else {
    invalid(where, "\"role\" must be supply or measure");
  }
  const std::string place = fields.text("place");
  if (place == "edge") electrode.place = read_edge(fields, rectangle);
  else if (place == "free") electrode.place = read_shape(fields);
  else invalid(where, "\"place\" must be edge or free");
  fields.finish();
  return electrode;
}

Obstacle read_obstacle(const Json& json, const std::string& where) {
  Fields fields(json, where);
  Obstacle obstacle{fields.text("id"), read_shape(fields), fields.number("conductivity")};
  fields.finish();
  return obstacle;
}

Display read_display(const Json& json) {
  Fields fields(json, "display");
  Display display;
  if (fields.find("spacing")) display.spacing = fields.number("spacing");
  if (fields.find("fieldLines")) display.field_lines = fields.whole_number("fieldLines");
  fields.finish();
  return display;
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

Json point_list(const std::vector<Complex>& points) {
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

Json write_trough(const Trough& trough) {
  Json json;
  if (const auto* rectangle = std::get_if<RectangleTrough>(&trough)) {
    json = {{"shape", "rectangle"}, {"width", rectangle->width}, {"height", rectangle->height}};
    if (rectangle->center != 0.0) json["x"] = rectangle->center.real(), json["y"] = rectangle->center.imag();
  } else {
    json = {{"shape", "polygon"}, {"points", point_list(std::get<PolygonTrough>(trough).points)}};
  }
  return json;
}

Json write_electrode(const Electrode& electrode, bool rectangle) {
  Json json = {{"id", electrode.id}, {"role", electrode.is_supply() ? "supply" : "measure"}};
  if (electrode.is_supply()) json["voltage"] = electrode.voltage ? Json(*electrode.voltage) : Json(nullptr);
  if (const EdgePlacement* edge = electrode.edge()) {
    json["place"] = "edge";
    json["side"] = rectangle ? Json(side_names[edge->side - 1]) : Json(edge->side);
    json["center"] = edge->center;
    json["length"] = edge->length ? Json(*edge->length) : Json("full");
  } else {
    json["place"] = "free";
    std::visit(WriteShape{json}, *electrode.free_shape());
  }
  return json;
}

}  // namespace

Model model_from_json(std::string_view text) {
  Json json;
  try {
    json = Json::parse(text);
  } catch (const Json::parse_error& error) {
    throw Error("invalid_json", "This is not valid JSON, see character " + std::to_string(error.byte) + ".");
  } catch (const Json::exception&) {
    throw Error("invalid_json", "This is not valid JSON, it contains a number that is too large.");
  }
  Fields fields(json, "model");
  if (fields.get("version") != format_version) invalid("model", "only version 1 of the format is supported");
  Model model;
  model.trough = read_trough(fields.get("trough"));
  const bool rectangle = std::holds_alternative<RectangleTrough>(model.trough);
  read_list(fields, "electrodes", [&](const Json& element, const std::string& where) { model.electrodes.push_back(read_electrode(element, where, rectangle)); });
  read_list(fields, "obstacles", [&](const Json& element, const std::string& where) { model.obstacles.push_back(read_obstacle(element, where)); });
  if (const Json* reference = fields.find("reference"); reference && !reference->is_null()) model.reference = fields.text("reference");
  if (const Json* display = fields.find("display")) model.display = read_display(*display);
  fields.finish();
  return model;
}

std::string model_to_json(const Model& model) {
  const bool rectangle = std::holds_alternative<RectangleTrough>(model.trough);
  Json json = {{"version", format_version}, {"trough", write_trough(model.trough)}, {"electrodes", Json::array()}, {"obstacles", Json::array()}};
  for (const Electrode& electrode : model.electrodes) json["electrodes"].push_back(write_electrode(electrode, rectangle));
  for (const Obstacle& obstacle : model.obstacles) {
    Json element = {{"id", obstacle.id}};
    std::visit(WriteShape{element}, obstacle.shape);
    element["conductivity"] = obstacle.conductivity;
    json["obstacles"].push_back(element);
  }
  if (model.reference) json["reference"] = *model.reference;
  if (model.display.spacing) json["display"]["spacing"] = *model.display.spacing;
  if (model.display.field_lines) json["display"]["fieldLines"] = *model.display.field_lines;
  return json.dump(2) + "\n";
}

std::string result_to_json(const Result& result, double size) {
  const double digits = std::pow(10, 6 - std::floor(std::log10(size)));
  const auto round = [&](double value) { return std::round(value * digits) / digits + 0.0; };
  const auto write_path = [&](const Path& path) {
    Json list = Json::array();
    for (Complex P : path) list.push_back({round(P.real()), round(P.imag())});
    return list;
  };
  // JSON has no nan, so a missing voltage becomes null.
  Json json = {{"version", format_version}, {"equipotentials", Json::array()}, {"fieldLines", Json::array()}, {"electrodes", Json::array()}};
  for (const Equipotential& line : result.equipotentials) json["equipotentials"].push_back({{"voltage", line.voltage}, {"path", write_path(line.path)}});
  for (const Path& line : result.field_lines) json["fieldLines"].push_back({{"path", write_path(line)}});
  for (const ElectrodeResult& electrode : result.electrodes) json["electrodes"].push_back({{"id", electrode.id}, {"voltage", electrode.voltage}, {"current", electrode.current}});
  json["accuracy"] = {{"mean", result.accuracy.mean}, {"max", result.accuracy.max}};
  return json.dump() + "\n";
}

std::string error_to_json(const Error& error) {
  const Json json = {{"error", {{"code", error.code}, {"message", error.what()}, {"objects", error.objects}}}};
  return json.dump(-1, ' ', false, Json::error_handler_t::replace) + "\n";
}

}  // namespace thbem
