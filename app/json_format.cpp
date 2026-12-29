#include "app/json_format.hpp"

#include <algorithm>
#include <array>

#include "app/json_fields.hpp"
#include "app/magnet_json.hpp"

namespace thbem {
namespace {

constexpr std::array side_names{"bottom", "right", "top", "left"};

// --- Reading ---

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

// --- Writing ---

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

Json parse(std::string_view text) {
  try {
    return Json::parse(text);
  } catch (const Json::parse_error& error) {
    throw Error("invalid_json", "This is not valid JSON, see character " + std::to_string(error.byte) + ".");
  } catch (const Json::exception&) {
    throw Error("invalid_json", "This is not valid JSON, it contains a number that is too large.");
  }
}

Model read_trough_model(const Json& json) {
  Fields fields(json, "model");
  if (fields.get("version") != format_version) invalid("model", "only version 1 of the format is supported");
  fields.find("kind");  // was checked before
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

}  // namespace

AnyModel model_from_json(std::string_view text) {
  const Json json = parse(text);
  if (json.is_object() && json.contains("kind")) {
    if (json["kind"] == "magnets") return read_magnet_model(json);
    if (json["kind"] != "trough") invalid("model", "\"kind\" must be trough or magnets");
  }
  return read_trough_model(json);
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
  const PathWriter write_path(size);
  // JSON has no nan, so a missing voltage becomes null.
  Json json = {{"version", format_version}, {"equipotentials", Json::array()}, {"fieldLines", Json::array()}, {"electrodes", Json::array()}};
  for (const Equipotential& line : result.equipotentials) json["equipotentials"].push_back({{"voltage", line.voltage}, {"path", write_path(line.path)}});
  for (const Path& line : result.field_lines) json["fieldLines"].push_back({{"path", write_path(line)}});
  for (const ElectrodeResult& electrode : result.electrodes) json["electrodes"].push_back({{"id", electrode.id}, {"voltage", electrode.voltage}, {"current", electrode.current}});
  json["accuracy"] = {{"mean", result.accuracy.mean}, {"max", result.accuracy.max}};
  return json.dump() + "\n";
}

std::string models_to_json(const Model& trough, const MagnetModel& magnets, bool magnets_active) {
  const std::string active = magnets_active ? "magnets" : "trough";
  return "{\"active\": \"" + active + "\", \"trough\": " + model_to_json(trough) + ", \"magnets\": " + model_to_json(magnets) + "}\n";
}

std::string solve_to_json(const AnyModel& model) {
  if (const auto* magnets = std::get_if<MagnetModel>(&model)) return result_to_json(MagnetSimulation(*magnets).result(), bounds(magnets->window).longer_side());
  const Model& trough = std::get<Model>(model);
  return result_to_json(Simulation(trough).result(), bounds(trough.trough).longer_side());
}

std::string error_to_json(const Error& error) {
  const Json json = {{"error", {{"code", error.code}, {"message", error.what()}, {"objects", error.objects}}}};
  return json.dump(-1, ' ', false, Json::error_handler_t::replace) + "\n";
}

}  // namespace thbem
