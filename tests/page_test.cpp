#include "../src/encoding.hpp"
#include "../src/input.hpp"
#include "../src/page.hpp"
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
// The text between the first `open` after `from` and the next `close`.
std::string between(const std::string& s, const std::string& open, const std::string& close, std::size_t from = 0) {
    const std::size_t a = s.find(open, from);
    CHECK(a != std::string::npos);
    const std::size_t b = s.find(close, a + open.size());
    CHECK(b != std::string::npos);
    return s.substr(a + open.size(), b - a - open.size());
}
}

// The viewer page generator (docs/VIEWER.md). argv[1] is the repository root.
int main(int argc, char** argv) try {
    if (argc != 2) throw std::invalid_argument("usage: page-test <repo_root>");
    const std::string root = argv[1];
    constexpr Time ms = 1'000'000;
    const std::string file = "scenarios/canonical_lost_cancel.json";
    const ViewerSource canonical{file, read_file(root + "/" + file), read_file(root + "/fixtures/canonical.txt")};
    // A commit label with every character that could end the data block early.
    const std::string label = "</script><!--&>";
    const std::string data =
        viewer_data_json({canonical}, {4 * ms, 12 * ms}, BuildInfo{label, "TestCompiler 1.0", "Release", "-std=c++20"});

    const std::string tmpl = "<!doctype html><meta http-equiv=\"Content-Security-Policy\" content=\"@CSP@\">"
                             "<style>@STYLE@</style><script type=\"application/json\" id=\"d\">@DATA@</script>"
                             "<script>@SCRIPT@</script>";
    const std::string style = "body { color: red; }\n";
    const std::string script = "\nconsole.log(1 < 2);\n";
    const std::string page = build_page(tmpl, style, script, data);
    CHECK(page == build_page(tmpl, style, script, data));

    // The policy allows exactly this style and this script, and nothing else.
    const std::string csp = between(page, "content=\"", "\"");
    CHECK(csp == "default-src 'none'; script-src " + csp_hash_source(script) + "; style-src " +
                     csp_hash_source(style) + "; font-src 'self'; base-uri 'none'; form-action 'none'");
    CHECK(between(page, "<style>", "</style>") == style);
    CHECK(between(page, "<script>", "</script>") == script);

    // The data block holds no '<', '>' or '&', and parses back to the same files, each stored once.
    const std::string block = between(page, "id=\"d\">", "</script>");
    CHECK(block.find_first_of("<>&") == std::string::npos);
    const nlohmann::json in = nlohmann::json::parse(data);
    const nlohmann::json out = nlohmann::json::parse(block);
    CHECK(out.at("format") == "ravel-viewer-page-data" && out.at("version") == 1);
    CHECK(out.at("git_commit") == label && out.at("units") == in.at("units"));
    const nlohmann::json& strings = out.at("strings");
    std::size_t references = 0;
    for (std::size_t si = 0; si < in.at("scenarios").size(); ++si) {
        const nlohmann::json& a = in.at("scenarios").at(si);
        const nlohmann::json& b = out.at("scenarios").at(si);
        for (const char* key : {"name", "manifest_json", "scenario_file", "scenario_fnv1a64", "input_path",
                                "input_fnv1a64", "scenario_snapshot_delay_ns"})
            CHECK(a.at(key) == b.at(key));
        CHECK(a.at("runs").size() == b.at("runs").size());
        for (std::size_t ri = 0; ri < a.at("runs").size(); ++ri) {
            const nlohmann::json& ra = a.at("runs").at(ri);
            const nlohmann::json& rb = b.at("runs").at(ri);
            CHECK(ra.at("snapshot_delay_ns") == rb.at("snapshot_delay_ns"));
            CHECK(ra.at("policies").size() == rb.at("policies").size());
            for (const auto& item : ra.at("policies").items())
                for (const char* f : {"trace_csv", "deliveries_csv", "summary_json"}) {
                    const std::size_t idx = rb.at("policies").at(item.key()).at(f).get<std::size_t>();
                    CHECK(strings.at(idx) == item.value().at(f));
                    ++references;
                }
        }
    }
    CHECK(references == 24);
    // Naive, gap-aware and retransmit give the same files at 4 and 12 ms, and every policy has the
    // same deliveries, so far fewer than 24 texts are stored.
    CHECK(strings.size() < references);
    for (std::size_t i = 0; i < strings.size(); ++i)
        for (std::size_t j = i + 1; j < strings.size(); ++j) CHECK(strings.at(i) != strings.at(j));

    // Rejections.
    CHECK(throws_invalid([&] { build_page(tmpl, style, "x = '</SCRIPT>';", data); }));
    CHECK(throws_invalid([&] { build_page(tmpl, style, "x = '<script';", data); }));
    CHECK(throws_invalid([&] { build_page(tmpl, style, "x = '<!--';", data); }));
    CHECK(throws_invalid([&] { build_page(tmpl, "a::after { content: '</Style>'; }", script, data); }));
    CHECK(throws_invalid([&] { build_page("@STYLE@@SCRIPT@@DATA@", style, script, data); }));
    CHECK(throws_invalid([&] { build_page(tmpl + "@DATA@", style, script, data); }));
    CHECK(throws_invalid([&] { build_page("@STYLE@@CSP@@SCRIPT@@DATA@", style, script, data); }));
    CHECK(throws_invalid([&] { page_data_json("{\"format\": \"other\", \"version\": 1}"); }));
    CHECK(throws_invalid([&] { page_data_json("{\"format\": \"ravel-viewer-data\", \"version\": 2}"); }));

    // The real page sources load nothing from a network and use no inline handlers or style attributes,
    // which the policy would block.
    const std::string real_tmpl = read_file(root + "/viewer/template.html");
    const std::string real_style = read_file(root + "/viewer/viewer.css");
    const std::string real_script = read_file(root + "/viewer/viewer.js");
    const std::string real = build_page(real_tmpl, real_style, real_script, data);
    CHECK(real.find("Content-Security-Policy") < real.find("<style>"));
    for (const char* bad : {"http:", "https:", " src=", " href=", " style=", " onclick", " onload", " oninput",
                            " onchange", "<link", "<iframe", "<img", "<object"})
        CHECK(real_tmpl.find(bad) == std::string::npos);
    for (const char* bad : {"@import", "http", "//"}) CHECK(real_style.find(bad) == std::string::npos);
    // The only url() references are the self-hosted fonts, which font-src 'self' allows.
    std::size_t fonts = 0;
    for (std::size_t at = real_style.find("url("); at != std::string::npos; at = real_style.find("url(", at + 1)) {
        CHECK(real_style.compare(at, 18, "url(\"assets/fonts/") == 0);
        ++fonts;
    }
    CHECK(fonts == 3);
    for (const char* bad : {"fetch(", "XMLHttpRequest", "WebSocket", "innerHTML", "outerHTML", "insertAdjacentHTML",
                            "eval(", "new Function", "import(", ".style.", "setAttribute('style'", "https:"})
        CHECK(real_script.find(bad) == std::string::npos);

    std::cout << "PASS page: CSP hashes, escaped data round trip, rejections, page sources\n";
} catch (const std::exception& e) {std::cerr << "FAIL " << e.what() << '\n'; return 1;}
