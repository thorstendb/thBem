// The JSON format for models, results and errors. It is described in the sections "Dateiformat" and
// "Ergebnis" of the specification and a second time in gui/src/types.ts.
#pragma once

#include <string>
#include <string_view>

#include "core/error.hpp"
#include "core/model/model.hpp"
#include "core/simulation.hpp"

namespace thbem {

/// Throws Error "invalid_json" if the text is no JSON, "invalid_model" if fields are wrong or missing.
/// Whether the model makes sense is checked later by validate().
Model model_from_json(std::string_view text);
std::string model_to_json(const Model& model);

/// `size` is the longer side of the trough; coordinates are rounded to a millionth of it.
std::string result_to_json(const Result& result, double size);
std::string error_to_json(const Error& error);

}  // namespace thbem
