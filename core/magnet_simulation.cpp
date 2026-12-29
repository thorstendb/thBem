#include "core/magnet_simulation.hpp"

#include "core/settings.hpp"

namespace thbem {
namespace {

const MagnetModel& checked(const MagnetModel& model) {
  validate(model);
  return model;
}

}  // namespace

MagnetSimulation::MagnetSimulation(const MagnetModel& model)
    : model_(checked(model)), geometry_(make_geometry(model_)), mesh_(make_mesh(geometry_)), potential_(geometry_, mesh_, solve_boundary(geometry_, mesh_)) {}

MagnetResult MagnetSimulation::result() const {
  MagnetResult result;
  result.probes = probe_results(model_, potential_);
  result.field_lines = magnetic_lines(potential_, model_.lines.value_or(settings::default_magnet_lines));
  for (MagneticLine& line : result.field_lines)
    for (Complex& P : line.path) P = geometry_.to_model(P);

  const Mesh coarse_mesh = make_mesh(geometry_, settings::coarse_polynomials);
  const Potential coarse(geometry_, coarse_mesh, solve_boundary(geometry_, coarse_mesh));
  result.accuracy = compare_gradients(potential_, coarse);
  result.accuracy.mean *= geometry_.scale;
  result.accuracy.max *= geometry_.scale;
  return result;
}

}  // namespace thbem
