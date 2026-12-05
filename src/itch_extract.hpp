#pragma once
#include "itch.hpp"
#include <cstdint>
#include <istream>
#include <ostream>
#include <string>
#include <string_view>

namespace ravel {
struct ExtractResult {
    std::uint16_t locate = 0;
    ItchCounts counts;
    std::uint64_t events = 0;
    std::uint64_t input_bytes = 0;
};

// Reads framed ITCH 5.0 from `in` in 1 MiB blocks (so a whole recorded day never sits in memory) and
// writes the symbol's events to `events_csv` as they are decoded:
//   seq,time_ns,kind,order_id,side,price_ticks,qty
// Every field comes from the input except seq, which numbers the emitted events (docs/ITCH.md).
// Throws on a read error, any decoding error, or input that ends inside a message.
ExtractResult extract_itch(std::istream& in, std::string_view symbol, std::ostream& events_csv);

// The extraction's counts as JSON, labelled as taken from the input (no simulated fields).
std::string extract_summary_json(std::string_view symbol, const ExtractResult& result);
}
