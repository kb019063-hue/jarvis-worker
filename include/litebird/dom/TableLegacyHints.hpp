#pragma once

#include "litebird/dom/Element.hpp"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace litebird {

// Only the enumerated, ASCII-case-insensitive `rules` values select a grid.
inline std::optional<std::string> table_rules_hint(const Element& table) {
    if (!table.has_attribute("rules")) return std::nullopt;
    std::string value = table.get_attribute("rules");
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (value == "none" || value == "groups" || value == "rows" || value == "cols" || value == "all") return value;
    return std::nullopt;
}

// Legacy table presentation attributes have author-hint precedence: the
// user-agent default comes first, and any author rule can replace them.
inline std::vector<std::pair<std::string, std::string>> table_legacy_hints(const Element& element) {
    std::vector<std::pair<std::string, std::string>> hints;
    if (element.is_foreign()) return hints;
    const auto tag = element.tag_name();
    const Element* table = nullptr;
    std::shared_ptr<Node> owner;
    if (tag == "table") table = &element;
    else if (tag == "td" || tag == "th") {
        for (auto parent = element.parent(); parent; parent = parent->parent()) {
            if (!parent->is_element()) continue;
            auto* candidate = parent->as_element();
            if (!candidate->is_foreign() && candidate->tag_name() == "table") {
                owner = parent;
                table = candidate;
                break;
            }
        }
    }
    if (!table) return hints;

    if (tag == "table" && table->has_attribute("cellspacing")) {
        const auto raw = table->get_attribute("cellspacing");
        const auto first = raw.find_first_not_of(" \t\n\r\f");
        char* end = nullptr;
        long n = std::strtol(raw.c_str(), &end, 10);
        // HTML's legacy length rejects a sign and a percentage. Chromium's
        // length parser maps 32767 and above to zero, rather than clamping.
        if (first != std::string::npos && std::isdigit(static_cast<unsigned char>(raw[first])) &&
            end != raw.c_str() && n >= 0 && raw.find('%') == std::string::npos) {
            if (n >= 32767) n = 0;
            hints.emplace_back("border-spacing", std::to_string(n) + "px");
        }
    }
    const auto rules = table_rules_hint(*table);
    if (tag == "table" && rules) hints.emplace_back("border-collapse", "collapse");
    long border = 0;
    if (table->has_attribute("border")) {
        const auto raw = table->get_attribute("border");
        char* end = nullptr;
        border = std::strtol(raw.c_str(), &end, 10);
        if (end == raw.c_str() || border < 0) border = 1;
        if (border > 65535) border = 0;
    }
    const bool color = table->has_attribute("bordercolor");
    if (tag == "table") {
        if (border > 0) {
            hints.emplace_back("border-width", std::to_string(border) + "px");
            hints.emplace_back("border-style", color ? "solid" : "outset");
            if (color) hints.emplace_back("border-color", table->get_attribute("bordercolor"));
        } else if (rules) {
            hints.emplace_back("border-style", "hidden");
        }
    } else if (rules || border > 0) {
        hints.emplace_back("border-width", "1px");
        if (!rules) hints.emplace_back("border-style", color ? "solid" : "inset");
        else if (*rules == "all") hints.emplace_back("border-style", "solid");
        else if (*rules == "rows") hints.emplace_back("border-style", "solid none");
        else if (*rules == "cols") hints.emplace_back("border-style", "none solid");
        else hints.emplace_back("border-style", "none");
    }
    return hints;
}

} // namespace litebird
