#include "page.hpp"
#include "encoding.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <initializer_list>
#include <map>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <vector>

namespace ravel {
namespace {
std::string lower(std::string_view s) {
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

void reject_if_contains(std::string_view text, std::string_view what, std::initializer_list<std::string_view> needles) {
    const std::string l = lower(text);
    for (std::string_view n : needles)
        if (l.find(n) != std::string::npos)
            throw std::invalid_argument(std::string(what) + " contains \"" + std::string(n) + "\"");
}

std::string escape_for_script(const std::string& json) {
    std::string out;
    out.reserve(json.size());
    for (char c : json) {
        if (c == '<') out += "\\u003c";
        else if (c == '>') out += "\\u003e";
        else if (c == '&') out += "\\u0026";
        else out += c;
    }
    return out;
}
}

std::string page_data_json(std::string_view viewer_data_json) {
    const nlohmann::json in = nlohmann::json::parse(viewer_data_json);
    if (!in.is_object() || in.value("format", "") != "ravel-viewer-data" || in.value("version", 0) != 1)
        throw std::invalid_argument("expected ravel-viewer-data version 1");
    std::vector<std::string> strings;
    std::map<std::string, std::size_t> index;
    auto intern = [&](const nlohmann::json& text) {
        const std::string& s = text.get_ref<const std::string&>();
        const auto [it, added] = index.emplace(s, strings.size());
        if (added) strings.push_back(s);
        return it->second;
    };
    nlohmann::json scenarios = nlohmann::json::array();
    for (const nlohmann::json& s : in.at("scenarios")) {
        nlohmann::json entry = s;
        nlohmann::json runs = nlohmann::json::array();
        for (const nlohmann::json& r : s.at("runs")) {
            nlohmann::json policies = nlohmann::json::object();
            for (const auto& item : r.at("policies").items()) {
                const nlohmann::json& files = item.value();
                policies[item.key()] = {{"trace_csv", intern(files.at("trace_csv"))},
                                        {"deliveries_csv", intern(files.at("deliveries_csv"))},
                                        {"summary_json", intern(files.at("summary_json"))}};
            }
            runs.push_back({{"snapshot_delay_ns", r.at("snapshot_delay_ns")}, {"policies", policies}});
        }
        entry["runs"] = runs;
        scenarios.push_back(entry);
    }
    const nlohmann::json out = {
        {"format", "ravel-viewer-page-data"},
        {"version", 1},
        {"git_commit", in.at("git_commit")},
        {"units", in.at("units")},
        {"scenarios", scenarios},
        {"strings", strings},
    };
    return escape_for_script(out.dump());
}

std::string build_page(std::string_view template_html, std::string_view style, std::string_view script,
                       std::string_view viewer_data_json) {
    reject_if_contains(style, "style", {"</style"});
    reject_if_contains(script, "script", {"</script", "<script", "<!--"});
    const std::array<std::string_view, 4> markers = {"@CSP@", "@STYLE@", "@SCRIPT@", "@DATA@"};
    std::array<std::size_t, 4> at{};
    for (std::size_t i = 0; i < markers.size(); ++i) {
        at[i] = template_html.find(markers[i]);
        if (at[i] == std::string_view::npos)
            throw std::invalid_argument("template has no " + std::string(markers[i]));
        if (template_html.find(markers[i], at[i] + 1) != std::string_view::npos)
            throw std::invalid_argument("template has " + std::string(markers[i]) + " more than once");
    }
    if (!(at[0] < at[1] && at[0] < at[2] && at[0] < at[3]))
        throw std::invalid_argument("template must place @CSP@ before @STYLE@, @SCRIPT@ and @DATA@");

    const std::string csp = "default-src 'none'; script-src " + csp_hash_source(script) + "; style-src " +
                            csp_hash_source(style) + "; font-src 'self'; base-uri 'none'; form-action 'none'";
    const std::array<std::string, 4> values = {csp, std::string(style), std::string(script),
                                               page_data_json(viewer_data_json)};
    std::array<std::size_t, 4> order = {0, 1, 2, 3};
    std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return at[a] < at[b]; });
    std::string out;
    std::size_t pos = 0;
    for (std::size_t i : order) {
        out.append(template_html.substr(pos, at[i] - pos));
        out += values[i];
        pos = at[i] + markers[i].size();
    }
    out.append(template_html.substr(pos));
    return out;
}
}
