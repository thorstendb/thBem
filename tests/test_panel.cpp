// Checks the exact formulas for panels against numerical integration.
#include "core/formulas/panel.hpp"
#include "tests/check.hpp"
#include "tests/numerical.hpp"

using namespace thbem;

static const int p = 10;

static double P_k(int k, double x) {
  double values[32];
  legendre_P(x, k + 1, values);
  return values[k];
}

static std::vector<PanelShape> examples() {
  std::vector<PanelShape> panels;
  const Complex a(0.1, -0.2), b(0.9, 0.5);
  const Complex center(0.2, 0.9);  // for the arcs
  const double radius = 0.7, start = -1.2, end = 0.3;
  for (int beta = 1; beta <= 4; ++beta) {
    for (double s : {1.0, -1.0}) {
      panels.push_back(make_panel_shape(a, b, (a + b) / 2.0, beta, s, p));
      panels.push_back(make_panel_shape(center + std::polar(radius, start), center + std::polar(radius, end),
                                        center + std::polar(radius, (start + end) / 2), beta, s, p));
      panels.push_back(make_panel_shape(center + std::polar(radius, end), center + std::polar(radius, start),
                                        center + std::polar(radius, (start + end) / 2), beta, s, p));
    }
  }
  return panels;
}

/// d zeta / dx
static Complex slope(const PanelShape& panel, double x) {
  const double t = t_of_x(panel, x), dt = panel.beta * std::pow((1 + x) / 2, panel.beta - 1) / 2;
  const Complex N = (1 - t) + panel.lambda * t;
  return panel.lambda * (panel.b - panel.a) / (N * N) * dt;
}

TEST(shape_of_a_panel) {
  const Complex center(0.2, 0.9);
  const PanelShape arc = make_panel_shape(center + 0.7, center + Complex(0, 0.7), center + std::polar(0.7, pi / 4), 2, 1, p);
  for (double x : {-1.0, -0.6, 0.1, 0.8, 1.0}) {
    CHECK_NEAR(std::abs(point_at_x(arc, x) - center), 0.7, 1e-15);
    CHECK_NEAR(x_of_point(arc, point_at_x(arc, x)), x, 1e-7);
  }
  CHECK_NEAR(std::abs(zeta(arc, 0.5) - (center + std::polar(0.7, pi / 4))), 0, 1e-15);
  const PanelShape line = make_panel_shape(0, 2, 1, 3, 1, p);
  CHECK_NEAR(point_at_x(line, 0).real(), 2 * 0.125, 1e-15);  // t = (1/2)^3
}

// S_k = integral of G q ds with q ds = P_k dx / 2,  D_k = integral of dG/dn P_k ds
TEST(contributions_agree_with_numerical_integration) {
  for (const PanelShape& panel : examples()) {
    for (Complex P : {Complex(0.3, 0.4), Complex(0.95, 0.75), Complex(-0.3, -0.5), Complex(2, 3), Complex(0.55, 0.05)}) {
      RealRow S, D;
      panel_contribution(panel, p, P, S, D);
      for (int k = 0; k < p; ++k) {
        const double S_numerical = test::integrate([&](double x) {
          return -std::log(std::abs(P - point_at_x(panel, x))) / (2 * pi) * P_k(k, x) / 2;
        });
        const double D_numerical = test::integrate([&](double x) {
          // dG/dn ds is the angle under which P sees the piece ds, divided by -2 pi. Clockwise is positive.
          return -panel.s / (2 * pi) * (slope(panel, x) / (point_at_x(panel, x) - P)).imag() * P_k(k, x);
        });
        CHECK_NEAR(S[k], S_numerical, 2e-11);
        CHECK_NEAR(D[k], D_numerical, 2e-11);
      }
    }
  }
}

TEST(derivatives_agree_with_differences) {
  const double step = 1e-5;
  for (const PanelShape& panel : examples()) {
    for (Complex P : {Complex(0.3, 0.4), Complex(0.95, 0.75), Complex(-2, 1)}) {
      RealRow S, D, S1, D1, S2, D2;
      ComplexRow dS, dD, unused_S, unused_D;
      panel_contribution(panel, p, P, S, D, dS, dD);
      RealRow S_only, D_only;
      panel_contribution(panel, p, P, S_only, D_only);
      for (Complex direction : {Complex(1, 0), Complex(0, 1)}) {
        panel_contribution(panel, p, P + step * direction, S1, D1, unused_S, unused_D);
        panel_contribution(panel, p, P - step * direction, S2, D2, unused_S, unused_D);
        for (int k = 0; k < p; ++k) {
          CHECK_NEAR(dot(std::conj(dS[k]), direction), (S1[k] - S2[k]) / (2 * step), 1e-6);
          CHECK_NEAR(dot(std::conj(dD[k]), direction), (D1[k] - D2[k]) / (2 * step), 2e-6);
        }
      }
      for (int k = 0; k < p; ++k) {
        CHECK_NEAR(S[k], S_only[k], 0);
        CHECK_NEAR(D[k], D_only[k], 0);
      }
    }
  }
}

// Approaching the panel from its region, D tends to D_on_itself − P_k(x). The voltage S is continuous.
TEST(values_on_the_panel_are_the_limit_from_nearby) {
  for (const PanelShape& panel : examples()) {
    for (double x : {-0.7, 0.05, 0.6}) {
      RealRow S_on, D_on, S, D;
      panel_contribution_on_itself(panel, p, x, S_on, D_on);
      const Complex tangent = panel.s * slope(panel, x) / std::abs(slope(panel, x));
      const Complex P = point_at_x(panel, x) + 1e-9 * Complex(0, 1) * tangent;  // the region is on the left
      panel_contribution(panel, p, P, S, D);
      for (int k = 0; k < p; ++k) {
        CHECK_NEAR(S[k], S_on[k], 1e-6);
        CHECK_NEAR(D[k], D_on[k] - P_k(k, x), 1e-5);
      }
    }
  }
}

TEST(constant_panel_gives_the_textbook_formula) {
  // One polynomial on a straight line: the potential of a uniformly charged line.
  const PanelShape panel = make_panel_shape(-1, 1, 0, 1, 1, 1);
  RealRow S, D;
  const double x = 0.4, y = 0.9;
  panel_contribution(panel, 1, Complex(x, y), S, D);
  const double r1 = std::hypot(x + 1, y), r2 = std::hypot(x - 1, y);
  const double angle = std::atan2(y, x - 1) - std::atan2(y, x + 1);
  const double integral = (x + 1) * std::log(r1) - (x - 1) * std::log(r2) - 2 + y * angle;
  CHECK_NEAR(S[0], -integral / (2 * pi) / 2, 1e-15);  // q ds = dx / 2 on a panel of length 2
  CHECK_NEAR(D[0], -angle / (2 * pi), 1e-15);
}
