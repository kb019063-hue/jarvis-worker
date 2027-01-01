#include "litebird/css/CssParser.hpp"
#include "litebird/css/CssText.hpp"
#include "litebird/common/Color.hpp"
#include "litebird/dom/Selector.hpp"
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <limits>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace litebird {

namespace {

std::string ascii_lower(std::string_view sv) {
    std::string out(sv);
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}

// The style layer's parser for a declaration, once it has handed itself over:
// null in a program that links the CSS layer alone (a tool that reads
// stylesheets), which is the one case the older table in
// `supports_declaration` still answers.
CssDeclarationValidator g_declaration_validator = nullptr;

std::size_t css_escape_length(std::string_view text, std::size_t i) {
    if (i >= text.size() || text[i] != '\\') return 0;
    std::size_t k = i + 1;
    if (k >= text.size()) return 1;
    const auto hex = [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
    };
    if (!hex(text[k])) return 2;
    std::size_t digits = 0;
    while (k < text.size() && digits < 6 && hex(text[k])) { ++k; ++digits; }
    if (k < text.size() && (text[k] == ' ' || text[k] == '\t' || text[k] == '\n' || text[k] == '\f')) ++k;
    return k - i;
}


bool is_custom_property_name(std::string_view name) {
    if (name.size() <= 2 || name[0] != '-' || name[1] != '-') return false;
    for (std::size_t i = 2; i < name.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(name[i]);
        if (c == '\\') {
            if (i + 1 >= name.size()) return false;
            ++i;
            continue;
        }
        if (c == '-' || c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c >= 0x80) continue;
        return false;
    }
    return true;
}



// The `var()` scan behind css_scan_var_functions. `url()` is a token of its
// own: a `var()` inside it is not a substitution and the value is no
// declaration (Chromium 158 refuses `color: url(var(--x))`).
CssVarScan scan_functions(std::string_view text, bool inside_url) {
    const auto name_char = [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
               c == '_' || static_cast<unsigned char>(c) >= 0x80;
    };
    bool present = false;
    bool stray_close = false;
    int depth = 0;
    for (std::size_t i = 0; i < text.size();) {
        const char c = text[i];
        if (c == '/' && i + 1 < text.size() && text[i + 1] == '*') {
            const std::size_t end = text.find("*/", i + 2);
            i = end == std::string_view::npos ? text.size() : end + 2;
            continue;
        }
        if (c == '"' || c == '\'') {
            const char quote = c;
            ++i;
            while (i < text.size()) {
                const char d = text[i++];
                if (d == '\\') { if (i < text.size()) ++i; continue; }
                if (d == quote) break;
            }
            continue;
        }
        if (c == ')' || c == ']' || c == '}') {
            if (depth > 0) --depth;
            else stray_close = true;
            ++i;
            continue;
        }
        if (c == '(' || c == '[' || c == '{') { ++depth; ++i; continue; }
        // A number takes the letters after it as its unit, and an at-keyword or a hash
        // carries a name of its own: `1var(x)`, `@var(x)` and `#var(x)` hold no
        // reference, whatever the three letters written inside them read as.
        if (c == '@' || c == '#') {
            ++i;
            (void)css_consume_ident(text, i);
            continue;
        }
        if (std::isdigit(static_cast<unsigned char>(c)) != 0 ||
            (c == '.' && i + 1 < text.size() &&
             std::isdigit(static_cast<unsigned char>(text[i + 1])))) {
            css_consume_number(text, i);
            continue;
        }
        if (!css_opens_ident(text, i)) { ++i; continue; }
        // The one reader of a name, escapes and all: `\76 ar(x)` is `var(x)`, and
        // `V\41R(x)` is `VAR(x)`, which is the same reference spelled another way
        // (CSS Syntax 3 §4.3.4, §4.3.8).
        const std::string name = css_consume_ident(text, i);
        if (i >= text.size() || text[i] != '(') continue;
        // A function: find its argument's text, to its close or to the end.
        const std::size_t open = i + 1;
        std::size_t at = open;
        int depth = 1;
        while (at < text.size() && depth > 0) {
            const char d = text[at];
            if (d == '/' && at + 1 < text.size() && text[at + 1] == '*') {
                const std::size_t end = text.find("*/", at + 2);
                at = end == std::string_view::npos ? text.size() : end + 2;
                continue;
            }
            if (d == '"' || d == '\'') {
                const char quote = d;
                ++at;
                while (at < text.size()) {
                    const char e = text[at++];
                    if (e == '\\') { if (at < text.size()) ++at; continue; }
                    if (e == quote) break;
                }
                continue;
            }
            if (d == '\\') { at += (at + 1 < text.size()) ? 2 : 1; continue; }
            if (d == '(') ++depth;
            else if (d == ')') --depth;
            ++at;
        }
        const bool closed = depth == 0;
        const std::size_t close = closed ? at - 1 : text.size();
        const std::string_view argument = text.substr(open, close - open);
        if (name == "url") {
            // `url()` is one token, and an unquoted one is a bad-url token as
            // soon as it holds a `(`, a `)`, a quote, or a space (CSS Syntax 3
            // §4.3.6): Chromium 158 refuses `content: url(x-var(--x))` and
            // `url(var(--x))`, and keeps `url("var(--x)")`, whose argument is
            // a string.
            std::size_t u = 0;
            std::size_t v = argument.size();
            const auto space_at = [](char c) {
                return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
            };
            while (u < v && space_at(argument[u])) ++u;
            while (v > u && space_at(argument[v - 1])) --v;
            if (u < v && (argument[u] == '"' || argument[u] == '\'')) {
                if (scan_functions(argument, true) != CssVarScan::None) return CssVarScan::Broken;
                i = at;
                continue;
            }
            for (std::size_t m = u; m < v; ++m) {
                const char d = argument[m];
                // An escape is content and may stand for a space or a
                // parenthesis: `url(a\ b)` and `url(a\28 b)` are url tokens.
                if (d == '\\') { m += css_escape_length(argument, m) - 1; continue; }
                if (d == '/' && m + 1 < v && argument[m + 1] == '*') {
                    // A comment inside an unquoted url is content, not a
                    // comment: `url(/*x*/a)` is the url `/*x*/a`.
                    continue;
                }
                if (d == '(' || d == ')' || d == '"' || d == '\'' || space_at(d) ||
                    static_cast<unsigned char>(d) < 0x20) {
                    return CssVarScan::Broken;
                }
            }
            if (scan_functions(argument, true) != CssVarScan::None) return CssVarScan::Broken;
            i = at;
            continue;
        }
        if (name == "env") {
            // `env()` takes an environment variable's name and then, after a
            // comma, a fallback. A `var()` in the name is no substitution and
            // no declaration (`color: env(var(--x))`, refused by Chromium 158
            // and by a feature query); a `var()` in the fallback is one, and
            // the declaration is kept as written (`width: env(foo,
            // var(--missing))`, which browser and `main` both keep).
            // `calc(env(x) + var(--y))` has its var() beside the env().
            int env_depth = 0;
            char env_quote = '\0';
            std::size_t env_comma = std::string_view::npos;
            for (std::size_t k = 0; k < argument.size(); ++k) {
                const char d = argument[k];
                if (env_quote) {
                    if (d == '\\' && k + 1 < argument.size()) ++k;
                    else if (d == env_quote) env_quote = '\0';
                    continue;
                }
                if (d == '\'' || d == '"') { env_quote = d; continue; }
                if (d == '/' && k + 1 < argument.size() && argument[k + 1] == '*') {
                    const std::size_t end = argument.find("*/", k + 2);
                    k = end == std::string_view::npos ? argument.size() : end + 1;
                    continue;
                }
                if (d == '(' || d == '[' || d == '{') { ++env_depth; continue; }
                if (d == ')' || d == ']' || d == '}') { if (env_depth > 0) --env_depth; continue; }
                if (d == ',' && env_depth == 0) { env_comma = k; break; }
            }
            const std::string_view env_name = env_comma == std::string_view::npos ? argument
                                                                                  : argument.substr(0, env_comma);
            if (scan_functions(env_name, true) != CssVarScan::None) return CssVarScan::Broken;
            if (env_comma != std::string_view::npos) {
                const CssVarScan in_fallback = scan_functions(argument.substr(env_comma + 1), inside_url);
                if (in_fallback == CssVarScan::Broken) return CssVarScan::Broken;
                if (in_fallback == CssVarScan::Present) present = true;
            }
            i = at;
            continue;
        }
        if (name == "var") {
            // `<custom-property-name> [, <declaration-value>?]?`. A comment is
            // no part of it: `var(--x/**/)` is `var(--x)`.
            const auto skip_space = [&argument](std::size_t k) {
                while (k < argument.size()) {
                    const char d = argument[k];
                    if (d == ' ' || d == '\t' || d == '\n' || d == '\r' || d == '\f') { ++k; continue; }
                    if (d == '/' && k + 1 < argument.size() && argument[k + 1] == '*') {
                        const std::size_t end = argument.find("*/", k + 2);
                        k = end == std::string_view::npos ? argument.size() : end + 2;
                        continue;
                    }
                    break;
                }
                return k;
            };
            std::size_t k = skip_space(0);
            if (k + 1 >= argument.size() || argument[k] != '-' || argument[k + 1] != '-') return CssVarScan::Broken;
            k += 2;
            std::size_t named = 0;
            while (k < argument.size()) {
                if (name_char(argument[k])) { ++k; ++named; continue; }
                if (argument[k] == '\\') {
                    if (k + 1 >= argument.size()) return CssVarScan::Broken;
                    k += css_escape_length(argument, k);
                    ++named;
                    continue;
                }
                break;
            }
            if (named == 0) return CssVarScan::Broken;
            k = skip_space(k);
            if (k == argument.size()) {
                // `var(--x)`: the name and nothing else, which is the whole
                // grammar. `var(--x` left open by the end of the input is the
                // same declaration here: nothing follows the name, so it is
                // what the browser keeps through `setProperty` -- and what a
                // rule refuses, because a rule's value has its `}` after it,
                // which the branch below reads as something after the name.
                present = true;
                i = at;
                continue;
            }
            if (argument[k] != ',' && !(closed && argument[k] == ')' )) {
                return CssVarScan::Broken;
            }
            if (argument[k] == ',') {
                // A fallback runs to the close; a `}` that nothing opens, or a
                // `;`, in it ends the declaration (Chromium's declaration
                // parser), while a `{...}` block of its own is a token of the
                // fallback and no closer -- `var(--x, {red})` is kept.
                // A `[`, a `(` and a `{` each open a block of their own in the
                // fallback: `var(--x, [red ! blue])` is a declaration and
                // `var(--x, 3px !important` is not (Chromium 158, both).
                // A function inside the fallback is read by the same scan:
                // `var(--x, url(a b))` holds a bad-url token and is refused,
                // `var(--x, url(a))` is kept.
                {
                    const CssVarScan in_fallback = scan_functions(argument.substr(k + 1), inside_url);
                    if (in_fallback == CssVarScan::Broken) return CssVarScan::Broken;
                    if (in_fallback == CssVarScan::Present) present = true;
                }
                std::vector<char> fallback_open;
                for (std::size_t m = k + 1; m < argument.size(); ++m) {
                    const char d = argument[m];
                    if (d == '/' && m + 1 < argument.size() && argument[m + 1] == '*') {
                        const std::size_t end = argument.find("*/", m + 2);
                        m = end == std::string_view::npos ? argument.size() : end + 1;
                        continue;
                    }
                    if (d == '"' || d == '\'') {
                        const char quote = d;
                        ++m;
                        while (m < argument.size()) {
                            const char e = argument[m++];
                            if (e == '\\') { if (m < argument.size()) ++m; continue; }
                            if (e == quote) break;
                        }
                        continue;
                    }
                    if (d == '\\') { ++m; continue; }
                    if (d == '{' || d == '[' || d == '(') { fallback_open.push_back(d); continue; }
                    if (d == '}' || d == ']' || d == ')') {
                        // A block closes with its own kind: a `}` with a `[`
                        // open is a `}` nothing opens, which ends the
                        // declaration (`var(--missing, [red` in a sheet).
                        const char want = d == '}' ? '{' : d == ']' ? '[' : '(';
                        if (!fallback_open.empty() && fallback_open.back() == want) { fallback_open.pop_back(); continue; }
                        return CssVarScan::Broken;
                    }
                    // A `<declaration-value>` holds no top-level `!` or `;`
                    // (CSS Syntax 3 §5.4.6): `var(--u, 3px !important` is no
                    // declaration, the `!` being part of the value there.
                    if ((d == ';' || d == '!') && fallback_open.empty()) return CssVarScan::Broken;
                }
                // A fallback left open is closed by the end of the input (CSS
                // Syntax 3 §4.3.9): `setProperty('color', 'var(--x, var(--y)')`
                // is kept by Chromium 158 and `main`, and a rule's version of
                // it carries the sheet's `}` after the name, which the scan
                // above refuses.
            }
            present = true;
            i = at;
            continue;
        }
        // Any other function may hold a `var()`: `calc(var(--x) + 1px)`.
        const CssVarScan inner = scan_functions(argument, inside_url);
        if (inner == CssVarScan::Broken) return CssVarScan::Broken;
        if (inner == CssVarScan::Present) present = true;
        i = at;
    }
    // `var(--x))`: a close with nothing open is an error token, and a value
    // that asks to be kept as a var-substitution is no declaration with one
    // (Chromium 158 refuses it). A value with no `var()` at all leaves the
    // question to its grammar, which is why `font-family: a)b` is kept.
    if (present && stray_close) return CssVarScan::Broken;
    return present ? CssVarScan::Present : CssVarScan::None;
}

namespace {

} // namespace

std::string strip_css_comments(std::string_view text) {
    if (text.find("/*") == std::string_view::npos) return std::string(text);
    std::string out;
    out.reserve(text.size());
    char quote = '\0';
    for (size_t i = 0; i < text.size(); ++i) {
        char c = text[i];
        if (quote) {
            out += c;
            if (c == '\\' && i + 1 < text.size()) {
                out += text[++i];
            } else if (c == quote) {
                quote = '\0';
            }
            continue;
        }
        if (c == '\'' || c == '"') {
            quote = c;
            out += c;
            continue;
        }
        // A comment inside an unquoted `url()` is content of the url token,
        // not a comment: `url(a/*q*/b)` is the url `a/*q*/b` (Chromium 158),
        // and a space in its place would make a bad-url of the value.
        if ((c | 0x20) == 'u' && i + 3 < text.size() && (text[i + 1] | 0x20) == 'r' && (text[i + 2] | 0x20) == 'l' &&
            text[i + 3] == '(') {
            std::size_t j = i + 4;
            int depth = 1;
            char inner_quote = '\0';
            while (j < text.size() && depth > 0) {
                const char d = text[j];
                if (inner_quote) {
                    if (d == '\\' && j + 1 < text.size()) { j += 2; continue; }
                    if (d == inner_quote) inner_quote = '\0';
                    ++j;
                    continue;
                }
                if (d == '"' || d == '\'') { inner_quote = d; ++j; continue; }
                if (d == '(') ++depth;
                else if (d == ')') --depth;
                ++j;
            }
            out.append(text.substr(i, j - i));
            i = j - 1;
            continue;
        }
        if (c == '/' && i + 1 < text.size() && text[i + 1] == '*') {
            i += 2;
            while (i + 1 < text.size() && !(text[i] == '*' && text[i + 1] == '/')) ++i;
            if (i + 1 < text.size()) ++i;
            if (!out.empty() && !css_is_space(out.back())) out += ' ';
            continue;
        }
        out += c;
    }
    return out;
}

// Collapses consecutive unquoted whitespace to a single ASCII space in O(N).
// Keeps quoted substrings verbatim.
std::string collapse_unquoted_space(std::string_view text) {
    std::string out;
    out.reserve(std::min<size_t>(text.size(), 4096));
    char quote = '\0';
    bool last_space = true;
    for (size_t i = 0; i < text.size(); ++i) {
        char c = text[i];
        if (quote) {
            out += c;
            if (c == '\\' && i + 1 < text.size()) out += text[++i];
            else if (c == quote) quote = '\0';
            last_space = false;
            continue;
        }
        if (c == '\'' || c == '"') {
            quote = c;
            out += c;
            last_space = false;
            continue;
        }
        if (css_is_space(c)) {
            if (!last_space) {
                out += ' ';
                last_space = true;
            }
            continue;
        }
        out += c;
        last_space = false;
    }
    if (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

std::vector<std::string_view> split_top_level(std::string_view text, char sep) {
    std::vector<std::string_view> parts;
    int depth = 0;
    char quote = '\0';
    size_t start = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        char c = text[i];
        if (quote) {
            if (c == '\\' && i + 1 < text.size()) ++i;
            else if (c == quote) quote = '\0';
            continue;
        }
        if (c == '\'' || c == '"') { quote = c; continue; }
        if (c == '(' || c == '[') { ++depth; continue; }
        if ((c == ')' || c == ']') && depth > 0) { --depth; continue; }
        if (depth == 0 && c == sep) {
            parts.push_back(text.substr(start, i - start));
            start = i + 1;
        }
    }
    parts.push_back(text.substr(start));
    return parts;
}

void register_layer_name(std::vector<std::string>& layers, const std::string& name) {
    if (name.empty()) return;
    if (std::find(layers.begin(), layers.end(), name) == layers.end()) {
        layers.push_back(name);
    }
}

} // namespace

bool is_grid_property(const std::string& property) {
    static const std::unordered_set<std::string> kNames = {
        "grid-template-columns", "grid-template-rows", "grid-auto-columns", "grid-auto-rows",
        "grid-template", "grid-template-areas", "grid", "grid-auto-flow",
        "grid-column-start", "grid-column-end", "grid-row-start", "grid-row-end",
        "grid-column", "grid-row", "grid-area",
    };
    return kNames.count(property) != 0;
}

bool css_keyword_value_is_valid(std::string_view property, std::string_view value) {
    using Keywords = std::unordered_set<std::string_view>;
    static const std::unordered_map<std::string_view, Keywords> s_keyword_values = [] {
        std::unordered_map<std::string_view, Keywords> values;
        const auto add = [&](std::string_view name, std::initializer_list<std::string_view> keywords) {
            values.emplace(name, Keywords(keywords.begin(), keywords.end()));
        };
        add("outline-style", {"none", "hidden", "dotted", "dashed", "solid", "double", "groove", "ridge",
                               "inset", "outset", "auto"});
        add("display", {"block", "inline", "inline-block", "flex", "inline-flex", "grid", "inline-grid", "none",
                         "contents", "table", "inline-table", "table-row", "table-cell", "table-row-group",
                         "table-header-group", "table-footer-group", "table-column", "table-column-group",
                         "table-caption", "list-item", "flow-root", "run-in", "ruby"});
        // CSS Display 3 §2: `display` is two keywords, an outside one and an
        // inside one or a legacy single-keyword equivalent of the pair. The
        // two-keyword forms are what a page writes when it means exactly what
        // it says (`inline flex`, `block flow-root`); the legacy names above
        // stay, because they are still what the computed value is serialised
        // as wherever the pair has one (see `css_display_pair`).
        // The set holds `string_view`s, so every one of these must point at
        // storage that outlives it: literals, never a `std::string` built in
        // the loop (a view into one dangles, and the property then takes
        // nothing at all — which is exactly what the first attempt did).
        for (const char* pair : {"block flow", "block flow-root", "block flex", "block grid", "block table",
                                 "block ruby", "block list-item",
                                 "inline flow", "inline flow-root", "inline flex", "inline grid", "inline table",
                                 "inline ruby", "inline list-item"}) {
            values["display"].insert(pair);
        }
        add("position", {"static", "relative", "absolute", "fixed", "sticky"});
        add("visibility", {"visible", "hidden", "collapse"});
        add("float", {"left", "right", "none", "inline-start", "inline-end"});
        add("clear", {"left", "right", "both", "none", "inline-start", "inline-end"});
        add("box-sizing", {"content-box", "border-box"});
        const Keywords overflow = {"visible", "hidden", "scroll", "auto", "clip"};
        values.emplace("overflow-x", overflow);
        values.emplace("overflow-y", overflow);
        add("overflow-anchor", {"auto", "none"});
        add("flex-direction", {"row", "row-reverse", "column", "column-reverse"});
        add("flex-wrap", {"nowrap", "wrap", "wrap-reverse"});
        add("list-style-position", {"inside", "outside"});
        add("text-align", {"left", "right", "center", "justify", "start", "end", "match-parent", "-webkit-center"});
        add("font-style", {"normal", "italic", "oblique"});
        add("text-transform", {"none", "capitalize", "uppercase", "lowercase", "full-width"});
        // CSS Text Decoration 3 §2.3: the style of the three decoration lines is
        // one of five keywords, and this engine had no grammar for it, so
        // `text-decoration-style: red`, `2px` and `solid dashed` were
        // declarations (Phase 1423).
        add("text-decoration-style", {"solid", "double", "dotted", "dashed", "wavy"});
        add("table-layout", {"auto", "fixed"});
        add("border-collapse", {"separate", "collapse"});
        add("empty-cells", {"show", "hide"});
        add("caption-side", {"top", "bottom", "block-start", "block-end", "inline-start", "inline-end"});
        add("writing-mode", {"horizontal-tb", "vertical-rl", "vertical-lr", "sideways-rl", "sideways-lr",
                              "lr", "lr-tb", "rl", "rl-tb", "tb", "tb-rl"});
        add("direction", {"ltr", "rtl"});
        add("unicode-bidi", {"normal", "embed", "isolate", "bidi-override", "isolate-override", "plaintext"});
        add("mix-blend-mode", {"normal", "multiply", "screen", "overlay", "darken", "lighten", "color-dodge",
                                "color-burn", "hard-light", "soft-light", "difference", "exclusion", "hue",
                                "saturation", "color", "luminosity", "plus-lighter"});
        add("isolation", {"auto", "isolate"});
        add("object-fit", {"fill", "contain", "cover", "none", "scale-down"});
        add("white-space", {"normal", "pre", "nowrap", "pre-wrap", "pre-line", "break-spaces"});
        add("word-break", {"normal", "break-all", "keep-all", "break-word"});
        add("overflow-wrap", {"normal", "break-word", "anywhere"});
        add("hyphens", {"none", "manual", "auto"});
        add("vertical-align", {"baseline", "sub", "super", "text-top", "text-bottom", "middle", "top", "bottom"});
        add("pointer-events", {"auto", "none", "visiblepainted", "visiblefill", "visiblestroke", "visible", "painted",
                               "fill", "stroke", "all", "bounding-box"});
        add("mask-repeat", {"repeat", "no-repeat", "repeat-x", "repeat-y", "space", "round"});
        add("user-select", {"auto", "text", "none", "contain", "all"});
        // CSS Flexbox §3.1.1 keeps the legacy `-webkit-box-orient` as a
        // property of its own (Phase 962): the two axis keywords name the
        // same orientations the physical ones do, and both references take
        // all four and nothing else.
        add("-webkit-box-orient", {"horizontal", "vertical", "inline-axis", "block-axis"});
        add("resize", {"none", "both", "horizontal", "vertical", "block", "inline"});
        add("list-style-type", {"none", "disc", "circle", "square", "decimal", "decimal-leading-zero", "lower-roman",
                                 "upper-roman", "lower-alpha", "upper-alpha", "lower-latin", "upper-latin", "lower-greek",
                                 "georgian", "armenian", "disclosure-open", "disclosure-closed"});
        add("background-repeat", {"repeat", "repeat-x", "repeat-y", "no-repeat", "space", "round"});
        // `<repeat-style>` is one keyword or two (CSS Backgrounds 3 §3.4), and
        // the two-word form is what a page writes when its axes differ — and
        // what `round round` is, which every `background-repeat-round-*` pair
        // states. The set holds `string_view`s, so these point at literals.
        for (const char* pair : {"repeat no-repeat", "no-repeat repeat", "repeat repeat",
                                 "no-repeat no-repeat", "space space", "round round",
                                 "space repeat", "round repeat", "space no-repeat", "round no-repeat",
                                 "repeat space", "repeat round", "no-repeat space", "no-repeat round",
                                 "space round", "round space"}) {
            values["background-repeat"].insert(pair);
        }
        // CSS Masking uses the same <repeat-style> grammar as backgrounds.
        values["mask-repeat"] = values["background-repeat"];
        add("background-attachment", {"scroll", "fixed", "local"});
        add("background-clip", {"border-box", "padding-box", "content-box", "text"});
        add("background-origin", {"border-box", "padding-box", "content-box"});
        add("appearance", {"none", "auto", "button", "textfield", "menulist", "checkbox", "radio", "searchfield",
                            "textarea", "listbox"});
        add("touch-action", {"auto", "none", "manipulation", "pan-x", "pan-y", "pan-left", "pan-right", "pan-up",
                             "pan-down", "pinch-zoom"});
        add("scroll-behavior", {"auto", "smooth"});
        add("image-rendering", {"auto", "smooth", "high-quality", "crisp-edges", "pixelated"});
        // SVG 2 §11.3. `text-rendering` has these four and nothing else.
        add("text-rendering", {"auto", "optimizespeed", "optimizelegibility", "geometricprecision"});
        add("justify-content", {"normal", "flex-start", "flex-end", "center", "space-between", "space-around",
                                "space-evenly", "stretch", "start", "end", "left", "right"});
        add("align-items", {"normal", "stretch", "flex-start", "flex-end", "center", "baseline", "start", "end",
                            "self-start", "self-end"});
        add("align-self", {"auto", "normal", "stretch", "flex-start", "flex-end", "center", "baseline", "start", "end",
                           "self-start", "self-end"});
        add("align-content", {"normal", "flex-start", "flex-end", "center", "space-between", "space-around", "space-evenly",
                              "stretch", "start", "end", "baseline"});
        add("justify-items", {"normal", "stretch", "start", "end", "center", "left", "right", "baseline", "self-start",
                              "self-end"});
        add("cursor", {"auto", "default", "none", "context-menu", "help", "pointer", "progress", "wait", "cell", "crosshair",
                       "text", "vertical-text", "alias", "copy", "move", "no-drop", "not-allowed", "grab", "grabbing",
                       "e-resize", "n-resize", "ne-resize", "nw-resize", "s-resize", "se-resize", "sw-resize", "w-resize",
                       "ew-resize", "ns-resize", "nesw-resize", "nwse-resize", "col-resize", "row-resize", "all-scroll",
                       "zoom-in", "zoom-out"});
        return values;
    }();

    std::string name = ascii_lower(css_trim_view(property));
    if (name == "-webkit-appearance") name = "appearance";
    if (name == "font-variant-ligatures") {
        const std::string lower = ascii_lower(css_trim_view(value));
        if (lower.empty()) return false;
        if (lower == "inherit" || lower == "initial" || lower == "unset" || lower == "revert" || lower == "revert-layer") {
            return true;
        }
        if (css_holds_var_function(value) && css_is_declaration_value(value)) return true;
        if (lower == "normal" || lower == "none") return true;
        bool seen_common = false, seen_disc = false, seen_hist = false, seen_ctx = false;
        std::size_t i = 0, count = 0;
        while (i < lower.size()) {
            while (i < lower.size() && css_is_space(lower[i])) ++i;
            if (i >= lower.size()) break;
            std::size_t j = i;
            while (j < lower.size() && !css_is_space(lower[j])) ++j;
            const std::string_view tok = std::string_view(lower).substr(i, j - i);
            i = j;
            ++count;
            if (tok == "common-ligatures" || tok == "no-common-ligatures") {
                if (seen_common) return false;
                seen_common = true;
            } else if (tok == "discretionary-ligatures" || tok == "no-discretionary-ligatures") {
                if (seen_disc) return false;
                seen_disc = true;
            } else if (tok == "historical-ligatures" || tok == "no-historical-ligatures") {
                if (seen_hist) return false;
                seen_hist = true;
            } else if (tok == "contextual" || tok == "no-contextual") {
                if (seen_ctx) return false;
                seen_ctx = true;
            } else {
                return false;
            }
        }
        return count > 0;
    }
    if (name == "font-variant-caps") {
        // CSS Fonts 4 §6.2: one keyword from a closed list, or a CSS-wide one.
        // `font-variant`'s other components (`historical-forms`, `lining-nums`,
        // ...) are not values of this property, and neither is a second word.
        const std::string lower = ascii_lower(css_trim_view(value));
        if (lower.empty()) return false;
        if (lower == "inherit" || lower == "initial" || lower == "unset" || lower == "revert" ||
            lower == "revert-layer") {
            return true;
        }
        if (css_holds_var_function(value) && css_is_declaration_value(value)) return true;
        return lower == "normal" || lower == "small-caps" || lower == "all-small-caps" ||
               lower == "petite-caps" || lower == "all-petite-caps" || lower == "unicase" ||
               lower == "titling-caps";
    }
    // Two properties whose grammars the keyword table cannot hold are read
    // after the guards below, so that the CSS-wide keywords and a `var()` are
    // answered as they are for every other property (Phase 1423: read before
    // them, `text-underline-position: inherit` and `text-overflow: var(--o)`
    // were dropped from a rule and from a condition).
    const bool own_grammar =
        name == "text-underline-position" || name == "text-overflow" ||
        name == "contain" || name == "will-change" || name == "quotes" ||
        name == "counter-increment" || name == "counter-reset" ||
        (name.size() > 13 && name.substr(0, 13) == "font-variant-");
    const auto found = s_keyword_values.find(name);
    if (found == s_keyword_values.end() && !own_grammar) return true;


    const std::string lower = ascii_lower(css_trim_view(value));
    if (lower.empty()) return false;

    if (lower == "inherit" || lower == "initial" || lower == "unset" || lower == "revert" || lower == "revert-layer") {
        return true;
    }
    // CSS Variables 1 §3.1: a value that holds a `var()` function is valid
    // at parse time whatever the property's grammar says, so `display:
    // var(--x) nonsense` is kept by Chromium 158 -- the grammar is the one
    // after substitution, at computed-value time. The whole value still has
    // to be a `<declaration-value>`: `var(--c); extra` and `var(--c) ]` are
    // refused by both references.
    if (css_holds_var_function(value) && css_is_declaration_value(value)) return true;
    // `text-underline-position` (CSS Text Decoration 4 §2.3) is not a keyword
    // of the table because two of its words may stand together in either
    // order: `auto`, `from-font`, or one of `under`, `left` and `right` --
    // `under` beside exactly one of `left`/`right`, whichever is written
    // first. `left right`, a repeated word and a third word are no value, and
    // the whitespace between the two words does not count (`under   left` is
    // the value `under left`) -- Chromium 158, Phase 1423.

    if (name == "contain") {
        const std::string lower = ascii_lower(css_trim_view(value));
        if (lower == "none" || lower == "strict" || lower == "content") return true;
        const auto parts = split_top_level(lower, ' ');
        if (parts.empty()) return false;
        std::unordered_set<std::string> seen;
        for (const auto& part : parts) {
            const std::string_view trimmed = css_trim_view(part);
            if (trimmed.empty()) continue;
            if (trimmed != "size" && trimmed != "inline-size" && trimmed != "layout" && trimmed != "style" && trimmed != "paint") return false;
            if (!seen.insert(std::string(trimmed)).second) return false;
        }
        if (seen.count("size") && seen.count("inline-size")) return false;
        return true;
    }
    if (name == "will-change") {
        const std::string lower = ascii_lower(css_trim_view(value));
        if (lower == "auto") return true;
        const auto parts = split_top_level(lower, ',');
        if (parts.empty()) return false;
        for (const auto& part : parts) {
            const std::string token = collapse_unquoted_space(css_trim_view(part));
            if (token.empty() || token == "auto" || token == "default" || token == "inherit" || token == "initial" || token == "unset") return false;
            for (std::size_t i = 0; i < token.size(); ++i) {
                const char c = token[i];
                const bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
                if (!ok) return false;
                if (i == 0 && (c >= '0' && c <= '9')) return false;
            }
            if (token[0] == '-' && token.size() == 1) return false;
        }
        return true;
    }
    if (name == "quotes") {
        const std::string lower = ascii_lower(css_trim_view(value));
        if (lower == "none" || lower == "auto") return true;
        const auto parts = split_top_level(value, ' ');
        int count = 0;
        for (const auto& part : parts) {
            const std::string_view trimmed = css_trim_view(part);
            if (trimmed.empty()) continue;
            if (trimmed.size() < 2) return false;
            if (trimmed.front() != '"' && trimmed.front() != '\'') return false;
            const char quote = trimmed.front();
            std::size_t at = 1;
            while (at < trimmed.size()) {
                const char c = trimmed[at];
                if (c == '\\' && at + 1 < trimmed.size()) { at += 2; continue; }
                if (c == quote) break;
                ++at;
            }
            if (at + 1 != trimmed.size()) return false;
            ++count;
        }
        return count > 0 && count % 2 == 0;
    }
    if (name == "counter-increment" || name == "counter-reset") {
        const std::string lower = ascii_lower(css_trim_view(value));
        if (lower == "none") return true;
        const auto parts = split_top_level(lower, ' ');
        if (parts.empty()) return false;
        bool valid = false;
        for (const auto& part : parts) {
            const std::string token = collapse_unquoted_space(css_trim_view(part));
            if (token.empty()) continue;
            bool is_integer = true;
            for (std::size_t i = 0; i < token.size(); ++i) {
                if (i == 0 && (token[i] == '+' || token[i] == '-')) continue;
                if (token[i] < '0' || token[i] > '9') is_integer = false;
            }
            if (is_integer && token != "+" && token != "-") continue;
            if (token == "none" || token == "default" || token == "inherit" || token == "initial" || token == "unset") return false;
            for (std::size_t i = 0; i < token.size(); ++i) {
                const char c = token[i];
                const bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
                if (!ok) return false;
                if (i == 0 && (c >= '0' && c <= '9')) return false;
            }
            if (token[0] == '-' && token.size() == 1) return false;
            valid = true;
        }
        return valid;
    }
    if (name.size() > 13 && name.substr(0, 13) == "font-variant-") {
        const std::string lower = ascii_lower(css_trim_view(value));
        if (lower == "normal") return true;
        if (name == "font-variant-caps") {
            return lower == "small-caps" || lower == "all-small-caps" || lower == "petite-caps" || lower == "all-petite-caps" || lower == "unicase" || lower == "titling-caps";
        }
        const auto parts = split_top_level(lower, ' ');
        if (parts.empty()) return false;
        std::unordered_set<std::string> seen;
        int groups_seen = 0;
        for (const auto& part : parts) {
            const std::string token = collapse_unquoted_space(css_trim_view(part));
            if (token.empty()) continue;
            if (token == "normal" || token == "none") return false;
            if (!seen.insert(token).second) return false;
            int group = -1;
            if (name == "font-variant-ligatures") {
                if (token == "common-ligatures" || token == "no-common-ligatures") group = 1;
                else if (token == "discretionary-ligatures" || token == "no-discretionary-ligatures") group = 2;
                else if (token == "historical-ligatures" || token == "no-historical-ligatures") group = 3;
                else if (token == "contextual" || token == "no-contextual") group = 4;
            } else if (name == "font-variant-numeric") {
                if (token == "lining-nums" || token == "oldstyle-nums") group = 1;
                else if (token == "proportional-nums" || token == "tabular-nums") group = 2;
                else if (token == "diagonal-fractions" || token == "stacked-fractions") group = 3;
                else if (token == "ordinal") group = 4;
                else if (token == "slashed-zero") group = 5;
            } else if (name == "font-variant-east-asian") {
                if (token == "jis78" || token == "jis83" || token == "jis90" || token == "jis04" || token == "simplified" || token == "traditional") group = 1;
                else if (token == "full-width" || token == "proportional-width") group = 2;
                else if (token == "ruby") group = 3;
            } else if (name == "font-variant-position") {
                if (token == "sub" || token == "super") group = 1;
            } else if (name == "font-variant-emoji") {
                if (token == "text" || token == "emoji" || token == "unicode") group = 1;
            } else if (name == "font-variant-alternates") {
                std::string t = token;
                if (t.find("stylistic(") == 0 || t.find("styleset(") == 0 || t.find("character-variant(") == 0 || t.find("swash(") == 0 || t.find("ornaments(") == 0 || t.find("annotation(") == 0) {
                    if (t.back() != ')') return false;
                    group = 1;
                } else if (t == "historical-forms") group = 1;
            }
            if (group == -1) return false;
            if (groups_seen & (1 << group)) return false;
            groups_seen |= (1 << group);
        }
        return true;
    }

    if (name == "text-underline-position") {
        const std::string lower_pos = ascii_lower(collapse_unquoted_space(css_trim_view(value)));
        if (lower_pos == "auto" || lower_pos == "from-font" || lower_pos == "under" ||
            lower_pos == "left" || lower_pos == "right") {
            return true;
        }
        // `[ [ under | from-font ] || [ left | right ] ]`: one word of each
        // group, in either order. `from-font left` is the pair the first cut
        // of this phase missed (Virel's trial, 27 December).
        return lower_pos == "under left" || lower_pos == "left under" ||
               lower_pos == "under right" || lower_pos == "right under" ||
               lower_pos == "from-font left" || lower_pos == "left from-font" ||
               lower_pos == "from-font right" || lower_pos == "right from-font";
    }
    // `text-overflow` (CSS Overflow 3 §5.1) is `clip`, `ellipsis` or one
    // string, and this Chromium keeps exactly one of them: `clip ellipsis`
    // and `ellipsis ellipsis` are refused, as `red` and `2px` are (Phase
    // 1423). The string keeps the case it was written in, so the raw value is
    // read here and not the lowercased one.
    if (name == "text-overflow") {
        const std::string_view trimmed = css_trim_view(value);
        if (trimmed.empty()) return false;
        if (trimmed.front() == '"' || trimmed.front() == '\'') {
            const char quote = trimmed.front();
            std::size_t at = 1;
            while (at < trimmed.size()) {
                const char c = trimmed[at];
                if (c == '\\' && at + 1 < trimmed.size()) { at += 2; continue; }
                if (c == quote) break;
                ++at;
            }
            return at + 1 == trimmed.size();
        }
        const std::string lower_overflow = ascii_lower(collapse_unquoted_space(trimmed));
        return lower_overflow == "clip" || lower_overflow == "ellipsis";
    }
    // `cursor` (CSS UI 4 §5.7): every entry but the last is an image, a
    // `url()` and an optional hot spot of two numbers, and the last is a
    // keyword of the table. The image's own text is not checked here.
    if (name == "cursor" && lower.find("url(") != std::string::npos) {
        const auto items = split_top_level(lower, ',');
        if (items.empty()) return false;
        for (std::size_t k = 0; k + 1 < items.size(); ++k) {
            const std::string_view item = css_trim_view(items[k]);
            if (item.size() < 4 || item.substr(0, 4) != "url(") return false;
            // The address runs to the `)` that closes the function: a `\)`
            // inside it quotes the paren and does not close it, so
            // `url(x\).png)` is one image and not a broken token (task 847).
            std::size_t close = std::string_view::npos;
            {
                std::size_t scan = 4;
                if (scan < item.size() && (item[scan] == '"' || item[scan] == '\'')) {
                    const char quote = item[scan++];
                    while (scan < item.size()) {
                        const char c = item[scan++];
                        if (c == '\\' && scan < item.size()) {
                            ++scan;
                            continue;
                        }
                        if (c == quote) break;
                    }
                    if (scan < item.size() && item[scan] == ')') close = scan;
                } else {
                    while (scan < item.size()) {
                        const char c = item[scan++];
                        if (c == '\\' && scan < item.size()) {
                            ++scan;
                            continue;
                        }
                        if (c == ')') {
                            close = scan - 1;
                            break;
                        }
                    }
                }
            }
            if (close == std::string_view::npos) return false;
            std::size_t p = close + 1;
            std::size_t numbers = 0;
            while (p < item.size()) {
                while (p < item.size() && item[p] == ' ') ++p;
                if (p >= item.size()) break;
                const std::size_t start = p;
                while (p < item.size() && item[p] != ' ') ++p;
                const std::string_view token = item.substr(start, p - start);
                if (token.empty() || token.find_first_not_of("0123456789.") != std::string_view::npos) return false;
                ++numbers;
            }
            if (numbers != 0 && numbers != 2) return false;
        }
        return found->second.count(ascii_lower(css_trim_view(items.back()))) != 0;
    }
    // A list property (one entry per layer, CSS Backgrounds 3 §3.3, §3.7 and
    // §3.8): every entry is a keyword of its own, and an empty entry is
    // invalid.
    if (name == "background-clip" || name == "background-origin" ||
        name == "background-repeat" || name == "mask-repeat" || name == "background-attachment") {
        for (const auto item : split_top_level(lower, ',')) {
            // CSS whitespace between the two mask axes is not significant.
            const std::string entry = name == "mask-repeat" ? collapse_unquoted_space(item)
                                                            : ascii_lower(css_trim_view(item));
            if (found->second.count(entry) == 0) return false;
        }
        return true;
    }
    // `font-style` is the one property of this table whose value can be two
    // words (CSS Fonts 4 §2.3): `oblique` and an angle of its own. Until Phase
    // 1329 the table held the bare keyword alone, so `oblique 10deg` -- a
    // value Chromium 158 keeps -- failed the grammar and the declaration was
    // dropped before the cascade saw it.
    if (name == "font-style") {
        if (lower.rfind("oblique ", 0) == 0) {
            return css_oblique_angle_degrees(std::string_view(lower).substr(7), nullptr);
        }
        return found->second.count(lower) != 0;
    }
    return found->second.count(lower) != 0;
}

CssParser::CssParser(std::string_view css) : m_css(css) {}

char CssParser::peek(size_t offset) const {
    if (m_cursor + offset >= m_css.size()) return '\0';
    return m_css[m_cursor + offset];
}

char CssParser::advance() {
    if (m_cursor >= m_css.size()) return '\0';
    return m_css[m_cursor++];
}

bool CssParser::match(char expected) {
    if (peek() == expected) {
        advance();
        return true;
    }
    return false;
}

void CssParser::consume_whitespace_and_comments() {
    while (m_cursor < m_css.size()) {
        if (css_is_space(peek())) {
            advance();
        } else if (peek() == '/' && peek(1) == '*') {
            advance(); advance();
            while (m_cursor < m_css.size() && !(peek() == '*' && peek(1) == '/')) {
                advance();
            }
            if (m_cursor < m_css.size()) {
                advance(); advance();
            }
        } else {
            break;
        }
    }
}

StyleSheet CssParser::parse(std::string_view css) {
    CssParser parser(css);
    return parser.parse_stylesheet();
}

/// The two-argument `CSS.supports(property, value)` reads the pair as one
/// declaration's text; the one-argument form reads a whole condition.
CssVarScan css_scan_var_functions(std::string_view value) {
    return scan_functions(value, false);
}

void install_css_declaration_validator(CssDeclarationValidator validator) {
    g_declaration_validator = validator;
}

bool CssParser::supports_declaration_text(std::string_view decl) {
    // The text is read as the parser reads a rule's declaration: escapes
    // decoded (`CSS.supports('color', 'v\\61r(--x)')` is true in Chromium 158)
    // and comments gone (`var(--x, /* ) */ red)` holds no close). A value that
    // holds a `url()` keeps its escapes and its comments: an escaped space or
    // parenthesis is content of the url token.
    const std::string raw(decl);
    const bool holds_url = ascii_lower(raw).find("url(") != std::string::npos;
    const std::string text = strip_css_comments(holds_url ? raw : css_decode_escapes(decl));
    CssParser parser("");
    return parser.supports_declaration(text);
}

// Whether the raw text's brackets pair with their own closers, an escape
// keeping the character after it from being a bracket and a quoted string
// keeping its own insides to itself. The condition is decoded before it is
// read -- `supports_clean_condition` turns `\\)` into `)` -- so a `)` that was
// escaped away would otherwise close a function it does not close:
// `CSS.supports('(color: var(--x\\) extra)')` is false in Chromium 158,
// where the decoded text would read a complete `var(--x)` and answer true.
bool supports_raw_balanced(std::string_view text) {
    int paren = 0, square = 0, curly = 0;
    char quote = '\0';
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (quote) {
            if (c == '\\' && i + 1 < text.size()) ++i;
            else if (c == quote) quote = '\0';
            continue;
        }
        // A comment holds no bracket of the condition's own: `(color: red)
        // /* ( */` is a condition, and both references answer it true.
        if (c == '/' && i + 1 < text.size() && text[i + 1] == '*') {
            i += 2;
            while (i + 1 < text.size() && !(text[i] == '*' && text[i + 1] == '/')) ++i;
            ++i;
            continue;
        }
        if (c == '\'' || c == '"') { quote = c; continue; }
        if (c == '\\' && i + 1 < text.size()) { ++i; continue; }
        if (c == '(') ++paren;
        else if (c == ')') { if (--paren < 0) return false; }
        else if (c == '[') ++square;
        else if (c == ']') { if (--square < 0) return false; }
        else if (c == '{') ++curly;
        else if (c == '}') { if (--curly < 0) return false; }
    }
    return paren == 0 && square == 0 && curly == 0 && quote == '\0';
}

bool CssParser::supports_condition(std::string_view condition) {
    return supports_condition_holds(condition);
}

bool CssParser::supports_condition_holds(std::string_view cond) {
    if (!supports_raw_balanced(cond)) return false;
    if (!supports_condition_valid(cond)) return false;
    // The condition is read against the engine's own feature knowledge, not
    // against any sheet, so an empty sheet is the parser this asks.
    const std::string_view no_sheet;
    CssParser parser(no_sheet);
    return parser.evaluate_supports_condition(cond, 0);
}

namespace {

bool import_is_space(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
}

// The `)` that closes the `(` at `open`, past nested parentheses and strings;
// npos when it never closes.
std::size_t import_close_paren(std::string_view text, std::size_t open) {
    int depth = 0;
    char quote = 0;
    for (std::size_t i = open; i < text.size(); ++i) {
        const char c = text[i];
        if (quote) {
            if (c == '\\' && i + 1 < text.size()) ++i;
            else if (c == quote) quote = 0;
            continue;
        }
        if (c == '"' || c == '\'') { quote = c; continue; }
        if (c == '(') ++depth;
        else if (c == ')' && --depth == 0) return i;
    }
    return std::string_view::npos;
}

std::string import_trim(std::string_view text) {
    std::size_t b = 0;
    std::size_t e = text.size();
    while (b < e && import_is_space(text[b])) ++b;
    while (e > b && import_is_space(text[e - 1])) --e;
    return std::string(text.substr(b, e - b));
}

} // namespace

bool CssParser::parse_import_conditions(std::string_view after_url, ImportConditions& out) {
    out = ImportConditions{};
    // Comments are trivia: `screen /*a*/` reads back as `screen` (task 947).
    std::string raw;
    for (std::size_t k = 0; k < after_url.size();) {
        if (after_url[k] == '/' && k + 1 < after_url.size() && after_url[k + 1] == '*') {
            const auto end = after_url.find("*/", k + 2);
            k = end == std::string_view::npos ? after_url.size() : end + 2;
            raw += ' ';
            continue;
        }
        raw += after_url[k++];
    }
    const std::string_view text(raw);
    std::size_t p = 0;
    const auto skip_space = [&] {
        while (p < text.size() && import_is_space(text[p])) ++p;
    };
    // `word` at `p`, ASCII case-insensitively, and then a boundary: the
    // keyword ends where a space, a `(` or the text does.
    const auto keyword_at = [&](std::string_view word) {
        if (p + word.size() > text.size()) return false;
        if (ascii_lower(text.substr(p, word.size())) != word) return false;
        const std::size_t e = p + word.size();
        return e == text.size() || import_is_space(text[e]) || text[e] == '(';
    };
    for (;;) {
        skip_space();
        // The order is `layer`, then `supports(...)`, then the media list: a
        // `layer` after a `supports(...)` is media, and the import does not apply.
        if (!out.layered && !out.supported && keyword_at("layer")) {
            const std::size_t after = p + 5;
            if (after < text.size() && text[after] == '(') {
                const std::size_t close = import_close_paren(text, after);
                if (close == std::string_view::npos) return false;
                const std::string name = import_trim(text.substr(after + 1, close - after - 1));
                // `layer()` names no layer: the browser reads it as media, and
                // the import stays valid (Chromium 158, measured).
                if (name.empty()) break;
                out.layered = true;
                out.layer = name;
                p = close + 1;
                continue;
            }
            out.layered = true;
            p = after;
            continue;
        }
        if (!out.supported && keyword_at("supports")) {
            std::size_t open = p + 8;
            while (open < text.size() && import_is_space(text[open])) ++open;
            if (open >= text.size() || text[open] != '(') break;
            const std::size_t close = import_close_paren(text, open);
            if (close == std::string_view::npos) return false;
            out.supports = import_trim(text.substr(open + 1, close - open - 1));
            if (out.supports.empty()) return false;
            out.supported = true;
            p = close + 1;
            continue;
        }
        break;
    }
    out.media = import_trim(text.substr(p));
    return true;
}

std::string CssParser::import_supports_condition(std::string_view as_written) {
    const std::string inner = import_trim(as_written);
    if (!inner.empty() && inner.front() == '(') return inner;
    // A function (`not(...)`, `selector(...)`) or the `not` word begins a
    // condition; anything else is a declaration, and reads as `(declaration)`.
    std::size_t k = 0;
    while (k < inner.size() && (std::isalnum(static_cast<unsigned char>(inner[k])) || inner[k] == '-' || inner[k] == '_')) ++k;
    if (k > 0 && k < inner.size() && (inner[k] == '(' || import_is_space(inner[k])) &&
        ascii_lower(inner.substr(0, k)) == "not") {
        return inner;
    }
    if (k > 0 && k < inner.size() && inner[k] == '(') return inner;
    return "(" + inner + ")";
}

namespace {

/// The top-level split of a `@supports` condition on the operator word:
/// `and` or `or` between two units, with parens and quotes keeping their
/// own insides to themselves. The same split
/// `CssParser::evaluate_supports_condition` does when it asks whether the
/// condition holds, kept here so the grammar check and the answer read the
/// text the same way.
std::vector<std::string_view> supports_split_op(std::string_view text, std::string_view op_word) {
    std::vector<std::string_view> parts;
    int paren_depth = 0;
    char quote = '\0';
    std::size_t start = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (quote) {
            if (c == '\\' && i + 1 < text.size()) ++i;
            else if (c == quote) quote = '\0';
            continue;
        }
        if (c == '\'' || c == '"') { quote = c; continue; }
        if (c == '(') { ++paren_depth; continue; }
        if (c == ')' && paren_depth > 0) { --paren_depth; continue; }
        if (paren_depth == 0 && i > start && i + op_word.size() < text.size()) {
            // The operator word needs whitespace after it — Chromium
            // refuses `(a)and(b)` from `insertRule` while it reads `(a)and
            // (b)` — and no identifier character before it, so `Aand` is
            // one identifier and not the keyword. Case is not spelling:
            // `AND` is `and`.
            if (!css_is_space(text[i + op_word.size()])) continue;
            const auto ident = [](char c) {
                return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_';
            };
            if (ident(text[i - 1])) continue;
            bool eq = true;
            for (std::size_t k = 0; k < op_word.size(); ++k) {
                if ((text[i + k] | 0x20) != op_word[k]) { eq = false; break; }
            }
            if (eq) {
                parts.push_back(text.substr(start, i - start));
                start = i + op_word.size();
                i = start - 1;
            }
        }
    }
    parts.push_back(text.substr(start));
    return parts;
}

/// Whether one parenthesis wraps the whole string: it opens first, closes
/// last, and every parenthesis between pairs up. An unclosed condition —
/// `@supports (display: grid { … }` — fails here.
bool supports_wraps_all(std::string_view s) {
    if (s.size() < 2 || s.front() != '(' || s.back() != ')') return false;
    int depth = 0;
    char quote = '\0';
    for (std::size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (quote) {
            if (c == '\\' && i + 1 < s.size()) ++i;
            else if (c == quote) quote = '\0';
            continue;
        }
        if (c == '\'' || c == '"') { quote = c; continue; }
        if (c == '(') ++depth;
        else if (c == ')') {
            if (--depth == 0) return i == s.size() - 1;
        }
    }
    return false;
}

/// Whether a `:` at no paren depth divides the string — the shape of a
/// declaration, `( <property>: <value> )`. The value's grammar is not asked
/// here: a declaration the value parser refuses is still a supported
/// *syntax*, and both references keep such a block and answer it false.
bool supports_has_declaration_colon(std::string_view s) {
    int depth = 0;
    char quote = '\0';
    for (std::size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (quote) {
            if (c == '\\' && i + 1 < s.size()) ++i;
            else if (c == quote) quote = '\0';
            continue;
        }
        if (c == '\'' || c == '"') { quote = c; continue; }
        if (c == '(') ++depth;
        else if (c == ')' && depth > 0) --depth;
        else if (c == ':' && depth == 0) return true;
    }
    return false;
}

/// One `<supports-in-parens>`: a parenthesised condition or declaration,
/// `selector( … )`, or any other function — the general-enclosed form a
/// feature test like `font-tech( … )` takes. A bare identifier (`garbage`,
/// `screen`) is not one, and neither is anything unclosed.
bool supports_unit_valid(std::string_view s, int depth) {
    if (depth > 64) return false;
    s = css_trim_view(s);
    if (s.empty()) return false;
    // Every bracket kind pairs, and none closes before it opens: the
    // tokenizer's own case — `(--v: [)` and `selector(div))` are not
    // conditions, and `insertRule` throws on them as both references do.
    {
        int paren = 0, square = 0, curly = 0;
        char quote = '\0';
        for (std::size_t i = 0; i < s.size(); ++i) {
            const char c = s[i];
            if (quote) {
                if (c == '\\' && i + 1 < s.size()) ++i;
                else if (c == quote) quote = '\0';
                continue;
            }
            if (c == '\'' || c == '"') { quote = c; continue; }
            // An escape keeps the character after it from being a bracket:
            // `(color: var(--x\\) extra)` has no closing paren of its own, so
            // it is not a condition and keeps no block, as Chromium 158
            // answers it.
            if (c == '\\' && i + 1 < s.size()) { ++i; continue; }
            if (c == '(') ++paren;
            else if (c == ')') { if (--paren < 0) return false; }
            else if (c == '[') ++square;
            else if (c == ']') { if (--square < 0) return false; }
            else if (c == '{') ++curly;
            else if (c == '}') { if (--curly < 0) return false; }
        }
        if (paren != 0 || square != 0 || curly != 0) return false;
    }
    // A `not` in an operand's place is not one: `not ( … )` is a condition
    // of its own at the front of a condition — `supports_condition_valid`
    // reads it there — but `(a) and not (b)` and `not not ( … )` are not
    // conditions at all, and both references throw on them from
    // `insertRule`.
    if (s.front() == '(') {
        if (!supports_wraps_all(s)) return false;
        // Any balanced parentheses is a `<supports-in-parens>`: what the
        // inner text means is the evaluator's question. Both references
        // keep `(foo)`, `()`, `(1px)` and `(display)` in the sheet with
        // their text and answer the condition false, and `not` of them
        // true.
        return true;
    }
    if (s.front() == '@') return false;
    // `selector( … )`: the function's shape is the grammar's ask — the
    // selector inside is parsed when the condition is answered, not when
    // the block is admitted, so an unknown pseudo-class keeps the block as
    // both references keep it, and `selector()` with nothing in it is a
    // shape both keep too. The function must wrap the whole string:
    // `selector(div) and (display: grid)` begins with `selector(` and
    // ends with `)` and is not one function.
    if (s.size() >= 10 && ascii_lower(s.substr(0, 9)) == "selector(" && s.back() == ')') {
        int wrap = 0;
        for (std::size_t i = 8; i < s.size(); ++i) {
            if (s[i] == '(') ++wrap;
            else if (s[i] == ')' && --wrap == 0) return i == s.size() - 1;
        }
        return false;
    }
    // Any other function, wrapping the whole string: general-enclosed —
    // `not(display: nonsense)` and `font-tech( … )` take this form, and
    // both references keep the block and answer the condition false.
    const std::size_t open = s.find('(');
    if (open == std::string_view::npos || open == 0) return false;
    for (std::size_t i = 0; i < open; ++i) {
        const char c = s[i];
        // An identifier's characters — and an identifier may hold what an
        // escape spelled: `an\d (foo)` is the function `an<CR>(foo)`,
        // which both references keep, where a raw space before the
        // parenthesis makes it not a function and both drop it.
        const bool ident_char = std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_';
        const bool escaped_in = c < 0x20 || static_cast<unsigned char>(c) >= 0x80;
        if (i == 0) {
            if (!(std::isalpha(static_cast<unsigned char>(c)) || c == '-' || c == '_' || escaped_in)) return false;
        } else if (!(ident_char || escaped_in)) {
            return false;
        }
    }
    // `url( … )` with no space is a URL token, not a function token, and
    // a URL token is not a `<supports-in-parens>`: `insertRule` throws on
    // `url(x)` as both references do.
    if (open == 3 && ascii_lower(s.substr(0, 3)) == "url") return false;
    int paren_depth = 0;
    char quote = '\0';
    for (std::size_t i = open; i < s.size(); ++i) {
        const char c = s[i];
        if (quote) {
            if (c == '\\' && i + 1 < s.size()) ++i;
            else if (c == quote) quote = '\0';
            continue;
        }
        if (c == '\'' || c == '"') { quote = c; continue; }
        if (c == '(') ++paren_depth;
        else if (c == ')') {
            if (--paren_depth == 0) return i == s.size() - 1 &&
                                            !css_trim_view(s.substr(open + 1, i - open)).empty();
        }
    }
    return false;
}

}  // namespace

namespace {

/// A condition read the way the tokenizer reads it, not as bare text: a
/// comment is no token and separates two — `(a)/**/and/**/(b)` is
/// `(a) and (b)`, `not/**/(foo)` is `not (foo)` — and an identifier is
/// its value however it is spelled: `a\6e d` is `and`, `o\r` is `or`,
/// `n\6f t` and `\not` are `not`, `d\69 splay` is `display`.
std::string supports_clean_condition(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    char quote = '\0';
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (quote) {
            out += c;
            if (c == '\\' && i + 1 < text.size()) out += text[++i];
            else if (c == quote) quote = '\0';
            continue;
        }
        if (c == '\'' || c == '"') {
            quote = c;
            out += c;
            continue;
        }
        // A comment inside an unquoted `url()` is content of that url token,
        // not a comment of the condition (CSS Syntax 3 §4.3.6):
        // `(display: var(--x, url(a/*q*/b)))` holds in Chromium 158, where
        // turning the comment into a space would make `url(a b)` a bad url
        // token and the declaration none. Copy the token whole, escapes and
        // its own comments included, as `strip_css_comments` already does for
        // the two-argument door; the validator asks the bad-url question of
        // the text this hands it.
        if ((c | 0x20) == 'u' && i + 3 < text.size() && text[i + 3] == '(' &&
            css_ends_in_url_function(std::string_view(text.data(), i + 3))) {
            std::size_t j = i + 4;
            int depth = 1;
            char inner_quote = '\0';
            while (j < text.size() && depth > 0) {
                const char d = text[j];
                if (inner_quote) {
                    if (d == '\\' && j + 1 < text.size()) { j += 2; continue; }
                    if (d == inner_quote) inner_quote = '\0';
                    ++j;
                    continue;
                }
                if (d == '"' || d == '\'') { inner_quote = d; ++j; continue; }
                if (d == '(') ++depth;
                else if (d == ')') --depth;
                ++j;
            }
            out.append(text.substr(i, j - i));
            i = j - 1;
            continue;
        }
        if (c == '/' && i + 1 < text.size() && text[i + 1] == '*') {
            i += 2;
            while (i + 1 < text.size() && !(text[i] == '*' && text[i + 1] == '/')) ++i;
            ++i;
            out += ' ';
            continue;
        }
        if (c == '\\') {
            if (i + 1 >= text.size()) break;
            const char next = text[i + 1];
            const auto hex = [](char h) -> unsigned {
                if (h >= '0' && h <= '9') return static_cast<unsigned>(h - '0');
                if (h >= 'a' && h <= 'f') return static_cast<unsigned>(h - 'a' + 10);
                return static_cast<unsigned>(h - 'A' + 10);
            };
            const auto is_hex = [](char h) {
                return (h >= '0' && h <= '9') || (h >= 'a' && h <= 'f') || (h >= 'A' && h <= 'F');
            };
            if (is_hex(next)) {
                unsigned val = 0;
                int digits = 0;
                std::size_t k = i + 1;
                while (k < text.size() && digits < 6 && is_hex(text[k])) {
                    val = val * 16 + hex(text[k]);
                    ++k;
                    ++digits;
                }
                // One whitespace after the digits is the escape's
                // terminator and is swallowed: `a\6e d` spells `and`.
                if (k < text.size() && css_is_space(text[k])) ++k;
                if (val == 0 || val > 0x10FFFF || (val >= 0xD800 && val <= 0xDFFF)) {
                    out += "\xEF\xBF\xBD";
                } else if (val <= 0x7F) {
                    out += static_cast<char>(val);
                } else if (val <= 0x7FF) {
                    out += static_cast<char>(0xC0 | (val >> 6));
                    out += static_cast<char>(0x80 | (val & 0x3F));
                } else if (val <= 0xFFFF) {
                    out += static_cast<char>(0xE0 | (val >> 12));
                    out += static_cast<char>(0x80 | ((val >> 6) & 0x3F));
                    out += static_cast<char>(0x80 | (val & 0x3F));
                } else {
                    out += static_cast<char>(0xF0 | (val >> 18));
                    out += static_cast<char>(0x80 | ((val >> 12) & 0x3F));
                    out += static_cast<char>(0x80 | ((val >> 6) & 0x3F));
                    out += static_cast<char>(0x80 | (val & 0x3F));
                }
                i = k - 1;
            } else if (next == '\n' || next == '\r') {
                ++i;
            } else {
                out += next;
                ++i;
            }
            continue;
        }
        out += c;
    }
    return out;
}

}  // namespace

bool CssParser::supports_condition_valid(std::string_view cond) {
    const std::string cleaned = supports_clean_condition(cond);
    std::string_view s = css_trim_view(cleaned);
    if (s.empty()) return false;
    // `not` is a keyword only before whitespace: `not (…)` is the negation,
    // `not(…)` is a function token, and a function of that name is
    // general-enclosed — kept, and false, as both references keep and
    // answer it.
    if (s.size() >= 4 && ((s[0] | 0x20) == 'n') && ((s[1] | 0x20) == 'o') && ((s[2] | 0x20) == 't') &&
        css_is_space(s[3])) {
        return supports_unit_valid(s.substr(4), 1);
    }
    // A chain is one operator throughout: `(a) and (b) or (c)` mixes the
    // two without parentheses and is not a condition at all — the split
    // leaves an `and` chain where a single unit is required, and the check
    // below fails it.
    for (const char* op : {"or", "and"}) {
        const auto parts = supports_split_op(s, op);
        if (parts.size() > 1) {
            for (const auto& part : parts) {
                if (!supports_unit_valid(part, 1)) return false;
            }
            return true;
        }
    }
    return supports_unit_valid(s, 1);
}

void CssParser::skip_at_rule_remainder() {
    char quote = '\0';
    while (m_cursor < m_css.size()) {
        char c = peek();
        if (quote) {
            advance();
            if (c == '\\' && m_cursor < m_css.size()) advance();
            else if (c == quote) quote = '\0';
            continue;
        }
        if (c == '\'' || c == '"') {
            quote = c;
            advance();
            continue;
        }
        if (c == '/' && peek(1) == '*') {
            advance(); advance();
            while (m_cursor < m_css.size() && !(peek() == '*' && peek(1) == '/')) advance();
            if (m_cursor < m_css.size()) { advance(); advance(); }
            continue;
        }
        if (c == ';') {
            advance();
            return;
        }
        if (c == '{') {
            int depth = 1;
            advance();
            while (m_cursor < m_css.size() && depth > 0) {
                char bc = advance();
                if (quote) {
                    if (bc == '\\' && m_cursor < m_css.size()) advance();
                    else if (bc == quote) quote = '\0';
                } else if (bc == '\'' || bc == '"') {
                    quote = bc;
                } else if (bc == '/' && peek() == '*') {
                    advance();
                    while (m_cursor < m_css.size() && !(peek() == '*' && peek(1) == '/')) advance();
                    if (m_cursor < m_css.size()) { advance(); advance(); }
                } else if (bc == '{') {
                    depth++;
                } else if (bc == '}') {
                    depth--;
                }
            }
            return;
        }
        advance();
    }
}

std::string CssParser::read_prelude_before_brace_or_semicolon() {
    std::string out;
    char quote = '\0';
    int paren = 0;
    while (m_cursor < m_css.size()) {
        char c = peek();
        if (quote) {
            out += advance();
            if (c == '\\' && m_cursor < m_css.size()) out += advance();
            else if (c == quote) quote = '\0';
            continue;
        }
        if (c == '\'' || c == '"') {
            quote = c;
            out += advance();
            continue;
        }
        if (c == '/' && peek(1) == '*') {
            advance(); advance();
            while (m_cursor < m_css.size() && !(peek() == '*' && peek(1) == '/')) advance();
            if (m_cursor < m_css.size()) { advance(); advance(); }
            if (!out.empty() && !css_is_space(out.back())) out += ' ';
            continue;
        }
        if (c == '(') { ++paren; out += advance(); continue; }
        if (c == ')' && paren > 0) { --paren; out += advance(); continue; }
        if (paren == 0 && (c == '{' || c == ';')) break;
        out += advance();
    }
    return out;
}

namespace {

// What `width` takes: the resolver's length units (StyleResolver's
// `parse_length`), a unitless number only as zero, a percentage, the
// width keywords, or a math/substitution function by shape — a condition
// cannot substitute either, and both references answer `nonsense` false
// and `1px` true (measured on the landing session's generated page, 10
// December 2026).
bool supports_length_value(std::string_view v) {
    v = css_trim_view(v);
    if (v.empty()) return false;
    const std::string lower = ascii_lower(v);
    static const std::unordered_set<std::string> keywords = {
        "auto", "inherit", "initial", "unset", "revert", "revert-layer",
        "min-content", "max-content", "fit-content"};
    if (keywords.count(lower)) return true;
    if (lower.rfind("fit-content(", 0) == 0 || lower.rfind("calc(", 0) == 0 ||
        css_begins_with_variable_call(v) || lower.rfind("env(", 0) == 0 ||
        lower.rfind("min(", 0) == 0 || lower.rfind("max(", 0) == 0 ||
        lower.rfind("clamp(", 0) == 0 ||
        // `attr()` substitutes a length wherever one is written, and both
        // references hold `(width: attr(x))` — measured 11 December 2026
        // against the landing page's six lost rows.
        lower.rfind("attr(", 0) == 0) {
        int depth = 0;
        std::size_t close = std::string_view::npos;
        for (std::size_t i = 0; i < v.size(); ++i) {
            if (v[i] == '(') ++depth;
            else if (v[i] == ')' && --depth == 0) { close = i; break; }
        }
        if (close != std::string_view::npos && close == v.size() - 1) {
            // Wraps whole. The inside must not end on an operator —
            // `(width: calc(1px + ))` is a calculation neither reference
            // takes, and `not (width: calc(1px + ))` is true because of
            // that.
            const std::size_t openp = lower.find('(');
            const std::string_view inner = css_trim_view(v.substr(openp + 1, close - openp - 1));
            if (inner.empty()) return false;
            const char last = inner.back();
            return !(last == '+' || last == '-' || last == '*' || last == '/' || last == '(' ||
                     last == ',');
        }
        return false;
    }
    std::size_t i = 0;
    if (v[i] == '+' || v[i] == '-') ++i;
    std::size_t digits = 0;
    while (i < v.size() && (std::isdigit(static_cast<unsigned char>(v[i])) || v[i] == '.')) { ++i; ++digits; }
    if (digits == 0) return false;
    const std::string_view unit = v.substr(i);
    if (unit.empty()) {
        // A unitless number is a length only as zero.
        return css_trim_view(v) == "0" || css_trim_view(v) == "-0" ||
               css_trim_view(v) == "+0" || css_trim_view(v) == "0.0";
    }
    if (unit == "%") return true;
    static const std::unordered_set<std::string> units = {
        "px", "em", "rem", "ex", "ch", "pt", "pc", "in", "cm", "mm", "q",
        "vw", "dvw", "svw", "lvw", "vh", "dvh", "svh", "lvh",
        "vmin", "dvmin", "svmin", "lvmin", "vmax", "dvmax", "svmax", "lvmax"};
    return units.count(ascii_lower(unit)) > 0;
}

}  // namespace

bool CssParser::supports_declaration(std::string_view decl) const {
    auto colon = decl.find(':');
    if (colon == std::string_view::npos) return false;
    std::string prop = ascii_lower(css_trim_view(decl.substr(0, colon)));
    if (prop == "-webkit-appearance") prop = "appearance";
    std::string val = ascii_lower(css_trim_view(decl.substr(colon + 1)));
    // `!important` rides along in a condition's declaration — `(display:
    // grid !important)` holds in both references — and it is not part of the
    // value any table knows. Only a `!` at the top level is the flag: one
    // inside a `var()` the syntax has not closed is part of its arguments.
    const auto top_level_bang = [](std::string_view v) {
        int depth = 0;
        char q = '\0';
        for (std::size_t i = 0; i < v.size(); ++i) {
            const char c = v[i];
            if (q) {
                if (c == '\\' && i + 1 < v.size()) ++i;
                else if (c == q) q = '\0';
                continue;
            }
            if (c == '\\') { ++i; continue; }
            if (c == '\'' || c == '\"') { q = c; continue; }
            if (c == '(' || c == '[' || c == '{') ++depth;
            else if (c == ')' || c == ']' || c == '}') { if (depth > 0) --depth; }
            else if (c == '!' && depth == 0) return i;
        }
        return std::string_view::npos;
    };
    if (const auto bang = top_level_bang(val); bang != std::string_view::npos) {
        // What follows a top-level `!` has to be the priority itself: a `!` at
        // the top level is no part of a `<declaration-value>`, so
        // `var(--c) !bogus` and `var(--c) !` are no declaration at all, as
        // Chromium 158 answers them.
        std::string rest(ascii_lower(css_trim_view(std::string_view(val).substr(bang + 1))));
        if (rest != "important") return false;
        val = std::string(css_trim_view(std::string_view(val).substr(0, bang)));
    }
    if (prop.empty()) return false;
    // A custom property's value is any token sequence, empty included: `(--v:)`
    // is a declaration. Its name is a `<dashed-ident>` all the same, and a
    // `var()` the syntax does not allow is no declaration (Chromium 158
    // refuses `(--x: var())`, `var(x)`, `var(--x --y)`, `url(var(--x))`).
    if (prop.starts_with("--")) {
        if (!is_custom_property_name(prop)) return false;
        if (css_scan_var_functions(val) == CssVarScan::Broken) return false;
        if (css_holds_bad_url_token(val)) return false;  // §4.3.6, §5.4.1 (#1656)
        return true;
    }
    if (val.empty()) return false;

    // The style layer's parser answers when it is installed: the name as the
    // style object knows it and the value by the same grammars that decide
    // whether a rule keeps the declaration (CSS Conditional Rules 3,
    // "Definition of support"). A check of this function's own would be a
    // second answer to the question the page asks when it writes the rule.
    if (g_declaration_validator) return g_declaration_validator(prop, val);

    static const std::unordered_set<std::string> supported_props = {
        "display", "position", "float", "clear", "overflow", "overflow-x", "overflow-y",
        "box-sizing", "width", "height", "min-width", "max-width", "min-height", "max-height",
        "margin", "margin-top", "margin-right", "margin-bottom", "margin-left",
        "padding", "padding-top", "padding-right", "padding-bottom", "padding-left",
        "border", "border-top", "border-right", "border-bottom", "border-left",
        "border-width", "border-top-width", "border-right-width", "border-bottom-width", "border-left-width",
        "border-style", "border-top-style", "border-right-style", "border-bottom-style", "border-left-style",
        "border-color", "border-top-color", "border-right-color", "border-bottom-color", "border-left-color",
        "border-radius", "border-top-left-radius", "border-top-right-radius",
        "border-bottom-right-radius", "border-bottom-left-radius",
        "border-collapse", "border-spacing", "box-shadow", "outline", "outline-width", "outline-style", "outline-color",
        "top", "right", "bottom", "left", "inset", "z-index", "visibility", "opacity",
        "color", "background", "background-color", "background-image", "background-repeat",
        "background-position", "background-size",
        "font", "font-size", "font-weight", "font-style", "font-variant",
        "font-variant-ligatures", "font-kerning", "font-feature-settings", "font-family",
        "line-height", "letter-spacing", "text-align", "text-decoration", "text-decoration-line",
        "text-decoration-style", "text-decoration-color", "text-decoration-thickness", "text-underline-position",
        "text-decoration-skip-ink",
        "text-underline-offset", "text-transform", "white-space", "writing-mode",
        "list-style", "list-style-type", "list-style-position", "list-style-image",
        "flex", "flex-flow", "flex-direction", "flex-wrap", "flex-grow", "flex-shrink", "flex-basis",
        "justify-content", "align-items", "align-content", "align-self", "order",
        "gap", "row-gap", "column-gap", "grid-gap", "grid-row-gap", "grid-column-gap",
        "grid-template-columns", "grid-template-rows", "grid-template-areas", "grid-area",
        "grid-column", "grid-row", "grid-column-start", "grid-column-end", "grid-row-start", "grid-row-end",
        "transform", "transform-origin", "translate", "rotate", "scale", "clip", "clip-path", "filter", "backdrop-filter", "-webkit-backdrop-filter",
        "appearance",
        // Registered properties both references answer a condition on:
        // `size` is a `@page` property and `-webkit-box-flex` a
        // registered alias, and Chromium holds `(size: a4)` and
        // `(-webkit-box-flex: 1)` where an unregistered name —
        // `(bogus: 1)`, `(-webkit-unknown-thing: 1)` — is false in both.
        "size", "-webkit-box-flex",
        "overflow-anchor",
        "animation", "animation-name", "animation-duration", "animation-timing-function", "animation-iteration-count",
        "transition", "transition-property", "transition-duration", "transition-timing-function", "transition-delay",
        "contain", "cursor", "content", "pointer-events", "user-select", "vertical-align", "all",
        "mask-repeat",
        // Three text properties whose grammars the fallback below answers
        // itself (Phase 1423): `text-decoration-style` by the keyword table,
        // and `text-underline-position` and `text-overflow` by the two cases
        // the table cannot hold.
        "text-decoration-style", "text-underline-position", "text-overflow",
        "contain", "will-change", "quotes", "counter-increment", "counter-reset",
        "font-variant-caps", "font-variant-ligatures", "font-variant-numeric",
        "font-variant-east-asian", "font-variant-position", "font-variant-emoji", "font-variant-alternates"
    };
    if (!supported_props.count(prop)) return false;
    if (!css_keyword_value_is_valid(prop, val)) return false;

    if (prop == "display") {
        // Strip !important if present
        auto bang = val.find('!');
        if (bang != std::string::npos) val = std::string(css_trim_view(std::string_view(val).substr(0, bang)));
        static const std::unordered_set<std::string> disp = {
            "block", "inline", "inline-block", "flex", "inline-flex", "grid", "inline-grid",
            "table", "table-row", "table-cell", "table-row-group", "table-header-group",
            "table-footer-group", "none", "list-item", "contents", "inherit", "initial", "unset"
        };
        return disp.count(val) > 0;
    }
    // Two properties whose values have grammars the keyword table cannot
    // hold: a colour and a length. Both references answer `(color:
    // nonsense)` and `(width: nonsense)` false — and, under `not` and
    // `and`, the leniency the open row #922 leaves here inverts an answer
    // the references agree on, which is how the landing session's
    // generated page lost ten of them.
    if (prop == "color" || prop == "width") {
        auto bang = val.find('!');
        if (bang != std::string::npos) val = std::string(css_trim_view(std::string_view(val).substr(0, bang)));
        static const std::unordered_set<std::string> wide = {
            "inherit", "initial", "unset", "revert", "revert-layer"};
        if (wide.count(ascii_lower(val))) return true;
        if (prop == "width") {
            // A width takes no negative length: both references answer
            // `(width: -1px)` false, so `not (width: -1px)` holds —
            // measured on the landing session's pages, 11 December 2026.
            if (!val.empty() && val[0] == '-') return false;
            return supports_length_value(val);
        }
        CssColor parsed;
        return CssColor::parse(val, parsed);
    }
    // The margin shorthand takes a length, a percentage, `auto` or a
    // substitution in each of its up-to-four pieces, and nothing else:
    // both references answer `(margin: red)` false, so `not (margin: red)`
    // holds, while `(margin: -1px)` and `(margin: 1px 2px)` hold.
    if (prop == "margin") {
        for (const auto piece : split_top_level(val, ' ')) {
            const std::string_view one = css_trim_view(piece);
            if (one.empty()) continue;
            if (!supports_length_value(one)) return false;
        }
        return !val.empty();
    }
    // A z-index is an integer, `auto` or a substitution: both references
    // answer `(z-index: 1.5)` false, so `not (z-index: 1.5)` holds.
    if (prop == "z-index") {
        static const std::unordered_set<std::string> zauto = {
            "auto", "inherit", "initial", "unset", "revert", "revert-layer"};
        if (zauto.count(val)) return true;
        const std::size_t open = val.find('(');
        if (open != std::string::npos && open > 0 && val.back() == ')') {
            const std::string fn = ascii_lower(css_trim_view(std::string_view(val).substr(0, open)));
            if (fn == "calc" || fn == "var" || fn == "env" || fn == "min" || fn == "max" ||
                fn == "clamp" || fn == "attr")
                return true;
        }
        std::size_t i = (!val.empty() && (val[0] == '-' || val[0] == '+')) ? 1 : 0;
        if (i >= val.size()) return false;
        for (; i < val.size(); ++i) {
            if (!std::isdigit(static_cast<unsigned char>(val[i]))) return false;
        }
        return true;
    }
    return true;
}

bool CssParser::evaluate_supports_condition(std::string_view cond, int depth) const {
    if (depth > 64) return false;
    std::string cleaned = supports_clean_condition(cond);
    std::string_view s = css_trim_view(cleaned);
    if (s.empty()) return false;

    // Strip redundant outer parentheses if one pair spans the entire string.
    while (s.size() >= 2 && s.front() == '(' && s.back() == ')') {
        int paren_depth = 0;
        char quote = '\0';
        bool wraps_all = true;
        for (size_t i = 0; i < s.size(); ++i) {
            char c = s[i];
            if (quote) {
                if (c == '\\' && i + 1 < s.size()) ++i;
                else if (c == quote) quote = '\0';
                continue;
            }
            if (c == '\'' || c == '"') { quote = c; continue; }
            if (c == '(') ++paren_depth;
            else if (c == ')') {
                --paren_depth;
                if (paren_depth == 0 && i + 1 < s.size()) {
                    wraps_all = false;
                    break;
                }
            }
        }
        if (!wraps_all) break;
        std::string_view inner = css_trim_view(s.substr(1, s.size() - 2));
        // Only unwrap if inner itself is a boolean combination or another parens/not/selector,
        // NOT a bare "prop: val" declaration!
        if (inner.empty()) return false;
        const bool has_top_colon = [&] {
            int d = 0;
            char q = '\0';
            for (size_t i = 0; i < inner.size(); ++i) {
                char c = inner[i];
                if (q) {
                    if (c == '\\' && i + 1 < inner.size()) ++i;
                    else if (c == q) q = '\0';
                    continue;
                }
                if (c == '\'' || c == '"') { q = c; continue; }
                if (c == '(') ++d;
                else if (c == ')') --d;
                else if (d == 0 && c == ':') return true;
            }
            return false;
        }();
        if (has_top_colon) return supports_declaration(inner);
        s = inner;
    }

    // Split top-level " or " / " and "
    auto split_bool_op = [&](std::string_view text, std::string_view op_word) {
        std::vector<std::string_view> parts;
        int paren_depth = 0;
        char quote = '\0';
        size_t start = 0;
        for (size_t i = 0; i < text.size(); ++i) {
            char c = text[i];
            if (quote) {
                if (c == '\\' && i + 1 < text.size()) ++i;
                else if (c == quote) quote = '\0';
                continue;
            }
            if (c == '\'' || c == '"') { quote = c; continue; }
            if (c == '(') { ++paren_depth; continue; }
            if (c == ')' && paren_depth > 0) { --paren_depth; continue; }
            if (paren_depth == 0 && i > start && i + op_word.size() < text.size()) {
                // The same reading the grammar check does: whitespace
                // after the operator, no identifier character before it.
                if (!css_is_space(text[i + op_word.size()])) continue;
                const auto ident = [](char c) {
                    return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_';
                };
                if (ident(text[i - 1])) continue;
                bool eq = true;
                for (size_t k = 0; k < op_word.size(); ++k) {
                    if ((text[i + k] | 0x20) != op_word[k]) { eq = false; break; }
                }
                if (eq) {
                    parts.push_back(text.substr(start, i - start));
                    start = i + op_word.size();
                    i = start - 1;
                }
            }
        }
        parts.push_back(text.substr(start));
        return parts;
    };

    auto or_parts = split_bool_op(s, "or");
    if (or_parts.size() > 1) {
        for (auto part : or_parts) {
            if (evaluate_supports_condition(part, depth + 1)) return true;
        }
        return false;
    }

    auto and_parts = split_bool_op(s, "and");
    if (and_parts.size() > 1) {
        for (auto part : and_parts) {
            if (!evaluate_supports_condition(part, depth + 1)) return false;
        }
        return true;
    }

    // Leading "not "
    if (s.size() >= 4 && ((s[0] | 0x20) == 'n') && ((s[1] | 0x20) == 'o') &&
        ((s[2] | 0x20) == 't') && css_is_space(s[3])) {
        // What `not` negates is a `<supports-in-parens>`: a parenthesised
        // condition or feature, or a function token. `not garbage` is none of
        // them, and Chromium answers false to it rather than true by negating
        // an unknown word (`CSS.supports('(not garbage)')` is false).
        const std::string_view rest = css_trim_view(s.substr(3));
        if (rest.empty()) return false;
        if (rest.front() != '(') {
            std::size_t k = 0;
            while (k < rest.size() && (css_is_ident_char(rest[k]) || rest[k] == '-' || rest[k] == '_')) ++k;
            if (k == 0 || k >= rest.size() || rest[k] != '(') return false;
            // `not not ( … )` negates no operand either.
            if (ascii_lower(rest.substr(0, k)) == "not") return false;
        }
        return !evaluate_supports_condition(rest, depth + 1);
    }

    // selector(...)
    if (s.size() >= 10 && ascii_lower(s.substr(0, 9)) == "selector(" && s.back() == ')') {
        std::string_view inner = css_trim_view(s.substr(9, s.size() - 10));
        if (inner == ":host" || inner.starts_with(":host(")) return true;
        // `selector()` takes one complex selector: a top-level comma makes
        // a list, and both references answer such a condition false —
        // measured `selector(div, span)` and `selector(a, b)` false while
        // `selector(:is(div, span))` (the comma is inside) is true.
        int sel_depth = 0;
        char sel_quote = '\0';
        for (std::size_t i = 0; i < inner.size(); ++i) {
            const char c = inner[i];
            if (sel_quote) {
                if (c == '\\' && i + 1 < inner.size()) ++i;
                else if (c == sel_quote) sel_quote = '\0';
                continue;
            }
            if (c == '\'' || c == '"') { sel_quote = c; continue; }
            if (c == '(' || c == '[') ++sel_depth;
            else if (c == ')' || c == ']') --sel_depth;
            else if (c == ',' && sel_depth == 0) return false;
        }
        SelectorList tmp;
        return SelectorList::parse(inner, tmp);
    }

    // `font-tech( … )` and `font-format( … )` are productions of the
    // grammar itself, answered against the technologies and formats the
    // engine knows: Chromium 158 answers `font-tech(color-COLRv1)` and
    // `font-format(woff2)` true and `font-format(nonsense)` false, and
    // this engine is asked the same lists.
    {
        const std::size_t open = s.find('(');
        if (open != std::string_view::npos && open > 0 && s.back() == ')') {
            const std::string name = ascii_lower(css_trim_view(s.substr(0, open)));
            const std::string arg = ascii_lower(css_trim_view(s.substr(open + 1, s.size() - open - 2)));
            if (name == "font-tech") {
                static const std::unordered_set<std::string> techs = {
                    "color-colrv0", "color-colrv1", "color-svg", "color-sbix", "color-ebdt",
                    "features", "kern", "liga", "smcp", "variations"};
                return techs.count(arg) > 0;
            }
            if (name == "font-format") {
                static const std::unordered_set<std::string> formats = {
                    "collection", "embedded-opentype", "opentype", "sfnt", "truetype",
                    "woff", "woff2"};
                return formats.count(arg) > 0;
            }
        }
    }

    // Fallback: direct prop: val if parens were stripped externally
    if (s.find(':') != std::string_view::npos) {
        return supports_declaration(s);
    }
    return false;
}

namespace {

// ---- `@container` preludes (CSS Containment 3 §4.4) ----------------------
//
//     @container [ <container-name> ]? <container-condition> { … }
//
//     <container-condition> = not <query-in-parens>
//                           | <query-in-parens> [ [ and <query-in-parens> ]* | [ or <query-in-parens> ]* ]
//     <query-in-parens>     = ( <container-condition> ) | ( <size-feature> ) | <general-enclosed>
//
// Before this the prelude was cut from its first `(` to its last `)` and
// handed to the media query parser, which dropped a `not` and a name in
// front of it, and every part it did not know: a rule applied where the page
// said it must not. Here the whole prelude is read, and what cannot be
// evaluated is `Unknown`, which never applies.

/// A cursor over one prelude or one parenthesised group.
struct ContainerCursor {
    std::string_view text;
    size_t pos{0};

    bool eof() const { return pos >= text.size(); }
    void skip_spaces() {
        while (!eof() && css_is_space(text[pos])) ++pos;
    }
    bool at(char c) const { return !eof() && text[pos] == c; }

    /// Whether the keyword `word` is here, in any case, as a token of its
    /// own. `not(` is a function token, not the keyword, so a space (or the
    /// end of the text) must follow.
    bool at_keyword(std::string_view word) const {
        if (text.size() - pos < word.size()) return false;
        for (size_t i = 0; i < word.size(); ++i) {
            if (std::tolower(static_cast<unsigned char>(text[pos + i])) != word[i]) return false;
        }
        const size_t after = pos + word.size();
        return after >= text.size() || css_is_space(text[after]);
    }

    /// The identifier at the cursor, with its escapes decoded; false when
    /// there is none. A container name is case-sensitive, so nothing is
    /// folded here.
    bool read_ident(std::string& out) {
        skip_spaces();
        out.clear();
        const auto name_start = [](char c) {
            const auto u = static_cast<unsigned char>(c);
            return std::isalpha(u) != 0 || c == '_' || u >= 0x80;
        };
        const auto name_char = [](char c) {
            const auto u = static_cast<unsigned char>(c);
            return std::isalnum(u) != 0 || c == '_' || c == '-' || u >= 0x80;
        };
        if (eof()) return false;
        if (at('\\')) {
            if (!read_escape(out)) return false;
        } else if (name_start(text[pos])) {
            out += text[pos++];
        } else if (text[pos] == '-' && pos + 1 < text.size()
                   && (name_start(text[pos + 1]) || text[pos + 1] == '-' || text[pos + 1] == '\\')) {
            out += text[pos++];
        } else {
            return false;
        }
        while (!eof()) {
            if (at('\\')) {
                if (!read_escape(out)) return false;
            } else if (name_char(text[pos])) {
                out += text[pos++];
            } else {
                break;
            }
        }
        return true;
    }

    /// `\c`, or up to six hex digits and the one space that may end them.
    bool read_escape(std::string& out) {
        if (!at('\\')) return false;
        ++pos;
        if (eof()) return false;
        const auto hex = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        };
        if (hex(text[pos]) < 0) {
            out += text[pos++];
            return true;
        }
        unsigned code = 0;
        int digits = 0;
        while (!eof() && digits < 6 && hex(text[pos]) >= 0) {
            code = code * 16 + static_cast<unsigned>(hex(text[pos]));
            ++pos;
            ++digits;
        }
        if (!eof() && css_is_space(text[pos])) ++pos;
        // A stray escape can name a surrogate or a value past the end of
        // Unicode; the replacement character is what CSS says it becomes.
        if (code == 0 || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF)) code = 0xFFFD;
        if (code < 0x80) {
            out += static_cast<char>(code);
        } else if (code < 0x800) {
            out += static_cast<char>(0xC0 | (code >> 6));
            out += static_cast<char>(0x80 | (code & 0x3F));
        } else if (code < 0x10000) {
            out += static_cast<char>(0xE0 | (code >> 12));
            out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (code & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (code >> 18));
            out += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (code & 0x3F));
        }
        return true;
    }

    /// The text between the parentheses at the cursor, which is then passed.
    bool read_parens(std::string_view& inner) {
        if (!at('(')) return false;
        const size_t open = pos;
        int depth = 0;
        char quote = '\0';
        for (size_t i = pos; i < text.size(); ++i) {
            const char c = text[i];
            if (quote) {
                if (c == '\\') ++i;
                else if (c == quote) quote = '\0';
                continue;
            }
            if (c == '\\') {
                ++i;
                continue;
            }
            if (c == '\'' || c == '"') {
                quote = c;
                continue;
            }
            if (c == '(') {
                ++depth;
            } else if (c == ')' && --depth == 0) {
                inner = text.substr(open + 1, i - open - 1);
                pos = i + 1;
                return true;
            }
        }
        return false;
    }
};

/// A `<length>` as the value of a size feature: what `parse_media_length`
/// reads, with a unit that must be a length's. A percentage, a viewport unit
/// or a word is not one, and makes the feature unknown. `em` and `rem` are
/// read as 16px, as they are in a media query.
float parse_container_length(std::string_view raw) {
    const std::string_view sv = css_trim_view(raw);
    if (sv.empty()) return -1.0f;
    const std::string s(sv);
    std::size_t consumed = 0;
    float number = 0.0f;
    try {
        number = std::stof(s, &consumed);
    } catch (...) {
        return -1.0f;
    }
    if (!std::isfinite(number) || number < 0.0f) return -1.0f;
    const std::string unit = ascii_lower(css_trim_view(std::string_view(s).substr(consumed)));
    if (unit.empty() || unit == "px") return number;
    if (unit == "em" || unit == "rem") return number * 16.0f;
    if (unit == "pt") return number * (96.0f / 72.0f);
    if (unit == "pc") return number * 16.0f;
    if (unit == "in") return number * 96.0f;
    if (unit == "cm") return number * (96.0f / 2.54f);
    if (unit == "mm") return number * (96.0f / 25.4f);
    if (unit == "q") return number * (96.0f / 101.6f);
    return -1.0f;
}

void set_container_bound(MediaQuery& feature, bool block_axis, bool is_min, bool exclusive, float px) {
    if (block_axis) {
        if (is_min) {
            feature.min_height = px;
            feature.min_height_exclusive = exclusive;
        } else {
            feature.max_height = px;
            feature.max_height_exclusive = exclusive;
        }
    } else if (is_min) {
        feature.min_width = px;
        feature.min_width_exclusive = exclusive;
    } else {
        feature.max_width = px;
        feature.max_width_exclusive = exclusive;
    }
}

/// Whether `inner` is a `<container-condition>` rather than a size feature:
/// it opens with `not` or `(`, or joins two operands with `and` or `or`.
bool container_inner_is_condition(std::string_view inner) {
    const std::string_view text = css_trim_view(inner);
    if (text.empty()) return false;
    if (text.front() == '(') return true;
    if (text.size() > 3 && ascii_lower(text.substr(0, 3)) == "not" && css_is_space(text[3])) return true;
    int depth = 0;
    char quote = '\0';
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (quote) {
            if (c == '\\') ++i;
            else if (c == quote) quote = '\0';
            continue;
        }
        if (c == '\\') {
            ++i;
            continue;
        }
        if (c == '\'' || c == '"') {
            quote = c;
            continue;
        }
        if (c == '(') {
            ++depth;
            continue;
        }
        if (c == ')') {
            if (depth > 0) --depth;
            continue;
        }
        if (depth != 0 || !(c == 'a' || c == 'A' || c == 'o' || c == 'O')) continue;
        size_t j = i;
        std::string word;
        while (j < text.size() && std::isalpha(static_cast<unsigned char>(text[j])) != 0) {
            word += static_cast<char>(std::tolower(static_cast<unsigned char>(text[j])));
            ++j;
        }
        const bool before = i == 0 || css_is_space(text[i - 1]) || text[i - 1] == ')';
        const bool after = j >= text.size() || css_is_space(text[j]);
        if ((word == "and" || word == "or") && before && after) return true;
        i = j - 1;
    }
    return false;
}

/// The plain form, `<mf-name> : <mf-value>`. False when `text` is not one.
bool container_plain_feature(std::string_view text, ContainerCondition& out) {
    size_t colon = std::string_view::npos;
    int depth = 0;
    char quote = '\0';
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (quote) {
            if (c == '\\') ++i;
            else if (c == quote) quote = '\0';
            continue;
        }
        if (c == '\\') {
            ++i;
            continue;
        }
        if (c == '\'' || c == '"') {
            quote = c;
            continue;
        }
        if (c == '(') ++depth;
        else if (c == ')') {
            if (depth > 0) --depth;
        } else if (depth == 0 && c == ':' && colon == std::string_view::npos) {
            colon = i;
        }
    }
    if (colon == std::string_view::npos) return false;
    const std::string name = ascii_lower(css_trim_view(text.substr(0, colon)));
    const std::string_view value = css_trim_view(text.substr(colon + 1));
    if (name.empty() || name.find_first_of(" \t\r\n(") != std::string::npos) return false;
    bool block = false;
    int bound = -1; // 0 min, 1 max, 2 both
    if (name == "min-width" || name == "min-inline-size") bound = 0;
    else if (name == "max-width" || name == "max-inline-size") bound = 1;
    else if (name == "width" || name == "inline-size") bound = 2;
    else if (name == "min-height" || name == "min-block-size") { bound = 0; block = true; }
    else if (name == "max-height" || name == "max-block-size") { bound = 1; block = true; }
    else if (name == "height" || name == "block-size") { bound = 2; block = true; }
    out = ContainerCondition{};
    if (bound < 0) return true; // `aspect-ratio` and `orientation` ask for both sizes; any other name is a feature this engine does not have
    const float px = parse_container_length(value);
    if (px < 0.0f) return true; // a value that is not a length
    out.kind = ContainerCondition::Kind::Feature;
    out.block_axis = block;
    if (bound == 0 || bound == 2) set_container_bound(out.feature, block, true, false, px);
    if (bound == 1 || bound == 2) set_container_bound(out.feature, block, false, false, px);
    return true;
}

/// The range form, `<mf-range>`: `name op value`, `value op name` or
/// `value op name op value`, `op` being `<`, `<=`, `>`, `>=` or `=`; and the
/// boolean form, `(name)`, which is true when the size is not zero. False
/// when `text` is neither.
bool container_range_feature(std::string_view text, ContainerCondition& out) {
    std::vector<std::string> tokens;
    for (size_t i = 0; i < text.size();) {
        while (i < text.size() && css_is_space(text[i])) ++i;
        if (i >= text.size()) break;
        if (text[i] == '<' || text[i] == '>' || text[i] == '=') {
            std::string op(1, text[i++]);
            if (i < text.size() && text[i] == '=') op += text[i++];
            tokens.push_back(std::move(op));
        } else {
            const size_t start = i;
            while (i < text.size() && !css_is_space(text[i]) && text[i] != '<' && text[i] != '>' && text[i] != '=') ++i;
            tokens.push_back(std::string(text.substr(start, i - start)));
        }
    }
    // 0 the inline size, 1 the block size, -1 not a feature of a range.
    const auto axis_of = [](const std::string& name) -> int {
        const std::string lower = ascii_lower(name);
        if (lower == "width" || lower == "inline-size") return 0;
        if (lower == "height" || lower == "block-size") return 1;
        return -1;
    };
    const auto is_op = [](const std::string& op) {
        return op == "<" || op == "<=" || op == ">" || op == ">=" || op == "=";
    };
    const auto inverted = [](const std::string& op) -> std::string {
        if (op == "<=") return ">=";
        if (op == "<") return ">";
        if (op == ">=") return "<=";
        if (op == ">") return "<";
        return op;
    };
    const auto apply = [](MediaQuery& feature, bool block, const std::string& op, const std::string& value) -> bool {
        const float px = parse_container_length(value);
        if (px < 0.0f) return false;
        if (op == "=") {
            set_container_bound(feature, block, true, false, px);
            set_container_bound(feature, block, false, false, px);
        } else {
            set_container_bound(feature, block, op == ">=" || op == ">", op == ">" || op == "<", px);
        }
        return true;
    };
    out = ContainerCondition{};
    if (tokens.size() == 1) {
        const int axis = axis_of(tokens[0]);
        if (axis < 0) return true;
        out.kind = ContainerCondition::Kind::Feature;
        out.block_axis = axis == 1;
        set_container_bound(out.feature, out.block_axis, true, true, 0.0f);
        return true;
    }
    if (tokens.size() == 3) {
        int axis = axis_of(tokens[0]);
        std::string op = tokens[1];
        std::string value = tokens[2];
        if (axis < 0) {
            axis = axis_of(tokens[2]);
            op = inverted(op);
            value = tokens[0];
        }
        if (axis < 0) return true; // a feature this engine does not have
        if (!is_op(op)) return false;
        out.kind = ContainerCondition::Kind::Feature;
        out.block_axis = axis == 1;
        if (!apply(out.feature, out.block_axis, op, value)) out = ContainerCondition{};
        return true;
    }
    if (tokens.size() == 5) {
        const int axis = axis_of(tokens[2]);
        if (axis < 0) return true;
        if (!is_op(tokens[1]) || !is_op(tokens[3])) return false;
        out.kind = ContainerCondition::Kind::Feature;
        out.block_axis = axis == 1;
        if (!apply(out.feature, out.block_axis, inverted(tokens[1]), tokens[0])
            || !apply(out.feature, out.block_axis, tokens[3], tokens[4])) {
            out = ContainerCondition{};
        }
        return true;
    }
    return false;
}

bool parse_container_condition(ContainerCursor& cur, ContainerCondition& out);

/// `<query-in-parens>`. False when the text here is not one at all, which
/// makes the whole prelude invalid.
bool parse_container_query_in_parens(ContainerCursor& cur, ContainerCondition& out) {
    cur.skip_spaces();
    if (cur.eof()) return false;
    if (cur.at('(')) {
        std::string_view inner;
        if (!cur.read_parens(inner)) return false;
        if (container_inner_is_condition(inner)) {
            ContainerCursor sub{inner, 0};
            if (!parse_container_condition(sub, out)) return false;
            sub.skip_spaces();
            return sub.eof();
        }
        const std::string_view text = css_trim_view(inner);
        if (text.empty()) return false; // `()` is not a feature
        if (container_plain_feature(text, out)) return true;
        return container_range_feature(text, out);
    }
    // A function token: `style(…)`, `scroll-state(…)` or any other. That is
    // `<general-enclosed>`, which is unknown here.
    const size_t save = cur.pos;
    std::string name;
    if (cur.read_ident(name) && cur.at('(')) {
        std::string_view inner;
        if (!cur.read_parens(inner)) return false;
        out = ContainerCondition{};
        return true;
    }
    cur.pos = save;
    return false;
}

/// `<container-condition>`. False when it does not parse: `and` and `or`
/// cannot be mixed at one level, and each needs an operand after it.
bool parse_container_condition(ContainerCursor& cur, ContainerCondition& out) {
    cur.skip_spaces();
    if (cur.eof()) return false;
    out = ContainerCondition{};
    if (cur.at_keyword("not")) {
        cur.pos += 3;
        ContainerCondition operand;
        if (!parse_container_query_in_parens(cur, operand)) return false;
        out.kind = ContainerCondition::Kind::Not;
        out.children.push_back(std::move(operand));
    } else {
        ContainerCondition first;
        if (!parse_container_query_in_parens(cur, first)) return false;
        cur.skip_spaces();
        if (cur.eof()) {
            out = std::move(first);
            return true;
        }
        int op = 0; // 1 and, 2 or
        std::vector<ContainerCondition> operands;
        operands.push_back(std::move(first));
        while (!cur.eof()) {
            const int here = cur.at_keyword("and") ? 1 : cur.at_keyword("or") ? 2 : 0;
            if (here == 0 || (op != 0 && op != here)) return false;
            op = here;
            cur.pos += 3;
            ContainerCondition operand;
            if (!parse_container_query_in_parens(cur, operand)) return false;
            operands.push_back(std::move(operand));
            cur.skip_spaces();
        }
        out.kind = op == 1 ? ContainerCondition::Kind::And : ContainerCondition::Kind::Or;
        out.children = std::move(operands);
    }
    cur.skip_spaces();
    return cur.eof();
}

/// `[ <container-name> ]? <container-condition>`.
bool parse_container_query(std::string_view part, ContainerQuery& out) {
    ContainerCursor cur{part, 0};
    cur.skip_spaces();
    if (cur.eof()) return false;
    const size_t save = cur.pos;
    std::string word;
    const bool has_word = cur.read_ident(word);
    // A name is an identifier that is not one of the four keywords the
    // grammar excludes, and not a function: `side(` is a function token.
    if (has_word && !cur.at('(')) {
        const std::string lower = ascii_lower(word);
        if (lower != "not" && lower != "and" && lower != "or" && lower != "none") {
            out.name = word;
            cur.skip_spaces();
            if (cur.eof()) return true; // a bare name: any container of that name
        } else {
            cur.pos = save;
        }
    } else {
        cur.pos = save;
    }
    out.has_condition = true;
    return parse_container_condition(cur, out.condition);
}

} // namespace

ContainerPrelude parse_container_prelude(std::string_view prelude) {
    ContainerPrelude out;
    const std::string cleaned = strip_css_comments(prelude);
    if (css_trim_view(cleaned).empty()) {
        // `@container { … }`: neither a name nor a condition. The grammar
        // asks for one of them (`[ <container-name>? <container-query>? ]!`,
        // CSS Conditional 5 §5.4), so the at-rule is invalid and is dropped.
        // Phase 845 read it as any query container.
        out.valid = false;
        return out;
    }
    // A list of conditions, any of which makes the at-rule apply.
    for (const std::string_view part : split_top_level(cleaned, ',')) {
        ContainerQuery query;
        if (!parse_container_query(part, query)) {
            out.conditions.clear();
            out.valid = false;
            return out;
        }
        out.conditions.push_back(std::move(query));
    }
    return out;
}

StyleSheet CssParser::parse_stylesheet() {
    StyleSheet sheet;
    parse_stylesheet_blocks(sheet);
    return sheet;
}

void CssParser::parse_stylesheet_blocks(StyleSheet& sheet) {
    // Anonymous layers are distinct even when separate sheets are parsed by
    // separate CssParser instances. The leading '!' cannot be authored as a
    // layer identifier; the per-sheet counter keeps each block distinct.
    static std::atomic<std::size_t> next_layer_scope{0};
    const std::size_t layer_scope = next_layer_scope.fetch_add(1, std::memory_order_relaxed);
    struct BlockFrame {
        std::string layer;
        bool emit_rules{true};
        bool is_layer{false};
        bool stop_on_rbrace{true};
        size_t media_len_before{0};
        std::string added_media_key;
        size_t container_len_before{0};
        std::string added_container_key;
    };

    std::vector<BlockFrame> frames;
    frames.push_back({"", true, false, false, 0, "", 0, ""});
    std::vector<MediaQuery> active_media;
    std::vector<std::string> active_media_keys;
    std::vector<ContainerPrelude> active_container;
    std::vector<std::string> active_container_keys;

    auto pop_frame = [&]() {
        if (frames.size() <= 1) return;
        const BlockFrame frame = std::move(frames.back());
        frames.pop_back();
        if (frame.is_layer && frame.emit_rules && !frame.layer.empty()) {
            register_layer_name(sheet.layers, frame.layer);
        }
        if (active_media.size() > frame.media_len_before) {
            active_media.resize(frame.media_len_before);
            active_media_keys.resize(frame.media_len_before);
        }
        if (active_container.size() > frame.container_len_before) {
            active_container.resize(frame.container_len_before);
            active_container_keys.resize(frame.container_len_before);
        }
    };

    while (m_cursor < m_css.size()) {
        consume_whitespace_and_comments();
        if (m_cursor >= m_css.size()) break;
        if (peek() == '}') {
            advance();
            pop_frame();
            continue;
        }

        const bool emit_rules = frames.back().emit_rules;
        const std::string current_layer = frames.back().layer;

        if (peek() == '@') {
            advance(); // consume '@'
            std::string at_keyword;
            while (m_cursor < m_css.size() && (std::isalpha(static_cast<unsigned char>(peek())) || peek() == '-')) {
                at_keyword += static_cast<char>(std::tolower(static_cast<unsigned char>(advance())));
            }

            if (at_keyword == "keyframes" || at_keyword == "-webkit-keyframes") {
                consume_whitespace_and_comments();
                auto kf = parse_keyframes();
                if (emit_rules) sheet.keyframes.push_back(std::move(kf));
                continue;
            }

            if (at_keyword == "font-face") {
                consume_whitespace_and_comments();
                FontFaceRule face = parse_font_face();
                // A rule inside an `@media` that does not match, or a `@layer`
                // that is not in the layer order, declares nothing -- the same
                // gate every other rule here goes through.
                if (emit_rules && !face.family.empty() && !face.sources.empty()) {
                    sheet.font_faces.push_back(std::move(face));
                }
                continue;
            }

            if (at_keyword == "media") {
                consume_whitespace_and_comments();
                std::string media_query_str = read_prelude_before_brace_or_semicolon();
                if (match('{')) {
                    const size_t before_len = active_media.size();
                    std::string key(css_trim_view(media_query_str));
                    bool already = std::find(active_media_keys.begin(), active_media_keys.end(), key) != active_media_keys.end();
                    if (!already && active_media.size() < 64) {
                        active_media.push_back(parse_media_query(media_query_str));
                        active_media_keys.push_back(key);
                    }
                    frames.push_back({current_layer, emit_rules, false, true, before_len, already ? "" : std::move(key), active_container.size(), ""});
                } else if (peek() == ';') {
                    advance();
                }
                continue;
            }

            if (at_keyword == "container") {
                consume_whitespace_and_comments();
                std::string container_prelude = read_prelude_before_brace_or_semicolon();
                if (match('{')) {
                    const size_t before_len = active_container.size();
                    std::string key(css_trim_view(container_prelude));
                    bool already = std::find(active_container_keys.begin(), active_container_keys.end(), key) != active_container_keys.end();
                    // The prelude is read whole: a name, `not`, `and`, `or`
                    // and the features the engine cannot evaluate. One that
                    // does not parse makes the at-rule invalid, and an
                    // invalid at-rule is dropped -- its rules are not in the
                    // sheet at all. So is one nested deeper than 64, which
                    // used to be emitted with no condition at all.
                    ContainerPrelude prelude = parse_container_prelude(container_prelude);
                    const bool ok = emit_rules && prelude.valid && (already || active_container.size() < 64);
                    if (ok && !already) {
                        active_container.push_back(std::move(prelude));
                        active_container_keys.push_back(key);
                    }
                    frames.push_back({current_layer, ok, false, true, active_media.size(), "", before_len, already ? "" : std::move(key)});
                } else if (peek() == ';') {
                    advance();
                }
                continue;
            }

            if (at_keyword == "supports") {
                consume_whitespace_and_comments();
                std::string cond_str = read_prelude_before_brace_or_semicolon();
                if (match('{')) {
                    const bool ok = emit_rules && supports_condition_holds(cond_str);
                    frames.push_back({current_layer, ok, false, true, active_media.size(), "", active_container.size(), ""});
                } else if (peek() == ';') {
                    advance();
                }
                continue;
            }

            if (at_keyword == "layer") {
                consume_whitespace_and_comments();
                std::string prelude = read_prelude_before_brace_or_semicolon();
                if (match('{')) {
                    std::string layer_ident = std::string(css_trim_view(prelude));
                    if (layer_ident.empty()) {
                        layer_ident = "!anon-" + std::to_string(layer_scope) + "-" +
                                      std::to_string(m_anon_layer_counter++);
                    }
                    std::string qualified = current_layer.empty()
                                                ? layer_ident
                                                : current_layer + "." + layer_ident;
                    frames.push_back({std::move(qualified), emit_rules, true, true, active_media.size(), "", active_container.size(), ""});
                } else {
                    if (peek() == ';') advance();
                    if (emit_rules) {
                        for (auto part : split_top_level(prelude, ',')) {
                            std::string name(css_trim_view(part));
                            if (!name.empty()) {
                                std::string qualified = current_layer.empty()
                                                            ? name
                                                            : current_layer + "." + name;
                                register_layer_name(sheet.layers, qualified);
                            }
                        }
                    }
                }
                continue;
            }

            // Skip other @rules like @import, @charset, @font-face
            skip_at_rule_remainder();
            continue;
        }

        Rule rule = parse_rule();
        // The rule, then the rules nested in it, in source order, each under
        // the same layer and queries as the rule that holds it.
        std::vector<Rule> group;
        group.push_back(std::move(rule));
        for (Rule& nested : m_nested_rules) group.push_back(std::move(nested));
        m_nested_rules.clear();
        for (Rule& r : group) {
            if (!(emit_rules && !r.selectors.empty() && !r.declarations.empty())) continue;
            r.layer_name = current_layer;
            // What the rule carries is the nested at-rules' own conditions;
            // the block's go before them — outermost first, each applying.
            if (!active_media.empty()) {
                r.media_queries.insert(r.media_queries.begin(), active_media.begin(), active_media.end());
            }
            if (!active_container.empty()) {
                r.container_queries.insert(r.container_queries.begin(), active_container.begin(), active_container.end());
            }
            sheet.rules.push_back(std::move(r));
        }
    }

    while (frames.size() > 1) pop_frame();
}

namespace {

// Skips a quoted string or comment that starts at `i`, returning the index of
// its last character, or `i` when there is none.
std::size_t skip_string_or_comment(std::string_view text, std::size_t i) {
    const char c = text[i];
    if (c == '"' || c == '\'') {
        for (std::size_t j = i + 1; j < text.size(); ++j) {
            if (text[j] == '\\') { ++j; continue; }
            if (text[j] == c) return j;
        }
        return text.size() - 1;
    }
    if (c == '/' && i + 1 < text.size() && text[i + 1] == '*') {
        const std::size_t end = text.find("*/", i + 2);
        return end == std::string_view::npos ? text.size() - 1 : end + 1;
    }
    return i;
}

} // namespace

// Whether the `(` at `open` opens an unquoted `url(` token: the ident run
// ending at the bracket is exactly `url`, as `ends_with_url` reads it in
// `parse_declaration` and in the CSSOM's `parse_declarations`. Inside such
// a token (CSS Syntax 3 section 4.3.6) every character but `)` and a quote
// is text — a `{`, `[` or `(` there opens nothing, which is what keeps
// `--x: url(a{b); width: 40px` one declaration in Chromium 158 (Phase 1721).
static bool url_open_bracket(std::string_view text, std::size_t open, std::size_t bound) {
    std::size_t b = open;
    while (b > bound) {
        const unsigned char c = static_cast<unsigned char>(text[b - 1]);
        if (std::isalnum(c) || c == '-' || c == '_' || c >= 0x80) --b;
        else break;
    }
    if (open - b != 3) return false;
    return std::tolower(static_cast<unsigned char>(text[b])) == 'u' &&
           std::tolower(static_cast<unsigned char>(text[b + 1])) == 'r' &&
           std::tolower(static_cast<unsigned char>(text[b + 2])) == 'l';
}

std::size_t nested_rule_open_brace(std::string_view text, std::size_t from) {
    // White space and comments before the first token are not part of it.
    std::size_t start = from;
    while (start < text.size()) {
        if (std::isspace(static_cast<unsigned char>(text[start]))) { ++start; continue; }
        if (text[start] == '/' && start + 1 < text.size() && text[start + 1] == '*') {
            const std::size_t end = text.find("*/", start + 2);
            if (end == std::string_view::npos) return std::string_view::npos;
            start = end + 2;
            continue;
        }
        break;
    }
    if (start >= text.size()) return std::string_view::npos;
    // A custom property's value may hold braces: `--x: { a }` is a declaration.
    if (text.compare(start, 2, "--") == 0) return std::string_view::npos;
    from = start;
    int depth = 0;
    for (std::size_t i = from; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '"' || c == '\'' || c == '/') {
            const std::size_t last = skip_string_or_comment(text, i);
            if (last != i) { i = last; continue; }
        }
        if (c == '\\' && i + 1 < text.size()) { ++i; continue; }
        if (c == '(' || c == '[') { ++depth; continue; }
        if (c == ')' || c == ']') { if (depth > 0) --depth; continue; }
        if (depth > 0) continue;
        if (c == ';' || c == '}') return std::string_view::npos;
        if (c == '{') return i;
    }
    return std::string_view::npos;
}

std::size_t matching_close_brace(std::string_view text, std::size_t open) {
    int depth = 0;
    bool in_url = false;
    for (std::size_t i = open; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '"' || c == '\'' || c == '/') {
            const std::size_t last = skip_string_or_comment(text, i);
            if (last != i) { i = last; continue; }
        }
        if (c == '\\' && i + 1 < text.size()) { ++i; continue; }
        if (in_url) {
            if (c == ')') in_url = false;
            continue;
        }
        if (c == '(' && url_open_bracket(text, i, open)) { in_url = true; continue; }
        if (c == '{') ++depth;
        else if (c == '}' && --depth == 0) return i;
    }
    return std::string_view::npos;
}

std::string resolve_nested_selector_list(std::string_view parent, std::string_view prelude) {
    if (css_trim_view(parent).empty()) return {};
    // `:is(X)` matches what X matches and has X's specificity (Selectors 4 §17),
    // so a parent that is one plain compound is written as itself. The nested
    // rule matches the same elements, and each `:is()` check it would cost on
    // every candidate element is saved.
    const std::string parent_text(css_trim_view(parent));
    const bool plain = std::all_of(parent_text.begin(), parent_text.end(), [](char c) {
        return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == '.' || c == '#' || c == '*';
    });
    // The parent is pasted as itself only where that is the same selector. A
    // raw type name or `*` pasted after another simple selector runs into it
    // (`.x&` with `div` is `.xdiv`), so there `&` is `:is(parent)`, which keeps
    // the parent's meaning and specificity.
    const std::string as_is = plain ? parent_text : ":is(" + parent_text + ")";
    const std::string wrapped = ":is(" + parent_text + ")";
    const bool class_or_id_first = plain && !parent_text.empty() && (parent_text[0] == '.' || parent_text[0] == '#');
    std::string out;
    for (std::string_view part : split_top_level(prelude, ',')) {
        const std::string child(css_trim_view(part));
        if (child.empty()) return {};
        std::string one;
        if (child.find('&') != std::string::npos) {
            for (std::size_t i = 0; i < child.size(); ++i) {
                const char c = child[i];
                if (c != '&') {
                    one += c;
                    continue;
                }
                const char prev = i > 0 ? child[i - 1] : ' ';
                const char next = i + 1 < child.size() ? child[i + 1] : ' ';
                const bool at_compound_start = std::isspace(static_cast<unsigned char>(prev)) || prev == '>' || prev == '+' || prev == '~' || prev == ',' || prev == '(';
                const bool name_follows = std::isalnum(static_cast<unsigned char>(next)) || next == '-' || next == '_';
                const bool raw_ok = plain && !name_follows && (at_compound_start || class_or_id_first);
                one += raw_ok ? as_is : wrapped;
            }
        } else {
            one = as_is + " " + child;
        }
        if (!out.empty()) out += ", ";
        out += one;
    }
    return out;
}

std::size_t declaration_end(std::string_view text, std::size_t from) {
    int depth = 0;
    bool in_url = false;
    for (std::size_t i = from; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '"' || c == '\'' || c == '/') {
            const std::size_t last = skip_string_or_comment(text, i);
            if (last != i) { i = last; continue; }
        }
        if (c == '\\' && i + 1 < text.size()) { ++i; continue; }
        if (in_url) {
            if (c == ')') { in_url = false; if (depth > 0) --depth; }
            continue;
        }
        if (c == '(') {
            if (url_open_bracket(text, i, from)) in_url = true;
            ++depth;
        }
        else if (c == '[' || c == '{') ++depth;
        else if (c == ')' || c == ']' || c == '}') { if (depth > 0) --depth; }
        else if (c == ';' && depth == 0) return i + 1;
    }
    return text.size();
}

namespace {
/// The index of the first significant character of a `var()` call's first
/// argument, or the end of `text` if the call is cut off before one: whitespace
/// and comments carry no argument, so `var( , 1px)` starts empty.
std::size_t first_argument(std::string_view text, std::size_t from) {
    std::size_t i = from;
    while (i < text.size()) {
        if (text[i] == ' ' || text[i] == '\t' || text[i] == '\n' ||
            text[i] == '\r' || text[i] == '\f') { ++i; continue; }
        const std::size_t last = skip_string_or_comment(text, i);
        if (last != i) { i = last + 1; continue; }
        break;
    }
    return i;
}

/// The name of the function the `(` at `open` closes, read forward from `start` —
/// where the ident token in front of the bracket began. Forward, because an escape
/// cannot be read backwards: `a\var()` is the function `avar`, and only a walk from
/// the start of the token knows that the backslash belongs to the name and does not
/// end it. The walk is `css_consume_ident`'s, the one reader of a name this
/// repository has, and it returns nothing when the run did not end at the bracket.
std::string function_name(std::string_view text, std::size_t open, std::size_t start) {
    std::size_t i = start;
    std::string name = css_consume_ident(text, i);
    return i == open ? name : std::string();
}

/// Whether the `(` at `open` opens a `var(` call, and where that call's first
/// argument begins. `url(` is a url token rather than a function and is not a
/// variable, and a name that only ends in `var` is not one either.
bool opens_variable(std::string_view text, std::size_t open, std::size_t start,
                    std::size_t& argument) {
    if (start == open) return false;  // `(` with no name is a block, not a call
    if (function_name(text, open, start) != "var") return false;
    argument = first_argument(text, open + 1);
    return true;
}
}  // namespace

bool variable_call_invalid(std::string_view text) {
    // One entry per bracket still open, saying whether it is a `var(` call. The
    // innermost one decides the semicolon, because that semicolon has to sit at
    // the top level of the variable's own argument list to be read as ending a
    // value; an empty first argument decides on its own, wherever it is written.
    std::vector<bool> frames;
    std::size_t name_start = std::string_view::npos;  // the ident run before the next bracket
    std::size_t i = 0;
    while (i < text.size()) {
        const char c = text[i];
        if (c == '\\') {
            // An escaped character is a name character of the token it stands in
            // (CSS Syntax 3 §4.3.7), so the run reaches past the backslash and
            // continues over the whitespace a hex escape took with it: `a\var()`
            // and `foo\2d var()` are the functions `avar` and `foo-var`. And `\;`
            // is a semicolon character, not the one that ends a value.
            if (name_start == std::string_view::npos) name_start = i;
            (void)css_consume_ident(text, i);
            continue;
        }
        if (c == '"' || c == '\'' || c == '/') {
            const std::size_t last = skip_string_or_comment(text, i);
            if (last != i) {  // a string or comment ends the name before it
                i = last + 1;
                name_start = std::string_view::npos;
                continue;
            }
        }
        // An at-keyword and a hash take the letters after them into a token of their
        // own, and a number takes them as its unit: the bracket after `@var`, `#var`
        // or `1var` opens a block, not a function called `var` (CSS Syntax 3 §4.2.1,
        // §4.3.1). Measured: `--x: @var(a; b)` and `--x: #var(a; b)` are kept by both
        // references, and `--x: 1var(a; b)` is kept, while `--x: var(a; b)` is not.
        if (c == '@' || c == '#') {
            ++i;
            (void)css_consume_ident(text, i);
            name_start = std::string_view::npos;
            continue;
        }
        if (std::isdigit(static_cast<unsigned char>(c)) != 0 ||
            (c == '.' && i + 1 < text.size() &&
             std::isdigit(static_cast<unsigned char>(text[i + 1])))) {
            css_consume_number(text, i);
            name_start = std::string_view::npos;
            continue;
        }
        if (c == '(' || c == '[' || c == '{') {
            std::size_t argument = i;
            const bool variable = c == '(' && name_start != std::string_view::npos &&
                                  opens_variable(text, i, name_start, argument);
            name_start = std::string_view::npos;
            // CSS Variables 1 §3 wants a name to substitute: `var()`, `var(,)`
            // and `var( , 1px)` name nothing, and both references drop the
            // declaration that holds one, in any bracket it is nested in.
            if (variable && argument < text.size() &&
                (text[argument] == ')' || text[argument] == ',')) return true;
            frames.push_back(variable);
            ++i;
            continue;
        }
        if (c == ')' || c == ']' || c == '}') {
            if (!frames.empty()) frames.pop_back();
            name_start = std::string_view::npos;
            ++i;
            continue;
        }
        if (c == ';' && !frames.empty() && frames.back()) return true;
        if (css_is_ident_char(c) || c == '-') {
            if (name_start == std::string_view::npos) name_start = i;
        } else {
            name_start = std::string_view::npos;
        }
        ++i;
    }
    return false;
}

bool nested_at_rule_prelude(std::string_view prelude, std::string& keyword, std::string& rest) {
    keyword.clear();
    rest.clear();
    std::string_view s = css_trim_view(prelude);
    if (s.empty() || s[0] != '@') return false;
    std::size_t i = 1;
    for (; i < s.size(); ++i) {
        const char c = s[i];
        if (std::isalpha(static_cast<unsigned char>(c)) || c == '-') {
            keyword += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            continue;
        }
        break;
    }
    if (keyword.empty()) return false;
    rest = std::string(css_trim_view(s.substr(i)));
    return true;
}

bool CssParser::nested_rule_follows() const {
    return nested_rule_open_brace(m_css, m_cursor) != std::string_view::npos;
}

std::string CssParser::resolve_nested_selectors(std::string_view prelude) const {
    // Outside a rule there is nothing to nest in: a rule inside an invalid one
    // is dropped with it.
    return resolve_nested_selector_list(m_parent_selector_text, prelude);
}

void CssParser::parse_rule_body(Rule& rule) {
    // A run of declarations is the rule's own while it comes before the first
    // nested item. After one it is CSS Nesting's nested declarations rule: a
    // rule of its own on the same selectors, so source order decides a tie
    // against the items it sits between. Inside a nested at-rule's block every
    // run is conditional and becomes such a rule of its own, whichever side of
    // a nested item it is on.
    std::vector<Declaration> run;
    bool seen_nested = false;
    auto flush_run = [&]() {
        if (run.empty()) return;
        if (!seen_nested && !m_runs_to_nested_rules) {
            for (auto& d : run) rule.declarations.push_back(std::move(d));
        } else {
            Rule pseudo;
            pseudo.selectors = rule.selectors;
            pseudo.declarations = std::move(run);
            pseudo.media_queries = m_nested_media;
            pseudo.container_queries = m_nested_container;
            m_nested_rules.push_back(std::move(pseudo));
        }
        run.clear();
    };
    while (m_cursor < m_css.size()) {
        consume_whitespace_and_comments();
        if (peek() == '}' || m_cursor >= m_css.size()) {
            if (peek() == '}') advance();
            break;
        }
        if (nested_rule_follows()) {
            std::string prelude = read_prelude_before_brace_or_semicolon();
            // The prelude stops at the `{`, which is still to be read.
            const std::size_t open = m_cursor;
            if (!match('{')) break;
            if (m_nested_rule_depth >= kMaxNestedRuleDepth) {
                // Too deep to resolve: its block is skipped as a whole.
                const std::size_t close = matching_close_brace(m_css, open);
                m_cursor = close == std::string_view::npos ? m_css.size() : close + 1;
                continue;
            }
            std::string at_keyword, at_rest;
            if (nested_at_rule_prelude(prelude, at_keyword, at_rest)) {
                // A nested at-rule makes no rule of its own here (CSS
                // Nesting): its condition goes on the rules its block
                // flattens to, whose nesting parent is this rule's, so its
                // declarations and its nested rules select what this rule's
                // do. `@supports` is a fact of the engine and is asked now,
                // as the top level asks it when the sheet is parsed; an
                // at-rule of any other name is dropped with its block, which
                // is all it ever did here.
                const std::size_t close = matching_close_brace(m_css, open);
                const std::size_t after = close == std::string_view::npos ? m_css.size() : close + 1;
                bool keep = true;
                bool pushes = false;
                if (at_keyword == "media") {
                    if (m_nested_media.size() < kMaxNestedRuleDepth) {
                        m_nested_media.push_back(parse_media_query(at_rest));
                        pushes = true;
                    }
                } else if (at_keyword == "container") {
                    ContainerPrelude cp = parse_container_prelude(at_rest);
                    keep = cp.valid;
                    if (keep && m_nested_container.size() < kMaxNestedRuleDepth) {
                        m_nested_container.push_back(std::move(cp));
                        pushes = true;
                    }
                } else if (at_keyword == "supports") {
                    keep = supports_condition_holds(at_rest);
                } else {
                    keep = false;
                }
                if (!keep) {
                    m_cursor = after;
                    continue;
                }
                flush_run();
                seen_nested = true;
                // The block is read with this rule's selectors as its subject
                // and every run in it as a rule of its own: what the at-rule
                // holds is conditional, and a rule's own declarations are not.
                Rule holder;
                holder.selectors = rule.selectors;
                const bool saved_runs = m_runs_to_nested_rules;
                m_runs_to_nested_rules = true;
                ++m_nested_rule_depth;
                parse_rule_body(holder);
                --m_nested_rule_depth;
                m_runs_to_nested_rules = saved_runs;
                if (pushes) {
                    if (at_keyword == "media") m_nested_media.pop_back();
                    else m_nested_container.pop_back();
                }
                continue;
            }
            const std::string resolved = resolve_nested_selectors(prelude);
            Rule nested;
            if (!resolved.empty()) {
                const std::string probe = resolved + " {}";
                CssParser sub(probe);
                nested = sub.parse_rule();
            }
            if (nested.selectors.empty()) {
                // The prelude is no selector, so this was never a nested rule:
                // it is a bad declaration, its block goes with it, and the
                // declarations before and after it are still the rule's own --
                // which is how both references read
                // `#r { top: {a; b}; color: red }` (finding 1453). Marking the
                // item nested instead moved `color: red` into a rule of its
                // own; it painted the same, and no sheet said so.
                const std::size_t close = matching_close_brace(m_css, open);
                m_cursor = close == std::string_view::npos ? m_css.size() : close + 1;
                continue;
            }
            flush_run();
            seen_nested = true;
            // The nested block's own rules see this rule as their parent. Its
            // slot is taken before its body is read, so it comes before them.
            const size_t slot = m_nested_rules.size();
            const std::string saved_parent = m_parent_selector_text;
            const bool saved_runs = m_runs_to_nested_rules;
            m_parent_selector_text = nested.selectors.empty() ? std::string() : resolved;
            m_runs_to_nested_rules = false;
            ++m_nested_rule_depth;
            parse_rule_body(nested);
            --m_nested_rule_depth;
            m_runs_to_nested_rules = saved_runs;
            m_parent_selector_text = saved_parent;
            if (!nested.selectors.empty()) {
                nested.media_queries = m_nested_media;
                nested.container_queries = m_nested_container;
                m_nested_rules.insert(m_nested_rules.begin() + static_cast<std::ptrdiff_t>(slot), std::move(nested));
            }
            continue;
        }
        Declaration d = parse_declaration();
        if (!d.property.empty() && css_keyword_value_is_valid(d.property, d.value)) {
            run.push_back(std::move(d));
        }
    }
    flush_run();
}

Rule CssParser::parse_rule() {
    Rule rule;
    size_t sel_begin = m_cursor;
    size_t sel_end = m_cursor;

    // Parse selector list (separated by top-level comma)
    while (m_cursor < m_css.size()) {
        consume_whitespace_and_comments();
        if (peek() == '}' || m_cursor >= m_css.size()) break;
        Selector s = parse_selector();
        if (!s.invalid && (!s.parts.empty() || s.compiled || s.has_host)) {
            rule.selectors.push_back(std::move(s));
        }
        consume_whitespace_and_comments();

        if (peek() == ',') {
            advance();
            continue;
        }
        if (peek() == '{') {
            sel_end = m_cursor;
            advance();
            break;
        }
        if (m_cursor >= m_css.size()) break;
        // Skip stray unexpected tokens until '{' or '}'
        if (peek() != '{' && peek() != ',') {
            advance();
        }
    }

    // The selector list as written: the parent of any rule nested in the block.
    m_parent_selector_text = std::string(css_trim_view(std::string_view(m_css).substr(sel_begin, sel_end - sel_begin)));
    parse_rule_body(rule);
    m_parent_selector_text.clear();

    return rule;
}

Selector CssParser::parse_selector() {
    Selector sel;
    Combinator pending_comb = Combinator::Descendant;
    bool need_comb = false;

    while (m_cursor < m_css.size() && peek() != '{' && peek() != ',' && peek() != '}') {
        const size_t ws_before = m_cursor;
        consume_whitespace_and_comments();
        const bool had_ws = (m_cursor > ws_before);
        if (peek() == '{' || peek() == ',' || peek() == '}' || m_cursor >= m_css.size()) break;

        if (peek() == '>' || peek() == '+' || peek() == '~') {
            char c = advance();
            if (sel.parts.empty() || need_comb) sel.invalid = true;
            if (c == '>') pending_comb = Combinator::Child;
            else if (c == '+') pending_comb = Combinator::AdjacentSibling;
            else pending_comb = Combinator::GeneralSibling;
            need_comb = !sel.parts.empty();
            continue;
        }

        if (had_ws && !sel.parts.empty() && !need_comb) {
            pending_comb = Combinator::Descendant;
            need_comb = true;
        }

        size_t cursor_before = m_cursor;
        std::string simple_raw;
        auto simple = parse_simple_selector(simple_raw, sel.has_host, sel.has_pseudo_element);
        const uint8_t pseudo_element = last_pseudo_element;
        const bool backdrop_misplaced = m_backdrop_invalid;
        if (m_cursor == cursor_before) {
            // Unexpected character that simple selector cannot consume
            advance();
            continue;
        }
        if (need_comb && !sel.parts.empty()) {
            sel.combinators.push_back(pending_comb);
        }
        sel.parts.push_back(std::move(simple));
        need_comb = false;
        if (pseudo_element == 3) {
            // `::backdrop` is the subject of its selector, and nothing may
            // follow it or precede it with a pseudo-element of its own. The
            // rest of the text up to the next `,` or `{` is still consumed, so
            // that `::backdrop span { ... }` drops one selector and not the
            // rule's next one.
            if (backdrop_misplaced || sel.pseudo_element != 0) sel.invalid = true;
            sel.pseudo_element = 3;
            const size_t before_space = m_cursor;
            consume_whitespace_and_comments();
            const bool more = m_cursor < m_css.size() && peek() != '{' && peek() != ',' && peek() != '}';
            m_cursor = before_space;
            if (more) sel.invalid = true;
        } else if (pseudo_element) {
            sel.pseudo_element = pseudo_element;
        }
        if (backdrop_misplaced) sel.invalid = true;
    }

    if (need_comb) sel.invalid = true;
    sel.finalize_metadata();
    return sel;
}

SimpleSelector CssParser::parse_simple_selector(std::string& raw_out, bool& has_host, bool& has_pseudo_element) {
    last_pseudo_element = 0;
    m_backdrop_invalid = false;
    SimpleSelector s;
    auto is_ident_char = [](char c) {
        return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' ||
               static_cast<unsigned char>(c) >= 0x80;
    };

    // Universal namespace prefix *| or |
    if (peek() == '*' && peek(1) == '|') {
        raw_out += advance();
        raw_out += advance();
    } else if (peek() == '|' && peek(1) != '=' && peek(1) != '|') {
        raw_out += advance();
    }

    // Check for tag name or *
    if (peek() == '*') {
        advance();
        s.tag_name = "*";
        raw_out += '*';
    } else if (std::isalpha(static_cast<unsigned char>(peek())) ||
               static_cast<unsigned char>(peek()) >= 0x80 || peek() == '_' ||
               (peek() == '-' && (is_ident_char(peek(1)) || peek(1) == '\\'))) {
        while (m_cursor < m_css.size() && is_ident_char(peek())) {
            char c = advance();
            raw_out += c;
            s.tag_name += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
    }

    // Check for #id, .class, [attr=val], or :pseudo attached
    //
    // `sealed` is the compound that has named `::backdrop`: nothing may
    // follow the pseudo-element in it, so one more part is one part too
    // many. `named_pseudo_element` is the same rule for a second
    // pseudo-element of any kind before it.
    bool sealed = false;
    bool named_pseudo_element = false;
    while (m_cursor < m_css.size()) {
        if (sealed && (peek() == '#' || peek() == '.' || peek() == '[' || peek() == ':')) m_backdrop_invalid = true;
        if (peek() == '#') {
            advance();
            std::string id;
            while (m_cursor < m_css.size() && (is_ident_char(peek()) || peek() == '\\')) {
                if (peek() == '\\' && peek(1) != '\0') {
                    raw_out += advance();
                    char esc = advance();
                    raw_out += esc;
                    id += esc;
                } else {
                    char c = advance();
                    id += c;
                }
            }
            if (!id.empty()) {
                raw_out += '#';
                raw_out += id;
                s.id = std::move(id);
            } else {
                m_backdrop_invalid = true;
            }
        } else if (peek() == '.') {
            advance();
            std::string cls;
            std::string cls_raw;
            while (m_cursor < m_css.size() && (is_ident_char(peek()) || peek() == '\\')) {
                if (peek() == '\\' && peek(1) != '\0') {
                    cls_raw += advance();
                    char esc = advance();
                    cls_raw += esc;
                    cls += esc;
                } else {
                    char c = advance();
                    cls_raw += c;
                    cls += c;
                }
            }
            if (!cls.empty()) {
                raw_out += '.';
                raw_out += cls_raw;
                s.classes.push_back(std::move(cls));
            } else {
                m_backdrop_invalid = true;
            }
        } else if (peek() == '[') {
            advance();
            std::string attr_str;
            char quote = '\0';
            bool closed_bracket = false;
            while (m_cursor < m_css.size()) {
                char c = peek();
                if (quote) {
                    attr_str += advance();
                    if (c == '\\' && m_cursor < m_css.size()) {
                        attr_str += advance();
                    } else if (c == quote) {
                        quote = '\0';
                    }
                    continue;
                }
                if (c == '\'' || c == '"') {
                    quote = c;
                    attr_str += advance();
                    continue;
                }
                if (c == ']') {
                    advance();
                    closed_bracket = true;
                    break;
                }
                attr_str += advance();
            }
            if (!closed_bracket || quote != '\0') m_backdrop_invalid = true;

            std::string compact = collapse_unquoted_space(attr_str);
            raw_out += '[';
            raw_out += compact;
            raw_out += ']';

            // Split around operator (=, ~=, |=, ^=, $=, *=) outside quotes
            std::string_view cv(compact);
            size_t op_pos = std::string_view::npos;
            size_t op_len = 0;
            quote = '\0';
            for (size_t i = 0; i < cv.size(); ++i) {
                char c = cv[i];
                if (quote) {
                    if (c == '\\' && i + 1 < cv.size()) ++i;
                    else if (c == quote) quote = '\0';
                    continue;
                }
                if (c == '\'' || c == '"') { quote = c; continue; }
                if (c == '=') {
                    op_pos = i;
                    op_len = 1;
                    break;
                }
                if ((c == '~' || c == '|' || c == '^' || c == '$' || c == '*') &&
                    i + 1 < cv.size() && cv[i + 1] == '=') {
                    op_pos = i;
                    op_len = 2;
                    break;
                }
            }

            if (op_pos != std::string_view::npos) {
                std::string k(css_trim_view(cv.substr(0, op_pos)));
                std::string op(cv.substr(op_pos, op_len));
                std::string_view rhs = css_trim_view(cv.substr(op_pos + op_len));
                if (k.empty() || rhs.empty()) m_backdrop_invalid = true;
                bool ignore_case = false;
                bool case_sensitive = false;
                // Check trailing case flag i or s (separated by space or closing quote)
                if (rhs.size() >= 2 && (rhs.back() == 'i' || rhs.back() == 'I' || rhs.back() == 's' || rhs.back() == 'S')) {
                    char prev = rhs[rhs.size() - 2];
                    if (css_is_space(prev) || prev == '"' || prev == '\'') {
                        ignore_case = (rhs.back() == 'i' || rhs.back() == 'I');
                        // Phase 735: the `s` flag is not the absence of `i`.
                        // HTML 4.16.2 folds the values of its own list of
                        // names even without `i`, and `s` is how a selector
                        // asks for that folding to be undone.
                        case_sensitive = (rhs.back() == 's' || rhs.back() == 'S');
                        rhs = css_trim_view(rhs.substr(0, rhs.size() - 1));
                    }
                }
                if (rhs.size() >= 2 && ((rhs.front() == '"' && rhs.back() == '"') ||
                                        (rhs.front() == '\'' && rhs.back() == '\''))) {
                    rhs = rhs.substr(1, rhs.size() - 2);
                }
                std::string v(rhs);
                if (op == "=") {
                    s.attributes.emplace_back(k, v);
                } else {
                    s.attributes.emplace_back(k, "");
                }
                s.attribute_matches.push_back({std::move(k), std::move(op), std::move(v), ignore_case, case_sensitive});
            } else {
                std::string k(css_trim_view(cv));
                if (k.empty()) m_backdrop_invalid = true;
                s.attributes.emplace_back(k, "");
                s.attribute_matches.push_back({std::move(k), "", "", false});
            }
        } else if (peek() == ':') {
            advance(); // consume ':'
            bool double_colon = false;
            if (peek() == ':') {
                advance();
                double_colon = true;
            }
            std::string pseudo_name;
            while (m_cursor < m_css.size() && is_ident_char(peek())) {
                pseudo_name += static_cast<char>(std::tolower(static_cast<unsigned char>(advance())));
            }
            const bool is_pseudo_element = double_colon || pseudo_name == "before" || pseudo_name == "after" ||
                                           pseudo_name == "first-line" || pseudo_name == "first-letter";
            if (is_pseudo_element) {
                if (named_pseudo_element) m_backdrop_invalid = true;
                named_pseudo_element = true;
                has_pseudo_element = true;
                // Phase 215: `::before` and `::after` generate; the rest only
                // make the selector match nothing. Recorded here so the
                // resolver can ask for one without re-reading the raw text.
                // `::backdrop` (3) is the pseudo-element of an element in the
                // top layer, CSS Positioned Layout 4 §7.2, and the one the
                // painter draws.
                if (pseudo_name == "before") last_pseudo_element = 1;
                else if (pseudo_name == "after") last_pseudo_element = 2;
                else if (pseudo_name == "backdrop" && double_colon) last_pseudo_element = 3;
                else if (pseudo_name == "first-letter") last_pseudo_element = 4;
            }
            if (pseudo_name == "host" || pseudo_name == "host-context") {
                has_host = true;
            }

            std::string pseudo_arg;
            bool has_paren = false;
            bool unclosed_paren = false;
            if (peek() == '(') {
                has_paren = true;
                advance(); // consume '('
                std::vector<char> open_stack(1, ')');
                char quote = '\0';
                while (m_cursor < m_css.size() && !open_stack.empty()) {
                    char c = peek();
                    if (quote) {
                        pseudo_arg += advance();
                        if (c == '\\' && m_cursor < m_css.size()) {
                            pseudo_arg += advance();
                        } else if (c == '\n') {
                            // An unescaped newline ends a string as a bad-string token.
                            quote = '\0';
                        } else if (c == quote) {
                            quote = '\0';
                        }
                        continue;
                    }
                    if (c == '\\') {
                        pseudo_arg += advance();
                        if (m_cursor < m_css.size() && peek() != '\n') pseudo_arg += advance();
                        continue;
                    }
                    if (c == '\'' || c == '"') {
                        quote = c;
                        pseudo_arg += advance();
                        continue;
                    }
                    if (c == '/' && peek(1) == '*') {
                        advance(); advance();
                        while (m_cursor < m_css.size() && !(peek() == '*' && peek(1) == '/')) advance();
                        if (m_cursor < m_css.size()) { advance(); advance(); }
                        const char next = peek();
                        if (!pseudo_arg.empty() && is_ident_char(pseudo_arg.back()) &&
                            (is_ident_char(next) || next == '\\')) {
                            pseudo_arg += "/**/";
                        }
                        continue;
                    }
                    if (c == '(') open_stack.push_back(')');
                    else if (c == '[') open_stack.push_back(']');
                    else if (c == '{') open_stack.push_back('}');
                    else if (c == open_stack.back()) open_stack.pop_back();
                    if (!open_stack.empty()) {
                        pseudo_arg += advance();
                    } else {
                        advance(); // consume closing ')'
                        break;
                    }
                }
                if (!open_stack.empty() || quote != '\0') unclosed_paren = true;
            }
            const bool backdrop = double_colon && pseudo_name == "backdrop";
            // `::backdrop` takes no argument, and `:backdrop` is not the
            // one-colon form of anything: neither is a selector.
            if (pseudo_name == "backdrop" && (!double_colon || has_paren)) m_backdrop_invalid = true;
            if (backdrop) sealed = true;
            if (pseudo_name.empty() || unclosed_paren) m_backdrop_invalid = true;
            if (!pseudo_name.empty()) {
                std::string compact_arg = collapse_unquoted_space(pseudo_arg);
                if (raw_out.size() <= 1024) {
                    raw_out += double_colon ? "::" : ":";
                    raw_out += pseudo_name;
                    if (has_paren) {
                        raw_out += '(';
                        raw_out += compact_arg;
                        raw_out += ')';
                    }
                }
                std::shared_ptr<SelectorList> compiled_arg;
                if (double_colon) {
                    SelectorList wrapped;
                    const std::string text = has_paren ? "::" + pseudo_name + "(" + compact_arg + ")"
                                                       : "::" + pseudo_name;
                    if (unclosed_paren || !SelectorList::parse(text, wrapped)) {
                        m_backdrop_invalid = true;
                    }
                } else if (pseudo_name == "has") {
                    // Keep the :has() wrapper: its relative list is anchored
                    // at the subject, and may begin with a combinator.
                    s.has_dynamic_specificity = true;
                    if (!has_paren || unclosed_paren || compact_arg.empty()) {
                        m_backdrop_invalid = true;
                    } else {
                        auto parsed = std::make_shared<SelectorList>();
                        if (SelectorList::parse(":has(" + compact_arg + ")", *parsed)) {
                            compiled_arg = std::move(parsed);
                        } else {
                            m_backdrop_invalid = true;
                        }
                    }
                } else if (pseudo_name == "not" || pseudo_name == "is" || pseudo_name == "where" ||
                           pseudo_name == "matches" || pseudo_name == "host") {
                    const bool forgiving = pseudo_name == "is" || pseudo_name == "where";
                    if (pseudo_name == "host" && !has_paren) {
                        // Bare `:host` is valid without parentheses.
                    } else if (!has_paren || unclosed_paren || (compact_arg.empty() && !forgiving)) {
                        m_backdrop_invalid = true;
                    } else {
                        if (pseudo_name != "where" && pseudo_name != "host") {
                            s.has_dynamic_specificity = true;
                        }
                        SelectorList wrapped;
                        if (!SelectorList::parse(":" + pseudo_name + "(" + compact_arg + ")", wrapped)) {
                            m_backdrop_invalid = true;
                        } else {
                            auto parsed = std::make_shared<SelectorList>();
                            const bool arg_ok = SelectorList::parse(compact_arg, *parsed);
                            if (pseudo_name == "not" || pseudo_name == "host") {
                                if (!arg_ok) {
                                    m_backdrop_invalid = true;
                                } else {
                                    compiled_arg = std::move(parsed);
                                }
                            } else {
                                // For `:is()`/`:where()`/`:matches()`, `wrapped`
                                // already checked validity; keep `parsed` when
                                // the bare list parses, and fall back to
                                // `wrapped` when a branch names a pseudo-element
                                // (e.g. `:is(p::before)`).
                                if (arg_ok) {
                                    compiled_arg = std::move(parsed);
                                } else {
                                    compiled_arg = std::make_shared<SelectorList>(std::move(wrapped));
                                }
                            }
                        }
                    }
                } else if (pseudo_name == "nth-child" || pseudo_name == "nth-last-child" ||
                           pseudo_name == "nth-of-type" || pseudo_name == "nth-last-of-type") {
                    if (!has_paren || unclosed_paren || compact_arg.empty()) {
                        m_backdrop_invalid = true;
                    } else {
                        const std::string lower_arg = ascii_lower(compact_arg);
                        const bool has_of =
                            lower_arg.find(" of ") != std::string::npos ||
                            (lower_arg.size() >= 3 && lower_arg.compare(lower_arg.size() - 3, 3, " of") == 0);
                        if (pseudo_name == "nth-child" || pseudo_name == "nth-last-child") {
                            if (has_of) {
                                s.has_dynamic_specificity = true;
                                auto parsed = std::make_shared<SelectorList>();
                                if (SelectorList::parse(":" + pseudo_name + "(" + compact_arg + ")", *parsed)) {
                                    compiled_arg = std::move(parsed);
                                } else {
                                    m_backdrop_invalid = true;
                                }
                            }
                        } else if (has_of) {
                            m_backdrop_invalid = true;
                        }
                    }
                } else if (pseudo_name == "lang") {
                    if (!has_paren || unclosed_paren || compact_arg.empty()) {
                        m_backdrop_invalid = true;
                    } else {
                        SelectorList wrapped;
                        if (!SelectorList::parse(":lang(" + compact_arg + ")", wrapped)) {
                            m_backdrop_invalid = true;
                        }
                    }
                } else if (pseudo_name == "first-child" || pseudo_name == "last-child" ||
                           pseudo_name == "only-child" || pseudo_name == "first-of-type" ||
                           pseudo_name == "last-of-type" || pseudo_name == "only-of-type" ||
                           pseudo_name == "empty" || pseudo_name == "root" || pseudo_name == "hover" ||
                           pseudo_name == "focus" || pseudo_name == "active" || pseudo_name == "disabled" ||
                           pseudo_name == "enabled" || pseudo_name == "valid" || pseudo_name == "invalid" ||
                           pseudo_name == "checked" || pseudo_name == "modal" || pseudo_name == "link" ||
                           pseudo_name == "any-link" || pseudo_name == "visited" || pseudo_name == "scope" ||
                           pseudo_name == "focus-visible" || pseudo_name == "focus-within" ||
                           pseudo_name == "target" || pseudo_name == "defined" || pseudo_name == "before" ||
                           pseudo_name == "after" || pseudo_name == "first-line" || pseudo_name == "first-letter") {
                    if (has_paren) m_backdrop_invalid = true;
                } else {
                    SelectorList wrapped;
                    const std::string text = has_paren ? ":" + pseudo_name + "(" + compact_arg + ")"
                                                       : ":" + pseudo_name;
                    if (unclosed_paren || !SelectorList::parse(text, wrapped)) {
                        m_backdrop_invalid = true;
                    }
                }
                // CSS Shadow 1 §3.1: `:host(arg)` is a pseudo-class plus the
                // specificity of its argument; the static count takes it here.
                const long argument_specificity =
                    (pseudo_name == "host" && compiled_arg) ? std::max(0L, compiled_arg->most_specific()) : 0L;
                s.pseudo_classes.push_back({std::move(pseudo_name), std::move(compact_arg), std::move(compiled_arg), backdrop});
                s.pseudo_classes.back().argument_specificity = argument_specificity;
            }
        } else {
            break;
        }
    }

    if (s.has_dynamic_specificity && !has_host && !has_pseudo_element && !raw_out.empty() && raw_out.size() <= 512) {
        size_t comb_count = 0;
        for (char c : raw_out) {
            if (c == ' ' || c == '>' || c == '+' || c == '~') ++comb_count;
        }
        if (comb_count <= 16) {
            auto parsed = std::make_shared<SelectorList>();
            if (SelectorList::parse(raw_out, *parsed)) {
                s.compiled = std::move(parsed);
            }
        }
    }

    return s;
}

Declaration CssParser::parse_declaration() {
    Declaration decl;

    consume_whitespace_and_comments();
    // The property name, escapes decoded as they are read (CSS Syntax 3
    // §4.3.8): `\63 olor` is `color`, and the whitespace that ends its hex is
    // part of the escape, not the space that ends the name (Phase 944).
    while (m_cursor < m_css.size() && peek() != ':' && peek() != ';' && peek() != '}') {
        if (peek() == '\\') {
            const std::size_t from = m_cursor;
            std::size_t escape = 0;
            css_consume_escape(std::string_view(m_css).substr(from), escape, decl.property);
            m_cursor = from + escape;
            continue;
        }
        if (css_is_space(peek())) break;
        decl.property += advance();
    }
    std::transform(decl.property.begin(), decl.property.end(), decl.property.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (decl.property == "-webkit-appearance") decl.property = "appearance";

    consume_whitespace_and_comments();
    if (!match(':')) {
        // Malformed declaration without ':': skip to ';' or '}'
        while (m_cursor < m_css.size() && peek() != ';' && peek() != '}') advance();
        if (peek() == ';') advance();
        decl.property.clear();
        return decl;
    }
    consume_whitespace_and_comments();

    int paren_depth = 0;
    int bracket_depth = 0;
    // CSS Syntax 3 5.4.2 ends a declaration at a semicolon "at node top-level",
    // and 5.3.7 counts `(`, `[` and `{` as one open nest together, wherever a
    // declaration list is consumed. The value scan counted the first two, so
    // `--x: { a: b; c: d }` was cut at the `;` inside the block and `width: 30px`
    // was read out of `--x: {color: red; width: 30px}` -- the cascade applied a
    // declaration the page never wrote, and lost the one it wrote after a block
    // (`--x: {a; b}; width: 25px`). jsdom 31.0.0 and Chromium 158.0.0 keep the
    // block whole, as this file's own `declaration_end` and the CSSOM's
    // `parse_declarations` already did (row 8, finding 1453).
    int block_depth = 0;
    int url_depth = 0;
    // Whether the url token open at `url_depth` is a `<bad-url-token>`: §4.3.6 says a
    // `(`, a quote or whitespace-before-a-non-`)` inside an unquoted url makes it one,
    // and §4.3.7 consumes its remnants to the next `)`, which is then *reconsumed* as
    // the closer of whatever the url stood in. The frame count has to follow that, or
    // a `;` the remnant ran past is read as still inside the value:
    // `--x: var(--nope, url(a(b)); margin-top: var(--x)` is two declarations to both
    // references, and `--x: url(a(b); color: red` is two as well (#1656).
    bool url_bad = false;
    char quote = '\0';
    // Whether the text so far ends in the function name `url`, an ident of its
    // own: `url(`'s text is one token, and a comment inside it is part of that
    // text rather than whitespace the value reads (`url(a/*q*/b)` is a url
    // token whose text is `a/*q*/b`, and Chromium 158 keeps the declaration).
    const auto ends_with_url = [&] { return css_ends_in_url_function(decl.value); };
    while (m_cursor < m_css.size()) {
        char c = peek();
        if (quote) {
            decl.value += advance();
            if (c == '\\' && m_cursor < m_css.size()) {
                decl.value += advance();
            } else if (c == quote) {
                quote = '\0';
            }
            continue;
        }
        if (c == '\\' && m_cursor + 1 < m_css.size()) {
            // An escaped character is part of the value, not a delimiter:
            // `\{` opens no block and `\)` closes no function, as the
            // CSSOM reader already read it (Phase 1721).
            decl.value += advance();
            decl.value += advance();
            continue;
        }
        if (c == '\'' || c == '"') {
            quote = c;
            decl.value += advance();
            continue;
        }
        if (c == '/' && peek(1) == '*') {
            const bool in_url = url_depth > 0;
            if (in_url) decl.value += "/*";
            advance(); advance();
            while (m_cursor < m_css.size() && !(peek() == '*' && peek(1) == '/')) {
                if (in_url) decl.value += advance();
                else advance();
            }
            if (m_cursor < m_css.size()) {
                if (in_url) decl.value += "*/";
                advance(); advance();
            }
            if (!in_url && !decl.value.empty() && !css_is_space(decl.value.back())) decl.value += ' ';
            continue;
        }
        if (c == '(') {
            // Inside an unquoted url( token a `(` is text, not a nest: the
            // first `)` closes the token, braces and brackets inside it
            // included (`--x: url(a{b); width: 40px` is two declarations
            // in Chromium 158, Phase 1721). It is also the first character
            // §4.3.6 gives a bad url token, which is why this scan marks the
            // value with it and closes the outer frame at the remnant (1752).
            if (url_depth > 0) {
                url_bad = true;            // content of the address, not a frame
            } else {
                ++paren_depth;
                if (ends_with_url()) ++url_depth;
            }
            decl.value += advance();
            continue;
        }
        if (c == ')' && paren_depth > 0) {
            --paren_depth;
            const bool closes_url = url_depth > 0;
            if (closes_url) --url_depth;
            decl.value += advance();
            if (closes_url && url_bad) {
                // The remnant's `)` is reconsumed, so it closes the frame outside
                // the url too, and the value is over where the references say it is.
                url_bad = false;
                if (paren_depth > 0) --paren_depth;
            }
            continue;
        }
        if (c == '[') { if (url_depth == 0) ++bracket_depth; decl.value += advance(); continue; }
        if (c == ']' && bracket_depth > 0) { --bracket_depth; decl.value += advance(); continue; }
        if (c == '{') { if (url_depth == 0) ++block_depth; decl.value += advance(); continue; }
        if (c == '}' && block_depth > 0) { --block_depth; decl.value += advance(); continue; }
        if (paren_depth == 0 && bracket_depth == 0 && block_depth == 0 && (c == ';' || c == '}')) break;
        decl.value += advance();
    }

    // Do this before trimming: a backslash before a final newline is not a
    // trailing backslash escape, and invalidates the name/image declaration.
    if (css_invalid_name_or_image_escape(decl.property, decl.value)) {
        decl.property.clear();
        if (peek() == ';') advance();
        return decl;
    }
    css_trim(decl.value);

    // An escaped identifier may spell the trailing priority too. The bang
    // and identifier are separate tokens; a string, block or escaped bang is
    // not a priority. Leave the existing literal-priority path unchanged.
    const auto escaped_bang = css_is_custom_name(decl.property) ? css_escaped_important_bang(decl.value)
                                                                : std::string_view::npos;
    if (escaped_bang != std::string_view::npos) {
        decl.value = std::string(css_trim_view(std::string_view(decl.value).substr(0, escaped_bang)));
        decl.important = true;
    }
    // Strip trailing "!important" (with optional whitespace between '!' and 'important')
    if (!decl.important) {
        std::string_view v(decl.value);
        size_t end = v.size();
        while (end > 0 && css_is_space(v[end - 1])) --end;
        const std::string_view imp = "important";
        if (end >= imp.size()) {
            bool is_imp = true;
            for (size_t k = 0; k < imp.size(); ++k) {
                if ((v[end - imp.size() + k] | 0x20) != imp[k]) {
                    is_imp = false;
                    break;
                }
            }
            if (is_imp) {
                size_t bang = end - imp.size();
                while (bang > 0 && css_is_space(v[bang - 1])) --bang;
                if (bang > 0 && v[bang - 1] == '!') {
                    --bang;
                    decl.value = std::string(css_trim_view(v.substr(0, bang)));
                    decl.important = true;
                }
            }
        }
    }

    // The value, escapes decoded the same way and after the important test,
    // which is the literal `!`'s to make; a quoted string keeps its source,
    // and so does a grid property's value, which GridGrammar reads from the
    // source with its escapes intact (CSS Syntax 3 §4.3.8, Phase 944).
    if (!is_grid_property(decl.property) && !css_is_custom_name(decl.property)) decl.value = css_decode_escapes_outside_urls(decl.value);

    // CSS Variables 1 §3: what a `var()` call holds is a value, so a semicolon
    // at the top level of its argument list ends one instead of filling in a
    // fallback, and a call with nothing to substitute is not a call. Either way
    // the declaration is none, which is what both references make of it:
    // `width: var(--y, 1px; 2px)` computes the width the page has without it,
    // and the substitution never happens (the cascade painted `1px` here while
    // it read nothing at all). Finding N.
    if (!decl.property.empty() && (variable_call_invalid(decl.value) ||
                                   css_holds_bad_url_token(decl.value))) {
        decl.property.clear();
        decl.value.clear();
        decl.important = false;
    }

    if (peek() == ';') advance();

    return decl;
}

MediaQuery CssParser::parse_single_media_query(std::string_view str) {
    MediaQuery mq;
    std::string s = ascii_lower(css_trim_view(str));
    if (s.empty()) return mq;

    bool had_only = false;
    // Leading "not " / "only "
    if (s.size() >= 4 && s.rfind("not", 0) == 0 && (css_is_space(s[3]) || s[3] == '(')) {
        mq.negated = true;
        s = std::string(css_trim_view(std::string_view(s).substr(3)));
    } else if (s.size() >= 5 && s.rfind("only", 0) == 0 && css_is_space(s[4])) {
        had_only = true;
        s = std::string(css_trim_view(std::string_view(s).substr(4)));
    }

    // Media type before first '(' or "and"
    size_t paren_start = s.find('(');
    std::string prefix = std::string(css_trim_view(
        paren_start == std::string::npos ? std::string_view(s) : std::string_view(s).substr(0, paren_start)));
    if (had_only && prefix.empty()) {
        mq.has_unknown = true;
    }
    if (!prefix.empty()) {
        // Take first word
        size_t sp = prefix.find_first_of(" \t\r\n\f");
        std::string first_word = sp == std::string::npos ? prefix : prefix.substr(0, sp);
        if (first_word == "screen" || first_word == "print" || first_word == "all") {
            mq.media_type = first_word;
        } else if (first_word == "not" || first_word == "only" || first_word == "or") {
            mq.has_unknown = true;
        } else if (first_word != "and") {
            // Unknown media types like "speech" or "aural" do not match screen
            mq.always_false = true;
        } else if (mq.negated || had_only) {
            mq.has_unknown = true;
        }
    }

    // Split top-level ` or ` in media conditions (no media type)
    if (prefix.empty() && !s.empty() && s.front() == '(') {
        std::vector<std::string_view> or_parts;
        int depth = 0;
        size_t start = 0;
        for (size_t k = 0; k < s.size(); ++k) {
            if (s[k] == '(') ++depth;
            else if (s[k] == ')' && depth > 0) --depth;
            else if (depth == 0 && k > start && (css_is_space(s[k - 1]) || s[k - 1] == ')') &&
                     k + 2 < s.size() && s[k] == 'o' && s[k + 1] == 'r' &&
                     (css_is_space(s[k + 2]) || s[k + 2] == '(')) {
                or_parts.push_back(css_trim_view(std::string_view(s).substr(start, k - start)));
                start = k + 2;
                ++k;
            }
        }
        if (!or_parts.empty()) {
            or_parts.push_back(css_trim_view(std::string_view(s).substr(start)));
            MediaQuery inner;
            for (size_t pi = 0; pi < or_parts.size(); ++pi) {
                std::string_view part = or_parts[pi];
                if (part.empty() || (pi > 0 && part.rfind("not", 0) == 0 && part.size() > 3 &&
                                     (css_is_space(part[3]) || part[3] == '('))) {
                    mq.has_unknown = true;
                    return mq;
                }
                inner.alternatives.push_back(parse_single_media_query(part));
            }
            if (mq.negated) {
                mq.conjunctive.push_back(std::move(inner));
                return mq;
            }
            return inner;
        }
    }

    auto apply_width_bound = [&](bool is_min, bool exclusive, float val) {
        if (val < 0.0f) return;
        if (is_min) {
            if (mq.min_width < 0.0f || val > mq.min_width) {
                mq.min_width = val;
                mq.min_width_exclusive = exclusive;
            }
        } else {
            if (mq.max_width < 0.0f || val < mq.max_width) {
                mq.max_width = val;
                mq.max_width_exclusive = exclusive;
            }
        }
    };
    auto apply_height_bound = [&](bool is_min, bool exclusive, float val) {
        if (val < 0.0f) return;
        if (is_min) {
            if (mq.min_height < 0.0f || val > mq.min_height) {
                mq.min_height = val;
                mq.min_height_exclusive = exclusive;
            }
        } else {
            if (mq.max_height < 0.0f || val < mq.max_height) {
                mq.max_height = val;
                mq.max_height_exclusive = exclusive;
            }
        }
    };

    auto parse_length_atom = [&](std::string_view raw, MediaQuery::Bound& out) -> bool {
        const std::string_view sv = css_trim_view(raw);
        if (sv.empty()) return false;
        const std::string s_num(sv);
        char* end = nullptr;
        const float number = std::strtof(s_num.c_str(), &end);
        if (end == s_num.c_str() || !std::isfinite(number) || number < 0.0f) return false;
        const std::string unit = ascii_lower(css_trim_view(std::string_view(s_num).substr(
            static_cast<std::size_t>(end - s_num.c_str()))));
        out = MediaQuery::Bound{};
        if (unit.empty() || unit == "px") out.value = number;
        else if (unit == "em" || unit == "rem" || unit == "pc") out.value = number * 16.0f;
        else if (unit == "pt") out.value = number * (96.0f / 72.0f);
        else if (unit == "in") out.value = number * 96.0f;
        else if (unit == "cm") out.value = number * (96.0f / 2.54f);
        else if (unit == "mm") out.value = number * (96.0f / 25.4f);
        else if (unit == "q") out.value = number * (96.0f / 101.6f);
        else if (unit == "vw" || unit == "vi") out.vw = number;
        else if (unit == "vh" || unit == "vb") out.vh = number;
        else if (unit == "vmin") out.vmin = number;
        else if (unit == "vmax") out.vmax = number;
        else return false;
        return true;
    };
    std::function<bool(std::string_view, MediaQuery::Bound&)> parse_length_bound =
        [&](std::string_view raw, MediaQuery::Bound& out) -> bool {
        const std::string_view sv = css_trim_view(raw);
        if (sv.size() > 5 && ascii_lower(sv.substr(0, 5)) == "calc(" && sv.back() == ')') {
            std::string_view inner = css_trim_view(sv.substr(5, sv.size() - 6));
            if (inner.empty()) return false;
            out = MediaQuery::Bound{};
            float sign = 1.0f;
            std::size_t pos = 0;
            while (pos < inner.size()) {
                std::size_t next = pos;
                int depth = 0;
                while (next < inner.size()) {
                    if (inner[next] == '(') ++depth;
                    else if (inner[next] == ')' && depth > 0) --depth;
                    else if (depth == 0 && next > pos && css_is_space(inner[next - 1]) &&
                             (inner[next] == '+' || inner[next] == '-') &&
                             next + 1 < inner.size() && css_is_space(inner[next + 1])) {
                        break;
                    }
                    ++next;
                }
                MediaQuery::Bound term;
                if (!parse_length_bound(inner.substr(pos, next - pos), term)) return false;
                out.value += sign * term.value;
                out.vw += sign * term.vw;
                out.vh += sign * term.vh;
                out.vmin += sign * term.vmin;
                out.vmax += sign * term.vmax;
                if (next >= inner.size()) break;
                sign = (inner[next] == '-') ? -1.0f : 1.0f;
                pos = next + 1;
            }
            return true;
        }
        return parse_length_atom(sv, out);
    };
    auto parse_resolution_val = [&](std::string_view raw, float& out) -> bool {
        const std::string_view sv = css_trim_view(raw);
        if (sv.empty()) return false;
        const std::string s_num(sv);
        char* end = nullptr;
        const float n = std::strtof(s_num.c_str(), &end);
        if (end == s_num.c_str() || !std::isfinite(n) || n < 0.0f) return false;
        const std::string unit = ascii_lower(css_trim_view(std::string_view(s_num).substr(
            static_cast<std::size_t>(end - s_num.c_str()))));
        if (unit == "dpi") out = n / 96.0f;
        else if (unit == "dpcm") out = n * (2.54f / 96.0f);
        else if (unit == "dppx" || unit == "x") out = n;
        else return false;
        return true;
    };
    auto parse_color_val = [&](std::string_view raw, float& out) -> bool {
        const std::string_view sv = css_trim_view(raw);
        if (sv.empty()) return false;
        const std::string s_num(sv);
        char* end = nullptr;
        const float n = std::strtof(s_num.c_str(), &end);
        if (end != s_num.c_str() + s_num.size() || !std::isfinite(n) || n < 0.0f) return false;
        out = n;
        return true;
    };
    auto parse_ratio_val = [&](std::string_view raw, float& out) -> bool {
        const std::string_view sv = css_trim_view(raw);
        if (sv.empty()) return false;
        const std::size_t slash = sv.find('/');
        if (slash == std::string_view::npos) {
            const std::string s_num(sv);
            char* end = nullptr;
            const float n = std::strtof(s_num.c_str(), &end);
            if (end != s_num.c_str() + s_num.size() || !std::isfinite(n) || n <= 0.0f) return false;
            out = n;
            return true;
        }
        const std::string lhs(css_trim_view(sv.substr(0, slash)));
        const std::string rhs(css_trim_view(sv.substr(slash + 1)));
        char* end1 = nullptr;
        char* end2 = nullptr;
        const float w = std::strtof(lhs.c_str(), &end1);
        const float h = std::strtof(rhs.c_str(), &end2);
        if (end1 != lhs.c_str() + lhs.size() || end2 != rhs.c_str() + rhs.size()) return false;
        if (!std::isfinite(w) || !std::isfinite(h) || w < 0.0f || h < 0.0f ||
            (w == 0.0f && h == 0.0f)) {
            return false;
        }
        out = (h == 0.0f) ? std::numeric_limits<float>::infinity() : (w / h);
        return true;
    };

    // Parse every "(...)" feature expression
    size_t pos = 0;
    size_t group_count = 0;
    while (pos < s.size()) {
        size_t open = s.find('(', pos);
        if (open == std::string::npos) break;
        int depth = 1;
        size_t i = open + 1;
        for (; i < s.size() && depth > 0; ++i) {
            if (s[i] == '(') ++depth;
            else if (s[i] == ')') --depth;
        }
        if (depth != 0) break;
        ++group_count;
        if (mq.negated && prefix.empty() && group_count > 1) {
            mq.has_unknown = true;
            break;
        }
        std::string_view expr = css_trim_view(std::string_view(s).substr(open + 1, (i - 1) - (open + 1)));
        pos = i;

        bool expr_negated = false;
        while (!expr.empty()) {
            if ((expr.rfind("not ", 0) == 0 || expr.rfind("not\t", 0) == 0 || expr.rfind("not(", 0) == 0)) {
                std::string_view rest = css_trim_view(expr.substr(3));
                if (rest.size() >= 2 && rest.front() == '(' && rest.back() == ')') {
                    expr_negated = !expr_negated;
                    expr = css_trim_view(rest.substr(1, rest.size() - 2));
                    continue;
                }
            }
            if (expr.size() >= 2 && expr.front() == '(' && expr.back() == ')') {
                int nd = 0;
                bool wraps_whole = true;
                for (size_t k = 0; k + 1 < expr.size(); ++k) {
                    if (expr[k] == '(') ++nd;
                    else if (expr[k] == ')') {
                        --nd;
                        if (nd == 0) { wraps_whole = false; break; }
                    }
                }
                if (wraps_whole) {
                    expr = css_trim_view(expr.substr(1, expr.size() - 2));
                    continue;
                }
            }
            break;
        }

        if (!expr.empty() && expr.front() == '(') {
            MediaQuery sub = parse_single_media_query(expr);
            if (expr_negated) sub.negated = !sub.negated;
            mq.conjunctive.push_back(std::move(sub));
            continue;
        }

        auto colon = expr.find(':');
        if (colon != std::string_view::npos) {
            std::string_view name = css_trim_view(expr.substr(0, colon));
            std::string_view val = css_trim_view(expr.substr(colon + 1));
            auto add_length_feature = [&](MediaQuery::BoundAxis axis, bool has_min, bool has_max) {
                MediaQuery::Bound b;
                if (!parse_length_bound(val, b)) {
                    mq.has_unknown = true;
                    return;
                }
                const bool pure_px = (b.vw == 0.0f && b.vh == 0.0f && b.vmin == 0.0f && b.vmax == 0.0f);
                if (!expr_negated && pure_px && axis == MediaQuery::BoundAxis::Width) {
                    if (has_min) apply_width_bound(true, false, b.value);
                    if (has_max) apply_width_bound(false, false, b.value);
                } else if (!expr_negated && pure_px && axis == MediaQuery::BoundAxis::Height) {
                    if (has_min) apply_height_bound(true, false, b.value);
                    if (has_max) apply_height_bound(false, false, b.value);
                } else {
                    b.axis = axis;
                    b.is_exact = has_min && has_max;
                    b.is_min = has_min && !has_max;
                    b.negated = expr_negated;
                    mq.bounds.push_back(b);
                }
            };
            auto add_ratio_feature = [&](MediaQuery::BoundAxis axis, bool has_min, bool has_max) {
                float ratio = 0.0f;
                if (!parse_ratio_val(val, ratio)) {
                    mq.has_unknown = true;
                    return;
                }
                MediaQuery::Bound b;
                b.axis = axis;
                b.value = ratio;
                b.is_exact = has_min && has_max;
                b.is_min = has_min && !has_max;
                b.negated = expr_negated;
                mq.bounds.push_back(b);
            };
            auto add_scalar_feature = [&](MediaQuery::BoundAxis axis, bool has_min, bool has_max, float v) {
                MediaQuery::Bound b;
                b.axis = axis;
                b.value = v;
                b.is_exact = has_min && has_max;
                b.is_min = has_min && !has_max;
                b.negated = expr_negated;
                mq.bounds.push_back(b);
            };
            if (name == "max-width" || name == "max-inline-size") add_length_feature(MediaQuery::BoundAxis::Width, false, true);
            else if (name == "min-width" || name == "min-inline-size") add_length_feature(MediaQuery::BoundAxis::Width, true, false);
            else if (name == "width" || name == "inline-size") add_length_feature(MediaQuery::BoundAxis::Width, true, true);
            else if (name == "max-height" || name == "max-block-size") add_length_feature(MediaQuery::BoundAxis::Height, false, true);
            else if (name == "min-height" || name == "min-block-size") add_length_feature(MediaQuery::BoundAxis::Height, true, false);
            else if (name == "height" || name == "block-size") add_length_feature(MediaQuery::BoundAxis::Height, true, true);
            else if (name == "max-device-width") add_length_feature(MediaQuery::BoundAxis::DeviceWidth, false, true);
            else if (name == "min-device-width") add_length_feature(MediaQuery::BoundAxis::DeviceWidth, true, false);
            else if (name == "device-width") add_length_feature(MediaQuery::BoundAxis::DeviceWidth, true, true);
            else if (name == "max-device-height") add_length_feature(MediaQuery::BoundAxis::DeviceHeight, false, true);
            else if (name == "min-device-height") add_length_feature(MediaQuery::BoundAxis::DeviceHeight, true, false);
            else if (name == "device-height") add_length_feature(MediaQuery::BoundAxis::DeviceHeight, true, true);
            else if (name == "max-aspect-ratio") add_ratio_feature(MediaQuery::BoundAxis::AspectRatio, false, true);
            else if (name == "min-aspect-ratio") add_ratio_feature(MediaQuery::BoundAxis::AspectRatio, true, false);
            else if (name == "aspect-ratio") add_ratio_feature(MediaQuery::BoundAxis::AspectRatio, true, true);
            else if (name == "max-device-aspect-ratio") add_ratio_feature(MediaQuery::BoundAxis::DeviceAspectRatio, false, true);
            else if (name == "min-device-aspect-ratio") add_ratio_feature(MediaQuery::BoundAxis::DeviceAspectRatio, true, false);
            else if (name == "device-aspect-ratio") add_ratio_feature(MediaQuery::BoundAxis::DeviceAspectRatio, true, true);
            else if (name == "max-resolution" || name == "min-resolution" || name == "resolution") {
                float res = 0.0f;
                if (!parse_resolution_val(val, res)) { mq.has_unknown = true; }
                else add_scalar_feature(MediaQuery::BoundAxis::Resolution, name != "max-resolution", name != "min-resolution", res);
            } else if (name == "max-device-pixel-ratio" || name == "min-device-pixel-ratio" ||
                       name == "device-pixel-ratio" || name == "-webkit-max-device-pixel-ratio" ||
                       name == "-webkit-min-device-pixel-ratio" || name == "-webkit-device-pixel-ratio") {
                float dpr = 0.0f;
                if (!parse_color_val(val, dpr)) { mq.has_unknown = true; }
                else {
                    const bool has_min = (name != "max-device-pixel-ratio" && name != "-webkit-max-device-pixel-ratio");
                    const bool has_max = (name != "min-device-pixel-ratio" && name != "-webkit-min-device-pixel-ratio");
                    add_scalar_feature(MediaQuery::BoundAxis::Resolution, has_min, has_max, dpr);
                }
            } else if (name == "max-color" || name == "min-color" || name == "color") {
                float bits = 0.0f;
                if (!parse_color_val(val, bits)) { mq.has_unknown = true; }
                else add_scalar_feature(MediaQuery::BoundAxis::Color, name != "max-color", name != "min-color", bits);
            } else if (name == "max-color-index" || name == "min-color-index" || name == "color-index") {
                float v = 0.0f;
                if (!parse_color_val(val, v)) { mq.has_unknown = true; }
                else add_scalar_feature(MediaQuery::BoundAxis::Zero, name != "max-color-index", name != "min-color-index", v);
            } else if (name == "max-monochrome" || name == "min-monochrome" || name == "monochrome") {
                float v = 0.0f;
                if (!parse_color_val(val, v)) { mq.has_unknown = true; }
                else add_scalar_feature(MediaQuery::BoundAxis::Zero, name != "max-monochrome", name != "min-monochrome", v);
            } else if (name == "grid") {
                float v = 0.0f;
                if (!parse_color_val(val, v)) { mq.has_unknown = true; }
                else if (v == 0.0f) { if (expr_negated) mq.always_false = true; }
                else if (v == 1.0f) { if (!expr_negated) mq.always_false = true; }
                else mq.has_unknown = true;
            } else if (name == "prefers-color-scheme") {
                if (val == "dark") { if (!expr_negated) mq.always_false = true; }
                else if (val == "light") { if (expr_negated) mq.always_false = true; }
                else mq.has_unknown = true;
            } else if (name == "prefers-reduced-motion") {
                if (val == "reduce") { if (!expr_negated) mq.always_false = true; }
                else if (val == "no-preference") { if (expr_negated) mq.always_false = true; }
                else mq.has_unknown = true;
            } else if (name == "prefers-reduced-transparency") {
                if (val == "no-preference") { if (expr_negated) mq.always_false = true; }
                else mq.has_unknown = true;
            } else if (name == "prefers-contrast") {
                if (val == "no-preference") { if (expr_negated) mq.always_false = true; }
                else if (val == "more" || val == "less" || val == "custom") { if (!expr_negated) mq.always_false = true; }
                else mq.has_unknown = true;
            } else if (name == "inverted-colors") {
                if (val == "none") { if (expr_negated) mq.always_false = true; }
                else mq.has_unknown = true;
            } else if (name == "forced-colors") {
                if (val == "none") { if (expr_negated) mq.always_false = true; }
                else if (val == "active") { if (!expr_negated) mq.always_false = true; }
                else mq.has_unknown = true;
            } else if (name == "dynamic-range") {
                if (val == "standard") { if (expr_negated) mq.always_false = true; }
                else if (val == "high") { if (!expr_negated) mq.always_false = true; }
                else mq.has_unknown = true;
            } else if (name == "display-mode") {
                if (val == "browser") { if (expr_negated) mq.always_false = true; }
                else mq.has_unknown = true;
            } else if (name == "scripting") {
                if (val == "enabled") { if (expr_negated) mq.always_false = true; }
                else if (val == "none" || val == "initial-only") { if (!expr_negated) mq.always_false = true; }
                else mq.has_unknown = true;
            } else if (name == "color-gamut") {
                if (val == "srgb") { if (expr_negated) mq.always_false = true; }
                else if (val == "p3" || val == "rec2020") { if (!expr_negated) mq.always_false = true; }
                else mq.has_unknown = true;
            } else if (name == "update") {
                if (val == "fast") { if (expr_negated) mq.always_false = true; }
                else if (val == "slow" || val == "none") { if (!expr_negated) mq.always_false = true; }
                else mq.has_unknown = true;
            } else if (name == "overflow-block" || name == "overflow-inline") {
                if (val == "scroll") { if (expr_negated) mq.always_false = true; }
                else if (val == "visible" || val == "none" || val == "clip") { if (!expr_negated) mq.always_false = true; }
                else mq.has_unknown = true;
            } else if (name == "scan") {
                if (val == "progressive") { if (expr_negated) mq.always_false = true; }
                else mq.has_unknown = true;
            } else if (name == "environment-blending") {
                if (val == "opaque") { if (expr_negated) mq.always_false = true; }
                else mq.has_unknown = true;
            } else if (name == "video-dynamic-range") {
                mq.has_unknown = true;
            } else if (name == "pointer" || name == "any-pointer") {
                if (val == "coarse" || val == "fine") { if (!expr_negated) mq.always_false = true; }
                else if (val == "none") { if (expr_negated) mq.always_false = true; }
                else mq.has_unknown = true;
            } else if (name == "hover" || name == "any-hover") {
                if (val == "hover") { if (!expr_negated) mq.always_false = true; }
                else if (val == "none") { if (expr_negated) mq.always_false = true; }
                else mq.has_unknown = true;
            } else if (name == "orientation") {
                if (!expr_negated && val == "portrait") mq.orientation = 1;
                else if (!expr_negated && val == "landscape") mq.orientation = 2;
                else if (expr_negated && val == "portrait") mq.orientation = 2;
                else if (expr_negated && val == "landscape") mq.orientation = 1;
                else mq.has_unknown = true;
            } else {
                mq.has_unknown = true;
            }
            continue;
        }

        // Media Queries Level 4 range comparisons: (width >= 768px), (400px <= width <= 800px), etc.
        std::string es(expr);
        std::vector<std::string> tokens;
        for (size_t ti = 0; ti < es.size();) {
            while (ti < es.size() && css_is_space(es[ti])) ++ti;
            if (ti >= es.size()) break;
            if (es[ti] == '<' || es[ti] == '>' || es[ti] == '=') {
                std::string op(1, es[ti++]);
                if (ti < es.size() && (es[ti] == '=' || es[ti] == '<' || es[ti] == '>')) op += es[ti++];
                tokens.push_back(std::move(op));
            } else {
                size_t start = ti;
                while (ti < es.size() && !css_is_space(es[ti]) && es[ti] != '<' && es[ti] != '>' && es[ti] != '=') ++ti;
                tokens.push_back(es.substr(start, ti - start));
            }
        }
        auto axis_of = [](const std::string& dim, MediaQuery::BoundAxis& axis) -> bool {
            if (dim == "width" || dim == "inline-size") { axis = MediaQuery::BoundAxis::Width; return true; }
            if (dim == "height" || dim == "block-size") { axis = MediaQuery::BoundAxis::Height; return true; }
            if (dim == "device-width") { axis = MediaQuery::BoundAxis::DeviceWidth; return true; }
            if (dim == "device-height") { axis = MediaQuery::BoundAxis::DeviceHeight; return true; }
            if (dim == "aspect-ratio") { axis = MediaQuery::BoundAxis::AspectRatio; return true; }
            if (dim == "device-aspect-ratio") { axis = MediaQuery::BoundAxis::DeviceAspectRatio; return true; }
            if (dim == "resolution" || dim == "device-pixel-ratio" || dim == "-webkit-device-pixel-ratio") {
                axis = MediaQuery::BoundAxis::Resolution; return true;
            }
            if (dim == "color") { axis = MediaQuery::BoundAxis::Color; return true; }
            if (dim == "color-index" || dim == "monochrome") { axis = MediaQuery::BoundAxis::Zero; return true; }
            return false;
        };
        auto is_valid_op = [](const std::string& op) {
            return op == "=" || op == "<" || op == "<=" || op == ">" || op == ">=";
        };
        auto apply_range = [&](const std::string& dim, const std::string& op, const std::string& val_tok) {
            if (!is_valid_op(op)) { mq.has_unknown = true; return; }
            MediaQuery::BoundAxis axis = MediaQuery::BoundAxis::Width;
            if (!axis_of(dim, axis)) { mq.has_unknown = true; return; }
            if (axis == MediaQuery::BoundAxis::AspectRatio || axis == MediaQuery::BoundAxis::DeviceAspectRatio) {
                float ratio = 0.0f;
                if (!parse_ratio_val(val_tok, ratio)) { mq.has_unknown = true; return; }
                MediaQuery::Bound b;
                b.axis = axis;
                b.value = ratio;
                b.negated = expr_negated;
                if (op == "=") b.is_exact = true;
                else if (op == ">=" || op == ">") { b.is_min = true; b.exclusive = (op == ">"); }
                else { b.is_min = false; b.exclusive = (op == "<"); }
                mq.bounds.push_back(b);
                return;
            }
            if (axis == MediaQuery::BoundAxis::Resolution || axis == MediaQuery::BoundAxis::Color ||
                axis == MediaQuery::BoundAxis::Zero) {
                float val = 0.0f;
                const bool ok_val = (dim == "resolution")
                                        ? parse_resolution_val(val_tok, val)
                                        : parse_color_val(val_tok, val);
                if (!ok_val) { mq.has_unknown = true; return; }
                MediaQuery::Bound b;
                b.axis = axis;
                b.value = val;
                b.negated = expr_negated;
                if (op == "=") b.is_exact = true;
                else if (op == ">=" || op == ">") { b.is_min = true; b.exclusive = (op == ">"); }
                else { b.is_min = false; b.exclusive = (op == "<"); }
                mq.bounds.push_back(b);
                return;
            }
            MediaQuery::Bound b;
            if (!parse_length_bound(val_tok, b)) { mq.has_unknown = true; return; }
            const bool pure_px = (b.vw == 0.0f && b.vh == 0.0f && b.vmin == 0.0f && b.vmax == 0.0f);
            if (!expr_negated && pure_px && axis == MediaQuery::BoundAxis::Width) {
                if (op == ">=" || op == ">") apply_width_bound(true, op == ">", b.value);
                else if (op == "<=" || op == "<") apply_width_bound(false, op == "<", b.value);
                else { apply_width_bound(true, false, b.value); apply_width_bound(false, false, b.value); }
                return;
            }
            if (!expr_negated && pure_px && axis == MediaQuery::BoundAxis::Height) {
                if (op == ">=" || op == ">") apply_height_bound(true, op == ">", b.value);
                else if (op == "<=" || op == "<") apply_height_bound(false, op == "<", b.value);
                else { apply_height_bound(true, false, b.value); apply_height_bound(false, false, b.value); }
                return;
            }
            b.axis = axis;
            b.negated = expr_negated;
            if (op == "=") b.is_exact = true;
            else if (op == ">=" || op == ">") { b.is_min = true; b.exclusive = (op == ">"); }
            else { b.is_min = false; b.exclusive = (op == "<"); }
            mq.bounds.push_back(b);
        };
        auto invert_op = [](const std::string& op) -> std::string {
            if (op == "<=") return ">=";
            if (op == "<") return ">";
            if (op == ">=") return "<=";
            if (op == ">") return "<";
            return op;
        };
        MediaQuery::BoundAxis unused_axis = MediaQuery::BoundAxis::Width;
        if (tokens.size() == 1) {
            if (axis_of(tokens[0], unused_axis)) {
                if (unused_axis != MediaQuery::BoundAxis::AspectRatio &&
                    unused_axis != MediaQuery::BoundAxis::DeviceAspectRatio) {
                    MediaQuery::Bound b;
                    b.axis = unused_axis;
                    b.is_min = true;
                    b.exclusive = true;
                    b.value = 0.0f;
                    b.negated = expr_negated;
                    mq.bounds.push_back(b);
                } else if (expr_negated) {
                    mq.always_false = true;
                }
            } else if (tokens[0] == "hover" || tokens[0] == "any-hover" || tokens[0] == "monochrome" ||
                       tokens[0] == "color-index" || tokens[0] == "prefers-contrast" ||
                       tokens[0] == "forced-colors" || tokens[0] == "prefers-reduced-motion" ||
                       tokens[0] == "prefers-reduced-transparency" || tokens[0] == "inverted-colors") {
                if (!expr_negated) mq.always_false = true;
            } else if (tokens[0] == "pointer" || tokens[0] == "any-pointer" ||
                       tokens[0] == "prefers-color-scheme" || tokens[0] == "orientation" ||
                       tokens[0] == "scripting" || tokens[0] == "dynamic-range" ||
                       tokens[0] == "color-gamut" || tokens[0] == "display-mode" ||
                       tokens[0] == "update" || tokens[0] == "overflow-block" ||
                       tokens[0] == "overflow-inline" || tokens[0] == "scan" ||
                       tokens[0] == "environment-blending") {
                if (expr_negated) mq.always_false = true;
            } else {
                mq.has_unknown = true;
            }
        } else if (tokens.size() == 3) {
            if (axis_of(tokens[0], unused_axis)) apply_range(tokens[0], tokens[1], tokens[2]);
            else if (axis_of(tokens[2], unused_axis)) apply_range(tokens[2], invert_op(tokens[1]), tokens[0]);
            else mq.has_unknown = true;
        } else if (tokens.size() == 5 && axis_of(tokens[2], unused_axis)) {
            apply_range(tokens[2], invert_op(tokens[1]), tokens[0]);
            apply_range(tokens[2], tokens[3], tokens[4]);
        } else if (tokens.size() > 1 || expr_negated) {
            mq.has_unknown = true;
        }
    }

    return mq;
}

MediaQuery CssParser::parse_media_query(std::string_view str) {
    std::string cleaned = strip_css_comments(str);
    auto parts = split_top_level(cleaned, ',');
    if (parts.size() <= 1) {
        return parse_single_media_query(parts.empty() ? std::string_view{} : parts[0]);
    }
    MediaQuery list;
    for (auto part : parts) {
        list.alternatives.push_back(parse_single_media_query(part));
    }
    return list;
}

// A trim of the ASCII spaces at both ends: the evaluator reads the text
// between the margins whole — the spaces inside carry the grammar (`and`
// between its operands) and only the ones the comma split leaves at the
// edges are noise.
std::string media_strip_space(std::string_view text) {
    std::size_t start = 0;
    std::size_t end = text.size();
    while (start < end && (text[start] == ' ' || text[start] == '\t' ||
                           text[start] == '\n' || text[start] == '\r' ||
                           text[start] == '\f')) {
        ++start;
    }
    while (end > start && (text[end - 1] == ' ' || text[end - 1] == '\t' ||
                           text[end - 1] == '\n' || text[end - 1] == '\r' ||
                           text[end - 1] == '\f')) {
        --end;
    }
    return std::string(text.substr(start, end - start));
}

// Media Queries 4 §3, in one evaluator for every reader (Phase 857):
// `window.matchMedia`, a sheet's `media` list, an `@media` rule in the
// cascade that paints and the one behind `getComputedStyle` all ask it
// (Phase 1234: the two cascades used to read a `@media` rule through two
// weaker readers of their own, which is how `@media screen and` applied).
// The window and the device it asks about arrive as arguments;
// `evaluate_media_query` in DomBindings.cpp is the realm wrapper that
// supplies the page's own, and the frame's device is the root ancestor
// viewport. // second matrix, 8 December 2026: Chromium answers the page's window, and
// the old constants answered another one at 1024x768). The grammar is the
// level-4 one: a comma list is any-of, `only` is a modifier of a media
// type, `not` negates the whole of a type query and the first group of a
// condition query, `and` binds tighter than `or` — and its operand may
// carry its own `not` (`screen and not (monochrome)`) — an unknown media
// type is valid and matches nothing (so `not bogus` matches), an unknown
// feature or one whose value does not fit its grammar is the third answer
// and cannot be matched through `not`, and a query that does not parse is
// `not all` — false whatever stands before it. Where the *text* of a
// query ends with a group or a `calc(` still open, what is open is closed
// where the text ends, the way a CSS token stream closes its constructs
// at the end of input; CSS comments are whitespace wherever whitespace
// stands (Phase 949: `not` used to be read as nothing, and any type or
bool media_query_text_matches(const std::string& query, double viewport_w, double viewport_h,
                              const std::string& device_type, double device_w, double device_h,
                              bool hover_is_none) {
    // The window and the device arrive as arguments: the caller extracts
    // them from the window it asks about — the realm's document, or the
    // frame's own (a frame's device size is the root ancestor viewport, the
    // top-level browsing context, so nested iframes see the screen rather
    // than their own box). Where no device stands apart, the device is the
    // window.
    if (device_w < 0.0) {
        device_w = viewport_w;
        device_h = viewport_h;
    }
    const double k_window_w = viewport_w;
    const double k_window_h = viewport_h;
    const double k_device_w = device_w;
    const double k_device_h = device_h;
    const double k_dppx = 1.0;                        // a 96 dpi screen
    const double k_ratio = (viewport_w == 0.0 && viewport_h == 0.0)
                               ? -1.0
                               : (viewport_h > 0.0 ? viewport_w / viewport_h : std::numeric_limits<double>::infinity());
    const double k_device_ratio = (device_w == 0.0 && device_h == 0.0)
                                      ? -1.0
                                      : (device_h > 0.0 ? device_w / device_h : std::numeric_limits<double>::infinity());
    const double k_color_bits = 8.0;                  // an sRGB screen

    // The three answers a condition gives (Media Queries 4 §3.2): an
    // unknown feature is not false — `or` with a true answer is true, `and`
    // with a false one is false, and a `not` leaves it unknown — and a
    // query that ends unknown does not match.
    enum class MediaAnswer { False, True, Unknown };
    auto answer_of = [](bool ok) { return ok ? MediaAnswer::True : MediaAnswer::False; };
    auto negate = [](MediaAnswer a) {
        return a == MediaAnswer::True ? MediaAnswer::False
             : a == MediaAnswer::False ? MediaAnswer::True : MediaAnswer::Unknown;
    };
    auto combine_and = [](MediaAnswer a, MediaAnswer b) {
        if (a == MediaAnswer::False || b == MediaAnswer::False) return MediaAnswer::False;
        if (a == MediaAnswer::Unknown || b == MediaAnswer::Unknown) return MediaAnswer::Unknown;
        return MediaAnswer::True;
    };
    auto combine_or = [](MediaAnswer a, MediaAnswer b) {
        if (a == MediaAnswer::True || b == MediaAnswer::True) return MediaAnswer::True;
        if (a == MediaAnswer::Unknown || b == MediaAnswer::Unknown) return MediaAnswer::Unknown;
        return MediaAnswer::False;
    };

    // A grammar refusal a group finds (`==` where one `=` stands, a `min-`
    // name in the range form): the query does not parse, `not all`.
    bool parse_poison = false;

    // A cursor over one query's text. `failed` is the query that does not
    // parse: it poisons the whole query to `not all`, false whatever a
    // leading `not` says.
    struct Cursor {
        const std::string& s;
        std::size_t i{0};
        bool failed{false};

        static bool is_space(char c) {
            return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
        }
        void skip_ws() {
            // CSS comments are whitespace wherever whitespace stands; one
            // the text ends inside ends with the text.
            for (;;) {
                while (i < s.size() && is_space(s[i])) ++i;
                if (i + 1 < s.size() && s[i] == '/' && s[i + 1] == '*') {
                    i += 2;
                    while (i + 1 < s.size() && !(s[i] == '*' && s[i + 1] == '/')) ++i;
                    if (i < s.size()) i += 2;
                    continue;
                }
                return;
            }
        }
        bool at_end() { skip_ws(); return i >= s.size(); }
        bool peek(char c) { skip_ws(); return i < s.size() && s[i] == c; }
        // One ident: a letter, a hyphen or an underscore to start, then
        // those plus digits.
        std::string ident() {
            skip_ws();
            std::size_t start = i;
            if (i < s.size() && (isalpha(static_cast<unsigned char>(s[i])) ||
                                 s[i] == '-' || s[i] == '_')) {
                ++i;
                while (i < s.size() && (isalnum(static_cast<unsigned char>(s[i])) ||
                                        s[i] == '-' || s[i] == '_')) {
                    ++i;
                }
            }
            return s.substr(start, i - start);
        }
        // A keyword of the grammar: the ident, with whitespace or the end
        // behind it — `not(` is a function token, not the keyword, and the
        // query it opens does not parse.
        bool keyword(const char* w) {
            std::size_t save = i;
            if (ascii_lower(ident()) != w) {
                i = save;
                return false;
            }
            if (i < s.size() && s[i] == '(') {
                failed = true;
                i = save;
                return false;
            }
            return true;
        }
        // The text from the cursor to the `)` that closes the group the
        // caller has already taken, balanced over nested parens. Where the
        // text ends with the group still open, the group is closed where
        // the text ends — a CSS token stream closes its constructs at the
        // end of input, and the query is the one that results, not a
        // malformed one (the landing watch's matrix, 8 December 2026:
        // `screen and (min-width: 100px` and `((color)` match).
        std::string balanced_inner() {
            std::string out;
            int depth = 0;
            while (i < s.size()) {
                const char ch = s[i];
                if (ch == '(') {
                    ++depth;
                } else if (ch == ')') {
                    if (depth == 0) return out;
                    --depth;
                }
                out += ch;
                ++i;
            }
            return out;
        }
    };

    // A `<length>`: a number and the unit it names, as px — 0 may stand
    // without a unit — a `calc()` of such lengths added and subtracted, or
    // the viewport units `vw`/`vh`/`vmin`/`vmax`. A `calc(` the text ends
    // inside is closed where the text ends.
    auto parse_length = [&](const std::string& raw, double& out) {
        const std::string text = media_strip_space(raw);
        if (text.empty()) return false;
        if (ascii_lower(text).rfind("calc(", 0) == 0) {
            std::string body = text.substr(5);
            if (!body.empty() && body.back() == ')') body.pop_back();
            // else the text ends inside the calc: closed there.
            double total = 0;
            double sign = 1.0;
            bool have_term = false;
            std::size_t j = 0;
            while (j < body.size()) {
                if (Cursor::is_space(body[j])) { ++j; continue; }
                if (body[j] == '+') { sign = 1.0; ++j; continue; }
                if (body[j] == '-') { sign = -1.0; ++j; continue; }
                const std::size_t start = j;
                while (j < body.size() && !Cursor::is_space(body[j]) &&
                       body[j] != '+' && body[j] != '-') {
                    ++j;
                }
                const std::string term = body.substr(start, j - start);
                char* end = nullptr;
                const double number = std::strtod(term.c_str(), &end);
                if (end == term.c_str()) return false;
                const std::string unit = ascii_lower(std::string(end));
                double px = number;
                if (unit == "px" || (number == 0 && unit.empty())) {
                } else if (unit == "em" || unit == "rem") px = number * 16.0;
                else if (unit == "pt") px = number * 96.0 / 72.0;
                else if (unit == "in") px = number * 96.0;
                else if (unit == "cm") px = number * 96.0 / 2.54;
                else if (unit == "mm") px = number * 96.0 / 25.4;
                else if (unit == "q") px = number * 96.0 / 101.6;
                else if (unit == "vw") px = number * k_window_w / 100.0;
                else if (unit == "vh") px = number * k_window_h / 100.0;
                else if (unit == "vmin") px = number * std::min(k_window_w, k_window_h) / 100.0;
                else if (unit == "vmax") px = number * std::max(k_window_w, k_window_h) / 100.0;
                else return false;
                total += sign * px;
                sign = 1.0;
                have_term = true;
            }
            if (!have_term) return false;
            out = total;
            return true;
        }
        char* end = nullptr;
        const double number = std::strtod(text.c_str(), &end);
        if (end == text.c_str()) return false;
        const std::string unit = ascii_lower(std::string(end));
        if (unit.empty()) {
            if (number != 0) return false;
            out = 0;
            return true;
        }
        if (unit == "px") { out = number; return true; }
        if (unit == "em" || unit == "rem") { out = number * 16.0; return true; }
        if (unit == "pt") { out = number * 96.0 / 72.0; return true; }
        if (unit == "in") { out = number * 96.0; return true; }
        if (unit == "cm") { out = number * 96.0 / 2.54; return true; }
        if (unit == "mm") { out = number * 96.0 / 25.4; return true; }
        if (unit == "q") { out = number * 96.0 / 101.6; return true; }
        if (unit == "vw") { out = number * k_window_w / 100.0; return true; }
        if (unit == "vh") { out = number * k_window_h / 100.0; return true; }
        if (unit == "vmin") { out = number * std::min(k_window_w, k_window_h) / 100.0; return true; }
        if (unit == "vmax") { out = number * std::max(k_window_w, k_window_h) / 100.0; return true; }
        return false;
    };

    // A `<ratio>`: two numbers around a `/`, or one bare number.
    auto parse_ratio = [](const std::string& raw, double& out) {
        const std::string text = media_strip_space(raw);
        const std::size_t slash = text.find('/');
        if (slash == std::string::npos) {
            char* end = nullptr;
            const double number = std::strtod(text.c_str(), &end);
            if (end != text.c_str() && *end == '\0' && number > 0) {
                out = number;
                return true;
            }
            return false;
        }
        const std::string w_text = media_strip_space(text.substr(0, slash));
        const std::string h_text = media_strip_space(text.substr(slash + 1));
        char* end = nullptr;
        const double w = std::strtod(w_text.c_str(), &end);
        if (end != w_text.c_str() + w_text.size() || w < 0) return false;
        const double h = std::strtod(h_text.c_str(), &end);
        if (end != h_text.c_str() + h_text.size() || h < 0 || (w == 0 && h == 0)) return false;
        out = (h == 0) ? std::numeric_limits<double>::infinity() : (w / h);
        return true;
    };

    // A `<resolution>`: dpi, dpcm, dppx or the `x` shorthand, as dppx.
    auto parse_resolution = [](const std::string& raw, double& out) {
        const std::string text = media_strip_space(raw);
        char* end = nullptr;
        const double number = std::strtod(text.c_str(), &end);
        if (end == text.c_str()) return false;
        const std::string unit = ascii_lower(std::string(end));
        if (unit == "dpi") { out = number / 96.0; return true; }
        if (unit == "dpcm") { out = number * 2.54 / 96.0; return true; }
        if (unit == "dppx" || unit == "x") { out = number; return true; }
        return false;
    };

    // A bare number, with no unit behind it.
    auto parse_number = [](const std::string& raw, double& out) {
        const std::string text = media_strip_space(raw);
        char* end = nullptr;
        const double number = std::strtod(text.c_str(), &end);
        if (end == text.c_str() || *end != '\0') return false;
        out = number;
        return true;
    };

    auto is_min = [](const std::string& name) { return name.rfind("min-", 0) == 0; };
    auto is_max = [](const std::string& name) { return name.rfind("max-", 0) == 0; };
    auto bare_name = [&](const std::string& name) {
        return (is_min(name) || is_max(name)) ? name.substr(4) : name;
    };

    // One feature, with `""` as its value in the boolean context. Unknown is
    // the answer for a feature the engine does not know and for a value that
    // does not fit the feature's grammar — a browser that knows neither
    // answers the same way (Media Queries 4 §3.2).
    auto eval_feature = [&](const std::string& raw_name,
                            const std::string& raw_value) -> MediaAnswer {
        std::string name = ascii_lower(media_strip_space(raw_name));
        // The -webkit device-pixel-ratio family: the prefix stands before
        // the min- and max- the bare name is read through.
        if (name.rfind("-webkit-", 0) == 0) name = name.substr(8);
        const std::string value = media_strip_space(raw_value);
        const bool bool_ctx = value.empty();
        const std::string bare = bare_name(name);
        const bool want_min = is_min(name);
        const bool want_max = is_max(name);

        auto compare = [&](double wanted, double actual) -> MediaAnswer {
            if (want_min) return answer_of(actual >= wanted);
            if (want_max) return answer_of(actual <= wanted);
            if (wanted == actual) return MediaAnswer::True;
            return answer_of(std::abs(actual - wanted) < 1e-6);
        };

        // Width, height and their device cousins, with min- and max-.
        if (bare == "width" || bare == "inline-size") {
            if (bool_ctx) return answer_of(k_window_w > 0.0);
            double wanted = 0;
            if (!parse_length(value, wanted)) return MediaAnswer::Unknown;
            return compare(wanted, k_window_w);
        }
        if (bare == "height" || bare == "block-size") {
            if (bool_ctx) return answer_of(k_window_h > 0.0);
            double wanted = 0;
            if (!parse_length(value, wanted)) return MediaAnswer::Unknown;
            return compare(wanted, k_window_h);
        }
        if (bare == "device-width") {
            if (bool_ctx) return answer_of(k_device_w > 0.0);
            double wanted = 0;
            if (!parse_length(value, wanted)) return MediaAnswer::Unknown;
            return compare(wanted, k_device_w);
        }
        if (bare == "device-height") {
            if (bool_ctx) return answer_of(k_device_h > 0.0);
            double wanted = 0;
            if (!parse_length(value, wanted)) return MediaAnswer::Unknown;
            return compare(wanted, k_device_h);
        }
        // A ratio, and the device one.
        if (bare == "aspect-ratio") {
            if (bool_ctx) return MediaAnswer::True;
            double wanted = 0;
            if (!parse_ratio(value, wanted)) return MediaAnswer::Unknown;
            if (k_ratio < 0.0) return MediaAnswer::True;
            return compare(wanted, k_ratio);
        }
        if (bare == "device-aspect-ratio") {
            if (bool_ctx) return MediaAnswer::True;
            double wanted = 0;
            if (!parse_ratio(value, wanted)) return MediaAnswer::Unknown;
            if (k_device_ratio < 0.0) return MediaAnswer::True;
            return compare(wanted, k_device_ratio);
        }
        // A resolution, and the -webkit device-pixel-ratio beside it.
        if (bare == "resolution") {
            if (bool_ctx) return MediaAnswer::True;
            double wanted = 0;
            if (!parse_resolution(value, wanted)) return MediaAnswer::Unknown;
            return compare(wanted, k_dppx);
        }
        if (bare == "device-pixel-ratio") {
            if (bool_ctx) return MediaAnswer::True;
            double wanted = 0;
            if (!parse_number(value, wanted)) return MediaAnswer::Unknown;
            return compare(wanted, k_dppx);
        }
        // What kind of surface the engine is, and how it behaves.
        if (name == "orientation") {
            if (bool_ctx) return MediaAnswer::True;
            const std::string v = ascii_lower(value);
            if (v == "landscape") return answer_of(k_window_w > k_window_h);
            if (v == "portrait") return answer_of(k_window_h >= k_window_w);
            return MediaAnswer::Unknown;
        }
        if (name == "prefers-color-scheme") {
            if (bool_ctx) return MediaAnswer::True;
            const std::string v = ascii_lower(value);
            if (v == "light") return MediaAnswer::True;
            if (v == "dark") return MediaAnswer::False;
            return MediaAnswer::Unknown;
        }
        if (name == "prefers-reduced-motion") {
            if (bool_ctx) return MediaAnswer::False;
            const std::string v = ascii_lower(value);
            if (v == "no-preference") return MediaAnswer::True;
            if (v == "reduce") return MediaAnswer::False;
            return MediaAnswer::Unknown;
        }
        if (name == "prefers-reduced-transparency") {
            if (bool_ctx) return MediaAnswer::False;
            if (ascii_lower(value) == "no-preference") return MediaAnswer::True;
            return MediaAnswer::Unknown;
        }
        if (name == "prefers-contrast") {
            if (bool_ctx) return MediaAnswer::False;
            const std::string v = ascii_lower(value);
            if (v == "no-preference") return MediaAnswer::True;
            if (v == "more" || v == "less" || v == "custom") return MediaAnswer::False;
            return MediaAnswer::Unknown;
        }
        if (name == "inverted-colors") {
            if (bool_ctx) return MediaAnswer::False;
            if (ascii_lower(value) == "none") return MediaAnswer::True;
            return MediaAnswer::Unknown;
        }
        if (name == "forced-colors") {
            if (bool_ctx) return MediaAnswer::False;
            const std::string v = ascii_lower(value);
            if (v == "none") return MediaAnswer::True;
            if (v == "active") return MediaAnswer::False;
            return MediaAnswer::Unknown;
        }
        if (name == "dynamic-range") {
            if (bool_ctx) return MediaAnswer::True;
            const std::string v = ascii_lower(value);
            if (v == "standard") return MediaAnswer::True;
            if (v == "high") return MediaAnswer::False;
            return MediaAnswer::Unknown;
        }
        if (name == "video-dynamic-range") {
            return MediaAnswer::Unknown;
        }
        if (name == "display-mode") {
            if (bool_ctx) return MediaAnswer::True;
            if (ascii_lower(value) == "browser") return MediaAnswer::True;
            return MediaAnswer::Unknown;
        }
        if (name == "scripting") {
            if (bool_ctx) return MediaAnswer::True;
            const std::string v = ascii_lower(value);
            if (v == "enabled") return MediaAnswer::True;
            if (v == "none" || v == "initial-only") return MediaAnswer::False;
            return MediaAnswer::Unknown;
        }
        if (name == "color-gamut") {
            if (bool_ctx) return MediaAnswer::True;
            const std::string v = ascii_lower(value);
            if (v == "srgb") return MediaAnswer::True;
            if (v == "p3" || v == "rec2020") return MediaAnswer::False;
            return MediaAnswer::Unknown;
        }
        if (bare == "color") {
            if (bool_ctx) return MediaAnswer::True;
            double wanted = 0;
            if (!parse_number(value, wanted)) return MediaAnswer::Unknown;
            return compare(wanted, k_color_bits);
        }
        if (bare == "color-index") {
            // No indexed palette here: the boolean context is false, so
            // `not (color-index)` matches (the watch's matrix).
            if (bool_ctx) return MediaAnswer::False;
            double wanted = 0;
            if (!parse_number(value, wanted)) return MediaAnswer::Unknown;
            return compare(wanted, 0.0);
        }
        if (bare == "monochrome") {
            // Not a monochrome screen: the boolean context is false, so
            // `(monochrome)` does not match and `not (monochrome)` does.
            if (bool_ctx) return MediaAnswer::False;
            double wanted = 0;
            if (!parse_number(value, wanted)) return MediaAnswer::Unknown;
            return compare(wanted, 0.0);
        }
        if (name == "grid") {
            if (bool_ctx) return MediaAnswer::True;
            double wanted = 0;
            if (!parse_number(value, wanted)) return MediaAnswer::Unknown;
            if (wanted == 0) return MediaAnswer::True;
            if (wanted == 1) return MediaAnswer::False;
            return MediaAnswer::Unknown;
        }
        if (name == "update") {
            if (bool_ctx) return MediaAnswer::True;
            const std::string v = ascii_lower(value);
            if (v == "fast") return MediaAnswer::True;
            if (v == "slow" || v == "none") return MediaAnswer::False;
            return MediaAnswer::Unknown;
        }
        if (name == "overflow-block" || name == "overflow-inline") {
            if (bool_ctx) return MediaAnswer::True;
            const std::string v = ascii_lower(value);
            if (v == "scroll") return MediaAnswer::True;
            if (v == "visible" || v == "none" || v == "clip") return MediaAnswer::False;
            return MediaAnswer::Unknown;
        }
        if (name == "hover" || name == "any-hover") {
            if (hover_is_none) {
                if (bool_ctx) return MediaAnswer::False;
                const std::string v = ascii_lower(value);
                if (v == "none") return MediaAnswer::True;
                if (v == "hover") return MediaAnswer::False;
                return MediaAnswer::Unknown;
            }
            if (bool_ctx) return MediaAnswer::True;
            const std::string v = ascii_lower(value);
            if (v == "hover") return MediaAnswer::True;
            if (v == "none") return MediaAnswer::False;
            return MediaAnswer::Unknown;
        }
        // The headless screen has no pointing device: `none` is its answer,
        // and neither `fine` nor `coarse` is.
        if (name == "pointer" || name == "any-pointer") {
            if (bool_ctx) return MediaAnswer::True;
            const std::string v = ascii_lower(value);
            if (v == "none") return MediaAnswer::True;
            if (v == "fine" || v == "coarse") return MediaAnswer::False;
            return MediaAnswer::Unknown;
        }
        if (name == "scan") {
            if (bool_ctx) return MediaAnswer::True;
            if (ascii_lower(value) == "progressive") return MediaAnswer::True;
            return MediaAnswer::Unknown;
        }
        if (name == "environment-blending") {
            if (bool_ctx) return MediaAnswer::True;
            if (ascii_lower(value) == "opaque") return MediaAnswer::True;
            return MediaAnswer::Unknown;
        }
        // A feature this engine does not know: unknown, not false.
        return MediaAnswer::Unknown;
    };

    // The answer a feature family gives here, for the modern range form:
    // the family's value, or whether the name is one the range form takes.
    auto range_value = [&](const std::string& name, double& out) {
        const std::string bare = ascii_lower(name);
        if (bare == "width" || bare == "inline-size") { out = k_window_w; return true; }
        if (bare == "height" || bare == "block-size") { out = k_window_h; return true; }
        if (bare == "device-width") { out = k_device_w; return true; }
        if (bare == "device-height") { out = k_device_h; return true; }
        if (bare == "aspect-ratio") { out = k_ratio; return true; }
        if (bare == "device-aspect-ratio") { out = k_device_ratio; return true; }
        if (bare == "resolution" || bare == "device-pixel-ratio") { out = k_dppx; return true; }
        if (bare == "color") { out = k_color_bits; return true; }
        if (bare == "color-index" || bare == "monochrome") { out = 0.0; return true; }
        return false;
    };
    auto range_side = [&](const std::string& side, const std::string& bare, double& out) {
        if (bare == "width" || bare == "inline-size" || bare == "height" ||
            bare == "block-size" || bare == "device-width" || bare == "device-height") {
            return parse_length(side, out);
        }
        if (bare == "aspect-ratio" || bare == "device-aspect-ratio") return parse_ratio(side, out);
        if (bare == "resolution") return parse_resolution(side, out);
        if (bare == "device-pixel-ratio" || bare == "color" || bare == "color-index" ||
            bare == "monochrome") {
            return parse_number(side, out);
        }
        return false;
    };
    // One comparison of the range form: the token is `<` or `<=` when it
    // reads toward the smaller side (`less_than`), and the name sits on one
    // side of it — `name < wanted`, `wanted < name`, and the inclusive
    // forms of both.
    auto range_compare = [&](bool name_on_left, bool less_than, bool inclusive,
                             bool equality, double wanted, double actual) {
        if (actual < 0.0) return MediaAnswer::True;
        if (equality) {
            // `=`: equality, whichever side the name sat on.
            return answer_of(actual == wanted ||
                             (std::isfinite(actual) && std::isfinite(wanted) && std::abs(actual - wanted) < 1e-6));
        }
        bool ok;
        if (name_on_left) {
            ok = less_than ? (inclusive ? actual <= wanted : actual < wanted)
                           : (inclusive ? actual >= wanted : actual > wanted);
        } else {
            ok = less_than ? (inclusive ? actual >= wanted : actual > wanted)
                           : (inclusive ? actual <= wanted : actual < wanted);
        }
        return answer_of(ok);
    };

    // One `(...)` group the cursor stands at: the text between its
    // parentheses, read balanced. A group the text ends inside is closed
    // where the text ends; anything else standing where the group ends is
    // a query that does not parse.
    auto read_group = [](Cursor& c) -> std::string {
        c.skip_ws();
        if (c.i >= c.s.size() || c.s[c.i] != '(') {
            c.failed = true;
            return std::string();
        }
        ++c.i;
        const std::string inner = c.balanced_inner();
        if (!c.failed) {
            c.skip_ws();
            if (c.i < c.s.size()) {
                if (c.s[c.i] == ')') ++c.i;
                else c.failed = true;
            }
            // The text ending inside the group is no failure: the group is
            // closed there and the query read as it stands.
        }
        return inner;
    };

    // One `(...)` group, from its inner text: a feature, a modern range
    // around one, or a media condition nested inside.
    std::function<MediaAnswer(const std::string&)> eval_condition_text;
    auto eval_group_inner = [&](const std::string& inner) -> MediaAnswer {
        const std::string text = media_strip_space(inner);
        if (text.empty()) return MediaAnswer::Unknown;  // `()` does not hold a question
        // A nested condition: it opens with a group, or with the `not` of
        // `not (…)` — a condition has no other way to begin.
        if (text.front() == '(') return eval_condition_text(text);
        {
            Cursor probe{text, 0, false};
            const std::string first = probe.ident();
            probe.skip_ws();
            if (ascii_lower(first) == "not" && probe.i < text.size() && text[probe.i] == '(') {
                return eval_condition_text(text);
            }
        }
        // A feature with its value, split at the top-level colon.
        {
            int depth = 0;
            std::size_t colon = std::string::npos;
            for (std::size_t j = 0; j < text.size(); ++j) {
                if (text[j] == '(') ++depth;
                else if (text[j] == ')') { if (depth > 0) --depth; }
                else if (text[j] == ':' && depth == 0) { colon = j; break; }
            }
            if (colon != std::string::npos) {
                const std::string name = text.substr(0, colon);
                const std::string value = text.substr(colon + 1);
                if (media_strip_space(value).empty()) return MediaAnswer::Unknown;
                return eval_feature(name, value);
            }
        }
        // The modern range form: `name >= value`, `value <= name <= value`,
        // and the other ways, with `<` and `>` strict.
        {
            std::size_t op_at = std::string::npos;
            bool inclusive = true;
            bool less_than = true;
            bool equality = false;
            int depth = 0;
            for (std::size_t j = 0; j < text.size(); ++j) {
                if (text[j] == '(') ++depth;
                else if (text[j] == ')') { if (depth > 0) --depth; }
                else if (depth == 0 && (text[j] == '<' || text[j] == '>' || text[j] == '=')) {
                    op_at = j;
                    less_than = text[j] == '<';
                    equality = text[j] == '=';
                    inclusive = equality || (j + 1 < text.size() && text[j + 1] == '=');
                    break;
                }
            }
            if (op_at != std::string::npos) {
                std::size_t op_end = op_at;
                while (op_end < text.size() &&
                       (text[op_end] == '<' || text[op_end] == '>' || text[op_end] == '=')) {
                    ++op_end;
                }
                const std::string op = text.substr(op_at, op_end - op_at);
                if (op != "=" && op != "<" && op != "<=" && op != ">" && op != ">=") {
                    // `==`, `=<`, `=>`: no operators of the grammar — the
                    // query does not parse.
                    parse_poison = true;
                    return MediaAnswer::False;
                }
                less_than = (op == "<" || op == "<=");
                equality = (op == "=");
                inclusive = (op == "=" || op == "<=" || op == ">=");
                const std::string left = media_strip_space(text.substr(0, op_at));
                const std::string after = media_strip_space(text.substr(op_end));
                // A second operator makes it a chain `a <= name <= b`, with
                // the name in the middle.
                std::size_t op2_at = std::string::npos;
                std::size_t op2_end = 0;
                for (std::size_t j = 0; j < after.size(); ++j) {
                    if (after[j] == '<' || after[j] == '>' || after[j] == '=') {
                        op2_at = j;
                        op2_end = j;
                        while (op2_end < after.size() &&
                               (after[op2_end] == '<' || after[op2_end] == '>' || after[op2_end] == '=')) {
                            ++op2_end;
                        }
                        break;
                    }
                }
                // Which side the name sits on: an ident opens the text, or
                // the chain puts it in the middle.
                const bool name_on_left = !left.empty() &&
                                          isalpha(static_cast<unsigned char>(left.front()));
                double actual = 0;
                if (op2_at != std::string::npos) {
                    if (equality) return MediaAnswer::Unknown;
                    const std::string op2 = after.substr(op2_at, op2_end - op2_at);
                    if (op2 != "<" && op2 != "<=" && op2 != ">" && op2 != ">=") {
                        // A malformed chain comparator: no parse.
                        parse_poison = true;
                        return MediaAnswer::False;
                    }
                    const bool less_than2 = (op2 == "<" || op2 == "<=");
                    const bool inclusive2 = (op2 == "<=" || op2 == ">=");
                    if (less_than != less_than2) return MediaAnswer::Unknown;
                    const std::string name = ascii_lower(media_strip_space(after.substr(0, op2_at)));
                    // The range form takes bare names only: a `min-`/`max-`
                    // name is a query that does not parse.
                    if (is_min(name) || is_max(name)) {
                        parse_poison = true;
                        return MediaAnswer::False;
                    }
                    if (!range_value(name, actual)) return MediaAnswer::Unknown;
                    // One value on each side of the name, each operator its
                    // own direction and inclusiveness: the first operator
                    // has the name on its right, the second on its left.
                    const std::string high_side = media_strip_space(after.substr(op2_end));
                    double low = 0;
                    double high = 0;
                    if (!range_side(left, name, low) || !range_side(high_side, name, high)) {
                        return MediaAnswer::Unknown;
                    }
                    const MediaAnswer low_ok = range_compare(false, less_than, inclusive, false, low, actual);
                    const MediaAnswer high_ok = range_compare(true, less_than2, inclusive2, false, high, actual);
                    return combine_and(low_ok, high_ok);
                }
                const std::string name = ascii_lower(name_on_left ? left : after);
                // The range form takes bare names only: a `min-`/`max-`
                // name is a query that does not parse.
                if (is_min(name) || is_max(name)) {
                    parse_poison = true;
                    return MediaAnswer::False;
                }
                const std::string side = name_on_left ? after : left;
                if (!range_value(name, actual)) return MediaAnswer::Unknown;
                double wanted = 0;
                if (!range_side(side, name, wanted)) return MediaAnswer::Unknown;
                // The name sat on the left of the operator when it opened
                // the text, and on the right otherwise.
                return range_compare(name_on_left, less_than, inclusive, equality, wanted, actual);
            }
        }
        // A bare feature: the boolean context.
        {
            Cursor probe{text, 0, false};
            const std::string name = probe.ident();
            probe.skip_ws();
            if (!probe.at_end() || name.empty()) return MediaAnswer::Unknown;
            return eval_feature(name, "");
        }
    };

    // One media query — no commas in it: `[only | not]? media-type
    // [and group]*`, or a media condition: `not`? group [and group]*
    // [or group]*. The `not` of a type query negates the whole of it; the
    // `not` of a condition negates its first group (Media Queries 4 §3.1).
    eval_condition_text = [&](const std::string& text) -> MediaAnswer {
        Cursor c{text, 0, false};
        parse_poison = false;
        bool modifier_not = false;
        bool modifier_only = false;
        if (c.keyword("not")) modifier_not = true;
        else if (c.keyword("only")) modifier_only = true;
        c.skip_ws();
        if (c.at_end()) {
            // An empty query matches everything; a bare `not` or `only` does
            // not parse.
            if (modifier_not || modifier_only) c.failed = true;
            return c.failed ? MediaAnswer::False : MediaAnswer::True;
        }

        MediaAnswer first = MediaAnswer::Unknown;
        bool type_form = false;
        if (!c.peek('(')) {
            // A media type. `only` is its modifier; a second modifier (`not
            // only screen`) does not parse.
            const std::string type = ascii_lower(c.ident());
            if (type.empty()) {
                c.failed = true;
                return MediaAnswer::False;
            }
            type_form = true;
            if (modifier_not && modifier_only) c.failed = true;
            // Known types answer; `screen` is what this engine is, `all` is
            // every device, and every other name — `print`, `speech`, the
            // legacy ones, or one no browser knows — is valid and matches
            // nothing, so `not bogus` matches.
            first = (type == "all" || type == device_type) ? MediaAnswer::True : MediaAnswer::False;
        } else {
            if (modifier_only) c.failed = true;   // `only (color)` is not a query
            first = eval_group_inner(read_group(c));
        }
        if (modifier_not && !type_form) {
            first = negate(first);
            // `not (color)` is a whole condition: nothing follows it —
            // Chromium 158 answers `not all` for `not (color) and
            // (monochrome)` and for `not (color) or (color)`.
            c.skip_ws();
            if (!c.at_end()) c.failed = true;
        }

        // The conjunctions: `and` groups first, then `or` groups — an `and`
        // after an `or` began does not parse, and nothing but those two may
        // follow. An operand may carry its own `not` before its group in
        // the type form (`screen and not (monochrome)`); a condition chain
        // takes its groups bare, for the same browser refuses `(color) and
        // not (monochrome)`.
        MediaAnswer acc = first;
        bool or_phase = false;
        std::vector<MediaAnswer> ors;
        while (!c.at_end()) {
            auto operand = [&]() -> MediaAnswer {
                if (!c.peek('(')) {
                    if (type_form && c.keyword("not")) {
                        return negate(eval_group_inner(read_group(c)));
                    }
                    c.failed = true;
                    return MediaAnswer::False;
                }
                return eval_group_inner(read_group(c));
            };
            if (c.keyword("and")) {
                if (or_phase) {
                    c.failed = true;
                    break;
                }
                acc = combine_and(acc, operand());
            } else if (c.keyword("or")) {
                if (type_form) {
                    // `screen or print`: no `or` behind a media type.
                    c.failed = true;
                    break;
                }
                or_phase = true;
                ors.push_back(operand());
            } else {
                c.failed = true;
                break;
            }
        }
        for (const MediaAnswer o : ors) acc = combine_or(acc, o);
        if (modifier_not && type_form) acc = negate(acc);
        if (c.failed || parse_poison) return MediaAnswer::False;
        return acc;
    };

    // The comma list: any of its alternatives matching is the list matching
    // (an empty query matches everything; an empty alternative is `not all`).
    const std::string trimmed = media_strip_space(query);
    if (trimmed.empty()) return true;
    std::size_t start = 0;
    int depth = 0;
    bool any = false;
    for (std::size_t j = 0; j <= trimmed.size(); ++j) {
        if (j == trimmed.size() || (trimmed[j] == ',' && depth == 0)) {
            const std::string alternative = media_strip_space(trimmed.substr(start, j - start));
            start = j + 1;
            if (alternative.empty()) {
                // An empty alternative is `not all`: it does not match.
                continue;
            }
            if (eval_condition_text(alternative) == MediaAnswer::True) {
                any = true;
                break;
            }
            continue;
        }
        if (trimmed[j] == '(') ++depth;
        else if (trimmed[j] == ')') { if (depth > 0) --depth; }
    }
    return any;
}

// ---------------------------------------------------------------------------
// The canonical text of a media query (CSSOM §4.2, serialising; every law
// here is the browser's own, measured against Chromium 158 on 19 December
// 2026). A query that does not parse is `not all` — as an alternative of a
// list, with the alternatives around it kept. A type lowercases (`SCREEN`
// reads `screen`), and `all` drops where features follow (`all and
// (min-width: 100px)` reads `(min-width: 100px)`), but a modified `all`
// keeps its type (`not all and (color)` reads as written). A feature the
// parser knows re-serialises its name and its value: `(COLOR: 8)` reads
// `(color: 8)`, `(aspect-ratio: 4/3)` reads `(aspect-ratio: 4 / 3)`,
// `(width>=768px)` reads `(width >= 768px)`, `( min-width : 100px )` reads
// `(min-width: 100px)`. A feature the parser does not know — an unknown
// name, a value its grammar refuses (`(min-width: 100xx)`, `(grid: 2)`),
// a `==` where one `=` stands, a `min-` name in the range form — is kept
// as the source wrote it, spaces and capitals and all (`( MIN-WIDTH :
// 100xx )` reads unchanged). A group the text ends inside is closed where
// the text ends, so `((color)` reads `((color))`. A value that is a
// `calc()` keeps the source's text: the browser re-serialises the calc
// itself, and that engine is not this one's to ask.
// ---------------------------------------------------------------------------

namespace {

// The value grammar a known feature's name carries, and the keyword values
// the keyword features take.
enum class MediaValueForm { Length, Ratio, Number, Resolution, Keyword, Grid };

struct MediaFeatureForm {
    const char* name;
    MediaValueForm form;
    const char* words;  // the keyword values, space-separated; "" for the rest
};

const std::vector<MediaFeatureForm>& media_feature_forms() {
    static const std::vector<MediaFeatureForm> forms = {
        {"width", MediaValueForm::Length, ""},
        {"min-width", MediaValueForm::Length, ""},
        {"max-width", MediaValueForm::Length, ""},
        {"height", MediaValueForm::Length, ""},
        {"min-height", MediaValueForm::Length, ""},
        {"max-height", MediaValueForm::Length, ""},
        {"inline-size", MediaValueForm::Length, ""},
        {"min-inline-size", MediaValueForm::Length, ""},
        {"max-inline-size", MediaValueForm::Length, ""},
        {"block-size", MediaValueForm::Length, ""},
        {"min-block-size", MediaValueForm::Length, ""},
        {"max-block-size", MediaValueForm::Length, ""},
        {"device-width", MediaValueForm::Length, ""},
        {"min-device-width", MediaValueForm::Length, ""},
        {"max-device-width", MediaValueForm::Length, ""},
        {"device-height", MediaValueForm::Length, ""},
        {"min-device-height", MediaValueForm::Length, ""},
        {"max-device-height", MediaValueForm::Length, ""},
        {"aspect-ratio", MediaValueForm::Ratio, ""},
        {"min-aspect-ratio", MediaValueForm::Ratio, ""},
        {"max-aspect-ratio", MediaValueForm::Ratio, ""},
        {"device-aspect-ratio", MediaValueForm::Ratio, ""},
        {"min-device-aspect-ratio", MediaValueForm::Ratio, ""},
        {"max-device-aspect-ratio", MediaValueForm::Ratio, ""},
        {"resolution", MediaValueForm::Resolution, ""},
        {"min-resolution", MediaValueForm::Resolution, ""},
        {"max-resolution", MediaValueForm::Resolution, ""},
        {"device-pixel-ratio", MediaValueForm::Number, ""},
        {"min-device-pixel-ratio", MediaValueForm::Number, ""},
        {"max-device-pixel-ratio", MediaValueForm::Number, ""},
        {"-webkit-device-pixel-ratio", MediaValueForm::Number, ""},
        {"-webkit-min-device-pixel-ratio", MediaValueForm::Number, ""},
        {"-webkit-max-device-pixel-ratio", MediaValueForm::Number, ""},
        {"color", MediaValueForm::Number, ""},
        {"min-color", MediaValueForm::Number, ""},
        {"max-color", MediaValueForm::Number, ""},
        {"color-index", MediaValueForm::Number, ""},
        {"min-color-index", MediaValueForm::Number, ""},
        {"max-color-index", MediaValueForm::Number, ""},
        {"monochrome", MediaValueForm::Number, ""},
        {"min-monochrome", MediaValueForm::Number, ""},
        {"max-monochrome", MediaValueForm::Number, ""},
        {"grid", MediaValueForm::Grid, ""},
        {"orientation", MediaValueForm::Keyword, "portrait landscape"},
        {"scan", MediaValueForm::Keyword, "progressive interlace"},
        {"scripting", MediaValueForm::Keyword, "enabled initial-only none"},
        {"update", MediaValueForm::Keyword, "fast slow none"},
        {"overflow-block", MediaValueForm::Keyword, "visible hidden clip scroll auto"},
        {"overflow-inline", MediaValueForm::Keyword, "visible hidden clip scroll auto"},
        {"display-mode", MediaValueForm::Keyword, "fullscreen standalone minimal-ui browser"},
        {"hover", MediaValueForm::Keyword, "hover none"},
        {"any-hover", MediaValueForm::Keyword, "hover none"},
        {"pointer", MediaValueForm::Keyword, "none coarse fine"},
        {"any-pointer", MediaValueForm::Keyword, "none coarse fine"},
        {"prefers-color-scheme", MediaValueForm::Keyword, "light dark"},
        {"prefers-reduced-motion", MediaValueForm::Keyword, "no-preference reduce"},
        {"prefers-reduced-transparency", MediaValueForm::Keyword, "no-preference"},
        {"prefers-contrast", MediaValueForm::Keyword, "no-preference more less custom"},
        {"forced-colors", MediaValueForm::Keyword, "none active"},
        {"inverted-colors", MediaValueForm::Keyword, "none"},
        {"dynamic-range", MediaValueForm::Keyword, "standard high"},
        {"video-dynamic-range", MediaValueForm::Keyword, "standard high"},
        {"color-gamut", MediaValueForm::Keyword, "srgb p3 rec2020"},
        {"environment-blending", MediaValueForm::Keyword, "opaque additive subtractive"},
    };
    return forms;
}

const MediaFeatureForm* media_feature_form(const std::string& lower_name) {
    for (const MediaFeatureForm& form : media_feature_forms()) {
        if (lower_name == form.name) return &form;
    }
    return nullptr;
}

bool media_word_in(const char* words, const std::string& lower_value) {
    const char* at = words;
    while (*at != '\0') {
        const char* end = at;
        while (*end != '\0' && *end != ' ') ++end;
        if (lower_value == std::string(at, end)) return true;
        at = *end == ' ' ? end + 1 : end;
    }
    return false;
}

// A trimmed copy: the ASCII spaces at the ends are gone.
std::string media_trim_copy(const std::string& text) {
    return std::string(css_trim_view(text));
}

// One ident, whole: letters, hyphens and underscores to start, then those
// plus digits.
bool media_all_ident(const std::string& text) {
    if (text.empty()) return false;
    if (!(std::isalpha(static_cast<unsigned char>(text[0])) || text[0] == '-' || text[0] == '_')) return false;
    for (const char c : text) {
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_')) return false;
    }
    return true;
}

// One name an identifier may carry — and none of the grammar's reserved
// words, which cannot be one (`and`, `or`, `not`, `only`).
bool media_is_name(const std::string& text) {
    if (!media_all_ident(text)) return false;
    const std::string lower = ascii_lower(text);
    return lower != "and" && lower != "or" && lower != "not" && lower != "only";
}

std::string media_condition_canonical(const std::string& text);

// The canonical value of a known feature, or "" when the value does not fit
// the grammar. `raw` arrives trimmed and keeps the case the source wrote;
// the number keeps its digits, the unit and the keywords lowercase.
std::string media_value_canonical(const MediaFeatureForm& form, const std::string& raw) {
    if (raw.empty()) return "";
    for (const char c : raw) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f') return "";
    }
    switch (form.form) {
    case MediaValueForm::Length:
    case MediaValueForm::Number:
    case MediaValueForm::Resolution: {
        char* end = nullptr;
        const double number = std::strtod(raw.c_str(), &end);
        if (end == raw.c_str()) return "";
        const std::string number_text(raw.c_str(), end - raw.c_str());
        const std::string unit = ascii_lower(std::string(end));
        if (form.form == MediaValueForm::Number) {
            if (!unit.empty()) return "";
            return number_text;
        }
        if (form.form == MediaValueForm::Length && unit.empty()) {
            // A length may stand without its unit only at 0.
            if (number != 0) return "";
            return number_text;
        }
        if (form.form == MediaValueForm::Length) {
            static const char* k_units[] = {"px", "em", "rem", "ex", "ch", "ic", "pt", "pc",
                                            "in", "cm", "mm", "q", "vw", "vh", "vi", "vb",
                                            "vmin", "vmax"};
            for (const char* u : k_units) {
                if (unit == u) return number_text + unit;
            }
            return "";
        }
        static const char* k_resolution_units[] = {"dpi", "dpcm", "dppx", "x"};
        for (const char* u : k_resolution_units) {
            if (unit == u) return number_text + unit;
        }
        return "";
    }
    case MediaValueForm::Ratio: {
        // Numbers around a `/` — spaces are allowed there — or one bare number.
        const std::size_t slash = raw.find('/');
        if (slash == std::string::npos) {
            char* end = nullptr;
            std::strtod(raw.c_str(), &end);
            if (end != raw.c_str() + raw.size()) return "";
            char* probe = nullptr;
            if (std::strtod(raw.c_str(), &probe) <= 0) return "";
            return raw;
        }
        const std::string w = media_trim_copy(raw.substr(0, slash));
        const std::string h = media_trim_copy(raw.substr(slash + 1));
        char* w_end = nullptr;
        char* h_end = nullptr;
        const double w_number = std::strtod(w.c_str(), &w_end);
        const double h_number = std::strtod(h.c_str(), &h_end);
        if (w.empty() || h.empty() || w_end != w.c_str() + w.size() || h_end != h.c_str() + h.size() ||
            w_number <= 0 || h_number <= 0) {
            return "";
        }
        return w + " / " + h;
    }
    case MediaValueForm::Keyword: {
        const std::string lower = ascii_lower(raw);
        return media_word_in(form.words, lower) ? lower : "";
    }
    case MediaValueForm::Grid:
        return raw == "0" || raw == "1" ? raw : "";
    }
    return "";
}

// The bare names the range form takes — a `min-` name is not one of them
// (`(min-width >= 100px)` is a feature that does not parse and is kept as
// written) — with the value grammar each family carries.
const MediaFeatureForm* media_range_form(const std::string& lower_name) {
    static const MediaFeatureForm k_forms[] = {
        {"width", MediaValueForm::Length, ""},
        {"inline-size", MediaValueForm::Length, ""},
        {"height", MediaValueForm::Length, ""},
        {"block-size", MediaValueForm::Length, ""},
        {"device-width", MediaValueForm::Length, ""},
        {"device-height", MediaValueForm::Length, ""},
        {"aspect-ratio", MediaValueForm::Ratio, ""},
        {"device-aspect-ratio", MediaValueForm::Ratio, ""},
        {"resolution", MediaValueForm::Resolution, ""},
        {"device-pixel-ratio", MediaValueForm::Number, ""},
        {"-webkit-device-pixel-ratio", MediaValueForm::Number, ""},
        {"color", MediaValueForm::Number, ""},
        {"color-index", MediaValueForm::Number, ""},
        {"monochrome", MediaValueForm::Number, ""},
    };
    for (const MediaFeatureForm& form : k_forms) {
        if (lower_name == form.name) return &form;
    }
    return nullptr;
}

// A cursor over one alternative's text: the same reading the evaluator
// does, building text instead of an answer. CSS comments are whitespace
// wherever whitespace stands.
struct MediaCanonicalCursor {
    const std::string& s;
    std::size_t i{0};
    bool failed{false};

    static bool is_space(char c) {
        return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
    }
    void skip_ws() {
        for (;;) {
            while (i < s.size() && is_space(s[i])) ++i;
            if (i + 1 < s.size() && s[i] == '/' && s[i + 1] == '*') {
                i += 2;
                while (i + 1 < s.size() && !(s[i] == '*' && s[i + 1] == '/')) ++i;
                if (i < s.size()) i += 2;
                continue;
            }
            return;
        }
    }
    bool at_end() { skip_ws(); return i >= s.size(); }
    bool peek(char c) { skip_ws(); return i < s.size() && s[i] == c; }
    std::string ident() {
        skip_ws();
        const std::size_t start = i;
        if (i < s.size() && (std::isalpha(static_cast<unsigned char>(s[i])) || s[i] == '-' || s[i] == '_')) {
            ++i;
            while (i < s.size() && (std::isalnum(static_cast<unsigned char>(s[i])) || s[i] == '-' || s[i] == '_')) {
                ++i;
            }
        }
        return s.substr(start, i - start);
    }
    bool keyword(const char* w) {
        const std::size_t save = i;
        if (ascii_lower(ident()) != w) {
            i = save;
            return false;
        }
        if (i < s.size() && s[i] == '(') {
            failed = true;
            i = save;
            return false;
        }
        return true;
    }
    // The text to the group's closing `)`, balanced over nested parens; a
    // group the text ends inside closes there, without a failure. The `)`
    // is consumed when it is there, and `closed` says it was.
    std::string group_inner(bool& closed) {
        skip_ws();
        closed = false;
        if (i >= s.size() || s[i] != '(') {
            failed = true;
            return "";
        }
        ++i;
        std::string out;
        int depth = 0;
        while (i < s.size()) {
            const char ch = s[i];
            if (ch == '(') {
                ++depth;
                out += ch;
                ++i;
                continue;
            }
            if (ch == ')') {
                if (depth == 0) {
                    ++i;
                    closed = true;
                    return out;
                }
                --depth;
            }
            out += ch;
            ++i;
        }
        return out;
    }
};

// The canonical text of one parenthesised group, from the source between
// its parens exactly as written (`closed` says the `)` stood — where the
// text ends inside, the group closes there). A feature the parser knows
// re-serialises; anything else keeps the source's text. Never empty.
std::string media_group_canonical(const std::string& inner_raw) {
    const std::string trimmed = media_trim_copy(inner_raw);
    if (trimmed.empty()) return "(" + inner_raw + ")";
    // A nested condition: it opens with a group, or with a `not` that has
    // one behind it.
    if (trimmed.front() == '(' || (trimmed.rfind("not", 0) == 0 && media_trim_copy(trimmed.substr(3)).size() > 0 &&
                                   media_trim_copy(trimmed.substr(3))[0] == '(')) {
        const std::string inner = media_condition_canonical(trimmed);
        if (!inner.empty()) return "(" + inner + ")";
        return "(" + inner_raw + ")";
    }
    // A feature with its value, split at the top-level colon.
    {
        int depth = 0;
        std::size_t colon = std::string::npos;
        for (std::size_t j = 0; j < trimmed.size(); ++j) {
            if (trimmed[j] == '(') ++depth;
            else if (trimmed[j] == ')') { if (depth > 0) --depth; }
            else if (trimmed[j] == ':' && depth == 0) { colon = j; break; }
        }
        if (colon != std::string::npos) {
            const std::string name = media_trim_copy(trimmed.substr(0, colon));
            const std::string value = media_trim_copy(trimmed.substr(colon + 1));
            if (media_is_name(name)) {
                const std::string lower = ascii_lower(name);
                const MediaFeatureForm* form = media_feature_form(lower);
                if (form && !value.empty()) {
                    const std::string canon = media_value_canonical(*form, value);
                    if (!canon.empty()) return "(" + lower + ": " + canon + ")";
                }
            }
            return "(" + inner_raw + ")";
        }
    }
    // The range form: one comparison, or a chain with the name in the
    // middle. `<` and `>` may carry their `=`; a bare `=` stands alone, so
    // `==` and `=<` are shapes no comparison takes and the group is kept
    // as written.
    {
        struct MediaRangeOp {
            std::size_t at;
            std::string op;
        };
        std::vector<MediaRangeOp> ops;
        for (std::size_t j = 0; j < trimmed.size();) {
            const char ch = trimmed[j];
            if (ch == '<' || ch == '>') {
                std::string op(1, ch);
                ++j;
                if (j < trimmed.size() && trimmed[j] == '=') {
                    op += '=';
                    ++j;
                }
                ops.push_back({j - op.size(), op});
                continue;
            }
            if (ch == '=') {
                ops.push_back({j, "="});
                ++j;
                continue;
            }
            ++j;
        }
        if (!ops.empty()) {
            auto side_of = [&](std::size_t from, std::size_t to) {
                return media_trim_copy(trimmed.substr(from, to - from));
            };
            const MediaFeatureForm* name_form = nullptr;
            std::string name;
            std::string left;
            std::string right;
            std::string left_op;
            std::string right_op;
            if (ops.size() == 1) {
                left = side_of(0, ops[0].at);
                right = side_of(ops[0].at + ops[0].op.size(), trimmed.size());
                if (media_is_name(left)) {
                    name = ascii_lower(left);
                    name_form = media_range_form(name);
                } else if (media_is_name(right)) {
                    name = ascii_lower(right);
                    name_form = media_range_form(name);
                }
                left_op = ops[0].op;
            } else if (ops.size() == 2) {
                left = side_of(0, ops[0].at);
                name = ascii_lower(side_of(ops[0].at + ops[0].op.size(), ops[1].at));
                right = side_of(ops[1].at + ops[1].op.size(), trimmed.size());
                if (media_is_name(side_of(ops[0].at + ops[0].op.size(), ops[1].at))) {
                    name_form = media_range_form(name);
                }
                left_op = ops[0].op;
                right_op = ops[1].op;
            }
            if (name_form && !left.empty() && !right.empty()) {
                if (ops.size() == 1) {
                    // The name sits on one side and the value on the other;
                    // only the value re-serialises.
                    const bool name_left = media_is_name(left);
                    if (name_left || media_is_name(right)) {
                        const std::string value_canon =
                            media_value_canonical(*name_form, name_left ? right : left);
                        if (!value_canon.empty()) {
                            if (name_left) return "(" + name + " " + left_op + " " + value_canon + ")";
                            return "(" + value_canon + " " + left_op + " " + name + ")";
                        }
                    }
                } else if (ops.size() == 2) {
                    // A chain: the name in the middle, a value on each side.
                    const std::string left_canon = media_value_canonical(*name_form, left);
                    const std::string right_canon = media_value_canonical(*name_form, right);
                    if (!left_canon.empty() && !right_canon.empty()) {
                        return "(" + left_canon + " " + left_op + " " + name + " " + right_op + " " +
                               right_canon + ")";
                    }
                }
            }
            return "(" + inner_raw + ")";
        }
    }
    // A bare feature: the boolean context. `(COLOR)` reads `(color)`; a
    // name the parser does not know is kept as written.
    if (media_is_name(trimmed)) {
        const std::string lower = ascii_lower(trimmed);
        if (media_feature_form(lower)) return "(" + lower + ")";
    }
    return "(" + inner_raw + ")";
}

// One condition — no commas: a group, then `and` and `or` groups. A leading
// `not` takes one parenthesised condition and nothing behind it, and no
// operand carries its own `not`: the type form is where `and not` lives.
// "" when it does not parse.
std::string media_condition_canonical(const std::string& text) {
    MediaCanonicalCursor c{text, 0, false};
    const bool leading_not = c.keyword("not");
    if (c.failed) return "";
    if (leading_not) {
        bool closed = false;
        const std::string inner = c.group_inner(closed);
        if (c.failed || !c.at_end()) return "";
        // The one group the `not` takes reads the way any group reads — its
        // feature's colon is spaced, a group it holds is nested the same way
        // — and where that read refuses, the text stands as written.
        return "not " + media_group_canonical(inner);
    }
    std::string out;
    {
        bool closed = false;
        const std::string inner = c.group_inner(closed);
        if (c.failed) return "";
        out = media_group_canonical(inner);
    }
    // The connectors: the first one sets the kind the condition speaks,
    // and a different one after it does not parse — `and` chains and `or`
    // chains each carry on, but the two do not mix (`(a) or (b) or (c)`
    // parses; `(a) or (b) and (c)` does not).
    bool and_kind = false;
    bool or_kind = false;
    for (;;) {
        if (c.at_end()) break;
        const bool is_and = c.keyword("and");
        const bool is_or = !is_and && c.keyword("or");
        if (!is_and && !is_or) return "";
        if ((is_and && or_kind) || (is_or && and_kind)) return "";
        and_kind = and_kind || is_and;
        or_kind = or_kind || is_or;
        if (!c.peek('(')) return "";
        bool closed = false;
        const std::string inner = c.group_inner(closed);
        if (c.failed) return "";
        const std::string next = media_group_canonical(inner);
        out += is_or ? " or " + next : " and " + next;
    }
    return out;
}

// One alternative of a list — no commas in it: `[only | not]? media-type
// [and [not] group]*`, or a condition: `[not] group [and group]* [or
// group]*`. "not all" when it does not parse.
std::string canonical_media_query(const std::string& alternative) {
    MediaCanonicalCursor c{alternative, 0, false};
    bool modifier_not = false;
    bool modifier_only = false;
    if (c.keyword("not")) modifier_not = true;
    else if (c.keyword("only")) modifier_only = true;
    if (c.failed) return "not all";
    c.skip_ws();
    if (c.at_end()) return "not all";  // `not`, `only`, or nothing at all
    if (c.peek('(')) {
        if (modifier_only) return "not all";  // `only (color)` is not a query
        bool closed = false;
        const std::string inner = c.group_inner(closed);
        if (c.failed) return "not all";
        if (modifier_not) {
            // `not (color)` is a whole condition: nothing follows it. The
            // one group it takes reads the way any group reads.
            if (!c.at_end()) return "not all";
            return "not " + media_group_canonical(inner);
        }
        std::string out = media_group_canonical(inner);
        // The same connector rule the condition reads by: one kind, and it
        // may repeat — the two kinds do not mix.
        bool and_kind = false;
        bool or_kind = false;
        for (;;) {
            if (c.at_end()) break;
            const bool is_and = c.keyword("and");
            const bool is_or = !is_and && c.keyword("or");
            if (!is_and && !is_or) return "not all";
            if ((is_and && or_kind) || (is_or && and_kind)) return "not all";
            and_kind = and_kind || is_and;
            or_kind = or_kind || is_or;
            if (!c.peek('(')) return "not all";
            bool closed2 = false;
            const std::string next_inner = c.group_inner(closed2);
            if (c.failed) return "not all";
            const std::string next = media_group_canonical(next_inner);
            out += is_or ? " or " + next : " and " + next;
        }
        return out;
    }
    // A media type.
    const std::string type = c.ident();
    if (type.empty() || c.failed) return "not all";
    const std::string lower = ascii_lower(type);
    if (lower == "and" || lower == "or" || lower == "not" || lower == "only") return "not all";
    std::string out;
    if (modifier_not) out += "not ";
    else if (modifier_only) out += "only ";
    out += lower;
    bool have_groups = false;
    for (;;) {
        if (c.at_end()) break;
        if (!c.keyword("and")) return "not all";  // `screen or print`, trailing junk
        // An operand may carry its own `not` here: `screen and not
        // (monochrome)`.
        bool operand_not = false;
        if (!c.peek('(')) {
            if (!c.keyword("not")) return "not all";
            operand_not = true;
        }
        bool closed = false;
        const std::string inner = c.group_inner(closed);
        if (c.failed) return "not all";
        const std::string group = media_group_canonical(inner);
        out += operand_not ? " and not " + group : " and " + group;
        have_groups = true;
    }
    if (lower == "all" && have_groups) {
        // `all` drops where features follow it — unless a modifier stands
        // before it (`not all and (color)` reads as written).
        if (modifier_not || modifier_only) return out;
        const std::size_t and_at = out.find("all and ");
        if (and_at != std::string::npos) return out.substr(and_at + 8);
    }
    return out;
}

}  // namespace

std::string canonical_media_text(const std::string& query) {
    // A comment is whitespace wherever it stands, and a string's own `/*`
    // is the string's (the reader below sees no comment inside a string); a
    // list that is nothing at all — no text, spaces only, a comment alone —
    // reads back nothing (`matchMedia('/*x*/').media` is `''`).
    std::string stripped;
    char quote = 0;
    for (std::size_t i = 0; i < query.size();) {
        if (quote) {
            stripped += query[i];
            if (query[i] == quote) quote = 0;
            ++i;
            continue;
        }
        if (query[i] == '"' || query[i] == '\'') {
            quote = query[i];
            stripped += query[i++];
            continue;
        }
        if (query[i] == '/' && i + 1 < query.size() && query[i + 1] == '*') {
            const std::size_t end = query.find("*/", i + 2);
            stripped += ' ';
            i = end == std::string::npos ? query.size() : end + 2;
            continue;
        }
        stripped += query[i++];
    }
    if (css_trim_view(stripped).empty()) return "";
    std::string out;
    for (const std::string_view part : split_top_level(stripped, ',')) {
        const std::string alternative = media_trim_copy(std::string(part));
        std::string piece = canonical_media_query(alternative);
        if (piece.empty()) piece = "not all";
        if (!out.empty()) out += ", ";
        out += piece;
    }
    return out;
}

/// The list's items as a browser counts them: the canonical text split back
/// on its top-level commas — a list that is nothing at all has no items, and
/// a hole where an alternative stood is an item that reads `not all`
/// (`screen,,print` holds three, the middle one `not all`).
std::vector<std::string> canonical_media_list_items(const std::string& query) {
    std::vector<std::string> out;
    const std::string text = canonical_media_text(query);
    if (text.empty()) return out;
    for (const std::string_view part : split_top_level(text, ',')) {
        std::string piece = media_trim_copy(std::string(part));
        if (piece.empty()) piece = "not all";
        out.push_back(piece);
    }
    return out;
}


namespace {

/// Reads `fn(...)` at the start of `text`, skipping leading spaces.
///
/// `consumed` is how far to advance to get past the closing `)` -- the caller
/// is walking a whole source item, because `url(x) format("woff")` and
/// `format("woff") url(x)` are both written. `ok` is false when `text` does
/// not start with that function at all.
struct Function {
    std::string argument;     ///< the text between the parens, quotes removed
    std::string raw;          ///< the same, untrimmed: what the quotes held
    bool quoted{false};       ///< the argument was written inside quotes
    bool malformed{false};    ///< an argument that never closed, or text after it: a parse error
    std::size_t consumed{0};
    bool ok{false};
};

Function read_function(std::string_view text, std::string_view fn) {
    Function f;
    std::size_t i = 0;
    while (i < text.size() && css_is_space(text[i])) ++i;
    if (text.size() - i < fn.size() + 2) return f;
    if (!text.substr(i).starts_with(fn)) return f;
    i += fn.size();
    while (i < text.size() && css_is_space(text[i])) ++i;
    if (i >= text.size() || text[i] != '(') return f;
    ++i;

    static const auto hex_value = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    static const auto append_utf8 = [](std::string& out, unsigned value) {
        if (value >= 0xD800 && value <= 0xDFFF) value = 0xFFFD;
        if (value <= 0x7F) {
            out += static_cast<char>(value);
        } else if (value <= 0x7FF) {
            out += static_cast<char>(0xC0 | (value >> 6));
            out += static_cast<char>(0x80 | (value & 0x3F));
        } else if (value <= 0xFFFF) {
            out += static_cast<char>(0xE0 | (value >> 12));
            out += static_cast<char>(0x80 | ((value >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (value & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (value >> 18));
            out += static_cast<char>(0x80 | ((value >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((value >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (value & 0x3F));
        }
    };

    std::string out;
    char quote = '\0';
    bool quoted = false;
    // Whitespace and CSS comments separate the tokens between the parens;
    // after the argument they run on to the closing `)` -- format('truetype'
    // ) and format('truetype'/**/) claim truetype as surely as the bare
    // keyword does (the re-trial's whitespace-outside-the-quote losses).
    const auto skip_separators = [&]() {
        for (;;) {
            while (i < text.size() && css_is_space(text[i])) ++i;
            if (i + 1 < text.size() && text[i] == '/' && text[i + 1] == '*') {
                const std::size_t close = text.find("*/", i + 2);
                i = (close == std::string_view::npos) ? text.size() : close + 2;
                continue;
            }
            return;
        }
    };
    // One CSS escape: a backslash, then 1-6 hex digits naming a code point --
    // one whitespace after it is the terminator -- or the next character
    // taken literally. format('true\74 ype') reads as truetype.
    const auto read_escape = [&]() {
        std::size_t j = i + 1;
        unsigned value = 0;
        int digits = 0;
        while (j < text.size() && digits < 6 && hex_value(text[j]) >= 0) {
            value = value * 16 + static_cast<unsigned>(hex_value(text[j]));
            ++j;
            ++digits;
        }
        if (digits > 0 && value > 0 && value <= 0x10FFFF) {
            i = j;
            if (i < text.size() && css_is_space(text[i])) ++i;
            append_utf8(out, value);
        } else if (i + 1 < text.size()) {
            const char n = text[i + 1];
            if (n == '\r') {                        // a quoted string's line
                i += (i + 2 < text.size() && text[i + 2] == '\n') ? 3 : 2;
            } else if (n == '\n' || n == '\f') {    // continuation: backslash and
                i += 2;                             // the newline produce nothing
            } else {
                out += n;
                i += 2;
            }
        } else {
            ++i;                                    // a bare trailing backslash
        }
    };
    while (i < text.size()) {
        const char c = text[i];
        if (quote) {
            if (c == '\\') { read_escape(); continue; }
            if (c == quote) {
                quote = '\0';
                ++i;
                skip_separators();
                if (i < text.size() && text[i] == ')') { ++i; break; }
                // After the string only whitespace, comments and the closing
                // paren may follow -- anything else ('true' 'type') is a
                // second token, and CSS parses the function as an error.
                f.malformed = true;
                break;
            }
            out += c;
            ++i;
            continue;
        }
        if (c == '\'' || c == '"') { quote = c; quoted = true; ++i; continue; }
        if (c == ')') { ++i; break; }
        if (css_is_space(c) && out.empty()) { ++i; continue; }   // url( "x.ttf" )
        out += c;
        ++i;
    }
    if (quote) {                                         // an argument that never closed
        f.malformed = true;
        f.argument = std::string(css_trim_view(out));
        f.raw = out;
        f.quoted = quoted;
        f.consumed = i;
        f.ok = true;
        return f;
    }
    f.argument = std::string(css_trim_view(out));
    f.raw = out;
    f.quoted = quoted;
    f.consumed = i;
    f.ok = true;
    return f;
}

/// A `font-family` descriptor value with its quotes taken off. The descriptor
/// names *one* family, so an unquoted `My Font` is two words of one name and
/// not a two-entry list; consecutive spaces collapse to one, as they do in the
/// property. Case is left as written, because nothing here compares -- the
/// registry lower-cases both sides when it matches.
std::string font_face_family_name(std::string_view value) {
    std::string out;
    char quote = '\0';
    bool pending_space = false;
    for (std::size_t i = 0; i < value.size(); ++i) {
        const char c = value[i];
        if (quote) {
            if (c == '\\' && i + 1 < value.size()) {
                out += value[++i];
            } else if (c == quote) {
                quote = '\0';
            } else {
                out += c;
            }
            continue;
        }
        if (c == '\'' || c == '"') { quote = c; continue; }
        if (css_is_space(c)) { pending_space = !out.empty(); continue; }
        if (pending_space) { out += ' '; pending_space = false; }
        out += c;
    }
    return std::string(css_trim_view(out));
}

/// A `font-weight` descriptor: `normal`, `bold`, one number, or a range of
/// two. Anything else is `normal`, which is what CSS says an unparseable
/// descriptor becomes rather than what makes the rule invalid.
void parse_font_face_weight(std::string_view value, int& min_out, int& max_out) {
    min_out = 400;
    max_out = 400;
    std::vector<std::string> words;
    std::string word;
    for (const char c : css_trim_view(value)) {
        if (css_is_space(c)) {
            if (!word.empty()) words.push_back(word);
            word.clear();
        } else {
            word += c;
        }
    }
    if (!word.empty()) words.push_back(word);
    if (words.empty()) return;

    const auto number = [](const std::string& s, int& out) {
        if (s.empty() || s.size() > 4) return false;   // 1..1000, and no sign
        for (const char c : s) {
            if (c < '0' || c > '9') return false;
        }
        out = std::stoi(s);
        return true;
    };

    int first = 0;
    if (!number(words[0], first)) {
        if (words[0] == "bold") min_out = max_out = 700;
        return;
    }
    if (words.size() >= 2) {
        // `font-weight: 100 400` is a range. The ends may be written in either
        // order by a hand that mistyped, and sorting costs nothing.
        int second = 0;
        if (number(words[1], second)) {
            min_out = std::min(first, second);
            max_out = std::max(first, second);
        }
        return;
    }
    min_out = max_out = std::clamp(first, 1, 1000);
}

/// A `font-stretch` descriptor's value on the `OS/2.usWidthClass` rung scale
/// (1..9, 5 normal), a keyword or a percentage, or a range of two. Anything
/// else is `normal`, which is what CSS says an unparseable descriptor becomes.
///
/// The nine keywords are the nine rungs: `condensed` is 75% and rung 3,
/// `expanded` is 125% and rung 7. A percentage that falls between two rungs is
/// not a rung at all -- the standard's grammar is a continuous 50%..200% -- so
/// the nearest rung stands for it here, the same rounding the cascade does for
/// the property (Phase 1322). A value outside 50%..200% is not in the grammar
/// and is dropped, leaving the descriptor's initial value.
bool parse_font_face_stretch_value(const std::string& word, int& out_class) {
    static const std::unordered_map<std::string, int> s_rungs = {
        {"ultra-condensed", 1}, {"extra-condensed", 2}, {"condensed", 3},
        {"semi-condensed", 4},  {"normal", 5},          {"semi-expanded", 6},
        {"expanded", 7},        {"extra-expanded", 8},  {"ultra-expanded", 9},
    };
    std::string lowered;
    for (char c : word) lowered.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    if (const auto found = s_rungs.find(lowered); found != s_rungs.end()) {
        out_class = found->second;
        return true;
    }
    if (lowered.size() < 2 || !lowered.ends_with('%')) return false;
    const std::string number = lowered.substr(0, lowered.size() - 1);
    char* end = nullptr;
    const double percent = std::strtod(number.c_str(), &end);
    if (end == number.c_str() || *end != '\0') return false;
    if (!std::isfinite(percent) || percent < 0.0) return false;
    static constexpr double kRungs[9] = {50.0, 62.5, 75.0, 87.5, 100.0, 112.5, 125.0, 150.0, 200.0};
    const bool prefer_wider = percent > 100.0;
    int best = 5;
    double best_distance = -1.0;
    for (int i = 0; i < 9; ++i) {
        const double distance = std::fabs(percent - kRungs[i]);
        const bool closer = best_distance < 0.0 || distance < best_distance ||
                            (prefer_wider && distance == best_distance);
        if (closer) {
            best_distance = distance;
            best = i + 1;
        }
    }
    out_class = best;
    return true;
}

/// `font-stretch: <keyword-or-percentage>{1,2}` as a CSS Fonts 4 range. The
/// ends may be written in either order and are sorted, as `font-weight`'s are.
void parse_font_face_stretch(std::string_view value, int& min_out, int& max_out) {
    min_out = 5;
    max_out = 5;
    std::vector<std::string> words;
    std::string word;
    for (const char c : css_trim_view(value)) {
        if (css_is_space(c)) {
            if (!word.empty()) words.push_back(word);
            word.clear();
        } else {
            word += c;
        }
    }
    if (!word.empty()) words.push_back(word);
    if (words.empty() || words.size() > 2) return;
    int first = 5;
    if (!parse_font_face_stretch_value(words[0], first)) return;
    if (words.size() == 1) {
        min_out = max_out = first;
        return;
    }
    int second = 5;
    if (!parse_font_face_stretch_value(words[1], second)) return;
    min_out = std::min(first, second);
    max_out = std::max(first, second);
}

std::vector<FontFaceSrc> parse_font_face_src(std::string_view value) {
    std::vector<FontFaceSrc> out;
    for (const std::string_view part : split_top_level(value, ',')) {
        const std::string_view item = css_trim_view(part);
        if (item.empty()) continue;

        FontFaceSrc src;
        std::size_t at = 0;
        while (at < item.size()) {
            if (const Function f = read_function(item.substr(at), "url"); f.ok) {
                if (f.malformed) src.valid_format = false;   // a parse error spoils the source
                src.url = f.argument;
                at += f.consumed;
                continue;
            }
            if (const Function f = read_function(item.substr(at), "local"); f.ok) {
                if (f.malformed) src.valid_format = false;
                src.local = f.argument;
                at += f.consumed;
                continue;
            }
            if (const Function f = read_function(item.substr(at), "format"); f.ok) {
                if (f.malformed) {
                    src.has_format = true;           // recorded, and the source spoiled:
                    src.valid_format = false;        // a parse error is not a missing hint
                } else if (src.has_format) {
                    src.valid_format = false;        // a second format( function spoils the source
                } else {
                    src.has_format = true;
                    src.format = ascii_lower(f.argument);   // the file-scope helper at the top
                    // CSS Fonts 4: the format keyword matches exactly as written.
                    // Quoted ' opentype ' has different text than opentype; unquoted
                    // tokens are already normalized, and an empty () stays empty.
                    if (f.quoted && f.raw != f.argument && f.raw != "opentype" &&
                        f.raw != "woff" && f.raw != "woff2" && f.raw != "truetype") {
                        src.valid_format = false;    // exact text kept, never matches
                    }
                }
                at += f.consumed;
                continue;
            }
            if (const Function f = read_function(item.substr(at), "tech"); f.ok) {
                // CSS Fonts 4: tech( <font-tech># ) -- a comma list of the
                // spec's technology names, matched case-insensitively, written
                // as identifiers (a quoted name is a parse error). A name
                // outside the grammar spoils the source the way an unknown
                // format keyword does (tech(bogus)); the engine gates on the
                // names the grammar has, and the bytes decide the rest.
                bool tech_known = !f.raw.empty() && !f.quoted && !f.malformed;
                for (const std::string_view name : split_top_level(f.raw, ',')) {
                    const std::string tech = ascii_lower(css_trim_view(name));
                    if (!(tech == "variations" || tech == "palettes" ||
                          tech == "incremental" ||
                          tech == "features-opentype" || tech == "features-aat" ||
                          tech == "features-graphite" ||
                          tech == "color-colrv0" || tech == "color-colrv1" ||
                          tech == "color-svg" || tech == "color-sbix" ||
                          tech == "color-cbdt")) {
                        tech_known = false;
                    }
                }
                if (!tech_known) src.valid_format = false;
                at += f.consumed;
                continue;
            }
            ++at;
        }

        if (!src.url.empty() || !src.local.empty()) {
            out.push_back(std::move(src));
        }
    }
    return out;
}

} // namespace

namespace {
// CSS Fonts 4 unicode-range descriptor, not a general CSS value parser.
// Reject the entire declaration transactionally; a preceding valid descriptor
// (or the initial full range) remains intact on syntax/semantic failure.
bool parse_font_unicode_ranges(std::string_view value,
                              std::vector<std::pair<uint32_t, uint32_t>>& out) {
    std::vector<std::pair<uint32_t, uint32_t>> parsed;
    auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    while (!value.empty()) {
        const auto comma = value.find(',');
        const auto token = css_trim_view(value.substr(0, comma));
        if (token.size() < 3 || (token[0] != 'U' && token[0] != 'u') || token[1] != '+') return false;
        std::size_t pos = 2, digits = 0;
        uint32_t first = 0, last = 0;
        while (pos < token.size() && hex(token[pos]) >= 0) {
            if (++digits > 6) return false;
            first = first * 16 + hex(token[pos++]);
        }
        last = first;
        if (pos < token.size() && token[pos] == '?') {
            while (pos < token.size() && token[pos] == '?') {
                if (++digits > 6) return false;
                first *= 16; last = last * 16 + 15; ++pos;
            }
        } else if (digits && pos < token.size() && token[pos] == '-') {
            ++pos; digits = 0; last = 0;
            while (pos < token.size() && hex(token[pos]) >= 0) {
                if (++digits > 6) return false;
                last = last * 16 + hex(token[pos++]);
            }
        }
        if (!digits || pos != token.size() || first > last || last > 0x10ffff) return false;
        parsed.emplace_back(first, last);
        if (comma == std::string_view::npos) break;
        value.remove_prefix(comma + 1);
        if (css_trim_view(value).empty()) return false;
    }
    if (parsed.empty()) return false;
    std::sort(parsed.begin(), parsed.end());
    out.clear();
    for (const auto& interval : parsed) {
        if (!out.empty() && interval.first <= out.back().second + 1) {
            out.back().second = std::max(out.back().second, interval.second);
        } else out.push_back(interval);
    }
    return true;
}
} // namespace

FontFaceRule CssParser::parse_font_face() {
    FontFaceRule face;
    consume_whitespace_and_comments();
    if (!match('{')) {
        // `@font-face` with no block: skip to the next `;` or `}` so the rest
        // of the sheet is still read.
        while (m_cursor < m_css.size() && peek() != ';' && peek() != '}') advance();
        if (peek() == ';') advance();
        return face;
    }

    while (m_cursor < m_css.size()) {
        consume_whitespace_and_comments();
        if (m_cursor >= m_css.size() || peek() == '}') {
            if (peek() == '}') advance();
            break;
        }
        if (peek() == ';') { advance(); continue; }

        const Declaration decl = parse_declaration();
        if (decl.property.empty()) continue;
        const std::string value = std::string(css_trim_view(decl.value));

        if (decl.property == "unicode-range") {
            if (!decl.important) parse_font_unicode_ranges(value, face.unicode_ranges);
        } else if (decl.property == "font-family") {
            face.family = font_face_family_name(value);
        } else if (decl.property == "src") {
            face.sources = parse_font_face_src(value);
        } else if (decl.property == "font-weight") {
            parse_font_face_weight(value, face.weight_min, face.weight_max);
        } else if (decl.property == "font-stretch") {
            parse_font_face_stretch(value, face.width_min, face.width_max);
        } else if (decl.property == "font-style") {
            // `oblique` is accepted and treated as italic: the engine has no
            // slant of its own to synthesise, so asking for one is asking for
            // the italic face, and handing out an upright one is worse.
            const std::string v = value.substr(0, 6);
            face.italic = (v == "italic") || value.starts_with("oblique");
        }
    }

    return face;
}

KeyframesRule CssParser::parse_keyframes() {
    KeyframesRule kr;
    consume_whitespace_and_comments();
    while (m_cursor < m_css.size() && !css_is_space(peek()) && peek() != '{') {
        kr.name += advance();
    }
    consume_whitespace_and_comments();
    if (!match('{')) return kr;

    while (m_cursor < m_css.size()) {
        consume_whitespace_and_comments();
        if (peek() == '}' || m_cursor >= m_css.size()) {
            if (peek() == '}') advance();
            break;
        }

        // Parse keyframe selector: e.g. "0%", "100%", "from", "to", "50%"
        std::string sel_str;
        while (m_cursor < m_css.size() && peek() != '{') {
            sel_str += advance();
        }
        css_trim(sel_str);

        float offset = 0.0f;
        if (sel_str == "from" || sel_str == "0%") {
            offset = 0.0f;
        } else if (sel_str == "to" || sel_str == "100%") {
            offset = 1.0f;
        } else if (!sel_str.empty() && sel_str.back() == '%') {
            try {
                offset = std::stof(sel_str.substr(0, sel_str.size() - 1)) / 100.0f;
            } catch (...) {}
        }

        if (match('{')) {
            Keyframe kf;
            kf.offset = offset;
            while (m_cursor < m_css.size()) {
                consume_whitespace_and_comments();
                if (peek() == '}' || m_cursor >= m_css.size()) {
                    if (peek() == '}') advance();
                    break;
                }
                Declaration d = parse_declaration();
                if (!d.property.empty() && css_keyword_value_is_valid(d.property, d.value)) {
                    kf.declarations.push_back(std::move(d));
                }
            }
            kr.keyframes.push_back(std::move(kf));
        }
    }

    // Sort keyframes by offset ascending
    std::sort(kr.keyframes.begin(), kr.keyframes.end(), [](const Keyframe& a, const Keyframe& b) {
        return a.offset < b.offset;
    });

    return kr;
}

} // namespace litebird
