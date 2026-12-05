#include "../src/input.hpp"
#include "../src/itch.hpp"
#include "check.hpp"
#include "hex.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
using namespace ravel;

// Milestone 4.4: ItchDecoder gives the same result however the input is split into chunks, because a
// recorded day (8 GB decompressed) is read in blocks whose edges fall anywhere inside messages.
// argv[1] is the repository root; the input is the hand-written fixture.
namespace {
struct Streamed {
    std::vector<Event> events;
    ItchCounts counts;
    std::uint16_t locate = 0;
    std::uint64_t consumed = 0;
};
Streamed stream(const std::string& bytes, std::size_t chunk) {
    Streamed out;
    ItchDecoder d("ZVZZT", [&out](const Event& e) { out.events.push_back(e); });
    for (std::size_t pos = 0; pos < bytes.size(); pos += chunk) d.feed(std::string_view(bytes).substr(pos, chunk));
    d.finish();
    out.counts = d.counts();
    out.locate = d.locate();
    out.consumed = d.consumed();
    return out;
}
std::string finish_error(const std::string& bytes, std::uint64_t& consumed) {
    ItchDecoder d("ZVZZT", [](const Event&) {});
    d.feed(bytes);
    consumed = d.consumed();
    try {
        d.finish();
    } catch (const std::invalid_argument& e) {
        return e.what();
    }
    return "";
}
}

int main(int argc, char** argv) try {
    if (argc != 2) throw std::invalid_argument("usage: itch-stream-test <repo_root>");
    const std::string bytes = bytes_from_hex(read_file(std::string(argv[1]) + "/fixtures/itch/hand_session.hex"));
    const ItchTape whole = decode_itch(bytes, "ZVZZT");
    CHECK(whole.events.size() == 15);

    // Every chunk size from 1 byte (splits every length prefix) to the whole input.
    for (std::size_t chunk = 1; chunk <= bytes.size(); ++chunk) {
        const Streamed s = stream(bytes, chunk);
        if (!(s.events == whole.events && s.counts == whole.counts && s.locate == whole.locate &&
              s.consumed == bytes.size()))
            throw std::logic_error("chunk size " + std::to_string(chunk) + " gives a different result");
    }

    // Events reach the sink as their messages complete, before the input ends.
    {
        std::size_t seen = 0;
        ItchDecoder d("ZVZZT", [&seen](const Event&) { ++seen; });
        d.feed(std::string_view(bytes).substr(0, bytes.size() / 2));
        CHECK(seen > 0 && seen < whole.events.size());
    }

    // An input that ends inside the last message is rejected by finish, naming where that message starts.
    {
        std::uint64_t start = 0;
        const std::string cut = finish_error(bytes.substr(0, bytes.size() - 1), start);
        CHECK(start > 0 && cut.find("message 20 at byte " + std::to_string(start) + ": truncated message") !=
                               std::string::npos);
        std::uint64_t again = 0;
        const std::string prefix = finish_error(bytes.substr(0, start + 1), again);
        CHECK(again == start && prefix.find("message 20 at byte " + std::to_string(start) +
                                            ": incomplete length prefix") != std::string::npos);
    }
    std::cout << "PASS: ITCH streaming (every chunk size matches whole-input decoding; events stream; "
                 "truncation found at finish)\n";
} catch (const std::exception& e) {std::cerr << "FAIL: " << e.what() << '\n'; return 1;}
