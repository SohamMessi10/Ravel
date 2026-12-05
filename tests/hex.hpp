#pragma once
#include <sstream>
#include <stdexcept>
#include <string>

// Hex fixture: whitespace-separated tokens of hex digit pairs; '#' starts a comment.
inline std::string bytes_from_hex(const std::string& text) {
    std::string out, line, token;
    std::istringstream lines(text);
    for (int number = 1; std::getline(lines, line); ++number) {
        std::istringstream tokens(line.substr(0, line.find('#')));
        while (tokens >> token) {
            if (token.size() % 2 || token.find_first_not_of("0123456789ABCDEFabcdef") != std::string::npos)
                throw std::invalid_argument("hex fixture line " + std::to_string(number) + ": bad token " + token);
            for (std::size_t i = 0; i < token.size(); i += 2)
                out.push_back(static_cast<char>(std::stoi(token.substr(i, 2), nullptr, 16)));
        }
    }
    return out;
}
