#pragma once

#include <cctype>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>

namespace litebird {

// The whitespace set the CSS trim sites already used: std::isspace in the
// process locale (the engine never calls setlocale, so this is the C locale).
// Casting first keeps a byte above 0x7f out of the undefined negative-char
// range. This is deliberately not a change to CSS tokenization: the C set
// includes VT, which the CSS whitespace production does not.
inline bool css_is_space(char c) {
    return std::isspace(static_cast<unsigned char>(c)) != 0;
}

// A view of the text between its outer whitespace runs. Each input character
// is inspected at most once; nothing is copied or shifted.
inline std::string_view css_trim_view(std::string_view text) {
    std::size_t first = 0;
    std::size_t last = text.size();
    while (first < last && css_is_space(text[first])) ++first;
    while (last > first && css_is_space(text[last - 1])) --last;
    return text.substr(first, last - first);
}

// Trim an owned string with at most one shift of the surviving text. Erasing
// the first character in a loop shifted the whole remainder on every space:
// 300,000 leading spaces cost quadratic time before reaching the value.
inline void css_trim(std::string& text) {
    const std::string_view trimmed = css_trim_view(text);
    const std::size_t leading = static_cast<std::size_t>(trimmed.data() - text.data());
    if (leading != 0) text.erase(0, leading);
    text.resize(trimmed.size());
}

// CSS Syntax 3 §4.3.8's escape at `i` -- `text[i]` is the backslash: what it
// denotes is appended to `out`, and `i` is left past it. A newline after the
// backslash denotes nothing (the line continuation of §4.3.4); hex takes up to
// six digits and the one whitespace that may end them; 0 and surrogates are
// U+FFFD, which is §4.3.8's own answer for a code point an escape cannot name.
inline void css_consume_escape(std::string_view text, std::size_t& i, std::string& out) {
    ++i;  // the backslash itself
    if (i >= text.size()) return;
    const auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    if (text[i] == '\n') { ++i; return; }
    if (text[i] == '\r') {
        ++i;
        if (i < text.size() && text[i] == '\n') ++i;
        return;
    }
    if (hex(text[i]) < 0) { out += text[i++]; return; }
    unsigned code = 0;
    int digits = 0;
    while (i < text.size() && digits < 6 && hex(text[i]) >= 0) {
        code = code * 16 + static_cast<unsigned>(hex(text[i]));
        ++i;
        ++digits;
    }
    if (i < text.size() && css_is_space(text[i])) {
        ++i;
        if (i < text.size() && text[i] == '\n') ++i;  // CRLF is one whitespace
    }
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
}

// A trailing priority whose identifier contains an escape. The literal bang
// must be at top level, followed by one identifier token spelling important;
// comments can separate the bang and token but cannot join two identifiers.
// Other priorities retain their existing parsers' behavior.
inline std::size_t css_escaped_important_bang(std::string_view text) {
    const auto space = [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f'; };
    const auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    auto trivia = [&](std::size_t& i) {
        while (i < text.size()) {
            if (space(text[i])) { ++i; continue; }
            if (text[i] == '/' && i + 1 < text.size() && text[i + 1] == '*') {
                const auto end = text.find("*/", i + 2);
                i = end == std::string_view::npos ? text.size() : end + 2;
                continue;
            }
            break;
        }
    };
    std::string blocks;
    char quote = 0;
    bool earlier_bang = false;
    for (std::size_t i = 0; i < text.size();) {
        char c = text[i];
        if (c == '\\') {
            std::string ignored;
            css_consume_escape(text, i, ignored);
            continue;
        }
        if (quote) { if (c == quote) quote = 0; ++i; continue; }
        if (c == '"' || c == '\'') { quote = c; ++i; continue; }
        if (c == '/' && i + 1 < text.size() && text[i + 1] == '*') { trivia(i); continue; }
        if (c == '(' || c == '[' || c == '{') blocks += c == '(' ? ')' : c == '[' ? ']' : '}';
        else if (!blocks.empty() && c == blocks.back()) blocks.pop_back();
        else if (c == '!' && blocks.empty()) {
            const std::size_t bang = i++;
            trivia(i);
            std::string ident;
            bool escaped = false;
            bool valid = true;
            while (i < text.size()) {
                c = text[i];
                if (c == '\\') {
                    escaped = true;
                    ++i;
                    if (i >= text.size() || text[i] == '\n' || text[i] == '\r' || text[i] == '\f') { valid = false; break; }
                    if (hex(text[i]) >= 0) {
                        unsigned code = 0;
                        int digits = 0;
                        while (i < text.size() && digits < 6 && hex(text[i]) >= 0) {
                            code = code * 16 + static_cast<unsigned>(hex(text[i++]));
                            ++digits;
                        }
                        if (i < text.size() && space(text[i])) {
                            const bool cr = text[i++] == '\r';
                            if (cr && i < text.size() && text[i] == '\n') ++i;
                        }
                        if (code > 0x7f) { valid = false; break; }
                        ident += static_cast<char>(code);
                    } else ident += text[i++];
                } else if (std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' ||
                           static_cast<unsigned char>(c) >= 0x80) {
                    ident += c; ++i;
                } else break;
            }
            trivia(i);
            for (char& ch : ident) if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
            if (!earlier_bang && valid && escaped && ident == "important" && i == text.size()) return bang;
            earlier_bang = true;
            continue;
        }
        ++i;
    }
    return std::string_view::npos;
}

inline bool css_is_ident_char(char c) {
    const auto u = static_cast<unsigned char>(c);
    return std::isalnum(u) || c == '-' || c == '_' || u >= 0x80;
}

// The property name of a custom property, `--x` (CSS Variables 1 §2).
inline bool css_is_custom_name(std::string_view name) {
    return name.size() >= 2 && name[0] == '-' && name[1] == '-';
}

// The first colon of a declaration that the backslash does not escape (CSS
// Syntax 3 §4.3.8): in `color\: red` the colon is part of the name, so there is
// no colon and no declaration. npos when there is none.
inline std::size_t css_find_colon(std::string_view text) {
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\\') { ++i; continue; }
        if (text[i] == ':') return i;
    }
    return std::string_view::npos;
}

// Whether a `(` at `open` has a `)` of its own, an escape keeping the next
// character from being a bracket, a string keeping its own insides, and a
// comment holding neither.
inline bool css_paren_closes(std::string_view text, std::size_t open) {
    int depth = 0;
    char quote = '\0';
    for (std::size_t i = open; i < text.size(); ++i) {
        const char c = text[i];
        if (quote) {
            if (c == '\\' && i + 1 < text.size()) ++i;
            else if (c == quote) quote = '\0';
            continue;
        }
        if (c == '/' && i + 1 < text.size() && text[i + 1] == '*') {
            i += 2;
            while (i + 1 < text.size() && !(text[i] == '*' && text[i + 1] == '/')) ++i;
            ++i;
            continue;
        }
        if (c == '\'' || c == '"') { quote = c; continue; }
        if (c == '\\' && i + 1 < text.size()) { ++i; continue; }
        if (c == '(') ++depth;
        else if (c == ')' && --depth == 0) return true;
    }
    return false;
}

// Where a `url(` token ends, and whether it is a `<bad-url-token>`. `at` is
// the `(` of the function's name: a quoted url holds one string and then its
// `)`, and an unquoted one ends at the first `)` -- a `(`, a quote or a
// whitespace-then-non-`)` inside it makes it bad, which CSS Syntax 3 §4.3.6
// says of `url(var(--u))`.
inline std::size_t css_url_token_end(std::string_view text, std::size_t at, bool& bad) {
    bad = false;
    std::size_t k = at + 1;
    while (k < text.size() && css_is_space(text[k])) ++k;
    if (k < text.size() && (text[k] == '"' || text[k] == '\'')) {
        const char quote = text[k];
        ++k;
        while (k < text.size() && text[k] != quote) {
            if (text[k] == '\\' && k + 1 < text.size()) ++k;
            ++k;
        }
        // An unterminated quote reaches the end of the input without the tokenizer
        // ever seeing what §4.3.7 calls "non-printable characters, `"`, `'`, `(` or
        // whitespace" — so the token is a `<url-token>` whose address is the text, and
        // both references keep it (`--x: url("a.png` reads back). Only a quote that
        // closes and is followed by something other than `)` is bad.
        if (k >= text.size()) return text.size();
        ++k;
        while (k < text.size() && css_is_space(text[k])) ++k;
        if (k < text.size() && text[k] == ')') return k + 1;
        bad = true;
        return k;
    }
    while (k < text.size() && text[k] != ')') {
        const char c = text[k];
        // A valid escape stands for the character it denotes, which is content of
        // the address and never the url's end: `\28` is a parenthesis, so
        // `url(a\28 b)` is a whole url token and not a bad one (§4.3.7). A
        // backslash before a newline is no escape at all, and the url ends there
        // bad, which is why the branch below is taken for it.
        if (c == '\\' && k + 1 < text.size() && text[k + 1] != '\n' && text[k + 1] != '\r' &&
            text[k + 1] != '\f') {
            std::string ignored;
            css_consume_escape(text, k, ignored);
            continue;
        }
        if (c == '"' || c == '\'' || c == '(') { bad = true; ++k; continue; }
        if (css_is_space(c)) {
            // Whitespace is allowed only before the `)`: skip it, and the next
            // character has to be the url's own close, else the token is bad
            // (`url(a b)` and `url(a b) var(--c)` are refused, CSS Syntax 3
            // §4.3.6's whitespace-then-non-`)`).
            while (k < text.size() && css_is_space(text[k])) ++k;
            if (k < text.size() && text[k] == ')') break;
            bad = true;
            continue;
        }
        ++k;
    }
    if (k < text.size()) ++k;
    return k;
}

// Whether a value is a `<declaration-value>` (CSS Syntax 3 §5.4.1): its
// brackets pair, none closing before it opens, and no `;` stands at the top
// level. CSS Variables 1 §3.1 asks for one before a `var()` can make the
// declaration valid, so `color: var(--c); extra` and `color: var(--c) ]` are
// refused, as Chromium 158 refuses them.

inline bool css_holds_bad_string_or_url(std::string_view text) {
    char quote = '\0';
    for (std::size_t i = 0; i < text.size();) {
        const char c = text[i];
        if (quote) {
            if (c == '\n' || c == '\r' || c == '\f') return true;
            if (c == '\\' && i + 1 < text.size()) ++i;
            else if (c == quote) quote = '\0';
            ++i;
            continue;
        }
        if (c == '/' && i + 1 < text.size() && text[i + 1] == '*') {
            i += 2;
            while (i + 1 < text.size() && !(text[i] == '*' && text[i + 1] == '/')) ++i;
            i = i + 1 < text.size() ? i + 2 : text.size();
            continue;
        }
        if (c == '"' || c == '\'') { quote = c; ++i; continue; }
        if (c == '\\' && i + 1 < text.size()) { i += 2; continue; }
        
        const auto first = static_cast<unsigned char>(c);
        if ((first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z') || first == '_' || c == '-' ||
            first >= 0x80 || c == '\\') {
            std::size_t j = i;
            std::string name;
            while (j < text.size()) {
                if (css_is_ident_char(text[j])) {
                    name += static_cast<char>(std::tolower(static_cast<unsigned char>(text[j])));
                    ++j;
                    continue;
                }
                if (text[j] == '\\' && j + 1 < text.size()) {
                    css_consume_escape(text, j, name);
                    continue;
                }
                break;
            }
            if (name == "url" && j < text.size() && text[j] == '(') {
                bool bad = false;
                i = css_url_token_end(text, j, bad);
                if (bad) return true;
                continue;
            }
            i = j > i ? j : i + 1;
            continue;
        }
        ++i;
    }
    return false;
}

inline bool css_is_declaration_value(std::string_view text) {
    int paren = 0, square = 0, curly = 0;
    char quote = '\0';
    for (std::size_t i = 0; i < text.size();) {
        const char c = text[i];
        if (quote) {
            // A newline in a string is a `<bad-string-token>` (CSS Syntax 3
            // §4.3.4), which a `<declaration-value>` does not hold.
            if (c == '\n' || c == '\r' || c == '\f') return false;
            if (c == '\\' && i + 1 < text.size()) ++i;
            else if (c == quote) quote = '\0';
            ++i;
            continue;
        }
        if (c == '/' && i + 1 < text.size() && text[i + 1] == '*') {
            i += 2;
            while (i + 1 < text.size() && !(text[i] == '*' && text[i + 1] == '/')) ++i;
            i = i + 1 < text.size() ? i + 2 : text.size();
            continue;
        }
        if (c == '"' || c == '\'') { quote = c; ++i; continue; }
        if (c == '\\' && i + 1 < text.size()) { i += 2; continue; }
        // A `url()` is one token of the value's own, and a bad one -- an
        // unquoted url holding a `(` or a quote -- is not in a
        // `<declaration-value>` at all: `url(var(--u)) var(--c)` is refused by
        // both references.
        {
            const auto first = static_cast<unsigned char>(c);
            if ((first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z') || first == '_' || c == '-' ||
                first >= 0x80 || c == '\\') {
                std::size_t j = i;
                std::string name;
                while (j < text.size()) {
                    if (css_is_ident_char(text[j])) {
                        name += static_cast<char>(std::tolower(static_cast<unsigned char>(text[j])));
                        ++j;
                        continue;
                    }
                    if (text[j] == '\\' && j + 1 < text.size()) {
                        css_consume_escape(text, j, name);
                        continue;
                    }
                    break;
                }
                if (name == "url" && j < text.size() && text[j] == '(') {
                    bool bad = false;
                    i = css_url_token_end(text, j, bad);
                    if (bad) return false;
                    continue;
                }
                i = j > i ? j : i + 1;
                continue;
            }
        }
        // A top-level `;` ends a declaration, so it is no part of a value; a
        // top-level `!` is a priority when the rest of the text spells one,
        // and otherwise no part of a value either (`var(--c) !bogus`).
        if (c == ';' && paren == 0 && square == 0 && curly == 0) return false;
        if (c == '!' && paren == 0 && square == 0 && curly == 0) {
            std::size_t k = i + 1;
            const auto skip_trivia = [&] {
                while (k < text.size()) {
                    if (css_is_space(text[k])) { ++k; continue; }
                    if (text[k] == '/' && k + 1 < text.size() && text[k + 1] == '*') {
                        k += 2;
                        while (k + 1 < text.size() && !(text[k] == '*' && text[k + 1] == '/')) ++k;
                        k = k + 1 < text.size() ? k + 2 : text.size();
                        continue;
                    }
                    break;
                }
            };
            skip_trivia();
            std::string word;
            while (k < text.size() && css_is_ident_char(text[k])) {
                word += static_cast<char>(std::tolower(static_cast<unsigned char>(text[k])));
                ++k;
            }
            skip_trivia();
            return word == "important" && k == text.size();
        }
        // A top-level `{…}` block is no part of a non-custom property's value
        // (CSS Nesting, CSS Syntax 3 §5.4.1): `color: var(--c) {}` is refused
        // by Chromium 158, where `var(--c) []` and `var(--c) ()` are kept.
        if (c == '{' && paren == 0 && square == 0 && curly == 0) return false;
        if (c == '(') ++paren;
        else if (c == ')') { if (--paren < 0) return false; }
        else if (c == '[') ++square;
        else if (c == ']') { if (--square < 0) return false; }
        else if (c == '{') ++curly;
        else if (c == '}') { if (--curly < 0) return false; }
        ++i;
    }
    return paren == 0 && square == 0 && curly == 0;
}

// --------------------------------------------------------------------------- //
// One scan for every place a value is asked where its references are.
//
// A `var()` is a function token, and a function token is decided by the name in
// front of its `(` — not by the three letters written anywhere. CSS Syntax 3 §4.2.1
// and §4.3.7: an ident is a run of name characters, of which an escaped character
// is one whatever it stands for, and a hex escape takes the one whitespace written
// after it as part of the escape itself. So `foo\2d var(x)` is the one function
// `foo-var` and holds no reference, `\76 ar(x)` is `var(x)` and does, `1var(x)` is a
// dimension and a block, `@var(x)` an at-keyword and a block, `#var(x)` a hash and a
// block, `myvar(x)` a function of another name; and a string, a comment and the text
// of a `url()` hold nothing at all. `css_holds_var_function`, `CssParser`'s
// `variable_call_invalid` and the substitution itself all read this rule, which is
// the only way the door a value is written at and the door a value is computed at
// cannot fall out of step with each other again.
// --------------------------------------------------------------------------- //

/// Whether an ident token may begin at `i`. A digit cannot, and a `-` cannot when a
/// digit or a `.` follows it and the token is a number rather than a name; an escape
/// can, unless it is the newline an escape never is (CSS Syntax 3 §4.2.1).
inline bool css_opens_ident(std::string_view text, std::size_t i) {
    const char c = text[i];
    if (c == '\\') {
        return i + 1 < text.size() && text[i + 1] != '\n' && text[i + 1] != '\r' &&
               text[i + 1] != '\f';
    }
    if (c == '-') {
        return i + 1 >= text.size() ||
               (!std::isdigit(static_cast<unsigned char>(text[i + 1])) && text[i + 1] != '.');
    }
    if (std::isdigit(static_cast<unsigned char>(c)) != 0) return false;
    return css_is_ident_char(c) && c != '-';
}

/// The name of the ident token that begins at `i`, lowercased with its escapes
/// decoded into the characters they spell, and `i` moved just past it. Lowercased
/// through the escapes as through the plain letters, because a function's name is
/// ASCII case-insensitive however the page spells it: `V\41R(` is `VAR(`.
inline std::string css_consume_ident(std::string_view text, std::size_t& i) {
    std::string name;
    while (i < text.size()) {
        if (text[i] == '\\') {
            const std::size_t before = name.size();
            css_consume_escape(text, i, name);
            for (std::size_t k = before; k < name.size(); ++k) {
                name[k] = static_cast<char>(std::tolower(static_cast<unsigned char>(name[k])));
            }
            continue;
        }
        if (!css_is_ident_char(text[i])) break;
        name += static_cast<char>(std::tolower(static_cast<unsigned char>(text[i])));
        ++i;
    }
    return name;
}

/// The numeric token that begins at `i`, and `i` moved past it. The ident that
/// follows a number is its unit, which is why `1var(x)` is one dimension token and a
/// block after it, and no function of any name (CSS Syntax 3 §4.3.1).
inline void css_consume_number(std::string_view text, std::size_t& i) {
    while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) ++i;
    if (i + 1 < text.size() && text[i] == '.' &&
        std::isdigit(static_cast<unsigned char>(text[i + 1]))) {
        ++i;
        while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) ++i;
    }
    if (i < text.size() && (text[i] == 'e' || text[i] == 'E')) {
        std::size_t j = i + 1;
        if (j < text.size() && (text[j] == '+' || text[j] == '-')) ++j;
        if (j < text.size() && std::isdigit(static_cast<unsigned char>(text[j]))) {
            i = j;
            while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) ++i;
        }
    }
    while (i < text.size()) {
        if (text[i] == '\\') { (void)css_consume_ident(text, i); continue; }
        if (!css_is_ident_char(text[i])) break;
        ++i;
    }
}

/// Where the next `var()` call is written at or after `from`: `name` is the index its
/// name begins at and `open` the index of its `(`. False when the text holds none.
inline bool css_variable_call_at(std::string_view text, std::size_t from,
                                 std::size_t& name, std::size_t& open) {
    std::size_t i = from;
    while (i < text.size()) {
        const char c = text[i];
        // A string is one token and a comment is none at all; neither holds a
        // function, however the text inside it reads.
        if (c == '"' || c == '\'') {
            const char quote = c;
            ++i;
            while (i < text.size() && text[i] != quote) {
                if (text[i] == '\\' && i + 1 < text.size()) ++i;
                ++i;
            }
            ++i;
            continue;
        }
        if (c == '/' && i + 1 < text.size() && text[i + 1] == '*') {
            i += 2;
            while (i + 1 < text.size() && !(text[i] == '*' && text[i + 1] == '/')) ++i;
            i = i + 1 < text.size() ? i + 2 : text.size();
            continue;
        }
        // An at-keyword and a hash carry a name of their own, and the bracket after
        // them opens a simple block: `@var(a; b)` and `#var(a; b)` hold no reference.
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
        if (css_opens_ident(text, i)) {
            name = i;
            const std::string ident = css_consume_ident(text, i);
            if (i < text.size() && text[i] == '(') {
                if (ident == "var") { open = i; return true; }
                if (ident == "url") {
                    // The address of a `url()` is one token, quoted or not, and
                    // never holds a function of the value's own.
                    bool bad = false;
                    i = css_url_token_end(text, i, bad);
                    continue;
                }
                ++i;  // another function: a reference may stand in its arguments
            }
            continue;
        }
        ++i;
    }
    return false;
}

// Whether the text so far ends in the function name `url` — an ident token of exactly
// three characters, with nothing in front of it that would have made those letters part
// of another token: an `@` or a `#` (an at-keyword and a hash carry a name of their own,
// so `(` after them opens a block), a backslash (a name written by escape, which the run
// below does not read), or an ident character (a longer name, `-url`, `1url`). CSS
// Syntax 3 §4.3.6: only a real `url(` makes its parentheses an address. Measured:
// `--x: url(a(b))` is no declaration in either reference and `--x: @url(a(b))` is one
// (#1656).
inline bool css_ends_in_url_function(std::string_view text) {
    const std::size_t end = text.size();
    std::size_t start = end;
    while (start > 0 && (css_is_ident_char(text[start - 1]) || text[start - 1] == '-')) --start;
    if (end - start != 3) return false;
    if (start > 0) {
        const char before = text[start - 1];
        if (before == '@' || before == '#' || before == '\\') return false;
    }
    const auto low = [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); };
    return low(text[start]) == 'u' && low(text[start + 1]) == 'r' && low(text[start + 2]) == 'l';
}

// Whether a value holds a `<bad-url-token>`. CSS Syntax 3 §4.3.6 makes an unquoted
// `url(` whose text holds a `(`, a quote, or whitespace followed by anything but `)`
// a bad url token, and §4.3.7 consumes its remnants to the next `)` — so what follows
// is a closer with nothing left to close, standing at the top level of the
// declaration, which §5.4.1 does not allow: the declaration is none. Measured on
// #1656's page (jsdom 31.0.0 and Chromium 158.0.0 agree at every door):
// `--x: url(var(--y))`, `--x: url(a(b)c)`, `--x: url( var(--y) )`, `--x: url(a b)`,
// `--x: url(data:x(y)z)`, `--x: url(a` and `background-image: url(var(--y))` all
// answer nothing, while `--x: url(a)`, `--x: url("a(b")` and `--x: url(a\28 b)` are
// values. `css_is_declaration_value` already says so inside its own walk; this is the
// same rule for the value that holds no `var()` call, and for the doors that ask the
// question before that one is reached.
inline bool css_holds_bad_url_token(std::string_view text) {
    std::size_t i = 0;
    while (i < text.size()) {
        const char c = text[i];
        // A string is one token and a comment is none at all: neither is a url.
        if (c == '"' || c == '\'') {
            const char quote = c;
            ++i;
            while (i < text.size() && text[i] != quote) {
                if (text[i] == '\\' && i + 1 < text.size()) ++i;
                ++i;
            }
            ++i;
            continue;
        }
        if (c == '/' && i + 1 < text.size() && text[i + 1] == '*') {
            i += 2;
            while (i + 1 < text.size() && !(text[i] == '*' && text[i + 1] == '/')) ++i;
            i = i + 1 < text.size() ? i + 2 : text.size();
            continue;
        }
        // An at-keyword and a hash carry a name of their own, and the bracket after
        // them opens a simple block: `@url(a(b))` holds no url token to be bad.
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
        if (css_opens_ident(text, i)) {
            std::size_t j = i;
            const std::string ident = css_consume_ident(text, j);
            if (j < text.size() && text[j] == '(') {
                if (ident == "url") {
                    bool bad = false;
                    const std::size_t end = css_url_token_end(text, j, bad);
                    // A url that is bad on its own terms is the whole of this question:
                    // §4.3.6 calls `url(a b)` and `url(a(b)` `<bad-url-token>`s, §4.3.7
                    // consumes such a token's remnants to the next `)` — or to the end of
                    // the input, if there is no `)` — and §5.4.1 gives no
                    // `<declaration-value>` to a declaration that holds one. The addresses
                    // that are not bad are not refused here either, however they end:
                    // `url(a.png` and `url("a.png` close as `<url-token>`s, which is what
                    // `tests/suites/1136-a-mask-image-that-is-no-image-is-refused.cpp` has
                    // held since Phase 1136 and what both references do.
                    if (bad) return true;
                    i = end;
                    continue;
                }
                // Another function: its arguments are the value's own tokens, so a
                // url inside them is read the same way (`func(url(a(b)))`).
                i = j + 1;
                continue;
            }
            i = j > i ? j : i + 1;
            continue;
        }
        ++i;
    }
    return false;
}

/// Whether `text` writes a `var()` call anywhere.
inline bool css_holds_variable_call(std::string_view text) {
    std::size_t name = 0;
    std::size_t open = 0;
    return css_variable_call_at(text, 0, name, open);
}

/// Whether the first token of `text` is a `var()` call, white space set aside: the
/// question a value that *is* a reference asks, as against one that merely holds it.
inline bool css_begins_with_variable_call(std::string_view text) {
    std::size_t name = 0;
    std::size_t open = 0;
    if (!css_variable_call_at(text, 0, name, open)) return false;
    return text.find_first_not_of(" \t\n\r\f", 0) == name;
}

/// The identifier `text` spells, with every CSS escape decoded into the character it
/// stands for: the name a `var()` gives is read this way, so `var(--\79)` is the
/// reference `var(--y)` is and `--\79: 5px` is declared under the name `--y`.
inline std::string css_decoded_ident(std::string_view text) {
    if (text.find('\\') == std::string_view::npos) return std::string(text);
    std::string out;
    out.reserve(text.size());
    std::size_t i = 0;
    while (i < text.size()) {
        if (text[i] == '\\') { css_consume_escape(text, i, out); continue; }
        out += text[i];
        ++i;
    }
    return out;
}

/// Whether a value holds a `var()` function token anywhere -- an ident `var`,
/// its escapes decoded, whose `(` closes. A value that holds one is valid when
/// it is *parsed*, whatever property it is for: CSS Variables 1 §3.1 puts the
/// grammar after substitution, at computed-value time, so a declaration is not
/// refused for a value the substitution will replace. What is not such a token
/// is skipped the way the tokenizer skips it: a quoted string, a comment, a
/// `url()` (whose text is one url token, quoted or not, and never holds a
/// function), an escaped character, and a longer ident -- `-var(` and `--var(`
/// are idents of their own, not `var`. A `var(` whose `)` an escape takes away
/// (`var(--x\\) extra`) completes nothing either: Chromium 158 refuses it.
inline bool css_holds_var_function(std::string_view text) {
    std::size_t name = 0;
    std::size_t open = 0;
    return css_variable_call_at(text, 0, name, open) && css_paren_closes(text, open);
}

// `text` with every escape outside a quoted string decoded (§4.3.8): the
// identifier half of a declaration list, where an escaped property name and an
// escaped bare value mean the name and value they spell. A string keeps its
// source -- what a decoded string becomes when it is written back is the
// serialiser's question, not the tokeniser's.
inline std::string css_decode_escapes(std::string_view text) {
    if (text.find('\\') == std::string_view::npos) return std::string(text);
    std::string out;
    out.reserve(text.size());
    std::size_t i = 0;
    while (i < text.size()) {
        const char c = text[i];
        if (c == '\\') {
            // A backslash before a newline, or at the very end, is not an escape
            // (CSS Syntax 3 §4.3.7). It stays as written, and the value or name
            // it ends is then invalid.
            if (i + 1 >= text.size() || text[i + 1] == '\n' || text[i + 1] == '\r' || text[i + 1] == '\f') {
                out += c;
                ++i;
                continue;
            }
            const std::size_t start = i;
            const std::size_t before = out.size();
            css_consume_escape(text, i, out);
            // An escape that spells a digit at the start of a token stays as
            // written: `\31 px` is the identifier `1px`, not a length, and
            // `\31 23` is not the number 123 (Phase 957).
            if (out.size() == before + 1 && out[before] >= '0' && out[before] <= '9' &&
                (before == 0 || !css_is_ident_char(out[before - 1]))) {
                out.resize(before);
                out.append(text.substr(start, i - start));
                continue;
            }
            // An escape that spells a delimiter stays as written in a value
            // that holds a `var()`: the substitution is read as tokens, and a
            // `)` spelled `\29 ` inside a fallback is a token of the fallback
            // and not the close of the `var(` (`display: var(--missing,
            // \29 red)` is kept by Chromium 158, and the fallback is what the
            // browser's computed value reads as invalid).
            if (out.size() == before + 1 && (out[before] == '(' || out[before] == ')' || out[before] == '[' ||
                                             out[before] == ']' || out[before] == '{' || out[before] == '}' ||
                                             out[before] == ';' || out[before] == '!' || out[before] == ',') &&
                [&] {
                    for (std::size_t k = 0; k + 3 < text.size(); ++k) {
                        if ((text[k] | 0x20) == 'v' && (text[k + 1] | 0x20) == 'a' && (text[k + 2] | 0x20) == 'r' &&
                            text[k + 3] == '(')
                            return true;
                    }
                    return false;
                }()) {
                out.resize(before);
                out.append(text.substr(start, i - start));
            }
            continue;
        }
        if (c == '"' || c == '\'') {
            const char quote = c;
            out += text[i++];
            while (i < text.size()) {
                const char s = text[i];
                out += s;
                ++i;
                if (s == '\\' && i < text.size()) { out += text[i]; ++i; continue; }
                if (s == quote) break;
            }
            continue;
        }
        out += c;
        ++i;
    }
    return out;
}

// The same decode, with a `url()` function's body left as written: the
// escapes there are part of the address and decide where it ends, and
// decoding them first would turn `url(x\).png)` into `url(x).png)` and
// lose the `)` that the backslash quoted (task 847). Both references keep
// the address whole and read it as `url("x).png")`.
inline std::string css_decode_escapes_outside_urls(std::string_view text) {
    const auto is_url_at = [&](std::size_t p) {
        return p + 4 <= text.size() && (p == 0 || !css_is_ident_char(text[p - 1])) &&
               (text[p] | 0x20) == 'u' && (text[p + 1] | 0x20) == 'r' &&
               (text[p + 2] | 0x20) == 'l' && text[p + 3] == '(';
    };
    std::string out;
    std::size_t run = 0;
    std::size_t i = 0;
    while (i < text.size()) {
        if (!is_url_at(i)) {
            ++i;
            continue;
        }
        out.append(css_decode_escapes(text.substr(run, i - run)));
        out.append(text.substr(i, 4));
        i += 4;
        if (i < text.size() && (text[i] == '"' || text[i] == '\'')) {
            const char quote = text[i];
            out += text[i++];
            while (i < text.size()) {
                const char c = text[i++];
                out += c;
                if (c == '\\' && i < text.size()) {
                    out += text[i++];
                    continue;
                }
                if (c == quote) break;
            }
            if (i < text.size() && text[i] == ')') out += text[i++];
        } else {
            while (i < text.size()) {
                const char c = text[i];
                if (c == '\\' && i + 1 < text.size()) {
                    out += c;
                    out += text[i + 1];
                    i += 2;
                    continue;
                }
                out += c;
                ++i;
                if (c == ')') break;
            }
        }
        run = i;
    }
    out.append(css_decode_escapes(text.substr(run)));
    return out;
}

// These declaration grammars cannot take an unescaped backslash delimiter
// before a newline. Strings can contain line continuations and a var() or
// env() fallback keeps a token stream for later substitution, so neither is
// rejected here. A final backslash after the background-image keyword `none`
// makes an identifier other than `none`, not a valid image.
// A comment is no part of a declaration's value: it is replaced by one space
// where it stood (Chromium 158 reads `/*c*/ red` back as `red`). What is
// inside a string stays.
inline std::string css_strip_comments(std::string_view text) {
    if (text.find("/*") == std::string_view::npos) return std::string(text);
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
        if (c == '\'' || c == '"') { quote = c; out += c; continue; }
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
            if (!out.empty() && out.back() != ' ' && out.back() != '\t' && out.back() != '\n') out += ' ';
            continue;
        }
        out += c;
    }
    return out;
}

// A CSS `<angle>` as `font-style: oblique <angle>` takes one: one number and
// one unit. The number is kept as it was written (a specified value says
// `0.5turn` where the computed value says `90deg`) and the unit gives the
// degrees.
struct CssAngle {
    double number{0.0};
    std::string unit;
    double degrees{0.0};
};

// CSS Fonts 4 §2.3's `<angle>` in `font-style: oblique <angle>`: `deg`, `rad`,
// `grad` and `turn`, one number and one unit. A bare `0` is not an angle --
// Chromium 158 refuses `oblique 0` and takes `oblique 0deg` -- and neither is
// a number alone, a percentage, a length or a `calc()`.
//
// The degrees are the angle and nothing else: no range is checked here, and
// none is clamped. What `font-style` does with that is
// `css_oblique_font_style`'s, and it is not what the standard says (below).
inline bool css_angle_parse(std::string_view text, CssAngle* out) {
    const std::string_view trimmed = css_trim_view(text);
    if (trimmed.empty()) return false;
    std::size_t unit_at = trimmed.size();
    while (unit_at > 0 && std::isalpha(static_cast<unsigned char>(trimmed[unit_at - 1]))) --unit_at;
    if (unit_at == 0) return false;  // no unit: `oblique 0` and `oblique 10`
    std::string unit(trimmed.substr(unit_at));
    for (char& c : unit) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    double scale = 0.0;
    if (unit == "deg") scale = 1.0;
    else if (unit == "rad") scale = 57.2957795130823208768;  // 180 / pi
    else if (unit == "grad") scale = 0.9;
    else if (unit == "turn") scale = 360.0;
    else return false;
    const std::string number(trimmed.substr(0, unit_at));
    // The whole number is consumed or nothing is: `oblique 10deg20` and
    // `oblique deg` are not angles.
    char* end = nullptr;
    const double value = std::strtod(number.c_str(), &end);
    if (end == number.c_str() || *end != '\0') return false;
    if (!std::isfinite(value)) return false;
    if (out) {
        out->number = value;
        out->unit = std::move(unit);
        out->degrees = value * scale;
    }
    return true;
}

// CSSOM's number for a computed value: six significant digits, trailing zeros
// dropped -- what Chromium 158 writes for an angle (`10`, `28.5`, `-14.25`,
// `12.25`). A negative zero is written `0`.
inline std::string css_number_text(double value) {
    if (value == 0.0) return "0";
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.6g", value);
    return buffer;
}

// The value of a `font-style: oblique <angle>`, as Chromium 158 answers it
// twice, and it answers it wrongly by the standard twice over. Both are
// measured, not guessed (the pages of Phase 1329, and the finding):
//
// - the range [-90deg, 90deg] CSS Fonts 4 §2.3 gives the angle is checked on
//   the **number as written**, whatever its unit: `oblique 95grad` and
//   `oblique 90.5grad` are refused, `oblique 1turn` and `oblique 0.26turn`
//   are not, though they are 360deg and 93.6deg;
// - the computed value is the angle in degrees, **clamped** to that range
//   (`oblique 0.26turn` computes `oblique 90deg`) and then truncated toward
//   zero to a quarter of a degree (`oblique 0.6rad`, 34.38deg, computes
//   `oblique 34.25deg`; `oblique 0.1deg` computes `normal`, the grid reaching
//   zero). The specified value keeps the unit as written and the number as
//   CSSOM writes it (`.5turn` is `0.5turn`), and is `normal` for a zero angle.
//
// False when `text` -- everything after the word `oblique` -- is not an angle
// of this property.
inline bool css_oblique_font_style(std::string_view text, std::string* specified, std::string* computed) {
    CssAngle angle;
    if (!css_angle_parse(text, &angle)) return false;
    if (angle.number < -90.0 || angle.number > 90.0) return false;
    if (specified) {
        *specified = (angle.number == 0.0)
                         ? std::string("normal")
                         : "oblique " + css_number_text(angle.number) + angle.unit;
    }
    if (computed) {
        const double clamped = std::clamp(angle.degrees, -90.0, 90.0);
        const double quarters = std::trunc(clamped * 4.0) / 4.0;
        *computed = (quarters == 0.0) ? std::string("normal")
                                      : "oblique " + css_number_text(quarters) + "deg";
    }
    return true;
}

// The computed angle in degrees, clamped as `css_oblique_font_style` clamps it:
// what the cascade keeps, and what the synthesised oblique leans by.
inline bool css_oblique_angle_degrees(std::string_view text, double* out_degrees) {
    std::string computed;
    if (!css_oblique_font_style(text, nullptr, &computed)) return false;
    CssAngle angle;
    if (!css_angle_parse(text, &angle)) return false;
    if (out_degrees) *out_degrees = std::clamp(angle.degrees, -90.0, 90.0);
    return true;
}

inline bool css_invalid_name_or_image_escape(std::string_view property, std::string_view text) {
    if (property != "animation-name" && property != "transition-property" &&
        property != "counter-reset" && property != "background-image") return false;
    std::string decoded = css_decode_escapes(text);
    for (char& c : decoded) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    if (decoded.find("var(") != std::string::npos || decoded.find("env(") != std::string::npos) return false;
    // Trim the source before decoding: in a closed rule the backslash can
    // consume the space immediately before `}`, yielding an identifier
    // `none `, not the keyword `none`.
    const std::string_view source = css_trim_view(text);
    if (property == "background-image" && !source.empty() && source.back() == '\\') {
        std::string prefix = css_decode_escapes(source.substr(0, source.size() - 1));
        for (char& c : prefix) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (prefix == "none") return true;
    }
    char quote = 0;
    for (std::size_t i = 0; i < text.size();) {
        const char c = text[i];
        if (c == '\\') {
            if (!quote && i + 1 < text.size() &&
                (text[i + 1] == '\n' || text[i + 1] == '\r' || text[i + 1] == '\f')) return true;
            std::string ignored;
            css_consume_escape(text, i, ignored);
        } else if (quote) {
            if (c == quote) quote = 0;
            ++i;
        } else if (c == '"' || c == '\'') {
            quote = c; ++i;
        } else if (c == '/' && i + 1 < text.size() && text[i + 1] == '*') {
            const auto end = text.find("*/", i + 2);
            if (end == std::string_view::npos) break;
            i = end + 2;
        } else ++i;
    }
    return false;
}

} // namespace litebird
