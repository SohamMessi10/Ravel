#include "build_info.hpp"
#include "input.hpp"
#include "scenario.hpp"
#include "viewer_data.hpp"
#include <fstream>
#include <iostream>
#include <string>

using namespace ravel;

namespace {
Time parse_ns(const std::string& text) {
    std::size_t used = 0;
    const long long value = std::stoll(text, &used);
    if (used != text.size()) throw std::invalid_argument("not an integer: " + text);
    return value;
}
}

// ravel-viewer-data <output.json> <git_commit> <first_delay_ns> <last_delay_ns> <step_ns> <scenario.json>...
// Runs every scenario at each snapshot delay of the sweep and writes the viewer's data (docs/VIEWER.md).
// Paths inside the scenarios are relative to the current directory (run from the repository root).
int main(int argc, char** argv) try {
    if (argc < 7)
        throw std::invalid_argument("usage: ravel-viewer-data <output.json> <git_commit> <first_delay_ns> "
                                    "<last_delay_ns> <step_ns> <scenario.json>...");
    const std::vector<Time> delays = snapshot_delay_sweep(parse_ns(argv[3]), parse_ns(argv[4]), parse_ns(argv[5]));
    std::vector<ViewerSource> sources;
    for (int i = 6; i < argc; ++i) {
        const std::string scenario_text = read_file(argv[i]);
        const std::string input_path = parse_scenario_file(scenario_text).scenario.input_path;
        sources.push_back({argv[i], scenario_text, read_file(input_path)});
    }
    const std::string data =
        viewer_data_json(sources, delays, BuildInfo{argv[2], build::compiler, build::build_type, build::flags});
    std::ofstream out(argv[1], std::ios::binary);
    if (!out || !(out << data)) throw std::runtime_error(std::string("cannot write ") + argv[1]);
    std::cout << argv[1] << ": " << sources.size() << " scenarios, " << delays.size() << " snapshot delays, "
              << data.size() << " bytes\n";
} catch (const std::exception& e) {std::cerr << "ravel-viewer-data: " << e.what() << '\n'; return 1;}
