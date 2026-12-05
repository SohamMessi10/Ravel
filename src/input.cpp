#include "input.hpp"
#include <charconv>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <system_error>

namespace ravel {
std::uint64_t fnv1a64(std::string_view bytes) {
    std::uint64_t hash = 0xcbf29ce484222325u;
    for (unsigned char c : bytes) {
        hash ^= c;
        hash *= 0x100000001b3u;
    }
    return hash;
}

std::string hex64(std::uint64_t value) {
    static const char digits[] = "0123456789abcdef";
    std::string out(16, '0');
    for (int i = 15; i >= 0; --i, value >>= 4) out[static_cast<std::size_t>(i)] = digits[value & 0xf];
    return out;
}

std::string read_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("cannot open " + path);
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}

std::vector<Event> parse_commands(std::string_view text) {
    Exchange ex;
    std::vector<Event> tape;
    std::istringstream lines{std::string(text)};
    std::string line;
    for (int number = 1; std::getline(lines, line); ++number) {
        auto error = [&](const std::string& what) {
            return std::runtime_error("commands line " + std::to_string(number) + ": " + what);
        };
        std::istringstream row(line);
        Time time; char side; Id id;
        if (!(row >> time >> side >> id)) throw error("expected <time_ns> <B|S|C> <id> ...");
        Price price = 0; Qty qty = 0;
        if (side == 'B' || side == 'S') {
            if (!(row >> price >> qty)) throw error("expected <price_ticks> <qty>");
        } else if (side != 'C') {
            throw error("unknown command");
        }
        std::string extra;
        if (row >> extra) throw error("unexpected field '" + extra + "'");
        try {  // matcher errors (reused ID, unknown cancel, time going backwards) get the line number too
            if (side == 'C') {
                tape.push_back(ex.cancel(id, time));
            } else {
                auto events = ex.submit({id, side == 'B' ? Side::buy : Side::sell, price, qty}, time);
                tape.insert(tape.end(), events.begin(), events.end());
            }
        } catch (const std::exception& e) {
            throw error(e.what());
        }
    }
    return tape;
}

std::vector<Event> parse_event_tape(std::string_view text) {
    static const std::string header = "seq,time_ns,kind,order_id,side,price_ticks,qty";
    std::vector<Event> tape;
    Book book;  // checks that each event fits the rows before it
    std::istringstream lines{std::string(text)};
    std::string line;
    int number = 1;
    auto error = [&](const std::string& what) {
        return std::runtime_error("event tape line " + std::to_string(number) + ": " + what);
    };
    if (!std::getline(lines, line) || line != header) throw error("expected the header " + header);
    // A whole field as a decimal integer (from_chars: no sign other than '-', no spaces, no leftovers).
    auto integer = [&]<class T>(const std::string& field, const char* name, T& value) {
        const char* end = field.data() + field.size();
        const auto [ptr, ec] = std::from_chars(field.data(), end, value);
        if (field.empty() || ec != std::errc() || ptr != end) throw error(std::string(name) + " must be an integer");
    };
    while (std::getline(lines, line)) {
        ++number;
        std::vector<std::string> f;
        std::istringstream row(line);
        for (std::string field; std::getline(row, field, ',');) f.push_back(field);
        if (f.size() != 7 || line.back() == ',') throw error("expected 7 comma-separated fields");
        Seq seq = 0;
        Time time = 0;
        Id id = 0;
        Price price = 0;
        Qty qty = 0;
        integer(f[0], "seq", seq);
        integer(f[1], "time_ns", time);
        integer(f[3], "order_id", id);
        integer(f[5], "price_ticks", price);
        integer(f[6], "qty", qty);
        if (seq != tape.size() + 1) throw error("seq must be " + std::to_string(tape.size() + 1));
        if (time < 0) throw error("time_ns must be at least 0");
        if (!tape.empty() && time < tape.back().time) throw error("time_ns went backwards");
        Kind kind;
        if (f[2] == "add") kind = Kind::add;
        else if (f[2] == "cancel") kind = Kind::cancel;
        else if (f[2] == "execute") kind = Kind::execute;
        else if (f[2] == "reduce") kind = Kind::reduce;
        else throw error("kind must be add, cancel, execute or reduce");
        if (f[4] != "buy" && f[4] != "sell") throw error("side must be buy or sell");
        if (id < 1) throw error("order_id must be at least 1");
        if (price < 1) throw error("price_ticks must be at least 1");
        if (qty < 1) throw error("qty must be at least 1");
        const Event e{seq, time, kind, {id, f[4] == "buy" ? Side::buy : Side::sell, price, qty}};
        try {
            book.apply(e);
        } catch (const std::exception& ex) {
            throw error(std::string("does not fit the book: ") + ex.what());
        }
        tape.push_back(e);
    }
    return tape;
}
}
