// Entrance to the core for the magnetic field, like `simulation` for the trough: takes a model and runs all
// steps one after the other. Everything that comes out is in cm and millitesla.
#pragma once

#include <vector>

#include "core/evaluation/accuracy.hpp"
#include "core/evaluation/magnetic_field.hpp"
#include "core/evaluation/potential.hpp"
#include "core/geometry/geometry.hpp"
#include "core/mesh/mesh.hpp"
#include "core/model/magnet_model.hpp"
#include "core/model/validation.hpp"

namespace thbem {

struct MagnetResult {
  std::vector<MagneticLine> field_lines;
  std::vector<ProbeResult> probes;
  Accuracy accuracy;
};

class MagnetSimulation {
 public:
  /// Checks the model and solves the equations. Throws Error if that is not possible.
  explicit MagnetSimulation(const MagnetModel& model);
  MagnetSimulation(const MagnetSimulation&) = delete;
  MagnetSimulation& operator=(const MagnetSimulation&) = delete;

  MagnetResult result() const;

  /// B in millitesla as x + iy.
  Complex field_at(Complex P) const { return magnetic_field_at(potential_, P); }

  const Potential& potential() const { return potential_; }

 private:
  MagnetModel model_;
  Geometry geometry_;
  Mesh mesh_;
  Potential potential_;
};

}  // namespace thbem
