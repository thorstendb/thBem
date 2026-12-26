#include "core/formulas/legendre.hpp"
#include "tests/check.hpp"
#include "tests/numerical.hpp"

using namespace thbem;

static double P(int k, double x) {
  double values[32];
  legendre_P(x, k + 1, values);
  return values[k];
}

TEST(first_polynomials) {
  for (double x : {-1.0, -0.3, 0.0, 0.77, 1.0}) {
    CHECK_NEAR(P(0, x), 1, 0);
    CHECK_NEAR(P(1, x), x, 0);
    CHECK_NEAR(P(2, x), (3 * x * x - 1) / 2, 1e-15);
    CHECK_NEAR(P(5, x), (63 * std::pow(x, 5) - 70 * std::pow(x, 3) + 15 * x) / 8, 1e-14);
  }
}

TEST(sum_of_polynomials) {
  const RealRow c{0.3, -1.2, 0.7, 2.5};
  CHECK_NEAR(legendre_sum(c, 4, 0.41), 0.3 - 1.2 * 0.41 + 0.7 * P(2, 0.41) + 2.5 * P(3, 0.41), 1e-15);
  CHECK_NEAR(legendre_sum(c, 1, 0.41), 0.3, 0);
}

TEST(gauss_rules_integrate_polynomials_exactly) {
  for (int n : {1, 2, 3, 8, 10, 20, 32}) {
    const GaussRule rule = gauss_rule(n);
    for (int power = 0; power < 2 * n; ++power) {
      double sum = 0;
      for (int i = 0; i < n; ++i) sum += rule.weight[i] * std::pow(rule.x[i], power);
      CHECK_NEAR(sum, power % 2 ? 0 : 2.0 / (power + 1), 1e-14);
    }
    for (int i = 1; i < n; ++i) CHECK(rule.x[i - 1] < rule.x[i]);
  }
}

// Q_k(x) = 1/2 · integral of P_k(t) / (x − t) dt (Neumann's formula)
TEST(Q_agrees_with_the_integral) {
  const int p = 20;
  for (Complex x : {Complex(1.3, 0.2), Complex(-0.2, 0.3), Complex(0.4, -0.15), Complex(-1.1, -0.05), Complex(3, 4), Complex(40, -7), Complex(-900, 30), Complex(2.5, 0)}) {
    ComplexRow Q, L;
    legendre_Q_and_L(x, p, Q, L);
    for (int k = 0; k <= p; ++k) {
      const double re = test::integrate([&](double t) { return (0.5 * P(k, t) / (x - t)).real(); });
      const double im = test::integrate([&](double t) { return (0.5 * P(k, t) / (x - t)).imag(); });
      CHECK_NEAR(Q[k].real(), re, 1e-13);
      CHECK_NEAR(Q[k].imag(), im, 1e-13);
    }
  }
}

// The derivative of L_k is Q_k, and L_k vanishes far away except for the logarithm in L_0.
TEST(L_is_the_antiderivative_of_Q) {
  const int p = 12;
  const double step = 1e-4;
  for (Complex x : {Complex(1.3, 0.2), Complex(-0.2, 0.3), Complex(5, -3)}) {
    ComplexRow Q, L, Q_right, L_right, Q_left, L_left, dQ;
    legendre_Q_and_L(x, p, Q, L);
    legendre_Q_and_L(x + step, p, Q_right, L_right);
    legendre_Q_and_L(x - step, p, Q_left, L_left);
    legendre_Q_derivative(x, p, Q, dQ);
    for (int k = 0; k < p; ++k) {
      CHECK_NEAR(std::abs((L_right[k] - L_left[k]) / (2 * step) - Q[k]), 0, 1e-5);
      CHECK_NEAR(std::abs((Q_right[k] - Q_left[k]) / (2 * step) - dQ[k]), 0, 1e-4);
    }
  }
  ComplexRow Q, L;
  legendre_Q_and_L(Complex(1e6, 0), p, Q, L);
  CHECK_NEAR(std::abs(L[0] - std::log(1e6)), 0, 1e-9);
  CHECK_NEAR(std::abs(L[3]), 0, 1e-12);
}

TEST(both_directions_of_the_recursion_agree) {
  // On both sides of the limit rho^p = 100 the values must continue smoothly.
  const int p = 10;
  const double rho = std::pow(100.0, 1.0 / p);
  for (double angle = 0.1; angle < 6.28; angle += 0.5) {
    ComplexRow Q_up, Q_down, L;
    const auto x = [&](double r) { const Complex w = std::polar(r, angle); return 0.5 * (w + 1.0 / w); };
    legendre_Q_and_L(x(rho * (1 - 1e-13)), p, Q_up, L);
    legendre_Q_and_L(x(rho * (1 + 1e-13)), p, Q_down, L);
    for (int k = 0; k <= p; ++k) CHECK_NEAR(std::abs(Q_up[k] - Q_down[k]), 0, 3e-12);
  }
}
