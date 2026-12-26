// Numerical integration as an independent check of the formulas.
#pragma once

#include <functional>

#include "core/formulas/legendre.hpp"

namespace thbem::test {

/// Integral of f from -1 to 1 with 40 Gauss points on each of 64 pieces.
inline double integrate(const std::function<double(double)>& f) {
  static const GaussRule gauss = gauss_rule(40);
  const int pieces = 64;
  double sum = 0;
  for (int piece = 0; piece < pieces; ++piece) {
    const double middle = -1 + (piece + 0.5) * 2 / pieces;
    for (std::size_t i = 0; i < gauss.x.size(); ++i) sum += gauss.weight[i] / pieces * f(middle + gauss.x[i] / pieces);
  }
  return sum;
}

}  // namespace thbem::test
