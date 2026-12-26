// Legendre polynomials P_k, Gauss points, the Legendre functions of the second kind Q_k and their
// antiderivatives L_k. Section "Beitrag eines Randstücks" of the specification.
#pragma once

#include <array>
#include <vector>

#include "core/numbers.hpp"
#include "core/settings.hpp"

namespace thbem {

/// Values for k = 0, 1, 2 … One or two more than there are polynomials, because L_k needs Q_{k+1}.
using RealRow = std::array<double, settings::maximum_polynomials + 2>;
using ComplexRow = std::array<Complex, settings::maximum_polynomials + 2>;

/// P_0(x) … P_{count-1}(x)
void legendre_P(double x, int count, double* P);

/// Sum of c_k P_k(x) for k < p.
double legendre_sum(const RealRow& c, int p, double x);

/// Points x and weights for integrals from -1 to 1. The points are the zeros of P_n, in rising order.
struct GaussRule {
  std::vector<double> x, weight;
};
GaussRule gauss_rule(int n);

/// Q_0 … Q_p and L_0 … L_{p-1} for complex x.
void legendre_Q_and_L(Complex x, int p, ComplexRow& Q, ComplexRow& L);

/// Derivatives Q'_0 … Q'_{p-1} from Q_0 … Q_{p-1}.
void legendre_Q_derivative(Complex x, int p, const ComplexRow& Q, ComplexRow& dQ);

}  // namespace thbem
