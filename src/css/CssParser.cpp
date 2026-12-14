#include "litebird/css/CssParser.hpp"
#include "litebird/css/CssText.hpp"
#include "litebird/dom/Selector.hpp"
#include <algorithm>
#include <cctype>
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
        // and dropping it would make a bad-url of the value.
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

float parse_media_length(std::string_view raw) {
    std::string_view sv = css_trim_view(raw);
    if (sv.empty()) return -1.0f;
    std::string s(sv);
    std::size_t consumed = 0;
    float number = 0.0f;
    try {
        number = std::stof(s, &consumed);
    } catch (...) {
        return -1.0f;
    }
    std::string unit = ascii_lower(css_trim_view(std::string_view(s).substr(consumed)));
    if (unit.empty() || unit == "px") return number;
    if (unit == "em" || unit == "rem") return number * 16.0f;
    if (unit == "pt") return number * (96.0f / 72.0f);
    if (unit == "pc") return number * 16.0f;
    if (unit == "in") return number * 96.0f;
    if (unit == "cm") return number * (96.0f / 2.54f);
    if (unit == "mm") return number * (96.0f / 25.4f);
    if (unit == "q") return number * (96.0f / 101.6f);
    return number;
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

// The style layer's parser for a declaration, once it has handed itself over:
// null in a program that links the CSS layer alone (a tool that reads
// stylesheets), which is the one case the older table in
// `supports_declaration` still answers.
CssDeclarationValidator g_declaration_validator = nullptr;

// The length of the escape at `i` (CSS Syntax 3 §4.3.1): a backslash and up to
// six hex digits with one space after them (`\2c ` is a comma), or a backslash
// and one character.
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

// A `<supports-decl>` is `( <declaration> )`, and a declaration is read with
// CSS Syntax 3's component values. Two things follow that a text scan for the
// colon does not: a `;` outside every block is not part of a value (it would
// have ended the declaration), and a block has to be closed by its own kind —
// `(--a: [)` closes a `[` with a `)` and `(--a: ])` a `(` with a `]`. Chromium
// refuses `(width: 1px;)`, `(width: 1px; height: 1px)`, `(--a: [)` and
// `(--a: ])`, and this function answered true to all four.
// The same, for the text of a condition's `( ... )`: Chromium reads the
// condition's tokens itself, so a `[` or a `{` left open in it swallows the
// `)` that was meant for the condition, while a `(` left open is a function
// the end of the input closes. `(--x: calc[1px)` is false and
// `(--x: var(--u)` is true.
bool declaration_condition_is_well_formed(std::string_view text) {
    std::vector<char> open;
    char quote = '\0';
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (quote) {
            if (c == '\\' && i + 1 < text.size()) ++i;
            else if (c == quote) quote = '\0';
            continue;
        }
        // An escape stands for one token and never opens or closes a block:
        // `(--x: var(--x\))` is a declaration in Chromium 158.
        if (c == '\\') { i += css_escape_length(text, i) - 1; continue; }
        if (c == '\'' || c == '"') { quote = c; continue; }
        if (c == '(' || c == '[' || c == '{') { open.push_back(c); continue; }
        if (c == ')' || c == ']' || c == '}') {
            const char want = c == ')' ? '(' : c == ']' ? '[' : '{';
            if (open.empty() || open.back() != want) return false;
            open.pop_back();
            continue;
        }
        if (c == ';' && open.empty()) return false;
    }
    if (quote != '\0') return false;
    for (const char c : open) {
        if (c != '(') return false;
    }
    return true;
}

bool declaration_is_well_formed(std::string_view text) {
    std::vector<char> open;
    char quote = '\0';
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (quote) {
            if (c == '\\' && i + 1 < text.size()) ++i;
            else if (c == quote) quote = '\0';
            continue;
        }
        if (c == '\\') { i += css_escape_length(text, i) - 1; continue; }
        if (c == '\'' || c == '"') { quote = c; continue; }
        if (c == '(' || c == '[' || c == '{') { open.push_back(c); continue; }
        if (c == ')' || c == ']' || c == '}') {
            const char want = c == ')' ? '(' : c == ']' ? '[' : '{';
            if (open.empty() || open.back() != want) return false;
            open.pop_back();
            continue;
        }
        if (c == ';' && open.empty()) return false;
    }
    // A block the text leaves open is closed by the end of the input (CSS
    // Syntax 3 §4.3.9), so `CSS.supports('--x', 'calc[1px')` is true, as
    // Chromium 158 has it; a string the end of the input closes is a string
    // (`CSS.supports('color', 'var(--x, "unterminated)')` is true), and only a
    // stray close is refused, which the loop above has already refused.
    (void)quote;
    return true;
}

// `<dashed-ident>`: `--` and at least one name character. `(--: x)` and
// `(--a b: x)` are not custom property declarations, and this answered true to
// both. An escape is taken as one name character, whatever it stands for.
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

} // namespace

void install_css_declaration_validator(CssDeclarationValidator validator) {
    g_declaration_validator = validator;
}

namespace {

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
        if (c == '\\') { i += (i + 1 < text.size()) ? 2 : 1; continue; }
        if (c == ')' || c == ']' || c == '}') {
            if (depth > 0) --depth;
            else stray_close = true;
            ++i;
            continue;
        }
        if (c == '(' || c == '[' || c == '{') { ++depth; ++i; continue; }
        if (!(c == '-' || c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) { ++i; continue; }
        const std::size_t start = i;
        while (i < text.size()) {
            if (name_char(text[i])) { ++i; continue; }
            if (text[i] == '\\') { i += css_escape_length(text, i); continue; }
            break;
        }
        const std::string name = ascii_lower(std::string(text.substr(start, i - start)));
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

} // namespace

CssVarScan css_scan_var_functions(std::string_view value) {
    return scan_functions(value, false);
}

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
        add("flex-direction", {"row", "row-reverse", "column", "column-reverse"});
        add("flex-wrap", {"nowrap", "wrap", "wrap-reverse"});
        add("list-style-position", {"inside", "outside"});
        add("text-align", {"left", "right", "center", "justify", "start", "end", "match-parent", "-webkit-center"});
        add("font-style", {"normal", "italic", "oblique"});
        add("text-transform", {"none", "capitalize", "uppercase", "lowercase", "full-width"});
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

    const std::string name = ascii_lower(css_trim_view(property));
    if (name == "font-variant-ligatures") {
        const std::string lower = ascii_lower(css_trim_view(value));
        if (lower.empty()) return false;
        if (lower == "inherit" || lower == "initial" || lower == "unset" || lower == "revert" || lower == "revert-layer") {
            return true;
        }
        if (lower.size() > 4 && lower.compare(0, 4, "var(") == 0 && lower.back() == ')') return true;
        // A value that *contains* a `var()` is a declaration of the property
        // whatever stands beside it (CSS Variables 1 §3): the substitution is
        // what decides it, at computed-value time. `align-content: var(--x)
        // inherit` was dropped by this table here -- a rule kept nothing while
        // `setProperty` and the query kept it -- and Chromium 158 keeps it.
        if (css_scan_var_functions(value) == CssVarScan::Present) return true;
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
    const auto found = s_keyword_values.find(name);
    if (found == s_keyword_values.end()) return true;

    const std::string lower = ascii_lower(css_trim_view(value));
    if (lower.empty()) return false;

    if (lower == "inherit" || lower == "initial" || lower == "unset" || lower == "revert" || lower == "revert-layer") {
        return true;
    }
    if (lower.size() > 4 && lower.compare(0, 4, "var(") == 0 && lower.back() == ')') return true;
    // A value that *contains* a `var()` is a declaration of the property
    // whatever stands beside it (CSS Variables 1 §3), and a rule keeps it as
    // it stands: `align-content: var(--x) inherit` was dropped by this table
    // here while `setProperty` and the query kept it (the sup4 rows of 11
    // December), and Chromium 158 keeps it through every door.
    if (css_scan_var_functions(value) == CssVarScan::Present) return true;
    // `cursor` (CSS UI 4 §5.7): every entry but the last is an image, a
    // `url()` and an optional hot spot of two numbers, and the last is a
    // keyword of the table. The image's own text is not checked here.
    if (name == "cursor" && lower.find("url(") != std::string::npos) {
        const auto items = split_top_level(lower, ',');
        if (items.empty()) return false;
        for (std::size_t k = 0; k + 1 < items.size(); ++k) {
            const std::string_view item = css_trim_view(items[k]);
            if (item.size() < 4 || item.substr(0, 4) != "url(") return false;
            const std::size_t close = item.find(')');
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

bool css_property_is_known(std::string_view property) {
    // The names the declaration API keeps in a style (`element.style`, a
    // `style` attribute, `setProperty`), which is the set CSS Conditional
    // Rules 3's "Definition of support" asks about: "A CSS processor is
    // considered to support a declaration ... if it accepts that declaration
    // ... within a style rule." (The heading, not a paragraph number: the
    // number an earlier head carried came from the landing session's note and
    // was wrong; the sentence was read in the specification's source on 10
    // December 2026.) `dom::is_css_property` asks this, and so
    // does `CssParser::supports_declaration` -- one table, two readers.
    static const std::unordered_set<std::string> s_names = {
        "accent-color", "content-visibility",
        "align-content", "align-items", "align-self", "all", "animation", "animation-delay", "animation-direction",
        "animation-duration", "animation-fill-mode", "animation-iteration-count", "animation-name",
        "animation-play-state", "animation-timing-function", "appearance", "aspect-ratio", "backdrop-filter",
        "backface-visibility", "background", "background-attachment", "background-blend-mode", "background-clip",
        "background-color", "background-image", "background-origin", "background-position", "background-position-x",
        "background-position-y", "background-repeat", "background-repeat-x", "background-repeat-y",
        "background-size", "block-size", "border", "border-bottom", "border-bottom-color",
        "border-bottom-left-radius", "border-bottom-right-radius", "border-bottom-style", "border-bottom-width",
        "border-collapse", "border-color", "border-image", "border-image-outset", "border-image-repeat",
        "border-image-slice", "border-image-source", "border-image-width", "border-left", "border-left-color",
        "border-left-style", "border-left-width", "border-radius", "border-right", "border-right-color",
        "border-right-style", "border-right-width", "border-spacing", "border-style", "border-top",
        "border-top-color", "border-top-left-radius", "border-top-right-radius", "border-top-style",
        "border-top-width", "border-width",
        "bottom", "box-shadow", "box-sizing", "break-after", "break-before", "break-inside", "caption-side",
        "caret-color", "clear", "clip", "clip-path", "color", "color-scheme", "column-count", "column-fill",
        "column-gap", "column-rule", "column-rule-color", "column-rule-style", "column-rule-width", "column-span",
        "column-width", "columns", "contain", "container", "container-name", "container-type", "content", "counter-increment", "counter-reset", "counter-set", "cursor", "direction",
        "display", "empty-cells", "fill", "fill-opacity", "filter", "flex", "flex-basis", "flex-direction",
        "flex-flow", "flex-grow", "flex-shrink", "flex-wrap", "float", "font", "font-family", "font-feature-settings",
        "font-kerning", "font-size", "font-size-adjust", "font-stretch", "font-style", "font-variant",
        "font-variant-caps", "font-variant-numeric",
        // The eight names `main` added to the style object's table with the
        // font shorthand's nineteen longhands (Phase 1032), carried into this
        // copy when `main` was merged on 11 December.
        "font-language-override", "font-optical-sizing", "font-variant-alternates",
        "font-variant-east-asian", "font-variant-emoji", "font-variant-ligatures",
        "font-variant-position", "font-variation-settings",
        "font-weight", "gap", "grid", "grid-area", "grid-auto-columns",
        "grid-auto-flow", "grid-auto-rows", "grid-column", "grid-column-end", "grid-column-gap", "grid-column-start",
        "grid-gap", "grid-row", "grid-row-end", "grid-row-gap", "grid-row-start", "grid-template",
        "grid-template-areas", "grid-template-columns", "grid-template-rows", "height", "hyphens",
        "image-rendering", "inline-size", "inset", "inset-block", "inset-block-end", "inset-block-start",
        "inset-inline", "inset-inline-end", "inset-inline-start", "isolation", "justify-content", "justify-items",
        "justify-self",
        "left", "letter-spacing", "line-break", "line-height", "list-style", "list-style-image",
        "list-style-position", "list-style-type", "margin", "margin-block", "margin-block-end",
        "margin-block-start", "margin-bottom", "margin-inline", "margin-inline-end", "margin-inline-start",
        "margin-left", "margin-right", "margin-top", "mask", "mask-image", "mask-repeat", "max-block-size", "max-height",
        "max-inline-size", "max-width", "min-block-size", "min-height", "min-inline-size", "min-width",
        "mix-blend-mode", "object-fit", "object-position", "opacity", "order", "orphans", "outline",
        "outline-color", "outline-offset", "outline-style", "outline-width", "overflow", "overflow-anchor",
        "overflow-wrap", "overflow-x", "overflow-y", "overscroll-behavior", "padding", "padding-block",
        "padding-block-end", "padding-block-start", "padding-bottom", "padding-inline", "padding-inline-end",
        "padding-inline-start", "padding-left", "padding-right", "padding-top", "page-break-after",
        "page-break-before", "page-break-inside", "perspective", "perspective-origin", "place-content",
        "place-items", "place-self", "pointer-events", "position", "quotes", "resize", "right", "rotate", "row-gap",
        "scale", "scroll-behavior", "scroll-margin", "scroll-margin-bottom", "scroll-margin-left",
        "scroll-margin-right", "scroll-margin-top", "scroll-padding", "scroll-padding-bottom",
        "scroll-padding-left", "scroll-padding-right", "scroll-padding-top", "scroll-snap-align", "scroll-snap-type",
        "scrollbar-width", "shape-outside", "stroke", "stroke-dasharray", "stroke-dashoffset", "stroke-linecap",
        "stroke-linejoin", "stroke-opacity", "stroke-width", "tab-size", "table-layout", "text-align",
        "text-align-last", "text-decoration", "text-decoration-color", "text-decoration-line",
        "text-decoration-style", "text-decoration-thickness", "text-indent", "text-overflow", "text-rendering",
        "text-shadow", "text-size-adjust", "text-transform", "text-underline-offset", "text-underline-position", "top", "touch-action", "transform",
        "transform-box", "transform-origin", "transform-style", "transition", "transition-behavior", "transition-delay",
        "transition-duration", "transition-property", "transition-timing-function", "translate", "unicode-bidi",
        "user-select", "vertical-align", "visibility", "white-space", "widows", "width", "will-change",
        "word-break", "word-spacing", "word-wrap", "writing-mode", "z-index", "zoom",
        // The vendor-prefixed names the two references accept. A name that is
        // not here is refused like any unknown property, however much it
        // looks like a property: `-moz-appearance`, `-moz-user-select` and
        // `-webkit-overflow-scrolling` were listed so `el.style.MozAppearance`
        // and its like had a property to write, but jsdom 31.0.0 and Chromium
        // 158.0 both refuse every value of them, and a camel accessor that
        // stands for no property is an expando in both (`d.style.MozAppearance
        // = 'none'` reads `none` back and serialises nothing). Four of these
        // are properties of their own and keep their prefix —
        // `-webkit-text-fill-color`, `-webkit-box-orient`, `-webkit-line-clamp`
        // and `-webkit-tap-highlight-color` — and the rest are aliases routed
        // to the base name below (Phase 962, finding 962).
        "-webkit-appearance", "-webkit-box-shadow", "-webkit-line-clamp", "-webkit-box-orient",
        "-webkit-border-top-left-radius", "-webkit-border-top-right-radius",
        "-webkit-border-bottom-left-radius", "-webkit-border-bottom-right-radius",
        "-webkit-tap-highlight-color", "-webkit-text-fill-color",
        "-webkit-text-size-adjust", "-webkit-transform", "-webkit-transition", "-webkit-user-select",
    };
    return s_names.count(std::string(property)) != 0;
}

bool CssParser::supports_declaration(std::string_view decl) const {
    if (!declaration_is_well_formed(decl)) return false;
    auto colon = decl.find(':');
    if (colon == std::string_view::npos) return false;
    std::string prop = ascii_lower(css_trim_view(decl.substr(0, colon)));
    std::string val = ascii_lower(css_trim_view(decl.substr(colon + 1)));
    // `!important` is part of a declaration and not of its value: `@supports
    // (display: grid !important)` asks about `display: grid`. One strip, before
    // the grammar sees it, so that the property's own parser answers -- and so
    // that `display` has one grammar here, the one `css_keyword_value_is_valid`
    // already holds, not a second in this function.
    // A `!` inside a block still open is part of the value and no important
    // flag: `(--x: var(--u!important)` is false in Chromium 158 while
    // `(--x: var(--u) !important)` is true, and stripping the first `!` it
    // meets answered true to the first.
    const auto top_level_bang = [](std::string_view text) -> std::size_t {
        int depth = 0;
        char quote = '\0';
        for (std::size_t i = 0; i < text.size(); ++i) {
            const char c = text[i];
            if (quote) {
                if (c == '\\' && i + 1 < text.size()) ++i;
                else if (c == quote) quote = '\0';
                continue;
            }
            if (c == '\'' || c == '"') { quote = c; continue; }
            if (c == '(' || c == '[' || c == '{') { ++depth; continue; }
            if (c == ')' || c == ']' || c == '}') { if (depth > 0) --depth; continue; }
            if (c == '!' && depth == 0) return i;
        }
        return std::string_view::npos;
    };
    if (const auto bang = top_level_bang(val); bang != std::string::npos) {
        val = std::string(css_trim_view(std::string_view(val).substr(0, bang)));
    }
    if (prop.empty()) return false;
    // A custom property's value is any token sequence, empty included: `(--v:)`
    // is a declaration and Chromium says true to it, which is why `not (--v:)`
    // is false. Its name is a `<dashed-ident>` all the same.
    if (prop.starts_with("--")) {
        if (!is_custom_property_name(prop)) return false;
        // Any token sequence is a custom property's value, but not every one:
        // a `var()` the syntax does not allow is no declaration, and Chromium
        // 158 refuses `(--x: var())`, `var(x)`, `var(--x --y)`,
        // `var(--u;` and `url(var(--x))` here while this said true.
        if (css_scan_var_functions(val) == CssVarScan::Broken) return false;
        return true;
    }
    if (val.empty()) return false;

    // The style layer's parser answers when it is installed: the name as the
    // style object knows it -- `-webkit-flex` is `flex` -- and the value by the
    // same grammars that decide whether a rule keeps the declaration. A value
    // check of this function's own would be a second answer to the question the
    // page asks when it writes the rule.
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
        "outline-offset", "caption-side", "empty-cells", "table-layout", "color-scheme",
        "direction", "unicode-bidi",
        "top", "right", "bottom", "left", "inset", "z-index", "visibility", "opacity",
        "color", "background", "background-color", "background-image", "background-repeat",
        "background-position", "background-size",
        "background-attachment", "background-clip", "background-origin",
        "font", "font-size", "font-weight", "font-style", "font-variant",
        "font-variant-ligatures", "font-feature-settings", "font-family",
        "line-height", "letter-spacing", "text-align", "text-decoration", "text-decoration-line",
        "text-decoration-style", "text-decoration-color", "text-decoration-thickness", "text-underline-position",
        "text-underline-offset", "text-transform", "white-space", "text-indent", "font-kerning",
        "list-style", "list-style-type", "list-style-position", "list-style-image",
        "flex", "flex-flow", "flex-direction", "flex-wrap", "flex-grow", "flex-shrink", "flex-basis",
        "justify-content", "align-items", "align-content", "align-self", "order",
        // The legacy flex names are aliases the cascade reads as the standard
        // properties (css-flexbox §3.1.1), and `-webkit-background-clip` as
        // `background-clip` since Phase 904: a declaration the cascade applies
        // is one this answer says yes to, under whichever of its two names.
        "-webkit-align-content", "-webkit-align-items", "-webkit-align-self", "-webkit-justify-content",
        "-webkit-background-clip",
        "gap", "row-gap", "column-gap", "grid-gap", "grid-row-gap", "grid-column-gap",
        "grid-template-columns", "grid-template-rows", "grid-template-areas", "grid-area",
        "grid-column", "grid-row", "grid-column-start", "grid-column-end", "grid-row-start", "grid-row-end",
        "grid", "grid-template", "grid-auto-flow", "grid-auto-columns", "grid-auto-rows",
        "justify-items", "justify-self", "place-content", "place-items", "place-self",
        "transform", "transform-origin", "filter", "backdrop-filter", "-webkit-backdrop-filter",
        "animation", "animation-name", "animation-duration", "animation-timing-function", "animation-iteration-count",
        "transition", "transition-property", "transition-duration", "transition-timing-function", "transition-delay",
        "contain", "container", "container-type", "counter-increment", "counter-reset", "counter-set",
        "cursor", "content", "pointer-events", "user-select", "vertical-align", "all"
    };
    // The cascade's list, and the style object's: `CSS.supports(p, v)` must not
    // say false of a declaration `style.setProperty(p, v)` keeps, nor of one
    // this engine's layout applies.
    if (!supported_props.count(prop) && !css_property_is_known(prop)) return false;
    if (!css_keyword_value_is_valid(prop, val)) return false;

    return true;
}

bool CssParser::supports_declaration_text(std::string_view decl) {
    // The text is read as the parser reads a rule's declaration: escapes
    // decoded (`CSS.supports('color', 'v\\61r(--x)')` is true in Chromium
    // 158, and false here while the setter kept the same value) and comments
    // gone (`var(--x, /* ) */ red)` holds no close, and `/*var(--x)*/ red` is
    // `red`).
    const std::string raw(decl);
    const bool holds_url = ascii_lower(raw).find("url(") != std::string::npos;
    const std::string text = strip_css_comments(holds_url ? raw : css_decode_escapes(decl));
    CssParser parser("");
    return parser.supports_declaration(text);
}

bool CssParser::supports_condition(std::string_view condition) {
    // The at-rule's evaluator reads the text alone: the parser's own state is
    // the stylesheet cursor, and a condition from `CSS.supports` has none. The
    // one construction cost is the remembered view.
    CssParser parser("");
    return parser.evaluate_supports_condition(condition);
}

bool CssParser::evaluate_supports_condition(std::string_view cond, int depth) const {
    if (depth > 64) return false;
    std::string cleaned = strip_css_comments(cond);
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
            if (c == '\\') { i += css_escape_length(s, i) - 1; continue; }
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
        if (has_top_colon) {
            return declaration_condition_is_well_formed(inner) && supports_declaration(inner);
        }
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
            if (paren_depth == 0 && i > start && i + op_word.size() < text.size() &&
                css_is_space(text[i - 1]) && css_is_space(text[i + op_word.size()])) {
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

    // `<supports-condition>` is `not <supports-in-parens>`, or a chain of one
    // operator: `<supports-in-parens> [and ...]*` or `[... or ...]*`. The
    // operators are not mixed without a layer of parentheses -- "the syntax
    // does not allow and, or, and not operators to be mixed without a layer of
    // parentheses" (CSS Conditional Rules 3, `@supports`; WPT at-supports-016,
    // css-supports-013/014) -- and a bare `not` is not one operand of a chain
    // (`not (a) and (b)` is `not` of `(a) and (b)`, which is not a
    // `<supports-in-parens>`). Both read as one condition, and a condition that
    // does not parse is false: `(display: grid) and (display: flex) or
    // (display: block)` was true here and false in Chromium.
    auto or_parts = split_bool_op(s, "or");
    auto and_parts = split_bool_op(s, "and");
    const auto bare_not = [](std::string_view part) {
        part = css_trim_view(part);
        return part.size() > 3 && (part[0] | 0x20) == 'n' && (part[1] | 0x20) == 'o' &&
               (part[2] | 0x20) == 't' && css_is_space(part[3]);
    };
    if (or_parts.size() > 1 && and_parts.size() > 1) return false;
    if (or_parts.size() > 1) for (const auto& part : or_parts) if (bare_not(part)) return false;
    if (and_parts.size() > 1) for (const auto& part : and_parts) if (bare_not(part)) return false;

    if (or_parts.size() > 1) {
        for (auto part : or_parts) {
            if (evaluate_supports_condition(part, depth + 1)) return true;
        }
        return false;
    }

    if (and_parts.size() > 1) {
        for (auto part : and_parts) {
            if (!evaluate_supports_condition(part, depth + 1)) return false;
        }
        return true;
    }

    // Leading "not ". What follows is a `<supports-in-parens>` -- a
    // parenthesised condition or `selector(...)` -- and `not` over bare text is
    // not a condition at all (CSS Conditional Rules 3 §3.1). Negating "nothing
    // here parses" made `not garbage` answer true, so a page -- or a `@supports`
    // prelude -- that said `not` and then nothing it could read applied.
    // `not(` is a single function token, not `not` and a parenthesis: "Not must
    // be followed by space" (CSS Conditional Rules 3, WPT at-supports-014 and
    // css-supports-038), and a function this engine does not know is a
    // `<general-enclosed>`, whose result is false. `not(display: nonsense)` was
    // true here and false in Chromium.
    if (s.size() > 3 && ((s[0] | 0x20) == 'n') && ((s[1] | 0x20) == 'o') &&
        ((s[2] | 0x20) == 't') && s[3] == '(') return false;
    if (s.size() >= 4 && ((s[0] | 0x20) == 'n') && ((s[1] | 0x20) == 'o') &&
        ((s[2] | 0x20) == 't') && css_is_space(s[3])) {
        const std::string_view rest = css_trim_view(s.substr(3));
        // What `not` negates is a `<supports-in-parens>`: a parenthesised
        // condition, `selector(...)`, or a `<general-enclosed>` -- a function
        // token with balanced brackets, or a parenthesised anything. A
        // general-enclosed is false as a feature, so `not foo(bar)` and `not
        // font-format(nonsense)` are true and their rules apply, as they do in
        // Chromium; this answered false to both and a page's `@supports not
        // font-format(...)` rule stopped applying. A bare ident is not a
        // general-enclosed and still ends the condition.
        const bool parenthesised = !rest.empty() && rest.front() == '(';
        const bool function = [](std::string_view text) {
            std::size_t i = 0;
            if (i < text.size() && (text[i] == '-' || text[i] == '_' || std::isalpha(static_cast<unsigned char>(text[i])))) {
                while (i < text.size() && (text[i] == '-' || text[i] == '_' ||
                                           std::isalnum(static_cast<unsigned char>(text[i])))) ++i;
            } else {
                return false;
            }
            if (i >= text.size() || text[i] != '(') return false;
            return declaration_is_well_formed(text) && text.back() == ')';
        }(rest);
        if (rest.empty() || (!parenthesised && !function && ascii_lower(rest.substr(0, 9)) != "selector(")) {
            return false;
        }
        return !evaluate_supports_condition(rest, depth + 1);
    }

    // selector(...)
    if (s.size() >= 10 && ascii_lower(s.substr(0, 9)) == "selector(" && s.back() == ')') {
        std::string_view inner = css_trim_view(s.substr(9, s.size() - 10));
        // `selector()` takes one selector; a comma is a list and no selector at
        // all ("selector() takes one selector and not a list" -- the landing
        // session's reading, 10 December; `selector(a, b)` was true here and
        // false in Chromium).
        int depth = 0;
        char quote = '\0';
        for (size_t i = 0; i < inner.size(); ++i) {
            const char c = inner[i];
            if (quote) {
                if (c == '\\' && i + 1 < inner.size()) ++i;
                else if (c == quote) quote = '\0';
                continue;
            }
            if (c == '\'' || c == '"') { quote = c; continue; }
            if (c == '(' || c == '[') ++depth;
            else if (c == ')' || c == ']') --depth;
            else if (c == ',' && depth == 0) return false;
        }
        if (inner == ":host" || inner.starts_with(":host(")) return true;
        SelectorList tmp;
        return SelectorList::parse(inner, tmp);
    }

    // Fallback: direct prop: val if parens were stripped externally
    if (s.find(':') != std::string_view::npos) {
        return declaration_condition_is_well_formed(s) && supports_declaration(s);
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
                    const bool ok = emit_rules && evaluate_supports_condition(cond_str);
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
                        layer_ident = "__anon_" + std::to_string(m_anon_layer_counter++);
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
        if (emit_rules && !rule.selectors.empty() && !rule.declarations.empty()) {
            rule.layer_name = current_layer;
            if (!active_media.empty()) {
                rule.media_queries = active_media;
            }
            if (!active_container.empty()) {
                rule.container_queries = active_container;
            }
            sheet.rules.push_back(std::move(rule));
        }
    }

    while (frames.size() > 1) pop_frame();
}

Rule CssParser::parse_rule() {
    Rule rule;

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
            advance();
            break;
        }
        if (m_cursor >= m_css.size()) break;
        // Skip stray unexpected tokens until '{' or '}'
        if (peek() != '{' && peek() != ',') {
            advance();
        }
    }

    // Parse declarations
    while (m_cursor < m_css.size()) {
        consume_whitespace_and_comments();
        if (peek() == '}' || m_cursor >= m_css.size()) {
            if (peek() == '}') advance();
            break;
        }
        Declaration d = parse_declaration();
        if (!d.property.empty() && css_keyword_value_is_valid(d.property, d.value)) {
            rule.declarations.push_back(std::move(d));
        }
    }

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
            }
        } else if (peek() == '[') {
            advance();
            std::string attr_str;
            char quote = '\0';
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
                    break;
                }
                attr_str += advance();
            }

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
            }
            if (pseudo_name == "host" || pseudo_name == "host-context") {
                has_host = true;
            }

            std::string pseudo_arg;
            bool has_paren = false;
            if (peek() == '(') {
                has_paren = true;
                advance(); // consume '('
                int paren_depth = 1;
                char quote = '\0';
                while (m_cursor < m_css.size() && paren_depth > 0) {
                    char c = peek();
                    if (quote) {
                        pseudo_arg += advance();
                        if (c == '\\' && m_cursor < m_css.size()) pseudo_arg += advance();
                        else if (c == quote) quote = '\0';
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
                        if (!pseudo_arg.empty() && !css_is_space(pseudo_arg.back())) pseudo_arg += ' ';
                        continue;
                    }
                    if (c == '(') paren_depth++;
                    else if (c == ')') paren_depth--;
                    if (paren_depth > 0) {
                        pseudo_arg += advance();
                    } else {
                        advance(); // consume ')'
                        break;
                    }
                }
            }
            const bool backdrop = double_colon && pseudo_name == "backdrop";
            // `::backdrop` takes no argument, and `:backdrop` is not the
            // one-colon form of anything: neither is a selector.
            if (pseudo_name == "backdrop" && (!double_colon || has_paren)) m_backdrop_invalid = true;
            if (backdrop) sealed = true;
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
                if (has_paren && pseudo_name == "has") {
                    // Keep the :has() wrapper: its relative list is anchored
                    // at the subject, and may begin with a combinator.
                    s.has_dynamic_specificity = true;
                    if (compact_arg.size() <= 512) {
                        auto parsed = std::make_shared<SelectorList>();
                        if (SelectorList::parse(":has(" + compact_arg + ")", *parsed)) {
                            compiled_arg = std::move(parsed);
                        } else {
                            // As above: an argument that is a list by itself
                            // and not inside `:has()` names a pseudo-element.
                            SelectorList bare;
                            if (SelectorList::parse(compact_arg, bare)) m_backdrop_invalid = true;
                        }
                    }
                } else if (has_paren && !compact_arg.empty() && compact_arg.size() <= 512 &&
                    (pseudo_name == "is" || pseudo_name == "where" || pseudo_name == "matches" ||
                     pseudo_name == "not" || pseudo_name == "host")) {
                    if (pseudo_name != "where" && pseudo_name != "host") {
                        s.has_dynamic_specificity = true;
                    }
                    size_t comb_count = 0;
                    for (char c : compact_arg) {
                        if (c == ' ' || c == '>' || c == '+' || c == '~') ++comb_count;
                    }
                    if (comb_count <= 16) {
                        auto parsed = std::make_shared<SelectorList>();
                        if (SelectorList::parse(compact_arg, *parsed)) {
                            compiled_arg = std::move(parsed);
                            // A pseudo-element is not a selector inside one
                            // of these (Selectors 4 §3.2): the argument alone
                            // is a list, the pseudo-class around it is not,
                            // and the script matcher is what says so.
                            // `::backdrop` there makes the whole selector
                            // not one.
                            SelectorList wrapped;
                            if (!SelectorList::parse(":" + pseudo_name + "(" + compact_arg + ")", wrapped)) {
                                m_backdrop_invalid = true;
                            }
                        }
                    }
                } else if (has_paren && (pseudo_name == "nth-child" || pseudo_name == "nth-last-child") &&
                           compact_arg.find(" of ") != std::string::npos) {
                    s.has_dynamic_specificity = true;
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

    consume_whitespace_and_comments();
    if (!match(':')) {
        // Malformed declaration without ':': skip to ';' or '}'
        while (m_cursor < m_css.size() && peek() != ';' && peek() != '}') advance();
        if (peek() == ';') advance();
        decl.property.clear();
        return decl;
    }
    consume_whitespace_and_comments();

    // An unquoted `url(` is one token whose content is read verbatim: a comment
    // inside it is content, not a comment (`url(a/*q*/b)` is the url `a/*q*/b`,
    // as Chromium 158 reads it).
    bool unquoted_url = false;
    int url_depth = 0;
    int paren_depth = 0;
    int bracket_depth = 0;
    char quote = '\0';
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
        if (c == '\'' || c == '"') {
            quote = c;
            decl.value += advance();
            continue;
        }
        if (c == '/' && peek(1) == '*') {
            if (unquoted_url) {
                decl.value += advance();
                continue;
            }
            advance(); advance();
            while (m_cursor < m_css.size() && !(peek() == '*' && peek(1) == '/')) advance();
            if (m_cursor < m_css.size()) { advance(); advance(); }
            if (!decl.value.empty() && !css_is_space(decl.value.back())) decl.value += ' ';
            continue;
        }
        if (c == '(') {
            ++paren_depth;
            decl.value += advance();
            const std::string head = ascii_lower(decl.value);
            if (!unquoted_url && head.size() >= 4 && head.compare(head.size() - 4, 4, "url(") == 0 &&
                (head.size() == 4 || !css_is_ident_char(head[head.size() - 5]))) {
                std::size_t n = m_cursor;
                while (n < m_css.size() && css_is_space(m_css[n])) ++n;
                if (n >= m_css.size() || (m_css[n] != '"' && m_css[n] != '\'')) {
                    unquoted_url = true;
                    url_depth = paren_depth;
                }
            }
            continue;
        }
        if (c == ')' && paren_depth > 0) {
            --paren_depth;
            if (unquoted_url && paren_depth < url_depth) unquoted_url = false;
            decl.value += advance();
            continue;
        }
        if (c == '[') { ++bracket_depth; decl.value += advance(); continue; }
        if (c == ']' && bracket_depth > 0) { --bracket_depth; decl.value += advance(); continue; }
        if (paren_depth == 0 && bracket_depth == 0 && (c == ';' || c == '}')) break;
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
    // Strip trailing "!important" (with optional whitespace between '!' and 'important'),
    // but not one at the end of the input inside a block still open: there the
    // `!` is part of the value, not a priority (Chromium 158's answer for the
    // sheet `#t { width: var(--u !important`, whose var-function has the name
    // `--u !important` and no declaration comes of it).
    if (!decl.important && paren_depth == 0 && bracket_depth == 0) {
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
    // A value that holds a `url()` keeps its escapes: an escaped space or
    // parenthesis is content of the url token (`url(a\ b)` is `url("a b")`),
    // and decoding it first would make a bad-url of it.
    {
        const std::string lower_value = ascii_lower(decl.value);
        if (lower_value.find("url(") == std::string::npos &&
            !is_grid_property(decl.property) && !css_is_custom_name(decl.property)) {
            decl.value = css_decode_escapes(decl.value);
        }
    }

    if (peek() == ';') advance();

    return decl;
}

MediaQuery CssParser::parse_single_media_query(std::string_view str) {
    MediaQuery mq;
    std::string s = ascii_lower(css_trim_view(str));
    if (s.empty()) return mq;

    // Leading "not " / "only "
    if (s.rfind("not ", 0) == 0 || s.rfind("not(", 0) == 0) {
        mq.negated = true;
        s = std::string(css_trim_view(std::string_view(s).substr(3)));
    } else if (s.rfind("only ", 0) == 0) {
        s = std::string(css_trim_view(std::string_view(s).substr(4)));
    }

    // Media type before first '(' or "and"
    size_t paren_start = s.find('(');
    std::string prefix = std::string(css_trim_view(
        paren_start == std::string::npos ? std::string_view(s) : std::string_view(s).substr(0, paren_start)));
    if (!prefix.empty()) {
        // Take first word
        size_t sp = prefix.find_first_of(" \t\r\n");
        std::string first_word = sp == std::string::npos ? prefix : prefix.substr(0, sp);
        if (first_word == "screen" || first_word == "print" || first_word == "all") {
            mq.media_type = first_word;
        } else if (first_word != "and") {
            // Unknown media types like "speech" or "aural" do not match screen
            mq.always_false = true;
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

    // Parse every "(...)" feature expression
    size_t pos = 0;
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
        std::string_view expr = css_trim_view(std::string_view(s).substr(open + 1, (i - 1) - (open + 1)));
        pos = i;

        auto colon = expr.find(':');
        if (colon != std::string_view::npos) {
            std::string_view name = css_trim_view(expr.substr(0, colon));
            std::string_view val = css_trim_view(expr.substr(colon + 1));
            if (name == "max-width" || name == "max-inline-size") apply_width_bound(false, false, parse_media_length(val));
            else if (name == "min-width" || name == "min-inline-size") apply_width_bound(true, false, parse_media_length(val));
            else if (name == "width" || name == "inline-size") {
                float px = parse_media_length(val);
                apply_width_bound(true, false, px);
                apply_width_bound(false, false, px);
            } else if (name == "max-height") apply_height_bound(false, false, parse_media_length(val));
            else if (name == "min-height") apply_height_bound(true, false, parse_media_length(val));
            else if (name == "height") {
                float px = parse_media_length(val);
                apply_height_bound(true, false, px);
                apply_height_bound(false, false, px);
            } else if (name == "prefers-color-scheme") {
                if (val == "dark") mq.always_false = true;
            } else if (name == "prefers-reduced-motion") {
                if (val == "reduce") mq.always_false = true;
            } else if (name == "pointer" || name == "any-pointer") {
                if (val == "coarse" || val == "none") mq.always_false = true;
            } else if (name == "hover" || name == "any-hover") {
                if (val == "none") mq.always_false = true;
            } else if (name == "orientation") {
                if (val == "portrait") mq.orientation = 1;
                else if (val == "landscape") mq.orientation = 2;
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
                if (ti < es.size() && es[ti] == '=') op += es[ti++];
                tokens.push_back(std::move(op));
            } else {
                size_t start = ti;
                while (ti < es.size() && !css_is_space(es[ti]) && es[ti] != '<' && es[ti] != '>' && es[ti] != '=') ++ti;
                tokens.push_back(es.substr(start, ti - start));
            }
        }
        auto apply_range = [&](const std::string& dim, const std::string& op, const std::string& val_tok) {
            float px = parse_media_length(val_tok);
            if (px < 0.0f) return;
            bool is_w = (dim == "width" || dim == "inline-size");
            bool is_h = (dim == "height");
            if (!is_w && !is_h) return;
            auto set_bound = [&](bool is_min, bool excl) {
                if (is_w) apply_width_bound(is_min, excl, px);
                else apply_height_bound(is_min, excl, px);
            };
            if (op == ">=" || op == ">") set_bound(true, op == ">");
            else if (op == "<=" || op == "<") set_bound(false, op == "<");
            else if (op == "=") { set_bound(true, false); set_bound(false, false); }
        };
        auto invert_op = [](const std::string& op) -> std::string {
            if (op == "<=") return ">=";
            if (op == "<") return ">";
            if (op == ">=") return "<=";
            if (op == ">") return "<";
            return op;
        };
        if (tokens.size() == 3) {
            if (tokens[0] == "width" || tokens[0] == "height" || tokens[0] == "inline-size") apply_range(tokens[0], tokens[1], tokens[2]);
            else if (tokens[2] == "width" || tokens[2] == "height" || tokens[2] == "inline-size") apply_range(tokens[2], invert_op(tokens[1]), tokens[0]);
        } else if (tokens.size() == 5 && (tokens[2] == "width" || tokens[2] == "height" || tokens[2] == "inline-size")) {
            apply_range(tokens[2], invert_op(tokens[1]), tokens[0]);
            apply_range(tokens[2], tokens[3], tokens[4]);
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

namespace {

/// Reads `fn(...)` at the start of `text`, skipping leading spaces.
///
/// `consumed` is how far to advance to get past the closing `)` -- the caller
/// is walking a whole source item, because `url(x) format("woff")` and
/// `format("woff") url(x)` are both written. `ok` is false when `text` does
/// not start with that function at all.
struct Function {
    std::string argument;     ///< the text between the parens, quotes removed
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

    std::string out;
    char quote = '\0';
    for (; i < text.size(); ++i) {
        const char c = text[i];
        if (quote) {
            if (c == '\\' && i + 1 < text.size()) {
                out += text[++i];
            } else if (c == quote) {
                quote = '\0';
            } else {
                out += c;
            }
            continue;
        }
        if (c == '\'' || c == '"') { quote = c; continue; }
        if (c == ')') { ++i; break; }
        if (css_is_space(c) && out.empty()) continue;   // url( "x.ttf" )
        out += c;
    }
    if (quote) return f;                                 // an argument that never closed
    f.argument = std::string(css_trim_view(out));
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

std::vector<FontFaceSrc> parse_font_face_src(std::string_view value) {
    std::vector<FontFaceSrc> out;
    for (const std::string_view part : split_top_level(value, ',')) {
        const std::string_view item = css_trim_view(part);
        if (item.empty()) continue;

        FontFaceSrc src;
        std::size_t at = 0;
        while (at < item.size()) {
            if (const Function f = read_function(item.substr(at), "url"); f.ok) {
                src.url = f.argument;
                at += f.consumed;
                continue;
            }
            if (const Function f = read_function(item.substr(at), "local"); f.ok) {
                src.local = f.argument;
                at += f.consumed;
                continue;
            }
            if (const Function f = read_function(item.substr(at), "format"); f.ok) {
                src.format = ascii_lower(f.argument);   // the file-scope helper at the top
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
