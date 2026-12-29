#include "litebird/dom/AccessibleRole.hpp"

#include <string>

#include "litebird/dom/Element.hpp"

namespace litebird {

namespace {

// HTML-AAM 1.0 default roles for HTML elements, Phase 1641 slice.
// Context-sensitive defaults (header/footer outside a sectioning root,
// listitem inside a list, etc.) deliberately return the empty string here.
struct RoleMapEntry {
    const char* tag;
    const char* role;
};

constexpr RoleMapEntry k_default_roles[] = {
    {"a", "link"},                      // only meaningful with an href
    {"area", "link"},                   // only meaningful with an href
    {"article", "article"},
    {"aside", "complementary"},
    {"button", "button"},
    {"caption", "caption"},
    {"code", "code"},
    {"details", "group"},
    {"dfn", "term"},
    {"dialog", "dialog"},
    {"fieldset", "group"},
    {"figure", "figure"},
    {"footer", "contentinfo"},
    {"form", "form"},
    {"h1", "heading"},
    {"h2", "heading"},
    {"h3", "heading"},
    {"h4", "heading"},
    {"h5", "heading"},
    {"h6", "heading"},
    {"header", "banner"},
    {"hr", "separator"},
    {"img", "img"},                     // only meaningful with an alt
    {"input", "textbox"},               // refined by type below
    {"label", "label"},
    {"legend", "legend"},
    {"li", "listitem"},
    {"main", "main"},
    {"math", "math"},
    {"menu", "list"},
    {"meter", "meter"},
    {"nav", "navigation"},
    {"ol", "list"},
    {"optgroup", "group"},
    {"option", "option"},
    {"output", "output"},
    {"picture", "img"},
    {"progress", "progressbar"},
    {"section", "region"},
    {"select", "combobox"},
    {"summary", "button"},
    {"table", "table"},
    {"tbody", "rowgroup"},
    {"td", "cell"},
    {"textarea", "textbox"},
    {"tfoot", "rowgroup"},
    {"th", "columnheader"},
    {"thead", "rowgroup"},
    {"time", "time"},
    {"tr", "row"},
    {"ul", "list"},
};

const char* default_role_for_tag(const std::string& tag) {
    for (const auto& entry : k_default_roles) {
        if (tag == entry.tag) return entry.role;
    }
    return nullptr;
}

bool is_non_interactive_input_type(const std::string& type) {
    return type == "hidden" || type == "file" || type == "image" ||
           type == "password" || type == "search" || type == "tel" ||
           type == "url" || type == "email";
}

}  // namespace

std::string computed_role(Element& element) {
    // The element's own `role` attribute wins over the HTML-AAM default.
    if (const Attribute* role = element.find_attribute_ns("", "role")) {
        if (!role->value.empty()) return role->value;
    }

    // Non-HTML elements have no HTML-AAM default role here.
    if (element.is_foreign()) return "";

    const std::string& tag = element.tag_name();
    const char* role = default_role_for_tag(tag);
    if (!role) return "";

    // Input's default role depends on its type.
    if (tag == "input") {
        std::string type = element.get_attribute("type");
        for (char& c : type) c = static_cast<char>(::tolower(static_cast<unsigned char>(c)));
        if (type.empty() || type == "text") return "textbox";
        if (type == "button" || type == "submit" || type == "reset") return "button";
        if (type == "checkbox") return "checkbox";
        if (type == "radio") return "radio";
        if (type == "range") return "slider";
        if (type == "search") return "searchbox";
        if (type == "email") return "email";
        if (type == "tel") return "tel";
        if (type == "url") return "url";
        if (type == "number") return "spinbutton";
        if (is_non_interactive_input_type(type)) return "";
    }

    // `a`/`area`/`img` only carry a default role when addressable or labelled.
    if (tag == "a" || tag == "area") {
        if (element.find_attribute_ns("", "href")) return role;
        return "";
    }
    if (tag == "img") {
        if (element.find_attribute_ns("", "alt")) return role;
        return "";
    }

    return role;
}

}  // namespace litebird
