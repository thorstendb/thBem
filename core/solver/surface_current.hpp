// The known current that runs along the edge of a magnet, as the flux q of a panel.
// Section "Quellen" of the specification.
#pragma once

#include "core/formulas/panel.hpp"
#include "core/geometry/geometry.hpp"

namespace thbem {

/// Factors q_k of the Legendre polynomials. The air is on the left of the edge, the magnet on its right.
RealRow surface_current(const PanelShape& panel, const Magnetization& magnetization, int p);

}  // namespace thbem
