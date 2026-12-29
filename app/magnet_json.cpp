#include "app/magnet_json.hpp"

#include "app/json_format.hpp"

namespace thbem {
namespace {

// --- Reading ---

RectangleTrough read_window(const Json& json) {
  Fields fields(json, "window");
  const RectangleTrough window{fields.number("width"), fields.number("height"), {fields.number("x", 0), fields.number("y", 0)}};
  fields.finish();
  return window;
}

Magnet read_magnet(const Json& json, const std::string& where) {
  Fields fields(json, where);
  Magnet magnet{fields.text("id"), read_shape(fields), fields.number("remanence"), 0};
  const bool arc = std::holds_alternative<ArcShape>(magnet.shape);
  if (!arc) magnet.direction = fields.number("direction", 0);
  else if (fields.find("direction")) invalid(where, "an arc has no \"direction\", it is magnetized along the arc");
  fields.finish();
  return magnet;
}

MagnetObstacle read_obstacle(const Json& json, const std::string& where) {
  Fields fields(json, where);
  MagnetObstacle obstacle{fields.text("id"), read_shape(fields), fields.number("permeability")};
  fields.finish();
  return obstacle;
}

Wire read_wire(const Json& json, const std::string& where) {
  Fields fields(json, where);
  Wire wire{fields.text("id"), fields.position(), fields.number("radius"), fields.number("current")};
  fields.finish();
  return wire;
}

FieldProbe read_probe(const Json& json, const std::string& where) {
  Fields fields(json, where);
  FieldProbe probe{fields.text("id"), fields.position()};
  fields.finish();
  return probe;
}

// --- Writing ---

Json write_position(const std::string& id, Complex P) { return {{"id", id}, {"x", P.real()}, {"y", P.imag()}}; }

Json write_body(const std::string& id, const Shape& shape) {
  Json json = {{"id", id}};
  std::visit(WriteShape{json}, shape);
  return json;
}

}  // namespace

MagnetModel read_magnet_model(const Json& json) {
  Fields fields(json, "model");
  if (fields.get("version") != format_version) invalid("model", "only version 1 of the format is supported");
  fields.find("kind");  // was checked before
  MagnetModel model;
  model.window = read_window(fields.get("window"));
  read_list(fields, "magnets", [&](const Json& element, const std::string& where) { model.magnets.push_back(read_magnet(element, where)); });
  read_list(fields, "obstacles", [&](const Json& element, const std::string& where) { model.obstacles.push_back(read_obstacle(element, where)); });
  read_list(fields, "wires", [&](const Json& element, const std::string& where) { model.wires.push_back(read_wire(element, where)); });
  read_list(fields, "probes", [&](const Json& element, const std::string& where) { model.probes.push_back(read_probe(element, where)); });
  if (const Json* found = fields.find("display")) {
    Fields display(*found, "display");
    if (display.find("lines")) model.lines = display.whole_number("lines");
    display.finish();
  }
  fields.finish();
  return model;
}

std::string model_to_json(const MagnetModel& model) {
  Json json = {{"version", format_version}, {"kind", "magnets"}, {"window", {{"width", model.window.width}, {"height", model.window.height}}}};
  if (model.window.center != 0.0) json["window"]["x"] = model.window.center.real(), json["window"]["y"] = model.window.center.imag();
  for (const char* list : {"magnets", "obstacles", "wires", "probes"}) json[list] = Json::array();
  for (const Magnet& magnet : model.magnets) {
    Json element = write_body(magnet.id, magnet.shape);
    element["remanence"] = magnet.remanence;
    if (!std::holds_alternative<ArcShape>(magnet.shape)) element["direction"] = magnet.direction;
    json["magnets"].push_back(element);
  }
  for (const MagnetObstacle& obstacle : model.obstacles) {
    Json element = write_body(obstacle.id, obstacle.shape);
    element["permeability"] = obstacle.permeability;
    json["obstacles"].push_back(element);
  }
  for (const Wire& wire : model.wires) {
    Json element = write_position(wire.id, wire.position);
    element["radius"] = wire.radius, element["current"] = wire.current;
    json["wires"].push_back(element);
  }
  for (const FieldProbe& probe : model.probes) json["probes"].push_back(write_position(probe.id, probe.position));
  if (model.lines) json["display"]["lines"] = *model.lines;
  return json.dump(2) + "\n";
}

std::string result_to_json(const MagnetResult& result, double size) {
  const PathWriter write_path(size);
  Json json = {{"version", format_version}, {"kind", "magnets"}, {"fieldLines", Json::array()}, {"probes", Json::array()}};
  for (const MagneticLine& line : result.field_lines) json["fieldLines"].push_back({{"potential", line.potential}, {"path", write_path(line.path)}});
  for (const ProbeResult& probe : result.probes) {
    const double strength = std::abs(probe.field);
    json["probes"].push_back({{"id", probe.id}, {"strength", strength}, {"direction", strength > 0 ? Json(std::arg(probe.field) * 180 / pi) : Json(nullptr)}});
  }
  json["accuracy"] = {{"mean", result.accuracy.mean}, {"max", result.accuracy.max}};
  return json.dump() + "\n";
}

}  // namespace thbem
