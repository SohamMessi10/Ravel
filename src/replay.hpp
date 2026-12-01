#pragma once
#include "engine.hpp"
#include "scenario.hpp"
#include "scheduler.hpp"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ravel {
// Publication status and the four exclusive states of docs/SEMANTICS.md sections 4 and 5.
enum class Status { publishing, one_sided, withheld };
enum class State { correct, latent, wrong, withheld };

// One feed arrival. Dropped events have no delivery.
struct Delivery {
    Seq seq;
    std::uint32_t occurrence;
    Time time;
    bool operator==(const Delivery&) const = default;
};

// One row per processed scheduled item, in scheduler order. The row's state holds from
// its time until the next row's time (or the observation end).
struct TraceRow {
    Time time;
    EventClass cls;
    Seq seq;
    std::uint32_t occurrence;
    Seq source_seq;                     // highest sequence applied to the reference
    std::optional<Price> ref_bid, ref_ask;
    Status status;
    std::optional<Price> bid, ask;      // published values; empty while withheld
    Seq applied, observed;
    State state;
    std::string action;
    bool operator==(const TraceRow&) const = default;
};

// no_gap: a late sequence arrived before any later one, so nothing was ever missing.
enum class GapOutcome { resolved, undetected_at_end, unresolved_at_end, not_acted_on, no_gap };

// The three moments for one sequence a fault dropped or delayed (docs/SEMANTICS.md section 7).
struct GapReport {
    Seq seq;
    Time source_time;
    std::optional<Time> wrong, detected, trusted;
    bool lost;  // true if the sequence never arrived
    GapOutcome outcome;
    bool operator==(const GapReport&) const = default;
};

struct Summary {
    Policy policy;
    Time observation_end;
    Time correct_ns = 0, latent_ns = 0, wrong_ns = 0, withheld_ns = 0;
    Time publishing_ns = 0, one_sided_ns = 0;
    std::optional<Time> first_wrong;
    Price max_spread_error_ticks = 0;
    std::int64_t spread_error_tick_ns = 0;
    Time spread_defined_mismatch_ns = 0; // exactly one of consumer and reference spread is defined
    std::vector<GapReport> gaps;
    std::uint64_t reconstruction_checks = 0, reconstruction_failures = 0, unprocessed_items = 0;
    std::uint64_t rejected_mutations = 0; // naive only: delivered events its book could not apply
    std::uint64_t stale_snapshots = 0;    // snapshots older than the applied sequence, ignored
    std::uint64_t buffer_overflows = 0;   // out-of-order deliveries dropped because the buffer was full
    std::uint64_t retransmit_requests = 0; // retransmit only: sequences requested (one per request)
    bool operator==(const Summary&) const = default;
};

struct RunResult {
    std::vector<Delivery> deliveries;
    std::vector<TraceRow> trace;
    Summary summary;
};

// Expands the seeded fault rules into explicit faults and returns the scenario with no rules left.
// SplitMix64(seed) draws once per (sequence, rule), sequences ascending and rules in file order, so the
// draws never depend on earlier outcomes. A hit is skipped when its sequence (or, for a reorder, either
// sequence of the pair) is already claimed, when a reorder has no next sequence, or when the next
// sequence's source time is not later.
Scenario expand_fault_rules(const std::vector<Event>& tape, Scenario scenario);

// The explicit delivery schedule, in arrival order: source time + transit latency, then the faults
// applied (drop, burst_drop, delay, duplicate, reorder). Built once, before any consumer runs.
std::vector<Delivery> build_deliveries(const std::vector<Event>& tape, const Scenario& scenario);

// Replays the tape against one policy using the given schedule, so every policy can receive the
// identical schedule. Heartbeats (scenario.heartbeat_interval > 0) are generated
// from the tape. The retransmit policy needs scenario.retransmit_delay >= 1.
RunResult run_replay(const std::vector<Event>& tape, const std::vector<Delivery>& schedule,
                     const Scenario& scenario, Policy policy);
// Convenience: builds the schedule from the scenario first.
RunResult run_replay(const std::vector<Event>& tape, const Scenario& scenario, Policy policy);
}
