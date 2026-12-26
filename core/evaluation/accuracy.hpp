// Shows how accurate a calculation is by comparing it with a coarser one.
// Section "Genauigkeit" of the specification.
#pragma once

#include "core/evaluation/potential.hpp"

namespace thbem {

struct Accuracy {
  double mean = 0, max = 0;  // difference in volts on a grid
};

Accuracy compare(const Potential& fine, const Potential& coarse);

}  // namespace thbem
