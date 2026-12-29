// A whole circle as part of the boundary of the water. Voltage u and flux q on it are sums of waves,
// which are numbered 0: constant, 2k-1: cos(k phi), 2k: sin(k phi). Section "Kreise" of the specification.
#pragma once

#include <vector>

#include "core/numbers.hpp"

namespace thbem {

/// Number of values for the waves 0 … M.
constexpr int wave_count(int M) { return 2 * M + 1; }

/// Angle of the i-th collocation point.
double collocation_angle(int i, int M);

/// S and D of all waves at a point P outside the circle, or on it if `on_circle` is set. On the circle D
/// contains the term u/2 of the equation on the boundary.
void circle_contribution(Complex center, double radius, int M, Complex P, bool on_circle, double* S, double* D);

/// Voltage and gradient at a point.
struct VoltageAndGradient {
  double voltage = 0;
  Complex gradient = 0;
};

/// Contribution of a circle with the waves u and q to a point outside.
VoltageAndGradient circle_outside(Complex center, double radius, const std::vector<double>& u, const std::vector<double>& q, Complex P);

/// Voltage inside a conducting circle with the waves u on its edge.
VoltageAndGradient circle_inside(Complex center, double radius, const std::vector<double>& u, Complex P);

/// Potential inside a wire whose surface has the flux q_0, section "Quellen". Outside it is circle_outside.
VoltageAndGradient wire_inside(Complex center, double radius, double q0, Complex P);

/// Sum of the waves at the angle phi.
double wave_sum(const std::vector<double>& waves, double phi);

}  // namespace thbem
