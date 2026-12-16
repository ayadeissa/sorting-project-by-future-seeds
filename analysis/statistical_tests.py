"""Statistical tests for the sorting benchmark (Member 6)."""
import numpy as np
import pandas as pd
from scipy.stats import mannwhitneyu

CELL = ["opt_level", "distribution", "n"]


def holm_adjust(p_values):
    """Holm step-down adjusted p-values."""
    p = np.asarray(p_values, dtype=float)
    m = len(p)
    adjusted = np.empty(m)
    running_max = 0.0
    for rank, idx in enumerate(np.argsort(p)):
        running_max = max(running_max, (m - rank) * p[idx])
        adjusted[idx] = min(1.0, running_max)
    return adjusted


def best_vs_runner_up(valid_df, alpha=0.05):
    """In every (opt_level, distribution, n) cell at threads=1, test the algorithm
    with the lowest median against the one with the second lowest median."""
    seq = valid_df[valid_df["threads"] == 1]
    rows = []
    for cell, g in seq.groupby(CELL):
        medians = g.groupby("algorithm")["time_ns"].median().sort_values()
        best, second = medians.index[0], medians.index[1]
        a = g.loc[g["algorithm"] == best, "time_ns"]
        b = g.loc[g["algorithm"] == second, "time_ns"]
        res = mannwhitneyu(a, b, alternative="two-sided")
        rows.append({
            **dict(zip(CELL, cell)),
            "best": best,
            "runner_up": second,
            "median_ratio": medians.iloc[1] / medians.iloc[0],
            "p_value": res.pvalue,
        })
    out = pd.DataFrame(rows)
    out["p_holm"] = holm_adjust(out["p_value"])
    out["significant"] = out["p_holm"] < alpha
    return out



def o2_vs_o3(valid_df, alpha=0.05):
    """For every (distribution, n, algorithm) at threads=1: O2 vs O3 runtimes."""
    seq = valid_df[valid_df["threads"] == 1]
    rows = []
    for (dist, n, algo), g in seq.groupby(["distribution", "n", "algorithm"]):
        o2 = g.loc[g["opt_level"] == "O2", "time_ns"]
        o3 = g.loc[g["opt_level"] == "O3", "time_ns"]
        res = mannwhitneyu(o2, o3, alternative="two-sided")
        rows.append({
            "distribution": dist, "n": n, "algorithm": algo,
            "o2_over_o3": o2.median() / o3.median(),  # > 1 means O3 is faster
            "p_value": res.pvalue,
        })
    out = pd.DataFrame(rows)
    out["p_holm"] = holm_adjust(out["p_value"])
    out["significant"] = out["p_holm"] < alpha
    return out



def parallel_vs_best_sequential(valid_df, alpha=0.05):
    """Per (opt_level, distribution, n): the best IPS4o thread count (threads > 1)
    against the best algorithm at threads = 1. Both are chosen by median runtime
    from the same data, which favours IPS4o slightly (selection bias)."""
    rows = []
    for cell, g in valid_df.groupby(CELL):
        med = g.groupby(["algorithm", "threads"])["time_ns"].median()
        threads_lvl = med.index.get_level_values("threads")
        algo_lvl = med.index.get_level_values("algorithm")
        seq_med = med[threads_lvl == 1]
        par_med = med[(algo_lvl == "ips4o") & (threads_lvl > 1)]
        best_seq = seq_med.idxmin()      # (algorithm, 1)
        best_par = par_med.idxmin()      # ("ips4o", t)
        a = g[(g["algorithm"] == best_par[0]) & (g["threads"] == best_par[1])]["time_ns"]
        b = g[(g["algorithm"] == best_seq[0]) & (g["threads"] == best_seq[1])]["time_ns"]
        res = mannwhitneyu(a, b, alternative="two-sided")
        rows.append({
            **dict(zip(CELL, cell)),
            "best_sequential": best_seq[0],
            "best_ips4o_threads": best_par[1],
            "seq_over_par": seq_med.min() / par_med.min(),  # > 1: parallel IPS4o faster
            "p_value": res.pvalue,
        })
    out = pd.DataFrame(rows)
    out["p_holm"] = holm_adjust(out["p_value"])
    out["significant"] = out["p_holm"] < alpha
    return out

    
if __name__ == "__main__":
    from pathlib import Path

    # Path is built from this file's location, so it works from any terminal folder
    csv_path = (Path(__file__).resolve().parent.parent
                / "benchmarks" / "results" / "raw_results.csv")
    data = pd.read_csv(csv_path, dtype={"dataset_fnv1a64": str})
    valid_runs = data[data["valid"] == 1]
    for title, func in [
        ("Best vs runner-up (threads = 1)", best_vs_runner_up),
        ("O2 vs O3 ablation (threads = 1)", o2_vs_o3),
        ("Parallel IPS4o vs best sequential", parallel_vs_best_sequential),
    ]:
        print("\n" + title)
        print(func(valid_runs).round(4).to_string())