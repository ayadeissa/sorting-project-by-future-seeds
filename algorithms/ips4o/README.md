# IPS4o (In-place Parallel Super Scalar Samplesort)

Integration of the IPS4o sorting algorithm into the "Sorting in Practice" project.

## Source and pinned version

- Library: https://github.com/ips4o/ips4o
- Pinned commit: 1ceaeda624fb098b0be499a26412af1654cdc8e6
- Commit date: Mon Nov 30 2026
- Location in this repository: `algorithms/ips4o/third_party/ips4o`
  (git submodule; header-only library, see its own README and LICENSE)

After cloning this repository, fetch the library at the pinned commit with:

```bash
git submodule update --init
```

(or clone with `git clone --recurse-submodules <repo-url>`).

## Files

| File | Purpose |
|---|---|
| `ips4o_wrapper.h` | Public interface (the only header other code needs to include) |
| `ips4o_wrapper.cpp` | Implementation; the only file that includes the IPS4o library |
| `third_party/ips4o/` | The IPS4o library at the pinned commit (submodule) |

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
- Thread backend: C++ `std::thread` (not OpenMP).

## Dependencies

- C++17 compiler (tested with g++ 15.2.0) and CMake
- Intel TBB headers and library (Ubuntu: `sudo apt install libtbb-dev`)
- libatomic (normally installed together with GCC)
- x86-64 CPU (the flag `-mcx16` enables 16-byte atomic instructions)

## Compiler flags

The CMake target `ips4o` (see `CMakeLists.txt`) compiles the wrapper with
`-pthread -mcx16` and links `Threads::Threads`, `tbb` and `atomic`.

`-pthread` must stay: it defines `_REENTRANT`, and the library only compiles
its parallel code (`ips4o::parallel`) when that macro is defined. Without it
the build fails with "'ips4o::parallel' has not been declared".

## Build and test

```bash
cmake -S . -B build-o2 -DCMAKE_BUILD_TYPE=O2   # or O3
cmake --build build-o2 -j
./build-o2/correctness_tests
```

The shared test `tests/correctness_tests.cpp` runs `ips4o::sort` with 1 thread
and with 4 threads on: empty input, one element, already sorted, reverse
sorted, duplicate values, min and max keys, and four large datasets of
1,000,000 keys (uniform, skewed, nearly sorted, duplicates). Every result is
compared with `std::stable_sort`.

Result on 2026-12-13 with the O2 and O3 builds: all 45 tests of the shared test
file pass (20 of them are IPS4o), 0 failures.
Environment: Ubuntu 26.04.1 LTS (running under WSL), g++ 15.2.0.

During development, a separate standalone test (not committed) also passed 60
cases with 0, 1, 2, 4, 8 and 16 threads, including 5,000,000 random keys.

## Limitations

- Tested only on x86-64 Ubuntu under WSL.
- Only correctness is tested here; performance measurements are done by the
  benchmark harness (Member 5).
