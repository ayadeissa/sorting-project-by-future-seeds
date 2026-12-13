# Datasets (Member 4)

## Build and generate (run from the project root)
    cmake -S . -B build -DCMAKE_BUILD_TYPE=O2
    cmake --build build
    ./build/generate_data --all

`--all` creates the 4 synthetic distributions for n = 100000, 1000000, 10000000 with
seed 42 (about 355 MB). Use `--sizes` and `--seed` to change this. For one dataset:

    ./build/generate_data --distribution skewed --n 1000000 --seed 42

## Distributions
| Name | Definition |
|---|---|
| uniform | Keys uniform over the whole uint64 range |
| skewed | floor(u^4 * 2^64), u uniform in [0,1). About 50% of keys are below 2^60 |
| nearly_sorted | Sorted uniform keys, then n*0.01 random swaps (at most 2% of positions move) |
| duplicates | Only 100 distinct keys, each chosen with equal probability |
| sosd | n keys sampled without replacement from a SOSD file, then shuffled |

## Reproducibility
- Random engine: `std::mt19937_64`. No `std::*_distribution` classes are used.
- Each (distribution, n) pair gets its own seed, derived from the base seed.
- Each dataset has `metadata/<name>.json` with seeds, parameters and an FNV-1a checksum.
  Commit these JSON files. Do not commit `.bin` files (`.gitignore` excludes them).
- Two team members with the same command should get the same `fnv1a64` value.

## File format
Little-endian: `uint64 count`, followed by `count` uint64 keys.

## Loading a dataset (for Member 5)
    std::ifstream in(path, std::ios::binary);
    std::uint64_t count = 0;
    in.read(reinterpret_cast<char*>(&count), sizeof(count));
    std::vector<Key> data(count);
    in.read(reinterpret_cast<char*>(data.data()), count * sizeof(Key));
    if (!in) { /* report an error and stop */ }

Load the file once, outside the timed region, and sort a fresh copy in every run.

## SOSD keys
SOSD files are not included in this project and must be downloaded once.

1. Open the SOSD data page (Harvard Dataverse, "Searching on Sorted Data"):
   https://dataverse.harvard.edu/dataset.xhtml?persistentId=doi:10.7910/DVN/JGVF9A
2. Download a **uint64** file, for example the books (amzn), fb or wiki 200M file.
3. Decompress it into `datasets/sosd/` (for `.zst`: `zstd -d FILE.zst`).
4. Create samples (replace FILE with the real file name):

       ./build/generate_data --distribution sosd --input datasets/sosd/FILE --name books --n 1000000

The original SOSD files are sorted; that is why the generator shuffles the sample.
Project page: https://github.com/learnedsystems/SOSD
