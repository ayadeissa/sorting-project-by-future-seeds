// tests/pdqsort_tests.cpp
// Standalone correctness tests for pdq::sort (Member 2).
// Every test compares pdq::sort output against std::stable_sort (an independent
// trusted reference), proving BOTH sorted order and exact multiset preservation.

#define GENERATE_DATA_NO_MAIN
#include "../datasets/generate_data.cpp"
#include "pdqsort_wrapper.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <numeric>
#include <random>
#include <string>
#include <vector>

namespace {

int g_passed = 0;
int g_failed = 0;

void check(const std::string& name, const std::vector<Key>& input) {
    std::vector<Key> expected = input;
    std::stable_sort(expected.begin(), expected.end());

    std::vector<Key> actual = input;
    pdq::sort(actual, 1);

    const bool sorted_ok = std::is_sorted(actual.begin(), actual.end());
    const bool same_ok = (actual == expected);  // proves exact multiset preservation

    if (sorted_ok && same_ok) {
        ++g_passed;
        std::cout << "[PASS] " << name << " (n=" << input.size() << ")\n";
    } else {
        ++g_failed;
        std::cout << "[FAIL] " << name << " (n=" << input.size() << ")"
                  << " sorted=" << sorted_ok
                  << " matches_reference=" << same_ok << "\n";
    }
}

// Constructs an adversarial median-of-3 killer sequence (Musser's anti-quicksort
// pattern) to exercise pdqsort's bad-partition shuffling and heapsort fallback.
std::vector<Key> make_median3_killer(std::size_t n) {
    std::vector<Key> v(n);
    const std::size_t half = n / 2;
    for (std::size_t i = 0; i < half; ++i) {
        v[i] = (i % 2 == 0) ? (i + 1) : (half + i + 1);
    }
    for (std::size_t i = half; i < n; ++i) {
        v[i] = 2 * (i - half + 1);
    }
    return v;
}

}  // namespace

int main() {
    std::mt19937_64 rng(12345);  // fixed seed for reproducibility

    // 1. Trivial / minimal edge cases
    check("empty", {});
    check("one element", {42});
    check("two sorted", {1, 2});
    check("two reversed", {2, 1});
    check("two equal", {9, 9});

    // 2. All 6 permutations of 3 elements
    {
        std::vector<Key> perm = {1, 2, 3};
        int idx = 0;
        do {
            check("3-element permutation #" + std::to_string(++idx), perm);
        } while (std::next_permutation(perm.begin(), perm.end()));
    }

    // 3. Internal pdqsort threshold boundaries:
    //    insertion_sort_threshold = 24, block_size = 64, ninther_threshold = 128
    for (std::size_t n : {23u, 24u, 25u, 63u, 64u, 65u, 127u, 128u, 129u, 256u, 1000u}) {
        std::vector<Key> v(n);
        for (Key& x : v) x = rng();
        check("threshold boundary random n=" + std::to_string(n), v);
    }

    // 4. Linear-time best-case patterns (pdqsort pattern detection paths)
    {
        std::vector<Key> v(100000);
        std::iota(v.begin(), v.end(), Key{0});
        check("already sorted", v);

        std::reverse(v.begin(), v.end());
        check("reverse sorted", v);

        std::iota(v.begin(), v.end(), Key{1});
        v.back() = 0;
        check("ascending with 1 out-of-place element at end", v);

        std::iota(v.begin(), v.end(), Key{1});
        v.front() = 200000;
        check("ascending with 1 out-of-place element at start", v);
    }

    // 5. Equal elements and heavy duplicate distributions (partition_left path)
    check("all equal", std::vector<Key>(50000, 7));
    {
        std::vector<Key> v(50000);
        for (Key& x : v) x = rng() % 2;
        check("binary keys (2 distinct values)", v);
    }
    {
        std::vector<Key> v(50000);
        for (Key& x : v) x = rng() % 10;
        check("heavy duplicates (10 distinct values)", v);
    }

    // 6. Adversarial / worst-case quicksort patterns (shuffling + heapsort fallback)
    {
        const std::size_t n = 50000;
        std::vector<Key> organ_pipe(n);
        for (std::size_t i = 0; i < n / 2; ++i) organ_pipe[i] = i;
        for (std::size_t i = n / 2; i < n; ++i) organ_pipe[i] = n - i;
        check("organ-pipe pattern", organ_pipe);

        std::vector<Key> sawtooth(n);
        for (std::size_t i = 0; i < n; ++i) sawtooth[i] = i % 1000;
        check("sawtooth pattern (period 1000)", sawtooth);

        check("median-of-3 killer pattern", make_median3_killer(n));
    }

    // 7. Extreme uint64_t boundary keys
    {
        const Key max = std::numeric_limits<Key>::max();
        check("extreme uint64 boundary values",
              {max, 0, max, 1, max - 1, 0,
               (Key{1} << 31) - 1, Key{1} << 31,
               (Key{1} << 32) - 1, Key{1} << 32,
               (Key{1} << 63) - 1, Key{1} << 63,
               max - 2, 2});

        std::vector<Key> alt(10000);
        for (std::size_t i = 0; i < alt.size(); ++i) {
            alt[i] = (i % 2 == 0) ? max : Key{0};
        }
        check("alternating min and max uint64", alt);
    }

    // 8. Shared project synthetic distributions at n = 1,000,000 (seed 123,
    //    matching tests/correctness_tests.cpp)
    for (const char* dist : {"uniform", "skewed", "nearly_sorted", "duplicates"}) {
        check(std::string("project dataset: ") + dist,
              datagen::generate(dist, 1000000, 123));
    }

    // 9. Large full 64-bit random dataset (5M keys)
    {
        std::vector<Key> v(5000000);
        for (Key& x : v) x = rng();
        check("large random uint64 (5M)", v);
    }

    // 10. num_threads parameter invariance (pdqsort is sequential)
    {
        std::vector<Key> base(20000);
        for (Key& x : base) x = rng();
        std::vector<Key> expected = base;
        std::stable_sort(expected.begin(), expected.end());

        bool ok = true;
        for (unsigned int t : {0u, 1u, 2u, 4u, 8u, 64u}) {
            std::vector<Key> copy = base;
            pdq::sort(copy, t);
            ok = ok && std::is_sorted(copy.begin(), copy.end()) && (copy == expected);
        }
        if (ok) {
            ++g_passed;
            std::cout << "[PASS] num_threads is ignored consistently (0, 1, 2, 4, 8, 64)\n";
        } else {
            ++g_failed;
            std::cout << "[FAIL] num_threads is ignored consistently\n";
        }
    }

    std::cout << "\nSummary: " << g_passed << " passed, " << g_failed << " failed\n";
    return g_failed == 0 ? 0 : 1;
}
