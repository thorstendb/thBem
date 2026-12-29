// What is shown of a magnetic field: its lines, and strength and direction at the probes. The potential
// holds the vector potential A. Section "Feldlinien von Magneten" of the specification.
#pragma once

#include <string>
#include <vector>

#include "core/evaluation/line.hpp"
#include "core/evaluation/potential.hpp"
#include "core/model/magnet_model.hpp"

namespace thbem {

struct MagneticLine {
  double potential = 0;  // in millitesla · cm
  Path path;             // runs in the direction of the field
};

/// About `count` lines with the same flux between neighbours. None if there is no field.
std::vector<MagneticLine> magnetic_lines(const Potential& potential, int count);

/// B in millitesla at a point of the model, as x + iy.
Complex magnetic_field_at(const Potential& potential, Complex P);

struct ProbeResult {
  std::string id;
  Complex field;
};
std::vector<ProbeResult> probe_results(const MagnetModel& model, const Potential& potential);

}  // namespace thbem
