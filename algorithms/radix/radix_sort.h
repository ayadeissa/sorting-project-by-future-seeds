// radix_sort.h
// Public interface of the Radix Sort implementation (Member 1).
//
// This header follows the shared integration contract of the project:
//   * Common key type : using Key = std::uint64_t;
//   * Common signature: void sort(std::vector<Key>& data, unsigned int num_threads);
//   * Namespace       : radix
//
// Radix Sort here is SEQUENTIAL. The num_threads argument exists only to
// keep the interface identical to the other algorithms. It is ignored.

#ifndef SORTING_IN_PRACTICE_RADIX_SORT_H
#define SORTING_IN_PRACTICE_RADIX_SORT_H

#include <cstdint>
#include <vector>

// Re-declaring an alias to the SAME type is legal in C++, so this line is
// safe even if another header (e.g. std_sort.h) declares it as well.
using Key = std::uint64_t;

namespace radix {

// Sorts `data` in ascending order using LSD (Least Significant Digit)
// Radix Sort with base 256 (one byte per pass).
//
// num_threads: ignored (the algorithm is sequential, see README.md).
void sort(std::vector<Key>& data, unsigned int num_threads);

}  // namespace radix

#endif  // SORTING_IN_PRACTICE_RADIX_SORT_H
