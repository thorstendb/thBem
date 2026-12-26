// A panel ("Randstück") is a straight line or an arc of at most 90 degrees. This module knows its shape
// zeta(t) and calculates the contributions S_k and D_k of its Legendre polynomials to the voltage at a
// point, and their derivatives. Sections "Randstücke", "Beitrag eines Randstücks" and "Spannung und
// Feld an einem Punkt" of the specification.
#pragma once

#include "core/formulas/legendre.hpp"
#include "core/numbers.hpp"

namespace thbem {

struct PanelShape {
  Complex a, b;            // ends; a corner is always at a
  Complex lambda = 1;      // shape: 1 for a straight line
  int beta = 1;            // corner exponent
  double s = 1;            // 1 if the boundary runs from a to b, otherwise -1
  RealRow alpha{}, gamma{};  // constants of an arc, zero for a straight line
};

/// `middle` is the point halfway along the panel. `p` is the number of polynomials.
PanelShape make_panel_shape(Complex a, Complex b, Complex middle, int beta, double s, int p);

/// Point of the panel for t from 0 to 1.
Complex zeta(const PanelShape& panel, double t);

/// t = ((1+x)/2)^beta and the point of the panel for x from -1 to 1.
double t_of_x(const PanelShape& panel, double x);
Complex point_at_x(const PanelShape& panel, double x);

/// The x that belongs to a point P on the panel.
double x_of_point(const PanelShape& panel, Complex P);

/// S_k(P) and D_k(P) for a point that is not on the panel.
void panel_contribution(const PanelShape& panel, int p, Complex P, RealRow& S, RealRow& D);

/// The same with the derivatives W'(P). The gradient of a contribution is the conjugate of W'.
void panel_contribution(const PanelShape& panel, int p, Complex P, RealRow& S, RealRow& D, ComplexRow& dS, ComplexRow& dD);

/// S_k and D_k at the panel's own point for x. D_k contains the term u/2 of the equation on the boundary.
void panel_contribution_on_itself(const PanelShape& panel, int p, double x, RealRow& S, RealRow& D);

}  // namespace thbem
