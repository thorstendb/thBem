#include "core/evaluation/potential.hpp"

#include <cmath>
#include <limits>

namespace thbem {

Potential::Potential(const Geometry& geometry, const Mesh& mesh, BoundaryValues values)
    : geometry_(geometry), mesh_(mesh), values_(std::move(values)), sources_(geometry.conductivity.size()) {
  for (std::size_t j = 0; j < mesh.panels.size(); ++j) {
    const Edge& edge = geometry.edges[mesh.panels[j].edge];
    Source source{mesh.panels[j].shape, values_.panels[j].u, values_.panels[j].q, {}};
    source.far = make_far_series(source.shape, mesh.p, source.u, source.q);
    sources_[0].push_back(source);
    if (edge.condition != Condition::Interface) continue;
    // Seen from the obstacle: other direction, sigma_a q_a + sigma_b q_b = 0
    source.shape.s = -source.shape.s;
    for (double& q : source.q) q *= -geometry.conductivity[0] / geometry.conductivity[edge.region];
    source.far = make_far_series(source.shape, mesh.p, source.u, source.q);
    sources_[edge.region].push_back(source);
  }
}

VoltageAndGradient Potential::sum(int region, Complex P) const {
  VoltageAndGradient total;
  RealRow S, D;
  ComplexRow dS, dD;
  for (const Source& source : sources_[region]) {
    if (is_far(source.far, P)) {
      const VoltageAndGradient part = evaluate(source.far, P);
      total.voltage += part.voltage;
      total.gradient += part.gradient;
      continue;
    }
    panel_contribution(source.shape, mesh_.p, P, S, D, dS, dD);
    Complex derivative = 0;
    for (int k = 0; k < mesh_.p; ++k) {
      total.voltage += S[k] * source.q[k] - D[k] * source.u[k];
      derivative += dS[k] * source.q[k] - dD[k] * source.u[k];
    }
    total.gradient += std::conj(derivative);
  }
  if (region != 0) return total;
  for (std::size_t j = 0; j < geometry_.circles.size(); ++j) {
    const Circle& circle = geometry_.circles[j].circle;
    const bool in_wire = geometry_.circles[j].condition == Condition::Wire && std::abs(P - circle.center) < circle.radius;
    const VoltageAndGradient part = in_wire ? wire_inside(circle.center, circle.radius, values_.circles[j].q[0], P)
                                            : circle_outside(circle.center, circle.radius, values_.circles[j].u, values_.circles[j].q, P);
    total.voltage += part.voltage;
    total.gradient += part.gradient;
  }
  return total;
}

FieldPoint Potential::at(Complex P) const {
  const Location location = locate(geometry_, P);
  const Place place = location.place;
  switch (place.kind) {
    case Place::Kind::Nowhere: return {place, std::numeric_limits<double>::quiet_NaN(), 0};
    case Place::Kind::Electrode: return {place, values_.electrode_voltage[place.index], 0};
    case Place::Kind::Circle: {
      const Circle& circle = geometry_.circles[place.index].circle;
      const VoltageAndGradient result = circle_inside(circle.center, circle.radius, values_.circles[place.index].u, P);
      return {place, result.voltage, result.gradient};
    }
    case Place::Kind::Region: break;
  }
  const VoltageAndGradient result = sum(place.index, location.on_boundary ? moved_off_boundary(P, place) : P);
  return {place, result.voltage, result.gradient};
}

/// The formulas jump at the boundary. A point on it is moved a tiny bit into its region.
Complex Potential::moved_off_boundary(Complex P, Place place) const {
  Complex direction = 0;
  for (const Edge& edge : geometry_.edges) {
    if (distance(P, edge.curve) >= 2 * settings::on_boundary) continue;
    const Complex left = Complex(0, 1) * tangent_at(edge.curve, nearest_fraction(edge.curve, P));
    if (place.index == 0) direction += left;
    else if (edge.region == place.index) direction -= left;
  }
  for (const CircleEdge& edge : geometry_.circles) {
    const Complex outwards = P - edge.circle.center;
    if (std::abs(std::abs(outwards) - edge.circle.radius) < 2 * settings::on_boundary) direction += outwards / std::abs(outwards);
  }
  return P + settings::boundary_offset * direction;
}

double Potential::voltage_on_edge(int edge, Complex P) const {
  const Panel* nearest = nullptr;
  std::size_t index = 0;
  double smallest = std::numeric_limits<double>::infinity();
  for (std::size_t j = 0; j < mesh_.panels.size(); ++j) {
    const Panel& panel = mesh_.panels[j];
    if (panel.edge != edge) continue;
    const double d = std::abs(point_at_x(panel.shape, std::fmin(x_of_point(panel.shape, P), 1)) - P);
    if (d < smallest) smallest = d, nearest = &panel, index = j;
  }
  return legendre_sum(values_.panels[index].u, mesh_.p, std::fmin(x_of_point(nearest->shape, P), 1));
}

double Potential::at_probe(Complex P) const {
  int nearest = -1;
  double smallest = settings::probe_tolerance;
  for (std::size_t i = 0; i < geometry_.edges.size(); ++i) {
    // Where a wall and an electrode meet, the electrode decides.
    const bool insulated = geometry_.edges[i].condition == Condition::Insulated;
    const double d = distance(P, geometry_.edges[i].curve) + (insulated ? settings::on_boundary : 0);
    if (d < smallest) smallest = d, nearest = static_cast<int>(i);
  }
  const Place place = locate(geometry_, P).place;
  const bool on_wall = nearest >= 0 && (!place.has_voltage() || smallest < 1e-3 * settings::probe_tolerance);
  if (on_wall) return voltage_on_edge(nearest, P);
  return at(P).voltage;
}

}  // namespace thbem
