#include "core/mesh/corner_exponent.hpp"

#include <cmath>

#include "core/numbers.hpp"
#include "core/settings.hpp"

namespace thbem {

int corner_exponent(double omega, bool mixed) {
  if (!mixed && std::abs(omega - pi) < settings::almost_straight_degrees * pi / 180) return 1;
  const double mu = mixed ? pi / (2 * omega) : pi / omega;
  for (int beta = 1; beta <= settings::maximum_beta; ++beta)
    if (std::abs(beta * mu - std::round(beta * mu)) < 0.01) return beta;
  return mu > settings::maximum_beta ? 1 : settings::maximum_beta;
}

}  // namespace thbem
