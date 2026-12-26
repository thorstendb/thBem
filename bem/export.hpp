// Writes the calculated geometry of a model as a `.bem` document. Section "Export der Geometrie".
#pragma once

#include <string>

#include "bem/document.hpp"
#include "core/model/model.hpp"

namespace thbem {

/// Conductivity that stands for a measuring electrode, because the format does not know any.
inline constexpr double metal_conductivity = 100000;

/// The model must be valid.
BemDocument export_document(const Model& model, const std::string& name, const std::string& created);

}  // namespace thbem
