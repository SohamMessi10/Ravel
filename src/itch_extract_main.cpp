#include "itch_extract.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>

using namespace ravel;

// ravel-itch-extract <framed_itch_file> <symbol> <output_dir>
// Writes <output_dir>/events.csv and <output_dir>/summary.json and prints the summary. To read a
// compressed day without unpacking it to disk, pass /dev/stdin and pipe from gzip -dc.
int main(int argc, char** argv) try {
    if (argc != 4) throw std::invalid_argument("usage: ravel-itch-extract <framed_itch_file> <symbol> <output_dir>");
    std::ifstream in(argv[1], std::ios::binary);
    if (!in) throw std::runtime_error(std::string("cannot open ") + argv[1]);
    const std::filesystem::path dir = argv[3];
    std::filesystem::create_directories(dir);
    std::ofstream events(dir / "events.csv", std::ios::binary);
    if (!events) throw std::runtime_error("cannot write " + (dir / "events.csv").string());
    const ExtractResult result = extract_itch(in, argv[2], events);
    events.close();
    if (!events) throw std::runtime_error("cannot write " + (dir / "events.csv").string());
    const std::string summary = extract_summary_json(argv[2], result);
    std::ofstream out(dir / "summary.json", std::ios::binary);
    if (!out || !(out << summary)) throw std::runtime_error("cannot write " + (dir / "summary.json").string());
    std::cout << summary;
} catch (const std::exception& e) {std::cerr << "ravel-itch-extract: " << e.what() << '\n'; return 1;}
