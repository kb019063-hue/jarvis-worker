#include "litebird/dom/AccessibleRole.hpp"

#include <string>

#include "litebird/dom/Element.hpp"
#include "litebird/dom/Node.hpp"

namespace litebird {

namespace {

// HTML-AAM 1.0 default roles for HTML elements, Phase 1641 slice, extended
// with the ancestor-sensitive defaults in Phase 1714. Elements whose default
// role depends on context (header/footer, li, section, form, th) are handled
// in computed_role() below rather than by this table alone.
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
    {"footer", "contentinfo"},          // only outside a sectioning root
    {"form", "form"},                   // only when it has an accessible name
    {"h1", "heading"},
    {"h2", "heading"},
    {"h3", "heading"},
    {"h4", "heading"},
    {"h5", "heading"},
    {"h6", "heading"},
    {"header", "banner"},               // only outside a sectioning root
    {"hr", "separator"},
    {"img", "img"},                     // only meaningful with a non-empty alt
    {"input", "textbox"},               // refined by type below
    {"label", "label"},
    {"legend", "legend"},
    {"li", "listitem"},                 // only inside a list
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
    {"section", "region"},              // only when it has an accessible name
    {"select", "combobox"},
    {"summary", "button"},
    {"table", "table"},
    {"tbody", "rowgroup"},
    {"td", "cell"},
    {"textarea", "textbox"},
    {"tfoot", "rowgroup"},
    {"th", "columnheader"},             // rowheader when scope="row"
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

bool is_html(const Element& element, const char* tag) {
    return !element.is_foreign() && element.tag_name() == tag;
}

// HTML-AAM: a `header`/`footer` is a banner/contentinfo only when it is not a
// descendant of a sectioning root. The sectioning roots are article, aside,
// main, nav and section elements (or elements carrying one of those roles),
// and a table cell (td) also demotes it to generic.
bool inside_sectioning_root(const Element& element) {
    for (auto at = element.parent(); at; at = at->parent()) {
        if (!at->is_element()) continue;
        const Element& ancestor = static_cast<const Element&>(*at);
        if (is_html(ancestor, "article") || is_html(ancestor, "aside") ||
            is_html(ancestor, "main") || is_html(ancestor, "nav") ||
            is_html(ancestor, "section") || is_html(ancestor, "td")) {
            return true;
        }
        if (const Attribute* role = ancestor.find_attribute_ns("", "role")) {
            const std::string& value = role->value;
            if (value == "article" || value == "aside" || value == "main" ||
                value == "nav" || value == "section") {
                return true;
            }
        }
    }
    return false;
}

// Whether the element's parent is a list (ul, ol or menu), which is what
// makes an `li` a listitem rather than generic.
bool parent_is_list(const Element& element) {
    auto parent = element.parent();
    if (!parent || !parent->is_element()) return false;
    const Element& p = static_cast<const Element&>(*parent);
    return is_html(p, "ul") || is_html(p, "ol") || is_html(p, "menu");
}

// A `section`/`form` only takes its landmark role when it has an accessible
// name. Until step 4 computes the full name, the name-bearing attributes
// (aria-label, aria-labelledby) are the test.
bool has_accessible_name(const Element& element) {
    if (const Attribute* label = element.find_attribute_ns("", "aria-label")) {
        if (!label->value.empty()) return true;
    }
    if (const Attribute* labelledby = element.find_attribute_ns("", "aria-labelledby")) {
        if (!labelledby->value.empty()) return true;
    }
    return false;
}

std::string lowercased(std::string value) {
    for (char& c : value) c = static_cast<char>(::tolower(static_cast<unsigned char>(c)));
    return value;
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
        std::string type = lowercased(element.get_attribute("type"));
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
        // A non-empty alt makes it an image; an empty alt is presentation.
        if (const Attribute* alt = element.find_attribute_ns("", "alt")) {
            if (!alt->value.empty()) return role;
        }
        return "";
    }

    // Ancestor-sensitive defaults (Phase 1714).
    if (tag == "header" || tag == "footer") {
        if (inside_sectioning_root(element)) return "";
        return role;
    }
    if (tag == "li") {
        if (!parent_is_list(element)) return "";
        return role;
    }
    if (tag == "section" || tag == "form") {
        if (!has_accessible_name(element)) return "";
        return role;
    }
    if (tag == "th") {
        if (lowercased(element.get_attribute("scope")) == "row") return "rowheader";
        return role;
    }

    return role;
}

}  // namespace litebird
