// A short series that replaces the exact formulas of `panel` for points far away from a panel. It is
// only there for speed; a test compares both. Section "Weit entfernte Randstücke" of the specification.
#pragma once

#include <array>

#include "core/formulas/circle.hpp"
#include "core/formulas/panel.hpp"

namespace thbem {

struct FarSeries {
  Complex m;     // point of the panel at t = 1/2
  double h = 0;  // largest distance of the panel from m
  double a0 = 0;
  std::array<Complex, settings::far_terms + 1> c{};  // c_k = a_k / k + i b_{k-1} for k >= 1
};

/// Series for a panel with the coefficients u_k and q_k.
FarSeries make_far_series(const PanelShape& panel, int p, const RealRow& u, const RealRow& q);

inline bool is_far(const FarSeries& series, Complex P) {
  const double limit = settings::far_distance * series.h;
  return std::norm(P - series.m) > limit * limit;
}

VoltageAndGradient evaluate(const FarSeries& series, Complex P);

}  // namespace thbem
