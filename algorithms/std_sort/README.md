# Baseline: std::sort (Member 4)

## Interface
    #include "std_sort.h"
    baseline::sort(data, num_threads);   // std::vector<Key> data; Key = std::uint64_t

## Threads
`num_threads` is **ignored**. No parallel execution policy is used, so the baseline
is always single-threaded. In the benchmark results, record `threads = 1` for it.

## Algorithm
`std::sort` in libstdc++ (GCC) is introsort: quicksort, with a heapsort fallback when
recursion gets too deep, and insertion sort for small ranges.

| Property | Value |
|---|---|
| Worst-case time | O(n log n) (required since C++11) |
| Extra memory | O(log n) stack |
| Stable | No |

The implementation depends on the standard library, so record the compiler version
with every benchmark run.

## Test
See `tests/correctness_tests.cpp`.
