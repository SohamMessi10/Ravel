#pragma once
#include "engine.hpp"
#include <cstdint>
#include <vector>

namespace ravel {
// Nearest-rank percentile of samples sorted ascending: the value at rank ceil(per_mille * n / 1000),
// counting ranks from 1. per_mille is 1 to 1000 (500 = median, 990 = p99, 999 = p99.9, 1000 = maximum).
// Every result is one of the samples; nothing is interpolated. Throws on no samples or a bad per_mille.
std::int64_t percentile(const std::vector<std::int64_t>& sorted, std::uint32_t per_mille);

struct Distribution {
    std::uint64_t samples = 0;
    std::int64_t min = 0, p50 = 0, p90 = 0, p99 = 0, p999 = 0, max = 0;
    bool operator==(const Distribution&) const = default;
};
// Sorts the samples and summarizes them with nearest-rank percentiles. Throws on no samples.
Distribution distribution(std::vector<std::int64_t> samples);

// FNV-1a 64 over every resting order in book order: bids, then asks, prices ascending, each level in
// queue order, and each order as its side, price, ID and quantity. Equal books give equal fingerprints,
// so a benchmark can check its result without keeping a second book. An empty book hashes no bytes
// and gives the FNV offset basis.
std::uint64_t book_fingerprint(const Book& book);
}
