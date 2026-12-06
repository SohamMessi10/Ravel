#include "bench.hpp"
#include "build_info.hpp"
#include "export.hpp"
#include "input.hpp"
#include "replay.hpp"
#include "scenario.hpp"
#include <nlohmann/json.hpp>
#include <sys/resource.h>
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

using namespace ravel;
using Clock = std::chrono::steady_clock;  // monotonic, constant tick (cppreference)

namespace {
std::int64_t ns_between(Clock::time_point start, Clock::time_point stop) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count();
}

// Peak resident set size of this process so far, in bytes; -1 where the unit is not verified.
std::int64_t max_rss_bytes() {
#ifdef __APPLE__
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) != 0) throw std::runtime_error("getrusage failed");
    return usage.ru_maxrss;  // bytes on macOS (getrusage(2))
#else
    return -1;
#endif
}

std::uint64_t positive(const char* text, const char* what) {
    const std::string_view s(text);
    std::uint64_t value = 0;
    const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), value);
    if (ec != std::errc{} || end != s.data() + s.size() || value == 0)
        throw std::invalid_argument(std::string(what) + " must be a positive integer");
    return value;
}

void write_file(const std::filesystem::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    if (!out || !(out << text)) throw std::runtime_error("cannot write " + path.string());
}

// One workload: a warm-up repetition (rep 0), then the measured ones. Each call of once() does its
// own untimed setup and returns the nanoseconds of its timed region.
struct Workload {
    std::string name;
    std::uint64_t events = 0;            // events applied per repetition
    std::vector<std::int64_t> elapsed;   // rep 0 (warm-up) first
    std::int64_t max_rss_after = -1;
};

Workload measure(const std::string& name, std::uint64_t events, std::uint64_t reps,
                 const std::function<std::int64_t()>& once) {
    std::cerr << "ravel-bench: " << name << ", 1 warm-up + " << reps << " repetitions\n";
    Workload w{name, events, {}, -1};
    for (std::uint64_t r = 0; r <= reps; ++r) w.elapsed.push_back(once());
    w.max_rss_after = max_rss_bytes();
    return w;
}

nlohmann::json distribution_json(const Distribution& d) {
    return {{"samples", d.samples}, {"min", d.min}, {"p50", d.p50}, {"p90", d.p90},
            {"p99", d.p99},         {"p99_9", d.p999}, {"max", d.max}};
}

nlohmann::json rss_json(std::int64_t bytes) { return bytes < 0 ? nlohmann::json(nullptr) : nlohmann::json(bytes); }
}

// ravel-bench <scenario.json> <repetitions> <replay_repetitions> <output_dir> <git_commit>
// Times the scenario's input tape: whole-tape book application, per-event application latency
// (and the timer's own overhead), snapshot installation with and without buffered catch-up, and
// run_replay for each of the scenario's policies. Every repetition checks its result and the
// program exits 1 on any mismatch. Writes repetitions.csv (every repetition, warm-ups marked) and
// bench.json (build, workload sizes, summaries, latency distributions, peak memory).
int main(int argc, char** argv) try {
    if (argc != 6)
        throw std::invalid_argument(
            "usage: ravel-bench <scenario.json> <repetitions> <replay_repetitions> <output_dir> <git_commit>");
    const std::string scenario_file = argv[1];
    const std::uint64_t reps = positive(argv[2], "repetitions");
    const std::uint64_t replay_reps = positive(argv[3], "replay_repetitions");
    const std::filesystem::path out_dir = argv[4];

    const ScenarioFile file = parse_scenario_file(read_file(scenario_file));
    const std::string input = read_file(file.scenario.input_path);
    if (fnv1a64(input) != file.scenario.input_fnv1a64)
        throw std::runtime_error("input " + file.scenario.input_path + " has fnv1a64 " + hex64(fnv1a64(input)) +
                                 ", scenario expects " + hex64(file.scenario.input_fnv1a64));
    const std::vector<Event> tape =
        file.input_format == InputFormat::event_tape ? parse_event_tape(input) : parse_commands(input);
    if (tape.size() < 2) throw std::invalid_argument("the tape needs at least 2 events");
    const Scenario sc = expand_fault_rules(tape, file.scenario);
    const std::uint64_t n = tape.size();

    // Reference result, built through the receiver rather than the timed loops below.
    Receiver in_order(1);
    for (const Event& e : tape) in_order.receive(e);
    const std::uint64_t final_fingerprint = book_fingerprint(in_order.book);

    std::vector<Workload> workloads;

    workloads.push_back(measure("book_apply", n, reps, [&] {
        Book book;
        const auto start = Clock::now();
        for (std::size_t i = 0; i < tape.size(); ++i) book.apply(tape[i]);
        const auto stop = Clock::now();
        if (book_fingerprint(book) != final_fingerprint) throw std::runtime_error("book_apply: final book differs");
        return ns_between(start, stop);
    }));

    // Per-event latency: two clock reads around each apply. The timer's own cost is measured the
    // same way (two reads with nothing between) and reported, not subtracted. Warm-up pass excluded.
    std::vector<std::int64_t> per_event, overhead;
    per_event.reserve(n * reps);
    overhead.reserve(n * reps);
    std::cerr << "ravel-bench: apply_latency, 1 warm-up + " << reps << " passes\n";
    for (std::uint64_t r = 0; r <= reps; ++r) {
        Book book;
        for (const Event& e : tape) {
            const auto before = Clock::now();
            book.apply(e);
            const auto after = Clock::now();
            if (r) per_event.push_back(ns_between(before, after));
        }
        if (book_fingerprint(book) != final_fingerprint) throw std::runtime_error("apply_latency: final book differs");
        for (std::uint64_t i = 0; r && i < n; ++i) {
            const auto first = Clock::now();
            const auto second = Clock::now();
            overhead.push_back(ns_between(first, second));
        }
    }
    const Distribution apply_latency = distribution(std::move(per_event));
    const Distribution timer_overhead = distribution(std::move(overhead));

    // Snapshot installation: a receiver that has seen nothing installs the book after the first k
    // events, then catches up on the m events it buffered after them (m = 0 measures installation alone).
    const std::size_t k = n / 2;
    Book at_k;
    for (std::size_t i = 0; i < k; ++i) at_k.apply(tape[i]);
    auto restore = [&](std::size_t m) {
        Book expected = at_k;
        for (std::size_t i = k; i < k + m; ++i) expected.apply(tape[i]);
        const std::uint64_t expected_fingerprint = book_fingerprint(expected);
        return [&, m, expected_fingerprint] {
            Receiver r(sc.buffer_capacity);
            for (std::size_t i = k; i < k + m; ++i)
                if (r.receive(tape[i]) != Receipt::buffered) throw std::logic_error("snapshot setup: not buffered");
            const Snapshot snap{k, at_k};
            const auto start = Clock::now();
            const bool installed = r.restore(snap);
            const auto stop = Clock::now();
            if (!installed || r.applied != k + m || book_fingerprint(r.book) != expected_fingerprint)
                throw std::runtime_error("snapshot: wrong book after installation");
            return ns_between(start, stop);
        };
    };
    const std::size_t m = std::min<std::size_t>(sc.buffer_capacity, n - k);
    workloads.push_back(measure("snapshot_install", 0, reps, restore(0)));
    workloads.push_back(measure("snapshot_install_catchup", m, reps, restore(m)));

    // The full replay of each policy on the scenario's shared delivery schedule. Every repetition
    // must pass its reconstruction checks and give the same summary as the first.
    const std::vector<Delivery> schedule = build_deliveries(tape, sc);
    for (const Policy policy : sc.policies) {
        std::optional<Summary> first;
        workloads.push_back(measure(std::string("replay_") + to_string(policy), n, replay_reps, [&] {
            const auto start = Clock::now();
            const RunResult run = run_replay(tape, schedule, sc, policy);
            const auto stop = Clock::now();
            if (run.summary.reconstruction_failures) throw std::runtime_error("replay: a reconstruction check failed");
            if (!first) first = run.summary;
            else if (!(run.summary == *first)) throw std::runtime_error("replay: summary differs between repetitions");
            return ns_between(start, stop);
        }));
    }

    std::filesystem::create_directories(out_dir);
    std::string csv = "workload,rep,warmup,events,elapsed_ns\n";
    nlohmann::json summaries = nlohmann::json::object();
    for (const Workload& w : workloads) {
        for (std::size_t r = 0; r < w.elapsed.size(); ++r)
            csv += w.name + ',' + std::to_string(r) + ',' + (r ? "0" : "1") + ',' + std::to_string(w.events) + ',' +
                   std::to_string(w.elapsed[r]) + '\n';
        const Distribution d = distribution(std::vector<std::int64_t>(w.elapsed.begin() + 1, w.elapsed.end()));
        nlohmann::json s = {{"events", w.events},       {"repetitions", d.samples}, {"min_ns", d.min},
                            {"median_ns", d.p50},       {"max_ns", d.max},          {"warmup_ns", w.elapsed[0]},
                            {"max_rss_bytes_after", rss_json(w.max_rss_after)}};
        s["events_per_second_at_median"] =
            w.events && d.p50 > 0 ? nlohmann::json(w.events * 1'000'000'000 / static_cast<std::uint64_t>(d.p50))
                                  : nlohmann::json(nullptr);
        summaries[w.name] = s;
    }
    const nlohmann::json bench = {
        {"build", {{"git_commit", argv[5]}, {"compiler", build::compiler}, {"build_type", build::build_type},
                   {"flags", build::flags}}},
        {"scenario", sc.name},
        {"scenario_file", scenario_file},
        {"input_fnv1a64", hex64(sc.input_fnv1a64)},
        {"events", n},
        {"snapshot", {{"installed_after_seq", k}, {"buffered_events", m}, {"buffer_capacity", sc.buffer_capacity}}},
        {"faults_after_expansion", sc.faults.size()},
        {"workloads", summaries},
        {"latency", {{"book_apply_per_event_ns", distribution_json(apply_latency)},
                     {"timer_overhead_ns", distribution_json(timer_overhead)}}},
        {"units", {{"time", "ns"}, {"memory", "bytes"}}},
        {"notes", {"max_rss_bytes_after is the process's peak resident set so far (getrusage), so it never decreases "
                   "from one workload to the next",
                   "per-event latencies include one timer read; timer_overhead_ns is that cost, not subtracted",
                   "median and percentiles are nearest-rank values over the measured repetitions; warm-ups excluded"}}};
    write_file(out_dir / "repetitions.csv", csv);
    write_file(out_dir / "bench.json", bench.dump(2) + '\n');
    for (const Workload& w : workloads)
        std::cout << w.name << ": median " << summaries[w.name]["median_ns"].get<std::int64_t>() << " ns over "
                  << w.elapsed.size() - 1 << " repetitions\n";
    std::cout << "apply latency per event: p50 " << apply_latency.p50 << " ns, p99 " << apply_latency.p99
              << " ns, p99.9 " << apply_latency.p999 << " ns; timer overhead p50 " << timer_overhead.p50 << " ns\n";
} catch (const std::exception& e) {std::cerr << "ravel-bench: " << e.what() << '\n'; return 1;}
