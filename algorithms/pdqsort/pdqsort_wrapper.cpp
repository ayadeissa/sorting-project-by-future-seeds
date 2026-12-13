// algorithms/pdqsort/pdqsort_wrapper.cpp
// Implementation of the shared sort interface on top of Orson Peters' pdqsort.

#include "pdqsort_wrapper.h"

#include "third_party/pdqsort/pdqsort.h"

namespace pdq {

void sort(std::vector<Key>& data, unsigned int num_threads) {
    (void)num_threads;  // Unused on purpose: pdqsort is single-threaded.

    // Explicitly invoke branchless BlockQuicksort partitioning for std::uint64_t.
    // Under C++11+ on GCC/Clang, ::pdqsort() already dispatches to this exact
    // branchless instantiation for arithmetic keys with std::less<Key>; calling
    // ::pdqsort_branchless() guarantees the branchless path on all compilers
    // (including MSVC without /Zc:__cplusplus).
    ::pdqsort_branchless(data.begin(), data.end());
}

}  // namespace pdq
