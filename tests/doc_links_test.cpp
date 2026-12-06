#include "../src/input.hpp"
#include "check.hpp"
#include <filesystem>
#include <iostream>
#include <regex>
#include <string>
#include <vector>
using namespace ravel;
namespace fs = std::filesystem;

namespace {
// Relative link targets of Markdown inline links "[text](target)", outside fenced code blocks, without
// any "#fragment". Absolute URLs (scheme:) and same-page anchors are skipped.
std::vector<std::string> relative_links(const std::string& markdown) {
    static const std::regex link(R"(\]\(([^)\s]+)\))");
    static const std::regex scheme(R"(^[A-Za-z][A-Za-z0-9+.-]*:)");
    std::vector<std::string> out;
    bool fenced = false;
    std::size_t start = 0;
    while (start <= markdown.size()) {
        std::size_t end = markdown.find('\n', start);
        if (end == std::string::npos) end = markdown.size();
        const std::string line = markdown.substr(start, end - start);
        start = end + 1;
        if (line.rfind("```", 0) == 0 || line.rfind("~~~", 0) == 0) { fenced = !fenced; continue; }
        if (fenced) continue;
        for (std::sregex_iterator it(line.begin(), line.end(), link), stop; it != stop; ++it) {
            std::string target = (*it)[1].str();
            if (target.empty() || target[0] == '#' || std::regex_search(target, scheme)) continue;
            target = target.substr(0, target.find('#'));
            out.push_back(target);
        }
    }
    return out;
}

// Links that do not resolve, relative to the directory of the Markdown file that contains them.
std::vector<std::string> broken_links(const fs::path& md) {
    std::vector<std::string> broken;
    for (const std::string& target : relative_links(read_file(md.string())))
        if (!fs::exists(md.parent_path() / target)) broken.push_back(md.string() + " -> " + target);
    return broken;
}
}

// Every relative link in the README and docs/ must point at a file or directory in the repository, so
// every published number keeps its link to the run it came from. argv[1] is the repository root.
int main(int argc, char** argv) try {
    if (argc != 2) throw std::invalid_argument("usage: doc-links-test <repo_root>");
    const fs::path root = argv[1];

    const std::string sample = "See [a](docs/A.md#x), [b](https://example.com/b), [c](#top) and [d](mailto:x@y).\n"
                               "```\n[not](inside/fence.md)\n```\n[e](../E.md) [f](g.json)\n";
    CHECK(relative_links(sample) == std::vector<std::string>{"docs/A.md", "../E.md", "g.json"});

    // Resolution is relative to the linking file: docs/VIEWER.md links to SEMANTICS.md, not docs/SEMANTICS.md.
    CHECK(broken_links(root / "docs" / "VIEWER.md").empty());

    std::vector<fs::path> files = {root / "README.md"};
    for (const fs::directory_entry& e : fs::directory_iterator(root / "docs"))
        if (e.path().extension() == ".md") files.push_back(e.path());
    std::size_t links = 0;
    std::vector<std::string> broken;
    for (const fs::path& f : files) {
        links += relative_links(read_file(f.string())).size();
        for (const std::string& b : broken_links(f)) broken.push_back(b);
    }
    for (const std::string& b : broken) std::cerr << "broken link: " << b << '\n';
    CHECK(broken.empty());
    CHECK(links >= 15);
    std::cout << "PASS doc links: " << links << " relative links in " << files.size() << " files resolve\n";
} catch (const std::exception& e) {std::cerr << "FAIL " << e.what() << '\n'; return 1;}
