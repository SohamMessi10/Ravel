#include "../src/input.hpp"
#include "../src/replay.hpp"
#include "../src/scenario.hpp"
#include "check.hpp"
#include <iostream>
using namespace ravel;

// The five named scenarios from the brief (milestone 2), all on fixtures/canonical.txt with zero
// latency, a 12 ms snapshot delay and E = 50 ms. Expected values were calculated by hand from the
// input before the first run; docs/SCENARIOS.md explains each one. argv[1] is the repository root.
namespace {
constexpr Time ms = 1'000'000;

struct Loaded {
    Scenario sc;
    std::vector<Event> tape;
};

Loaded load(const std::string& root, const std::string& name) {
    const Scenario parsed = load_scenario(root + "/scenarios/" + name + ".json");
    CHECK(parsed.name == name && parsed.transit_latency == 0 && parsed.observation_end == 50 * ms);
    const std::string input = read_file(root + "/" + parsed.input_path);
    CHECK(fnv1a64(input) == parsed.input_fnv1a64);
    std::vector<Event> tape = parse_commands(input);
    CHECK(tape.size() == 30);
    return {expand_fault_rules(tape, parsed), std::move(tape)};
}

// Every run: the four states partition [0, E), every repair reconstructs exactly, and the
// no-fault control is correct throughout.
Summary run(const Loaded& l, Policy p) {
    const Summary m = run_replay(l.tape, l.sc, p).summary;
    CHECK(m.correct_ns + m.latent_ns + m.wrong_ns + m.withheld_ns == 50 * ms);
    CHECK(m.reconstruction_failures == 0);
    Scenario control = l.sc;
    control.faults.clear();
    CHECK(run_replay(l.tape, control, p).summary.correct_ns == 50 * ms);
    return m;
}
}

int main(int argc, char** argv) try {
    if (argc != 2) throw std::invalid_argument("usage: named-scenarios-test <repo_root>");
    const std::string root = argv[1];
    const Policy all[] = {Policy::naive, Policy::gap_aware, Policy::snapshot_replay};

    // 1. Harmless duplicate: a second copy of sequence 7 (deep bid 98, 13 ms) arrives at 15 ms.
    // Nothing is ever missing, so every policy is correct for all 50 ms and there is no gap.
    // Naive cannot add an order ID it already holds, so it skips and counts the copy.
    {
        const Loaded l = load(root, "harmless_duplicate");
        for (Policy p : all) {
            const Summary m = run(l, p);
            CHECK(m.correct_ns == 50 * ms && m.gaps.empty());
            CHECK(m.rejected_mutations == (p == Policy::naive ? 1u : 0u));
        }
    }
    // 2. Self-healing reordering: sequences 6 (cancel of the 100 bid, 10 ms) and 7 (deep bid, 13 ms)
    // swap delivery times. Sequence 7 arriving at 10 ms reveals 6 as missing; 6 arrives at 13 ms.
    // Gap-aware policies withhold [10, 13) and are then correct; snapshot + replay's snapshot (taken at
    // 10 ms, arriving at 22 ms) is stale by then and ignored. Naive keeps the 100 bid until 13 ms: wrong 3 ms.
    {
        const Loaded l = load(root, "self_healing_reorder");
        for (Policy p : {Policy::gap_aware, Policy::snapshot_replay}) {
            const Summary m = run(l, p);
            CHECK(m.withheld_ns == 3 * ms && m.correct_ns == 47 * ms && m.wrong_ns == 0 && m.latent_ns == 0);
            const GapReport& g = m.gaps.at(0);
            CHECK(m.gaps.size() == 1 && g.seq == 6 && !g.lost && g.detected == 10 * ms && g.trusted == 13 * ms);
            CHECK(g.outcome == GapOutcome::resolved);
            CHECK(m.stale_snapshots == (p == Policy::snapshot_replay ? 1u : 0u));
        }
        const Summary n = run(l, Policy::naive);
        CHECK(n.wrong_ns == 3 * ms && n.correct_ns == 47 * ms && n.first_wrong == 10 * ms);
        CHECK(n.gaps.at(0).detected == 10 * ms && n.gaps[0].outcome == GapOutcome::not_acted_on);
    }
    // 3. Lost best-bid cancel: the canonical scenario (docs/HAND_CHECK.md, fully checked in canonical_tests).
    {
        const Loaded l = load(root, "canonical_lost_cancel");
        const Summary s = run(l, Policy::snapshot_replay);
        CHECK(s.wrong_ns == 3 * ms && s.withheld_ns == 12 * ms && s.gaps.at(0).outcome == GapOutcome::resolved);
        CHECK(run(l, Policy::naive).wrong_ns == 40 * ms);
        CHECK(run(l, Policy::gap_aware).withheld_ns == 37 * ms);
    }
    // 4. Lost deep-book update: sequence 7 (bid 98 behind the best bid 99, 13 ms) is dropped.
    // The top of book never differs, so the loss is latent, never wrong. Sequence 8 reveals it at 15 ms.
    // Gap-aware: latent [13, 15), withheld [15, 50). Snapshot + replay: snapshot taken at 15 ms (covers
    // 1-8) installs at 27 ms with 9-13 replayed. Naive: latent from 13 ms to the end.
    {
        const Loaded l = load(root, "lost_deep_update");
        const Summary g = run(l, Policy::gap_aware);
        CHECK(g.correct_ns == 13 * ms && g.latent_ns == 2 * ms && g.withheld_ns == 35 * ms && g.wrong_ns == 0);
        CHECK(g.gaps.at(0).detected == 15 * ms && !g.gaps[0].wrong && g.gaps[0].outcome == GapOutcome::unresolved_at_end);
        const Summary s = run(l, Policy::snapshot_replay);
        CHECK(s.correct_ns == 36 * ms && s.latent_ns == 2 * ms && s.withheld_ns == 12 * ms && s.wrong_ns == 0);
        CHECK(s.gaps.at(0).trusted == 27 * ms && s.gaps[0].outcome == GapOutcome::resolved);
        const Summary n = run(l, Policy::naive);
        CHECK(n.correct_ns == 13 * ms && n.latent_ns == 37 * ms && n.wrong_ns == 0);
        CHECK(n.gaps.at(0).detected == 15 * ms && n.gaps[0].outcome == GapOutcome::not_acted_on);
    }
    // 5. Undetectable final loss: sequence 30 (ask 107 behind the best ask 103, 44 ms) is dropped and
    // nothing follows it (heartbeats off). Every policy is latent [44, 50) and the loss is never detected.
    {
        const Loaded l = load(root, "undetectable_final_loss");
        for (Policy p : all) {
            const Summary m = run(l, p);
            CHECK(m.correct_ns == 44 * ms && m.latent_ns == 6 * ms && m.wrong_ns == 0 && m.withheld_ns == 0);
            const GapReport& g = m.gaps.at(0);
            CHECK(g.seq == 30 && g.lost && !g.detected && !g.trusted && g.outcome == GapOutcome::undetected_at_end);
        }
    }
    std::cout << "PASS: five named scenarios (duplicate, self-healing reorder, lost best-bid cancel, lost deep update, "
                 "undetectable final loss)\n";
} catch (const std::exception& e) {std::cerr << "FAIL: " << e.what() << '\n'; return 1;}
