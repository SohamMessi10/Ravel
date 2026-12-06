#include "input.hpp"
#include "page.hpp"
#include <fstream>
#include <iostream>
#include <string>

using namespace ravel;

// ravel-viewer-page <viewer_data.json> <viewer_dir> <output.html>
// Builds the single static viewer page from <viewer_dir>/template.html, viewer.css and viewer.js and the
// data written by ravel-viewer-data (docs/VIEWER.md).
int main(int argc, char** argv) try {
    if (argc != 4) throw std::invalid_argument("usage: ravel-viewer-page <viewer_data.json> <viewer_dir> <output.html>");
    const std::string dir = argv[2];
    const std::string page = build_page(read_file(dir + "/template.html"), read_file(dir + "/viewer.css"),
                                        read_file(dir + "/viewer.js"), read_file(argv[1]));
    std::ofstream out(argv[3], std::ios::binary);
    if (!out || !(out << page)) throw std::runtime_error(std::string("cannot write ") + argv[3]);
    std::cout << argv[3] << ": " << page.size() << " bytes\n";
} catch (const std::exception& e) {std::cerr << "ravel-viewer-page: " << e.what() << '\n'; return 1;}
