#include "../src/input.hpp"
#include "../src/replay.hpp"
#include "../src/scenario.hpp"
#include "check.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
using namespace ravel;

// Milestone 4.4b: a recorded event tape replayed with simulated delivery. scenarios/itch_fixture_lost_add.json
// drops seq 2 (add of ref 2, 200 @ 9.99, below the 10.00 best bid) from the fixture's extracted tape, with
// zero transit latency, a 1 us retransmit delay and a 2 us snapshot delay. Expected values worked out by hand
// (docs/ITCH.md); t(k) is the fixture's time for message k. argv[1] is the repository root.
namespace {
constexpr Time t0 = 34'200'000'000'000;
constexpr Time t(Time k) { return t0 + 4096 * k; }
}

int main(int argc, char** argv) try {
    if (argc != 2) throw std::invalid_argument("usage: recorded-replay-test <repo_root>");
    const std::string root = argv[1];
    const ScenarioFile file = parse_scenario_file(read_file(root + "/scenarios/itch_fixture_lost_add.json"));
    CHECK(file.input_format == InputFormat::event_tape);
    const std::string input = read_file(root + "/" + file.scenario.input_path);
    CHECK(fnv1a64(input) == file.scenario.input_fnv1a64);
    const std::vector<Event> tape = parse_event_tape(input);
    CHECK(tape.size() == 15);
    const Scenario sc = expand_fault_rules(tape, file.scenario);
    Scenario control_sc = sc;
    control_sc.faults.clear();
    const Time end = sc.observation_end;
    CHECK(end == t0 + 1'000'000 && sc.policies.size() == 4);

    for (const Policy p : sc.policies) {
        // The no-fault control is correct for the whole window under every policy.
        const Summary c = run_replay(tape, control_sc, p).summary;
        CHECK(c.correct_ns == end && c.gaps.empty() && c.reconstruction_failures == 0);

        // The lost add never changes the best bid or ask, so no policy is ever visibly wrong. Seq 3 arrives
        // at t(3) and reveals the gap.
        const Summary s = run_replay(tape, sc, p).summary;
        CHECK(s.wrong_ns == 0 && s.reconstruction_failures == 0 && s.gaps.size() == 1);
        CHECK(s.correct_ns + s.latent_ns + s.withheld_ns == end);
        const GapReport& g = s.gaps[0];
        CHECK(g.seq == 2 && g.source_time == t(2) && g.lost && g.detected == t(3));
        switch (p) {
        case Policy::naive:
            // Latent from t(2) until seq 9 cancels ref 2 at t(10); that cancel is rejected by the naive book.
            CHECK(s.latent_ns == t(10) - t(2) && s.withheld_ns == 0 && s.rejected_mutations == 1);
            CHECK(g.outcome == GapOutcome::not_acted_on && !g.trusted);
            break;
        case Policy::gap_aware:
            // Latent [t(2), t(3)), then withheld to the end: nothing ever repairs the gap.
            CHECK(s.latent_ns == 4096 && s.withheld_ns == end - t(3));
            CHECK(g.outcome == GapOutcome::unresolved_at_end && !g.trusted);
            break;
        case Policy::retransmit:
            // Seq 2 is requested at t(3) and arrives 1 us later; seq 3 then drains from the buffer.
            CHECK(s.latent_ns == 4096 && s.withheld_ns == 1000 && s.retransmit_requests == 1);
            CHECK(g.outcome == GapOutcome::resolved && g.trusted == t(3) + 1000 && s.reconstruction_checks >= 1);
            break;
        case Policy::snapshot_replay:
            // The snapshot taken at t(3) holds seqs 1 to 3 and is installed 2 us later.
            CHECK(s.latent_ns == 4096 && s.withheld_ns == 2000 && s.stale_snapshots == 0);
            CHECK(g.outcome == GapOutcome::resolved && g.trusted == t(3) + 2000 && s.reconstruction_checks >= 1);
            break;
        }
    }
    std::cout << "PASS: recorded event tape replayed with simulated delivery (lost add under four policies, "
                 "hand-worked latent and withheld times, controls correct)\n";
} catch (const std::exception& e) {std::cerr << "FAIL: " << e.what() << '\n'; return 1;}
