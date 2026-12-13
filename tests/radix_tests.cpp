// radix_tests.cpp
// Correctness tests for radix::sort (Member 1).
// Every test compares the result against std::sort (the trusted reference),
// which checks BOTH "output is sorted" and "no element was lost or changed".

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <limits>
#include <random>
#include <string>
#include <vector>

#include "radix_sort.h"

namespace {

int g_failed = 0;
int g_passed = 0;

void check(const std::string& name, std::vector<Key> input) {
    std::vector<Key> expected = input;
    std::sort(expected.begin(), expected.end());

    std::vector<Key> actual = input;
    radix::sort(actual, 1);

    const bool sorted_ok = std::is_sorted(actual.begin(), actual.end());
    const bool same_ok = (actual == expected);  // same size + same multiset

    if (sorted_ok && same_ok) {
        ++g_passed;
        std::cout << "[PASS] " << name << " (n=" << input.size() << ")\n";
    } else {
        ++g_failed;
        std::cout << "[FAIL] " << name << " (n=" << input.size() << ")"
                  << " sorted=" << sorted_ok << " same_as_std_sort=" << same_ok
                  << "\n";
    }
}

}  // namespace

int main() {
    std::mt19937_64 rng(12345);  // fixed seed -> reproducible tests

    // 1. Empty input
    check("empty", {});

    // 2. One element
    check("one element", {42});

    // 3. Two elements (both orders)
    check("two sorted", {1, 2});
    check("two reversed", {2, 1});

    // 4. Already sorted
    {
        std::vector<Key> v(10000);
        for (std::size_t i = 0; i < v.size(); ++i) v[i] = i;
        check("already sorted", v);
    }

    // 5. Reverse sorted
    {
        std::vector<Key> v(10000);
        for (std::size_t i = 0; i < v.size(); ++i) v[i] = v.size() - i;
        check("reverse sorted", v);
    }

    // 6. Duplicates: all equal
    check("all equal", std::vector<Key>(5000, 7));

    // 7. Duplicates: few distinct values
    {
        std::vector<Key> v(50000);
        for (auto& x : v) x = rng() % 10;
        check("many duplicates (10 distinct)", v);
    }

    // 8. Extreme values (0 and 2^64-1) mixed
    {
        const Key max = std::numeric_limits<Key>::max();
        check("extreme values", {max, 0, max, 1, max - 1, 0, 255, 256, 65535, 65536});
    }

    // 9. Values that differ only in the highest byte
    {
        std::vector<Key> v;
        for (Key i = 0; i < 300; ++i) v.push_back((300 - i) << 56);
        check("only highest byte differs", v);
    }

    // 10. Values that differ only in the lowest byte (skip-pass path)
    {
        std::vector<Key> v;
        for (Key i = 0; i < 256; ++i) v.push_back(255 - i);
        check("only lowest byte differs", v);
    }

    // 11. Small values (fit in 16 bits)
    {
        std::vector<Key> v(20000);
        for (auto& x : v) x = rng() % 65536;
        check("small values (< 65536)", v);
    }

    // 12. Random full 64-bit, several sizes
    for (std::size_t n : {3u, 17u, 255u, 256u, 257u, 1000u, 100000u}) {
        std::vector<Key> v(n);
        for (auto& x : v) x = rng();
        check("random uint64 n=" + std::to_string(n), v);
    }

    // 13. Large dataset
    {
        std::vector<Key> v(5000000);
        for (auto& x : v) x = rng();
        check("large random (5M)", v);
    }

    // 14. num_threads must be ignored (different values, same result)
    {
        std::vector<Key> v(10000);
        for (auto& x : v) x = rng();
        std::vector<Key> expected = v;
        std::sort(expected.begin(), expected.end());
        bool ok = true;
        for (unsigned t : {0u, 1u, 4u, 64u}) {
            std::vector<Key> copy = v;
            radix::sort(copy, t);
            ok = ok && (copy == expected);
        }
        if (ok) {
            ++g_passed;
            std::cout << "[PASS] num_threads is ignored\n";
        } else {
            ++g_failed;
            std::cout << "[FAIL] num_threads is ignored\n";
        }
    }

    std::cout << "\nSummary: " << g_passed << " passed, " << g_failed << " failed\n";
    return g_failed == 0 ? 0 : 1;
}
