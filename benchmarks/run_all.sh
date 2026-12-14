#!/usr/bin/env bash
# benchmarks/run_all.sh  (Member 5)
# Convenience script: builds the project for -O2 and -O3, runs the correctness
# tests, generates the datasets if they are missing, and runs the benchmark for both.
#
#   ./benchmarks/run_all.sh                      # everything
#   ./benchmarks/run_all.sh --n 100000,1000000   # extra options go to ./benchmark
#
# Results are APPENDED to benchmarks/results/raw_results.csv and summary.csv.
# Delete those two files first if you want a fresh start.
set -euo pipefail
cd "$(dirname "$0")/.."

git submodule update --init   # IPS4o library (pinned commit)

for opt in O2 O3; do
    dir="build-${opt,,}"
    cmake -S . -B "$dir" -DCMAKE_BUILD_TYPE="$opt"
    cmake --build "$dir" -j

    echo "== correctness tests ($opt) =="
    "./$dir/correctness_tests" | tail -n 1      # must say: ALL TESTS PASSED
    "./$dir/radix_tests" | tail -n 1
    "./$dir/pdqsort_tests" | tail -n 1

    if ! ls datasets/uniform/*.bin >/dev/null 2>&1; then
        echo "== generating synthetic datasets =="
        "./$dir/generate_data" --all
    fi

    echo "== benchmark ($opt) =="
    "./$dir/benchmark" "$@"
done
