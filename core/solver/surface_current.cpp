#include "core/solver/surface_current.hpp"

namespace thbem {

RealRow surface_current(const PanelShape& panel, const Magnetization& magnetization, int p) {
  static const GaussRule gauss = gauss_rule(settings::far_gauss_points);
  RealRow q{};
  for (std::size_t i = 0; i < gauss.x.size(); ++i) {
    const double t = (1 + gauss.x[i]) / 2;  // edges of magnets have no corner exponent
    const Complex N = (1 - t) + panel.lambda * t;
    const Complex dzeta = panel.s * panel.lambda * (panel.b - panel.a) / (N * N) * 0.5;  // d zeta / dx
    const double current = dot(magnetization.at(zeta(panel, t)), dzeta);
    RealRow P;
    legendre_P(gauss.x[i], p, P.data());
    for (int k = 0; k < p; ++k) q[k] += (2 * k + 1) * gauss.weight[i] * current * P[k];
  }
  return q;
}

}  // namespace thbem
