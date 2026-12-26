#include "core/formulas/panel.hpp"

#include <cmath>
#include <utility>

namespace thbem {
namespace {

/// e^(2 pi i j / beta), exact where possible.
Complex unit_root(int j, int beta) {
  static const double half_sqrt3 = std::sqrt(0.75);
  static const Complex roots[5][4] = {{},
                                      {1.0},
                                      {1.0, -1.0},
                                      {1.0, {-0.5, half_sqrt3}, {-0.5, -half_sqrt3}},
                                      {1.0, {0, 1}, -1.0, {0, -1}}};
  return roots[beta][j];
}

/// z^(1/beta)
Complex root(Complex z, int beta) {
  switch (beta) {
    case 1: return z;
    case 2: return std::sqrt(z);
    case 4: return std::sqrt(std::sqrt(z));
    default: return z == 0.0 ? 0.0 : std::exp(std::log(z) / double(beta));
  }
}

/// A_k and B_k, the sums of L_k(x_j) and Q_k(x_j) over all x_j = 2 z_root e^(2 pi i j / beta) - 1.
/// each(j, x_j, Q) is called for every x_j.
template <class Each>
void sum_over_roots(Complex z_root, int beta, int p, ComplexRow& A, ComplexRow& B, Each each) {
  for (int k = 0; k < p; ++k) A[k] = B[k] = 0;
  ComplexRow Q, L;
  for (int j = 0; j < beta; ++j) {
    const Complex x = 2.0 * z_root * unit_root(j, beta) - 1.0;
    legendre_Q_and_L(x, p, Q, L);
    for (int k = 0; k < p; ++k) {
      A[k] += L[k];
      B[k] += Q[k];
    }
    A[0] -= ln2;
    each(j, x, Q);
  }
}

void no_derivative(int, Complex, const ComplexRow&) {}

/// N(P) = (P - a) + lambda (b - P)
Complex denominator(const PanelShape& panel, Complex P) { return (P - panel.a) + panel.lambda * (panel.b - P); }

/// S_k from A_k, common to all cases.
void finish_S(const PanelShape& panel, int p, const ComplexRow& A, Complex N, RealRow& S) {
  for (int k = 0; k < p; ++k) S[k] = -(A[k].real() - panel.alpha[k]) / (2 * pi);
  S[0] -= std::log(std::abs(N)) / (2 * pi);
}

void finish_D(const PanelShape& panel, int p, const ComplexRow& B, RealRow& D) {
  for (int k = 0; k < p; ++k) D[k] = panel.s / pi * (B[k].imag() - panel.gamma[k]);
}

}  // namespace

PanelShape make_panel_shape(Complex a, Complex b, Complex middle, int beta, double s, int p) {
  PanelShape panel{a, b, (middle - a) / (b - middle), beta, s, {}, {}};
  if (std::abs(panel.lambda - 1.0) < 1e-13) {
    panel.lambda = 1;
    return panel;
  }
  // Arc: alpha_k and gamma_k are the values at z_infinity, which belongs to the infinitely distant point.
  const Complex z_infinity = 1.0 / (1.0 - panel.lambda);
  ComplexRow A, B;
  sum_over_roots(root(z_infinity, beta), beta, p, A, B, no_derivative);
  for (int k = 0; k < p; ++k) {
    panel.alpha[k] = A[k].real();
    panel.gamma[k] = B[k].imag();
  }
  panel.alpha[0] += std::log(std::abs(1.0 - panel.lambda));
  return panel;
}

Complex zeta(const PanelShape& panel, double t) {
  return (panel.a * (1 - t) + panel.lambda * panel.b * t) / ((1 - t) + panel.lambda * t);
}

double t_of_x(const PanelShape& panel, double x) { return std::pow((1 + x) / 2, panel.beta); }

Complex point_at_x(const PanelShape& panel, double x) { return zeta(panel, t_of_x(panel, x)); }

double x_of_point(const PanelShape& panel, Complex P) {
  const double t = ((P - panel.a) / denominator(panel, P)).real();
  return 2 * std::pow(std::fmax(t, 0), 1.0 / panel.beta) - 1;
}

void panel_contribution(const PanelShape& panel, int p, Complex P, RealRow& S, RealRow& D) {
  const Complex N = denominator(panel, P);
  const Complex z = (P - panel.a) / N;
  ComplexRow A, B;
  sum_over_roots(root(z, panel.beta), panel.beta, p, A, B, no_derivative);
  finish_S(panel, p, A, N, S);
  finish_D(panel, p, B, D);
}

void panel_contribution(const PanelShape& panel, int p, Complex P, RealRow& S, RealRow& D, ComplexRow& dS, ComplexRow& dD) {
  const Complex N = denominator(panel, P);
  const Complex z = (P - panel.a) / N;
  const Complex z_root = root(z, panel.beta);
  const Complex dz = panel.lambda * (panel.b - panel.a) / (N * N);                        // z'(P)
  const Complex dz_root = panel.beta == 1 ? dz : z_root / (double(panel.beta) * z) * dz;  // derivative of z^(1/beta)

  for (int k = 0; k < p; ++k) dS[k] = dD[k] = 0;
  ComplexRow A, B, dQ;
  sum_over_roots(z_root, panel.beta, p, A, B, [&](int j, Complex x, const ComplexRow& Q) {
    const Complex dx = 2.0 * unit_root(j, panel.beta) * dz_root;
    legendre_Q_derivative(x, p, Q, dQ);
    for (int k = 0; k < p; ++k) {
      dS[k] += Q[k] * dx;
      dD[k] += dQ[k] * dx;
    }
  });
  dS[0] += (1.0 - panel.lambda) / N;

  const Complex factor_D = panel.s / (pi * Complex(0, 1));
  for (int k = 0; k < p; ++k) {
    dS[k] *= -1 / (2 * pi);
    dD[k] *= factor_D;
  }
  finish_S(panel, p, A, N, S);
  finish_D(panel, p, B, D);
}

void panel_contribution_on_itself(const PanelShape& panel, int p, double x, RealRow& S, RealRow& D) {
  ComplexRow A, B;
  sum_over_roots((1 + x) / 2, panel.beta, p, A, B, no_derivative);
  finish_S(panel, p, A, denominator(panel, point_at_x(panel, x)), S);
  legendre_P(x, p, D.data());
  for (int k = 0; k < p; ++k) D[k] = 0.5 * D[k] - panel.s / pi * panel.gamma[k];
}

}  // namespace thbem
