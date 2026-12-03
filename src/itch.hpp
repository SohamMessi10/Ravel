#pragma once
#include "engine.hpp"
#include <cstdint>
#include <map>
#include <string_view>
#include <vector>

namespace ravel {
// Nasdaq TotalView-ITCH 5.0 decoder for one instrument (docs/ITCH.md). The specification defines
// message payloads only, so the input framing is Ravel's: each message is a 2-byte big-endian
// length followed by that many bytes of ITCH message.
struct ItchCounts {
    std::uint64_t messages = 0;            // every framed message
    std::uint64_t order_messages = 0;      // A F E C X D U for the chosen instrument
    std::uint64_t other_instrument = 0;    // A F E C X D U for any other stock locate
    std::map<char, std::uint64_t> skipped; // every other message type, counted by type
    bool operator==(const ItchCounts&) const = default;
};
struct ItchTape {
    std::uint16_t locate = 0;  // the symbol's stock locate; 0 if the symbol never appeared
    std::vector<Event> events; // seq 1, 2, ...; time is the ITCH timestamp (ns since midnight);
                               // price ticks are 1/10000 dollar (Price(4)); quantities are shares
    ItchCounts counts;
};
// symbol: 1 to 8 characters, compared with the space-padded Stock field. Throws std::invalid_argument
// naming the message number and byte offset on bad framing, an unknown type, a wrong length for the
// type, or an order message that does not fit (unknown or reused reference, too many shares).
ItchTape decode_itch(std::string_view bytes, std::string_view symbol);
}
