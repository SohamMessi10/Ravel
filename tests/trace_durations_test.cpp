#include "../src/input.hpp"
#include "../src/replay.hpp"
#include "../src/scenario.hpp"
#include "check.hpp"
#include <algorithm>
#include <iostream>
#include <map>
using namespace ravel;

namespace {
// The viewer's counters (viewer/viewer.js) add up durations from trace rows alone: from time 0 the consumer
// is CORRECT and ONE_SIDED (both books empty), and each row's state and status hold until the next row's
// time, the last until the observation end. This is the same rule in C++, so the test shows that the trace
// alone reproduces summary.json, which the page relies on.
struct Totals {
    std::map<State, Time> state;
    std::map<Status, Time> status;
};
Totals durations_from_trace(const std::vector<TraceRow>& rows, Time end) {
    Totals t;
    Time at = 0;
    State st = State::correct;
    Status pub = Status::one_sided;
    for (const TraceRow& r : rows) {
        const Time until = std::min(r.time, end);
        if (until > at) {
            t.state[st] += until - at;
            t.status[pub] += until - at;
            at = until;
        }
        st = r.state;
        pub = r.status;
    }
    if (end > at) {
        t.state[st] += end - at;
        t.status[pub] += end - at;
    }
    return t;
}
}

// argv[1] is the repository root.
int main(int argc, char** argv) try {
    if (argc != 2) throw std::invalid_argument("usage: trace-durations-test <repo_root>");
    const std::string root = argv[1];
    int checked = 0;
    for (const char* name : {"canonical_lost_cancel", "harmless_duplicate", "self_healing_reorder",
                             "lost_deep_update", "undetectable_final_loss"}) {
        const Scenario parsed = load_scenario(root + "/scenarios/" + name + ".json");
        const std::vector<Event> tape = parse_commands(read_file(root + "/" + parsed.input_path));
        const Scenario sc = expand_fault_rules(tape, parsed);
        for (Policy p : sc.policies) {
            const RunResult run = run_replay(tape, sc, p);
            const Summary& m = run.summary;
            const Totals t = durations_from_trace(run.trace, m.observation_end);
            const auto get = [](const auto& map, auto key) { const auto it = map.find(key); return it == map.end() ? Time{0} : it->second; };
            CHECK(get(t.state, State::correct) == m.correct_ns);
            CHECK(get(t.state, State::latent) == m.latent_ns);
            CHECK(get(t.state, State::wrong) == m.wrong_ns);
            CHECK(get(t.state, State::withheld) == m.withheld_ns);
            CHECK(get(t.status, Status::publishing) == m.publishing_ns);
            CHECK(get(t.status, Status::one_sided) == m.one_sided_ns);
            CHECK(get(t.status, Status::withheld) == m.withheld_ns);
            ++checked;
        }
    }
    CHECK(checked == 16);
    std::cout << "PASS trace durations: " << checked << " runs, trace-derived durations equal summary.json\n";
} catch (const std::exception& e) {std::cerr << "FAIL " << e.what() << '\n'; return 1;}
