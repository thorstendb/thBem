// Currents of the electrodes and the voltages shown to the user.
// Sections "Elektroden" and "Messelektroden" of the specification.
#pragma once

#include <string>
#include <vector>

#include "core/evaluation/potential.hpp"
#include "core/model/model.hpp"

namespace thbem {

struct ElectrodeResult {
  std::string id;
  double voltage = 0;  // relative to the reference electrode
  double current = 0;  // into the water, for conductivity 1
};

/// Voltage of the reference electrode, 0 if there is none.
double reference_voltage(const Model& model, const Potential& potential);

std::vector<ElectrodeResult> electrode_results(const Model& model, const Potential& potential);

/// Sum of all currents divided by the sum of their amounts. It should be zero.
double relative_current_sum(const std::vector<ElectrodeResult>& electrodes);

}  // namespace thbem
