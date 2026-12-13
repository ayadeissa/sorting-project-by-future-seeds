// algorithms/ips4o/ips4o_wrapper.h
// Wrapper that exposes IPS4o through the shared project interface.

#pragma once

#include <cstdint>
#include <vector>

using Key = std::uint64_t;

namespace ips4o {

// Sorts `data` in ascending order using IPS4o.
//   num_threads == 1 : sequential IPS4o
//   num_threads  > 1 : parallel IPS4o with that many threads
void sort(std::vector<Key>& data, unsigned int num_threads);

}  // namespace ips4o
