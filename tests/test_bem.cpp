#include <fstream>
#include <sstream>

#include "bem/document.hpp"
#include "bem/export.hpp"
#include "bem/import.hpp"
#include "bem/table.hpp"
#include "tests/check.hpp"
#include "tests/models.hpp"

using namespace thbem;
using namespace thbem::test;

static std::string read_file(const std::string& name) {
  std::ifstream file(name, std::ios::binary);
  CHECK(file.good());
  std::stringstream text;
  text << file.rdbuf();
  return text.str();
}

static std::string exported(const Model& model) { return write_document(export_document(model, "Test", "12/26/26 -- 20:00:00")); }
static Model round_trip(const Model& model) { return import_document(read_document(exported(model))); }

TEST(start_model_gives_the_example_file) {
  const BemDocument expected = read_document(read_file("examples/start.bem"));
  const BemDocument actual = read_document(exported(start_model()));
  CHECK(actual.points == expected.points);
  CHECK(actual.segments.size() == 4 && actual.domains.size() == 1);
  for (const auto& [id, segment] : expected.segments) CHECK(actual.segments.at(id).material == segment.material && actual.segments.at(id).vertices == segment.vertices);
  CHECK(actual.domains[0].boundaries[0].segments == expected.domains[0].boundaries[0].segments);
}

TEST(file_has_only_lf_and_no_empty_lines) {
  for (const Example& example : examples()) {
    const std::string text = exported(example.model);
    CHECK(text.find('\r') == std::string::npos && text.find("\n\n") == std::string::npos);
    CHECK(text.substr(text.size() - 6) == "\n.end\n");
  }
}

// Exported and imported again, the voltages must be the same except for what polygons change about circles and arcs.
TEST(round_trip_keeps_the_field) {
  for (const Example& example : examples()) {
    const Model copy = round_trip(example.model);
    const Solved before(example.model), after(copy);
    double largest = 0;
    for (Complex P : points_in(before.geometry, 21)) {
      const FieldPoint point = before.potential.at(P);
      if (point.place.kind != Place::Kind::Region || distance(P, before.geometry.edges[0].curve) < 0.02) continue;
      const double other = after.potential.at(P).voltage;
      if (std::isfinite(other)) largest = std::max(largest, std::abs(other - point.voltage));
    }
    CHECK_NEAR(largest, 0, example.name == "arc" ? 0.02 : 1e-5);
  }
}

TEST(round_trip_keeps_kinds_and_places) {
  const Model copy = round_trip(examples()[8].model);  // "everything"
  const auto& trough = std::get<RectangleTrough>(copy.trough);
  CHECK_NEAR(trough.width, 10, 1e-12);
  CHECK_NEAR(trough.height, 6, 1e-12);
  int supplies = 0, on_wall = 0, rods = 0;
  for (const Electrode& electrode : copy.electrodes) {
    supplies += electrode.is_supply();
    if (!electrode.is_supply() && electrode.edge()) {
      ++on_wall;
      CHECK(electrode.edge()->side == Right);
      CHECK_NEAR(electrode.edge()->center, -0.5, 1e-9);
      CHECK_NEAR(*electrode.edge()->length, 1, 1e-9);
    }
    rods += !electrode.is_supply() && electrode.free_shape();
  }
  CHECK(supplies == 2 && on_wall == 1 && rods == 1);
  CHECK(copy.obstacles.size() == 3);
  int circles = 0;
  for (const Obstacle& obstacle : copy.obstacles) {
    const auto* circle = std::get_if<CircleShape>(&obstacle.shape);
    if (!circle) continue;
    ++circles;
    CHECK_NEAR(circle->radius, obstacle.conductivity > 0 ? 0.7 : 0.5, 1e-9);
    CHECK_NEAR(std::abs(circle->center - (obstacle.conductivity > 0 ? Complex(3, 0.8) : Complex(0.3, 1.4))), 0, 1e-9);
  }
  CHECK(circles == 2);
}

TEST(measuring_electrodes_on_walls_and_in_corners) {
  Model hexagon = examples()[10].model;
  hexagon.electrodes[1].place = on_edge(5, 0, 3);
  hexagon.electrodes[2].place = full(4);
  Model near = trough(10, 6, {supply("a", 30, full(Bottom)), supply("b", 0, Shape(CircleShape{{0, 2.45}, 0.5})), measure("m", full(Top))});  // gap of 0.05
  Model acute = start_model();
  acute.reference.reset();
  acute.trough = PolygonTrough{{{0, 0}, {10, 0}, {2, 4}}};
  acute.electrodes = {supply("a", 30, on_edge(3, 0, 1)), supply("b", 0, on_edge(2, 0, 1)), measure("m", full(1))};
  for (const Model& model : {hexagon, near, acute}) {
    const Model copy = round_trip(model);
    const Solved before(model), after(copy);
    int measuring = 0;
    for (const Electrode& electrode : copy.electrodes) measuring += !electrode.is_supply() && electrode.edge() && !electrode.edge()->length;
    CHECK(measuring == 1);
    for (Complex P : points_in(before.geometry, 11)) {
      const FieldPoint point = before.potential.at(P);
      if (point.place == Place{Place::Kind::Region, 0}) CHECK_NEAR(after.potential.at(P).voltage, point.voltage, 1e-5);
    }
  }
}

TEST(reading_is_tolerant) {
  std::string text = read_file("examples/start.bem"), changed;
  for (char c : text) changed += c == '\n' ? std::string("   # comment\r\n\r\n") : std::string(1, c);
  const Model model = import_document(read_document(changed));
  CHECK(model.electrodes.size() == 2 && *model.electrodes[0].voltage == 30 && !model.electrodes[0].edge()->length);
}

static std::string replaced(std::string text, const std::string& what, const std::string& with) {
  const std::size_t position = text.find(what);
  CHECK(position != std::string::npos);
  return text.replace(position, what.size(), with);
}

TEST(errors_name_the_line) {
  const std::string text = read_file("examples/start.bem");
  const auto message = [](const std::string& changed) -> std::string {
    try {
      import_document(read_document(changed));
    } catch (const Error& error) {
      return error.what();
    }
    return "no error";
  };
  CHECK(message(replaced(text, "2  +5.0  -3.0", "2  +5.0")).find("Line 11:") == 0);
  CHECK(message(replaced(text, "2  +5.0  -3.0", "2  +5.0 x")).find("Line 11:") == 0);
  CHECK(message(replaced(text, ".vertices:\n2 3", ".vertices:\n2 9")).find("Point 9 does not exist") != std::string::npos);
  CHECK(message(replaced(text, "1 2 3 4\n.mat", "1 2 3\n.mat")).find("not closed") != std::string::npos);
  CHECK(message(replaced(text, ".domain:\n1", ".domain:\n-1")).find("outside the trough") != std::string::npos);
  CHECK(message(replaced(text, "2 1 0 0.0\n", "")).find("no condition") != std::string::npos);
  CHECK(message(replaced(text, ".end\n", "")).find("the file ends") != std::string::npos);
  CHECK(message("hello").find("Line 1:") == 0);
  CHECK(message("").find("Line 1:") == 0);
  CHECK_ERROR("invalid_file", read_document("hello"));
}

TEST(unknown_conditions_become_electrodes_without_voltage) {
  const std::string text = read_file("examples/start.bem");
  for (const std::string& condition : {"2 1 1 5.0", "2 0 1 3.0"}) {
    const Model model = import_document(read_document(replaced(text, "2 1 0 0.0", condition)));
    CHECK(model.electrodes.size() == 2 && !model.electrodes[1].voltage);
    CHECK_ERROR("no_voltage", validate(model));
  }
  const Model plugin = import_document(read_document(replaced(replaced(text, ".segments:\n1 2 3 4", ".evaluate:\nBC_C\n.segments:\n1 2 3 4"), "0 0", "0 0")));
  CHECK(plugin.electrodes.size() == 4 && !plugin.electrodes[0].voltage);
  const Model scaled = import_document(read_document(replaced(text, "1 1 0 30.0", "1 2 0 30.0")));
  CHECK(*scaled.electrodes[0].voltage == 15);  // 2 u = 30
}

TEST(voltage_table) {
  Model model = start_model();
  model.electrodes.push_back(measure("m", Shape(CircleShape{{-3, 0}, 0.5})));
  const std::string table = voltage_table(Simulation(model), model.trough, "Test");
  std::istringstream lines(table);
  std::string line;
  int values = 0, blocks = 0, empty = 0;
  while (std::getline(lines, line)) {
    if (line.empty()) ++blocks;
    else if (line[0] != '#') ++values, empty += line.find("nan") != std::string::npos;
  }
  CHECK(values == 102 * 62 && blocks == 102);
  CHECK_NEAR(empty / double(values), pi * 0.25 / 60, 0.001);  // only inside the electrode
  CHECK(table.find("#.type:\n# hbem-area-data\n#.format:\n# 1.0\n#.name:\n# Test\n#\n") == 0);
  double x = 0, y = 0, voltage = 0;
  std::istringstream(table.substr(table.find("#\n ") + 2)) >> x >> y >> voltage;
  CHECK(x == -5 && y == -3);
  CHECK_NEAR(voltage, 30, 1e-4);
}
