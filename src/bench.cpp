#include "bench.hpp"
#include "input.hpp"
#include <algorithm>
#include <initializer_list>
#include <stdexcept>
#include <string>

namespace ravel {
std::int64_t percentile(const std::vector<std::int64_t>& sorted, std::uint32_t per_mille) {
    if (sorted.empty()) throw std::invalid_argument("percentile: no samples");
    if (per_mille < 1 || per_mille > 1000) throw std::invalid_argument("percentile: per_mille must be 1 to 1000");
    const std::uint64_t n = sorted.size();
    const std::uint64_t rank = (per_mille * n + 999) / 1000;  // ceil(per_mille * n / 1000), at least 1
    return sorted[rank - 1];
}

Distribution distribution(std::vector<std::int64_t> samples) {
    if (samples.empty()) throw std::invalid_argument("distribution: no samples");
    std::sort(samples.begin(), samples.end());
    return {samples.size(),          samples.front(),           percentile(samples, 500), percentile(samples, 900),
            percentile(samples, 990), percentile(samples, 999), samples.back()};
}

namespace {
void put(std::string& out, std::uint64_t value) {  // 8 bytes, least significant first
    for (int i = 0; i < 8; ++i) out.push_back(static_cast<char>((value >> (8 * i)) & 0xff));
}
}

std::uint64_t book_fingerprint(const Book& book) {
    std::string bytes;
    for (const Ladder* side : {&book.bids(), &book.asks()})
        for (const auto& [price, level] : *side)
            for (const Order& o : level) {
                bytes.push_back(o.side == Side::buy ? 'B' : 'S');
                put(bytes, static_cast<std::uint64_t>(price));
                put(bytes, o.id);
                put(bytes, static_cast<std::uint64_t>(o.qty));
            }
    return fnv1a64(bytes);
}
}
