#include "../src/input.hpp"
#include "../src/viewer_data.hpp"
#include "check.hpp"
#include <iostream>
#include <nlohmann/json.hpp>
using namespace ravel;

namespace {
template <class F> bool throws_invalid(F f) {
    try {
        f();
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}
template <class F> bool throws_runtime(F f) {
    try {
        f();
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}
}

// The viewer's embedded data (docs/VIEWER.md). argv[1] is the repository root.
int main(int argc, char** argv) try {
    if (argc != 2) throw std::invalid_argument("usage: viewer-data-test <repo_root>");
    const std::string root = argv[1];
    constexpr Time ms = 1'000'000;
    const std::string file = "scenarios/canonical_lost_cancel.json";
    const ViewerSource canonical{file, read_file(root + "/" + file), read_file(root + "/fixtures/canonical.txt")};
    const BuildInfo build{"test", "TestCompiler 1.0", "Release", "-std=c++20"};
    const std::string text = viewer_data_json({canonical}, {4 * ms, 12 * ms, 20 * ms}, build);
    CHECK(text == viewer_data_json({canonical}, {4 * ms, 12 * ms, 20 * ms}, build));
    const nlohmann::json data = nlohmann::json::parse(text);
    CHECK(data.at("format") == "ravel-viewer-data" && data.at("version") == 1 && data.at("git_commit") == "test");
    CHECK(data.at("units").at("time") == "ns" && data.at("units").at("price") == "ticks");
    const nlohmann::json& s = data.at("scenarios").at(0);
    CHECK(data.at("scenarios").size() == 1);
    CHECK(s.at("name") == "canonical_lost_cancel" && s.at("scenario_file") == file);
    CHECK(s.at("scenario_fnv1a64") == hex64(fnv1a64(canonical.scenario_text)));
    CHECK(s.at("input_path") == "fixtures/canonical.txt" && s.at("input_fnv1a64") == "d0bf056e89659723");
    CHECK(s.at("scenario_snapshot_delay_ns") == 12 * ms);
    const nlohmann::json& runs = s.at("runs");
    CHECK(runs.size() == 3);
    CHECK(runs.at(0).at("snapshot_delay_ns") == 4 * ms && runs.at(2).at("snapshot_delay_ns") == 20 * ms);

    // At the scenario's own delay, every embedded file is byte-identical to the reviewed golden run.
    const nlohmann::json& at12 = runs.at(1);
    CHECK(at12.at("snapshot_delay_ns") == 12 * ms && at12.at("policies").size() == 4);
    for (const char* p : {"naive", "gap_aware", "retransmit", "snapshot_replay"}) {
        const std::string golden = root + "/fixtures/golden/canonical_lost_cancel/" + p + "/";
        const nlohmann::json& out = at12.at("policies").at(p);
        CHECK(out.at("trace_csv").get<std::string>() == read_file(golden + "trace.csv"));
        CHECK(out.at("deliveries_csv").get<std::string>() == read_file(golden + "deliveries.csv"));
        CHECK(out.at("summary_json").get<std::string>() == read_file(golden + "summary.json"));
    }

    // Hand calculation: detection is at 13 ms and the snapshot arrives `delay` later, when the consumer
    // installs it and drains its buffer. So snapshot + replay is wrong for 3 ms and withheld for exactly
    // the delay, trusted at 13 ms + delay. Naive never requests a snapshot, so its outputs do not change.
    for (const nlohmann::json& run : runs) {
        const Time delay = run.at("snapshot_delay_ns").get<Time>();
        const nlohmann::json& snap = run.at("policies").at("snapshot_replay");
        const nlohmann::json m = nlohmann::json::parse(snap.at("summary_json").get<std::string>()).at("run");
        CHECK(m.at("wrong_ns") == 3 * ms && m.at("withheld_ns") == delay);
        CHECK(m.at("correct_ns") == 50 * ms - 3 * ms - delay);
        CHECK(m.at("gaps").at(0).at("trusted_ns") == 13 * ms + delay);
        CHECK(snap.at("deliveries_csv") == at12.at("policies").at("snapshot_replay").at("deliveries_csv"));
        CHECK(run.at("policies").at("naive") == at12.at("policies").at("naive"));
    }

    // The manifest is exactly what ravel-run writes for this scenario file: same build fields, the file's
    // hash, the input hash, and the hash of the delivery schedule, which every policy and delay shares.
    const std::string deliveries = at12.at("policies").at("naive").at("deliveries_csv").get<std::string>();
    CHECK(s.at("manifest_json").get<std::string>() ==
          manifest_json(build, file, fnv1a64(canonical.scenario_text), 0xd0bf056e89659723ULL, fnv1a64(deliveries)));
    const nlohmann::json manifest = nlohmann::json::parse(s.at("manifest_json").get<std::string>());
    CHECK(manifest.at("git_commit") == "test" && manifest.at("scenario_file") == file);
    CHECK(manifest.at("delivery_schedule_fnv1a64") == hex64(fnv1a64(deliveries)));
    for (const nlohmann::json& run : runs)
        for (const auto& item : run.at("policies").items())
            CHECK(item.value().at("deliveries_csv") == deliveries);

    CHECK(throws_invalid([&] { viewer_data_json({}, {ms}, build); }));
    CHECK(throws_invalid([&] { viewer_data_json({canonical}, {}, build); }));
    CHECK(throws_invalid([&] { viewer_data_json({canonical}, {0}, build); }));
    CHECK(throws_invalid([&] { viewer_data_json({canonical}, {2 * ms, 2 * ms}, build); }));
    CHECK(throws_invalid([&] { viewer_data_json({canonical}, {3 * ms, 2 * ms}, build); }));
    ViewerSource changed = canonical;
    changed.input_text += "\n";
    CHECK(throws_runtime([&] { viewer_data_json({changed}, {ms}, build); }));

    CHECK(snapshot_delay_sweep(4 * ms, 20 * ms, 8 * ms) == std::vector<Time>{4 * ms, 12 * ms, 20 * ms});
    CHECK(snapshot_delay_sweep(1, 10, 4) == std::vector<Time>{1, 5, 9});
    CHECK(snapshot_delay_sweep(7, 7, 3) == std::vector<Time>{7});
    CHECK(throws_invalid([] { snapshot_delay_sweep(0, 5, 1); }));
    CHECK(throws_invalid([] { snapshot_delay_sweep(1, 5, 0); }));
    CHECK(throws_invalid([] { snapshot_delay_sweep(5, 4, 1); }));

    std::cout << "PASS viewer data: golden outputs at 12 ms, hand-checked delays 4 and 20 ms\n";
} catch (const std::exception& e) {std::cerr << "FAIL " << e.what() << '\n'; return 1;}
