#include "replay.hpp"
#include "book_diff.hpp"
#include "random.hpp"
#include <algorithm>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>

namespace ravel {
namespace {
Book reference_after(const std::vector<Event>& tape, Seq seq) {
    Book book;
    for (Seq s = 1; s <= seq; ++s) book.apply(tape[s - 1]);
    return book;
}

std::optional<Price> spread_of(const std::optional<Price>& bid, const std::optional<Price>& ask) {
    if (!bid || !ask) return {};
    return *ask - *bid;
}

// Heartbeat k is sent at k*I while k*I < E and arrives at k*I + L. It announces next_seq =
// 1 + the highest sequence with source time <= k*I (docs/SEMANTICS.md section 9).
struct Heartbeat { Time arrival; Seq next_seq; };
std::vector<Heartbeat> heartbeats(const std::vector<Event>& tape, const Scenario& sc) {
    std::vector<Heartbeat> out;
    const Time interval = sc.heartbeat_interval, end = sc.observation_end;
    if (interval <= 0) return out;
    std::size_t sent = 0;
    for (Time t = interval; t < end; t += interval) {
        while (sent < tape.size() && tape[sent].time <= t) ++sent;
        out.push_back({t + sc.transit_latency, sent + 1});
        if (interval > end - t) break;  // the next send time would pass the end (and could overflow)
    }
    return out;
}

// Durations and moments from the trace's change points (docs/SEMANTICS.md sections 5-7).
void summarize(const std::vector<Event>& tape, const std::vector<Delivery>& deliveries,
               const std::vector<Heartbeat>& beats, const Scenario& sc, const std::vector<TraceRow>& rows,
               Summary& sum) {
    const Time end = sc.observation_end;
    // Row i's state holds over [rows[i].time, next row's time), the last one until the end.
    auto length = [&](std::size_t i) { return (i + 1 < rows.size() ? rows[i + 1].time : end) - rows[i].time; };
    const Time start_len = rows.empty() ? end : rows.front().time;
    sum.correct_ns += start_len;  // before the first item both books are empty
    sum.one_sided_ns += start_len;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const TraceRow& r = rows[i];
        const Time len = length(i);
        if (len == 0) continue;  // intermediate state inside one timestamp
        switch (r.state) {
        case State::correct: sum.correct_ns += len; break;
        case State::latent: sum.latent_ns += len; break;
        case State::wrong: sum.wrong_ns += len; if (!sum.first_wrong) sum.first_wrong = r.time; break;
        case State::withheld: sum.withheld_ns += len; break;
        }
        if (r.status == Status::withheld) continue;
        (r.status == Status::publishing ? sum.publishing_ns : sum.one_sided_ns) += len;
        const auto mine = spread_of(r.bid, r.ask), ref = spread_of(r.ref_bid, r.ref_ask);
        if (mine && ref) {
            const Price err = *mine > *ref ? *mine - *ref : *ref - *mine;
            sum.max_spread_error_ticks = std::max(sum.max_spread_error_ticks, err);
            sum.spread_error_tick_ns += err * len;
        } else if (mine.has_value() != ref.has_value()) {
            sum.spread_defined_mismatch_ns += len;
        }
    }
    // Sequences a fault can leave missing: dropped ones, and late ones (delayed, or the first of a
    // reordered pair). Duplicates never leave a sequence missing.
    std::set<Seq> affected;
    for (const Fault& f : sc.faults) {
        if (f.type == FaultType::burst_drop)
            for (Seq s = f.seq; s < f.seq + f.count; ++s) affected.insert(s);
        else if (f.type != FaultType::duplicate)
            affected.insert(f.seq);
    }
    for (const Seq s : affected) {
        std::optional<Time> arrival;  // first arrival of s itself, if any
        for (const Delivery& d : deliveries)
            if (d.seq == s && (!arrival || d.time < *arrival)) arrival = d.time;
        GapReport g{s, tape[s - 1].time, {}, {}, {}, !arrival, GapOutcome::undetected_at_end};
        // Detectable once a later sequence arrives strictly before s does (SEMANTICS.md section 7).
        for (const Delivery& d : deliveries)
            if (d.seq > s && d.time < end && (!arrival || d.time < *arrival) && (!g.detected || d.time < *g.detected))
                g.detected = d.time;
        // Or once a heartbeat announcing s arrives before s does (section 9).
        for (const Heartbeat& h : beats)
            if (h.next_seq > s && h.arrival < end && (!arrival || h.arrival < *arrival) &&
                (!g.detected || h.arrival < *g.detected))
                g.detected = h.arrival;
        // Trusted again: first settled row at or after detection that publishes with s applied.
        // The naive policy never withholds, so it is never "trusted again".
        if (g.detected && sum.policy != Policy::naive) {
            for (std::size_t i = 0; i < rows.size(); ++i) {
                const TraceRow& r = rows[i];
                if (length(i) > 0 && r.time >= *g.detected && r.status != Status::withheld && r.applied >= s) {
                    g.trusted = r.time;
                    break;
                }
            }
        }
        const Time wrong_limit = g.trusted ? *g.trusted : end;
        for (std::size_t i = 0; i < rows.size(); ++i) {
            const TraceRow& r = rows[i];
            if (length(i) > 0 && r.state == State::wrong && r.time >= g.source_time && r.time < wrong_limit) {
                g.wrong = r.time;
                break;
            }
        }
        if (!g.detected) g.outcome = g.lost ? GapOutcome::undetected_at_end : GapOutcome::no_gap;
        else if (sum.policy == Policy::naive) g.outcome = GapOutcome::not_acted_on;
        else g.outcome = g.trusted ? GapOutcome::resolved : GapOutcome::unresolved_at_end;
        sum.gaps.push_back(g);
    }
}
}

Scenario expand_fault_rules(const std::vector<Event>& tape, Scenario sc) {
    const Seq n = tape.size();
    std::set<Seq> claimed;
    for (const Fault& f : sc.faults) {
        const Seq last = f.type == FaultType::burst_drop ? f.seq + f.count - 1
                       : f.type == FaultType::reorder    ? f.seq + 1
                                                         : f.seq;
        for (Seq s = f.seq; s <= std::min(last, n); ++s) claimed.insert(s);
    }
    SplitMix64 rng(sc.seed);
    for (Seq s = 1; s <= n; ++s)
        for (const FaultRule& r : sc.fault_rules) {
            const bool hit = rng.below(1'000'000) < r.per_million;
            if (!hit || claimed.count(s)) continue;
            if (r.type == FaultType::reorder) {
                if (s == n || claimed.count(s + 1) || !(tape[s - 1].time < tape[s].time)) continue;
                claimed.insert(s + 1);
            }
            claimed.insert(s);
            sc.faults.push_back({r.type, s, 1, r.extra});
        }
    sc.fault_rules.clear();
    return sc;
}

std::vector<Delivery> build_deliveries(const std::vector<Event>& tape, const Scenario& sc) {
    if (!sc.fault_rules.empty()) throw std::invalid_argument("schedule: expand the seeded fault rules first");
    // Each sequence may be affected by at most one fault; a reorder affects N and N+1.
    std::map<Seq, const Fault*> fault_of;
    for (const Fault& f : sc.faults) {
        const Seq last = f.type == FaultType::burst_drop ? f.seq + f.count - 1
                       : f.type == FaultType::reorder    ? f.seq + 1
                                                         : f.seq;
        if (last > tape.size()) throw std::invalid_argument("schedule: fault refers to a sequence beyond the input");
        for (Seq s = f.seq; s <= last; ++s)
            if (!fault_of.emplace(s, &f).second)
                throw std::invalid_argument("schedule: more than one fault affects sequence " + std::to_string(s));
        if (f.type == FaultType::reorder && !(tape[f.seq - 1].time < tape[f.seq].time))
            throw std::invalid_argument("schedule: reorder needs sequence " + std::to_string(f.seq) +
                                        " to have an earlier source time than the next one");
    }
    std::vector<Delivery> out;
    for (const Event& e : tape) {
        const Time normal = e.time + sc.transit_latency;
        const auto it = fault_of.find(e.seq);
        if (it == fault_of.end()) {
            out.push_back({e.seq, 1, normal});
            continue;
        }
        const Fault& f = *it->second;
        switch (f.type) {
        case FaultType::drop:
        case FaultType::burst_drop: break;
        case FaultType::delay: out.push_back({e.seq, 1, normal + f.extra}); break;
        case FaultType::duplicate:
            out.push_back({e.seq, 1, normal});
            out.push_back({e.seq, 2, normal + f.extra});
            break;
        case FaultType::reorder: {  // N and N+1 swap delivery times
            const Seq other = e.seq == f.seq ? f.seq + 1 : f.seq;
            out.push_back({e.seq, 1, tape[other - 1].time + sc.transit_latency});
            break;
        }
        }
    }
    // Arrival order, which is also the order the scheduler processes deliveries in.
    std::sort(out.begin(), out.end(), [](const Delivery& a, const Delivery& b) {
        return std::tie(a.time, a.seq, a.occurrence) < std::tie(b.time, b.seq, b.occurrence);
    });
    return out;
}

RunResult run_replay(const std::vector<Event>& tape, const Scenario& sc, Policy policy) {
    return run_replay(tape, build_deliveries(tape, sc), sc, policy);
}

RunResult run_replay(const std::vector<Event>& tape, const std::vector<Delivery>& schedule, const Scenario& sc,
                     Policy policy) {
    if (!sc.fault_rules.empty()) throw std::invalid_argument("replay: expand the seeded fault rules first");
    if (policy == Policy::retransmit && sc.retransmit_delay < 1)
        throw std::invalid_argument("replay: the retransmit policy needs retransmit_delay_ns >= 1");
    for (std::size_t i = 0; i < tape.size(); ++i) {
        if (tape[i].seq != i + 1) throw std::invalid_argument("replay: tape sequences must be 1, 2, 3, ...");
        if (i && tape[i].time < tape[i - 1].time) throw std::invalid_argument("replay: tape times must not decrease");
    }
    for (const Delivery& d : schedule)
        if (d.seq == 0 || d.seq > tape.size()) throw std::invalid_argument("replay: delivery of an unknown sequence");

    RunResult out;
    out.deliveries = schedule;
    struct Item { std::size_t index = 0; std::optional<Snapshot> snapshot; };
    Scheduler<Item> queue;
    for (std::size_t i = 0; i < tape.size(); ++i)
        queue.schedule({tape[i].time, EventClass::source, tape[i].seq, 1}, {i, {}});
    for (const Delivery& d : out.deliveries)
        queue.schedule({d.time, EventClass::delivery, d.seq, d.occurrence}, {d.seq - 1, {}});
    // Heartbeat keys: seq is the announced next_seq, occurrence is the heartbeat number k.
    const std::vector<Heartbeat> beats = heartbeats(tape, sc);
    std::uint32_t k = 0;
    for (const Heartbeat& h : beats) queue.schedule({h.arrival, EventClass::heartbeat, h.next_seq, ++k}, {});

    const bool gap_aware = policy != Policy::naive;
    Book reference, naive;
    Receiver receiver(sc.buffer_capacity);
    Seq source_seq = 0, naive_high = 0;
    bool snapshot_pending = false;
    std::uint32_t snapshots = 0;
    Summary& sum = out.summary;
    sum.policy = policy;
    sum.observation_end = sc.observation_end;
    // Every change to the reference or the consumer's book is reported to the tracker, so a correct
    // versus latent decision compares only the levels changed since the books were last equal.
    EqualityTracker tracker;
    auto touch_applied = [&](Seq before) {
        for (Seq s = before + 1; s <= receiver.applied; ++s) tracker.touch(tape[s - 1]);
    };

    // A snapshot captures the reference as it stands now and arrives after the snapshot delay.
    auto request_snapshot = [&](Time now) {
        snapshot_pending = true;
        ++snapshots;
        queue.schedule({now + sc.snapshot_delay, EventClass::snapshot, source_seq, snapshots},
                       {0, Snapshot{source_seq, reference}});
    };
    // Retransmit: request every sequence in (A, H] that is neither buffered nor already requested.
    // Each arrives as a retransmission after the retransmit delay (SEMANTICS.md section 13).
    std::set<Seq> outstanding;
    std::map<Seq, std::uint32_t> requests_of;
    auto request_missing = [&](Time now) {
        bool any = false;
        for (Seq s = receiver.applied + 1; s <= receiver.observed(); ++s) {
            if (receiver.buffered(s) || outstanding.count(s)) continue;
            outstanding.insert(s);
            queue.schedule({now + sc.retransmit_delay, EventClass::retransmission, s, ++requests_of[s]}, {s - 1, {}});
            ++sum.retransmit_requests;
            any = true;
        }
        return any;
    };

    while (!queue.empty() && queue.next_key().time < sc.observation_end) {
        auto [key, item] = queue.pop();
        const bool was_withheld = gap_aware && !receiver.fresh();
        std::string action;
        if (key.cls == EventClass::source) {
            const Event& e = tape[item.index];
            reference.apply(e);
            tracker.touch(e.order.side, e.order.price);
            source_seq = e.seq;
            action = "source";
        } else if (key.cls == EventClass::delivery && !gap_aware) {
            // A mutation that does not fit the naive book is skipped and counted (SEMANTICS.md section 13).
            // Book::apply validates before changing anything, so a rejected event leaves the book as it was.
            try {
                naive.apply(tape[item.index]);
                action = "applied";
            } catch (const std::logic_error&) {
                ++sum.rejected_mutations;
                action = "rejected";
            }
            tracker.touch(tape[item.index]);
            naive_high = std::max(naive_high, tape[item.index].seq);
        } else if (key.cls == EventClass::delivery) {
            const Seq before = receiver.applied;
            const Event& e = tape[item.index];
            const Receipt receipt = receiver.receive(e);
            touch_applied(before);
            action = receiver.applied > before ? "applied" : e.seq <= before ? "duplicate_ignored" : "buffered";
            if (receipt == Receipt::overflow) {
                ++sum.buffer_overflows;
                action = "overflow_dropped";
            }
            if (!was_withheld && !receiver.fresh()) action = "gap_detected";
            if (!receiver.fresh() && policy == Policy::snapshot_replay && !snapshot_pending) {
                request_snapshot(key.time);
                action += ";snapshot_requested";
            }
            if (!receiver.fresh() && policy == Policy::retransmit && request_missing(key.time))
                action += ";retransmit_requested";
        } else if (key.cls == EventClass::retransmission) {
            outstanding.erase(key.seq);
            const Seq before = receiver.applied;
            const Receipt receipt = receiver.receive(tape[item.index]);
            touch_applied(before);
            action = receipt == Receipt::overflow     ? "retransmission_overflow_dropped"
                   : receiver.applied > before         ? "retransmission_applied"
                   : receipt == Receipt::duplicate     ? "retransmission_duplicate"
                                                       : "retransmission_buffered";
            if (receipt == Receipt::overflow) ++sum.buffer_overflows;
            if (!receiver.fresh() && request_missing(key.time)) action += ";retransmit_requested";
        } else if (key.cls == EventClass::snapshot) {
            snapshot_pending = false;
            if (receiver.restore(*item.snapshot)) {
                tracker.touch_all();  // the whole book was replaced
                action = "snapshot_installed";
            } else {
                ++sum.stale_snapshots;
                action = "snapshot_ignored_stale";
            }
            if (!receiver.fresh()) {
                request_snapshot(key.time);
                action += ";snapshot_requested";
            }
        } else if (key.cls == EventClass::heartbeat) {
            // The naive policy ignores heartbeats; its gap reports still record the detection moment.
            action = "heartbeat";
            if (gap_aware) {
                receiver.announce(key.seq);
                if (!was_withheld && !receiver.fresh()) action += ";gap_detected";
                if (!receiver.fresh() && policy == Policy::snapshot_replay && !snapshot_pending) {
                    request_snapshot(key.time);
                    action += ";snapshot_requested";
                }
                if (!receiver.fresh() && policy == Policy::retransmit && request_missing(key.time))
                    action += ";retransmit_requested";
            }
        } else {
            throw std::logic_error("replay: unexpected event class");
        }

        // A repair completes when the consumer stops withholding or installs a snapshot:
        // its full book must equal the reference after its applied sequence.
        if (gap_aware && receiver.fresh() && (was_withheld || key.cls == EventClass::snapshot)) {
            ++sum.reconstruction_checks;
            if (!(receiver.book == reference_after(tape, receiver.applied))) ++sum.reconstruction_failures;
        }

        const Book& book = gap_aware ? receiver.book : naive;
        TraceRow row{key.time, key.cls, key.seq, key.occurrence, source_seq,
                     reference.best_bid(), reference.best_ask(), Status::withheld, {}, {},
                     gap_aware ? receiver.applied : naive_high,
                     gap_aware ? receiver.observed() : naive_high, State::withheld, action};
        if (!(gap_aware && !receiver.fresh())) {
            row.bid = book.best_bid();
            row.ask = book.best_ask();
            row.status = row.bid && row.ask ? Status::publishing : Status::one_sided;
            if (row.bid != row.ref_bid || row.ask != row.ref_ask) row.state = State::wrong;
            else row.state = tracker.equal(book, reference) ? State::correct : State::latent;
        }
        out.trace.push_back(std::move(row));
    }
    sum.unprocessed_items = queue.size();
    summarize(tape, out.deliveries, beats, sc, out.trace, sum);
    return out;
}
}
