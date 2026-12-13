// radix_sort.cpp
// LSD Radix Sort for 64-bit unsigned integer keys (Member 1).
//
// Idea:
//   A Key has 64 bits = 8 bytes. We sort the data 8 times (8 "passes"),
//   once per byte, starting from the least significant byte (LSD).
//   Each pass is a STABLE Counting Sort on that byte (256 possible values).
//   Stability is what makes the result of the earlier passes survive.

#include "radix_sort.h"

#include <array>
#include <cstddef>
#include <utility>

namespace radix {

namespace {

constexpr unsigned kRadixBits = 8;                      // bits per pass
constexpr std::size_t kRadix = std::size_t{1} << kRadixBits;  // 256 buckets
constexpr unsigned kPasses = 64 / kRadixBits;           // 8 passes
constexpr Key kMask = kRadix - 1;                       // 0xFF

}  // namespace

void sort(std::vector<Key>& data, unsigned int /*num_threads*/) {
    const std::size_t n = data.size();
    if (n < 2) {
        return;  // empty or single element: already sorted
    }

    // Build all 8 histograms in ONE scan over the data (instead of one scan
    // per pass). counts[p][b] = how many keys have byte value b at pass p.
    std::array<std::array<std::size_t, kRadix>, kPasses> counts{};
    for (const Key key : data) {
        for (unsigned p = 0; p < kPasses; ++p) {
            ++counts[p][(key >> (p * kRadixBits)) & kMask];
        }
    }

    std::vector<Key> buffer(n);  // auxiliary buffer (Radix Sort is not in-place)
    std::vector<Key>* src = &data;
    std::vector<Key>* dst = &buffer;

    for (unsigned p = 0; p < kPasses; ++p) {
        auto& cnt = counts[p];

        // Optimization: if every key has the same byte at this pass, the
        // pass would not change the order, so skip it.
        // (std::size_t{...} compare: one bucket holds all n elements.)
        bool skip = false;
        for (std::size_t b = 0; b < kRadix; ++b) {
            if (cnt[b] == n) {
                skip = true;
                break;
            }
            if (cnt[b] != 0) {
                break;  // at least two different bytes exist -> do the pass
            }
        }
        if (skip) {
            continue;
        }

        // Prefix sum: turn counts into starting positions of each bucket.
        std::size_t total = 0;
        for (std::size_t b = 0; b < kRadix; ++b) {
            const std::size_t c = cnt[b];
            cnt[b] = total;
            total += c;
        }

        // Stable scatter: go left-to-right so equal bytes keep their order.
        const unsigned shift = p * kRadixBits;
        for (const Key key : *src) {
            (*dst)[cnt[(key >> shift) & kMask]++] = key;
        }

        std::swap(src, dst);
    }

    // After an odd number of effective passes the sorted data lives in
    // `buffer`; move it back into the caller's vector.
    if (src != &data) {
        data.swap(buffer);
    }
}

}  // namespace radix
