// algorithms/ips4o/ips4o_wrapper.cpp
// Implementation of the shared sort interface on top of IPS4o.

#include "ips4o_wrapper.h"

#include <functional>

#include "ips4o.hpp"

namespace ips4o {

void sort(std::vector<Key>& data, unsigned int num_threads) {
    if (num_threads <= 1) {
        // 0 is treated like 1: sequential IPS4o.
        ::ips4o::sort(data.begin(), data.end());
    } else {
        ::ips4o::parallel::sort(data.begin(), data.end(), std::less<Key>{},
                                static_cast<int>(num_threads));
    }
}

}  // namespace ips4o
