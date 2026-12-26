#include "core/formulas/legendre.hpp"

#include <algorithm>
#include <cmath>

namespace thbem {

void legendre_P(double x, int count, double* P) {
  if (count > 0) P[0] = 1;
  if (count > 1) P[1] = x;
  for (int k = 1; k + 1 < count; ++k) P[k + 1] = ((2 * k + 1) * x * P[k] - k * P[k - 1]) / (k + 1);
}

double legendre_sum(const RealRow& c, int p, double x) {
  double previous = 1, current = x;  // P_{k-1} and P_k
  double sum = c[0] + (p > 1 ? c[1] * x : 0);
  for (int k = 1; k + 1 < p; ++k) {
    const double next = ((2 * k + 1) * x * current - k * previous) / (k + 1);
    previous = current;
    current = next;
    sum += c[k + 1] * current;
  }
  return sum;
}

GaussRule gauss_rule(int n) {
  GaussRule rule{std::vector<double>(n), std::vector<double>(n)};
  std::vector<double> P(n + 1);
  for (int i = 0; i < n; ++i) {
    double x = std::cos(pi * (n - i - 0.25) / (n + 0.5));  // close to the zero, the rest is Newton's method
    double derivative = 0;
    for (int step = 0; step < 10; ++step) {
      legendre_P(x, n + 1, P.data());
      derivative = n * (x * P[n] - P[n - 1]) / (x * x - 1);
      x -= P[n] / derivative;
    }
    rule.x[i] = x;
    rule.weight[i] = 2 / ((1 - x * x) * derivative * derivative);
  }
  return rule;
}

void legendre_Q_and_L(Complex x, int p, ComplexRow& Q, ComplexRow& L) {
  const Complex log_plus = std::log(x + 1.0);
  const Complex log_minus = std::log(x - 1.0);
  const Complex Q0 = 0.5 * (log_plus - log_minus);

  const Complex root = std::sqrt(x - 1.0) * std::sqrt(x + 1.0);
  const double rho = std::sqrt(std::max(std::norm(x + root), std::norm(x - root)));  // w = x + root, 1/w = x - root

  if (p * std::log(rho) < std::log(100.0)) {
    // Upwards. Rounding errors grow like rho^p, which is harmless here.
    Q[0] = Q0;
    Q[1] = x * Q0 - 1.0;
    for (int k = 1; k < p; ++k) Q[k + 1] = ((2 * k + 1.0) * x * Q[k] - double(k) * Q[k - 1]) / (k + 1.0);
  } else {
    // Downwards from a sufficiently high index M with arbitrary start values, then scaled to match Q_0.
    const int M = p + 2 + static_cast<int>(settings::far_digits / std::log(rho));
    Complex above = 0, current = 1e-30;  // Q_{M+1} and Q_M
    for (int k = M; k > 0; --k) {
      const Complex below = ((2 * k + 1.0) * x * current - (k + 1.0) * above) / double(k);
      above = current;
      current = below;
      if (k - 1 <= p) Q[k - 1] = current;
    }
    const Complex scale = Q0 / Q[0];
    for (int k = 0; k <= p; ++k) Q[k] *= scale;
  }

  L[0] = 0.5 * ((x + 1.0) * log_plus - (x - 1.0) * log_minus) - 1.0;
  for (int k = 1; k < p; ++k) L[k] = (Q[k + 1] - Q[k - 1]) / (2 * k + 1.0);
}

void legendre_Q_derivative(Complex x, int p, const ComplexRow& Q, ComplexRow& dQ) {
  const Complex factor = 1.0 / (x * x - 1.0);
  dQ[0] = -factor;
  for (int k = 1; k < p; ++k) dQ[k] = double(k) * (x * Q[k] - Q[k - 1]) * factor;
}

}  // namespace thbem
