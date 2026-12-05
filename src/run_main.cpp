#include "build_info.hpp"
#include "export.hpp"
#include "input.hpp"
#include "replay.hpp"
#include "scenario.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>

using namespace ravel;

namespace {
void write_file(const std::filesystem::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    if (!out || !(out << text)) throw std::runtime_error("cannot write " + path.string());
}
}

// ravel-run <scenario.json> <output_dir> <git_commit>
// Paths inside the scenario are relative to the current directory (run from the repository root).
// The input is timed commands or, for a schema 2 scenario with "format": "event_tape", a recorded tape.
// Writes <output_dir>/<scenario>/<policy>/{trace.csv, deliveries.csv, summary.json, manifest.json}.
int main(int argc, char** argv) try {
    if (argc != 4) throw std::invalid_argument("usage: ravel-run <scenario.json> <output_dir> <git_commit>");
    const std::string scenario_file = argv[1];
    const std::string scenario_text = read_file(scenario_file);
    const ScenarioFile file = parse_scenario_file(scenario_text);
    const Scenario& parsed = file.scenario;
    const std::string input = read_file(parsed.input_path);
    if (fnv1a64(input) != parsed.input_fnv1a64)
        throw std::runtime_error("input " + parsed.input_path + " has fnv1a64 " + hex64(fnv1a64(input)) +
                                 ", scenario expects " + hex64(parsed.input_fnv1a64));
    const std::vector<Event> tape =
        file.input_format == InputFormat::event_tape ? parse_event_tape(input) : parse_commands(input);
    const Scenario sc = expand_fault_rules(tape, parsed);
    Scenario control_sc = sc;
    control_sc.faults.clear();
    const BuildInfo build{argv[3], build::compiler, build::build_type, build::flags};

    // The delivery schedule is built once, before any consumer runs, so every policy receives
    // the identical schedule (its hash is recorded in each manifest).
    const std::vector<Delivery> schedule = build_deliveries(tape, sc);
    const std::vector<Delivery> control_schedule = build_deliveries(tape, control_sc);
    for (Policy policy : sc.policies) {
        const RunResult run = run_replay(tape, schedule, sc, policy);
        const RunResult control = run_replay(tape, control_schedule, control_sc, policy);
        const std::filesystem::path dir = std::filesystem::path(argv[2]) / sc.name / to_string(policy);
        std::filesystem::create_directories(dir);
        const std::string deliveries = deliveries_csv(run.deliveries);
        write_file(dir / "trace.csv", trace_csv(run.trace));
        write_file(dir / "deliveries.csv", deliveries);
        write_file(dir / "summary.json", summary_json(sc, run.summary, control.summary, file.input_format));
        write_file(dir / "manifest.json", manifest_json(build, scenario_file, fnv1a64(scenario_text),
                                                        sc.input_fnv1a64, fnv1a64(deliveries)));
        std::cout << dir.string() << '\n';
    }
} catch (const std::exception& e) {std::cerr << "ravel-run: " << e.what() << '\n'; return 1;}
