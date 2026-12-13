// Correctness tests. Member 4: baseline::sort and the dataset generator.
// Members 1-3: add your sorter to the `sorters` list in main().

#define GENERATE_DATA_NO_MAIN
#include "../datasets/generate_data.cpp"
#include "../algorithms/std_sort/std_sort.h"
#include "../algorithms/ips4o/ips4o_wrapper.h"
#include "../algorithms/radix/radix_sort.h"
#include "../algorithms/pdqsort/pdqsort_wrapper.h"

#include <limits>
#include <set>

namespace {

int failures = 0;

void check(bool ok, const std::string& name) {
    std::cout << (ok ? "PASS  " : "FAIL  ") << name << "\n";
    if (!ok) ++failures;
}

using Sorter = void (*)(std::vector<Key>&, unsigned int);

void test_sorter(const std::string& label, Sorter sorter) {
    const Key max = std::numeric_limits<Key>::max();
    std::vector<std::pair<std::string, std::vector<Key>>> cases = {
        {"empty", {}},
        {"one element", {7}},
        {"already sorted", {1, 2, 3, 4, 5}},
        {"reverse sorted", {5, 4, 3, 2, 1}},
        {"duplicate values", {3, 1, 3, 1, 3, 3}},
        {"min and max keys", {max, 0, max, 1, 0}},
    };
    for (const char* d : {"uniform", "skewed", "nearly_sorted", "duplicates"}) {
        cases.push_back({std::string("large ") + d, datagen::generate(d, 1000000, 123)});
    }
    for (const auto& c : cases) {
        // Trusted reference: std::stable_sort (independent from std::sort).
        std::vector<Key> expected = c.second;
        std::stable_sort(expected.begin(), expected.end());
        std::vector<Key> actual = c.second;
        sorter(actual, 1);
        // Equality with the reference also proves no key was lost or changed.
        check(std::is_sorted(actual.begin(), actual.end()) && actual == expected,
              label + ": " + c.first);
    }
}

void test_generator() {
    namespace fs = std::filesystem;
    const std::size_t n = 100000;

    for (const char* d : {"uniform", "skewed", "nearly_sorted", "duplicates"}) {
        check(datagen::generate(d, n, 42) == datagen::generate(d, n, 42),
              std::string("generator: same seed gives same data, ") + d);
        check(datagen::generate(d, n, 42) != datagen::generate(d, n, 43),
              std::string("generator: different seed gives different data, ") + d);
    }

    const auto skewed = datagen::generate("skewed", n, 42);
    const auto small = std::count_if(skewed.begin(), skewed.end(),
                                     [](Key k) { return k < (Key{1} << 60); });
    check(small > 48000 && small < 52000, "generator: skewed puts ~50% of keys below 2^60");

    const auto nearly = datagen::generate("nearly_sorted", n, 42);
    auto sorted = nearly;
    std::sort(sorted.begin(), sorted.end());
    std::size_t moved = 0;
    for (std::size_t i = 0; i < n; ++i) moved += nearly[i] != sorted[i];
    check(moved > 0 && moved <= 2000, "generator: nearly_sorted moves at most 2% of keys");

    const auto dup = datagen::generate("duplicates", n, 42);
    check(std::set<Key>(dup.begin(), dup.end()).size() == 100,
          "generator: duplicates has 100 distinct keys");

    // SOSD sampling, using a small FAKE sorted file in SOSD layout (not real data).
    const fs::path fake = fs::temp_directory_path() / "sip_fake_sosd_uint64.bin";
    std::vector<Key> source(200000);
    for (std::size_t i = 0; i < source.size(); ++i) source[i] = i * 3;
    datagen::write_dataset(fake, source);
    const auto s = datagen::sample_sosd(fake, n, 42);
    check(s.size() == n, "sosd: sample has requested size");
    check(!std::is_sorted(s.begin(), s.end()), "sosd: sample is shuffled");
    const std::set<Key> unique(s.begin(), s.end());
    check(unique.size() == n &&
              std::includes(source.begin(), source.end(), unique.begin(), unique.end()),
          "sosd: keys come from the file, without replacement");
    check(s == datagen::sample_sosd(fake, n, 42), "sosd: sampling is reproducible");
    fs::remove(fake);
}

}  // namespace

int main() {
    const std::vector<std::pair<std::string, Sorter>> sorters = {
        {"baseline::sort", &baseline::sort},
        {"radix::sort", &radix::sort},
        {"pdq::sort", &pdq::sort},
        {"ips4o::sort", &ips4o::sort},
        {"ips4o::sort (4 threads)",
         [](std::vector<Key>& d, unsigned int) { ips4o::sort(d, 4); }},
    };
    for (const auto& s : sorters) test_sorter(s.first, s.second);
    test_generator();
    std::cout << (failures == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED")
              << " (failures: " << failures << ")\n";
    return failures == 0 ? 0 : 1;
}
