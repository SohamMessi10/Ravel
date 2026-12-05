#include "../src/input.hpp"
#include "../src/itch_extract.hpp"
#include "check.hpp"
#include "hex.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
using namespace ravel;

// Milestone 4.4: extracting ZVZZT from the hand-written fixture through a stream gives exactly the
// hand-written event tape and summary in fixtures/itch/ (the events listed in docs/ITCH.md).
// argv[1] is the repository root.
int main(int argc, char** argv) try {
    if (argc != 2) throw std::invalid_argument("usage: itch-extract-test <repo_root>");
    const std::string root = argv[1];
    const std::string bytes = bytes_from_hex(read_file(root + "/fixtures/itch/hand_session.hex"));

    std::istringstream in(bytes);
    std::ostringstream events;
    const ExtractResult r = extract_itch(in, "ZVZZT", events);
    CHECK(r.locate == 1 && r.events == 15 && r.input_bytes == 688 && r.counts.messages == 20);
    CHECK(events.str() == read_file(root + "/fixtures/itch/hand_session_ZVZZT.events.csv"));
    CHECK(extract_summary_json("ZVZZT", r) == read_file(root + "/fixtures/itch/hand_session_ZVZZT.summary.json"));

    // A symbol that never appears gives only the header, and every order message counts as another instrument's.
    {
        std::istringstream again(bytes);
        std::ostringstream none;
        const ExtractResult n = extract_itch(again, "AAPL", none);
        CHECK(none.str() == "seq,time_ns,kind,order_id,side,price_ticks,qty\n");
        CHECK(n.locate == 0 && n.events == 0 && n.counts.other_instrument == 15 && n.counts.order_messages == 0);
    }
    // Input that stops inside a message is an error, not a shorter tape.
    {
        std::istringstream cut(bytes.substr(0, bytes.size() - 3));
        std::ostringstream sink;
        bool threw = false;
        try {
            extract_itch(cut, "ZVZZT", sink);
        } catch (const std::invalid_argument& e) {
            threw = std::string(e.what()).find("message 20") != std::string::npos;
        }
        CHECK(threw);
    }
    std::cout << "PASS: ITCH extraction (hand-written fixture gives the hand-written tape and summary; "
                 "absent symbol; truncated input)\n";
} catch (const std::exception& e) {std::cerr << "FAIL: " << e.what() << '\n'; return 1;}
