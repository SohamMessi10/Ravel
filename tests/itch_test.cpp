#include "../src/itch.hpp"
#include "check.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
using namespace ravel;

// Messages are built from the ITCH 5.0 field tables (offsets under "Verified facts" in PROGRESS.md).
// The first case spells one Add Order out byte by byte, so the byte order is pinned independently
// of these helpers.
namespace {
std::string be(std::uint64_t v, int n) {
    std::string s;
    for (int i = n - 1; i >= 0; --i) s.push_back(static_cast<char>((v >> (8 * i)) & 0xff));
    return s;
}
std::string frame(const std::string& m) { return be(m.size(), 2) + m; }
std::string head(char type, std::uint16_t locate, std::uint64_t ts) {
    return std::string(1, type) + be(locate, 2) + be(0, 2) + be(ts, 6);
}
std::string sym(std::string s) { s.resize(8, ' '); return s; }
std::string add(std::uint16_t loc, std::uint64_t ts, std::uint64_t ref, char side, std::uint32_t shares,
                const std::string& stock, std::uint32_t price) {
    return frame(head('A', loc, ts) + be(ref, 8) + side + be(shares, 4) + sym(stock) + be(price, 4));
}
std::string add_f(std::uint16_t loc, std::uint64_t ts, std::uint64_t ref, char side, std::uint32_t shares,
                  const std::string& stock, std::uint32_t price) {
    return frame(head('F', loc, ts) + be(ref, 8) + side + be(shares, 4) + sym(stock) + be(price, 4) + "NSDQ");
}
std::string exec(std::uint16_t loc, std::uint64_t ts, std::uint64_t ref, std::uint32_t shares) {
    return frame(head('E', loc, ts) + be(ref, 8) + be(shares, 4) + be(9, 8));
}
std::string exec_price(std::uint16_t loc, std::uint64_t ts, std::uint64_t ref, std::uint32_t shares,
                       std::uint32_t price) {
    return frame(head('C', loc, ts) + be(ref, 8) + be(shares, 4) + be(9, 8) + "Y" + be(price, 4));
}
std::string cancel(std::uint16_t loc, std::uint64_t ts, std::uint64_t ref, std::uint32_t shares) {
    return frame(head('X', loc, ts) + be(ref, 8) + be(shares, 4));
}
std::string del(std::uint16_t loc, std::uint64_t ts, std::uint64_t ref) {
    return frame(head('D', loc, ts) + be(ref, 8));
}
std::string replace(std::uint16_t loc, std::uint64_t ts, std::uint64_t old_ref, std::uint64_t new_ref,
                    std::uint32_t shares, std::uint32_t price) {
    return frame(head('U', loc, ts) + be(old_ref, 8) + be(new_ref, 8) + be(shares, 4) + be(price, 4));
}
std::string directory(std::uint16_t loc, const std::string& stock) {  // Stock Directory, 39 bytes
    return frame(head('R', loc, 0) + sym(stock) + std::string(20, '\0'));
}
std::string other(char type, std::size_t len) { return frame(head(type, 0, 0) + std::string(len - 11, '\0')); }

std::string error_of(const std::string& bytes, std::string_view symbol = "ZVZZT") {
    try {
        decode_itch(bytes, symbol);
    } catch (const std::invalid_argument& e) {
        return e.what();
    }
    return "";
}
bool says(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
}

int main() try {
    // One Add Order spelled out: big-endian fields at the spec's offsets, 6-byte timestamp
    // 0x1F1ACED9F000 = 34,200,000,000,000 ns (09:30), price 0x0016E360 = 1,500,000 ($150.0000).
    {
        const unsigned char raw[] = {0x00, 0x24, 'A', 0x00, 0x01, 0x00, 0x00, 0x1F, 0x1A, 0xCE, 0xD9, 0xF0, 0x00,
                                     0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 'B', 0x00, 0x00, 0x00, 0x64,
                                     'Z', 'V', 'Z', 'Z', 'T', ' ', ' ', ' ', 0x00, 0x16, 0xE3, 0x60};
        const ItchTape t = decode_itch(std::string_view(reinterpret_cast<const char*>(raw), sizeof raw), "ZVZZT");
        CHECK(sizeof raw == 38 && t.locate == 1 && t.events.size() == 1);
        CHECK((t.events[0] == Event{1, 34'200'000'000'000, Kind::add, {0x0102030405060708, Side::buy, 1'500'000, 100}}));
    }
    // Two symbols: locate 5 is ZVZZT (from the directory), locate 6 is another one. Every order message
    // type, plus messages that are skipped and counted.
    {
        const std::uint32_t bid = 1'000'000, ask = 1'010'000;
        const std::string in = other('S', 12) + directory(5, "ZVZZT") + directory(6, "OTHER") +
                               add(5, 100, 10, 'B', 100, "ZVZZT", bid) + add_f(5, 110, 11, 'B', 50, "ZVZZT", bid) +
                               add(6, 115, 20, 'S', 10, "OTHER", 2'000'000) + add(5, 120, 12, 'S', 30, "ZVZZT", ask) +
                               exec(5, 130, 10, 40) + cancel(5, 140, 11, 20) + other('P', 44) +
                               exec_price(5, 150, 12, 10, 1'005'000) + replace(5, 160, 10, 13, 70, bid) +
                               del(5, 170, 12) + cancel(5, 180, 11, 30) + exec(6, 190, 20, 10);
        const ItchTape t = decode_itch(in, "ZVZZT");
        const std::vector<Event> expected = {
            {1, 100, Kind::add, {10, Side::buy, bid, 100}},
            {2, 110, Kind::add, {11, Side::buy, bid, 50}},
            {3, 120, Kind::add, {12, Side::sell, ask, 30}},
            {4, 130, Kind::execute, {10, Side::buy, bid, 40}},
            {5, 140, Kind::reduce, {11, Side::buy, bid, 20}},
            {6, 150, Kind::execute, {12, Side::sell, ask, 10}},  // the display price, not the 1,005,000 execution price
            {7, 160, Kind::cancel, {10, Side::buy, bid, 60}},    // replace: cancel the remaining shares,
            {8, 160, Kind::add, {13, Side::buy, bid, 70}},       // then add the new reference
            {9, 170, Kind::cancel, {12, Side::sell, ask, 20}},
            {10, 180, Kind::reduce, {11, Side::buy, bid, 30}},
        };
        CHECK(t.locate == 5 && t.events == expected);
        CHECK(t.counts.messages == 15 && t.counts.order_messages == 9 && t.counts.other_instrument == 2);
        CHECK((t.counts.skipped == std::map<char, std::uint64_t>{{'P', 1}, {'R', 2}, {'S', 1}}));
        Book book;
        for (std::size_t i = 0; i < 8; ++i) book.apply(t.events[i]);
        const Level& level = book.bids().at(bid);  // the replacement queues behind order 11
        CHECK(level.size() == 2 && level[0].id == 11 && level[0].qty == 30 && level[1].id == 13);
        for (std::size_t i = 8; i < t.events.size(); ++i) book.apply(t.events[i]);
        CHECK(book.asks().empty() && (book.orders() == std::map<Id, Order>{{13, {13, Side::buy, bid, 70}}}));
    }
    // The locate can also come from an Add Order; a symbol that never appears gives no events.
    {
        const ItchTape t = decode_itch(add(3, 5, 1, 'S', 10, "ZVZZT", 7) + exec(3, 6, 1, 10), "ZVZZT");
        CHECK(t.locate == 3 && t.events.size() == 2 && t.events[1].kind == Kind::execute);
        const ItchTape none = decode_itch(add(3, 5, 1, 'S', 10, "ZVZZT", 7), "AAPL");
        CHECK(none.locate == 0 && none.events.empty() && none.counts.other_instrument == 1);
        CHECK(decode_itch("", "ZVZZT").counts.messages == 0);
    }
    // Every rejection names the message and its byte offset.
    {
        const std::string a = add(5, 100, 10, 'B', 100, "ZVZZT", 1'000'000);
        CHECK(says(error_of(a.substr(0, 20)), "message 1 at byte 0: truncated message"));
        CHECK(says(error_of(a + std::string(1, '\0')), "message 2 at byte 38: incomplete length prefix"));
        std::string short_a = a;
        short_a[1] = 35;
        short_a.pop_back();
        CHECK(says(error_of(short_a), "type 'A' needs length 36, got 35"));
        CHECK(says(error_of(frame(head('Z', 0, 0))), "unknown message type"));
        CHECK(says(error_of(a + exec(5, 110, 99, 1)), "message 2 at byte 38: unknown order reference"));
        CHECK(says(error_of(a + exec(5, 110, 10, 101)), "removes 101 shares from an order with 100 shares"));
        CHECK(says(error_of(a + cancel(5, 110, 10, 0)), "removes 0 shares"));
        CHECK(says(error_of(a + add(5, 110, 10, 'S', 1, "ZVZZT", 5)), "order reference already live"));
        CHECK(says(error_of(a + exec(5, 99, 10, 1)), "timestamp went backwards"));
        CHECK(says(error_of(add(5, 1, 10, 'X', 1, "ZVZZT", 5)), "side must be"));
        CHECK(says(error_of(add(5, 1, 10, 'B', 0, "ZVZZT", 5)), "an add needs at least 1 share"));
        CHECK(says(error_of(a + replace(5, 110, 10, 11, 0, 5)), "a replace needs at least 1 share"));
        CHECK(says(error_of(a + add(7, 110, 11, 'B', 1, "ZVZZT", 5)), "second stock locate"));
        CHECK(says(error_of(a + add(5, 110, 11, 'B', 1, "OTHER", 5)), "appears with another symbol"));
        CHECK(says(error_of(directory(0, "ZVZZT")), "stock locate 0"));
        CHECK(says(error_of(a, "TOOLONGSYM"), "1 to 8 characters") && says(error_of(a, ""), "1 to 8 characters"));
    }
    std::cout << "PASS: ITCH 5.0 decoding (byte order, every order message type, replace queue position, "
                 "counts by type and instrument, every rejection)\n";
} catch (const std::exception& e) {std::cerr << "FAIL: " << e.what() << '\n'; return 1;}
