// Translates a `.bem` document into a model. Section "Import der Geometrie" of the specification.
#pragma once

#include "bem/document.hpp"
#include "core/model/model.hpp"

namespace thbem {

/// Throws Error "unsupported" for arrangements that the model cannot express, with the number of the line.
/// Boundaries with an unknown condition become supply electrodes without a voltage.
Model import_document(const BemDocument& document);

}  // namespace thbem
