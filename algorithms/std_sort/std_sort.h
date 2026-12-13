#pragma once

#include <cstdint>
#include <vector>

// Common key type of the whole project (shared integration contract).
// Repeating this identical alias in several headers is legal C++.
using Key = std::uint64_t;

namespace baseline {

// Sorts `data` in ascending order using std::sort.
// `num_threads` is ignored: this baseline is always single-threaded.
void sort(std::vector<Key>& data, unsigned int num_threads);

}  // namespace baseline
