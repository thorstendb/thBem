// The JSON format for models, results and errors. It is described in the sections "Dateiformat",
// "Ergebnis" and "Dateiformat im Magnetfeld" of the specification and a second time in gui/src/types.ts.
#pragma once

#include <string>
#include <string_view>
#include <variant>

#include "core/error.hpp"
#include "core/model/model.hpp"
#include "core/magnet_simulation.hpp"
#include "core/simulation.hpp"

namespace thbem {

/// A trough or a magnetic field; the field "kind" tells which one.
using AnyModel = std::variant<Model, MagnetModel>;

/// Throws Error "invalid_json" if the text is no JSON, "invalid_model" if fields are wrong or missing.
/// Whether the model makes sense is checked later by validate().
AnyModel model_from_json(std::string_view text);
std::string model_to_json(const Model& model);
std::string model_to_json(const MagnetModel& model);
/// The models of both tabs and which one was used last.
std::string models_to_json(const Model& trough, const MagnetModel& magnets, bool magnets_active);

/// `size` is the longer side of the trough or window; coordinates are rounded to a millionth of it.
std::string result_to_json(const Result& result, double size);
std::string result_to_json(const MagnetResult& result, double size);
/// Calculates a model of any kind. Throws Error if that is not possible.
std::string solve_to_json(const AnyModel& model);
std::string error_to_json(const Error& error);

}  // namespace thbem
