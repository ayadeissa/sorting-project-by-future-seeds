// algorithms/pdqsort/pdqsort_wrapper.h
// Wrapper that exposes Pattern-Defeating Quicksort (pdqsort) through the
// shared project integration contract (Member 2).
//
// Shared contract:
//   * Common key type : using Key = std::uint64_t;
//   * Common signature: void sort(std::vector<Key>& data, unsigned int num_threads);
//   * Namespace       : pdq (avoids colliding with the global ::pdqsort
//                            function template declared by upstream pdqsort.h)
//
// pdqsort is sequential; num_threads is ignored so all algorithms share one
// uniform signature.

#pragma once

#include <cstdint>
#include <vector>

using Key = std::uint64_t;

namespace pdq {

// Sorts `data` in ascending order, in place, using branchless pdqsort.
// `num_threads` is ignored: pdqsort is always single-threaded.
void sort(std::vector<Key>& data, unsigned int num_threads);

}  // namespace pdq
