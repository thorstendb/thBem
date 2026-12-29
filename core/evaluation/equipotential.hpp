// Lines of constant voltage: a grid that is refined where necessary (marching squares), exact points on
// its edges and smooth curves in between. Section "Äquipotentiallinien" of the specification.
#pragma once

#include <vector>

#include "core/evaluation/line.hpp"
#include "core/evaluation/potential.hpp"

namespace thbem {

struct Equipotential {
  double voltage = 0;  // relative to the reference
  Path path;
};

/// Lines at all whole multiples of `spacing` relative to `reference`, between the lowest and the highest
/// voltage of the supply electrodes.
std::vector<Equipotential> equipotentials(const Potential& potential, double reference, double spacing);

struct VoltageRange {
  double lowest = 0, highest = 0;
};
/// The same for any range.
std::vector<Equipotential> equipotentials(const Potential& potential, double reference, double spacing, VoltageRange range);

}  // namespace thbem
