// The test cases of the section "Testfälle im Magnetfeld", most of them with exact solutions.
#include <functional>

#include "core/solver/surface_current.hpp"
#include "tests/check.hpp"
#include "tests/lines.hpp"
#include "tests/magnet_models.hpp"
#include "tests/numerical.hpp"

using namespace thbem;
using namespace thbem::test;

static const Complex I(0, 1);
static const double mu_0 = 4 * pi * 1e-2;  // millitesla · cm / ampere

using Field = std::function<Complex(Complex)>;

/// Largest difference from the expected field, without points closer to an edge than `border`.
static double worst(const Field& actual, const Field& expected, const MagnetModel& model, const Field& distance_to_edge, double border = 1e-3) {
  double largest = 0;
  for (Complex P : points_in(model))
    if (std::abs(distance_to_edge(P)) > border) largest = std::max(largest, std::abs(actual(P) - expected(P)));
  return largest;
}

/// Exact solution for a wire at `d` on the x axis next to a cylinder of radius R around 0: image currents.
static Complex wire_and_cylinder(Complex z, double current, double wire_radius, double d, double R, double permeability) {
  const double kappa = (permeability - 1) / (permeability + 1), factor = -mu_0 * current / (2 * pi);
  Complex derivative = 1.0 / (z - d) + kappa * (1.0 / (z - R * R / d) - 1.0 / z);
  if (std::abs(z) < R) derivative = 2 * permeability / (permeability + 1) / (z - d);
  if (std::abs(z - d) < wire_radius) derivative += std::conj(z - d) / (wire_radius * wire_radius) - 1.0 / (z - d);
  return -I * std::conj(factor * derivative);
}

static MagnetModel wire_next_to_round_iron(double permeability) {
  MagnetModel model;
  model.window = {16, 12};
  model.wires = {{"wire", 5, 0.5, 300}};
  model.obstacles = {{"iron", CircleShape{0, 3}, permeability}};
  return model;
}

TEST(wire_next_to_a_cylinder_of_iron) {
  for (double permeability : {5.0, 1000.0, 0.001, 0.0}) {
    const MagnetModel model = wire_next_to_round_iron(permeability);
    const MagnetSimulation simulation(model);
    const auto exact = [&](Complex P) { return wire_and_cylinder(P, 300, 0.5, 5, 3, permeability); };
    const auto edge = [](Complex P) { return std::abs(P) - 3; };
    CHECK_NEAR(worst([&](Complex P) { return simulation.field_at(P); }, exact, model, edge), 0, 1e-4);  // of 120 mT at the wire
  }
}

/// The same cylinder made of four arcs, so that the formulas for panels are used.
TEST(the_same_with_an_edge_of_arcs) {
  for (double permeability : {5.0, 1000.0, 0.001, 0.0}) {
    const MagnetModel model = wire_next_to_round_iron(permeability);
    Geometry geometry = make_geometry(model);
    geometry.circles.erase(geometry.circles.begin());
    const double R = 3 * geometry.scale;
    Loop loop{static_cast<int>(geometry.edges.size()), 4, permeability > 0 ? Loop::Inside::Region : Loop::Inside::Electrode, permeability > 0 ? 1 : 0, {-R, -R}, {R, R}};
    for (int i = 0; i < 4; ++i) {
      Edge edge;
      edge.curve = make_arc(0, R, -i * pi / 2, -(i + 1) * pi / 2);
      edge.condition = permeability > 0 ? Condition::Interface : Condition::Floating;
      (permeability > 0 ? edge.region : edge.electrode) = loop.index;
      if (i > 0) edge.curve.a = geometry.edges.back().curve.b;  // exactly closed, as in every model
      if (i == 3) edge.curve.b = geometry.edges[loop.first].curve.a;
      geometry.edges.push_back(edge);
    }
    geometry.loops.push_back(loop);
    if (permeability > 0) geometry.conductivity.push_back(1 / permeability);
    const Mesh mesh = make_mesh(geometry);
    const Potential potential(geometry, mesh, solve_boundary(geometry, mesh));
    const auto exact = [&](Complex P) { return wire_and_cylinder(P, 300, 0.5, 5, 3, permeability); };
    const auto edge = [](Complex P) { return std::abs(P) - 3; };
    CHECK_NEAR(worst([&](Complex P) { return magnetic_field_at(potential, P); }, exact, model, edge), 0, 1e-4);
  }
}

TEST(round_magnet) {
  MagnetModel model;
  model.window = {10, 8, {1, 0}};
  const Complex center(0.5, -0.3), remanence = std::polar(1200.0, 40 * pi / 180);
  model.magnets = {{"magnet", CircleShape{center, 2}, 1.2, 40}};
  const MagnetSimulation simulation(model);
  const auto exact = [&](Complex P) {
    const Complex d = P - center;
    if (std::abs(d) < 2) return remanence / 2.0;
    return 2.0 * (2 * dot(remanence, d) * d / std::norm(d) - remanence) / std::norm(d);  // R² / 2 = 2
  };
  CHECK_NEAR(worst([&](Complex P) { return simulation.field_at(P); }, exact, model, [&](Complex P) { return std::abs(P - center) - 2; }), 0, 1e-5);
}

/// Field of a thin sheet from x = -a to a at y = 0 with the current K per length.
static Complex sheet(Complex P, double a, double K) {
  const double x = P.real(), y = P.imag();
  return K / (2 * pi) * Complex(-(std::atan((x + a) / y) - std::atan((x - a) / y)), 0.5 * std::log(((x + a) * (x + a) + y * y) / ((x - a) * (x - a) + y * y)));
}

TEST(bar_magnet) {
  MagnetModel model;
  model.window = {20, 12};
  const Complex center(-1, 0.5), turn = std::polar(1.0, 30 * pi / 180);
  model.magnets = {{"magnet", RectangleShape{center, 6, 2, 30}, 1.2, 0}};
  const auto exact = [&](Complex P) {
    const Complex local = (P - center) / turn;
    return turn * (sheet(local - I, 3, 1200) + sheet(local + I, 3, -1200));
  };
  const auto edge = [&](Complex P) {
    const Complex local = (P - center) / turn;
    return std::max(std::abs(local.real()) - 3, std::abs(local.imag()) - 1);
  };
  const MagnetSimulation simulation(model);
  CHECK_NEAR(worst([&](Complex P) { return simulation.field_at(P); }, exact, model, edge), 0, 1e-7);
  CHECK(dot(simulation.field_at(center), turn) > 0);  // inside from S to N

  // Turned by 90 degrees against its angle, the same as a magnet that is turned itself
  model.magnets = {{"magnet", RectangleShape{center, 2, 6, -60}, 1.2, 90}};
  const MagnetSimulation other(model);
  CHECK_NEAR(worst([&](Complex P) { return other.field_at(P); }, exact, model, edge), 0, 1e-7);
}

TEST(horseshoe_magnet) {
  MagnetModel model;
  model.window = {20, 14};
  model.magnets = {{"magnet", ArcShape{{-1.5, 0}, 3, 1.5, 60, 300}, 0.4, 0}};
  const double from = 60 * pi / 180, to = 300 * pi / 180;
  // Currents on the outer and inner surface, integrated numerically
  const auto exact = [&](Complex P) {
    Complex field = 0;
    for (const auto& [radius, K] : {std::pair{3.75, -400 * 3 / 3.75}, std::pair{2.25, 400 * 3 / 2.25}}) {
      const auto part = [&, R = radius, k = K](double x) {
        const double phi = from + (to - from) * (1 + x) / 2;
        return k * R * (to - from) / 2 / (2 * pi) * I / std::conj(P - (Complex(-1.5, 0) + std::polar(R, phi)));
      };
      field += Complex(integrate([&](double x) { return part(x).real(); }), integrate([&](double x) { return part(x).imag(); }));
    }
    return field;
  };
  const auto edge = [](Complex P) { return std::min(std::abs(std::abs(P + 1.5) - 3.75), std::abs(std::abs(P + 1.5) - 2.25)); };
  const MagnetSimulation simulation(model);
  CHECK_NEAR(worst([&](Complex P) { return simulation.field_at(P); }, exact, model, edge, 0.1), 0, 1e-5);
  CHECK(simulation.field_at({-4.5, 0}).imag() < 0);  // from the start of the arc (S) to its end (N): downwards on the left
  CHECK(simulation.field_at({0.3, 0}).imag() > 0);   // in the opening from N at the bottom to S at the top
}

TEST(units) {
  MagnetModel model;
  model.window = {10, 10};
  model.wires = {{"wire", {1, 1}, 0.5, 100}};
  const MagnetSimulation simulation(model);
  CHECK_NEAR(std::abs(simulation.field_at({2, 1}) - Complex(0, 2)), 0, 1e-12);  // counterclockwise around the wire
  CHECK_NEAR(std::abs(simulation.field_at({1, 3}) - Complex(-1, 0)), 0, 1e-12);
  CHECK_NEAR(std::abs(simulation.field_at({1, 1})), 0, 1e-12);
  CHECK_NEAR(std::abs(simulation.field_at({1.25, 1}) - Complex(0, 2)), 0, 1e-12);  // half the radius: a quarter of the current
}

TEST(finer_panels_give_the_same) {
  for (const auto& [name, model] : magnet_examples()) {
    validate(model);
    const Geometry geometry = make_geometry(model);
    const Mesh mesh = make_mesh(geometry), fine_mesh = make_mesh(geometry, 14, 1);
    const Potential potential(geometry, mesh, solve_boundary(geometry, mesh)), fine(geometry, fine_mesh, solve_boundary(geometry, fine_mesh));
    const Accuracy difference = compare_gradients(potential, fine);
    std::printf("       %-12s %.1e mT on average, at most %.1e mT\n", name.c_str(), difference.mean * geometry.scale, difference.max * geometry.scale);
    CHECK_NEAR(difference.mean * geometry.scale, 0, 1e-4);
    CHECK_NEAR(difference.max * geometry.scale, 0, 1e-2);
  }
}

/// All lengths of the model times two
static MagnetModel doubled(MagnetModel model) {
  model.window = {2 * model.window.width, 2 * model.window.height, 2.0 * model.window.center};
  for (Magnet& magnet : model.magnets)
    if (auto* bar = std::get_if<RectangleShape>(&magnet.shape)) bar->center *= 2, bar->width *= 2, bar->height *= 2;
  for (MagnetObstacle& obstacle : model.obstacles)
    if (auto* bar = std::get_if<RectangleShape>(&obstacle.shape)) bar->center *= 2, bar->width *= 2, bar->height *= 2;
  for (Wire& wire : model.wires) wire.position *= 2, wire.radius *= 2;
  return model;
}

TEST(twice_as_large) {
  const MagnetModel magnet = start_magnets();
  MagnetModel wire = magnet;
  wire.magnets.clear();
  wire.wires = {{"wire", {-4, 0}, 0.5, 400}};
  const MagnetSimulation a(magnet), b(doubled(magnet)), c(wire), d(doubled(wire));
  for (Complex P : {Complex(0, 0), Complex(3.1, 1), Complex(8, -5), Complex(-4, 0.2)}) {
    CHECK_NEAR(std::abs(a.field_at(P) - b.field_at(2.0 * P)), 0, 1e-8);
    CHECK_NEAR(std::abs(c.field_at(P) - 2.0 * d.field_at(2.0 * P)), 0, 1e-8);
  }
}

TEST(obstacles_like_air_change_nothing) {
  MagnetModel model = start_magnets(), without = model;
  model.obstacles[0].permeability = 1;
  without.obstacles.clear();
  const MagnetSimulation a(model), b(without);
  for (Complex P : points_in(model)) CHECK_NEAR(std::abs(a.field_at(P) - b.field_at(P)), 0, 1e-3);  // of 1200 mT
}

TEST(two_halves_make_one_magnet) {
  MagnetModel whole = start_magnets(), halves = whole;
  halves.magnets = {{"left", RectangleShape{{-5.5, 0}, 3, 2, 0}, 1.2, 0}, {"right", RectangleShape{{-2.5, 0}, 3, 2, 0}, 1.2, 0}};
  const MagnetSimulation a(whole), b(halves);
  for (Complex P : points_in(whole)) CHECK_NEAR(std::abs(a.field_at(P) - b.field_at(P)), 0, 1e-6);
}

TEST(nothing_enters_a_superconductor) {
  const auto examples = magnet_examples();
  CHECK(std::abs(MagnetSimulation(examples[1].model).field_at({7.5, 2.3})) == 0);
  CHECK(std::abs(MagnetSimulation(examples[4].model).field_at({8, 4})) == 0);
}

TEST(lines_follow_the_field) {
  for (const auto& [name, model] : magnet_examples()) {
    const MagnetSimulation simulation(model);
    const Geometry& geometry = simulation.potential().geometry();
    const MagnetResult result = simulation.result();
    const int wanted = model.lines.value_or(settings::default_magnet_lines);
    double level = 0, bend = 0, aside = 0;
    int closed = 0;
    std::vector<double> levels;
    for (const MagneticLine& line : result.field_lines) {
      levels.push_back(line.potential);
      const Path& path = line.path;
      CHECK(path.size() % 3 == 1 && path.size() >= 4);
      if (std::abs(path.front() - path.back()) < 1e-9) {
        ++closed;
      } else {
        for (Complex end : {path.front(), path.back()}) {
          const Complex P = end - model.window.center;
          aside = std::max(aside, std::min(std::abs(std::abs(P.real()) - model.window.width / 2), std::abs(std::abs(P.imag()) - model.window.height / 2)));
        }
      }
      for (std::size_t i = 0; i + 3 < path.size(); i += 3) {
        const Complex middle = point_on_piece(path, i, 0.5), chord = path[i + 3] - path[i], field = simulation.field_at(middle);
        const double gradient = std::abs(field);
        if (gradient > 0) level = std::max(level, std::abs(simulation.potential().at(geometry.to_scaled(middle)).voltage - line.potential) / gradient / model.window.width);
        if (gradient > 1e-3 && std::abs(chord) > 1e-4 && distance_to_boundary(geometry, geometry.to_scaled(middle)) > 0.002) bend = std::max(bend, 1 - dot(field, chord) / gradient / std::abs(chord));
      }
    }
    std::sort(levels.begin(), levels.end());
    const int count = static_cast<int>(std::unique(levels.begin(), levels.end(), [](double a, double b) { return std::abs(a - b) < 1e-9 * std::abs(b); }) - levels.begin());
    std::printf("       %-12s %2d values, %2zu lines, %2d closed, %.1e of the window beside the exact line\n", name.c_str(), count, result.field_lines.size(), closed, level);
    CHECK(count >= wanted - 2 && count <= wanted + 1);
    CHECK_NEAR(level, 0, 2e-3);
    CHECK_NEAR(bend, 0, 0.05);
    CHECK_NEAR(aside, 0, 1e-6);
    CHECK(closed > 0);
  }
}

TEST(no_lines_without_sources) {
  MagnetModel model = start_magnets();
  model.magnets[0].remanence = 0;
  CHECK(MagnetSimulation(model).result().field_lines.empty());
  model.magnets.clear();
  const MagnetResult result = MagnetSimulation(model).result();
  CHECK(result.field_lines.empty() && result.probes.size() == 1 && result.probes[0].field == 0.0);
  model = start_magnets();
  model.lines = 0;
  CHECK(MagnetSimulation(model).result().field_lines.empty());
}

TEST(result_of_the_start_model) {
  const MagnetResult result = MagnetSimulation(start_magnets()).result();
  CHECK(result.probes.size() == 1 && result.probes[0].id == "probe1");
  CHECK(result.probes[0].field.real() > 100);  // towards the iron
  CHECK_NEAR(result.probes[0].field.imag(), 0, 1e-7);
  CHECK(result.accuracy.mean < 1e-3 && result.accuracy.mean <= result.accuracy.max);
}

TEST(surface_current_of_straight_edges_and_arcs) {
  const PanelShape line = make_panel_shape(0, {3, 4}, {1.5, 2}, 1, 1, 10);
  const RealRow straight = surface_current(line, {{2, 0}}, 10);
  CHECK_NEAR(straight[0], 6, 1e-13);  // 2 · 3
  for (int k = 1; k < 10; ++k) CHECK_NEAR(straight[k], 0, 1e-13);
  const Complex middle = std::polar(2.0, pi / 4);
  const PanelShape arc = make_panel_shape(2, {0, 2}, middle, 1, 1, 10);
  CHECK_NEAR(surface_current(arc, {{0, 3}}, 10)[0], 6, 1e-12);                    // 3 times the way up
  CHECK_NEAR(surface_current(arc, {0, 0, 5}, 10)[0], 5 * pi / 2, 1e-12);          // 5 / 2 along a quarter of the circle
}
