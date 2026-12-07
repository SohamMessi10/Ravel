#include "viewer_data.hpp"
#include "export.hpp"
#include "input.hpp"
#include "replay.hpp"
#include "scenario.hpp"
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace ravel {
namespace {
nlohmann::json scenario_entry(const ViewerSource& source, const std::vector<Time>& delays, const BuildInfo& build) {
    const ScenarioFile file = parse_scenario_file(source.scenario_text);
    const Scenario& parsed = file.scenario;
    if (fnv1a64(source.input_text) != parsed.input_fnv1a64)
        throw std::runtime_error("input of " + source.scenario_file + " has fnv1a64 " +
                                 hex64(fnv1a64(source.input_text)) + ", scenario expects " +
                                 hex64(parsed.input_fnv1a64));
    const std::vector<Event> tape = file.input_format == InputFormat::event_tape ? parse_event_tape(source.input_text)
                                                                                 : parse_commands(source.input_text);
    const Scenario expanded = expand_fault_rules(tape, parsed);

    nlohmann::json runs = nlohmann::json::array();
    for (Time delay : delays) {
        Scenario sc = expanded;
        sc.snapshot_delay = delay;
        Scenario control_sc = sc;
        control_sc.faults.clear();
        const std::vector<Delivery> schedule = build_deliveries(tape, sc);
        const std::vector<Delivery> control_schedule = build_deliveries(tape, control_sc);
        nlohmann::json policies = nlohmann::json::object();
        for (Policy policy : sc.policies) {
            const RunResult run = run_replay(tape, schedule, sc, policy);
            const RunResult control = run_replay(tape, control_schedule, control_sc, policy);
            policies[to_string(policy)] = {
                {"trace_csv", trace_csv(run.trace)},
                {"deliveries_csv", deliveries_csv(run.deliveries)},
                {"summary_json", summary_json(sc, run.summary, control.summary, file.input_format)},
            };
        }
        runs.push_back({{"snapshot_delay_ns", delay}, {"policies", policies}});
    }
    // As ravel-run writes it: the expanded scenario's schedule, hashed as deliveries.csv text.
    const std::string deliveries = deliveries_csv(build_deliveries(tape, expanded));
    const std::string manifest = manifest_json(build, source.scenario_file, fnv1a64(source.scenario_text),
                                               expanded.input_fnv1a64, fnv1a64(deliveries));
    return {
        {"name", parsed.name},
        {"manifest_json", manifest},
        {"scenario_file", source.scenario_file},
        {"scenario_fnv1a64", hex64(fnv1a64(source.scenario_text))},
        {"input_path", parsed.input_path},
        {"input_fnv1a64", hex64(parsed.input_fnv1a64)},
        {"scenario_snapshot_delay_ns", parsed.snapshot_delay},
        {"runs", runs},
    };
}
}

std::string viewer_data_json(const std::vector<ViewerSource>& sources, const std::vector<Time>& snapshot_delays,
                             const BuildInfo& build) {
    if (sources.empty()) throw std::invalid_argument("viewer data needs at least one scenario");
    if (snapshot_delays.empty()) throw std::invalid_argument("viewer data needs at least one snapshot delay");
    for (std::size_t i = 0; i < snapshot_delays.size(); ++i) {
        if (snapshot_delays[i] < 1) throw std::invalid_argument("snapshot delays must be at least 1 ns");
        if (i > 0 && snapshot_delays[i] <= snapshot_delays[i - 1])
            throw std::invalid_argument("snapshot delays must be strictly increasing");
    }
    nlohmann::json scenarios = nlohmann::json::array();
    for (const ViewerSource& source : sources) scenarios.push_back(scenario_entry(source, snapshot_delays, build));
    const nlohmann::json data = {
        {"format", "ravel-viewer-data"},
        {"version", 1},
        {"git_commit", build.git_commit},
        {"units", {{"time", "ns"}, {"price", "ticks"}}},
        {"scenarios", scenarios},
    };
    return data.dump() + "\n";
}

std::vector<Time> snapshot_delay_sweep(Time first, Time last, Time step) {
    if (first < 1 || step < 1 || last < first)
        throw std::invalid_argument("snapshot delay sweep needs first >= 1, step >= 1 and last >= first");
    std::vector<Time> delays;
    for (Time d = first; d <= last; d += step) {
        delays.push_back(d);
        if (last - d < step) break;
    }
    return delays;
}
}
