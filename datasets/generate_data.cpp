// Reproducible dataset generator for "Sorting in Practice" (Member 4).
//
// Binary format (same layout as the SOSD uint64 files), little-endian:
//   [uint64 count][uint64 key_0]...[uint64 key_{count-1}]
//
// Only std::mt19937_64 is taken from <random>: its output is fixed by the C++
// standard. std::*_distribution classes are avoided because their results can
// differ between standard libraries.

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace datagen {

namespace fs = std::filesystem;
using Key = std::uint64_t;

constexpr const char* kGeneratorVersion = "1.0";
constexpr double kSwapFraction = 0.01;          // nearly_sorted: swaps = n * 0.01
constexpr std::uint64_t kDistinctValues = 100;  // duplicates: number of different keys

// Mixes bits, so that each (distribution, size) pair gets its own random stream.
inline std::uint64_t splitmix64(std::uint64_t x) {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

// FNV-1a over the key bytes (lowest byte first). Used to compare datasets.
inline std::uint64_t checksum(const std::vector<Key>& data) {
    std::uint64_t h = 14695981039346656037ULL;
    for (Key k : data) {
        for (int i = 0; i < 8; ++i) {
            h ^= (k >> (8 * i)) & 0xFF;
            h *= 1099511628211ULL;
        }
    }
    return h;
}

inline std::uint64_t derive_seed(std::uint64_t base, const std::string& dist, std::size_t n) {
    std::uint64_t s = splitmix64(base);
    for (unsigned char c : dist) s = splitmix64(s ^ c);
    return splitmix64(s ^ static_cast<std::uint64_t>(n));
}

// Unbiased random number in [0, bound). Requires bound > 0.
inline std::uint64_t bounded(std::mt19937_64& rng, std::uint64_t bound) {
    const std::uint64_t threshold = (0 - bound) % bound;
    while (true) {
        const std::uint64_t r = rng();
        if (r >= threshold) return r % bound;
    }
}

inline void shuffle(std::vector<Key>& data, std::mt19937_64& rng) {
    for (std::size_t i = data.size(); i > 1; --i) {
        std::swap(data[i - 1], data[bounded(rng, i)]);
    }
}

// Generates one synthetic dataset. `seed` is the derived seed.
inline std::vector<Key> generate(const std::string& dist, std::size_t n, std::uint64_t seed) {
    std::mt19937_64 rng(seed);
    std::vector<Key> data(n);

    if (dist == "uniform") {
        for (Key& k : data) k = rng();
    } else if (dist == "skewed") {
        // key = u^4 * 2^64 with u uniform in [0, 1): many small keys, few large ones.
        for (Key& k : data) {
            const double u = static_cast<double>(rng() >> 11) * 0x1.0p-53;
            const double u2 = u * u;
            k = static_cast<Key>((u2 * u2) * 0x1.0p64);
        }
    } else if (dist == "nearly_sorted") {
        for (Key& k : data) k = rng();
        std::sort(data.begin(), data.end());
        const std::size_t swaps = static_cast<std::size_t>(n * kSwapFraction);
        for (std::size_t i = 0; i < swaps; ++i) {
            const std::size_t a = bounded(rng, n);
            const std::size_t b = bounded(rng, n);
            std::swap(data[a], data[b]);
        }
    } else if (dist == "duplicates") {
        std::vector<Key> values(kDistinctValues);
        for (Key& v : values) v = rng();
        for (Key& k : data) k = values[bounded(rng, kDistinctValues)];
    } else {
        throw std::runtime_error("unknown distribution: " + dist);
    }
    return data;
}

inline void write_dataset(const fs::path& path, const std::vector<Key>& data) {
    std::ofstream out(path, std::ios::binary);
    if (!out) throw std::runtime_error("cannot open for writing: " + path.string());
    const std::uint64_t count = data.size();
    out.write(reinterpret_cast<const char*>(&count), sizeof(count));
    out.write(reinterpret_cast<const char*>(data.data()),
              static_cast<std::streamsize>(count * sizeof(Key)));
    out.close();
    if (!out) throw std::runtime_error("write failed: " + path.string());
}

// SOSD files are SORTED. We take `n` keys uniformly without replacement and then
// shuffle them, otherwise every algorithm would receive already sorted input.
inline std::vector<Key> sample_sosd(const fs::path& path, std::size_t n, std::uint64_t seed) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open SOSD file: " + path.string());

    std::uint64_t total = 0;
    in.read(reinterpret_cast<char*>(&total), sizeof(total));
    const std::uint64_t size = fs::file_size(path);
    if (!in || size < 8 || (size - 8) % 8 != 0 || (size - 8) / 8 != total) {
        throw std::runtime_error("not a valid uint64 SOSD file (is it uint32 or compressed?)");
    }
    if (n > total) throw std::runtime_error("SOSD file has fewer keys than requested");

    std::mt19937_64 rng(seed);
    std::vector<Key> sample;
    sample.reserve(n);
    std::vector<Key> buffer(1 << 16);
    std::uint64_t remaining = total;

    while (sample.size() < n) {
        const std::size_t chunk =
            static_cast<std::size_t>(std::min<std::uint64_t>(buffer.size(), remaining));
        in.read(reinterpret_cast<char*>(buffer.data()),
                static_cast<std::streamsize>(chunk * sizeof(Key)));
        if (!in) throw std::runtime_error("SOSD file read failed");
        for (std::size_t i = 0; i < chunk && sample.size() < n; ++i, --remaining) {
            // Selection sampling (Knuth, Algorithm S).
            if (bounded(rng, remaining) < n - sample.size()) sample.push_back(buffer[i]);
        }
    }
    shuffle(sample, rng);
    return sample;
}

inline void write_metadata(const fs::path& path, const std::string& name, const std::string& dist,
                           const std::vector<Key>& data, std::uint64_t base_seed,
                           std::uint64_t seed, const std::string& file,
                           const std::string& source) {
    std::string params = "{}";
    if (dist == "skewed") params = "{\"formula\": \"floor(u^4 * 2^64)\"}";
    if (dist == "nearly_sorted") params = "{\"swap_fraction\": 0.01}";
    if (dist == "duplicates") params = "{\"distinct_values\": 100}";
    if (dist == "sosd") params = "{\"sampling\": \"without replacement, then shuffled\"}";

    std::ofstream out(path);
    if (!out) throw std::runtime_error("cannot write metadata: " + path.string());
    out << "{\n"
        << "  \"name\": \"" << name << "\",\n"
        << "  \"distribution\": \"" << dist << "\",\n"
        << "  \"count\": " << data.size() << ",\n"
        << "  \"key_type\": \"uint64\",\n"
        << "  \"base_seed\": " << base_seed << ",\n"
        << "  \"derived_seed\": " << seed << ",\n"
        << "  \"parameters\": " << params << ",\n"
        << "  \"source\": \"" << source << "\",\n"
        << "  \"file\": \"" << file << "\",\n"
        << "  \"fnv1a64\": \"" << std::hex << checksum(data) << std::dec << "\",\n"
        << "  \"generator_version\": \"" << kGeneratorVersion << "\",\n"
        << "  \"compiler\": \"" << __VERSION__ << "\"\n"
        << "}\n";
    out.close();
    if (!out) throw std::runtime_error("metadata write failed: " + path.string());
}

}  // namespace datagen

#ifndef GENERATE_DATA_NO_MAIN

namespace {

namespace fs = std::filesystem;

std::uint64_t parse_u64(const std::string& text) {
    if (text.empty() || text.find_first_not_of("0123456789") != std::string::npos) {
        throw std::runtime_error("expected a non-negative integer, got: '" + text + "'");
    }
    errno = 0;
    const unsigned long long v = std::strtoull(text.c_str(), nullptr, 10);
    if (errno != 0) throw std::runtime_error("number too large: " + text);
    return v;
}

// Allows letters, digits, '_' and '-' (the name goes into paths and JSON).
void check_name(const std::string& s) {
    for (char c : s) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                        (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok) throw std::runtime_error("--name may contain only letters, digits, _ and -");
    }
    if (s.empty()) throw std::runtime_error("sosd needs --name, for example --name books");
}

void usage() {
    std::cout <<
        "Usage:\n"
        "  generate_data --all [--sizes 100000,1000000,10000000] [--seed 42] [--out datasets]\n"
        "  generate_data --distribution uniform|skewed|nearly_sorted|duplicates --n N\n"
        "                [--seed 42] [--out datasets]\n"
        "  generate_data --distribution sosd --input FILE --name books --n N\n"
        "                [--seed 42] [--out datasets]\n";
}

void make_one(const fs::path& root, const std::string& dist, std::size_t n,
              std::uint64_t base_seed, const std::string& input, const std::string& name) {
    const std::string label = dist == "sosd" ? "sosd_" + name : dist;
    const std::string stem =
        label + "_n" + std::to_string(n) + "_seed" + std::to_string(base_seed);
    const std::uint64_t seed = datagen::derive_seed(base_seed, label, n);

    const std::vector<datagen::Key> data = dist == "sosd"
        ? datagen::sample_sosd(input, n, seed)
        : datagen::generate(dist, n, seed);

    fs::create_directories(root / dist);
    fs::create_directories(root / "metadata");
    const fs::path file = root / dist / (stem + ".bin");
    datagen::write_dataset(file, data);

    std::string source = "synthetic";
    if (dist == "sosd") source = "SOSD " + name + " (" + std::to_string(fs::file_size(input)) + " bytes)";
    datagen::write_metadata(root / "metadata" / (stem + ".json"), stem, dist, data, base_seed,
                            seed, dist + "/" + stem + ".bin", source);
    std::cout << "written " << file.string() << "\n";
}

}  // namespace

int main(int argc, char** argv) {
    try {
        std::string dist, input, name, out = "datasets", sizes = "100000,1000000,10000000";
        std::uint64_t seed = 42, n = 0;
        bool all = false;

        for (int i = 1; i < argc; ++i) {
            const std::string a = argv[i];
            auto value = [&]() -> std::string {
                if (i + 1 >= argc) throw std::runtime_error("missing value for " + a);
                return argv[++i];
            };
            if (a == "--all") all = true;
            else if (a == "--distribution") dist = value();
            else if (a == "--n") n = parse_u64(value());
            else if (a == "--sizes") sizes = value();
            else if (a == "--seed") seed = parse_u64(value());
            else if (a == "--input") input = value();
            else if (a == "--name") name = value();
            else if (a == "--out") out = value();
            else if (a == "--help") { usage(); return 0; }
            else throw std::runtime_error("unknown option: " + a);
        }

        if (all) {
            std::size_t start = 0;
            while (start <= sizes.size()) {
                const std::size_t comma = std::min(sizes.find(',', start), sizes.size());
                const std::uint64_t size = parse_u64(sizes.substr(start, comma - start));
                for (const char* d : {"uniform", "skewed", "nearly_sorted", "duplicates"}) {
                    make_one(out, d, size, seed, "", "");
                }
                start = comma + 1;
            }
            return 0;
        }

        if (dist.empty() || n == 0) { usage(); return 1; }
        if (dist == "sosd") {
            check_name(name);
            if (input.empty()) throw std::runtime_error("sosd needs --input FILE");
        } else if (dist != "uniform" && dist != "skewed" && dist != "nearly_sorted" &&
                   dist != "duplicates") {
            throw std::runtime_error("unknown distribution: " + dist);
        }
        make_one(out, dist, n, seed, input, name);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
}

#endif  // GENERATE_DATA_NO_MAIN
