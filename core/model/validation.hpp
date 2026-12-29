// Finds out whether a model can be calculated. Everything behind this module relies on it.
// Section "Ungültige Modelle" of the specification.
#pragma once

#include "core/error.hpp"
#include "core/model/magnet_model.hpp"
#include "core/model/model.hpp"

namespace thbem {

/// Throws an Error for the first problem found. Codes:
/// invalid_value, too_small, self_intersection, clockwise, duplicate_id, unknown_reference, unknown_side,
/// no_voltage, no_supply, too_long, outside, overlap, too_close, corner, too_many_lines
void validate(const Model& model);

/// The same for the magnetic field, section "Objekte im Magnetfeld". Codes: invalid_value, too_small,
/// self_intersection, duplicate_id, outside, overlap, too_close, too_many_lines
void validate(const MagnetModel& model);

}  // namespace thbem
