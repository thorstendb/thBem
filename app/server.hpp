// The web server: delivers the GUI and calculates the models it sends. It holds the current model.
// Section "Verbindung zum Browser" of the specification.
#pragma once

#include <functional>

#include "core/model/model.hpp"

namespace thbem {

/// Runs until the program is ended. Calls ready(address) as soon as the port is open.
/// Throws Error "port_in_use" if that is not possible. With port 0 the system chooses a free port.
void serve(Model model, int port, const std::function<void(const std::string& address)>& ready);

}  // namespace thbem
