#pragma once

#include "litebird/dom/Element.hpp"
#include <algorithm>
#include <cstdlib>
#include <climits>
#include <optional>
#include <string>

namespace litebird {

// HTML table cell padding is a presentational hint: an absent (or empty)
// cellpadding uses 1px, while a nonempty value is a non-negative integer.
// Follow DOM ancestry only, so a shadow boundary does not inherit a table.
inline std::optional<float> table_cell_padding_hint(const Element& cell) {
    if (cell.is_foreign() || (cell.tag_name() != "td" && cell.tag_name() != "th")) return std::nullopt;
    for (auto parent = cell.parent(); parent; parent = parent->parent()) {
        if (!parent->is_element()) continue;
        const auto table = std::static_pointer_cast<Element>(parent);
        if (table->is_foreign() || table->tag_name() != "table") continue;
        if (table->has_attribute("cellpadding")) {
            const std::string value = table->get_attribute("cellpadding");
            if (!value.empty()) {
                char* end = nullptr;
                const long n = std::strtol(value.c_str(), &end, 10);
                if (end == value.c_str() || n < 0 || n > INT_MAX) return 0.0f;
                return static_cast<float>(std::min(n, 65535L));
            }
        }
        break;
    }
    return 1.0f;
}

} // namespace litebird
