#include "itch_extract.hpp"
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <vector>

namespace ravel {
namespace {
const char* kind_name(Kind k) {
    switch (k) {
    case Kind::add: return "add";
    case Kind::cancel: return "cancel";
    case Kind::execute: return "execute";
    case Kind::reduce: return "reduce";
    }
    return "?";
}
}

ExtractResult extract_itch(std::istream& in, std::string_view symbol, std::ostream& events_csv) {
    ExtractResult result;
    events_csv << "seq,time_ns,kind,order_id,side,price_ticks,qty\n";
    ItchDecoder decoder(symbol, [&](const Event& e) {
        const Order& o = e.order;
        events_csv << e.seq << ',' << e.time << ',' << kind_name(e.kind) << ',' << o.id << ','
                   << (o.side == Side::buy ? "buy" : "sell") << ',' << o.price << ',' << o.qty << '\n';
        ++result.events;
    });
    std::vector<char> block(std::size_t{1} << 20);
    // At end of input, read sets eofbit and failbit and gcount() gives the bytes it did read.
    while (in) {
        in.read(block.data(), static_cast<std::streamsize>(block.size()));
        decoder.feed(std::string_view(block.data(), static_cast<std::size_t>(in.gcount())));
    }
    if (in.bad()) throw std::runtime_error("itch: error while reading the input");
    decoder.finish();
    if (!events_csv) throw std::runtime_error("itch: error while writing the events");
    result.locate = decoder.locate();
    result.counts = decoder.counts();
    result.input_bytes = decoder.consumed();
    return result;
}

std::string extract_summary_json(std::string_view symbol, const ExtractResult& r) {
    nlohmann::json skipped = nlohmann::json::object();
    for (const auto& [type, count] : r.counts.skipped) skipped[std::string(1, type)] = count;
    const nlohmann::json j = {
        {"provenance", "taken from the ITCH input; no field is simulated"},
        {"format", "Nasdaq TotalView-ITCH 5.0, 2-byte big-endian length framing"},
        {"symbol", std::string(symbol)},
        {"stock_locate", r.locate},
        {"input_bytes", r.input_bytes},
        {"messages", r.counts.messages},
        {"order_messages", r.counts.order_messages},
        {"other_instrument_order_messages", r.counts.other_instrument},
        {"skipped_messages_by_type", skipped},
        {"events", r.events},
        {"units", {{"time", "ns since midnight"}, {"price", "1/10000 dollar"}, {"qty", "shares"}}}};
    return j.dump(2) + "\n";
}
}
