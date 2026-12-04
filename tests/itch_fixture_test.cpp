#include "../src/input.hpp"
#include "../src/itch.hpp"
#include "check.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
using namespace ravel;

// Milestone 4.3: the hand-written ITCH fixture (fixtures/itch/hand_session.hex) decodes to the
// events and book states worked out by hand in docs/ITCH.md. argv[1] is the repository root.
namespace {
// Hex fixture: whitespace-separated tokens of hex digit pairs; '#' starts a comment.
std::string bytes_from_hex(const std::string& text) {
    std::string out, line, token;
    std::istringstream lines(text);
    for (int number = 1; std::getline(lines, line); ++number) {
        std::istringstream tokens(line.substr(0, line.find('#')));
        while (tokens >> token) {
            if (token.size() % 2 || token.find_first_not_of("0123456789ABCDEFabcdef") != std::string::npos)
                throw std::invalid_argument("hex fixture line " + std::to_string(number) + ": bad token " + token);
            for (std::size_t i = 0; i < token.size(); i += 2)
                out.push_back(static_cast<char>(std::stoi(token.substr(i, 2), nullptr, 16)));
        }
    }
    return out;
}
constexpr Time t0 = 34'200'000'000'000;  // 09:30:00 in ns since midnight
constexpr Time t(int k) { return t0 + 4096 * k; }
constexpr Price p999 = 99'900, p1000 = 100'000, p1001 = 100'100, p1002 = 100'200;
}

int main(int argc, char** argv) try {
    if (argc != 2) throw std::invalid_argument("usage: itch-fixture-test <repo_root>");
    const std::string bytes = bytes_from_hex(read_file(std::string(argv[1]) + "/fixtures/itch/hand_session.hex"));
    CHECK(bytes.size() == 688);  // 20 messages, summed by hand from the type lengths
    const ItchTape tape = decode_itch(bytes, "ZVZZT");

    // Counts: 13 ZVZZT order messages, 2 for ZXZZT, and S, R, R, H, P skipped.
    CHECK(tape.locate == 1 && tape.counts.messages == 20 && tape.counts.order_messages == 13);
    CHECK(tape.counts.other_instrument == 2);
    CHECK((tape.counts.skipped == std::map<char, std::uint64_t>{{'H', 1}, {'P', 1}, {'R', 2}, {'S', 1}}));

    const std::vector<Event> expected = {
        {1, t(1), Kind::add, {1, Side::buy, p1000, 100}},
        {2, t(2), Kind::add, {2, Side::buy, p999, 200}},
        {3, t(3), Kind::add, {3, Side::sell, p1001, 300}},
        {4, t(4), Kind::add, {4, Side::sell, p1002, 150}},
        {5, t(5), Kind::add, {5, Side::buy, p1000, 50}},
        {6, t(6), Kind::execute, {1, Side::buy, p1000, 30}},
        {7, t(7), Kind::reduce, {3, Side::sell, p1001, 50}},
        {8, t(9), Kind::execute, {1, Side::buy, p1000, 70}},
        {9, t(10), Kind::cancel, {2, Side::buy, p999, 200}},
        {10, t(10), Kind::add, {7, Side::buy, p1000, 250}},
        {11, t(12), Kind::add, {9, Side::sell, p1001, 100}},
        {12, t(13), Kind::cancel, {3, Side::sell, p1001, 250}},
        {13, t(13), Kind::add, {8, Side::sell, p1001, 250}},
        {14, t(14), Kind::cancel, {4, Side::sell, p1002, 150}},
        {15, t(15), Kind::reduce, {5, Side::buy, p1000, 50}},
    };
    CHECK(tape.events == expected);

    // The three hand-checked book states, compared level by level in queue order.
    Book book;
    auto apply_through = [&](Seq last) {
        for (const Event& e : tape.events)
            if (e.seq > last - 5 && e.seq <= last) book.apply(e);
    };
    apply_through(5);
    CHECK((book.bids() == Ladder{{p999, {{2, Side::buy, p999, 200}}},
                                 {p1000, {{1, Side::buy, p1000, 100}, {5, Side::buy, p1000, 50}}}}));
    CHECK((book.asks() == Ladder{{p1001, {{3, Side::sell, p1001, 300}}}, {p1002, {{4, Side::sell, p1002, 150}}}}));
    apply_through(10);
    CHECK((book.bids() == Ladder{{p1000, {{5, Side::buy, p1000, 50}, {7, Side::buy, p1000, 250}}}}));
    CHECK((book.asks() == Ladder{{p1001, {{3, Side::sell, p1001, 250}}}, {p1002, {{4, Side::sell, p1002, 150}}}}));
    apply_through(15);
    CHECK((book.bids() == Ladder{{p1000, {{7, Side::buy, p1000, 250}}}}));
    CHECK((book.asks() == Ladder{{p1001, {{9, Side::sell, p1001, 100}, {8, Side::sell, p1001, 250}}}}));

    std::cout << "PASS: hand-written ITCH fixture (20 messages, 15 events, three hand-checked book states)\n";
} catch (const std::exception& e) {std::cerr << "FAIL: " << e.what() << '\n'; return 1;}
