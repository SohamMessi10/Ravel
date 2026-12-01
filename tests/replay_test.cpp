#include "../src/replay.hpp"
#include "check.hpp"
#include <iostream>
using namespace ravel;

namespace {
constexpr Time ms(Time v) { return v * 1'000'000; }

// Bids 99 then 100, ask 103; the 100 bid is cancelled at 10 ms (sequence 4);
// then a deep bid at 13 ms and a deep ask at 15 ms.
std::vector<Event> tape() {
    Exchange ex;
    std::vector<Event> t;
    auto add = [&](const std::vector<Event>& events) { t.insert(t.end(), events.begin(), events.end()); };
    add(ex.submit({1, Side::buy, 99, 10}, ms(1)));
    add(ex.submit({2, Side::buy, 100, 5}, ms(2)));
    add(ex.submit({3, Side::sell, 103, 8}, ms(3)));
    t.push_back(ex.cancel(2, ms(10)));
    add(ex.submit({4, Side::buy, 98, 9}, ms(13)));
    add(ex.submit({5, Side::sell, 105, 7}, ms(15)));
    return t;
}

Scenario scenario(std::vector<Fault> faults, Time latency, Time end) {
    return {"test", "inline", 0, 0, latency, std::move(faults), {Policy::naive},
            0, ms(12), 4096, 0, end, {}};
}

// n adds at 1, 2, ..., n ms: every source time is later than the previous one.
std::vector<Event> long_tape(Id n) {
    Exchange ex;
    std::vector<Event> t;
    for (Id i = 1; i <= n; ++i) {
        const auto events = ex.submit({i, i % 2 ? Side::buy : Side::sell, i % 2 ? Price(100) : Price(200), 1},
                                      ms(static_cast<Time>(i)));
        t.insert(t.end(), events.begin(), events.end());
    }
    return t;
}

// The four states always partition the observation window.
Summary run(const Scenario& s, Policy p) {
    const RunResult r = run_replay(tape(), s, p);
    const Summary& m = r.summary;
    CHECK(m.correct_ns + m.latent_ns + m.wrong_ns + m.withheld_ns == s.observation_end);
    CHECK(m.publishing_ns + m.one_sided_ns + m.withheld_ns == s.observation_end);
    CHECK(m.reconstruction_failures == 0);
    return m;
}
}

int main() try {
    CHECK(tape().size() == 6 && tape()[3].kind == Kind::cancel && tape()[3].time == ms(10));
    const Scenario lost_cancel = scenario({{FaultType::drop, 4}}, 0, ms(40));

    // Snapshot + replay: wrong [10, 13), withheld [13, 25), correct otherwise.
    {
        const Summary m = run(lost_cancel, Policy::snapshot_replay);
        CHECK(m.wrong_ns == ms(3) && m.withheld_ns == ms(12) && m.correct_ns == ms(25) && m.latent_ns == 0);
        CHECK(m.first_wrong == ms(10));
        CHECK(m.gaps.size() == 1);
        const GapReport& g = m.gaps[0];
        CHECK(g.seq == 4 && g.source_time == ms(10) && g.wrong == ms(10) && g.detected == ms(13) && g.trusted == ms(25));
        CHECK(g.outcome == GapOutcome::resolved);
        CHECK(m.reconstruction_checks == 1);
        CHECK(m.max_spread_error_ticks == 1 && m.spread_error_tick_ns == ms(3));
        CHECK(m.one_sided_ns == ms(3) && m.publishing_ns == ms(25));
    }
    // Naive: wrong from 10 ms to the end; detectable at 13 ms but not acted on.
    {
        const Summary m = run(lost_cancel, Policy::naive);
        CHECK(m.wrong_ns == ms(30) && m.correct_ns == ms(10) && m.withheld_ns == 0 && m.latent_ns == 0);
        CHECK(m.gaps[0].detected == ms(13) && !m.gaps[0].trusted && m.gaps[0].wrong == ms(10));
        CHECK(m.gaps[0].outcome == GapOutcome::not_acted_on);
        CHECK(m.spread_error_tick_ns == ms(30));
    }
    // Gap-aware buffering without repair: withheld from detection to the end.
    {
        const Summary m = run(lost_cancel, Policy::gap_aware);
        CHECK(m.wrong_ns == ms(3) && m.withheld_ns == ms(27) && m.correct_ns == ms(10));
        CHECK(m.gaps[0].outcome == GapOutcome::unresolved_at_end && !m.gaps[0].trusted);
    }
    // Losing the deep 99 bid: naive is wrong [1, 2), latent [2, 10) and wrong again from 10 ms.
    {
        const Summary m = run(scenario({{FaultType::drop, 1}}, 0, ms(40)), Policy::naive);
        CHECK(m.correct_ns == ms(1) && m.wrong_ns == ms(31) && m.latent_ns == ms(8));
        CHECK(m.gaps[0].detected == ms(2) && m.gaps[0].wrong == ms(1));
    }
    // Losing the add of order 2 (sequence 2): the naive consumer cannot apply its later cancel
    // (sequence 4), so it skips and counts it (#4). Wrong [2, 10) ms (bid 99 against 100), then correct,
    // because the reference has also removed order 2 by then.
    {
        const Summary m = run(scenario({{FaultType::drop, 2}}, 0, ms(40)), Policy::naive);
        CHECK(m.rejected_mutations == 1);
        CHECK(m.wrong_ns == ms(8) && m.correct_ns == ms(32) && m.latent_ns == 0);
        CHECK(m.gaps[0].detected == ms(3) && m.gaps[0].outcome == GapOutcome::not_acted_on);
        CHECK(run(lost_cancel, Policy::naive).rejected_mutations == 0);
    }
    // Fault schedules: exact delivery order and copies, and refused conflicts.
    {
        auto seqs = [](const Scenario& s) {
            std::vector<Seq> out;
            for (const Delivery& d : build_deliveries(tape(), s)) out.push_back(d.seq);
            return out;
        };
        CHECK(seqs(scenario({{FaultType::delay, 4, 1, ms(5)}}, 0, ms(40))) == std::vector<Seq>{1, 2, 3, 5, 4, 6});
        CHECK(seqs(scenario({{FaultType::reorder, 1}}, 0, ms(40))) == std::vector<Seq>{2, 1, 3, 4, 5, 6});
        CHECK(seqs(scenario({{FaultType::burst_drop, 4, 2}}, 0, ms(40))) == std::vector<Seq>{1, 2, 3, 6});
        const auto dup = build_deliveries(tape(), scenario({{FaultType::duplicate, 3, 1, ms(2)}}, 0, ms(40)));
        CHECK(dup.size() == 7 && dup[3] == (Delivery{3, 2, ms(5)}));
        bool threw = false;
        try { build_deliveries(tape(), scenario({{FaultType::drop, 4}, {FaultType::delay, 4, 1, 1}}, 0, ms(40))); }
        catch (const std::invalid_argument&) { threw = true; }
        CHECK(threw);
        threw = false;
        try { build_deliveries(tape(), scenario({{FaultType::reorder, 6}}, 0, ms(40))); }
        catch (const std::invalid_argument&) { threw = true; }
        CHECK(threw);
    }
    // A cancel delayed by 5 ms heals by itself: wrong [10, 13), withheld [13, 15), then correct.
    // Snapshot + replay also gets its snapshot at 25 ms, which is stale by then and ignored (#5).
    {
        const Scenario late = scenario({{FaultType::delay, 4, 1, ms(5)}}, 0, ms(40));
        for (Policy p : {Policy::gap_aware, Policy::snapshot_replay}) {
            const Summary m = run(late, p);
            CHECK(m.wrong_ns == ms(3) && m.withheld_ns == ms(2) && m.correct_ns == ms(35));
            const GapReport& g = m.gaps.at(0);
            CHECK(!g.lost && g.detected == ms(13) && g.trusted == ms(15) && g.outcome == GapOutcome::resolved);
            CHECK(m.stale_snapshots == (p == Policy::snapshot_replay ? 1u : 0u));
        }
    }
    // Reordering 1 and 2: gap-aware withholds [1, 2) ms; naive is wrong [1, 2) ms (bid 100 against 99).
    {
        const Scenario swap = scenario({{FaultType::reorder, 1}}, 0, ms(40));
        const Summary g = run(swap, Policy::gap_aware);
        CHECK(g.withheld_ns == ms(1) && g.wrong_ns == 0 && g.gaps.at(0).detected == ms(1) && g.gaps.at(0).trusted == ms(2));
        CHECK(run(swap, Policy::naive).wrong_ns == ms(1));
    }
    // A duplicate is harmless: no gap, always correct. Naive rejects the second copy of the add.
    {
        const Scenario twice = scenario({{FaultType::duplicate, 3, 1, ms(2)}}, 0, ms(40));
        const Summary n = run(twice, Policy::naive), g = run(twice, Policy::gap_aware);
        CHECK(n.correct_ns == ms(40) && n.rejected_mutations == 1 && n.gaps.empty());
        CHECK(g.correct_ns == ms(40) && g.gaps.empty());
    }
    // A late final event that nothing overtakes leaves no gap: only 1 ms of latent time.
    {
        const Summary m = run(scenario({{FaultType::delay, 6, 1, ms(1)}}, 0, ms(40)), Policy::gap_aware);
        CHECK(m.gaps.at(0).outcome == GapOutcome::no_gap && m.latent_ns == ms(1) && m.withheld_ns == 0);
    }
    // Burst loss of 4 and 5: both detected at 15 ms by sequence 6; wrong [10, 15), withheld after.
    {
        const Summary m = run(scenario({{FaultType::burst_drop, 4, 2}}, 0, ms(40)), Policy::gap_aware);
        CHECK(m.gaps.size() == 2 && m.gaps[0].detected == ms(15) && m.gaps[1].detected == ms(15));
        CHECK(m.gaps[0].lost && m.gaps[0].outcome == GapOutcome::unresolved_at_end);
        CHECK(m.wrong_ns == ms(5) && m.withheld_ns == ms(25));
    }
    // Buffer overflow (#1), capacity 1, sequence 4 lost: 5 is buffered at 13 ms, 6 overflows at 15 ms.
    // Snapshot + replay: the 25 ms snapshot (taken at 13 ms, covers 1-5) cannot reach 6, so a second
    // snapshot (taken at 25 ms, covers 1-6) installs at 37 ms. Gap-aware withholds to the end either way.
    {
        Scenario small = lost_cancel;
        small.buffer_capacity = 1;
        const Summary s = run(small, Policy::snapshot_replay);
        CHECK(s.buffer_overflows == 1 && s.wrong_ns == ms(3) && s.withheld_ns == ms(24) && s.correct_ns == ms(13));
        CHECK(s.gaps.at(0).trusted == ms(37) && s.reconstruction_checks == 1);
        const RunResult raw = run_replay(tape(), small, Policy::snapshot_replay);
        CHECK(raw.trace.at(10).time == ms(15) && raw.trace[10].seq == 6 && raw.trace[10].action == "overflow_dropped");
        const Summary g = run(small, Policy::gap_aware);
        CHECK(g.buffer_overflows == 1 && g.withheld_ns == ms(27));
        CHECK(run(small, Policy::naive).buffer_overflows == 0);
        CHECK(run(lost_cancel, Policy::snapshot_replay).buffer_overflows == 0);
    }
    // Seeded rules. Certain hits (per_million = 1,000,000) give exact, hand-checkable results.
    {
        Scenario s = scenario({{FaultType::delay, 4, 1, ms(5)}}, 0, ms(40));
        s.fault_rules = {{FaultType::drop, 1'000'000}};
        const Scenario e = expand_fault_rules(tape(), s);
        CHECK(e.fault_rules.empty());
        CHECK(e.faults == (std::vector<Fault>{{FaultType::delay, 4, 1, ms(5)}, {FaultType::drop, 1}, {FaultType::drop, 2},
                                              {FaultType::drop, 3}, {FaultType::drop, 5}, {FaultType::drop, 6}}));
        // Reorder pairs claim both sequences: (1,2), (3,4), (5,6). With 2 already dropped: (3,4), (5,6).
        s.faults.clear();
        s.fault_rules = {{FaultType::reorder, 1'000'000}};
        CHECK(expand_fault_rules(tape(), s).faults ==
              (std::vector<Fault>{{FaultType::reorder, 1}, {FaultType::reorder, 3}, {FaultType::reorder, 5}}));
        s.faults = {{FaultType::drop, 2}};
        CHECK(expand_fault_rules(tape(), s).faults ==
              (std::vector<Fault>{{FaultType::drop, 2}, {FaultType::reorder, 3}, {FaultType::reorder, 5}}));
        // Unexpanded rules are refused, so they can never be silently ignored.
        bool threw = false;
        try { build_deliveries(tape(), s); } catch (const std::invalid_argument&) { threw = true; }
        CHECK(threw);
        threw = false;
        try { run_replay(tape(), {}, s, Policy::naive); } catch (const std::invalid_argument&) { threw = true; }
        CHECK(threw);
    }
    // Seeded rates on 1,000 events: the same seed repeats exactly, another seed differs, and a
    // 25% drop rule drops between 175 and 325 events (about 5 standard deviations either side of 250).
    {
        const std::vector<Event> t = long_tape(1000);
        Scenario s = scenario({}, 0, ms(2000));
        s.seed = 1;
        s.fault_rules = {{FaultType::drop, 250'000}, {FaultType::duplicate, 500'000, ms(1)}};
        const Scenario a = expand_fault_rules(t, s), b = expand_fault_rules(t, s);
        CHECK(a.faults == b.faults);
        s.seed = 2;
        CHECK(expand_fault_rules(t, s).faults != a.faults);
        std::size_t drops = 0;
        for (const Fault& f : a.faults) drops += f.type == FaultType::drop;
        CHECK(drops >= 175 && drops <= 325);
        CHECK(a.faults.size() > drops);
        CHECK(build_deliveries(t, a).size() == 1000 - drops + (a.faults.size() - drops));
    }
    // No-fault controls. Zero latency: always correct. 1 ms latency: each top-of-book change
    // (1, 2, 3, 10 ms) is wrong for 1 ms and each deep change (13, 15 ms) is latent for 1 ms.
    for (Policy p : {Policy::naive, Policy::gap_aware, Policy::snapshot_replay}) {
        CHECK(run(scenario({}, 0, ms(40)), p).correct_ns == ms(40));
        const Summary m = run(scenario({}, ms(1), ms(40)), p);
        CHECK(m.wrong_ns == ms(4) && m.latent_ns == ms(2) && m.correct_ns == ms(34) && m.withheld_ns == 0);
    }
    // Observation end before the revealing delivery: the loss is undetected, later items unprocessed.
    {
        const Summary m = run(scenario({{FaultType::drop, 4}}, 0, ms(12)), Policy::snapshot_replay);
        CHECK(m.gaps[0].outcome == GapOutcome::undetected_at_end && !m.gaps[0].detected);
        CHECK(m.wrong_ns == ms(2) && m.unprocessed_items == 4);
    }
    // Determinism: the same inputs give identical deliveries, traces and summaries.
    {
        const RunResult a = run_replay(tape(), lost_cancel, Policy::snapshot_replay);
        const RunResult b = run_replay(tape(), lost_cancel, Policy::snapshot_replay);
        CHECK(a.deliveries == b.deliveries && a.trace == b.trace && a.summary == b.summary);
        CHECK(a.deliveries.size() == 5);
    }
    // Not implemented yet: refused explicitly instead of producing a wrong result.
    {
        bool threw = false;
        try { run_replay(tape(), lost_cancel, Policy::retransmit); } catch (const std::invalid_argument&) { threw = true; }
        CHECK(threw);  // a zero retransmit delay is refused
    }
    // Retransmit, 2 ms delay, sequence 4 lost: sequence 5 reveals it at 13 ms and 4 is requested;
    // 6 is buffered at 15 ms, then the retransmission of 4 arrives (same time, later class) and
    // 4-6 apply. Wrong [10, 13), withheld [13, 15), correct otherwise.
    {
        Scenario s = lost_cancel;
        s.retransmit_delay = ms(2);
        const Summary m = run(s, Policy::retransmit);
        CHECK(m.wrong_ns == ms(3) && m.withheld_ns == ms(2) && m.correct_ns == ms(35));
        CHECK(m.retransmit_requests == 1 && m.reconstruction_checks == 1);
        const GapReport& g = m.gaps.at(0);
        CHECK(g.detected == ms(13) && g.trusted == ms(15) && g.outcome == GapOutcome::resolved);
        const RunResult raw = run_replay(tape(), s, Policy::retransmit);
        CHECK(raw.trace.back().cls == EventClass::retransmission && raw.trace.back().action == "retransmission_applied");
        CHECK(run(s, Policy::snapshot_replay).retransmit_requests == 0);
    }
    // Retransmit with capacity 1 and a 5 ms delay: 4 is requested at 13 ms; 6 overflows at 15 ms and
    // is requested then. 4 arrives at 18 ms (4 and 5 apply), 6 at 20 ms. Withheld [13, 20).
    {
        Scenario s = lost_cancel;
        s.retransmit_delay = ms(5);
        s.buffer_capacity = 1;
        const Summary m = run(s, Policy::retransmit);
        CHECK(m.retransmit_requests == 2 && m.buffer_overflows == 1);
        CHECK(m.wrong_ns == ms(3) && m.withheld_ns == ms(7) && m.correct_ns == ms(30));
        CHECK(m.gaps.at(0).trusted == ms(20));
    }
    // Overlapping repairs: sequences 2 (bid 100, 2 ms) and 4 (its cancel, 10 ms) both lost.
    // Sequence 3 reveals 2 at 3 ms; 5 reveals 4 at 13 ms, while the first repair is still in flight.
    {
        const Scenario two = scenario({{FaultType::drop, 2}, {FaultType::drop, 4}}, 0, ms(40));
        // Snapshot + replay: the first snapshot (taken at 3 ms, covers 1-3) arrives at 15 ms. It is older
        // than the buffered 5 and 6 and cannot fill 4, so a second one (taken at 15 ms, covers 1-6)
        // installs at 27 ms. Wrong [2, 3), withheld [3, 27).
        {
            const RunResult r = run_replay(tape(), two, Policy::snapshot_replay);
            const Summary m = run(two, Policy::snapshot_replay);
            CHECK(m.wrong_ns == ms(1) && m.withheld_ns == ms(24) && m.correct_ns == ms(15));
            CHECK(m.gaps.size() == 2 && m.gaps[0].detected == ms(3) && m.gaps[1].detected == ms(13));
            CHECK(m.gaps[0].trusted == ms(27) && m.gaps[1].trusted == ms(27) && !m.gaps[1].wrong);
            CHECK(m.reconstruction_checks == 1 && m.stale_snapshots == 0);
            std::size_t installs = 0;
            for (const TraceRow& row : r.trace)
                if (row.cls == EventClass::snapshot) {
                    ++installs;
                    CHECK(row.action == (installs == 1 ? "snapshot_installed;snapshot_requested" : "snapshot_installed"));
                    CHECK(row.applied == (installs == 1 ? 3u : 6u));
                }
            CHECK(installs == 2);
        }
        // Retransmit, 12 ms delay: 2 is requested at 3 ms and 4 at 13 ms. 2 arrives at 15 ms (2 and 3
        // apply, 4 still missing), 4 at 25 ms (4-6 apply). Wrong [2, 3), withheld [3, 25).
        {
            Scenario s = two;
            s.retransmit_delay = ms(12);
            const Summary m = run(s, Policy::retransmit);
            CHECK(m.retransmit_requests == 2 && m.wrong_ns == ms(1) && m.withheld_ns == ms(22) && m.correct_ns == ms(17));
            CHECK(m.gaps[0].trusted == ms(25) && m.gaps[1].trusted == ms(25) && m.reconstruction_checks == 1);
        }
    }
    // A late original overtakes its own retransmission: 4 is delayed to 15 ms and requested at 13 ms with
    // a 12 ms delay. 4-6 apply at 15 ms; the retransmission at 25 ms is an ignored duplicate.
    {
        Scenario s = scenario({{FaultType::delay, 4, 1, ms(5)}}, 0, ms(40));
        s.retransmit_delay = ms(12);
        const Summary m = run(s, Policy::retransmit);
        CHECK(m.wrong_ns == ms(3) && m.withheld_ns == ms(2) && m.retransmit_requests == 1);
        const RunResult r = run_replay(tape(), s, Policy::retransmit);
        CHECK(r.trace.back().time == ms(25) && r.trace.back().action == "retransmission_duplicate");
        CHECK(r.trace.back().state == State::correct);
    }
    // Heartbeats every 5 ms (sent at 5, 10, ..., 35 ms) announce the next sequence (SEMANTICS.md section 9).
    // Lost final event (sequence 6, deep ask at 15 ms): without heartbeats it is never detected; with them
    // the 15 ms heartbeat reveals it. Gap-aware withholds [15, 40); snapshot + replay asks at 15 ms and
    // installs at 27 ms; naive stays latent and reports the detection without acting on it.
    {
        Scenario s = scenario({{FaultType::drop, 6}}, 0, ms(40));
        CHECK(run(s, Policy::gap_aware).gaps.at(0).outcome == GapOutcome::undetected_at_end);
        s.heartbeat_interval = ms(5);
        const RunResult raw = run_replay(tape(), s, Policy::gap_aware);
        std::size_t beats = 0;
        for (const TraceRow& r : raw.trace) beats += r.cls == EventClass::heartbeat;
        CHECK(beats == 7);
        const Summary g = run(s, Policy::gap_aware);
        CHECK(g.correct_ns == ms(15) && g.withheld_ns == ms(25) && g.latent_ns == 0 && g.wrong_ns == 0);
        CHECK(g.gaps.at(0).detected == ms(15) && g.gaps[0].outcome == GapOutcome::unresolved_at_end);
        const Summary r = run(s, Policy::snapshot_replay);
        CHECK(r.withheld_ns == ms(12) && r.correct_ns == ms(28) && r.reconstruction_checks == 1);
        CHECK(r.gaps.at(0).trusted == ms(27) && r.gaps[0].outcome == GapOutcome::resolved);
        const Summary n = run(s, Policy::naive);
        CHECK(n.latent_ns == ms(25) && n.gaps.at(0).detected == ms(15) && n.gaps[0].outcome == GapOutcome::not_acted_on);
    }
    // Lost cancel with heartbeats: the 10 ms heartbeat is processed right after the 10 ms source event,
    // so the loss is detected at the same instant and there is no wrong time at all.
    {
        Scenario s = lost_cancel;
        s.heartbeat_interval = ms(5);
        const Summary m = run(s, Policy::snapshot_replay);
        CHECK(m.wrong_ns == 0 && m.withheld_ns == ms(12) && m.correct_ns == ms(28) && !m.first_wrong);
        CHECK(m.gaps.at(0).detected == ms(10) && m.gaps[0].trusted == ms(22) && !m.gaps[0].wrong);
    }
    // No faults, 1 ms latency: heartbeat k arrives after the deliveries with the same timestamp, so it
    // never withholds and the results equal the no-heartbeat control.
    for (Policy p : {Policy::naive, Policy::gap_aware, Policy::snapshot_replay}) {
        Scenario s = scenario({}, ms(1), ms(40));
        s.heartbeat_interval = ms(5);
        const Summary m = run(s, p);
        CHECK(m.wrong_ns == ms(4) && m.latent_ns == ms(2) && m.withheld_ns == 0 && m.gaps.empty());
    }
    std::cout << "PASS: replay intervals, three moments per loss, latent divergence, controls, observation end, determinism\n";
} catch (const std::exception& e) {std::cerr << "FAIL: " << e.what() << '\n'; return 1;}
