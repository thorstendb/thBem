#include "core/solver/equations.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "core/error.hpp"
#include "core/formulas/circle.hpp"
#include "core/parallel.hpp"
#include "core/solver/surface_current.hpp"

namespace thbem {
namespace {

/// A point at which the equation "sum of D u - S q = 0" must hold. Every row of the matrix is one of them.
struct CollocationPoint {
  Complex P;
  int region = 0;    // the equation belongs to the water (0) or to an obstacle
  int panel = -1;    // the panel or circle the point lies on
  int circle = -1;
  double x = 0;      // position on the panel
};

std::vector<CollocationPoint> collocation_points(const Geometry& geometry, const Mesh& mesh) {
  std::vector<CollocationPoint> points;
  for (std::size_t j = 0; j < mesh.panels.size(); ++j) {
    const Panel& panel = mesh.panels[j];
    const Edge& edge = geometry.edges[panel.edge];
    if (edge.condition == Condition::Magnet) continue;
    for (double x : mesh.gauss.x) points.push_back({point_at_x(panel.shape, x), 0, static_cast<int>(j), -1, x});
    if (edge.condition != Condition::Interface) continue;
    for (double x : mesh.gauss.x) points.push_back({point_at_x(panel.shape, x), edge.region, static_cast<int>(j), -1, x});
  }
  for (std::size_t j = 0; j < mesh.waves.size(); ++j) {
    if (geometry.circles[j].condition == Condition::Wire) continue;
    const Circle& circle = geometry.circles[j].circle;
    for (int i = 0; i < wave_count(mesh.waves[j]); ++i)
      points.push_back({circle.center + std::polar(circle.radius, collocation_angle(i, mesh.waves[j])), 0, -1, static_cast<int>(j), 0});
  }
  return points;
}

/// q_k = -sigma k / R u_k at the edge of a conducting circle, for the wave with the given number.
double flux_per_voltage(const CircleEdge& circle, int wave) { return -circle.conductivity * ((wave + 1) / 2) / circle.circle.radius; }

/// Known flux on the surface of a wire
double flux_of_wire(const CircleEdge& wire) { return wire.current / (2 * pi * wire.circle.radius); }

/// Known flux on every panel of a magnet, zero for all other panels
std::vector<RealRow> known_fluxes(const Geometry& geometry, const Mesh& mesh) {
  std::vector<RealRow> known;
  for (const Panel& panel : mesh.panels) {
    const Edge& edge = geometry.edges[panel.edge];
    known.push_back(edge.condition == Condition::Magnet ? surface_current(panel.shape, geometry.magnets[edge.magnet], mesh.p) : RealRow{});
  }
  return known;
}

/// Fills one row of the matrix.
class Row {
 public:
  Row(const Geometry& geometry, const Mesh& mesh, const Unknowns& unknowns, const std::vector<RealRow>& known, LinearSystem& system, int row, const CollocationPoint& point)
      : geometry_(geometry), mesh_(mesh), unknowns_(unknowns), known_(known), system_(system), row_(row), point_(point) {}

  void fill() {
    for (std::size_t j = 0; j < mesh_.panels.size(); ++j) {
      const Edge& edge = geometry_.edges[mesh_.panels[j].edge];
      if (point_.region == 0 || (edge.condition == Condition::Interface && edge.region == point_.region)) add_panel(static_cast<int>(j), edge);
    }
    if (point_.region != 0) return;
    for (std::size_t j = 0; j < mesh_.waves.size(); ++j) add_circle(static_cast<int>(j));
  }

 private:
  double& at(int column) { return system_.at(row_, column); }

  void add_panel(int j, const Edge& edge) {
    const int p = mesh_.p, first = unknowns_.panel[j];
    PanelShape shape = mesh_.panels[j].shape;
    if (point_.region != 0) shape.s = -shape.s;  // seen from the other side
    RealRow S, D;
    if (point_.panel == j) panel_contribution_on_itself(shape, p, point_.x, S, D);
    else panel_contribution(shape, p, point_.P, S, D);

    switch (edge.condition) {
      case Condition::Supply:
        for (int k = 0; k < p; ++k) at(first + k) = -S[k];
        system_.right_side[row_] -= D[0] * edge.voltage;
        break;
      case Condition::Insulated:
        for (int k = 0; k < p; ++k) at(first + k) = D[k];
        break;
      case Condition::Interface: {
        // The unknown flux belongs to the water. Seen from the obstacle it is -sigma_a / sigma_b times as large.
        const double flux = point_.region == 0 ? 1 : -geometry_.conductivity[0] / geometry_.conductivity[edge.region];
        for (int k = 0; k < p; ++k) at(first + k) = D[k];
        for (int k = 0; k < p; ++k) at(first + p + k) = -flux * S[k];
        break;
      }
      case Condition::Floating:
        for (int k = 0; k < p; ++k) at(first + k) = -S[k];
        at(unknowns_.electrode[edge.electrode]) += D[0];
        break;
      case Condition::Magnet:
        for (int k = 0; k < p; ++k) system_.right_side[row_] += S[k] * known_[j][k];
        break;
      case Condition::Wire:
      case Condition::Window:
        break;  // no edge of a panel
    }
  }

  void add_circle(int j) {
    const CircleEdge& circle = geometry_.circles[j];
    const int count = wave_count(mesh_.waves[j]), first = unknowns_.circle[j];
    std::vector<double> S(count), D(count);
    circle_contribution(circle.circle.center, circle.circle.radius, mesh_.waves[j], point_.P, point_.circle == j, S.data(), D.data());

    switch (circle.condition) {
      case Condition::Supply:
        for (int k = 0; k < count; ++k) at(first + k) = -S[k];
        system_.right_side[row_] -= D[0] * circle.voltage;
        break;
      case Condition::Floating:  // q_0 = 0, its place is taken by the unknown voltage u_0
        at(first) = D[0];
        for (int k = 1; k < count; ++k) at(first + k) = -S[k];
        break;
      case Condition::Insulated:
      case Condition::Interface:
        for (int k = 0; k < count; ++k) at(first + k) = D[k] - flux_per_voltage(circle, k) * S[k];
        break;
      case Condition::Wire:
        system_.right_side[row_] += S[0] * flux_of_wire(circle);
        break;
      case Condition::Magnet:
      case Condition::Window:
        break;  // no circles
    }
  }

  const Geometry& geometry_;
  const Mesh& mesh_;
  const Unknowns& unknowns_;
  const std::vector<RealRow>& known_;
  LinearSystem& system_;
  int row_;
  const CollocationPoint& point_;
};

}  // namespace

Unknowns number_unknowns(const Geometry& geometry, const Mesh& mesh) {
  Unknowns unknowns;
  int electrodes = 0;
  for (const Panel& panel : mesh.panels) {
    const Edge& edge = geometry.edges[panel.edge];
    unknowns.panel.push_back(unknowns.count);
    unknowns.count += edge.condition == Condition::Magnet ? 0 : edge.condition == Condition::Interface ? 2 * mesh.p : mesh.p;
    electrodes = std::max(electrodes, edge.electrode + 1);
  }
  for (std::size_t j = 0; j < mesh.waves.size(); ++j) {
    unknowns.circle.push_back(unknowns.count);
    if (geometry.circles[j].condition != Condition::Wire) unknowns.count += wave_count(mesh.waves[j]);
  }
  unknowns.electrode.assign(electrodes, -1);
  for (const Panel& panel : mesh.panels) {
    const Edge& edge = geometry.edges[panel.edge];
    if (edge.condition == Condition::Floating && unknowns.electrode[edge.electrode] < 0) unknowns.electrode[edge.electrode] = unknowns.count++;
  }
  return unknowns;
}

LinearSystem make_equations(const Geometry& geometry, const Mesh& mesh, const Unknowns& unknowns) {
  if (unknowns.count > settings::maximum_unknowns)
    throw Error("too_fine", "The arrangement needs too many unknowns. Increase narrow gaps or remove objects.");
  LinearSystem system(unknowns.count);
  const std::vector<CollocationPoint> points = collocation_points(geometry, mesh);
  const std::vector<RealRow> known = known_fluxes(geometry, mesh);
  parallel_for(static_cast<int>(points.size()), 16, [&](int row) { Row(geometry, mesh, unknowns, known, system, row, points[row]).fill(); });

  // One more row per measuring electrode: no current in total, so the sum of all q_0 is zero.
  for (std::size_t j = 0; j < mesh.panels.size(); ++j) {
    const Edge& edge = geometry.edges[mesh.panels[j].edge];
    if (edge.condition == Condition::Floating) system.at(unknowns.electrode[edge.electrode], unknowns.panel[j]) = 1;
  }
  return system;
}

BoundaryValues make_boundary_values(const Geometry& geometry, const Mesh& mesh, const Unknowns& unknowns, const std::vector<double>& solution) {
  BoundaryValues values;
  const auto set_electrode = [&](int electrode, double voltage) {
    if (electrode >= static_cast<int>(values.electrode_voltage.size())) values.electrode_voltage.resize(electrode + 1, std::numeric_limits<double>::quiet_NaN());
    values.electrode_voltage[electrode] = voltage;
  };

  const std::vector<RealRow> known = known_fluxes(geometry, mesh);
  for (std::size_t j = 0; j < mesh.panels.size(); ++j) {
    const Edge& edge = geometry.edges[mesh.panels[j].edge];
    const double* own = solution.data() + unknowns.panel[j];
    BoundaryValues::OnPanel panel;
    switch (edge.condition) {
      case Condition::Supply:
      case Condition::Floating:
        panel.u[0] = edge.condition == Condition::Supply ? edge.voltage : solution[unknowns.electrode[edge.electrode]];
        std::copy_n(own, mesh.p, panel.q.begin());
        set_electrode(edge.electrode, panel.u[0]);
        break;
      case Condition::Insulated:
        std::copy_n(own, mesh.p, panel.u.begin());
        break;
      case Condition::Interface:
        std::copy_n(own, mesh.p, panel.u.begin());
        std::copy_n(own + mesh.p, mesh.p, panel.q.begin());
        break;
      case Condition::Magnet:
        panel.q = known[j];
        break;
      case Condition::Wire:
      case Condition::Window:
        break;  // no edge of a panel
    }
    values.panels.push_back(panel);
  }

  for (std::size_t j = 0; j < mesh.waves.size(); ++j) {
    const CircleEdge& edge = geometry.circles[j];
    const int count = wave_count(mesh.waves[j]);
    if (edge.condition == Condition::Wire) {
      values.circles.push_back({{0}, {flux_of_wire(edge)}});
      continue;
    }
    const std::vector<double> own(solution.begin() + unknowns.circle[j], solution.begin() + unknowns.circle[j] + count);
    BoundaryValues::OnCircle circle{std::vector<double>(count), std::vector<double>(count)};
    if (edge.electrode >= 0) {
      circle.q = own;
      circle.u[0] = edge.voltage;
      if (edge.condition == Condition::Floating) {  // see Row::add_circle
        circle.u[0] = own[0];
        circle.q[0] = 0;
      }
      set_electrode(edge.electrode, circle.u[0]);
    } else {
      circle.u = own;
      for (int k = 0; k < count; ++k) circle.q[k] = flux_per_voltage(edge, k) * own[k];
    }
    values.circles.push_back(std::move(circle));
  }
  return values;
}

BoundaryValues solve_boundary(const Geometry& geometry, const Mesh& mesh) {
  const Unknowns unknowns = number_unknowns(geometry, mesh);
  // Magnets and wires alone need no equations.
  const std::vector<double> solution = unknowns.count > 0 ? solve(make_equations(geometry, mesh, unknowns)) : std::vector<double>();
  return make_boundary_values(geometry, mesh, unknowns, solution);
}

}  // namespace thbem
