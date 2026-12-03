#include "itch.hpp"
#include <stdexcept>
#include <string>

namespace ravel {
namespace {
// Message lengths from the ITCH 5.0 specification (PROGRESS.md, Verified facts). 0 means unknown.
std::size_t length_of(char type) {
    switch (type) {
    case 'S': return 12; case 'R': return 39; case 'H': return 25; case 'Y': return 20;
    case 'L': return 26; case 'V': return 35; case 'W': return 12; case 'K': return 28;
    case 'J': return 35; case 'h': return 21; case 'I': return 50; case 'N': return 20;
    case 'O': return 48; case 'A': return 36; case 'F': return 40; case 'E': return 31;
    case 'C': return 36; case 'X': return 23; case 'D': return 19; case 'U': return 35;
    case 'P': return 44; case 'Q': return 40; case 'B': return 19;
    }
    return 0;
}

// Unsigned big-endian integer of n bytes (n <= 8) starting at off.
std::uint64_t be(std::string_view m, std::size_t off, std::size_t n) {
    std::uint64_t v = 0;
    for (std::size_t i = 0; i < n; ++i) v = (v << 8) | static_cast<unsigned char>(m[off + i]);
    return v;
}
}

ItchTape decode_itch(std::string_view bytes, std::string_view symbol) {
    if (symbol.empty() || symbol.size() > 8) throw std::invalid_argument("itch: the symbol must have 1 to 8 characters");
    std::string stock(symbol);
    stock.resize(8, ' ');
    ItchTape out;
    std::map<Id, Order> live;  // the instrument's resting orders with their remaining shares
    Time last = 0;
    std::size_t pos = 0;
    while (pos < bytes.size()) {
        auto fail = [&](const std::string& why) {
            return std::invalid_argument("itch: message " + std::to_string(out.counts.messages + 1) + " at byte " +
                                         std::to_string(pos) + ": " + why);
        };
        if (bytes.size() - pos < 2) throw fail("incomplete length prefix");
        const std::size_t len = be(bytes, pos, 2);
        if (len == 0 || bytes.size() - pos - 2 < len) throw fail("truncated message");
        const std::string_view m = bytes.substr(pos + 2, len);
        const char type = m[0];
        const std::size_t expected = length_of(type);
        if (!expected)
            throw fail("unknown message type (byte value " + std::to_string(static_cast<unsigned char>(type)) + ")");
        if (len != expected)
            throw fail(std::string("type '") + type + "' needs length " + std::to_string(expected) + ", got " +
                       std::to_string(len));
        const auto locate = static_cast<std::uint16_t>(be(m, 1, 2));
        const auto time = static_cast<Time>(be(m, 5, 6));

        // A Stock field naming the symbol fixes its locate, which the spec keeps fixed for the day.
        auto bind = [&](std::string_view field) {
            if (field == stock) {
                if (!locate) throw fail("the symbol has stock locate 0, which is for non-stock messages");
                if (out.locate && out.locate != locate) throw fail("the symbol appears with a second stock locate");
                out.locate = locate;
            } else if (out.locate && locate == out.locate) {
                throw fail("the symbol's stock locate appears with another symbol");
            }
        };
        if (type == 'R') bind(m.substr(11, 8));
        if (type == 'A' || type == 'F') bind(m.substr(24, 8));

        if (std::string_view("AFECXDU").find(type) == std::string_view::npos) {
            ++out.counts.skipped[type];
        } else if (!out.locate || locate != out.locate) {
            ++out.counts.other_instrument;
        } else {
            ++out.counts.order_messages;
            if (time < last) throw fail("timestamp went backwards");
            last = time;
            auto emit = [&](Kind k, const Order& o) {
                out.events.push_back({static_cast<Seq>(out.events.size() + 1), time, k, o});
            };
            const Id ref = be(m, 11, 8);
            if (type == 'A' || type == 'F') {
                const char side = m[19];
                if (side != 'B' && side != 'S') throw fail("side must be 'B' or 'S'");
                const auto shares = static_cast<Qty>(be(m, 20, 4));
                if (shares < 1) throw fail("an add needs at least 1 share");
                const Order o{ref, side == 'B' ? Side::buy : Side::sell, static_cast<Price>(be(m, 32, 4)), shares};
                if (!live.emplace(ref, o).second) throw fail("order reference already live");
                emit(Kind::add, o);
            } else {
                const auto it = live.find(ref);
                if (it == live.end()) throw fail("unknown order reference");
                if (type == 'D' || type == 'U') {
                    // Delete removes every remaining share. Replace does too, then adds the new
                    // reference with the original side at the back of its price level.
                    const Order old = it->second;
                    emit(Kind::cancel, old);
                    live.erase(it);
                    if (type == 'U') {
                        const auto shares = static_cast<Qty>(be(m, 27, 4));
                        if (shares < 1) throw fail("a replace needs at least 1 share");
                        const Order o{be(m, 19, 8), old.side, static_cast<Price>(be(m, 31, 4)), shares};
                        if (!live.emplace(o.id, o).second) throw fail("order reference already live");
                        emit(Kind::add, o);
                    }
                } else {
                    // E, C and X remove shares (field at offset 19). C's execution price is not the
                    // display price, so the book event keeps the order's own price.
                    Order& o = it->second;
                    const auto shares = static_cast<Qty>(be(m, 19, 4));
                    if (shares < 1 || shares > o.qty)
                        throw fail("removes " + std::to_string(shares) + " shares from an order with " +
                                   std::to_string(o.qty) + " shares");
                    Order part = o;
                    part.qty = shares;
                    emit(type == 'X' ? Kind::reduce : Kind::execute, part);
                    o.qty -= shares;
                    if (!o.qty) live.erase(it);
                }
            }
        }
        pos += 2 + len;
        ++out.counts.messages;
    }
    return out;
}
}
