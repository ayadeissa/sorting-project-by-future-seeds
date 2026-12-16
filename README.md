# Sorting in Practice

An experimental comparison of four sorting algorithms on 64-bit integer keys:
**Radix Sort**, **pdqsort**, **IPS4o** and **std::sort**.

We measure runtime (median and IQR), memory, and thread scaling for IPS4o
across five data distributions and three sizes. Four distributions are
synthetic; the fifth uses separately downloaded SOSD data.
Cache misses and branch mispredictions are measured only where hardware counters
are available (they are not on WSL2).
No algorithm is assumed to be best in advance.

## Repository layout

| Folder | Content |
|---|---|
| `algorithms/radix`, `pdqsort`, `ips4o`, `std_sort` | The four sorters, each with a wrapper and a README |
| `datasets/` | Data generator, dataset metadata (seeds, checksums), SOSD instructions |
| `benchmarks/` | Benchmark harness, helper script and raw/summary results |
| `tests/` | Correctness tests and their results |
| `analysis/` | Statistical analysis and charts |

## Shared interface

All sorters sort the same key type through the same function:

```cpp
using Key = std::uint64_t;
void sort(std::vector<Key>& data, unsigned int num_threads);
```

Namespaces: `radix::sort`, `pdq::sort`, `ips4o::sort`, `baseline::sort`.
Only IPS4o uses `num_threads`; the others are sequential and ignore it.

## Requirements

Ubuntu/Linux, a C++17 compiler (g++), CMake 3.16 or newer, Git and Intel TBB
(needed to build IPS4o):

```bash
sudo apt install build-essential cmake git libtbb-dev
```

## Get the code

IPS4o is a git submodule, so clone with submodules:

```bash
git clone --recurse-submodules https://github.com/ayadeissa/sorting-project-by-future-seeds.git
```

If you already cloned without it: `git submodule update --init`.

## Build and test

Two separate build directories are used to compare O2 and O3 optimization levels.

Configure and build O2:

```bash
cmake -S . -B build-o2 -DCMAKE_BUILD_TYPE=O2
cmake --build build-o2 --parallel 2
ctest --test-dir build-o2 --output-on-failure
```

Configure and build O3:

```bash
cmake -S . -B build-o3 -DCMAKE_BUILD_TYPE=O3
cmake --build build-o3 --parallel 2
ctest --test-dir build-o3 --output-on-failure
```

## Test results

| File | What it is |
|---|---|
| `tests/test_results.txt` | Unified test suite output: general sorting, Radix-specific, pdqsort-specific, and dataset generator tests. |

All tests must pass before running performance benchmarks.

## Datasets and benchmark

```bash
./build-o2/generate_data --all     # about 355 MB, not committed to Git
./benchmarks/run_all.sh            # builds O2 and O3, runs tests and the benchmark
```

SOSD keys must be downloaded separately; see `datasets/README.md`.
Details of the measurement method are in `benchmarks/README.md`.
`run_all.sh` appends to `benchmarks/results/*.csv`; delete them first for a fresh run.

## Third-party code

| Library | How it is included | Pinned version |
|---|---|---|
| IPS4o (https://github.com/ips4o/ips4o) | git submodule | commit `1ceaeda624fb098b0be499a26412af1654cdc8e6` |
| pdqsort (https://github.com/orlp/pdqsort) | single header copied into `algorithms/pdqsort/third_party/pdqsort` (license included) | commit `b1ef26a55cdb60d236a5cb199c4234c704f46726` |

## Limitations

- The committed results were measured on one machine under WSL2, so cache misses
  and branch mispredictions are not available (those columns are empty).
- Results from different machines must not be compared as if they were equivalent.
