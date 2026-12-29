// The part of the JSON format for magnetic fields. It is called by json_format.
// Section "Dateiformat im Magnetfeld" of the specification.
#pragma once

#include "app/json_fields.hpp"
#include "core/model/magnet_model.hpp"

namespace thbem {

MagnetModel read_magnet_model(const Json& json);

}  // namespace thbem
