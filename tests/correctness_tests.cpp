// Unified correctness tests for all sorting algorithms.
// All team members add their algorithm-specific tests in this file.

#define GENERATE_DATA_NO_MAIN
#include "../datasets/generate_data.cpp"
#include "../algorithms/std_sort/std_sort.h"
#include "../algorithms/ips4o/ips4o_wrapper.h"
#include "../algorithms/radix/radix_sort.h"
#include "../algorithms/pdqsort/pdqsort_wrapper.h"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <limits>
#include <numeric>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const std::string& name) {
    std::cout << (ok ? "[PASS] " : "[FAIL] ") << name << '\n';
    if (!ok) ++failures;
}

using Sorter = void (*)(std::vector<Key>&, unsigned int);

// General tests applied to every sorting algorithm.
void test_sorter(const std::string& label, Sorter sorter) {
    const Key max = std::numeric_limits<Key>::max();

    std::vector<std::pair<std::string, std::vector<Key>>> cases = {
        {"empty", {}},
        {"one element", {7}},
        {"two sorted", {1, 2}},
        {"two reversed", {2, 1}},
        {"already sorted", {1, 2, 3, 4, 5}},
        {"reverse sorted", {5, 4, 3, 2, 1}},
        {"duplicate values", {3, 1, 3, 1, 3, 3}},
        {"min and max keys", {max, 0, max, 1, 0}}
    };

    for (const char* d : {"uniform", "skewed", "nearly_sorted", "duplicates"}) {
        cases.push_back({
            std::string("large ") + d,
            datagen::generate(d, 1000000, 123)
        });
    }

    for (const auto& c : cases) {
        std::vector<Key> expected = c.second;
        std::stable_sort(expected.begin(), expected.end());

        std::vector<Key> actual = c.second;
        sorter(actual, 1);

        check(std::is_sorted(actual.begin(), actual.end()) &&
              actual == expected,
              label + ": " + c.first);
    }
}

// Radix-specific tests.
void test_radix() {
    std::cout << "\n===== RADIX-SPECIFIC TESTS =====\n";

    std::mt19937_64 rng(12345);

    auto check_radix = [](const std::string& name,
                          const std::vector<Key>& input) {
        std::vector<Key> expected = input;
        std::sort(expected.begin(), expected.end());

        std::vector<Key> actual = input;
        radix::sort(actual, 1);

        check(std::is_sorted(actual.begin(), actual.end()) &&
              actual == expected,
              "radix: " + name +
              " (n=" + std::to_string(input.size()) + ")");
    };

    check_radix("all equal", std::vector<Key>(5000, 7));

    {
        std::vector<Key> v(10000);
        std::iota(v.begin(), v.end(), Key{0});
        check_radix("already sorted", v);
    }

    {
        std::vector<Key> v(10000);
        for (std::size_t i = 0; i < v.size(); ++i)
            v[i] = v.size() - i;
        check_radix("reverse sorted", v);
    }

    {
        std::vector<Key> v(50000);
        for (auto& x : v) x = rng() % 10;
        check_radix("10 distinct values", v);
    }

    {
        const Key max = std::numeric_limits<Key>::max();
        check_radix("extreme values",
                    {max, 0, max, 1, max - 1, 0, 255, 256, 65535, 65536});
    }

    {
        std::vector<Key> v;
        for (Key i = 0; i < 300; ++i)
            v.push_back((Key{300} - i) << 56);
        check_radix("only highest byte differs", v);
    }

    {
        std::vector<Key> v;
        for (Key i = 0; i < 256; ++i)
            v.push_back(255 - i);
        check_radix("only lowest byte differs", v);
    }

    {
        std::vector<Key> v(20000);
        for (auto& x : v) x = rng() % 65536;
        check_radix("small values below 65536", v);
    }

    for (std::size_t n : {3u, 17u, 255u, 256u, 257u, 1000u, 100000u}) {
        std::vector<Key> v(n);
        for (auto& x : v) x = rng();
        check_radix("random uint64", v);
    }

    {
        std::vector<Key> v(5000000);
        for (auto& x : v) x = rng();
        check_radix("large random 5M", v);
    }

    {
        std::vector<Key> base(10000);
        for (auto& x : base) x = rng();

        std::vector<Key> expected = base;
        std::sort(expected.begin(), expected.end());

        bool ok = true;
        for (unsigned int t : {0u, 1u, 4u, 64u}) {
            std::vector<Key> copy = base;
            radix::sort(copy, t);
            ok = ok && (copy == expected);
        }
        check(ok, "radix: num_threads parameter is ignored");
    }
}

// Constructs an adversarial median-of-3 killer sequence.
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

// pdqsort-specific tests.
void test_pdqsort() {
    std::cout << "\n===== PDQSORT-SPECIFIC TESTS =====\n";

    std::mt19937_64 rng(12345);

    auto check_pdq = [](const std::string& name,
                        const std::vector<Key>& input) {
        std::vector<Key> expected = input;
        std::stable_sort(expected.begin(), expected.end());

        std::vector<Key> actual = input;
        pdq::sort(actual, 1);

        check(std::is_sorted(actual.begin(), actual.end()) &&
              actual == expected,
              "pdqsort: " + name +
              " (n=" + std::to_string(input.size()) + ")");
    };

    check_pdq("two equal", {9, 9});

    {
        std::vector<Key> perm = {1, 2, 3};
        int idx = 0;

        do {
            check_pdq("3-element permutation #" + std::to_string(++idx),
                      perm);
        } while (std::next_permutation(perm.begin(), perm.end()));
    }

    // Internal threshold boundaries.
    for (std::size_t n : {
             23u, 24u, 25u, 63u, 64u, 65u,
             127u, 128u, 129u, 256u, 1000u}) {
        std::vector<Key> v(n);
        for (auto& x : v) x = rng();
        check_pdq("threshold boundary random", v);
    }

    {
        std::vector<Key> v(100000);
        std::iota(v.begin(), v.end(), Key{0});
        check_pdq("already sorted", v);

        std::reverse(v.begin(), v.end());
        check_pdq("reverse sorted", v);

        std::iota(v.begin(), v.end(), Key{1});
        v.back() = 0;
        check_pdq("one element out of place at end", v);

        std::iota(v.begin(), v.end(), Key{1});
        v.front() = 200000;
        check_pdq("one element out of place at start", v);
    }

    check_pdq("all equal", std::vector<Key>(50000, 7));

    {
        std::vector<Key> v(50000);
        for (auto& x : v) x = rng() % 2;
        check_pdq("binary keys", v);
    }

    {
        std::vector<Key> v(50000);
        for (auto& x : v) x = rng() % 10;
        check_pdq("heavy duplicates", v);
    }

    {
        const std::size_t n = 50000;

        std::vector<Key> organ_pipe(n);
        for (std::size_t i = 0; i < n / 2; ++i)
            organ_pipe[i] = i;
        for (std::size_t i = n / 2; i < n; ++i)
            organ_pipe[i] = n - i;
        check_pdq("organ-pipe pattern", organ_pipe);

        std::vector<Key> sawtooth(n);
        for (std::size_t i = 0; i < n; ++i)
            sawtooth[i] = i % 1000;
        check_pdq("sawtooth pattern", sawtooth);

        check_pdq("median-of-3 killer pattern",
                  make_median3_killer(n));
    }

    {
        const Key max = std::numeric_limits<Key>::max();

        check_pdq("extreme uint64 boundary values",
                  {max, 0, max, 1, max - 1, 0,
                   (Key{1} << 31) - 1, Key{1} << 31,
                   (Key{1} << 32) - 1, Key{1} << 32,
                   (Key{1} << 63) - 1, Key{1} << 63,
                   max - 2, 2});

        std::vector<Key> alt(10000);
        for (std::size_t i = 0; i < alt.size(); ++i)
            alt[i] = (i % 2 == 0) ? max : Key{0};

        check_pdq("alternating minimum and maximum", alt);
    }

    {
        std::vector<Key> v(5000000);
        for (auto& x : v) x = rng();
        check_pdq("large random uint64 5M", v);
    }

    {
        std::vector<Key> base(20000);
        for (auto& x : base) x = rng();

        std::vector<Key> expected = base;
        std::stable_sort(expected.begin(), expected.end());

        bool ok = true;
        for (unsigned int t : {0u, 1u, 2u, 4u, 8u, 64u}) {
            std::vector<Key> copy = base;
            pdq::sort(copy, t);
            ok = ok && std::is_sorted(copy.begin(), copy.end()) &&
                 copy == expected;
        }

        check(ok, "pdqsort: num_threads parameter is ignored");
    }
}

// Dataset generator tests.
void test_generator() {
    std::cout << "\n===== DATASET GENERATOR TESTS =====\n";

    namespace fs = std::filesystem;
    const std::size_t n = 100000;

    for (const char* d : {"uniform", "skewed", "nearly_sorted", "duplicates"}) {
        check(datagen::generate(d, n, 42) ==
              datagen::generate(d, n, 42),
              std::string("generator: same seed, ") + d);

        check(datagen::generate(d, n, 42) !=
              datagen::generate(d, n, 43),
              std::string("generator: different seed, ") + d);
    }

    const auto skewed = datagen::generate("skewed", n, 42);
    const auto small = std::count_if(
        skewed.begin(), skewed.end(),
        [](Key k) { return k < (Key{1} << 60); });

    check(small > 48000 && small < 52000,
          "generator: skewed distribution");

    const auto nearly = datagen::generate("nearly_sorted", n, 42);
    auto sorted = nearly;
    std::sort(sorted.begin(), sorted.end());

    std::size_t moved = 0;
    for (std::size_t i = 0; i < n; ++i)
        moved += nearly[i] != sorted[i];

    check(moved > 0 && moved <= 2000,
          "generator: nearly_sorted moves at most 2%");

    const auto dup = datagen::generate("duplicates", n, 42);
    check(std::set<Key>(dup.begin(), dup.end()).size() == 100,
          "generator: exactly 100 distinct keys");

    // SOSD sampling using a fake sorted file.
    const fs::path fake =
        fs::temp_directory_path() / "sip_fake_sosd_uint64.bin";

    std::vector<Key> source(200000);
    for (std::size_t i = 0; i < source.size(); ++i)
        source[i] = i * 3;

    datagen::write_dataset(fake, source);

    const auto sample = datagen::sample_sosd(fake, n, 42);

    check(sample.size() == n, "sosd: requested sample size");
    check(!std::is_sorted(sample.begin(), sample.end()),
          "sosd: sample is shuffled");

    const std::set<Key> unique(sample.begin(), sample.end());

    check(unique.size() == n &&
          std::includes(source.begin(), source.end(),
                        unique.begin(), unique.end()),
          "sosd: unique keys from source");

    check(sample == datagen::sample_sosd(fake, n, 42),
          "sosd: reproducible sampling");

    fs::remove(fake);
}

} // namespace

int main() {
    std::cout << "===== GENERAL SORTING TESTS =====\n";

    const std::vector<std::pair<std::string, Sorter>> sorters = {
        {"baseline::sort", &baseline::sort},
        {"radix::sort", &radix::sort},
        {"pdq::sort", &pdq::sort},
        {"ips4o::sort", &ips4o::sort},
        {"ips4o::sort (4 threads)",
         [](std::vector<Key>& d, unsigned int) {
             ips4o::sort(d, 4);
         }}
    };

    for (const auto& s : sorters)
        test_sorter(s.first, s.second);

    test_radix();
    test_pdqsort();
    test_generator();

    std::cout << "\n========================================\n";
    std::cout << (failures == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED")
              << " (failures: " << failures << ")\n";

    return failures == 0 ? 0 : 1;
}
