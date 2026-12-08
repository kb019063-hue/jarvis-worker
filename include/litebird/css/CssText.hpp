#pragma once

#include <cctype>
#include <cstddef>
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
            css_consume_escape(text, i, out);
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

} // namespace litebird
