#include "core/formulas/circle.hpp"
#include "tests/check.hpp"
#include "tests/numerical.hpp"

using namespace thbem;

static const Complex center(0.3, -0.2);
static const double radius = 0.45;
static const int M = 5;

static double wave(int number, double phi) {
  if (number == 0) return 1;
  const int k = (number + 1) / 2;
  return number % 2 ? std::cos(k * phi) : std::sin(k * phi);
}

// The boundary runs clockwise around the circle, the normal points from the water to the center.
TEST(contributions_agree_with_numerical_integration) {
  for (Complex P : {Complex(1, 0.1), Complex(-0.4, 0.4), Complex(0.3, -3)}) {
    std::vector<double> S(wave_count(M)), D(wave_count(M));
    circle_contribution(center, radius, M, P, false, S.data(), D.data());
    for (int number = 0; number < wave_count(M); ++number) {
      const auto point = [&](double t) { return center + std::polar(radius, pi * t); };
      const double S_numerical = test::integrate([&](double t) {
        return -std::log(std::abs(P - point(t))) / (2 * pi) * wave(number, pi * t) * radius * pi;
      });
      const double D_numerical = test::integrate([&](double t) {
        const Complex normal = -std::polar(1.0, pi * t), r = point(t) - P;
        return -dot(r, normal) / std::norm(r) / (2 * pi) * wave(number, pi * t) * radius * pi;
      });
      CHECK_NEAR(S[number], S_numerical, 1e-12);
      CHECK_NEAR(D[number], D_numerical, 1e-12);
    }
  }
}

TEST(values_on_the_circle_are_the_limit_from_outside) {
  std::vector<double> S_on(wave_count(M)), D_on(wave_count(M)), S(wave_count(M)), D(wave_count(M));
  const double phi = 0.7;
  circle_contribution(center, radius, M, center + std::polar(radius, phi), true, S_on.data(), D_on.data());
  circle_contribution(center, radius, M, center + std::polar(radius * (1 + 1e-10), phi), false, S.data(), D.data());
  for (int number = 0; number < wave_count(M); ++number) {
    CHECK_NEAR(S[number], S_on[number], 1e-8);
    CHECK_NEAR(D[number], D_on[number] - wave(number, phi), 1e-8);
  }
}

/// The current of a wire is spread evenly over its area, which is integrated here numerically.
TEST(inside_a_wire) {
  const double q0 = 1.7, current = 2 * pi * radius * q0;
  const Complex P = center + Complex(0.1, 0.2);
  const double r = std::abs(P - center);
  // A ring of radius s has the same potential everywhere inside of it, outside it acts like its center.
  const double expected = test::integrate([&](double t) {
    const double s = radius * (1 + t) / 2;
    return -std::log(std::max(r, s)) / (2 * pi) * current * 2 * s / (radius * radius) * radius / 2;
  });
  const VoltageAndGradient result = wire_inside(center, radius, q0, P);
  CHECK_NEAR(result.voltage, expected, 1e-4);  // the integrand has a kink
  const double step = 1e-5;
  const auto voltage = [&](Complex Q) { return wire_inside(center, radius, q0, Q).voltage; };
  CHECK_NEAR(result.gradient.real(), (voltage(P + step) - voltage(P - step)) / (2 * step), 1e-9);
  CHECK_NEAR(result.gradient.imag(), (voltage(P + Complex(0, step)) - voltage(P - Complex(0, step))) / (2 * step), 1e-9);
  const Complex edge = center + std::polar(radius, 0.7);
  const VoltageAndGradient outside = circle_outside(center, radius, {0}, {q0}, edge), inside = wire_inside(center, radius, q0, edge);
  CHECK_NEAR(inside.voltage, outside.voltage, 1e-14);
  CHECK_NEAR(std::abs(inside.gradient - outside.gradient), 0, 1e-14);
}

TEST(sum_outside_agrees_with_the_single_waves) {
  std::vector<double> u, q, S(wave_count(M)), D(wave_count(M));
  for (int i = 0; i < wave_count(M); ++i) u.push_back(0.3 * i - 1), q.push_back(2 - 0.7 * i);
  const Complex P(-0.4, 0.5);
  circle_contribution(center, radius, M, P, false, S.data(), D.data());
  double expected = 0;
  for (int i = 0; i < wave_count(M); ++i) expected += S[i] * q[i] - D[i] * u[i];
  const VoltageAndGradient result = circle_outside(center, radius, u, q, P);
  CHECK_NEAR(result.voltage, expected, 1e-14);
  const double step = 1e-5;
  const auto voltage = [&](Complex Q) { return circle_outside(center, radius, u, q, Q).voltage; };
  CHECK_NEAR(result.gradient.real(), (voltage(P + step) - voltage(P - step)) / (2 * step), 1e-7);
  CHECK_NEAR(result.gradient.imag(), (voltage(P + Complex(0, step)) - voltage(P - Complex(0, step))) / (2 * step), 1e-7);
}

TEST(inside_the_waves_continue_harmonically) {
  const std::vector<double> u{1.5, 0.4, -0.8, 0.2, 0.3, -0.1, 0.6, 0, 0.1, 0.05, -0.2};
  for (double phi : {0.2, 1.9, 4.4})
    CHECK_NEAR(circle_inside(center, radius, u, center + std::polar(radius, phi)).voltage, wave_sum(u, phi), 1e-14);
  const auto voltage = [&](Complex P) { return circle_inside(center, radius, u, P).voltage; };
  CHECK_NEAR(voltage(center), 1.5, 1e-15);
  const Complex P = center + Complex(0.1, -0.2);
  const double step = 1e-4;
  const double laplacian = voltage(P + step) + voltage(P - step) + voltage(P + Complex(0, step)) + voltage(P - Complex(0, step)) - 4 * voltage(P);
  CHECK_NEAR(laplacian / (step * step), 0, 1e-5);
  const Complex gradient = circle_inside(center, radius, u, P).gradient;
  CHECK_NEAR(gradient.real(), (voltage(P + step) - voltage(P - step)) / (2 * step), 1e-6);
  CHECK_NEAR(gradient.imag(), (voltage(P + Complex(0, step)) - voltage(P - Complex(0, step))) / (2 * step), 1e-6);
}
