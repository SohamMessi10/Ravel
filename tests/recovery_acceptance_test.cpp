#include "../src/input.hpp"
#include "../src/replay.hpp"
#include "../src/scenario.hpp"
#include "check.hpp"
#include <iostream>
using namespace ravel;

// Milestone 3 acceptance (docs/BRIEF.md section 6): all four policies on the canonical input
// (E = 50 ms, snapshot delay 12 ms, retransmit delay 4 ms). For every run it checks the shared
// rules, then the hand-calculated outcome of each brief item: full book equality after repair,
// old snapshots, overlapping repairs, buffer overflow and gaps unresolved at the end.
// argv[1] is the repository root.
namespace {
constexpr Time ms = 1'000'000;
const Policy all[] = {Policy::naive, Policy::gap_aware, Policy::retransmit, Policy::snapshot_replay};

struct Fixture {
    Scenario base;
    std::vector<Event> tape;
};

// Rules that hold for every policy and fault: the states partition [0, E); every repair leaves the
// full book (every order, remaining quantity and FIFO position) equal to the reference; naive never
// withholds; and a repair policy whose gaps are all resolved ends CORRECT.
RunResult run(const Fixture& f, std::vector<Fault> faults, std::size_t capacity, Policy p) {
    Scenario sc = f.base;
    sc.faults = std::move(faults);
    sc.buffer_capacity = capacity;
    const RunResult r = run_replay(f.tape, sc, p);
    const Summary& m = r.summary;
    CHECK(m.correct_ns + m.latent_ns + m.wrong_ns + m.withheld_ns == 50 * ms);
    CHECK(m.publishing_ns + m.one_sided_ns + m.withheld_ns == 50 * ms);
    CHECK(m.reconstruction_failures == 0);
    if (p == Policy::naive) CHECK(m.withheld_ns == 0);
    bool all_resolved = true;
    for (const GapReport& g : m.gaps) {
        if (g.trusted) CHECK(g.detected && *g.trusted >= *g.detected);
        all_resolved = all_resolved && (g.outcome == GapOutcome::resolved || g.outcome == GapOutcome::no_gap);
    }
    if ((p == Policy::retransmit || p == Policy::snapshot_replay) && all_resolved) {
        CHECK(!r.trace.empty() && r.trace.back().state == State::correct);
        if (!m.gaps.empty() && m.gaps[0].outcome == GapOutcome::resolved) CHECK(m.reconstruction_checks >= 1);
    }
    return r;
}
}

int main(int argc, char** argv) try {
    if (argc != 2) throw std::invalid_argument("usage: recovery-acceptance-test <repo_root>");
    const std::string root = argv[1];
    Fixture f{load_scenario(root + "/scenarios/canonical_lost_cancel.json"), {}};
    const std::string input = read_file(root + "/" + f.base.input_path);
    CHECK(fnv1a64(input) == f.base.input_fnv1a64);
    f.tape = parse_commands(input);
    CHECK(f.tape.size() == 30 && f.base.retransmit_delay == 4 * ms && f.base.snapshot_delay == 12 * ms);
    const std::size_t big = 4096;

    // Every policy against every case below must satisfy the shared rules in run().
    const std::vector<std::pair<std::vector<Fault>, std::size_t>> cases = {
        {{{FaultType::drop, 6}}, big},
        {{{FaultType::delay, 6, 1, 5 * ms}}, big},
        {{{FaultType::drop, 2}, {FaultType::drop, 6}}, big},
        {{{FaultType::drop, 6}}, 2},
        {{{FaultType::drop, 28}}, big},
    };
    for (const auto& [faults, capacity] : cases)
        for (Policy p : all) run(f, faults, capacity, p);

    // Old repairs: sequence 6 is 5 ms late (arrives at 15 ms) and is detected at 13 ms. It heals
    // the gap at 15 ms, so the snapshot arriving at 25 ms is stale and ignored, and the retransmission
    // arriving at 17 ms is an ignored duplicate. Both withhold [13, 15).
    {
        const Summary s = run(f, {{FaultType::delay, 6, 1, 5 * ms}}, big, Policy::snapshot_replay).summary;
        CHECK(s.stale_snapshots == 1 && s.withheld_ns == 2 * ms && s.gaps.at(0).trusted == 15 * ms);
        const RunResult r = run(f, {{FaultType::delay, 6, 1, 5 * ms}}, big, Policy::retransmit);
        CHECK(r.summary.retransmit_requests == 1 && r.summary.withheld_ns == 2 * ms);
        bool duplicate = false;
        for (const TraceRow& row : r.trace)
            duplicate = duplicate || (row.time == 17 * ms && row.action == "retransmission_duplicate");
        CHECK(duplicate);
    }
    // Overlapping repairs: 2 (detected at 3 ms) and 6 (detected at 13 ms) both lost.
    // Snapshot + replay: the 3 ms snapshot (covers 1-3) arrives at 15 ms, 4 and 5 replay from the buffer,
    // 6 is still missing, so a second snapshot (covers 1-8) installs at 27 ms; both gaps trusted then.
    // Retransmit: 2 arrives at 7 ms and 6 at 17 ms, so each gap is trusted separately.
    {
        const std::vector<Fault> two = {{FaultType::drop, 2}, {FaultType::drop, 6}};
        const Summary s = run(f, two, big, Policy::snapshot_replay).summary;
        CHECK(s.gaps.size() == 2 && s.gaps[0].trusted == 27 * ms && s.gaps[1].trusted == 27 * ms);
        CHECK(s.gaps[1].detected == 13 * ms && s.reconstruction_checks == 1);
        const Summary t = run(f, two, big, Policy::retransmit).summary;
        CHECK(t.gaps[0].trusted == 7 * ms && t.gaps[1].trusted == 17 * ms && t.retransmit_requests == 2);
        CHECK(t.reconstruction_checks == 2);
    }
    // Buffer overflow, capacity 2, sequence 6 lost. Under continuous traffic each snapshot (25, 37 and
    // 49 ms) leaves newer overflowed sequences missing, so snapshot + replay never catches up: withheld
    // [13, 50), 18 overflows, and the fourth snapshot (due at 61 ms) is unprocessed. Retransmit requests
    // only what is missing (6, then the overflowed 9 and 10) and is trusted at 21 ms.
    {
        const Summary s = run(f, {{FaultType::drop, 6}}, 2, Policy::snapshot_replay).summary;
        CHECK(s.gaps.at(0).outcome == GapOutcome::unresolved_at_end && s.withheld_ns == 37 * ms);
        CHECK(s.buffer_overflows == 18 && s.unprocessed_items == 1);
        const Summary t = run(f, {{FaultType::drop, 6}}, 2, Policy::retransmit).summary;
        CHECK(t.gaps.at(0).trusted == 21 * ms && t.withheld_ns == 8 * ms);
        CHECK(t.buffer_overflows == 2 && t.retransmit_requests == 3);
    }
    // Unresolved at the end: sequence 28 (deep bid, 42 ms) is lost and revealed at 43 ms.
    // Retransmit repairs it at 47 ms; the snapshot would arrive at 55 ms, after E; gap-aware never repairs.
    {
        const std::vector<Fault> late = {{FaultType::drop, 28}};
        const Summary t = run(f, late, big, Policy::retransmit).summary;
        CHECK(t.gaps.at(0).trusted == 47 * ms && t.latent_ns == 1 * ms && t.withheld_ns == 4 * ms);
        const Summary s = run(f, late, big, Policy::snapshot_replay).summary;
        CHECK(s.gaps.at(0).outcome == GapOutcome::unresolved_at_end && s.withheld_ns == 7 * ms);
        CHECK(s.unprocessed_items == 1 && !s.gaps[0].trusted);
        CHECK(run(f, late, big, Policy::gap_aware).summary.gaps.at(0).outcome == GapOutcome::unresolved_at_end);
        CHECK(run(f, late, big, Policy::naive).summary.gaps.at(0).outcome == GapOutcome::not_acted_on);
    }
    std::cout << "PASS: milestone 3 acceptance (four policies; repair equality, old repairs, overlapping repairs, "
                 "overflow, unresolved at end)\n";
} catch (const std::exception& e) {std::cerr << "FAIL: " << e.what() << '\n'; return 1;}
