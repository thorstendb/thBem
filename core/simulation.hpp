// The entrance to the core for the trough: takes a model and runs all steps one after the other. Everything
// that comes out is in the lengths of the model, and voltages are relative to the reference electrode.
#pragma once

#include <vector>

#include "core/error.hpp"
#include "core/evaluation/accuracy.hpp"
#include "core/evaluation/electrodes.hpp"
#include "core/evaluation/equipotential.hpp"
#include "core/evaluation/field_lines.hpp"
#include "core/evaluation/potential.hpp"
#include "core/geometry/geometry.hpp"
#include "core/mesh/mesh.hpp"
#include "core/model/model.hpp"
#include "core/model/validation.hpp"

namespace thbem {

struct Result {
  std::vector<Equipotential> equipotentials;
  std::vector<Path> field_lines;
  std::vector<ElectrodeResult> electrodes;
  Accuracy accuracy;
};

class Simulation {
 public:
  /// Checks the model and solves the equations. Throws Error if that is not possible.
  explicit Simulation(const Model& model);
  Simulation(const Simulation&) = delete;
  Simulation& operator=(const Simulation&) = delete;

  /// Lines, voltages, currents and the accuracy.
  Result result() const;

  /// Voltage at a point; nan where there is none.
  double voltage_at(Complex P) const;

  /// Inside of a free electrode there is a voltage, but no water.
  bool is_in_electrode(Complex P) const;

  int unknowns() const { return unknowns_; }

 private:
  Model model_;
  Geometry geometry_;
  Mesh mesh_;
  int unknowns_;
  Potential potential_;
  double reference_;
};

}  // namespace thbem
