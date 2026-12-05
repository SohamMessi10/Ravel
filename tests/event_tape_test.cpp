#include "../src/input.hpp"
#include "../src/itch.hpp"
#include "check.hpp"
#include "hex.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
using namespace ravel;

// Milestone 4.4b: reading a recorded event tape. The fixture's extracted tape must read back as exactly
// the events the ITCH decoder produced, and every malformed or inconsistent row names its line.
// argv[1] is the repository root.
namespace {
const std::string header = "seq,time_ns,kind,order_id,side,price_ticks,qty\n";
std::string error_of(const std::string& text) {
    try {
        parse_event_tape(text);
    } catch (const std::runtime_error& e) {
        return e.what();
    }
    return "";
}
bool says(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
}

int main(int argc, char** argv) try {
    if (argc != 2) throw std::invalid_argument("usage: event-tape-test <repo_root>");
    const std::string root = argv[1];
    const std::vector<Event> tape = parse_event_tape(read_file(root + "/fixtures/itch/hand_session_ZVZZT.events.csv"));
    const ItchTape decoded = decode_itch(bytes_from_hex(read_file(root + "/fixtures/itch/hand_session.hex")), "ZVZZT");
    CHECK(tape.size() == 15 && tape == decoded.events);

    // A small valid tape: header only, then add, partial reduce, execute of the rest.
    CHECK(parse_event_tape(header).empty());
    const std::vector<Event> small = parse_event_tape(header + "1,5,add,7,sell,100,10\n2,5,reduce,7,sell,100,4\n"
                                                               "3,9,execute,7,sell,100,6\n");
    CHECK((small == std::vector<Event>{{1, 5, Kind::add, {7, Side::sell, 100, 10}},
                                       {2, 5, Kind::reduce, {7, Side::sell, 100, 4}},
                                       {3, 9, Kind::execute, {7, Side::sell, 100, 6}}}));

    const std::string add = "1,5,add,7,buy,100,10\n";
    CHECK(says(error_of(""), "line 1: expected the header"));
    CHECK(says(error_of("seq,time,kind,order_id,side,price_ticks,qty\n"), "line 1: expected the header"));
    CHECK(says(error_of(header + "1,5,add,7,buy,100\n"), "line 2: expected 7 comma-separated fields"));
    CHECK(says(error_of(header + "1,5,add,7,buy,100,10,\n"), "line 2: expected 7 comma-separated fields"));
    CHECK(says(error_of(header + "\n"), "line 2: expected 7 comma-separated fields"));
    CHECK(says(error_of(header + "2,5,add,7,buy,100,10\n"), "line 2: seq must be 1"));
    CHECK(says(error_of(header + add + "3,6,add,8,buy,100,10\n"), "line 3: seq must be 2"));
    CHECK(says(error_of(header + add + "2,4,add,8,buy,100,10\n"), "line 3: time_ns went backwards"));
    CHECK(says(error_of(header + "1,-1,add,7,buy,100,10\n"), "time_ns must be at least 0"));
    CHECK(says(error_of(header + "1,5,modify,7,buy,100,10\n"), "kind must be add, cancel, execute or reduce"));
    CHECK(says(error_of(header + "1,5,add,7,B,100,10\n"), "side must be buy or sell"));
    CHECK(says(error_of(header + "1,5,add,7,buy,1.5,10\n"), "price_ticks must be an integer"));
    CHECK(says(error_of(header + "1,5,add,7,buy,,10\n"), "price_ticks must be an integer"));
    CHECK(says(error_of(header + "1,5,add,-7,buy,100,10\n"), "order_id must be an integer"));
    CHECK(says(error_of(header + "1,5,add,0,buy,100,10\n"), "order_id must be at least 1"));
    CHECK(says(error_of(header + "1,5,add,7,buy,0,10\n"), "price_ticks must be at least 1"));
    CHECK(says(error_of(header + "1,5,add,7,buy,100,0\n"), "qty must be at least 1"));
    // Rows must fit the book built so far.
    CHECK(says(error_of(header + "1,5,cancel,7,buy,100,10\n"), "line 2: does not fit the book"));
    CHECK(says(error_of(header + add + "2,6,cancel,7,buy,100,4\n"), "line 3: does not fit the book"));
    CHECK(says(error_of(header + add + "2,6,execute,7,buy,100,11\n"), "line 3: does not fit the book"));
    CHECK(says(error_of(header + add + "2,6,reduce,7,sell,100,1\n"), "line 3: does not fit the book"));
    CHECK(says(error_of(header + add + "2,6,add,7,buy,100,1\n"), "line 3: does not fit the book"));
    std::cout << "PASS: recorded event tape (fixture extract equals the decoder's events; every malformed or "
                 "inconsistent row rejected with its line)\n";
} catch (const std::exception& e) {std::cerr << "FAIL: " << e.what() << '\n'; return 1;}
