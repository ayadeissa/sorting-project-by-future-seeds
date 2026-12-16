# Analysis (Member 6)

Statistical analysis and visualisation of the benchmark results for
"Sorting in Practice: An Experimental Comparison of Radix Sort, pdqsort, IPS4o, and std::sort".

## Files

| File | Purpose |
|---|---|
| `analysis.ipynb` | Main notebook: loading, validation, statistics, charts, key findings |
| `statistical_tests.py` | Statistical tests (Mann-Whitney U with Holm correction); also runnable as a script |
| `charts/` | PNG charts produced by the notebook |

## Input

`../benchmarks/results/raw_results.csv` (Member 5): 1470 rows, one per measured run
(5 distributions x 3 sizes x O2/O3 x 7 repetitions; IPS4o with 1, 2, 4 and 8 threads).
`cache_misses` and `branch_misses` are empty in every row (WSL2 has no hardware
counters), so they are not analysed.

## How to run

Requirements: Python 3, pandas, numpy, matplotlib, scipy, jupyter.
Versions used: pandas 3.0.1, numpy 2.4.3, matplotlib 3.10.8, scipy 1.17.1

    python -c "import pandas, numpy, matplotlib, scipy; print(pandas.__version__, numpy.__version__, matplotlib.__version__, scipy.__version__)"

1. Open `analysis.ipynb` from inside the `analysis/` folder (paths are relative to it).
2. Run "Restart & Run All". Charts are written to `charts/`.
3. Optional: `python statistical_tests.py` prints the three test tables.

## What the notebook does

1. Load and validate: 1470 rows, all runs valid, 210 configurations x 7 runs, one checksum per
   dataset name, medians/quartiles identical to `summary.csv`.
2. Descriptive statistics: median, Q1, Q3, IQR and relative IQR per configuration. A
   configuration is flagged noisy if relative IQR > 10 % (our own threshold). Drift check over
   the repetition number.
3. Best algorithm per (optimisation level, distribution, size) at threads = 1.
4. Runtime and time per key versus input size.
5. Statistical tests (see below).
6. Log-log scaling: slope over the three sizes and time-per-key ratio (n=1e7 vs n=1e5).
7. IPS4o thread scaling: speedup = t(1 thread) / t(T threads), efficiency = speedup / T.
8. Ablation: O2 versus O3.
9. Parallel IPS4o versus the best sequential algorithm.
10. Memory (RSS-based estimate).
11. Sensitivity to the data distribution.
12. Key findings, hypotheses and limitations (last cell of the notebook).

## Charts

| File | Content |
|---|---|
| `runtime_vs_n_O2.png`, `runtime_vs_n_O3.png` | Median runtime vs n, log-log, threads = 1, error bars Q1 to Q3 |
| `ns_per_key_O2.png`, `ns_per_key_O3.png` | Median time per key vs n, threads = 1 |
| `ips4o_speedup_O2.png`, `ips4o_speedup_O3.png` | IPS4o speedup vs thread count |
| `runtime_by_distribution_1e7.png` | Runtime by distribution at n = 1e7, threads = 1 |

## Statistical methods

- Descriptive statistics: median and IQR (linear-interpolation quartiles, the numpy default).
- Tests: two-sided Mann-Whitney U on the 7 runs of each configuration, Holm correction inside
  each family: best vs runner-up (30 tests), O2 vs O3 (60 tests), parallel IPS4o vs best
  sequential (30 tests). Significance level 0.05.
- Wilcoxon signed-rank was not used. The harness runs the repetitions of one algorithm
  consecutively (not interleaved), so pairing by repetition number carries no information.
  With 7 pairs, its smallest possible p-value (about 0.016) also could not survive correction
  for many tests. The smallest possible p-value of Mann-Whitney U with 7 vs 7 runs is about 0.0006.
- "Not significant" means the two algorithms could not be separated with 7 runs; it does not
  mean they are equal. The tests describe repeatability on one dataset instance (seed 42) on
  one machine, not generalisation to other datasets.

## Limitations

- One machine (WSL2, Intel Core 7 150U) and no hardware counters: cache misses and branch
  mispredictions are not analysed. Explanations involving them are hypotheses.
- One dataset per (distribution, n), seed 42; only 3 sizes; 7 repetitions.
- O2 and O3 are separate sessions; the sosd runs were done about 5 hours after the other
  distributions, on the same machine and settings.
- Runs are not interleaved, so a slow drift of the machine over a session cannot be excluded.
- Memory is an RSS estimate with page granularity; values at n = 1e5 are not reliable.
- The best algorithm and the best IPS4o thread count were selected from the same data they
  are tested on.
