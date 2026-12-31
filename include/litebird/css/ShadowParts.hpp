#pragma once

// The part names an element of a shadow tree is known by, level by level (CSS
// Shadow Parts §3 and §4, `exportparts`). Both cascades ask this: the one
// layout paints from and the one `getComputedStyle` reads, so that a rule of a
// document or of an outer shadow tree that names a part finds the same
// elements in both.

#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "litebird/dom/Element.hpp"
#include "litebird/dom/Node.hpp"
#include "litebird/dom/ShadowRoot.hpp"

namespace litebird {

struct ShadowPartLevel {
    // The shadow host of the tree this level's names are seen in.
    std::shared_ptr<Element> host;
    // The names of the element as that tree sees it.
    std::vector<std::string> names;
};

// The whitespace-separated tokens of a `part` attribute.
inline std::vector<std::string> split_part_names(std::string_view text) {
    std::vector<std::string> out;
    std::string token;
    for (const char c : std::string(text) + " ") {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f') {
            if (!token.empty()) out.push_back(token);
            token.clear();
        } else {
            token += c;
        }
    }
    return out;
}

// `exportparts="a, b: c"`: each item is a name, or `name: exported`, and the
// result is the pairs (name, exported). A name alone is exported as itself.
inline std::vector<std::pair<std::string, std::string>> parse_exportparts(std::string_view text) {
    std::vector<std::pair<std::string, std::string>> out;
    auto trim = [](std::string_view s) {
        std::size_t b = 0, e = s.size();
        while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\n' || s[b] == '\r' || s[b] == '\f')) ++b;
        while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\n' || s[e - 1] == '\r' || s[e - 1] == '\f')) --e;
        return std::string(s.substr(b, e - b));
    };
    std::size_t start = 0;
    while (start <= text.size()) {
        std::size_t comma = text.find(',', start);
        if (comma == std::string_view::npos) comma = text.size();
        const std::string item = trim(text.substr(start, comma - start));
        if (!item.empty()) {
            const std::size_t colon = item.find(':');
            if (colon == std::string::npos) {
                out.emplace_back(item, item);
            } else {
                const std::string from = trim(std::string_view(item).substr(0, colon));
                const std::string to = trim(std::string_view(item).substr(colon + 1));
                if (!from.empty() && !to.empty()) out.emplace_back(from, to);
            }
        }
        start = comma + 1;
    }
    return out;
}

// The shadow root `node` is in: the nearest one above it, through any other
// document fragment. Null in the document.
inline ShadowRoot* containing_shadow_root(const Node& node) {
    for (auto p = node.parent(); p; p = p->parent()) {
        if (p->is_document_fragment()) {
            if (auto* root = dynamic_cast<ShadowRoot*>(p.get())) return root;
        }
    }
    return nullptr;
}

// The levels of `element`'s part names, innermost first. Level 0 is the
// element's own `part` names in its host's tree. The next level is the tree
// that holds that host, with the names its `exportparts` gives them, and so on
// up while a tree holds a host and the names still reach it. Empty when the
// element is in no shadow tree or has no part.
inline std::vector<ShadowPartLevel> shadow_part_levels(const Element& element) {
    std::vector<ShadowPartLevel> levels;
    if (!element.has_attribute("part")) return levels;
    ShadowRoot* own = containing_shadow_root(element);
    std::shared_ptr<Element> host = own ? own->host() : nullptr;
    if (!host) return levels;
    std::vector<std::string> names = split_part_names(element.get_attribute("part"));
    if (names.empty()) return levels;
    levels.push_back({host, names});
    for (;;) {
        ShadowRoot* outer = containing_shadow_root(*host);
        std::shared_ptr<Element> next = outer ? outer->host() : nullptr;
        if (!next) break;
        std::vector<std::string> exported;
        for (const auto& [from, to] : parse_exportparts(host->get_attribute("exportparts"))) {
            for (const auto& name : levels.back().names) {
                if (name != from) continue;
                if (std::find(exported.begin(), exported.end(), to) == exported.end()) exported.push_back(to);
            }
        }
        if (exported.empty()) break;
        levels.push_back({next, exported});
        host = next;
    }
    return levels;
}

}  // namespace litebird
