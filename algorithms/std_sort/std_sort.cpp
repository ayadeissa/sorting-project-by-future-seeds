#include "std_sort.h"

#include <algorithm>

namespace baseline {

void sort(std::vector<Key>& data, unsigned int num_threads) {
    (void)num_threads;  // Unused on purpose: std::sort runs on one thread.
    std::sort(data.begin(), data.end());
}

}  // namespace baseline
