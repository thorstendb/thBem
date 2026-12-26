#include "core/formulas/far_field.hpp"
#include "tests/check.hpp"

using namespace thbem;

// The series and the exact formulas must agree everywhere beyond the limit of 2.5 h, also right behind it.
TEST(series_agrees_with_the_exact_formulas) {
  const int p = 10;
  const RealRow u{30, -4, 2, 1.5, -0.7, 0.4, 0.3, -0.2, 0.1, 0.05};
  const RealRow q{12, 7, -5, 3, -2, 1, 0.8, -0.5, 0.3, 0.1};
  const Complex a(0.1, -0.2), b(0.5, 0.1);
  for (int beta = 1; beta <= 4; ++beta) {
    for (double s : {1.0, -1.0}) {
      for (double bend : {0.0, 0.15, -0.2}) {
        const PanelShape panel = make_panel_shape(a, b, (a + b) / 2.0 + bend * Complex(0, 1) * (b - a), beta, s, p);
        const FarSeries series = make_far_series(panel, p, u, q);
        for (double distance : {2.5001, 2.6, 3.0, 5.0, 40.0}) {
          for (double angle = 0; angle < 6.2; angle += 0.3) {
            const Complex P = series.m + std::polar(distance * series.h, angle);
            CHECK(is_far(series, P));
            RealRow S, D;
            ComplexRow dS, dD;
            panel_contribution(panel, p, P, S, D, dS, dD);
            double voltage = 0;
            Complex derivative = 0;
            for (int k = 0; k < p; ++k) {
              voltage += S[k] * q[k] - D[k] * u[k];
              derivative += dS[k] * q[k] - dD[k] * u[k];
            }
            const VoltageAndGradient far = evaluate(series, P);
            CHECK_NEAR(far.voltage, voltage, 5e-8);
            CHECK_NEAR(std::abs(far.gradient - std::conj(derivative)), 0, 1e-6);
          }
        }
        CHECK(!is_far(series, series.m + std::polar(2.4999 * series.h, 1.0)));
      }
    }
  }
}
