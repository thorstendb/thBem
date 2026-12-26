#include "core/parallel.hpp"

#include <algorithm>
#include <atomic>
#include <exception>
#include <mutex>
#include <thread>
#include <vector>

namespace thbem {

void parallel_for(int count, int chunk, const std::function<void(int)>& step) {
  const int chunks = (count + chunk - 1) / chunk;
  const int threads = std::min<int>(chunks, static_cast<int>(std::max(1u, std::thread::hardware_concurrency())));
  std::atomic<int> next{0};
  std::exception_ptr failure;
  std::mutex failure_mutex;

  const auto work = [&] {
    try {
      for (int begin = next.fetch_add(chunk); begin < count; begin = next.fetch_add(chunk)) {
        for (int i = begin; i < std::min(count, begin + chunk); ++i) step(i);
      }
    } catch (...) {
      const std::lock_guard lock(failure_mutex);
      failure = std::current_exception();
    }
  };

  std::vector<std::thread> others;
  for (int i = 1; i < threads; ++i) others.emplace_back(work);
  work();
  for (std::thread& thread : others) thread.join();
  if (failure) std::rethrow_exception(failure);
}

}  // namespace thbem
