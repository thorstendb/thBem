// Shows how accurate a calculation is by comparing it with a coarser one.
// Section "Genauigkeit" of the specification.
#pragma once

#include "core/evaluation/potential.hpp"

namespace thbem {

struct Accuracy {
  double mean = 0, max = 0;  // difference on a grid, in volts or for magnets in millitesla
};

Accuracy compare(const Potential& fine, const Potential& coarse);

/// Difference of the gradients instead of the voltages, in scaled lengths.
Accuracy compare_gradients(const Potential& fine, const Potential& coarse);

}  // namespace thbem
