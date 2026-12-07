#pragma once
#include "engine.hpp"
#include "export.hpp"
#include <string>
#include <vector>

namespace ravel {
// One scenario for the viewer: its file name as shown to the visitor (relative to the repository
// root), the scenario file's text and the input file's text.
struct ViewerSource {
    std::string scenario_file;
    std::string scenario_text;
    std::string input_text;
};

// The data the browser viewer embeds (docs/VIEWER.md). For each scenario and each snapshot delay,
// every policy's trace.csv, deliveries.csv and summary.json are the exact text ravel-run writes for
// that scenario with only snapshot_delay_ns replaced, so every value the viewer shows is a cell of an
// exported file. Delays must be at least 1 and strictly increasing. Throws if an input's hash differs
// from its scenario's. Keys are sorted, so the same inputs always give the same bytes.
// Each scenario also carries "manifest_json": the exact manifest.json ravel-run writes for that scenario file
// (at its own snapshot delay) with this build; it has no policy field, so every policy shares it. The
// delivery schedule does not depend on the snapshot delay, so its hash holds at every delay.
// "git_commit" is build.git_commit.
std::string viewer_data_json(const std::vector<ViewerSource>& sources, const std::vector<Time>& snapshot_delays,
                             const BuildInfo& build);

// first, first + step, ... up to and including last when it lies on the grid.
// Requires first >= 1, step >= 1 and last >= first.
std::vector<Time> snapshot_delay_sweep(Time first, Time last, Time step);
}
