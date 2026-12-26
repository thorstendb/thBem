#include "core/evaluation/electrodes.hpp"

#include <cmath>

namespace thbem {
namespace {

double absolute_voltage(const Model& model, const Potential& potential, std::size_t index) {
  if (const PointShape* probe = model.electrodes[index].probe()) return potential.at_probe(potential.geometry().to_scaled(probe->position));
  return potential.boundary().electrode_voltage[index];
}

/// Integral of q over the whole electrode: q_0 of every panel, 2 pi R q_0 of a circle.
double current(const Potential& potential, int electrode) {
  const Geometry& geometry = potential.geometry();
  double sum = 0;
  for (std::size_t j = 0; j < potential.mesh().panels.size(); ++j)
    if (geometry.edges[potential.mesh().panels[j].edge].electrode == electrode) sum += potential.boundary().panels[j].q[0];
  for (std::size_t j = 0; j < geometry.circles.size(); ++j)
    if (geometry.circles[j].electrode == electrode) sum += 2 * pi * geometry.circles[j].circle.radius * potential.boundary().circles[j].q[0];
  return sum;
}

}  // namespace

double reference_voltage(const Model& model, const Potential& potential) {
  for (std::size_t i = 0; i < model.electrodes.size(); ++i)
    if (model.reference == model.electrodes[i].id) return absolute_voltage(model, potential, i);
  return 0;
}

std::vector<ElectrodeResult> electrode_results(const Model& model, const Potential& potential) {
  const double reference = reference_voltage(model, potential);
  std::vector<ElectrodeResult> results;
  for (std::size_t i = 0; i < model.electrodes.size(); ++i) {
    const Electrode& electrode = model.electrodes[i];
    // No current flows in total through a measuring electrode; only supply electrodes need the sum.
    const double into_water = electrode.is_supply() ? current(potential, static_cast<int>(i)) : 0;
    results.push_back({electrode.id, absolute_voltage(model, potential, i) - reference, into_water});
  }
  return results;
}

double relative_current_sum(const std::vector<ElectrodeResult>& electrodes) {
  double sum = 0, amounts = 0;
  for (const ElectrodeResult& electrode : electrodes) {
    sum += electrode.current;
    amounts += std::abs(electrode.current);
  }
  return amounts > 0 ? std::abs(sum) / amounts : 0;
}

}  // namespace thbem
