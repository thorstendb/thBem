// Table of voltages on a grid, format hbem-area-data 1.0. Section "Spannungstabelle" of the specification.
#pragma once

#include <string>

#include "core/simulation.hpp"

namespace thbem {

std::string voltage_table(const Simulation& simulation, const Trough& trough, const std::string& name);

}  // namespace thbem
