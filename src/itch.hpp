#pragma once
#include "engine.hpp"
#include <cstdint>
#include <functional>
#include <map>
#include <stdexcept>
#include <string>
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

// Streaming decoder. Input arrives in chunks of any size, split anywhere (even inside a length
// prefix); each message is decoded as soon as it is complete and its events go to the sink, so
// memory is bounded by the instrument's resting orders, not by the input size.
// symbol: 1 to 8 characters, compared with the space-padded Stock field. Throws std::invalid_argument
// naming the message number and byte offset on bad framing, an unknown type, a wrong length for the
// type, or an order message that does not fit (unknown or reused reference, too many shares).
// After an exception the decoder must not be used again.
class ItchDecoder {
public:
    using Sink = std::function<void(const Event&)>;
    ItchDecoder(std::string_view symbol, Sink sink);
    void feed(std::string_view chunk);
    void finish() const;  // throws if the input ended inside a message
    std::uint16_t locate() const { return locate_; }
    const ItchCounts& counts() const { return counts_; }
    std::uint64_t consumed() const { return offset_; }  // bytes of complete framed messages

private:
    std::size_t decode(std::string_view bytes);  // decodes every complete message; returns bytes used
    void message(std::string_view m);
    std::invalid_argument fail(const std::string& why) const;

    std::string stock_;           // the symbol padded to the 8-byte Stock field
    Sink sink_;
    std::map<Id, Order> live_;    // the instrument's resting orders with their remaining shares
    Time last_ = 0;
    std::uint16_t locate_ = 0;
    ItchCounts counts_;
    Seq emitted_ = 0;
    std::uint64_t offset_ = 0;    // input offset of the next message's length prefix
    std::string pending_;         // the start of a message whose bytes have not all arrived
};

// Whole-input form of ItchDecoder.
ItchTape decode_itch(std::string_view bytes, std::string_view symbol);
}
