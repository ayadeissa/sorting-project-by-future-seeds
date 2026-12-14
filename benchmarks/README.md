# Benchmark harness (Member 5)

One program, `benchmark`, runs all four algorithms (`std_sort`, `radix_sort`,
`pdqsort`, `ips4o`) on identical input data and records every single measurement.

## Files

| File | Purpose |
|---|---|
| `benchmark.cpp` | The harness (the only program that measures anything) |
| `config.h` | Defaults: warm-up runs, repetitions, IPS4o thread counts, folder names |
| `run_all.sh` | Optional helper: builds -O2 and -O3, runs the tests, runs the benchmark twice |
| `results/raw_results.csv` | **Every** measured run, one row each (input for Member 6) |
| `results/summary.csv` | Median and IQR per configuration (derived from the same runs) |
| `results/environment_<id>.txt` | Hardware, OS, compiler, flags, settings of one session |

## Build and run (from the project root, Ubuntu)

    sudo apt install build-essential cmake libtbb-dev linux-tools-common linux-tools-generic
    git submodule update --init                       # IPS4o at the pinned commit
    cmake -S . -B build-o2 -DCMAKE_BUILD_TYPE=O2
    cmake --build build-o2 -j
    ./build-o2/generate_data --all                    # if datasets/ is still empty
    ./build-o2/benchmark                              # all datasets, all algorithms

    cmake -S . -B build-o3 -DCMAKE_BUILD_TYPE=O3      # second optimisation level
    cmake --build build-o3 -j
    ./build-o3/benchmark

`./benchmarks/run_all.sh` does all of the above (plus the correctness tests).

Useful options (`./build-o2/benchmark --help` lists all):

| Option | Meaning |
|---|---|
| `--dist uniform,skewed` | only these distributions |
| `--n 100000,1000000` | only these sizes |
| `--algos pdqsort,ips4o` | only these algorithms |
| `--threads 1,2,4,8` | thread counts for IPS4o (default 1,2,4,8) |
| `--reps 7` / `--warmup 2` | measured / warm-up runs (reps must be >= 5) |
| `--no-counters` | skip the perf hardware counters |

The datasets are found automatically: every `datasets/<distribution>/*.bin`.
SOSD files must be provided by Member 4 (see `datasets/README.md`).

## How a measurement works (fairness rules)

For each dataset the harness loads the file once, checks its FNV-1a checksum against
`datasets/metadata/<name>.json` (a different checksum means "not the team's data" and the
dataset is skipped), and builds a trusted reference with `std::stable_sort`.
Then, for every algorithm (and every thread count for IPS4o):

1. **Warm-up**: 2 runs, thrown away.
2. **Measured runs**: 7 runs (default). Each one:
   copy the original unsorted data into a work vector (not timed) -> reset the peak-memory
   counter and start the hardware counters (not timed) -> **time only `sort(work, threads)`**
   with `std::chrono::steady_clock` -> stop counters, read memory (not timed) ->
   compare `work == reference` (not timed).
3. A run whose result differs from the reference is written with `valid = 0`, is excluded
   from the statistics, and makes the program exit with code 1. **Such data is invalid.**

Thread handling: `std_sort`, `radix_sort` and `pdqsort` are sequential and always run with
`threads = 1`. IPS4o runs with each requested thread count; counts above the number of
hardware threads are skipped (unless `--allow-oversubscribe`), because they would not
measure real parallelism.

All algorithms in one session use the same binary, so the same compiler and flags.
-O2 and -O3 are two sessions (two build folders); both append to the same CSV files and are
distinguished by the `opt_level` and `experiment_id` columns.

## `raw_results.csv` columns

| Column | Meaning |
|---|---|
| `experiment_id` | UTC start time + optimisation level; links rows to `environment_<id>.txt` |
| `opt_level` | `O2` or `O3` |
| `distribution`, `dataset`, `n` | e.g. `uniform`, `uniform_n1000000_seed42`, `1000000` |
| `dataset_fnv1a64` | checksum of the input; proves identical input for all algorithms |
| `algorithm`, `threads` | `std_sort`/`radix_sort`/`pdqsort`/`ips4o`, thread count used |
| `rep` | repetition number 1..R (warm-ups are not stored) |
| `time_ns` | sort time in nanoseconds |
| `valid` | 1 = output equals the reference, 0 = wrong result (do not use) |
| `extra_mem_kb` | extra peak memory during the sort (see below); empty = not measured |
| `cache_misses`, `branch_misses` | perf counters of that run; **empty = not measured** |

An empty field means "could not be measured". Nothing is estimated or filled in.
Rows of the same dataset, algorithm, thread count and `rep` across algorithms form the
paired design needed for the Wilcoxon signed-rank test.

`summary.csv` has median, q1, q3, IQR, min, max of `time_ns` (valid runs only) and the median
memory and counter values. Quantiles use linear interpolation (the numpy/pandas default),
so recomputing them in pandas gives the same numbers.

## Metrics and their limits

**Runtime** is wall-clock time of the sort call only. It is the primary metric.

**Memory** = peak resident memory reached during the sort minus the resident memory just
before it (`VmHWM` after resetting through `/proc/self/clear_refs`, minus `VmRSS`). It
shows memory the algorithm *added* (for example the 8 bytes per key buffer of Radix Sort);
the input itself is not counted. It is an RSS-based estimate: pages that are allocated but
never touched are not counted, and the numbers have page granularity.

**Cache misses / branch mispredictions** use the Linux `perf_event_open` system call
(`cache-misses` = last-level cache misses, `branch-misses`), user space only, summed over all
threads of the process. They need real hardware counters:

- They usually do **not** work inside **WSL2** or most virtual machines (the program then
  prints `HW counters: NOT available`, and the CSV columns stay empty).
- On native Ubuntu, `perf_event_paranoid` of 2 or lower is enough. If the counters fail
  with "Permission denied", run `sudo sysctl kernel.perf_event_paranoid=1`.
- The counters are generic CPU events; their exact meaning differs between CPU vendors and
  models. Do not compare counter values between different machines.
- The numbers include the few instructions of the counter start/stop code. This is
  negligible for the data sizes used here.

If the counters are unavailable on your machine, run the benchmark on a native Linux machine
(lab PC, Linux live USB, or a dual-boot laptop) and state in the paper which machine produced
which metric. Do not mix hardware environments as if they were equivalent.

## Other limitations

- Single process, single machine per session. Close other programs, plug the laptop in,
  and do not use it during a run. Record the CPU governor if you change it.
- Warm-up and repetitions reduce noise but cannot remove it; use the IQR to judge it.
- Radix Sort allocates its buffer inside `sort()`, and IPS4o creates its threads inside
  `sort()`. These costs belong to the algorithm and are therefore part of the measured time.
- The order of the runs is fixed (all repetitions of one configuration in a row), not
  interleaved. Slow drift (e.g. thermal throttling) can therefore favour algorithms
  that run earlier. Check the raw data for trends over `rep`.
- Datasets must come from the team's `generate_data` (checksums are verified). This was
  checked: the 100k and 1M synthetic datasets regenerated on a different machine and compiler
  have the same checksums as the committed metadata.

## Verification of the harness itself

- Median, q1 and q3 in `summary.csv` were compared with pandas (`groupby().quantile()`): identical.
- A deliberately broken algorithm (compile with `-DBENCH_SELFTEST_BROKEN`) is reported as
  invalid in all runs and the program exits with code 1.
- A dataset with a wrong checksum is skipped; `--reps 3` is refused; a CSV with an old header
  is never appended to.
- Radix Sort shows about 7.7 MB extra memory for 1,000,000 keys (theory: 8 bytes x 10^6),
  the in-place algorithms show about 0.

## Deliverable checklist

- [x] `benchmarks/benchmark.cpp`
- [x] `benchmarks/config.h`
- [x] `benchmarks/README.md`
- [x] `benchmarks/results/raw_results.csv`: 1470 valid measurements (5 distributions x
      3 sizes x O2/O3, 7 repetitions per configuration). Measured on WSL2; the machine is
      described in `results/environment_*.txt`. `cache_misses` and `branch_misses` are empty
      because WSL2 provides no hardware counters.
