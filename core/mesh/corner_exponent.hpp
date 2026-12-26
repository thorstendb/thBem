// The corner exponent beta: near a corner, voltage and flux are no polynomials. Compressing the panel
// towards the corner makes them polynomials again. Section "Vernetzung", step 1 of the specification.
#pragma once

namespace thbem {

/// `omega` is the angle of the region at the corner in radians. `mixed` means that one of the two edges
/// is insulated and the other one is an electrode.
int corner_exponent(double omega, bool mixed);

}  // namespace thbem
