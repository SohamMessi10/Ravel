#pragma once
#include "engine.hpp"
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace ravel {
// Any problem with a scenario file: malformed JSON, unknown or missing key, wrong type or bad value.
struct ScenarioError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// JSON forms (all keys required):
//   {"type": "drop", "seq": N}
//   {"type": "burst_drop", "first_seq": N, "count": K}       drops N .. N+K-1
//   {"type": "delay", "seq": N, "extra_ns": D}               arrives D later (D >= 1)
//   {"type": "duplicate", "seq": N, "extra_ns": D}           a second copy arrives D after the first
//   {"type": "reorder", "seq": N}                            N and N+1 swap delivery times
enum class FaultType { drop, burst_drop, delay, duplicate, reorder };
struct Fault {
    FaultType type;
    Seq seq;          // first affected sequence
    Seq count = 1;    // burst_drop only
    Time extra = 0;   // delay and duplicate only
    bool operator==(const Fault&) const = default;
};

// A seeded fault rule, written in the same "faults" array:
//   {"type": "seeded", "fault": "drop"|"delay"|"duplicate"|"reorder", "per_million": P, "extra_ns": D}
// Each sequence is hit with probability P / 1,000,000 (1 <= P <= 1,000,000). extra_ns follows the
// fault's own rule (delay >= 1, duplicate >= 0) and must be 0 for drop and reorder.
// Rules are expanded into explicit faults before the schedule is built (expand_fault_rules).
struct FaultRule {
    FaultType type;
    std::uint64_t per_million;
    Time extra = 0;
    bool operator==(const FaultRule&) const = default;
};

enum class Policy { naive, gap_aware, retransmit, snapshot_replay };

// Schema version 1. Every field is required; times are integer nanoseconds.
struct Scenario {
    std::string name;            // [a-z0-9_-]+, used as the runs/<name>/ directory
    std::string input_path;      // source input, relative to the repository root
    std::uint64_t input_fnv1a64; // FNV-1a 64-bit hash of the input file (written as 16 lowercase hex digits)
    std::uint64_t seed;
    Time transit_latency;
    std::vector<Fault> faults;
    std::vector<Policy> policies;
    Time retransmit_delay;
    Time snapshot_delay;
    std::size_t buffer_capacity;
    Time heartbeat_interval;     // 0 = no heartbeat
    Time observation_end;
    std::vector<FaultRule> fault_rules; // seeded rules, in file order (draw order depends on it)
};

// How the input file is read. Schema version 2 requires "input": {..., "format": "commands" | "event_tape"};
// version 1 has no format key and its input is always timed commands.
//   commands    timed synthetic commands through the matcher (parse_commands)
//   event_tape  a recorded event tape used as given (parse_event_tape)
enum class InputFormat { commands, event_tape };
struct ScenarioFile {
    Scenario scenario;
    InputFormat input_format;
};

// Strict parse: unknown keys, missing keys, wrong types and out-of-range values throw ScenarioError.
ScenarioFile parse_scenario_file(std::string_view json_text);
Scenario parse_scenario(std::string_view json_text);  // parse_scenario_file(...).scenario
Scenario load_scenario(const std::string& path);
}
