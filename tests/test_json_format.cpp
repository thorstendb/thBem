#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <nlohmann/json.hpp>

#include "app/json_format.hpp"
#include "check.hpp"
#include "magnet_models.hpp"
#include "models.hpp"

using namespace thbem;

namespace {

std::string read(const std::filesystem::path& file) {
  std::ifstream stream(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(stream), {}};
}

Model trough_from_json(std::string_view text) { return std::get<Model>(model_from_json(text)); }
MagnetModel magnets_from_json(std::string_view text) { return std::get<MagnetModel>(model_from_json(text)); }
std::string any_to_json(const AnyModel& model) {
  return std::visit([](const auto& known) { validate(known); return model_to_json(known); }, model);
}

/// The start model with one text replaced by another one.
std::string changed(const std::string& from, const std::string& to, const char* file = "examples/start.json") {
  std::string text = read(file);
  const std::size_t at = text.find(from);
  if (at == std::string::npos) throw std::logic_error("not in the start model: " + from);
  return text.replace(at, from.size(), to);
}

/// The message must contain `part`, so that the user finds the place.
void check_rejected(const std::string& text, const std::string& code, const std::string& part) {
  try {
    model_from_json(text);
    CHECK(!"no error");
    std::printf("  accepted: %s\n", part.c_str());
  } catch (const Error& error) {
    const bool fits = error.code == code && std::string(error.what()).find(part) != std::string::npos;
    CHECK(fits);
    if (!fits) std::printf("  %s: %s, expected: %s\n", error.code.c_str(), error.what(), part.c_str());
  }
}

}  // namespace

// The GUI reads the same files in gui/test.
TEST(example_files_are_read_and_written_without_a_change) {
  int troughs = 0, magnets = 0;
  for (const auto& entry : std::filesystem::directory_iterator("examples")) {
    if (entry.path().extension() != ".json") continue;
    const std::string text = read(entry.path());
    const AnyModel model = model_from_json(text);
    CHECK(any_to_json(model) == text);
    const bool magnetic = std::holds_alternative<MagnetModel>(model);
    CHECK(magnetic == entry.path().filename().string().starts_with("magnets-"));
    ++(magnetic ? magnets : troughs);
  }
  CHECK(troughs >= 12 && magnets >= 3);
}

TEST(written_models_calculate_the_same) {
  for (const auto& [name, model] : test::examples()) {
    const Result expected = Simulation(model).result(), actual = Simulation(trough_from_json(model_to_json(model))).result();
    CHECK(actual.electrodes.size() == expected.electrodes.size());
    for (std::size_t i = 0; i < std::min(actual.electrodes.size(), expected.electrodes.size()); ++i) CHECK_NEAR(actual.electrodes[i].voltage, expected.electrodes[i].voltage, 1e-9);
  }
}

TEST(every_field_arrives) {
  const Model model = trough_from_json(read("examples/all-fields.json"));
  const auto& trough = std::get<RectangleTrough>(model.trough);
  CHECK(trough.width == 12 && trough.height == 8 && trough.center == Complex(1, -0.5));
  CHECK(model.electrodes.size() == 6 && model.obstacles.size() == 2);
  const EdgePlacement& wall = *model.electrodes[0].edge();
  CHECK(model.electrodes[0].voltage == 30 && wall.side == 4 && wall.center == -1.5 && wall.length == 2);
  const auto& arc = std::get<ArcShape>(*model.electrodes[1].free_shape());
  CHECK(arc.center == Complex(4, 0.5) && arc.radius == 1.5 && arc.thickness == 0.25 && arc.start == 300 && arc.end == 60);
  CHECK(std::get<PolygonShape>(*model.electrodes[2].free_shape()).points[2] == Complex(-1.5, 2.5));
  CHECK(model.electrodes[4].probe() && !model.electrodes[4].voltage);
  const auto& plate = std::get<RectangleShape>(model.obstacles[0].shape);
  CHECK(model.obstacles[0].conductivity == 8 && plate.width == 1.5 && plate.height == 1 && plate.angle == 15);
  CHECK(model.reference == "arc" && model.display.spacing == 2.5 && model.display.field_lines == 30);
}

TEST(optional_fields_may_be_missing) {
  const Model model = trough_from_json(R"({"version": 1, "trough": {"shape": "rectangle", "width": 2, "height": 1},
    "electrodes": [{"id": "a", "role": "supply", "voltage": null, "place": "free", "shape": "rod", "x": 0, "y": 0, "length": 1, "thickness": 0.1}]})");
  CHECK(!model.reference && !model.display.spacing && !model.display.field_lines && model.obstacles.empty());
  CHECK(!model.electrodes[0].voltage);
  CHECK(std::get<RodShape>(*model.electrodes[0].free_shape()).angle == 0);
  CHECK(std::get<RectangleTrough>(model.trough).center == 0.0);
  CHECK(model_to_json(model).find("\"voltage\": null") != std::string::npos);
}

TEST(errors_name_the_place) {
  check_rejected("", "invalid_json", "character");
  check_rejected("{\"version\": 1,", "invalid_json", "character");
  check_rejected("{\"version\": 1e999}", "invalid_json", "too large");
  check_rejected("[]", "invalid_model", "model: expected an object");
  check_rejected("{}", "invalid_model", "\"version\" is missing");
  check_rejected(changed("\"version\": 1", "\"version\": 2"), "invalid_model", "version 1");
  check_rejected(changed("\"rectangle\"", "\"hexagon\""), "invalid_model", "trough: unknown shape \"hexagon\"");
  check_rejected(changed("\"width\": 10.0", "\"width\": \"10\""), "invalid_model", "trough: \"width\" must be a number");
  check_rejected(changed("\"width\": 10.0", "\"width\": 10.0, \"depth\": 1"), "invalid_model", "trough: unknown field \"depth\"");
  check_rejected(changed("\"supply\"", "\"heat\""), "invalid_model", "electrodes[0]: \"role\"");
  check_rejected(changed("\"voltage\": 30.0", "\"voltage\": \"high\""), "invalid_model", "electrodes[0]: \"voltage\"");
  check_rejected(changed("\"place\": \"edge\"", "\"place\": \"air\""), "invalid_model", "electrodes[0]: \"place\"");
  check_rejected(changed("\"side\": \"bottom\"", "\"side\": 1"), "invalid_model", "electrodes[0]: \"side\" must be bottom");
  check_rejected(changed("\"full\"", "\"half\""), "invalid_model", "electrodes[0]: \"length\"");
  check_rejected(changed("\"point\"", "\"star\""), "invalid_model", "electrodes[2]: unknown shape \"star\"");
  check_rejected(changed("\"obstacles\": []", "\"obstacles\": {}"), "invalid_model", "\"obstacles\" must be a list");
  check_rejected(changed("\"obstacles\": []", "\"obstacles\": [{\"id\": \"s\", \"shape\": \"polygon\", \"points\": [[0, 0], [1]], \"conductivity\": 1}]"), "invalid_model", "obstacles[0]: every point");
  check_rejected(changed("\"obstacles\": []", "\"display\": {\"fieldLines\": 2.5}"), "invalid_model", "display: \"fieldLines\" must be a whole number");
  check_rejected(changed("\"obstacles\": []", "\"display\": {\"fieldLines\": 4294967297}"), "invalid_model", "display: \"fieldLines\" must be a whole number");
}

// --- Magnetic field ---

TEST(start_models_are_the_examples) {
  CHECK(model_to_json(start_model()) == read("examples/start.json"));
  CHECK(model_to_json(start_magnets()) == read("examples/magnets-start.json"));
}

TEST(written_magnets_are_read_again) {
  for (const auto& [name, model] : test::magnet_examples()) {
    const std::string text = model_to_json(model);
    const MagnetModel copy = magnets_from_json(text);
    CHECK(model_to_json(copy) == text);
    CHECK(copy.window.center == model.window.center && copy.lines == model.lines);
    CHECK(copy.magnets.size() == model.magnets.size() && copy.obstacles.size() == model.obstacles.size() && copy.wires.size() == model.wires.size());
    const Complex P = model.window.center + Complex(0.1, 0.2);
    CHECK_NEAR(std::abs(MagnetSimulation(copy).field_at(P) - MagnetSimulation(model).field_at(P)), 0, 1e-9);
  }
}

TEST(every_field_of_a_magnetic_model_arrives) {
  const MagnetModel model = magnets_from_json(R"({"version": 1, "kind": "magnets", "window": {"width": 30, "height": 20, "x": 1, "y": -2},
    "magnets": [{"id": "round", "shape": "circle", "x": 1, "y": 2, "radius": 3, "remanence": -0.4, "direction": 35},
                {"id": "horseshoe", "shape": "arc", "x": -5, "y": 0, "radius": 2, "thickness": 1, "start": 45, "end": 315, "remanence": 1.1}],
    "obstacles": [{"id": "iron", "shape": "rod", "x": 6, "y": 5, "length": 4, "thickness": 0.5, "permeability": 700}],
    "wires": [{"id": "wire", "x": 7, "y": -8, "radius": 0.25, "current": -12}],
    "probes": [{"id": "probe", "x": 9, "y": 8}], "display": {"lines": 25}})");
  CHECK(model.window.width == 30 && model.window.height == 20 && model.window.center == Complex(1, -2) && model.lines == 25);
  CHECK(model.magnets[0].id == "round" && model.magnets[0].remanence == -0.4 && model.magnets[0].direction == 35);
  CHECK(std::get<CircleShape>(model.magnets[0].shape).radius == 3);
  CHECK(std::get<ArcShape>(model.magnets[1].shape).end == 315 && model.magnets[1].remanence == 1.1);
  CHECK(model.obstacles[0].permeability == 700 && std::get<RodShape>(model.obstacles[0].shape).length == 4);
  CHECK(model.wires[0].position == Complex(7, -8) && model.wires[0].radius == 0.25 && model.wires[0].current == -12);
  CHECK(model.probes[0].id == "probe" && model.probes[0].position == Complex(9, 8));
}

TEST(optional_fields_of_a_magnetic_model_may_be_missing) {
  const MagnetModel empty = magnets_from_json(R"({"version": 1, "kind": "magnets", "window": {"width": 2, "height": 1}})");
  CHECK(empty.window.center == 0.0 && empty.magnets.empty() && empty.obstacles.empty() && empty.wires.empty() && empty.probes.empty() && !empty.lines);
  CHECK(magnets_from_json(changed(",\n      \"direction\": 0.0", "", "examples/magnets-start.json")).magnets[0].direction == 0);
  std::string text = read("examples/start.json");
  text.insert(1, "\"kind\": \"trough\",");
  CHECK(model_to_json(trough_from_json(text)) == read("examples/start.json"));
}

TEST(errors_in_a_magnetic_model_name_the_place) {
  const auto check = [](const std::string& from, const std::string& to, const std::string& part) { check_rejected(changed(from, to, "examples/magnets-start.json"), "invalid_model", part); };
  check("\"magnets\",", "\"electrets\",", "\"kind\" must be trough or magnets");
  check("\"kind\": \"magnets\"", "\"kind\": 3", "\"kind\" must be trough or magnets");
  check("\"version\": 1", "\"version\": 2", "version 1");
  check("\"window\"", "\"trough\"", "\"window\" is missing");
  check("\"height\": 12.0", "\"height\": \"12\"", "window: \"height\" must be a number");
  check("\"remanence\": 1.2", "\"strength\": 1.2", "magnets[0]: \"remanence\" is missing");
  check("\"permeability\": 1000.0", "\"permeability\": 1000.0, \"conductivity\": 1", "obstacles[0]: unknown field \"conductivity\"");
  check("\"wires\": []", "\"wires\": [{\"id\": \"w\", \"x\": 1, \"y\": 1, \"radius\": 1}]", "wires[0]: \"current\" is missing");
  check("\"wires\": []", "\"display\": {\"lines\": 2.5}", "display: \"lines\" must be a whole number");
  check("\"wires\": []", "\"display\": {\"spacing\": 2}", "display: unknown field \"spacing\"");
  check_rejected(changed("\"remanence\": 1.2", "\"remanence\": 1.2, \"direction\": 10", "examples/magnets-horseshoe.json"), "invalid_model", "magnets[0]: an arc has no \"direction\"");
}

TEST(result_of_a_magnetic_model_has_the_documented_form) {
  MagnetResult result;
  result.field_lines.push_back({120, {{0.1234567, -0.0}, {1, 2}, {3, 4}, {5, 6}}});
  result.probes = {{"a", {0, 5}}, {"b", {-3, 0}}, {"c", 0}};
  result.accuracy = {1e-7, 5e-6};
  const auto json = nlohmann::json::parse(result_to_json(result, 1));
  CHECK(json == nlohmann::json::parse(R"({"version": 1, "kind": "magnets",
    "fieldLines": [{"potential": 120, "path": [[0.123457, 0], [1, 2], [3, 4], [5, 6]]}],
    "probes": [{"id": "a", "strength": 5, "direction": 90}, {"id": "b", "strength": 3, "direction": 180}, {"id": "c", "strength": 0, "direction": null}],
    "accuracy": {"mean": 1e-7, "max": 5e-6}})"));
}

TEST(both_models_together) {
  for (const bool magnets_active : {false, true}) {
    const auto json = nlohmann::json::parse(models_to_json(start_model(), start_magnets(), magnets_active));
    CHECK(json["active"] == (magnets_active ? "magnets" : "trough"));
    CHECK(json["trough"] == nlohmann::json::parse(read("examples/start.json")));
    CHECK(json["magnets"] == nlohmann::json::parse(read("examples/magnets-start.json")));
  }
}

// --- Results and errors ---

TEST(result_has_the_documented_form) {
  Result result;
  result.equipotentials.push_back({15, {{0.1234567, -0.0}, {1, 2}, {3, 4}, {5, 6}}});
  result.field_lines.push_back({{0, 1}, {0, 2}, {0, 3}, {0, 4}});
  result.electrodes = {{"m", std::numeric_limits<double>::quiet_NaN(), 0}, {"a", 30, 2.5}};
  result.accuracy = {1e-7, 5e-6};
  const auto json = nlohmann::json::parse(result_to_json(result, 1));
  CHECK(json == nlohmann::json::parse(R"({"version": 1,
    "equipotentials": [{"voltage": 15, "path": [[0.123457, 0], [1, 2], [3, 4], [5, 6]]}],
    "fieldLines": [{"path": [[0, 1], [0, 2], [0, 3], [0, 4]]}],
    "electrodes": [{"id": "m", "voltage": null, "current": 0}, {"id": "a", "voltage": 30, "current": 2.5}],
    "accuracy": {"mean": 1e-7, "max": 5e-6}})"));
}

TEST(coordinates_are_rounded_to_a_millionth_of_the_trough) {
  for (const double size : {1e-3, 0.7, 10.0, 12345.0}) {
    Result result;
    const double x = size / 3;
    result.field_lines.push_back({{x, x}});
    const auto json = nlohmann::json::parse(result_to_json(result, size));
    CHECK_NEAR(json["fieldLines"][0]["path"][0][0].get<double>() / size, x / size, 1e-6);
  }
}

TEST(errors_are_always_valid_json) {
  const auto json = nlohmann::json::parse(error_to_json(Error("overlap", "\"a\" and \xff overlap", {"a", "b"})));
  CHECK(json["error"]["code"] == "overlap" && json["error"]["objects"].size() == 2);
  CHECK(json["error"]["message"].get<std::string>().starts_with("\"a\" and "));
}
