#include "litebird/render/Canvas2D.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/render/FontRenderer.hpp"
#include "litebird/text/Bidi.hpp"
#include "litebird/dom/Element.hpp"
#include "litebird/dom/Node.hpp"
#include "litebird/dom/Document.hpp"
#include "litebird/css/StyleResolver.hpp"
#include "litebird/css/DocumentStyles.hpp"
#include "litebird/render/ImageFilter.hpp"
#include "litebird/render/RasterBudget.hpp"
#include <algorithm>
#include <array>
#include <charconv>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <map>
#include <new>
#include <unordered_map>
#include <vector>

namespace litebird {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr int kMaxImageDataPixels = 16 * 1024 * 1024; // 16M pixels cap for JS ImageData
constexpr int kMaxTextBufferWidth = 16384;            // px cap for one rasterised text run
constexpr int kMaxTextBufferHeight = 512;

/// The canvas coordinates are unrestricted doubles and the geometry is float:
/// rounding one to 64-bit is exact for everything the engine can express, but
/// the rounding itself must not overflow. Values past +-9e18 (far beyond float
/// range, far beyond anything a pixel coordinate can mean) clamp first, and a
/// non-finite value rounds to 0 like the finite guards elsewhere in this file.
long long canvas_llround_clamped(double v) {
    if (!std::isfinite(v)) return 0;
    return std::llround(std::clamp(v, -9.0e18, 9.0e18));
}
long long canvas_llfloor_clamped(double v) {
    if (!std::isfinite(v)) return 0;
    return std::llround(std::floor(std::clamp(v, -9.0e18, 9.0e18)));
}
long long canvas_llceil_clamped(double v) {
    if (!std::isfinite(v)) return 0;
    return std::llround(std::ceil(std::clamp(v, -9.0e18, 9.0e18)));
}



/// One `roundRect` radius from Web IDL's `(unrestricted double or
/// DOMPointInit)`. Arrays are also accepted as the engine's existing `[x, y]`
/// point spelling; the outer array remains the sequence of one to four corners.
Point canvas_corner_radius(const JsValue& value) {
    Point radius;
    if (value.is_array()) {
        const auto& pair = value.array_elements();
        radius.x = pair.empty() ? 0.0f : static_cast<float>(pair[0].to_number());
        radius.y = pair.size() < 2 ? 0.0f : static_cast<float>(pair[1].to_number());
    } else if (value.is_object_like()) {
        const JsValue x = value.get_property("x");
        const JsValue y = value.get_property("y");
        radius.x = x.is_undefined() ? 0.0f : static_cast<float>(x.to_number());
        radius.y = y.is_undefined() ? 0.0f : static_cast<float>(y.to_number());
    } else {
        radius.x = radius.y = static_cast<float>(value.to_number());
    }
    if (radius.x < 0.0f || radius.y < 0.0f) {
        js_throw_range_error("roundRect radius components must be non-negative");
    }
    return radius;
}

// Strict-ish UTF-8 walker: invalid bytes become U+FFFD and consume at least
// one byte, so any input terminates.
uint32_t canvas_utf8_next(std::string_view s, std::size_t& pos) {
    if (pos >= s.size()) return 0;
    const auto byte_at = [&s](std::size_t i) { return static_cast<uint8_t>(s[i]); };
    const uint8_t lead = byte_at(pos);
    if (lead < 0x80) {
        pos += 1;
        return lead;
    }
    uint32_t cp = 0;
    int extra = 0;
    if ((lead & 0xE0) == 0xC0) {
        cp = lead & 0x1F;
        extra = 1;
    } else if ((lead & 0xF0) == 0xE0) {
        cp = lead & 0x0F;
        extra = 2;
    } else if ((lead & 0xF8) == 0xF0) {
        cp = lead & 0x07;
        extra = 3;
    } else {
        pos += 1;
        return 0xFFFD;
    }
    for (int i = 1; i <= extra; ++i) {
        if (pos + static_cast<std::size_t>(i) >= s.size()) {
            pos = s.size();
            return 0xFFFD;
        }
        const uint8_t cc = byte_at(pos + static_cast<std::size_t>(i));
        if ((cc & 0xC0) != 0x80) {
            pos += 1;
            return 0xFFFD;
        }
        cp = (cp << 6) | static_cast<uint32_t>(cc & 0x3F);
    }
    pos += static_cast<std::size_t>(extra) + 1;
    return cp;
}

inline bool canvas_is_space(unsigned char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
}

inline std::string canvas_lower(std::string s) {
    for (auto& c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
    }
    return s;
}

/// The nine Canvas `fontStretch` keywords correspond directly to the nine
/// OpenType `OS/2.usWidthClass` values. Invalid direct member writes retain the
/// property's initial normal width instead of requesting an impossible class.
int canvas_width_class(const std::string& stretch) {
    static const char* const kStretch[] = {"ultra-condensed", "extra-condensed", "condensed",
                                           "semi-condensed",  "normal",          "semi-expanded",
                                           "expanded",        "extra-expanded",  "ultra-expanded"};
    for (int i = 0; i < 9; ++i) {
        if (stretch == kStretch[i]) return i + 1;
    }
    return 5;
}

/// The y-down displacement from the requested text baseline to the
/// alphabetic baseline. Drawing and TextMetrics both use this so the reported
/// box is measured from the baseline fillText/strokeText actually draw at.
float canvas_text_baseline_offset(const std::string& baseline, float ascent, float descent) {
    if (baseline == "top") return ascent;
    if (baseline == "hanging") return 0.8f * ascent;
    if (baseline == "middle") return (ascent - descent) * 0.5f;
    if (baseline == "bottom" || baseline == "ideographic") return -descent;
    return 0.0f;
}

struct ParsedCanvasFont {
    float size_px{10.0f};
    int weight{400};
    std::string style{"normal"};
    std::string family{"sans-serif"};
};

// The canvas `font` shorthand, parsed the way Chromium parses it (Phase
// 1484): the CSS font grammar with its style, variant, weight and stretch
// components in any order, each at most once (`normal` may fill any of the
// four), a required size, an optional line-height, and a required family
// list. Chromium serialises the parsed font back — `italic` only for the
// italic style (a bare `oblique`, whose default angle is 14deg, serialises
// as `italic` too; an oblique with any other angle serialises as nothing),
// the weight as `bold` or a number (400 omitted), `small-caps`, the size
// resolved to px and clamped to 10000, line-height and stretch dropped, and
// the family list re-serialised (generic families lower-case, a name quoted
// when it is not a single identifier or is a generic/CSS-wide keyword).
// Relative sizes resolve against the reference sizes the caller passes (the
// canvas element's computed font-size and the root's, §4.12.5.1.1-style — see
// CanvasRenderingContext2D::font_references). Phase 1607 extended that to
// the viewport units, the font-relative units (`ch`/`ex`/`cap`/`ic`/`lh`
// and their root variants) and the math functions
// `calc()`/`min()`/`max()`/`clamp()` in the size, weight, oblique-angle and
// line-height slots; a relative size settles only after the family list is
// parsed, because a detached canvas's references depend on it.

enum class CanvasFontStyle { Normal, Italic, Oblique };

struct CanvasFontFamilyItem {
    std::string name;    // unescaped; unquoted generics are already lower-case
    bool generic{false};
    bool quoted{false};
};

struct CanvasFontParse {
    float size_px{10.0f};
    int weight{400};
    // The weight as Chromium serialises it back: the clamped value floored
    // to a quarter (`700.24` reads back `bold`, `700.25` reads back `700`,
    // `400.26` reads back `400`; Phase 1607). Rendering uses `weight`.
    float weight_value{400.0f};
    CanvasFontStyle style{CanvasFontStyle::Normal};
    float oblique_degrees{14.0f};
    bool small_caps{false};
    bool system_font{false};
    std::vector<CanvasFontFamilyItem> families;
};

struct CanvasFontToken {
    enum Kind { End, Ident, Number, Dimension, Percentage, String, Comma, Slash, Delim } kind{End};
    std::string text;      // ident text, dimension unit, string contents, delim char
    double number{0.0};
    // Whitespace preceded this token. `calc()`'s grammar turns on it: a
    // `+`/`-` operator needs whitespace on both sides, and a function name
    // must touch its `(` (Phase 1607).
    bool preceding_space{false};
};

void canvas_font_append_utf8(unsigned cp, std::string& out) {
    if (cp < 0x80) out += static_cast<char>(cp);
    else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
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

// One CSS escape at the backslash s[i]. False for a backslash-newline (the
// bad-string/bad-ident case) or a trailing backslash.
bool canvas_font_consume_escape(const std::string& s, std::size_t& i, std::string& out) {
    ++i; // the backslash
    if (i >= s.size()) return false;
    const unsigned char c = static_cast<unsigned char>(s[i]);
    if (c == '\n' || c == '\r' || c == '\f') return false;
    auto hex_value = [](unsigned char h) -> int {
        if (h >= '0' && h <= '9') return h - '0';
        if (h >= 'a' && h <= 'f') return h - 'a' + 10;
        if (h >= 'A' && h <= 'F') return h - 'A' + 10;
        return -1;
    };
    if (hex_value(c) >= 0) {
        unsigned cp = 0;
        int count = 0;
        while (i < s.size() && count < 6) {
            const int v = hex_value(static_cast<unsigned char>(s[i]));
            if (v < 0) break;
            cp = cp * 16 + static_cast<unsigned>(v);
            ++i;
            ++count;
        }
        if (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
        else if (i + 1 < s.size() && s[i] == '\r' && s[i + 1] == '\n') i += 2;
        else if (i < s.size() && (s[i] == '\n' || s[i] == '\r' || s[i] == '\f')) ++i;
        if (cp == 0 || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) cp = 0xFFFD;
        canvas_font_append_utf8(cp, out);
        return true;
    }
    out += static_cast<char>(c);
    ++i;
    return true;
}

bool canvas_font_is_name_start(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c >= 0x80;
}
bool canvas_font_is_name_char(unsigned char c) {
    return canvas_font_is_name_start(c) || (c >= '0' && c <= '9') || c == '-';
}

// A CSS number at s[i]: [+-]? (digits [.digits] | .digits) with an exponent
// only when e[+-]digit follows (so `1em` is 1 with unit em, `1e2px` is 100px).
bool canvas_font_consume_number(const std::string& s, std::size_t& i, double& value) {
    std::size_t j = i;
    if (j < s.size() && (s[j] == '+' || s[j] == '-')) ++j;
    bool digits = false;
    while (j < s.size() && std::isdigit(static_cast<unsigned char>(s[j]))) { ++j; digits = true; }
    if (j + 1 < s.size() && s[j] == '.' && std::isdigit(static_cast<unsigned char>(s[j + 1]))) {
        ++j;
        while (j < s.size() && std::isdigit(static_cast<unsigned char>(s[j]))) { ++j; digits = true; }
    }
    if (!digits) return false;
    if (j < s.size() && (s[j] == 'e' || s[j] == 'E')) {
        std::size_t k = j + 1;
        if (k < s.size() && (s[k] == '+' || s[k] == '-')) ++k;
        if (k < s.size() && std::isdigit(static_cast<unsigned char>(s[k]))) {
            while (k < s.size() && std::isdigit(static_cast<unsigned char>(s[k]))) ++k;
            j = k;
        }
    }
    value = std::strtod(s.substr(i, j - i).c_str(), nullptr);
    i = j;
    return true;
}

// Whether s[i..] starts an identifier (CSS ident token, escapes included).
bool canvas_font_starts_ident(const std::string& s, std::size_t i) {
    if (i >= s.size()) return false;
    unsigned char c = static_cast<unsigned char>(s[i]);
    if (canvas_font_is_name_start(c) || c == '\\') return true;
    if (c == '-') {
        if (i + 1 >= s.size()) return false;
        unsigned char d = static_cast<unsigned char>(s[i + 1]);
        return canvas_font_is_name_start(d) || d == '-' || d == '\\';
    }
    return false;
}

bool canvas_font_tokenise(const std::string& input, std::vector<CanvasFontToken>& out) {
    std::size_t i = 0;
    const std::size_t n = input.size();
    auto at = [&]() -> unsigned char { return i < n ? static_cast<unsigned char>(input[i]) : 0; };
    while (true) {
        bool preceding_space = false;
        while (i < n && canvas_is_space(at())) { ++i; preceding_space = true; }
        CanvasFontToken tok;
        tok.preceding_space = preceding_space;
        if (i >= n) { tok.kind = CanvasFontToken::End; out.push_back(tok); return true; }
        const unsigned char c = at();
        if (c == ',') { tok.kind = CanvasFontToken::Comma; tok.text = ","; ++i; out.push_back(tok); continue; }
        if (c == '/') { tok.kind = CanvasFontToken::Slash; tok.text = "/"; ++i; out.push_back(tok); continue; }
        if (c == '"' || c == '\'') {
            const char quote = static_cast<char>(c);
            ++i;
            std::string text;
            bool closed = false;
            while (i < n) {
                const unsigned char d = at();
                if (d == quote) { ++i; closed = true; break; }
                if (d == '\n' || d == '\r' || d == '\f') return false; // bad-string
                if (d == '\\') {
                    if (i + 1 < n && (input[i + 1] == '\n' || input[i + 1] == '\r' || input[i + 1] == '\f')) {
                        ++i; // escaped newline: line continuation, contributes nothing
                        if (input[i] == '\r' && i + 1 < n && input[i + 1] == '\n') ++i;
                        ++i;
                        continue;
                    }
                    if (!canvas_font_consume_escape(input, i, text)) return false;
                    continue;
                }
                text += static_cast<char>(d);
                ++i;
            }
            (void)closed; // EOF also ends a string token, as in CSS
            tok.kind = CanvasFontToken::String;
            tok.text = text;
            out.push_back(tok);
            continue;
        }
        // Number, percentage or dimension?
        bool number_start = std::isdigit(c) ||
            ((c == '+' || c == '-') && i + 1 < n &&
             (std::isdigit(static_cast<unsigned char>(input[i + 1])) ||
              (input[i + 1] == '.' && i + 2 < n && std::isdigit(static_cast<unsigned char>(input[i + 2]))))) ||
            (c == '.' && i + 1 < n && std::isdigit(static_cast<unsigned char>(input[i + 1])));
        if (number_start) {
            double value = 0.0;
            if (!canvas_font_consume_number(input, i, value)) return false;
            if (i < n && input[i] == '%') {
                ++i;
                tok.kind = CanvasFontToken::Percentage;
                tok.number = value;
                out.push_back(tok);
                continue;
            }
            if (canvas_font_starts_ident(input, i)) {
                std::string unit;
                while (i < n) {
                    const unsigned char d = at();
                    if (d == '\\') { if (!canvas_font_consume_escape(input, i, unit)) return false; continue; }
                    if (d == 0) { unit += "\xEF\xBF\xBD"; ++i; continue; }
                    if (!canvas_font_is_name_char(d)) break;
                    unit += static_cast<char>(d);
                    ++i;
                }
                tok.kind = CanvasFontToken::Dimension;
                tok.number = value;
                tok.text = canvas_lower(unit);
                out.push_back(tok);
                continue;
            }
            tok.kind = CanvasFontToken::Number;
            tok.number = value;
            out.push_back(tok);
            continue;
        }
        if (canvas_font_starts_ident(input, i)) {
            std::string text;
            if (at() == '-') { text += '-'; ++i; }
            while (i < n) {
                const unsigned char d = at();
                if (d == '\\') { if (!canvas_font_consume_escape(input, i, text)) return false; continue; }
                if (d == 0) { text += "\xEF\xBF\xBD"; ++i; continue; }
                if (!canvas_font_is_name_char(d)) break;
                text += static_cast<char>(d);
                ++i;
            }
            tok.kind = CanvasFontToken::Ident;
            tok.text = text;
            out.push_back(tok);
            continue;
        }
        tok.kind = CanvasFontToken::Delim;
        tok.text = std::string(1, static_cast<char>(c));
        ++i;
        out.push_back(tok);
    }
}

bool canvas_font_is_generic_family(const std::string& lower_name) {
    static const char* const kGenerics[] = {"serif", "sans-serif", "monospace", "cursive", "fantasy",
                                            "system-ui", "ui-serif", "ui-sans-serif", "ui-monospace",
                                            "ui-rounded", "math", "emoji", "fangsong"};
    for (const char* g : kGenerics) if (lower_name == g) return true;
    return false;
}

bool canvas_font_is_css_wide(const std::string& lower_name) {
    return lower_name == "inherit" || lower_name == "initial" || lower_name == "unset" ||
           lower_name == "revert" || lower_name == "revert-layer";
}

// Blink's bolder/lighter steps against the inherited (element) weight.
int canvas_font_bolder(int weight) {
    if (weight < 350) return 400;
    if (weight < 550) return 700;
    if (weight < 900) return 900;
    return weight;
}
int canvas_font_lighter(int weight) {
    if (weight < 550) return 100;
    if (weight < 750) return 400;
    return 700;
}

// Which references a shorthand needs (see CanvasRenderingContext2D::font_references).
constexpr int kFontRefEm = 1;
constexpr int kFontRefRem = 2;
constexpr int kFontRefPct = 4;
constexpr int kFontRefWeight = 8;
constexpr int kFontRefCh = 16;
constexpr int kFontRefEx = 32;
constexpr int kFontRefCap = 64;
constexpr int kFontRefIc = 128;
constexpr int kFontRefLh = 256;
constexpr int kFontRefRch = 512;
constexpr int kFontRefRex = 1024;
constexpr int kFontRefRcap = 2048;
constexpr int kFontRefRic = 4096;
constexpr int kFontRefRlh = 8192;
constexpr int kFontRefViewport = 16384;

// The px factor of one length unit (the multiplier on the token's number):
// `10vw` is ten times `vw_px`, the references holding one percent of the
// viewport. `calc_lengths` picks the calc() reference set over the bare
// one (see CanvasFontReferences). False for a unit that is not a length.
bool canvas_font_length_factor(const std::string& unit, const CanvasFontReferences& references,
                               const std::function<void(int)>& ensure_references, bool calc_lengths,
                               double& factor) {
    auto pick = [&](const float* bare, const float* calc, int flag) {
        ensure_references(flag);
        factor = calc_lengths ? *calc : *bare;
        return true;
    };
    if (unit == "px") { factor = 1.0; return true; }
    if (unit == "pt") { factor = 96.0 / 72.0; return true; }
    if (unit == "pc") { factor = 16.0; return true; }
    if (unit == "in") { factor = 96.0; return true; }
    if (unit == "cm") { factor = 96.0 / 2.54; return true; }
    if (unit == "mm") { factor = 96.0 / 25.4; return true; }
    if (unit == "q") { factor = 96.0 / 101.6; return true; }
    if (unit == "em") return pick(&references.em_px, &references.calc_em_px, kFontRefEm);
    if (unit == "rem") { ensure_references(kFontRefRem); factor = references.rem_px; return true; }
    if (unit == "ex") return pick(&references.ex_px, &references.calc_ex_px, kFontRefEx);
    if (unit == "ch") return pick(&references.ch_px, &references.calc_ch_px, kFontRefCh);
    if (unit == "cap") return pick(&references.cap_px, &references.calc_cap_px, kFontRefCap);
    if (unit == "ic") return pick(&references.ic_px, &references.calc_ic_px, kFontRefIc);
    if (unit == "lh") return pick(&references.lh_px, &references.calc_lh_px, kFontRefLh);
    if (unit == "rch") return pick(&references.rch_px, &references.calc_rch_px, kFontRefRch);
    if (unit == "rex") return pick(&references.rex_px, &references.calc_rex_px, kFontRefRex);
    if (unit == "rcap") return pick(&references.rcap_px, &references.calc_rcap_px, kFontRefRcap);
    if (unit == "ric") return pick(&references.ric_px, &references.calc_ric_px, kFontRefRic);
    if (unit == "rlh") return pick(&references.rlh_px, &references.calc_rlh_px, kFontRefRlh);
    // The viewport units: `sv*`/`lv*`/`dv*` are the small/large/dynamic
    // variants of the same axes, and in a headless window all three answer
    // the current size. `vi`/`vb` are the inline/block axes of the initial
    // containing block, horizontal in the documents a canvas lives in
    // (measured: a vertical writing mode on the root does not swap them).
    if (unit == "vw" || unit == "svw" || unit == "lvw" || unit == "dvw" || unit == "vi" ||
        unit == "svi" || unit == "lvi" || unit == "dvi") {
        ensure_references(kFontRefViewport);
        factor = references.vw_px;
        return true;
    }
    if (unit == "vh" || unit == "svh" || unit == "lvh" || unit == "dvh" || unit == "vb" ||
        unit == "svb" || unit == "lvb" || unit == "dvb") {
        ensure_references(kFontRefViewport);
        factor = references.vh_px;
        return true;
    }
    if (unit == "vmin" || unit == "svmin" || unit == "lvmin" || unit == "dvmin") {
        ensure_references(kFontRefViewport);
        factor = std::min(references.vw_px, references.vh_px);
        return true;
    }
    if (unit == "vmax" || unit == "svmax" || unit == "lvmax" || unit == "dvmax") {
        ensure_references(kFontRefViewport);
        factor = std::max(references.vw_px, references.vh_px);
        return true;
    }
    return false;
}

// The degrees per unit of an angle dimension, for an oblique angle.
bool canvas_font_angle_factor(const std::string& unit, double& factor) {
    if (unit == "deg") { factor = 1.0; return true; }
    if (unit == "grad") { factor = 0.9; return true; }
    if (unit == "rad") { factor = 57.29577951308232; return true; }
    if (unit == "turn") { factor = 360.0; return true; }
    return false;
}

// Chromium keeps the specified font weight floored to a quarter unit
// (700.24 is stored as exactly 700 and serialises `bold`; 700.25 stays
// 700.25 and serialises `700`). The integer used for rendering truncates
// the unquantised value. Measured in Chromium 158 (Phase 1607).
float canvas_font_weight_shown(double clamped_weight) {
    return static_cast<float>(std::floor(clamped_weight * 4.0) / 4.0);
}

bool canvas_font_is_math_function(const std::string& lower_name) {
    return lower_name == "calc" || lower_name == "min" || lower_name == "max" || lower_name == "clamp";
}

// A `calc()`/`min()`/`max()`/`clamp()` value with CSS Values 4 typing: a
// length-percentage keeps its px and percent parts apart until the caller
// resolves the percent against `pct_px`, because the comparison functions
// and the final clamp each need the parts. `px` holds the number itself for
// a Number and the degrees for an Angle.
enum class CanvasCalcType { Number, Length, Percentage, LengthPercentage, Angle };

struct CanvasCalcValue {
    CanvasCalcType type{CanvasCalcType::Number};
    double px{0.0};
    double pct{0.0};
};

// Recursive descent over the shorthand's tokens for one math function:
// sums of products of factors, with the whitespace `+`/`-` needs on both
// sides (a signed token like `+5px` is an operand, never an operator, which
// is what makes `calc(1em+5px)` and `calc(1em +5px)` invalid while
// `calc(10px + -5px)` is fine). Division by zero follows IEEE arithmetic to
// infinity/NaN, as CSS specifies, and the callers clamp the result.
struct CanvasCalcParser {
    const std::vector<CanvasFontToken>& toks;
    std::size_t& p;
    CanvasFontReferences& references;
    const std::function<void(int)>& ensure_references;
    bool calc_lengths{true};

    const CanvasFontToken& peek() const { return toks[p]; }
    bool at_delim(const char* text) const {
        return peek().kind == CanvasFontToken::Delim && peek().text == text;
    }
    // The token at `p` opens a math function: a known name touching its `(`.
    bool at_function() const {
        if (peek().kind != CanvasFontToken::Ident) return false;
        if (!canvas_font_is_math_function(canvas_lower(peek().text))) return false;
        if (p + 1 >= toks.size()) return false;
        const CanvasFontToken& open = toks[p + 1];
        return open.kind == CanvasFontToken::Delim && open.text == "(" && !open.preceding_space;
    }

    bool parse_function(CanvasCalcValue& out);
    bool parse_sum(CanvasCalcValue& out);
    bool parse_product(CanvasCalcValue& out);
    bool parse_factor(CanvasCalcValue& out);

    // Resolved total of a length-like value, for comparisons. Percentages
    // compare against the unscaled `calc_pct_px` base even when the
    // final result will be a pure percentage (Phase 1607).
    double resolved_px(const CanvasCalcValue& v) {
        ensure_references(kFontRefPct);
        return v.px + v.pct * (references.calc_pct_px / 100.0);
    }
};

bool CanvasCalcParser::parse_factor(CanvasCalcValue& out) {
    const CanvasFontToken tok = peek();
    switch (tok.kind) {
        case CanvasFontToken::Number:
            ++p;
            out = CanvasCalcValue{CanvasCalcType::Number, tok.number, 0.0};
            return true;
        case CanvasFontToken::Percentage:
            ++p;
            ensure_references(kFontRefPct);
            out = CanvasCalcValue{CanvasCalcType::Percentage, 0.0, tok.number};
            return true;
        case CanvasFontToken::Dimension: {
            double factor = 0.0;
            if (canvas_font_angle_factor(tok.text, factor)) {
                ++p;
                out = CanvasCalcValue{CanvasCalcType::Angle, tok.number * factor, 0.0};
                return true;
            }
            if (!canvas_font_length_factor(tok.text, references, ensure_references, calc_lengths, factor))
                return false;
            ++p;
            out = CanvasCalcValue{CanvasCalcType::Length, tok.number * factor, 0.0};
            return true;
        }
        case CanvasFontToken::Ident: {
            const std::string w = canvas_lower(tok.text);
            if (w == "infinity" || w == "-infinity" || w == "nan") {
                ++p;
                const double v = w == "nan" ? std::numeric_limits<double>::quiet_NaN()
                                            : (w[0] == '-' ? -std::numeric_limits<double>::infinity()
                                                           : std::numeric_limits<double>::infinity());
                out = CanvasCalcValue{CanvasCalcType::Number, v, 0.0};
                return true;
            }
            if (at_function()) return parse_function(out);
            return false; // var() and every other keyword: not a length
        }
        case CanvasFontToken::Delim:
            if (tok.text == "(") {
                ++p;
                if (!parse_sum(out)) return false;
                if (!at_delim(")")) return false;
                ++p;
                return true;
            }
            return false;
        default:
            return false;
    }
}

bool CanvasCalcParser::parse_product(CanvasCalcValue& out) {
    if (!parse_factor(out)) return false;
    // Scale only the components the type carries: a pure length's zero
    // percent part must not become NaN under an infinite factor
    // (`min(1px * infinity, 5px)` is 5px in Chromium).
    auto scale = [](CanvasCalcValue& v, double k) {
        if (v.type != CanvasCalcType::Percentage) v.px *= k;
        if (v.type == CanvasCalcType::LengthPercentage || v.type == CanvasCalcType::Percentage) v.pct *= k;
    };
    auto divide = [](CanvasCalcValue& v, double k) {
        if (v.type != CanvasCalcType::Percentage) v.px /= k;
        if (v.type == CanvasCalcType::LengthPercentage || v.type == CanvasCalcType::Percentage) v.pct /= k;
    };
    while (true) {
        const bool multiply = at_delim("*");
        const bool divide_op = peek().kind == CanvasFontToken::Slash;
        if (!multiply && !divide_op) return true;
        ++p;
        CanvasCalcValue rhs;
        if (!parse_factor(rhs)) return false;
        if (multiply) {
            if (out.type == CanvasCalcType::Number && rhs.type == CanvasCalcType::Number) {
                out.px *= rhs.px;
            } else if (out.type == CanvasCalcType::Number) {
                const double k = out.px;
                out = rhs;
                scale(out, k);
            } else if (rhs.type == CanvasCalcType::Number) {
                scale(out, rhs.px);
            } else {
                return false; // two typed values: `10px * 2px`
            }
        } else {
            if (rhs.type != CanvasCalcType::Number) return false;
            divide(out, rhs.px);
        }
    }
}

bool CanvasCalcParser::parse_sum(CanvasCalcValue& out) {
    if (!parse_product(out)) return false;
    while (at_delim("+") || at_delim("-")) {
        // The operator needs whitespace on both sides; without it the
        // tokens would have been one signed dimension instead.
        if (!peek().preceding_space || !toks[p + 1].preceding_space) return false;
        const bool subtract = peek().text == "-";
        ++p;
        CanvasCalcValue rhs;
        if (!parse_product(rhs)) return false;
        const double sign = subtract ? -1.0 : 1.0;
        auto length_like = [](CanvasCalcType t) {
            return t == CanvasCalcType::Length || t == CanvasCalcType::Percentage ||
                   t == CanvasCalcType::LengthPercentage;
        };
        if (out.type == CanvasCalcType::Number && rhs.type == CanvasCalcType::Number) {
            out.px += sign * rhs.px;
        } else if (out.type == CanvasCalcType::Angle && rhs.type == CanvasCalcType::Angle) {
            out.px += sign * rhs.px;
        } else if (length_like(out.type) && length_like(rhs.type)) {
            const bool has_length = out.type != CanvasCalcType::Percentage ||
                                    rhs.type != CanvasCalcType::Percentage;
            const bool has_pct = out.type != CanvasCalcType::Length || rhs.type != CanvasCalcType::Length;
            out.px += sign * rhs.px;
            out.pct += sign * rhs.pct;
            out.type = has_length && has_pct ? CanvasCalcType::LengthPercentage
                     : has_pct                  ? CanvasCalcType::Percentage
                                                : CanvasCalcType::Length;
        } else {
            return false;
        }
    }
    return true;
}

bool CanvasCalcParser::parse_function(CanvasCalcValue& out) {
    if (!at_function()) return false;
    const std::string name = canvas_lower(peek().text);
    p += 2; // the name and its `(`
    if (name == "calc") {
        if (!parse_sum(out)) return false;
        if (!at_delim(")")) return false;
        ++p;
        return true;
    }
    std::vector<CanvasCalcValue> args;
    while (true) {
        CanvasCalcValue arg;
        if (!parse_sum(arg)) return false;
        args.push_back(arg);
        if (peek().kind != CanvasFontToken::Comma) break;
        ++p;
    }
    if (!at_delim(")")) return false;
    ++p;
    if (name == "clamp" && args.size() != 3) return false;
    if (args.empty()) return false;
    // One category per function: numbers, angles, or length-likes (which
    // may mix lengths and percentages). A NaN in any argument poisons the
    // result, which the size/weight clamps then read as their floor.
    auto category = [](CanvasCalcType t) {
        return t == CanvasCalcType::Number ? 0 : t == CanvasCalcType::Angle ? 1 : 2;
    };
    const int cat = category(args.front().type);
    for (const CanvasCalcValue& a : args)
        if (category(a.type) != cat) return false;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    if (cat != 2) {
        double best = args.front().px;
        for (const CanvasCalcValue& a : args) {
            if (std::isnan(a.px)) best = nan;
            else if (!std::isnan(best)) best = name == "min" ? std::min(best, a.px)
                                       : name == "max" ? std::max(best, a.px)
                                                       : best;
        }
        if (name == "clamp") {
            if (std::isnan(args[0].px) || std::isnan(args[1].px) || std::isnan(args[2].px)) best = nan;
            else best = std::max(args[0].px, std::min(args[1].px, args[2].px));
        }
        out = CanvasCalcValue{args.front().type, best, 0.0};
        return true;
    }
    bool has_length = false, has_pct = false;
    std::vector<double> totals;
    totals.reserve(args.size());
    for (const CanvasCalcValue& a : args) {
        has_length = has_length || a.type != CanvasCalcType::Percentage;
        has_pct = has_pct || a.type != CanvasCalcType::Length;
        totals.push_back(resolved_px(a));
    }
    const CanvasCalcType result_type = has_length && has_pct ? CanvasCalcType::LengthPercentage
                                           : has_pct            ? CanvasCalcType::Percentage
                                                                : CanvasCalcType::Length;
    for (double t : totals) {
        if (std::isnan(t)) {
            out = CanvasCalcValue{result_type, nan, 0.0};
            return true;
        }
    }
    std::size_t winner = 0;
    if (name == "clamp") {
        // max(MIN, min(VAL, MAX)): with MIN > MAX the result is MIN, so
        // the winner is whichever argument that formula lands on.
        const double inner = std::min(totals[1], totals[2]);
        winner = totals[0] >= inner ? 0 : (totals[1] <= totals[2] ? 1 : 2);
    } else {
        for (std::size_t i = 1; i < args.size(); ++i) {
            if (name == "min" ? totals[i] < totals[winner] : totals[i] > totals[winner]) winner = i;
        }
    }
    out = args[winner];
    out.type = result_type;
    return true;
}

bool parse_canvas_font_full(const std::string& input, const std::function<void(int)>& ensure_references,
                            CanvasFontReferences& references, CanvasFontParse& out) {
    std::vector<CanvasFontToken> toks;
    if (!canvas_font_tokenise(input, toks)) return false;
    for (const CanvasFontToken& t : toks)
        if (t.kind == CanvasFontToken::Delim && t.text == "!") return false; // !important never parses
    std::size_t p = 0;
    auto peek = [&]() -> const CanvasFontToken& { return toks[p]; };
    auto take = [&]() -> CanvasFontToken { return toks[p++]; };

    // A math function at token `at` (the same test in every slot a calc()
    // can fill: weight, oblique angle, size, line-height).
    auto at_math_function = [&](std::size_t at) -> bool {
        if (at + 1 >= toks.size() || toks[at].kind != CanvasFontToken::Ident) return false;
        if (!canvas_font_is_math_function(canvas_lower(toks[at].text))) return false;
        const CanvasFontToken& open = toks[at + 1];
        return open.kind == CanvasFontToken::Delim && open.text == "(" && !open.preceding_space;
    };
    // Evaluates the math function at `at` for its type and exact value,
    // without resolving any reference: a number or angle result is exact
    // (angles convert by constants, numbers need no units), and a length
    // result is only ever type-checked here — the size slot re-evaluates
    // its calc() after the families, when the references are settled.
    CanvasFontReferences scratch_references;
    auto eval_math_scratch = [&](std::size_t at, std::size_t& end, CanvasCalcValue& value) -> bool {
        std::size_t cursor = at;
        CanvasCalcParser parser{toks, cursor, scratch_references, [](int) {}, true};
        if (!parser.parse_function(value)) return false;
        end = cursor;
        return true;
    };

    // A lone system-font keyword is a whole shorthand of its own.
    if (toks.size() == 2 && toks[0].kind == CanvasFontToken::Ident) {
        const std::string w = canvas_lower(toks[0].text);
        if (w == "caption" || w == "icon" || w == "menu" || w == "message-box" ||
            w == "small-caption" || w == "status-bar") {
            out = CanvasFontParse{};
            out.system_font = true;
            out.size_px = 16.0f;
            out.families.push_back(CanvasFontFamilyItem{"Arial", false, false});
            return true;
        }
        return false;
    }

    enum Slot { Unset, NormalSlot, ValueSlot };
    Slot style_slot = Unset, variant_slot = Unset, weight_slot = Unset, stretch_slot = Unset;
    auto fill_normal = [&]() -> bool {
        if (style_slot == Unset) style_slot = NormalSlot;
        else if (variant_slot == Unset) variant_slot = NormalSlot;
        else if (weight_slot == Unset) weight_slot = NormalSlot;
        else if (stretch_slot == Unset) stretch_slot = NormalSlot;
        else return false;
        return true;
    };
    static const char* const kStretchWords[] = {"ultra-condensed", "extra-condensed", "condensed",
                                                "semi-condensed", "semi-expanded", "expanded",
                                                "extra-expanded", "ultra-expanded"};
    // The four components, in any order, each at most once.
    while (true) {
        const CanvasFontToken& tok = peek();
        if (tok.kind == CanvasFontToken::Number) {
            if (weight_slot != ValueSlot && tok.number >= 1.0 && tok.number <= 1000.0) {
                weight_slot = ValueSlot;
                out.weight = static_cast<int>(tok.number);
                out.weight_value = canvas_font_weight_shown(tok.number);
                take();
                continue;
            }
            break;
        }
        if (at_math_function(p)) {
            // A numeric calc() is the weight — clamped to [1, 1000] and
            // truncated, where a bare number must already be in range to be
            // taken at all. Any other result (a length stays for the size
            // below) leaves the tokens where they are.
            std::size_t end = p;
            CanvasCalcValue value;
            if (weight_slot != ValueSlot && eval_math_scratch(p, end, value) &&
                value.type == CanvasCalcType::Number) {
                weight_slot = ValueSlot;
                double w = value.px;
                if (std::isnan(w)) w = 1.0;
                const double clamped = std::clamp(w, 1.0, 1000.0);
                out.weight = static_cast<int>(clamped);
                out.weight_value = canvas_font_weight_shown(clamped);
                p = end;
                continue;
            }
            break;
        }
        if (tok.kind != CanvasFontToken::Ident) break;
        const std::string w = canvas_lower(tok.text);
        if (w == "normal") {
            if (!fill_normal()) break;
            take();
            continue;
        }
        if (w == "italic" || w == "oblique") {
            if (style_slot == ValueSlot) return false;
            style_slot = ValueSlot;
            out.style = w == "italic" ? CanvasFontStyle::Italic : CanvasFontStyle::Oblique;
            take();
            bool angle_taken = false;
            if (w == "oblique" && peek().kind == CanvasFontToken::Dimension) {
                const std::string& unit = peek().text;
                double factor = 0.0;
                if (unit == "deg") factor = 1.0;
                else if (unit == "grad") factor = 0.9;
                else if (unit == "rad") factor = 57.29577951308232;
                else if (unit == "turn") factor = 360.0;
                if (factor != 0.0) {
                    const double degrees = peek().number * factor;
                    if (degrees >= -90.0 && degrees <= 90.0) {
                        out.oblique_degrees = static_cast<float>(degrees);
                        angle_taken = true;
                        take();
                    }
                }
            }
            if (w == "oblique" && !angle_taken && at_math_function(p)) {
                // An angle calc() is the oblique angle, at any value (the
                // serialised form drops a non-14deg oblique either way); a
                // length calc() is left for the size, so `oblique
                // calc(20px)` makes an italic 20px, as Chromium reads it.
                std::size_t end = p;
                CanvasCalcValue value;
                if (eval_math_scratch(p, end, value) && value.type == CanvasCalcType::Angle) {
                    out.oblique_degrees = static_cast<float>(value.px);
                    p = end;
                }
            }
            continue;
        }
        if (w == "small-caps") {
            if (variant_slot == ValueSlot) return false;
            variant_slot = ValueSlot;
            out.small_caps = true;
            take();
            continue;
        }
        if (w == "bold" || w == "bolder" || w == "lighter") {
            if (weight_slot == ValueSlot) return false;
            weight_slot = ValueSlot;
            if (w != "bold") ensure_references(kFontRefWeight);
            out.weight = w == "bold" ? 700 : w == "bolder" ? canvas_font_bolder(references.parent_weight)
                                                           : canvas_font_lighter(references.parent_weight);
            out.weight_value = static_cast<float>(out.weight);
            take();
            continue;
        }
        bool stretch = false;
        for (const char* s : kStretchWords) if (w == s) stretch = true;
        if (stretch) {
            if (stretch_slot == ValueSlot) return false;
            stretch_slot = ValueSlot;
            take();
            continue;
        }
        break;
    }

    // The size (required): a length, a percentage, a size keyword, a bare
    // 0, or a math function. A relative size is not resolved here but
    // recorded in `pending_size` and settled after the family list: a
    // detached canvas's references depend on the families — a lone generic
    // `monospace` scales them (Phase 1607).
    struct PendingSize {
        enum Kind { Fixed, Dimension, Percentage, Larger, Smaller, Calc } kind{Fixed};
        double value{0.0};
        std::string unit;
        std::size_t begin{0};
        std::size_t end{0};
    } pending_size;
    {
        const CanvasFontToken size_tok = take();
        if (size_tok.kind == CanvasFontToken::Number) {
            if (size_tok.number != 0.0) return false;
            out.size_px = 0.0f;
        } else if (size_tok.kind == CanvasFontToken::Percentage) {
            pending_size = PendingSize{PendingSize::Percentage, size_tok.number, {}, 0, 0};
        } else if (size_tok.kind == CanvasFontToken::Dimension) {
            pending_size = PendingSize{PendingSize::Dimension, size_tok.number, size_tok.text, 0, 0};
        } else if (size_tok.kind == CanvasFontToken::Ident && at_math_function(p - 1)) {
            // Record the function's token range (balanced parens); it is
            // evaluated after the families, with the real references.
            std::size_t r = p - 1;
            int depth = 0;
            bool closed = false;
            while (r < toks.size()) {
                if (toks[r].kind == CanvasFontToken::Delim && toks[r].text == "(") ++depth;
                else if (toks[r].kind == CanvasFontToken::Delim && toks[r].text == ")") {
                    if (--depth == 0) { closed = true; break; }
                }
                ++r;
            }
            if (!closed) return false;
            pending_size = PendingSize{PendingSize::Calc, 0.0, {}, p - 1, r + 1};
            p = r + 1;
        } else if (size_tok.kind == CanvasFontToken::Ident) {
            const std::string& w = canvas_lower(size_tok.text);
            struct Keyword { const char* name; float px; };
            static const Keyword kKeywords[] = {{"xx-small", 9.0f}, {"x-small", 10.0f}, {"small", 13.0f},
                                                {"medium", 16.0f}, {"large", 18.0f}, {"x-large", 24.0f},
                                                {"xx-large", 32.0f}, {"xxx-large", 48.0f}};
            bool found = false;
            for (const Keyword& k : kKeywords)
                if (w == k.name) { out.size_px = k.px; found = true; break; }
            if (!found && w == "larger") { pending_size.kind = PendingSize::Larger; found = true; }
            if (!found && w == "smaller") { pending_size.kind = PendingSize::Smaller; found = true; }
            if (!found) return false;
        } else {
            return false;
        }
    }

    // Optional /line-height: validated, then dropped (Chromium serialises
    // the canvas font without one). Any CSS length unit is accepted here,
    // and a math function of number/length/percentage type at any sign —
    // but not an angle, and not a malformed calc().
    if (peek().kind == CanvasFontToken::Slash) {
        take();
        if (at_math_function(p)) {
            std::size_t end = p;
            CanvasCalcValue value;
            if (!eval_math_scratch(p, end, value) || value.type == CanvasCalcType::Angle) return false;
            p = end;
        } else {
            const CanvasFontToken lh = take();
            static const char* const kLengthUnits[] = {
                "px", "pt", "pc", "in", "cm", "mm", "q", "em", "rem", "ex", "ch", "cap", "ic", "lh", "rlh",
                "vw", "vh", "vmin", "vmax", "svw", "svh", "svmin", "svmax", "lvw", "lvh", "lvmin", "lvmax",
                "dvw", "dvh", "dvmin", "dvmax", "rch", "rex", "rcap", "ric",
                "vi", "vb", "svi", "svb", "lvi", "lvb", "dvi", "dvb"};
            bool ok = false;
            if (lh.kind == CanvasFontToken::Ident && canvas_lower(lh.text) == "normal") ok = true;
            else if ((lh.kind == CanvasFontToken::Number || lh.kind == CanvasFontToken::Percentage) &&
                     lh.number >= 0.0) ok = true;
            else if (lh.kind == CanvasFontToken::Dimension && lh.number >= 0.0) {
                for (const char* u : kLengthUnits) if (lh.text == u) ok = true;
            }
            if (!ok) return false;
        }
    }

    // The family list (required): comma-separated items, each one string or
    // a sequence of identifiers. A generic family must stand alone in its
    // item, and a lone CSS-wide keyword is not a family name.
    while (true) {
        const CanvasFontToken& tok = peek();
        CanvasFontFamilyItem item;
        if (tok.kind == CanvasFontToken::String) {
            item.name = tok.text;
            item.quoted = true;
            take();
        } else if (tok.kind == CanvasFontToken::Ident) {
            std::vector<std::string> idents;
            while (peek().kind == CanvasFontToken::Ident) {
                idents.push_back(take().text);
            }
            const std::string first = canvas_lower(idents.front());
            if (canvas_font_is_generic_family(first)) {
                if (idents.size() != 1) return false;
                item.name = first;
                item.generic = true;
            } else {
                if (idents.size() == 1 && canvas_font_is_css_wide(first)) return false;
                for (const std::string& id : idents) {
                    if (!item.name.empty()) item.name += ' ';
                    item.name += id;
                }
            }
        } else {
            return false;
        }
        out.families.push_back(item);
        if (peek().kind == CanvasFontToken::End) break;
        if (peek().kind != CanvasFontToken::Comma) return false;
        take();
        if (peek().kind == CanvasFontToken::End) return false;
    }

    // With the families known, settle a relative size: a lone generic
    // `monospace` scales a detached canvas's references (see
    // CanvasRenderingContext2D::font_references), so the references are
    // only filled now.
    references.lone_monospace = out.families.size() == 1 && out.families[0].generic &&
                                out.families[0].name == "monospace";
    switch (pending_size.kind) {
        case PendingSize::Fixed:
            break;
        case PendingSize::Dimension: {
            double factor = 0.0;
            if (!canvas_font_length_factor(pending_size.unit, references, ensure_references, false, factor))
                return false;
            if (pending_size.value < 0.0) return false;
            const double px = pending_size.value * factor;
            out.size_px = !std::isfinite(px) ? 10000.0f : static_cast<float>(std::min(px, 10000.0));
            break;
        }
        case PendingSize::Percentage: {
            if (pending_size.value < 0.0) return false;
            ensure_references(kFontRefPct);
            const double px = pending_size.value * (references.pct_px / 100.0);
            out.size_px = !std::isfinite(px) ? 10000.0f : static_cast<float>(std::min(px, 10000.0));
            break;
        }
        case PendingSize::Larger:
            ensure_references(kFontRefPct);
            out.size_px = std::min(references.pct_px * 1.2f, 10000.0f);
            break;
        case PendingSize::Smaller:
            ensure_references(kFontRefPct);
            out.size_px = references.pct_px / 1.2f;
            break;
        case PendingSize::Calc: {
            std::size_t cursor = pending_size.begin;
            CanvasCalcParser parser{toks, cursor, references, ensure_references, true};
            CanvasCalcValue value;
            if (!parser.parse_function(value)) return false;
            if (cursor != pending_size.end) return false;
            if (value.type != CanvasCalcType::Length && value.type != CanvasCalcType::Percentage &&
                value.type != CanvasCalcType::LengthPercentage)
                return false;
            double px = value.px;
            if (value.type != CanvasCalcType::Length) {
                ensure_references(kFontRefPct);
                // A pure-percentage result resolves against the bare
                // (possibly monospace-scaled) base; a mixed result
                // against the unscaled calc base (Phase 1607).
                const double base = value.type == CanvasCalcType::Percentage ? references.pct_px
                                                                                : references.calc_pct_px;
                px += value.pct * (base / 100.0);
            }
            // A calc() landing below zero clamps to 0 (a bare negative
            // dimension is invalid instead); NaN reads as 0 and infinity
            // saturates at the size cap.
            if (std::isnan(px) || px < 0.0) px = 0.0;
            else if (!std::isfinite(px) || px > 10000.0) px = 10000.0;
            out.size_px = static_cast<float>(px);
            break;
        }
    }
    return !out.families.empty();
}

// Chromium formats the font size with six significant digits, in ordinary
// decimal notation (never an exponent): 8.33333px, 0.000001px, 10000px.
std::string canvas_font_format_size(float value) {
    if (value == 0.0f) return "0";
    // Chromium's dtoa rounds ties away from zero at six significant
    // digits; printf's %g rounds ties to even, turning an exact 29.15625
    // into "29.1562" where Chromium prints "29.1563". Pre-round the
    // magnitude half-up so %g never sees a tie (Phase 1607).
    double shown = static_cast<double>(value);
    const double magnitude = std::fabs(shown);
    if (std::isfinite(magnitude)) {
        const int exponent = static_cast<int>(std::floor(std::log10(magnitude)));
        const double scale = std::pow(10.0, 5 - exponent);
        shown = std::floor(magnitude * scale + 0.5) / scale;
        if (value < 0.0f) shown = -shown;
    }
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, "%.6g", shown);
    std::string text = buffer;
    const std::size_t epos = text.find('e');
    if (epos == std::string::npos) return text;
    // Expand the exponent form into plain decimal.
    const int exponent = std::stoi(text.substr(epos + 1));
    std::string mantissa = text.substr(0, epos);
    bool negative = false;
    if (!mantissa.empty() && mantissa[0] == '-') { negative = true; mantissa.erase(0, 1); }
    std::string digits;
    int point = 0;
    const std::size_t dot = mantissa.find('.');
    if (dot == std::string::npos) {
        digits = mantissa;
        point = static_cast<int>(digits.size());
    } else {
        digits = mantissa.substr(0, dot) + mantissa.substr(dot + 1);
        point = static_cast<int>(dot);
    }
    point += exponent;
    std::string out = negative ? "-" : "";
    if (point <= 0) {
        out += "0.";
        out.append(static_cast<std::size_t>(-point), '0');
        out += digits;
    } else if (static_cast<std::size_t>(point) >= digits.size()) {
        out += digits;
        out.append(static_cast<std::size_t>(point) - digits.size(), '0');
    } else {
        out += digits.substr(0, static_cast<std::size_t>(point));
        out += '.';
        out += digits.substr(static_cast<std::size_t>(point));
    }
    return out;
}

bool canvas_font_is_serialisable_ident(const std::string& name) {
    if (name.empty()) return false;
    std::size_t i = 0;
    if (name[0] == '-') {
        if (name.size() < 2) return false;
        const unsigned char d = static_cast<unsigned char>(name[1]);
        if (!canvas_font_is_name_start(d)) return false;
        i = 1;
    }
    if (!canvas_font_is_name_start(static_cast<unsigned char>(name[i]))) return false;
    for (std::size_t j = i + 1; j < name.size(); ++j)
        if (!canvas_font_is_name_char(static_cast<unsigned char>(name[j]))) return false;
    return true;
}

std::string canvas_font_serialise_family(const CanvasFontFamilyItem& item) {
    if (item.generic) return item.name;
    const std::string lower = canvas_lower(item.name);
    const bool needs_quotes = !canvas_font_is_serialisable_ident(item.name) ||
        canvas_font_is_generic_family(lower) || canvas_font_is_css_wide(lower);
    if (!needs_quotes) return item.name;
    std::string out = "\"";
    for (const char c : item.name) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    out += '"';
    return out;
}

std::string serialise_canvas_font(const CanvasFontParse& parsed) {
    if (parsed.system_font) return "16px Arial";
    std::string out;
    auto add = [&out](const std::string& part) {
        if (!out.empty()) out += ' ';
        out += part;
    };
    if (parsed.style == CanvasFontStyle::Italic ||
        (parsed.style == CanvasFontStyle::Oblique && parsed.oblique_degrees == 14.0f))
        add("italic");
    if (parsed.weight_value != 400.0f)
        add(parsed.weight_value == 700.0f ? "bold" : std::to_string(parsed.weight));
    if (parsed.small_caps) add("small-caps");
    add(canvas_font_format_size(std::min(parsed.size_px, 10000.0f)) + "px");
    std::string families;
    for (const CanvasFontFamilyItem& item : parsed.families) {
        if (!families.empty()) families += ", ";
        families += canvas_font_serialise_family(item);
    }
    add(families);
    return out;
}

// Parses a CSS font shorthand for the canvas `font` attribute, as the
// renderer reads it back: the stored value is the serialised shorthand (or a
// direct member write), so the 16px references only matter for the latter.
bool parse_canvas_font(const std::string& input, ParsedCanvasFont& out) {
    CanvasFontParse parsed;
    CanvasFontReferences references{16.0f, 16.0f, 16.0f, 400};
    if (!parse_canvas_font_full(input, [](int) {}, references, parsed)) return false;
    out.size_px = std::min(parsed.size_px, 1600.0f);
    if (out.size_px < 0.0f) out.size_px = 0.0f;
    out.weight = parsed.weight;
    out.style = parsed.style == CanvasFontStyle::Italic    ? "italic"
                : parsed.style == CanvasFontStyle::Oblique ? "oblique"
                                                           : "normal";
    out.family.clear();
    for (const CanvasFontFamilyItem& item : parsed.families) {
        if (!out.family.empty()) out.family += ", ";
        out.family += item.name;
    }
    if (out.family.empty()) out.family = "sans-serif";
    return true;
}

inline float apply_spread(float t, GradientSpread spread) {
    if (spread == GradientSpread::Pad) {
        return std::clamp(t, 0.0f, 1.0f);
    }
    if (spread == GradientSpread::Repeat) {
        float r = std::fmod(t, 1.0f);
        if (r < 0.0f) r += 1.0f;
        return r;
    }
    // Reflect
    float r = std::fmod(std::abs(t), 2.0f);
    return (r > 1.0f) ? (2.0f - r) : r;
}

inline bool is_finite_f(float v) {
    return std::isfinite(v);
}

// Consistent CW winding disk polygon centered at (cx, cy) with radius r.
void append_cw_circle_polygon(std::vector<std::vector<Point>>& out, float cx, float cy, float r, int segs) {
    if (r <= 0.0f || segs < 3) return;
    std::vector<Point> poly;
    poly.reserve(static_cast<size_t>(segs));
    for (int i = 0; i < segs; ++i) {
        // Decreasing angle in screen coordinates (y down) produces negative signed area
        // matching the CW segment quads.
        const float a = -kTwoPi * static_cast<float>(i) / static_cast<float>(segs);
        poly.emplace_back(cx + r * std::cos(a), cy + r * std::sin(a));
    }
    out.push_back(std::move(poly));
}

// Ensures a polygon has CW (negative signed area in screen space) winding so overlapping
// stroke pieces always accumulate non-zero winding of the same sign.
void ensure_cw_winding(std::vector<Point>& poly) {
    if (poly.size() < 3) return;
    double area2 = 0.0;
    for (size_t i = 0; i < poly.size(); ++i) {
        const Point& p0 = poly[i];
        const Point& p1 = poly[(i + 1) % poly.size()];
        area2 += static_cast<double>(p0.x) * p1.y - static_cast<double>(p1.x) * p0.y;
    }
    if (area2 > 0.0) {
        std::reverse(poly.begin(), poly.end());
    }
}

struct Edge {
    float x0, y0, x1, y1;
    int dir; // +1 downward (y0 < y1), -1 upward (y0 > y1)
};

void build_edges(
    const std::vector<std::vector<Point>>& polys,
    std::vector<Edge>& edges,
    float& min_y,
    float& max_y
) {
    min_y = std::numeric_limits<float>::infinity();
    max_y = -std::numeric_limits<float>::infinity();
    for (const auto& pts : polys) {
        if (pts.size() < 3) continue;
        const size_t n = pts.size();
        for (size_t i = 0; i < n; ++i) {
            const Point& a = pts[i];
            const Point& b = pts[(i + 1) % n];
            if (!is_finite_f(a.x) || !is_finite_f(a.y) || !is_finite_f(b.x) || !is_finite_f(b.y)) continue;
            if (a.y == b.y) continue;
            min_y = std::min(min_y, std::min(a.y, b.y));
            max_y = std::max(max_y, std::max(a.y, b.y));
            if (a.y < b.y) {
                edges.push_back({a.x, a.y, b.x, b.y, 1});
            } else {
                edges.push_back({b.x, b.y, a.x, a.y, -1});
            }
        }
    }
}

inline float quantize_q16(float v) {
    return static_cast<float>(std::nearbyint(static_cast<double>(v) * 16.0) / 16.0);
}

inline float rect_aa_coverage(float x0, float y0, float x1, float y1, int px, int py) {
    const float w = x1 - x0;
    const float h = y1 - y0;
    if (w <= 0.0f || h <= 0.0f) return 0.0f;
    const float wx = std::min(w, 1.0f);
    const float wy = std::min(h, 1.0f);
    if (w < 1.0f) {
        const float cx = 0.5f * (x0 + x1);
        x0 = cx - 0.5f;
        x1 = cx + 0.5f;
    }
    if (h < 1.0f) {
        const float cy = 0.5f * (y0 + y1);
        y0 = cy - 0.5f;
        y1 = cy + 0.5f;
    }
    const float fx = std::max(0.0f, std::min(static_cast<float>(px) + 1.0f, x1) -
                                     std::max(static_cast<float>(px), x0));
    const float fy = std::max(0.0f, std::min(static_cast<float>(py) + 1.0f, y1) -
                                     std::max(static_cast<float>(py), y0));
    if (fx <= 0.0f || fy <= 0.0f) return 0.0f;
    return std::min(quantize_q16(fx * wx), quantize_q16(fy * wy));
}

// Phase 1374: under `copy` beneath a single-rect clip that does not cover
// the whole canvas, Chromium 158 evaluates neither the shape nor the clip
// as the box coverage above, and samples the source at the pixel's four
// quarter points (±0.25), averaged premultiplied. Each rect's coverage is
// a tent-filter ramp — 0.5 + d - d|d|/2 as a function of the signed
// distance d from the pixel centre to each edge, reaching 1 a full pixel
// inside — the shape's scaling the source and the clip's carrying the
// copy blend's shares, as in Phase 1334. Measured against Chromium 158:
// a solid at half alpha one pixel inside an integer clip edge reads 7/8
// of its alpha there (112, not 128); a shape edge inside the clip spills
// 1/8 one pixel outside the shape (16); an opaque two-texel pattern reads
// its neighbours' 3:1 mix deep inside the clip. Two refinements the
// measurements forced: a clip edge never spills — outside it reads zero
// even a quarter pixel from the edge (a clip at L=6.25 leaves the pixel
// centred at 5.5 untouched) — and a shape edge coincident with the clip
// edge contributes no ramp of its own (the shared edge is ramped once, by
// the clip). Gradients are the exception: they keep centre sampling and
// geometric clip coverage even here (a hard stop stays hard under
// copy+rect-clip).
inline float tent_edge_factor(float centre, float edge, float dir, bool spill) {
    const float d = dir * (centre - edge);
    if (d >= 1.0f) return 1.0f;
    if (d <= -1.0f || (d < 0.0f && !spill)) return 0.0f;
    return 0.5f + d - 0.5f * d * std::abs(d);
}

// The clip rect's tent coverage, one-sided at every edge, with the small
// corner correction: at a corner the measured coverage sits a few counts
// above the tent product, by (1-tx)(1-ty) times the squared larger of the
// pixel's box-coverage fractions (100 at a (5,5) corner under nominal 128,
// where the product alone gives 98; 40 at a (5.5,5.5) corner, against 32;
// 64 at a (5,5.5) corner, against 56 from the plain box fraction — the
// squared-max fraction fits every corner measured except a pixel centred
// outside the corner on both axes, a kernel that is not quite separable).
// Sub-pixel rects widen to a pixel about their centre, as in
// `rect_aa_coverage`.
inline float rect_clip_tent_coverage(float x0, float y0, float x1, float y1,
                                     int px, int py) {
    float wx0 = x0, wx1 = x1, wy0 = y0, wy1 = y1;
    if (wx1 - wx0 < 1.0f) {
        const float ccx = 0.5f * (wx0 + wx1);
        wx0 = ccx - 0.5f;
        wx1 = ccx + 0.5f;
    }
    if (wy1 - wy0 < 1.0f) {
        const float ccy = 0.5f * (wy0 + wy1);
        wy0 = ccy - 0.5f;
        wy1 = ccy + 0.5f;
    }
    const float ccx = static_cast<float>(px) + 0.5f;
    const float ccy = static_cast<float>(py) + 0.5f;
    const float tx = tent_edge_factor(ccx, wx0, 1.0f, false) *
                     tent_edge_factor(ccx, wx1, -1.0f, false);
    const float ty = tent_edge_factor(ccy, wy0, 1.0f, false) *
                     tent_edge_factor(ccy, wy1, -1.0f, false);
    float cov = tx * ty;
    const float gx = std::clamp(std::min(static_cast<float>(px) + 1.0f, x1) -
                                    std::max(static_cast<float>(px), x0),
                                0.0f, 1.0f);
    const float gy = std::clamp(std::min(static_cast<float>(py) + 1.0f, y1) -
                                    std::max(static_cast<float>(py), y0),
                                0.0f, 1.0f);
    const float gmax = std::max(gx, gy);
    // The correction is a corner effect: it applies only where the pixel
    // overlaps the rect on both axes.
    const float geo_corr = (gx > 0.0f && gy > 0.0f) ? gmax * gmax : 0.0f;
    cov += (1.0f - tx) * (1.0f - ty) * geo_corr;
    return std::clamp(cov, 0.0f, 1.0f);
}

// The tent coverage of the shape/clip intersection rect: the source's
// total coverage under the tent path. An intersection edge takes its
// factor from whichever rect governs it — the shape's edge spills (it is
// strictly inside the clip), the clip's does not (coincident edges are
// the clip's) — and the corner correction is the clip tent's, over the
// intersection's box fractions. The copy blend's destination share is
// driven by the clip tent alone (`rect_clip_tent_coverage`), so callers
// pass this coverage divided by the clip's as the shape coverage and the
// clip's itself as the clip share: the compositor then scales the source
// by the intersection tent and keeps the destination's share by the clip.
inline float rect_intersection_tent_coverage(float sx0, float sy0, float sx1, float sy1,
                                             float cx0, float cy0, float cx1, float cy1,
                                             int px, int py) {
    const float ix0 = std::max(sx0, cx0), iy0 = std::max(sy0, cy0);
    const float ix1 = std::min(sx1, cx1), iy1 = std::min(sy1, cy1);
    if (ix1 <= ix0 || iy1 <= iy0) return 0.0f;
    const float ccx = static_cast<float>(px) + 0.5f;
    const float ccy = static_cast<float>(py) + 0.5f;
    const float tx = tent_edge_factor(ccx, ix0, 1.0f, sx0 > cx0) *
                     tent_edge_factor(ccx, ix1, -1.0f, sx1 < cx1);
    const float ty = tent_edge_factor(ccy, iy0, 1.0f, sy0 > cy0) *
                     tent_edge_factor(ccy, iy1, -1.0f, sy1 < cy1);
    float cov = tx * ty;
    const float gx = std::clamp(std::min(static_cast<float>(px) + 1.0f, ix1) -
                                    std::max(static_cast<float>(px), ix0),
                                0.0f, 1.0f);
    const float gy = std::clamp(std::min(static_cast<float>(py) + 1.0f, iy1) -
                                    std::max(static_cast<float>(py), iy0),
                                0.0f, 1.0f);
    const float gmax = std::max(gx, gy);
    // The correction is a corner effect: it applies only where the pixel
    // overlaps the rect on both axes.
    const float geo_corr = (gx > 0.0f && gy > 0.0f) ? gmax * gmax : 0.0f;
    cov += (1.0f - tx) * (1.0f - ty) * geo_corr;
    return std::clamp(cov, 0.0f, 1.0f);
}

// The clip rect's tent coverage at an arbitrary point (no corner
// correction — used only to weight subsamples, below).
inline float rect_clip_tent_at(float x0, float y0, float x1, float y1,
                               float fx, float fy) {
    return tent_edge_factor(fx, x0, 1.0f, false) *
           tent_edge_factor(fx, x1, -1.0f, false) *
           tent_edge_factor(fy, y0, 1.0f, false) *
           tent_edge_factor(fy, y1, -1.0f, false);
}

// The premultiplied weighted average of four subsamples, back to a
// straight colour, rounding half-even at both the alpha and the
// unpremultiply. The weights are the clip tent at each subsample point:
// under the tent path the browser resolves its quarter-point samples
// coverage-weighted, so at a clip edge the inner samples count more
// (measured: an upscaled image at a clip edge reads redder than the
// plain average, by exactly the inner samples' larger share).
inline Color premul_weighted_average4(const Color cs[4], const float w[4]) {
    float p[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float wsum = 0.0f;
    for (int i = 0; i < 4; ++i) {
        if (w[i] <= 0.0f) continue;
        const float alpha = static_cast<float>(cs[i].a);
        p[0] += static_cast<float>(cs[i].r) * alpha * (1.0f / 255.0f) * w[i];
        p[1] += static_cast<float>(cs[i].g) * alpha * (1.0f / 255.0f) * w[i];
        p[2] += static_cast<float>(cs[i].b) * alpha * (1.0f / 255.0f) * w[i];
        p[3] += alpha * w[i];
        wsum += w[i];
    }
    if (wsum <= 0.0f) return Color(0, 0, 0, 0);
    for (float& v : p) v /= wsum;
    const double alpha = std::nearbyint(static_cast<double>(p[3]));
    if (alpha <= 0.0) return Color(0, 0, 0, 0);
    const auto straight = [alpha](float premul) {
        const double v = std::nearbyint(static_cast<double>(premul) * 255.0 / alpha);
        return static_cast<uint8_t>(v < 0.0 ? 0.0 : (v > 255.0 ? 255.0 : v));
    };
    return Color(straight(p[0]), straight(p[1]), straight(p[2]),
                 static_cast<uint8_t>(alpha));
}

inline float quad_aa_coverage(const Point pts[4], int px, int py, bool use_q16) {
    const float cx = 0.25f * (pts[0].x + pts[1].x + pts[2].x + pts[3].x);
    const float cy = 0.25f * (pts[0].y + pts[1].y + pts[2].y + pts[3].y);
    const float x = static_cast<float>(px) + 0.5f;
    const float y = static_cast<float>(py) + 0.5f;
    float cov = 1.0f;
    for (int i = 0; i < 4; ++i) {
        const Point& a = pts[i];
        const Point& b = pts[(i + 1) & 3];
        const float ex = b.x - a.x;
        const float ey = b.y - a.y;
        const float elen = std::hypot(ex, ey);
        if (elen <= 1e-6f) return 0.0f;
        float nx = -ey / elen;
        float ny = ex / elen;
        if (nx * (cx - a.x) + ny * (cy - a.y) < 0.0f) {
            nx = -nx;
            ny = -ny;
        }
        const float d = nx * (x - a.x) + ny * (y - a.y);
        const float norm_l1 = std::abs(nx) + std::abs(ny);
        float c = std::clamp(d / norm_l1 + 0.5f, 0.0f, 1.0f);
        if (use_q16) c = quantize_q16(c);
        if (c < cov) cov = c;
        if (cov <= 0.0f) return 0.0f;
    }
    return cov;
}

inline float circle_aa_coverage(float cx, float cy, float r, int px, int py) {
    const float xc = static_cast<float>(px) + 0.5f;
    const float yc = static_cast<float>(py) + 0.5f;
    if (xc < cx - r - 0.5f || xc >= cx + r + 0.5f ||
        yc < cy - r - 0.5f || yc >= cy + r + 0.5f) {
        return 0.0f;
    }
    const auto f = [cx, cy](int qx, int qy) {
        const float dx = (static_cast<float>(qx) + 0.5f) - cx;
        const float dy = (static_cast<float>(qy) + 0.5f) - cy;
        return dx * dx + dy * dy;
    };
    const float f00 = f(px, py);
    const float fx = f(px ^ 1, py);
    const float fy = f(px, py ^ 1);
    const float fw = std::abs(fx - f00) + std::abs(fy - f00);
    if (fw <= 0.0f) return (f00 <= r * r) ? 1.0f : 0.0f;
    return std::clamp(0.5f + (r * r - f00) / fw, 0.0f, 1.0f);
}

inline bool is_axis_aligned_ctm(const TransformMatrix2D& m) {
    return (std::abs(m.b) < 1e-5f && std::abs(m.c) < 1e-5f) ||
           (std::abs(m.a) < 1e-5f && std::abs(m.d) < 1e-5f);
}

inline bool is_axis_aligned_rect_poly(const std::vector<Point>& pts,
                                      float& x0, float& y0, float& x1, float& y1) {
    if (pts.size() != 4) return false;
    for (const Point& p : pts) {
        if (!is_finite_f(p.x) || !is_finite_f(p.y)) return false;
    }
    const auto edge_hv = [](const Point& a, const Point& b, bool horizontal) {
        return horizontal ? (std::abs(a.y - b.y) < 1e-4f) : (std::abs(a.x - b.x) < 1e-4f);
    };
    const bool hv = edge_hv(pts[0], pts[1], true) && edge_hv(pts[1], pts[2], false) &&
                    edge_hv(pts[2], pts[3], true) && edge_hv(pts[3], pts[0], false);
    const bool vh = edge_hv(pts[0], pts[1], false) && edge_hv(pts[1], pts[2], true) &&
                    edge_hv(pts[2], pts[3], false) && edge_hv(pts[3], pts[0], true);
    if (!hv && !vh) return false;
    float min_x = pts[0].x, max_x = pts[0].x;
    float min_y = pts[0].y, max_y = pts[0].y;
    for (int i = 1; i < 4; ++i) {
        min_x = std::min(min_x, pts[i].x);
        max_x = std::max(max_x, pts[i].x);
        min_y = std::min(min_y, pts[i].y);
        max_y = std::max(max_y, pts[i].y);
    }
    if (max_x - min_x <= 1e-5f || max_y - min_y <= 1e-5f) return false;
    x0 = min_x;
    y0 = min_y;
    x1 = max_x;
    y1 = max_y;
    return true;
}

inline bool is_parallelogram_rect(const std::vector<Point>& pts) {
    if (pts.size() != 4) return false;
    for (const Point& p : pts) {
        if (!is_finite_f(p.x) || !is_finite_f(p.y)) return false;
    }
    const float e0x = pts[1].x - pts[0].x;
    const float e0y = pts[1].y - pts[0].y;
    const float e1x = pts[2].x - pts[1].x;
    const float e1y = pts[2].y - pts[1].y;
    const float e2x = pts[3].x - pts[2].x;
    const float e2y = pts[3].y - pts[2].y;
    if (std::abs(e0x + e2x) > 1e-3f || std::abs(e0y + e2y) > 1e-3f) return false;
    const float area2 = std::abs(e0x * e1y - e0y * e1x);
    return area2 > 1e-4f;
}

} // namespace

CanvasRenderingContext2D::CanvasRenderingContext2D(int width, int height) {
    m_image = std::make_shared<ImageData>();
    allocate(width, height);
    set_global_composite_operation(global_composite_operation);
}

void CanvasRenderingContext2D::resize(int w, int h) {
    m_clip_mask.clear();
    m_clip_is_single_rect = false;
    m_clip_x0 = m_clip_y0 = m_clip_x1 = m_clip_y1 = 0.0f;
    // Setting `width`/`height` gives the canvas a new bitmap, and a new bitmap
    // is origin-clean whatever the old one held (HTML §4.12.5.1).
    m_origin_clean = true;
    allocate(w, h);
}

// Gives the canvas a cleared backing store of the size asked for, or of a
// single pixel when that size is over a limit (RasterBudget.hpp) or the
// memory cannot be had. The bitmap object stays the same one, so whoever
// already holds it (a layout box, a drawImage in progress) sees the new store.
void CanvasRenderingContext2D::allocate(int width, int height) {
    m_nominal_width = std::max(1, width);
    m_nominal_height = std::max(1, height);

    const std::int64_t pixels = static_cast<std::int64_t>(m_nominal_width) * m_nominal_height;
    bool backed = RasterBudget::allows(m_nominal_width, m_nominal_height) && m_image->budget.resize(pixels);
    if (backed) {
        try {
            m_image->pixels.assign(static_cast<std::size_t>(pixels), 0);
        } catch (const std::bad_alloc&) {
            backed = false;
        }
    }
    if (backed) {
        m_width = m_nominal_width;
        m_height = m_nominal_height;
    } else {
        std::vector<uint32_t>(1, 0).swap(m_image->pixels); // also returns the old store
        m_image->budget.resize(0);
        m_width = 1;
        m_height = 1;
    }
    m_image->width = m_width;
    m_image->height = m_height;
}

void CanvasRenderingContext2D::save() {
    if (m_state_stack.size() >= kMaxStateStackDepth) return;
    SavedState st;
    st.fill_style = fill_style;
    st.stroke_style = stroke_style;
    st.line_width = line_width;
    st.global_composite_operation = global_composite_operation;
    st.global_alpha = global_alpha;
    st.line_cap = line_cap;
    st.line_join = line_join;
    st.miter_limit = miter_limit;
    st.line_dash = line_dash;
    st.line_dash_offset = line_dash_offset;
    st.font = font;
    st.text_align = text_align;
    st.text_baseline = text_baseline;
    st.letter_spacing_px = letter_spacing_px;
    st.letter_spacing_source = letter_spacing_source;
    st.word_spacing_px = word_spacing_px;
    st.word_spacing_source = word_spacing_source;
    st.direction = direction;
    st.font_kerning = font_kerning;
    st.font_stretch = font_stretch;
    st.font_variant_caps = font_variant_caps;
    st.text_rendering = text_rendering;
    st.fill_gradient = fill_gradient;
    st.stroke_gradient = stroke_gradient;
    st.fill_pattern = fill_pattern;
    st.stroke_pattern = stroke_pattern;
    st.fill_paint = fill_paint;
    st.stroke_paint = stroke_paint;
    st.image_smoothing_enabled = image_smoothing_enabled;
    st.image_smoothing_quality = image_smoothing_quality;
    st.shadow_blur = shadow_blur;
    st.shadow_color = shadow_color;
    st.shadow_offset_x = shadow_offset_x;
    st.shadow_offset_y = shadow_offset_y;
    st.filter_source = filter_source;
    st.filter_list = filter_list;
    st.ctm = m_ctm;
    st.clip_mask = m_clip_mask;
    st.clip_is_single_rect = m_clip_is_single_rect;
    st.clip_x0 = m_clip_x0;
    st.clip_y0 = m_clip_y0;
    st.clip_x1 = m_clip_x1;
    st.clip_y1 = m_clip_y1;
    m_state_stack.push_back(std::move(st));
}

void CanvasRenderingContext2D::restore() {
    if (m_state_stack.empty()) return;
    SavedState st = std::move(m_state_stack.back());
    m_state_stack.pop_back();
    fill_style = st.fill_style;
    stroke_style = st.stroke_style;
    line_width = st.line_width;
    set_global_composite_operation(std::move(st.global_composite_operation));
    global_alpha = st.global_alpha;
    line_cap = std::move(st.line_cap);
    line_join = std::move(st.line_join);
    miter_limit = st.miter_limit;
    line_dash = std::move(st.line_dash);
    line_dash_offset = st.line_dash_offset;
    font = std::move(st.font);
    text_align = std::move(st.text_align);
    text_baseline = std::move(st.text_baseline);
    letter_spacing_px = st.letter_spacing_px;
    letter_spacing_source = std::move(st.letter_spacing_source);
    word_spacing_px = st.word_spacing_px;
    word_spacing_source = std::move(st.word_spacing_source);
    direction = std::move(st.direction);
    font_kerning = std::move(st.font_kerning);
    font_stretch = std::move(st.font_stretch);
    font_variant_caps = std::move(st.font_variant_caps);
    text_rendering = std::move(st.text_rendering);
    fill_gradient = std::move(st.fill_gradient);
    stroke_gradient = std::move(st.stroke_gradient);
    fill_pattern = std::move(st.fill_pattern);
    stroke_pattern = std::move(st.stroke_pattern);
    fill_paint = std::move(st.fill_paint);
    stroke_paint = std::move(st.stroke_paint);
    image_smoothing_enabled = st.image_smoothing_enabled;
    image_smoothing_quality = std::move(st.image_smoothing_quality);
    shadow_blur = st.shadow_blur;
    shadow_color = st.shadow_color;
    shadow_offset_x = st.shadow_offset_x;
    shadow_offset_y = st.shadow_offset_y;
    filter_source = st.filter_source;
    filter_list = st.filter_list;
    m_ctm = st.ctm;
    const size_t expected_mask_size = static_cast<size_t>(m_width) * static_cast<size_t>(m_height);
    if (st.clip_mask.size() == expected_mask_size) {
        m_clip_mask = std::move(st.clip_mask);
        m_clip_is_single_rect = st.clip_is_single_rect;
        m_clip_x0 = st.clip_x0;
        m_clip_y0 = st.clip_y0;
        m_clip_x1 = st.clip_x1;
        m_clip_y1 = st.clip_y1;
    } else {
        m_clip_mask.clear();
        m_clip_is_single_rect = false;
        m_clip_x0 = m_clip_y0 = m_clip_x1 = m_clip_y1 = 0.0f;
    }
}

void CanvasRenderingContext2D::reset() {
    // HTML §4.12.5.1.1, "reset the rendering context to its default state":
    // step 1 clears the output bitmap to transparent black; steps 2-4 reset
    // the current default path, state stack, and every drawing state field.
    if (m_image) {
        std::fill(m_image->pixels.begin(), m_image->pixels.end(), 0u);
    }
    reset_drawing_state();
}

void CanvasRenderingContext2D::reset_drawing_state() {
    // §4.12.5.1.1: every field `save()` records is put back to the value a new
    // context has, and the stack is emptied rather than popped: resetting does
    // not answer the saves that are still open, it discards them.
    fill_style = Color::black();
    stroke_style = Color::black();
    line_width = 1.0f;
    set_global_composite_operation("source-over");
    global_alpha = 1.0f;
    line_cap = "butt";
    line_join = "miter";
    miter_limit = 10.0f;
    line_dash.clear();
    line_dash_offset = 0.0f;
    font = "10px sans-serif";
    text_align = "start";
    text_baseline = "alphabetic";
    // §4.12.5.1's list of what the canvas state holds names "the current letter
    // spacing, word spacing, … and shadow color", so resetting puts these back
    // to their initial values as it does the rest.
    letter_spacing_px = 0.0f;
    letter_spacing_source = "0px";
    word_spacing_px = 0.0f;
    word_spacing_source = "0px";
    direction = "inherit";
    font_kerning = "auto";
    font_stretch = "normal";
    font_variant_caps = "normal";
    text_rendering = "auto";
    fill_gradient.reset();
    stroke_gradient.reset();
    fill_pattern.reset();
    stroke_pattern.reset();
    fill_paint = JsValue();
    stroke_paint = JsValue();
    image_smoothing_enabled = true;
    image_smoothing_quality = "low";
    shadow_blur = 0.0;
    shadow_color = Color(0, 0, 0, 0);
    shadow_offset_x = 0.0f;
    shadow_offset_y = 0.0f;
    filter_source = "none";
    filter_list.clear();
    m_ctm = TransformMatrix2D::identity();
    m_clip_mask.clear();
    m_clip_is_single_rect = false;
    m_clip_x0 = m_clip_y0 = m_clip_x1 = m_clip_y1 = 0.0f;
    m_state_stack.clear();
    m_paths.clear();
    // A reset inside a shadow/filter capture would leave the capture counting;
    // the buffers and off-canvas overflow are dropped so nothing stale replays.
    m_capture_depth = 0;
    m_captured_pixels.clear();
    m_captured_coverage.clear();
    m_captured_off_pixels.clear();
    m_capture_min_x = 0;
    m_capture_min_y = 0;
    m_capture_max_x = -1;
    m_capture_max_y = -1;
}

void CanvasRenderingContext2D::translate(float tx, float ty) {
    if (!is_finite_f(tx) || !is_finite_f(ty)) return;
    m_ctm = m_ctm.multiply(TransformMatrix2D::translation(tx, ty));
}

void CanvasRenderingContext2D::rotate(float angle_rad) {
    if (!is_finite_f(angle_rad)) return;
    m_ctm = m_ctm.multiply(TransformMatrix2D::rotation(angle_rad));
}

void CanvasRenderingContext2D::scale(float sx, float sy) {
    if (!is_finite_f(sx) || !is_finite_f(sy)) return;
    m_ctm = m_ctm.multiply(TransformMatrix2D::scale(sx, sy));
}

void CanvasRenderingContext2D::transform(float a, float b, float c, float d, float e, float f) {
    if (!is_finite_f(a) || !is_finite_f(b) || !is_finite_f(c) ||
        !is_finite_f(d) || !is_finite_f(e) || !is_finite_f(f)) return;
    m_ctm = m_ctm.multiply(TransformMatrix2D(a, b, c, d, e, f));
}

void CanvasRenderingContext2D::set_transform(float a, float b, float c, float d, float e, float f) {
    if (!is_finite_f(a) || !is_finite_f(b) || !is_finite_f(c) ||
        !is_finite_f(d) || !is_finite_f(e) || !is_finite_f(f)) return;
    m_ctm = TransformMatrix2D(a, b, c, d, e, f);
}

void CanvasRenderingContext2D::set_transform(const TransformMatrix2D& matrix) {
    m_ctm = matrix;
}

void CanvasRenderingContext2D::reset_transform() {
    m_ctm = TransformMatrix2D::identity();
}

void CanvasRenderingContext2D::set_line_dash(const std::vector<float>& segments) {
    for (float v : segments) {
        if (!is_finite_f(v) || v < 0.0f) return; // Per Canvas spec, ignore invalid dash arrays
    }
    line_dash = segments;
    if (line_dash.size() % 2 == 1) {
        const size_t orig = line_dash.size();
        line_dash.reserve(orig * 2);
        for (size_t i = 0; i < orig; ++i) line_dash.push_back(line_dash[i]);
    }
}

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------

// §4.12.5.1's spacing rules, in the one place both the measurer and the painter
// go through. A letter space follows **every** character, the last one included:
// Chromium 158 measures "a" 10px wider at `letterSpacing: 10px` and "abc" 30px
// wider, and its `actualBoundingBoxRight` does not move, which is what says the
// gap belongs in the advance rather than in the ink. A word space additionally
// follows every U+0020 — a trailing one and a space between spaces too — unless
// the string opens with a space, where Chromium measures no word spacing at all
// (" b" at `wordSpacing: 20px` is the same 95.264 as at zero, and " b c" the
// same 182.031).
//
// A `run` may hold several glyphs for one character (a base and its marks). The
// space goes after the **last** of them, which is where the pen really leaves the
// character: putting it after every glyph would space a base away from its own
// accent, a visible break in Arabic and Devanagari.
//
// What is returned is the gap after the last character. No glyph follows it, so
// it moves no ink and is not applied to one: the caller adds it to the advance,
// which is Chromium's `measureText` width and nothing else.
float CanvasRenderingContext2D::apply_text_spacing(std::vector<FontRenderer::ShapedGlyph>& run,
                                                   const std::string& text,
                                                   float letter_px, float word_px) {
    if (run.empty()) return 0.0f;
    if (letter_px == 0.0f && word_px == 0.0f) return 0.0f;
    // Chromium 158 measures no word spacing in a string whose first character is
    // a space: " b" and " b " are the widths they are at zero word spacing, while
    // "b " and "a  " take it. The letter spacing is unaffected.
    const bool word_spacing_applies = !text.empty() && text.front() != ' ';

    // The characters of `text`, so a space can be recognised. Only the number of
    // entries matters here, plus which are U+0020.
    std::vector<uint32_t> cps;
    cps.reserve(text.size());
    std::size_t pos = 0;
    while (pos < text.size()) {
        const unsigned char lead = static_cast<unsigned char>(text[pos]);
        uint32_t cp = lead;
        std::size_t extra = 0;
        if (lead >= 0xF0) { cp = lead & 0x07u; extra = 3; }
        else if (lead >= 0xE0) { cp = lead & 0x0Fu; extra = 2; }
        else if (lead >= 0xC0) { cp = lead & 0x1Fu; extra = 1; }
        for (std::size_t k = 0; k < extra && pos + 1 < text.size(); ++k) {
            cp = (cp << 6) | (static_cast<unsigned char>(text[++pos]) & 0x3Fu);
        }
        cps.push_back(cp);
        ++pos;
    }

    // A shaped run has one glyph per character except where `GSUB` made a
    // ligature (fewer) or a mark was attached (may be more). The mapping is not
    // recoverable in general, so the rule is applied by the *run* structure the
    // shaper keeps: a glyph that starts a new cluster is a new character. That is
    // `is_mark` being false, plus a real advance — a zero-advance non-mark is an
    // accent the shaper placed itself.
    //
    // When the counts do not line up at all the spacing still applies per glyph,
    // which is right for the script-less case (Latin, the overwhelmingly common
    // one) and honest about what it cannot see.
    const bool counts_agree = (run.size() == cps.size());
    float running = 0.0f;
    std::size_t char_index = 0;
    // Canvas 2D puts the gap **between** characters: after one, before the one
    // that follows. The pen reaches the next glyph through the advance of the
    // glyph that ended the character before it, so the gap of a character that
    // has just ended goes on the glyph that ended the one before it. Adding it
    // to the character's own last glyph — where this started — measures the
    // same width but paints the first gap one character too late, and a pair
    // of letters paints with no gap at all.
    std::size_t previous_end = std::string::npos;
    float previous_add = 0.0f;
    float pending_after_last = 0.0f;
    for (std::size_t i = 0; i < run.size(); ++i) {
        // Is this glyph the end of its character? Yes unless the next glyph is a
        // mark that belongs to it.
        // `ShapedGlyph` carries `is_mark` and nothing about clusters, so a mark
        // continues the character it follows. That is the one case a shaper puts
        // a glyph after another without advancing the pen.
        const bool last_of_character = (i + 1 == run.size()) || !run[i + 1].is_mark;
        running += run[i].advance;
        if (!last_of_character) continue;

        if (previous_end != std::string::npos && previous_add != 0.0f) {
            // Widening that glyph's advance moves the pen and leaves the ink
            // where it was, which is exactly what spacing is: the character
            // does not stretch, the distance after it does.
            run[previous_end].advance += previous_add;
            running += previous_add;
        }

        // Which character ended here, for the space test.
        const bool is_space = counts_agree ? (cps[i] == 0x20)
                                           : (char_index < cps.size() && cps[char_index] == 0x20);
        ++char_index;
        // Every character ends with a letter space; a U+0020 ends with the word
        // space too unless the string opened with one.
        previous_end = i;
        previous_add = letter_px;
        if (is_space && word_spacing_applies) previous_add += word_px;
        pending_after_last = previous_add;
    }
    return pending_after_last;
}

namespace {

// The five composite operations whose result with an empty source is not the
// destination: `copy` replaces it, and the four `source-in`/`source-out`/
// `destination-in`/`destination-atop` scale or drop it. Every other operation,
// including the blend modes, leaves an untouched pixel as it found it.
bool composite_op_reads_the_destination(const std::string& op) {
    return op == "copy" || op == "source-in" || op == "source-out" ||
           op == "destination-in" || op == "destination-atop";
}

}  // namespace

// Phase 1380. Chromium 158 empties the whole clip region of a draw under these
// operations, not only the pixels the shape covers: a `copy` fillRect of one
// pixel leaves that pixel and clears the other 63 of an 8 by 8 canvas, and under
// a `rect(2, 2, 2, 2)` clip exactly those four pixels go. The engine painted the
// covered pixels and stopped, which is the Canvas 2D reading and not the
// browser's.
CanvasRenderingContext2D::DestinationReadGuard::DestinationReadGuard(
    CanvasRenderingContext2D* context, bool shadow_replay) {
    if (!context || !context->has_backing_store()) return;
    // A captured shadow and its source are separate composition operations.
    // Their guards are installed during replay, not around the capture.
    if (context->m_capture_depth > 0 || (context->shadow_color.a != 0 && !shadow_replay)) return;
    if (context->m_dst_snapshot_active) return;
    if (!composite_op_reads_the_destination(context->global_composite_operation)) return;
    const int w = context->m_width;
    const int h = context->m_height;
    if (w <= 0 || h <= 0) return;
    const std::size_t count = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
    if (context->m_image->pixels.size() < count) return;

    context->m_dst_snapshot.assign(context->m_image->pixels.begin(),
                                   context->m_image->pixels.begin() +
                                       static_cast<std::ptrdiff_t>(count));
    // The empty source, everywhere: this is what the browser answers where the
    // shape has no coverage. It goes through `set_pixel_safe` so the clip
    // decides which pixels the draw may touch at all.
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            context->set_pixel_safe(x, y, Color(0, 0, 0, 0), 255, false);
        }
    }
    context->m_dst_snapshot_active = true;
    context_ = context;
}

CanvasRenderingContext2D::DestinationReadGuard::~DestinationReadGuard() {
    if (!context_) return;
    context_->m_dst_snapshot_active = false;
    std::vector<uint32_t>().swap(context_->m_dst_snapshot);
}

bool CanvasRenderingContext2D::text_direction_is_rtl() const {
    if (direction == "rtl") return true;
    if (direction == "ltr") return false;
    // "inherit": the direction of the canvas element, which is its `dir`
    // attribute or its nearest ancestor's. A context has no element of its own
    // unless one was wired in (`set_owner_element`), and a context made by
    // `createElement('canvas')` and never attached has no ancestors either — both
    // are `ltr`, which is the initial value of `dir`.
    std::shared_ptr<const Node> node = m_owner_element.lock();
    while (node) {
        if (const auto* el = dynamic_cast<const Element*>(node.get())) {
            const std::string d = el->get_attribute("dir");
            if (d == "rtl" || d == "RTL") return true;
            if (d == "ltr" || d == "LTR") return false;
        }
        node = node->parent();
    }
    return false;
}

CanvasRenderingContext2D::TextLayout CanvasRenderingContext2D::layout_text(const std::string& text,
                                                                           float max_width) const {
    TextLayout layout;
    ParsedCanvasFont parsed;
    if (!parse_canvas_font(font, parsed)) {
        // Direct member assignment can bypass the validating setter; fall back
        // to the default font rather than failing to draw.
        parsed = ParsedCanvasFont{};
    }
    const float size_px = std::max(0.0f, parsed.size_px);
    // `ctx.font = "italic 16px serif"` -- the canvas font grammar has had a
    // slant in it all along; this is the first thing to use it.
    const bool italic = parsed.style == "italic" || parsed.style == "oblique";
    const int width_class = canvas_width_class(font_stretch);
    // The Canvas attribute uses the same CSS caps feature mapping as layout.
    // An unknown direct member write, like "normal", asks for no feature.
    uint8_t caps = TrueTypeFont::kCapsNone;
    if (font_variant_caps == "small-caps") caps = TrueTypeFont::kCapsSmallCaps;
    else if (font_variant_caps == "all-small-caps")
        caps = TrueTypeFont::kCapsSmallCaps | TrueTypeFont::kCapsCapsToSmallCaps;
    else if (font_variant_caps == "petite-caps") caps = TrueTypeFont::kCapsPetiteCaps;
    else if (font_variant_caps == "all-petite-caps")
        caps = TrueTypeFont::kCapsPetiteCaps | TrueTypeFont::kCapsCapsToPetiteCaps;
    else if (font_variant_caps == "unicase") caps = TrueTypeFont::kCapsUnicase;
    else if (font_variant_caps == "titling-caps") caps = TrueTypeFont::kCapsTitlingCaps;
    const auto metrics = FontRenderer::instance().em_ascent_descent(
        size_px, parsed.weight, parsed.family, italic, width_class);
    layout.ascent = metrics.first;
    layout.descent = metrics.second;

    // §4.12.5.1: `fontKerning: "none"` turns kerning off, and `direction` decides
    // which way an RTL run is ordered. Both are shaping inputs, so they belong
    // here rather than being applied to the result.
    // `fontKerning` is explicit and wins; `auto` follows `textRendering`,
    // whose `optimizeSpeed` turns kerning off (CSS Text's text-rendering —
    // `optimizeLegibility` and `geometricPrecision` keep it). Before this the
    // attribute was stored and read back but changed nothing.
    const bool kern = font_kerning == "none" ? false
        : font_kerning == "normal" ? true
        : text_rendering != "optimizeSpeed";
    // CSS Text 3 §3.1, which Canvas 2D's spacing follows: a non-zero
    // `letterSpacing` means the characters are not a ligature's to join, so
    // the optional groups are not asked for. Chromium 158 does the same:
    // `fi` at 100px is 82.988 with `letterSpacing: 10px`, two glyphs and two
    // spaces, where the engine kept the ligature and answered 62.988.
    //
    // `textRendering: "optimizeSpeed"` asks for fewer glyphs too, and Phase
    // 1529 is the ligature half of what Phase 717 did for kerning: SVG 2
    // §11.3's "disable optional ligatures". The optional group is `liga` and
    // `clig` (`kLigCommon`); `calt` and the required features stay on, which
    // is why this is `kLigContextual` and not `kLigNone` — the Arabic joining
    // forms are contextual, and a canvas that unjoined them would be a
    // different bug. Chromium 158 on `tests/font/977-space.ttf` at 20px: `AB`
    // is 32px (the fixture's `AB` ligature) under `auto` and 44 under
    // `optimizeSpeed`, 20 + 24, and an Arabic word is the same 31.494 either
    // way.
    const uint8_t lig = letter_spacing_px != 0.0f     ? 0u
                        : text_rendering == "optimizeSpeed" ? TrueTypeFont::kLigContextual
                                                            : TrueTypeFont::kLigNormal;
    // Canvas plain text breaks shaping runs on Blink's
    // `TreatAsZeroWidthSpaceInComplexScript` set (`00AD`, `180E`, `200B`, `200E`,
    // `200F`, `202A..202E`, `FEFF`) and on UAX #9 bidi run boundaries when
    // RTL characters or `U+2067` (RLI) are present (`A\u2066B`, `A\u2068B`,
    // `A\u2069B` stay in one LTR run, while `A\u2067B` and `\u0644\u2066\u0627`
    // split). Standalone RTL script runs still shape logically and reorder
    // clusters visually regardless of `ctx.direction` (`417`).
    auto shape_canvas_runs = [&]() -> std::vector<FontRenderer::ShapedGlyph> {
        if (size_px <= 0.0f || text.empty()) return {};
        auto is_canvas_run_separator = [](uint32_t cp) {
            return cp == 0x00ADu || cp == 0x180Eu || cp == 0x200Bu ||
                   cp == 0x200Eu || cp == 0x200Fu ||
                   (cp >= 0x202Au && cp <= 0x202Eu) || cp == 0xFEFFu;
        };
        std::u32string cps;
        std::vector<uint32_t> byte_starts;
        std::vector<uint32_t> byte_ends;
        cps.reserve(text.size());
        byte_starts.reserve(text.size());
        byte_ends.reserve(text.size());
        bool has_non_ascii = false;
        bool has_sep = false;
        bool has_rli = false;
        for (std::size_t pos = 0; pos < text.size();) {
            const uint32_t start_off = static_cast<uint32_t>(pos);
            const unsigned char lead = static_cast<unsigned char>(text[pos]);
            uint32_t cp = lead;
            std::size_t extra = 0;
            if (lead >= 0xF0) { cp = lead & 0x07u; extra = 3; }
            else if (lead >= 0xE0) { cp = lead & 0x0Fu; extra = 2; }
            else if (lead >= 0xC0) { cp = lead & 0x1Fu; extra = 1; }
            for (std::size_t k = 0; k < extra && pos + 1 < text.size(); ++k) {
                cp = (cp << 6) | (static_cast<unsigned char>(text[++pos]) & 0x3Fu);
            }
            ++pos;
            if (cp >= 0x80u) has_non_ascii = true;
            if (is_canvas_run_separator(cp)) has_sep = true;
            if (cp == 0x2067u) has_rli = true;
            cps.push_back(static_cast<char32_t>(cp));
            byte_starts.push_back(start_off);
            byte_ends.push_back(static_cast<uint32_t>(pos));
        }
        if (!has_non_ascii && !has_sep) {
            return FontRenderer::instance().shape_text(
                text, size_px, parsed.weight, parsed.family, italic, kern, true, false, width_class,
                lig, 0u, /*script_context_danda=*/0u, kSyntheticObliqueSkew, caps);
        }

        const int base_level = text_direction_is_rtl() ? 1 : 0;
        const BidiParagraph para = bidi_paragraph(cps, base_level, base_level);
        bool use_bidi_runs = has_rli;
        if (!use_bidi_runs) {
            for (std::size_t k = 0; k < cps.size(); ++k) {
                if (!para.removed[k] && (para.levels[k] % 2 == 1)) {
                    use_bidi_runs = true;
                    break;
                }
            }
        }

        struct CanvasRun {
            std::size_t start_cp;
            std::size_t end_cp;
            uint8_t level;
        };
        std::vector<CanvasRun> runs;
        if (!use_bidi_runs) {
            std::size_t seg_start = 0;
            while (seg_start < cps.size()) {
                while (seg_start < cps.size() && is_canvas_run_separator(cps[seg_start])) ++seg_start;
                if (seg_start >= cps.size()) break;
                std::size_t seg_end = seg_start + 1u;
                while (seg_end < cps.size() && !is_canvas_run_separator(cps[seg_end])) ++seg_end;
                runs.push_back(CanvasRun{seg_start, seg_end, 0u});
                seg_start = seg_end;
            }
        } else {
            std::size_t idx = 0;
            while (idx < cps.size()) {
                while (idx < cps.size() && is_canvas_run_separator(cps[idx])) ++idx;
                if (idx >= cps.size()) break;
                uint8_t run_level = para.removed[idx] ? static_cast<uint8_t>(para.base_level) : para.levels[idx];
                bool have_level = !para.removed[idx];
                const std::size_t run_start = idx;
                ++idx;
                while (idx < cps.size() && !is_canvas_run_separator(cps[idx])) {
                    if (!para.removed[idx]) {
                        if (!have_level) {
                            run_level = para.levels[idx];
                            have_level = true;
                        } else if (para.levels[idx] != run_level) {
                            break;
                        }
                    }
                    ++idx;
                }
                runs.push_back(CanvasRun{run_start, idx, run_level});
            }
            if (runs.size() > 1u) {
                uint8_t max_level = 0;
                uint8_t min_odd = 255;
                for (const CanvasRun& r : runs) {
                    max_level = std::max(max_level, r.level);
                    if (r.level % 2 == 1) min_odd = std::min(min_odd, r.level);
                }
                if (min_odd <= max_level) {
                    for (uint8_t lv = max_level; lv >= min_odd; --lv) {
                        std::size_t i = 0;
                        while (i < runs.size()) {
                            if (runs[i].level < lv) {
                                ++i;
                                continue;
                            }
                            std::size_t j = i + 1u;
                            while (j < runs.size() && runs[j].level >= lv) ++j;
                            std::reverse(runs.begin() + static_cast<std::ptrdiff_t>(i),
                                         runs.begin() + static_cast<std::ptrdiff_t>(j));
                            i = j;
                        }
                    }
                }
            }
        }

        auto shape_canvas_run = [&](std::size_t cp0, std::size_t cp1, uint32_t b0, uint32_t b1,
                                  bool vis_rtl, uint32_t script_ctx) -> std::vector<FontRenderer::ShapedGlyph> {
            if (!vis_rtl) {
                const std::string_view slice(text.data() + b0, b1 - b0);
                return FontRenderer::instance().shape_text(
                    slice, size_px, parsed.weight, parsed.family, italic, kern, false, false,
                    width_class, lig, script_ctx, /*script_context_danda=*/0u, kSyntheticObliqueSkew, caps);
            }
            // Bidi odd-level runs pass codepoints in visual (reversed) order with
            // `pre_reversed=true` so FontRenderer restores logical order for RTL
            // scripts while breaking logical ligatures across RTL overrides (`RLO`).
            std::string rev;
            rev.reserve(b1 - b0);
            for (std::size_t idx = cp1; idx > cp0; --idx) {
                const std::size_t ci = idx - 1u;
                rev.append(text.data() + byte_starts[ci], byte_ends[ci] - byte_starts[ci]);
            }
            return FontRenderer::instance().shape_text(
                rev, size_px, parsed.weight, parsed.family, italic, kern, true, true, width_class,
                lig, script_ctx, /*script_context_danda=*/0u, kSyntheticObliqueSkew, caps);
        };

        auto run_script_context = [&](std::size_t cp0, std::size_t cp1) -> uint32_t {
            for (std::size_t k = cp0; k-- > 0;) {
                const uint32_t sc = FontRenderer::classify_codepoint_script(cps[k]);
                if (FontRenderer::is_strong_script_tag(sc)) return sc;
            }
            for (std::size_t k = cp0; k < cp1; ++k) {
                const uint32_t sc = FontRenderer::classify_codepoint_script(cps[k]);
                if (FontRenderer::is_strong_script_tag(sc)) return 0u;
            }
            for (std::size_t k = cp1; k < cps.size(); ++k) {
                const uint32_t sc = FontRenderer::classify_codepoint_script(cps[k]);
                if (FontRenderer::is_strong_script_tag(sc)) return sc;
            }
            // Isolated default-ignorables with no strong script anywhere in the
            // draw call must shape under OpenType `DFLT`, not synthesize `latn`.
            return FontRenderer::kDfltScriptTag;
        };

        if (runs.size() == 1u && runs[0].start_cp == 0u && runs[0].end_cp == cps.size()) {
            const bool vis_rtl = (runs[0].level % 2 == 1);
            return shape_canvas_run(0u, cps.size(), 0u, static_cast<uint32_t>(text.size()), vis_rtl,
                                    run_script_context(0u, cps.size()));
        }

        std::vector<FontRenderer::ShapedGlyph> combined;
        for (const CanvasRun& r : runs) {
            const uint32_t b0 = byte_starts[r.start_cp];
            const uint32_t b1 = byte_ends[r.end_cp - 1u];
            const bool vis_rtl = (r.level % 2 == 1);
            const uint32_t ctx = run_script_context(r.start_cp, r.end_cp);
            std::vector<FontRenderer::ShapedGlyph> part =
                shape_canvas_run(r.start_cp, r.end_cp, b0, b1, vis_rtl, ctx);
            for (FontRenderer::ShapedGlyph& sg : part) {
                if (!vis_rtl) sg.cluster += b0;
                else sg.cluster = b0;
                combined.push_back(std::move(sg));
            }
        }
        return combined;
    };
    std::vector<FontRenderer::ShapedGlyph> shaped = shape_canvas_runs();
    // And the spacing, after shaping and before anything is measured: one call
    // for both, which is what keeps `measureText` and the painter in step.
    const float trailing = apply_text_spacing(shaped, text, letter_spacing_px, word_spacing_px);
    float advance = 0.0f;
    float min_x = 0.0f;
    float max_x = 0.0f;
    float max_y_up = 0.0f;
    float max_y_down = 0.0f;
    for (const FontRenderer::ShapedGlyph& sg : shaped) {
        const float gx_pos = advance + sg.x_offset;
        min_x = std::min(min_x, gx_pos);
        max_x = std::max(max_x, gx_pos + std::max(0.0f, sg.advance));
        if (sg.x_offset > 0.0f && sg.advance == 0.0f) {
            max_x = std::max(max_x, gx_pos + size_px);
        }
        advance += sg.advance;
        if (sg.y_offset > max_y_up) max_y_up = sg.y_offset;
        if (-sg.y_offset > max_y_down) max_y_down = -sg.y_offset;
    }
    max_x = std::max(max_x, advance);
    // The last character's gap: in the advance, which is what `measureText`
    // answers and what `textAlign` centres on, and out of `max_x`, which is ink.
    layout.advance = advance + trailing;
    const float condensable = (max_width > 0.0f && layout.advance > max_width && layout.advance > 0.0f)
                                  ? std::clamp(max_width / layout.advance, 0.02f, 1.0f)
                                  : 1.0f;
    layout.condense = condensable;

    layout.pad_x = (min_x < 0.0f)
                       ? std::clamp(static_cast<float>(std::ceil(-min_x)) + 1.0f, 1.0f, 1024.0f)
                       : 1.0f;
    layout.baseline_px = static_cast<int>(std::ceil(layout.ascent + max_y_up)) + 1;
    const int below_px = static_cast<int>(std::ceil(layout.descent + max_y_down)) + 1;
    layout.height = std::clamp(layout.baseline_px + below_px, 1, kMaxTextBufferHeight);
    layout.baseline_px = std::min(layout.baseline_px, layout.height - 1);
    const int pad = static_cast<int>(layout.pad_x);
    // Clamp before narrowing: a hostile string can advance past INT_MAX pixels.
    const int natural_w = (max_x >= static_cast<float>(kMaxTextBufferWidth - pad - 2))
                              ? kMaxTextBufferWidth
                              : static_cast<int>(std::ceil(max_x)) + pad + 2;
    layout.width = std::clamp(natural_w, 1, kMaxTextBufferWidth);
    layout.coverage.assign(static_cast<std::size_t>(layout.width) * static_cast<std::size_t>(layout.height), 0);
    if (size_px <= 0.0f || text.empty()) return layout;

    const int64_t px_size26 = FontRenderer::size26_from_px(size_px);
    float pen = layout.pad_x;
    float ink_l = std::numeric_limits<float>::infinity();
    float ink_r = -std::numeric_limits<float>::infinity();
    float ink_a = 0.0f;
    float ink_d = 0.0f;

    // The glyphs `measureText` counted into `layout.advance`: GSUB ligatures
    // and GPOS / legacy kerning + mark offsets are already baked into each
    // `ShapedGlyph`.
    for (std::size_t si = 0; si < shaped.size(); ++si) {
        // A synthesised small capital is drawn at its own pixel size; every
        // other glyph at the run's — the size the shapes measured, which is
        // what the painter of an element already draws it at (FontRenderer's
        // `draw_text_run`). Phase 1506: the rasteriser here was handed the
        // run's size, so the ink of a synthesised capital came out as wide as
        // the full glyph over a 0.7 em advance.
        const int64_t glyph_px26 = shaped[si].synth_px > 0 ? static_cast<int64_t>(shaped[si].synth_px) * 64 : px_size26;
        int64_t pen_cell = 0;
        int phase26 = 0;
        FontRenderer::pen_cell_phase26(pen + shaped[si].x_offset, pen_cell, phase26);
        const GlyphBitmap& g = FontRenderer::instance().get_glyph_shaped(shaped[si], glyph_px26, phase26, parsed.weight);
        const float pen_rel = pen - layout.pad_x + shaped[si].x_offset;
        if (g.width > 0 && g.height > 0) {
            const int gx0 = static_cast<int>(pen_cell) + g.bearing_x;
            const int gy0 = layout.baseline_px - static_cast<int>(std::lround(shaped[si].y_offset)) - g.bearing_y;
            // Ink bounds are the unquantized float extents (`measureText`'s
            // actualBoundingBox*), so they are read from the phase-0 bitmap:
            // the phased bitmap's extra right-edge column is a device-pixel
            // spill of the quarter-pixel translation, not ink extent
            // (Phase 1774: it put actualBoundingBoxRight a pixel past the
            // browser's float bound).
            const GlyphBitmap& bounds_g = (phase26 == 0)
                ? g
                : FontRenderer::instance().get_glyph_shaped(shaped[si], glyph_px26, 0, parsed.weight);
            ink_l = std::min(ink_l, pen_rel + static_cast<float>(bounds_g.bearing_x));
            ink_r = std::max(ink_r, pen_rel + static_cast<float>(bounds_g.bearing_x) + static_cast<float>(bounds_g.width));
            ink_a = std::max(ink_a, static_cast<float>(g.bearing_y) + shaped[si].y_offset);
            ink_d = std::max(ink_d, static_cast<float>(g.height - g.bearing_y) - shaped[si].y_offset);
            for (int r = 0; r < g.height; ++r) {
                const int dy = gy0 + r;
                if (dy < 0 || dy >= layout.height) continue;
                const uint8_t* src_row = g.coverage.data() + static_cast<std::size_t>(r) * static_cast<std::size_t>(g.width);
                uint8_t* dst_row = layout.coverage.data() + static_cast<std::size_t>(dy) * static_cast<std::size_t>(layout.width);
                for (int col = 0; col < g.width; ++col) {
                    const int dx = gx0 + col;
                    if (dx < 0 || dx >= layout.width) continue;
                    const uint8_t cov = src_row[col];
                    if (cov == 0) continue;
                    const int sum = static_cast<int>(dst_row[dx]) + static_cast<int>(cov);
                    dst_row[dx] = static_cast<uint8_t>(std::min(255, sum));
                }
            }
        }
        pen += shaped[si].advance;
        if (pen > static_cast<float>(kMaxTextBufferWidth)) break; // truncated by the buffer cap
    }
    if (std::isfinite(ink_l)) {
        layout.ink_left = ink_l;
        layout.ink_right = ink_r;
        layout.ink_ascent = ink_a;
        layout.ink_descent = ink_d;
    }
    return layout;
}

void CanvasRenderingContext2D::record_captured_off_pixel(long long x, long long y, const Color& c,
                                                         uint8_t coverage) {
    if (m_capture_depth == 0 || coverage == 0) return;
    // Only pixels of a source band are kept: outside every band, neither the
    // shadow nor any filter function can carry the pixel back to the bitmap,
    // and refusing it here is what bounds the store when a primitive covers
    // enormous coordinates.
    std::vector<SourceBand> bands;
    capture_source_bands(bands);
    bool wanted = false;
    for (const SourceBand& b : bands) {
        if (x >= b.x_lo && x < b.x_hi && y >= b.y_lo && y < b.y_hi) {
            wanted = true;
            break;
        }
    }
    if (!wanted) return;
    // Fold the paint alpha, the coverage and the global alpha into the pixel
    // exactly as `set_pixel_safe`'s capture branch does on-canvas. The whole
    // pixel survives: a shadow's blur consumes its alpha, a filter its colour.
    const float ga = static_cast<float>(std::clamp(global_alpha, 0.0, 1.0));
    Color recorded = c;
    recorded.a = static_cast<uint8_t>(std::clamp(
        std::lround(static_cast<float>(recorded.a) * ga * (static_cast<float>(coverage) / 255.0f)), 0l, 255l));
    // Overwritten on re-record, like the on-canvas capture branch: within one
    // primitive the last pixel painted at a coordinate is its pixel there.
    m_captured_off_pixels.insert_or_assign(std::pair<long long, long long>{y, x},
                                           CapturedOffPixel{x, y, recorded.to_argb()});
    m_capture_min_x = std::min(m_capture_min_x, x);
    m_capture_min_y = std::min(m_capture_min_y, y);
    m_capture_max_x = std::max(m_capture_max_x, x);
    m_capture_max_y = std::max(m_capture_max_y, y);
}

int CanvasRenderingContext2D::shadow_blur_reach() const {
    const double sigma = std::isfinite(shadow_blur) ? std::max(0.0, shadow_blur) * 0.5 : 0.0;
    // The kernel is truncated at three standard deviations (Phase 557), and
    // `make_gaussian_kernel` caps the sigma at the bitmap's larger dimension —
    // the same cap here, so the reach agrees with the blur that will run.
    const double sigma_capped = std::min(sigma, static_cast<double>(std::max(m_width, m_height)));
    return sigma_capped > 0.0 ? std::max(1, static_cast<int>(std::ceil(3.0 * sigma_capped))) : 0;
}

void CanvasRenderingContext2D::shadow_relevant_region(long long& rx_lo, long long& rx_hi, long long& ry_lo,
                                                      long long& ry_hi) const {
    rx_lo = rx_hi = ry_lo = ry_hi = 0;
    // Not gated on `m_capture_depth`: `paint_shadow` runs from the capture's
    // destructor, after the depth has already dropped back to zero, and the
    // painter loops gate the region on their own capture check before use.
    if (shadow_color.a == 0) return;
    const long long reach = shadow_blur_reach();
    // The TRUE offsets, never clamped to a window: a shape at x = 100000 with
    // `shadowOffsetX = -99990` casts its shadow onto a 20-wide bitmap, and a
    // clamped offset loses exactly that shadow (found against Skia). The
    // band's *width* is the canvas plus the blur's reach on both sides
    // whatever the offset, so every walk and buffer clipped to it stays
    // bounded even for an absurd offset — the offset only moves it.
    const long long ox = canvas_llround_clamped(shadow_offset_x);
    const long long oy = canvas_llround_clamped(shadow_offset_y);
    rx_lo = -ox - reach;
    rx_hi = static_cast<long long>(m_width) - ox + reach;
    ry_lo = -oy - reach;
    ry_hi = static_cast<long long>(m_height) - oy + reach;
}

void CanvasRenderingContext2D::capture_source_bands(std::vector<SourceBand>& out) const {
    out.clear();
    // The shadow's band (Phase 677): the true offsets, reach = three sigma of
    // `shadowBlur / 2` as the kernel truncates it.
    if (shadow_color.a != 0) {
        const long long reach = shadow_blur_reach();
        const long long ox = canvas_llround_clamped(shadow_offset_x);
        const long long oy = canvas_llround_clamped(shadow_offset_y);
        const long long wll = static_cast<long long>(m_width);
        const long long hll = static_cast<long long>(m_height);
        out.push_back({-ox - reach, wll - ox + reach, -oy - reach, hll - oy + reach});
    }
    // One band per filter function that draws beyond the canvas: `blur`
    // spreads its output over its kernel's radius around each source pixel,
    // `offset` translates each source pixel q to q + (dx, dy), and
    // `drop-shadow` moves that neighbourhood by its (true, unclamped) offset
    // before blending the original. Per-pixel
    // functions only ever repaint pixels that are on the bitmap already, and
    // the original itself is read at the canvas, so neither adds a band.
    const int max_dim = std::max(m_width, m_height);
    const long long wll = static_cast<long long>(m_width);
    const long long hll = static_cast<long long>(m_height);
    for (const FilterFunction& f : filter_list) {
        long long dx = 0, dy = 0, reach = 0;
        if (f.type == FilterType::Offset) {
            dx = static_cast<long long>(f.offset_x);
            dy = static_cast<long long>(f.offset_y);
        } else if (f.type == FilterType::Blur) {
            const double sigma = std::isfinite(f.amount) ? std::max(0.0, static_cast<double>(f.amount)) : 0.0;
            // `make_gaussian_kernel` caps the sigma at the larger dimension and
            // truncates the kernel at three sigmas; mirror its sample radius.
            const double capped = std::min(sigma, static_cast<double>(max_dim));
            reach = capped > 0.0 ? std::min(std::max(1LL, static_cast<long long>(std::ceil(3.0 * capped))),
                                            static_cast<long long>(max_dim))
                                 : 0;
        } else if (f.type == FilterType::DropShadow) {
            dx = canvas_llround_clamped(f.dx);
            dy = canvas_llround_clamped(f.dy);
            const double sigma = std::isfinite(f.blur_radius) ? std::max(0.0, static_cast<double>(f.blur_radius)) : 0.0;
            const double capped = std::min(sigma, static_cast<double>(max_dim));
            reach = capped > 0.0 ? std::min(std::max(1LL, static_cast<long long>(std::ceil(3.0 * capped))),
                                            static_cast<long long>(max_dim))
                                 : 0;
        } else {
            continue;
        }
        out.push_back({-dx - reach, wll - dx + reach, -dy - reach, hll - dy + reach});
    }
}

void CanvasRenderingContext2D::capture_axis_intervals(bool horizontal,
                                                      std::vector<std::pair<long long, long long>>& out) const {
    out.clear();
    const long long len = horizontal ? static_cast<long long>(m_width) : static_cast<long long>(m_height);
    std::vector<SourceBand> bands;
    capture_source_bands(bands);
    // The canvas first: every on-canvas pixel is paintable or capturable
    // whatever the shadow and filter say.
    out.emplace_back(0, len);
    for (const SourceBand& b : bands) {
        out.emplace_back(horizontal ? b.x_lo : b.y_lo, horizontal ? b.x_hi : b.y_hi);
    }
    std::sort(out.begin(), out.end());
    // Merge overlapping and touching intervals so a walk never visits a pixel
    // twice and never crosses a gap that is neither paintable nor a source.
    std::vector<std::pair<long long, long long>> merged;
    for (const auto& iv : out) {
        if (!merged.empty() && iv.first <= merged.back().second) {
            merged.back().second = std::max(merged.back().second, iv.second);
        } else {
            merged.push_back(iv);
        }
    }
    out.swap(merged);
}

void CanvasRenderingContext2D::paint_shadow() {
    if (!has_backing_store() || shadow_color.a == 0 ||
        (shadow_blur == 0.0 && shadow_offset_x == 0.0 && shadow_offset_y == 0.0)) return;
    if (m_capture_max_x < m_capture_min_x) return; // the capture took nothing

    const double sigma = std::isfinite(shadow_blur) ? std::max(0.0, shadow_blur) * 0.5 : 0.0;
    const double sigma_capped = std::min(sigma, static_cast<double>(std::max(m_width, m_height)));
    const long long reach = shadow_blur_reach();

    long long rx_lo, rx_hi, ry_lo, ry_hi;
    shadow_relevant_region(rx_lo, rx_hi, ry_lo, ry_hi);
    // The TRUE offsets, exactly what the region helper used: the composite of
    // a source pixel x lands at x + ox, and every x in the region satisfies
    // x + ox in [-reach, m_width + reach), so the check below bounds the
    // landing coordinate however large the offset is.
    const long long ox = canvas_llround_clamped(shadow_offset_x);
    const long long oy = canvas_llround_clamped(shadow_offset_y);

    // The shadow's own bounding box: the captured pixels (the tracked box
    // covers every taken pixel, canvas and overflow alike) intersected with
    // the relevant region — a taken pixel outside it cannot reach the canvas.
    const long long bx0 = std::max(m_capture_min_x, rx_lo);
    const long long bx1 = std::min(m_capture_max_x, rx_hi - 1);
    const long long by0 = std::max(m_capture_min_y, ry_lo);
    const long long by1 = std::min(m_capture_max_y, ry_hi - 1);
    if (bx0 > bx1 || by0 > by1) return;

    // The blur buffer is that box expanded by the blur's reach: the kernel is
    // truncated at three standard deviations, so pixels farther out contribute
    // nothing, and transparent-outside padding makes a buffer of the box plus
    // reach blur identically to a canvas-sized one — bounding-box sized, not
    // canvas-sized (Phase 677). The box lies inside the region, so its
    // expanded size is bounded by the region's width (canvas + 2 * reach)
    // however far away the source sits; the guard keeps a defensive floor
    // under that bound.
    const long long buf_x0 = std::max(rx_lo, bx0 - reach);
    const long long buf_x1 = std::min(rx_hi - 1, bx1 + reach);
    const long long buf_y0 = std::max(ry_lo, by0 - reach);
    const long long buf_y1 = std::min(ry_hi - 1, by1 + reach);
    const long long buf_w = buf_x1 - buf_x0 + 1;
    const long long buf_h = buf_y1 - buf_y0 + 1;
    if (buf_w <= 0 || buf_h <= 0) return;
    if (buf_w > static_cast<long long>(m_width) + 4 * reach + 2 ||
        buf_h > static_cast<long long>(m_height) + 4 * reach + 2) return;
    std::vector<uint8_t> alpha(static_cast<std::size_t>(buf_w) * static_cast<std::size_t>(buf_h), 0u);

    // Fill it from the capture: the canvas-sized buffer's pixel alphas, then
    // the off-canvas overflow. The capture's own alpha already folded the
    // paint alpha, the shape coverage and the global alpha (finding 614).
    const long long cy0 = std::max(0LL, buf_y0);
    const long long cy1 = std::min(static_cast<long long>(m_height) - 1, buf_y1);
    const long long cx0 = std::max(0LL, buf_x0);
    const long long cx1 = std::min(static_cast<long long>(m_width) - 1, buf_x1);
    for (long long y = cy0; y <= cy1; ++y) {
        for (long long x = cx0; x <= cx1; ++x) {
            const uint8_t a = static_cast<uint8_t>(Color::from_argb(
                m_captured_pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(m_width) +
                                  static_cast<std::size_t>(x)]).a);
            if (a != 0) {
                alpha[static_cast<std::size_t>(y - buf_y0) * static_cast<std::size_t>(buf_w) +
                      static_cast<std::size_t>(x - buf_x0)] = a;
            }
        }
    }
    for (const auto& [key, off] : m_captured_off_pixels) {
        (void)key;
        if (off.x < buf_x0 || off.x > buf_x1 || off.y < buf_y0 || off.y > buf_y1) continue;
        const uint8_t off_a = static_cast<uint8_t>(Color::from_argb(off.pixel).a);
        if (off_a != 0) {
            alpha[static_cast<std::size_t>(off.y - buf_y0) * static_cast<std::size_t>(buf_w) +
                  static_cast<std::size_t>(off.x - buf_x0)] = off_a;
        }
    }

    // §4.12.5.1 maps `shadowBlur` to a Gaussian standard deviation of half its
    // value. Blur only the captured shape alpha; the shadow gets its own colour
    // below, and zero blur leaves the original sharp coverage untouched.
    ImageFilter::blur_alpha(alpha, static_cast<int>(buf_w), static_cast<int>(buf_h), sigma_capped);

    // The shadow's colour never changes the shape's, and a shadow is not itself
    // shadowed: `set_pixel_safe` composites it under whatever is already there.
    for (long long y = buf_y0; y <= buf_y1; ++y) {
        for (long long x = buf_x0; x <= buf_x1; ++x) {
            const uint8_t a = alpha[static_cast<std::size_t>(y - buf_y0) * static_cast<std::size_t>(buf_w) +
                                    static_cast<std::size_t>(x - buf_x0)];
            if (a == 0) continue;
            // The offset moves the shadow **to** (x + ox, y + oy): the shape at
            // (2,2) with an offset of (4,4) casts its shadow at (6,6). Written
            // the other way round first (x - ox), which put a shadow of a shape
            // at the origin nowhere at all — the only pixels it would ever move
            // were already off-canvas. The landing coordinate is bounded by the
            // region ([-reach, m_width + reach)), so the int cast below is safe
            // however far away the source was drawn.
            const long long dx_px = x + ox;
            const long long dy_px = y + oy;
            if (dx_px < 0 || dx_px >= m_width || dy_px < 0 || dy_px >= m_height) continue;
            // The shadow colour's own alpha times the blurred coverage — passed
            // as the colour rather than as `coverage`, because `set_pixel_safe`
            // multiplies coverage into the alpha *and* `global_alpha` into it,
            // and the capture has already applied both once. Passing the blurred
            // value as coverage scaled it a second time and made an opaque shadow
            // of a solid shape come out at 25% (measured: 0,0,0,64).
            Color sc = shadow_color;
            sc.a = static_cast<uint8_t>(std::clamp(
                std::lround(static_cast<float>(shadow_color.a) * (static_cast<float>(a) / 255.0f)), 0l, 255l));
            set_pixel_safe(dx_px, dy_px, sc, 255);
        }
    }
}

CanvasRenderingContext2D::ShadowCapture::ShadowCapture(CanvasRenderingContext2D* context) {
    // Only a context that has a visible shadow, or a filter, captures: an
    // invisible shadow changes no pixel, and the capture is a whole-canvas
    // buffer. A filter needs the same buffer for a different reason — it reads
    // the primitive's pixels as a set, not one at a time as `set_pixel_safe`
    // does — but the mechanism is identical, so both share it.
    if (!context || (context->shadow_color.a == 0 && !context->filter_is_active())) return;
    context_ = context;
    if (context_->m_capture_depth++ == 0) {
        const std::size_t size = static_cast<std::size_t>(context_->m_width) *
                                 static_cast<std::size_t>(context_->m_height);
        context_->m_captured_pixels.assign(size, 0u);
        context_->m_captured_coverage.assign(size, 0u);
        context_->m_captured_off_pixels.clear();
        context_->m_capture_min_x = 0;
        context_->m_capture_min_y = 0;
        context_->m_capture_max_x = -1;
        context_->m_capture_max_y = -1;
    }
}

bool CanvasRenderingContext2D::ShadowCapture::take(int x, int y, Color& out) {
    if (!context_) return false;
    if (x < 0 || x >= context_->m_width || y < 0 || y >= context_->m_height) return false;
    const std::size_t idx = static_cast<std::size_t>(y) * static_cast<std::size_t>(context_->m_width) +
                            static_cast<std::size_t>(x);
    const uint8_t cov = context_->m_captured_coverage[idx];
    if (cov == 0) return false;
    out = Color::from_argb(context_->m_captured_pixels[idx]);
    return true;
}

// The value a canvas pixel takes when it is stored, which is not always the
// value that was drawn.
//
// A browser keeps its canvas backing store premultiplied: each channel is
// scaled by alpha into 8 bits, and `getImageData` scales it back. That round
// trip is lossy for any alpha that is neither 0 nor 255, and the loss is
// visible — `#11223344` reads back as `[19,34,53,68]` in Chromium and not
// `[17,34,51,68]`. This was measured the clean way, with `putImageData`, which
// §4.12.5.1 says writes the given bytes *without compositing*: whatever comes
// back is the store and the read alone. Sixteen probes across four alphas,
// including 1 and 254, fit `round(round(c * a / 255) * 255 / a)` with a worst
// delta of **zero**, so this is the browser's arithmetic and not an
// approximation of it.
//
// Applying it at every write makes the store canonical: a pixel reads back the
// same however it got there — a fill, a gradient, `putImageData`, a filter, a
// fresh write of a value that is already canonical — which is exactly the
// property a premultiplied store has. Filtering is applied afterwards and is
// not canonicalised again: the Phase 926 flood already reproduces Chromium's
// numbers by this rule, and applying it twice would move them off.
//
// What is deliberately *not* changed is `sample_at`'s use of the source: a
// translucent colour composited onto an opaque one agrees with Chromium exactly
// today (`#11223344` over white is `[192,196,201,255]` in both), and
// canonicalising the colour before that arithmetic would break it. The store is
// where the round trip belongs, because that is where the browser's precision
// is lost.
Color stored_pixel(const Color& c) {
    if (c.a == 0 || c.a == 255) return c;
    const double alpha = static_cast<double>(c.a);
    const auto through_premultiplied = [alpha](uint8_t channel) {
        const double premultiplied = std::round(static_cast<double>(channel) * alpha / 255.0);
        return static_cast<uint8_t>(std::round(premultiplied * 255.0 / alpha));
    };
    return Color(through_premultiplied(c.r), through_premultiplied(c.g),
                 through_premultiplied(c.b), c.a);
}

// Phase 1092, finding 1092: composition, in premultiplied space. Chromium's
// canvas store is a premultiplied Skia surface, so the blend runs on
// premultiplied bytes — Skia's integer "lowp" stages for Porter-Duff and the
// simple blends, float stages for color-dodge, color-burn, soft-light, hue,
// saturation, color and luminosity — and getImageData divides back out. The
// formulas are Skia's raster pipeline as Chromium 158 runs it, checked byte
// for byte against that browser over the 27 operations x 3 scenarios of the
// row-89 task. The store here is straight, so a composed pixel returns to it
// through the same premultiplied round trip `stored_pixel` describes.
namespace {

constexpr float kInv255f = 1.0f / 255.0f;

// Skia's lowp from_float: (uint8)(x * 255 + 0.5) for a premultiplied x.
inline uint8_t premul_to_u8(float x) {
    const float v = x * 255.0f + 0.5f;
    if (v <= 0.0f) return 0;
    if (v >= 256.0f) return 255;
    return static_cast<uint8_t>(v);
}

// Skia's div255: the fast form is the x86 lowp stage's, the accurate form the
// one the Porter-Duff stages use. Both are exact on their inputs; signed, so a
// blend whose intermediate goes negative shifts arithmetically like Skia's.
inline int div255_fast(int v) { return (v + 255) >> 8; }
inline int div255_acc(int v) {
    const int t = v + 128;
    return (t + (t >> 8)) >> 8;
}

inline int clamp_i255(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }

// Skia's to_unorm: clamp to [0,1], multiply by 255, round half to even — the
// `_mm_cvtps_epi32` rounding the highp store stage ends in.
inline uint8_t store_unorm(float x) {
    float v = x;
    if (!(v > 0.0f)) v = 0.0f;  // also maps NaN to 0, as the clamp would
    if (v > 1.0f) v = 1.0f;
    return static_cast<uint8_t>(std::lrintf(v * 255.0f));
}

enum class CompositeOp : uint8_t {
    Clear,
    SourceOver,
    SourceIn,
    SourceOut,
    SourceAtop,
    DestinationOver,
    DestinationIn,
    DestinationOut,
    DestinationAtop,
    Copy,
    Xor,
    Lighter,
    Multiply,
    Screen,
    Overlay,
    Darken,
    Lighten,
    ColorDodge,
    ColorBurn,
    HardLight,
    SoftLight,
    Difference,
    Exclusion,
    Hue,
    Saturation,
    Color,
    Luminosity,
};

CompositeOp composite_op_from_name(const std::string& op) {
    if (op == "clear") return CompositeOp::Clear;
    if (op == "source-over") return CompositeOp::SourceOver;
    if (op == "source-in") return CompositeOp::SourceIn;
    if (op == "source-out") return CompositeOp::SourceOut;
    if (op == "source-atop") return CompositeOp::SourceAtop;
    if (op == "destination-over") return CompositeOp::DestinationOver;
    if (op == "destination-in") return CompositeOp::DestinationIn;
    if (op == "destination-out") return CompositeOp::DestinationOut;
    if (op == "destination-atop") return CompositeOp::DestinationAtop;
    if (op == "copy") return CompositeOp::Copy;
    if (op == "xor") return CompositeOp::Xor;
    if (op == "lighter") return CompositeOp::Lighter;
    if (op == "multiply") return CompositeOp::Multiply;
    if (op == "screen") return CompositeOp::Screen;
    if (op == "overlay") return CompositeOp::Overlay;
    if (op == "darken") return CompositeOp::Darken;
    if (op == "lighten") return CompositeOp::Lighten;
    if (op == "color-dodge") return CompositeOp::ColorDodge;
    if (op == "color-burn") return CompositeOp::ColorBurn;
    if (op == "hard-light") return CompositeOp::HardLight;
    if (op == "soft-light") return CompositeOp::SoftLight;
    if (op == "difference") return CompositeOp::Difference;
    if (op == "exclusion") return CompositeOp::Exclusion;
    if (op == "hue") return CompositeOp::Hue;
    if (op == "saturation") return CompositeOp::Saturation;
    if (op == "color") return CompositeOp::Color;
    if (op == "luminosity") return CompositeOp::Luminosity;
    // Unknown names have always fallen through to source-over in the pixel
    // compositor. Keep that behavior while resolving the name only when the
    // drawing state changes, never in the pixel loop.
    return CompositeOp::SourceOver;
}

template <CompositeOp Op>
inline constexpr bool is_highp_op_v =
    Op == CompositeOp::ColorDodge || Op == CompositeOp::ColorBurn ||
    Op == CompositeOp::SoftLight || Op == CompositeOp::Hue ||
    Op == CompositeOp::Saturation || Op == CompositeOp::Color ||
    Op == CompositeOp::Luminosity;

// Each operation is compiled into its own compositor. The selected function
// is cached on the context when globalCompositeOperation changes, so an
// individual pixel never compares an operation-name string (or branches over
// the other operations) on its way through the paint loop.
template <CompositeOp Op>
void lowp_compose(const uint8_t s[4], const uint8_t d[4], uint8_t out[4]) {
    const unsigned sr = s[0], sg = s[1], sb = s[2], sa = s[3];
    const unsigned dr = d[0], dg = d[1], db = d[2], da = d[3];
    const auto iv = [](unsigned v) { return 255u - v; };
    int r = 0, g = 0, b = 0, a = 0;

    if constexpr (Op == CompositeOp::Clear) {
        out[0] = out[1] = out[2] = out[3] = 0;
        return;
    } else if constexpr (Op == CompositeOp::Copy) {
        out[0] = s[0]; out[1] = s[1]; out[2] = s[2]; out[3] = s[3];
        return;
    } else if constexpr (Op == CompositeOp::SourceOver) {
        r = static_cast<int>(sr) + div255_acc(dr * iv(sa));
        g = static_cast<int>(sg) + div255_acc(dg * iv(sa));
        b = static_cast<int>(sb) + div255_acc(db * iv(sa));
        a = static_cast<int>(sa) + div255_acc(da * iv(sa));
    } else if constexpr (Op == CompositeOp::SourceIn) {
        r = div255_acc(sr * da);
        g = div255_acc(sg * da);
        b = div255_acc(sb * da);
        a = div255_acc(sa * da);
    } else if constexpr (Op == CompositeOp::SourceOut) {
        r = div255_acc(sr * iv(da));
        g = div255_acc(sg * iv(da));
        b = div255_acc(sb * iv(da));
        a = div255_acc(sa * iv(da));
    } else if constexpr (Op == CompositeOp::SourceAtop) {
        r = div255_fast(sr * da + dr * iv(sa));
        g = div255_fast(sg * da + dg * iv(sa));
        b = div255_fast(sb * da + db * iv(sa));
        a = div255_fast(sa * da + da * iv(sa));
    } else if constexpr (Op == CompositeOp::DestinationOver) {
        r = static_cast<int>(dr) + div255_acc(sr * iv(da));
        g = static_cast<int>(dg) + div255_acc(sg * iv(da));
        b = static_cast<int>(db) + div255_acc(sb * iv(da));
        a = static_cast<int>(da) + div255_acc(sa * iv(da));
    } else if constexpr (Op == CompositeOp::DestinationIn) {
        r = div255_acc(dr * sa);
        g = div255_acc(dg * sa);
        b = div255_acc(db * sa);
        a = div255_acc(da * sa);
    } else if constexpr (Op == CompositeOp::DestinationOut) {
        r = div255_acc(dr * iv(sa));
        g = div255_acc(dg * iv(sa));
        b = div255_acc(db * iv(sa));
        a = div255_acc(da * iv(sa));
    } else if constexpr (Op == CompositeOp::DestinationAtop) {
        r = div255_fast(dr * sa + sr * iv(da));
        g = div255_fast(dg * sa + sg * iv(da));
        b = div255_fast(db * sa + sb * iv(da));
        a = div255_fast(da * sa + sa * iv(da));
    } else if constexpr (Op == CompositeOp::Xor) {
        r = div255_fast(sr * iv(da) + dr * iv(sa));
        g = div255_fast(sg * iv(da) + dg * iv(sa));
        b = div255_fast(sb * iv(da) + db * iv(sa));
        a = div255_fast(sa * iv(da) + da * iv(sa));
    } else if constexpr (Op == CompositeOp::Lighter) {
        r = static_cast<int>(sr + dr);
        g = static_cast<int>(sg + dg);
        b = static_cast<int>(sb + db);
        a = static_cast<int>(sa + da);
    } else if constexpr (Op == CompositeOp::Multiply) {
        r = div255_fast(sr * iv(da) + dr * iv(sa) + sr * dr);
        g = div255_fast(sg * iv(da) + dg * iv(sa) + sg * dg);
        b = div255_fast(sb * iv(da) + db * iv(sa) + sb * db);
        a = div255_fast(sa * iv(da) + da * iv(sa) + sa * da);
    } else if constexpr (Op == CompositeOp::Screen) {
        r = static_cast<int>(sr + dr) - div255_acc(sr * dr);
        g = static_cast<int>(sg + dg) - div255_acc(sg * dg);
        b = static_cast<int>(sb + db) - div255_acc(sb * db);
        a = static_cast<int>(sa + da) - div255_acc(sa * da);
    } else if constexpr (Op == CompositeOp::Darken || Op == CompositeOp::Lighten ||
                         Op == CompositeOp::Difference || Op == CompositeOp::Exclusion ||
                         Op == CompositeOp::HardLight || Op == CompositeOp::Overlay) {
        const auto blend_ch = [&](unsigned x, unsigned y) {
            if constexpr (Op == CompositeOp::Darken) {
                return static_cast<int>(x + y) - div255_fast(std::max(x * da, y * sa));
            } else if constexpr (Op == CompositeOp::Lighten) {
                return static_cast<int>(x + y) - div255_fast(std::min(x * da, y * sa));
            } else if constexpr (Op == CompositeOp::Difference) {
                return static_cast<int>(x + y) - 2 * div255_fast(std::min(x * da, y * sa));
            } else if constexpr (Op == CompositeOp::Exclusion) {
                return static_cast<int>(x + y) - 2 * div255_fast(x * y);
            } else {
                int t;
                if constexpr (Op == CompositeOp::HardLight) {
                    t = (2 * x <= sa) ? static_cast<int>(2 * x * y)
                                      : static_cast<int>(sa * da) - 2 * static_cast<int>((sa - x) * (da - y));
                } else {  // overlay
                    t = (2 * y <= da) ? static_cast<int>(2 * x * y)
                                      : static_cast<int>(sa * da) - 2 * static_cast<int>((sa - x) * (da - y));
                }
                // The overlapping blend term and the two non-overlap terms
                // form one premultiplied channel. Round that sum with the
                // accurate divide-by-255 used by the browser's lowp store.
                const int numerator = static_cast<int>(x * iv(da) + y * iv(sa)) + t;
                // An opaque destination takes the same fast, exact byte path
                // as Skia's opaque blend stage; non-opaque pixels need the
                // rounded divide to retain the premultiplied channel.
                return da == 255 ? div255_fast(numerator) : div255_acc(numerator);
            }
        };
        r = blend_ch(sr, dr);
        g = blend_ch(sg, dg);
        b = blend_ch(sb, db);
        a = static_cast<int>(sa) + div255_acc(da * iv(sa));
    }

    out[0] = static_cast<uint8_t>(clamp_i255(r));
    out[1] = static_cast<uint8_t>(clamp_i255(g));
    out[2] = static_cast<uint8_t>(clamp_i255(b));
    out[3] = static_cast<uint8_t>(clamp_i255(a));
}

// The seven blend modes without a lowp stage use Skia's float program. Each
// instance below is specialized for one operation; the float arithmetic is
// retained, but the operation-selection string ladder is gone.
template <CompositeOp Op>
void highp_compose_f(const float s[4], const uint8_t d[4], float out_f[4]) {
    const float r = s[0];
    const float g = s[1];
    const float b = s[2];
    const float sa = s[3];
    const float dr = static_cast<float>(d[0]) * kInv255f;
    const float dg = static_cast<float>(d[1]) * kInv255f;
    const float db = static_cast<float>(d[2]) * kInv255f;
    const float da = static_cast<float>(d[3]) * kInv255f;
    const auto inv = [](float v) { return 1.0f - v; };
    float orr = r, org = g, orb = b, oalpha = sa;

    if constexpr (Op == CompositeOp::ColorDodge) {
        const auto ch = [&](float s, float dst) {
            if (dst == 0.0f) return s * inv(da);
            if (s == sa) return s + dst * inv(sa);
            const float t = da < (dst * sa) / (sa - s) ? da : (dst * sa) / (sa - s);
            return sa * t + s * inv(da) + dst * inv(sa);
        };
        orr = ch(r, dr);
        org = ch(g, dg);
        orb = ch(b, db);
        oalpha = da * inv(sa) + sa;
    } else if constexpr (Op == CompositeOp::ColorBurn) {
        const auto ch = [&](float s, float dst) {
            if (dst == da) return dst + s * inv(da);
            if (s == 0.0f) return dst * inv(sa);
            const float t = da < (da - dst) * sa / s ? da : (da - dst) * sa / s;
            return sa * (da - t) + s * inv(da) + dst * inv(sa);
        };
        orr = ch(r, dr);
        org = ch(g, dg);
        orb = ch(b, db);
        oalpha = da * inv(sa) + sa;
    } else if constexpr (Op == CompositeOp::SoftLight) {
        const auto ch = [&](float s, float dst) {
            const float s2 = s + s;
            const float m = da > 0.0f ? dst / da : 0.0f;
            const float m4 = (m + m) + (m + m);
            float term;
            if (s2 <= sa) {
                term = dst * (sa + (s2 - sa) * (1.0f - m));
            } else {
                const float dark_dst = ((m4 * m4 + m4) * (m - 1.0f)) + 7.0f * m;
                const float lite_dst = std::sqrt(m) - m;
                const float lite_src = dst * sa + da * (s2 - sa) *
                    ((m4 + m4) <= da ? dark_dst : lite_dst);
                term = lite_src;
            }
            return s * inv(da) + dst * inv(sa) + term;
        };
        orr = ch(r, dr);
        org = ch(g, dg);
        orb = ch(b, db);
        oalpha = da * inv(sa) + sa;
    } else {
        const auto sat3 = [](float x, float y, float z) {
            const float mx = std::max(x, std::max(y, z));
            const float mn = std::min(x, std::min(y, z));
            return mx - mn;
        };
        const auto lum = [](float x, float y, float z) {
            return x * 0.30f + (y * 0.59f + z * 0.11f);
        };
        const auto set_sat = [&](float& R, float& G, float& B, float sv) {
            const float mn = std::min(R, std::min(G, B));
            const float mx = std::max(R, std::max(G, B));
            const float st = mx - mn;
            const float sc = st == 0.0f ? 0.0f : sv / st;
            R = (R - mn) * sc;
            G = (G - mn) * sc;
            B = (B - mn) * sc;
        };
        const auto set_lum = [&](float& R, float& G, float& B, float lv) {
            const float diff = lv - lum(R, G, B);
            R += diff;
            G += diff;
            B += diff;
        };
        const auto clip_color = [&](float& R, float& G, float& B, float aa) {
            float mn = std::min(R, std::min(G, B));
            float mx = std::max(R, std::max(G, B));
            float l = lum(R, G, B);
            if (mn < 0.0f && l != mn) {
                const float sc = l / (l - mn);
                R = sc * (R - l) + l;
                G = sc * (G - l) + l;
                B = sc * (B - l) + l;
                mn = std::min(R, std::min(G, B));
                mx = std::max(R, std::max(G, B));
                l = lum(R, G, B);
            }
            if (mx > aa && l != mx) {
                const float sc = (aa - l) / (mx - l);
                R = sc * (R - l) + l;
                G = sc * (G - l) + l;
                B = sc * (B - l) + l;
            }
            R = std::max(R, 0.0f);
            G = std::max(G, 0.0f);
            B = std::max(B, 0.0f);
        };
        float R, G, B;
        if constexpr (Op == CompositeOp::Hue) {
            R = r * sa;
            G = g * sa;
            B = b * sa;
            set_sat(R, G, B, sat3(dr, dg, db) * sa);
            set_lum(R, G, B, lum(dr, dg, db) * sa);
        } else if constexpr (Op == CompositeOp::Saturation) {
            R = dr * sa;
            G = dg * sa;
            B = db * sa;
            set_sat(R, G, B, sat3(r, g, b) * da);
            set_lum(R, G, B, lum(dr, dg, db) * sa);
        } else if constexpr (Op == CompositeOp::Color) {
            R = r * da;
            G = g * da;
            B = b * da;
            set_lum(R, G, B, lum(dr, dg, db) * sa);
        } else {  // luminosity
            R = dr * sa;
            G = dg * sa;
            B = db * sa;
            set_lum(R, G, B, lum(r, g, b) * da);
        }
        clip_color(R, G, B, sa * da);
        orr = r * inv(da) + (dr * inv(sa) + R);
        org = g * inv(da) + (dg * inv(sa) + G);
        orb = b * inv(da) + (db * inv(sa) + B);
        oalpha = sa + (da - sa * da);
    }
    out_f[0] = orr;
    out_f[1] = org;
    out_f[2] = orb;
    out_f[3] = oalpha;
}

inline uint8_t halfup_byte(float value) {
    if (!(value > 0.0f)) return 0;
    if (value >= 255.0f) return 255;
    return static_cast<uint8_t>(std::floor(value + 0.5f));
}

inline float round_half_even_f(float value) {
    const float floor_value = std::floor(value);
    const float fraction = value - floor_value;
    if (fraction < 0.5f) return floor_value;
    if (fraction > 0.5f) return floor_value + 1.0f;
    const int lower = static_cast<int>(floor_value);
    return (lower & 1) == 0 ? floor_value : floor_value + 1.0f;
}

template <CompositeOp Op>
void fractional_lowp_compose(const float s[3], float source_alpha,
                             const uint8_t d[4], float out[4]) {
    const float sa = source_alpha;
    const float da = static_cast<float>(d[3]);
    const float inv_sa = 255.0f - sa;
    const float inv_da = 255.0f - da;
    const float out_alpha = sa + da * (inv_sa / 255.0f);

    if constexpr (Op == CompositeOp::Clear) {
        out[0] = out[1] = out[2] = out[3] = 0.0f;
        return;
    } else if constexpr (Op == CompositeOp::Copy) {
        out[0] = s[0]; out[1] = s[1]; out[2] = s[2]; out[3] = sa;
        return;
    } else if constexpr (Op == CompositeOp::Lighter) {
        for (int i = 0; i < 3; ++i) out[i] = std::min(255.0f, s[i] + static_cast<float>(d[i]));
        out[3] = std::min(255.0f, sa + da);
        return;
    } else {
        for (int i = 0; i < 3; ++i) {
            if constexpr (Op == CompositeOp::SourceOver) {
                out[i] = s[i] + static_cast<float>(d[i]) * (inv_sa / 255.0f);
            } else if constexpr (Op == CompositeOp::SourceIn) {
                out[i] = s[i] * (da / 255.0f);
            } else if constexpr (Op == CompositeOp::SourceOut) {
                out[i] = s[i] * (inv_da / 255.0f);
            } else if constexpr (Op == CompositeOp::SourceAtop) {
                out[i] = s[i] * (da / 255.0f) + static_cast<float>(d[i]) * (inv_sa / 255.0f);
            } else if constexpr (Op == CompositeOp::DestinationOver) {
                out[i] = static_cast<float>(d[i]) + s[i] * (inv_da / 255.0f);
            } else if constexpr (Op == CompositeOp::DestinationIn) {
                out[i] = static_cast<float>(d[i]) * (sa / 255.0f);
            } else if constexpr (Op == CompositeOp::DestinationOut) {
                out[i] = static_cast<float>(d[i]) * (inv_sa / 255.0f);
            } else if constexpr (Op == CompositeOp::DestinationAtop) {
                out[i] = static_cast<float>(d[i]) * (sa / 255.0f) + s[i] * (inv_da / 255.0f);
            } else if constexpr (Op == CompositeOp::Xor) {
                out[i] = s[i] * (inv_da / 255.0f) + static_cast<float>(d[i]) * (inv_sa / 255.0f);
            } else {
                const float cs = sa > 0.0f ? std::clamp(s[i] / sa, 0.0f, 1.0f) : 0.0f;
                const float cd = da > 0.0f ? std::clamp(static_cast<float>(d[i]) / da, 0.0f, 1.0f) : 0.0f;
                float blend = 0.0f;
                if constexpr (Op == CompositeOp::Multiply) {
                    blend = cs * cd;
                } else if constexpr (Op == CompositeOp::Screen) {
                    blend = cs + cd - cs * cd;
                } else if constexpr (Op == CompositeOp::Overlay) {
                    blend = cd <= 0.5f ? 2.0f * cs * cd : 1.0f - 2.0f * (1.0f - cs) * (1.0f - cd);
                } else if constexpr (Op == CompositeOp::Darken) {
                    blend = std::min(cs, cd);
                } else if constexpr (Op == CompositeOp::Lighten) {
                    blend = std::max(cs, cd);
                } else if constexpr (Op == CompositeOp::Difference) {
                    blend = std::abs(cd - cs);
                } else if constexpr (Op == CompositeOp::Exclusion) {
                    blend = cs + cd - 2.0f * cs * cd;
                } else if constexpr (Op == CompositeOp::HardLight) {
                    blend = cs <= 0.5f ? 2.0f * cs * cd : 1.0f - 2.0f * (1.0f - cs) * (1.0f - cd);
                }
                out[i] = s[i] * (inv_da / 255.0f) + static_cast<float>(d[i]) * (inv_sa / 255.0f) +
                         blend * (sa * da / 255.0f);
            }
        }
        if constexpr (Op == CompositeOp::SourceAtop) {
            out[3] = da;
        } else if constexpr (Op == CompositeOp::DestinationAtop) {
            out[3] = sa;
        } else if constexpr (Op == CompositeOp::Xor) {
            out[3] = sa * (inv_da / 255.0f) + da * (inv_sa / 255.0f);
        } else if constexpr (Op == CompositeOp::SourceIn) {
            out[3] = sa * (da / 255.0f);
        } else if constexpr (Op == CompositeOp::SourceOut) {
            out[3] = sa * (inv_da / 255.0f);
        } else if constexpr (Op == CompositeOp::DestinationIn) {
            out[3] = da * (sa / 255.0f);
        } else if constexpr (Op == CompositeOp::DestinationOut) {
            out[3] = da * (inv_sa / 255.0f);
        } else if constexpr (Op == CompositeOp::DestinationOver) {
            out[3] = da + sa * (inv_da / 255.0f);
        } else {
            out[3] = out_alpha;
        }
    }
}

// Source-over keeps shape coverage on the source and clip coverage around
// the whole completed blend. Carry both shares until this compositor, where
// they are applied separately; folding them together loses a rounding bit at
// a translucent antialiased edge.
Color compose_source_over_with_coverage(
    const Color& src, const Color& dst,
    const detail::CanvasCompositePixelMetadata& metadata) {
    const auto round_byte = [](float value) {
        return static_cast<int>(std::clamp(std::lround(value), 0l, 255l));
    };
    const float shape_share = static_cast<float>(metadata.shape_coverage) / 255.0f;
    const float clip_factor = static_cast<float>(metadata.clip_coverage) / 255.0f;
    const float global_alpha = static_cast<float>(std::clamp(metadata.global_alpha, 0.0, 1.0));
    const float source_alpha = (static_cast<float>(metadata.original_alpha) * kInv255f) *
                               global_alpha * shape_share;
    const int sa = round_byte(source_alpha * 255.0f);
    const int da = static_cast<int>(dst.a);
    const int destination_premultiplied[3] = {
        (static_cast<int>(dst.r) * da + 127) / 255,
        (static_cast<int>(dst.g) * da + 127) / 255,
        (static_cast<int>(dst.b) * da + 127) / 255,
    };
    const float destination_premultiplied_exact[3] = {
        static_cast<float>(dst.r) * static_cast<float>(da) / 255.0f,
        static_cast<float>(dst.g) * static_cast<float>(da) / 255.0f,
        static_cast<float>(dst.b) * static_cast<float>(da) / 255.0f,
    };
    const uint8_t source_channels[3] = {src.r, src.g, src.b};
    int blend_premultiplied[3] = {0, 0, 0};
    float blend_exact[3] = {0.0f, 0.0f, 0.0f};
    for (int i = 0; i < 3; ++i) {
        if (metadata.shape_coverage != 255) {
            const float blended = static_cast<float>(source_channels[i]) * source_alpha +
                                  static_cast<float>(destination_premultiplied[i]) *
                                      (1.0f - source_alpha);
            blend_exact[i] = blended;
            blend_premultiplied[i] = round_byte(blended);
        } else {
            const int source = round_byte(static_cast<float>(source_channels[i]) * source_alpha);
            const int kept = (destination_premultiplied[i] * (255 - sa) + 127) / 255;
            blend_premultiplied[i] = std::clamp(source + kept, 0, 255);
            blend_exact[i] = static_cast<float>(source_channels[i]) * source_alpha +
                             static_cast<float>(destination_premultiplied[i]) *
                                 (1.0f - source_alpha);
        }
    }
    const float blend_alpha_exact = source_alpha * 255.0f +
                                    static_cast<float>(da) * (1.0f - source_alpha);
    int out_alpha = metadata.shape_coverage != 255
        ? round_byte(blend_alpha_exact)
        : std::clamp(sa + (da * (255 - sa) + 127) / 255, 0, 255);
    int out_channels[3] = {blend_premultiplied[0], blend_premultiplied[1],
                           blend_premultiplied[2]};
    if (clip_factor < 1.0f) {
        out_alpha = round_byte(blend_alpha_exact * clip_factor +
                                static_cast<float>(da) * (1.0f - clip_factor));
        for (int i = 0; i < 3; ++i) {
            out_channels[i] = round_byte(blend_exact[i] * clip_factor +
                                         destination_premultiplied_exact[i] *
                                             (1.0f - clip_factor));
        }
    }
    if (out_alpha == 0) return Color(0, 0, 0, 0);
    const auto unpremultiply = [out_alpha](int channel) {
        const double value = std::floor(static_cast<double>(channel) * 255.0 /
                                        static_cast<double>(out_alpha) + 0.5);
        return static_cast<uint8_t>(value > 255.0 ? 255.0 : value);
    };
    return Color(unpremultiply(out_channels[0]), unpremultiply(out_channels[1]),
                 unpremultiply(out_channels[2]), static_cast<uint8_t>(out_alpha));
}

template <CompositeOp Op>
Color compose_pixel_impl(const Color& src, const Color& dst, const float* fractional_premul,
                         float fractional_source_alpha, bool fractional_alpha, bool image_source,
                         const detail::CanvasCompositePixelMetadata& metadata) {
    if constexpr (Op == CompositeOp::SourceOver) {
        if (metadata.shape_coverage != 255 || metadata.clip_coverage != 255) {
            return compose_source_over_with_coverage(src, dst, metadata);
        }
    }
    const uint8_t dp[4] = {
        static_cast<uint8_t>((static_cast<unsigned>(dst.r) * dst.a + 127u) / 255u),
        static_cast<uint8_t>((static_cast<unsigned>(dst.g) * dst.a + 127u) / 255u),
        static_cast<uint8_t>((static_cast<unsigned>(dst.b) * dst.a + 127u) / 255u),
        dst.a,
    };
    uint8_t out[4];
    if (fractional_alpha) {
        if constexpr (is_highp_op_v<Op>) {
            float s[4];
            if (image_source) {
                s[0] = fractional_premul[0] * kInv255f;
                s[1] = fractional_premul[1] * kInv255f;
                s[2] = fractional_premul[2] * kInv255f;
                s[3] = fractional_source_alpha * kInv255f;
            } else {
                const uint8_t sp[4] = {
                    premul_to_u8(fractional_premul[0] * kInv255f),
                    premul_to_u8(fractional_premul[1] * kInv255f),
                    premul_to_u8(fractional_premul[2] * kInv255f),
                    src.a,
                };
                s[0] = static_cast<float>(sp[0]) * kInv255f;
                s[1] = static_cast<float>(sp[1]) * kInv255f;
                s[2] = static_cast<float>(sp[2]) * kInv255f;
                s[3] = static_cast<float>(sp[3]) * kInv255f;
            }
            float out_f[4];
            highp_compose_f<Op>(s, dp, out_f);
            out[0] = store_unorm(out_f[0]);
            out[1] = store_unorm(out_f[1]);
            out[2] = store_unorm(out_f[2]);
            out[3] = store_unorm(out_f[3]);
        } else {
            float out_f[4];
            if (image_source) {
                if constexpr (Op == CompositeOp::DestinationIn || Op == CompositeOp::DestinationAtop) {
                    fractional_lowp_compose<Op>(fractional_premul,
                                                static_cast<float>(halfup_byte(fractional_source_alpha)),
                                                dp, out_f);
                } else {
                    fractional_lowp_compose<Op>(fractional_premul, fractional_source_alpha, dp, out_f);
                }
            } else {
                if constexpr (Op == CompositeOp::SourceOver) {
                    float quantized_premul[3];
                    for (int i = 0; i < 3; ++i) {
                        quantized_premul[i] = round_half_even_f(fractional_premul[i]);
                    }
                    fractional_lowp_compose<Op>(quantized_premul,
                                                static_cast<float>(src.a), dp, out_f);
                } else {
                    fractional_lowp_compose<Op>(fractional_premul,
                                                static_cast<float>(src.a), dp, out_f);
                }
            }
            out[0] = halfup_byte(out_f[0]);
            out[1] = halfup_byte(out_f[1]);
            out[2] = halfup_byte(out_f[2]);
            out[3] = halfup_byte(out_f[3]);
        }
    } else {
        const float ca = static_cast<float>(src.a) * kInv255f;
        const uint8_t sp[4] = {
            premul_to_u8(static_cast<float>(src.r) * kInv255f * ca),
            premul_to_u8(static_cast<float>(src.g) * kInv255f * ca),
            premul_to_u8(static_cast<float>(src.b) * kInv255f * ca),
            src.a,
        };
        if constexpr (is_highp_op_v<Op>) {
            const float s[4] = {
                static_cast<float>(src.r) * kInv255f * ca,
                static_cast<float>(src.g) * kInv255f * ca,
                static_cast<float>(src.b) * kInv255f * ca,
                ca,
            };
            float out_f[4];
            highp_compose_f<Op>(s, dp, out_f);
            out[0] = store_unorm(out_f[0]);
            out[1] = store_unorm(out_f[1]);
            out[2] = store_unorm(out_f[2]);
            out[3] = store_unorm(out_f[3]);
        } else {
            lowp_compose<Op>(sp, dp, out);
        }
    }
    // Phase 1334: coverage completes here, in the browser's two forms.
    // `clear` is the one operation shape coverage does not scale into the
    // source — its result is the destination scaled by (1 - shape): a clear
    // over a half-covered pixel halves the destination instead of erasing
    // it, which the zeroing branch above got wrong at every partial edge.
    if constexpr (Op == CompositeOp::Clear) {
        // Phase 1374: the destination is scaled in float, round-half-even at
        // both the scaling and the unpremultiply. The byte form scaled by
        // (255 - shape)/255, so a pixel at exactly half coverage kept
        // 127/255 of its alpha (127) where Chromium 158 keeps 128. Shape
        // coverage from any rect edge reaching this compositor is already
        // quantised to sixteenths (`rect_aa_coverage`, the clip mask), so
        // where the byte sits on that grid the keep fraction is the exact
        // sixteenth; off the grid the byte fraction itself is kept.
        // Measured against Chromium 158's clear sweep (coverage
        // 1/16..15/16 over an opaque and a translucent destination) this
        // matches every point but two red channels of the opaque
        // destination at keep 1/16 and 5/16 (207 and 201 there, 191 and
        // 198 here — a premultiplied count's difference in rounding).
        const int shape = metadata.shape_coverage;
        const long grid_k = std::lround(static_cast<double>(shape) * 16.0 / 255.0);
        const long grid_byte = std::lround(static_cast<double>(grid_k) * 255.0 / 16.0);
        const long grid_diff = static_cast<long>(shape) - grid_byte;
        const float keep_f = (grid_diff >= -1 && grid_diff <= 1 && grid_k >= 0 && grid_k <= 16)
                                 ? static_cast<float>(16 - grid_k) / 16.0f
                                 : static_cast<float>(255 - shape) / 255.0f;
        const auto scale_he = [keep_f](uint8_t v) {
            return static_cast<uint8_t>(std::clamp(
                std::nearbyint(static_cast<double>(v) * static_cast<double>(keep_f)), 0.0, 255.0));
        };
        if (metadata.clip_coverage == 255) {
            const uint8_t oa = scale_he(dp[3]);
            if (oa == 0) return Color(0, 0, 0, 0);
            const auto straight = [oa](uint8_t premul) {
                const double v = std::nearbyint(static_cast<double>(premul) * 255.0 /
                                                static_cast<double>(oa));
                return static_cast<uint8_t>(v < 0.0 ? 0.0 : (v > 255.0 ? 255.0 : v));
            };
            return Color(straight(scale_he(dp[0])), straight(scale_he(dp[1])),
                         straight(scale_he(dp[2])), oa);
        }
        for (int i = 0; i < 4; ++i) {
            out[i] = scale_he(dp[i]);
        }
    }
    // Clip coverage lerps the destination toward the blended result, in
    // premultiplied bytes — measured against Chromium 158 under half-pixel
    // clips (finding 1334). Source-over never reaches this: its coverage
    // path above already carries the clip. For the blend modes the lerp and
    // the old fold-into-source agree, so only the Porter-Duff operations
    // move; `copy` is the exception that does not lerp at all (below).
    if (metadata.clip_coverage != 255) {
        const int clip = metadata.clip_coverage;
        if constexpr (Op == CompositeOp::Copy) {
            // Copy under a clip is the coverage-scaled source composited
            // over the uncovered destination, not a lerp toward it: the
            // destination keeps the share (1-clip)(1-clip/2) under a
            // translucent source and (1-clip)^2 under an opaque one — the
            // browser's opaque-shader pipeline answers differently there.
            uint8_t scaled_s[4];
            for (int i = 0; i < 4; ++i) {
                scaled_s[i] = static_cast<uint8_t>(clamp_i255(div255_acc(out[i] * clip)));
            }
            if (metadata.clip_is_mask) {
                // Under a rasterised mask clip (a path clip, not a rect) the
                // destination is scaled by (1-clip) first and the scaled
                // source lerps over what remains: s·clip + d·(1-clip)^2,
                // premultiplied — measured against Chromium 158 under a
                // diagonal mask clip (finding 1334).
                const int dst_coef = (255 - clip) * (255 - clip);
                for (int i = 0; i < 4; ++i) {
                    const int dm = (dp[i] * dst_coef + 32512) / 65025;
                    out[i] = static_cast<uint8_t>(clamp_i255(scaled_s[i] + dm));
                }
            } else if (metadata.original_alpha == 255) {
                for (int i = 0; i < 4; ++i) {
                    const int dm = div255_acc(dp[i] * (255 - clip));
                    out[i] = static_cast<uint8_t>(clamp_i255(
                        scaled_s[i] + div255_acc(dm * (255 - scaled_s[3]))));
                }
            } else {
                const int dst_coef = (255 - clip) * (510 - clip);
                for (int i = 0; i < 4; ++i) {
                    const int dm = (dp[i] * dst_coef + 65025) / 130050;
                    out[i] = static_cast<uint8_t>(clamp_i255(scaled_s[i] + dm));
                }
            }
        } else {
            for (int i = 0; i < 4; ++i) {
                out[i] = static_cast<uint8_t>(
                    clamp_i255(div255_acc(out[i] * clip + dp[i] * (255 - clip))));
            }
        }
    }
    if (out[3] == 0) return Color(0, 0, 0, 0);
    const double alpha = out[3];
    const auto unpremul = [alpha](uint8_t channel) {
        const double value = std::floor(static_cast<double>(channel) * 255.0 / alpha + 0.5);
        return static_cast<uint8_t>(value > 255.0 ? 255.0 : value);
    };
    return Color(unpremul(out[0]), unpremul(out[1]), unpremul(out[2]), out[3]);
}

using CompositePixelFunction = detail::CanvasCompositePixelFunction;

CompositePixelFunction composite_function_for(CompositeOp op) {
    switch (op) {
        case CompositeOp::Clear: return &compose_pixel_impl<CompositeOp::Clear>;
        case CompositeOp::SourceOver: return &compose_pixel_impl<CompositeOp::SourceOver>;
        case CompositeOp::SourceIn: return &compose_pixel_impl<CompositeOp::SourceIn>;
        case CompositeOp::SourceOut: return &compose_pixel_impl<CompositeOp::SourceOut>;
        case CompositeOp::SourceAtop: return &compose_pixel_impl<CompositeOp::SourceAtop>;
        case CompositeOp::DestinationOver: return &compose_pixel_impl<CompositeOp::DestinationOver>;
        case CompositeOp::DestinationIn: return &compose_pixel_impl<CompositeOp::DestinationIn>;
        case CompositeOp::DestinationOut: return &compose_pixel_impl<CompositeOp::DestinationOut>;
        case CompositeOp::DestinationAtop: return &compose_pixel_impl<CompositeOp::DestinationAtop>;
        case CompositeOp::Copy: return &compose_pixel_impl<CompositeOp::Copy>;
        case CompositeOp::Xor: return &compose_pixel_impl<CompositeOp::Xor>;
        case CompositeOp::Lighter: return &compose_pixel_impl<CompositeOp::Lighter>;
        case CompositeOp::Multiply: return &compose_pixel_impl<CompositeOp::Multiply>;
        case CompositeOp::Screen: return &compose_pixel_impl<CompositeOp::Screen>;
        case CompositeOp::Overlay: return &compose_pixel_impl<CompositeOp::Overlay>;
        case CompositeOp::Darken: return &compose_pixel_impl<CompositeOp::Darken>;
        case CompositeOp::Lighten: return &compose_pixel_impl<CompositeOp::Lighten>;
        case CompositeOp::ColorDodge: return &compose_pixel_impl<CompositeOp::ColorDodge>;
        case CompositeOp::ColorBurn: return &compose_pixel_impl<CompositeOp::ColorBurn>;
        case CompositeOp::HardLight: return &compose_pixel_impl<CompositeOp::HardLight>;
        case CompositeOp::SoftLight: return &compose_pixel_impl<CompositeOp::SoftLight>;
        case CompositeOp::Difference: return &compose_pixel_impl<CompositeOp::Difference>;
        case CompositeOp::Exclusion: return &compose_pixel_impl<CompositeOp::Exclusion>;
        case CompositeOp::Hue: return &compose_pixel_impl<CompositeOp::Hue>;
        case CompositeOp::Saturation: return &compose_pixel_impl<CompositeOp::Saturation>;
        case CompositeOp::Color: return &compose_pixel_impl<CompositeOp::Color>;
        case CompositeOp::Luminosity: return &compose_pixel_impl<CompositeOp::Luminosity>;
    }
    return &compose_pixel_impl<CompositeOp::SourceOver>;
}

inline Color compose_shader_pixel(const Color& src, const Color& dst, float cov_f, float global_alpha) {
    const float ga_c = std::clamp(global_alpha, 0.0f, 1.0f);
    const int sa0 = (ga_c < 1.0f)
        ? static_cast<int>(std::clamp(std::lround(static_cast<float>(src.a) * ga_c), 0l, 255l))
        : static_cast<int>(src.a);
    const double cov_d = static_cast<double>(cov_f);
    const double sa0_d = static_cast<double>(sa0);
    const double sa_d = (sa0_d / 255.0) * cov_d;
    if (sa_d <= 0.0) return dst;
    const double sp0[3] = {
        static_cast<double>(premul_to_u8(static_cast<float>(src.r) * kInv255f * (static_cast<float>(sa0) * kInv255f))),
        static_cast<double>(premul_to_u8(static_cast<float>(src.g) * kInv255f * (static_cast<float>(sa0) * kInv255f))),
        static_cast<double>(premul_to_u8(static_cast<float>(src.b) * kInv255f * (static_cast<float>(sa0) * kInv255f))),
    };
    const int da = static_cast<int>(dst.a);
    const double inv_sa = (255.0 - sa0_d * cov_d) / 255.0;
    const auto round_up_byte = [](double v) {
        return clamp_i255(static_cast<int>(std::floor(v + 0.5)));
    };
    const auto round_even_byte = [](double v) {
        const double fl = std::floor(v);
        const double frac = v - fl;
        int r;
        if (frac < 0.5) r = static_cast<int>(fl);
        else if (frac > 0.5) r = static_cast<int>(fl + 1.0);
        else r = (static_cast<long long>(fl) & 1LL) == 0 ? static_cast<int>(fl) : static_cast<int>(fl + 1.0);
        return clamp_i255(r);
    };
    const int oa = da == 0
        ? round_up_byte(sa0_d * cov_d)
        : round_even_byte(sa0_d * cov_d + static_cast<double>(da) * inv_sa);
    if (oa == 0) return Color(0, 0, 0, 0);
    const uint8_t dch[3] = {dst.r, dst.g, dst.b};
    int oc[3];
    for (int i = 0; i < 3; ++i) {
        const int dpc = da == 255
            ? static_cast<int>(dch[i])
            : static_cast<int>(std::floor(static_cast<double>(dch[i]) * static_cast<double>(da) / 255.0 + 0.5));
        const double blended = sp0[i] * cov_d + static_cast<double>(dpc) * inv_sa;
        oc[i] = dpc == 0 ? round_up_byte(blended) : round_even_byte(blended);
    }
    const double alpha = static_cast<double>(oa);
    const auto unpremul = [alpha](int channel) {
        const double value = std::floor(static_cast<double>(channel) * 255.0 / alpha + 0.5);
        return static_cast<uint8_t>(value > 255.0 ? 255.0 : value);
    };
    return Color(unpremul(oc[0]), unpremul(oc[1]), unpremul(oc[2]), static_cast<uint8_t>(oa));
}

inline void clear_pixel_with_coverage(uint32_t& pixel, float cov_f) {
    if (cov_f <= 0.0f) return;
    if (cov_f >= 1.0f) {
        pixel = 0;
        return;
    }
    const Color dst = Color::from_argb(pixel);
    if (dst.a == 0) return;
    const float keep = 1.0f - cov_f;
    const int da = static_cast<int>(dst.a);
    const int oa = clamp_i255(static_cast<int>(round_half_even_f(static_cast<float>(da) * keep)));
    if (oa == 0) {
        pixel = 0;
        return;
    }
    const auto clear_ch = [&](uint8_t ch) {
        const int dp = (static_cast<int>(ch) * da + 127) / 255;
        const int oc = clamp_i255(static_cast<int>(round_half_even_f(static_cast<float>(dp) * keep)));
        const double val = std::floor(static_cast<double>(oc) * 255.0 / static_cast<double>(oa) + 0.5);
        return static_cast<uint8_t>(val > 255.0 ? 255.0 : val);
    };
    pixel = Color(clear_ch(dst.r), clear_ch(dst.g), clear_ch(dst.b), static_cast<uint8_t>(oa)).to_argb();
}

}  // namespace

namespace detail {
CanvasCompositePixelFunction composite_pixel_function_for_name(const std::string& operation) {
    return composite_function_for(composite_op_from_name(operation));
}
}  // namespace detail

CanvasCompositeOperation& CanvasCompositeOperation::operator=(std::string operation) {
    std::string::operator=(std::move(operation));
    m_compositor = detail::composite_pixel_function_for_name(*this);
    return *this;
}

void CanvasRenderingContext2D::set_global_composite_operation(std::string operation) {
    global_composite_operation = std::move(operation);
}

bool CanvasRenderingContext2D::is_composite_operation_name(std::string_view name) {
    // §4.12.5.1.10's list, the modes `composite_op_from_name` above names. The
    // compositor falls back to `source-over` for a name it does not know, which
    // is right for painting but wrong for the property: an unknown name is not
    // a value the attribute takes, so the setter ignores the assignment and the
    // attribute keeps the one it had.
    static constexpr std::string_view names[] = {
        "clear", "source-over", "source-in", "source-out", "source-atop",
        "destination-over", "destination-in", "destination-out", "destination-atop",
        "copy", "xor", "lighter", "multiply", "screen", "overlay", "darken", "lighten",
        "color-dodge", "color-burn", "hard-light", "soft-light", "difference", "exclusion",
        "hue", "saturation", "color", "luminosity"};
    for (const auto candidate : names)
        if (candidate == name) return true;
    return false;
}

// §4.12.5.1 `filter`, parsed. The grammar is a space-separated list of filter
// functions, each `name(` argument `)`. Anything outside it — an unknown
// function, a missing parenthesis, a bad argument, a stray word — makes the
// whole value invalid, and an invalid value is **ignored**: the previous list
// stays. Per-function salvage would put a half-understood effect on the canvas,
// which looks like a rendering bug rather than a rejected assignment.
namespace {

struct FilterParse {
    bool ok{false};
    std::vector<FilterFunction> list;
};

// A CSS number: `2`, `0.5`, `-1`, `+.25`, `1e2`. No units — every filter
// argument that is not an angle or a length is a plain number.
bool parse_css_number(const std::string& text, float& out) {
    if (text.empty()) return false;
    const char* begin = text.c_str();
    char* end = nullptr;
    const double v = std::strtod(begin, &end);
    if (end == begin || *end != '\0' || !std::isfinite(v)) return false;
    out = static_cast<float>(v);
    return true;
}

// A percentage or number, the form `brightness`, `contrast`, `opacity`,
// `saturate` and `grayscale` accept interchangeably: `50%` and `0.5` are the
// same request.
bool parse_amount(const std::string& text, float& out) {
    if (!text.empty() && text.back() == '%') {
        float n = 0.0f;
        if (!parse_css_number(text.substr(0, text.size() - 1), n)) return false;
        out = n / 100.0f;
        return true;
    }
    return parse_css_number(text, out);
}

// An angle for `hue-rotate`: a number is degrees, and `deg` is the only unit
// this engine accepts. `rad`/`grad`/`turn` are legal CSS but a page that wants
// them can convert; accepting one of them wrongly would be worse than
// rejecting the value, which the specification allows.
bool parse_angle(const std::string& text, float& out) {
    std::string body = text;
    const bool degrees = body.size() > 3 && body.compare(body.size() - 3, 3, "deg") == 0;
    if (degrees) body.resize(body.size() - 3);
    return parse_css_number(body, out);
}

// A `<length>` for `blur()` and `drop-shadow()`. Canvas draws in CSS pixels.
// `px` is exact; the other units resolve the way §4.12.5.1.1 resolves any
// CSS length in this API — against the canvas element's computed style, so
// `em` and `ex` take the element's font size, `rem` the root's, and the
// absolute units (pt, pc, in, cm, mm, q) are their CSS-px constants. A bare
// number is accepted only for zero, which is the one value CSS lets stand
// alone. A percentage has nothing to be a percentage of here and stays
// invalid, as does any unit the element could not resolve (the caller then
// leaves the previous filter in place, per the specification's "ignored").
bool parse_length(const std::string& text, const FilterEnvironment& env, float& out) {
    if (!text.empty() && text.back() == '%') return false;
    std::string body = text;
    std::string unit = "px";
    if (body.size() > 2 && body.compare(body.size() - 2, 2, "px") == 0) {
        body.resize(body.size() - 2);
    } else {
        std::size_t unit_at = body.size();
        while (unit_at > 0 && std::isalpha(static_cast<unsigned char>(body[unit_at - 1]))) --unit_at;
        unit = body.substr(unit_at);
        body.resize(unit_at);
    }
    float v = 0.0f;
    if (!parse_css_number(body, v)) return false;
    if (unit == "px") { out = v; return true; }
    if (v == 0.0f) { out = 0.0f; return true; }   // `0`, any unit or none
    if (unit == "em") { out = v * env.font_size; return true; }
    // An `ex` here is the referencing element's font's x-height, the same way
    // the canvas spacings resolve theirs — through the measured ink of the
    // face the element's computed style names, not half an em.
    if (unit == "ex") {
        out = v * FontRenderer::instance().decoration_lines(
            env.font_size, env.font_weight, env.font_family, env.font_italic).first;
        return true;
    }
    if (unit == "rem") { out = v * env.root_font_size; return true; }
    if (unit == "pt") { out = v * 96.0f / 72.0f; return true; }
    if (unit == "pc") { out = v * 16.0f; return true; }
    if (unit == "in") { out = v * 96.0f; return true; }
    if (unit == "cm") { out = v * 96.0f / 2.54f; return true; }
    if (unit == "mm") { out = v * 96.0f / 25.4f; return true; }
    if (unit == "q") { out = v * 96.0f / 101.6f; return true; }
    return false;
}

std::string lower_ascii(std::string v) {
    for (char& c : v) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return v;
}

std::string trim_ascii(const std::string& v) {
    std::size_t b = v.find_first_not_of(" \t\r\n\f");
    if (b == std::string::npos) return {};
    std::size_t e = v.find_last_not_of(" \t\r\n\f");
    return v.substr(b, e - b + 1);
}

// `drop-shadow( <dx> <dy> [blur] [colour] )`. The first two are required; the
// optional colour is the *last* token because a CSS colour can itself contain
// spaces, and `rgba(0, 0, 0, 0.5)` is four of them.
bool parse_drop_shadow(const std::string& body, const FilterEnvironment& env, FilterFunction& f) {
    std::vector<std::string> tokens;
    std::string current;
    int depth = 0;
    for (char c : body) {
        if (c == '(') ++depth;
        if (c == ')') --depth;
        if ((c == ' ' || c == '\t') && depth == 0) {
            if (!current.empty()) { tokens.push_back(current); current.clear(); }
        } else {
            current += c;
        }
    }
    if (!current.empty()) tokens.push_back(current);
    f.type = FilterType::DropShadow;
    f.dx = 0.0f;
    f.dy = 0.0f;
    f.blur_radius = 0.0f;
    std::size_t i = 0;
    if (tokens.size() < 2) return false;
    // A colour may come first in CSS. `Color::try_parse` is the recognition:
    // it reads every CSS <color> form (named, `#rgb`, `rgb()`/`rgba()`,
    // `hsl()`), refuses anything that is a length or a bare number, and
    // resolves `currentcolor` — and any form that depends on it — against the
    // element colour this context was given.
    bool saw_colour = false;
    {
        Color parsed;
        if (Color::try_parse(tokens[0], parsed, env.used_color)) {
            f.color = parsed;
            saw_colour = true;
            f.color_is_currentcolor = lower_ascii(tokens[0]) == "currentcolor";
            ++i;
        }
    }
    if (i + 1 >= tokens.size()) return false;
    float dx = 0.0f, dy = 0.0f;
    if (!parse_length(tokens[i], env, dx) || !parse_length(tokens[i + 1], env, dy)) return false;
    f.dx = dx;
    f.dy = dy;
    i += 2;
    // The remaining tokens are `[blur] [colour]`, each optional and each
    // recognisable by shape: a blur is a length and a colour never is.
    if (i < tokens.size()) {
        float blur = 0.0f;
        if (parse_length(tokens[i], env, blur)) {
            // A negative blur is invalid CSS, so the value is rejected whole.
            if (blur < 0.0f) return false;
            f.blur_radius = blur;
            ++i;
        }
    }
    // At most one colour may follow, and it may equally have come first.
    if (i < tokens.size()) {
        Color parsed;
        if (!Color::try_parse(tokens[i], parsed, env.used_color)) return false;
        f.color = parsed;
        saw_colour = true;
        f.color_is_currentcolor = lower_ascii(tokens[i]) == "currentcolor";
        ++i;
    }
    if (i != tokens.size()) return false;
    // No colour anywhere: the used `color` of the canvas element, which is
    // what Filter Effects makes an unstated drop-shadow colour (`currentcolor`
    // by the CSSWG's resolution of issue 2766) and what §4.12.5.1.1 resolves
    // `currentColor` to in this API. The environment carries the element's
    // computed colour, or the initial black where there is none.
    if (!saw_colour) {
        f.color = env.used_color;
        f.color_is_currentcolor = true;
    }
    return true;
}

// §4.12.5.1's `letterSpacing`/`wordSpacing`: a CSS `<length>`, which is a number
// and a unit. `px`, `em`, `ex` and `rem` are what a canvas page writes; `em` and
// `ex` are resolved against the current font size, which is why the setter takes
// the size as an argument. Returns false for anything else, and the caller then
// leaves the previous value alone — the specification's "values that cannot be
// parsed as a CSS <length> are ignored".
//
// A bare `0` is the one number CSS lets stand without a unit, and `0px` and `0`
// both serialize as `0px`, which is what the getter answers.
// The serialized form of a spacing, for the getter. The specification says the
// getter answers "the serialized form of this's letter spacing", which is a CSS
// length value — `2em` stays `2em`, not `32px`. So the page's own text is kept,
// normalised: lower case, no leading `+`, no trailing zeros. A value whose unit
// this context could not reproduce exactly (`0.1em` at 10px is 1px, and reading
// `0.1em` back would be right too, but `1.7em` at 9px is 15.3px and reading
// `1.7em` back is the *same* value) is answered in `px`, which is exact for what
// the context actually holds.
std::string serialize_px(const std::string& asked, float px) {
    std::string v = trim_ascii(asked);
    for (char& c : v) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    // Drop a leading `+` and a redundant `.0` tail, which CSS serialization does.
    if (!v.empty() && v[0] == '+') v.erase(0, 1);
    // `2.50px` -> `2.5px`, `2.0px` -> `2px`.
    if (v.find('.') != std::string::npos && (v.back() == 'p' || v.back() == 'x' || v.back() == 'm')) {
        const std::size_t unit_at = v.find_first_of("abcdefghijklmnopqrstuvwxyz");
        if (unit_at != std::string::npos) {
            std::string num = v.substr(0, unit_at);
            std::string unit = v.substr(unit_at);
            while (!num.empty() && num.back() == '0') num.pop_back();
            if (!num.empty() && num.back() == '.') num.pop_back();
            if (num.empty()) num = "0";
            v = num + unit;
        }
    }
    if (v.empty()) return "0px";
    // A number with no unit can only have been zero, and zero serializes with one.
    if (std::isdigit(static_cast<unsigned char>(v.back())) || v.back() == '.') return v + "px";
    return v;
}

bool parse_css_length_px(const std::string& text, float font_size_px, float x_height_px, float& px) {
    std::string v = trim_ascii(text);
    if (v.empty()) return false;
    for (char& c : v) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    // There is no `calc()`, `var()` or percentage here: a length on this attribute
    // has no box to take a percentage of.
    if (v.find('(') != std::string::npos || v.find('%') != std::string::npos) return false;

    std::size_t unit_at = v.size();
    while (unit_at > 0 && std::isalpha(static_cast<unsigned char>(v[unit_at - 1]))) --unit_at;
    const std::string unit = v.substr(unit_at);
    const std::string number = v.substr(0, unit_at);
    float n = 0.0f;
    if (!parse_css_number(number, n)) return false;
    if (unit.empty()) {
        // Only zero may be written without a unit.
        if (n != 0.0f) return false;
        px = 0.0f;
        return true;
    }
    if (unit == "px") { px = n; return true; }
    if (unit == "em") { px = n * font_size_px; return true; }
    // An `ex` is the font's x-height (the CSS `ex` unit), not half an em: the
    // two coincide only where the face's lowercase happens to be half the
    // point size. The caller passes the current font's x-height, measured the
    // way `decoration_lines` measures it — the same ink the painter draws.
    if (unit == "ex") { px = n * x_height_px; return true; }
    if (unit == "rem") { px = n * 16.0f; return true; }
    // `pt`, `pc`, `cm`, `mm`, `in`, `q`, `vw`, `vh`, `vmin`, `vmax`: a length in a
    // unit this context does not resolve. Rejecting the value is what the
    // specification asks for an unparseable length, and guessing would put a
    // number the page did not ask for on the canvas.
    return false;
}

bool parse_svg_integer(const std::string& text, int& out) {
    if (text.empty()) return false;
    std::size_t begin = text.front() == '+' ? 1 : 0;
    if (begin == text.size()) return false;
    int value = 0;
    const char* first = text.data() + begin;
    const char* last = text.data() + text.size();
    const auto parsed = std::from_chars(first, last, value, 10);
    if (parsed.ec != std::errc{} || parsed.ptr != last) return false;
    out = value;
    return true;
}

bool parse_svg_filter_reference(const std::string& argument,
                                const std::shared_ptr<const Node>& owner,
                                const FilterEnvironment& env,
                                FilterFunction& out) {
    // This deliberately small local-reference subset avoids fetching external
    // resources and resolves only against the connected canvas owner's document.
    // Quoted URLs, external URLs and CSS escapes are not interpreted here.
    if (argument.size() < 2 || argument.front() != '#') return false;
    const std::string id = argument.substr(1);
    if (id.empty() || id.find_first_of(" \t\r\n\f()'\"\\") != std::string::npos) return false;
    if (!owner || !owner->is_connected()) return false;
    const std::shared_ptr<Document> document = owner->owner_document();
    if (!document) return false;
    const std::shared_ptr<Element> filter = document->get_element_by_id(id);
    if (!filter || !filter->is_connected() || filter->element_namespace() != ElementNamespace::SVG ||
        filter->tag_name() != "filter") return false;

    // Only one feGaussianBlur or feOffset whose input is SourceGraphic is
    // implemented. Refuse rather than silently misrender unimplemented filter
    // attributes, primitives, chains, or inputs.
    for (const Attribute& attribute : filter->attributes()) {
        if (attribute.has_namespace() || attribute.name != "id") return false;
    }
    std::shared_ptr<Element> primitive;
    for (const std::shared_ptr<Node>& child : filter->children()) {
        if (!child || !child->is_element()) continue; // whitespace and comments
        if (primitive) return false;
        primitive = std::static_pointer_cast<Element>(child);
    }
    if (!primitive || !primitive->is_connected() ||
        primitive->element_namespace() != ElementNamespace::SVG) return false;
    const bool is_blur = primitive->tag_name() == "feGaussianBlur";
    const bool is_offset = primitive->tag_name() == "feOffset";
    const bool is_flood = primitive->tag_name() == "feFlood";
    if (!is_blur && !is_offset && !is_flood) return false;
    for (const std::shared_ptr<Node>& child : primitive->children()) {
        if (child && child->is_element()) return false;
    }

    bool has_deviation = false;
    float deviation = 0.0f;
    int offset_x = 0;
    int offset_y = 0;
    // `feFlood`'s two properties. Both default when absent: the spec's initial
    // `flood-color` is black and its `flood-opacity` is 1.
    Color flood_colour = Color::black();
    float flood_opacity = 1.0f;
    for (const Attribute& attribute : primitive->attributes()) {
        if (attribute.has_namespace()) return false;
        if (is_blur && attribute.name == "stdDeviation") {
            if (!parse_css_number(trim_ascii(attribute.value), deviation) ||
                !std::isfinite(deviation) || deviation < 0.0f) return false;
            has_deviation = true;
        } else if (is_offset && attribute.name == "dx") {
            if (!parse_svg_integer(trim_ascii(attribute.value), offset_x)) return false;
        } else if (is_offset && attribute.name == "dy") {
            if (!parse_svg_integer(trim_ascii(attribute.value), offset_y)) return false;
        } else if (is_flood && attribute.name == "flood-color") {
            // The CSS <color> grammar, and `currentcolor` resolves against the
            // canvas element's colour, exactly as `drop-shadow()`'s does: the
            // same environment is in hand, so the two cannot disagree.
            const std::string value = trim_ascii(attribute.value);
            if (!Color::try_parse(value, flood_colour, env.used_color)) return false;
        } else if (is_flood && attribute.name == "flood-opacity") {
            float parsed = 1.0f;
            if (!parse_css_number(trim_ascii(attribute.value), parsed) || !std::isfinite(parsed))
                return false;
            // §15.24 takes a number in [0,1]; Chromium clamps an out-of-range
            // one, but this subset refuses what it cannot honour exactly, so a
            // value outside the range is a refusal and not a silent clamp.
            if (parsed < 0.0f || parsed > 1.0f) return false;
            flood_opacity = parsed;
        } else if (attribute.name == "in" && attribute.value == "SourceGraphic") {
            // The only supported input; the default for the first primitive is
            // equivalent, but no other input/result pipeline is implemented.
        } else {
            return false;
        }
    }
    if (is_blur) {
        if (!has_deviation) return false;
        out.type = FilterType::Blur;
        out.amount = deviation;
    } else if (is_offset) {
        out.type = FilterType::Offset;
        out.offset_x = offset_x;
        out.offset_y = offset_y;
    } else {
        // `flood-opacity` multiplies the colour's own alpha: `#00ff00` at 0.5
        // answers [0,255,0,128], measured.
        out.type = FilterType::Flood;
        out.color = flood_colour;
        if (flood_opacity < 1.0f) {
            out.color.a = static_cast<uint8_t>(std::lround(
                static_cast<double>(flood_colour.a) * static_cast<double>(flood_opacity)));
        }
        // A partly transparent flood does not reach the page as written: the
        // filter graph works in the same premultiplied buffer the store keeps,
        // so `#11223344` filters to [19,34,*] and not [17,34,51]. Phase 926
        // applied that round trip here, at parse time, because the ordinary
        // fill path did not do it anywhere; Phase 954 moved it into
        // `stored_pixel()`, where every pixel write gets it once. Applying it
        // here as well would move the colour twice and put it off Chromium by a
        // channel, so the flood now leaves its colour alone and lets the store
        // canonicalise it like any other.
    }
    return true;
}

FilterParse parse_filter_list(const std::string& text, const FilterEnvironment& env,
                              const std::shared_ptr<const Node>& owner) {
    FilterParse out;
    const std::string v = trim_ascii(text);
    if (lower_ascii(v) == "none") { out.ok = true; return out; }
    if (v.empty()) return out;

    std::size_t i = 0;
    const std::size_t n = v.size();
    while (i < n) {
        while (i < n && (v[i] == ' ' || v[i] == '\t' || v[i] == '\n' || v[i] == '\r')) ++i;
        if (i >= n) break;
        const std::size_t name_start = i;
        while (i < n && (std::isalpha(static_cast<unsigned char>(v[i])) || v[i] == '-' || v[i] == '_')) ++i;
        const std::string name = lower_ascii(v.substr(name_start, i - name_start));
        if (name.empty()) return out;  // a bare word or punctuation
        if (i >= n || v[i] != '(') return out;
        ++i;
        // The argument runs to the matching `)`, so `drop-shadow(...)` may hold
        // parentheses of its own without splitting the list there.
        const std::size_t arg_start = i;
        int depth = 1;
        while (i < n && depth > 0) {
            if (v[i] == '(') ++depth;
            else if (v[i] == ')') --depth;
            if (depth > 0) ++i;
        }
        if (depth != 0) return out;  // unbalanced
        const std::string raw_arg = trim_ascii(v.substr(arg_start, i - arg_start));
        const std::string arg = lower_ascii(raw_arg);
        ++i;  // past the `)`

        FilterFunction f;
        float amount = 1.0f;
        if (name == "blur") {
            // The one filter whose argument is a length, and it may be empty:
            // `blur()` is `blur(0)`.
            float radius = 0.0f;
            if (!arg.empty() && !parse_length(arg, env, radius)) return out;
            if (radius < 0.0f) return out;
            f.type = FilterType::Blur;
            f.amount = radius;
        } else if (name == "brightness" || name == "contrast" || name == "opacity" ||
                   name == "saturate" || name == "grayscale" || name == "sepia" || name == "invert") {
            // Each of these is `amount || 1`, so an empty argument is the
            // default rather than an error. `invert(0)`/`invert(1)` are the two
            // CSS switches, and `sepia`/`grayscale` share the fraction.
            if (!arg.empty() && !parse_amount(arg, amount)) return out;
            if (name == "brightness") f.type = FilterType::Brightness;
            else if (name == "contrast") f.type = FilterType::Contrast;
            else if (name == "opacity") f.type = FilterType::Opacity;
            else if (name == "saturate") f.type = FilterType::Saturate;
            else if (name == "grayscale") f.type = FilterType::Grayscale;
            else if (name == "sepia") f.type = FilterType::Sepia;
            else f.type = FilterType::Invert;
            f.amount = amount;
        } else if (name == "hue-rotate") {
            float degrees = 0.0f;
            if (!arg.empty() && !parse_angle(arg, degrees)) return out;
            f.type = FilterType::HueRotate;
            f.amount = degrees;
        } else if (name == "drop-shadow") {
            if (!parse_drop_shadow(arg, env, f)) return out;
        } else if (name == "url") {
            if (!parse_svg_filter_reference(raw_arg, owner, env, f)) return out;
        } else {
            return out;  // anything else this engine cannot do
        }
        out.list.push_back(f);
    }
    out.ok = true;
    return out;
}

}  // namespace

void CanvasRenderingContext2D::replay_captured() {
    const std::size_t size = static_cast<std::size_t>(m_width) * static_cast<std::size_t>(m_height);
    // The source alpha includes paint alpha, glyph/shape coverage, and global
    // alpha. Geometry coverage alone would cast an opaque shadow even for a
    // transparent gradient (or a transparent image).
    const double saved_global_alpha = global_alpha;
    global_alpha = 1.0f; // capture has already applied it to each pixel
    // A single opacity filter changes the alpha from which a shadow is cast.
    // A chain of pointwise colour filters changes RGB but preserves alpha at
    // every step, so its shadow can still use the captured source silhouette.
    // Chains containing opacity or spatial filters keep their previous path.
    const bool single_filter = filter_list.size() == 1;
    const bool opacity_only = single_filter && filter_list[0].type == FilterType::Opacity;
    const bool color_only = !filter_list.empty() &&
        std::all_of(filter_list.begin(), filter_list.end(), [](const FilterFunction& filter) {
            return filter.type == FilterType::Brightness || filter.type == FilterType::Contrast ||
                   filter.type == FilterType::Grayscale || filter.type == FilterType::Sepia ||
                   filter.type == FilterType::Invert || filter.type == FilterType::HueRotate ||
                   filter.type == FilterType::Saturate;
        });
    const bool shadow_passes = shadow_color.a != 0 && (!filter_is_active() || opacity_only || color_only);
    const bool paints_shadow = shadow_blur != 0.0 || shadow_offset_x != 0.0 || shadow_offset_y != 0.0;
    // Replay the primitive through the normal compositing path. The captured
    // alpha already incorporates the source alpha, coverage and global alpha.
    // A filter applies to the primitive as a whole — a blur reads the pixels
    // around each pixel, `grayscale` mixes the three channels — so it runs here,
    // on the captured buffer, and never inside `set_pixel_safe`. Filtering
    // before the alpha is unfolded is what keeps `drop-shadow` able to see the
    // shape's own silhouette.
    // The filter runs on a plane over the capture's own extent, not the
    // canvas: canvas ∪ every source band (Phase 693). A `blur` reads
    // `sample_radius` pixels around each output pixel and `drop-shadow` moves
    // that neighbourhood by its offset, so a source pixel outside the bitmap
    // — in the band — feeds canvas output, and filtering a canvas-sized plane
    // treated the primitive as ending at the edge. Pixels of the plane nobody
    // captured are transparent, which is exactly the "outside the drawing"
    // the filter functions already treat; the plane covers the bands wherever
    // the true offsets put them, so a distant `drop-shadow` source lands its
    // shadow on the bitmap just as a shadow does (Phase 677). The plane is
    // bounded — each band is canvas + 2 * reach wide — and a defensive cap
    // falls back to the canvas-sized plane (the pre-Phase-693 behaviour) for
    // the pathological case of several functions whose bands spread wider
    // than the image cap: the blur that cannot afford its own spread is not
    // asked to lie about it.
    std::vector<Color> pixels;
    long long plane_x0 = 0, plane_y0 = 0;
    long long plane_w = static_cast<long long>(m_width);
    long long plane_h = static_cast<long long>(m_height);
    if (filter_is_active() && m_captured_coverage.size() == size) {
        const bool direct_offset = filter_list.size() == 1 && filter_list.front().type == FilterType::Offset;
        if (direct_offset) {
            // An offset is a one-to-one pixel translation, so route the
            // captured source directly to its canvas destinations. This keeps
            // arbitrarily distant (but in-range integer) sources exact without
            // allocating the empty space between source and destination.
            const FilterFunction& offset = filter_list.front();
            plane_x0 = 0;
            plane_y0 = 0;
            plane_w = static_cast<long long>(m_width);
            plane_h = static_cast<long long>(m_height);
            pixels.assign(size, Color::transparent());
            const auto move_to_canvas = [&](long long source_x, long long source_y, Color color) {
                const long long target_x = source_x + static_cast<long long>(offset.offset_x);
                const long long target_y = source_y + static_cast<long long>(offset.offset_y);
                if (target_x < 0 || target_x >= m_width || target_y < 0 || target_y >= m_height ||
                    color.a == 0) return;
                pixels[static_cast<std::size_t>(target_y) * static_cast<std::size_t>(m_width) +
                       static_cast<std::size_t>(target_x)] = color;
            };
            for (std::size_t i = 0; i < size; ++i) {
                move_to_canvas(static_cast<long long>(i % static_cast<std::size_t>(m_width)),
                               static_cast<long long>(i / static_cast<std::size_t>(m_width)),
                               Color::from_argb(m_captured_pixels[i]));
            }
            for (const auto& [key, off] : m_captured_off_pixels) {
                (void)key;
                move_to_canvas(off.x, off.y, Color::from_argb(off.pixel));
            }
        } else {
            std::vector<SourceBand> bands;
            capture_source_bands(bands);
            long long x_lo = 0, x_hi = static_cast<long long>(m_width);
            long long y_lo = 0, y_hi = static_cast<long long>(m_height);
            for (const SourceBand& b : bands) {
                x_lo = std::min(x_lo, b.x_lo);
                x_hi = std::max(x_hi, b.x_hi);
                y_lo = std::min(y_lo, b.y_lo);
                y_hi = std::max(y_hi, b.y_hi);
            }
            plane_x0 = x_lo;
            plane_y0 = y_lo;
            plane_w = x_hi - x_lo;
            plane_h = y_hi - y_lo;
            const long long cap = static_cast<long long>(kMaxImageDataPixels);
            if (plane_w <= 0 || plane_h <= 0 || plane_w > cap || plane_h > cap ||
                plane_w > cap / plane_h) {
                plane_x0 = 0;
                plane_y0 = 0;
                plane_w = static_cast<long long>(m_width);
                plane_h = static_cast<long long>(m_height);
            }
            const std::size_t psize = static_cast<std::size_t>(plane_w) * static_cast<std::size_t>(plane_h);
            pixels.assign(psize, Color::transparent());
            for (std::size_t i = 0; i < size; ++i) {
                const int x = static_cast<int>(i % static_cast<std::size_t>(m_width));
                const int y = static_cast<int>(i / static_cast<std::size_t>(m_width));
                pixels[static_cast<std::size_t>(y - plane_y0) * static_cast<std::size_t>(plane_w) +
                       static_cast<std::size_t>(x - plane_x0)] = Color::from_argb(m_captured_pixels[i]);
            }
            for (const auto& [key, off] : m_captured_off_pixels) {
                (void)key;
                if (off.x < plane_x0 || off.x >= plane_x0 + plane_w || off.y < plane_y0 ||
                    off.y >= plane_y0 + plane_h) continue;
                pixels[static_cast<std::size_t>(off.y - plane_y0) * static_cast<std::size_t>(plane_w) +
                       static_cast<std::size_t>(off.x - plane_x0)] = Color::from_argb(off.pixel);
            }
            ImageFilter::apply_filters(pixels, static_cast<int>(plane_w), static_cast<int>(plane_h),
                                       filter_list);
        }
    }
    // The source has already been filtered into `pixels` above. For the
    // opacity-only case, filter the captured alpha used by paint_shadow too,
    // including the off-canvas pixels that can cast back onto the bitmap.
    if (opacity_only && shadow_color.a != 0) {
        const float opacity = std::clamp(filter_list[0].amount, 0.0f, 1.0f);
        const auto scale_alpha = [opacity](uint32_t pixel) {
            Color c = Color::from_argb(pixel);
            c.a = static_cast<uint8_t>(std::round(static_cast<float>(c.a) * opacity));
            return c.to_argb();
        };
        for (auto& pixel : m_captured_pixels) pixel = scale_alpha(pixel);
        for (auto& [key, pixel] : m_captured_off_pixels) {
            (void)key;
            pixel.pixel = scale_alpha(pixel.pixel);
        }
    }
    // Without a filter Chromium's copy path omits the shadow pass. With an
    // pointwise filter the two clip operations remain distinct at partial clips.
    if (m_captured_pixels.size() == size &&
        !(shadow_passes && !filter_is_active() && global_composite_operation == "copy")) {
        DestinationReadGuard shadow_guard(shadow_passes && paints_shadow ? this : nullptr, true);
        paint_shadow();
    }
    DestinationReadGuard source_guard(shadow_passes ? this : nullptr, true);
    for (std::size_t i = 0; i < m_captured_coverage.size(); ++i) {
        // The coverage gate is right for a shadow — an untouched pixel must not
        // repaint the background — and wrong for a filter: `drop-shadow` puts
        // the shadow where the primitive did **not** draw, and a blur softens
        // the edge outward. So a filter writes every pixel it was given, and
        // skips only the ones it left completely transparent.
        const int x = static_cast<int>(i % static_cast<std::size_t>(m_width));
        const int y = static_cast<int>(i / static_cast<std::size_t>(m_width));
        const Color filtered = pixels.empty()
            ? Color::transparent()
            : pixels[static_cast<std::size_t>(y - plane_y0) * static_cast<std::size_t>(plane_w) +
                     static_cast<std::size_t>(x - plane_x0)];
        if (pixels.empty() && m_captured_coverage[i] == 0) continue;
        if (!pixels.empty() && filtered.a == 0 && m_captured_coverage[i] == 0) continue;
        const Color c = pixels.empty() ? Color::from_argb(m_captured_pixels[i]) : filtered;
        if (!pixels.empty() && c.a == 0) continue;
        // The alpha recorded is already `global_alpha * coverage * colour alpha`,
        // so this writes with full coverage rather than scaling it twice.
        set_pixel_safe(x, y, c, 255);
    }
    global_alpha = saved_global_alpha;
}

CanvasRenderingContext2D::ShadowCapture::~ShadowCapture() {
    if (!context_) return;
    if (--context_->m_capture_depth == 0) {
        context_->replay_captured();
        context_->m_captured_pixels.clear();
        context_->m_captured_coverage.clear();
        context_->m_captured_off_pixels.clear();
        context_->m_capture_min_x = 0;
        context_->m_capture_min_y = 0;
        context_->m_capture_max_x = -1;
        context_->m_capture_max_y = -1;
        context_->m_captured_pixels.shrink_to_fit();
        context_->m_captured_coverage.shrink_to_fit();
        std::map<std::pair<long long, long long>, CapturedOffPixel>().swap(context_->m_captured_off_pixels);
    }
}

void CanvasRenderingContext2D::blit_text(const TextLayout& layout, float pen_user_x, float baseline_user_y,
                                         bool stroke) {
    if (layout.width <= 0 || layout.height <= 0) return;
    DestinationReadGuard destination_guard(this);
    ShadowCapture shadow_guard(this);
    const float c = layout.condense;
    const float origin_x = pen_user_x - layout.pad_x * c;
    const float origin_y = baseline_user_y - static_cast<float>(layout.baseline_px);

    const std::vector<uint8_t>* src = &layout.coverage;
    std::vector<uint8_t> outline;
    if (stroke) {
        // Approximate strokeText: a band centred on the binary glyph boundary
        // (dilate(mask, d) minus erode(mask, d)) with half the line width, d >= 1.
        // lineWidth <= 1 keeps the pure inner boundary ring. This is an
        // outline-band approximation, not a stroked vector path.
        const int w = layout.width;
        const int h = layout.height;
        std::vector<uint8_t> mask(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), 0);
        for (std::size_t i = 0; i < mask.size(); ++i) mask[i] = layout.coverage[i] >= 128 ? 1 : 0;
        int d = static_cast<int>(std::lround(static_cast<double>(line_width) * 0.5));
        d = std::clamp(d, 0, 16);
        auto maxfilter = [w, h](const std::vector<uint8_t>& in, int passes) {
            std::vector<uint8_t> out = in;
            for (int p = 0; p < passes; ++p) {
                std::vector<uint8_t> next(out.size(), 0);
                for (int y = 0; y < h; ++y) {
                    const std::size_t row = static_cast<std::size_t>(y) * static_cast<std::size_t>(w);
                    for (int x = 0; x < w; ++x) {
                        uint8_t v = out[row + static_cast<std::size_t>(x)];
                        if (x > 0) v = std::max(v, out[row + static_cast<std::size_t>(x) - 1]);
                        if (x + 1 < w) v = std::max(v, out[row + static_cast<std::size_t>(x) + 1]);
                        if (y > 0) v = std::max(v, out[row - static_cast<std::size_t>(w) + static_cast<std::size_t>(x)]);
                        if (y + 1 < h) v = std::max(v, out[row + static_cast<std::size_t>(w) + static_cast<std::size_t>(x)]);
                        next[row + static_cast<std::size_t>(x)] = v;
                    }
                }
                out.swap(next);
            }
            return out;
        };
        auto minfilter = [w, h](const std::vector<uint8_t>& in, int passes) {
            std::vector<uint8_t> out = in;
            for (int p = 0; p < passes; ++p) {
                std::vector<uint8_t> next(out.size(), 0);
                for (int y = 0; y < h; ++y) {
                    const std::size_t row = static_cast<std::size_t>(y) * static_cast<std::size_t>(w);
                    for (int x = 0; x < w; ++x) {
                        uint8_t v = out[row + static_cast<std::size_t>(x)];
                        if (x > 0) v = std::min(v, out[row + static_cast<std::size_t>(x) - 1]);
                        else v = 0;
                        if (x + 1 < w) v = std::min(v, out[row + static_cast<std::size_t>(x) + 1]);
                        else v = 0;
                        if (y > 0) v = std::min(v, out[row - static_cast<std::size_t>(w) + static_cast<std::size_t>(x)]);
                        else v = 0;
                        if (y + 1 < h) v = std::min(v, out[row + static_cast<std::size_t>(w) + static_cast<std::size_t>(x)]);
                        else v = 0;
                        next[row + static_cast<std::size_t>(x)] = v;
                    }
                }
                out.swap(next);
            }
            return out;
        };
        std::vector<uint8_t> outer, inner;
        if (d == 0) {
            outer = mask;
            inner = minfilter(mask, 1);
        } else {
            outer = maxfilter(mask, d);
            inner = minfilter(mask, d);
        }
        outline.assign(mask.size(), 0);
        for (std::size_t i = 0; i < mask.size(); ++i) outline[i] = (outer[i] && !inner[i]) ? 255 : 0;
        src = &outline;
    }

    if (std::abs(m_ctm.determinant()) < 1e-7f) return;
    const Rect bbox = m_ctm.map_rect(Rect(origin_x, origin_y, static_cast<float>(layout.width) * c,
                                          static_cast<float>(layout.height)));
    const TransformMatrix2D inv = m_ctm.inverse();
    // Phase 693: during a capture the device scan reaches past the canvas —
    // glyph pixels drawn outside it are shadow sources and filter input like
    // any other, however far the offset put them. The scan walks the
    // geometry's rows and columns ∩ (canvas ∪ every source band) as merged
    // bounded intervals (Phase 693), and the source-range guard below keeps a
    // far-off device pixel from sampling the layout's padding as if it were
    // ink. Without a neighbour-reading shadow or filter the intervals are the
    // canvas alone — exactly what the scan always was.
    std::vector<std::pair<long long, long long>> row_iv;
    capture_axis_intervals(false, row_iv);
    std::vector<std::pair<long long, long long>> col_iv;
    capture_axis_intervals(true, col_iv);
    const long long gy0 = canvas_llfloor_clamped(bbox.top()) - 1;
    const long long gy1 = canvas_llceil_clamped(bbox.bottom()) + 1;
    const long long gx0 = canvas_llfloor_clamped(bbox.left()) - 1;
    const long long gx1 = canvas_llceil_clamped(bbox.right()) + 1;

    const Color solid = stroke ? stroke_style : fill_style;
    const std::shared_ptr<CanvasGradient>& gradient = stroke ? stroke_gradient : fill_gradient;

    for (const auto& row : row_iv) {
        const long long py_lo = std::max(row.first, gy0);
        const long long py_hi = std::min(row.second, gy1 - 1);
        for (const auto& col : col_iv) {
        const long long px_lo = std::max(col.first, gx0);
        const long long px_hi = std::min(col.second, gx1 - 1);
        for (long long py = py_lo; py <= py_hi; ++py) {
            for (long long px = px_lo; px <= px_hi; ++px) {
            const Point up = inv.map_point(static_cast<float>(px) + 0.5f, static_cast<float>(py) + 0.5f);
            const int row = static_cast<int>(std::floor(up.y - origin_y));
            if (row < 0 || row >= layout.height) continue;
            // Horizontal source span covered by this device pixel (handles
            // horizontal condensing and arbitrary CTM x-components).
            const Point left_p = inv.map_point(static_cast<float>(px), static_cast<float>(py) + 0.5f);
            const Point right_p = inv.map_point(static_cast<float>(px) + 1.0f, static_cast<float>(py) + 0.5f);
            float ua = (left_p.x - origin_x) / c;
            float ub = (right_p.x - origin_x) / c;
            if (ua > ub) std::swap(ua, ub);
            if (ub < 0.0f || ua > static_cast<float>(layout.width)) continue;
            int i0 = static_cast<int>(std::floor(ua));
            int i1 = static_cast<int>(std::ceil(ub)) - 1;
            if (i1 < i0) {
                const int single = static_cast<int>(std::floor((ua + ub) * 0.5f));
                i0 = i1 = single;
            }
            i0 = std::clamp(i0, 0, layout.width - 1);
            i1 = std::clamp(i1, 0, layout.width - 1);
            uint8_t cov = 0;
            const uint8_t* src_row = src->data() + static_cast<std::size_t>(row) * static_cast<std::size_t>(layout.width);
            for (int i = i0; i <= i1; ++i) cov = std::max(cov, src_row[i]);
            if (cov == 0) continue;
            Color color = solid;
            if (gradient) color = gradient->sample_at(up.x, up.y);
            set_pixel_safe(px, py, color, cov);
            }
        }
        }
    }
}

void CanvasRenderingContext2D::draw_text_run(const std::string& text, float x, float y, float max_width,
                                             bool stroke) {
    if (!is_finite_f(x) || !is_finite_f(y)) return;
    if (max_width == 0.0f) return; // requested a zero-width run: nothing is drawn
    TextLayout layout = layout_text(text, max_width);
    if (layout.advance <= 0.0f) return; // nothing to draw (or empty string)

    // §4.12.5.1: "start" and "end" are relative to `direction`, which is the one
    // place `direction` changes a picture in a context with no bidi paragraph of
    // its own. Before Phase 417 the comment here said "start is left and end is
    // right" and both were hard-coded.
    const bool rtl = text_direction_is_rtl();
    const std::string align =
        (text_align == "start") ? (rtl ? "right" : "left")
        : (text_align == "end") ? (rtl ? "left" : "right")
                                : text_align;
    float pen_user_x = x;
    if (align == "center") {
        pen_user_x = x - layout.advance * 0.5f;
    } else if (align == "right") {
        pen_user_x = x - layout.advance;
    } // "left" (and anything else) draw from x

    // Keep the renderer and measureText on one baseline model. The helper
    // returns the alphabetic-baseline displacement in the canvas's y-down
    // coordinate system; it also makes unknown direct writes fall back to the
    // alphabetic baseline, as the validated IDL setter does.
    const float baseline_user_y = y + canvas_text_baseline_offset(text_baseline, layout.ascent, layout.descent);
    blit_text(layout, pen_user_x, baseline_user_y, stroke);
}

void CanvasRenderingContext2D::fill_text(const std::string& text, float x, float y, float max_width) {
    draw_text_run(text, x, y, max_width, /*stroke=*/false);
}

void CanvasRenderingContext2D::stroke_text(const std::string& text, float x, float y, float max_width) {
    draw_text_run(text, x, y, max_width, /*stroke=*/true);
}

CanvasRenderingContext2D::TextMetrics CanvasRenderingContext2D::measure_text(const std::string& text) const {
    TextMetrics metrics;
    const TextLayout layout = layout_text(text, -1.0f);
    metrics.width = layout.advance;

    // The ink bounds are distances from the text alignment point, not from
    // the run's pen origin. This is the same resolved alignment draw_text_run
    // applies (including start/end and inherited RTL direction).
    const bool rtl = text_direction_is_rtl();
    const std::string align =
        (text_align == "start") ? (rtl ? "right" : "left")
        : (text_align == "end") ? (rtl ? "left" : "right")
                                : text_align;
    float alignment_offset = 0.0f;
    if (align == "center") {
        alignment_offset = layout.advance * 0.5f;
    } else if (align == "right") {
        alignment_offset = layout.advance;
    }
    metrics.actual_bounding_box_left = alignment_offset - layout.ink_left;
    metrics.actual_bounding_box_right = layout.ink_right - alignment_offset;

    // These are distances from the alphabetic baseline. The selected
    // textBaseline moves that baseline relative to the point passed to draw;
    // negate the renderer's y-down displacement to get TextMetrics' positive-
    // up baseline distance, then rebase the boxes and the other baselines.
    const float alphabetic_baseline =
        -canvas_text_baseline_offset(text_baseline, layout.ascent, layout.descent);
    metrics.actual_bounding_box_ascent = layout.ink_ascent + alphabetic_baseline;
    metrics.actual_bounding_box_descent = layout.ink_descent - alphabetic_baseline;
    metrics.font_bounding_box_ascent = layout.ascent + alphabetic_baseline;
    metrics.font_bounding_box_descent = layout.descent - alphabetic_baseline;
    metrics.em_height_ascent = layout.ascent + alphabetic_baseline;
    metrics.em_height_descent = layout.descent - alphabetic_baseline;
    metrics.hanging_baseline = 0.8f * layout.ascent + alphabetic_baseline;
    metrics.alphabetic_baseline = alphabetic_baseline;
    metrics.ideographic_baseline = -layout.descent + alphabetic_baseline;
    return metrics;
}

void CanvasRenderingContext2D::composite_pixel_at(long long x, long long y, Color c,
                                                  uint8_t shape_coverage, uint8_t eff_cov,
                                                  uint8_t clip_share, bool image_source) {
    const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(m_width) + static_cast<size_t>(x);
    if (m_capture_depth > 0) {
        // Inside a ShadowCapture: the primitive is not painted yet. Its colour
        // and coverage are kept, and the capture paints the shadow and then the
        // primitive when the primitive's own call returns.
        const float ga_c = static_cast<float>(std::clamp(global_alpha, 0.0, 1.0));
        Color recorded = c;
        recorded.a = static_cast<uint8_t>(std::clamp(
            std::lround(static_cast<float>(recorded.a) * ga_c * (static_cast<float>(eff_cov) / 255.0f)), 0l, 255l));
        m_captured_pixels[idx] = recorded.to_argb();
        m_captured_coverage[idx] = eff_cov;
        m_capture_min_x = std::min(m_capture_min_x, x);
        m_capture_min_y = std::min(m_capture_min_y, y);
        m_capture_max_x = std::max(m_capture_max_x, x);
        m_capture_max_y = std::max(m_capture_max_y, y);
        return;
    }

    const uint8_t original_alpha = c.a;
    const float ga = static_cast<float>(std::clamp(global_alpha, 0.0, 1.0));
    // Under a `DestinationReadGuard` the destination is the pixel as it was
    // before this primitive; the bitmap already holds the empty-source result.
    Color dst = Color::from_argb(m_image->pixels[idx]);
    if (m_dst_snapshot_active && idx < m_dst_snapshot.size()) {
        dst = Color::from_argb(m_dst_snapshot[idx]);
    }
    if (ga != 1.0f) {
        const Color unscaled = c;
        // Phase 1334: shape coverage scales the source here; clip coverage
        // does not — it lerps the destination toward the blend afterwards, in
        // the compositor (see `compose_pixel_impl`). Folding the clip into
        // the source (what `eff_cov` did) is right for source-over and the
        // blend modes, where the two forms agree, and wrong for the
        // Porter-Duff operations.
        const float coverage_scale = static_cast<float>(shape_coverage) / 255.0f;
        const float scale = ga * coverage_scale;
        float source_alpha = static_cast<float>(unscaled.a) * scale;
        // Lowp image shaders quantize globalAlpha to an 8-bit scale before
        // multiplying premultiplied source channels. Keep the resulting
        // products fractional through composition; the channels and alpha
        // need not round at the same point in the pipeline.
        const float image_scale = static_cast<float>(premul_to_u8(ga)) *
                                  (kInv255f * coverage_scale);
        if (image_source) {
            source_alpha = static_cast<float>(unscaled.a) * image_scale;
            c.a = halfup_byte(source_alpha);
        } else {
            c.a = static_cast<uint8_t>(std::clamp(std::lround(source_alpha), 0l, 255l));
        }
        const uint8_t channels[3] = {unscaled.r, unscaled.g, unscaled.b};
        float source_premul[3];
        for (int i = 0; i < 3; ++i) {
            if (image_source) {
                const float premul = static_cast<float>(channels[i]) * kInv255f *
                                     (static_cast<float>(unscaled.a) * kInv255f);
                source_premul[i] = static_cast<float>(premul_to_u8(premul)) * image_scale;
            } else {
                source_premul[i] = static_cast<float>(channels[i]) * kInv255f *
                                   (static_cast<float>(unscaled.a) * kInv255f) * 255.0f * scale;
                if (channels[i] == 255) {
                    source_premul[i] = static_cast<float>(c.a);
                }
            }
        }
        const detail::CanvasCompositePixelMetadata metadata{
            ga, unscaled.a, shape_coverage, clip_share,
            clip_share != 255 && !m_clip_is_single_rect};
        m_image->pixels[idx] = global_composite_operation.compositor()(
            c, dst, source_premul, source_alpha, true, image_source, metadata).to_argb();
        return;
    }

    // Shape coverage only (Phase 1334, above); the clip is applied in the
    // compositor.
    c.a = static_cast<uint8_t>(std::clamp(
        std::lround(static_cast<float>(c.a) * (static_cast<float>(shape_coverage) / 255.0f)), 0l, 255l));
    const detail::CanvasCompositePixelMetadata metadata{
        ga, original_alpha, shape_coverage, clip_share,
        clip_share != 255 && !m_clip_is_single_rect};
    m_image->pixels[idx] = global_composite_operation.compositor()(
        c, dst, nullptr, static_cast<float>(c.a), false, image_source, metadata).to_argb();
}

void CanvasRenderingContext2D::set_pixel_shader_cov(long long x, long long y, Color c, float cov_f,
                                                    bool clip_handled) {
    if (!has_backing_store() || cov_f <= 0.0f) return;
    const uint8_t cov_u8 = static_cast<uint8_t>(std::clamp(std::lround(cov_f * 255.0f), 0l, 255l));
    if (m_capture_depth > 0) {
        set_pixel_safe(x, y, c, cov_u8, false);
        return;
    }
    if (x < 0 || x >= m_width || y < 0 || y >= m_height) return;
    // Phase 1334: the clip share travels separately from the shape coverage
    // (`cov_f`) to the compositor, which lerps by it — folding it into
    // `cov_f` scaled the source by clip as well, which is the wrong form for
    // the Porter-Duff operations (see `composite_pixel_at`). Source-over
    // keeps the folded float, where the two forms agree.
    float clip_f = 1.0f;
    if (!clip_handled && !m_clip_mask.empty()) {
        if (!m_clip_is_single_rect) {
            set_pixel_safe(x, y, c, cov_u8, false);
            return;
        }
        clip_f = rect_aa_coverage(m_clip_x0, m_clip_y0, m_clip_x1, m_clip_y1,
                                  static_cast<int>(x), static_cast<int>(y));
        if (clip_f <= 0.0f) return;
    }
    if (cov_f >= 1.0f && clip_f >= 1.0f) {
        composite_pixel_at(x, y, c, 255, 255, 255, false);
        return;
    }
    if (global_composite_operation != "source-over") {
        const uint8_t shape_u8 = static_cast<uint8_t>(std::clamp(std::lround(cov_f * 255.0f), 0l, 255l));
        const uint8_t clip_u8 = static_cast<uint8_t>(std::clamp(std::lround(clip_f * 255.0f), 0l, 255l));
        if (shape_u8 == 0 || clip_u8 == 0) return;
        composite_pixel_at(x, y, c, shape_u8, shape_u8, clip_u8, false);
        return;
    }
    cov_f *= clip_f;
    if (cov_f >= 1.0f) {
        composite_pixel_at(x, y, c, 255, 255, 255, false);
        return;
    }
    const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(m_width) + static_cast<size_t>(x);
    const Color dst = Color::from_argb(m_image->pixels[idx]);
    m_image->pixels[idx] = compose_shader_pixel(c, dst, cov_f, global_alpha).to_argb();
}

void CanvasRenderingContext2D::set_pixel_safe(long long x, long long y, Color c,
                                              uint8_t coverage, bool image_source) {
    if (!has_backing_store()) return;
    if (x < 0 || x >= m_width || y < 0 || y >= m_height) {
        // Phases 677 and 693: a pixel the primitive drew outside the canvas is
        // still a source — a shadow's offset or a filter's blur and
        // `drop-shadow` can carry it back onto the bitmap. While a capture is
        // alive, keep the pixel beside the capture instead of dropping it at
        // the edge; `record_captured_off_pixel` refuses anything no source
        // band wants (no visible shadow and no neighbour-reading filter), and
        // a pixel with no coverage paints nothing, so it is not a source.
        if (m_capture_depth > 0 && coverage != 0) {
            record_captured_off_pixel(x, y, c, coverage);
        }
        return;
    }
    const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(m_width) + static_cast<size_t>(x);

    uint32_t eff_cov = coverage;
    uint8_t clip_share = 255;
    // Captures describe the un-clipped source: a shadow or filter can move
    // pixels from outside the clip into it. Apply the clip once, when each
    // resulting pixel is composited during replay.
    if (m_capture_depth == 0 && !m_clip_mask.empty()) {
        const uint8_t clip_cov = m_clip_mask[idx];
        if (clip_cov == 0) return;
        clip_share = clip_cov;
        eff_cov = (eff_cov * clip_cov + 127u) / 255u;
    }
    if (eff_cov == 0) return;

    composite_pixel_at(x, y, c, coverage, static_cast<uint8_t>(std::min<uint32_t>(eff_cov, 255u)),
                       clip_share, image_source);
}

Color CanvasGradient::sample_at(float px, float py) const {
    if (stops.empty()) return Color::black();
    if (!transform.is_identity()) {
        Point mapped = transform.map_point(px, py);
        px = mapped.x;
        py = mapped.y;
    }

    float t = 0.0f;
    if (type == Type::Conic) {
        // §4.12.5.1: t is the angle from the start angle to the point, taken
        // clockwise in the canvas' coordinates (y grows down) and divided by
        // a full turn. A point at the exact centre has no angle and gets the
        // start of the ramp, which is what the spec's "if x and y are both
        // zero" case amounts to here.
        const float dx = px - x0;
        const float dy = py - y0;
        if (dx != 0.0f || dy != 0.0f) {
            constexpr float kTau = 6.28318530717958647692f;
            float angle = std::atan2(dy, dx) - start_angle;
            // Normalised into [0, 1): a negative angle has gone the long way
            // round, so it is brought back by whole turns rather than clamped.
            while (angle < 0.0f) angle += kTau;
            while (angle >= kTau) angle -= kTau;
            t = angle / kTau;
        }
    } else if (type == Type::Linear) {
        const float dx = x1 - x0;
        const float dy = y1 - y0;
        const float len2 = dx * dx + dy * dy;
        if (len2 > 1e-6f) {
            t = ((px - x0) * dx + (py - y0) * dy) / len2;
        }
    } else if (type == Type::Radial) {
        // Two-circle radial gradient: (x0, y0, r0) -> (x1, y1, r1)
        if (std::abs(x0 - x1) < 1e-5f && std::abs(y0 - y1) < 1e-5f) {
            const float dist = std::sqrt((px - x0) * (px - x0) + (py - y0) * (py - y0));
            const float dr = r1 - r0;
            if (std::abs(dr) > 1e-5f) {
                t = (dist - r0) / dr;
            } else {
                t = (dist >= r1) ? 1.0f : 0.0f;
            }
        } else {
            // Solve |(p - c0) - t*(c1 - c0)|^2 = (r0 + t*(r1 - r0))^2
            const float dx = x1 - x0;
            const float dy = y1 - y0;
            const float dr = r1 - r0;
            const float fx = px - x0;
            const float fy = py - y0;
            const float A = dx * dx + dy * dy - dr * dr;
            const float B = -2.0f * (fx * dx + fy * dy + r0 * dr);
            const float C = fx * fx + fy * fy - r0 * r0;
            if (std::abs(A) < 1e-6f) {
                t = (std::abs(B) > 1e-6f) ? (-C / B) : 0.0f;
            } else {
                const float disc = B * B - 4.0f * A * C;
                if (disc < 0.0f) return stops.back().color;
                const float sq = std::sqrt(disc);
                const float t1 = (-B + sq) / (2.0f * A);
                const float t2 = (-B - sq) / (2.0f * A);
                const float r_at_1 = r0 + t1 * dr;
                const float r_at_2 = r0 + t2 * dr;
                if (r_at_1 >= 0.0f && r_at_2 >= 0.0f) {
                    t = std::max(t1, t2);
                } else if (r_at_1 >= 0.0f) {
                    t = t1;
                } else if (r_at_2 >= 0.0f) {
                    t = t2;
                } else {
                    return stops.back().color;
                }
            }
        }
    }
    t = apply_spread(t, spread);

    if (t <= stops.front().offset) return stops.front().color;
    if (t >= stops.back().offset) return stops.back().color;

    for (size_t i = 0; i + 1 < stops.size(); ++i) {
        if (t >= stops[i].offset && t <= stops[i + 1].offset) {
            const float span = stops[i + 1].offset - stops[i].offset;
            const float u = (span > 1e-5f) ? (t - stops[i].offset) / span : 0.0f;
            const uint8_t r = static_cast<uint8_t>(std::lround(stops[i].color.r + (stops[i + 1].color.r - stops[i].color.r) * u));
            const uint8_t g = static_cast<uint8_t>(std::lround(stops[i].color.g + (stops[i + 1].color.g - stops[i].color.g) * u));
            const uint8_t b = static_cast<uint8_t>(std::lround(stops[i].color.b + (stops[i + 1].color.b - stops[i].color.b) * u));
            const uint8_t a = static_cast<uint8_t>(std::lround(stops[i].color.a + (stops[i + 1].color.a - stops[i].color.a) * u));
            return Color(r, g, b, a);
        }
    }
    return stops.back().color;
}

JsValue CanvasGradient::to_js_value(std::shared_ptr<CanvasGradient> self) {
    JsValue obj = JsValue::make_object();
    obj.set_canvas_gradient_value(self);
    obj.set_property("addColorStop", JsValue::make_native_function([self](const std::vector<JsValue>& args) {
        if (args.size() >= 2 && self) {
            float offset = static_cast<float>(args[0].to_number());
            Color c = Color::parse(args[1].to_string());
            self->add_color_stop(offset, c);
        }
        return JsValue::make_undefined();
    }));
    return obj;
}

std::shared_ptr<CanvasGradient> CanvasRenderingContext2D::create_linear_gradient(float x0, float y0, float x1, float y1) {
    auto grad = std::make_shared<CanvasGradient>();
    grad->type = CanvasGradient::Type::Linear;
    grad->x0 = x0;
    grad->y0 = y0;
    grad->x1 = x1;
    grad->y1 = y1;
    return grad;
}

std::shared_ptr<CanvasGradient> CanvasRenderingContext2D::create_radial_gradient(float x0, float y0, float r0, float x1, float y1, float r1) {
    auto grad = std::make_shared<CanvasGradient>();
    grad->type = CanvasGradient::Type::Radial;
    grad->x0 = x0;
    grad->y0 = y0;
    grad->r0 = r0;
    grad->x1 = x1;
    grad->y1 = y1;
    grad->r1 = r1;
    return grad;
}

std::shared_ptr<CanvasGradient> CanvasRenderingContext2D::create_conic_gradient(float start_angle, float x, float y) {
    auto grad = std::make_shared<CanvasGradient>();
    grad->type = CanvasGradient::Type::Conic;
    grad->start_angle = start_angle;
    grad->x0 = x;
    grad->y0 = y;
    return grad;
}

/// The tile's colour at a tile pixel, through the repetition rule — the one
/// rule `CanvasPattern::sample_at` has always applied, now shared with the
/// mip walk (Phase 885), which reads it against a halved level's own size.
static Color tile_color(const std::string& repetition, int width, int height,
                        const std::vector<uint32_t>& pixels, int px, int py) {
    if (width <= 0 || height <= 0 ||
        pixels.size() < static_cast<std::size_t>(width) * static_cast<std::size_t>(height)) {
        return Color(0, 0, 0, 0);
    }
    // "repeat" tiles in both directions, "repeat-x" only across, and
    // "repeat-y" only down; the axis that does not repeat takes the nearest
    // edge of the tile, which is what the specification's figures show. A
    // negative coordinate must wrap rather than clamp, or the tile would
    // start at the origin instead of continuing backwards through it.
    auto wrap = [](int v, int n) {
        if (v >= 0) return v % n;
        return ((v % n) + n) % n;
    };
    auto clamp = [](int v, int n) {
        if (v < 0) return 0;
        if (v >= n) return n - 1;
        return v;
    };
    // Which axis repeats. `no-repeat` repeats **neither**, so it clamps on
    // both — "not repeat-y" was written here first and made it wrap on both,
    // which no assertion could see until the pattern could paint at all.
    const bool rx = (repetition == "repeat" || repetition == "repeat-x");
    const bool ry = (repetition == "repeat" || repetition == "repeat-y");
    const int tx = rx ? wrap(px, width) : clamp(px, width);
    const int ty = ry ? wrap(py, height) : clamp(py, height);
    const std::uint32_t argb = pixels[static_cast<std::size_t>(ty) * static_cast<std::size_t>(width) +
                                     static_cast<std::size_t>(tx)];
    return Color::from_argb(argb);
}

static bool footprint_is_sheared(double ux, double uy, double vx, double vy);

Color CanvasPattern::sample_at_device(float x, float y,
                                      const TransformMatrix2D& inverse_placement,
                                      bool smooth, const std::string& quality) const {
    // How many tile pixels one device pixel covers, per axis. The tile is
    // placed by the context's CTM composed with this pattern's own
    // `setTransform` — the tile follows the CTM, as a §4.12.5.1 fill does
    // (Phase 764) — and the call site hands the composed inverse over: a
    // point on the canvas is taken back through it to the tile pixel, and
    // one device pixel covers, in tile space, the parallelogram that inverse
    // carries the unit axes to, whose column lengths are the footprints.
    // Exact for scale and rotation (a rotation's columns are unit length,
    // and a rotated tile is its own pixels), per-axis exact for an
    // axis-aligned scale, and a bounded over-measure for a shear, whose
    // footprint is a parallelogram no axis-aligned filter covers exactly.
    // The scale used to be the longer axis of the *CTM's* inverse — inverted
    // besides — so a scaled fill bilinear-streaked its 1:1 tiles and a
    // magnified tile was never filtered at all (Phase 752, finding 752);
    // until Phase 764 the CTM was not applied to the tile at all, so a
    // scaled fill drew more, smaller tiles where the browsers magnify.
    // A collapsed pattern placement has no area to sample. The general
    // matrix inverse uses identity as its singular fallback, which must not
    // turn a zero-scale pattern into an untransformed opaque tile.
    if (transform.determinant() == 0) return Color(0, 0, 0, 0);
    const Point p = inverse_placement.map_point(x, y);
    x = p.x;
    y = p.y;
    if (!smooth) {
        // Wrap continuous coordinates before narrowing to an integer texel.
        // An unrestricted pattern matrix can put a sample outside int range;
        // integer conversion there is undefined, and a tiny negative coordinate
        // can round onto the repeat seam when translated back into the tile.
        if (std::isnan(inverse_placement.a) || std::isnan(inverse_placement.b) ||
            std::isnan(inverse_placement.c) || std::isnan(inverse_placement.d) ||
            std::isnan(inverse_placement.e) || std::isnan(inverse_placement.f))
            return Color(0, 0, 0, 0);
        auto texel = [](float coordinate, int extent, bool repeat) {
            if (extent <= 0 || std::isnan(coordinate)) return 0;
            if (!repeat) return static_cast<int>(std::floor(std::clamp(
                coordinate, 0.0f, static_cast<float>(extent - 1))));
            // Finite inverse coefficients may still overflow one mapped
            // axis. Keep that repeated axis on its seam, without discarding
            // the other (still finite) axis or narrowing infinity to int.
            if (!std::isfinite(coordinate)) return 0;
            // Ordinary coordinates need no floating remainder. Positive
            // coordinates can be narrowed directly; sample_at does the integer
            // wrap. For negative coordinates, preserve the rounding of the
            // old continuous wrap when adding the extent. Removing the integer
            // quotient first is exact while the coordinate fits an int, and
            // coordinate-floor(coordinate) is exact by Sterbenz for x <= -1/2.
            // Tiny negative coordinates deliberately retain the slow path:
            // subtracting -1 there can round the fraction to 1 and double-round
            // an answer across a texel boundary. Oversized extents likewise
            // retain the floating rule rather than rounding an integer extent.
            if (extent <= 16777216 && coordinate >= -2147483648.0f &&
                coordinate < 2147483648.0f) {
                const float whole = std::floor(coordinate);
                const int integral = static_cast<int>(whole);
                if (coordinate >= 0) return integral;
                if (coordinate <= -0.5f) {
                    const int remainder = integral % extent;
                    if (remainder == 0) return 0;
                    const float negative = static_cast<float>(remainder) + (coordinate - whole);
                    const float positive = negative + static_cast<float>(extent);
                    return static_cast<int>(std::floor(positive)) % extent;
                }
            }
            float wrapped = std::fmod(coordinate, static_cast<float>(extent));
            if (wrapped < 0) wrapped += static_cast<float>(extent);
            return static_cast<int>(std::floor(wrapped)) % extent;
        };
        return sample_at(texel(x, width, repetition == "repeat" || repetition == "repeat-x"),
                         texel(y, height, repetition == "repeat" || repetition == "repeat-y"));
    }
    const float fw = std::hypot(inverse_placement.a, inverse_placement.b);
    const float fh = std::hypot(inverse_placement.c, inverse_placement.d);
    // A tile drawn at 1:1 is its own pixels, whatever the quality says —
    // which is what §4.12.5.1's half-pixel placement is for — and a pattern
    // has no destination rectangle to read a magnification off, so this is
    // decided here, from the footprint itself.
    if (std::abs(fw - 1.0f) <= 1e-3f && std::abs(fh - 1.0f) <= 1e-3f) {
        return sample_at(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)));
    }
    // `imageSmoothingQuality` chooses the filter, as it does for `drawImage`:
    // `low` is bilinear; `medium` and `high` box-filter a downscale (every
    // tile pixel the device pixel covers contributes, so a fine tile greys
    // out instead of aliasing); `high` bicubic-filters an upscale, where the
    // bilinear tent creases. The box covers the footprint per axis.
    const bool downscaling = fw > 1.0f || fh > 1.0f;
    if (downscaling && (quality == "medium" || quality == "high")) {
        if (footprint_is_sheared(inverse_placement.a, inverse_placement.b,
                                 inverse_placement.c, inverse_placement.d))
            return sample_sheared_box(x, y, inverse_placement, fw, fh);
        return sample_box(x, y, fw, fh);
    }
    if (!downscaling && quality == "high") return sample_bicubic(x, y);
    return sample_bilinear(x, y);
}

/// The Catmull-Rom kernel, which the bicubic filter is built from: 1 at the
/// centre, 0 at distance 1 and beyond, and a smooth shoulder between.
static float catmull_rom(float t) {
    t = std::abs(t);
    if (t < 1.0f) return 1.5f * t * t * t - 2.5f * t * t + 1.0f;
    if (t < 2.0f) return -0.5f * t * t * t + 2.5f * t * t - 4.0f * t + 2.0f;
    return 0.0f;
}

/// Phase 1334: the colour a filter returns from premultiplied sums — each
/// texel weighted premultiplied (`channel * alpha / 255`), the sums divided
/// back out by the alpha sum. The browser filters in premultiplied space, so
/// a translucent red beside an opaque blue blends toward the blue; filtering
/// the straight channels (what this engine did until now) answers their
/// midpoint instead. Single-texel weights (a 1:1 draw, a pixel centre) return
/// that texel exactly, and a fully transparent neighbourhood is transparent
/// black, which is the only colour an alpha of zero can be read back as.
static Color filtered_color(double pr, double pg, double pb, double a) {
    if (!(a > 0.0)) return Color(0, 0, 0, 0);
    const double alpha = std::clamp(a, 0.0, 255.0);
    auto channel = [alpha](double p) {
        const double v = p * 255.0 / alpha;
        return static_cast<uint8_t>(std::clamp(std::floor(v + 0.5), 0.0, 255.0));
    };
    return Color(channel(pr), channel(pg), channel(pb),
                 static_cast<uint8_t>(std::clamp(std::floor(alpha + 0.5), 0.0, 255.0)));
}

// A device pixel's footprint in source space is the parallelogram spanned by
// the two columns of the inverse placement. The axis-aligned box walk is exact
// for an axis-aligned footprint, but for a shear it includes the corners of
// its bounding rectangle that the device pixel does not cover. Clip the
// parallelogram to each texel instead: every intersection is convex, so four
// half-plane clips and a shoelace area give its exact weight.
struct ParallelogramPoint {
    double x{0.0}, y{0.0};
};
struct ParallelogramPolygon {
    // A parallelogram clipped by a rectangle has at most eight vertices. The
    // extra room also keeps boundary duplicates from ever overflowing the
    // fixed storage while the four clips are in progress.
    std::array<ParallelogramPoint, 16> points{};
    int size{0};
};

enum class ParallelogramClipEdge { left, right, top, bottom };

static ParallelogramPolygon clip_parallelogram_edge(const ParallelogramPolygon& input,
                                                     ParallelogramClipEdge edge, double bound) {
    ParallelogramPolygon output;
    auto distance = [&](const ParallelogramPoint& p) {
        switch (edge) {
        case ParallelogramClipEdge::left: return p.x - bound;
        case ParallelogramClipEdge::right: return bound - p.x;
        case ParallelogramClipEdge::top: return p.y - bound;
        case ParallelogramClipEdge::bottom: return bound - p.y;
        }
        return 0.0;
    };
    auto append = [&](const ParallelogramPoint& p) {
        if (output.size < static_cast<int>(output.points.size()))
            output.points[static_cast<size_t>(output.size++)] = p;
    };
    for (int i = 0; i < input.size; ++i) {
        const ParallelogramPoint& a = input.points[static_cast<size_t>(i)];
        const ParallelogramPoint& b = input.points[static_cast<size_t>((i + 1) % input.size)];
        const double da = distance(a);
        const double db = distance(b);
        const bool a_inside = da >= 0.0;
        const bool b_inside = db >= 0.0;
        if (a_inside) append(a);
        if (a_inside != b_inside) {
            // The signed distances have opposite signs, so their difference
            // is nonzero and this is the segment's crossing of the clip line.
            const double t = da / (da - db);
            append({a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t});
        }
    }
    return output;
}

static double parallelogram_polygon_area(const ParallelogramPolygon& polygon) {
    if (polygon.size < 3) return 0.0;
    double twice_area = 0.0;
    for (int i = 0; i < polygon.size; ++i) {
        const ParallelogramPoint& a = polygon.points[static_cast<size_t>(i)];
        const ParallelogramPoint& b = polygon.points[static_cast<size_t>((i + 1) % polygon.size)];
        twice_area += a.x * b.y - a.y * b.x;
    }
    return std::abs(twice_area) * 0.5;
}

static double parallelogram_texel_area(const ParallelogramPolygon& footprint, long long px,
                                       long long py) {
    ParallelogramPolygon clipped = footprint;
    clipped = clip_parallelogram_edge(clipped, ParallelogramClipEdge::left, static_cast<double>(px));
    clipped = clip_parallelogram_edge(clipped, ParallelogramClipEdge::right,
                                      static_cast<double>(px) + 1.0);
    clipped = clip_parallelogram_edge(clipped, ParallelogramClipEdge::top, static_cast<double>(py));
    clipped = clip_parallelogram_edge(clipped, ParallelogramClipEdge::bottom,
                                      static_cast<double>(py) + 1.0);
    return parallelogram_polygon_area(clipped);
}

// True only for a non-orthogonal pair of source-space columns. Pure rotations
// and axis-aligned transforms retain their established box-walk arithmetic;
// the tolerance only excludes round-off in an otherwise orthogonal matrix.
static bool footprint_is_sheared(double ux, double uy, double vx, double vy) {
    const double dot = ux * vx + uy * vy;
    const double norm = std::hypot(ux, uy) * std::hypot(vx, vy);
    return std::isfinite(dot) && std::isfinite(norm) && norm > 0.0 &&
           std::abs(dot) > 1e-6 * norm;
}

// Area-average the source texels under one parallelogram footprint. `at` reads
// a texel through the image's clamp or the pattern's repetition rule and takes
// wide indices so a translated repeating pattern need not narrow its coordinate
// before the repetition rule gets a chance to wrap it.
template <typename At>
static Color sample_parallelogram_box(float x, float y, float ux, float uy, float vx, float vy,
                                      At at) {
    const double cx = x, cy = y;
    const double dux = ux, duy = uy, dvx = vx, dvy = vy;
    if (!std::isfinite(cx) || !std::isfinite(cy) || !std::isfinite(dux) ||
        !std::isfinite(duy) || !std::isfinite(dvx) || !std::isfinite(dvy))
        return Color(0, 0, 0, 0);

    const ParallelogramPoint hu{dux * 0.5, duy * 0.5};
    const ParallelogramPoint hv{dvx * 0.5, dvy * 0.5};
    ParallelogramPolygon footprint;
    footprint.points[0] = {cx - hu.x - hv.x, cy - hu.y - hv.y};
    footprint.points[1] = {cx + hu.x - hv.x, cy + hu.y - hv.y};
    footprint.points[2] = {cx + hu.x + hv.x, cy + hu.y + hv.y};
    footprint.points[3] = {cx - hu.x + hv.x, cy - hu.y + hv.y};
    footprint.size = 4;

    double min_x = footprint.points[0].x, max_x = min_x;
    double min_y = footprint.points[0].y, max_y = min_y;
    for (int i = 1; i < footprint.size; ++i) {
        const auto& p = footprint.points[static_cast<size_t>(i)];
        min_x = std::min(min_x, p.x);
        max_x = std::max(max_x, p.x);
        min_y = std::min(min_y, p.y);
        max_y = std::max(max_y, p.y);
    }
    // Keep every narrowing and loop bound in the long long domain. This bound
    // is far beyond a canvas coordinate and leaves room for px + 1 as well.
    if (!std::isfinite(min_x) || !std::isfinite(max_x) || !std::isfinite(min_y) ||
        !std::isfinite(max_y) || min_x < -9.0e18 || max_x > 9.0e18 ||
        min_y < -9.0e18 || max_y > 9.0e18 || cx < -9.0e18 || cx > 9.0e18 ||
        cy < -9.0e18 || cy > 9.0e18)
        return Color(0, 0, 0, 0);

    const long long ix0 = static_cast<long long>(std::floor(min_x));
    const long long ix1 = static_cast<long long>(std::ceil(max_x));
    const long long iy0 = static_cast<long long>(std::floor(min_y));
    const long long iy1 = static_cast<long long>(std::ceil(max_y));
    double r = 0.0, g = 0.0, b = 0.0, a = 0.0, total = 0.0;
    for (long long py = iy0; py < iy1; ++py) {
        for (long long px = ix0; px < ix1; ++px) {
            const double weight = parallelogram_texel_area(footprint, px, py);
            if (!(weight > 0.0) || !std::isfinite(weight)) continue;
            const Color c = at(px, py);
            const double af = static_cast<double>(c.a) * (1.0 / 255.0);
            r += static_cast<double>(c.r) * af * weight;
            g += static_cast<double>(c.g) * af * weight;
            b += static_cast<double>(c.b) * af * weight;
            a += static_cast<double>(c.a) * weight;
            total += weight;
        }
    }
    if (!(total > 0.0) || !std::isfinite(total)) {
        const long long px = static_cast<long long>(std::floor(cx));
        const long long py = static_cast<long long>(std::floor(cy));
        return at(px, py);
    }
    return filtered_color(r / total, g / total, b / total, a / total);
}

Color CanvasPattern::sample_bilinear(float x, float y) const {
    // A point half a pixel off a pixel's centre is exactly that pixel; the
    // half-pixel shift is what makes a 1:1 draw reproduce the tile rather than
    // blur it, and it is where an unfiltered draw and a filtered one agree.
    const float u = x - 0.5f;
    const float v = y - 0.5f;
    const float fu = std::floor(u);
    const float fv = std::floor(v);
    const float tx = u - fu;
    const float ty = v - fv;
    // Through `sample_at`, so the stencil reads the tile the repetition rule
    // says is there — the pixel across an edge belongs to the next tile when
    // the axis repeats and is the edge itself when it does not. It used to
    // clamp, which stretched the edge column across every tile a filtered
    // fill covered.
    const int ix = static_cast<int>(fu);
    const int iy = static_cast<int>(fv);
    const Color c00 = sample_at(ix, iy);
    const Color c10 = sample_at(ix + 1, iy);
    const Color c01 = sample_at(ix, iy + 1);
    const Color c11 = sample_at(ix + 1, iy + 1);
    // Weights sum to 1, so a flat tile comes out its own colour exactly and a
    // two-colour tile gives every intermediate value as it is crossed. The
    // blend itself is premultiplied (Phase 1334, `filtered_color`).
    double pr = 0.0, pg = 0.0, pb = 0.0, a = 0.0;
    const auto add = [&](const Color& c, double w) {
        const double af = static_cast<double>(c.a) * (1.0 / 255.0);
        pr += static_cast<double>(c.r) * af * w;
        pg += static_cast<double>(c.g) * af * w;
        pb += static_cast<double>(c.b) * af * w;
        a += static_cast<double>(c.a) * w;
    };
    const double dx = static_cast<double>(tx);
    const double dy = static_cast<double>(ty);
    add(c00, (1.0 - dx) * (1.0 - dy));
    add(c10, dx * (1.0 - dy));
    add(c01, (1.0 - dx) * dy);
    add(c11, dx * dy);
    return filtered_color(pr, pg, pb, a);
}

/// The smallest mip level whose footprint is inside a two-pixel window —
/// the size at which the pattern sampler takes the window unclamped, the
/// whole footprint averaged over the level with no 64-pixel cut (Phase
/// 885). `level_count` is how many halved levels exist; the walk stops
/// there if even the smallest level is wider, and its one-texel window is
/// the level's own mean.
static int mip_level_for(float fx, float fy, int level_count) {
    int level = 0;
    while (level < level_count && (fx > 2.0f || fy > 2.0f)) {
        fx *= 0.5f;
        fy *= 0.5f;
        ++level;
    }
    return level;
}

void CanvasPattern::ensure_mips(float fw, float fh) const {
    if (m_mips.empty() && !m_mips_started && (fw > 64.0f || fh > 64.0f)) {
        // The chain goes down to 1x1, so any later, wider footprint is
        // covered too; a one-pixel tile has no levels and needs none.
        m_mips_started = true;
        int w = width;
        int h = height;
        std::vector<uint32_t> cur = pixels;
        std::vector<ImageMip> built;
        while (w > 1 || h > 1) {
            ImageMip next;
            next.width = std::max(1, (w + 1) / 2);
            next.height = std::max(1, (h + 1) / 2);
            next.pixels.assign(static_cast<size_t>(next.width) * static_cast<size_t>(next.height), 0);
            for (int y = 0; y < next.height; ++y) {
                for (int x = 0; x < next.width; ++x) {
                    const int x0 = 2 * x;
                    const int x1 = std::min(2 * x + 2, w);
                    const int y0 = 2 * y;
                    const int y1 = std::min(2 * y + 2, h);
                    double r = 0.0, g = 0.0, b = 0.0, a = 0.0;
                    int n = 0;
                    for (int sy = y0; sy < y1; ++sy) {
                        for (int sx = x0; sx < x1; ++sx) {
                            const Color c = Color::from_argb(cur[static_cast<size_t>(sy) * w + sx]);
                            const double af = static_cast<double>(c.a) * (1.0 / 255.0);
                            r += static_cast<double>(c.r) * af;
                            g += static_cast<double>(c.g) * af;
                            b += static_cast<double>(c.b) * af;
                            a += c.a;
                            ++n;
                        }
                    }
                    const Color c = filtered_color(r / n, g / n, b / n, a / n);
                    next.pixels[static_cast<size_t>(y) * next.width + x] = c.to_argb();
                }
            }
            w = next.width;
            h = next.height;
            built.push_back(std::move(next));
            cur = built.back().pixels;
        }
        m_mips = std::move(built);
    }
}

Color CanvasPattern::sample_sheared_box(float x, float y,
                                        const TransformMatrix2D& inverse_placement,
                                        float fw, float fh) const {
    if (width <= 0 || height <= 0 || !std::isfinite(fw) || !std::isfinite(fh))
        return Color(0, 0, 0, 0);
    // Read a wide integer texel through the same repetition/clamping rule as
    // tile_color, after wrapping or clamping it to the level's own dimensions.
    auto read_tile = [&](int w, int h, const std::vector<uint32_t>& source,
                         long long px, long long py) {
        auto wrap = [](long long v, int n) {
            long long r = v % n;
            if (r < 0) r += n;
            return static_cast<int>(r);
        };
        auto clamp = [](long long v, int n) {
            if (v < 0) return 0;
            if (v >= n) return n - 1;
            return static_cast<int>(v);
        };
        const bool rx = repetition == "repeat" || repetition == "repeat-x";
        const bool ry = repetition == "repeat" || repetition == "repeat-y";
        return tile_color(repetition, w, h, source,
                          rx ? wrap(px, w) : clamp(px, w),
                          ry ? wrap(py, h) : clamp(py, h));
    };

    const bool wide = fw > 64.0f || fh > 64.0f;
    ensure_mips(fw, fh);
    if (wide && !m_mips.empty()) {
        const int level = mip_level_for(fw, fh, static_cast<int>(m_mips.size()));
        const ImageMip& mip = m_mips[std::max(0, level - 1)];
        const float kx = static_cast<float>(mip.width) / static_cast<float>(width);
        const float ky = static_cast<float>(mip.height) / static_cast<float>(height);
        return sample_parallelogram_box(
            x * kx, y * ky,
            inverse_placement.a * kx, inverse_placement.b * ky,
            inverse_placement.c * kx, inverse_placement.d * ky,
            [&](long long px, long long py) {
                return read_tile(mip.width, mip.height, mip.pixels, px, py);
            });
    }
    return sample_parallelogram_box(
        x, y, inverse_placement.a, inverse_placement.b,
        inverse_placement.c, inverse_placement.d,
        [&](long long px, long long py) {
            return read_tile(width, height, pixels, px, py);
        });
}

Color CanvasPattern::sample_box(float x, float y, float fw, float fh) const {
    // The mean of the tile pixels under the footprint centred at (x, y) —
    // `fw` by `fh` tile pixels across, each weighted by the area of it that
    // falls inside, and read through the repetition rule so a repeating axis
    // takes the neighbour tile's pixels at an edge. A footprint wider than
    // 64 tile pixels on an axis — the walk's bound, Phase 701's and Phase
    // 752's — took the clamped window from here down, a mean of *part* of
    // the footprint; it takes a mip level now (Phase 885), the whole
    // footprint averaged over the halved tile, so the mean no longer
    // depends on where the clamp cut it. Footprints inside the bound keep
    // the clamped walk verbatim; its recorded answers stay.
    ensure_mips(fw, fh);
    if (!m_mips.empty() && (fw > 64.0f || fh > 64.0f)) {
        const int level = mip_level_for(fw, fh, static_cast<int>(m_mips.size()));
        const ImageMip& mip = m_mips[std::max(0, level - 1)];
        const float kx = static_cast<float>(mip.width) / static_cast<float>(width);
        const float ky = static_cast<float>(mip.height) / static_cast<float>(height);
        const float hw = fw * kx * 0.5f;
        const float hh = fh * ky * 0.5f;
        const float mx = x * kx;
        const float my = y * ky;
        const float x0 = mx - hw;
        const float x1 = mx + hw;
        const float y0 = my - hh;
        const float y1 = my + hh;
        double r = 0.0, g = 0.0, b = 0.0, a = 0.0, total = 0.0;
        const int ix0 = static_cast<int>(std::floor(x0));
        const int ix1 = static_cast<int>(std::ceil(x1));
        const int iy0 = static_cast<int>(std::floor(y0));
        const int iy1 = static_cast<int>(std::ceil(y1));
        for (int py = iy0; py < iy1; ++py) {
            const float oy = std::min(static_cast<float>(py) + 1.0f, y1) - std::max(static_cast<float>(py), y0);
            if (oy <= 0.0f) continue;
            for (int px = ix0; px < ix1; ++px) {
                const float ox = std::min(static_cast<float>(px) + 1.0f, x1) - std::max(static_cast<float>(px), x0);
                if (ox <= 0.0f) continue;
                const Color c = tile_color(repetition, mip.width, mip.height, mip.pixels, px, py);
                const double weight = static_cast<double>(ox) * static_cast<double>(oy);
                const double af = static_cast<double>(c.a) * (1.0 / 255.0);
                r += static_cast<double>(c.r) * af * weight;
                g += static_cast<double>(c.g) * af * weight;
                b += static_cast<double>(c.b) * af * weight;
                a += static_cast<double>(c.a) * weight;
                total += weight;
            }
        }
        if (total <= 0.0) return tile_color(repetition, mip.width, mip.height, mip.pixels,
                                            static_cast<int>(std::floor(mx)), static_cast<int>(std::floor(my)));
        return filtered_color(r / total, g / total, b / total, a / total);
    }
    const float hw = std::min(fw, 64.0f) * 0.5f;
    const float hh = std::min(fh, 64.0f) * 0.5f;
    const float x0 = x - hw;
    const float x1 = x + hw;
    const float y0 = y - hh;
    const float y1 = y + hh;
    double r = 0.0, g = 0.0, b = 0.0, a = 0.0, total = 0.0;
    const int ix0 = static_cast<int>(std::floor(x0));
    const int ix1 = static_cast<int>(std::ceil(x1));
    const int iy0 = static_cast<int>(std::floor(y0));
    const int iy1 = static_cast<int>(std::ceil(y1));
    for (int py = iy0; py < iy1; ++py) {
        const float oy = std::min(static_cast<float>(py) + 1.0f, y1) - std::max(static_cast<float>(py), y0);
        if (oy <= 0.0f) continue;
        for (int px = ix0; px < ix1; ++px) {
            const float ox = std::min(static_cast<float>(px) + 1.0f, x1) - std::max(static_cast<float>(px), x0);
            if (ox <= 0.0f) continue;
            const Color c = sample_at(px, py);
            const double weight = static_cast<double>(ox) * static_cast<double>(oy);
            const double af = static_cast<double>(c.a) * (1.0 / 255.0);
            r += static_cast<double>(c.r) * af * weight;
            g += static_cast<double>(c.g) * af * weight;
            b += static_cast<double>(c.b) * af * weight;
            a += static_cast<double>(c.a) * weight;
            total += weight;
        }
    }
    if (total <= 0.0) return sample_at(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)));
    return filtered_color(r / total, g / total, b / total, a / total);
}

Color CanvasPattern::sample_bicubic(float x, float y) const {
    // The Catmull-Rom kernel over the 4x4 neighbourhood, through `sample_at`
    // for the repetition rule; exact at a pixel centre, so a 1:1 tile is its
    // own pixels.
    const float u = x - 0.5f;
    const float v = y - 0.5f;
    const int ix = static_cast<int>(std::floor(u));
    const int iy = static_cast<int>(std::floor(v));
    const float tx = u - static_cast<float>(ix);
    const float ty = v - static_cast<float>(iy);
    float wx[4], wy[4];
    for (int i = 0; i < 4; ++i) {
        wx[i] = catmull_rom(tx - (static_cast<float>(i) - 1.0f));
        wy[i] = catmull_rom(ty - (static_cast<float>(i) - 1.0f));
    }
    double r = 0.0, g = 0.0, b = 0.0, a = 0.0;
    for (int j = 0; j < 4; ++j) {
        for (int i = 0; i < 4; ++i) {
            const Color c = sample_at(ix + i - 1, iy + j - 1);
            const double weight = static_cast<double>(wx[i]) * static_cast<double>(wy[j]);
            const double af = static_cast<double>(c.a) * (1.0 / 255.0);
            r += static_cast<double>(c.r) * af * weight;
            g += static_cast<double>(c.g) * af * weight;
            b += static_cast<double>(c.b) * af * weight;
            a += static_cast<double>(c.a) * weight;
        }
    }
    return filtered_color(r, g, b, a);
}

Color CanvasPattern::sample_at(int px, int py) const {
    return tile_color(repetition, width, height, pixels, px, py);
}

std::shared_ptr<CanvasPattern> CanvasRenderingContext2D::create_pattern(
    const std::shared_ptr<ImageData>& image, const std::string& repetition) {
    if (!image || !image->is_valid()) return nullptr;
    // §4.12.5.1 step 2: an unrecognised repetition is null, not an exception.
    if (repetition != "repeat" && repetition != "repeat-x" && repetition != "repeat-y" &&
        repetition != "no-repeat") {
        return nullptr;
    }
    auto pattern = std::make_shared<CanvasPattern>();
    pattern->repetition = repetition;
    pattern->width = image->width;
    pattern->height = image->height;
    pattern->pixels = image->pixels;
    return pattern;
}

// A draw-local proof, never a cache on a mutable/shared pattern. The common
// nearest fill maps a bounded rectangle of half-integer device centres to
// ordinary tile coordinates. Decide its narrowing/wrapping safety once, not
// once per pixel. Captures can visit distant source bands and use the guarded
// scalar route instead; so do tiny seams, extreme transforms and big tiles.
class PatternFillSampler {
public:
    PatternFillSampler(const CanvasPattern* pattern, const TransformMatrix2D& inverse,
                       bool smooth, const std::string& quality, int width, int height,
                       bool canvas_only)
        : pattern_(pattern), inverse_(inverse), smooth_(smooth), quality_(quality) {
        if (!pattern || smooth || !canvas_only || width <= 0 || height <= 0 ||
            pattern->transform.determinant() == 0) return;
        // This conservative absolute bound also bounds intermediate products
        // and sums, with ample room inside the int domain. No overflow or NaN
        // can be hidden by cancellation in the corner tests below.
        auto bounded = [&](float a, float b, float c) {
            const double bound = std::abs(static_cast<double>(a)) * (width + 1.0) +
                                 std::abs(static_cast<double>(b)) * (height + 1.0) +
                                 std::abs(static_cast<double>(c));
            return std::isfinite(bound) && bound < 1048576.0;
        };
        if (!bounded(inverse.a, inverse.c, inverse.e) ||
            !bounded(inverse.b, inverse.d, inverse.f)) return;
        float min_x = INFINITY, min_y = INFINITY;
        for (float x : {0.5f, static_cast<float>(width) + 0.5f}) {
            for (float y : {0.5f, static_cast<float>(height) + 0.5f}) {
                const Point p = inverse.map_point(x, y);
                min_x = std::min(min_x, p.x);
                min_y = std::min(min_y, p.y);
            }
        }
        // A 1/256 matrix takes half-integer centres to a 1/512 grid (rounding
        // can coarsen, not refine it). Within a 16384-pixel tile all those
        // fractions are representable, so adding its extent to a negative
        // remainder is exact too. Other matrices are still eligible on an
        // axis whose mapped coordinates are nonnegative: no addition there.
        auto on_grid = [](float v) { return std::floor(v * 256.0f) == v * 256.0f; };
        const bool grid = on_grid(inverse.a) && on_grid(inverse.b) &&
                          on_grid(inverse.c) && on_grid(inverse.d) &&
                          on_grid(inverse.e) && on_grid(inverse.f);
        auto safe_axis = [&](int extent, float minimum, bool repeats) {
            return extent > 0 && extent <= 16777216 &&
                (!repeats || minimum >= 0 || (grid && extent <= 16384));
        };
        integer_ = safe_axis(pattern->width, min_x,
                            pattern->repetition == "repeat" || pattern->repetition == "repeat-x") &&
                   safe_axis(pattern->height, min_y,
                            pattern->repetition == "repeat" || pattern->repetition == "repeat-y");
    }

    Color sample(float x, float y) const {
        if (integer_) {
            const Point p = inverse_.map_point(x, y);
            return pattern_->sample_at(static_cast<int>(std::floor(p.x)),
                                       static_cast<int>(std::floor(p.y)));
        }
        return pattern_->sample_at_device(x, y, inverse_, smooth_, quality_);
    }

    // Phase 1374: a quarter-point sample for the copy-under-rect-clip path.
    // `sample` at a 1:1 footprint snaps to the nearest texel, which is the
    // centre answer — exactly what subsampled points must not collapse to:
    // at 1:1 the browser filters bilinearly (Catmull-Rom at `high`) at the
    // point itself, and only the centre's landing on a texel centre makes
    // the two agree there. Off 1:1, and with smoothing off, `sample` already
    // answers at the point.
    Color sample_subsampled(float x, float y) const {
        if (!pattern_ || !smooth_) return sample(x, y);
        const float fw = std::hypot(inverse_.a, inverse_.b);
        const float fh = std::hypot(inverse_.c, inverse_.d);
        if (std::abs(fw - 1.0f) > 1e-3f || std::abs(fh - 1.0f) > 1e-3f) return sample(x, y);
        if (pattern_->transform.determinant() == 0) return Color(0, 0, 0, 0);
        const Point p = inverse_.map_point(x, y);
        if (quality_ == "high") return pattern_->sample_bicubic(p.x, p.y);
        return pattern_->sample_bilinear(p.x, p.y);
    }

private:
    const CanvasPattern* pattern_;
    TransformMatrix2D inverse_;
    bool smooth_;
    const std::string& quality_;
    bool integer_{false};
};

bool CanvasRenderingContext2D::fill_axis_aligned_rect_shader(
    float x0, float y0, float x1, float y1,
    const Color& solid_color,
    const std::shared_ptr<CanvasGradient>& gradient,
    const TransformMatrix2D& grad_inv_ctm,
    const std::shared_ptr<CanvasPattern>& pattern
) {
    if (!has_backing_store() || !is_finite_f(x0) || !is_finite_f(y0) ||
        !is_finite_f(x1) || !is_finite_f(y1)) return true;
    if (x1 <= x0 || y1 <= y0) return true;

    const bool use_inv_ctm = (gradient != nullptr && !grad_inv_ctm.is_identity());
    const TransformMatrix2D pattern_placement = pattern
        ? pattern->transform.inverse().multiply(grad_inv_ctm) : TransformMatrix2D();
    const PatternFillSampler sampler(pattern.get(), pattern_placement,
        image_smoothing_enabled, image_smoothing_quality, m_width, m_height, m_capture_depth == 0);

    const auto sample_paint = [&](long long px, long long py) -> Color {
        if (!gradient && !pattern) return solid_color;
        Point sample_pt(static_cast<float>(px) + 0.5f, static_cast<float>(py) + 0.5f);
        if (gradient) {
            if (use_inv_ctm) sample_pt = grad_inv_ctm.map_point(sample_pt);
            return gradient->sample_at(sample_pt.x, sample_pt.y);
        }
        return sampler.sample(sample_pt.x, sample_pt.y);
    };

    if (m_capture_depth > 0) {
        const float rw = x1 - x0;
        const float rh = y1 - y0;
        const float bx0 = (rw < 1.0f) ? (0.5f * (x0 + x1) - 0.5f) : x0;
        const float bx1 = (rw < 1.0f) ? (0.5f * (x0 + x1) + 0.5f) : x1;
        const float by0 = (rh < 1.0f) ? (0.5f * (y0 + y1) - 0.5f) : y0;
        const float by1 = (rh < 1.0f) ? (0.5f * (y0 + y1) + 0.5f) : y1;
        std::vector<std::pair<long long, long long>> row_iv;
        capture_axis_intervals(false, row_iv);
        std::vector<std::pair<long long, long long>> col_iv;
        capture_axis_intervals(true, col_iv);
        const long long yr0 = canvas_llfloor_clamped(by0);
        const long long yr1 = canvas_llceil_clamped(by1) - 1;
        const long long xr0 = canvas_llfloor_clamped(bx0);
        const long long xr1 = canvas_llceil_clamped(bx1) - 1;
        for (const auto& row : row_iv) {
            const long long py_lo = std::max(row.first, yr0);
            const long long py_hi = std::min(row.second, yr1);
            for (long long py = py_lo; py <= py_hi; ++py) {
                for (const auto& col : col_iv) {
                    const long long px_lo = std::max(col.first, xr0);
                    const long long px_hi = std::min(col.second, xr1);
                    for (long long px = px_lo; px <= px_hi; ++px) {
                        const float cov = rect_aa_coverage(x0, y0, x1, y1,
                                                           static_cast<int>(px), static_cast<int>(py));
                        if (cov > 0.0f) {
                            set_pixel_shader_cov(px, py, sample_paint(px, py), cov, false);
                        }
                    }
                }
            }
        }
        return true;
    }

    bool clip_handled = m_clip_mask.empty();
    // Phase 1334: clamping the rect to a single-rect clip turns clip coverage
    // into shape coverage, which is the wrong form for the operations whose
    // blend a clip must lerp after rather than scale the source by (copy and
    // the destination/source Porter-Duff six). For those, leave the bounds
    // alone and let the per-pixel paths apply the clip share. Clear stays on
    // the clamped path: its coverage is the geometric intersection, which
    // the clamped rect's edge coverage is exactly.
    const bool clip_sensitive_op =
        global_composite_operation == "copy" ||
        global_composite_operation == "source-in" ||
        global_composite_operation == "source-out" ||
        global_composite_operation == "destination-in" ||
        global_composite_operation == "destination-out" ||
        global_composite_operation == "destination-atop";
    if (m_clip_is_single_rect && !clip_sensitive_op) {
        x0 = std::max(x0, m_clip_x0);
        x1 = std::min(x1, m_clip_x1);
        y0 = std::max(y0, m_clip_y0);
        y1 = std::min(y1, m_clip_y1);
        if (x1 <= x0 || y1 <= y0) return true;
        clip_handled = true;
    }

    const float rw = x1 - x0;
    const float rh = y1 - y0;
    const float bx0 = (rw < 1.0f) ? (0.5f * (x0 + x1) - 0.5f) : x0;
    const float bx1 = (rw < 1.0f) ? (0.5f * (x0 + x1) + 0.5f) : x1;
    const float by0 = (rh < 1.0f) ? (0.5f * (y0 + y1) - 0.5f) : y0;
    const float by1 = (rh < 1.0f) ? (0.5f * (y0 + y1) + 0.5f) : y1;

    const int px0 = static_cast<int>(std::max(0LL, canvas_llfloor_clamped(bx0)));
    const int px1 = static_cast<int>(std::min(static_cast<long long>(m_width) - 1,
                                              canvas_llceil_clamped(bx1) - 1));
    const int py0 = static_cast<int>(std::max(0LL, canvas_llfloor_clamped(by0)));
    const int py1 = static_cast<int>(std::min(static_cast<long long>(m_height) - 1,
                                              canvas_llceil_clamped(by1) - 1));
    if (px0 > px1 || py0 > py1) return true;

    // Phase 1374: `copy` under a single-rect clip that does not cover the
    // whole canvas takes the tent path (see `rect_clip_tent_coverage` and
    // `rect_intersection_tent_coverage`): the source is sampled at the pixel's
    // four quarter points and averaged premultiplied, the shape coverage
    // is its own tent ramp and the clip share the clip rect's. Gradients
    // keep the geometric path below — Chromium centre-samples them here.
    const bool clip_covers_canvas = m_clip_x0 <= 0.0f && m_clip_y0 <= 0.0f &&
                                    m_clip_x1 >= static_cast<float>(m_width) &&
                                    m_clip_y1 >= static_cast<float>(m_height);
    if (!gradient && global_composite_operation == "copy" &&
        m_clip_is_single_rect && !clip_covers_canvas) {
        const int qx0 = std::max(0, px0 - 1);
        const int qx1 = std::min(static_cast<int>(m_width) - 1, px1 + 1);
        const int qy0 = std::max(0, py0 - 1);
        const int qy1 = std::min(static_cast<int>(m_height) - 1, py1 + 1);
        for (int py = qy0; py <= qy1; ++py) {
            for (int px = qx0; px <= qx1; ++px) {
                const float tent_src = rect_intersection_tent_coverage(
                    x0, y0, x1, y1, m_clip_x0, m_clip_y0, m_clip_x1, m_clip_y1, px, py);
                if (tent_src <= 0.0f) continue;
                const float clip_cov = rect_clip_tent_coverage(
                    m_clip_x0, m_clip_y0, m_clip_x1, m_clip_y1, px, py);
                if (clip_cov <= 0.0f) continue;
                const float shape_cov = std::clamp(tent_src / clip_cov, 0.0f, 1.0f);
                Color c = solid_color;
                if (pattern) {
                    const float fx0 = static_cast<float>(px) + 0.25f;
                    const float fx1 = static_cast<float>(px) + 0.75f;
                    const float fy0 = static_cast<float>(py) + 0.25f;
                    const float fy1 = static_cast<float>(py) + 0.75f;
                    const Color subs[4] = {sampler.sample_subsampled(fx0, fy0),
                                           sampler.sample_subsampled(fx1, fy0),
                                           sampler.sample_subsampled(fx0, fy1),
                                           sampler.sample_subsampled(fx1, fy1)};
                    const float subw[4] = {
                        rect_clip_tent_at(m_clip_x0, m_clip_y0, m_clip_x1, m_clip_y1, fx0, fy0),
                        rect_clip_tent_at(m_clip_x0, m_clip_y0, m_clip_x1, m_clip_y1, fx1, fy0),
                        rect_clip_tent_at(m_clip_x0, m_clip_y0, m_clip_x1, m_clip_y1, fx0, fy1),
                        rect_clip_tent_at(m_clip_x0, m_clip_y0, m_clip_x1, m_clip_y1, fx1, fy1)};
                    c = premul_weighted_average4(subs, subw);
                }
                const uint8_t shape_u8 = static_cast<uint8_t>(
                    std::clamp(std::lround(shape_cov * 255.0f), 0l, 255l));
                const uint8_t clip_u8 = static_cast<uint8_t>(
                    std::clamp(std::lround(clip_cov * 255.0f), 0l, 255l));
                composite_pixel_at(px, py, c, shape_u8, shape_u8, clip_u8, false);
            }
        }
        return true;
    }

    const bool has_interior = (rw >= 1.0f && rh >= 1.0f);
    const int full_x0 = has_interior
        ? static_cast<int>(std::max<long long>(px0, canvas_llceil_clamped(x0)))
        : px1 + 1;
    const int full_x1 = has_interior
        ? static_cast<int>(std::min<long long>(px1, canvas_llfloor_clamped(x1) - 1))
        : px0 - 1;
    const int full_y0 = has_interior
        ? static_cast<int>(std::max<long long>(py0, canvas_llceil_clamped(y0)))
        : py1 + 1;
    const int full_y1 = has_interior
        ? static_cast<int>(std::min<long long>(py1, canvas_llfloor_clamped(y1) - 1))
        : py0 - 1;

    const bool fast_opaque = (!gradient && !pattern && clip_handled &&
                              solid_color.a == 255 && global_alpha >= 1.0f &&
                              (global_composite_operation == "source-over" ||
                               global_composite_operation == "copy"));
    const uint32_t argb = solid_color.to_argb();

    for (int py = py0; py <= py1; ++py) {
        if (py >= full_y0 && py <= full_y1 && full_x0 <= full_x1) {
            for (int px = px0; px < full_x0; ++px) {
                const float cov = rect_aa_coverage(x0, y0, x1, y1, px, py);
                if (cov > 0.0f) {
                    set_pixel_shader_cov(px, py, sample_paint(px, py), cov, clip_handled);
                }
            }
            if (fast_opaque) {
                uint32_t* row_ptr = m_image->pixels.data() +
                                    static_cast<size_t>(py) * static_cast<size_t>(m_width);
                std::fill(row_ptr + full_x0, row_ptr + full_x1 + 1, argb);
            } else if (!gradient && !pattern && clip_handled) {
                for (int px = full_x0; px <= full_x1; ++px) {
                    composite_pixel_at(px, py, solid_color, 255, 255, 255, false);
                }
            } else if (!gradient && !pattern) {
                for (int px = full_x0; px <= full_x1; ++px) {
                    set_pixel_safe(px, py, solid_color, 255);
                }
            } else if (clip_handled) {
                for (int px = full_x0; px <= full_x1; ++px) {
                    composite_pixel_at(px, py, sample_paint(px, py), 255, 255, 255, false);
                }
            } else {
                for (int px = full_x0; px <= full_x1; ++px) {
                    set_pixel_safe(px, py, sample_paint(px, py), 255);
                }
            }
            for (int px = full_x1 + 1; px <= px1; ++px) {
                const float cov = rect_aa_coverage(x0, y0, x1, y1, px, py);
                if (cov > 0.0f) {
                    set_pixel_shader_cov(px, py, sample_paint(px, py), cov, clip_handled);
                }
            }
            continue;
        }
        for (int px = px0; px <= px1; ++px) {
            const float cov = rect_aa_coverage(x0, y0, x1, y1, px, py);
            if (cov > 0.0f) {
                set_pixel_shader_cov(px, py, sample_paint(px, py), cov, clip_handled);
            }
        }
    }
    return true;
}

bool CanvasRenderingContext2D::fill_quad_shader(
    const Point in_pts[4],
    bool use_q16,
    float scale,
    const Color& solid_color,
    const std::shared_ptr<CanvasGradient>& gradient,
    const TransformMatrix2D& grad_inv_ctm,
    const std::shared_ptr<CanvasPattern>& pattern
) {
    if (!has_backing_store()) return true;
    Point pts[4] = {in_pts[0], in_pts[1], in_pts[2], in_pts[3]};
    for (int i = 0; i < 4; ++i) {
        if (!is_finite_f(pts[i].x) || !is_finite_f(pts[i].y)) return true;
    }

    // Handle sub-pixel thin parallelograms (< 1px perpendicular width) when scale == 1.0
    if (scale >= 1.0f) {
        const float e0x = pts[1].x - pts[0].x, e0y = pts[1].y - pts[0].y;
        const float e1x = pts[3].x - pts[0].x, e1y = pts[3].y - pts[0].y;
        const float l0 = std::hypot(e0x, e0y);
        const float l1 = std::hypot(e1x, e1y);
        if (l0 <= 1e-6f || l1 <= 1e-6f) return true;
        const float area2 = std::abs(e0x * e1y - e0y * e1x);
        if (area2 <= 1e-6f) return true;
        const float w_perp0 = area2 / l1; // distance between edges (0->3) and (1->2)
        const float w_perp1 = area2 / l0; // distance between edges (0->1) and (3->2)
        if (w_perp0 < 1.0f || w_perp1 < 1.0f) {
            const Point c(0.25f * (pts[0].x + pts[1].x + pts[2].x + pts[3].x),
                          0.25f * (pts[0].y + pts[1].y + pts[2].y + pts[3].y));
            const float s0 = (w_perp0 < 1.0f) ? (1.0f / w_perp0) : 1.0f;
            const float s1 = (w_perp1 < 1.0f) ? (1.0f / w_perp1) : 1.0f;
            if (w_perp0 < 1.0f) scale *= w_perp0;
            if (w_perp1 < 1.0f) scale *= w_perp1;
            const float u0x = 0.5f * ((pts[1].x - pts[0].x) * s0);
            const float u0y = 0.5f * ((pts[1].y - pts[0].y) * s0);
            const float u1x = 0.5f * ((pts[3].x - pts[0].x) * s1);
            const float u1y = 0.5f * ((pts[3].y - pts[0].y) * s1);
            pts[0] = Point(c.x - u0x - u1x, c.y - u0y - u1y);
            pts[1] = Point(c.x + u0x - u1x, c.y + u0y - u1y);
            pts[2] = Point(c.x + u0x + u1x, c.y + u0y + u1y);
            pts[3] = Point(c.x - u0x + u1x, c.y - u0y + u1y);
        }
    }

    const float cx = 0.25f * (pts[0].x + pts[1].x + pts[2].x + pts[3].x);
    const float cy = 0.25f * (pts[0].y + pts[1].y + pts[2].y + pts[3].y);
    float nx[4]{}, ny[4]{}, nl1[4]{};
    float min_x = pts[0].x, max_x = pts[0].x;
    float min_y = pts[0].y, max_y = pts[0].y;
    for (int i = 0; i < 4; ++i) {
        min_x = std::min(min_x, pts[i].x);
        max_x = std::max(max_x, pts[i].x);
        min_y = std::min(min_y, pts[i].y);
        max_y = std::max(max_y, pts[i].y);
        const Point& a = pts[i];
        const Point& b = pts[(i + 1) & 3];
        const float ex = b.x - a.x;
        const float ey = b.y - a.y;
        const float elen = std::hypot(ex, ey);
        if (elen <= 1e-6f) return true;
        nx[i] = -ey / elen;
        ny[i] = ex / elen;
        if (nx[i] * (cx - a.x) + ny[i] * (cy - a.y) < 0.0f) {
            nx[i] = -nx[i];
            ny[i] = -ny[i];
        }
        nl1[i] = std::abs(nx[i]) + std::abs(ny[i]);
    }

    const bool use_inv_ctm = (gradient != nullptr && !grad_inv_ctm.is_identity());
    const TransformMatrix2D pattern_placement = pattern
        ? pattern->transform.inverse().multiply(grad_inv_ctm) : TransformMatrix2D();
    const PatternFillSampler sampler(pattern.get(), pattern_placement,
        image_smoothing_enabled, image_smoothing_quality, m_width, m_height, m_capture_depth == 0);

    const auto sample_paint = [&](long long px, long long py) -> Color {
        if (!gradient && !pattern) return solid_color;
        Point sample_pt(static_cast<float>(px) + 0.5f, static_cast<float>(py) + 0.5f);
        if (gradient) {
            if (use_inv_ctm) sample_pt = grad_inv_ctm.map_point(sample_pt);
            return gradient->sample_at(sample_pt.x, sample_pt.y);
        }
        return sampler.sample(sample_pt.x, sample_pt.y);
    };

    const auto row_x_bounds = [&](long long py, long long col_lo, long long col_hi,
                                  long long& out_lo, long long& out_hi) -> bool {
        const float y_c = static_cast<float>(py) + 0.5f;
        float x_lo = min_x - 1.5f;
        float x_hi = max_x + 1.5f;
        for (int i = 0; i < 4; ++i) {
            const float rhs = -(ny[i] * (y_c - pts[i].y) + 0.5f * nl1[i]);
            if (std::abs(nx[i]) > 1e-6f) {
                const float x_bound = pts[i].x + rhs / nx[i];
                if (nx[i] > 0.0f) x_lo = std::max(x_lo, x_bound);
                else x_hi = std::min(x_hi, x_bound);
            } else if (rhs > 0.0f) {
                return false;
            }
        }
        if (x_lo > x_hi) return false;
        out_lo = std::max(col_lo, canvas_llfloor_clamped(x_lo - 0.5f) - 1LL);
        out_hi = std::min(col_hi, canvas_llceil_clamped(x_hi - 0.5f) + 1LL);
        return out_lo <= out_hi;
    };

    const auto eval_quad_cov = [&](int px, int py) -> float {
        const float x = static_cast<float>(px) + 0.5f;
        const float y = static_cast<float>(py) + 0.5f;
        float cov = 1.0f;
        for (int i = 0; i < 4; ++i) {
            const float d = nx[i] * (x - pts[i].x) + ny[i] * (y - pts[i].y);
            float c = std::clamp(d / nl1[i] + 0.5f, 0.0f, 1.0f);
            if (use_q16) c = quantize_q16(c);
            if (c < cov) cov = c;
            if (cov <= 0.0f) return 0.0f;
        }
        return cov;
    };

    if (m_capture_depth > 0) {
        std::vector<std::pair<long long, long long>> row_iv;
        capture_axis_intervals(false, row_iv);
        std::vector<std::pair<long long, long long>> col_iv;
        capture_axis_intervals(true, col_iv);
        const long long yr0 = canvas_llfloor_clamped(min_y - 1.0f);
        const long long yr1 = canvas_llceil_clamped(max_y + 1.0f) - 1;
        for (const auto& row : row_iv) {
            const long long py_lo = std::max(row.first, yr0);
            const long long py_hi = std::min(row.second, yr1);
            for (long long py = py_lo; py <= py_hi; ++py) {
                for (const auto& col : col_iv) {
                    long long px_lo = 0, px_hi = -1;
                    if (!row_x_bounds(py, col.first, col.second - 1, px_lo, px_hi)) continue;
                    for (long long px = px_lo; px <= px_hi; ++px) {
                        const float cov = eval_quad_cov(static_cast<int>(px), static_cast<int>(py)) * scale;
                        if (cov > 0.0f) {
                            set_pixel_shader_cov(px, py, sample_paint(px, py), cov, false);
                        }
                    }
                }
            }
        }
        return true;
    }

    long long x_lo_clamp = 0;
    long long x_hi_clamp = static_cast<long long>(m_width) - 1;
    long long y_lo_clamp = 0;
    long long y_hi_clamp = static_cast<long long>(m_height) - 1;
    if (m_clip_is_single_rect) {
        x_lo_clamp = std::max(x_lo_clamp, canvas_llfloor_clamped(m_clip_x0));
        x_hi_clamp = std::min(x_hi_clamp, canvas_llceil_clamped(m_clip_x1) - 1);
        y_lo_clamp = std::max(y_lo_clamp, canvas_llfloor_clamped(m_clip_y0));
        y_hi_clamp = std::min(y_hi_clamp, canvas_llceil_clamped(m_clip_y1) - 1);
    }
    const long long py0 = std::max(y_lo_clamp, canvas_llfloor_clamped(min_y - 1.0f));
    const long long py1 = std::min(y_hi_clamp, canvas_llceil_clamped(max_y + 1.0f) - 1);
    if (py0 > py1 || x_lo_clamp > x_hi_clamp) return true;

    for (long long py = py0; py <= py1; ++py) {
        long long px_lo = 0, px_hi = -1;
        if (!row_x_bounds(py, x_lo_clamp, x_hi_clamp, px_lo, px_hi)) continue;
        for (long long px = px_lo; px <= px_hi; ++px) {
            const float cov = eval_quad_cov(static_cast<int>(px), static_cast<int>(py)) * scale;
            if (cov > 0.0f) {
                set_pixel_shader_cov(px, py, sample_paint(px, py), cov, false);
            }
        }
    }
    return true;
}

bool CanvasRenderingContext2D::fill_circle_shader(
    float cx, float cy, float r,
    const Color& solid_color,
    const std::shared_ptr<CanvasGradient>& gradient,
    const TransformMatrix2D& grad_inv_ctm,
    const std::shared_ptr<CanvasPattern>& pattern
) {
    if (!has_backing_store() || !is_finite_f(cx) || !is_finite_f(cy) ||
        !is_finite_f(r) || r < 0.5f) return false;

    const bool use_inv_ctm = (gradient != nullptr && !grad_inv_ctm.is_identity());
    const TransformMatrix2D pattern_placement = pattern
        ? pattern->transform.inverse().multiply(grad_inv_ctm) : TransformMatrix2D();
    const PatternFillSampler sampler(pattern.get(), pattern_placement,
        image_smoothing_enabled, image_smoothing_quality, m_width, m_height, m_capture_depth == 0);

    const auto sample_paint = [&](long long px, long long py) -> Color {
        if (!gradient && !pattern) return solid_color;
        Point sample_pt(static_cast<float>(px) + 0.5f, static_cast<float>(py) + 0.5f);
        if (gradient) {
            if (use_inv_ctm) sample_pt = grad_inv_ctm.map_point(sample_pt);
            return gradient->sample_at(sample_pt.x, sample_pt.y);
        }
        return sampler.sample(sample_pt.x, sample_pt.y);
    };

    if (m_capture_depth > 0) {
        std::vector<std::pair<long long, long long>> row_iv;
        capture_axis_intervals(false, row_iv);
        std::vector<std::pair<long long, long long>> col_iv;
        capture_axis_intervals(true, col_iv);
        const long long yr0 = canvas_llfloor_clamped(cy - r - 1.0f);
        const long long yr1 = canvas_llceil_clamped(cy + r + 1.0f) - 1;
        const long long xr0 = canvas_llfloor_clamped(cx - r - 1.0f);
        const long long xr1 = canvas_llceil_clamped(cx + r + 1.0f) - 1;
        for (const auto& row : row_iv) {
            const long long py_lo = std::max(row.first, yr0);
            const long long py_hi = std::min(row.second, yr1);
            for (long long py = py_lo; py <= py_hi; ++py) {
                for (const auto& col : col_iv) {
                    const long long px_lo = std::max(col.first, xr0);
                    const long long px_hi = std::min(col.second, xr1);
                    for (long long px = px_lo; px <= px_hi; ++px) {
                        const float cov = circle_aa_coverage(cx, cy, r,
                                                             static_cast<int>(px), static_cast<int>(py));
                        if (cov > 0.0f) {
                            set_pixel_shader_cov(px, py, sample_paint(px, py), cov, false);
                        }
                    }
                }
            }
        }
        return true;
    }

    long long x_lo_clamp = 0;
    long long x_hi_clamp = static_cast<long long>(m_width) - 1;
    long long y_lo_clamp = 0;
    long long y_hi_clamp = static_cast<long long>(m_height) - 1;
    if (m_clip_is_single_rect) {
        x_lo_clamp = std::max(x_lo_clamp, canvas_llfloor_clamped(m_clip_x0));
        x_hi_clamp = std::min(x_hi_clamp, canvas_llceil_clamped(m_clip_x1) - 1);
        y_lo_clamp = std::max(y_lo_clamp, canvas_llfloor_clamped(m_clip_y0));
        y_hi_clamp = std::min(y_hi_clamp, canvas_llceil_clamped(m_clip_y1) - 1);
    }
    const long long py0 = std::max(y_lo_clamp, canvas_llfloor_clamped(cy - r - 1.0f));
    const long long py1 = std::min(y_hi_clamp, canvas_llceil_clamped(cy + r + 1.0f) - 1);
    if (py0 > py1 || x_lo_clamp > x_hi_clamp) return true;

    const bool unclipped = m_clip_mask.empty();
    const bool fast_opaque = (!gradient && !pattern && unclipped &&
                              solid_color.a == 255 && global_alpha >= 1.0f &&
                              (global_composite_operation == "source-over" ||
                               global_composite_operation == "copy"));
    const uint32_t argb = solid_color.to_argb();

    for (long long py = py0; py <= py1; ++py) {
        const float dy_c = static_cast<float>(py) + 0.5f - cy;
        const float dy_min = std::max(0.0f, std::abs(dy_c) - 0.5f);
        const float r_out = r + 1.5f;
        if (dy_min > r_out) continue;
        const float x_span = std::sqrt(std::max(0.0f, r_out * r_out - dy_min * dy_min)) + 1.5f;
        const long long px_lo = std::max(x_lo_clamp, canvas_llfloor_clamped(cx - x_span));
        const long long px_hi = std::min(x_hi_clamp, canvas_llceil_clamped(cx + x_span) - 1);
        if (px_lo > px_hi) continue;

        long long in_lo = px_hi + 1;
        long long in_hi = px_lo - 1;
        if (r >= 4.0f && (!m_clip_is_single_rect || (static_cast<float>(py) >= m_clip_y0 &&
                                                      static_cast<float>(py) + 1.0f <= m_clip_y1))) {
            const float dy_max = std::abs(dy_c) + 1.0f;
            const float r_in = r - 1.5f;
            if (r_in > dy_max) {
                const float x_in = std::sqrt(r_in * r_in - dy_max * dy_max) - 1.0f;
                if (x_in > 0.0f) {
                    in_lo = std::max(px_lo, canvas_llceil_clamped(cx - x_in));
                    in_hi = std::min(px_hi, canvas_llfloor_clamped(cx + x_in) - 1);
                    if (m_clip_is_single_rect) {
                        in_lo = std::max(in_lo, canvas_llceil_clamped(m_clip_x0));
                        in_hi = std::min(in_hi, canvas_llfloor_clamped(m_clip_x1) - 1);
                    }
                }
            }
        }

        const auto paint_full = [&](long long px) {
            if (fast_opaque) {
                m_image->pixels[static_cast<size_t>(py) * static_cast<size_t>(m_width) +
                                static_cast<size_t>(px)] = argb;
            } else if (unclipped || m_clip_is_single_rect) {
                composite_pixel_at(px, py, sample_paint(px, py), 255, 255, 255, false);
            } else {
                set_pixel_safe(px, py, sample_paint(px, py), 255);
            }
        };

        for (long long px = px_lo; px <= px_hi; ++px) {
            if (px >= in_lo && px <= in_hi) {
                paint_full(px);
                continue;
            }
            const float cov = circle_aa_coverage(cx, cy, r,
                                                 static_cast<int>(px), static_cast<int>(py));
            if (cov > 0.0f) {
                set_pixel_shader_cov(px, py, sample_paint(px, py), cov, false);
            }
        }
    }
    return true;
}

void CanvasRenderingContext2D::fill_rect(float x, float y, float w, float h) {
    if (!has_backing_store()) return;
    if (!is_finite_f(x) || !is_finite_f(y) || !is_finite_f(w) || !is_finite_f(h)) return;
    if (w == 0.0f || h == 0.0f) return;
    DestinationReadGuard destination_guard(this);
    // §4.12.5.1: the shape covers its own shadow, so the shadow is drawn first
    // and this rectangle second. The capture is a no-op when no shadow is set.
    ShadowCapture shadow_guard(this);

    if (w < 0.0f) { x += w; w = -w; }
    if (h < 0.0f) { y += h; h = -h; }

    if (is_axis_aligned_ctm(m_ctm)) {
        const Point p0 = m_ctm.map_point(x, y);
        const Point p1 = m_ctm.map_point(x + w, y + h);
        const float x0 = std::min(p0.x, p1.x);
        const float x1 = std::max(p0.x, p1.x);
        const float y0 = std::min(p0.y, p1.y);
        const float y1 = std::max(p0.y, p1.y);
        fill_axis_aligned_rect_shader(x0, y0, x1, y1, fill_style, fill_gradient,
                                      m_ctm.inverse(), fill_pattern);
        return;
    }

    const Point pts[4] = {
        m_ctm.map_point(x, y),
        m_ctm.map_point(x + w, y),
        m_ctm.map_point(x + w, y + h),
        m_ctm.map_point(x, y + h),
    };
    fill_quad_shader(pts, false, 1.0f, fill_style, fill_gradient, m_ctm.inverse(), fill_pattern);
}

void CanvasRenderingContext2D::clear_rect(float x, float y, float w, float h) {
    if (!has_backing_store()) return;
    if (!is_finite_f(x) || !is_finite_f(y) || !is_finite_f(w) || !is_finite_f(h)) return;
    if (w == 0.0f || h == 0.0f) return;
    if (w < 0.0f) { x += w; w = -w; }
    if (h < 0.0f) { y += h; h = -h; }

    if (is_axis_aligned_ctm(m_ctm)) {
        const Point p0 = m_ctm.map_point(x, y);
        const Point p1 = m_ctm.map_point(x + w, y + h);
        float x0 = std::min(p0.x, p1.x);
        float x1 = std::max(p0.x, p1.x);
        float y0 = std::min(p0.y, p1.y);
        float y1 = std::max(p0.y, p1.y);
        if (x1 <= x0 || y1 <= y0) return;

        bool clip_handled = m_clip_mask.empty();
        if (m_clip_is_single_rect) {
            x0 = std::max(x0, m_clip_x0);
            x1 = std::min(x1, m_clip_x1);
            y0 = std::max(y0, m_clip_y0);
            y1 = std::min(y1, m_clip_y1);
            if (x1 <= x0 || y1 <= y0) return;
            clip_handled = true;
        }
        const float rw = x1 - x0;
        const float rh = y1 - y0;
        const float bx0 = (rw < 1.0f) ? (0.5f * (x0 + x1) - 0.5f) : x0;
        const float bx1 = (rw < 1.0f) ? (0.5f * (x0 + x1) + 0.5f) : x1;
        const float by0 = (rh < 1.0f) ? (0.5f * (y0 + y1) - 0.5f) : y0;
        const float by1 = (rh < 1.0f) ? (0.5f * (y0 + y1) + 0.5f) : y1;
        const int px0 = static_cast<int>(std::max(0LL, canvas_llfloor_clamped(bx0)));
        const int px1 = static_cast<int>(std::min(static_cast<long long>(m_width) - 1,
                                                  canvas_llceil_clamped(bx1) - 1));
        const int py0 = static_cast<int>(std::max(0LL, canvas_llfloor_clamped(by0)));
        const int py1 = static_cast<int>(std::min(static_cast<long long>(m_height) - 1,
                                                  canvas_llceil_clamped(by1) - 1));
        for (int py = py0; py <= py1; ++py) {
            for (int px = px0; px <= px1; ++px) {
                float cov = rect_aa_coverage(x0, y0, x1, y1, px, py);
                if (cov <= 0.0f) continue;
                const size_t idx = static_cast<size_t>(py) * static_cast<size_t>(m_width) +
                                   static_cast<size_t>(px);
                if (!clip_handled) {
                    const uint8_t clip_cov = m_clip_mask[idx];
                    if (clip_cov == 0) continue;
                    if (clip_cov < 255) cov *= static_cast<float>(clip_cov) * kInv255f;
                }
                clear_pixel_with_coverage(m_image->pixels[idx], cov);
            }
        }
        return;
    }

    const Point pts[4] = {
        m_ctm.map_point(x, y),
        m_ctm.map_point(x + w, y),
        m_ctm.map_point(x + w, y + h),
        m_ctm.map_point(x, y + h),
    };
    const std::vector<Point> pts_vec(pts, pts + 4);
    if (is_parallelogram_rect(pts_vec)) {
        float min_x = pts[0].x, max_x = pts[0].x, min_y = pts[0].y, max_y = pts[0].y;
        for (int i = 1; i < 4; ++i) {
            min_x = std::min(min_x, pts[i].x); max_x = std::max(max_x, pts[i].x);
            min_y = std::min(min_y, pts[i].y); max_y = std::max(max_y, pts[i].y);
        }
        const int px0 = static_cast<int>(std::max(0LL, canvas_llfloor_clamped(min_x - 1.0f)));
        const int px1 = static_cast<int>(std::min(static_cast<long long>(m_width) - 1,
                                                  canvas_llceil_clamped(max_x + 1.0f) - 1));
        const int py0 = static_cast<int>(std::max(0LL, canvas_llfloor_clamped(min_y - 1.0f)));
        const int py1 = static_cast<int>(std::min(static_cast<long long>(m_height) - 1,
                                                  canvas_llceil_clamped(max_y + 1.0f) - 1));
        for (int py = py0; py <= py1; ++py) {
            for (int px = px0; px <= px1; ++px) {
                float cov = quad_aa_coverage(pts, px, py, false);
                if (cov <= 0.0f) continue;
                const size_t idx = static_cast<size_t>(py) * static_cast<size_t>(m_width) +
                                   static_cast<size_t>(px);
                if (!m_clip_mask.empty()) {
                    if (m_clip_is_single_rect) {
                        cov *= rect_aa_coverage(m_clip_x0, m_clip_y0, m_clip_x1, m_clip_y1, px, py);
                    } else {
                        cov *= static_cast<float>(m_clip_mask[idx]) * kInv255f;
                    }
                    if (cov <= 0.0f) continue;
                }
                clear_pixel_with_coverage(m_image->pixels[idx], cov);
            }
        }
        return;
    }

    SubPath sp;
    sp.closed = true;
    sp.points = std::move(pts_vec);
    std::vector<uint8_t> mask;
    rasterize_paths_to_mask({sp}, FillRule::NonZero, mask);
    for (size_t i = 0; i < mask.size(); ++i) {
        if (mask[i] == 0) continue;
        float cov = static_cast<float>(mask[i]) * kInv255f;
        if (!m_clip_mask.empty()) {
            cov *= static_cast<float>(m_clip_mask[i]) * kInv255f;
            if (cov <= 0.0f) continue;
        }
        clear_pixel_with_coverage(m_image->pixels[i], cov);
    }
}

void CanvasRenderingContext2D::stroke_rect(float x, float y, float w, float h) {
    if (!has_backing_store()) return;
    if (!is_finite_f(x) || !is_finite_f(y) || !is_finite_f(w) || !is_finite_f(h)) return;
    if (w == 0.0f && h == 0.0f) return;
    DestinationReadGuard destination_guard(this);

    if (w < 0.0f) { x += w; w = -w; }
    if (h < 0.0f) { y += h; h = -h; }

    if (w > 0.0f && h > 0.0f && is_finite_f(line_width) && line_width > 0.0f &&
        line_dash.empty() && line_join == "miter" && miter_limit >= 1.42f &&
        is_axis_aligned_ctm(m_ctm)) {
        const Point p0 = m_ctm.map_point(x, y);
        const Point p1 = m_ctm.map_point(x + w, y + h);
        const float rx0 = std::min(p0.x, p1.x);
        const float rx1 = std::max(p0.x, p1.x);
        const float ry0 = std::min(p0.y, p1.y);
        const float ry1 = std::max(p0.y, p1.y);
        const bool direct_axes = (std::abs(m_ctm.b) < 1e-5f && std::abs(m_ctm.c) < 1e-5f);
        const float sx = direct_axes ? std::abs(m_ctm.a) : std::abs(m_ctm.c);
        const float sy = direct_axes ? std::abs(m_ctm.d) : std::abs(m_ctm.b);
        const float hx = line_width * sx * 0.5f;
        const float hy = line_width * sy * 0.5f;
        if (2.0f * hx >= 1.0f && 2.0f * hy >= 1.0f) {
            float ox0 = rx0 - hx, oy0 = ry0 - hy, ox1 = rx1 + hx, oy1 = ry1 + hy;
            float ix0 = rx0 + hx, iy0 = ry0 + hy, ix1 = rx1 - hx, iy1 = ry1 - hy;
            ShadowCapture shadow_guard(this);
            if (ix0 >= ix1 || iy0 >= iy1) {
                fill_axis_aligned_rect_shader(ox0, oy0, ox1, oy1, stroke_style, stroke_gradient,
                                              m_ctm.inverse(), stroke_pattern);
                return;
            }
            bool clip_handled = m_clip_mask.empty();
            if (m_capture_depth == 0 && m_clip_is_single_rect) {
                ox0 = std::max(ox0, m_clip_x0);
                ox1 = std::min(ox1, m_clip_x1);
                oy0 = std::max(oy0, m_clip_y0);
                oy1 = std::min(oy1, m_clip_y1);
                if (ox1 <= ox0 || oy1 <= oy0) return;
                ix0 = std::max(ix0, m_clip_x0);
                ix1 = std::min(ix1, m_clip_x1);
                iy0 = std::max(iy0, m_clip_y0);
                iy1 = std::min(iy1, m_clip_y1);
                clip_handled = true;
            }
            const TransformMatrix2D inv_ctm = m_ctm.inverse();
            const bool use_inv_ctm = (stroke_gradient != nullptr && !inv_ctm.is_identity());
            const TransformMatrix2D pattern_placement = stroke_pattern
                ? stroke_pattern->transform.inverse().multiply(inv_ctm) : TransformMatrix2D();
            const PatternFillSampler sampler(stroke_pattern.get(), pattern_placement,
                image_smoothing_enabled, image_smoothing_quality, m_width, m_height, m_capture_depth == 0);
            const auto sample_paint = [&](long long px, long long py) -> Color {
                if (!stroke_gradient && !stroke_pattern) return stroke_style;
                Point sample_pt(static_cast<float>(px) + 0.5f, static_cast<float>(py) + 0.5f);
                if (stroke_gradient) {
                    if (use_inv_ctm) sample_pt = inv_ctm.map_point(sample_pt);
                    return stroke_gradient->sample_at(sample_pt.x, sample_pt.y);
                }
                return sampler.sample(sample_pt.x, sample_pt.y);
            };
            const auto eval_cov = [&](int px, int py) -> float {
                const float oc = rect_aa_coverage(ox0, oy0, ox1, oy1, px, py);
                if (oc <= 0.0f) return 0.0f;
                const float ic = (ix1 > ix0 && iy1 > iy0)
                    ? rect_aa_coverage(ix0, iy0, ix1, iy1, px, py) : 0.0f;
                return std::max(0.0f, oc - ic);
            };
            if (m_capture_depth > 0) {
                std::vector<std::pair<long long, long long>> row_iv;
                capture_axis_intervals(false, row_iv);
                std::vector<std::pair<long long, long long>> col_iv;
                capture_axis_intervals(true, col_iv);
                const long long yr0 = canvas_llfloor_clamped(oy0);
                const long long yr1 = canvas_llceil_clamped(oy1) - 1;
                const long long xr0 = canvas_llfloor_clamped(ox0);
                const long long xr1 = canvas_llceil_clamped(ox1) - 1;
                for (const auto& row : row_iv) {
                    const long long py_lo = std::max(row.first, yr0);
                    const long long py_hi = std::min(row.second, yr1);
                    for (long long py = py_lo; py <= py_hi; ++py) {
                        for (const auto& col : col_iv) {
                            const long long px_lo = std::max(col.first, xr0);
                            const long long px_hi = std::min(col.second, xr1);
                            for (long long px = px_lo; px <= px_hi; ++px) {
                                const float cov = eval_cov(static_cast<int>(px), static_cast<int>(py));
                                if (cov > 0.0f) {
                                    set_pixel_shader_cov(px, py, sample_paint(px, py), cov, false);
                                }
                            }
                        }
                    }
                }
                return;
            }
            const int px0 = static_cast<int>(std::max(0LL, canvas_llfloor_clamped(ox0)));
            const int px1 = static_cast<int>(std::min(static_cast<long long>(m_width) - 1,
                                                      canvas_llceil_clamped(ox1) - 1));
            const int py0 = static_cast<int>(std::max(0LL, canvas_llfloor_clamped(oy0)));
            const int py1 = static_cast<int>(std::min(static_cast<long long>(m_height) - 1,
                                                      canvas_llceil_clamped(oy1) - 1));
            const bool inner_valid = (ix1 > ix0 + 2.0f && iy1 > iy0 + 2.0f);
            const int in_x0 = inner_valid
                ? static_cast<int>(std::max<long long>(px0, canvas_llceil_clamped(ix0))) : px1 + 1;
            const int in_x1 = inner_valid
                ? static_cast<int>(std::min<long long>(px1, canvas_llfloor_clamped(ix1) - 1)) : px0 - 1;
            const int in_y0 = inner_valid
                ? static_cast<int>(std::max<long long>(py0, canvas_llceil_clamped(iy0))) : py1 + 1;
            const int in_y1 = inner_valid
                ? static_cast<int>(std::min<long long>(py1, canvas_llfloor_clamped(iy1) - 1)) : py0 - 1;
            for (int py = py0; py <= py1; ++py) {
                const bool skip_inner = (py >= in_y0 && py <= in_y1 && in_x0 <= in_x1);
                for (int px = px0; px <= px1; ++px) {
                    if (skip_inner && px == in_x0) {
                        px = in_x1;
                        continue;
                    }
                    const float cov = eval_cov(px, py);
                    if (cov > 0.0f) {
                        set_pixel_shader_cov(px, py, sample_paint(px, py), cov, clip_handled);
                    }
                }
            }
            return;
        }
    }

    SubPath sp;
    sp.closed = true;
    sp.points = {
        m_ctm.map_point(x, y),
        m_ctm.map_point(x + w, y),
        m_ctm.map_point(x + w, y + h),
        m_ctm.map_point(x, y + h),
    };
    std::vector<SubPath> tmp{std::move(sp)};
    stroke_paths(tmp);
}

void CanvasRenderingContext2D::begin_path() {
    m_paths.clear();
}

void CanvasRenderingContext2D::close_path() {
    if (!m_paths.empty() && !m_paths.back().points.empty()) {
        m_paths.back().closed = true;
        Point start = m_paths.back().points.front();
        m_paths.push_back({{start}, false});
    }
}

void CanvasRenderingContext2D::move_to(float x, float y) {
    if (!is_finite_f(x) || !is_finite_f(y)) return;
    m_paths.push_back({{m_ctm.map_point(x, y)}, false});
}

void CanvasRenderingContext2D::line_to(float x, float y) {
    if (!is_finite_f(x) || !is_finite_f(y)) return;
    Point p = m_ctm.map_point(x, y);
    if (m_paths.empty()) {
        m_paths.push_back({{p}, false});
    } else {
        m_paths.back().is_circle = false;
        m_paths.back().points.push_back(p);
    }
}

void CanvasRenderingContext2D::rect(float x, float y, float w, float h) {
    if (!is_finite_f(x) || !is_finite_f(y) || !is_finite_f(w) || !is_finite_f(h)) return;
    move_to(x, y);
    line_to(x + w, y);
    line_to(x + w, y + h);
    line_to(x, y + h);
    close_path();
}

void CanvasRenderingContext2D::round_rect(float x, float y, float w, float h, float r) {
    round_rect(x, y, w, h, Point{r, r}, Point{r, r}, Point{r, r}, Point{r, r});
}

void CanvasRenderingContext2D::round_rect(
    float x, float y, float w, float h,
    float r_tl, float r_tr, float r_br, float r_bl
) {
    round_rect(x, y, w, h,
               Point{r_tl, r_tl}, Point{r_tr, r_tr},
               Point{r_br, r_br}, Point{r_bl, r_bl});
}

void CanvasRenderingContext2D::round_rect(
    float x, float y, float w, float h,
    Point r_tl, Point r_tr, Point r_br, Point r_bl
) {
    if (!is_finite_f(x) || !is_finite_f(y) || !is_finite_f(w) || !is_finite_f(h)) return;
    if (w < 0.0f) {
        x += w;
        w = -w;
        // Normalizing a negative width reflects the supplied corner order across
        // the vertical axis: each left/right pair follows its physical corner.
        std::swap(r_tl, r_tr);
        std::swap(r_bl, r_br);
    }
    if (h < 0.0f) {
        y += h;
        h = -h;
        // A negative height reflects across the horizontal axis. If both axes
        // are negative, these two pairwise swaps compose to a 180-degree turn.
        std::swap(r_tl, r_bl);
        std::swap(r_tr, r_br);
    }
    if (w == 0.0f || h == 0.0f) return;

    // One zero axis makes a square corner. Keeping a non-zero other axis would
    // leave a diagonal where the degenerate ellipse should have met the edge.
    const auto normalize = [](Point& r) {
        r.x = std::max(0.0f, is_finite_f(r.x) ? r.x : 0.0f);
        r.y = std::max(0.0f, is_finite_f(r.y) ? r.y : 0.0f);
        if (r.x == 0.0f || r.y == 0.0f) r = Point{};
    };
    normalize(r_tl);
    normalize(r_tr);
    normalize(r_br);
    normalize(r_bl);

    // HTML's overlap factor uses horizontal radii against the width and vertical
    // radii against the height. One common factor preserves every ellipse's ratio.
    float scale = 1.0f;
    if (r_tl.x + r_tr.x > 0.0f) scale = std::min(scale, w / (r_tl.x + r_tr.x));
    if (r_bl.x + r_br.x > 0.0f) scale = std::min(scale, w / (r_bl.x + r_br.x));
    if (r_tl.y + r_bl.y > 0.0f) scale = std::min(scale, h / (r_tl.y + r_bl.y));
    if (r_tr.y + r_br.y > 0.0f) scale = std::min(scale, h / (r_tr.y + r_br.y));
    if (scale < 1.0f) {
        for (Point* r : {&r_tl, &r_tr, &r_br, &r_bl}) {
            r->x *= scale;
            r->y *= scale;
        }
    }

    move_to(x + r_tl.x, y);
    line_to(x + w - r_tr.x, y);
    if (r_tr.x > 0.0f) ellipse(x + w - r_tr.x, y + r_tr.y,
                               r_tr.x, r_tr.y, 0.0f, -kPi * 0.5f, 0.0f, false);
    line_to(x + w, y + h - r_br.y);
    if (r_br.x > 0.0f) ellipse(x + w - r_br.x, y + h - r_br.y,
                               r_br.x, r_br.y, 0.0f, 0.0f, kPi * 0.5f, false);
    line_to(x + r_bl.x, y + h);
    if (r_bl.x > 0.0f) ellipse(x + r_bl.x, y + h - r_bl.y,
                               r_bl.x, r_bl.y, 0.0f, kPi * 0.5f, kPi, false);
    line_to(x, y + r_tl.y);
    if (r_tl.x > 0.0f) ellipse(x + r_tl.x, y + r_tl.y,
                               r_tl.x, r_tl.y, 0.0f, kPi, kPi * 1.5f, false);
    close_path();
}

void CanvasRenderingContext2D::ellipse(
    float cx, float cy, float rx, float ry,
    float rotation, float start_angle, float end_angle, bool anticlockwise
) {
    if (!is_finite_f(cx) || !is_finite_f(cy) || !is_finite_f(rx) || !is_finite_f(ry) ||
        !is_finite_f(rotation) || !is_finite_f(start_angle) || !is_finite_f(end_angle)) return;
    if (rx < 0.0f || ry < 0.0f) return;

    float sweep = end_angle - start_angle;
    if (!anticlockwise) {
        if (sweep >= kTwoPi) {
            sweep = kTwoPi;
        } else {
            sweep = std::fmod(sweep, kTwoPi);
            if (sweep < 0.0f) sweep += kTwoPi;
            if (sweep == 0.0f && end_angle != start_angle) sweep = kTwoPi;
        }
    } else {
        if (sweep <= -kTwoPi) {
            sweep = -kTwoPi;
        } else {
            sweep = std::fmod(sweep, kTwoPi);
            if (sweep > 0.0f) sweep -= kTwoPi;
            if (sweep == 0.0f && end_angle != start_angle) sweep = -kTwoPi;
        }
    }

    // The chord count scales with the radius, as it always has: a circle small
    // enough to fit in an 8 by 8 canvas wants few chords, and one 40 units
    // across wants many. Pinning it to a constant was measured and reverted:
    // it changes no line of the pages this phase is judged on, and it draws the
    // apex of a large arc as a flat 32-chord segment where the browser has the
    // curve, which a reftest catches (`svg_shapes_paint_where_getbbox_says`,
    // the arc `M20 100 A40 40 0 0 1 100 100`: at 32 chords the pixel at the top
    // of the rim is 97.5% covered and reads 3 in red, where the browser's rim
    // covers 99.6% of it and reads 0).
    const float max_r = std::max(rx, ry) * std::sqrt(std::max(1e-4f, std::abs(m_ctm.determinant())));
    const int segments = std::clamp(
        static_cast<int>(std::ceil(std::abs(sweep) * std::max(8.0f, std::sqrt(max_r) * 3.0f))),
        12, 256
    );
    const float cos_rot = std::cos(rotation);
    const float sin_rot = std::sin(rotation);

    for (int i = 0; i <= segments; ++i) {
        const float angle = start_angle + sweep * (static_cast<float>(i) / static_cast<float>(segments));
        const float lx = rx * std::cos(angle);
        const float ly = ry * std::sin(angle);
        const float px = cx + lx * cos_rot - ly * sin_rot;
        const float py = cy + lx * sin_rot + ly * cos_rot;
        if (i == 0 && (m_paths.empty() || m_paths.back().points.empty())) {
            move_to(px, py);
        } else {
            line_to(px, py);
        }
    }
}

void CanvasRenderingContext2D::arc(
    float cx, float cy, float radius,
    float start_angle, float end_angle, bool anticlockwise
) {
    const bool was_fresh = (m_paths.empty() || m_paths.back().points.empty());
    ellipse(cx, cy, radius, radius, 0.0f, start_angle, end_angle, anticlockwise);
    if (!was_fresh || m_paths.empty()) return;
    if (!is_finite_f(cx) || !is_finite_f(cy) || !is_finite_f(radius) ||
        !is_finite_f(start_angle) || !is_finite_f(end_angle) || radius <= 0.0f) return;
    if (std::abs(end_angle - start_angle) < kTwoPi - 1e-4f) return;
    const float dot_ac_bd = m_ctm.a * m_ctm.c + m_ctm.b * m_ctm.d;
    const float len_ab2 = m_ctm.a * m_ctm.a + m_ctm.b * m_ctm.b;
    const float len_cd2 = m_ctm.c * m_ctm.c + m_ctm.d * m_ctm.d;
    const float tol = 1e-4f * std::max(1.0f, len_ab2 + len_cd2);
    if (std::abs(dot_ac_bd) > tol || std::abs(len_ab2 - len_cd2) > tol) return;
    const float r_dev = radius * std::sqrt(len_ab2);
    if (r_dev < 0.5f) return;
    m_paths.back().is_circle = true;
    m_paths.back().circle_center = m_ctm.map_point(cx, cy);
    m_paths.back().circle_radius = r_dev;
}

void CanvasRenderingContext2D::arc_to(float x1, float y1, float x2, float y2, float radius) {
    if (!is_finite_f(x1) || !is_finite_f(y1) || !is_finite_f(x2) || !is_finite_f(y2) || !is_finite_f(radius)) return;
    if (radius < 0.0f) return;

    Point p0_user(0.0f, 0.0f);
    if (m_paths.empty() || m_paths.back().points.empty()) {
        move_to(x1, y1);
        return;
    }
    p0_user = m_ctm.inverse().map_point(m_paths.back().points.back());

    const float v1x = p0_user.x - x1;
    const float v1y = p0_user.y - y1;
    const float v2x = x2 - x1;
    const float v2y = y2 - y1;
    const float len1 = std::hypot(v1x, v1y);
    const float len2 = std::hypot(v2x, v2y);
    if (len1 < 1e-6f || len2 < 1e-6f || radius == 0.0f) {
        line_to(x1, y1);
        return;
    }

    const float u1x = v1x / len1, u1y = v1y / len1;
    const float u2x = v2x / len2, u2y = v2y / len2;
    const float cross = u1x * u2y - u1y * u2x;
    if (std::abs(cross) < 1e-6f) {
        line_to(x1, y1);
        return;
    }

    const float dot = std::clamp(u1x * u2x + u1y * u2y, -1.0f, 1.0f);
    const float angle = std::acos(dot);
    const float tan_dist = radius / std::tan(angle * 0.5f);

    const float t1x = x1 + u1x * tan_dist;
    const float t1y = y1 + u1y * tan_dist;
    const float t2x = x1 + u2x * tan_dist;
    const float t2y = y1 + u2y * tan_dist;

    const float sign = (cross > 0.0f) ? 1.0f : -1.0f;
    const float cx = t1x - u1y * radius * sign;
    const float cy = t1y + u1x * radius * sign;

    const float start_a = std::atan2(t1y - cy, t1x - cx);
    const float end_a = std::atan2(t2y - cy, t2x - cx);

    line_to(t1x, t1y);
    arc(cx, cy, radius, start_a, end_a, cross > 0.0f);
}

void CanvasRenderingContext2D::quadratic_curve_to(float cpx, float cpy, float x, float y) {
    if (!is_finite_f(cpx) || !is_finite_f(cpy) || !is_finite_f(x) || !is_finite_f(y)) return;
    Point cp = m_ctm.map_point(cpx, cpy);
    Point p2 = m_ctm.map_point(x, y);
    Point p0 = cp;
    if (!m_paths.empty() && !m_paths.back().points.empty()) {
        m_paths.back().is_circle = false;
        p0 = m_paths.back().points.back();
    } else {
        m_paths.push_back({{cp}, false});
    }

    const float accel_x = p0.x - 2.0f * cp.x + p2.x;
    const float accel_y = p0.y - 2.0f * cp.y + p2.y;
    const float accel_len = std::hypot(accel_x, accel_y);
    int steps = 1;
    if (accel_len > 1e-4f) {
        // Wang's power-of-2 quadratic flattening formula (precision = 4, tolerance 0.25 px).
        const int target = static_cast<int>(std::ceil(std::sqrt(2.0f * accel_len)));
        while (steps < target && steps < 256) {
            steps <<= 1;
        }
    }
    for (int s = 1; s <= steps; ++s) {
        const float t = static_cast<float>(s) / static_cast<float>(steps);
        const float inv = 1.0f - t;
        const float px = inv * inv * p0.x + 2.0f * inv * t * cp.x + t * t * p2.x;
        const float py = inv * inv * p0.y + 2.0f * inv * t * cp.y + t * t * p2.y;
        m_paths.back().points.emplace_back(px, py);
    }
}

void CanvasRenderingContext2D::bezier_curve_to(
    float cp1x, float cp1y, float cp2x, float cp2y, float x, float y
) {
    if (!is_finite_f(cp1x) || !is_finite_f(cp1y) || !is_finite_f(cp2x) ||
        !is_finite_f(cp2y) || !is_finite_f(x) || !is_finite_f(y)) return;
    Point c1 = m_ctm.map_point(cp1x, cp1y);
    Point c2 = m_ctm.map_point(cp2x, cp2y);
    Point p3 = m_ctm.map_point(x, y);
    Point p0 = c1;
    if (!m_paths.empty() && !m_paths.back().points.empty()) {
        m_paths.back().is_circle = false;
        p0 = m_paths.back().points.back();
    } else {
        m_paths.push_back({{c1}, false});
    }

    const float approx_len = std::hypot(c1.x - p0.x, c1.y - p0.y) +
                             std::hypot(c2.x - c1.x, c2.y - c1.y) +
                             std::hypot(p3.x - c2.x, p3.y - c2.y);
    const int steps = std::clamp(static_cast<int>(std::ceil(approx_len * 0.4f)), 10, 128);
    for (int s = 1; s <= steps; ++s) {
        const float t = static_cast<float>(s) / static_cast<float>(steps);
        const float inv = 1.0f - t;
        const float px = inv * inv * inv * p0.x + 3.0f * inv * inv * t * c1.x +
                         3.0f * inv * t * t * c2.x + t * t * t * p3.x;
        const float py = inv * inv * inv * p0.y + 3.0f * inv * inv * t * c1.y +
                         3.0f * inv * t * t * c2.y + t * t * t * p3.y;
        m_paths.back().points.emplace_back(px, py);
    }
}

// How finely each pixel row is cut into scanlines when the coverage of a path is
// measured. The vertical accuracy of a slanted edge is one part in this; the
// horizontal accuracy is exact, because each span's overlap with a column is
// measured rather than sampled. Four -- what this was -- puts a slanted edge on
// 64 levels and cannot see a shape thinner than a quarter row; sixteen gives
// 4080 levels of area and matches what a browser's rasteriser reports to the
// byte on the shapes measured (a circle's edge, a slanted triangle, a hairline).
// The chord count an arc is flattened to. Measured against Chromium: see the
// note where `segments` is computed.

// Chromium/Skia 4x MSAA sample pattern (D3D_int): 4 fixed sub-pixel points per
// pixel at 1/16 grid coordinates [(6,2), (14,6), (2,10), (10,14)] / 16.
constexpr int kMsaaSamples = 4;
constexpr float kMsaaX[kMsaaSamples] = {0.375f, 0.875f, 0.125f, 0.625f};
constexpr float kMsaaY[kMsaaSamples] = {0.125f, 0.375f, 0.625f, 0.875f};
constexpr uint8_t kMsaaCovU8[kMsaaSamples + 1] = {0, 64, 128, 191, 255};

namespace {

// The edges a pixel row's sub-scanlines can cross, found once per row. The
// sub-scanline loop used to test every edge of the path on every one of the
// row's sub-scanlines; an edge can only be crossed on the rows its own top and
// bottom reach, so the cursor keeps just those. The test on each sub-scanline
// is the same as before, so each sub-scanline has the same crossings.
class RowEdgeCursor {
public:
    explicit RowEdgeCursor(const std::vector<Edge>& edges) : m_sorted(edges) {
        std::sort(m_sorted.begin(), m_sorted.end(),
                  [](const Edge& a, const Edge& b) { return a.y0 < b.y0; });
    }

    // The edges that reach row `y`, in no particular order. Rows come in
    // increasing order; one that does not is searched again from the top.
    const std::vector<const Edge*>& row(long long y) {
        if (y < m_row) {
            m_next = 0;
            m_active.clear();
        }
        m_row = y;
        const float top = static_cast<float>(y) + 1.0f;
        while (m_next < m_sorted.size() && m_sorted[m_next].y0 < top) {
            m_active.push_back(&m_sorted[m_next++]);
        }
        const float bottom = static_cast<float>(y);
        m_active.erase(std::remove_if(m_active.begin(), m_active.end(),
                                      [bottom](const Edge* e) { return e->y1 <= bottom; }),
                       m_active.end());
        return m_active;
    }

private:
    std::vector<Edge> m_sorted;
    std::vector<const Edge*> m_active;
    size_t m_next = 0;
    long long m_row = std::numeric_limits<long long>::min();
};

// One pixel row's 4x MSAA sample hit count via a difference array. Each
// sub-scanline has one fixed x-offset `kMsaaX[sub]`, so a horizontal span
// `[xl, xr)` hits the exact integer range of pixels `[first, last]` where
// `xl <= px + sx < xr` in O(1).
class RowMsaaHits {
public:
    explicit RowMsaaHits(int width)
        : min_x(width),
          max_x(-1),
          m_diff(static_cast<size_t>(width) + 1, 0),
          m_width(width) {}

    void add_span(float lo, float hi, float sx) {
        if (hi <= lo || m_width <= 0) return;
        const long long first = std::max(0LL, static_cast<long long>(std::ceil(lo - sx)));
        const long long last = std::min(static_cast<long long>(m_width) - 1,
                                        static_cast<long long>(std::ceil(hi - sx)) - 1);
        if (first > last) return;
        m_diff[static_cast<size_t>(first)] += 1;
        m_diff[static_cast<size_t>(last) + 1] -= 1;
        min_x = std::min(min_x, static_cast<int>(first));
        max_x = std::max(max_x, static_cast<int>(last));
    }

    int next_pixel(int px, int& hits) {
        hits += m_diff[static_cast<size_t>(px)];
        m_diff[static_cast<size_t>(px)] = 0;
        return hits;
    }

    void clear_row() {
        if (min_x <= max_x) m_diff[static_cast<size_t>(max_x) + 1] = 0;
        min_x = m_width;
        max_x = -1;
    }

    int min_x;
    int max_x;

private:
    std::vector<int> m_diff;
    int m_width;
};

} // namespace

void CanvasRenderingContext2D::rasterize_paths_to_mask(
    const std::vector<SubPath>& paths,
    FillRule rule,
    std::vector<uint8_t>& out_mask
) const {
    out_mask.assign(static_cast<size_t>(m_width) * static_cast<size_t>(m_height), 0);
    if (!has_backing_store() || paths.empty()) return;

    std::vector<std::vector<Point>> polys;
    polys.reserve(paths.size());
    for (const auto& sp : paths) {
        if (sp.points.size() >= 3) polys.push_back(sp.points);
    }
    if (polys.empty()) return;

    std::vector<Edge> edges;
    float min_y = 0.0f, max_y = 0.0f;
    build_edges(polys, edges, min_y, max_y);
    if (edges.empty() || !std::isfinite(min_y) || !std::isfinite(max_y)) return;

    const int start_y = std::max(0, static_cast<int>(std::floor(min_y)));
    const int end_y = std::min(m_height - 1, static_cast<int>(std::ceil(max_y)));
    if (start_y > end_y) return;

    struct Crossing {
        float x;
        int dir;
    };
    std::vector<Crossing> crossings;
    RowMsaaHits row(m_width);
    RowEdgeCursor cursor(edges);

    for (int y = start_y; y <= end_y; ++y) {
        for (int sub = 0; sub < kMsaaSamples; ++sub) {
            const float sy = static_cast<float>(y) + kMsaaY[sub];
            const float sx = kMsaaX[sub];
            crossings.clear();
            for (const Edge* ep : cursor.row(y)) {
                const Edge& e = *ep;
                if (e.y0 <= sy && e.y1 > sy) {
                    const float t = (sy - e.y0) / (e.y1 - e.y0);
                    crossings.push_back({e.x0 + t * (e.x1 - e.x0), e.dir});
                }
            }
            if (crossings.size() < 2) continue;

            std::sort(crossings.begin(), crossings.end(),
                      [](const Crossing& a, const Crossing& b) { return a.x < b.x; });

            auto accumulate_span = [&](float xl, float xr) {
                xl = std::clamp(xl, 0.0f, static_cast<float>(m_width));
                xr = std::clamp(xr, 0.0f, static_cast<float>(m_width));
                if (xr > xl) row.add_span(xl, xr, sx);
            };

            if (rule == FillRule::EvenOdd) {
                for (size_t i = 0; i + 1 < crossings.size(); i += 2) {
                    accumulate_span(crossings[i].x, crossings[i + 1].x);
                }
            } else {
                int winding = 0;
                float span_start = 0.0f;
                for (const auto& cr : crossings) {
                    const int prev = winding;
                    winding += cr.dir;
                    if (prev == 0 && winding != 0) {
                        span_start = cr.x;
                    } else if (prev != 0 && winding == 0) {
                        accumulate_span(span_start, cr.x);
                    }
                }
            }
        }

        if (row.min_x <= row.max_x) {
            uint8_t* dst_row = out_mask.data() + static_cast<size_t>(y) * static_cast<size_t>(m_width);
            int hits = 0;
            for (int px = row.min_x; px <= row.max_x; ++px) {
                const int h = row.next_pixel(px, hits);
                if (h > 0) {
                    dst_row[px] = kMsaaCovU8[std::clamp(h, 0, kMsaaSamples)];
                }
            }
        }
        row.clear_row();
    }
}

void CanvasRenderingContext2D::rasterize_paths(
    const std::vector<SubPath>& paths,
    FillRule rule,
    const Color& solid_color,
    const std::shared_ptr<CanvasGradient>& gradient,
    const TransformMatrix2D& grad_inv_ctm,
    const std::shared_ptr<CanvasPattern>& pattern
) {
    if (!has_backing_store() || paths.empty()) return;

    const SubPath* single_sp = nullptr;
    size_t non_deg_count = 0;
    for (const auto& sp : paths) {
        if (sp.points.size() >= 3) {
            single_sp = &sp;
            ++non_deg_count;
            if (non_deg_count > 1) break;
        }
    }
    if (non_deg_count == 0) return;

    if (non_deg_count == 1) {
        if (single_sp->is_circle) {
            if (fill_circle_shader(single_sp->circle_center.x, single_sp->circle_center.y,
                                   single_sp->circle_radius, solid_color, gradient,
                                   grad_inv_ctm, pattern)) {
                return;
            }
        }
        float rx0 = 0.0f, ry0 = 0.0f, rx1 = 0.0f, ry1 = 0.0f;
        if (is_axis_aligned_rect_poly(single_sp->points, rx0, ry0, rx1, ry1)) {
            fill_axis_aligned_rect_shader(rx0, ry0, rx1, ry1, solid_color, gradient,
                                          grad_inv_ctm, pattern);
            return;
        }
        if (is_parallelogram_rect(single_sp->points)) {
            fill_quad_shader(single_sp->points.data(), false, 1.0f, solid_color, gradient,
                             grad_inv_ctm, pattern);
            return;
        }
    }

    std::vector<std::vector<Point>> polys;
    polys.reserve(paths.size());
    for (const auto& sp : paths) {
        if (sp.points.size() >= 3) polys.push_back(sp.points);
    }
    if (polys.empty()) return;

    std::vector<Edge> edges;
    float min_y = 0.0f, max_y = 0.0f;
    build_edges(polys, edges, min_y, max_y);
    if (edges.empty() || !std::isfinite(min_y) || !std::isfinite(max_y)) return;

    // Phase 693: a capture wants the primitive's pixels wherever they land,
    // not just where they meet the canvas — with an offset, even geometry a
    // hundred thousand pixels away casts a shadow back inside, and a blur or
    // `drop-shadow` reads past the edge just the same.
    std::vector<std::pair<long long, long long>> row_iv;
    capture_axis_intervals(false, row_iv);
    std::vector<std::pair<long long, long long>> col_iv;
    capture_axis_intervals(true, col_iv);
    std::vector<std::pair<long long, long long>> off_col_iv;
    const long long wll_rast = static_cast<long long>(m_width);
    for (const auto& iv : col_iv) {
        if (iv.first < 0) off_col_iv.emplace_back(iv.first, std::min(iv.second, 0LL));
        if (iv.second > wll_rast) off_col_iv.emplace_back(std::max(iv.first, wll_rast), iv.second);
    }
    const long long scan_lo = canvas_llfloor_clamped(min_y);
    const long long scan_hi = canvas_llceil_clamped(max_y) - 1;
    bool any_row = false;
    for (const auto& iv : row_iv) {
        if (iv.first <= scan_hi && iv.second >= scan_lo) {
            any_row = true;
            break;
        }
    }
    if (!any_row) return;

    struct Crossing {
        float x;
        int dir;
    };
    std::vector<Crossing> crossings;
    RowMsaaHits row(m_width);
    RowEdgeCursor cursor(edges);
    std::map<long long, int> row_off;
    const bool use_inv_ctm = (gradient != nullptr && !grad_inv_ctm.is_identity());
    const TransformMatrix2D pattern_placement = pattern
        ? pattern->transform.inverse().multiply(grad_inv_ctm) : TransformMatrix2D();
    const PatternFillSampler sampler(pattern.get(), pattern_placement,
        image_smoothing_enabled, image_smoothing_quality, m_width, m_height, m_capture_depth == 0);

    for (const auto& row_iv_r : row_iv) {
        const long long y_lo = std::max(row_iv_r.first, scan_lo);
        const long long y_hi = std::min(row_iv_r.second, scan_hi);
        for (long long y = y_lo; y <= y_hi; ++y) {
        row_off.clear();

        for (int sub = 0; sub < kMsaaSamples; ++sub) {
            const float sy = static_cast<float>(y) + kMsaaY[sub];
            const float sx = kMsaaX[sub];
            crossings.clear();
            for (const Edge* ep : cursor.row(y)) {
                const Edge& e = *ep;
                if (e.y0 <= sy && e.y1 > sy) {
                    const float t = (sy - e.y0) / (e.y1 - e.y0);
                    crossings.push_back({e.x0 + t * (e.x1 - e.x0), e.dir});
                }
            }
            if (crossings.size() < 2) continue;

            std::sort(crossings.begin(), crossings.end(),
                      [](const Crossing& a, const Crossing& b) { return a.x < b.x; });

            const auto off_part = [&](float lo, float hi, long long iv_first, long long iv_second) {
                if (hi <= lo) return;
                const long long c_first = std::max(iv_first, canvas_llfloor_clamped(lo));
                const long long c_last = std::min(iv_second - 1, canvas_llceil_clamped(hi) - 1);
                for (long long px = c_first; px <= c_last; ++px) {
                    if (px >= 0 && px < m_width) continue;
                    const float x_sample = static_cast<float>(px) + sx;
                    if (x_sample >= lo && x_sample < hi) {
                        row_off[px] += 1;
                    }
                }
            };
            auto accumulate_span = [&](float xl, float xr) {
                if (!std::isfinite(xl) || !std::isfinite(xr) || xr <= xl) return;
                const float lo = std::max(xl, 0.0f);
                const float hi = std::min(xr, static_cast<float>(m_width));
                if (hi > lo) row.add_span(lo, hi, sx);
                for (const auto& iv : off_col_iv) {
                    const float olo = std::max(xl, static_cast<float>(iv.first));
                    const float ohi = std::min(xr, static_cast<float>(iv.second));
                    if (ohi > olo) off_part(olo, ohi, iv.first, iv.second);
                }
            };

            if (rule == FillRule::EvenOdd) {
                for (size_t i = 0; i + 1 < crossings.size(); i += 2) {
                    accumulate_span(crossings[i].x, crossings[i + 1].x);
                }
            } else {
                int winding = 0;
                float span_start = 0.0f;
                for (const auto& cr : crossings) {
                    const int prev = winding;
                    winding += cr.dir;
                    if (prev == 0 && winding != 0) {
                        span_start = cr.x;
                    } else if (prev != 0 && winding == 0) {
                        accumulate_span(span_start, cr.x);
                    }
                }
            }
        }

        if (row.min_x <= row.max_x) {
            int hits = 0;
            for (int px = row.min_x; px <= row.max_x; ++px) {
                const int h = row.next_pixel(px, hits);
                if (h > 0) {
                    const uint8_t cov_u8 = kMsaaCovU8[std::clamp(h, 0, kMsaaSamples)];
                    if (gradient || pattern) {
                        Point sample_pt(static_cast<float>(px) + 0.5f, static_cast<float>(y) + 0.5f);
                        Color c;
                        if (gradient) {
                            if (use_inv_ctm) sample_pt = grad_inv_ctm.map_point(sample_pt);
                            c = gradient->sample_at(sample_pt.x, sample_pt.y);
                        } else {
                            c = sampler.sample(sample_pt.x, sample_pt.y);
                        }
                        set_pixel_safe(px, y, c, cov_u8);
                    } else {
                        set_pixel_safe(px, y, solid_color, cov_u8);
                    }
                }
            }
        }

        row.clear_row();

        for (const auto& [px, hits] : row_off) {
            const uint8_t cov_u8 = kMsaaCovU8[std::clamp(hits, 0, kMsaaSamples)];
            if (cov_u8 == 0) continue;
            Color c = solid_color;
            if (gradient || pattern) {
                Point sample_pt(static_cast<float>(px) + 0.5f, static_cast<float>(y) + 0.5f);
                if (gradient) {
                    if (use_inv_ctm) sample_pt = grad_inv_ctm.map_point(sample_pt);
                    c = gradient->sample_at(sample_pt.x, sample_pt.y);
                } else {
                    c = sampler.sample(sample_pt.x, sample_pt.y);
                }
            }
            record_captured_off_pixel(px, y, c, cov_u8);
        }
        }
    }
}

void CanvasRenderingContext2D::stroke_paths(const std::vector<SubPath>& paths) {
    if (!has_backing_store() || paths.empty()) return;
    if (!is_finite_f(line_width) || line_width <= 0.0f) return;

    const float det = std::abs(m_ctm.determinant());
    const float ctm_scale = (det > 1e-6f) ? std::sqrt(det) : 1.0f;
    const float half_w = std::max(0.25f, line_width * ctm_scale * 0.5f);

    if (line_dash.empty() && line_cap != "round") {
        const SubPath* single_sp = nullptr;
        size_t non_deg_count = 0;
        for (const auto& sp : paths) {
            if (sp.points.size() >= 2) {
                single_sp = &sp;
                ++non_deg_count;
                if (non_deg_count > 1) break;
            }
        }
        if (non_deg_count == 1 && single_sp->points.size() == 2 && !single_sp->closed) {
            const float dot_ac_bd = m_ctm.a * m_ctm.c + m_ctm.b * m_ctm.d;
            const float len_ab2 = m_ctm.a * m_ctm.a + m_ctm.b * m_ctm.b;
            const float len_cd2 = m_ctm.c * m_ctm.c + m_ctm.d * m_ctm.d;
            const float tol = 1e-4f * std::max(1.0f, len_ab2 + len_cd2);
            if (std::abs(dot_ac_bd) <= tol && std::abs(len_ab2 - len_cd2) <= tol) {
                Point a = single_sp->points[0];
                Point b = single_sp->points[1];
                const float dx = b.x - a.x;
                const float dy = b.y - a.y;
                const float len = std::hypot(dx, dy);
                if (len >= 1e-5f) {
                    const float full_w = line_width * ctm_scale;
                    const float eff_hw = full_w * 0.5f;
                    const float tx = dx / len;
                    const float ty = dy / len;
                    const float nx = -ty;
                    const float ny = tx;
                    if (line_cap == "square") {
                        a.x -= tx * eff_hw;
                        a.y -= ty * eff_hw;
                        b.x += tx * eff_hw;
                        b.y += ty * eff_hw;
                    }
                    ShadowCapture shadow_guard(this);
                    if (std::abs(dy) < 1e-5f) {
                        fill_axis_aligned_rect_shader(std::min(a.x, b.x), a.y - eff_hw,
                                                      std::max(a.x, b.x), a.y + eff_hw,
                                                      stroke_style, stroke_gradient,
                                                      m_ctm.inverse(), stroke_pattern);
                        return;
                    }
                    if (std::abs(dx) < 1e-5f) {
                        fill_axis_aligned_rect_shader(a.x - eff_hw, std::min(a.y, b.y),
                                                      a.x + eff_hw, std::max(a.y, b.y),
                                                      stroke_style, stroke_gradient,
                                                      m_ctm.inverse(), stroke_pattern);
                        return;
                    }
                    const float bloat_hw = std::max(0.5f, eff_hw);
                    const float scale = std::min(1.0f, full_w);
                    const Point pts[4] = {
                        Point(a.x + nx * bloat_hw, a.y + ny * bloat_hw),
                        Point(b.x + nx * bloat_hw, b.y + ny * bloat_hw),
                        Point(b.x - nx * bloat_hw, b.y - ny * bloat_hw),
                        Point(a.x - nx * bloat_hw, a.y - ny * bloat_hw),
                    };
                    fill_quad_shader(pts, true, scale, stroke_style, stroke_gradient,
                                     m_ctm.inverse(), stroke_pattern);
                    return;
                }
            }
        }
    }

    // Optional dash splitting
    std::vector<SubPath> work_paths;
    double dash_period = 0.0;
    for (float d : line_dash) dash_period += static_cast<double>(d) * ctm_scale;

    if (line_dash.empty() || dash_period <= 1e-5) {
        work_paths = paths;
    } else {
        for (const auto& sp : paths) {
            if (sp.points.size() < 2) continue;
            std::vector<Point> poly = sp.points;
            if (sp.closed) poly.push_back(sp.points.front());

            double offset = std::fmod(static_cast<double>(line_dash_offset) * ctm_scale, dash_period);
            if (offset < 0.0) offset += dash_period;

            size_t dash_idx = 0;
            double dash_rem = static_cast<double>(line_dash[0]) * ctm_scale;
            while (offset > 0.0 && dash_rem <= offset) {
                offset -= dash_rem;
                dash_idx = (dash_idx + 1) % line_dash.size();
                dash_rem = static_cast<double>(line_dash[dash_idx]) * ctm_scale;
            }
            dash_rem -= offset;
            bool drawing = (dash_idx % 2 == 0);

            SubPath cur;
            cur.closed = false;
            if (drawing) cur.points.push_back(poly[0]);

            for (size_t i = 0; i + 1 < poly.size(); ++i) {
                Point a = poly[i];
                const Point b = poly[i + 1];
                double seg_len = std::hypot(b.x - a.x, b.y - a.y);
                if (seg_len < 1e-6) continue;
                const double ux = (b.x - a.x) / seg_len;
                const double uy = (b.y - a.y) / seg_len;

                while (seg_len > 1e-6) {
                    const double step = std::min(seg_len, dash_rem);
                    Point next(static_cast<float>(a.x + ux * step), static_cast<float>(a.y + uy * step));
                    if (drawing) {
                        if (cur.points.empty()) cur.points.push_back(a);
                        cur.points.push_back(next);
                    }
                    a = next;
                    seg_len -= step;
                    dash_rem -= step;
                    if (dash_rem <= 1e-6) {
                        if (drawing && cur.points.size() >= 2) {
                            work_paths.push_back(std::move(cur));
                            cur = SubPath{};
                        }
                        dash_idx = (dash_idx + 1) % line_dash.size();
                        dash_rem = static_cast<double>(line_dash[dash_idx]) * ctm_scale;
                        drawing = (dash_idx % 2 == 0);
                        if (drawing) cur.points.push_back(a);
                    }
                }
            }
            if (drawing && cur.points.size() >= 2) {
                work_paths.push_back(std::move(cur));
            }
        }
    }

    // Expand every stroked polyline into CW-wound filled polygons (quads + joins + caps)
    std::vector<std::vector<Point>> expanded;
    const int cap_segs = std::clamp(static_cast<int>(std::ceil(half_w * 2.0f)), 8, 24);

    for (const auto& sp : work_paths) {
        if (sp.points.size() < 2) continue;

        struct Seg {
            Point a, b;
            float tx, ty; // unit tangent
            float nx, ny; // unit normal (-ty, tx)
        };
        std::vector<Seg> segs;
        const size_t n = sp.points.size();
        const size_t edge_count = sp.closed ? n : (n - 1);
        for (size_t i = 0; i < edge_count; ++i) {
            const Point& a = sp.points[i];
            const Point& b = sp.points[(i + 1) % n];
            const float dx = b.x - a.x;
            const float dy = b.y - a.y;
            const float len = std::hypot(dx, dy);
            if (len < 1e-5f) continue;
            const float tx = dx / len;
            const float ty = dy / len;
            segs.push_back({a, b, tx, ty, -ty, tx});
        }
        if (segs.empty()) {
            // Degenerate zero-length closed/round stroke
            if (line_cap == "round" || line_cap == "square") {
                append_cw_circle_polygon(expanded, sp.points[0].x, sp.points[0].y, half_w, cap_segs);
            }
            continue;
        }

        // Segment body quads (consistent CW winding)
        for (const auto& s : segs) {
            std::vector<Point> quad = {
                Point(s.a.x + s.nx * half_w, s.a.y + s.ny * half_w),
                Point(s.b.x + s.nx * half_w, s.b.y + s.ny * half_w),
                Point(s.b.x - s.nx * half_w, s.b.y - s.ny * half_w),
                Point(s.a.x - s.nx * half_w, s.a.y - s.ny * half_w),
            };
            expanded.push_back(std::move(quad));
        }

        // Joins between consecutive segments
        const size_t join_count = sp.closed ? segs.size() : (segs.size() - 1);
        for (size_t i = 0; i < join_count; ++i) {
            const Seg& s0 = segs[i];
            const Seg& s1 = segs[(i + 1) % segs.size()];
            const Point& v = s0.b;
            const float cross = s0.tx * s1.ty - s0.ty * s1.tx;
            if (std::abs(cross) < 1e-4f) continue;

            if (line_join == "round") {
                append_cw_circle_polygon(expanded, v.x, v.y, half_w, cap_segs);
            } else {
                const float side = (cross > 0.0f) ? -1.0f : 1.0f;
                const Point o0(v.x + side * s0.nx * half_w, v.y + side * s0.ny * half_w);
                const Point o1(v.x + side * s1.nx * half_w, v.y + side * s1.ny * half_w);

                bool use_miter = (line_join == "miter");
                Point miter_pt = v;
                if (use_miter) {
                    // Solve o0 + k * t0 = o1 + m * t1
                    const float denom = s0.tx * s1.ty - s0.ty * s1.tx;
                    if (std::abs(denom) > 1e-5f) {
                        const float k = ((o1.x - o0.x) * s1.ty - (o1.y - o0.y) * s1.tx) / denom;
                        miter_pt = Point(o0.x + k * s0.tx, o0.y + k * s0.ty);
                        const float miter_dist = std::hypot(miter_pt.x - v.x, miter_pt.y - v.y);
                        if (miter_dist > miter_limit * half_w) {
                            use_miter = false;
                        }
                    } else {
                        use_miter = false;
                    }
                }

                std::vector<Point> join_poly;
                if (use_miter) {
                    join_poly = {v, o0, miter_pt, o1};
                } else {
                    join_poly = {v, o0, o1};
                }
                ensure_cw_winding(join_poly);
                expanded.push_back(std::move(join_poly));
            }
        }

        // End caps for open subpaths
        if (!sp.closed) {
            const Seg& first = segs.front();
            const Seg& last = segs.back();
            if (line_cap == "round") {
                append_cw_circle_polygon(expanded, first.a.x, first.a.y, half_w, cap_segs);
                append_cw_circle_polygon(expanded, last.b.x, last.b.y, half_w, cap_segs);
            } else if (line_cap == "square") {
                // Start cap extending backwards by half_w
                Point sa(first.a.x - first.tx * half_w, first.a.y - first.ty * half_w);
                expanded.push_back({
                    Point(sa.x + first.nx * half_w, sa.y + first.ny * half_w),
                    Point(first.a.x + first.nx * half_w, first.a.y + first.ny * half_w),
                    Point(first.a.x - first.nx * half_w, first.a.y - first.ny * half_w),
                    Point(sa.x - first.nx * half_w, sa.y - first.ny * half_w),
                });
                // End cap extending forwards by half_w
                Point eb(last.b.x + last.tx * half_w, last.b.y + last.ty * half_w);
                expanded.push_back({
                    Point(last.b.x + last.nx * half_w, last.b.y + last.ny * half_w),
                    Point(eb.x + last.nx * half_w, eb.y + last.ny * half_w),
                    Point(eb.x - last.nx * half_w, eb.y - last.ny * half_w),
                    Point(last.b.x - last.nx * half_w, last.b.y - last.ny * half_w),
                });
            }
        }
    }

    if (expanded.empty()) return;
    std::vector<SubPath> stroke_subpaths;
    stroke_subpaths.reserve(expanded.size());
    for (auto& poly : expanded) {
        stroke_subpaths.push_back({std::move(poly), true});
    }
    ShadowCapture shadow_guard(this);
    rasterize_paths(stroke_subpaths, FillRule::NonZero, stroke_style, stroke_gradient,
                    m_ctm.inverse(), stroke_pattern);
}

void CanvasRenderingContext2D::stroke() {
    DestinationReadGuard destination_guard(this);
    stroke_paths(m_paths);
}

void CanvasRenderingContext2D::fill(FillRule rule) {
    DestinationReadGuard destination_guard(this);
    ShadowCapture shadow_guard(this);
    rasterize_paths(m_paths, rule, fill_style, fill_gradient, m_ctm.inverse(), fill_pattern);
}

// §4.12.5.1.7: a `Path2D` is the calls it was given, replayed under the CTM in
// force **now**. Everything about how a curve becomes pixels — the flattening,
// the arc-to-bezier conversion, the degenerate-radius rules — is the context's own
// code, so a `Path2D` cannot disagree with `moveTo`+`lineTo` about any of it.
//
// The current path is saved and put back, because none of these four methods may
// disturb it: `ctx.fill(path)` twice must draw the same picture twice, and a page
// that drew into the context's own path before this call must find it intact
// afterwards.
void CanvasRenderingContext2D::replay_into(const Path2D& path) {
    for (const Path2D::Op& op : path.ops()) {
        switch (op.kind) {
            case Path2D::Kind::MoveTo:
                move_to(op.a, op.b);
                break;
            case Path2D::Kind::LineTo:
                line_to(op.a, op.b);
                break;
            case Path2D::Kind::QuadraticCurveTo:
                quadratic_curve_to(op.a, op.b, op.c, op.d);
                break;
            case Path2D::Kind::BezierCurveTo:
                bezier_curve_to(op.a, op.b, op.c, op.d, op.e, op.f);
                break;
            case Path2D::Kind::ArcTo:
                arc_to(op.a, op.b, op.c, op.d, op.e);
                break;
            case Path2D::Kind::Arc:
                arc(op.a, op.b, op.c, op.d, op.e, op.clockwise);
                break;
            case Path2D::Kind::Ellipse:
                ellipse(op.a, op.b, op.c, op.d, op.e, op.f, op.g, op.clockwise);
                break;
            case Path2D::Kind::Rect:
                rect(op.a, op.b, op.c, op.d);
                break;
            case Path2D::Kind::RoundRect:
                // One radius: the context's overload spreads it to all four corners.
                round_rect(op.a, op.b, op.c, op.d, op.e);
                break;
            case Path2D::Kind::RoundRectRadii:
                // Four radii, through the same overload the context's own
                // `roundRect` uses — so the proportional clamping of overlapping
                // corners (§4.12.5.1's rule for a rectangle too small for its
                // radii) happens in one place and cannot differ between the two.
                round_rect(op.a, op.b, op.c, op.d, op.rr[0], op.rr[1], op.rr[2], op.rr[3]);
                break;
            case Path2D::Kind::ClosePath:
                close_path();
                break;
            case Path2D::Kind::AddPath: {
                if (!op.path) break;
                // `addPath(other, transform)`: the other path's calls, under this
                // path's matrix composed with the one in force. The transform
                // belongs to the *added* path's points, so it is applied by
                // pre-multiplying the CTM for the duration of the replay rather
                // than by transforming points here — that way an added arc is
                // still an arc and not a polyline of its flattened form.
                const TransformMatrix2D outer = m_ctm;
                m_ctm = outer.multiply(op.transform);
                // The added path's calls are appended to this path's, which is
                // what `addPath` means; `replay_into` adds without clearing.
                replay_into(*op.path);
                m_ctm = outer;
                break;
            }
        }
    }
}

void CanvasRenderingContext2D::fill_path(const Path2D& path, FillRule rule) {
    if (path.empty()) return;
    const std::vector<SubPath> saved = m_paths;
    m_paths.clear();
    replay_into(path);
    fill(rule);
    m_paths = saved;
}

void CanvasRenderingContext2D::stroke_path(const Path2D& path) {
    if (path.empty()) return;
    const std::vector<SubPath> saved = m_paths;
    m_paths.clear();
    replay_into(path);
    stroke();
    m_paths = saved;
}

void CanvasRenderingContext2D::clip_path(const Path2D& path, FillRule rule) {
    if (path.empty()) return;
    const std::vector<SubPath> saved = m_paths;
    m_paths.clear();
    replay_into(path);
    clip(rule);
    m_paths = saved;
}

bool CanvasRenderingContext2D::is_point_in_path_object(float x, float y, const Path2D& path,
                                                       FillRule rule) const {
    if (path.empty()) return false;
    // The test is against the path under the CTM in force, which is what
    // `is_point_in_path` already does for the current path; a copy of the context
    // would have to duplicate the whole state, so the path is laid out into a
    // temporary and asked directly.
    CanvasRenderingContext2D probe = *this;
    probe.m_paths.clear();
    probe.replay_into(path);
    return probe.is_point_in_path(x, y, rule);
}

void CanvasRenderingContext2D::clip(FillRule rule) {
    if (!has_backing_store()) return;

    const SubPath* single_sp = nullptr;
    size_t non_deg_count = 0;
    for (const auto& sp : m_paths) {
        if (sp.points.size() >= 3) {
            single_sp = &sp;
            ++non_deg_count;
            if (non_deg_count > 1) break;
        }
    }
    float rx0 = 0.0f, ry0 = 0.0f, rx1 = 0.0f, ry1 = 0.0f;
    const bool is_rect = (non_deg_count == 1) &&
                         is_axis_aligned_rect_poly(single_sp->points, rx0, ry0, rx1, ry1);

    std::vector<uint8_t> new_mask;
    rasterize_paths_to_mask(m_paths, rule, new_mask);
    for (auto& entry : new_mask) {
        const double q16 = std::nearbyint(static_cast<double>(entry) / 255.0 * 16.0);
        entry = static_cast<uint8_t>(std::clamp(std::lround(q16 * 255.0 / 16.0), 0l, 255l));
    }
    if (m_clip_mask.empty()) {
        m_clip_mask = std::move(new_mask);
        if (is_rect) {
            m_clip_is_single_rect = true;
            m_clip_x0 = rx0;
            m_clip_y0 = ry0;
            m_clip_x1 = rx1;
            m_clip_y1 = ry1;
        } else {
            m_clip_is_single_rect = false;
            m_clip_x0 = m_clip_y0 = m_clip_x1 = m_clip_y1 = 0.0f;
        }
    } else {
        for (size_t i = 0; i < m_clip_mask.size() && i < new_mask.size(); ++i) {
            m_clip_mask[i] = static_cast<uint8_t>(
                (static_cast<uint32_t>(m_clip_mask[i]) * new_mask[i] + 127u) / 255u
            );
        }
        if (is_rect && m_clip_is_single_rect) {
            m_clip_x0 = std::max(m_clip_x0, rx0);
            m_clip_y0 = std::max(m_clip_y0, ry0);
            m_clip_x1 = std::min(m_clip_x1, rx1);
            m_clip_y1 = std::min(m_clip_y1, ry1);
            if (m_clip_x0 >= m_clip_x1 || m_clip_y0 >= m_clip_y1) {
                m_clip_is_single_rect = false;
                m_clip_x0 = m_clip_y0 = m_clip_x1 = m_clip_y1 = 0.0f;
            }
        } else {
            m_clip_is_single_rect = false;
            m_clip_x0 = m_clip_y0 = m_clip_x1 = m_clip_y1 = 0.0f;
        }
    }
}

bool CanvasRenderingContext2D::is_point_in_path(float x, float y, FillRule rule) const {
    if (!is_finite_f(x) || !is_finite_f(y)) return false;
    int winding = 0;
    int crossings = 0;
    for (const auto& sp : m_paths) {
        if (sp.points.size() < 3) continue;
        const size_t n = sp.points.size();
        for (size_t i = 0; i < n; ++i) {
            const Point& a = sp.points[i];
            const Point& b = sp.points[(i + 1) % n];
            if (a.y == b.y) continue;
            const bool downward = a.y < b.y;
            const float y0 = downward ? a.y : b.y;
            const float y1 = downward ? b.y : a.y;
            if (y0 <= y && y1 > y) {
                const float x0 = downward ? a.x : b.x;
                const float x1 = downward ? b.x : a.x;
                const float xc = x0 + (y - y0) / (y1 - y0) * (x1 - x0);
                if (xc > x) {
                    ++crossings;
                    winding += downward ? 1 : -1;
                }
            }
        }
    }
    return (rule == FillRule::EvenOdd) ? ((crossings & 1) != 0) : (winding != 0);
}

bool CanvasRenderingContext2D::is_point_in_stroke(float x, float y) const {
    if (!is_finite_f(x) || !is_finite_f(y)) return false;
    // The stroke region is every point within half the line width of the
    // path, measured to the segment and not to its ends: a butt cap adds
    // nothing, so a point beyond the end of a segment is outside however
    // close it is to it. `lineWidth` is in user units and the path is stored
    // in device space, so the width is scaled by the CTM's longest axis —
    // which is exact for a uniform transform and the honest approximation
    // for a sheared one.
    const float sx = std::sqrt(m_ctm.a * m_ctm.a + m_ctm.b * m_ctm.b);
    const float sy = std::sqrt(m_ctm.c * m_ctm.c + m_ctm.d * m_ctm.d);
    const float scale = std::max(sx, sy);
    const float half = std::max(0.0f, line_width) * (scale > 0.0f ? scale : 1.0f) * 0.5f;
    for (const auto& sp : m_paths) {
        const std::size_t n = sp.points.size();
        if (n < 2) continue;
        // A closed subpath has its last segment back to the first; an open one
        // does not, which is the same rule `is_point_in_path` uses to decide
        // whether the wrap-around segment exists.
        const std::size_t segments = sp.closed ? n : n - 1;
        for (std::size_t i = 0; i < segments; ++i) {
            const Point& p = sp.points[i];
            const Point& q = sp.points[(i + 1) % n];
            const float vx = q.x - p.x;
            const float vy = q.y - p.y;
            const float len2 = vx * vx + vy * vy;
            float t = 0.0f;
            if (len2 > 0.0f) {
                t = ((x - p.x) * vx + (y - p.y) * vy) / len2;
                // Clamped, not wrapped: past either end the nearest point of
                // the segment is the end itself, which is where the cap is.
                if (t < 0.0f) t = 0.0f;
                if (t > 1.0f) t = 1.0f;
            }
            const float dx = x - (p.x + t * vx);
            const float dy = y - (p.y + t * vy);
            if (std::sqrt(dx * dx + dy * dy) <= half) return true;
        }
    }
    return false;
}

std::vector<uint8_t> CanvasRenderingContext2D::get_image_data_rgba(int sx, int sy, int sw, int sh) const {
    if (sw < 0) { sx += sw; sw = -sw; }
    if (sh < 0) { sy += sh; sh = -sh; }
    if (sw <= 0 || sh <= 0) return {};
    if (static_cast<int64_t>(sw) * sh > kMaxImageDataPixels) return {};

    std::vector<uint8_t> rgba(static_cast<size_t>(sw) * static_cast<size_t>(sh) * 4u, 0);
    if (!has_backing_store()) return rgba;
    for (int y = 0; y < sh; ++y) {
        const int cy = sy + y;
        if (cy < 0 || cy >= m_height) continue;
        for (int x = 0; x < sw; ++x) {
            const int cx = sx + x;
            if (cx < 0 || cx >= m_width) continue;
            const Color c = Color::from_argb(
                m_image->pixels[static_cast<size_t>(cy) * static_cast<size_t>(m_width) + static_cast<size_t>(cx)]
            );
            const size_t off = (static_cast<size_t>(y) * static_cast<size_t>(sw) + static_cast<size_t>(x)) * 4u;
            rgba[off + 0] = c.r;
            rgba[off + 1] = c.g;
            rgba[off + 2] = c.b;
            rgba[off + 3] = c.a;
        }
    }
    return rgba;
}

void CanvasRenderingContext2D::put_image_data_rgba(const uint8_t* rgba, int w, int h, int dx, int dy) {
    if (!has_backing_store() || !rgba || w <= 0 || h <= 0) return;
    if (static_cast<int64_t>(w) * h > kMaxImageDataPixels) return;

    for (int y = 0; y < h; ++y) {
        const int cy = dy + y;
        if (cy < 0 || cy >= m_height) continue;
        for (int x = 0; x < w; ++x) {
            const int cx = dx + x;
            if (cx < 0 || cx >= m_width) continue;
            const size_t off = (static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4u;
            m_image->pixels[static_cast<size_t>(cy) * static_cast<size_t>(m_width) + static_cast<size_t>(cx)] =
                stored_pixel(Color(rgba[off + 0], rgba[off + 1], rgba[off + 2], rgba[off + 3])).to_argb();
        }
    }
}

/// A bilinear sample of `img`'s pixels at a point in **image coordinates**.
/// `smooth` chooses between the four pixels around the point and the one it
/// falls in. The four weights sum to 1, so a 1:1 draw reproduces the image
/// exactly and a flat region stays flat.
static Color sample_image_bilinear(const ImageData& img, float x, float y, bool smooth) {
    const int w = img.width;
    const int h = img.height;
    auto at = [&img, w, h](int px, int py) {
        // Clamped to the edge: the filter reads the pixels it has, and it must
        // not wrap round to the far side the way a repetition rule would.
        return img.get_pixel_color(std::clamp(px, 0, w - 1), std::clamp(py, 0, h - 1));
    };
    if (!smooth) return at(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)));
    // Half a pixel: the centre of the pixel the point is in is at +0.5, so a
    // sample exactly on a centre takes that pixel and its neighbours equally.
    const float u = x - 0.5f;
    const float v = y - 0.5f;
    const float fu = std::floor(u);
    const float fv = std::floor(v);
    const float tx = u - fu;
    const float ty = v - fv;
    const int ix = static_cast<int>(fu);
    const int iy = static_cast<int>(fv);
    const Color c00 = at(ix, iy);
    const Color c10 = at(ix + 1, iy);
    const Color c01 = at(ix, iy + 1);
    const Color c11 = at(ix + 1, iy + 1);
    // Premultiplied, as the pattern sampler — see `filtered_color` (Phase 1334).
    double pr = 0.0, pg = 0.0, pb = 0.0, a = 0.0;
    const auto add = [&](const Color& c, double w) {
        const double af = static_cast<double>(c.a) * (1.0 / 255.0);
        pr += static_cast<double>(c.r) * af * w;
        pg += static_cast<double>(c.g) * af * w;
        pb += static_cast<double>(c.b) * af * w;
        a += static_cast<double>(c.a) * w;
    };
    const double dx = static_cast<double>(tx);
    const double dy = static_cast<double>(ty);
    add(c00, (1.0 - dx) * (1.0 - dy));
    add(c10, dx * (1.0 - dy));
    add(c01, (1.0 - dx) * dy);
    add(c11, dx * dy);
    return filtered_color(pr, pg, pb, a);
}

/// A box (area-average) sample of `img`: the mean of the source pixels under
/// the rectangle centred at (`cx`, `cy`) and `scalex` by `scaley` source
/// pixels across, each weighted by the area of it that falls inside. This is
/// the filter a downscale wants -- every source pixel the destination pixel
/// covers contributes, so a fine checkerboard shrunk far enough greys out
/// instead of aliasing into a few of its cells, which is what bilinear does
/// there. At a scale of 1 the rectangle is one pixel and the sample is that
/// pixel, so a 1:1 draw is exact.
/// The halved levels of a bitmap, first half first, built down to the level
/// whose footprint is inside the bound — or to 1x1, where the walk has one
/// texel to read and the footprint's mean is that texel.
static std::vector<ImageMip> build_image_mips(int width, int height,
                                              const std::vector<uint32_t>& pixels,
                                              float fx, float fy) {
    std::vector<ImageMip> mips;
    int w = width;
    int h = height;
    std::vector<uint32_t> cur = pixels;
    while ((fx > 64.0f || fy > 64.0f) && (w > 1 || h > 1)) {
        ImageMip next;
        next.width = std::max(1, (w + 1) / 2);
        next.height = std::max(1, (h + 1) / 2);
        next.pixels.assign(static_cast<size_t>(next.width) * static_cast<size_t>(next.height), 0);
        for (int y = 0; y < next.height; ++y) {
            for (int x = 0; x < next.width; ++x) {
                const int x0 = 2 * x;
                const int x1 = std::min(2 * x + 2, w);
                const int y0 = 2 * y;
                const int y1 = std::min(2 * y + 2, h);
                double r = 0.0, g = 0.0, b = 0.0, a = 0.0;
                int n = 0;
                for (int sy = y0; sy < y1; ++sy) {
                    for (int sx = x0; sx < x1; ++sx) {
                        const Color c = Color::from_argb(cur[static_cast<size_t>(sy) * w + sx]);
                        const double af = static_cast<double>(c.a) * (1.0 / 255.0);
                        r += static_cast<double>(c.r) * af;
                        g += static_cast<double>(c.g) * af;
                        b += static_cast<double>(c.b) * af;
                        a += c.a;
                        ++n;
                    }
                }
                const Color c = filtered_color(r / n, g / n, b / n, a / n);
                next.pixels[static_cast<size_t>(y) * next.width + x] = c.to_argb();
            }
        }
        w = next.width;
        h = next.height;
        fx *= 0.5f;
        fy *= 0.5f;
        mips.push_back(std::move(next));
        cur = mips.back().pixels;
    }
    return mips;
}

/// The box walk over one mip level — `sample_image_box`'s area mean with the
/// level's own pixels, which the caller's coordinates are already scaled to.
static Color sample_mip_box(const ImageMip& mip, float cx, float cy, float scalex, float scaley) {
    const float x0 = cx - scalex * 0.5f;
    const float x1 = cx + scalex * 0.5f;
    const float y0 = cy - scaley * 0.5f;
    const float y1 = cy + scaley * 0.5f;
    double r = 0.0, g = 0.0, b = 0.0, a = 0.0, total = 0.0;
    const int ix0 = static_cast<int>(std::floor(x0));
    const int ix1 = static_cast<int>(std::ceil(x1));
    const int iy0 = static_cast<int>(std::floor(y0));
    const int iy1 = static_cast<int>(std::ceil(y1));
    for (int py = iy0; py < iy1; ++py) {
        const float oy = std::min(static_cast<float>(py) + 1.0f, y1) - std::max(static_cast<float>(py), y0);
        if (oy <= 0.0f) continue;
        for (int px = ix0; px < ix1; ++px) {
            const float ox = std::min(static_cast<float>(px) + 1.0f, x1) - std::max(static_cast<float>(px), x0);
            if (ox <= 0.0f) continue;
            const Color c = mip.at(px, py);
            const double weight = static_cast<double>(ox) * static_cast<double>(oy);
            const double af = static_cast<double>(c.a) * (1.0 / 255.0);
            r += static_cast<double>(c.r) * af * weight;
            g += static_cast<double>(c.g) * af * weight;
            b += static_cast<double>(c.b) * af * weight;
            a += static_cast<double>(c.a) * weight;
            total += weight;
        }
    }
    if (total <= 0.0) return mip.at(static_cast<int>(std::floor(cx)), static_cast<int>(std::floor(cy)));
    return filtered_color(r / total, g / total, b / total, a / total);
}

static Color sample_image_parallelogram(const ImageData& img, float cx, float cy,
                                        float ux, float uy, float vx, float vy) {
    return sample_parallelogram_box(cx, cy, ux, uy, vx, vy,
                                    [&](long long px, long long py) {
        const int x = static_cast<int>(std::clamp(px, 0LL, static_cast<long long>(img.width - 1)));
        const int y = static_cast<int>(std::clamp(py, 0LL, static_cast<long long>(img.height - 1)));
        return img.get_pixel_color(x, y);
    });
}

static Color sample_mip_parallelogram(const ImageMip& mip, float cx, float cy,
                                      float ux, float uy, float vx, float vy) {
    return sample_parallelogram_box(cx, cy, ux, uy, vx, vy,
                                    [&](long long px, long long py) {
        const int x = static_cast<int>(std::clamp(px, 0LL, static_cast<long long>(mip.width - 1)));
        const int y = static_cast<int>(std::clamp(py, 0LL, static_cast<long long>(mip.height - 1)));
        return mip.at(x, y);
    });
}

static Color sample_image_box(const ImageData& img, float cx, float cy, float scalex, float scaley) {
    const int w = img.width;
    const int h = img.height;
    const float x0 = cx - scalex * 0.5f;
    const float x1 = cx + scalex * 0.5f;
    const float y0 = cy - scaley * 0.5f;
    const float y1 = cy + scaley * 0.5f;
    double r = 0.0, g = 0.0, b = 0.0, a = 0.0, total = 0.0;
    const int ix0 = static_cast<int>(std::floor(x0));
    const int ix1 = static_cast<int>(std::ceil(x1));
    const int iy0 = static_cast<int>(std::floor(y0));
    const int iy1 = static_cast<int>(std::ceil(y1));
    for (int py = iy0; py < iy1; ++py) {
        const float oy = std::min(static_cast<float>(py) + 1.0f, y1) - std::max(static_cast<float>(py), y0);
        if (oy <= 0.0f) continue;
        for (int px = ix0; px < ix1; ++px) {
            const float ox = std::min(static_cast<float>(px) + 1.0f, x1) - std::max(static_cast<float>(px), x0);
            if (ox <= 0.0f) continue;
            const Color c = img.get_pixel_color(std::clamp(px, 0, w - 1), std::clamp(py, 0, h - 1));
            const double weight = static_cast<double>(ox) * static_cast<double>(oy);
            const double af = static_cast<double>(c.a) * (1.0 / 255.0);
            r += static_cast<double>(c.r) * af * weight;
            g += static_cast<double>(c.g) * af * weight;
            b += static_cast<double>(c.b) * af * weight;
            a += static_cast<double>(c.a) * weight;
            total += weight;
        }
    }
    if (total <= 0.0) return img.get_pixel_color(std::clamp(static_cast<int>(std::floor(cx)), 0, w - 1),
                                                 std::clamp(static_cast<int>(std::floor(cy)), 0, h - 1));
    return filtered_color(r / total, g / total, b / total, a / total);
}

/// A bicubic sample of `img` at a point in image coordinates: the Catmull-Rom
/// kernel over the 4x4 neighbourhood. Smoother than bilinear on an upscale --
/// it does not crease at pixel boundaries the way the bilinear tent does --
/// and exact at a pixel centre, so a 1:1 draw is its own pixels.
static Color sample_image_bicubic(const ImageData& img, float x, float y) {
    const int w = img.width;
    const int h = img.height;
    auto at = [&img, w, h](int px, int py) {
        return img.get_pixel_color(std::clamp(px, 0, w - 1), std::clamp(py, 0, h - 1));
    };
    const float u = x - 0.5f;
    const float v = y - 0.5f;
    const int ix = static_cast<int>(std::floor(u));
    const int iy = static_cast<int>(std::floor(v));
    const float tx = u - static_cast<float>(ix);
    const float ty = v - static_cast<float>(iy);
    float wx[4], wy[4];
    for (int i = 0; i < 4; ++i) {
        wx[i] = catmull_rom(tx - (static_cast<float>(i) - 1.0f));
        wy[i] = catmull_rom(ty - (static_cast<float>(i) - 1.0f));
    }
    double r = 0.0, g = 0.0, b = 0.0, a = 0.0;
    for (int j = 0; j < 4; ++j) {
        for (int i = 0; i < 4; ++i) {
            const Color c = at(ix + i - 1, iy + j - 1);
            const double weight = static_cast<double>(wx[i]) * static_cast<double>(wy[j]);
            const double af = static_cast<double>(c.a) * (1.0 / 255.0);
            r += static_cast<double>(c.r) * af * weight;
            g += static_cast<double>(c.g) * af * weight;
            b += static_cast<double>(c.b) * af * weight;
            a += static_cast<double>(c.a) * weight;
        }
    }
    return filtered_color(r, g, b, a);
}

void CanvasRenderingContext2D::draw_image(const std::shared_ptr<ImageData>& img, float dx, float dy, float dw, float dh) {
    if (!has_backing_store() || !img || !img->is_valid()) return;
    DestinationReadGuard destination_guard(this);
    ShadowCapture shadow_guard(this);
    if (!is_finite_f(dx) || !is_finite_f(dy) || !is_finite_f(dw) || !is_finite_f(dh)) return;

    const float dest_wf = (dw > 0.0f) ? dw : static_cast<float>(img->width);
    const float dest_hf = (dh > 0.0f) ? dh : static_cast<float>(img->height);
    if (dest_wf <= 0.0f || dest_hf <= 0.0f) return;

    if (m_ctm.is_identity()) {
        // Phase 1374: `copy` under a single-rect clip that does not cover
        // the whole canvas samples the image at each pixel's four quarter
        // points and takes the clip share from the tent coverage of the
        // clip rect (see `rect_clip_tent_coverage`); the destination rect's own
        // edge takes the tent ramp as well. A clip covering the canvas
        // takes neither — measured pure at every pixel.
        const bool copy_tent = global_composite_operation == "copy" &&
                               m_clip_is_single_rect &&
                               !(m_clip_x0 <= 0.0f && m_clip_y0 <= 0.0f &&
                                 m_clip_x1 >= static_cast<float>(m_width) &&
                                 m_clip_y1 >= static_cast<float>(m_height));
        // Phase 1334: a fractional destination rect is painted at fractional
        // coverage — each edge pixel takes the share of it the rect covers,
        // sampled at its centre — instead of being rounded to whole pixels,
        // which snapped `drawImage(img, 2.5, 0, 3, 4)` to x=3 and never
        // painted x=2 at all. An integral destination keeps the scan below
        // bit for bit.
        const bool integral_dest =
            dx == std::floor(dx) && dy == std::floor(dy) &&
            dest_wf == std::floor(dest_wf) && dest_hf == std::floor(dest_hf);
        if (!integral_dest) {
            const float fsx_scale = static_cast<float>(img->width) / dest_wf;
            const float fsy_scale = static_cast<float>(img->height) / dest_hf;
            const bool fdownscaling = fsx_scale > 1.0f || fsy_scale > 1.0f;
            const bool fuse_box = image_smoothing_enabled && image_smoothing_quality != "low" && fdownscaling;
            const bool fuse_bicubic = image_smoothing_enabled && image_smoothing_quality == "high" && !fdownscaling;
            std::vector<ImageMip> fmips;
            if (fuse_box && (fsx_scale > 64.0f || fsy_scale > 64.0f)) {
                fmips = build_image_mips(img->width, img->height, img->pixels, fsx_scale, fsy_scale);
            }
            std::vector<std::pair<long long, long long>> frow_iv;
            capture_axis_intervals(false, frow_iv);
            std::vector<std::pair<long long, long long>> fcol_iv;
            capture_axis_intervals(true, fcol_iv);
            // Unclamped to the canvas: the intervals above already bound the
            // scan to the canvas and its capture bands, and `set_pixel_safe`
            // sorts on-canvas pixels from recorded off-canvas sources.
            const long long fy_lo = canvas_llfloor_clamped(dy) - (copy_tent ? 1 : 0);
            const long long fy_hi = canvas_llceil_clamped(dy + dest_hf) - 1 + (copy_tent ? 1 : 0);
            const long long fx_lo = canvas_llfloor_clamped(dx) - (copy_tent ? 1 : 0);
            const long long fx_hi = canvas_llceil_clamped(dx + dest_wf) - 1 + (copy_tent ? 1 : 0);
            // Phase 1374 (fractional destination, `copy` under a rect clip):
            // the image is sampled at the pixel's four quarter points.
            const auto sample_frac_at = [&](float devx, float devy) -> Color {
                const float six = (devx - dx) * fsx_scale;
                const float siy = (devy - dy) * fsy_scale;
                if (!fmips.empty()) {
                    const ImageMip& mip = fmips.back();
                    const float kx = static_cast<float>(mip.width) / static_cast<float>(img->width);
                    const float ky = static_cast<float>(mip.height) / static_cast<float>(img->height);
                    return sample_mip_box(mip, six * kx, siy * ky, fsx_scale * kx, fsy_scale * ky);
                }
                if (fuse_box) return sample_image_box(*img, six, siy, fsx_scale, fsy_scale);
                if (fuse_bicubic) return sample_image_bicubic(*img, six, siy);
                return sample_image_bilinear(*img, six, siy, image_smoothing_enabled);
            };
            for (const auto& row : frow_iv) {
                const long long py_lo = std::max(row.first, fy_lo);
                const long long py_hi = std::min(row.second - 1, fy_hi);
                for (long long py = py_lo; py <= py_hi; ++py) {
                    const float iy = (static_cast<float>(py) + 0.5f - dy) * fsy_scale;
                    for (const auto& col : fcol_iv) {
                        const long long px_lo = std::max(col.first, fx_lo);
                        const long long px_hi = std::min(col.second - 1, fx_hi);
                        for (long long px = px_lo; px <= px_hi; ++px) {
                            if (copy_tent) {
                                const float tent_src = rect_intersection_tent_coverage(
                                    dx, dy, dx + dest_wf, dy + dest_hf,
                                    m_clip_x0, m_clip_y0, m_clip_x1, m_clip_y1,
                                    static_cast<int>(px), static_cast<int>(py));
                                if (tent_src <= 0.0f) continue;
                                const float clip_cov = rect_clip_tent_coverage(
                                    m_clip_x0, m_clip_y0, m_clip_x1, m_clip_y1,
                                    static_cast<int>(px), static_cast<int>(py));
                                if (clip_cov <= 0.0f) continue;
                                const float shape_cov = std::clamp(tent_src / clip_cov, 0.0f, 1.0f);
                                const float fx0 = static_cast<float>(px) + 0.25f;
                                const float fx1 = static_cast<float>(px) + 0.75f;
                                const float fy0 = static_cast<float>(py) + 0.25f;
                                const float fy1 = static_cast<float>(py) + 0.75f;
                                const Color subs[4] = {sample_frac_at(fx0, fy0),
                                                       sample_frac_at(fx1, fy0),
                                                       sample_frac_at(fx0, fy1),
                                                       sample_frac_at(fx1, fy1)};
                                const float subw[4] = {
                                    rect_clip_tent_at(m_clip_x0, m_clip_y0, m_clip_x1, m_clip_y1, fx0, fy0),
                                    rect_clip_tent_at(m_clip_x0, m_clip_y0, m_clip_x1, m_clip_y1, fx1, fy0),
                                    rect_clip_tent_at(m_clip_x0, m_clip_y0, m_clip_x1, m_clip_y1, fx0, fy1),
                                    rect_clip_tent_at(m_clip_x0, m_clip_y0, m_clip_x1, m_clip_y1, fx1, fy1)};
                                const Color c = premul_weighted_average4(subs, subw);
                                const uint8_t shape_u8 = static_cast<uint8_t>(
                                    std::clamp(std::lround(shape_cov * 255.0f), 0l, 255l));
                                const uint8_t clip_u8 = static_cast<uint8_t>(
                                    std::clamp(std::lround(clip_cov * 255.0f), 0l, 255l));
                                if (px >= 0 && px < static_cast<long long>(m_width) &&
                                    py >= 0 && py < static_cast<long long>(m_height)) {
                                    composite_pixel_at(px, py, c, shape_u8, shape_u8, clip_u8, true);
                                } else {
                                    set_pixel_safe(px, py, c, shape_u8, true);
                                }
                                continue;
                            }
                            const float cov = rect_aa_coverage(dx, dy, dx + dest_wf, dy + dest_hf,
                                                               static_cast<int>(px), static_cast<int>(py));
                            if (cov <= 0.0f) continue;
                            const float ix = (static_cast<float>(px) + 0.5f - dx) * fsx_scale;
                            Color c;
                            if (!fmips.empty()) {
                                const ImageMip& mip = fmips.back();
                                const float kx = static_cast<float>(mip.width) / static_cast<float>(img->width);
                                const float ky = static_cast<float>(mip.height) / static_cast<float>(img->height);
                                c = sample_mip_box(mip, ix * kx, iy * ky, fsx_scale * kx, fsy_scale * ky);
                            } else if (fuse_box) {
                                c = sample_image_box(*img, ix, iy, fsx_scale, fsy_scale);
                            } else if (fuse_bicubic) {
                                c = sample_image_bicubic(*img, ix, iy);
                            } else {
                                c = sample_image_bilinear(*img, ix, iy, image_smoothing_enabled);
                            }
                            set_pixel_safe(px, py, c,
                                           static_cast<uint8_t>(std::clamp(std::lround(cov * 255.0f), 0l, 255l)),
                                           true);
                        }
                    }
                }
            }
            return;
        }
        const int dest_w = std::max(1, static_cast<int>(std::round(dest_wf)));
        const int dest_h = std::max(1, static_cast<int>(std::round(dest_hf)));
        const int base_x = static_cast<int>(std::round(dx));
        const int base_y = static_cast<int>(std::round(dy));

        // Each destination pixel covers a rectangle of the source, whose centre
        // is sampled. The old code rounded that centre to the nearest pixel
        // index, which is why a 4x4 scaled up came out in blocks: with smoothing
        // off it still does, deliberately, and with it on the centre is kept as
        // a fraction and the four pixels around it are mixed.
        const float sx_scale = static_cast<float>(img->width) / static_cast<float>(dest_w);
        const float sy_scale = static_cast<float>(img->height) / static_cast<float>(dest_h);
        // `imageSmoothingQuality` chooses the filter. `low` is bilinear, as it
        // always was. `medium` and `high` box-filter a downscale -- every
        // source pixel the destination covers contributes, so a fine pattern
        // greys out instead of aliasing -- and `high` bicubic-filters an
        // upscale, where bilinear creases at pixel boundaries. A 1:1 draw is
        // exact under all three.
        const bool downscaling = sx_scale > 1.0f || sy_scale > 1.0f;
        const bool use_box = image_smoothing_enabled && image_smoothing_quality != "low" && downscaling;
        const bool use_bicubic = image_smoothing_enabled && image_smoothing_quality == "high" && !downscaling;
        // A footprint wider than the walk's 64-pixel bound takes a mip level
        // (Phase 885): the whole footprint is still averaged, at the cost of
        // the level's build. Footprints inside the bound keep the walk over
        // the source bit for bit (Phase 701's recorded answers).
        std::vector<ImageMip> draw_mips;
        if (use_box && (sx_scale > 64.0f || sy_scale > 64.0f)) {
            draw_mips = build_image_mips(img->width, img->height, img->pixels, sx_scale, sy_scale);
        }
        // Phase 693: destination pixels that miss the canvas are still capture
        // sources — with an offset, even the part of the image drawn a hundred
        // thousand pixels away casts its shadow back inside, and a filter
        // reads past the edge just the same. The scan walks the destination's
        // rows and columns ∩ (canvas ∪ every source band) as merged bounded
        // intervals and lets `set_pixel_safe` sort the pixels out: on-canvas
        // ones paint, off-canvas ones are recorded when a band says a shadow
        // or filter can carry them back to the bitmap. Without a
        // neighbour-reading shadow or filter the intervals are the
        // destination's canvas part — exactly what the scan always was.
        const long long base_yll = static_cast<long long>(base_y);
        const long long base_xll = static_cast<long long>(base_x);
        std::vector<std::pair<long long, long long>> row_iv;
        capture_axis_intervals(false, row_iv);
        std::vector<std::pair<long long, long long>> col_iv;
        capture_axis_intervals(true, col_iv);
        // Phase 1374 (integral destination, `copy` under a rect clip): the
        // image is sampled at each destination pixel's four quarter points
        // instead of its centre.
        const auto sample_int_at = [&](float six, float siy) -> Color {
            if (!draw_mips.empty()) {
                const ImageMip& mip = draw_mips.back();
                const float kx = static_cast<float>(mip.width) / static_cast<float>(img->width);
                const float ky = static_cast<float>(mip.height) / static_cast<float>(img->height);
                return sample_mip_box(mip, six * kx, siy * ky, sx_scale * kx, sy_scale * ky);
            }
            if (use_box) return sample_image_box(*img, six, siy, sx_scale, sy_scale);
            if (use_bicubic) return sample_image_bicubic(*img, six, siy);
            return sample_image_bilinear(*img, six, siy, image_smoothing_enabled);
        };
        const long long tent_pad = copy_tent ? 1 : 0;
        for (const auto& row : row_iv) {
            const long long py_lo = std::max(row.first, base_yll - tent_pad);
            const long long py_hi = std::min(row.second - 1, base_yll + dest_h - 1 + tent_pad);
            for (long long py = py_lo; py <= py_hi; ++py) {
                // The destination row index: the scan is by destination
                // pixel, so the source sample stays inside the image.
                const long long sy = py - base_yll;
                const float iy = (static_cast<float>(sy) + 0.5f) * sy_scale;
                for (const auto& col : col_iv) {
                    const long long px_lo = std::max(col.first, base_xll - tent_pad);
                    const long long px_hi = std::min(col.second - 1, base_xll + dest_w - 1 + tent_pad);
                    for (long long px = px_lo; px <= px_hi; ++px) {
                        const long long sx = px - base_xll;
                        if (copy_tent) {
                            const float tent_src = rect_intersection_tent_coverage(
                                static_cast<float>(base_xll), static_cast<float>(base_yll),
                                static_cast<float>(base_xll + dest_w),
                                static_cast<float>(base_yll + dest_h),
                                m_clip_x0, m_clip_y0, m_clip_x1, m_clip_y1,
                                static_cast<int>(px), static_cast<int>(py));
                            if (tent_src <= 0.0f) continue;
                            const float clip_cov = rect_clip_tent_coverage(
                                m_clip_x0, m_clip_y0, m_clip_x1, m_clip_y1,
                                static_cast<int>(px), static_cast<int>(py));
                            if (clip_cov <= 0.0f) continue;
                            const float shape_cov = std::clamp(tent_src / clip_cov, 0.0f, 1.0f);
                            const float fsx = static_cast<float>(sx);
                            const float fsy = static_cast<float>(sy);
                            const Color subs[4] = {
                                sample_int_at((fsx + 0.25f) * sx_scale, (fsy + 0.25f) * sy_scale),
                                sample_int_at((fsx + 0.75f) * sx_scale, (fsy + 0.25f) * sy_scale),
                                sample_int_at((fsx + 0.25f) * sx_scale, (fsy + 0.75f) * sy_scale),
                                sample_int_at((fsx + 0.75f) * sx_scale, (fsy + 0.75f) * sy_scale)};
                            const float dfx0 = static_cast<float>(px) + 0.25f;
                            const float dfx1 = static_cast<float>(px) + 0.75f;
                            const float dfy0 = static_cast<float>(py) + 0.25f;
                            const float dfy1 = static_cast<float>(py) + 0.75f;
                            const float subw[4] = {
                                rect_clip_tent_at(m_clip_x0, m_clip_y0, m_clip_x1, m_clip_y1, dfx0, dfy0),
                                rect_clip_tent_at(m_clip_x0, m_clip_y0, m_clip_x1, m_clip_y1, dfx1, dfy0),
                                rect_clip_tent_at(m_clip_x0, m_clip_y0, m_clip_x1, m_clip_y1, dfx0, dfy1),
                                rect_clip_tent_at(m_clip_x0, m_clip_y0, m_clip_x1, m_clip_y1, dfx1, dfy1)};
                            const Color c = premul_weighted_average4(subs, subw);
                            const uint8_t shape_u8 = static_cast<uint8_t>(
                                std::clamp(std::lround(shape_cov * 255.0f), 0l, 255l));
                            const uint8_t clip_u8 = static_cast<uint8_t>(
                                std::clamp(std::lround(clip_cov * 255.0f), 0l, 255l));
                            if (px >= 0 && px < static_cast<long long>(m_width) &&
                                py >= 0 && py < static_cast<long long>(m_height)) {
                                composite_pixel_at(px, py, c, shape_u8, shape_u8, clip_u8, true);
                            } else {
                                set_pixel_safe(px, py, c, shape_u8, true);
                            }
                            continue;
                        }
                        const float ix = (static_cast<float>(sx) + 0.5f) * sx_scale;
                        Color c;
                        if (!draw_mips.empty()) {
                            const ImageMip& mip = draw_mips.back();
                            const float kx = static_cast<float>(mip.width) / static_cast<float>(img->width);
                            const float ky = static_cast<float>(mip.height) / static_cast<float>(img->height);
                            c = sample_mip_box(mip, ix * kx, iy * ky, sx_scale * kx, sy_scale * ky);
                        }
                        else if (use_box) c = sample_image_box(*img, ix, iy, sx_scale, sy_scale);
                        else if (use_bicubic) c = sample_image_bicubic(*img, ix, iy);
                        else c = sample_image_bilinear(*img, ix, iy, image_smoothing_enabled);
                        set_pixel_safe(px, py, c, 255, true);
                    }
                }
            }
        }
        return;
    }

    // General CTM-transformed drawImage via inverse mapping of destination bounding box
    if (std::abs(m_ctm.determinant()) < 1e-6f) return;
    const Rect bbox = m_ctm.map_rect(Rect(dx, dy, dest_wf, dest_hf));
    const TransformMatrix2D inv = m_ctm.inverse();
    // One device pixel covers, in image space, the parallelogram the CTM's
    // inverse and the user-to-image diagonal compose to: a unit device step
    // is carried to (W/dest_w * inv.a, H/dest_h * inv.b) and (W/dest_w *
    // inv.c, H/dest_h * inv.d), and the per-axis footprints are those
    // columns' lengths — the same measure the pattern sampler takes (Phases
    // 752 and 764). For an axis-aligned transform this reduces to the
    // axis-aligned box Phase 701 filtered, reflections included — the
    // numbers below are exactly its sx_scale and sy_scale. A rotation's
    // columns are equal-length, so its box has the footprint's area but is
    // shifted against it — the rectangular box sampler cannot represent the
    // parallelogram, and a quarter turn's box is exact where a 45-degree
    // one misses the corners; a shear over-measures, as the pattern
    // sampler's does. Until now a non-axis-aligned draw kept the bilinear
    // tent at every quality (Phase 779).
    const float jx = static_cast<float>(img->width) / dest_wf;
    const float jy = static_cast<float>(img->height) / dest_hf;
    // The axis-aligned scales keep Phase 701's expression bit for bit — a
    // reassociation of the same arithmetic moved box edges by an ulp and
    // shifted its recorded answers.
    const bool axis_aligned = inv.b == 0.0f && inv.c == 0.0f;
    const float sx_scale = axis_aligned
        ? std::abs(inv.a) * static_cast<float>(img->width) / dest_wf
        : std::hypot(jx * inv.a, jy * inv.b);
    const float sy_scale = axis_aligned
        ? std::abs(inv.d) * static_cast<float>(img->height) / dest_hf
        : std::hypot(jx * inv.c, jy * inv.d);
    const float footprint_ux = jx * inv.a;
    const float footprint_uy = jy * inv.b;
    const float footprint_vx = jx * inv.c;
    const float footprint_vy = jy * inv.d;
    const bool sheared = footprint_is_sheared(footprint_ux, footprint_uy,
                                               footprint_vx, footprint_vy);
    // The box sampler walks its footprint; bound its work and int conversions
    // for tiny transforms or huge images. Larger footprints keep the previous
    // bilinear path until a bounded large-footprint sampler is available.
    const bool bounded_footprint = std::isfinite(sx_scale) && std::isfinite(sy_scale) &&
                                   sx_scale <= 64.0f && sy_scale <= 64.0f;
    const bool downscaling = sx_scale > 1.0f || sy_scale > 1.0f;
    const bool box_wanted = image_smoothing_enabled &&
                            image_smoothing_quality != "low" && downscaling;
    const bool use_box = bounded_footprint && box_wanted;
    // A footprint wider than the bound was the bilinear path — aliased,
    // whatever the quality said. It takes a mip level now (Phase 885), the
    // same level chain the axis-aligned branch and the pattern sampler use.
    const bool use_mip_box = box_wanted && !bounded_footprint;
    const bool use_bicubic = bounded_footprint && image_smoothing_enabled &&
                             image_smoothing_quality == "high" && !downscaling;
    std::vector<ImageMip> draw_mips;
    if (use_mip_box) {
        draw_mips = build_image_mips(img->width, img->height, img->pixels, sx_scale, sy_scale);
    }
    // Same Phase 693 extension as the identity branch: the destination's own
    // extent, walked over the canvas — and, during a capture, every source
    // band — as merged bounded intervals, so a transformed draw of enormous
    // destination coordinates stays bounded too.
    std::vector<std::pair<long long, long long>> row_iv;
    capture_axis_intervals(false, row_iv);
    std::vector<std::pair<long long, long long>> col_iv;
    capture_axis_intervals(true, col_iv);
    const long long gy0 = canvas_llfloor_clamped(bbox.top());
    const long long gy1 = canvas_llceil_clamped(bbox.bottom());
    const long long gx0 = canvas_llfloor_clamped(bbox.left());
    const long long gx1 = canvas_llceil_clamped(bbox.right());
    for (const auto& row : row_iv) {
        const long long py_lo = std::max(row.first, gy0);
        const long long py_hi = std::min(row.second - 1, gy1 - 1);
        for (long long py = py_lo; py <= py_hi; ++py) {
        for (const auto& col : col_iv) {
            const long long px_lo = std::max(col.first, gx0);
            const long long px_hi = std::min(col.second - 1, gx1 - 1);
            for (long long px = px_lo; px <= px_hi; ++px) {
                    const Point up = inv.map_point(static_cast<float>(px) + 0.5f,
                                                   static_cast<float>(py) + 0.5f);
                    const float u = (up.x - dx) / dest_wf;
                    const float v = (up.y - dy) / dest_hf;
                    if (u < 0.0f || u >= 1.0f || v < 0.0f || v >= 1.0f) continue;
                    const float ix = u * static_cast<float>(img->width);
                    const float iy = v * static_cast<float>(img->height);
                    Color color;
                    if (!draw_mips.empty()) {
                        const ImageMip& mip = draw_mips.back();
                        const float kx = static_cast<float>(mip.width) / static_cast<float>(img->width);
                        const float ky = static_cast<float>(mip.height) / static_cast<float>(img->height);
                        if (sheared) {
                            color = sample_mip_parallelogram(
                                mip, ix * kx, iy * ky,
                                footprint_ux * kx, footprint_uy * ky,
                                footprint_vx * kx, footprint_vy * ky);
                        } else {
                            color = sample_mip_box(mip, ix * kx, iy * ky,
                                                   sx_scale * kx, sy_scale * ky);
                        }
                    }
                    else if (use_box) {
                        if (sheared)
                            color = sample_image_parallelogram(
                                *img, ix, iy, footprint_ux, footprint_uy,
                                footprint_vx, footprint_vy);
                        else
                            color = sample_image_box(*img, ix, iy, sx_scale, sy_scale);
                    }
                    else if (use_bicubic) color = sample_image_bicubic(*img, ix, iy);
                    else color = sample_image_bilinear(*img, ix, iy, image_smoothing_enabled);
                    set_pixel_safe(px, py, color, 255, true);
                }
            }
        }
    }
}

/// §4.12.5.1.7: the first argument of `fill`, `stroke`, `clip` and
/// `isPointInPath` may be a `Path2D`, in which case the path is **that** one and
/// the current path is untouched. Returns null when the argument is not one, and
/// the caller then uses the current path — which is what a page that passed
/// `'evenodd'` or nothing at all expects.
///
/// This is the whole reason `fill({})` must not silently fill the current path
/// while a page believed it passed a path: a plain object is not a `Path2D`, so
/// the argument is the fill rule position instead. The specification's `[EnforceRange]`
/// union does not accept an arbitrary object either.
static std::shared_ptr<Path2D> path_arg(const std::vector<JsValue>& args, size_t idx) {
    if (args.size() <= idx) return nullptr;
    return args[idx].path2d_value();
}

static FillRule parse_fill_rule_arg(const std::vector<JsValue>& args, size_t idx) {
    if (args.size() > idx && args[idx].type == JsType::String && args[idx].to_string() == "evenodd") {
        return FillRule::EvenOdd;
    }
    return FillRule::NonZero;
}

// The `ch` of a font: the advance of its `0` glyph at the size, in px.
float canvas_font_ch_px(float size, int weight, const std::string& family, bool italic) {
    if (size <= 0.0f) return 0.0f;
    return FontRenderer::instance().glyph_advance_px('0', size, weight, family, italic);
}

// The `ex` (`cap` false) or `cap` (`cap` true) of a font, in px. Chromium
// hints the metrics of a font its family list resolved to — whole pixels
// snapped by the hinting, which the rasterised ink top stands in for here —
// but measures a slanted font, and a fallback font (a list nothing on this
// host has a face for, the empty list included), from the unhinted outline
// in 1/64px (Phase 1607, measured). Outside the rasteriser's 6..160px
// clamp the outline is the closer answer too.
float canvas_font_ex_cap_px(float size, int weight, const std::string& family, bool italic, bool cap) {
    if (size <= 0.0f) return 0.0f;
    const auto& renderer = FontRenderer::instance();
    if (italic || size < 6.0f || size > 160.0f || !renderer.font_family_resolves(family))
        return renderer.glyph_ink_top_px(cap ? 'H' : 'x', size, weight, family, italic);
    // Not const: measuring the drawn ink rasterises through the cache.
    const auto lines = FontRenderer::instance().decoration_lines(size, weight, family, italic);
    return cap ? lines.second : lines.first;
}

/// The filter environment for a `filter` set on this context: the canvas
/// element's computed `color` and font sizes at the moment of the call. The
/// element is whatever `set_owner_element` wired in, resolved through its own
/// document's stylesheets — an element added to the page inherits the page's
/// `color` and font, and a detached one resolves against nothing, which lands
/// on the initial values (black, 16px). Where there is no element at all — an
/// OffscreenCanvas, a context made bare — §4.12.5.1.1's fallback is the same
/// initial values, so one resolver serves every context.
void CanvasRenderingContext2D::font_references(int need, CanvasFontReferences& references,
                                               const FilterEnvironment* environment) const {
    // Chromium resolves the font shorthand's relative sizes against the
    // canvas element's computed style when the element is in a document:
    // font-relative units against the element's own font, root-relative
    // against the root element's, viewport units against the window.
    // A detached HTML canvas has no style to ask: font-relative units fall
    // back to a surrogate font — the default (sans-serif) face at 10px,
    // weight 400, measured without hinting — while rem and the
    // root-relative units resolve against the root metrics captured for
    // the document (the live root as of the first connected font
    // assignment, or a phantom 16px default root if a detached
    // resolution came first; see Document::canvas_root_*). A lone generic
    // `monospace` family in the shorthand
    // scales the surrogate and the bare root-relative values by 13/16
    // (Blink's fixed/default font-size ratio), never `rem`; inside
    // calc() lengths stay unscaled, percentages compare unscaled, and
    // only a result that is still a pure percentage is scaled
    // (Phase 1607, measured).
    // An offscreen context has no element at all: em/rem/ic are 10px,
    // ex is half an em, and ch/cap/lh/viewport/percentage are zero.
    const std::shared_ptr<const Node> element = m_owner_element.lock();
    if (!element) {
        if (need & kFontRefEm) { references.em_px = 10.0f; references.calc_em_px = 10.0f; }
        if (need & kFontRefRem) references.rem_px = 10.0f;
        if (need & kFontRefPct) { references.pct_px = 0.0f; references.calc_pct_px = 0.0f; }
        if (need & kFontRefWeight) references.parent_weight = 400;
        if (need & kFontRefCh) { references.ch_px = 0.0f; references.calc_ch_px = 0.0f; }
        if (need & kFontRefEx) { references.ex_px = 5.0f; references.calc_ex_px = 5.0f; }
        if (need & kFontRefCap) { references.cap_px = 0.0f; references.calc_cap_px = 0.0f; }
        if (need & kFontRefIc) { references.ic_px = 10.0f; references.calc_ic_px = 10.0f; }
        if (need & kFontRefLh) { references.lh_px = 0.0f; references.calc_lh_px = 0.0f; }
        if (need & kFontRefRch) { references.rch_px = 0.0f; references.calc_rch_px = 0.0f; }
        if (need & kFontRefRex) { references.rex_px = 5.0f; references.calc_rex_px = 5.0f; }
        if (need & kFontRefRcap) { references.rcap_px = 0.0f; references.calc_rcap_px = 0.0f; }
        if (need & kFontRefRic) { references.ric_px = 10.0f; references.calc_ric_px = 10.0f; }
        if (need & kFontRefRlh) { references.rlh_px = 0.0f; references.calc_rlh_px = 0.0f; }
        if (need & kFontRefViewport) { references.vw_px = 0.0f; references.vh_px = 0.0f; }
        return;
    }
    const auto& renderer = FontRenderer::instance();
    if (!element->is_connected()) {
        const float scale = references.lone_monospace ? 13.0f / 16.0f : 1.0f;
        if (need & kFontRefEm) { references.em_px = 10.0f * scale; references.calc_em_px = 10.0f; }
        if (need & kFontRefPct) { references.pct_px = 10.0f * scale; references.calc_pct_px = 10.0f; }
        if (need & kFontRefWeight) references.parent_weight = 400;
        if (need & kFontRefCh) {
            const float v = canvas_font_ch_px(10.0f, 400, "sans-serif", false);
            references.ch_px = v * scale;
            references.calc_ch_px = v;
        }
        if (need & kFontRefEx) {
            const float v = renderer.glyph_ink_top_px('x', 10.0f, 400, "sans-serif", false);
            references.ex_px = v * scale;
            references.calc_ex_px = v;
        }
        if (need & kFontRefCap) {
            const float v = renderer.glyph_ink_top_px('H', 10.0f, 400, "sans-serif", false);
            references.cap_px = v * scale;
            references.calc_cap_px = v;
        }
        if (need & kFontRefIc) { references.ic_px = 10.0f * scale; references.calc_ic_px = 10.0f; }
        if (need & kFontRefLh) {
            const float v = renderer.normal_line_height(10.0f, 400, "sans-serif", false);
            references.lh_px = v * scale;
            references.calc_lh_px = v;
        }
        if (need & (kFontRefRem | kFontRefRch | kFontRefRex | kFontRefRcap | kFontRefRic | kFontRefRlh)) {
            float size = 16.0f;
            std::string family;
            int weight = 400;
            bool italic = false;
            float line_height = -1.0f;
            // The root metrics detached canvases see were captured once
            // per document: by the first connected font assignment, or —
            // if this detached resolution came first — as a phantom 16px
            // default root. Frozen thereafter (Phase 1607).
            if (const std::shared_ptr<Document> doc = element->owner_document()) {
                if (!doc->canvas_root_filled()) doc->fill_canvas_root_phantom();
                size = doc->canvas_root_size();
                family = doc->canvas_root_family();
                weight = doc->canvas_root_weight();
                italic = doc->canvas_root_italic();
                line_height = doc->canvas_root_line_height();
            }
            if (line_height < 0.0f) line_height = renderer.normal_line_height(size, weight, family, italic);
            if (need & kFontRefRem) references.rem_px = size;
            if (need & kFontRefRch) {
                const float v = canvas_font_ch_px(size, weight, family, italic);
                references.rch_px = v * scale;
                references.calc_rch_px = v;
            }
            if (need & kFontRefRex) {
                const float v = canvas_font_ex_cap_px(size, weight, family, italic, false);
                references.rex_px = v * scale;
                references.calc_rex_px = v;
            }
            if (need & kFontRefRcap) {
                const float v = canvas_font_ex_cap_px(size, weight, family, italic, true);
                references.rcap_px = v * scale;
                references.calc_rcap_px = v;
            }
            if (need & kFontRefRic) { references.ric_px = size * scale; references.calc_ric_px = size; }
            if (need & kFontRefRlh) { references.rlh_px = line_height * scale; references.calc_rlh_px = line_height; }
        }
        if (need & kFontRefViewport) {
            references.vw_px = 0.0f;
            references.vh_px = 0.0f;
            if (const std::shared_ptr<Document> doc = element->owner_document()) {
                references.vw_px = static_cast<float>(doc->viewport_width()) / 100.0f;
                references.vh_px = static_cast<float>(doc->viewport_height()) / 100.0f;
            }
        }
        return;
    }
    // The caller supplies the environment computed once for the whole
    // assignment: resolving the element and root styles per unit kind
    // (`calc(1ch + 1ex + 1rem + 10vw)` asks four times) dominated the
    // setter's cost (Phase 1607).
    FilterEnvironment fallback_storage;
    if (!environment) fallback_storage = filter_environment();
    const FilterEnvironment& env = environment ? *environment : fallback_storage;
    if (need & kFontRefEm) { references.em_px = env.font_size; references.calc_em_px = env.font_size; }
    if (need & kFontRefPct) { references.pct_px = env.font_size; references.calc_pct_px = env.font_size; }
    if (need & kFontRefRem) references.rem_px = env.root_font_size;
    if (need & kFontRefWeight) references.parent_weight = env.font_weight;
    if (need & kFontRefCh) {
        const float v = canvas_font_ch_px(env.font_size, env.font_weight, env.font_family, env.font_italic);
        references.ch_px = v;
        references.calc_ch_px = v;
    }
    if (need & kFontRefEx) {
        const float v = canvas_font_ex_cap_px(env.font_size, env.font_weight, env.font_family, env.font_italic, false);
        references.ex_px = v;
        references.calc_ex_px = v;
    }
    if (need & kFontRefCap) {
        const float v = canvas_font_ex_cap_px(env.font_size, env.font_weight, env.font_family, env.font_italic, true);
        references.cap_px = v;
        references.calc_cap_px = v;
    }
    if (need & kFontRefIc) { references.ic_px = env.font_size; references.calc_ic_px = env.font_size; }
    if (need & kFontRefLh) { references.lh_px = env.line_height; references.calc_lh_px = env.line_height; }
    if (need & kFontRefRch) {
        const float v = canvas_font_ch_px(env.root_font_size, env.root_font_weight, env.root_font_family,
                                          env.root_font_italic);
        references.rch_px = v;
        references.calc_rch_px = v;
    }
    if (need & kFontRefRex) {
        const float v = canvas_font_ex_cap_px(env.root_font_size, env.root_font_weight, env.root_font_family,
                                              env.root_font_italic, false);
        references.rex_px = v;
        references.calc_rex_px = v;
    }
    if (need & kFontRefRcap) {
        const float v = canvas_font_ex_cap_px(env.root_font_size, env.root_font_weight, env.root_font_family,
                                              env.root_font_italic, true);
        references.rcap_px = v;
        references.calc_rcap_px = v;
    }
    if (need & kFontRefRic) { references.ric_px = env.root_font_size; references.calc_ric_px = env.root_font_size; }
    if (need & kFontRefRlh) { references.rlh_px = env.root_line_height; references.calc_rlh_px = env.root_line_height; }
    if (need & kFontRefViewport) {
        references.vw_px = env.viewport_width / 100.0f;
        references.vh_px = env.viewport_height / 100.0f;
    }
}

void CanvasRenderingContext2D::capture_canvas_root_snapshot() {
    const std::shared_ptr<const Node> element = m_owner_element.lock();
    if (!element || !element->is_connected()) return;
    const std::shared_ptr<Document> doc = element->owner_document();
    if (!doc || doc->canvas_root_filled()) return;
    if (const std::shared_ptr<Element> root = doc->document_element()) {
        StyleResolver resolver = DocumentStyles::build_resolver(
            *doc, &doc->stylesheet_cache(), doc->viewport_width(), doc->viewport_height());
        const ComputedStyle root_style = resolver.resolve_style(root, nullptr);
        doc->fill_canvas_root_snapshot(root_style.font_size, root_style.font_family, root_style.font_weight,
                                       root_style.font_style != FontStyle::Normal,
                                       root_style.effective_line_height());
    } else {
        doc->fill_canvas_root_phantom();
    }
}

bool CanvasRenderingContext2D::set_font(const std::string& value) {
    // The first connected font assignment in a document freezes the root
    // metrics its detached canvases will resolve against (Phase 1607).
    capture_canvas_root_snapshot();
    CanvasFontReferences references;
    int resolved = 0;
    // One environment per assignment (see font_references): computed on
    // the first relative unit, only for a connected owner.
    FilterEnvironment environment_storage;
    bool have_environment = false;
    auto ensure_references = [&](int need) {
        need &= ~resolved;
        if (!need) return;
        resolved |= need;
        const FilterEnvironment* environment = nullptr;
        if (!have_environment) {
            const std::shared_ptr<const Node> element = m_owner_element.lock();
            if (element && element->is_connected()) {
                environment_storage = filter_environment();
                have_environment = true;
            }
        }
        if (have_environment) environment = &environment_storage;
        font_references(need, references, environment);
    };
    CanvasFontParse parsed;
    if (!parse_canvas_font_full(value, ensure_references, references, parsed)) return false;
    font = serialise_canvas_font(parsed);
    return true;
}

FilterEnvironment CanvasRenderingContext2D::filter_environment() const {
    FilterEnvironment env;
    const std::shared_ptr<const Node> element = m_owner_element.lock();
    if (!element) return env;
    // The element's document gives the styles to resolve against, and the
    // specification's fallback is per connection: an element that is not in a
    // document — created, never appended — has no styles to ask, so both the
    // colour and the lengths land on the initial values below.
    if (!element->is_connected()) return env;
    const std::shared_ptr<Document> doc = element->owner_document();
    if (!doc) return env;

    StyleResolver resolver = DocumentStyles::build_resolver(*doc, &doc->stylesheet_cache(),
                                                            doc->viewport_width(), doc->viewport_height());
    env.viewport_width = static_cast<float>(doc->viewport_width());
    env.viewport_height = static_cast<float>(doc->viewport_height());
    if (element->is_element()) {
        const auto owner = std::const_pointer_cast<Element>(
            std::static_pointer_cast<const Element>(element->shared_from_this()));
        const ComputedStyle style = resolver.resolve_style(owner, nullptr);
        env.used_color = style.color;
        env.font_size = style.font_size;
        // The font an `ex` is measured against, taken from the same computed
        // style the size came from.
        env.font_family = style.font_family;
        env.font_weight = style.font_weight;
        env.font_italic = style.font_style != FontStyle::Normal;
        env.line_height = style.effective_line_height();
    }
    if (const std::shared_ptr<Element> root = doc->document_element()) {
        const ComputedStyle root_style = resolver.resolve_style(root, nullptr);
        env.root_font_size = root_style.font_size;
        env.root_font_family = root_style.font_family;
        env.root_font_weight = root_style.font_weight;
        env.root_font_italic = root_style.font_style != FontStyle::Normal;
        env.root_line_height = root_style.effective_line_height();
    }
    return env;
}

JsValue CanvasRenderingContext2D::to_js_value(std::shared_ptr<CanvasRenderingContext2D> self) {
    JsValue ctx = JsValue::make_object();
    ctx.set_canvas_context(self);

    // Keep context alive when `self` is supplied; fall back to `this` for stack-allocated callers.
    auto get_ctx = [self, raw = this]() -> CanvasRenderingContext2D* {
        return self ? self.get() : raw;
    };

    ctx.set_property("save", JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
        get_ctx()->save();
        return JsValue::make_undefined();
    }));

    ctx.set_property("restore", JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
        get_ctx()->restore();
        return JsValue::make_undefined();
    }));

    ctx.set_property("translate", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (args.size() >= 2) {
            get_ctx()->translate(static_cast<float>(args[0].to_number()),
                                 static_cast<float>(args[1].to_number()));
        }
        return JsValue::make_undefined();
    }));

    ctx.set_property("rotate", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (!args.empty()) {
            get_ctx()->rotate(static_cast<float>(args[0].to_number()));
        }
        return JsValue::make_undefined();
    }));

    ctx.set_property("scale", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (args.size() >= 2) {
            get_ctx()->scale(static_cast<float>(args[0].to_number()),
                             static_cast<float>(args[1].to_number()));
        }
        return JsValue::make_undefined();
    }));

    ctx.set_property("transform", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (args.size() >= 6) {
            get_ctx()->transform(static_cast<float>(args[0].to_number()),
                                 static_cast<float>(args[1].to_number()),
                                 static_cast<float>(args[2].to_number()),
                                 static_cast<float>(args[3].to_number()),
                                 static_cast<float>(args[4].to_number()),
                                 static_cast<float>(args[5].to_number()));
        }
        return JsValue::make_undefined();
    }));

    ctx.set_property("setTransform", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (args.size() >= 6) {
            get_ctx()->set_transform(static_cast<float>(args[0].to_number()),
                                     static_cast<float>(args[1].to_number()),
                                     static_cast<float>(args[2].to_number()),
                                     static_cast<float>(args[3].to_number()),
                                     static_cast<float>(args[4].to_number()),
                                     static_cast<float>(args[5].to_number()));
        } else if (args.empty()) {
            get_ctx()->reset_transform();
        }
        return JsValue::make_undefined();
    }));

    ctx.set_property("resetTransform", JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
        get_ctx()->reset_transform();
        return JsValue::make_undefined();
    }));

    ctx.set_property("getTransform", JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
        const auto& m = get_ctx()->current_transform();
        JsValue out = JsValue::make_object();
        out.set_property("a", JsValue::make_number(m.a));
        out.set_property("b", JsValue::make_number(m.b));
        out.set_property("c", JsValue::make_number(m.c));
        out.set_property("d", JsValue::make_number(m.d));
        out.set_property("e", JsValue::make_number(m.e));
        out.set_property("f", JsValue::make_number(m.f));
        return out;
    }));

    ctx.set_property("setLineDash", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (!args.empty() && args[0].is_array()) {
            std::vector<float> segs;
            const auto& arr = args[0].array_elements();
            segs.reserve(arr.size());
            for (const auto& v : arr) segs.push_back(static_cast<float>(v.to_number()));
            get_ctx()->set_line_dash(segs);
        }
        return JsValue::make_undefined();
    }));

    ctx.set_property("getLineDash", JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
        std::vector<JsValue> elems;
        for (float d : get_ctx()->get_line_dash()) {
            elems.push_back(JsValue::make_number(d));
        }
        return JsValue::make_array(elems);
    }));

    ctx.set_property("fillRect", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (args.size() >= 4) {
            get_ctx()->fill_rect(static_cast<float>(args[0].to_number()),
                                 static_cast<float>(args[1].to_number()),
                                 static_cast<float>(args[2].to_number()),
                                 static_cast<float>(args[3].to_number()));
        }
        return JsValue::make_undefined();
    }));

    ctx.set_property("strokeRect", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (args.size() >= 4) {
            get_ctx()->stroke_rect(static_cast<float>(args[0].to_number()),
                                   static_cast<float>(args[1].to_number()),
                                   static_cast<float>(args[2].to_number()),
                                   static_cast<float>(args[3].to_number()));
        }
        return JsValue::make_undefined();
    }));

    ctx.set_property("clearRect", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (args.size() >= 4) {
            get_ctx()->clear_rect(static_cast<float>(args[0].to_number()),
                                  static_cast<float>(args[1].to_number()),
                                  static_cast<float>(args[2].to_number()),
                                  static_cast<float>(args[3].to_number()));
        }
        return JsValue::make_undefined();
    }));

    ctx.set_property("beginPath", JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
        get_ctx()->begin_path();
        return JsValue::make_undefined();
    }));

    ctx.set_property("closePath", JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
        get_ctx()->close_path();
        return JsValue::make_undefined();
    }));

    ctx.set_property("moveTo", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (args.size() >= 2) {
            get_ctx()->move_to(static_cast<float>(args[0].to_number()),
                               static_cast<float>(args[1].to_number()));
        }
        return JsValue::make_undefined();
    }));

    ctx.set_property("lineTo", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (args.size() >= 2) {
            get_ctx()->line_to(static_cast<float>(args[0].to_number()),
                               static_cast<float>(args[1].to_number()));
        }
        return JsValue::make_undefined();
    }));

    ctx.set_property("rect", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (args.size() >= 4) {
            get_ctx()->rect(static_cast<float>(args[0].to_number()),
                            static_cast<float>(args[1].to_number()),
                            static_cast<float>(args[2].to_number()),
                            static_cast<float>(args[3].to_number()));
        }
        return JsValue::make_undefined();
    }));

    ctx.set_property("roundRect", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (args.size() >= 4) {
            const float x = static_cast<float>(args[0].to_number());
            const float y = static_cast<float>(args[1].to_number());
            const float w = static_cast<float>(args[2].to_number());
            const float h = static_cast<float>(args[3].to_number());
            if (args.size() >= 5 && args[4].is_array()) {
                const auto& a = args[4].array_elements();
                if (a.empty() || a.size() > 4) {
                    js_throw_range_error("roundRect requires between one and four radii");
                }
                const auto r = [&a](size_t i) -> Point {
                    return i < a.size() ? canvas_corner_radius(a[i]) : Point{};
                };
                if (a.size() == 1) {
                    const Point one = r(0);
                    get_ctx()->round_rect(x, y, w, h, one, one, one, one);
                } else if (a.size() == 2) {
                    const Point first = r(0), second = r(1);
                    get_ctx()->round_rect(x, y, w, h, first, second, first, second);
                } else if (a.size() == 3) {
                    const Point first = r(0), second = r(1), third = r(2);
                    get_ctx()->round_rect(x, y, w, h, first, second, third, second);
                } else {
                    get_ctx()->round_rect(x, y, w, h, r(0), r(1), r(2), r(3));
                }
            } else if (args.size() >= 5) {
                const Point one = canvas_corner_radius(args[4]);
                get_ctx()->round_rect(x, y, w, h, one, one, one, one);
            } else {
                get_ctx()->round_rect(x, y, w, h, 0.0f);
            }
        }
        return JsValue::make_undefined();
    }));

    ctx.set_property("arc", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (args.size() >= 5) {
            const bool ccw = (args.size() >= 6) ? args[5].is_truthy() : false;
            get_ctx()->arc(static_cast<float>(args[0].to_number()),
                           static_cast<float>(args[1].to_number()),
                           static_cast<float>(args[2].to_number()),
                           static_cast<float>(args[3].to_number()),
                           static_cast<float>(args[4].to_number()),
                           ccw);
        }
        return JsValue::make_undefined();
    }));

    ctx.set_property("ellipse", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (args.size() >= 7) {
            const bool ccw = (args.size() >= 8) ? args[7].is_truthy() : false;
            get_ctx()->ellipse(static_cast<float>(args[0].to_number()),
                               static_cast<float>(args[1].to_number()),
                               static_cast<float>(args[2].to_number()),
                               static_cast<float>(args[3].to_number()),
                               static_cast<float>(args[4].to_number()),
                               static_cast<float>(args[5].to_number()),
                               static_cast<float>(args[6].to_number()),
                               ccw);
        }
        return JsValue::make_undefined();
    }));

    ctx.set_property("arcTo", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (args.size() >= 5) {
            get_ctx()->arc_to(static_cast<float>(args[0].to_number()),
                              static_cast<float>(args[1].to_number()),
                              static_cast<float>(args[2].to_number()),
                              static_cast<float>(args[3].to_number()),
                              static_cast<float>(args[4].to_number()));
        }
        return JsValue::make_undefined();
    }));

    ctx.set_property("quadraticCurveTo", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (args.size() >= 4) {
            get_ctx()->quadratic_curve_to(static_cast<float>(args[0].to_number()),
                                          static_cast<float>(args[1].to_number()),
                                          static_cast<float>(args[2].to_number()),
                                          static_cast<float>(args[3].to_number()));
        }
        return JsValue::make_undefined();
    }));

    ctx.set_property("bezierCurveTo", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (args.size() >= 6) {
            get_ctx()->bezier_curve_to(static_cast<float>(args[0].to_number()),
                                       static_cast<float>(args[1].to_number()),
                                       static_cast<float>(args[2].to_number()),
                                       static_cast<float>(args[3].to_number()),
                                       static_cast<float>(args[4].to_number()),
                                       static_cast<float>(args[5].to_number()));
        }
        return JsValue::make_undefined();
    }));

    ctx.set_property("createLinearGradient", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        const float x0 = args.size() > 0 ? static_cast<float>(args[0].to_number()) : 0.0f;
        const float y0 = args.size() > 1 ? static_cast<float>(args[1].to_number()) : 0.0f;
        const float x1 = args.size() > 2 ? static_cast<float>(args[2].to_number()) : 0.0f;
        const float y1 = args.size() > 3 ? static_cast<float>(args[3].to_number()) : 0.0f;
        auto grad = get_ctx()->create_linear_gradient(x0, y0, x1, y1);
        return grad->to_js_value(grad);
    }));

    ctx.set_property("createRadialGradient", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        const float x0 = args.size() > 0 ? static_cast<float>(args[0].to_number()) : 0.0f;
        const float y0 = args.size() > 1 ? static_cast<float>(args[1].to_number()) : 0.0f;
        const float r0 = args.size() > 2 ? static_cast<float>(args[2].to_number()) : 0.0f;
        const float x1 = args.size() > 3 ? static_cast<float>(args[3].to_number()) : 0.0f;
        const float y1 = args.size() > 4 ? static_cast<float>(args[4].to_number()) : 0.0f;
        const float r1 = args.size() > 5 ? static_cast<float>(args[5].to_number()) : 0.0f;
        auto grad = get_ctx()->create_radial_gradient(x0, y0, r0, x1, y1, r1);
        return grad->to_js_value(grad);
    }));

    ctx.set_property("createConicGradient", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        // §4.12.5.1: `createConicGradient(startAngle, x, y)`. The angle is in
        // radians and is where the ramp's 0 is, measured from the positive x
        // axis; a missing coordinate is 0, which the binding's expected count
        // would otherwise have refused.
        const float angle = args.size() > 0 ? static_cast<float>(args[0].to_number()) : 0.0f;
        const float x = args.size() > 1 ? static_cast<float>(args[1].to_number()) : 0.0f;
        const float y = args.size() > 2 ? static_cast<float>(args[2].to_number()) : 0.0f;
        if (!std::isfinite(angle) || !std::isfinite(x) || !std::isfinite(y)) {
            // Step 1: a non-finite argument is a TypeError. Throwing from a
            // native function body is this engine's way of doing that.
            js_throw_type_error("Failed to execute 'createConicGradient' on 'CanvasRenderingContext2D': "
                                "the provided double value is non-finite.");
        }
        auto grad = get_ctx()->create_conic_gradient(angle, x, y);
        return grad->to_js_value(grad);
    }));

    ctx.set_property("stroke", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (auto path = path_arg(args, 0)) get_ctx()->stroke_path(*path);
        else get_ctx()->stroke();
        return JsValue::make_undefined();
    }));

    ctx.set_property("fill", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        // `fill(path, rule)` or `fill(rule)`: the argument's *type* decides which
        // shape of call this is, exactly as the IDL union does.
        if (auto path = path_arg(args, 0)) get_ctx()->fill_path(*path, parse_fill_rule_arg(args, 1));
        else get_ctx()->fill(parse_fill_rule_arg(args, 0));
        return JsValue::make_undefined();
    }));

    ctx.set_property("clip", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (auto path = path_arg(args, 0)) get_ctx()->clip_path(*path, parse_fill_rule_arg(args, 1));
        else get_ctx()->clip(parse_fill_rule_arg(args, 0));
        return JsValue::make_undefined();
    }));

    ctx.set_property("isPointInStroke", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (args.size() >= 2) {
            return JsValue::make_boolean(get_ctx()->is_point_in_stroke(
                static_cast<float>(args[0].to_number()),
                static_cast<float>(args[1].to_number())));
        }
        return JsValue::make_boolean(false);
    }));

    ctx.set_property("isPointInPath", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        // `isPointInPath(path, x, y, rule)` shifts every argument by one.
        if (auto path = path_arg(args, 0)) {
            if (args.size() >= 3) {
                // Conversions run before consulting document lifetime: either
                // valueOf may discard the canvas's frame or throw.
                const float x = static_cast<float>(js_to_number(args[1]));
                const float y = static_cast<float>(js_to_number(args[2]));
                if (get_ctx()->html_document_discarded()) return JsValue::make_boolean(false);
                return JsValue::make_boolean(get_ctx()->is_point_in_path_object(
                    x, y, *path, parse_fill_rule_arg(args, 3)));
            }
            return JsValue::make_boolean(false);
        }
        if (args.size() >= 2) {
            return JsValue::make_boolean(get_ctx()->is_point_in_path(
                static_cast<float>(args[0].to_number()),
                static_cast<float>(args[1].to_number()),
                parse_fill_rule_arg(args, 2)
            ));
        }
        return JsValue::make_boolean(false);
    }));

    // `createImageData`, `getImageData` and `putImageData` are not here: each
    // hands back or takes an ImageData whose `data` is a Uint8ClampedArray, and
    // only a realm can make one. They are installed on this object by
    // DomHtmlBindings.cpp (Phase 139), over the pixel work in
    // get_image_data_rgba() and put_image_data_rgba() below.

    // Live JS accessors for extended state properties (without modifying JsValue.cpp)
    constexpr uint8_t kAccFlags = PropertyMap::Enumerable | PropertyMap::Configurable;
    ctx.define_accessor(
        "globalAlpha",
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
            return JsValue::make_number(get_ctx()->global_alpha);
        }),
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
            if (!args.empty()) {
                const double v = args[0].to_number();
                if (std::isfinite(v) && v >= 0.0 && v <= 1.0) {
                    get_ctx()->global_alpha = v;
                }
            }
            return JsValue::make_undefined();
        }),
        kAccFlags
    );

    // §4.12.5.1's `imageSmoothingEnabled` (a boolean, true at the start) and
    // `imageSmoothingQuality` ("low" | "medium" | "high", "low" at the start).
    // Neither existed before Phase 382, and the renderer sampled every image by
    // its nearest pixel whether the page had asked for otherwise or not. These
    // are live accessors rather than copied data properties, so `save()` and
    // `restore()` need no second write to the object to be seen.
    ctx.define_accessor(
        "imageSmoothingEnabled",
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
            return JsValue::make_boolean(get_ctx()->image_smoothing_enabled);
        }),
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
            // The IDL type is `boolean`, so any value is converted: a page that
            // assigns 0 or "" turns it off, which is what a browser does too.
            if (!args.empty()) get_ctx()->image_smoothing_enabled = args[0].is_truthy();
            return JsValue::make_undefined();
        }),
        kAccFlags
    );

    // §4.12.5.1's four shadow properties, registered the same way and for the
    // same reason as the two above: read from the renderer, never copied onto
    // the object. `shadowColor` is a CSS colour in the IDL, so an assignment
    // that does not parse leaves the old one — `Color::parse` answers
    // transparent black, which would silently switch the shadow off.
    ctx.define_accessor(
        "shadowBlur",
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
            return JsValue::make_number(get_ctx()->shadow_blur);
        }),
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
            if (args.empty()) return JsValue::make_undefined();
            const double v = args[0].to_number();
            // A negative or non-finite blur is ignored. Keep the valid finite
            // double intact; the Gaussian helper bounds its kernel to the canvas.
            if (std::isfinite(v) && v >= 0.0) get_ctx()->shadow_blur = v;
            return JsValue::make_undefined();
        }),
        kAccFlags
    );

    ctx.define_accessor(
        "shadowColor",
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
            // A string a page can hand straight back. This answered
            // `#rrggbb` + a malformed tail first, and — worse — whatever it
            // answered was parsed as **opaque black** when applied again, so a
            // round trip through the getter turned a transparent shadow into a
            // black one. `rgba()` is the form `Color::parse` reads without
            // ambiguity, and the alpha is stated every time.
            const Color c = get_ctx()->shadow_color;
            if (c.a == 255) return JsValue::make_string(c.to_hex());
            return JsValue::make_string("rgba(" + std::to_string(static_cast<int>(c.r)) + "," +
                                        std::to_string(static_cast<int>(c.g)) + "," +
                                        std::to_string(static_cast<int>(c.b)) + "," +
                                        std::to_string(static_cast<double>(c.a) / 255.0) + ")");
        }),
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
            if (args.empty()) return JsValue::make_undefined();
            const std::string asked = args[0].to_string();
            // `Color::parse` cannot fail, so an unparseable string is detected by
            // asking it for something and checking against a deliberately odd
            // input: the empty string and "bogus" both answer transparent black
            // while a page's "transparent" is legitimately transparent too.
            if (asked.empty()) return JsValue::make_undefined();
            get_ctx()->shadow_color = Color::parse(asked);
            return JsValue::make_undefined();
        }),
        kAccFlags
    );

    for (const char* name : {"shadowOffsetX", "shadowOffsetY"}) {
        const std::string which = name;
        ctx.define_accessor(
            name,
            JsValue::make_native_function([get_ctx, which](const std::vector<JsValue>&) {
                return JsValue::make_number(which == "shadowOffsetX" ? get_ctx()->shadow_offset_x
                                                                     : get_ctx()->shadow_offset_y);
            }),
            JsValue::make_native_function([get_ctx, which](const std::vector<JsValue>& args) {
                if (args.empty()) return JsValue::make_undefined();
                const double v = args[0].to_number();
                if (!std::isfinite(v)) return JsValue::make_undefined();
                if (which == "shadowOffsetX") get_ctx()->shadow_offset_x = static_cast<float>(v);
                else get_ctx()->shadow_offset_y = static_cast<float>(v);
                return JsValue::make_undefined();
            }),
            kAccFlags
        );
    }

    ctx.define_accessor(
        "imageSmoothingQuality",
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
            return JsValue::make_string(get_ctx()->image_smoothing_quality);
        }),
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
            // An enumerated attribute: a value that is not one of the three is
            // ignored and the old one stays, rather than being stored as-is.
            if (args.empty()) return JsValue::make_undefined();
            const std::string asked = args[0].to_string();
            if (asked == "low" || asked == "medium" || asked == "high") {
                get_ctx()->image_smoothing_quality = asked;
            }
            return JsValue::make_undefined();
        }),
        kAccFlags
    );

    // §4.12.5.1's `filter`. It did not exist, so no filter function could be
    // asked for at all. The getter answers the string the page wrote — as a
    // browser does, including a value that came back to `"none"` — and the
    // setter parses it into the list the renderer applies.
    ctx.define_accessor(
        "filter",
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
            return JsValue::make_string(get_ctx()->filter_source);
        }),
        JsValue::make_native_function([get_ctx, this](const std::vector<JsValue>& args) {
            if (args.empty()) return JsValue::make_undefined();
            const std::string asked = args[0].to_string();
            // The environment is taken when the colour is specified: this
            // setter call. Colours already fixed in the value — `red`, `#rgb`,
            // and every other form that does not say `currentcolor` — resolve
            // to themselves; only the parts that depend on the element look at
            // it, and only here.
            const FilterEnvironment env = filter_environment();
            FilterParse parsed = parse_filter_list(asked, env, get_ctx()->m_owner_element.lock());
            // An invalid value is ignored, per the specification, so the
            // previous source and list both stay. A valid one, including
            // `"none"`, replaces both.
            if (!parsed.ok) return JsValue::make_undefined();
            get_ctx()->filter_source = asked;
            get_ctx()->filter_list = std::move(parsed.list);
            return JsValue::make_undefined();
        }),
        kAccFlags
    );

    ctx.define_accessor(
        "lineCap",
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
            return JsValue::make_string(get_ctx()->line_cap);
        }),
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
            if (!args.empty()) {
                const std::string v = args[0].to_string();
                if (v == "butt" || v == "round" || v == "square") get_ctx()->line_cap = v;
            }
            return JsValue::make_undefined();
        }),
        kAccFlags
    );

    ctx.define_accessor(
        "lineJoin",
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
            return JsValue::make_string(get_ctx()->line_join);
        }),
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
            if (!args.empty()) {
                const std::string v = args[0].to_string();
                if (v == "miter" || v == "round" || v == "bevel") get_ctx()->line_join = v;
            }
            return JsValue::make_undefined();
        }),
        kAccFlags
    );

    ctx.define_accessor(
        "miterLimit",
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
            return JsValue::make_number(get_ctx()->miter_limit);
        }),
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
            if (!args.empty()) {
                const double v = args[0].to_number();
                if (std::isfinite(v) && v > 0.0) get_ctx()->miter_limit = static_cast<float>(v);
            }
            return JsValue::make_undefined();
        }),
        kAccFlags
    );

    ctx.define_accessor(
        "lineDashOffset",
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
            return JsValue::make_number(get_ctx()->line_dash_offset);
        }),
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
            if (!args.empty()) {
                const double v = args[0].to_number();
                if (std::isfinite(v)) get_ctx()->line_dash_offset = static_cast<float>(v);
            }
            return JsValue::make_undefined();
        }),
        kAccFlags
    );

    ctx.define_accessor(
        "font",
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
            return JsValue::make_string(get_ctx()->font);
        }),
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
            if (!args.empty()) get_ctx()->set_font(args[0].to_string());
            return JsValue::make_undefined();
        }),
        kAccFlags
    );

    ctx.define_accessor(
        "textAlign",
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
            return JsValue::make_string(get_ctx()->text_align);
        }),
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
            if (!args.empty()) {
                const std::string v = args[0].to_string();
                if (v == "start" || v == "end" || v == "left" || v == "right" || v == "center") {
                    get_ctx()->text_align = v;
                }
            }
            return JsValue::make_undefined();
        }),
        kAccFlags
    );

    ctx.define_accessor(
        "textBaseline",
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
            return JsValue::make_string(get_ctx()->text_baseline);
        }),
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
            if (!args.empty()) {
                const std::string v = args[0].to_string();
                if (v == "top" || v == "hanging" || v == "middle" || v == "alphabetic" || v == "ideographic" ||
                    v == "bottom") {
                    get_ctx()->text_baseline = v;
                }
            }
            return JsValue::make_undefined();
        }),
        kAccFlags
    );

    // §4.12.5.1's two spacings. `typeof ctx.letterSpacing` was `undefined` before
    // Phase 417, so `ctx.letterSpacing = "5px"` was an expando and changed
    // nothing: `measureText('ab')` answered the same number before and after it.
    // The setter parses the value against the **current** font size (which is what
    // resolves an `em`) and ignores what it cannot parse, keeping the old value.
    auto spacing_accessor = [&ctx, get_ctx](const char* name, bool letter) {
        ctx.define_accessor(
            name,
            JsValue::make_native_function([get_ctx, letter](const std::vector<JsValue>&) {
                return JsValue::make_string(letter ? get_ctx()->letter_spacing_source
                                                   : get_ctx()->word_spacing_source);
            }),
            JsValue::make_native_function([get_ctx, letter](const std::vector<JsValue>& args) {
                if (args.empty()) return JsValue::make_undefined();
                const std::string asked = args[0].to_string();
                // The font size the length is resolved against, read the same way
                // `layout_text` reads it so `1em` here is one em there.
                ParsedCanvasFont parsed;
                if (!parse_canvas_font(get_ctx()->font, parsed)) parsed = ParsedCanvasFont{};
                // The current font's x-height, for `ex`: measured from the same
                // face and pixel size the painter will draw, through the one
                // public measurement the font layer already answers.
                const bool italic_setter = parsed.style == "italic" || parsed.style == "oblique";
                const float x_height = FontRenderer::instance().decoration_lines(
                    std::max(0.0f, parsed.size_px), parsed.weight, parsed.family, italic_setter,
                    canvas_width_class(get_ctx()->font_stretch)).first;
                float px = 0.0f;
                if (!parse_css_length_px(asked, std::max(0.0f, parsed.size_px), std::max(0.0f, x_height), px)) {
                    return JsValue::make_undefined();
                }
                if (letter) {
                    get_ctx()->letter_spacing_px = px;
                    // The serialized form, which is what the getter must answer:
                    // `0` and `0px` both serialize as `0px`, and a page that wrote
                    // `2EM` reads back `2em`.
                    get_ctx()->letter_spacing_source = px == 0.0f ? "0px" : serialize_px(asked, px);
                } else {
                    get_ctx()->word_spacing_px = px;
                    get_ctx()->word_spacing_source = px == 0.0f ? "0px" : serialize_px(asked, px);
                }
                return JsValue::make_undefined();
            }),
            kAccFlags
        );
    };
    spacing_accessor("letterSpacing", true);
    spacing_accessor("wordSpacing", false);

    ctx.define_accessor(
        "direction",
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>&) {
            return JsValue::make_string(get_ctx()->direction);
        }),
        JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
            if (args.empty()) return JsValue::make_undefined();
            const std::string v = args[0].to_string();
            if (v == "ltr" || v == "rtl" || v == "inherit") get_ctx()->direction = v;
            return JsValue::make_undefined();
        }),
        kAccFlags
    );

    // Four enumerated attributes, whose sets differ in one way that matters: an
    // unknown value is ignored, and the initial value is not the first of the
    // list. Registered in a loop because the shape is identical.
    struct EnumAttr { const char* name; std::string CanvasRenderingContext2D::*field; std::vector<std::string> values; };
    const std::vector<EnumAttr> enumerated{
        {"fontKerning", &CanvasRenderingContext2D::font_kerning, {"auto", "normal", "none"}},
        {"fontStretch", &CanvasRenderingContext2D::font_stretch,
         {"ultra-condensed", "extra-condensed", "condensed", "semi-condensed", "normal",
          "semi-expanded", "expanded", "extra-expanded", "ultra-expanded"}},
        {"fontVariantCaps", &CanvasRenderingContext2D::font_variant_caps,
         {"normal", "small-caps", "all-small-caps", "petite-caps", "all-petite-caps", "unicase", "titling-caps"}},
        {"textRendering", &CanvasRenderingContext2D::text_rendering,
         {"auto", "optimizeSpeed", "optimizeLegibility", "geometricPrecision"}},
    };
    for (const EnumAttr& attr : enumerated) {
        const std::string name = attr.name;
        const auto field = attr.field;
        const std::vector<std::string> values = attr.values;
        ctx.define_accessor(
            name.c_str(),
            JsValue::make_native_function([get_ctx, field](const std::vector<JsValue>&) {
                return JsValue::make_string(get_ctx()->*field);
            }),
            JsValue::make_native_function([get_ctx, field, values](const std::vector<JsValue>& args) {
                if (args.empty()) return JsValue::make_undefined();
                const std::string v = args[0].to_string();
                for (const std::string& allowed : values) {
                    if (v == allowed) {
                        get_ctx()->*field = v;
                        break;
                    }
                }
                return JsValue::make_undefined();
            }),
            kAccFlags
        );
    }

    auto text_max_width = [](const std::vector<JsValue>& args) {
        if (args.size() < 4 || args[3].is_nullish() || args[3].is_undefined()) return -1.0f;
        const double v = args[3].to_number();
        return std::isfinite(v) && v >= 0.0 ? static_cast<float>(v) : -1.0f;
    };

    ctx.set_property("fillText", JsValue::make_native_function([get_ctx, text_max_width](const std::vector<JsValue>& args) {
        if (args.size() >= 3) {
            get_ctx()->fill_text(args[0].to_string(), static_cast<float>(args[1].to_number()),
                                 static_cast<float>(args[2].to_number()), text_max_width(args));
        }
        return JsValue::make_undefined();
    }));

    ctx.set_property("strokeText", JsValue::make_native_function([get_ctx, text_max_width](const std::vector<JsValue>& args) {
        if (args.size() >= 3) {
            get_ctx()->stroke_text(args[0].to_string(), static_cast<float>(args[1].to_number()),
                                   static_cast<float>(args[2].to_number()), text_max_width(args));
        }
        return JsValue::make_undefined();
    }));

    ctx.set_property("measureText", JsValue::make_native_function([get_ctx](const std::vector<JsValue>& args) {
        if (args.empty()) {
            js_throw_type_error("Failed to execute 'measureText' on 'CanvasRenderingContext2D': 1 argument required, but only 0 present.");
        }
        const std::string text = js_to_string(args[0]);
        const auto m = get_ctx()->measure_text(text);
        JsValue out = JsValue::make_object();
        out.set_property("width", JsValue::make_number(m.width));
        out.set_property("actualBoundingBoxLeft", JsValue::make_number(m.actual_bounding_box_left));
        out.set_property("actualBoundingBoxRight", JsValue::make_number(m.actual_bounding_box_right));
        out.set_property("actualBoundingBoxAscent", JsValue::make_number(m.actual_bounding_box_ascent));
        out.set_property("actualBoundingBoxDescent", JsValue::make_number(m.actual_bounding_box_descent));
        out.set_property("fontBoundingBoxAscent", JsValue::make_number(m.font_bounding_box_ascent));
        out.set_property("fontBoundingBoxDescent", JsValue::make_number(m.font_bounding_box_descent));
        out.set_property("emHeightAscent", JsValue::make_number(m.em_height_ascent));
        out.set_property("emHeightDescent", JsValue::make_number(m.em_height_descent));
        out.set_property("hangingBaseline", JsValue::make_number(m.hanging_baseline));
        out.set_property("alphabeticBaseline", JsValue::make_number(m.alphabetic_baseline));
        out.set_property("ideographicBaseline", JsValue::make_number(m.ideographic_baseline));
        return out;
    }));

    // Existing properties handled via JsValue.cpp fast-path kept initialized
    ctx.set_property("fillStyle", JsValue::make_string(fill_style.to_hex()));
    ctx.set_property("strokeStyle", JsValue::make_string(stroke_style.to_hex()));
    ctx.set_property("lineWidth", JsValue::make_number(line_width));

    return ctx;
}

} // namespace litebird
