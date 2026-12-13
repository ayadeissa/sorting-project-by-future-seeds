# Radix Sort (Member 1)

LSD (Least Significant Digit) Radix Sort for `Key = std::uint64_t`.

## Files

| File | Purpose |
|---|---|
| `radix_sort.h` | Public interface: `radix::sort(std::vector<Key>&, unsigned int)` |
| `radix_sort.cpp` | Implementation |
| `README.md` | This document |

## Interface (shared contract)

```cpp
using Key = std::uint64_t;
namespace radix {
void sort(std::vector<Key>& data, unsigned int num_threads);
}
```

### How `num_threads` is handled

Radix Sort in this project is **sequential**. The `num_threads` argument is
**ignored**. It exists only so that all four algorithms share one signature.
Benchmarks should therefore report `radix` with 1 thread.

## Algorithm

1. A `Key` has 64 bits = 8 bytes, so we use **base 256** (one byte per digit)
   and need **8 passes**.
2. Pass `p` (0 = least significant byte) does a **stable Counting Sort** on the
   byte `(key >> (8 * p)) & 0xFF`:
   - count how many keys fall in each of the 256 buckets,
   - prefix-sum the counts to get each bucket's start position,
   - scatter the keys left-to-right into an auxiliary buffer.
3. After each pass the roles of the input vector and the buffer are swapped
   (ping-pong), so no copy is needed between passes.

Stability is essential: keys with the same byte in the current pass keep the
order produced by the previous passes. Without it, earlier passes would be lost.

### Implementation details

- All 8 histograms are built in a **single scan** of the input.
- A pass is **skipped** when all keys share the same byte at that position
  (for example, small keys have zeros in the high bytes).
- If the final sorted data is in the buffer, it is swapped into `data`
  (an O(1) operation).

## Complexity

With `n` keys, `d = 8` passes and `k = 256` buckets:

| Measure | Value |
|---|---|
| Time | `O(d * (n + k))` = `O(n)` for fixed 64-bit keys |
| Extra memory | `O(n + k)` (one buffer of `n` keys + 8 x 256 counters) |
| Stable | Yes |
| In-place | No |
| Comparison-based | No (not bounded by `Omega(n log n)`) |

## Build and test

From the repository root (g++ shown; the project CMake build also works):

```bash
g++ -std=c++17 -O2 -DNDEBUG -Ialgorithms/radix \
    algorithms/radix/radix_sort.cpp tests/radix_tests.cpp -o radix_tests
./radix_tests
```

With CMake (after the Radix block is added to `CMakeLists.txt`):

```bash
cmake -S . -B build-O2 -DCMAKE_BUILD_TYPE=O2
cmake --build build-O2
ctest --test-dir build-O2 --output-on-failure
```

## Tests

`tests/radix_tests.cpp` compares `radix::sort` with `std::sort` on: empty,
one element, two elements, already sorted, reverse sorted, all equal, many
duplicates, extreme values (`0`, `2^64 - 1`), keys differing only in the lowest
or highest byte, small keys, random keys of several sizes, a 5M-key dataset,
and different `num_threads` values. Results: `tests/radix_test_results.txt`.

## Notes for the benchmark (Member 5)

- Call `radix::sort(data, num_threads)`; extra memory of about `8 * n` bytes
  is allocated inside the call (the auxiliary buffer).
- That allocation is part of the algorithm's cost, so it stays inside the
  timed region.
