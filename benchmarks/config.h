// benchmarks/config.h
// Default settings of the benchmark harness (Member 5).
//
// Everything here can be overridden on the command line (see benchmarks/README.md),
// except the minimum number of repetitions, which is fixed by the project rules.

#ifndef SORTING_IN_PRACTICE_BENCH_CONFIG_H
#define SORTING_IN_PRACTICE_BENCH_CONFIG_H

#include <array>
#include <cstddef>
#include <vector>

namespace bench::config {

// --- Repetitions --------------------------------------------------------
// Warm-up runs are executed first and thrown away (they fill the caches,
// trigger page faults, wake up the CPU, ...). Measured runs are saved.
constexpr unsigned kDefaultWarmupRuns = 2;
constexpr unsigned kDefaultMeasuredRuns = 7;

// Project rule: at least five measured repetitions. The program refuses
// to start with fewer.
constexpr unsigned kMinMeasuredRuns = 5;
static_assert(kDefaultMeasuredRuns >= kMinMeasuredRuns,
              "the default must respect the minimum of five repetitions");

// --- Threads ------------------------------------------------------------
// Thread counts tried for IPS4o (the only parallel algorithm).
// The other three algorithms are sequential and always run with threads = 1.
// Counts larger than the number of hardware threads are skipped automatically
// (unless --allow-oversubscribe is given), because they would not measure
// real parallelism.
inline const std::vector<unsigned> kIps4oThreadCounts = {1, 2, 4, 8};

// --- Files and folders (relative to the project root) -------------------
constexpr const char* kDefaultDatasetRoot = "datasets";
constexpr const char* kDefaultResultsDir = "benchmarks/results";
constexpr const char* kRawResultsFile = "raw_results.csv";
constexpr const char* kSummaryFile = "summary.csv";

// Sub-folders of datasets/ that are scanned for *.bin files, in this order.
constexpr std::array<const char*, 5> kDistributionDirs = {
    "uniform", "skewed", "nearly_sorted", "duplicates", "sosd"};

}  // namespace bench::config

#endif  // SORTING_IN_PRACTICE_BENCH_CONFIG_H
