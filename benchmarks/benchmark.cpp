// benchmarks/benchmark.cpp
// Common benchmark harness for "Sorting in Practice" (Member 5).
//
// What it does, for every dataset and every algorithm:
//   1. loads the dataset ONCE (outside the timed region) and checks its checksum
//      against datasets/metadata/*.json, so everybody sorts the same data;
//   2. builds a trusted sorted reference with std::stable_sort (outside timing);
//   3. runs warm-up runs (thrown away), then N measured runs. Each run
//        - copies the ORIGINAL unsorted data into a work vector   (not timed)
//        - resets the peak-memory counter                         (not timed)
//        - starts the hardware counters                           (not timed)
//        - times ONLY the call  algorithm::sort(work, threads)    (TIMED)
//        - stops the counters and reads the peak memory           (not timed)
//        - compares the result with the reference                 (not timed)
//   4. writes every single measurement to raw_results.csv and the Median / IQR
//      per configuration to summary.csv.
//
// A run whose output differs from the reference is written with valid = 0 and
// must NOT be used in the analysis (project rule: such a result is invalid).

// Reuse the generator's FNV-1a checksum so that our value is bit-for-bit the
// same function that wrote the metadata files (the tests do the same trick).
#define GENERATE_DATA_NO_MAIN
#include "../datasets/generate_data.cpp"

#include "config.h"
#include "ips4o_wrapper.h"
#include "pdqsort_wrapper.h"
#include "radix_sort.h"
#include "std_sort.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#ifdef __linux__
#include <linux/perf_event.h>
#include <malloc.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <sys/utsname.h>
#include <unistd.h>
#endif

// These are set by CMake (see CMakeLists.txt). Defaults keep the file compilable alone.
#ifndef BENCH_OPT_LEVEL
#define BENCH_OPT_LEVEL "unknown"
#endif
#ifndef BENCH_CXX_FLAGS
#define BENCH_CXX_FLAGS "unknown"
#endif
#ifndef BENCH_GIT_COMMIT
#define BENCH_GIT_COMMIT "unknown"
#endif

namespace bench {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

// ---------------------------------------------------------------------------
// Algorithms. All four share ONE signature (the shared integration contract).
// ---------------------------------------------------------------------------
using SortFn = void (*)(std::vector<Key>&, unsigned int);

struct Algorithm {
    std::string name;  // name written to the CSV
    SortFn fn;
    bool parallel;  // true: run with every thread count; false: threads = 1 only
};

#ifdef BENCH_SELFTEST_BROKEN
// Only compiled for the harness self-test: an algorithm that does NOT sort.
// It proves that the correctness check really marks wrong results as invalid.
void broken_sort(std::vector<Key>& data, unsigned int) {
    if (data.size() > 1) std::swap(data.front(), data.back());
}
#endif

std::vector<Algorithm> all_algorithms() {
    return {
        {"std_sort", baseline::sort, false},
        {"radix_sort", radix::sort, false},
        {"pdqsort", pdq::sort, false},
        {"ips4o", ips4o::sort, true},
#ifdef BENCH_SELFTEST_BROKEN
        {"broken_selftest", broken_sort, false},
#endif
    };
}

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------
std::vector<std::string> split(const std::string& text, char sep) {
    std::vector<std::string> parts;
    std::string item;
    std::istringstream in(text);
    while (std::getline(in, item, sep)) {
        if (!item.empty()) parts.push_back(item);
    }
    return parts;
}

std::string read_text_file(const fs::path& path) {
    std::ifstream in(path);
    if (!in) return "";
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// Very small JSON reader: enough for the flat metadata files written by generate_data.
std::string json_string(const std::string& text, const std::string& key) {
    const std::string pattern = "\"" + key + "\"";
    std::size_t p = text.find(pattern);
    if (p == std::string::npos) return "";
    p = text.find(':', p + pattern.size());
    if (p == std::string::npos) return "";
    p = text.find('"', p);
    if (p == std::string::npos) return "";
    const std::size_t e = text.find('"', p + 1);
    if (e == std::string::npos) return "";
    return text.substr(p + 1, e - p - 1);
}

std::uint64_t json_u64(const std::string& text, const std::string& key, std::uint64_t fallback) {
    const std::string pattern = "\"" + key + "\"";
    std::size_t p = text.find(pattern);
    if (p == std::string::npos) return fallback;
    p = text.find(':', p + pattern.size());
    if (p == std::string::npos) return fallback;
    ++p;
    while (p < text.size() && text[p] == ' ') ++p;
    if (p >= text.size() || text[p] < '0' || text[p] > '9') return fallback;
    return std::strtoull(text.c_str() + p, nullptr, 10);
}

std::string hex64(std::uint64_t v) {
    std::ostringstream ss;
    ss << std::hex << v;
    return ss.str();
}

std::string utc_timestamp_compact() {
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
#ifdef __linux__
    gmtime_r(&now, &tm);
#else
    tm = *std::gmtime(&now);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y%m%dT%H%M%SZ", &tm);
    return buf;
}

// ---------------------------------------------------------------------------
// Statistics: Median and IQR.
// Quantile definition = linear interpolation between order statistics at position
// q * (m - 1). This is exactly numpy.percentile(..., method="linear") and the
// pandas default, so Member 6 gets identical numbers when recomputing from raw data.
// ---------------------------------------------------------------------------
double quantile(std::vector<double> values, double q) {
    if (values.empty()) return std::nan("");
    std::sort(values.begin(), values.end());
    const double pos = q * static_cast<double>(values.size() - 1);
    const std::size_t lo = static_cast<std::size_t>(std::floor(pos));
    const std::size_t hi = static_cast<std::size_t>(std::ceil(pos));
    return values[lo] + (pos - static_cast<double>(lo)) * (values[hi] - values[lo]);
}

// ---------------------------------------------------------------------------
// Peak memory (Linux). Strategy:
//   * write "5" to /proc/self/clear_refs  -> resets the process peak RSS (VmHWM)
//   * read VmRSS before the sort and VmHWM after it
//   * extra_mem_kb = VmHWM_after - VmRSS_before  (memory the sort added at its peak)
// The malloc mmap threshold is fixed at start-up, so big buffers are mmap-ed and
// returned to the OS on free(); otherwise glibc could silently re-use old memory and
// hide the extra buffer of an algorithm.
// ---------------------------------------------------------------------------
long read_status_kb(const char* field) {
    std::ifstream in("/proc/self/status");
    std::string line;
    const std::string prefix = field;
    while (std::getline(in, line)) {
        if (line.compare(0, prefix.size(), prefix) == 0) {
            return std::strtol(line.c_str() + prefix.size(), nullptr, 10);
        }
    }
    return -1;
}

bool reset_peak_rss() {
#ifdef __linux__
    std::FILE* f = std::fopen("/proc/self/clear_refs", "w");
    if (!f) return false;
    const bool wrote = std::fputs("5", f) >= 0;
    const bool closed = std::fclose(f) == 0;  // the real write error shows up here
    return wrote && closed;
#else
    return false;
#endif
}

// ---------------------------------------------------------------------------
// Hardware counters through the Linux perf_event_open system call.
// We count cache-misses and branch-misses of ALL threads of the process while
// the sort runs (inherit = 1 also follows the worker threads of IPS4o).
// If the system does not allow it (virtual machine, WSL2, perf_event_paranoid, ...),
// the values are reported as missing (empty CSV field). Nothing is ever invented.
// ---------------------------------------------------------------------------
struct CounterValues {
    bool ok = false;
    double cache_misses = 0;
    double branch_misses = 0;
};

class PerfCounters {
public:
    explicit PerfCounters(bool enabled) {
#ifdef __linux__
        if (!enabled) {
            why_not_ = "disabled with --no-counters";
            return;
        }
        fd_cache_ = open_counter(PERF_COUNT_HW_CACHE_MISSES);
        const int err_cache = errno;
        fd_branch_ = open_counter(PERF_COUNT_HW_BRANCH_MISSES);
        const int err_branch = errno;
        if (fd_cache_ < 0 || fd_branch_ < 0) {
            const int err = fd_cache_ < 0 ? err_cache : err_branch;
            why_not_ = std::string("perf_event_open failed: ") + std::strerror(err);
            close_all();
        }
#else
        (void)enabled;
        why_not_ = "not Linux";
#endif
    }
    ~PerfCounters() { close_all(); }
    PerfCounters(const PerfCounters&) = delete;
    PerfCounters& operator=(const PerfCounters&) = delete;

    bool available() const { return fd_cache_ >= 0 && fd_branch_ >= 0; }
    const std::string& why_not() const { return why_not_; }

    void start() {
#ifdef __linux__
        if (!available()) return;
        for (int fd : {fd_cache_, fd_branch_}) {
            ioctl(fd, PERF_EVENT_IOC_RESET, 0);
            ioctl(fd, PERF_EVENT_IOC_ENABLE, 0);
        }
#endif
    }

    CounterValues stop() {
        CounterValues out;
#ifdef __linux__
        if (!available()) return out;
        ioctl(fd_cache_, PERF_EVENT_IOC_DISABLE, 0);
        ioctl(fd_branch_, PERF_EVENT_IOC_DISABLE, 0);
        double c = 0, b = 0;
        if (read_scaled(fd_cache_, c) && read_scaled(fd_branch_, b)) {
            out.ok = true;
            out.cache_misses = c;
            out.branch_misses = b;
        }
#endif
        return out;
    }

private:
    int fd_cache_ = -1;
    int fd_branch_ = -1;
    std::string why_not_;

#ifdef __linux__
    static int open_counter(std::uint64_t config) {
        perf_event_attr pe;
        std::memset(&pe, 0, sizeof(pe));
        pe.type = PERF_TYPE_HARDWARE;
        pe.size = sizeof(pe);
        pe.config = config;
        pe.disabled = 1;
        pe.inherit = 1;         // also count threads created later (IPS4o workers)
        pe.exclude_kernel = 1;  // user space only: works with perf_event_paranoid = 2
        pe.exclude_hv = 1;
        pe.read_format = PERF_FORMAT_TOTAL_TIME_ENABLED | PERF_FORMAT_TOTAL_TIME_RUNNING;
        return static_cast<int>(syscall(SYS_perf_event_open, &pe, 0, -1, -1, 0));
    }

    // If the CPU had to share the counter with other events, the kernel counted only
    // part of the time. We scale the value up (value * enabled / running). With two
    // events this normally does not happen (then running == enabled, factor 1).
    static bool read_scaled(int fd, double& out) {
        std::uint64_t buf[3] = {0, 0, 0};  // value, time_enabled, time_running
        if (read(fd, buf, sizeof(buf)) != static_cast<ssize_t>(sizeof(buf))) return false;
        if (buf[2] == 0) return false;  // counter never ran
        out = static_cast<double>(buf[0]);
        if (buf[2] < buf[1]) out *= static_cast<double>(buf[1]) / static_cast<double>(buf[2]);
        return true;
    }

    void close_all() {
        if (fd_cache_ >= 0) close(fd_cache_);
        if (fd_branch_ >= 0) close(fd_branch_);
        fd_cache_ = fd_branch_ = -1;
    }
#else
    void close_all() {}
#endif
};

// ---------------------------------------------------------------------------
// Datasets
// ---------------------------------------------------------------------------
struct DatasetInfo {
    fs::path bin;
    std::string name;          // file stem, e.g. uniform_n1000000_seed42
    std::string distribution;  // folder name, e.g. uniform
    std::uint64_t n = 0;
};

// Reads only the 8-byte header (the element count).
bool read_header_count(const fs::path& path, std::uint64_t& count) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    in.read(reinterpret_cast<char*>(&count), sizeof(count));
    return static_cast<bool>(in);
}

std::vector<DatasetInfo> discover_datasets(const fs::path& root,
                                           const std::vector<std::string>& dist_filter,
                                           const std::vector<std::uint64_t>& n_filter) {
    std::vector<DatasetInfo> found;
    for (const char* dist : config::kDistributionDirs) {
        if (!dist_filter.empty() &&
            std::find(dist_filter.begin(), dist_filter.end(), dist) == dist_filter.end()) {
            continue;
        }
        const fs::path dir = root / dist;
        if (!fs::is_directory(dir)) continue;
        std::vector<DatasetInfo> in_dir;
        for (const auto& entry : fs::directory_iterator(dir)) {
            if (!entry.is_regular_file() || entry.path().extension() != ".bin") continue;
            DatasetInfo d;
            d.bin = entry.path();
            d.name = entry.path().stem().string();
            d.distribution = dist;
            if (!read_header_count(d.bin, d.n)) {
                std::cerr << "warning: cannot read header of " << d.bin << ", skipped\n";
                continue;
            }
            if (!n_filter.empty() &&
                std::find(n_filter.begin(), n_filter.end(), d.n) == n_filter.end()) {
                continue;
            }
            in_dir.push_back(d);
        }
        std::sort(in_dir.begin(), in_dir.end(), [](const DatasetInfo& a, const DatasetInfo& b) {
            return a.n != b.n ? a.n < b.n : a.name < b.name;
        });
        found.insert(found.end(), in_dir.begin(), in_dir.end());
    }
    return found;
}

// File format (see datasets/README.md): uint64 count, then `count` uint64 keys.
bool load_dataset(const fs::path& path, std::vector<Key>& out, std::string& error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "cannot open file";
        return false;
    }
    std::uint64_t count = 0;
    in.read(reinterpret_cast<char*>(&count), sizeof(count));
    if (!in || fs::file_size(path) != sizeof(count) + count * sizeof(Key)) {
        error = "file size does not match the header";
        return false;
    }
    out.assign(static_cast<std::size_t>(count), 0);
    in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(count * sizeof(Key)));
    if (!in) {
        error = "read failed";
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// One run
// ---------------------------------------------------------------------------
struct RunResult {
    std::int64_t time_ns = 0;
    bool valid = false;
    long extra_mem_kb = -1;  // -1 = not measured
    CounterValues counters;
};

RunResult run_once(const Algorithm& alg, unsigned threads, const std::vector<Key>& original,
                   std::vector<Key>& work, const std::vector<Key>& reference,
                   PerfCounters& counters) {
    RunResult r;

    work = original;  // fresh UNSORTED copy of the identical input (not timed)

    const bool mem_ok = reset_peak_rss();
    const long rss_before = mem_ok ? read_status_kb("VmRSS:") : -1;

    counters.start();
    const auto t0 = Clock::now();
    alg.fn(work, threads);  // <-- the ONLY thing that is timed
    const auto t1 = Clock::now();
    r.counters = counters.stop();

    if (mem_ok && rss_before >= 0) {
        const long peak = read_status_kb("VmHWM:");
        if (peak >= 0) r.extra_mem_kb = std::max(0L, peak - rss_before);
    }

    r.time_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
    r.valid = (work == reference);  // sorted AND same multiset as the original (not timed)
    return r;
}

// ---------------------------------------------------------------------------
// CSV output
// ---------------------------------------------------------------------------
const char* kRawHeader =
    "experiment_id,opt_level,distribution,dataset,n,dataset_fnv1a64,algorithm,threads,rep,"
    "time_ns,valid,extra_mem_kb,cache_misses,branch_misses";
const char* kSummaryHeader =
    "experiment_id,opt_level,distribution,dataset,n,algorithm,threads,valid_runs,invalid_runs,"
    "median_ns,q1_ns,q3_ns,iqr_ns,min_ns,max_ns,median_extra_mem_kb,median_cache_misses,"
    "median_branch_misses";

// Opens `path` for appending. Writes the header if the file is new or empty.
// Refuses to append to a file that has a different header (an old schema).
bool open_csv(std::ofstream& out, const fs::path& path, const char* header) {
    fs::create_directories(path.parent_path());
    if (fs::exists(path) && fs::file_size(path) > 0) {
        std::ifstream in(path);
        std::string first;
        std::getline(in, first);
        if (first != header) {
            std::cerr << "error: " << path << " has a different header.\n"
                      << "       Move or delete it, then run again.\n";
            return false;
        }
        out.open(path, std::ios::app);
    } else {
        out.open(path, std::ios::trunc);
        out << header << "\n";
    }
    return static_cast<bool>(out);
}

std::string fmt_double(double v) {
    if (std::isnan(v)) return "";
    std::ostringstream ss;
    ss << std::fixed << std::setprecision(1) << v;
    return ss.str();
}

// ---------------------------------------------------------------------------
// Environment description (hardware, OS, compiler, settings)
// ---------------------------------------------------------------------------
std::string cpu_model() {
    std::ifstream in("/proc/cpuinfo");
    std::string line;
    while (std::getline(in, line)) {
        if (line.compare(0, 10, "model name") == 0) {
            const std::size_t colon = line.find(':');
            if (colon != std::string::npos) return line.substr(colon + 2);
        }
    }
    return "unknown";
}

std::string mem_total() {
    std::ifstream in("/proc/meminfo");
    std::string line;
    while (std::getline(in, line)) {
        if (line.compare(0, 9, "MemTotal:") == 0) return line.substr(9);
    }
    return "unknown";
}

std::string cache_sizes() {
    std::ostringstream ss;
    for (int i = 0; i < 6; ++i) {
        const std::string base = "/sys/devices/system/cpu/cpu0/cache/index" + std::to_string(i) + "/";
        std::string level = read_text_file(base + "level");
        std::string type = read_text_file(base + "type");
        std::string size = read_text_file(base + "size");
        for (std::string* s : {&level, &type, &size}) {
            while (!s->empty() && (s->back() == '\n' || s->back() == '\r')) s->pop_back();
        }
        if (level.empty()) continue;
        ss << "L" << level << " " << type << " " << size << "; ";
    }
    const std::string out = ss.str();
    return out.empty() ? "unknown" : out;
}

std::string os_description() {
#ifdef __linux__
    utsname u;
    if (uname(&u) == 0) {
        return std::string(u.sysname) + " " + u.release + " " + u.machine;
    }
#endif
    return "unknown";
}

bool looks_like_wsl() {
    return os_description().find("icrosoft") != std::string::npos;
}

std::string perf_paranoid() {
    std::string v = read_text_file("/proc/sys/kernel/perf_event_paranoid");
    while (!v.empty() && (v.back() == '\n' || v.back() == '\r')) v.pop_back();
    return v.empty() ? "unknown" : v;
}

struct Settings {
    fs::path dataset_root = config::kDefaultDatasetRoot;
    fs::path results_dir = config::kDefaultResultsDir;
    std::vector<std::string> algo_filter;
    std::vector<std::string> dist_filter;
    std::vector<std::uint64_t> n_filter;
    std::vector<unsigned> ips4o_threads = config::kIps4oThreadCounts;
    unsigned warmup = config::kDefaultWarmupRuns;
    unsigned reps = config::kDefaultMeasuredRuns;
    bool use_counters = true;
    bool allow_oversubscribe = false;
};

std::string describe_environment(const std::string& experiment_id, const Settings& s,
                                 const PerfCounters& pc, const std::vector<unsigned>& threads_used) {
    std::ostringstream ss;
    ss << "experiment_id      : " << experiment_id << "\n"
       << "optimization level : " << BENCH_OPT_LEVEL << "\n"
       << "compiler           : " << __VERSION__ << "\n"
       << "compile flags      : " << BENCH_CXX_FLAGS << " (C++ standard macro __cplusplus="
       << __cplusplus << ")\n"
       << "git commit         : " << BENCH_GIT_COMMIT << "\n"
       << "OS                 : " << os_description() << "\n"
       << "CPU                : " << cpu_model() << "\n"
       << "hardware threads   : " << std::thread::hardware_concurrency() << "\n"
       << "RAM                : " << mem_total() << "\n"
       << "caches (cpu0)      : " << cache_sizes() << "\n"
       << "perf_event_paranoid: " << perf_paranoid() << "\n"
       << "HW counters        : "
       << (pc.available() ? std::string("available (cache-misses, branch-misses)")
                          : "NOT available - " + pc.why_not())
       << "\n"
       << "warm-up runs       : " << s.warmup << "\n"
       << "measured runs      : " << s.reps << "\n"
       << "IPS4o thread counts: ";
    for (unsigned t : threads_used) ss << t << " ";
    ss << "\n"
       << "quantile method    : linear interpolation (numpy default)\n";
    if (looks_like_wsl()) {
        ss << "NOTE               : running under WSL; hardware counters are usually "
              "unavailable there.\n";
    }
    return ss.str();
}

void usage() {
    std::cout <<
        "Usage: benchmark [options]   (run from the project root)\n"
        "  --datasets DIR        dataset root folder            (default datasets)\n"
        "  --out-dir DIR         results folder                 (default benchmarks/results)\n"
        "  --algos a,b,...       std_sort,radix_sort,pdqsort,ips4o   (default all)\n"
        "  --dist a,b,...        uniform,skewed,nearly_sorted,duplicates,sosd (default all found)\n"
        "  --n N1,N2,...         only datasets with these sizes (default all found)\n"
        "  --threads t1,t2,...   thread counts for IPS4o        (default 1,2,4,8)\n"
        "  --reps R              measured runs, at least 5      (default 7)\n"
        "  --warmup W            warm-up runs                   (default 2)\n"
        "  --no-counters         do not use perf hardware counters\n"
        "  --allow-oversubscribe also run thread counts above the hardware thread count\n"
        "  --help\n";
}

}  // namespace bench

// ---------------------------------------------------------------------------
// main
// ---------------------------------------------------------------------------
int main(int argc, char** argv) {
    using namespace bench;

    Settings s;
    try {
        for (int i = 1; i < argc; ++i) {
            const std::string a = argv[i];
            auto value = [&]() -> std::string {
                if (i + 1 >= argc) throw std::runtime_error("missing value for " + a);
                return argv[++i];
            };
            if (a == "--datasets") s.dataset_root = value();
            else if (a == "--out-dir") s.results_dir = value();
            else if (a == "--algos") s.algo_filter = split(value(), ',');
            else if (a == "--dist") s.dist_filter = split(value(), ',');
            else if (a == "--n") {
                s.n_filter.clear();
                for (const auto& t : split(value(), ',')) s.n_filter.push_back(std::stoull(t));
            } else if (a == "--threads") {
                s.ips4o_threads.clear();
                for (const auto& t : split(value(), ',')) s.ips4o_threads.push_back(std::stoul(t));
            } else if (a == "--reps") s.reps = static_cast<unsigned>(std::stoul(value()));
            else if (a == "--warmup") s.warmup = static_cast<unsigned>(std::stoul(value()));
            else if (a == "--no-counters") s.use_counters = false;
            else if (a == "--allow-oversubscribe") s.allow_oversubscribe = true;
            else if (a == "--help") { usage(); return 0; }
            else throw std::runtime_error("unknown option: " + a);
        }
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        usage();
        return 2;
    }

    if (s.reps < config::kMinMeasuredRuns) {
        std::cerr << "error: --reps must be at least " << config::kMinMeasuredRuns
                  << " (project rule: at least five measured repetitions)\n";
        return 2;
    }

    // --- choose algorithms -------------------------------------------------
    std::vector<Algorithm> algorithms;
    for (const Algorithm& alg : all_algorithms()) {
        if (s.algo_filter.empty() ||
            std::find(s.algo_filter.begin(), s.algo_filter.end(), alg.name) != s.algo_filter.end()) {
            algorithms.push_back(alg);
        }
    }
    if (algorithms.empty()) {
        std::cerr << "error: no algorithm selected (check --algos)\n";
        return 2;
    }

    // --- choose thread counts for IPS4o -----------------------------------
    const unsigned hw = std::max(1u, std::thread::hardware_concurrency());
    std::vector<unsigned> threads_used;
    for (unsigned t : s.ips4o_threads) {
        if (t == 0) continue;
        if (t > hw && !s.allow_oversubscribe) {
            std::cerr << "note: skipping " << t << " threads (this machine has " << hw
                      << " hardware threads; use --allow-oversubscribe to force it)\n";
            continue;
        }
        threads_used.push_back(t);
    }
    if (threads_used.empty()) threads_used.push_back(1);

    // --- datasets ----------------------------------------------------------
    const std::vector<DatasetInfo> datasets =
        discover_datasets(s.dataset_root, s.dist_filter, s.n_filter);
    if (datasets.empty()) {
        std::cerr << "error: no .bin datasets found under '" << s.dataset_root.string() << "'.\n"
                  << "       Generate them first: ./build-o2/generate_data --all\n"
                  << "       (see datasets/README.md; SOSD files must be downloaded separately)\n";
        return 2;
    }

    // --- environment, output files ----------------------------------------
    const std::string experiment_id = utc_timestamp_compact() + "_" + BENCH_OPT_LEVEL;

#ifdef __linux__
    // Fix the mmap threshold (this also switches off glibc's dynamic adjustment), so
    // big buffers always go to mmap and are given back on free(). See peak-memory notes.
    mallopt(M_MMAP_THRESHOLD, 128 * 1024);
#endif

    PerfCounters counters(s.use_counters);
    const std::string env = describe_environment(experiment_id, s, counters, threads_used);
    std::cout << "=== Environment ===\n" << env << "===================\n\n";

    std::ofstream raw, summary;
    if (!open_csv(raw, s.results_dir / config::kRawResultsFile, kRawHeader)) return 2;
    if (!open_csv(summary, s.results_dir / config::kSummaryFile, kSummaryHeader)) return 2;
    {
        std::ofstream envfile(s.results_dir / ("environment_" + experiment_id + ".txt"));
        envfile << env;
    }

    bool any_invalid = false;
    bool any_setup_error = false;
    std::vector<Key> original, reference, work;

    for (const DatasetInfo& ds : datasets) {
        // 1. load once (outside every timed region)
        std::string error;
        if (!load_dataset(ds.bin, original, error)) {
            std::cerr << "error: " << ds.bin << ": " << error << " -> dataset skipped\n";
            any_setup_error = true;
            continue;
        }

        // 2. check that it is the very same data the dataset owner generated
        const std::string checksum = hex64(datagen::checksum(original));
        const std::string meta_text =
            read_text_file(s.dataset_root / "metadata" / (ds.name + ".json"));
        if (meta_text.empty()) {
            std::cerr << "warning: no metadata file for " << ds.name
                      << ", checksum could not be verified\n";
        } else if (json_string(meta_text, "fnv1a64") != checksum) {
            std::cerr << "error: checksum of " << ds.name << " is " << checksum
                      << " but metadata says " << json_string(meta_text, "fnv1a64")
                      << " -> this is NOT the team's dataset, skipped\n";
            any_setup_error = true;
            continue;
        }

        // 3. trusted reference (std::stable_sort is independent from every tested algorithm)
        reference = original;
        std::stable_sort(reference.begin(), reference.end());
        work.reserve(original.size());

        std::cout << "--- " << ds.name << "  (n = " << ds.n << ", fnv1a64 = " << checksum << ")\n";

        for (const Algorithm& alg : algorithms) {
            const std::vector<unsigned> thread_list =
                alg.parallel ? threads_used : std::vector<unsigned>{1};

            for (unsigned threads : thread_list) {
                // warm-up (not recorded)
                for (unsigned w = 0; w < s.warmup; ++w) {
                    run_once(alg, threads, original, work, reference, counters);
                }

                std::vector<double> times, mems, cache, branch;
                unsigned valid_runs = 0, invalid_runs = 0;

                for (unsigned rep = 1; rep <= s.reps; ++rep) {
                    const RunResult r = run_once(alg, threads, original, work, reference, counters);

                    raw << experiment_id << ',' << BENCH_OPT_LEVEL << ',' << ds.distribution << ','
                        << ds.name << ',' << ds.n << ',' << checksum << ',' << alg.name << ','
                        << threads << ',' << rep << ',' << r.time_ns << ',' << (r.valid ? 1 : 0)
                        << ',';
                    if (r.extra_mem_kb >= 0) raw << r.extra_mem_kb;
                    raw << ',';
                    if (r.counters.ok) raw << std::fixed << std::setprecision(0) << r.counters.cache_misses;
                    raw << ',';
                    if (r.counters.ok) raw << std::fixed << std::setprecision(0) << r.counters.branch_misses;
                    raw << '\n';
                    raw.flush();  // keep partial results if the program is stopped

                    if (!r.valid) {
                        ++invalid_runs;
                        any_invalid = true;
                        continue;  // invalid runs never enter the statistics
                    }
                    ++valid_runs;
                    times.push_back(static_cast<double>(r.time_ns));
                    if (r.extra_mem_kb >= 0) mems.push_back(static_cast<double>(r.extra_mem_kb));
                    if (r.counters.ok) {
                        cache.push_back(r.counters.cache_misses);
                        branch.push_back(r.counters.branch_misses);
                    }
                }

                const double q1 = quantile(times, 0.25);
                const double med = quantile(times, 0.50);
                const double q3 = quantile(times, 0.75);
                double lo = std::nan(""), hi = std::nan("");
                if (!times.empty()) {
                    lo = *std::min_element(times.begin(), times.end());
                    hi = *std::max_element(times.begin(), times.end());
                }

                summary << experiment_id << ',' << BENCH_OPT_LEVEL << ',' << ds.distribution << ','
                        << ds.name << ',' << ds.n << ',' << alg.name << ',' << threads << ','
                        << valid_runs << ',' << invalid_runs << ',' << fmt_double(med) << ','
                        << fmt_double(q1) << ',' << fmt_double(q3) << ','
                        << fmt_double(q3 - q1) << ',' << fmt_double(lo) << ',' << fmt_double(hi)
                        << ',' << fmt_double(quantile(mems, 0.5)) << ','
                        << fmt_double(quantile(cache, 0.5)) << ','
                        << fmt_double(quantile(branch, 0.5)) << '\n';
                summary.flush();

                std::cout << std::left << std::setw(11) << alg.name << " threads=" << std::setw(2)
                          << threads << std::right << "  median " << std::setw(10)
                          << fmt_double(med / 1e6) << " ms   IQR " << std::setw(9)
                          << fmt_double((q3 - q1) / 1e6) << " ms";
                if (invalid_runs > 0) std::cout << "   *** " << invalid_runs << " INVALID RUN(S) ***";
                std::cout << "\n";
            }
        }
        std::cout << "\n";
    }

    if (any_invalid) {
        std::cerr << "FAILED: at least one run produced a wrong result (valid = 0 in the CSV).\n"
                  << "Those measurements are invalid; fix the algorithm before using the data.\n";
        return 1;
    }
    if (any_setup_error) {
        std::cerr << "Finished, but some datasets were skipped (see errors above).\n";
        return 3;
    }
    std::cout << "Done. Results: " << (s.results_dir / config::kRawResultsFile).string() << "\n";
    return 0;
}
