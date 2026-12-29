// Reading and writing files, by their ending. Section "Programmstart" of the specification.
#pragma once

#include <string>

#include "app/json_format.hpp"
#include "core/model/model.hpp"

namespace thbem {

/// .json: model of any kind, .bem: import of a trough
AnyModel load_model(const std::string& file_name);

/// Calculates the model and writes .json: lines and measured values, .dat: table of voltages, only for a trough
void write_result(const AnyModel& model, const std::string& file_name);

/// Writes the model as a .bem file, which is only possible for a trough.
void export_bem(const AnyModel& model, const std::string& file_name);

/// The contents of such a file. Throws Error if the model is not valid.
std::string bem_text(const Model& model, const std::string& name);

}  // namespace thbem
