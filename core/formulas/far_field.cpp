#include "core/formulas/far_field.hpp"

#include <algorithm>
#include <cmath>

namespace thbem {

FarSeries make_far_series(const PanelShape& panel, int p, const RealRow& u, const RealRow& q) {
  static const GaussRule gauss = gauss_rule(settings::far_gauss_points);

  FarSeries series;
  series.m = zeta(panel, 0.5);
  for (double t : {0.0, 0.25, 0.75, 1.0}) series.h = std::max(series.h, std::abs(zeta(panel, t) - series.m));

  std::array<Complex, settings::far_terms + 1> a{}, b{};
  for (std::size_t i = 0; i < gauss.x.size(); ++i) {
    const double x = gauss.x[i];
    const double t = t_of_x(panel, x);
    const double dt = panel.beta * std::pow((1 + x) / 2, panel.beta - 1) / 2;
    const Complex N = (1 - t) + panel.lambda * t;
    const Complex dzeta = panel.s * panel.lambda * (panel.b - panel.a) / (N * N) * dt * gauss.weight[i];
    const double q_ds = 0.5 * legendre_sum(q, p, x) * gauss.weight[i];
    const double u_x = legendre_sum(u, p, x);
    const Complex distance = zeta(panel, t) - series.m;
    Complex power = 1;  // (zeta - m)^k
    for (int k = 0; k <= settings::far_terms; ++k) {
      a[k] += q_ds * power;
      b[k] += u_x * power * dzeta;
      power *= distance;
    }
  }
  series.a0 = a[0].real();
  for (int k = 1; k <= settings::far_terms; ++k) series.c[k] = a[k] / double(k) + Complex(0, 1) * b[k - 1];
  return series;
}

VoltageAndGradient evaluate(const FarSeries& series, Complex P) {
  const Complex v = 1.0 / (P - series.m);
  const double distance_squared = std::norm(P - series.m);
  const double digits_per_term = 0.5 * std::log(distance_squared / (series.h * series.h));
  const int K = std::min(settings::far_terms, 1 + static_cast<int>(settings::far_digits / digits_per_term));

  Complex sum = 0;         // sum of c_k v^k
  Complex derivative = 0;  // sum of k c_k v^k
  for (int k = K; k >= 1; --k) {
    sum = (sum + series.c[k]) * v;
    derivative = (derivative + double(k) * series.c[k]) * v;
  }
  const double voltage = -(series.a0 * 0.5 * std::log(distance_squared) - sum.real()) / (2 * pi);
  const Complex dW = -(series.a0 + derivative) * v / (2 * pi);
  return {voltage, std::conj(dW)};
}

}  // namespace thbem
