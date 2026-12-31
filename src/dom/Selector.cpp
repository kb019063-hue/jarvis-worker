#include "litebird/dom/Selector.hpp"

#include "litebird/dom/ShadowRoot.hpp"
#include "litebird/dom/Document.hpp"
#include "litebird/dom/FormState.hpp"
#include "litebird/dom/ShadowRoot.hpp"
#include "litebird/dom/TreeWalk.hpp"

#include <algorithm>
#include <cstdint>

namespace litebird {

using namespace selector_detail;

/// The namespace URI of an element, as `@namespace` writes them: HTML,
/// SVG, MathML, or the URI an element of `Other` carries (empty for one in
/// no namespace). A compound whose namespace is fixed is matched only
/// against an element of it.
std::string_view element_namespace_uri(const Element& element) {
    switch (element.element_namespace()) {
        case ElementNamespace::HTML: return "http://www.w3.org/1999/xhtml";
        case ElementNamespace::SVG: return "http://www.w3.org/2000/svg";
        case ElementNamespace::MathML: return "http://www.w3.org/1998/Math/MathML";
        case ElementNamespace::Other: return element.other_namespace_uri();
    }
    return {};
}

namespace {

bool is_space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f'; }
bool is_digit(char c) { return c >= '0' && c <= '9'; }
bool is_hex(char c) { return is_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
bool is_name_start(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || static_cast<unsigned char>(c) >= 0x80;
}
bool is_name_char(char c) { return is_name_start(c) || is_digit(c) || c == '-'; }

std::string ascii_lower(std::string_view text) {
    std::string out(text);
    for (char& c : out) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return out;
}

/// CSS Syntax preprocessing for selector input: CRLF, CR and form feed are
/// newlines, and a NULL code point is replaced before tokenization. Keeping
/// this in one place makes selector matching and CSSOM serialization see the
/// same input, including escaped newlines inside attribute-value strings.
std::string preprocess_selector_text(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c == '\r') {
            if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
            out += '\n';
        } else if (c == '\f') {
            out += '\n';
        } else if (c == 0) {
            out += "\xef\xbf\xbd";
        } else {
            out += static_cast<char>(c);
        }
    }
    return out;
}

// A language tag or range with an empty subtag — `en-`, `-en`, `en--gb` — is
// not well-formed, and Selectors 4 says a tag or a range that is not valid
// "do[es] not match anything". Chrome 158 was measured doing exactly that
// (`:lang(en-)` answers no error and no elements, and `:lang(en)` answers
// nothing against `lang="en-"`), Phase 735.
bool well_formed_language_tag(std::string_view tag) {
    return !tag.empty() && tag.front() != '-' && tag.back() != '-' &&
           tag.find("--") == std::string_view::npos;
}

void append_utf8(std::string& out, uint32_t cp) {
    if (cp == 0 || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) cp = 0xFFFD;
    if (cp < 0x80) out += static_cast<char>(cp);
    else if (cp < 0x800) { out += static_cast<char>(0xC0 | (cp >> 6)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

} // namespace

// ---------------------------------------------------------------------------
// Parsing
// ---------------------------------------------------------------------------

struct SelectorParser {
    std::string_view text;
    std::size_t pos{0};
    int depth{0};
    /// The `@namespace` context of the sheet the selector is part of, when
    /// it has one; a selector from a script parses without.
    const SelectorNamespaces* namespaces{nullptr};

    bool at_end() const { return pos >= text.size(); }
    char peek(std::size_t ahead = 0) const { return pos + ahead < text.size() ? text[pos + ahead] : '\0'; }
    bool starts_comment() const { return peek() == '/' && peek(1) == '*'; }

    void skip_comment() {
        if (!starts_comment()) return;
        const std::size_t end = text.find("*/", pos + 2);
        pos = end == std::string_view::npos ? text.size() : end + 2;
    }

    bool skip_space() {
        bool had_space = false;
        for (;;) {
            while (!at_end() && is_space(text[pos])) {
                ++pos;
                had_space = true;
            }
            if (!starts_comment()) break;
            skip_comment();
        }
        return had_space;
    }

    // An escape, the backslash already seen to be there.
    bool read_escape(std::string& out) {
        ++pos;                              // the backslash
        if (at_end() || text[pos] == '\n') return false;
        if (is_hex(text[pos])) {
            uint32_t cp = 0;
            int digits = 0;
            while (!at_end() && is_hex(text[pos]) && digits < 6) {
                const char c = text[pos++];
                cp = cp * 16 + static_cast<uint32_t>(is_digit(c) ? c - '0' : (c | 0x20) - 'a' + 10);
                ++digits;
            }
            if (!at_end() && is_space(text[pos])) ++pos;    // one space ends the escape
            append_utf8(out, cp);
            return true;
        }
        out += text[pos++];
        return true;
    }

    bool starts_identifier() const {
        char c = peek();
        if (c == '-') {
            char d = peek(1);
            return is_name_start(d) || d == '-' || (d == '\\' && peek(2) != '\n' && pos + 2 < text.size());
        }
        if (c == '\\') return pos + 1 < text.size() && peek(1) != '\n';
        return is_name_start(c);
    }

    bool read_identifier(std::string& out) {
        if (!starts_identifier()) return false;
        while (!at_end()) {
            char c = text[pos];
            if (is_name_char(c)) { out += c; ++pos; }
            else if (c == '\\') { if (!read_escape(out)) return false; }
            else break;
        }
        return !out.empty();
    }

    bool read_string(std::string& out) {
        const char quote = text[pos++];
        while (!at_end()) {
            char c = text[pos];
            if (c == quote) { ++pos; return true; }
            if (c == '\n') return false;
            if (c == '\\') {
                if (pos + 1 < text.size() && text[pos + 1] == '\n') { pos += 2; continue; }
                if (!read_escape(out)) return false;
                continue;
            }
            out += c;
            ++pos;
        }
        return false;                       // never closed
    }

    bool read_integer(int& out) {
        if (!is_digit(peek())) return false;
        long value = 0;
        while (is_digit(peek())) {
            value = std::min<long>(value * 10 + (text[pos] - '0'), 100000000L);
            ++pos;
        }
        out = static_cast<int>(value);
        return true;
    }

    // an+b, `odd`, `even`.
    bool read_nth(int& a, int& b) {
        skip_space();
        auto word = [&](std::string_view w) {
            if (text.size() - pos < w.size()) return false;
            for (std::size_t i = 0; i < w.size(); ++i) {
                if ((text[pos + i] | 0x20) != w[i]) return false;
            }
            if (is_name_char(peek(w.size()))) return false;
            pos += w.size();
            return true;
        };
        if (word("odd")) { a = 2; b = 1; return true; }
        if (word("even")) { a = 2; b = 0; return true; }
        int sign = 1;
        bool signed_ = false;
        if (peek() == '+' || peek() == '-') { sign = peek() == '-' ? -1 : 1; ++pos; signed_ = true; }
        int number = 0;
        const bool has_number = read_integer(number);
        if ((peek() | 0x20) == 'n') {
            ++pos;
            a = sign * (has_number ? number : 1);
            b = 0;
            skip_space();
            if (peek() == '+' || peek() == '-') {
                const int bsign = peek() == '-' ? -1 : 1;
                ++pos;
                skip_space();
                int offset = 0;
                if (!read_integer(offset)) return false;
                b = bsign * offset;
            }
            return true;
        }
        if (!has_number) return false;
        (void)signed_;
        a = 0;
        b = sign * number;
        return true;
    }

    struct DepthGuard {
        int& depth_ref;
        explicit DepthGuard(int& d) : depth_ref(d) { ++depth_ref; }
        ~DepthGuard() { --depth_ref; }
    };

    static bool any_pseudo_element(const Complex& complex) {
        for (const auto& comp : complex.compounds) {
            if (comp.has_pseudo_element) return true;
        }
        return false;
    }

    bool parse_list(SelectorList& out, bool relative, char closing, bool in_has = false) {
        if (depth >= 64) return false;
        DepthGuard guard(depth);
        out.m_relative = relative;
        // Every list of the selector — the rule's own and the argument of
        // an `:is()`, `:where()`, `:not()` or `:host()` — is marked when the
        // sheet it belongs to declares a default namespace, which the host
        // judgment asks of a functional argument (CSS Namespaces 1 §4, as
        // the browser answers it).
        if (namespaces && namespaces->has_default) out.m_parsed_under_default_namespace = true;
        for (;;) {
            Complex complex;
            if (!parse_complex(complex, relative, in_has)) return false;
            // A pseudo-element is featureless, and so cannot be matched inside
            // any functional pseudo-class (Selectors 4 §3.6.1, §4.2, §4.3, §4.5).
            if (closing && any_pseudo_element(complex)) return false;
            out.m_selectors.push_back(std::move(complex));
            skip_space();
            if (peek() == ',') { ++pos; continue; }
            break;
        }
        if (closing) {
            if (peek() != closing) return false;
            ++pos;
            return true;
        }
        return at_end();
    }

    // Reads one top-level comma-separated item of `:is(...)` / `:where(...)`
    // up to `,` or the closing `)`, preserving balanced `()`, `[]`, `{}`
    // blocks, strings, escapes, and comments. Returns false only on unclosed
    // strings or unclosed brackets/parentheses (EOF before closing `)`).
    bool split_forgiving_item(std::string& item_out, bool& has_comma) {
        item_out.clear();
        has_comma = false;
        std::vector<char> stack;
        while (!at_end()) {
            const char c = peek();
            if (c == '/' && peek(1) == '*') {
                pos += 2;
                while (!at_end() && !(peek() == '*' && peek(1) == '/')) ++pos;
                if (!at_end()) pos += 2;
                if (!item_out.empty() && is_name_char(item_out.back()) &&
                    !at_end() && is_name_char(peek())) {
                    item_out += "/**/";
                }
                continue;
            }
            if (c == '"' || c == '\'') {
                const char quote = c;
                item_out += text[pos++];
                bool closed_str = false;
                while (!at_end()) {
                    const char sc = text[pos++];
                    item_out += sc;
                    if (sc == '\n') {
                        closed_str = true;
                        break;
                    }
                    if (sc == '\\') {
                        if (at_end()) return false;
                        item_out += text[pos++];
                        continue;
                    }
                    if (sc == quote) {
                        closed_str = true;
                        break;
                    }
                }
                if (!closed_str) return false;
                continue;
            }
            if (c == '\\') {
                if (pos + 1 >= text.size() || text[pos + 1] == '\n') {
                    item_out += text[pos++];
                    continue;
                }
                item_out += text[pos++];
                item_out += text[pos++];
                continue;
            }
            if (stack.empty() && c == ',') {
                ++pos;
                has_comma = true;
                return true;
            }
            if (stack.empty() && c == ')') {
                ++pos;
                has_comma = false;
                return true;
            }
            if (c == '(') stack.push_back(')');
            else if (c == '[') stack.push_back(']');
            else if (c == '{') stack.push_back('}');
            else if (!stack.empty() && c == stack.back()) stack.pop_back();
            item_out += text[pos++];
        }
        return false;
    }

    // Selectors 4 §4.2: `:is()` and `:where()` take a `<forgiving-selector-list>`,
    // dropping any branch that is empty, invalid, or contains a pseudo-element
    // while keeping the list itself valid (possibly empty, matching nothing).
    bool parse_forgiving_list(SelectorList& out, bool in_has) {
        if (depth >= 64) return false;
        DepthGuard guard(depth);
        out.m_relative = false;
        if (namespaces && namespaces->has_default) out.m_parsed_under_default_namespace = true;
        std::string item;
        for (;;) {
            bool has_comma = false;
            if (!split_forgiving_item(item, has_comma)) return false;
            SelectorParser sub{item};
            sub.depth = depth;
            sub.namespaces = namespaces;
            Complex complex;
            if (sub.parse_complex(complex, false, in_has) && sub.at_end() && !any_pseudo_element(complex)) {
                out.m_selectors.push_back(std::move(complex));
            }
            if (!has_comma) break;
        }
        return true;
    }

    bool parse_complex(Complex& out, bool relative, bool in_has = false) {
        skip_space();
        if (relative && (peek() == '>' || peek() == '+' || peek() == '~')) {
            out.leading = text[pos++];
            skip_space();
        }
        for (;;) {
            Compound compound;
            if (!parse_compound(compound, in_has)) return false;
            const bool names_pseudo_element = !compound.pseudo_element.empty();
            out.compounds.push_back(std::move(compound));
            const bool space = skip_space();
            char c = peek();
            // The compound that names a pseudo-element is the subject, and
            // nothing may follow it: `div ::backdrop` is a selector for the
            // backdrop of a descendant of `div`, `::backdrop span` is not a
            // selector at all.
            if (names_pseudo_element) {
                if (c == '>' || c == '+' || c == '~' || (space && !at_end() && c != ',' && c != ')')) return false;
                return true;
            }
            if (c == '>' || c == '+' || c == '~') {
                out.combinators.push_back(c);
                ++pos;
                skip_space();
                continue;
            }
            if (space && !at_end() && c != ',' && c != ')') {
                out.combinators.push_back(' ');
                continue;
            }
            return true;
        }
    }

    // The type or universal of a compound whose namespace was written
    // before it: `*|` for any namespace, `|` for none, `p|` for the sheet's
    // prefix. Returns false when what follows the bar is neither.
    bool read_namespaced_type(Compound& out, NamespaceForm form, bool& any) {
        if (peek() == '*') {
            ++pos;
            any = true;
            out.universal = true;
        } else if (starts_identifier()) {
            if (!read_identifier(out.type)) return false;
            out.type_lower = ascii_lower(out.type);
            out.any_type = false;
            any = true;
        } else {
            return false;
        }
        out.ns_form = form;
        return true;
    }

    bool parse_compound(Compound& out, bool in_has = false) {
        if (!parse_compound_parts(out, in_has)) return false;
        // A sheet with a default namespace gates every compound of it: one
        // whose type part was written bare — or that has no type part at
        // all — is of the default namespace, whatever else it holds (the
        // browser's `.c` and `:host(.c)` under a default svg namespace
        // match no HTML element; CSS Namespaces 1 §4).
        if (namespaces && namespaces->has_default && out.ns_form == NamespaceForm::none) {
            out.ns_form = NamespaceForm::uri;
            out.namespace_uri = namespaces->default_uri;
        }
        return true;
    }

    bool parse_compound_parts(Compound& out, bool in_has = false) {
        bool any = false;
        // A namespace before the type: `*|` for any and `|` for none. A
        // named prefix has to be declared by the sheet (`@namespace p
        // url(...)`), and a selector given to a script has nowhere to
        // declare one, so `svg|a` is an error there (CSS Namespaces 1 §3.1).
        // A bare type or universal is qualified by the sheet's default
        // namespace when it declares one (§4) — and the browser gates the
        // whole compound by it, classes and ids and attributes included:
        // its `.c` under a default svg namespace matches no HTML element,
        // which is what the uri form on a typeless compound stands for
        // here.
        if (peek() == '*' && peek(1) == '|' && peek(2) != '=' && peek(2) != '|') {
            pos += 2;
            if (!read_namespaced_type(out, NamespaceForm::any, any)) return false;
        } else if (peek() == '|' && peek(1) != '=' && peek(1) != '|') {
            ++pos;
            if (!read_namespaced_type(out, NamespaceForm::uri, any)) return false;
        } else if (starts_identifier()) {
            std::string name;
            if (!read_identifier(name)) return false;
            if (peek() == '|' && peek(1) != '=' && peek(1) != '|') {
                ++pos;
                const std::string* found = nullptr;
                if (namespaces) {
                    auto it = namespaces->prefixes.find(name);
                    found = it == namespaces->prefixes.end() ? nullptr : &it->second;
                }
                if (!found) return false;
                if (!read_namespaced_type(out, NamespaceForm::uri, any)) return false;
                out.namespace_uri = *found;
            } else {
                out.type = std::move(name);
                out.type_lower = ascii_lower(out.type);
                out.any_type = false;
                any = true;
                if (namespaces && namespaces->has_default) {
                    out.ns_form = NamespaceForm::uri;
                    out.namespace_uri = namespaces->default_uri;
                }
            }
        } else if (peek() == '*') {
            ++pos;
            any = true;
            out.universal = true;
            if (namespaces && namespaces->has_default) {
                out.ns_form = NamespaceForm::uri;
                out.namespace_uri = namespaces->default_uri;
            }
        }
        for (;;) {
            if (starts_comment()) {
                skip_comment();
                continue;
            }
            char c = peek();
            if (c == '#') {
                ++pos;
                std::string id;
                if (!read_identifier(id)) return false;
                out.ids.push_back(std::move(id));
            } else if (c == '.') {
                ++pos;
                std::string name;
                if (!read_identifier(name)) return false;
                out.classes.push_back(std::move(name));
            } else if (c == '[') {
                ++pos;
                AttributePart part;
                if (!parse_attribute(part)) return false;
                out.attributes.push_back(std::move(part));
            } else if (c == ':') {
                ++pos;
                PseudoPart part;
                std::string pseudo_element;
                bool any_pseudo_el = false;
                if (!parse_pseudo(part, &pseudo_element, &any_pseudo_el, in_has)) return false;
                if (any_pseudo_el) out.has_pseudo_element = true;
                if (!pseudo_element.empty()) {
                    // One per compound, and the last thing in it: what
                    // follows would be a part of an element the
                    // pseudo-element is not an element of.
                    if (!out.pseudo_element.empty()) return false;
                    out.pseudo_element = pseudo_element;
                    out.pseudo_element_index = static_cast<int>(out.pseudos.size());
                    out.pseudos.push_back(std::move(part));
                    any = true;
                    const char next = peek();
                    if (next == '#' || next == '.' || next == '[' || next == ':' || next == '*' ||
                        starts_identifier()) {
                        return false;
                    }
                    break;
                }
                out.pseudos.push_back(std::move(part));
            } else {
                break;
            }
            any = true;
        }
        return any;
    }

    bool parse_attribute(AttributePart& out) {
        skip_space();
        if (peek() == '*' && peek(1) == '|' && peek(2) != '=') {
            pos += 2;
            out.namespace_form = AttributeNamespaceForm::any;
            if (!read_identifier(out.name)) return false;
        } else if (peek() == '|' && peek(1) != '=') {
            ++pos;
            out.namespace_form = AttributeNamespaceForm::uri;
            if (!read_identifier(out.name)) return false;
        } else {
            std::string name;
            if (!read_identifier(name)) return false;
            if (peek() == '|' && peek(1) != '=') {
                ++pos;
                if (!namespaces) return false;
                const auto found = namespaces->prefixes.find(name);
                if (found == namespaces->prefixes.end()) return false;
                out.namespace_form = AttributeNamespaceForm::uri;
                out.namespace_uri = found->second;
                if (!read_identifier(out.name)) return false;
            } else {
                out.name = std::move(name);
            }
        }
        out.name_lower = ascii_lower(out.name);
        skip_space();
        if (peek() == ']') { ++pos; return true; }
        char c = peek();
        if (c == '=') { out.op = '='; ++pos; }
        else if ((c == '~' || c == '|' || c == '^' || c == '$' || c == '*') && peek(1) == '=') { out.op = c; pos += 2; }
        else return false;
        skip_space();
        if (peek() == '"' || peek() == '\'') {
            if (!read_string(out.value)) return false;
        } else if (!read_identifier(out.value)) {
            return false;
        }
        skip_space();
        if ((peek() | 0x20) == 'i' || (peek() | 0x20) == 's') {
            out.ignore_case = (peek() | 0x20) == 'i';
            // The `s` flag: HTML 4.16.2 folds the values of its own list of
            // names even without `i`; `s` asks for the comparison to be
            // case-sensitive again, and only those names.
            out.case_sensitive = (peek() | 0x20) == 's';
            ++pos;
            skip_space();
        }
        if (peek() != ']') return false;
        ++pos;
        return true;
    }

    /// `pseudo_element`, when given, is set to the name of the pseudo-element
    /// the text names: `::before` and `::after` (CSS Pseudo-Elements 4 §4.1,
    /// with their legacy single-colon spellings, Selectors 4 §3.6.1) and
    /// `::backdrop` (CSS Positioned Layout 4 §3.2) -- the three this matcher
    /// gives a cascade of their own. The others stay what they were -- valid
    /// to write, and nothing an element is.
    bool parse_pseudo(PseudoPart& out, std::string* pseudo_element,
                      bool* has_any_pseudo_element, bool in_has = false) {
        bool element = false;
        if (peek() == ':') { ++pos; element = true; }
        std::string name;
        if (!read_identifier(name)) return false;
        name = ascii_lower(name);
        const bool functional = peek() == '(';

        if (element) {
            // A pseudo-element: valid to write, and nothing an element is.
            static const char* const known[] = {"before", "after", "first-line", "first-letter", "selection",
                                                 "placeholder", "marker", "backdrop", "file-selector-button",
                                                 "slotted", "part", "cue", "target-text", "column",
                                                 "details-content", "grammar-error", "spelling-error",
                                                 "view-transition", "scroll-marker", "highlight"};
            if (std::find(std::begin(known), std::end(known), name) == std::end(known)) return false;
            if (has_any_pseudo_element) *has_any_pseudo_element = true;
            // CSS Shadow Parts §3: `::part(<ident>)`, one identifier and
            // nothing else. The pseudo-element is the subject, and what it
            // names is the part of the shadow host's tree it styles.
            if (name == "part") {
                if (!functional) return false;
                ++pos; // '('
                skip_space();
                std::string part;
                if (!read_identifier(part)) return false;
                skip_space();
                if (peek() != ')') return false;
                ++pos;
                out.kind = Pseudo::Never;
                out.part_name = part;
                if (pseudo_element) *pseudo_element = name;
                return true;
            }
            // CSS Positioned Layout 4 §3.2: `::backdrop`, the pseudo-element
            // of an element in the top layer. It has no argument, and neither
            // has `::before` or `::after` (CSS Pseudo-Elements 4 §4.1).
            if (name == "backdrop" || name == "before" || name == "after") {
                if (functional) return false;
                if (pseudo_element) *pseudo_element = name;
            }
            // The named pseudo-elements of CSS Pseudo-Elements 4 and the
            // view-transition family: each is the subject of its selector
            // (`p::first-line span` is no selector, Chromium 158), matches no
            // element, and names the pseudo-element a computed style is asked
            // for (Phase 1763). `::highlight()` takes the highlight name; a
            // malformed argument is skipped balanced, like any functional
            // form here.
            if (name == "first-line" || name == "first-letter" || name == "selection" ||
                name == "marker" || name == "placeholder" || name == "target-text" || name == "column" ||
                name == "details-content" || name == "file-selector-button" ||
                name == "grammar-error" || name == "spelling-error" || name == "cue" ||
                name == "view-transition" || name == "scroll-marker") {
                if (functional) return false;
                if (pseudo_element) *pseudo_element = name;
            }
            out.kind = Pseudo::Never;
            // `::highlight(<ident>)` names the custom highlight the rules
            // about it cascade for; the name is the pseudo-element the
            // computed style is asked for, and two highlights are two
            // pseudo-elements (Chromium 158: `::highlight(x)` and
            // `::highlight(y)` answer their own rules, Phase 1763). The
            // argument is an identifier -- `::highlight(1)` is no selector
            // -- and `::highlight` without one is not a selector either.
            if (name == "highlight") {
                if (!functional) return false;
                ++pos;  // '('
                skip_space();
                std::string highlight;
                if (peek() == '*') {
                    highlight = "*";
                    ++pos;
                } else if (!read_identifier(highlight)) {
                    return false;
                }
                skip_space();
                if (peek() != ')') return false;
                ++pos;
                if (pseudo_element) *pseudo_element = "highlight(" + ascii_lower(highlight) + ")";
                return true;
            }
            if (functional) return skip_balanced();
            return true;
        }

        struct Simple { const char* name; Pseudo kind; };
        static const Simple simple[] = {
            {"first-child", Pseudo::FirstChild}, {"last-child", Pseudo::LastChild}, {"only-child", Pseudo::OnlyChild},
            {"first-of-type", Pseudo::FirstOfType}, {"last-of-type", Pseudo::LastOfType},
            {"only-of-type", Pseudo::OnlyOfType}, {"empty", Pseudo::Empty}, {"root", Pseudo::Root},
            {"scope", Pseudo::Scope}, {"checked", Pseudo::Checked}, {"disabled", Pseudo::Disabled},
            {"enabled", Pseudo::Enabled}, {"required", Pseudo::Required}, {"optional", Pseudo::Optional},
            {"read-only", Pseudo::ReadOnly}, {"read-write", Pseudo::ReadWrite},
            {"placeholder-shown", Pseudo::PlaceholderShown}, {"valid", Pseudo::Valid}, {"invalid", Pseudo::Invalid},
            {"link", Pseudo::Link}, {"any-link", Pseudo::Link}, {"-webkit-any-link", Pseudo::Link},
            {"hover", Pseudo::Hover}, {"active", Pseudo::Active},
            {"focus", Pseudo::Focus}, {"focus-visible", Pseudo::Focus}, {"focus-within", Pseudo::FocusWithin},
            {"target", Pseudo::Target}, {"defined", Pseudo::Defined},
            // `:host`: the shadow host, from its own tree (CSS Scoping 1
            // §3.2). It matches the host of the tree the match is rooted
            // in — the subject's tree for `matches()`, the queried root's
            // for a query, the sheet's tree for a cascade rule — and
            // nothing in a document context, which is what a `:host` in a
            // document's sheet and a query from the document see.
            {"host", Pseudo::Host},
            // States nothing is in here, and the old one-colon pseudo-elements.
            {"visited", Pseudo::Never}, {"indeterminate", Pseudo::Never}, {"default", Pseudo::Never},
            {"in-range", Pseudo::Never}, {"out-of-range", Pseudo::Never},
            {"autofill", Pseudo::Never}, {"-webkit-autofill", Pseudo::Never},
            {"fullscreen", Pseudo::Never}, {"modal", Pseudo::Modal}, {"open", Pseudo::Open},
            {"popover-open", Pseudo::PopoverOpen}, {"picture-in-picture", Pseudo::Never},
            {"playing", Pseudo::Playing}, {"paused", Pseudo::Paused}, {"muted", Pseudo::Muted},
            {"seeking", Pseudo::Never}, {"stalled", Pseudo::Never}, {"buffering", Pseudo::Never},
            {"volume-locked", Pseudo::Never}, {"future", Pseudo::Never}, {"past", Pseudo::Never},
            {"current", Pseudo::Never}, {"active-view-transition", Pseudo::Never},
            {"user-valid", Pseudo::Never}, {"user-invalid", Pseudo::Never}, {"target-within", Pseudo::Never},
            {"before", Pseudo::Never}, {"after", Pseudo::Never}, {"first-line", Pseudo::Never},
            {"first-letter", Pseudo::Never},
        };
        if (!functional) {
            for (const auto& entry : simple) {
                if (name != entry.name) continue;
                out.kind = entry.kind;
                // `:before` and `:after` are the legacy spellings of the two
                // generated pseudo-elements (Selectors 4 §3.6.1), as this
                // engine's own style parser reads them; `:first-line` and
                // `:first-letter` are also pseudo-elements, and the only
                // other names the single colon spells (Chromium 158 answers
                // `getComputedStyle(el, ':first-line')` and refuses
                // `:marker` and `:placeholder` as empty declarations).
                if (name == "before" || name == "after" || name == "first-line" || name == "first-letter") {
                    if (has_any_pseudo_element) *has_any_pseudo_element = true;
                    if (pseudo_element) *pseudo_element = name;
                }
                return true;
            }
            return false;
        }

        ++pos;                              // the '('
        if (name == "nth-child" || name == "nth-last-child" || name == "nth-of-type" || name == "nth-last-of-type") {
            out.kind = name == "nth-child" ? Pseudo::NthChild : name == "nth-last-child" ? Pseudo::NthLastChild
                     : name == "nth-of-type" ? Pseudo::NthOfType : Pseudo::NthLastOfType;
            if (!read_nth(out.a, out.b)) return false;
            const bool space = skip_space();
            if (space && (out.kind == Pseudo::NthChild || out.kind == Pseudo::NthLastChild) &&
                (peek() | 0x20) == 'o' && (peek(1) | 0x20) == 'f' && is_space(peek(2))) {
                pos += 2;
                out.list = std::make_shared<SelectorList>();
                return parse_list(*out.list, false, ')', in_has);
            }
            if (peek() != ')') return false;
            ++pos;
            return true;
        }
        if (name == "not" || name == "is" || name == "where" || name == "matches" || name == "has") {
            // A `:has()` inside the argument of a `:has()` is not a valid
            // selector (Selectors 4): `:not()` fails the whole selector, while
            // `:is()` and `:where()` drop only that branch.
            if (name == "has" && in_has) return false;
            out.kind = name == "not" ? Pseudo::Not : name == "has" ? Pseudo::Has : Pseudo::Is;
            out.no_specificity = name == "where";
            out.list = std::make_shared<SelectorList>();
            const bool nested_in_has = out.kind == Pseudo::Has || in_has;
            if (name == "is" || name == "where") {
                return parse_forgiving_list(*out.list, nested_in_has);
            }
            return parse_list(*out.list, out.kind == Pseudo::Has, ')', nested_in_has);
        }
        if (name == "lang") {
            // Selectors 4: `:lang( <language-range> )`. Phase 735: this used
            // to fold into the "never matches" branch below with `:host` and
            // `:state`; the matcher has everything `:lang()` needs — the
            // nearest `lang` on the element or an ancestor — and the
            // differential of Phase 733 graded twelve selectors on it.
            out.kind = Pseudo::Lang;
            return parse_lang_range(out.lang_range);
        }
        if (name == "host") {
            // `:host( <compound-selector> )`: one compound, and the rule of
            // anything else is dropped — a list (`:host(.c,.d)`) and a
            // `:has()` in the argument (`:host(:has(i))`) are no selectors
            // in the browser, and the sheet keeps no rule of them (the
            // watch's third take, 10 December). The argument is judged
            // against the element's own features when the rule matches.
            out.kind = Pseudo::Host;
            skip_space();
            Compound arg;
            if (!parse_compound(arg) || arg.has_pseudo_element) return false;
            skip_space();
            if (peek() != ')') return false;
            ++pos;
            for (const auto& part : arg.pseudos) {
                if (part.kind == Pseudo::Has) return false;
            }
            out.list = std::make_shared<SelectorList>();
            Complex held;
            held.compounds.push_back(std::move(arg));
            out.list->m_selectors.push_back(std::move(held));
            return true;
        }
        if (name == "host-context") {
            // CSS Scoping 1 §3.2: `:host-context( <compound-selector> )` —
            // the host question about the flat tree. The host itself and
            // every flat ancestor answer it, crossing a shadow boundary
            // upward (the watch's probe of 12 December: the nested host
            // answers through the outer host's light chain, and the host
            // itself answers its own class — Chromium 158 does not stop at
            // the nearest shadow host, nor at the host's parent). The
            // browser takes one compound here, as it does for `:host`: a
            // list (`:host-context(.c,.d)`), a combinator
            // (`:host-context(.outer .nomatch)`) and a `:has()`
            // (`:host-context(:has(i))`) are no selectors, and the sheet
            // keeps no rule of them (the watch's probes of 12 December).
            out.kind = Pseudo::HostContext;
            skip_space();
            Compound arg;
            if (!parse_compound(arg) || arg.has_pseudo_element) return false;
            skip_space();
            if (peek() != ')') return false;
            ++pos;
            for (const auto& part : arg.pseudos) {
                if (part.kind == Pseudo::Has) return false;
            }
            out.list = std::make_shared<SelectorList>();
            Complex held;
            held.compounds.push_back(std::move(arg));
            out.list->m_selectors.push_back(std::move(held));
            return true;
        }
        if (name == "dir" || name == "state") {
            // `:state` needs custom states, and `:dir()` is a direction
            // question no oracle of this repository asks yet. They stay
            // "never matches", honestly.
            out.kind = Pseudo::Never;
            --pos;
            return skip_balanced();
        }
        return false;
    }

    // The `(` of `:lang(` has been consumed: read the one language range.
    // Selectors 4 allows a comma-separated list of ranges, each an <ident> or
    // a <string>, and an asterisk escaped or quoted; both references of the
    // differential were measured rejecting all of it (Phase 735): Chrome 158
    // answers SyntaxError to `:lang(en, fr)`, to `:lang("en")` and to
    // `:lang(*-latn)`, and nwsapi's grammar is one bare range of word
    // characters and hyphens. The engine takes what both references take: one
    // bare range, lowercased here because a language tag carries no case
    // (RFC 5646 section 2.1). A list, a quote, an asterisk, an empty argument
    // or anything else outside that is an invalid selector, and an invalid
    // selector is an error the script must be told about.
    bool parse_lang_range(std::string& out) {
        skip_space();
        while (!at_end()) {
            const char c = peek();
            const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || is_digit(c) || c == '-';
            if (!ok) break;
            out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            ++pos;
        }
        skip_space();
        if (peek() != ')') return false;
        ++pos;
        return !out.empty();
    }

    // Skips "( ... )" starting at the '('. The contents are not looked at.
    bool skip_balanced() {
        int open = 0;
        while (!at_end()) {
            char c = text[pos++];
            if (c == '(') ++open;
            else if (c == ')' && --open == 0) return true;
            else if (c == '"' || c == '\'') {
                --pos;
                std::string ignored;
                if (!read_string(ignored)) return false;
            }
        }
        return false;
    }
};

bool SelectorList::parse(std::string_view text, SelectorList& out, const SelectorNamespaces* namespaces) {
    out.m_selectors.clear();
    out.m_parsed_under_default_namespace = namespaces && namespaces->has_default;
    const std::string preprocessed = preprocess_selector_text(text);
    SelectorParser parser{preprocessed};
    parser.namespaces = namespaces;
    return parser.parse_list(out, false, '\0') && !out.m_selectors.empty();
}

namespace {

std::size_t find_matching_paren(std::string_view text, std::size_t open_pos) {
    if (open_pos >= text.size() || text[open_pos] != '(') return std::string_view::npos;
    std::vector<char> stack;
    stack.push_back(')');
    for (std::size_t i = open_pos + 1; i < text.size();) {
        const char c = text[i];
        if (c == '/' && i + 1 < text.size() && text[i + 1] == '*') {
            const auto end = text.find("*/", i + 2);
            i = end == std::string_view::npos ? text.size() : end + 2;
            continue;
        }
        if (c == '"' || c == '\'') {
            const char quote = c;
            ++i;
            while (i < text.size()) {
                const char sc = text[i++];
                if (sc == '\n') break;
                if (sc == '\\') {
                    if (i >= text.size()) return std::string_view::npos;
                    ++i;
                    continue;
                }
                if (sc == quote) break;
            }
            continue;
        }
        if (c == '\\') {
            i = (i + 1 < text.size()) ? i + 2 : i + 1;
            continue;
        }
        if (c == '(') stack.push_back(')');
        else if (c == '[') stack.push_back(']');
        else if (c == '{') stack.push_back('}');
        else if (!stack.empty() && c == stack.back()) {
            stack.pop_back();
            if (stack.empty()) return i;
        }
        ++i;
    }
    return std::string_view::npos;
}

std::string canonicalize_complex_selector(std::string_view s) {
    struct Frame {
        bool selector_args{false};
        bool is_has{false};
        bool nth_before_of{false};
        bool copy_verbatim{false};
        bool at_item_start{true};
        bool pending_space{false};
    };
    std::vector<Frame> frames;
    frames.push_back(Frame{/*selector_args=*/true, /*is_has=*/false, /*nth_before_of=*/false,
                           /*copy_verbatim=*/false, /*at_item_start=*/true, /*pending_space=*/false});
    std::string out;
    out.reserve(s.size());

    auto flush_space = [&](Frame& f) {
        if (f.pending_space && !f.at_item_start) out += ' ';
        f.pending_space = false;
    };

    for (std::size_t i = 0; i < s.size();) {
        Frame& cur = frames.back();
        const char c = s[i];

        if (c == '"' || c == '\'') {
            if (!cur.copy_verbatim && !cur.nth_before_of) flush_space(cur);
            cur.at_item_start = false;
            const char quote = c;
            out += s[i++];
            while (i < s.size()) {
                const char sc = s[i++];
                out += sc;
                if (sc == '\n') break;
                if (sc == '\\') {
                    if (i < s.size()) out += s[i++];
                    continue;
                }
                if (sc == quote) break;
            }
            continue;
        }
        if (c == '\\') {
            if (!cur.copy_verbatim && !cur.nth_before_of) flush_space(cur);
            cur.at_item_start = false;
            out += s[i++];
            if (i < s.size()) out += s[i++];
            continue;
        }
        if (c == '[') {
            if (!cur.copy_verbatim && !cur.nth_before_of) flush_space(cur);
            cur.at_item_start = false;
            int br = 0;
            while (i < s.size()) {
                const char bc = s[i++];
                out += bc;
                if (bc == '"' || bc == '\'') {
                    const char q = bc;
                    while (i < s.size()) {
                        const char sc = s[i++];
                        out += sc;
                        if (sc == '\n') break;
                        if (sc == '\\') { if (i < s.size()) out += s[i++]; continue; }
                        if (sc == q) break;
                    }
                    continue;
                }
                if (bc == '\\') { if (i < s.size()) out += s[i++]; continue; }
                if (bc == '[') ++br;
                else if (bc == ']' && --br == 0) break;
            }
            continue;
        }

        if (cur.copy_verbatim) {
            if (c == '(') {
                frames.push_back(Frame{false, false, false, true, true, false});
            } else if (c == ')') {
                frames.pop_back();
            }
            out += s[i++];
            continue;
        }

        if (cur.nth_before_of) {
            if (is_space(c)) {
                while (i < s.size() && is_space(s[i])) ++i;
                if (!cur.at_item_start && i + 2 < s.size() &&
                    (s[i] | 0x20) == 'o' && (s[i + 1] | 0x20) == 'f' && is_space(s[i + 2])) {
                    out += " of ";
                    i += 2;
                    while (i < s.size() && is_space(s[i])) ++i;
                    cur.nth_before_of = false;
                    cur.selector_args = true;
                    cur.at_item_start = true;
                    cur.pending_space = false;
                }
                continue;
            }
            if (c == ')') {
                frames.pop_back();
                out += s[i++];
                continue;
            }
            if (c == '(') {
                frames.push_back(Frame{false, false, false, true, true, false});
            }
            cur.at_item_start = false;
            out += s[i++];
            continue;
        }

        if (!cur.selector_args) {
            if (is_space(c)) {
                cur.pending_space = true;
                while (i < s.size() && is_space(s[i])) ++i;
                continue;
            }
            if (c == ')') {
                frames.pop_back();
                out += s[i++];
                continue;
            }
            if (c == '(') {
                frames.push_back(Frame{false, false, false, true, true, false});
                out += s[i++];
                continue;
            }
            flush_space(cur);
            cur.at_item_start = false;
            out += s[i++];
            continue;
        }

        // cur.selector_args == true
        if (is_space(c)) {
            cur.pending_space = true;
            while (i < s.size() && is_space(s[i])) ++i;
            continue;
        }
        if (c == ',' && frames.size() > 1) {
            cur.pending_space = false;
            out += ", ";
            cur.at_item_start = true;
            ++i;
            continue;
        }
        if (c == '>' || c == '+' || c == '~') {
            if (!(cur.is_has && cur.at_item_start) && !cur.at_item_start) {
                out += ' ';
            }
            out += c;
            cur.pending_space = true;
            cur.at_item_start = false;
            ++i;
            continue;
        }
        if (c == ')') {
            if (frames.size() > 1) frames.pop_back();
            out += s[i++];
            continue;
        }
        if (c == ':') {
            flush_space(cur);
            cur.at_item_start = false;
            if (i + 1 < s.size() && s[i + 1] == ':') {
                out += "::";
                i += 2;
                continue;
            }
            SelectorParser p{s, i + 1};
            std::string ident;
            if (p.read_identifier(ident) && p.peek() == '(') {
                const std::string lower = ascii_lower(ident);
                out.append(s.substr(i, p.pos - i + 1));
                i = p.pos + 1;
                if (lower == "is" || lower == "where") {
                    frames.push_back(Frame{false, false, false, true, true, false});
                } else if (lower == "has") {
                    frames.push_back(Frame{true, true, false, false, true, false});
                } else if (lower == "not" || lower == "host" || lower == "host-context" || lower == "matches") {
                    frames.push_back(Frame{true, false, false, false, true, false});
                } else if (lower == "nth-child" || lower == "nth-last-child" ||
                           lower == "nth-of-type" || lower == "nth-last-of-type") {
                    frames.push_back(Frame{false, false, true, false, true, false});
                } else {
                    frames.push_back(Frame{false, false, false, false, true, false});
                }
                continue;
            }
            out += s[i++];
            continue;
        }
        if (c == '(') {
            flush_space(cur);
            cur.at_item_start = false;
            frames.push_back(Frame{false, false, false, true, true, false});
            out += s[i++];
            continue;
        }
        flush_space(cur);
        cur.at_item_start = false;
        out += s[i++];
    }
    return out;
}

std::string serialize_selector_text_impl(std::string_view text, const SelectorNamespaces* namespaces,
                                         bool in_has, int ser_depth = 0) {
    if (ser_depth >= 64) return std::string(text);
    std::string out;
    std::size_t copied = 0;
    for (std::size_t i = 0; i < text.size();) {
        if (text[i] == '/' && i + 1 < text.size() && text[i + 1] == '*') {
            out.append(text.substr(copied, i - copied));
            auto end = text.find("*/", i + 2);
            i = end == std::string_view::npos ? text.size() : end + 2;
            copied = i;
            continue;
        }
        if (text[i] == '"' || text[i] == '\'') {
            SelectorParser p{text, i};
            std::string ignored;
            if (!p.read_string(ignored)) break;
            i = p.pos;
            continue;
        }
        if (text[i] == '\\') {
            SelectorParser p{text, i};
            std::string ignored;
            if (!p.read_escape(ignored)) break;
            i = p.pos;
            continue;
        }
        if (text[i] == ':' && (i == 0 || text[i - 1] != ':') && i + 1 < text.size() && text[i + 1] != ':') {
            SelectorParser p{text, i + 1};
            p.namespaces = namespaces;
            std::string ident;
            if (p.read_identifier(ident) && p.peek() == '(') {
                const std::string lower = ascii_lower(ident);
                if (lower == "is" || lower == "where") {
                    out.append(text.substr(copied, i - copied));
                    out += ':';
                    out += lower;
                    out += '(';
                    ++p.pos; // consume '('
                    std::string item;
                    std::string kept;
                    bool ok = true;
                    for (;;) {
                        bool has_comma = false;
                        if (!p.split_forgiving_item(item, has_comma)) {
                            ok = false;
                            break;
                        }
                        SelectorParser sub{item};
                        sub.depth = ser_depth + 1;
                        sub.namespaces = namespaces;
                        Complex complex;
                        if (sub.parse_complex(complex, false, in_has) && sub.at_end() &&
                            !SelectorParser::any_pseudo_element(complex)) {
                            std::string serialized =
                                serialize_selector_text_impl(item, namespaces, in_has, ser_depth + 1);
                            std::string canonical = canonicalize_complex_selector(serialized);
                            if (!canonical.empty()) {
                                if (!kept.empty()) kept += ", ";
                                kept += canonical;
                            }
                        }
                        if (!has_comma) break;
                    }
                    if (!ok) {
                        return std::string(text);
                    }
                    out += kept;
                    out += ')';
                    copied = p.pos;
                    i = copied;
                    continue;
                }
                if (lower == "has") {
                    const std::size_t close_pos = find_matching_paren(text, p.pos);
                    if (close_pos != std::string_view::npos) {
                        out.append(text.substr(copied, p.pos + 1 - copied));
                        out += serialize_selector_text_impl(text.substr(p.pos + 1, close_pos - (p.pos + 1)),
                                                            namespaces, true, ser_depth + 1);
                        out += ')';
                        copied = close_pos + 1;
                        i = copied;
                        continue;
                    }
                }
            }
        }
        if (text[i] != '[') { ++i; continue; }

        SelectorParser p{text, i + 1};
        p.skip_space();
        std::size_t name_start = p.pos;
        std::string name;
        if (p.peek() == '*' && p.peek(1) == '|') {
            p.pos += 2;
            if (!p.read_identifier(name)) { ++i; continue; }
        } else if (p.peek() == '|' && p.peek(1) != '=') {
            ++p.pos;
            // CSSOM serializes an explicitly empty namespace prefix like an
            // unprefixed no-namespace attribute name.
            name_start = p.pos;
            if (!p.read_identifier(name)) { ++i; continue; }
        } else {
            if (!p.read_identifier(name)) { ++i; continue; }
            if (p.peek() == '|' && p.peek(1) != '=') {
                ++p.pos;
                name.clear();
                if (!p.read_identifier(name)) { ++i; continue; }
            }
        }
        const std::size_t name_end = p.pos;
        p.skip_space();
        if (p.peek() == ']') {
            // A presence test has no matcher or value: `[ data-x ]` is `[data-x]`.
            out.append(text.substr(copied, i - copied));
            out += '[';
            out.append(text.substr(name_start, name_end - name_start));
            out += ']';
            copied = p.pos + 1;
            i = copied;
            continue;
        }
        const std::size_t matcher_start = p.pos;
        if (p.peek() == '=') ++p.pos;
        else if ((p.peek() == '~' || p.peek() == '|' || p.peek() == '^' ||
                  p.peek() == '$' || p.peek() == '*') && p.peek(1) == '=') p.pos += 2;
        else { ++i; continue; }
        const std::size_t matcher_end = p.pos;
        p.skip_space();
        std::string value;
        bool ok = (p.peek() == '"' || p.peek() == '\'') ? p.read_string(value) : p.read_identifier(value);
        if (!ok) { ++i; continue; }
        p.skip_space();
        char flag = 0;
        if ((p.peek() | 0x20) == 'i' || (p.peek() | 0x20) == 's') {
            flag = static_cast<char>(p.peek() | 0x20);
            ++p.pos;
            p.skip_space();
        }
        if (p.peek() != ']') { ++i; continue; }

        // CSSOM serialises the parsed selector, not the characters written:
        // no space inside the brackets, the name and the matcher as written,
        // the value as a quoted string, and a flag after one space.
        out.append(text.substr(copied, i - copied));
        out += '[';
        out.append(text.substr(name_start, name_end - name_start));
        out.append(text.substr(matcher_start, matcher_end - matcher_start));
        out += '"';
        static const char hex[] = "0123456789abcdef";
        for (unsigned char c : value) {
            if (c == 0) out += "\xef\xbf\xbd";
            else if (c < 0x20 || c == 0x7f) {
                out += '\\';
                if (c >= 16) out += hex[c >> 4];
                out += hex[c & 15];
                out += ' ';
            } else {
                if (c == '"' || c == '\\') out += '\\';
                out += static_cast<char>(c);
            }
        }
        out += '"';
        if (flag) { out += ' '; out += flag; }
        out += ']';
        copied = p.pos + 1;
        i = copied;
    }
    out.append(text.substr(copied));
    return out;
}

} // namespace

// Serialize recognized attribute values and forgiving `:is()` / `:where()`
// selector lists after CSS Syntax preprocessing. The selector stored for
// matching remains unchanged; the parser independently applies the same pass.
std::string serialize_selector_attribute_values(std::string_view text,
                                              const SelectorNamespaces* namespaces) {
    const std::string preprocessed = preprocess_selector_text(text);
    if (preprocessed.find("/*") != std::string::npos) {
        SelectorList parsed;
        if (!SelectorList::parse(preprocessed, parsed, namespaces)) return preprocessed;
    }
    return serialize_selector_text_impl(preprocessed, namespaces, false);
}

// ---------------------------------------------------------------------------
// Matching
// ---------------------------------------------------------------------------

namespace {

const Element* parent_element(const Node& node) {
    auto parent = node.parent();
    return parent && parent->is_element() ? static_cast<const Element*>(parent.get()) : nullptr;
}

// The parent in the flat tree: over a shadow boundary upward, where the
// parent node is a shadow root, to its host (CSS Scoping 1 §3.2's
// `:host-context` walks the flat chain — the nested host of the watch's
// probe answers through the outer host's light ancestors).
const Element* flat_parent_element(const Node& node, std::shared_ptr<Node>& keep) {
    keep = node.parent();
    if (!keep) return nullptr;
    if (const auto* shadow = dynamic_cast<const ShadowRoot*>(keep.get())) {
        auto host = shadow->host();
        if (!host) return nullptr;
        keep = host;
    }
    return keep->is_element() ? static_cast<const Element*>(keep.get()) : nullptr;
}

// The `:host-context(S)` answer for the host `element`: S asked of the host
// itself and of every flat ancestor, stopping at the document.
bool host_context_list_matches(const SelectorList& list, const Element& element) {
    if (list.matches(element)) return true;
    std::shared_ptr<Node> keep;
    for (const Element* at = flat_parent_element(element, keep); at; at = flat_parent_element(*at, keep)) {
        if (list.matches(*at)) return true;
    }
    return false;
}

// The shadow host of the tree `element` belongs to: the host of the shadow
// root at the top of its parent chain, or null when the chain ends at a
// document. This is the tree context `:host` is judged in (CSS Scoping 1
// §4) — the subject's own tree for `matches()`, the queried root's tree for
// a query, the tree a cascade rule of a shadow tree is matched against.
} // namespace

const Element* tree_host_of(const Element& element) {
    const Node* at = &element;
    std::shared_ptr<Node> hold;
    while (auto parent = at->parent()) {
        hold = parent;
        at = hold.get();
    }
    if (const auto* shadow = dynamic_cast<const ShadowRoot*>(at)) return shadow->host().get();
    return nullptr;
}

namespace {

// The element children of `node`'s parent, or an empty list for a node
// without one.
const std::vector<std::shared_ptr<Node>>& siblings_of(const Node& node, std::shared_ptr<Node>& keep) {
    static const std::vector<std::shared_ptr<Node>> none;
    keep = node.parent();
    return keep ? keep->children() : none;
}

const Element* previous_element(const Element& element) {
    std::shared_ptr<Node> keep;
    const auto& siblings = siblings_of(element, keep);
    const Element* previous = nullptr;
    for (const auto& sibling : siblings) {
        if (sibling.get() == &element) return previous;
        if (sibling->is_element()) previous = static_cast<const Element*>(sibling.get());
    }
    return nullptr;
}

// Names in a selector are matched without regard to case for an HTML element
// in an HTML document, and exactly for everything else: an element of SVG,
// and every element of an XML document. (Asked only when the selector has a
// capital letter in the name; otherwise both ways are the same comparison.)
// The gate itself is `element_in_html_document`, which the attribute-value
// rule below asks too — one definition of "HTML element in an HTML document".
bool names_ignore_case(const Element& element) {
    return element_in_html_document(element);
}

bool match_attribute_value(const AttributePart& part, const std::string& found, bool fold);

bool match_attribute(const Element& element, const AttributePart& part) {
    const bool same = part.name == part.name_lower;
    const std::string& wanted = same || !names_ignore_case(element) ? part.name : part.name_lower;
    // Phase 735: the value's case folds on its own rule, not only on the `i`
    // flag — HTML 4.16.2 folds the values of its own list of names, and the
    // `s` flag folds none of them. The rule is asked once, here.
    const bool fold = attribute_value_folds(element, part.name_lower, part.ignore_case, part.case_sensitive);
    if (part.namespace_form == AttributeNamespaceForm::any) {
        // Any attribute with this local name: what is after the prefix when
        // the attribute has a namespace, and the whole name when it has none.
        for (const auto& attribute : element.attributes()) {
            const bool same_name = attribute.has_namespace() ? attribute.local_name() == wanted
                                                             : attribute.name == wanted;
            // An attribute with a namespace is compared as written (HTML
            // 4.16.2): the folding is for the plain names of the list.
            if (same_name && match_attribute_value(part, attribute.value, !attribute.has_namespace() && fold)) return true;
        }
        return false;
    }
    if (!part.namespace_uri.empty()) {
        for (const auto& attribute : element.attributes()) {
            if (attribute.namespace_uri() == part.namespace_uri && attribute.local_name() == wanted) {
                return match_attribute_value(part, attribute.value, false);
            }
        }
        return false;
    }
    const std::string* found = element.attribute(wanted);
    if (!found || !element.attribute_namespace(wanted).empty()) return false;
    return match_attribute_value(part, *found, fold);
}

bool match_attribute_value(const AttributePart& part, const std::string& found, bool fold) {
    if (part.op == 0) return true;
    std::string value = found;
    std::string wanted = part.value;
    if (fold) {
        value = ascii_lower(value);
        wanted = ascii_lower(wanted);
    }
    switch (part.op) {
        case '=': return value == wanted;
        case '~': {
            if (wanted.empty() || wanted.find_first_of(" \t\n\r\f") != std::string::npos) return false;
            std::size_t i = 0;
            while (i < value.size()) {
                while (i < value.size() && is_space(value[i])) ++i;
                std::size_t start = i;
                while (i < value.size() && !is_space(value[i])) ++i;
                if (i > start && value.compare(start, i - start, wanted) == 0) return true;
            }
            return false;
        }
        case '|': return value == wanted || (value.size() > wanted.size() && value.compare(0, wanted.size(), wanted) == 0 &&
                                              value[wanted.size()] == '-');
        case '^': return !wanted.empty() && value.compare(0, wanted.size(), wanted) == 0;
        case '$': return !wanted.empty() && value.size() >= wanted.size() &&
                         value.compare(value.size() - wanted.size(), wanted.size(), wanted) == 0;
        case '*': return !wanted.empty() && value.find(wanted) != std::string::npos;
        default: return false;
    }
}

bool nth_matches(int a, int b, int index) {
    // index = a*n + b for some n >= 0
    const int diff = index - b;
    if (a == 0) return diff == 0;
    return diff % a == 0 && diff / a >= 0;
}

} // namespace

// ---------------------------------------------------------------------------
// The two rules the cascade's matcher shares with this file (Phase 735). Each
// of the two gaps Phase 733's differential recorded was missing from both
// matchers in the same way; the rule now lives here once, and the cascade
// asks it instead of carrying a second copy that can drift.
// ---------------------------------------------------------------------------

bool element_in_html_document(const Element& element) {
    if (element.is_foreign()) return false;
    auto owner = element.owner_document();
    return !owner || owner->is_html_document();
}

bool html_attribute_value_ignore_case(std::string_view name_lower) {
    // HTML 4.16.2, "Case-sensitivity of selectors": the list is the attribute
    // names whose *values* are matched ASCII case-insensitively on an HTML
    // element in an HTML document, whatever the element and whatever meaning
    // the attribute has there — `[bgcolor="#ffffff"]` matches `#FFFFFF` "even
    // if bgcolor has no effect for a given element (e.g. div)". `data-kind`,
    // `title`, `role` and every name not here are compared as written, which
    // is what the differential measured: the references fold this list and
    // nothing else, and this engine folded nothing.
    static const char* const names[] = {
        "accept", "accept-charset", "align", "alink", "axis",
        "bgcolor", "charset", "checked", "clear", "codetype", "color",
        "compact", "declare", "defer", "dir", "direction", "disabled",
        "enctype", "face", "frame", "hreflang", "http-equiv", "lang",
        "language", "link", "media", "method", "multiple", "nohref",
        "noresize", "noshade", "nowrap", "readonly", "rel", "rev",
        "rules", "scope", "scrolling", "selected", "shape",
        "target", "text", "type", "valign", "valuetype", "vlink",
    };
    for (const char* name : names) {
        if (name_lower == name) return true;
    }
    return false;
}

bool attribute_value_folds(const Element& element, std::string_view name_lower,
                           bool ignore_case, bool case_sensitive) {
    if (ignore_case) return true;         // the `i` flag folds every attribute
    if (case_sensitive) return false;     // the `s` flag folds none of them
    return element_in_html_document(element) && html_attribute_value_ignore_case(name_lower);
}

bool element_language(const Element& element, std::string& lang_out) {
    // The document language says which attribute carries the language: HTML,
    // `lang`; an XML document, `xml:lang` (Selectors 4, "The Language
    // Pseudo-class"). Measured, Phase 735: Chrome 158 ignores `xml:lang` in
    // an HTML document — an element carrying `xml:lang="en"` does not match
    // `:lang(en)` there — and nwsapi reads `lang` alone, so an HTML document
    // reads `lang` alone here too.
    auto owner = element.owner_document();
    const std::string attribute = !owner || owner->is_html_document() ? "lang" : "xml:lang";
    // The nearest language: the walk goes up through the ancestors, so a
    // language declared on `<html>` or on any wrapper is inherited the way
    // the page means it, and it stops at the first element carrying the
    // attribute. An empty value there is no language and is not inherited
    // past — measured: a `lang=""` element does not match `:lang(en)` under a
    // `lang="en"` parent, in Chrome (Phase 735).
    for (const Element* e = &element; e; e = parent_element(*e)) {
        const std::string* lang = e->attribute(attribute);
        if (!lang) continue;
        if (lang->empty()) return false;
        lang_out = ascii_lower(*lang);
        return true;
    }
    return false;
}

bool language_range_matches(std::string_view range_lower, std::string_view lang_lower) {
    // Neither a range nor a language that is not well-formed matches anything
    // (Selectors 4; measured against Chrome 158, Phase 735).
    if (!well_formed_language_tag(range_lower) || !well_formed_language_tag(lang_lower)) return false;
    if (range_lower == lang_lower) return true;
    // The rule both references give: the range is the language up to a subtag
    // boundary, so `en` matches `en-gb` and `en-us` but not `enc-bc`.
    return lang_lower.size() > range_lower.size() &&
           lang_lower.compare(0, range_lower.size(), range_lower) == 0 &&
           lang_lower[range_lower.size()] == '-';
}

struct SelectorMatcher {
    const Node* scope;
    /// The shadow host of the tree the match is rooted in, when there is
    /// one: the tree of the element `matches()` is asked of, of the root a
    /// query walks, or of the element a cascade rule of a shadow tree is
    /// matched against. `:host` matches that host and nothing else — a
    /// `:host` of a document's sheet styles nothing, and `matches(':host')`
    /// on the host from the document is false because the host's tree there
    /// is the document's, which has no host (CSS Scoping 1 §4).
    const Element* tree_host{nullptr};

    /// Whether the compound may be about the host at all, and answers it:
    /// the judgment #1018 made for a rule that ends at the host
    /// (`SelectorList::host_question_compound` — every part of the compound
    /// is a `:host`-family part or an `:is`/`:where`/`:not` judged branch by
    /// branch the same way, and at least one family part answers
    /// `element`). The browser refuses the compound outright otherwise — a
    /// class, an id, an attribute, a type, a `*`, any other pseudo-class
    /// beside `:host` (`:host.c`, `*:host`, `x-a:host` style nothing) — so
    /// nothing may cross the shadow boundary for it either.
    static bool compound_answers_host(const Compound& compound, const Element& element) {
        bool names = false;
        return SelectorList::host_question_compound(compound, element, names) == 2 && names;
    }

    // Whether a `:host`-family part (`:host`, `:host-context`) stands anywhere in
    // the list or in an argument of any of its pseudo-classes. Only such a part asks the matcher
    // about the host (`compound_answers_host`), so a list without one answers
    // the same with no host, and need not walk the element's tree for one.
    static bool list_may_name_host(const SelectorList& list) {
        for (const auto& complex : list.m_selectors) {
            for (const auto& compound : complex.compounds) {
                for (const auto& pseudo : compound.pseudos) {
                    if (pseudo.kind == Pseudo::Host || pseudo.kind == Pseudo::HostContext) return true;
                    if (pseudo.list && list_may_name_host(*pseudo.list)) return true;
                }
            }
        }
        return false;
    }

    bool match_list(const SelectorList& list, const Element& element) const {
        for (const auto& complex : list.m_selectors) {
            if (match_complex(complex, complex.compounds.size() - 1, element, nullptr)) return true;
        }
        return false;
    }

    // Does `element` match compounds[0..index], `element` being the subject
    // of compounds[index]? `anchor` is the element a :has() is asked about.
    bool match_complex(const Complex& complex, std::size_t index, const Element& element, const Element* anchor,
                       bool subject_is_pseudo_element = false, bool crossed = false) const {
        // Walks left through the combinators. Descendant and later-sibling
        // combinators need a choice of ancestor or sibling; each choice is
        // tried by a recursive call whose depth is the number of compounds in
        // the selector, never the depth of the tree.
        //
        // `subject_is_pseudo_element` is the pseudo-element cascade's
        // question: the subject compound names a pseudo-element, which is
        // not an element and so is not matched here. Every other compound is
        // matched as it stands.
        const bool skip = subject_is_pseudo_element && index + 1 == complex.compounds.size();
        if (!match_compound(complex.compounds[index], element, skip)) return false;
        // Once the walk has crossed, it stands on the host, and the host is
        // the ceiling: nothing left of the `:host` compound is a candidate —
        // the host's own ancestors belong to the tree the rule never left
        // (the browser answers `body :host .inner` nothing).
        if (crossed && &element == tree_host && index > 0) return false;
        if (index == 0) {
            if (!anchor) return true;
            std::shared_ptr<Node> hold_anchor;
            switch (complex.leading) {
                case '>': {
                    std::shared_ptr<Node> hold;
                    return flat_parent_element(element, hold) == anchor;
                }
                case '+': return previous_element(element) == anchor;
                case '~':
                    for (const Element* e = previous_element(element); e; e = previous_element(*e)) {
                        if (e == anchor) return true;
                    }
                    return false;
                default:
                    for (const Element* e = flat_parent_element(element, hold_anchor); e;
                         e = flat_parent_element(*e, hold_anchor)) {
                        if (e == anchor) return true;
                    }
                    return false;
            }
        }
        switch (complex.combinators[index - 1]) {
            case '>': {
                // The parent, over the shadow boundary only for a compound
                // that names `:host` — and the host reached that way is the
                // ceiling: nothing above it is a candidate, here or in the
                // browser (`body :host b` matches nothing in either).
                const Element* parent = parent_element(element);
                bool over = false;
                if (!parent && !crossed && tree_host && compound_answers_host(complex.compounds[index - 1], *tree_host)) {
                    auto held = element.parent();
                    const auto* shadow = held ? dynamic_cast<const ShadowRoot*>(held.get()) : nullptr;
                    if (shadow && shadow->host().get() == tree_host) {
                        parent = tree_host;
                        over = true;
                    }
                }
                return parent && match_complex(complex, index - 1, *parent, anchor, subject_is_pseudo_element, over);
            }
            case '+': {
                const Element* previous = previous_element(element);
                return previous && match_complex(complex, index - 1, *previous, anchor);
            }
            case '~': {
                std::shared_ptr<Node> keep;
                for (const auto& sibling : siblings_of(element, keep)) {
                    if (sibling.get() == &element) break;
                    if (sibling->is_element() &&
                        match_complex(complex, index - 1, static_cast<const Element&>(*sibling), anchor,
                                      subject_is_pseudo_element)) return true;
                }
                return false;
            }
            default: {
                std::shared_ptr<Node> keep = element.parent();
                while (keep && keep->is_element()) {
                    if (match_complex(complex, index - 1, static_cast<const Element&>(*keep), anchor,
                                      subject_is_pseudo_element)) return true;
                    keep = keep->parent();
                }
                // The walk has reached the top of the element's tree. The
                // host is the last candidate a descendant walk has, and only
                // a compound that names `:host` crosses to it (`x-a .inner`
                // styles nothing from inside the tree); past the crossing the
                // host is the ceiling, so the leftward walk ends here.
                if (!crossed && keep && tree_host && compound_answers_host(complex.compounds[index - 1], *tree_host)) {
                    const auto* shadow = dynamic_cast<const ShadowRoot*>(keep.get());
                    if (shadow && shadow->host().get() == tree_host) {
                        return match_complex(complex, index - 1, *tree_host, anchor, subject_is_pseudo_element, true);
                    }
                }
                return false;
            }
        }
    }

    bool match_compound(const Compound& compound, const Element& element, bool skip_pseudo_element = false) const {
        if (compound.ns_form == NamespaceForm::uri &&
            element_namespace_uri(element) != compound.namespace_uri) {
            return false;
        }
        if (!compound.any_type) {
            const bool same = compound.type == compound.type_lower;
            if (element.tag_name() != (same || !names_ignore_case(element) ? compound.type : compound.type_lower)) {
                return false;
            }
        }
        for (const auto& id : compound.ids) {
            const std::string* value = element.attribute("id");
            if (!value || *value != id) return false;
        }
        for (const auto& name : compound.classes) {
            if (!element.has_class(name)) return false;
        }
        for (const auto& part : compound.attributes) {
            if (!match_attribute(element, part)) return false;
        }
        for (std::size_t i = 0; i < compound.pseudos.size(); ++i) {
            if (skip_pseudo_element && static_cast<int>(i) == compound.pseudo_element_index) continue;
            const bool beside_host_part = std::any_of(
                compound.pseudos.begin(), compound.pseudos.end(),
                [](const PseudoPart& p) {
                    return p.kind == Pseudo::Host || p.kind == Pseudo::HostContext;
                });
            if (!match_pseudo(compound.pseudos[i], element, beside_host_part)) return false;
        }
        return true;
    }

    // The 1-based position of `element` among its siblings, counted from the
    // front or the back, among all element siblings, those of its type, or
    // those matching `of`. 0 when it has no parent.
    int position(const Element& element, bool from_end, bool same_type, const SelectorList* of) const {
        std::shared_ptr<Node> keep;
        const auto& siblings = siblings_of(element, keep);
        if (siblings.empty()) return 1;         // a root: the only one of its kind
        int before = 0, total = 0, mine = 0;
        for (const auto& sibling : siblings) {
            if (!sibling->is_element()) continue;
            const auto& other = static_cast<const Element&>(*sibling);
            if (same_type && (other.tag_name() != element.tag_name() ||
                              other.element_namespace() != element.element_namespace())) continue;
            if (of && !match_list(*of, other)) continue;
            ++total;
            if (&other == &element) mine = total;
        }
        if (mine == 0) return 0;
        before = mine;
        return from_end ? total - before + 1 : before;
    }

    bool match_pseudo(const PseudoPart& part, const Element& element,
                      bool beside_host_part = false) const {
        switch (part.kind) {
            case Pseudo::FirstChild: return position(element, false, false, nullptr) == 1;
            case Pseudo::LastChild: return position(element, true, false, nullptr) == 1;
            case Pseudo::OnlyChild:
                return position(element, false, false, nullptr) == 1 && position(element, true, false, nullptr) == 1;
            case Pseudo::FirstOfType: return position(element, false, true, nullptr) == 1;
            case Pseudo::LastOfType: return position(element, true, true, nullptr) == 1;
            case Pseudo::OnlyOfType:
                return position(element, false, true, nullptr) == 1 && position(element, true, true, nullptr) == 1;
            case Pseudo::NthChild:
            case Pseudo::NthLastChild: {
                const int index = position(element, part.kind == Pseudo::NthLastChild, false, part.list.get());
                return index > 0 && nth_matches(part.a, part.b, index);
            }
            case Pseudo::NthOfType:
            case Pseudo::NthLastOfType: {
                const int index = position(element, part.kind == Pseudo::NthLastOfType, true, nullptr);
                return index > 0 && nth_matches(part.a, part.b, index);
            }
            case Pseudo::Not: return !match_list(*part.list, element);
            case Pseudo::Is: {
                // `:is(.a)` with one plain compound is that compound: the walk
                // of match_list and match_complex, with no combinator and no
                // anchor, does nothing but match it. Taking it directly saves
                // the calls, and the answer is the same.
                const SelectorList& list = *part.list;
                if (list.m_selectors.size() == 1 && list.m_selectors[0].compounds.size() == 1 &&
                    list.m_selectors[0].compounds[0].pseudo_element.empty()) {
                    return match_compound(list.m_selectors[0].compounds[0], element);
                }
                return match_list(list, element);
            }
            case Pseudo::Has:
                // A `:has()` on the tree host asks the shadow tree only
                // where it stands bare beside a top-level `:host` or
                // `:host-context` part of its compound (the watch's probe:
                // the host's light children name nothing there). A `:has()`
                // inside an `:is()`/`:where()`/`:not()`, or beside a host
                // named through an `:is()` — any compound without a
                // top-level host part of its own — is asked of the host's
                // own light context like any other element's, where the
                // tree's `.inner` is not (the landing watch's send-back:
                // `:host:is(:has(.inner))` styles nothing and
                // `:host:not(:has(.inner))` styles the host).
                if (tree_host && &element == tree_host && beside_host_part) {
                    const auto shadow = element.shadow_root();
                    if (shadow && match_has(*part.list, element, shadow.get())) return true;
                    return false;
                }
                return match_has(*part.list, element);
            case Pseudo::Empty:
                for (const auto& child : element.children()) {
                    if (child->is_element()) return false;
                    if (child->is_text() && !child->text_content().empty()) return false;
                }
                return true;
            case Pseudo::Root: {
                auto parent = element.parent();
                return parent && parent->is_document();
            }
            case Pseudo::Scope:
                if (scope && scope->is_element()) return scope == &element;
                {
                    // A document or a fragment as scope, or none: the root element.
                    auto parent = element.parent();
                    return parent && parent->is_document();
                }
            case Pseudo::Checked: return forms::matches_checked(element);
            case Pseudo::Disabled: return forms::is_disabled(element);
            case Pseudo::Enabled: return forms::can_be_disabled(element) && !forms::is_disabled(element);
            case Pseudo::Required: return forms::is_required(element);
            case Pseudo::Optional: return forms::can_be_required(element) && !forms::is_required(element);
            case Pseudo::ReadWrite: return forms::is_read_write(element);
            case Pseudo::ReadOnly: return !forms::is_read_write(element);
            case Pseudo::PlaceholderShown: return forms::placeholder_shown(element);
            case Pseudo::Valid: return forms::validity_for_selector(element) == 1;
            case Pseudo::Invalid: return forms::validity_for_selector(element) == 2;
            case Pseudo::Link:
                if (element.element_namespace() == ElementNamespace::HTML) {
                    return (element.tag_name() == "a" || element.tag_name() == "area") &&
                           element.find_attribute_ns("", "href") != nullptr;
                }
                if (element.element_namespace() == ElementNamespace::SVG) {
                    return element.tag_name() == "a" &&
                           (element.find_attribute_ns("", "href") != nullptr ||
                            element.find_attribute_ns("http://www.w3.org/1999/xlink", "href") != nullptr);
                }
                return false;
            case Pseudo::Hover: return element.is_hovered();
            case Pseudo::Active: return element.is_active();
            case Pseudo::Focus: {
                auto document = element.owner_document();
                return document ? document->focused_element().get() == &element : element.is_focused();
            }
            case Pseudo::FocusWithin: {
                auto document = element.owner_document();
                if (!document) return false;
                std::shared_ptr<Node> at = document->focused_element();
                while (at) {
                    if (at.get() == &element) return true;
                    at = at->parent();
                }
                return false;
            }
            case Pseudo::Target: {
                auto document = element.owner_document();
                if (!document) return false;
                const std::string& url = document->url();
                auto hash = url.find('#');
                if (hash == std::string::npos || hash + 1 >= url.size()) return false;
                const std::string* id = element.attribute("id");
                return id && *id == url.substr(hash + 1);
            }
            case Pseudo::Defined: return element.is_defined();
            case Pseudo::Modal: {
                // HTML: an element matches `:modal` while it is the document's
                // top-layer modal dialog. `showModal()` records it; `close()`
                // clears it, so nothing here caches the answer.
                auto document = element.owner_document();
                return document && document->modal_dialog().get() == &element;
            }
            case Pseudo::Open:
                return !element.is_foreign() &&
                       (element.tag_name() == "details" || element.tag_name() == "dialog") &&
                       element.find_attribute_ns("", "open") != nullptr;
            case Pseudo::PopoverOpen: return element.popover_open();
            case Pseudo::Playing:
                return !element.is_foreign() &&
                       (element.tag_name() == "video" || element.tag_name() == "audio") &&
                       !element.is_media_paused();
            case Pseudo::Paused:
                return !element.is_foreign() &&
                       (element.tag_name() == "video" || element.tag_name() == "audio") &&
                       element.is_media_paused();
            case Pseudo::Muted:
                return !element.is_foreign() &&
                       (element.tag_name() == "video" || element.tag_name() == "audio") &&
                       element.is_media_muted();
            case Pseudo::Lang: {
                // Selectors 4: the element's content language — the nearest
                // `lang` (an HTML document) or `xml:lang` (an XML document) on
                // the element or an ancestor — against the range of the
                // argument. An element in no language matches nothing.
                std::string lang;
                if (!element_language(element, lang)) return false;
                return language_range_matches(part.lang_range, lang);
            }
            case Pseudo::Host:
                // The host of the tree context — and the argument, when
                // there is one, is the element's own features: `:host(.a)`
                // in a tree rule is judged against the host's classes, so a
                // tree rule that names it stops matching when the class
                // goes (CSS Scoping 1 §3.2).
                if (!tree_host || &element != tree_host) return false;
                return !part.list || part.list->matches(element);
            case Pseudo::HostContext:
                // The host question about the flat tree: only the tree host
                // answers it, and the argument is asked of the host itself
                // and of its flat ancestors (see the parser's note).
                if (!tree_host || &element != tree_host) return false;
                return part.list && host_context_list_matches(*part.list, element);
            case Pseudo::Never: return false;
        }
        return false;
    }

    bool match_has(const SelectorList& list, const Element& element,
                   const Node* subtree = nullptr) const {
        for (const auto& complex : list.m_selectors) {
            const std::size_t last = complex.compounds.size() - 1;
            bool found = false;
            auto try_subtree = [&](const Node& root, bool include_root) {
                if (include_root && root.is_element() &&
                    match_complex(complex, last, static_cast<const Element&>(root), &element)) {
                    found = true;
                    return;
                }
                for_each_descendant(root, [&](Node& node) {
                    if (node.is_element() && match_complex(complex, last, static_cast<const Element&>(node), &element)) {
                        found = true;
                        return false;
                    }
                    return true;
                });
            };
            if (complex.leading == '+' || complex.leading == '~') {
                if (subtree) {
                    // The relative selector is asked of the shadow tree
                    // only, and the host it anchors has no sibling inside
                    // it: a sibling step names no candidate there (the
                    // landing watch's send-back: `:host:has(+ .next)`
                    // styles nothing where `.next` is a light sibling).
                    continue;
                }
                std::shared_ptr<Node> keep;
                bool after = false;
                for (const auto& sibling : siblings_of(element, keep)) {
                    if (sibling.get() == &element) { after = true; continue; }
                    if (after) try_subtree(*sibling, true);
                    if (found) break;
                }
            } else if (subtree) {
                // The candidates are another tree's elements — a host
                // question's `:has()` is asked of the shadow tree whose
                // host the compound names, never of the host's light
                // children (the watch's probe: `:host:has(.inner)` styles,
                // `:host:has(i)` with a light `i` styles nothing).
                try_subtree(*subtree, false);
            } else {
                try_subtree(element, false);
            }
            if (found) return true;
        }
        return false;
    }
};

bool SelectorList::matches(const Element& element, const Node* scope, const Element* tree_host,
                           bool tree_host_known) const {
    if (tree_host_known) return SelectorMatcher{scope, tree_host}.match_list(*this, element);
    // A list that names no host never reads the host, so the walk to the
    // root is not made: `:is(.a)` inside a compound is matched once per
    // ancestor, and the walk was the cost of each of those matches.
    if (!SelectorMatcher::list_may_name_host(*this)) return SelectorMatcher{scope, nullptr}.match_list(*this, element);
    return SelectorMatcher{scope, tree_host_of(element)}.match_list(*this, element);
}

// Specificity (Selectors 4, section 17). :is(), :not() and :has() count as
// the most specific selector in their argument, whichever one matched;
// :where() as nothing; `:nth-child(n of S)` as a pseudo-class plus S.
struct SelectorSpecificity {
    static long of_list(const SelectorList& list) {
        long most = 0;
        for (const auto& complex : list.m_selectors) most = std::max(most, of_complex(complex));
        return most;
    }
    static long of_complex(const Complex& complex) {
        long ids = 0, classes = 0, types = 0;
        for (const auto& compound : complex.compounds) {
            ids += static_cast<long>(compound.ids.size());
            classes += static_cast<long>(compound.classes.size() + compound.attributes.size());
            if (!compound.any_type) ++types;
            // Selectors 4 §17: a pseudo-element counts as a type selector.
            if (!compound.pseudo_element.empty()) ++types;
            for (std::size_t i = 0; i < compound.pseudos.size(); ++i) {
                if (static_cast<int>(i) == compound.pseudo_element_index) continue;
                const auto& pseudo = compound.pseudos[i];
                long inner = 0;
                if (pseudo.list && !pseudo.no_specificity) inner = of_list(*pseudo.list);
                const bool only_its_argument =
                    pseudo.kind == Pseudo::Is || pseudo.kind == Pseudo::Not || pseudo.kind == Pseudo::Has;
                if (!only_its_argument) ++classes;
                ids += inner / 1000000;
                classes += inner / 1000 % 1000;
                types += inner % 1000;
            }
        }
        return std::min(ids, 999L) * 1000000 + std::min(classes, 999L) * 1000 + std::min(types, 999L);
    }
};

long SelectorList::matching_specificity(const Element& element, const Node* scope, const Element* tree_host,
                                        bool tree_host_known) const {
    SelectorMatcher matcher{scope, tree_host_known ? tree_host : tree_host_of(element)};
    long most = -1;
    for (const auto& complex : m_selectors) {
        if (!matcher.match_complex(complex, complex.compounds.size() - 1, element, nullptr)) continue;
        most = std::max(most, SelectorSpecificity::of_complex(complex));
    }
    return most;
}

// The host-context judgment of one compound (CSS Scoping 1 §3.2, as the
// browser answers it — the watch's third take, 10 December, asked for the
// rule and not the list): a compound can be about the host only through
// `:host`-family parts and through an `:is()`, `:where()` or `:not()` whose
// qualifying branches are judged the same way, branch by branch. A type, a
// universal (`*` is a part of the compound like any other), a class, an id,
// an attribute, any other pseudo-class and any pseudo-element is not a
// question about the host — the host has no features in its own tree for it
// to ask — and neither is a `:has()`. Returns 0 when the compound is not a
// question, 1 when it is and answers no, 2 when it is and answers yes; a
// compound answers yes only when every part of it does, and `names` is true
// when a `:host`-family part anywhere under it has its own argument match
// the element's own features.
/// Whether a `:host`-family part stands anywhere under the list — the
/// question the default-namespace refusal asks of a functional argument.
bool list_names_host(const SelectorList& list) {
    for (const auto& complex : list.m_selectors) {
        for (const auto& compound : complex.compounds) {
            for (const auto& pseudo : compound.pseudos) {
                if (pseudo.kind == selector_detail::Pseudo::Host) return true;
                if ((pseudo.kind == selector_detail::Pseudo::Is ||
                     pseudo.kind == selector_detail::Pseudo::Not) &&
                    pseudo.list && list_names_host(*pseudo.list)) {
                    return true;
                }
            }
        }
    }
    return false;
}

int SelectorList::host_question_compound(const selector_detail::Compound& compound,
                                         const Element& element, bool& names) {
    if (!compound.pseudo_element.empty()) return 0;
    if (!compound.any_type || !compound.ids.empty() ||
        !compound.classes.empty() || !compound.attributes.empty()) {
        return 0;
    }
    // A universal type beside the host parts: the browser refuses it beside
    // a bare `:host` family (`*:host`, `*:host(.c)`, `*:host:not(.z)` — the
    // watch's seventh take) but lets it through beside a wrapper of one —
    // `*:is(:host)`, `*:where(:host)` and `*:not(:not(:host))` style the
    // host and cross, Chromium 158, where the wrapper's branches are judged
    // as usual and a feature branch still refuses the compound
    // (`*:host:not(.z)` through its `.z`). A real type refuses either way.
    if (compound.universal) {
        const bool has_wrapper = std::any_of(compound.pseudos.begin(), compound.pseudos.end(),
                                             [](const PseudoPart& part) {
                                                 return part.kind == Pseudo::Is || part.kind == Pseudo::Not;
                                             });
        if (!has_wrapper) return 0;
    }
    // The sheet's default namespace gates the compound (CSS Namespaces 1
    // §4, as the browser answers it): one written bare — type or no type —
    // is of that namespace, and the host is not of it, so `:is(:host)`
    // under a default svg namespace asks nothing about the host at all.
    // The one exempt is the compound whose own part is `:host` or
    // `:host(...)`: it is not of the sheet's tree, and the browser styles
    // through it under any default namespace (the watch's fourth probe —
    // its `:host` and `:host:host` style where its `:is(:host)` does not).
    if (compound.ns_form == NamespaceForm::uri &&
        element_namespace_uri(element) != compound.namespace_uri &&
        std::none_of(compound.pseudos.begin(), compound.pseudos.end(),
                     [](const PseudoPart& part) { return part.kind == Pseudo::Host; })) {
        return 0;
    }
    int answer = 2;
    for (const auto& pseudo : compound.pseudos) {
        if (pseudo.kind == selector_detail::Pseudo::Host) {
            // The family's argument is judged against the element's own
            // features — the one place the host's classes and type are
            // visible, which is what `:host(.c)` and `:host(x-a)` are for.
            if (pseudo.list && !pseudo.list->matches(element)) {
                answer = 1;
            } else {
                names = true;
            }
        } else if (pseudo.kind == selector_detail::Pseudo::HostContext) {
            // The argument is asked of the host itself and of its flat
            // ancestors (the parser's note — Chromium 158 answers the host
            // its own class and the nested host through the outer chain).
            // The part is a question about the host either way, so a
            // compound that names it crosses with it, and a `:not` of a
            // host-context question answers through it as `:not(:host)`
            // does.
            if (!pseudo.list || !host_context_list_matches(*pseudo.list, element)) {
                answer = 1;
            }
            names = true;
        } else if (pseudo.kind == selector_detail::Pseudo::Has) {
            // A `:has()` beside the host is a question about the tree whose
            // host the compound names: the relative selector is asked with
            // the host as its subject and the shadow tree's elements as the
            // candidates it can name — `:host:has(.inner)` styles the host
            // where `.inner` is of the tree, and `:host:has(i)` with a
            // light child `i` styles nothing (the watch's probe). The part
            // names no host by itself: a bare `:has()` is a tree rule's
            // compound, and the host-rule path and the crossing still want
            // a part that names the host.
            // The shadow tree is asked only where the `:has()` stands bare
            // beside a top-level `:host`/`:host-context` part of this
            // compound; inside a wrapper — or beside a host named through
            // one — the browser asks the host's own light context:
            // `:host:not(:has(.inner))` styles the host while `.inner` is
            // of the tree, and `:host:is(:has(.inner))` styles nothing (the
            // landing watch's send-back).
            const bool beside_host_part = std::any_of(
                compound.pseudos.begin(), compound.pseudos.end(),
                [](const PseudoPart& p) {
                    return p.kind == Pseudo::Host || p.kind == Pseudo::HostContext;
                });
            bool yes = false;
            if (pseudo.list) {
                const auto shadow = element.shadow_root();
                SelectorMatcher matcher{nullptr, &element};
                yes = beside_host_part
                          ? shadow && matcher.match_has(*pseudo.list, element, shadow.get())
                          : matcher.match_has(*pseudo.list, element);
            }
            if (!yes) answer = 1;
        } else if (pseudo.kind == selector_detail::Pseudo::Is ||
                   pseudo.kind == selector_detail::Pseudo::Not) {
            if (!pseudo.list) return 0;
            // A sheet with a default namespace refuses `:host` inside a
            // functional argument — its `:is(:host)` styles nothing even
            // where the host is of the default namespace, the one place the
            // gate would pass it (the watch's fifth page, Chromium 158).
            if (pseudo.list->m_parsed_under_default_namespace &&
                list_names_host(*pseudo.list)) {
                return 0;
            }
            const int branch = host_question(*pseudo.list, element, names);
            if (branch == 0) return 0;
            const bool yes = pseudo.kind == selector_detail::Pseudo::Not ? branch == 1 : branch == 2;
            if (!yes) answer = 1;
            else if (pseudo.kind == selector_detail::Pseudo::Not) {
                // A `:not` that answers yes through a host question names the
                // host by the question's own answer: `:not(:host(.x))` on
                // the host is the host not being of `.x`, and the browser
                // styles the host with it and crosses for it, where
                // `:not(:host)` — the host IS a host, the not unsatisfied —
                // styles nothing (the watch's probe, Chromium 158).
                names = true;
            }
        } else {
            return 0;
        }
    }
    return answer;
}

int SelectorList::host_question(const SelectorList& list, const Element& element, bool& names) {
    // A branch that is not about the host is not itself a question and does
    // not disqualify the list — `:is(:host, .inner)` matches through its
    // `:host` branch, where `:is(:host(.nomatch), .inner)`, with no branch
    // answering yes, answers no — but a list with no question in it is no
    // question, which is what refuses `:is(*)` and, beside a `:host`, a
    // `:not(.z)` whose every branch is a feature question the host cannot
    // be asked.
    int best = 1;
    bool any_question = false;
    for (const auto& complex : list.m_selectors) {
        if (!complex.combinators.empty() || complex.compounds.size() != 1) continue;
        const int one = host_question_compound(complex.compounds[0], element, names);
        if (one == 0) continue;
        any_question = true;
        if (one == 2) best = 2;
    }
    return any_question ? best : 0;
}

long SelectorList::matching_specificity_for_host(const Element& element) const {
    // CSS Scoping 1 §3.2: a `:host` rule of the shadow tree styles the host
    // element. `:host` is the subject of its selector and the grammar gives
    // it no combinators, so the one compound must name the host — the
    // judgment above, with at least one family part answering yes. §3.1:
    // the specificity of `:host()` is that of a pseudo-class plus its
    // argument, which is what the static count of the compound packs — the
    // pseudo-class is one class, the argument is in `PseudoPart::list`.
    long most = -1;
    for (const auto& complex : m_selectors) {
        if (!complex.combinators.empty() || complex.compounds.size() != 1) continue;
        bool names = false;
        if (host_question_compound(complex.compounds[0], element, names) != 2 || !names) continue;
        most = std::max(most, SelectorSpecificity::of_complex(complex));
    }
    return most;
}

long SelectorList::most_specific() const {
    return SelectorSpecificity::of_list(*this);
}

long SelectorList::matching_specificity_for_part(const Element& host, const std::vector<std::string>& part_names,
                                                 const Node* scope, const Element* tree_host,
                                                 bool tree_host_known) const {
    SelectorMatcher matcher{scope, tree_host_known ? tree_host : tree_host_of(host)};
    long most = -1;
    for (const auto& complex : m_selectors) {
        const std::size_t last = complex.compounds.size() - 1;
        const auto& subject = complex.compounds[last];
        if (subject.pseudo_element != "part" || subject.pseudo_element_index < 0) continue;
        const auto& name = subject.pseudos[static_cast<std::size_t>(subject.pseudo_element_index)].part_name;
        if (std::find(part_names.begin(), part_names.end(), name) == part_names.end()) continue;
        if (!matcher.match_complex(complex, last, host, nullptr, /*subject_is_pseudo_element=*/true)) continue;
        most = std::max(most, SelectorSpecificity::of_complex(complex));
    }
    return most;
}

long SelectorList::matching_specificity_for_pseudo(const Element& element, std::string_view pseudo_element,
                                                   const Node* scope, const Element* tree_host,
                                                   bool tree_host_known) const {
    SelectorMatcher matcher{scope, tree_host_known ? tree_host : tree_host_of(element)};
    long most = -1;
    for (const auto& complex : m_selectors) {
        const std::size_t last = complex.compounds.size() - 1;
        if (complex.compounds[last].pseudo_element != pseudo_element) continue;
        if (!matcher.match_complex(complex, last, element, nullptr, /*subject_is_pseudo_element=*/true)) continue;
        most = std::max(most, SelectorSpecificity::of_complex(complex));
    }
    return most;
}

std::vector<std::shared_ptr<Element>> SelectorList::select(const Node& root, bool first_only) const {
    std::vector<std::shared_ptr<Element>> found;
    const Element* tree_host = nullptr;
    if (const auto* shadow = dynamic_cast<const ShadowRoot*>(&root)) tree_host = shadow->host().get();
    SelectorMatcher matcher{&root, tree_host};
    for_each_descendant(root, [&](Node& node) {
        if (!node.is_element()) return true;
        auto& element = static_cast<Element&>(node);
        if (!matcher.match_list(*this, element)) return true;
        found.push_back(std::static_pointer_cast<Element>(element.shared_from_this()));
        return !first_only;
    });
    return found;
}

std::string css_escape_identifier(std::string_view text) {
    std::string out;
    static const char hex[] = "0123456789abcdef";
    for (std::size_t i = 0; i < text.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c == 0) { out += "\xEF\xBF\xBD"; continue; }
        const bool leading_digit = is_digit(static_cast<char>(c)) &&
                                   (i == 0 || (i == 1 && text[0] == '-'));
        if (c < 0x20 || c == 0x7F || leading_digit) {
            out += '\\';
            if (c >= 16) out += hex[c >> 4];
            out += hex[c & 15];
            out += ' ';
        } else if (i == 0 && c == '-' && text.size() == 1) {
            out += "\\-";
        } else if (c >= 0x80 || c == '-' || c == '_' || is_digit(static_cast<char>(c)) ||
                   (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
            out += static_cast<char>(c);
        } else {
            out += '\\';
            out += static_cast<char>(c);
        }
    }
    return out;
}

} // namespace litebird
