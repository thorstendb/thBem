#include "core/simulation.hpp"

#include <algorithm>
#include <cmath>

#include "core/settings.hpp"

namespace thbem {
namespace {

const Model& checked(const Model& model) {
  validate(model);
  return model;
}

/// Difference between the highest and the lowest voltage of the supply electrodes.
double total_voltage(const Model& model) {
  double lowest = INFINITY, highest = -INFINITY;
  for (const Electrode& electrode : model.electrodes)
    if (electrode.is_supply()) lowest = std::min(lowest, *electrode.voltage), highest = std::max(highest, *electrode.voltage);
  return highest - lowest;
}

void to_model(const Geometry& geometry, Path& path) {
  for (Complex& P : path) P = geometry.to_model(P);
}

}  // namespace

Simulation::Simulation(const Model& model)
    : model_(checked(model)),
      geometry_(make_geometry(model_)),
      mesh_(make_mesh(geometry_)),
      unknowns_(number_unknowns(geometry_, mesh_).count),
      potential_(geometry_, mesh_, solve_boundary(geometry_, mesh_)),
      reference_(reference_voltage(model_, potential_)) {}

double Simulation::voltage_at(Complex P) const { return potential_.at(geometry_.to_scaled(P)).voltage - reference_; }

bool Simulation::is_in_electrode(Complex P) const { return locate(geometry_, geometry_.to_scaled(P)).place.kind == Place::Kind::Electrode; }

Result Simulation::result() const {
  Result result;
  result.electrodes = electrode_results(model_, potential_);

  const double voltage = total_voltage(model_);
  if (voltage > 0) {
    if (relative_current_sum(result.electrodes) > settings::maximum_current_sum)
      throw Error("inaccurate", "The currents of the electrodes do not add up to zero. The result would be wrong.");
    result.equipotentials = equipotentials(potential_, reference_, model_.display.spacing.value_or(voltage / settings::default_lines));
    result.field_lines = field_lines(potential_, model_.display.field_lines.value_or(settings::default_lines));
    for (Equipotential& line : result.equipotentials) to_model(geometry_, line.path);
    for (Path& line : result.field_lines) to_model(geometry_, line);
  }

  const Mesh coarse_mesh = make_mesh(geometry_, settings::coarse_polynomials);
  const Potential coarse(geometry_, coarse_mesh, solve_boundary(geometry_, coarse_mesh));
  result.accuracy = compare(potential_, coarse);
  return result;
}

}  // namespace thbem
