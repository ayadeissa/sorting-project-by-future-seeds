# IPS4o (In-place Parallel Super Scalar Samplesort)

Integration of the IPS4o sorting algorithm into the "Sorting in Practice" project.

## Source and pinned version

- Library: https://github.com/ips4o/ips4o
- Pinned commit: 1ceaeda624fb098b0be499a26412af1654cdc8e6
- Commit date: Mon Nov 30 2026
- Location in this repository: `algorithms/ips4o/third_party/ips4o`
  (header-only library; see its own README and LICENSE)

How to obtain exactly this version:

```bash
git clone --recurse-submodules https://github.com/ips4o/ips4o.git algorithms/ips4o/third_party/ips4o
git -C algorithms/ips4o/third_party/ips4o checkout 1ceaeda624fb098b0be499a26412af1654cdc8e6
```

## Files

| File | Purpose |
|---|---|
| `ips4o_wrapper.h` | Public interface (the only header other code needs to include) |
| `ips4o_wrapper.cpp` | Implementation; the only file that includes the IPS4o library |
| `third_party/ips4o/` | The IPS4o library at the pinned commit |

## Interface

```cpp
using Key = std::uint64_t;

namespace ips4o {
void sort(std::vector<Key>& data, unsigned int num_threads);
}
```

The function sorts `data` in ascending order, in place. It is an overload that
lives in the library's own `ips4o` namespace (the library's functions take an
iterator range, so there is no name clash).

## How `num_threads` is handled

- `num_threads` = 0 or 1: sequential IPS4o (`ips4o::sort(begin, end)`).
- `num_threads` > 1: parallel IPS4o (`ips4o::parallel::sort(begin, end, std::less<Key>{}, num_threads)`).
- The library may internally use fewer threads than requested for small
  inputs (see `numThreadsFor` in `include/ips4o/ips4o.hpp`).
- Thread backend: C++ `std::thread` (built with `-pthread`, without `-fopenmp`).

## Dependencies

- C++17 compiler (tested with g++ 15.2.0)
- Intel TBB headers and library (Ubuntu: `sudo apt install libtbb-dev`)
- libatomic (normally installed together with GCC)
- x86-64 CPU (the flag `-mcx16` enables 16-byte atomic instructions)

## Compiler flags used so far

```
-std=c++17 -O2 -pthread -mcx16 -ltbb -latomic
```

These flags must be unified with the other algorithms in the shared
`CMakeLists.txt` so that all runs use the same compiler settings.

## Build and test

```bash
g++ -std=c++17 -O2 -pthread -mcx16 \
  -I algorithms/ips4o \
  -I algorithms/ips4o/third_party/ips4o/include \
  algorithms/ips4o/ips4o_wrapper.cpp tests/correctness_tests.cpp \
  -o correctness_tests -ltbb -latomic
./correctness_tests
```

The tests compare IPS4o against `std::sort` for: empty input, one element,
already sorted, reverse sorted, many duplicates, all elements equal, only
min/max values, nearly sorted, 5,000,000 random keys, and 301 small random
sizes (0..300), each with 0, 1, 2, 4, 8 and 16 threads.

Result on 2026-12-13: 60 passed, 0 failed.
Environment: Ubuntu 26.04.1 LTS (running under WSL), g++ 15.2.0.

## Limitations

- Tested only on x86-64 Ubuntu under WSL.
- This folder contains correctness tests only; performance measurements are
  done by the benchmark harness (Member 5).
