# Sorting in Practice

An experimental comparison of four sorting algorithms on 64-bit integer keys:
**Radix Sort**, **pdqsort**, **IPS4o** and **std::sort**.

We measure runtime (median and IQR), memory, and thread scaling for IPS4o on
five data distributions and three sizes. Cache misses and branch mispredictions
are measured only where hardware counters are available (they are not on WSL2).
No algorithm is assumed to be best in advance.

## Repository layout

| Folder | Content |
|---|---|
| `algorithms/radix`, `pdqsort`, `ips4o`, `std_sort` | The four sorters, each with a wrapper and a README |
| `datasets/` | Data generator, dataset metadata (seeds, checksums), SOSD instructions |
| `benchmarks/` | Benchmark harness, helper script and raw/summary results |
| `tests/` | Correctness tests and their results |
| `analysis/`, `paper/`, `presentation/` | Statistical analysis, paper and slides (added later) |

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

Two build folders, one per optimization level:

```bash
cmake -S . -B build-o2 -DCMAKE_BUILD_TYPE=O2
cmake --build build-o2 -j
ctest --test-dir build-o2      # use O3 the same way with build-o3
```

## Test results

| File | What it is |
|---|---|
| `tests/test_results.txt` | Output of the shared test `correctness_tests` (all sorters and the data generator) |
| `tests/radix_test_results.txt` | Output of the extra Radix Sort tests (`radix_tests`) |
| `algorithms/pdqsort/test_results.txt` | Output of the extra pdqsort tests (`pdqsort_tests`) |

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
