#include "core/evaluation/magnetic_field.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "core/evaluation/equipotential.hpp"

namespace thbem {
namespace {

/// Smallest and largest A in the window. Both can only lie where a current flows or at the edge of the window.
VoltageRange range_of(const Potential& potential) {
  const Geometry& geometry = potential.geometry();
  VoltageRange range{std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity()};
  const auto include = [&](Complex P) {
    const double A = potential.at(P).voltage;
    range = {std::min(range.lowest, A), std::max(range.highest, A)};
  };
  for (const CircleEdge& circle : geometry.circles)
    if (circle.condition == Condition::Wire) include(circle.circle.center);
  for (const Panel& panel : potential.mesh().panels)
    if (geometry.edges[panel.edge].condition == Condition::Magnet)
      for (int i = 0; i < settings::extreme_samples_per_panel; ++i) include(zeta(panel.shape, i / (settings::extreme_samples_per_panel - 1.0)));
  for (const Edge& edge : geometry.edges)
    if (edge.condition == Condition::Window)
      for (int i = 0; i < settings::extreme_samples_per_side; ++i) include(point_at(edge.curve, static_cast<double>(i) / settings::extreme_samples_per_side));
  return range;
}

/// A grows to the left of the field.
void turn_into_field(Path& path, const Potential& potential) {
  double sum = 0;  // over all pieces, because at a single point the field may be zero
  for (std::size_t i = 0; i + 3 < path.size(); i += 3) {
    const Complex chord = path[i + 3] - path[i];
    sum += cross(chord, potential.at(path[i] + 0.5 * chord).gradient);
  }
  if (sum < 0) std::reverse(path.begin(), path.end());
}

}  // namespace

std::vector<MagneticLine> magnetic_lines(const Potential& potential, int count) {
  const Geometry& geometry = potential.geometry();
  const bool has_sources = !geometry.magnets.empty() || std::any_of(geometry.circles.begin(), geometry.circles.end(), [](const CircleEdge& c) { return c.condition == Condition::Wire; });
  if (count == 0 || !has_sources) return {};
  const VoltageRange range = range_of(potential);
  if (!(range.highest > range.lowest)) return {};

  std::vector<MagneticLine> lines;
  for (Equipotential& line : equipotentials(potential, 0, (range.highest - range.lowest) / count, range)) {
    turn_into_field(line.path, potential);
    lines.push_back({line.voltage, std::move(line.path)});
  }
  return lines;
}

Complex magnetic_field_at(const Potential& potential, Complex P) {
  const Geometry& geometry = potential.geometry();
  return Complex(0, -1) * potential.at(geometry.to_scaled(P)).gradient * geometry.scale;
}

std::vector<ProbeResult> probe_results(const MagnetModel& model, const Potential& potential) {
  std::vector<ProbeResult> results;
  for (const FieldProbe& probe : model.probes) results.push_back({probe.id, magnetic_field_at(potential, probe.position)});
  return results;
}

}  // namespace thbem
