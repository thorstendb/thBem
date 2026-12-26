// Field lines from one electrode to the next, with the same current between any two of them.
// Section "Feldlinien" of the specification.
#pragma once

#include <vector>

#include "core/evaluation/line.hpp"
#include "core/evaluation/potential.hpp"

namespace thbem {

/// `count` lines start at the supply electrodes; measuring electrodes with a size get additional ones.
std::vector<Path> field_lines(const Potential& potential, int count);

}  // namespace thbem
