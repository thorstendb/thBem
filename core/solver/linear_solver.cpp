#include "core/solver/linear_solver.hpp"

#include "core/error.hpp"
#include "core/settings.hpp"

#ifdef THBEM_USE_OPENBLAS
extern "C" {
void dgesv_(const int* n, const int* nrhs, double* a, const int* lda, int* ipiv, double* b, const int* ldb, int* info);
void openblas_set_num_threads(int threads);
int openblas_get_num_procs(void);
}
#else
#include <Accelerate/Accelerate.h>
#endif

#include <algorithm>
#include <cmath>
#include <utility>

namespace thbem {

std::vector<double> solve(LinearSystem system) {
#ifdef THBEM_USE_OPENBLAS
  static const bool threads_limited = [] {
    openblas_set_num_threads(std::min(settings::maximum_blas_threads, openblas_get_num_procs()));
    return true;
  }();
  (void)threads_limited;
#endif
  if (system.size == 0) return {};
  int size = system.size, columns = 1, info = 0;
  std::vector<int> row_swaps(system.right_side.size());
  dgesv_(&size, &columns, system.matrix.data(), &size, row_swaps.data(), system.right_side.data(), &size, &info);
  const bool finite = std::all_of(system.right_side.begin(), system.right_side.end(), [](double x) { return std::isfinite(x); });
  if (info != 0 || !finite) throw Error("unsolvable", "The system of equations has no unique solution.");
  return std::move(system.right_side);
}

}  // namespace thbem
