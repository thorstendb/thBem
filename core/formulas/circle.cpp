#include "core/formulas/circle.hpp"

#include <cmath>

namespace thbem {

double collocation_angle(int i, int M) { return 2 * pi * (i + 0.25) / wave_count(M); }

void circle_contribution(Complex center, double radius, int M, Complex P, bool on_circle, double* S, double* D) {
  const Complex r = radius / (P - center);
  const double sign = on_circle ? 0.5 : -0.5;
  S[0] = -radius * std::log(std::abs(P - center));
  D[0] = on_circle ? 1 : 0;
  Complex r_power = 1;  // r^k
  for (int k = 1; k <= M; ++k) {
    r_power *= r;
    S[2 * k - 1] = radius / (2 * k) * r_power.real();
    S[2 * k] = -radius / (2 * k) * r_power.imag();
    D[2 * k - 1] = sign * r_power.real();
    D[2 * k] = -sign * r_power.imag();
  }
}

VoltageAndGradient circle_outside(Complex center, double radius, const std::vector<double>& u, const std::vector<double>& q, Complex P) {
  const Complex r = radius / (P - center);
  double voltage = -radius * q[0] * std::log(std::abs(P - center));
  Complex derivative = -radius * q[0] / (P - center);  // W'
  Complex r_power = 1;
  for (int k = 1; k <= static_cast<int>(u.size()) / 2; ++k) {
    r_power *= r;
    // S q - D u for the cosine and the sine wave together
    const Complex term = (radius / (2 * k) * Complex(q[2 * k - 1], q[2 * k]) + 0.5 * Complex(u[2 * k - 1], u[2 * k])) * r_power;
    voltage += term.real();
    derivative -= double(k) / (P - center) * term;
  }
  return {voltage, std::conj(derivative)};
}

VoltageAndGradient circle_inside(Complex center, double radius, const std::vector<double>& u, Complex P) {
  const Complex r = (P - center) / radius;
  double voltage = u[0];
  Complex derivative = 0;
  Complex r_power = 1;  // r^(k-1)
  for (int k = 1; k <= static_cast<int>(u.size()) / 2; ++k) {
    const Complex wave(u[2 * k - 1], -u[2 * k]);
    derivative += double(k) / radius * wave * r_power;
    r_power *= r;
    voltage += (wave * r_power).real();
  }
  return {voltage, std::conj(derivative)};
}

VoltageAndGradient wire_inside(Complex center, double radius, double q0, Complex P) {
  const Complex r = (P - center) / radius;
  return {-radius * q0 * (std::log(radius) + (std::norm(r) - 1) / 2), -q0 * r};
}

double wave_sum(const std::vector<double>& waves, double phi) {
  double sum = waves[0];
  for (int k = 1; k <= static_cast<int>(waves.size()) / 2; ++k)
    sum += waves[2 * k - 1] * std::cos(k * phi) + waves[2 * k] * std::sin(k * phi);
  return sum;
}

}  // namespace thbem
