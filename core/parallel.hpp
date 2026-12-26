// Distributes loops over the processor cores. Every step may only write its own values, then the
// result does not depend on the number of cores.
#pragma once

#include <functional>

namespace thbem {

/// Calls step(0) … step(count-1), `chunk` consecutive steps at a time on the same core.
void parallel_for(int count, int chunk, const std::function<void(int)>& step);

}  // namespace thbem
