// The one kind of error the core reports: a short code for programs, a message for people and the
// ids of the objects that cause it.
#pragma once

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace thbem {

struct Error : std::runtime_error {
  Error(std::string error_code, const std::string& message, std::vector<std::string> object_ids = {})
      : std::runtime_error(message), code(std::move(error_code)), objects(std::move(object_ids)) {}

  std::string code;
  std::vector<std::string> objects;
};

}  // namespace thbem
