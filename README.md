# Sorting in Practice
### A Comparative Performance Evaluation of Sorting Algorithms

<p align="center">
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-blue?style=for-the-badge&logo=cplusplus" alt="C++17">
  <img src="https://img.shields.io/badge/Build-CMake-064F8C?style=for-the-badge&logo=cmake" alt="CMake">
  <img src="https://img.shields.io/badge/Platform-Linux-orange?style=for-the-badge&logo=linux" alt="Linux">
</p>

## Overview

**Sorting in Practice** is an experimental study comparing four sorting algorithms for 64-bit integer keys:

- **Radix Sort**
- **pdqsort**
- **IPS4o**
- **std::sort**

The project evaluates their performance across different input distributions and dataset sizes, focusing on runtime, memory usage, and IPS4o thread scalability.

The experiments use five data distributions across three dataset sizes. Four distributions are synthetic, while the fifth uses separately downloaded SOSD data.

The goal is to understand how sorting algorithms behave under different workloads rather than assuming that one algorithm is always the fastest.

## Project Objectives

- Implement and integrate four sorting algorithms using a shared interface.
- Verify correctness using a unified test suite.
- Compare performance across different data distributions and input sizes.
- Measure runtime using median and interquartile range (IQR).
- Investigate memory usage and IPS4o thread scaling.
- Analyze and visualize experimental results.

## Algorithms Compared

| Algorithm | Description | Execution |
|---|---|---|
| Radix Sort | Non-comparison-based integer sorting using digit distribution | Sequential |
| pdqsort | Pattern-defeating quicksort | Sequential |
| IPS4o | In-place parallel super scalar sample sort | Parallel |
| std::sort | Standard C++ sorting implementation used as the baseline | Sequential |

### Shared Interface

All algorithms use the same key type and function interface:

```cpp
using Key = std::uint64_t;
void sort(std::vector<Key>& data, unsigned int num_threads);
```

Namespaces:
- `radix::sort`
- `pdq::sort`
- `ips4o::sort`
- `baseline::sort`

Only IPS4o uses the `num_threads` parameter. The other algorithms are sequential and ignore it.

## Experimental Methodology

The evaluation follows a consistent workflow:

1. **Dataset Generation:** Prepare datasets with different distributions and sizes.
2. **Correctness Testing:** Verify that each algorithm produces correctly sorted output.
3. **Benchmarking:** Measure runtime and other available performance metrics.
4. **Performance Comparison:** Compare algorithms across experimental configurations.
5. **Statistical Analysis:** Analyze measurements and visualize the results.

### Performance Metrics

- Runtime: median and interquartile range (IQR).
- Memory usage.
- IPS4o thread scaling.
- Cache misses and branch mispredictions, where hardware counters are available.

> Hardware performance counter availability depends on the host environment and WSL2 configuration.

## Repository Structure

| Directory | Description |
|---|---|
| `algorithms/` | Implementations and wrappers for the four sorting algorithms |
| `datasets/` | Dataset generator, metadata, and SOSD instructions |
| `benchmarks/` | Benchmark harness, scripts, and raw and summary results |
| `tests/` | Unified correctness tests and test results |
| `analysis/` | Statistical analysis and visualization charts |

## Requirements

- Ubuntu/Linux
- C++17 compatible compiler (g++)
- CMake 3.16 or newer
- Git
- Intel TBB (required by IPS4o)

Install the required packages:

```bash
sudo apt update
sudo apt install build-essential cmake git libtbb-dev
```

## Getting Started

Clone the repository with its IPS4o submodule:

```bash
git clone --recurse-submodules https://github.com/ayadeissa/sorting-project-by-future-seeds.git
cd sorting-project-by-future-seeds
```

If the repository was cloned without submodules:

```bash
git submodule update --init
```

## Build and Test

### Build with O2

```bash
cmake -S . -B build-o2 -DCMAKE_BUILD_TYPE=O2
cmake --build build-o2 --parallel 2
ctest --test-dir build-o2 --output-on-failure
```

### Build with O3

```bash
cmake -S . -B build-o3 -DCMAKE_BUILD_TYPE=O3
cmake --build build-o3 --parallel 2
ctest --test-dir build-o3 --output-on-failure
```

The unified correctness test suite checks all integrated sorting algorithms against the expected sorted output.

Test results are recorded in `tests/test_results.txt`.

## Datasets and Benchmarking

Generate the synthetic datasets:

```bash
./build-o2/generate_data --all
```

Run the benchmark suite:

```bash
./benchmarks/run_all.sh
```

The generator prepares datasets with different input distributions and sizes. The SOSD dataset is downloaded separately; see `datasets/README.md` for instructions.

For benchmark configuration, execution details, and output formats, see `benchmarks/README.md`.

Benchmark results are stored under `benchmarks/results/`.

## Results and Analysis

The project organizes its outputs into three main areas:

- `benchmarks/results/`: Raw benchmark measurements and summary results.
- `analysis/`: Statistical analysis, comparisons, and generated charts.
- `tests/test_results.txt`: Output from the unified correctness tests.

Performance results should be interpreted in the context of the experimental environment and hardware configuration.

## Team and Contributions

| Member | Contribution |
|---|---|
| Ahmed Khaled Gomaa | Radix Sort implementation |
| Hatem Mostafa Hatem | pdqsort integration and implementation |
| Mostafa Ragab Abdelwahab | IPS4o integration and wrapper |
| Eyad Ahmed Farouk | std::sort baseline, dataset generator, and correctness tests |
| Gamal Ekramy Mohamed | Benchmarking and performance measurement |
| Mohamed Ahmed Abdellah | Statistical analysis and data visualization |
| John Girgis Wanees | Research paper preparation and writing |

## Third-Party Libraries

| Library | How it is included | Pinned version |
|---|---|---|
| [IPS4o](https://github.com/ips4o/ips4o) | Git submodule | `1ceaeda624fb098b0be499a26412af1654cdc8e6` |
| [pdqsort](https://github.com/orlp/pdqsort) | Single header in `algorithms/pdqsort/third_party/pdqsort` (license included) | `b1ef26a55cdb60d236a5cb199c4234c704f46726` |
## Limitations

- The committed benchmark results were collected on a single machine running under WSL2.
- Results may differ across machines due to hardware, compiler, and system configuration.

## Repository

[View the project on GitHub](https://github.com/ayadeissa/sorting-project-by-future-seeds)
