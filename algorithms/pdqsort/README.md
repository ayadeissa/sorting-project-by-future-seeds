# pdqsort — Pattern-Defeating Quicksort (Member 2)

Integration of Orson Peters' **Pattern-Defeating Quicksort (`pdqsort`)** into the
"Sorting in Practice" project for `Key = std::uint64_t`.

## Source and Pinned Version

- **Library:** Pattern-Defeating Quicksort (`orlp/pdqsort`) by Orson Peters
- **Source repository:** https://github.com/orlp/pdqsort
- **License:** zlib License (preserved in `third_party/pdqsort/license.txt`)
- **Version / Pinned commit:** `b1ef26a55cdb60d236a5cb199c4234c704f46726`
  (`master` HEAD; upstream publishes no SemVer release tags)
- **Commit date:** 2021-03-14 (`Updated license year.`)
- **Integration method:** Unmodified vendored single-header copy stored directly
  inside `algorithms/pdqsort/third_party/pdqsort/` so the project builds out of
  the box without extra network fetches or external dependencies.
- **Integrity verification (SHA-256):**
  - `third_party/pdqsort/pdqsort.h`:
    `1916aff237fc7ecc638dec6397662334552a1b6f823fa65011a8dfe831237fc0`
  - `third_party/pdqsort/license.txt`:
    `323fc18e35fcf058d69d684022ef844f206cb8fefb2bac1298fa1767e0b9ae38`

## Files

| File | Purpose |
|---|---|
| `pdqsort_wrapper.h` | Public project interface (the only header other modules need to include) |
| `pdqsort_wrapper.cpp` | Wrapper implementation; encapsulates the upstream `pdqsort.h` header |
| `third_party/pdqsort/pdqsort.h` | Unmodified upstream header-only library at commit `b1ef26a55cdb60d236a5cb199c4234c704f46726` |
| `third_party/pdqsort/license.txt` | Upstream zlib license notice |
| `test_results.txt` | Verified correctness test output under `-O2`, `-O3`, and ASan/UBSan |
| `README.md` | Source, version, integration, and usage documentation |

## Interface (Shared Contract)

```cpp
#include "pdqsort_wrapper.h"

using Key = std::uint64_t;

namespace pdq {
void sort(std::vector<Key>& data, unsigned int num_threads);
}
```

### Usage Example

```cpp
#include "pdqsort_wrapper.h"
#include <vector>

std::vector<Key> data = {42, 7, 100, 7, 0};
pdq::sort(data, 1);  // sorts `data` in ascending order, in place
```

### Design Notes

- **Namespace (`pdq`):** Upstream `pdqsort.h` declares `::pdqsort` as a function
  template in the global namespace (not a namespace). Defining `namespace pdq`
  avoids a C++ symbol collision while keeping the call site concise and
  consistent with `baseline::sort`, `radix::sort`, and `ips4o::sort`.
- **How `num_threads` is handled:** `pdqsort` is **sequential**. The
  `num_threads` parameter is **ignored** and exists solely to conform to the
  shared project signature. Benchmark runs should record `threads = 1`.
- **Branchless partitioning:** `pdqsort_wrapper.cpp` calls
  `::pdqsort_branchless(data.begin(), data.end())`. For arithmetic keys
  (`std::uint64_t`) with `std::less<Key>`, C++11+ compilers already dispatch
  `::pdqsort()` to the BlockQuicksort branchless partitioner; invoking
  `::pdqsort_branchless()` explicitly guarantees that exact fast path across all
  compilers (including MSVC without `/Zc:__cplusplus`).

## Algorithm Overview & Complexity

`pdqsort` extends David Musser's introsort by combining:

1. **BlockQuicksort branchless partitioning** (L1-cache 64-element offset
   buffers) to eliminate branch mispredictions on random/uniform data.
2. **Adaptive pattern detection** for linear-time `O(n)` behavior on already
   sorted, reverse-sorted, nearly sorted, and all-equal / heavy-duplicate inputs
   (via `partial_insertion_sort` and `partition_left`).
3. **Deterministic pattern-defeating shuffling + heapsort fallback** when more
   than `floor(log2(n))` highly unbalanced (`< 12.5%` or `> 87.5%`) partitions
   occur, guaranteeing `O(n log n)` worst-case time.
4. **Insertion sort** for partitions smaller than 24 elements, and **Tukey's
   ninther** pivot selection for partitions larger than 128 elements.

| Property | Value |
|---|---|
| Best-case time | `O(n)` (sorted, reversed, equal, few out-of-place keys) |
| Average-case time | `O(n log n)` (with branchless partitioning) |
| Worst-case time | `O(n log n)` (guaranteed via heapsort fallback) |
| Extra memory | `O(log n)` stack space (strictly in-place) |
| Stable | No |
| Deterministic | Yes |
| Comparison-based | Yes |
| Parallelism | Sequential (`threads = 1`) |

## Dependencies

- C++17 compiler (`g++`, `clang++`, or MSVC) — **no external libraries** are
  required.
- CMake >= 3.16 when building through the project-wide `CMakeLists.txt`.

## Build and Run

### 1. Project CMake Build (with `O2` or `O3`)

From the repository root:

```bash
# Configure and build (replace O2 with O3 for -O3 builds)
cmake -S . -B build-o2 -DCMAKE_BUILD_TYPE=O2
cmake --build build-o2 -j

# Run the dedicated pdqsort correctness suite
./build-o2/pdqsort_tests

# Or run all registered CTest targets (including shared correctness_tests)
ctest --test-dir build-o2 --output-on-failure
```

*(Note: configuring the full repository `CMakeLists.txt` also checks for the
IPS4o git submodule and its Linux x86-64/TBB dependencies. Use `git submodule
update --init` before running CMake on Linux/WSL.)*

### 2. Standalone Build (Zero External Dependencies)

Works on any platform (Linux, macOS, WSL) directly from the repository root:

```bash
# -O2 build
c++ -std=c++17 -O2 -DNDEBUG -Wall -Wextra -Wpedantic \
    -Ialgorithms/pdqsort \
    algorithms/pdqsort/pdqsort_wrapper.cpp tests/pdqsort_tests.cpp \
    -o pdqsort_tests
./pdqsort_tests

# -O3 build
c++ -std=c++17 -O3 -DNDEBUG -Wall -Wextra -Wpedantic \
    -Ialgorithms/pdqsort \
    algorithms/pdqsort/pdqsort_wrapper.cpp tests/pdqsort_tests.cpp \
    -o pdqsort_tests
./pdqsort_tests
```

## Correctness Verification

Two test suites verify `pdq::sort` against `std::stable_sort` (checking both
`std::is_sorted` and exact vector equality so no key can be lost, duplicated, or
corrupted):

1. **Standalone suite (`tests/pdqsort_tests.cpp`) — 40 test cases:**
   - Edge cases: empty, 1 element, 2 elements (sorted/reversed/equal), all 6
     permutations of 3 elements.
   - Internal threshold boundaries: `n = 23, 24, 25` (`insertion_sort_threshold`),
     `n = 63, 64, 65` (`block_size`), `n = 127, 128, 129` (`ninther_threshold`),
     `256`, `1000`.
   - Linear-time patterns: already sorted, reverse sorted, ascending with 1
     out-of-place element at start/end, all equal, binary (2 distinct), heavy
     duplicates (10 distinct).
   - Adversarial quicksort patterns: organ-pipe, sawtooth, median-of-3 killer.
   - Extreme `uint64_t` values (`0`, `2^31-1`, `2^31`, `2^32-1`, `2^32`,
     `2^63-1`, `2^63`, `2^64-2`, `2^64-1`) and alternating min/max.
   - All 4 shared project distributions from `datasets/generate_data.cpp`
     (`uniform`, `skewed`, `nearly_sorted`, `duplicates`) at `n = 1,000,000`.
   - Large 64-bit random dataset (`n = 5,000,000`).
   - `num_threads` invariance across `{0, 1, 2, 4, 8, 64}`.
2. **Shared project suite (`tests/correctness_tests.cpp`):**
   - `pdq::sort` is registered in `sorters` alongside `baseline::sort`,
     `radix::sort`, and `ips4o::sort`.

Full test results under `-O2`, `-O3`, and `-fsanitize=address,undefined`
(40/40 passed, 0 warnings, 0 failures in every build) are recorded in
`algorithms/pdqsort/test_results.txt`.

## Notes for the Benchmark Harness (Member 5)

- Link against the CMake library target `pdqsort` and `#include "pdqsort_wrapper.h"`.
- Call `pdq::sort(data, 1)` (record `threads = 1` in benchmark output).
- `pdqsort` sorts completely in place (`O(log n)` stack, zero heap allocations).
- Only correctness is verified here; performance measurements belong in Member 5's
  benchmark harness.
