#include <cstdio>
#include "litebird/css/StyleResolver.hpp"
#include <unordered_set>
#include <algorithm>
#include "litebird/css/CssParser.hpp"
#include "litebird/css/Calc.hpp"
#include "litebird/css/GridGrammar.hpp"
#include "litebird/text/Bidi.hpp"
#include "litebird/css/CssText.hpp"
#include "litebird/dom/Selector.hpp"
#include "litebird/dom/ShadowRoot.hpp"
#include "litebird/css/ShadowParts.hpp"
#include "litebird/dom/FormState.hpp"
#include "litebird/dom/TableCellPadding.hpp"
#include "litebird/dom/TableLegacyHints.hpp"
#include "litebird/dom/Document.hpp"
#include <sstream>
#include <bit>
#include <cctype>
#include <cmath>
#include <climits>
#include <cstring>
#include <functional>

namespace litebird {

namespace {

void hash_combine(std::size_t& seed, std::size_t v) {
    seed ^= v + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2);
}

/// What `font-weight: bolder` and `font-weight: lighter` mean, given the weight
/// inherited from the parent.
///
/// CSS Fonts 4 §5.2.2 gives a table of nine steps, not `+100`. Inside a 700
/// heading, `bolder` asks for the boldest thing the family has (900) rather
/// than for 800, and inside a 300 caption, `bolder` asks for regular (400)
/// rather than for 400-by-arithmetic that happens to be the same number. The
/// table is the answer; the arithmetic is a coincidence on two of the nine.
int relative_font_weight(int inherited, bool bolder) {
    static constexpr int kSteps[] = {100, 200, 300, 400, 500, 600, 700, 800, 900};
    static constexpr int kBolder[] = {400, 400, 400, 700, 700, 900, 900, 900, 900};
    static constexpr int kLighter[] = {100, 100, 100, 100, 100, 400, 400, 700, 700};
    // The nearest step at or below the inherited weight: the table is written
    // for the nine weights and an inherited 850 is nearer 800 than 900 by CSS's
    // own reading of the scale (it is the 800 row).
    int step = 0;
    for (int i = 0; i < 9; ++i) {
        if (inherited >= kSteps[i]) step = i;
    }
    return bolder ? kBolder[step] : kLighter[step];
}

std::size_t hash_float(float f) {
    if (f == 0.0f) return 0u;
    if (f != f) return 0x7fc00000u;
    return static_cast<std::size_t>(std::bit_cast<uint32_t>(f));
}

void hash_edges(std::size_t& h, const EdgeSizes& e) {
    hash_combine(h, hash_float(e.top));
    hash_combine(h, hash_float(e.right));
    hash_combine(h, hash_float(e.bottom));
    hash_combine(h, hash_float(e.left));
}

void hash_color(std::size_t& h, const Color& c) {
    uint32_t packed = (static_cast<uint32_t>(c.r) << 24) |
                      (static_cast<uint32_t>(c.g) << 16) |
                      (static_cast<uint32_t>(c.b) << 8) |
                      static_cast<uint32_t>(c.a);
    hash_combine(h, packed);
}

bool ascii_iequals(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) != static_cast<unsigned char>(b[i])) {
            return false;
        }
    }
    return true;
}

bool parse_text_align(std::string_view val_lower, TextAlign& out) {
    if (ascii_iequals(val_lower, "left")) { out = TextAlign::Left; return true; }
    if (ascii_iequals(val_lower, "center")) { out = TextAlign::Center; return true; }
    if (ascii_iequals(val_lower, "right")) { out = TextAlign::Right; return true; }
    if (ascii_iequals(val_lower, "justify")) { out = TextAlign::Justify; return true; }
    if (ascii_iequals(val_lower, "start")) { out = TextAlign::Start; return true; }
    if (ascii_iequals(val_lower, "end")) { out = TextAlign::End; return true; }
    return false;
}

bool parse_direction(std::string_view val_lower, Direction& out) {
    if (ascii_iequals(val_lower, "ltr")) { out = Direction::Ltr; return true; }
    if (ascii_iequals(val_lower, "rtl")) { out = Direction::Rtl; return true; }
    return false;
}

bool parse_unicode_bidi(std::string_view val_lower, UnicodeBidi& out) {
    if (ascii_iequals(val_lower, "normal")) { out = UnicodeBidi::Normal; return true; }
    if (ascii_iequals(val_lower, "embed")) { out = UnicodeBidi::Embed; return true; }
    if (ascii_iequals(val_lower, "isolate")) { out = UnicodeBidi::Isolate; return true; }
    if (ascii_iequals(val_lower, "bidi-override")) { out = UnicodeBidi::BidiOverride; return true; }
    if (ascii_iequals(val_lower, "isolate-override")) { out = UnicodeBidi::IsolateOverride; return true; }
    if (ascii_iequals(val_lower, "plaintext")) { out = UnicodeBidi::Plaintext; return true; }
    return false;
}

bool parse_white_space(std::string_view val_lower, WhiteSpace& out) {
    if (ascii_iequals(val_lower, "normal")) { out = WhiteSpace::Normal; return true; }
    if (ascii_iequals(val_lower, "nowrap")) { out = WhiteSpace::Nowrap; return true; }
    if (ascii_iequals(val_lower, "pre")) { out = WhiteSpace::Pre; return true; }
    if (ascii_iequals(val_lower, "pre-wrap")) { out = WhiteSpace::PreWrap; return true; }
    if (ascii_iequals(val_lower, "pre-line")) { out = WhiteSpace::PreLine; return true; }
    if (ascii_iequals(val_lower, "break-spaces")) { out = WhiteSpace::BreakSpaces; return true; }
    return false;
}

bool parse_vertical_align(std::string_view val_lower, VerticalAlign& out) {
    if (ascii_iequals(val_lower, "baseline")) { out = VerticalAlign::Baseline; return true; }
    if (ascii_iequals(val_lower, "top")) { out = VerticalAlign::Top; return true; }
    if (ascii_iequals(val_lower, "bottom")) { out = VerticalAlign::Bottom; return true; }
    if (ascii_iequals(val_lower, "middle")) { out = VerticalAlign::Middle; return true; }
    if (ascii_iequals(val_lower, "text-top")) { out = VerticalAlign::TextTop; return true; }
    if (ascii_iequals(val_lower, "text-bottom")) { out = VerticalAlign::TextBottom; return true; }
    if (ascii_iequals(val_lower, "sub")) { out = VerticalAlign::Sub; return true; }
    if (ascii_iequals(val_lower, "super")) { out = VerticalAlign::Super; return true; }
    return false;
}

bool parse_text_decoration(std::string_view val_lower, TextDecoration& out) {
    std::string_view trimmed = css_trim_view(val_lower);
    if (ascii_iequals(trimmed, "none")) {
        out = TextDecoration::None;
        return true;
    }
    TextDecoration mask = TextDecoration::None;
    bool any = false;
    std::size_t i = 0;
    while (i < trimmed.size()) {
        while (i < trimmed.size() && std::isspace(static_cast<unsigned char>(trimmed[i]))) ++i;
        std::size_t start = i;
        while (i < trimmed.size() && !std::isspace(static_cast<unsigned char>(trimmed[i]))) ++i;
        if (i > start) {
            std::string_view tok = trimmed.substr(start, i - start);
            if (ascii_iequals(tok, "underline")) { mask |= TextDecoration::Underline; any = true; }
            else if (ascii_iequals(tok, "line-through")) { mask |= TextDecoration::LineThrough; any = true; }
            else if (ascii_iequals(tok, "overline")) { mask |= TextDecoration::Overline; any = true; }
            else if (ascii_iequals(tok, "none")) { any = true; }
        }
    }
    if (!any) return false;
    out = mask;
    return true;
}

// `text-underline-position` (CSS Text Decoration 4 §3.1): `auto`, or a set of
// `from-font` / `under` and `left` / `right` in any order, at most one of each
// pair. `left` or `right` alone means `auto`. Anything else is refused.
bool parse_underline_position(std::string_view val, UnderlinePosition& out) {
    std::string low(css_trim_view(val));
    for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (low == "auto") { out = UnderlinePosition::Auto; return true; }
    bool from_font = false;
    bool under = false;
    bool side = false;
    std::size_t words = 0;
    std::size_t at = 0;
    while (at < low.size()) {
        while (at < low.size() && std::isspace(static_cast<unsigned char>(low[at]))) ++at;
        if (at >= low.size()) break;
        std::size_t end = at;
        while (end < low.size() && !std::isspace(static_cast<unsigned char>(low[end]))) ++end;
        const std::string_view word(low.data() + at, end - at);
        at = end;
        ++words;
        if (word == "from-font") {
            if (from_font || under) return false;
            from_font = true;
        } else if (word == "under") {
            if (from_font || under) return false;
            under = true;
        } else if (word == "left" || word == "right") {
            if (side) return false;
            side = true;
        } else {
            return false;
        }
    }
    if (words == 0 || words > 2) return false;
    out = under ? UnderlinePosition::Under : from_font ? UnderlinePosition::FromFont : UnderlinePosition::Auto;
    return true;
}

// `text-decoration-style` keyword (CSS Text Decoration 3 §2.2).
bool parse_text_decoration_style(std::string_view val_lower, TextDecorationStyle& out) {
    std::string_view t = css_trim_view(val_lower);
    if (ascii_iequals(t, "solid")) out = TextDecorationStyle::Solid;
    else if (ascii_iequals(t, "double")) out = TextDecorationStyle::Double;
    else if (ascii_iequals(t, "dotted")) out = TextDecorationStyle::Dotted;
    else if (ascii_iequals(t, "dashed")) out = TextDecorationStyle::Dashed;
    else if (ascii_iequals(t, "wavy")) out = TextDecorationStyle::Wavy;
    else return false;
    return true;
}

// The words of a declaration value: split at white space outside parentheses,
// so `rgb(0 0 0)` and `color-mix(...)` stay one word.
std::vector<std::string_view> split_decoration_words(std::string_view text) {
    std::vector<std::string_view> words;
    int depth = 0;
    std::size_t start = std::string_view::npos;
    for (std::size_t i = 0; i <= text.size(); ++i) {
        const bool end = i == text.size();
        const char c = end ? ' ' : text[i];
        if (!end && c == '(') ++depth;
        if (!end && c == ')' && depth > 0) --depth;
        if (end || (depth == 0 && std::isspace(static_cast<unsigned char>(c)))) {
            if (start != std::string_view::npos) words.push_back(text.substr(start, i - start));
            start = std::string_view::npos;
        } else if (start == std::string_view::npos) {
            start = i;
        }
    }
    return words;
}

bool parse_visibility(std::string_view val_lower, Visibility& out) {
    if (ascii_iequals(val_lower, "visible")) { out = Visibility::Visible; return true; }
    if (ascii_iequals(val_lower, "hidden")) { out = Visibility::Hidden; return true; }
    if (ascii_iequals(val_lower, "collapse")) { out = Visibility::Collapse; return true; }
    return false;
}

bool parse_gradient_angle_or_side(std::string_view part, float& out_deg) {
    std::string_view s = css_trim_view(part);
    if (s.empty()) return false;
    std::string lower(s);
    for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    // Direction keywords: `to <side-or-corner>` (CSS Images 3 §3.4.1).
    if (lower.rfind("to ", 0) == 0) {
        std::vector<std::string> words;
        std::size_t i = 3;
        while (i < lower.size()) {
            while (i < lower.size() && std::isspace(static_cast<unsigned char>(lower[i]))) ++i;
            std::size_t start = i;
            while (i < lower.size() && !std::isspace(static_cast<unsigned char>(lower[i]))) ++i;
            if (i > start) words.push_back(lower.substr(start, i - start));
        }
        if (words.size() == 1) {
            if (words[0] == "top") { out_deg = 0.0f; return true; }
            if (words[0] == "right") { out_deg = 90.0f; return true; }
            if (words[0] == "bottom") { out_deg = 180.0f; return true; }
            if (words[0] == "left") { out_deg = 270.0f; return true; }
            return false;
        }
        if (words.size() == 2) {
            bool top = (words[0] == "top" || words[1] == "top");
            bool bottom = (words[0] == "bottom" || words[1] == "bottom");
            bool left = (words[0] == "left" || words[1] == "left");
            bool right = (words[0] == "right" || words[1] == "right");
            if ((top || bottom) && (left || right)) {
                if (top && right) out_deg = 45.0f;
                else if (bottom && right) out_deg = 135.0f;
                else if (bottom && left) out_deg = 225.0f;
                else out_deg = 315.0f;
                return true;
            }
        }
        return false;
    }

    // Angle units: deg, rad, grad, turn (and bare 0).
    auto ends_with = [](const std::string& str, const char* suffix) {
        const std::size_t slen = std::strlen(suffix);
        return str.size() > slen && str.compare(str.size() - slen, slen, suffix) == 0;
    };
    float scale = 0.0f;
    std::string num_str;
    if (ends_with(lower, "deg")) { scale = 1.0f; num_str = lower.substr(0, lower.size() - 3); }
    else if (ends_with(lower, "grad")) { scale = 0.9f; num_str = lower.substr(0, lower.size() - 4); }
    else if (ends_with(lower, "rad")) { scale = 180.0f / 3.14159265358979323846f; num_str = lower.substr(0, lower.size() - 3); }
    else if (ends_with(lower, "turn")) { scale = 360.0f; num_str = lower.substr(0, lower.size() - 4); }
    else if (lower == "0") { out_deg = 0.0f; return true; }
    else return false;

    try {
        std::size_t pos = 0;
        float v = std::stof(num_str, &pos);
        if (pos != num_str.size() || !std::isfinite(v)) return false;
        out_deg = v * scale;
        return true;
    } catch (...) {
        return false;
    }
}

/// The URL inside a `url(...)` token: the text between the parentheses with
/// surrounding whitespace trimmed and one pair of matching quotes stripped.
/// An unquoted URL runs to the closing parenthesis.
std::string parse_css_url_value(std::string_view raw) {
    const size_t open = raw.find('(');
    if (open == std::string_view::npos) return {};
    if (raw.back() != ')') return {};
    std::string_view inner = raw.substr(open + 1, raw.size() - open - 2);
    // Trim ASCII whitespace.
    auto is_space = [](char c) {
        return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
    };
    while (!inner.empty() && is_space(inner.front())) inner.remove_prefix(1);
    while (!inner.empty() && is_space(inner.back())) inner.remove_suffix(1);
    if (inner.size() >= 2 && (inner.front() == '"' || inner.front() == '\'') && inner.back() == inner.front()) {
        inner = inner.substr(1, inner.size() - 2);
    }
    return std::string(inner);
}

/// The comma-separated items of a value, split only at commas outside
/// parentheses, so `linear-gradient(red, blue), none` is two items. Each item
/// is trimmed of the spaces around it.
std::vector<std::string> split_top_level_commas(std::string_view value) {
    std::vector<std::string> items;
    std::string current;
    int depth = 0;
    for (char c : value) {
        if (c == '(') depth++;
        if (c == ')' && depth > 0) depth--;
        if (c == ',' && depth == 0) {
            items.push_back(current);
            current.clear();
            continue;
        }
        current.push_back(c);
    }
    items.push_back(current);
    for (auto& item : items) {
        std::string_view v(item);
        while (!v.empty() && std::isspace(static_cast<unsigned char>(v.front()))) v.remove_prefix(1);
        while (!v.empty() && std::isspace(static_cast<unsigned char>(v.back()))) v.remove_suffix(1);
        item = std::string(v);
    }
    return items;
}

/// One axis keyword of `background-repeat` (CSS Backgrounds 3 §3.4).
bool parse_background_repeat_axis(std::string_view token, BackgroundRepeatAxis& out) {
    if (token == "repeat") { out = BackgroundRepeatAxis::Repeat; return true; }
    if (token == "space") { out = BackgroundRepeatAxis::Space; return true; }
    if (token == "round") { out = BackgroundRepeatAxis::Round; return true; }
    if (token == "no-repeat") { out = BackgroundRepeatAxis::NoRepeat; return true; }
    return false;
}

bool parse_background_repeat(std::string_view val_lower, BackgroundRepeat& out) {
    // A single keyword, or the two-token form that means one-axis tiling.
    if (val_lower == "repeat") { out = BackgroundRepeat::Repeat; return true; }
    if (val_lower == "repeat-x") { out = BackgroundRepeat::RepeatX; return true; }
    if (val_lower == "repeat-y") { out = BackgroundRepeat::RepeatY; return true; }
    if (val_lower == "no-repeat") { out = BackgroundRepeat::NoRepeat; return true; }
    std::string_view first, second;
    const size_t space = val_lower.find_first_of(" \t\n\r\f");
    if (space == std::string_view::npos) return false;
    first = val_lower.substr(0, space);
    second = css_trim_view(val_lower.substr(space));
    if (first == "repeat" && second == "no-repeat") { out = BackgroundRepeat::RepeatX; return true; }
    if (first == "no-repeat" && second == "repeat") { out = BackgroundRepeat::RepeatY; return true; }
    return false;
}

/// The two axes `background-repeat` was written as (CSS Backgrounds 3 §3.4).
///
/// `repeat-x` and `repeat-y` are the shorthands for a pair, not axis words of
/// their own: `repeat-x` is `repeat no-repeat`, horizontal first. A single
/// keyword gives both axes the same value.
bool parse_background_repeat_axes(std::string_view val_lower, BackgroundRepeatAxes& out) {
    if (val_lower == "repeat-x") {
        out = {BackgroundRepeatAxis::Repeat, BackgroundRepeatAxis::NoRepeat};
        return true;
    }
    if (val_lower == "repeat-y") {
        out = {BackgroundRepeatAxis::NoRepeat, BackgroundRepeatAxis::Repeat};
        return true;
    }
    BackgroundRepeatAxis both{};
    if (parse_background_repeat_axis(val_lower, both) && val_lower != "repeat-x" &&
        val_lower != "repeat-y") {
        out = {both, both};
        return true;
    }
    const size_t space = val_lower.find_first_of(" \t\n\r\f");
    if (space == std::string_view::npos) return false;
    const std::string_view first = css_trim_view(val_lower.substr(0, space));
    const std::string_view second = css_trim_view(val_lower.substr(space));
    BackgroundRepeatAxis x{}, y{};
    if (!parse_background_repeat_axis(first, x)) return false;
    // A single trailing keyword is the horizontal one, and the vertical axis
    // takes the same value (CSS Backgrounds 3 §3.4: "if two values are
    // given ... if only one is given, the second is assumed to be the same").
    if (second.empty()) { out = {x, x}; return true; }
    if (!parse_background_repeat_axis(second, y)) return false;
    out = {x, y};
    return true;
}

/// The one value CSSOM's computed `background-repeat` keeps for a pair of axes
/// (CSS Backgrounds 3 §3.4; Chromium 158 reads them all back this way).
///
///     repeat repeat       repeat        no-repeat no-repeat   no-repeat
///     space space         space         round round           round
///     repeat no-repeat    repeat-x      no-repeat repeat      repeat-y
///
/// `space repeat` and `round no-repeat` take a value the four older keywords
/// cannot spell, and are the pair itself; that is not a loss, only the axis
/// enum's smaller alphabet, and so is every pair with `space` or `round` on an
/// axis. The landing session measured the two that `main` and this disagreed
/// on (8 December 2026): `repeat repeat` computes `repeat`, not the pair, and a
/// list is as long as the list of images.
BackgroundRepeat collapse_repeat(const BackgroundRepeatAxes& axes) {
    if (axes.x == axes.y) {
        if (axes.x == BackgroundRepeatAxis::NoRepeat) return BackgroundRepeat::NoRepeat;
        if (axes.x == BackgroundRepeatAxis::Repeat) return BackgroundRepeat::Repeat;
        return BackgroundRepeat::Repeat;   // `space space` / `round round`: no enum spelling
    }
    if (axes.x == BackgroundRepeatAxis::Repeat && axes.y == BackgroundRepeatAxis::NoRepeat) {
        return BackgroundRepeat::RepeatX;
    }
    if (axes.x == BackgroundRepeatAxis::NoRepeat && axes.y == BackgroundRepeatAxis::Repeat) {
        return BackgroundRepeat::RepeatY;
    }
    // `space` or `round` on one axis: not one of the four older values.
    return BackgroundRepeat::Repeat;
}

/// One component of `background-position` (or `background-size`). A keyword
/// is the percentage it names; a length is px; a percentage is itself. `auto`
/// is only valid for size and is reported through `out.auto_size`.
bool parse_background_component(std::string_view token, BackgroundComponent& out) {
    if (token == "center") { out = {50.0f, true, false}; return true; }
    if (token == "left" || token == "top") { out = {0.0f, true, false}; return true; }
    if (token == "right" || token == "bottom") { out = {100.0f, true, false}; return true; }
    if (token == "auto") { out = {0.0f, false, true}; return true; }
    if (token.empty()) return false;
    if (token.back() == '%') {
        try {
            const float v = std::stof(std::string(token.substr(0, token.size() - 1)));
            if (!std::isfinite(v)) return false;
            out = {v, true, false};
            return true;
        } catch (...) { return false; }
    }
    // A `<length>`: px, or the unitless zero the grammar permits. Other
    // units (em, %, calc()) are the row's remaining item.
    std::string_view number = token;
    bool has_px = false;
    if (number.size() > 2 && number.substr(number.size() - 2) == "px") {
        number.remove_suffix(2);
        has_px = true;
    } else if (number != "0") {
        return false;
    }
    if (number.empty() || number.find_first_not_of("-+.0123456789") != std::string_view::npos) return false;
    try {
        const float v = std::stof(std::string(number));
        if (!std::isfinite(v)) return false;
        out = {v, false, false};
        return true;
    } catch (...) { return false; }
}

bool parse_background_position(std::string_view val, BackgroundComponent& x, BackgroundComponent& y) {
    std::vector<std::string_view> tokens;
    std::string_view s = css_trim_view(val);
    while (!s.empty()) {
        const size_t space = s.find_first_of(" \t\n\r\f");
        if (space == std::string_view::npos) { tokens.push_back(s); break; }
        tokens.push_back(s.substr(0, space));
        s = css_trim_view(s.substr(space));
    }
    if (tokens.empty() || tokens.size() > 4) return false;
    // CSS Backgrounds 3 §3.6's three- and four-value grammar (Phase 952): each
    // offset follows the edge keyword it is measured from — `right 25px bottom
    // 25%` is 25px in from the right edge and 25% up from the bottom. The two
    // axes may be written in either order, so each edge keyword is read where
    // its axis places them, not by position.
    if (tokens.size() >= 3) {
        struct Edge { const char* word; bool horizontal; bool far; };
        static const Edge edges[] = {{"left", true, false}, {"right", true, true},
                                     {"top", false, false}, {"bottom", false, true}};
        bool have_x = false, have_y = false;
        BackgroundComponent vx{}, vy{};
        for (std::size_t i = 0; i < tokens.size(); ++i) {
            const Edge* edge = nullptr;
            for (const Edge& e : edges) {
                if (tokens[i] == e.word) { edge = &e; break; }
            }
            if (edge) {
                if (edge->horizontal) {
                    if (have_x) return false;
                    // The offset after the edge keyword, if there is one and it
                    // is not the other axis's edge keyword.
                    vx = BackgroundComponent{edge->far ? 100.0f : 0.0f, true, false};
                    if (i + 1 < tokens.size()) {
                        BackgroundComponent offset{};
                        bool is_edge = false;
                        for (const Edge& other : edges) if (tokens[i + 1] == other.word) is_edge = true;
                        if (!is_edge && tokens[i + 1] != "center") {
                            if (!parse_background_component(tokens[i + 1], offset) || offset.auto_size) return false;
                            // Measured in from the edge: `right 25px` is 25px
                            // back from 100%, and `left 25px` is 25px forward
                            // from 0%.
                            vx = offset;
                            vx.far_edge = edge->far;
                            ++i;
                        }
                    }
                    have_x = true;
                } else {
                    if (have_y) return false;
                    vy = BackgroundComponent{edge->far ? 100.0f : 0.0f, true, false};
                    if (i + 1 < tokens.size()) {
                        BackgroundComponent offset{};
                        bool is_edge = false;
                        for (const Edge& other : edges) if (tokens[i + 1] == other.word) is_edge = true;
                        if (!is_edge && tokens[i + 1] != "center") {
                            if (!parse_background_component(tokens[i + 1], offset) || offset.auto_size) return false;
                            vy = offset;
                            vy.far_edge = edge->far;
                            ++i;
                        }
                    }
                    have_y = true;
                }
                continue;
            }
            if (tokens[i] == "center") continue;
            // A bare value where an edge keyword was expected belongs to the
            // axis that has none yet (the `x y` form with an edge on one axis).
            return false;
        }
        if (!have_x && !have_y) return false;
        x = have_x ? vx : BackgroundComponent{50.0f, true, false};
        y = have_y ? vy : BackgroundComponent{50.0f, true, false};
        return true;
    }
    // `top`/`bottom` name the y axis: if the first token is one of them and
    // there are two tokens, they arrive y-first.
    BackgroundComponent first{}, second{};
    if (!parse_background_component(tokens[0], first)) return false;
    if (tokens.size() == 1) {
        const bool y_only = tokens[0] == "top" || tokens[0] == "bottom";
        x = y_only ? BackgroundComponent{50.0f, true, false} : first;
        y = y_only ? first : BackgroundComponent{50.0f, true, false};
        return true;
    }
    if (!parse_background_component(tokens[1], second)) return false;
    if (tokens[0] == "top" || tokens[0] == "bottom") {
        y = first;
        x = (tokens[1] == "left" || tokens[1] == "right") ? second
            : BackgroundComponent{second.value, second.percent, second.auto_size};
        if (tokens[1] == "center") x = {50.0f, true, false};
        return true;
    }
    x = first;
    y = second;
    return true;
}

bool parse_background_size(std::string_view val, BackgroundSizeMode& mode, BackgroundComponent& w, BackgroundComponent& h) {
    std::string_view s = css_trim_view(val);
    if (s == "cover") { mode = BackgroundSizeMode::Cover; return true; }
    if (s == "contain") { mode = BackgroundSizeMode::Contain; return true; }
    std::vector<std::string_view> tokens;
    while (!s.empty()) {
        const size_t space = s.find_first_of(" \t\n\r\f");
        if (space == std::string_view::npos) { tokens.push_back(s); break; }
        tokens.push_back(s.substr(0, space));
        s = css_trim_view(s.substr(space));
    }
    if (tokens.empty() || tokens.size() > 2) return false;
    BackgroundComponent first{}, second{};
    if (!parse_background_component(tokens[0], first)) return false;
    if (tokens[0] == "cover" || tokens[0] == "contain") return false;
    if (tokens.size() == 2) {
        if (!parse_background_component(tokens[1], second)) return false;
    } else {
        second = {0.0f, false, true}; // one value: the height is `auto`
    }
    if (first.auto_size && second.auto_size) {
        mode = BackgroundSizeMode::Auto;
        return true;
    }
    mode = BackgroundSizeMode::Explicit;
    w = first;
    h = second;
    return true;
}

/// Splits a gradient's parenthesised interior into top-level comma-separated
/// arguments (respecting parentheses in rgb()/rgba()).
static bool split_gradient_args(std::string_view inner, std::vector<std::string_view>& parts) {
    int depth = 0;
    std::size_t start = 0;
    for (std::size_t i = 0; i < inner.size(); ++i) {
        char c = inner[i];
        if (c == '(') ++depth;
        else if (c == ')') --depth;
        else if (c == ',' && depth == 0) {
            parts.push_back(css_trim_view(inner.substr(start, i - start)));
            start = i + 1;
        }
    }
    if (depth != 0) return false;
    parts.push_back(css_trim_view(inner.substr(start)));
    return true;
}

/// One colour stop: a colour and an optional percentage position.
static bool parse_gradient_stop(std::string_view p, Color current_color, bool dark_scheme, GradientStop& stop) {
    if (p.empty()) return false;
    // Split stop into color token (may contain parenthesized args) and optional percentage.
    std::vector<std::string_view> toks;
    int d = 0;
    std::size_t ts = 0;
    bool in_tok = false;
    for (std::size_t k = 0; k < p.size(); ++k) {
        char c = p[k];
        if (c == '(') { ++d; if (!in_tok) { ts = k; in_tok = true; } }
        else if (c == ')') { --d; }
        else if (std::isspace(static_cast<unsigned char>(c)) && d == 0) {
            if (in_tok) { toks.push_back(p.substr(ts, k - ts)); in_tok = false; }
        } else if (!in_tok) {
            ts = k;
            in_tok = true;
        }
    }
    if (in_tok) toks.push_back(p.substr(ts));
    if (toks.empty() || toks.size() > 2) return false;

    Color c;
    if (!Color::try_parse(std::string(toks[0]), c, current_color, dark_scheme)) return false;
    stop.color = c;
    if (toks.size() == 2) {
        std::string_view pos_tok = toks[1];
        if (pos_tok.empty() || pos_tok.back() != '%') return false;
        try {
            std::string num(pos_tok.substr(0, pos_tok.size() - 1));
            std::size_t consumed = 0;
            float pct = std::stof(num, &consumed);
            if (consumed != num.size() || !std::isfinite(pct)) return false;
            stop.position = pct / 100.0f;
        } catch (...) {
            return false;
        }
    }
    return true;
}

/// CSS Images 3 §3.4.3 color stop fixup, shared by the linear and radial
/// grammars: clamps the ends, walks the list non-decreasing, and spreads
/// unpinned stops evenly between their pinned neighbours.
static void fixup_gradient_stops(std::vector<GradientStop>& stops) {
    if (stops.front().position < 0.0f) stops.front().position = 0.0f;
    if (stops.back().position < 0.0f) stops.back().position = 1.0f;
    float max_so_far = stops.front().position;
    for (std::size_t i = 1; i < stops.size(); ++i) {
        if (stops[i].position >= 0.0f) {
            if (stops[i].position < max_so_far) stops[i].position = max_so_far;
            max_so_far = stops[i].position;
        }
    }
    std::size_t i = 0;
    while (i < stops.size()) {
        if (stops[i].position >= 0.0f) { ++i; continue; }
        std::size_t start_missing = i;
        while (i < stops.size() && stops[i].position < 0.0f) ++i;
        const float p0 = stops[start_missing - 1].position;
        const float p1 = stops[i].position;
        const std::size_t count = i - start_missing + 1;
        for (std::size_t k = 0; k < i - start_missing; ++k) {
            stops[start_missing + k].position =
                p0 + (p1 - p0) * (static_cast<float>(k + 1) / static_cast<float>(count));
        }
    }
}

/// CSS Images 3 §3.4.4: a repeating gradient repeats its stop list with a
/// period of the last stop's position minus the first's, tiled across the
/// gradient line. The §3.4.3 fixup must have run first: it made the stops
/// non-decreasing, so consecutive tiles abut exactly — a tile's last stop
/// sits at the position the next tile's first stop is shifted to — and
/// the painter's own clamping of the line's ends gives the extremes the
/// first and last stop colours, as the specification has it. A zero or
/// negative period — every stop pinned to one position — is a solid paint
/// of the last stop's colour, written as two stops so the painter sees an
/// ordinary gradient.
static void tile_gradient_stops(std::vector<GradientStop>& stops) {
    const float first_pos = stops.front().position;
    const float last_pos = stops.back().position;
    const float period = last_pos - first_pos;
    if (period <= 0.0f) {
        const Color solid = stops.back().color;
        stops.clear();
        GradientStop head;
        head.color = solid;
        head.position = 0.0f;
        GradientStop tail;
        tail.color = solid;
        tail.position = 1.0f;
        stops.push_back(head);
        stops.push_back(tail);
        return;
    }
    std::vector<GradientStop> tiled;
    const int k_min = static_cast<int>(std::floor((0.0f - last_pos) / period));
    const int k_max = static_cast<int>(std::ceil((1.0f - first_pos) / period));
    tiled.reserve(static_cast<std::size_t>(k_max - k_min + 1) * stops.size());
    for (int k = k_min; k <= k_max; ++k) {
        const float shift = static_cast<float>(k) * period;
        for (const GradientStop& stop : stops) {
            GradientStop shifted = stop;
            shifted.position = stop.position + shift;
            tiled.push_back(shifted);
        }
    }
    stops = std::move(tiled);
}

bool parse_linear_gradient(std::string_view raw, Color current_color, bool dark_scheme, LinearGradient& out) {
    std::string_view s = css_trim_view(raw);
    // The repeating form's argument grammar is the plain form's whole (CSS
    // Images 3 §3.4.4); only the prefix differs, and the repetition is baked
    // into the stop list at the end of this function, so the painter is
    // handed an ordinary gradient that already repeats.
    constexpr std::string_view prefix = "linear-gradient(";
    constexpr std::string_view repeating_prefix = "repeating-linear-gradient(";
    bool repeating = false;
    std::size_t plen = 0;
    auto has_prefix = [](std::string_view v, std::string_view p) {
        if (v.size() <= p.size() + 1) return false;
        for (std::size_t i = 0; i < p.size(); ++i) {
            if (static_cast<char>(std::tolower(static_cast<unsigned char>(v[i]))) != p[i]) return false;
        }
        return true;
    };
    if (has_prefix(s, repeating_prefix)) {
        repeating = true;
        plen = repeating_prefix.size();
    } else if (has_prefix(s, prefix)) {
        plen = prefix.size();
    } else {
        return false;
    }
    if (s.back() != ')') return false;
    std::string_view inner = s.substr(plen, s.size() - plen - 1);

    std::vector<std::string_view> parts;
    if (!split_gradient_args(inner, parts) || parts.size() < 2) return false;

    LinearGradient grad;
    std::size_t stop_idx = 0;
    float angle = 180.0f;
    if (parse_gradient_angle_or_side(parts[0], angle)) {
        grad.angle_deg = angle;
        stop_idx = 1;
    }
    if (parts.size() - stop_idx < 2) return false;

    for (std::size_t i = stop_idx; i < parts.size(); ++i) {
        GradientStop stop;
        if (!parse_gradient_stop(parts[i], current_color, dark_scheme, stop)) return false;
        grad.stops.push_back(stop);
    }

    fixup_gradient_stops(grad.stops);
    if (repeating) tile_gradient_stops(grad.stops);

    out = std::move(grad);
    return true;
}

/// `radial-gradient()` and `repeating-radial-gradient()` (CSS Images 3
/// §3.5): an optional first argument carries the ending shape, the size and
/// the `at` position, and the rest are the colour stops. The concrete centre
/// and radii are computed from the painting box by the painter; the style
/// stores the abstract spec.
bool parse_radial_gradient(std::string_view raw, Color current_color, bool dark_scheme, RadialGradient& out) {
    std::string_view s = css_trim_view(raw);
    constexpr std::string_view prefix = "radial-gradient(";
    constexpr std::string_view repeating_prefix = "repeating-radial-gradient(";
    bool repeating = false;
    std::size_t plen = 0;
    auto has_prefix = [](std::string_view v, std::string_view p) {
        if (v.size() <= p.size() + 1) return false;
        for (std::size_t i = 0; i < p.size(); ++i) {
            if (static_cast<char>(std::tolower(static_cast<unsigned char>(v[i]))) != p[i]) return false;
        }
        return true;
    };
    if (has_prefix(s, repeating_prefix)) {
        repeating = true;
        plen = repeating_prefix.size();
    } else if (has_prefix(s, prefix)) {
        plen = prefix.size();
    } else {
        return false;
    }
    if (s.back() != ')') return false;
    std::string_view inner = s.substr(plen, s.size() - plen - 1);

    std::vector<std::string_view> parts;
    if (!split_gradient_args(inner, parts) || parts.size() < 2) return false;

    RadialGradient grad;
    std::size_t stop_idx = 0;

    // The optional first argument: `<shape> || <size> &&? [at <position>]`,
    // tokenised by spaces. It is present when the first argument starts with
    // a shape word, a size keyword, or `at` — a stop begins with a colour.
    auto first_token_is = [&parts](std::initializer_list<std::string_view> words) {
        const std::string_view p0 = parts[0];
        const std::size_t space = p0.find_first_of(" \t\n\r\f");
        std::string head((space == std::string_view::npos) ? p0 : p0.substr(0, space));
        for (char& c : head) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        for (const std::string_view w : words) {
            if (head == w) return true;
        }
        return false;
    };
    const bool has_spec = first_token_is({"circle", "ellipse", "closest-side",
                                          "closest-corner", "farthest-side",
                                          "farthest-corner", "at"});
    if (has_spec) {
        stop_idx = 1;
        // Tokenise the whole first argument; walk shape, size, radii and
        // `at`. The tokens are owned strings: a string_view into `lower`
        // would dangle the moment the iteration's temporary died.
        std::vector<std::string> toks;
        {
            std::string_view rest = parts[0];
            while (!rest.empty()) {
                const std::size_t space = rest.find_first_of(" \t\n\r\f");
                const std::string_view tok = (space == std::string_view::npos)
                    ? rest : rest.substr(0, space);
                std::string lower(tok);
                for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                toks.push_back(std::move(lower));
                rest = (space == std::string_view::npos) ? std::string_view()
                    : css_trim_view(rest.substr(space + 1));
            }
        }
        std::size_t k = 0;
        bool explicit_seen = false;
        bool at_seen = false;
        bool shape_word_seen = false;
        bool size_keyword_seen = false;
        while (k < toks.size()) {
            const std::string_view tok = toks[k];
            if (tok == "circle" || tok == "ellipse") {
                if (explicit_seen || shape_word_seen) return false;  // radii fix the shape; the word says it once
                grad.shape = (tok == "circle") ? RadialShape::Circle : RadialShape::Ellipse;
                shape_word_seen = true;
                ++k;
            } else if (tok == "closest-side" || tok == "closest-corner" ||
                       tok == "farthest-side" || tok == "farthest-corner") {
                if (explicit_seen || size_keyword_seen) return false;
                size_keyword_seen = true;
                grad.size = tok == "closest-side" ? RadialSize::ClosestSide
                    : tok == "closest-corner" ? RadialSize::ClosestCorner
                    : tok == "farthest-side" ? RadialSize::FarthestSide
                    : RadialSize::FarthestCorner;
                ++k;
            } else if (tok == "at") {
                // The position is the rest of the argument: one or two
                // components in `parse_background_position`'s grammar.
                if (at_seen || k + 1 >= toks.size()) return false;
                std::string pos_val;
                for (std::size_t j = k + 1; j < toks.size(); ++j) {
                    if (j > k + 1) pos_val += ' ';
                    pos_val += std::string(toks[j]);
                }
                BackgroundComponent px, py;
                if (!parse_background_position(pos_val, px, py)) return false;
                if (px.auto_size || py.auto_size) return false;
                grad.pos_x = px.percent ? px.value / 100.0f : px.value;
                grad.pos_y = py.percent ? py.value / 100.0f : py.value;
                grad.pos_x_percent = px.percent;
                grad.pos_y_percent = py.percent;
                at_seen = true;
                k = toks.size();
            } else {
                // An explicit radius: a px length, the unitless zero, or a
                // percentage of the box's dimension. One makes the shape a
                // circle, two an ellipse (§3.5.2).
                auto radius_of = [](std::string_view v, bool& percent, float& out) -> bool {
                    if (v.empty()) return false;
                    if (v.back() == '%') {
                        std::string num(v.substr(0, v.size() - 1));
                        try {
                            std::size_t consumed = 0;
                            const float val = std::stof(num, &consumed);
                            if (consumed != num.size() || !std::isfinite(val)) return false;
                            percent = true;
                            out = val;
                            return true;
                        } catch (...) { return false; }
                    }
                    std::string_view number = v;
                    if (number.size() > 2 && number.substr(number.size() - 2) == "px") {
                        number.remove_suffix(2);
                    } else if (number != "0") {
                        return false;
                    }
                    if (number.empty() ||
                        number.find_first_not_of("-+.0123456789") != std::string_view::npos) return false;
                    try {
                        const float val = std::stof(std::string(number));
                        if (!std::isfinite(val)) return false;
                        percent = false;
                        out = val;
                        return true;
                    } catch (...) { return false; }
                };
                if (size_keyword_seen) return false;  // a keyword and radii do not mix (§3.5.2)
                bool percent = false;
                float radius = 0.0f;
                if (!radius_of(toks[k], percent, radius)) return false;
                if (!explicit_seen) {
                    grad.radius_x = radius;
                    grad.radius_x_percent = percent;
                    grad.size = RadialSize::Explicit;
                    if (shape_word_seen) {
                        // `circle` takes one length radius; `ellipse` wants
                        // two (and refuses a lone length, which fails the
                        // second-radius check by never arriving).
                        if (grad.shape == RadialShape::Circle && percent) return false;
                    } else {
                        // No shape word: one radius is a circle, two an
                        // ellipse; a percentage radius names an ellipse.
                        grad.shape = percent ? RadialShape::Ellipse : RadialShape::Circle;
                    }
                    explicit_seen = true;
                } else {
                    if (grad.shape == RadialShape::Circle) return false;  // a circle takes one radius
                    grad.shape = RadialShape::Ellipse;
                    grad.radius_y = radius;
                    grad.radius_y_percent = percent;
                }
                ++k;
            }
        }
    }

    if (parts.size() - stop_idx < 2) return false;
    for (std::size_t i = stop_idx; i < parts.size(); ++i) {
        GradientStop stop;
        if (!parse_gradient_stop(parts[i], current_color, dark_scheme, stop)) return false;
        grad.stops.push_back(stop);
    }
    fixup_gradient_stops(grad.stops);
    if (repeating) tile_gradient_stops(grad.stops);

    out = std::move(grad);
    return true;
}

/// `conic-gradient()` and `repeating-conic-gradient()` (CSS Images 4
/// §3.6): an optional `from <angle>` and `at <position>`, then the colour
/// stops, whose positions are angles (deg, grad, turn, rad) or percentages
/// of the turn. The sweep runs clockwise from 12 o'clock; the stops share
/// the linear parser's fixup and tiling helpers, with every position
/// clamped into the turn's [0, 1] — a stop past the ending angle is the
/// ending angle, per the finite-line reading css-images-4 gives the conic
/// line. No browser-equivalence claim is made for the clamp.
bool parse_conic_gradient(std::string_view raw, Color current_color, bool dark_scheme, ConicGradient& out) {
    std::string_view s = css_trim_view(raw);
    constexpr std::string_view prefix = "conic-gradient(";
    constexpr std::string_view repeating_prefix = "repeating-conic-gradient(";
    bool repeating = false;
    std::size_t plen = 0;
    auto has_prefix = [](std::string_view v, std::string_view p) {
        if (v.size() <= p.size() + 1) return false;
        for (std::size_t i = 0; i < p.size(); ++i) {
            if (static_cast<char>(std::tolower(static_cast<unsigned char>(v[i]))) != p[i]) return false;
        }
        return true;
    };
    if (has_prefix(s, repeating_prefix)) {
        repeating = true;
        plen = repeating_prefix.size();
    } else if (has_prefix(s, prefix)) {
        plen = prefix.size();
    } else {
        return false;
    }
    if (s.back() != ')') return false;
    std::string_view inner = s.substr(plen, s.size() - plen - 1);

    std::vector<std::string_view> parts;
    if (!split_gradient_args(inner, parts) || parts.size() < 2) return false;

    ConicGradient grad;
    std::size_t stop_idx = 0;

    // The optional first argument begins with `from` or `at` — a stop
    // begins with a colour.
    {
        const std::string_view p0 = parts[0];
        const std::size_t space = p0.find_first_of(" \t\n\r\f");
        std::string head((space == std::string_view::npos) ? p0 : p0.substr(0, space));
        for (char& c : head) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (head != "from" && head != "at") stop_idx = 0;
        else stop_idx = 1;
    }
    if (stop_idx == 1) {
        // Walk `from <angle>`, `at <position>` — either, in either order,
        // separated by spaces.
        std::vector<std::string> toks;
        {
            std::string_view rest = parts[0];
            while (!rest.empty()) {
                const std::size_t space = rest.find_first_of(" \t\n\r\f");
                const std::string_view tok = (space == std::string_view::npos)
                    ? rest : rest.substr(0, space);
                std::string lower(tok);
                for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                toks.push_back(std::move(lower));
                rest = (space == std::string_view::npos) ? std::string_view()
                    : css_trim_view(rest.substr(space + 1));
            }
        }
        // An angle token: a number with a deg, grad, turn or rad unit.
        auto angle_of = [](const std::string& v, float& out_deg) -> bool {
            if (v.size() < 4) return false;
            float scale = 0.0f;
            std::size_t unit = 0;
            if (v.compare(v.size() - 3, 3, "deg") == 0) { scale = 1.0f; unit = v.size() - 3; }
            else if (v.compare(v.size() - 4, 4, "grad") == 0) { scale = 0.9f; unit = v.size() - 4; }
            else if (v.compare(v.size() - 4, 4, "turn") == 0) { scale = 360.0f; unit = v.size() - 4; }
            else if (v.compare(v.size() - 3, 3, "rad") == 0) { scale = 180.0f / 3.14159265358979323846f; unit = v.size() - 3; }
            else return false;
            const std::string num = v.substr(0, unit);
            if (num.empty() || num.find_first_not_of("-+.0123456789eE") != std::string::npos) return false;
            try {
                const float val = std::stof(num);
                if (!std::isfinite(val)) return false;
                out_deg = val * scale;
                return true;
            } catch (...) { return false; }
        };
        std::size_t k = 0;
        bool at_seen = false;
        bool from_seen = false;
        while (k < toks.size()) {
            if (toks[k] == "from") {
                if (from_seen || k + 1 >= toks.size()) return false;
                float deg = 0.0f;
                if (!angle_of(toks[k + 1], deg)) return false;
                grad.from_angle_deg = deg;
                from_seen = true;
                k += 2;
            } else if (toks[k] == "at") {
                if (at_seen || k + 1 >= toks.size()) return false;
                std::string pos_val;
                for (std::size_t j = k + 1; j < toks.size(); ++j) {
                    if (j > k + 1) pos_val += ' ';
                    pos_val += toks[j];
                }
                BackgroundComponent px, py;
                if (!parse_background_position(pos_val, px, py)) return false;
                if (px.auto_size || py.auto_size) return false;
                grad.pos_x = px.percent ? px.value / 100.0f : px.value;
                grad.pos_y = py.percent ? py.value / 100.0f : py.value;
                grad.pos_x_percent = px.percent;
                grad.pos_y_percent = py.percent;
                at_seen = true;
                k = toks.size();
            } else {
                return false;
            }
        }
    }

    if (parts.size() - stop_idx < 2) return false;
    for (std::size_t i = stop_idx; i < parts.size(); ++i) {
        // A stop: a colour and an optional angle or percentage position.
        std::string_view p = parts[i];
        if (p.empty()) return false;
        std::vector<std::string_view> toks;
        int d = 0;
        std::size_t ts = 0;
        bool in_tok = false;
        for (std::size_t k = 0; k < p.size(); ++k) {
            char c = p[k];
            if (c == '(') { ++d; if (!in_tok) { ts = k; in_tok = true; } }
            else if (c == ')') { --d; }
            else if (std::isspace(static_cast<unsigned char>(c)) && d == 0) {
                if (in_tok) { toks.push_back(p.substr(ts, k - ts)); in_tok = false; }
            } else if (!in_tok) {
                ts = k;
                in_tok = true;
            }
        }
        if (in_tok) toks.push_back(p.substr(ts));
        if (toks.empty() || toks.size() > 2) return false;
        Color c;
        if (!Color::try_parse(std::string(toks[0]), c, current_color, dark_scheme)) return false;
        GradientStop stop;
        stop.color = c;
        if (toks.size() == 2) {
            const std::string_view pos_tok = toks[1];
            if (pos_tok.empty()) return false;
            std::string_view num = pos_tok;
            float scale = 1.0f / 360.0f;
            if (pos_tok.back() == '%') {
                num = pos_tok.substr(0, pos_tok.size() - 1);
                scale = 1.0f / 100.0f;
            } else if (pos_tok.size() > 3 && pos_tok.compare(pos_tok.size() - 3, 3, "deg") == 0) {
                num = pos_tok.substr(0, pos_tok.size() - 3);
                scale = 1.0f / 360.0f;
            } else if (pos_tok.size() > 4 && pos_tok.compare(pos_tok.size() - 4, 4, "grad") == 0) {
                num = pos_tok.substr(0, pos_tok.size() - 4);
                scale = 1.0f / 400.0f;
            } else if (pos_tok.size() > 4 && pos_tok.compare(pos_tok.size() - 4, 4, "turn") == 0) {
                num = pos_tok.substr(0, pos_tok.size() - 4);
                scale = 1.0f;
            } else if (pos_tok.size() > 3 && pos_tok.compare(pos_tok.size() - 3, 3, "rad") == 0) {
                num = pos_tok.substr(0, pos_tok.size() - 3);
                scale = 1.0f / (2.0f * 3.14159265358979323846f);
            } else {
                return false;
            }
            const std::string n(num);
            if (n.empty() || n.find_first_not_of("-+.0123456789eE") != std::string::npos) return false;
            try {
                const float val = std::stof(n);
                if (!std::isfinite(val)) return false;
                stop.position = val * scale;
            } catch (...) {
                return false;
            }
        }
        grad.stops.push_back(stop);
    }

    // Stops past the ending angle are the ending angle; the start-side
    // negatives keep their sentinel for the shared fixup, which spreads the
    // unpinned ones and clamps the ends.
    for (GradientStop& stop : grad.stops) {
        if (stop.position > 1.0f) stop.position = 1.0f;
    }
    fixup_gradient_stops(grad.stops);
    if (repeating) tile_gradient_stops(grad.stops);

    out = std::move(grad);
    return true;
}

bool parse_timing_function(std::string_view val, TimingFunction& out) {
    std::string_view trimmed = css_trim_view(val);
    if (ascii_iequals(trimmed, "ease")) { out = TimingFunction::Ease; return true; }
    if (ascii_iequals(trimmed, "linear")) { out = TimingFunction::Linear; return true; }
    if (ascii_iequals(trimmed, "ease-in")) { out = TimingFunction::EaseIn; return true; }
    if (ascii_iequals(trimmed, "ease-out")) { out = TimingFunction::EaseOut; return true; }
    if (ascii_iequals(trimmed, "ease-in-out")) { out = TimingFunction::EaseInOut; return true; }
    if (ascii_iequals(trimmed, "step-start")) { out = TimingFunction::StepStart; return true; }
    if (ascii_iequals(trimmed, "step") || ascii_iequals(trimmed, "step-end")) { out = TimingFunction::StepEnd; return true; }
    return false;
}

bool parse_font_variant_ligatures(std::string_view val, uint8_t& out) {
    std::string_view trimmed = css_trim_view(val);
    if (trimmed.empty()) return false;
    if (ascii_iequals(trimmed, "normal")) {
        out = FontVariantLigatures::Normal;
        return true;
    }
    if (ascii_iequals(trimmed, "none")) {
        out = FontVariantLigatures::None;
        return true;
    }
    uint8_t mask = FontVariantLigatures::Normal;
    bool seen_common = false;
    bool seen_discretionary = false;
    bool seen_historical = false;
    bool seen_contextual = false;
    std::size_t i = 0;
    while (i < trimmed.size()) {
        while (i < trimmed.size() && std::isspace(static_cast<unsigned char>(trimmed[i]))) ++i;
        if (i >= trimmed.size()) break;
        std::size_t j = i;
        while (j < trimmed.size() && !std::isspace(static_cast<unsigned char>(trimmed[j]))) ++j;
        const std::string_view tok = trimmed.substr(i, j - i);
        i = j;
        if (ascii_iequals(tok, "common-ligatures")) {
            if (seen_common) return false;
            seen_common = true;
            mask |= FontVariantLigatures::Common;
        } else if (ascii_iequals(tok, "no-common-ligatures")) {
            if (seen_common) return false;
            seen_common = true;
            mask &= static_cast<uint8_t>(~FontVariantLigatures::Common);
        } else if (ascii_iequals(tok, "discretionary-ligatures")) {
            if (seen_discretionary) return false;
            seen_discretionary = true;
            mask |= FontVariantLigatures::Discretionary;
        } else if (ascii_iequals(tok, "no-discretionary-ligatures")) {
            if (seen_discretionary) return false;
            seen_discretionary = true;
            mask &= static_cast<uint8_t>(~FontVariantLigatures::Discretionary);
        } else if (ascii_iequals(tok, "historical-ligatures")) {
            if (seen_historical) return false;
            seen_historical = true;
            mask |= FontVariantLigatures::Historical;
        } else if (ascii_iequals(tok, "no-historical-ligatures")) {
            if (seen_historical) return false;
            seen_historical = true;
            mask &= static_cast<uint8_t>(~FontVariantLigatures::Historical);
        } else if (ascii_iequals(tok, "contextual")) {
            if (seen_contextual) return false;
            seen_contextual = true;
            mask |= FontVariantLigatures::Contextual;
        } else if (ascii_iequals(tok, "no-contextual")) {
            if (seen_contextual) return false;
            seen_contextual = true;
            mask &= static_cast<uint8_t>(~FontVariantLigatures::Contextual);
        } else {
            return false;
        }
    }
    if (!seen_common && !seen_discretionary && !seen_historical && !seen_contextual) return false;
    out = mask;
    return true;
}

/// CSS Fonts 4 §6.2's `font-variant-caps`: one keyword from a closed list.
/// `historical-forms`, `lining-nums` and the rest of `font-variant`'s other
/// components are not values of this property and are refused here -- the
/// shorthand accepts them and does not hand them on.
bool parse_font_variant_caps(std::string_view val, FontVariantCaps& out) {
    const std::string_view trimmed = css_trim_view(val);
    if (trimmed.empty()) return false;
    if (ascii_iequals(trimmed, "normal")) { out = FontVariantCaps::Normal; return true; }
    if (ascii_iequals(trimmed, "small-caps")) { out = FontVariantCaps::SmallCaps; return true; }
    if (ascii_iequals(trimmed, "all-small-caps")) { out = FontVariantCaps::AllSmallCaps; return true; }
    if (ascii_iequals(trimmed, "petite-caps")) { out = FontVariantCaps::PetiteCaps; return true; }
    if (ascii_iequals(trimmed, "all-petite-caps")) { out = FontVariantCaps::AllPetiteCaps; return true; }
    if (ascii_iequals(trimmed, "unicase")) { out = FontVariantCaps::Unicase; return true; }
    if (ascii_iequals(trimmed, "titling-caps")) { out = FontVariantCaps::TitlingCaps; return true; }
    return false;
}

/// CSS Fonts 4 §6.5's `font-feature-settings`, as the two lanes it feeds: the
/// ligature tags that `font-variant-ligatures` also names, and the caps tags
/// that `font-variant-caps` also names. One walk, four outputs -- a tag is one
/// or the other, and a tag that is neither (or is one this engine does not
/// implement, `kern` among them) is a declaration of nothing here.
bool parse_font_feature_settings(std::string_view val, uint8_t& out_enable, uint8_t& out_disable,
                                 uint8_t& out_caps_enable, uint8_t& out_caps_disable) {
    std::string_view trimmed = css_trim_view(val);
    if (trimmed.empty()) return false;
    if (ascii_iequals(trimmed, "normal")) {
        out_enable = 0u;
        out_disable = 0u;
        out_caps_enable = 0u;
        out_caps_disable = 0u;
        return true;
    }
    uint8_t en = 0u;
    uint8_t dis = 0u;
    uint8_t caps_en = 0u;
    uint8_t caps_dis = 0u;
    std::size_t pos = 0;
    while (pos < trimmed.size()) {
        std::size_t comma = trimmed.find(',', pos);
        if (comma == std::string_view::npos) comma = trimmed.size();
        std::string_view item = css_trim_view(trimmed.substr(pos, comma - pos));
        pos = comma + 1u;
        if (item.empty()) return false;
        const char q = item.front();
        if (q != '"' && q != '\'') return false;
        const std::size_t qend = item.find(q, 1);
        if (qend == std::string_view::npos) return false;
        const std::string_view tag = item.substr(1, qend - 1);
        if (tag.size() != 4u) return false;
        const std::string_view rest = css_trim_view(item.substr(qend + 1));
        bool enabled = true;
        if (!rest.empty()) {
            if (ascii_iequals(rest, "0") || ascii_iequals(rest, "off")) enabled = false;
            else if (ascii_iequals(rest, "1") || ascii_iequals(rest, "on")) enabled = true;
            else {
                // Any positive integer > 0 enables, negative is invalid.
                std::size_t idx = 0;
                while (idx < rest.size() && std::isdigit(static_cast<unsigned char>(rest[idx]))) ++idx;
                if (idx != rest.size() || rest.empty()) return false;
                bool all_zero = true;
                for (char ch : rest) if (ch != '0') { all_zero = false; break; }
                enabled = !all_zero;
            }
        }
        uint8_t bit = 0u;
        if (tag == "liga" || tag == "clig") bit = FontVariantLigatures::Common;
        else if (tag == "calt") bit = FontVariantLigatures::Contextual;
        else if (tag == "dlig") bit = FontVariantLigatures::Discretionary;
        else if (tag == "hlig") bit = FontVariantLigatures::Historical;
        if (bit != 0u) {
            if (enabled) {
                en |= bit;
                dis &= static_cast<uint8_t>(~bit);
            } else {
                dis |= bit;
                en &= static_cast<uint8_t>(~bit);
            }
            continue;
        }
        // §6.2's six caps tags. A tag names one lane or the other; `smcp`
        // appears once in this list and once in `font-variant-caps`' table.
        if (tag == "smcp") bit = CapsFeature::SmallCaps;
        else if (tag == "c2sc") bit = CapsFeature::CapsToSmallCaps;
        else if (tag == "pcap") bit = CapsFeature::PetiteCaps;
        else if (tag == "c2pc") bit = CapsFeature::CapsToPetiteCaps;
        else if (tag == "unic") bit = CapsFeature::Unicase;
        else if (tag == "titl") bit = CapsFeature::TitlingCaps;
        if (bit != 0u) {
            if (enabled) {
                caps_en |= bit;
                caps_dis &= static_cast<uint8_t>(~bit);
            } else {
                caps_dis |= bit;
                caps_en &= static_cast<uint8_t>(~bit);
            }
        }
    }
    out_enable = en;
    out_disable = dis;
    out_caps_enable = caps_en;
    out_caps_disable = caps_dis;
    return true;
}

} // namespace

std::size_t ComputedStyle::hash() const {
    std::size_t h = static_cast<std::size_t>(display);
    h = h * 7u + static_cast<std::size_t>(list_style_type);
    hash_combine(h, out_of_flow_was_inline_level ? 1u : 0u);
    hash_combine(h, static_cast<std::size_t>(appearance));
    hash_color(h, color);
    hash_color(h, background_color);
    hash_combine(h, dark_color_scheme ? 1u : 0u);
    hash_combine(h, static_cast<std::size_t>(quotes.size()) * 2u + (quotes_none ? 1u : 0u));
    for (const auto& quote_pair : quotes) {
        hash_combine(h, std::hash<std::string>{}(quote_pair.first));
        hash_combine(h, std::hash<std::string>{}(quote_pair.second));
    }
    hash_combine(h, hash_float(width));
    hash_combine(h, hash_float(height));
    hash_combine(h, hash_float(aspect_ratio_num));
    hash_combine(h, hash_float(aspect_ratio_den));
    hash_combine(h, (aspect_ratio_set ? 1u : 0u) | (aspect_ratio_auto ? 2u : 0u));
    hash_edges(h, margin);
    hash_edges(h, padding);
    hash_combine(h, hash_float(width_percent));
    hash_combine(h, hash_float(height_percent));
    hash_combine(h, hash_float(min_width_percent));
    hash_combine(h, hash_float(max_width_percent));
    hash_combine(h, hash_float(min_height_percent));
    hash_combine(h, hash_float(max_height_percent));
    hash_combine(h, hash_float(text_indent));
    hash_combine(h, hash_float(text_indent_percent));
    hash_combine(h, hash_float(text_indent_calc));
    hash_edges(h, margin_percent);
    hash_edges(h, padding_percent);
    // The length part of a `calc()` that kept its percentage. Not part of the
    // proof -- `operator==` compares it -- but two styles that differ only in
    // it should not land in the same bucket either.
    hash_combine(h, hash_float(calc_parts.width));
    hash_combine(h, hash_float(calc_parts.height));
    hash_combine(h, hash_float(calc_parts.min_width));
    hash_combine(h, hash_float(calc_parts.max_width));
    hash_combine(h, hash_float(calc_parts.min_height));
    hash_combine(h, hash_float(calc_parts.max_height));
    hash_edges(h, calc_parts.margin);
    hash_edges(h, calc_parts.padding);
    hash_edges(h, calc_parts.inset);
    // A `min()`/`max()`/`clamp()` kept whole for layout: the same reason as
    // the length parts above -- two styles that differ only in one must not
    // land in the same bucket.
    if (calc_parts.deferred) {
        hash_combine(h, 1u);
        for (const auto& text : calc_parts.deferred->expr) {
            hash_combine(h, std::hash<std::string>{}(text));
        }
    }
    hash_edges(h, border_width);
    hash_combine(h, static_cast<std::size_t>(border_style.top));
    hash_combine(h, static_cast<std::size_t>(border_style.right));
    hash_combine(h, static_cast<std::size_t>(border_style.bottom));
    hash_combine(h, static_cast<std::size_t>(border_style.left));
    hash_color(h, border_color.top);
    hash_color(h, border_color.right);
    hash_color(h, border_color.bottom);
    hash_color(h, border_color.left);
    hash_combine(h, hash_float(border_radius));
    hash_combine(h, hash_float(border_radius_percent));
    // The outline is part of the key: two boxes that differ only in it paint
    // different ink, so they must not share a cached style.
    hash_combine(h, hash_float(outline_width));
    hash_combine(h, hash_float(outline_offset));
    hash_combine(h, static_cast<std::size_t>(outline_style));
    hash_color(h, outline_color);
    if (box_shadow.has_shadow) {
        hash_combine(h, 1u);
        hash_combine(h, hash_float(box_shadow.x_offset));
        hash_combine(h, hash_float(box_shadow.y_offset));
        hash_combine(h, hash_float(box_shadow.blur));
        hash_color(h, box_shadow.color);
    }
    hash_combine(h, hash_float(font_size));
    // Phase 1310: two styles that hold the same painted pixels but stand at
    // different effective zooms answer `getComputedStyle` differently — the
    // reader divides by this — so they may not share a cached style.
    hash_combine(h, hash_float(zoom));
    hash_combine(h, hash_float(effective_zoom));
    hash_combine(h, static_cast<std::size_t>(font_weight));
    hash_combine(h, static_cast<std::size_t>(font_style));
    // The angle of `font-style: oblique <angle>` is part of the style: two
    // boxes that differ only in it are drawn by different shears, so they must
    // not share an interned style (Phase 1329).
    hash_combine(h, font_style_oblique_stated ? 1u : 0u);
    hash_combine(h, hash_float(font_style_oblique_deg));
    // Part of the key, not decoration: two boxes that differ only in
    // `font-kerning` measure to different widths, so they must not share a
    // cached style any more than they may share a cache of measured text.
    hash_combine(h, static_cast<std::size_t>(font_kerning));
    // `font-stretch` is part of the key for the same reason: two boxes that
    // differ only in the width they asked for measure to different widths.
    hash_combine(h, hash_float(font_stretch));
    hash_combine(h, static_cast<std::size_t>(ligature_flags()));
    // `font-variant-caps` inherits and changes the glyphs a run is measured and
    // drawn with, so two styles that differ only in it are different styles.
    hash_combine(h, static_cast<std::size_t>(font_variant_caps));
    // And the two word separations, for the same reason: they are part of
    // what the text measures, so two styles that differ only there may not
    // share a cache entry.
    hash_combine(h, hash_float(letter_spacing_px));
    hash_combine(h, hash_float(word_spacing_px));
    if (!font_family.empty()) hash_combine(h, std::hash<std::string>{}(font_family));
    // Part of the key for the reason `font-kerning` is: two runs that differ
    // only in language can measure differently (`locl` forms), so their styles
    // may not share one cache entry.
    if (!lang.empty()) hash_combine(h, std::hash<std::string>{}(lang));
    hash_combine(h, hash_float(line_height));
    hash_combine(h, hash_float(line_height_number));
    const uint32_t flags =
        (static_cast<uint32_t>(text_align)) |
        (static_cast<uint32_t>(text_decoration) << 4) |
        (static_cast<uint32_t>(float_type) << 8) |
        (static_cast<uint32_t>(clear_type) << 10) |
        (static_cast<uint32_t>(overflow) << 12) |
        (static_cast<uint32_t>(border_collapse) << 14) |
        (static_cast<uint32_t>(table_layout) << 15) |
        (static_cast<uint32_t>(empty_cells) << 16) |
        (static_cast<uint32_t>(caption_side) << 17) |
        (static_cast<uint32_t>(position) << 18) |
        (static_cast<uint32_t>(box_sizing) << 20) |
        (static_cast<uint32_t>(containment) << 21) |
        (static_cast<uint32_t>(direction) << 25) |
        (static_cast<uint32_t>(unicode_bidi) << 26);
    hash_combine(h, flags);
    if (!writing_mode.empty()) hash_combine(h, std::hash<std::string>{}(writing_mode));
    hash_combine(h, (static_cast<std::size_t>(text_decoration_style) << 8) |
                    (static_cast<std::size_t>(text_decoration_thickness_kind) << 1) |
                    (text_decoration_color_set ? 1u : 0u));
    hash_color(h, text_decoration_color);
    hash_combine(h, hash_float(text_decoration_thickness));
    hash_combine(h, static_cast<std::size_t>(text_decoration_skip_ink));
    hash_combine(h, (static_cast<std::size_t>(text_underline_position) << 4) |
                    static_cast<std::size_t>(text_underline_offset_kind));
    hash_combine(h, hash_float(text_underline_offset));
    hash_combine(h, (static_cast<std::size_t>(white_space) << 10) |
                    (static_cast<std::size_t>(word_break_all) << 9) |
                    (static_cast<std::size_t>(overflow_wrap_anywhere) << 8) |
                    static_cast<std::size_t>(overflow_wrap_break_word) |
                    (static_cast<std::size_t>(vertical_align) << 4) |
                    static_cast<std::size_t>(visibility));
    if (has_background_image) {
        hash_combine(h, 0x9e3779b9u);
        hash_combine(h, background_image_layers);
        hash_combine(h, background_layers.size());
        for (const BackgroundImageLayer& layer : background_layers) {
            hash_combine(h, std::hash<std::string>{}(layer.url));
            if (layer.linear) {
                hash_combine(h, hash_float(layer.linear->angle_deg));
                hash_combine(h, layer.linear->stops.size());
                for (const auto& stop : layer.linear->stops) {
                    hash_combine(h, (static_cast<std::size_t>(stop.color.r) << 24) |
                                    (static_cast<std::size_t>(stop.color.g) << 16) |
                                    (static_cast<std::size_t>(stop.color.b) << 8) |
                                    static_cast<std::size_t>(stop.color.a));
                    hash_combine(h, hash_float(stop.position));
                }
            }
            if (layer.radial) {
                hash_combine(h, static_cast<std::size_t>(layer.radial->shape));
                hash_combine(h, static_cast<std::size_t>(layer.radial->size));
                hash_combine(h, hash_float(layer.radial->radius_x));
                hash_combine(h, hash_float(layer.radial->radius_y));
                hash_combine(h, hash_float(layer.radial->pos_x));
                hash_combine(h, hash_float(layer.radial->pos_y));
                hash_combine(h, layer.radial->stops.size());
                for (const auto& stop : layer.radial->stops) {
                    hash_combine(h, (static_cast<std::size_t>(stop.color.r) << 24) |
                                    (static_cast<std::size_t>(stop.color.g) << 16) |
                                    (static_cast<std::size_t>(stop.color.b) << 8) |
                                    static_cast<std::size_t>(stop.color.a));
                    hash_combine(h, hash_float(stop.position));
                }
            }
            if (layer.conic) {
                hash_combine(h, hash_float(layer.conic->from_angle_deg));
                hash_combine(h, hash_float(layer.conic->pos_x));
                hash_combine(h, hash_float(layer.conic->pos_y));
                hash_combine(h, layer.conic->stops.size());
                for (const auto& stop : layer.conic->stops) {
                    hash_combine(h, (static_cast<std::size_t>(stop.color.r) << 24) |
                                    (static_cast<std::size_t>(stop.color.g) << 16) |
                                    (static_cast<std::size_t>(stop.color.b) << 8) |
                                    static_cast<std::size_t>(stop.color.a));
                    hash_combine(h, hash_float(stop.position));
                }
            }
        }
    }
    hash_combine(h, hash_float(border_spacing_x));
    hash_combine(h, hash_float(border_spacing_y));
    if (has_top || has_right || has_bottom || has_left || has_z_index) {
        hash_combine(h, (has_top ? 1u : 0u) | (has_right ? 2u : 0u) |
                        (has_bottom ? 4u : 0u) | (has_left ? 8u : 0u) |
                        (has_z_index ? 16u : 0u));
        hash_edges(h, inset_percent);
        hash_combine(h, hash_float(top));
        hash_combine(h, hash_float(right));
        hash_combine(h, hash_float(bottom));
        hash_combine(h, hash_float(left));
        hash_combine(h, static_cast<std::size_t>(z_index));
    }
    hash_combine(h, hash_float(min_width));
    hash_combine(h, hash_float(max_width));
    hash_combine(h, hash_float(min_height));
    hash_combine(h, hash_float(max_height));
    if (margin_top_auto || margin_bottom_auto || margin_left_auto || margin_right_auto) {
        hash_combine(h, (margin_top_auto ? 1u : 0u) | (margin_bottom_auto ? 2u : 0u) |
                        (margin_left_auto ? 4u : 0u) | (margin_right_auto ? 8u : 0u));
    }
    if (is_flex() || is_grid() ||
        flex_grow != 0.0f || flex_shrink != 1.0f ||
        flex_basis >= 0.0f || gap != 0.0f ||
        align_self != AlignSelf::Auto || align_self_baseline || flex_order != 0 ||
        justify_items != AlignItems::Stretch ||
        justify_self != AlignSelf::Auto) {
        hash_combine(h, static_cast<std::size_t>(flex_direction));
        hash_combine(h, static_cast<std::size_t>(flex_wrap));
        hash_combine(h, static_cast<std::size_t>(justify_content));
        hash_combine(h, static_cast<std::size_t>(align_items));
        hash_combine(h, static_cast<std::size_t>(align_content));
        hash_combine(h, static_cast<std::size_t>(align_self));
        hash_combine(h, static_cast<std::size_t>(align_self_baseline ? 1 : 0));
        hash_combine(h, static_cast<std::size_t>(static_cast<unsigned>(flex_order)));
        hash_combine(h, static_cast<std::size_t>(justify_items));
        hash_combine(h, static_cast<std::size_t>(justify_self));
        hash_combine(h, hash_float(gap));
        hash_combine(h, hash_float(flex_grow));
        hash_combine(h, hash_float(flex_shrink));
        hash_combine(h, hash_float(flex_basis));
    }
    if (!grid_template_columns.empty() || !grid_template_rows.empty() ||
        !grid_col_track_defs.empty() || !grid_row_track_defs.empty() ||
        grid_column_gap != 0.0f || grid_row_gap != 0.0f || grid_auto_fit_columns ||
        gap_percent != kNoPercent || grid_column_gap_percent != kNoPercent ||
        grid_row_gap_percent != kNoPercent ||
        !grid_auto_rows.empty() || !grid_auto_columns.empty() || grid_auto_flow != 0 ||
        !grid_named_areas.empty() || !grid_area_name.empty() ||
        grid_row_start != 0 || grid_row_end != 0 ||
        grid_column_start != 0 || grid_column_end != 0 ||
        grid_row_start_span != 0 || grid_row_end_span != 0 ||
        grid_column_start_span != 0 || grid_column_end_span != 0) {
        hash_combine(h, grid_template_columns.size());
        for (float v : grid_template_columns) hash_combine(h, hash_float(v));
        hash_combine(h, grid_template_rows.size());
        for (float v : grid_template_rows) hash_combine(h, hash_float(v));
        hash_combine(h, hash_float(grid_column_gap));
        hash_combine(h, hash_float(grid_row_gap));
        hash_combine(h, hash_float(gap_percent));
        hash_combine(h, hash_float(grid_column_gap_percent));
        hash_combine(h, hash_float(grid_row_gap_percent));
        hash_combine(h, grid_col_track_defs.size());
        for (const auto& d : grid_col_track_defs) {
            hash_combine(h, hash_float(d.min_px));
            hash_combine(h, hash_float(d.max_px));
            hash_combine(h, hash_float(d.max_fr));
        }
        hash_combine(h, grid_row_track_defs.size());
        for (const auto& d : grid_row_track_defs) {
            hash_combine(h, hash_float(d.min_px));
            hash_combine(h, hash_float(d.max_px));
            hash_combine(h, hash_float(d.max_fr));
        }
        hash_combine(h, grid_auto_fit_columns ? 1u : 0u);
        hash_combine(h, grid_auto_rows.size());
        for (const auto& d : grid_auto_rows) {
            hash_combine(h, hash_float(d.min_px));
            hash_combine(h, hash_float(d.max_px));
        }
        hash_combine(h, grid_auto_columns.size());
        for (const auto& d : grid_auto_columns) {
            hash_combine(h, hash_float(d.min_px));
            hash_combine(h, hash_float(d.max_px));
        }
        hash_combine(h, static_cast<size_t>(grid_auto_flow));
        if (!grid_area_name.empty()) hash_combine(h, std::hash<std::string>{}(grid_area_name));
        hash_combine(h, static_cast<std::size_t>(grid_row_start));
        hash_combine(h, static_cast<std::size_t>(grid_row_end));
        hash_combine(h, static_cast<std::size_t>(grid_column_start));
        hash_combine(h, static_cast<std::size_t>(grid_column_end));
        hash_combine(h, static_cast<std::size_t>(grid_row_start_span));
        hash_combine(h, static_cast<std::size_t>(grid_row_end_span));
        hash_combine(h, static_cast<std::size_t>(grid_column_start_span));
        hash_combine(h, static_cast<std::size_t>(grid_column_end_span));
        hash_combine(h, grid_named_areas.size());
    }
    hash_combine(h, hash_float(opacity));
    if (!animation_name.empty() || animation_duration != 0.0f ||
        animation_timing_function != TimingFunction::Ease || animation_iteration_count != 1.0f) {
        if (!animation_name.empty()) hash_combine(h, std::hash<std::string>{}(animation_name));
        hash_combine(h, hash_float(animation_duration));
        hash_combine(h, static_cast<std::size_t>(animation_timing_function));
        hash_combine(h, hash_float(animation_iteration_count));
    }
    if (!transition_property.empty() || transition_duration != 0.0f ||
        transition_timing_function != TimingFunction::Ease || transition_delay != 0.0f) {
        if (!transition_property.empty()) hash_combine(h, std::hash<std::string>{}(transition_property));
        hash_combine(h, hash_float(transition_duration));
        hash_combine(h, static_cast<std::size_t>(transition_timing_function));
        hash_combine(h, hash_float(transition_delay));
    }
    if (has_transform || !transform_str.empty() || !transform_origin.empty() || !translate_str.empty() || !rotate_str.empty() || !scale_str.empty() || !clip_path_str.empty() || !clip_str.empty()) {
        hash_combine(h, std::hash<std::string>{}(translate_str));
        hash_combine(h, std::hash<std::string>{}(rotate_str));
        hash_combine(h, std::hash<std::string>{}(scale_str));
        hash_combine(h, std::hash<std::string>{}(clip_path_str));
        hash_combine(h, std::hash<std::string>{}(clip_str));
        hash_combine(h, has_transform ? 1u : 0u);
        hash_combine(h, hash_float(transform_matrix.a));
        hash_combine(h, hash_float(transform_matrix.b));
        hash_combine(h, hash_float(transform_matrix.c));
        hash_combine(h, hash_float(transform_matrix.d));
        hash_combine(h, hash_float(transform_matrix.e));
        hash_combine(h, hash_float(transform_matrix.f));
        if (!transform_str.empty()) hash_combine(h, std::hash<std::string>{}(transform_str));
        if (!transform_origin.empty()) hash_combine(h, std::hash<std::string>{}(transform_origin));
    }
    if (!custom_properties.empty()) {
        // Order-independent hash for custom_properties map.
        std::size_t map_xor = custom_properties.size();
        for (const auto& [k, v] : custom_properties) {
            std::size_t kv = std::hash<std::string>{}(k);
            hash_combine(kv, std::hash<std::string>{}(v));
            map_xor ^= kv;
        }
        hash_combine(h, map_xor);
    }
    if (!filters.empty()) {
        hash_combine(h, filters.size());
        for (const auto& f : filters) {
            hash_combine(h, static_cast<std::size_t>(f.type));
            hash_combine(h, hash_float(f.amount));
        }
    }
    if (!backdrop_filters.empty()) {
        hash_combine(h, backdrop_filters.size());
        for (const auto& f : backdrop_filters) {
            hash_combine(h, static_cast<std::size_t>(f.type));
            hash_combine(h, hash_float(f.amount));
        }
    }
    if (!content_raw.empty()) hash_combine(h, std::hash<std::string>{}(content_raw));
    if (!content.empty()) hash_combine(h, std::hash<std::string>{}(content));
    if (!counter_reset.empty()) {
        hash_combine(h, counter_reset.size());
        for (const auto& op : counter_reset) {
            hash_combine(h, std::hash<std::string>{}(op.name));
            hash_combine(h, static_cast<std::size_t>(op.value));
        }
    }
    if (!counter_increment.empty()) {
        hash_combine(h, counter_increment.size());
        for (const auto& op : counter_increment) {
            hash_combine(h, std::hash<std::string>{}(op.name));
            hash_combine(h, static_cast<std::size_t>(op.value));
        }
    }
    if (!counter_set.empty()) {
        hash_combine(h, counter_set.size());
        for (const auto& op : counter_set) {
            hash_combine(h, std::hash<std::string>{}(op.name));
            hash_combine(h, static_cast<std::size_t>(op.value));
        }
    }
    return h;
}

const SharedComputedStyle& default_computed_style() {
    static const SharedComputedStyle* canonical =
        new SharedComputedStyle(std::make_shared<const ComputedStyle>());
    return *canonical;
}

ComputedStylePool::ComputedStylePool() {
    const SharedComputedStyle& def = default_computed_style();
    m_buckets[def->hash()].push_back(def);
}

SharedComputedStyle ComputedStylePool::intern(ComputedStyle&& style) {
    const std::size_t h = style.hash();
    auto& bucket = m_buckets[h];
    for (const auto& existing : bucket) {
        if (*existing == style) {
            return existing;
        }
    }
    auto created = std::make_shared<const ComputedStyle>(std::move(style));
    bucket.push_back(created);
    return created;
}

SharedComputedStyle ComputedStylePool::intern(const ComputedStyle& style) {
    const std::size_t h = style.hash();
    auto& bucket = m_buckets[h];
    for (const auto& existing : bucket) {
        if (*existing == style) {
            return existing;
        }
    }
    auto created = std::make_shared<const ComputedStyle>(style);
    bucket.push_back(created);
    return created;
}

SharedComputedStyle ComputedStylePool::intern_generated(ComputedStyle&& style,
                                                        std::vector<std::shared_ptr<ImageData>> images) {
    // Not a bucket: two generated boxes with the same declarations have the same style and
    // neither shares it, because the images are the deleter's and a shared style would carry
    // one box's images to the other. Each is kept here for the pool's lifetime, so that no
    // address `inherited_only` has remembered is freed while the pool can still be asked.
    SharedComputedStyle created(
        new ComputedStyle(std::move(style)),
        GeneratedBackgroundDeleter{
            std::make_shared<const std::vector<std::shared_ptr<ImageData>>>(std::move(images))});
    m_generated.push_back(created);
    return created;
}

SharedComputedStyle ComputedStylePool::inherited_only(const SharedComputedStyle& parent, Display display) {
    const ComputedStyle* key = parent ? parent.get() : default_computed_style().get();
    if (display == Display::Inline) {
        auto it = m_inherited_inline_cache.find(key);
        if (it != m_inherited_inline_cache.end()) return it->second;
    } else if (display == Display::Block) {
        auto it = m_inherited_block_cache.find(key);
        if (it != m_inherited_block_cache.end()) return it->second;
    }

    ComputedStyle s;
    s.display = display;
    // This style has no cascade: its border colour is not a `currentcolor`
    // waiting for one, so the mask is zeroed — and the ring it carries is
    // the parent's resolved one. `border-color` does not inherit, but this
    // style's border width stays 0 (nothing here paints a border), and the
    // pool interns by value: a text style that kept the initial black while
    // the box it sits in resolved its `currentcolor` would split from that
    // box in every intern (finding 1302, the `shared_computed_style`
    // suite's count).
    s.border_color_currentcolor = 0;
    s.border_color = key->border_color;
    // Phase 1310: the copy below is in the parent's painted pixels, and a
    // generated or anonymous box lays out at the same zoom its parent does.
    s.zoom = key->zoom;
    s.effective_zoom = key->effective_zoom;
    s.color = key->color;
    s.font_size = key->font_size;
    s.font_weight = key->font_weight;
    if (!key->font_family.empty()) s.font_family = key->font_family;
    // The language inherits even when empty: the child of an element with no
    // language has none, and `defaultLangSys` shapes both alike. Guarded like
    // `font_family` above — `s` starts with no language, so an empty key
    // leaves it so without a string assignment on every intern.
    if (!key->lang.empty()) s.lang = key->lang;
    // And the slant, for the same reason and by the same argument: it inherits,
    // and this is the style a text box is measured and drawn with. An `<em>`
    // whose font-style stopped at the element would be upright in the box that
    // lays it out and upright in the painter, however italic the computed style
    // said it was.
    s.font_style = key->font_style;
    // The angle of an `oblique` inherits with it (CSS Fonts 4 §2.3 makes it
    // part of the property): a `<span>` in an `oblique 30deg` box that kept
    // the 14deg default would lean differently from the text around it.
    s.font_style_oblique_stated = key->font_style_oblique_stated;
    s.font_style_oblique_deg = key->font_style_oblique_deg;
    s.font_kerning = key->font_kerning;
    s.letter_spacing_px = key->letter_spacing_px;
    s.word_spacing_px = key->word_spacing_px;
    s.font_stretch = key->font_stretch;
    s.font_variant_ligatures = key->font_variant_ligatures;
    s.font_variant_caps = key->font_variant_caps;
    s.font_feature_lig_enable = key->font_feature_lig_enable;
    s.font_feature_lig_disable = key->font_feature_lig_disable;
    s.font_feature_caps_enable = key->font_feature_caps_enable;
    s.font_feature_caps_disable = key->font_feature_caps_disable;
    s.line_height = key->line_height;
    s.line_height_number = key->line_height_number;
    s.text_align = key->text_align;
    // Inherited (CSS Text 3 §2.1): an anonymous block wrapping a run of inline
    // content establishes the formatting context the first line's indent is
    // read from, so the share travels here with the rest of the copy.
    s.text_indent = key->text_indent;
    s.text_indent_percent = key->text_indent_percent;
    s.text_indent_calc = key->text_indent_calc;
    s.copy_text_decoration_from(*key);
    // Inherited, but not a longhand of the shorthand, so not in the copy above.
    s.text_underline_position = key->text_underline_position;
    s.text_decoration_skip_ink = key->text_decoration_skip_ink;
    s.text_underline_offset_kind = key->text_underline_offset_kind;
    s.text_underline_offset = key->text_underline_offset;
    // The text box's bidirectional context is the element that holds the
    // text: `direction` inherits by CSS, and `unicode-bidi` travels with it
    // here because the wrap the line pass puts around this text is chosen
    // from this style, not from an ancestor's.
    s.direction = key->direction;
    s.writing_mode = key->writing_mode;
    s.unicode_bidi = key->unicode_bidi;
    s.white_space = key->white_space;
    s.word_break_all = key->word_break_all;
    s.overflow_wrap_anywhere = key->overflow_wrap_anywhere;
    s.overflow_wrap_break_word = key->overflow_wrap_break_word;
    s.visibility = key->visibility;
    s.border_collapse = key->border_collapse;
    s.border_spacing_x = key->border_spacing_x;
    s.border_spacing_y = key->border_spacing_y;
    // `quotes` inherits (CSS Generated Content 3 S2.4): a generated box
    // inserts its originating element's pairs, the way it inherits its
    // element's colour and font (Phase 1751).
    s.quotes = key->quotes;
    s.quotes_none = key->quotes_none;
    if (!key->custom_properties.empty()) s.custom_properties = key->custom_properties;

    SharedComputedStyle interned = intern(std::move(s));
    if (display == Display::Inline) {
        m_inherited_inline_cache.emplace(key, interned);
    } else if (display == Display::Block) {
        m_inherited_block_cache.emplace(key, interned);
    }
    return interned;
}

std::size_t ComputedStylePool::unique_count() const {
    std::size_t total = 0;
    for (const auto& [h, vec] : m_buckets) {
        total += vec.size();
    }
    return total;
}

StyleSheet StyleResolver::default_user_agent_stylesheet() {
    const char* ua_css = R"(
        table { display: table; border-collapse: separate; border-spacing: 2px; }
        caption { display: table-caption; text-align: center; }
        colgroup { display: table-column-group; }
        col { display: table-column; }
        thead, tbody, tfoot { display: table-row-group; }
        tr { display: table-row; }
        td, th { display: table-cell; }
        th { font-weight: 700; text-align: center; }

        html, body, div, p, h1, h2, h3, h4, h5, h6, ul, ol,
        section, article, header, footer, nav, main, pre, blockquote, details, summary,
        form, aside, figure, figcaption, fieldset, legend, dl, dt, dd, address,
        center, hgroup, menu, dir, search, listing, hr {
            display: block;
        }
        /* HTML's popover rendering: closed by default, fixed and fit-content
           when shown. The hiding rule is a normal UA declaration: an author
           display value can override it, as it can for a closed dialog. */
        [popover] {
            position: fixed;
            top: 0; right: 0; bottom: 0; left: 0;
            width: fit-content; height: fit-content;
            margin: auto; border: solid; padding: 0.25em; overflow: auto;
            color: #000000; background-color: #ffffff;
        }
        [popover]:not(:popover-open) { display: none; }
        [popover]:popover-open { display: block; }
        li { display: list-item; }
        ol { list-style-type: decimal; }
        :is(ol, ul, menu, dir) :is(ul, menu, dir) { list-style-type: circle; }
        :is(ol, ul, menu, dir) :is(ol, ul, menu, dir) :is(ul, menu, dir) { list-style-type: square; }
        span, a, strong, b, em, i, code {
            display: inline;
        }
        strong, b {
            font-weight: 700;
        }
        a {
            color: #0066cc;
            text-decoration: underline;
        }
        code {
            background-color: #f1f5f9;
        }
        /* HTML §Rendering: the elements whose text is italic. `cite`, `dfn`,
           `var` and `address` are in the same row of that table as `em` and
           `i`, and leaving them out is how `<cite>` ends up upright while the
           `<em>` beside it is not. */
        em, i, cite, dfn, var, address {
            font-style: italic;
        }
        /* HTML §Rendering: the elements whose text is monospaced. Without
           this the engine had a `monospace` generic family it could resolve
           and no element that ever asked for it, so `<pre>` -- the element
           whose whole purpose is that its columns line up -- was laid out
           proportional. */
        pre, xmp, plaintext, listing, code, kbd, samp, tt {
            font-family: monospace;
        }
        body {
            margin: 8px;
            font-size: 16px;
        }
        /* HTML §Rendering: `hr` is a zero-content block whose inset border is
           the visible rule. The DOM style sheet already reports this border;
           layout's separate sheet must carry it too. */
        hr {
            border-style: inset;
            border-width: 1px;
            color: gray;
        }
        /* HTML §Rendering 15.3.1: the six headings are bold, sized and
           margined in em of the heading's own font (0.67em of 2em's 32px is
           the 21.44px the standard's sheet answers). The old fixed 28/22/18px
           sizes and 16/12/10px margins were the numbers of an older survey;
           h4, h5 and h6 were left 16px, upright and unmargined. */
        h1, h2, h3, h4, h5, h6 {
            font-weight: 700;
        }
        h1 { font-size: 2em; margin: 0.67em 0; }
        h2 { font-size: 1.5em; margin: 0.83em 0; }
        h3 { font-size: 1.17em; margin: 1em 0; }
        h4 { margin: 1.33em 0; }
        h5 { font-size: 0.83em; margin: 1.67em 0; }
        h6 { font-size: 0.67em; margin: 2.33em 0; }
        /* HTML's Rendering section gives `p` `margin-block: 1em`, resolved
           against the element's own font size: 16px at the default text size,
           and 10px inside a `font-size:10px` block, which is what Chromium
           answers. The old fixed `8px` was half the default, and because a
           paragraph's top margin collapses up through `body` and `html` it put
           every box on a page that begins with a paragraph 8px too high
           (Phase 1070). */
        p {
            margin: 1em 0;
        }
        /* HTML §Rendering: a list has the margins of a block and its indent is
           its padding, so `<ul><li>` is indented as a browser draws it, not two
           bare lines at the page's edge (Phase 1130); the margin is 1em of the
           list's own font, and `menu` and `dir` are lists the same way
           (Phase 1299). */
        ul, ol, menu, dir {
            margin: 1em 0;
            padding-left: 40px;
        }
        /* HTML §Rendering: a list inside a list has no vertical margin. The
           :is() form is the standard's sheet's own rule and covers every
           pairing of the four list elements, not only ul and ol (Phase 1299). */
        :is(ol, ul, menu, dir) :is(ol, ul, menu, dir) {
            margin-top: 0;
            margin-bottom: 0;
        }
        /* HTML §Rendering: a blockquote and a figure are indented on both
           sides and carry a block's vertical margin; a pre, a listing and a
           dl carry the vertical margin alone; they were drawn with none
           (Phase 1146, Phase 1299). */
        blockquote, figure {
            margin: 1em 40px;
        }
        pre, listing, dl {
            margin: 1em 0;
        }
        /* HTML §Rendering: a dd is indented by its definition list's 40px,
           where the layout drew it at the page's edge (Phase 1299). */
        dd {
            margin-left: 40px;
        }
        /* HTML §Rendering 15.3.1: the relative sizes of the standard's sheet.
           The keywords compose -- a small inside a small is smaller again --
           where a fixed pixel size would not (Phase 1299). */
        small, sub, sup {
            font-size: smaller;
        }
        big {
            font-size: larger;
        }
        /* HTML §Rendering 15.3.11: a fieldset keeps 2px of margin on its
           sides and its own padding inside its border, and a legend 2px of
           padding on its sides; the layout drew none of it (Phase 1299). */
        fieldset {
            margin-left: 2px;
            margin-right: 2px;
            padding: 0.35em 0.75em 0.625em;
        }
        legend {
            padding-left: 2px;
            padding-right: 2px;
        }
        dialog p {
            margin: 16px 0;
        }
        /* Native form controls use the browser's small UI font and chrome,
           rather than the page's inherited 16px text metrics. The native
           widgets are painted by the ordinary box painter, so keep their
           default dimensions and colors in the UA cascade. */
        button, input[type="button"], input[type="submit"], input[type="reset"] {
            font-family: Arial, sans-serif;
            font-size: 13.3333px;
            line-height: 15px;
            color: #000000;
            background-color: #efefef;
            border: 2px solid #767676;
            border-radius: 2px;
            padding: 1px 6px;
        }
        button + button {
            margin-left: 5px;
        }
        /* Native checkbox/radio appearance is a UA value, so author none or
           initial wins while revert restores it. HTML folds the type value. */
        input[type="checkbox"], input[type="radio"] { appearance: auto; }
        /* Match the 122px native select border box at this UI font size:
           114px content + 4px horizontal padding + 4px border. */
        select {
            font-family: Arial, sans-serif;
            font-size: 13.3333px;
            color: #000000;
            background-color: #ffffff;
            border: 2px solid #101010;
            border-radius: 4px;
            width: 114px;
            height: 15px;
            padding: 0 2px;
            vertical-align: middle;
            margin-top: 2px;
        }
        dialog label {
            margin-right: 5px;
        }
        /* HTML §Rendering 15.3.3, the dialog box. This is the standard's own
           rule (the `dialog:not([open])` half of it is the hard-coded display
           default above, which also has to answer for `open="false"`). The
           `Canvas`/`CanvasText` system colours are written as the colours the
           engine's canvas and text actually are, since it has no system-colour
           keywords. `inset-inline-start/end` is spelled `left`/`right`: the
           engine has no logical properties, and the page has no writing mode
           but the horizontal one.

           The width is `fit-content` because a dialog is as wide as it needs
           to be, not as wide as the viewport -- that is the whole reason its
           content is not one long line. */
        dialog {
            position: absolute;
            left: 0;
            right: 0;
            width: fit-content;
            height: fit-content;
            margin: auto;
            border: solid;
            padding: 1em;
            background-color: #ffffff;
            color: #222222;
        }
        /* `showModal()` makes the dialog modal as well as open: fixed rather
           than absolutely positioned, solved against the block insets too (so
           `margin: auto` centres it on both axes), and kept off the edges of a
           small viewport. `:modal` is what tells the two states apart; a dialog
           opened with `show()` keeps the rule above. The standard also says
           `overflow: auto`: even without painted scrollbars, it must clip the
           contents. The painter emits the dialog's chrome first and clips at
           its padding edge, so the border and background stay visible. */
        dialog:modal {
            position: fixed;
            overflow: auto;
            top: 0;
            bottom: 0;
            max-width: calc(100% - 6px - 2em);
            max-height: calc(100% - 6px - 2em);
        }
        /* The elements whose content is an isolated bidirectional sequence
           (HTML §Rendering, the `unicode-bidi: isolate` row). This is the
           twin of the same list in kElementDefaults (js/DomStyleBindings.cpp)
           so that what a script is told and what layout does agree; the two
           sheets are separate because the computed-value cascade answers in
           text and this one answers in typed values. */
        address, blockquote, center, dialog, div, figure, figcaption, footer, form, header, hr, legend, listing, main, p,
        plaintext, pre, search, xmp, article, aside, h1, h2, h3, h4, h5, h6, hgroup, nav, section, table, caption, colgroup,
        col, thead, tbody, tfoot, tr, td, th, dir, dd, dl, dt, menu, ol, ul, li, bdi, output { unicode-bidi: isolate }
        /* HTML §Rendering: `bdo` isolates its contents as well as overriding
           their direction. The isolate keeps surrounding neutrals from
           resolving against the forced-direction text. */
        bdo { unicode-bidi: isolate-override }
        /* The top layer's `::backdrop`, CSS Positioned Layout 4 §7.2: the box
           the size of the viewport that every element rendered in the top
           layer has beneath it, for which that element is the originating
           element. The standard's own UA rule is the first; `display: block`
           is what blockification makes of the initial `inline` on an
           absolutely positioned box (CSS Display 3 §2.7), written out because
           this sheet answers in typed values and no layout pass does it.
           `dialog::backdrop` is HTML §15.3.3's rule. Nothing here is
           inherited: the pseudo-element inherits from nothing. */
        ::backdrop {
            position: fixed;
            top: 0;
            right: 0;
            bottom: 0;
            left: 0;
            display: block;
        }
        dialog::backdrop {
            background-color: rgba(0, 0, 0, 0.1);
        }
    )";
    return CssParser::parse(ua_css);
}

StyleResolver::StyleResolver() : m_ua_sheet(default_user_agent_stylesheet()) {}

void StyleResolver::index_sheet(SelectorIndex& index, const StyleSheet& sheet,
                                std::size_t sheet_index, std::size_t& source_order) {
    for (std::size_t ri = 0; ri < sheet.rules.size(); ++ri) {
        const auto& rule = sheet.rules[ri];
        for (std::size_t si = 0; si < rule.selectors.size(); ++si) {
            const auto& selector = rule.selectors[si];
            if (selector.parts.empty()) continue;
            const auto& rightmost = selector.parts.back();
            IndexedSelector entry{sheet_index, ri, si, source_order++};
            if (!rightmost.id.empty()) {
                index.by_id[rightmost.id].push_back(entry);
            } else if (!rightmost.classes.empty()) {
                // Index each selector by one necessary condition only. The
                // full selector is still checked after candidate retrieval.
                index.by_class[rightmost.classes.front()].push_back(entry);
            } else if (!rightmost.tag_name.empty() && rightmost.tag_name != "*") {
                index.by_tag[rightmost.tag_name].push_back(entry);
            } else {
                // Attribute- and pseudo-only selectors, universal selectors,
                // and :host rules have no id/class/tag key to narrow by.
                index.universal.push_back(entry);
            }
        }
    }
}

void StyleResolver::add_stylesheet(const StyleSheet& sheet) {
    m_depth_cache.clear();
    m_desc_prefix_cache.clear();
    for (const auto& layer : sheet.layers) {
        if (!layer.empty() &&
            std::find(m_layer_order.begin(), m_layer_order.end(), layer) == m_layer_order.end()) {
            m_layer_order.push_back(layer);
        }
    }
    for (const auto& rule : sheet.rules) {
        if (!rule.layer_name.empty() &&
            std::find(m_layer_order.begin(), m_layer_order.end(), rule.layer_name) == m_layer_order.end()) {
            m_layer_order.push_back(rule.layer_name);
        }
    }
    m_author_sheets.push_back(sheet);
    index_sheet(m_author_selector_index, m_author_sheets.back(),
                m_author_sheets.size() - 1, m_next_author_selector_order);
}

int StyleResolver::layer_rank(const std::string& layer_name) const {
    if (layer_name.empty()) return -1;
    auto it = std::find(m_layer_order.begin(), m_layer_order.end(), layer_name);
    if (it == m_layer_order.end()) return -1;
    return static_cast<int>(it - m_layer_order.begin());
}

// CSS Scoping 1 §3: `:host` matches the host of a shadow tree from that tree's
// own stylesheet. In a document stylesheet it matches nothing, so a selector
// whose compound carries a top-level `:host` never styles an element here.
// Only the top-level pseudo-class counts: `:not(:host)` and `:is(:host)` are
// still tested by the matcher, as Chromium tests them.
static bool has_top_level_host_pseudo(const Selector& selector) {
    for (const auto& part : selector.parts) {
        for (const auto& pc : part.pseudo_classes) {
            if (pc.name == "host") return true;
        }
    }
    return false;
}

std::vector<StyleResolver::IndexedSelector> StyleResolver::indexed_candidates(
    const std::shared_ptr<Element>& element) const {
    std::vector<IndexedSelector> candidates = m_author_selector_index.universal;
    auto append = [&](const auto& map, const std::string& key) {
        auto it = map.find(key);
        if (it != map.end()) candidates.insert(candidates.end(), it->second.begin(), it->second.end());
    };

    const std::string id = element->id();
    if (!id.empty()) append(m_author_selector_index.by_id, id);
    append(m_author_selector_index.by_tag, element->tag_name());

    const std::string class_attr = element->get_attribute("class");
    // Any ASCII whitespace separates class names, not only a space: markup
    // formatted by a tool breaks a long list of classes across lines.
    const auto is_class_space = [](char c) {
        return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
    };
    std::size_t pos = 0;
    while (pos < class_attr.size()) {
        while (pos < class_attr.size() && is_class_space(class_attr[pos])) ++pos;
        const std::size_t start = pos;
        while (pos < class_attr.size() && !is_class_space(class_attr[pos])) ++pos;
        if (pos > start) append(m_author_selector_index.by_class, class_attr.substr(start, pos - start));
    }

    std::sort(candidates.begin(), candidates.end(), [](const IndexedSelector& a, const IndexedSelector& b) {
        return a.source_order < b.source_order;
    });
    candidates.erase(
        std::unique(candidates.begin(), candidates.end(), [](const IndexedSelector& a, const IndexedSelector& b) {
            return a.source_order == b.source_order;
        }),
        candidates.end());
    return candidates;
}

// Parse a strictly signed base-10 integer (optional single sign, then at
// least one digit). CSS tokenises the parts of an <an+b> formula separately,
// so this rejects anything that is not one token's worth of number: "+1" is
// valid, "1.5", "x", "" and "++1" are not (the caller decides what an empty
// part means).
static bool parse_b_integer(const std::string& text, int& out) {
    size_t i = 0;
    int sign = 1;
    if (i < text.size() && (text[i] == '+' || text[i] == '-')) {
        sign = text[i] == '-' ? -1 : 1;
        ++i;
    }
    if (i >= text.size()) return false;
    long value = 0;
    for (; i < text.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c < '0' || c > '9') return false;
        value = value * 10 + static_cast<long>(c - '0');
        if (value > 0x7fffffffL) return false;
    }
    out = static_cast<int>(sign * value);
    return true;
}

// The <an+b> micro-syntax ignores whitespace tokens: `:nth-child(2n + 1)`
// and `:nth-child(2n+1)` are the same formula, and so are the spaces around
// a sign (`+ 1` is `+1`).
static void erase_css_whitespace(std::string& text) {
    text.erase(std::remove_if(text.begin(), text.end(), [](unsigned char c) {
                   return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
               }),
               text.end());
}

static bool match_nth_formula(int idx, std::string_view formula_text) {
    std::string formula(css_trim_view(formula_text));
    std::transform(formula.begin(), formula.end(), formula.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    erase_css_whitespace(formula);

    if (formula.empty()) return false;
    if (formula == "odd") return (idx % 2 != 0);
    if (formula == "even") return (idx % 2 == 0);

    const size_t n_pos = formula.find('n');
    if (n_pos == std::string::npos) {
        // A plain integer: matches only that position.
        int b = 0;
        return parse_b_integer(formula, b) && idx == b;
    }

    // The coefficient: empty, a bare sign, or a signed integer; anything
    // else ("2nn", "1.5n", "xn") makes the formula invalid.
    const std::string a_text = formula.substr(0, n_pos);
    int a = 1;
    if (a_text.empty() || a_text == "+") {
        a = 1;
    } else if (a_text == "-") {
        a = -1;
    } else if (!parse_b_integer(a_text, a)) {
        return false;
    }

    // The offset: empty (0) or a signed integer.
    const std::string b_text = formula.substr(n_pos + 1);
    int b = 0;
    if (!b_text.empty() && !parse_b_integer(b_text, b)) {
        return false;
    }

    if (a == 0) return idx == b;
    const int diff = idx - b;
    if (diff % a != 0) return false;
    return (diff / a) >= 0;
}

static bool match_attr_operator(const std::shared_ptr<Element>& element, const AttributeMatch& am) {
    if (!element->has_attribute(am.name)) return false;
    if (am.op.empty()) return true;
    std::string found = element->get_attribute(am.name);
    std::string wanted = am.value;
    // Phase 735: HTML 4.16.2 folds the *values* of its own list of attribute
    // names on an HTML element in an HTML document — `lang` and `type` among
    // them — whatever the `i` flag asks, and the `s` flag folds none of them.
    // The rule is the script matcher's, asked from the same function: the two
    // matchers were missing it in the same way, and Phase 733's differential
    // graded both omissions.
    std::string name_lower(am.name);
    for (char& c : name_lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (attribute_value_folds(*element, name_lower, am.ignore_case, am.case_sensitive)) {
        for (char& c : found) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        for (char& c : wanted) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    if (am.op == "=") return found == wanted;
    if (am.op == "~=") {
        if (wanted.empty()) return false;
        size_t i = 0;
        while (i < found.size()) {
            while (i < found.size() && css_is_space(found[i])) ++i;
            size_t start = i;
            while (i < found.size() && !css_is_space(found[i])) ++i;
            if (i > start && found.compare(start, i - start, wanted) == 0) return true;
        }
        return false;
    }
    if (am.op == "|=") {
        return found == wanted ||
               (found.size() > wanted.size() && found.compare(0, wanted.size(), wanted) == 0 &&
                found[wanted.size()] == '-');
    }
    if (am.op == "^=") return !wanted.empty() && found.compare(0, wanted.size(), wanted) == 0;
    if (am.op == "$=") {
        return !wanted.empty() && found.size() >= wanted.size() &&
               found.compare(found.size() - wanted.size(), wanted.size(), wanted) == 0;
    }
    if (am.op == "*=") return !wanted.empty() && found.find(wanted) != std::string::npos;
    return false;
}

bool StyleResolver::matches_simple_selector(const std::shared_ptr<Element>& element, const SimpleSelector& sel) const {
    if (!sel.tag_name.empty() && sel.tag_name != "*" && sel.tag_name != element->tag_name()) {
        return false;
    }
    if (!sel.id.empty() && sel.id != element->id()) {
        return false;
    }
    for (const auto& cls : sel.classes) {
        if (!element->has_class(cls)) {
            return false;
        }
    }
    if (!sel.attribute_matches.empty()) {
        for (const auto& am : sel.attribute_matches) {
            if (!match_attr_operator(element, am)) return false;
        }
    } else {
        for (const auto& [attr_name, attr_val] : sel.attributes) {
            if (!element->has_attribute(attr_name)) {
                return false;
            }
            if (!attr_val.empty() && element->get_attribute(attr_name) != attr_val) {
                return false;
            }
        }
    }

    // Match pseudo-classes
    if (!sel.pseudo_classes.empty()) {
        auto parent = element->parent();
        // The sibling list is materialized only when a pseudo-class asks for
        // it. Building it eagerly cost one walk of the parent's children per
        // rule per element: a page whose elements share one parent of 120,000
        // children paid that walk for the sheet's own `:is()` rules, and the
        // cascade was quadratic in the page's element count (Phase 1238: the
        // list-nesting rules were the first sheet rules with a
        // pseudo-class). What a branch reads below is what it read before.
        std::vector<std::shared_ptr<Element>> sibling_elements;
        bool sibling_elements_ready = false;
        auto the_sibling_elements = [&]() -> const std::vector<std::shared_ptr<Element>>& {
            if (!sibling_elements_ready) {
                if (parent) {
                    for (const auto& child : parent->children()) {
                        if (auto el_child = std::dynamic_pointer_cast<Element>(child)) {
                            sibling_elements.push_back(el_child);
                        }
                    }
                }
                sibling_elements_ready = true;
            }
            return sibling_elements;
        };

        for (const auto& pc : sel.pseudo_classes) {
            const std::string& name = pc.name;
            const std::string& arg = pc.argument;

            if (name == "first-child") {
                const auto& sibling_elements = the_sibling_elements();
                if (sibling_elements.empty() || sibling_elements.front() != element) return false;
            } else if (name == "last-child") {
                const auto& sibling_elements = the_sibling_elements();
                if (sibling_elements.empty() || sibling_elements.back() != element) return false;
            } else if (name == "only-child") {
                const auto& sibling_elements = the_sibling_elements();
                if (sibling_elements.size() != 1 || sibling_elements.front() != element) return false;
            } else if (name == "nth-child" || name == "nth-last-child") {
                if (pc.compiled_arg) {
                    if (!pc.compiled_arg->matches(*element)) return false;
                    continue;
                }
                const auto& sibling_elements = the_sibling_elements();
                int idx = 1;
                bool found = false;
                for (size_t i = 0; i < sibling_elements.size(); ++i) {
                    if (sibling_elements[i] == element) {
                        idx = (name == "nth-last-child")
                                  ? static_cast<int>(sibling_elements.size() - i)
                                  : static_cast<int>(i) + 1;
                        found = true;
                        break;
                    }
                }
                if (!found || !match_nth_formula(idx, arg)) return false;
            } else if (name == "first-of-type") {
                std::shared_ptr<Element> first;
                for (const auto& sib : the_sibling_elements()) {
                    if (sib->tag_name() == element->tag_name()) { first = sib; break; }
                }
                if (first != element) return false;
            } else if (name == "last-of-type") {
                std::shared_ptr<Element> last;
                for (const auto& sib : the_sibling_elements()) {
                    if (sib->tag_name() == element->tag_name()) last = sib;
                }
                if (last != element) return false;
            } else if (name == "only-of-type") {
                int count = 0;
                bool mine = false;
                for (const auto& sib : the_sibling_elements()) {
                    if (sib->tag_name() == element->tag_name()) {
                        ++count;
                        if (sib == element) mine = true;
                    }
                }
                if (!mine || count != 1) return false;
            } else if (name == "nth-of-type" || name == "nth-last-of-type") {
                std::vector<std::shared_ptr<Element>> of_type;
                for (const auto& sib : the_sibling_elements()) {
                    if (sib->tag_name() == element->tag_name()) of_type.push_back(sib);
                }
                int idx = 1;
                bool found = false;
                for (size_t i = 0; i < of_type.size(); ++i) {
                    if (of_type[i] == element) {
                        idx = (name == "nth-last-of-type")
                                  ? static_cast<int>(of_type.size() - i)
                                  : static_cast<int>(i) + 1;
                        found = true;
                        break;
                    }
                }
                if (!found || !match_nth_formula(idx, arg)) return false;
            } else if (name == "empty") {
                for (const auto& ch : element->children()) {
                    if (ch->is_element()) return false;
                    if (ch->is_text() && !ch->text_content().empty()) return false;
                }
            } else if (name == "root") {
                if (!parent || !parent->is_document()) return false;
            } else if (name == "hover") {
                if (!element->is_hovered()) return false;
            } else if (name == "focus" || name == "focus-visible") {
                if (!element->is_focused()) return false;
            } else if (name == "active") {
                if (!element->is_active()) return false;
            } else if (name == "disabled") {
                if (!forms::is_disabled(*element)) return false;
            } else if (name == "enabled") {
                if (!forms::can_be_disabled(*element) || forms::is_disabled(*element)) return false;
            } else if (name == "valid") {
                if (forms::validity_for_selector(*element) != 1) return false;
            } else if (name == "invalid") {
                if (forms::validity_for_selector(*element) != 2) return false;
            } else if (name == "checked") {
                // The control's state now, not its `checked` attribute.
                if (!forms::matches_checked(*element)) return false;
            } else if (name == "modal") {
                // HTML: the element is the document's modal dialog. Every other
                // dynamic state in this list answers from live document state,
                // and so does this one; without the case the name fell through
                // to "matches", which made `dialog:modal` true for every dialog.
                auto document = element->owner_document();
                if (!document || document->modal_dialog().get() != element.get()) return false;
            } else if (name == "popover-open") {
                if (!element->popover_open()) return false;
            } else if (name == "open") {
                if (element->is_foreign() ||
                    (element->tag_name() != "details" && element->tag_name() != "dialog") ||
                    element->find_attribute_ns("", "open") == nullptr) {
                    return false;
                }
            } else if (name == "playing") {
                if (element->is_foreign() ||
                    (element->tag_name() != "video" && element->tag_name() != "audio") ||
                    element->is_media_paused()) {
                    return false;
                }
            } else if (name == "paused") {
                if (element->is_foreign() ||
                    (element->tag_name() != "video" && element->tag_name() != "audio") ||
                    !element->is_media_paused()) {
                    return false;
                }
            } else if (name == "muted") {
                if (element->is_foreign() ||
                    (element->tag_name() != "video" && element->tag_name() != "audio") ||
                    !element->is_media_muted()) {
                    return false;
                }
            } else if (name == "link" || name == "any-link" || name == "-webkit-any-link") {
                bool is_link = false;
                if (element->element_namespace() == ElementNamespace::HTML) {
                    is_link = (element->tag_name() == "a" || element->tag_name() == "area") &&
                              element->find_attribute_ns("", "href") != nullptr;
                } else if (element->element_namespace() == ElementNamespace::SVG) {
                    is_link = element->tag_name() == "a" &&
                              (element->find_attribute_ns("", "href") != nullptr ||
                               element->find_attribute_ns("http://www.w3.org/1999/xlink", "href") != nullptr);
                }
                if (!is_link) return false;
            } else if (name == "seeking" || name == "stalled" || name == "buffering" ||
                       name == "volume-locked" || name == "picture-in-picture" ||
                       name == "future" || name == "past" || name == "current" ||
                       name == "active-view-transition" || name == "-webkit-autofill") {
                return false;
            } else if (name == "not") {
                if (arg.empty()) return false;
                if (pc.compiled_arg) {
                    if (pc.compiled_arg->matches(*element)) return false;
                } else {
                    SelectorList wrapped;
                    SelectorList list;
                    if (!SelectorList::parse(":not(" + arg + ")", wrapped) ||
                        !SelectorList::parse(arg, list) ||
                        list.matches(*element)) {
                        return false;
                    }
                }
            } else if (name == "has") {
                if (!pc.compiled_arg || !pc.compiled_arg->matches(*element)) return false;
            } else if (name == "is" || name == "where" || name == "matches") {
                if (pc.compiled_arg) {
                    if (!pc.compiled_arg->matches(*element)) return false;
                } else {
                    SelectorList list;
                    if (!SelectorList::parse(":" + name + "(" + arg + ")", list) || !list.matches(*element)) {
                        return false;
                    }
                }
            } else if (name == "host") {
                // Host pseudo-class matches if this element has a shadow root
                if (!element->shadow_root()) return false;
                if (!arg.empty()) {
                    if (pc.compiled_arg) {
                        if (!pc.compiled_arg->matches(*element)) return false;
                    } else {
                        SelectorList wrapped;
                        SelectorList list;
                        if (!SelectorList::parse(":host(" + arg + ")", wrapped) ||
                            !SelectorList::parse(arg, list) ||
                            !list.matches(*element)) {
                            return false;
                        }
                    }
                }
            } else if (name == "lang") {
                // Selectors 4 `:lang()` (Phase 735): the element's content
                // language — the nearest `lang` on the element or an ancestor,
                // in an HTML document — against the one language range of the
                // argument. The range is read per match the way an uncompiled
                // `:not()` argument is; the language lookup and the range rule
                // are the script matcher's, from the same functions, so the
                // two paths cannot disagree about what a language is. An
                // argument that is not one bare range — a list, a quote, a
                // wildcard, anything Chrome 158 and nwsapi both reject —
                // matches nothing, the way an invalid selector styles nothing
                // here.
                std::string lang;
                bool matched = false;
                if (element_language(*element, lang)) {
                    std::size_t b = 0, e = arg.size();
                    while (b < e && css_is_space(arg[b])) ++b;
                    while (e > b && css_is_space(arg[e - 1])) --e;
                    std::string range(arg, b, e - b);
                    bool ok = !range.empty();
                    for (char& c : range) {
                        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                        ok = ok && ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-');
                    }
                    matched = ok && language_range_matches(range, lang);
                }
                if (!matched) return false;
            } else if (name == "dir") {
                // Selectors 4 `:dir(ltr)` / `:dir(rtl)`: walk the element and
                // its HTML ancestors (crossing a shadow boundary to its host)
                // for the nearest `ltr` or `rtl` `dir` attribute, defaulting to
                // `ltr` when none is set. Any other argument (`""`, `sideways`,
                // etc.) never matches.
                const std::string_view wanted_view = css_trim_view(arg);
                const bool want_ltr = ascii_iequals(wanted_view, "ltr");
                const bool want_rtl = !want_ltr && ascii_iequals(wanted_view, "rtl");
                if (!want_ltr && !want_rtl) return false;
                bool is_rtl = false;
                std::shared_ptr<Node> hold;
                for (const Element* e = element.get(); e;) {
                    if (!e->is_foreign()) {
                        if (const std::string* d = e->attribute("dir")) {
                            if (ascii_iequals(*d, "ltr")) {
                                is_rtl = false;
                                break;
                            }
                            if (ascii_iequals(*d, "rtl")) {
                                is_rtl = true;
                                break;
                            }
                        }
                    }
                    hold = e->parent();
                    if (!hold) break;
                    if (hold->is_element()) {
                        e = static_cast<const Element*>(hold.get());
                    } else if (const auto* sr = dynamic_cast<const ShadowRoot*>(hold.get())) {
                        auto host = sr->host();
                        e = host.get();
                        hold = std::move(host);
                    } else {
                        e = nullptr;
                    }
                }
                if (want_rtl != is_rtl) return false;
            } else if (name == "before" || name == "after" || name == "first-line" || name == "first-letter" ||
                       name == "backdrop" || name == "state") {
                return false;
            }
        }
    }

    return true;
}

bool StyleResolver::matches_selector(const std::shared_ptr<Element>& element, const Selector& selector) const {
    return match_selector_impl(element, selector, nullptr);
}

bool StyleResolver::part_name_of(const Selector& selector, std::string& name) {
    if (!selector.has_pseudo_element || selector.parts.empty()) return false;
    const auto& pcs = selector.parts.back().pseudo_classes;
    for (std::size_t i = 0; i < pcs.size(); ++i) {
        if (pcs[i].name != "part") continue;
        // A pseudo-class written after `::part()` answers for the part element,
        // a state this cascade does not hold yet (the script matcher refuses
        // such a selector too): the rule is no part rule, rather than one that
        // asks the host.
        if (i + 1 != pcs.size()) return false;
        // The argument is the one identifier the parser read; spaces around
        // it are not part of the name.
        name.clear();
        for (const char c : pcs[i].argument) {
            if (c != ' ' && c != '\t' && c != '\n' && c != '\r' && c != '\f') name += c;
        }
        return !name.empty();
    }
    return false;
}

bool StyleResolver::matches_part_of_host(const std::shared_ptr<Element>& host, const Selector& selector,
                                         Specificity* out_spec) const {
    if (selector.parts.empty() || !host) return false;
    Selector plain = selector;
    plain.has_pseudo_element = false;
    plain.pseudo_element = 0;
    // The `::part(...)` entry is the subject's last pseudo, and the host is
    // matched without it.
    auto& pcs = plain.parts.back().pseudo_classes;
    for (std::size_t i = pcs.size(); i > 0; --i) {
        if (pcs[i - 1].name == "part") {
            pcs.erase(pcs.begin() + static_cast<long>(i - 1));
            break;
        }
    }
    Specificity spec;
    if (!match_selector_impl(host, plain, &spec)) return false;
    spec.tags += 1; // Selectors 4 §17: a pseudo-element is a type selector
    if (out_spec) *out_spec = spec;
    return true;
}

/// `matches_selector` for a selector that names a pseudo-element: the element
/// it belongs to is matched by everything *except* that pseudo-element. Phase
/// 215; `match_selector_impl` refuses every `::` selector, which is right for
/// styling the element itself and wrong for asking whether the element owns a
/// `::before` box.
bool StyleResolver::matches_selector_for_pseudo(const std::shared_ptr<Element>& element,
                                               const Selector& selector, int which) const {
    if (selector.parts.empty() || !element) return false;
    if (!selector.has_pseudo_element || selector.pseudo_element != which) return false;
    Selector plain = selector;
    plain.has_pseudo_element = false;
    plain.pseudo_element = 0;
    // The pseudo-element is also recorded as a pseudo-class of the last simple
    // selector, and `matches_simple_selector` rejects `before`/`after` by name
    // there. Remove exactly that entry -- and only from the last part, since a
    // `::before` in a non-subject position is not a selector for this element.
    if (!plain.parts.empty()) {
        auto& pcs = plain.parts.back().pseudo_classes;
        const char* name = which == 1 ? "before" : which == 2 ? "after" : which == 4 ? "first-letter" : "backdrop";
        for (std::size_t i = pcs.size(); i > 0; --i) {
            if (pcs[i - 1].name == name) { pcs.erase(pcs.begin() + static_cast<long>(i - 1)); break; }
        }
    }
    return match_selector_impl(element, plain, nullptr);
}

bool StyleResolver::match_selector_impl(const std::shared_ptr<Element>& element, const Selector& selector, Specificity* out_spec) const {
    if (selector.parts.empty() || selector.has_pseudo_element || !element) return false;

    const size_t n = selector.parts.size();
    if (!matches_simple_selector(element, selector.parts.back())) return false;

    auto add_part_spec = [](Specificity& total, const SimpleSelector& part, const Element& el) {
        if (part.compiled) {
            long packed = part.compiled->matching_specificity(el);
            if (packed >= 0) {
                total.ids += static_cast<int>(packed / 1000000L);
                total.classes += static_cast<int>((packed / 1000L) % 1000L);
                total.tags += static_cast<int>(packed % 1000L);
                return;
            }
        }
        auto s = part.specificity();
        total.ids += s.ids;
        total.classes += s.classes;
        total.tags += s.tags;
    };

    bool any_dynamic = selector.any_dynamic_specificity;
    if (!selector.metadata_computed && out_spec) {
        any_dynamic = false;
        for (const auto& part : selector.parts) {
            if (part.has_dynamic_specificity) {
                any_dynamic = true;
                break;
            }
        }
    }
    if (out_spec && !any_dynamic) {
        *out_spec = selector.specificity();
    }

    if (n == 1) {
        if (out_spec && any_dynamic) {
            Specificity total;
            add_part_spec(total, selector.parts[0], *element);
            *out_spec = total;
        }
        return true;
    }

    CombinatorKind kind = selector.combinator_kind;
    size_t min_anc = selector.min_ancestors;
    if (!selector.metadata_computed) {
        bool all_desc = true;
        bool all_det = true;
        bool all_gsib = true;
        min_anc = 0;
        for (size_t i = 0; i + 1 < n; ++i) {
            Combinator c = (i < selector.combinators.size()) ? selector.combinators[i] : Combinator::Descendant;
            if (c == Combinator::Descendant || c == Combinator::Child) ++min_anc;
            if (c != Combinator::Descendant) all_desc = false;
            if (c != Combinator::Child && c != Combinator::AdjacentSibling) all_det = false;
            if (c != Combinator::GeneralSibling) all_gsib = false;
        }
        if (all_det) kind = CombinatorKind::AllDeterministic;
        else if (all_desc) kind = CombinatorKind::AllDescendant;
        else if (all_gsib) kind = CombinatorKind::AllGeneralSibling;
        else kind = CombinatorKind::Mixed;
    }

    if (min_anc > 0) {
        auto dit = m_depth_cache.find(element.get());
        if (dit != m_depth_cache.end() && dit->second < min_anc) {
            return false;
        }
    }

    auto parent_element = [](const Element& el) -> std::shared_ptr<Element> {
        auto p = el.parent();
        if (p && p->is_element()) return std::static_pointer_cast<Element>(p);
        return nullptr;
    };
    auto prev_element_sibling = [](const Element& el) -> std::shared_ptr<Element> {
        auto s = el.previous_sibling();
        while (s) {
            if (s->is_element()) return std::static_pointer_cast<Element>(s);
            s = s->previous_sibling();
        }
        return nullptr;
    };

    const bool track_spec = (out_spec != nullptr && any_dynamic);
    std::vector<std::shared_ptr<Element>> matched_els;
    if (track_spec) matched_els.resize(n);

    auto finalize_spec = [&]() {
        if (!track_spec) return;
        Specificity total;
        for (size_t i = 0; i < n; ++i) {
            add_part_spec(total, selector.parts[i], *matched_els[i]);
        }
        *out_spec = total;
    };

    if (kind == CombinatorKind::AllDeterministic) {
        std::shared_ptr<Element> curr = element;
        if (track_spec) matched_els[n - 1] = curr;
        for (size_t idx = n - 1; idx > 0; --idx) {
            Combinator comb = (idx - 1 < selector.combinators.size())
                                  ? selector.combinators[idx - 1]
                                  : Combinator::Descendant;
            curr = (comb == Combinator::Child) ? parent_element(*curr) : prev_element_sibling(*curr);
            if (!curr || !matches_simple_selector(curr, selector.parts[idx - 1])) return false;
            if (track_spec) matched_els[idx - 1] = curr;
        }
        finalize_spec();
        return true;
    }

    if (kind == CombinatorKind::AllDescendant) {
        if (n > 32 && !track_spec && m_desc_prefix_cache.size() < 32) {
            auto& pmap = m_desc_prefix_cache[&selector];
            auto par = parent_element(*element);
            size_t par_prefix = 0;
            if (par) {
                std::vector<std::shared_ptr<Element>> chain;
                std::shared_ptr<Element> cur = par;
                while (cur) {
                    auto it = pmap.find(cur.get());
                    if (it != pmap.end() && it->second.parent == cur->parent().get()) {
                        par_prefix = it->second.prefix;
                        break;
                    }
                    chain.push_back(cur);
                    cur = parent_element(*cur);
                }
                for (size_t i = chain.size(); i > 0; --i) {
                    const auto& node = chain[i - 1];
                    if (par_prefix < n - 1 && matches_simple_selector(node, selector.parts[par_prefix])) {
                        ++par_prefix;
                    }
                    pmap[node.get()] = {node->parent().get(), par_prefix};
                }
            }
            return par_prefix >= n - 1;
        }
        std::shared_ptr<Element> curr = parent_element(*element);
        if (track_spec) matched_els[n - 1] = element;
        size_t idx = n - 1;
        while (idx > 0 && curr) {
            if (matches_simple_selector(curr, selector.parts[idx - 1])) {
                if (track_spec) matched_els[idx - 1] = curr;
                --idx;
                if (idx == 0) {
                    finalize_spec();
                    return true;
                }
            }
            curr = parent_element(*curr);
        }
        return false;
    }

    if (kind == CombinatorKind::AllGeneralSibling) {
        std::shared_ptr<Element> curr = prev_element_sibling(*element);
        if (track_spec) matched_els[n - 1] = element;
        size_t idx = n - 1;
        while (idx > 0 && curr) {
            if (matches_simple_selector(curr, selector.parts[idx - 1])) {
                if (track_spec) matched_els[idx - 1] = curr;
                --idx;
                if (idx == 0) {
                    finalize_spec();
                    return true;
                }
            }
            curr = prev_element_sibling(*curr);
        }
        return false;
    }

    // General mixed-combinator matcher: iterative DFS with exact (Element*, idx) failure memoization.
    struct FailKey {
        const Element* el;
        size_t idx;
        bool operator==(const FailKey& o) const { return el == o.el && idx == o.idx; }
    };
    struct FailHash {
        size_t operator()(const FailKey& k) const {
            size_t h = reinterpret_cast<uintptr_t>(k.el);
            h ^= k.idx * 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
            return h;
        }
    };
    struct Frame {
        size_t idx;
        std::shared_ptr<Element> el;
        bool on_fail_mark;
    };

    std::unordered_set<FailKey, FailHash> failed;
    std::vector<Frame> stack;
    stack.push_back({n - 1, element, false});

    std::vector<std::shared_ptr<Element>> candidates;
    while (!stack.empty()) {
        Frame f = std::move(stack.back());
        stack.pop_back();

        if (f.on_fail_mark) {
            failed.insert({f.el.get(), f.idx});
            continue;
        }

        if (failed.count({f.el.get(), f.idx})) continue;
        if (track_spec) matched_els[f.idx] = f.el;
        if (f.idx == 0) {
            finalize_spec();
            return true;
        }

        const size_t next_idx = f.idx - 1;
        Combinator comb = (next_idx < selector.combinators.size())
                              ? selector.combinators[next_idx]
                              : Combinator::Descendant;

        switch (comb) {
            case Combinator::Child: {
                auto pel = parent_element(*f.el);
                if (pel && !failed.count({pel.get(), next_idx}) &&
                    matches_simple_selector(pel, selector.parts[next_idx])) {
                    stack.push_back({f.idx, std::move(f.el), true});
                    stack.push_back({next_idx, std::move(pel), false});
                } else {
                    failed.insert({f.el.get(), f.idx});
                }
                break;
            }
            case Combinator::AdjacentSibling: {
                auto prev = prev_element_sibling(*f.el);
                if (prev && !failed.count({prev.get(), next_idx}) &&
                    matches_simple_selector(prev, selector.parts[next_idx])) {
                    stack.push_back({f.idx, std::move(f.el), true});
                    stack.push_back({next_idx, std::move(prev), false});
                } else {
                    failed.insert({f.el.get(), f.idx});
                }
                break;
            }
            case Combinator::GeneralSibling: {
                candidates.clear();
                for (auto sib = prev_element_sibling(*f.el); sib; sib = prev_element_sibling(*sib)) {
                    if (!failed.count({sib.get(), next_idx})) {
                        if (matches_simple_selector(sib, selector.parts[next_idx])) {
                            candidates.push_back(sib);  // the loop still advances from sib
                        } else {
                            failed.insert({sib.get(), next_idx});
                        }
                    }
                }
                if (!candidates.empty()) {
                    stack.push_back({f.idx, std::move(f.el), true});
                    for (auto it = candidates.rbegin(); it != candidates.rend(); ++it) {
                        stack.push_back({next_idx, std::move(*it), false});
                    }
                } else {
                    failed.insert({f.el.get(), f.idx});
                }
                break;
            }
            case Combinator::Descendant:
            default: {
                candidates.clear();
                for (auto anc = parent_element(*f.el); anc; anc = parent_element(*anc)) {
                    if (!failed.count({anc.get(), next_idx})) {
                        if (matches_simple_selector(anc, selector.parts[next_idx])) {
                            candidates.push_back(anc);  // the loop still advances from anc
                        } else {
                            failed.insert({anc.get(), next_idx});
                        }
                    }
                }
                if (!candidates.empty()) {
                    stack.push_back({f.idx, std::move(f.el), true});
                    for (auto it = candidates.rbegin(); it != candidates.rend(); ++it) {
                        stack.push_back({next_idx, std::move(*it), false});
                    }
                } else {
                    failed.insert({f.el.get(), f.idx});
                }
                break;
            }
        }
    }

    return false;
}

/// The percentage a gap declaration names, or `kNoPercent` when it is a
/// length. `parse_length` leaves a percentage's raw number behind — it has
/// no containing block to resolve it against — and the layout stage
/// resolves this one against the content box in the gap's own axis (Box
/// Alignment 3 §8.3; row 89, where `gap: 5%` of a 400px container is 20px).
static float gap_percent_of(std::string_view val) {
    std::string text(css_trim_view(val));
    if (text.empty() || text.back() != '%') return kNoPercent;
    text.pop_back();
    try {
        return std::stof(text);
    } catch (...) {
        return kNoPercent;
    }
}

/// Whether a value is one math function and nothing else -- `calc(4em)`,
/// `abs(-4em)`, `min(1px, 2em)`. Text beside the function, joined by an
/// operator (`abs(-4em) + 4px`), is no value of any length property (CSS
/// Values 4 §10.1), and a length parse that only reads the first number would
/// take it for one (Phase 1477).
/// Whether an operator sits outside the value's parentheses, joining a math
/// function to text: `abs(-4em) + 4px`, `2 * calc(1px)`. Such a value is no
/// length, and a length parse that reads its first number would take it for
/// one (CSS Values 4 §10.1; Chromium 158 refuses both, Phase 1477).
static bool operator_beside_math_fn(std::string_view value) {
    int depth = 0;
    for (const char c : value) {
        if (c == '(') {
            ++depth;
        } else if (c == ')') {
            if (depth > 0) --depth;
        } else if (depth == 0 && (c == '+' || c == '*' || c == '/')) {
            return true;
        }
    }
    return false;
}

static bool math_function_is_whole(std::string_view value) {
    const std::string_view text = css_trim_view(value);
    if (text.empty() || text.back() != ')') return false;
    const std::size_t open = text.find('(');
    if (open == std::string_view::npos || open == 0) return false;
    for (std::size_t i = 0; i < open; ++i) {
        const char c = text[i];
        if (!std::isalpha(static_cast<unsigned char>(c)) && c != '-') return false;
    }
    int depth = 0;
    for (std::size_t i = open; i < text.size(); ++i) {
        if (text[i] == '(') ++depth;
        else if (text[i] == ')') {
            if (--depth == 0) return i + 1 == text.size();
        }
    }
    return false;
}

float StyleResolver::parse_length(std::string_view val, float default_val) const {
    val = css_trim_view(val);
    if (val.empty() || val == "auto" || val == "none" || val == "normal") return default_val;

    {
        std::string low(val);
        for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (low.find("calc(") != std::string::npos || low.find("min(") != std::string::npos ||
            low.find("max(") != std::string::npos || low.find("clamp(") != std::string::npos ||
            low.find("abs(") != std::string::npos || low.find("sign(") != std::string::npos) {
            if (!math_function_is_whole(val)) return default_val;
            // A math function is a length only when it makes one: a `sign()`
            // or a `calc(0)` is a number, and no length's slot takes it
            // (`width: sign(-4em)` and `width: calc(0)` are no declarations in
            // Chromium 158, Phase 1477).
            litebird::CalcNode node;
            if (litebird::calc_parse(std::string(val), node) &&
                (litebird::calc_detail::type_mask(node) &
                 (litebird::calc_detail::kLength | litebird::calc_detail::kPercent)) == 0u) {
                return default_val;
            }
            std::string resolved = resolve_calc_functions(std::string(val), m_viewport_width);
            std::string rlow = resolved;
            for (char& c : rlow) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (rlow == "invalid" || rlow.find("calc(") != std::string::npos ||
                rlow.find("min(") != std::string::npos || rlow.find("max(") != std::string::npos ||
                rlow.find("clamp(") != std::string::npos || rlow.find("abs(") != std::string::npos ||
                rlow.find("sign(") != std::string::npos) {
                return default_val;
            }
            // The substitution answers the function; text left beside it is no
            // part of a length, so `abs(-4em) + 4px` is no declaration at all
            // (CSS Values 4 §10.1, and Chromium 158's answer).
            std::size_t used = 0;
            try {
                (void)std::stof(resolved, &used);
            } catch (...) {
                return default_val;
            }
            if (std::string_view(resolved).substr(used) != "px") return default_val;
            return parse_length(resolved, default_val);
        }
    }

    // Split the numeric part from its unit; the unit decides the scale factor.
    std::size_t consumed = 0;
    float number = 0.0f;
    try {
        number = std::stof(std::string(val), &consumed);
    } catch (...) {
        return default_val;
    }

    std::string unit;
    for (std::size_t i = consumed; i < val.size(); ++i) {
        const char c = val[i];
        if (css_is_space(c)) continue;
        if (c == '%') { unit = "%"; break; }
        unit.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }

    if (unit.empty() || unit == "px") return number;
    if (unit == "em") return number * m_em_base;
    if (unit == "rem") return number * m_root_font_size;
    if (unit == "ex" || unit == "ch") return number * m_em_base * 0.5f;
    if (unit == "pt") return number * 96.0f / 72.0f;
    if (unit == "pc") return number * 16.0f;
    if (unit == "in") return number * 96.0f;
    if (unit == "cm") return number * 96.0f / 2.54f;
    if (unit == "mm") return number * 96.0f / 25.4f;
    if (unit == "q") return number * 96.0f / 101.6f;
    if (unit == "vw" || unit == "dvw" || unit == "svw" || unit == "lvw") {
        return number * m_viewport_width / 100.0f;
    }
    if (unit == "vh" || unit == "dvh" || unit == "svh" || unit == "lvh") {
        return number * m_viewport_height / 100.0f;
    }
    if (unit == "vmin" || unit == "dvmin" || unit == "svmin" || unit == "lvmin") {
        return number * std::min(m_viewport_width, m_viewport_height) / 100.0f;
    }
    if (unit == "vmax" || unit == "dvmax" || unit == "svmax" || unit == "lvmax") {
        return number * std::max(m_viewport_width, m_viewport_height) / 100.0f;
    }
    // Percentages need a containing block, which a length parser does not
    // have; they are resolved by the layout stage instead.
    return number;
}

/// True when the last non-space character is '%': the value is a percentage
/// and must be resolved against a containing block at layout time.
static bool is_percentage_value(std::string_view val) {
    for (auto it = val.rbegin(); it != val.rend(); ++it) {
        if (*it == ' ') continue;
        return *it == '%';
    }
    return false;
}

/// The share a box length of a property that cannot be negative keeps: a
/// negative percentage is not a share, so the declaration answers as if that
/// part were not written, as a negative length of the same property does.
static float non_negative_share(float share) {
    return share >= 0.0f ? share : kNoPercent;
}

/// The properties whose percentage is a share of the containing block -- which
/// CSS 2.1 §10.3.7 and following name and the cascade is not told what is. A
/// `calc()` in one of them keeps its percentage rather than being made a share
/// of the viewport: the length part is stored apart from the share and
/// `LayoutBox::resolve_percentages` adds the two once the block is named. This
/// is the half finding 199 left open, and `font-size` and `line-height` are
/// not here because their basis is the font, which the cascade does have.
static bool defers_its_percentage(std::string_view prop) {
    static const std::string_view kBoxLengths[] = {
        "width",       "height",      "min-width",      "max-width",
        "min-height",  "max-height",  "margin-top",     "margin-right",
        "margin-bottom", "margin-left", "padding-top",  "padding-right",
        "padding-bottom", "padding-left", "top",        "right",
        "bottom",      "left",        "text-indent",
        "inset-block-start", "inset-block-end", "inset-inline-start",
        "inset-inline-end",
        "margin-block-start", "margin-block-end", "margin-inline-start",
        "margin-inline-end", "padding-block-start", "padding-block-end",
        "padding-inline-start", "padding-inline-end",
    };
    for (const std::string_view name : kBoxLengths) {
        if (prop == name) return true;
    }
    return false;
}

/// The slot of `CalcParts::Deferred` a property's kept expression goes in, or
/// `kCount` for a property that keeps none. The name is the physical one: the
/// caller passes the `side` a logical property was resolved to.
static ComputedStyle::CalcParts::Deferred::Slot deferred_slot(const std::string& name) {
    using Slot = ComputedStyle::CalcParts::Deferred::Slot;
    if (name == "width") return Slot::kWidth;
    if (name == "height") return Slot::kHeight;
    if (name == "min-width") return Slot::kMinWidth;
    if (name == "max-width") return Slot::kMaxWidth;
    if (name == "min-height") return Slot::kMinHeight;
    if (name == "max-height") return Slot::kMaxHeight;
    if (name == "margin-top") return Slot::kMarginTop;
    if (name == "margin-right") return Slot::kMarginRight;
    if (name == "margin-bottom") return Slot::kMarginBottom;
    if (name == "margin-left") return Slot::kMarginLeft;
    if (name == "padding-top") return Slot::kPaddingTop;
    if (name == "padding-right") return Slot::kPaddingRight;
    if (name == "padding-bottom") return Slot::kPaddingBottom;
    if (name == "padding-left") return Slot::kPaddingLeft;
    if (name == "top") return Slot::kInsetTop;
    if (name == "right") return Slot::kInsetRight;
    if (name == "bottom") return Slot::kInsetBottom;
    if (name == "left") return Slot::kInsetLeft;
    if (name == "text-indent") return Slot::kTextIndent;
    return Slot::kCount;
}

// Whether a calculation mentions a percentage at all. A `min()` of two
// lengths beside a `%` in a unit this evaluator does not know is not a basis
// question, and the cascade's own `resolve_calc_functions` still answers it.
static bool calc_has_percentage(const litebird::CalcNode& node) {
    if (node.kind == litebird::CalcNode::Dimension && node.unit == "%") return true;
    for (const auto& child : node.children) {
        if (calc_has_percentage(child)) return true;
    }
    return false;
}

/// Rewrites the font-relative units of a kept expression into the pixels they
/// stand for on the element being cascaded: `em` is its own font size, `rem`
/// the root element's. Both are known here, at the only place the cascade sees
/// them; layout, which answers the expression, has only the box and its
/// containing block.
static void resolve_font_units(litebird::CalcNode& node, float em, float rem) {
    if (node.kind == litebird::CalcNode::Dimension) {
        if (node.unit == "em") {
            node.number *= em;
            node.unit = "px";
        } else if (node.unit == "rem") {
            node.number *= rem;
            node.unit = "px";
        }
        return;
    }
    for (auto& child : node.children) resolve_font_units(child, em, rem);
}

/// Splits a math function that carries a percentage into the length part it
/// already knows and the share it is waiting on a containing block for
/// (CSS Values 4 §10.1: `calc(50% + 2px)` is both at once). `em` and `rem` are
/// what those two units mean here.
///
/// A `min()`/`max()`/`clamp()` comparing a percentage against a length has no
/// such split -- the comparison needs the basis -- so `deferred` comes back
/// holding the expression's canonical text and the two numbers are zero; the
/// caller keeps it and layout answers it. False, and the caller answers the
/// value the way it always has, for anything else this cannot resolve without
/// a basis it does not have: no math function, no percentage in it, or a unit
/// nothing here resolves (a viewport unit, a font metric).
static bool split_calc_percentage(std::string_view value, float em, float rem,
                                  float& pixels, float& percent, std::string& deferred) {
    litebird::CalcNode node;
    if (!litebird::calc_parse(std::string(value), node)) return false;
    litebird::CalcContext ctx;
    ctx.em = em;
    ctx.rem = rem;
    litebird::CalcTriple triple;
    if (litebird::calc_eval(node, ctx, triple) && triple.dimension) {
        // A calculation with no percentage left in it is a length, and a
        // length is the cascade's to answer -- `resolve_calc_functions` does
        // it, and does it for every property, not only these.
        if (triple.percent == 0.0) return false;
        pixels = static_cast<float>(triple.px);
        percent = static_cast<float>(triple.percent);
        return true;
    }
    // A `min()`, `max()` or `clamp()` comparing a percentage against a length
    // is the one thing this split cannot do: the comparison is of magnitudes
    // and a percentage is not one until it has the containing block to be a
    // share of (CSS Values 4 §10.1). Give the evaluator a basis -- any basis
    // -- and it resolves; that is the test for "this is a basis question".
    // Anything else that fails here (a viewport unit, a font metric) is left
    // to `resolve_calc_functions`, which has the viewport.
    if (!calc_has_percentage(node)) return false;
    ctx.percent_basis = 100.0;
    if (!litebird::calc_eval(node, ctx, triple) || !triple.dimension) return false;
    // The kept expression is answered at layout, against a containing block
    // the cascade does not have -- but `em` and `rem` are not of the block:
    // they are the element's own font size and the root's, both of which the
    // cascade has just settled. Rewrite them to the pixels they stand for
    // before the text is stored, or `width: min(50%, 10em)` is compared
    // against 16px wherever the box is laid out (the element's 25px font
    // made Chromium's 250 where the engine answered 160).
    litebird::CalcNode kept = node;
    resolve_font_units(kept, em, rem);
    deferred = litebird::calc_detail::serialize_root(kept);
    if (deferred.empty()) return false;
    pixels = 0.0f;
    percent = 0.0f;
    return true;
}

EdgeSizes StyleResolver::parse_box_edges(std::string_view val, EdgeSizes* percent_out) const {
    std::vector<float> nums;
    std::vector<bool> is_pct;
    std::stringstream ss{std::string(val)};
    std::string token;
    while (ss >> token) {
        const bool pct = is_percentage_value(token);
        is_pct.push_back(pct);
        // Percentages keep their raw number here; the pixel edge stays 0.
        nums.push_back(pct ? 0.0f : parse_length(token, 0.0f));
    }

    auto to_edges = [](const std::vector<float>& v, const std::vector<bool>& p, float fallback) {
        std::vector<float> out(4, fallback);
        const std::size_t n = v.size();
        if (n == 1) { out = {v[0], v[0], v[0], v[0]}; }
        else if (n == 2) { out = {v[0], v[1], v[0], v[1]}; }
        else if (n == 3) { out = {v[0], v[1], v[2], v[1]}; }
        else if (n >= 4) { out = {v[0], v[1], v[2], v[3]}; }
        (void)p;
        return out;
    };

    if (percent_out) {
        // Recover the raw percentage numbers for the edges that used one.
        std::vector<float> raw;
        std::stringstream raw_ss{std::string(val)};
        while (raw_ss >> token) {
            float number = 0.0f;
            try { number = std::stof(token); } catch (...) { number = 0.0f; }
            raw.push_back(is_percentage_value(token) ? number : kNoPercent);
        }
        const auto edges = to_edges(raw, is_pct, kNoPercent);
        *percent_out = EdgeSizes(edges[0], edges[1], edges[2], edges[3]);
    }

    if (nums.size() == 1) {
        return EdgeSizes(nums[0]);
    } else if (nums.size() == 2) {
        return EdgeSizes(nums[0], nums[1], nums[0], nums[1]);
    } else if (nums.size() == 3) {
        return EdgeSizes(nums[0], nums[1], nums[2], nums[1]);
    } else if (nums.size() >= 4) {
        return EdgeSizes(nums[0], nums[1], nums[2], nums[3]);
    }
    return EdgeSizes(0.0f);
}

static ComputedStyle::GridTrackDef parse_single_grid_track(const std::string& token) {
    ComputedStyle::GridTrackDef def;
    if (token.starts_with("minmax(") && token.ends_with(")")) {
        std::string inside = token.substr(7, token.size() - 8);
        size_t comma = inside.find(',');
        if (comma != std::string::npos) {
            std::string min_part = inside.substr(0, comma);
            std::string max_part = inside.substr(comma + 1);
            css_trim(min_part);
            css_trim(max_part);

            if (min_part.ends_with("px")) {
                try { def.min_px = std::stof(min_part.substr(0, min_part.size() - 2)); } catch (...) {}
            } else if (min_part != "0") {
                try { def.min_px = std::stof(min_part); } catch (...) {}
            }

            if (max_part.ends_with("fr")) {
                float fr = 1.0f;
                try { fr = std::stof(max_part.substr(0, max_part.size() - 2)); } catch (...) {}
                def.max_fr = std::max(0.1f, fr);
            } else if (max_part == "auto") {
                // `auto` is content-sized (CSS Grid §7.2.3), not a fraction: the
                // same -1 maximum an implicit auto track has.
                def.max_px = -1.0f;
            } else if (max_part.ends_with("px")) {
                try { def.max_px = std::stof(max_part.substr(0, max_part.size() - 2)); } catch (...) {}
            } else {
                try { def.max_px = std::stof(max_part); } catch (...) {}
            }
        }
        return def;
    }

    if (token.ends_with("fr")) {
        std::string num_part = token.substr(0, token.size() - 2);
        float fr = 1.0f;
        try { fr = std::stof(num_part); } catch (...) {}
        def.max_fr = std::max(0.1f, fr);
    } else if (token == "auto") {
        // Content-sized: the -1 maximum an implicit auto track has (CSS Grid §7.2.3).
        def.max_px = -1.0f;
    } else {
        float px = 0.0f;
        try { px = std::stof(token); } catch (...) {}
        def.min_px = px;
        def.max_px = px;
    }
    return def;
}

// grid-auto-rows values: `auto`, a length, `minmax(<length>|auto, <length>|auto)`,
// and a flex value. The flex value is `auto` here, because a track of a
// definite height is not sized by a fraction in this layout yet (open in
// Phase 712). A percentage is `auto` for the same reason. The grammar has
// already accepted the text; this only reads it.
// One side of a grid placement: a positive line, `auto` (both 0), or `span N`
// (line 0, count N). Returns false for anything else.
static bool parse_grid_side(std::string text, int& line, int& count) {
    css_trim(text);
    std::string lower = text;
    for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (lower == "auto") { line = 0; count = 0; return true; }
    if (lower.compare(0, 4, "span") == 0) {
        std::istringstream in(lower.substr(4));
        int n = 0;
        std::string rest;
        if ((in >> n) && n >= 1 && !(in >> rest)) { line = 0; count = n; return true; }
        return false;
    }
    try {
        size_t used = 0;
        int n = std::stoi(lower, &used);
        if (used == lower.size() && n > 0) { line = n; count = 0; return true; }
    } catch (...) {
    }
    return false;
}

bool StyleResolver::parse_grid_auto_rows(std::string_view val,
                                        std::vector<ComputedStyle::GridAutoRowDef>& out) const {
    std::string normalized;
    if (!litebird::grid_auto_tracks(val, normalized)) return false;

    // Split the normalized list at the spaces outside parentheses.
    std::vector<std::string> tokens;
    std::string current;
    int depth = 0;
    for (char c : normalized) {
        if (c == '(') ++depth;
        if (c == ')') --depth;
        if (c == ' ' && depth == 0) {
            if (!current.empty()) tokens.push_back(current);
            current.clear();
        } else {
            current += c;
        }
    }
    if (!current.empty()) tokens.push_back(current);

    // A length, or -1 for `auto`. A percentage or a flex value is `auto` too.
    auto size_of = [&](std::string_view text) -> float {
        if (text == "auto" || text.ends_with("%") || text.ends_with("fr")) return -1.0f;
        return parse_length(text, 0.0f);
    };

    std::vector<ComputedStyle::GridAutoRowDef> rows;
    for (const std::string& token : tokens) {
        ComputedStyle::GridAutoRowDef def;
        if (token.starts_with("minmax(") && token.ends_with(")")) {
            std::string inside = token.substr(7, token.size() - 8);
            size_t comma = inside.find(',');
            if (comma == std::string::npos) return false;
            std::string min_text = inside.substr(0, comma);
            std::string max_text = inside.substr(comma + 1);
            css_trim(min_text);
            css_trim(max_text);
            float min_px = size_of(min_text);
            float max_px = size_of(max_text);
            def.min_px = std::max(0.0f, min_px);       // `auto` as a minimum is 0
            def.max_px = max_px < 0.0f ? -1.0f : max_px;
        } else {
            float px = size_of(token);
            if (px < 0.0f) {
                def = {};                               // auto
            } else {
                def.min_px = def.max_px = px;           // fixed
            }
        }
        rows.push_back(def);
    }
    out = std::move(rows);
    return true;
}

static void parse_grid_template(std::string_view val,
                                std::vector<float>& legacy_tracks,
                                std::vector<ComputedStyle::GridTrackDef>& defs,
                                bool& is_auto_fit,
                                ComputedStyle::GridTrackDef& auto_fit_def) {
    legacy_tracks.clear();
    defs.clear();
    is_auto_fit = false;

    std::string s(val);

    size_t rep_pos = s.find("repeat(");
    while (rep_pos != std::string::npos) {
        int depth = 0;
        size_t close_pos = std::string::npos;
        for (size_t i = rep_pos; i < s.size(); ++i) {
            if (s[i] == '(') depth++;
            else if (s[i] == ')') {
                depth--;
                if (depth == 0) {
                    close_pos = i;
                    break;
                }
            }
        }

        if (close_pos != std::string::npos) {
            std::string inside = s.substr(rep_pos + 7, close_pos - (rep_pos + 7));
            size_t comma = inside.find(',');
            if (comma != std::string::npos) {
                std::string count_str = inside.substr(0, comma);
                std::string item_str = inside.substr(comma + 1);
                css_trim(count_str);
                css_trim(item_str);

                if (count_str == "auto-fit" || count_str == "auto-fill") {
                    is_auto_fit = true;
                    auto_fit_def = parse_single_grid_track(item_str);
                    auto_fit_def.is_auto_fit = (count_str == "auto-fit");
                    auto_fit_def.is_auto_fill = (count_str == "auto-fill");
                    s.erase(rep_pos, close_pos - rep_pos + 1);
                    break;
                } else {
                    int count = 1;
                    try { count = std::stoi(count_str); } catch (...) {}
                    std::string rep_expanded;
                    for (int i = 0; i < count; ++i) {
                        if (i > 0) rep_expanded += " ";
                        rep_expanded += item_str;
                    }
                    s.replace(rep_pos, close_pos - rep_pos + 1, rep_expanded);
                }
            }
        }
        rep_pos = s.find("repeat(", rep_pos + 1);
    }

    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) i++;
        if (i >= s.size()) break;
        size_t token_start = i;
        int pdepth = 0;
        while (i < s.size()) {
            if (s[i] == '(') pdepth++;
            else if (s[i] == ')') pdepth--;
            else if (std::isspace(static_cast<unsigned char>(s[i])) && pdepth == 0) {
                break;
            }
            i++;
        }
        std::string token = s.substr(token_start, i - token_start);
        if (!token.empty() && token.front() == '[') continue; // a line name is not a track
        auto def = parse_single_grid_track(token);
        defs.push_back(def);

        if (def.max_fr > 0.0f) {
            legacy_tracks.push_back(-def.max_fr);
        } else if (def.max_px < 0.0f) {
            // The flat list keeps `auto` as the one-fraction it has always been
            // written as; the structured track is what sizes it now.
            legacy_tracks.push_back(-1.0f);
        } else {
            legacy_tracks.push_back(def.min_px);
        }
    }
}

static std::vector<FilterFunction> parse_css_filters(std::string_view val) {
    std::vector<FilterFunction> filters;
    auto split_paren_tokens = [](std::string_view text) {
        std::vector<std::string> tokens;
        std::string current;
        int depth = 0;
        for (char c : text) {
            if (c == '(') ++depth;
            else if (c == ')' && depth > 0) --depth;
            if (std::isspace(static_cast<unsigned char>(c)) && depth == 0) {
                if (!current.empty()) { tokens.push_back(std::move(current)); current.clear(); }
            } else {
                current.push_back(c);
            }
        }
        if (!current.empty()) tokens.push_back(std::move(current));
        return tokens;
    };

    std::string s(val);
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && (std::isspace(static_cast<unsigned char>(s[i])) || s[i] == ',')) i++;
        if (i >= s.size()) break;
        size_t open_p = s.find('(', i);
        if (open_p == std::string::npos) break;
        std::string name = s.substr(i, open_p - i);
        css_trim(name);

        // Match the closing ')' accounting for nested function calls such as
        // drop-shadow(2px 4px oklch(0.6 0.2 30)) or rgba(0, 0, 0, 0.5).
        size_t close_p = std::string::npos;
        int depth = 0;
        for (size_t k = open_p; k < s.size(); ++k) {
            if (s[k] == '(') ++depth;
            else if (s[k] == ')') {
                --depth;
                if (depth == 0) { close_p = k; break; }
            }
        }
        if (close_p == std::string::npos) break;
        std::string arg = s.substr(open_p + 1, close_p - (open_p + 1));
        css_trim(arg);

        FilterFunction fn;
        if (name == "blur") {
            fn.type = FilterType::Blur;
            try { fn.blur_radius = std::stof(arg); } catch (...) {}
            fn.amount = fn.blur_radius;
        } else if (name == "brightness") {
            fn.type = FilterType::Brightness;
            float v = 1.0f;
            if (!arg.empty() && arg.back() == '%') {
                try { v = std::stof(arg.substr(0, arg.size() - 1)) / 100.0f; } catch (...) {}
            } else {
                try { v = std::stof(arg); } catch (...) {}
            }
            fn.amount = v;
        } else if (name == "contrast") {
            fn.type = FilterType::Contrast;
            float v = 1.0f;
            if (!arg.empty() && arg.back() == '%') {
                try { v = std::stof(arg.substr(0, arg.size() - 1)) / 100.0f; } catch (...) {}
            } else {
                try { v = std::stof(arg); } catch (...) {}
            }
            fn.amount = v;
        } else if (name == "grayscale") {
            fn.type = FilterType::Grayscale;
            float v = 1.0f;
            if (!arg.empty() && arg.back() == '%') {
                try { v = std::stof(arg.substr(0, arg.size() - 1)) / 100.0f; } catch (...) {}
            } else {
                try { v = std::stof(arg); } catch (...) {}
            }
            fn.amount = v;
        } else if (name == "sepia") {
            fn.type = FilterType::Sepia;
            float v = 1.0f;
            if (!arg.empty() && arg.back() == '%') {
                try { v = std::stof(arg.substr(0, arg.size() - 1)) / 100.0f; } catch (...) {}
            } else {
                try { v = std::stof(arg); } catch (...) {}
            }
            fn.amount = v;
        } else if (name == "invert") {
            fn.type = FilterType::Invert;
            float v = 1.0f;
            if (!arg.empty() && arg.back() == '%') {
                try { v = std::stof(arg.substr(0, arg.size() - 1)) / 100.0f; } catch (...) {}
            } else {
                try { v = std::stof(arg); } catch (...) {}
            }
            fn.amount = v;
        } else if (name == "opacity") {
            fn.type = FilterType::Opacity;
            float v = 1.0f;
            if (!arg.empty() && arg.back() == '%') {
                try { v = std::stof(arg.substr(0, arg.size() - 1)) / 100.0f; } catch (...) {}
            } else {
                try { v = std::stof(arg); } catch (...) {}
            }
            fn.amount = v;
        } else if (name == "drop-shadow") {
            fn.type = FilterType::DropShadow;
            fn.color = Color::black();
            const auto toks = split_paren_tokens(arg);
            std::vector<float> lengths;
            for (const auto& tok : toks) {
                Color parsed;
                if (Color::looks_like_color(tok) && Color::try_parse(tok, parsed)) {
                    fn.color = parsed;
                } else {
                    try { lengths.push_back(std::stof(tok)); } catch (...) {}
                }
            }
            if (lengths.size() >= 2) {
                fn.dx = lengths[0];
                fn.dy = lengths[1];
                if (lengths.size() >= 3) fn.blur_radius = lengths[2];
            }
        }
        if (fn.type != FilterType::None) {
            filters.push_back(fn);
        }
        i = close_p + 1;
    }
    return filters;
}

static void parse_grid_template_areas(std::string_view val, std::unordered_map<std::string, ComputedStyle::GridAreaRect>& areas) {
    areas.clear();
    std::string s(val);
    int current_row = 1;
    size_t i = 0;
    while (i < s.size()) {
        size_t q_start = s.find('"', i);
        if (q_start == std::string::npos) {
            q_start = s.find('\'', i);
        }
        if (q_start == std::string::npos) break;
        char quote = s[q_start];
        size_t q_end = s.find(quote, q_start + 1);
        if (q_end == std::string::npos) break;

        std::string row_str = s.substr(q_start + 1, q_end - (q_start + 1));
        std::stringstream ss(row_str);
        std::string cell;
        int current_col = 1;
        while (ss >> cell) {
            if (cell != "." && cell != "...") {
                auto it = areas.find(cell);
                if (it == areas.end()) {
                    ComputedStyle::GridAreaRect r;
                    r.row_start = current_row;
                    r.row_end = current_row + 1;
                    r.col_start = current_col;
                    r.col_end = current_col + 1;
                    areas[cell] = r;
                } else {
                    it->second.row_start = std::min(it->second.row_start, current_row);
                    it->second.row_end = std::max(it->second.row_end, current_row + 1);
                    it->second.col_start = std::min(it->second.col_start, current_col);
                    it->second.col_end = std::max(it->second.col_end, current_col + 1);
                }
            }
            current_col++;
        }
        current_row++;
        i = q_end + 1;
    }
}

/// CSS 2.1 8.5.3 border style keywords, lowercased. Returns nullopt for
/// anything else (the caller then leaves the declaration unapplied, which is
/// how an invalid keyword is dropped everywhere else in the cascade).
std::optional<BorderStyle> border_style_of(std::string_view lower) {
    if (lower == "none") return BorderStyle::None;
    if (lower == "hidden") return BorderStyle::Hidden;
    if (lower == "dotted") return BorderStyle::Dotted;
    if (lower == "dashed") return BorderStyle::Dashed;
    if (lower == "solid") return BorderStyle::Solid;
    if (lower == "double") return BorderStyle::Double;
    if (lower == "groove") return BorderStyle::Groove;
    if (lower == "ridge") return BorderStyle::Ridge;
    if (lower == "inset") return BorderStyle::Inset;
    if (lower == "outset") return BorderStyle::Outset;
    return std::nullopt;
}

/// The 1-to-4 keyword form `border-style` takes (CSS 2.1 8.5.3), top/right/
/// bottom/left like every other box shorthand. Global keywords: `initial` /
/// `unset` are `none`; `inherit` keeps what the copy of the parent's style
/// already holds.
std::optional<EdgeStyles> border_styles_of(std::string_view val) {
    std::string lower(val);
    for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    // Global keywords the box form may take as its whole value.
    if (lower == "initial" || lower == "unset") return EdgeStyles{};
    if (lower == "inherit") return std::nullopt;  // caller keeps the inherited edge
    std::vector<BorderStyle> styles;
    std::size_t at = 0;
    const std::size_t n = lower.size();
    auto is_space = [](char c) {
        return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
    };
    while (at < n) {
        while (at < n && is_space(lower[at])) ++at;
        if (at >= n) break;
        std::size_t end = at;
        while (end < n && !is_space(lower[end])) ++end;
        auto style = border_style_of(std::string_view(lower).substr(at, end - at));
        if (!style) return std::nullopt;
        styles.push_back(*style);
        at = end;
    }
    if (styles.empty() || styles.size() > 4) return std::nullopt;
    switch (styles.size()) {
        case 1: return EdgeStyles(styles[0]);
        case 2: return EdgeStyles(styles[0], styles[1], styles[0], styles[1]);
        case 3: return EdgeStyles(styles[0], styles[1], styles[2], styles[1]);
        default: return EdgeStyles(styles[0], styles[1], styles[2], styles[3]);
    }
}

namespace {

/// One token of a one-to-four box shorthand (`margin`, `padding`,
/// `border-width`, `border-style`, `inset`) judged against the grammar its
/// longhands read (CSS Values 4 §4.1, CSS Backgrounds 3 §3): a length or
/// percentage in a unit `parse_length` knows, `auto` where a side may be it,
/// `thin`/`medium`/`thick` beside a border width, a calc() the shared parser
/// can fold to a length. A CSS-wide keyword is the whole value and never one
/// side of it (CSS Cascade 5 §2), so the caller checks that; `var()`/`env()`
/// tokens are refused here because the cascade resolves them before the split
/// -- one that survives was unresolved, and Chromium 158 then computes the
/// declaration to its unset value rather than to the sides that parsed.
/// Chromium rejects a declaration with any token outside the grammar (CSS
/// Syntax 3 §4.1.4), so `false` here invalidates the declaration whole.
bool box_split_token_valid(const std::string& prop, const std::string& token) {
    std::string lower;
    lower.reserve(token.size());
    for (char c : token) lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    if (css_holds_variable_call(lower) || lower.find("env(") != std::string::npos) return false;
    if (lower == "auto") return prop == "margin" || prop == "inset";
    if (lower == "thin" || lower == "medium" || lower == "thick") return prop == "border-width";
    if (prop == "border-style") return border_style_of(lower).has_value();
    // A percentage is a length wherever one is allowed; a border width takes
    // none (CSS Backgrounds 3 §3).
    if (!token.empty() && token.back() == '%') {
        if (prop == "border-width") return false;
        const std::string number = token.substr(0, token.size() - 1);
        try {
            std::size_t consumed = 0;
            const double parsed = std::stod(number, &consumed);
            return consumed == number.size() && std::isfinite(parsed);
        } catch (...) {
            return false;
        }
    }
    if (lower.starts_with("calc(") || lower.starts_with("min(") || lower.starts_with("max(") ||
        lower.starts_with("clamp(")) {
        if (!lower.ends_with(")")) return false;
        std::string folded;
        if (!canonicalize_calc_folded(token, folded, true)) return calc_refused(token);
        return true;
    }
    // A number with one of the units parse_length reads, or the unitless
    // zero (CSS Values 4 §6.1). The unknown-unit path of parse_length reads
    // the number alone, which is why it is not used as the judge here.
    std::size_t consumed = 0;
    double number = 0;
    try {
        number = std::stod(token, &consumed);
    } catch (...) {
        return false;
    }
    if (consumed == token.size()) return number == 0.0;
    if (!std::isfinite(number)) return false;
    const std::string unit = lower.substr(consumed);
    if (prop == "border-width" && number < 0.0) return false;
    static const std::unordered_set<std::string> kUnits = {
        "px", "em", "rem", "ex", "ch", "pt", "pc", "in", "cm", "mm", "q",
        "vw", "vh", "vmin", "vmax",
        "dvw", "dvh", "dvmin", "dvmax", "svw", "svh", "svmin", "svmax",
        "lvw", "lvh", "lvmin", "lvmax"};
    return kUnits.count(unit) == 1;
}

/// The CSS-wide keywords of CSS Cascade 5 §2: valid as a whole value of any
/// property, never beside another component of a shorthand.
bool box_global_keyword(const std::string& lower) {
    return lower == "inherit" || lower == "initial" || lower == "unset" ||
           lower == "revert" || lower == "revert-layer";
}

/// A used border width (CSS Backgrounds 3 §3): `thin`, `medium` and `thick`
/// are 1px, 3px and 5px, and anything else is the length the caller parsed.
float line_width_px(const std::string& lower, float parsed) {
    if (lower == "thin") return 1.0f;
    if (lower == "medium") return 3.0f;
    if (lower == "thick") return 5.0f;
    return parsed;
}

}  // namespace

bool StyleResolver::expand_shorthand(const std::string& prop, const std::string& val,
                                      std::vector<std::pair<std::string, std::string>>& out) const {
    auto trim = [](std::string_view text) { return css_trim_view(text); };
    auto split_tokens = [&](std::string_view text) {
        std::vector<std::string> tokens;
        std::string current;
        int depth = 0;
        for (char c : text) {
            if (c == '(') ++depth;
            if (c == ')') --depth;
            if (std::isspace(static_cast<unsigned char>(c)) && depth == 0) {
                if (!current.empty()) { tokens.push_back(current); current.clear(); }
            } else {
                current.push_back(c);
            }
        }
        if (!current.empty()) tokens.push_back(current);
        return tokens;
    };
    auto is_color_token = [](const std::string& token) {
        return Color::looks_like_color(token);
    };

    // CSS Lists 3 §3: `list-style` is `<'list-style-position'> ||
    // <'list-style-image'> || <'list-style-type'>`, in any order, any of the
    // three omitted. `none` alone sets the image and the type both to `none`
    // (CSS Lists 3 §3: "if one `none` is present, it sets both"). The layout
    // draws the type, so the expansion reaches `list-style-type` at least;
    // the position and the image are set from what the value named so an
    // author declaration cannot leave them at the initial by accident.
    if (prop == "list-style") {
        const auto tokens = split_tokens(val);
        std::string type, image, position;
        int nones = 0;
        for (const auto& token : tokens) {
            std::string low = token;
            for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (low == "inside" || low == "outside") {
                position = low;
            } else if (low.rfind("url(", 0) == 0 || low == "none") {
                // A `url()` names the image; a bare `none` is kept for the
                // both-of-them rule below.
                if (low.rfind("url(", 0) == 0) image = token;
                else ++nones;
            } else {
                type = token;
            }
        }
        if (nones > 0 && type.empty() && image.empty()) {
            type = "none";
            image = "none";
        } else if (nones > 0) {
            // `none url(x)` or `none disc`: the `none` is the image's.
            if (image.empty()) image = "none";
        }
        out.emplace_back("list-style-type", type.empty() ? (nones > 0 ? "none" : "disc") : type);
        out.emplace_back("list-style-image", image.empty() ? "none" : image);
        out.emplace_back("list-style-position", position.empty() ? "outside" : position);
        return true;
    }

    // CSS Backgrounds 3 §5.1: `border-image` is
    // `<'border-image-source'> || <'border-image-slice'> [/ <'border-image-width'>
    // [/ <'border-image-outset'>]] || <'border-image-repeat'>` — every part
    // optional, any order. Chromium 158 refuses a width with no slice
    // (`url(x) / 5px` reads back "" declared and computes `none`), a `fill`
    // with no slice number, and a colour as the source (`red 30 round` is
    // nothing); `none` alone sets the source and leaves the rest initial.
    if (prop == "border-image") {
        // A CSS-wide keyword is the shorthand whole, never a source that
        // says `initial` (CSS Cascade 5 §2): the cascade keeps it under the
        // shorthand's name, and the computed value composes from the
        // longhands' initials, which is `none`.
        {
            std::string whole = val;
            for (char& c : whole) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            // The same five words `is_global_keyword` takes in the bindings:
            // initial, inherit, unset, revert, revert-layer.
            if (whole == "initial" || whole == "inherit" || whole == "unset" ||
                whole == "revert" || whole == "revert-layer") return false;
        }
        const auto tokens = split_tokens(val);
        auto low_of = [](const std::string& t) {
            std::string low = t;
            for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return low;
        };
        auto starts_number = [](const std::string& t) {
            return !t.empty() && (t[0] == '.' || t[0] == '+' || t[0] == '-' ||
                                  (t[0] >= '0' && t[0] <= '9'));
        };
        auto is_repeat_word = [&](const std::string& t) {
            const std::string low = low_of(t);
            return low == "stretch" || low == "repeat" || low == "round" || low == "space";
        };
        auto is_dimension = [&](const std::string& t) {
            // A number, optionally with a unit or a percent: `1`, `5px`, `30%`.
            if (!starts_number(t)) return false;
            std::size_t at = 1;
            while (at < t.size() && (t[at] >= '0' && t[at] <= '9')) ++at;
            if (at < t.size() && t[at] == '.') {
                ++at;
                while (at < t.size() && (t[at] >= '0' && t[at] <= '9')) ++at;
            }
            if (at < t.size() && t[at] == '%') ++at;
            while (at < t.size() && std::isalpha(static_cast<unsigned char>(t[at]))) ++at;
            return at == t.size();
        };
        std::size_t slash1 = tokens.size(), slash2 = tokens.size();
        for (std::size_t i = 0; i < tokens.size(); ++i) {
            if (tokens[i] == "/") {
                if (slash1 < tokens.size() && slash2 < tokens.size()) return false;
                if (slash1 == tokens.size()) slash1 = i;
                else slash2 = i;
            }
        }
        const std::size_t group_end = slash2 < tokens.size() ? slash2 : tokens.size();
        std::vector<std::string> pre(tokens.begin(), tokens.begin() + (slash1 < tokens.size() ? slash1 : tokens.size()));
        std::vector<std::string> width_group, outset_group, tail;
        if (slash1 < tokens.size()) {
            // The width group is the dimensions that follow the slash; the
            // repeat words may come after them (Chromium: `url(x) 30 / 5px
            // round` is `30 / 5px / 0 round`), and after the second slash the
            // outset sits where the grammar puts it.
            std::size_t at = slash1 + 1;
            for (; at < group_end && starts_number(tokens[at]) &&
                   (is_dimension(tokens[at]) || low_of(tokens[at]) == "auto");
                 ++at) {
                width_group.push_back(tokens[at]);
            }
            if (slash2 < tokens.size() && at != group_end) return false;
            const std::size_t rest = slash2 < tokens.size() ? group_end + 1 : at;
            for (std::size_t i = rest; i < tokens.size(); ++i) {
                tail.push_back(tokens[i]);
            }
        }
        // The pre-slash tokens carry the source, the slice (numbers,
        // percentages, `fill`) and the repeat words, in any order.
        std::string source, slice, repeat;
        bool fill = false;
        std::vector<std::string> slice_values;
        int repeats = 0;
        for (const std::string& t : pre) {
            const std::string low = low_of(t);
            if (t == "fill") {
                fill = true;
            } else if (is_repeat_word(t)) {
                ++repeats;
                if (repeats > 2 || (!repeat.empty() && low_of(repeat) == low)) return false;
                repeat = repeat.empty() ? t : repeat + " " + t;
            } else if (starts_number(t) && is_dimension(t)) {
                slice_values.push_back(t);
                if (slice_values.size() > 4) return false;
            } else if (!source.empty()) {
                return false;
            } else if (low == "none") {
                source = "none";
            } else if (is_color_token(t)) {
                return false;
            } else {
                source = t;
            }
        }
        // The width group sits between the slashes; the tail after the second
        // carries the outset values and may carry the repeat words.
        std::string width, outset;
        std::vector<std::string> width_values, outset_values;
        for (const std::string& t : width_group) {
            const std::string low = low_of(t);
            if (starts_number(t) && (is_dimension(t) || low == "auto")) {
                width_values.push_back(t);
                if (width_values.size() > 4) return false;
            } else {
                return false;
            }
        }
        const bool outset_allowed = slash2 < tokens.size();
        for (const std::string& t : tail) {
            if (is_repeat_word(t)) {
                ++repeats;
                if (repeats > 2 || (!repeat.empty() && low_of(repeat) == low_of(t))) return false;
                repeat = repeat.empty() ? t : repeat + " " + t;
            } else if (outset_allowed && starts_number(t) && is_dimension(t)) {
                outset_values.push_back(t);
                if (outset_values.size() > 4) return false;
            } else {
                return false;
            }
        }
        // The slash group is the grammar's: a width needs a slice before it.
        if (slash1 < tokens.size() && slice_values.empty()) return false;
        if (fill && slice_values.empty()) return false;
        for (std::size_t i = 0; i < slice_values.size(); ++i) slice = slice.empty() ? slice_values[i] : slice + " " + slice_values[i];
        if (fill) slice = slice.empty() ? "fill" : slice + " fill";
        for (std::size_t i = 0; i < width_values.size(); ++i) width = width.empty() ? width_values[i] : width + " " + width_values[i];
        for (std::size_t i = 0; i < outset_values.size(); ++i) outset = outset.empty() ? outset_values[i] : outset + " " + outset_values[i];
        out.emplace_back("border-image-source", source.empty() ? "none" : source);
        out.emplace_back("border-image-slice", slice.empty() ? "100%" : slice);
        out.emplace_back("border-image-width", width.empty() ? "1" : width);
        out.emplace_back("border-image-outset", outset.empty() ? "0" : outset);
        out.emplace_back("border-image-repeat", repeat.empty() ? "stretch" : repeat);
        return true;
    }

    // One-to-four value box shorthands: top, right, bottom, left.
    if (prop == "margin" || prop == "padding" || prop == "border-width" || prop == "border-color" ||
        prop == "border-style" || prop == "inset") {
        auto tokens = split_tokens(trim(val));
        if (tokens.empty()) return true;
        if (prop == "border-color") {
            // CSS Backgrounds 3 §2.1: `border-color` is `<color>{1,4}` and
            // is one declaration, so an invalid value invalidates it whole
            // (CSS Syntax 3 §4.1.4): a width beside a colour colours no
            // edge, a fifth value is not four, and a CSS-wide keyword is
            // the whole value and never one side of it. The split below
            // used to take the first four tokens and colour whichever
            // parsed, where Chromium 158 paints `currentcolor` on all four
            // (finding 1344). A token is accepted exactly where
            // `apply_longhand` would accept it on its own.
            if (tokens.size() > 4) return false;
            for (const auto& token : tokens) {
                std::string lower;
                for (char c : token)
                    lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
                if (lower == "inherit" || lower == "initial" || lower == "unset" ||
                    lower == "revert" || lower == "revert-layer") {
                    if (tokens.size() > 1) return false;
                    continue;
                }
                if (lower == "currentcolor") continue;
                Color parsed;
                if (!Color::try_parse(token, parsed, Color(), false)) return false;
            }
        } else {
            // The same one-declaration rule for the rest of the family
            // (CSS Syntax 3 §4.1.4): a token the longhands' grammar refuses
            // invalidates the whole shorthand, so the split applies nothing
            // and earlier declarations stand -- the sides Chromium 158 keeps
            // when the sheet's own parser drops the declaration. A CSS-wide
            // keyword is the whole value (CSS Cascade 5 §2), and more than
            // four values is not one-to-four. `return true` with an empty
            // `out` is a recognized shorthand that applies nothing; `false`
            // would fall back to apply_longhand's lenient parse of the raw
            // value and apply the partial split again.
            if (tokens.size() > 4) return true;
            bool saw_global = false;
            for (const auto& token : tokens) {
                std::string lower;
                for (char c : token)
                    lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
                if (box_global_keyword(lower)) {
                    saw_global = true;
                    continue;
                }
                if (!box_split_token_valid(prop, token)) return true;
            }
            if (saw_global && tokens.size() > 1) return true;
        }
        std::string top, right, bottom, left;
        if (prop == "margin" || prop == "padding") {
            top = prop + "-top"; right = prop + "-right";
            bottom = prop + "-bottom"; left = prop + "-left";
        } else if (prop == "inset") {
            top = "top"; right = "right"; bottom = "bottom"; left = "left";
        } else if (prop == "border-width") {
            top = "border-top-width"; right = "border-right-width";
            bottom = "border-bottom-width"; left = "border-left-width";
        } else if (prop == "border-style") {
            top = "border-top-style"; right = "border-right-style";
            bottom = "border-bottom-style"; left = "border-left-style";
        } else {
            top = "border-top-color"; right = "border-right-color";
            bottom = "border-bottom-color"; left = "border-left-color";
        }
        switch (tokens.size()) {
            case 1:
                out.emplace_back(top, tokens[0]); out.emplace_back(right, tokens[0]);
                out.emplace_back(bottom, tokens[0]); out.emplace_back(left, tokens[0]);
                break;
            case 2:
                out.emplace_back(top, tokens[0]); out.emplace_back(right, tokens[1]);
                out.emplace_back(bottom, tokens[0]); out.emplace_back(left, tokens[1]);
                break;
            case 3:
                out.emplace_back(top, tokens[0]); out.emplace_back(right, tokens[1]);
                out.emplace_back(bottom, tokens[2]); out.emplace_back(left, tokens[1]);
                break;
            default:
                out.emplace_back(top, tokens[0]); out.emplace_back(right, tokens[1]);
                out.emplace_back(bottom, tokens[2]); out.emplace_back(left, tokens[3]);
                break;
        }
        return true;
    }

    // The logical inset shorthands: `inset-block` is block-start block-end,
    // `inset-inline` inline-start inline-end, one value for both sides (CSS
    // Logical 1 §3). They expand to the *logical* longhands, which map to
    // their physical sides where the cascade applies them.
    if (prop == "inset-block" || prop == "inset-inline") {
        auto tokens = split_tokens(trim(val));
        if (tokens.empty() || tokens.size() > 2) return false;
        out.emplace_back(prop + "-start", tokens[0]);
        out.emplace_back(prop + "-end", tokens.size() == 1 ? tokens[0] : tokens[1]);
        return true;
    }

    // The logical margin and padding shorthands, the same two shapes (CSS
    // Logical 1 §3): `margin-block` is block-start block-end,
    // `margin-inline` inline-start inline-end. They expand to the *logical*
    // longhands, which map to their physical sides where the cascade
    // applies them.
    if (prop == "margin-block" || prop == "margin-inline" ||
        prop == "padding-block" || prop == "padding-inline") {
        auto tokens = split_tokens(trim(val));
        if (tokens.empty() || tokens.size() > 2) return false;
        out.emplace_back(prop + "-start", tokens[0]);
        out.emplace_back(prop + "-end", tokens.size() == 1 ? tokens[0] : tokens[1]);
        return true;
    }

    // `border-radius` keeps two radii per corner (CSS Backgrounds 3 §5.3): the
    // corners' horizontal radii before the slash and their vertical ones after
    // it, each list given to the four corners as `margin` gives its sides. The
    // longhands carry the corner's pair — `50%`, or `50% 25%` when the corner
    // is elliptical — and the shorthand itself keeps the first horizontal
    // radius, which is the one radius the renderer can paint (Phase 996).
    if (prop == "border-radius") {
        auto tokens = split_tokens(trim(val));
        if (tokens.empty()) return false;
        const std::size_t slash = val.find('/');
        if (slash != std::string::npos && val.find('/', slash + 1) != std::string::npos) return false;
        const auto list = [&](std::string_view text, std::vector<std::string>& corners) {
            auto values = split_tokens(trim(text));
            if (values.empty() || values.size() > 4) return false;
            const std::string& first = values[0];
            const std::string& second = values.size() > 1 ? values[1] : first;
            const std::string& third = values.size() > 2 ? values[2] : first;
            const std::string& fourth = values.size() > 3 ? values[3] : second;
            corners = {first, second, third, fourth};
            return true;
        };
        std::vector<std::string> horizontal, vertical;
        const bool horizontal_ok = slash == std::string::npos
                                       ? list(trim(val), horizontal)
                                       : list(css_trim_view(std::string_view(val).substr(0, slash)), horizontal);
        if (!horizontal_ok) return false;
        if (slash == std::string::npos) {
            vertical = horizontal;
        } else if (!list(css_trim_view(std::string_view(val).substr(slash + 1)), vertical)) {
            return false;
        }
        static const char* const kRadiusLonghands[4] = {
            "border-top-left-radius", "border-top-right-radius",
            "border-bottom-right-radius", "border-bottom-left-radius"};
        for (int corner = 0; corner < 4; ++corner) {
            out.emplace_back(kRadiusLonghands[corner],
                             horizontal[corner] == vertical[corner]
                                 ? horizontal[corner]
                                 : horizontal[corner] + " " + vertical[corner]);
        }
        out.emplace_back("border-radius", tokens[0]);
        return true;
    }

    // scroll-margin / scroll-padding have no renderer support yet.
    if (prop == "scroll-margin" || prop == "scroll-padding") {
        return true;
    }

    // border / border-top / ... : width, style and colour in any order.
    static const std::unordered_set<std::string> border_sides = {
        "border", "border-top", "border-right", "border-bottom", "border-left"};
    if (border_sides.count(prop)) {
        auto tokens = split_tokens(trim(val));
        // A lone CSS-wide keyword is the whole declaration (CSS Cascade 5
        // §2): `border: inherit` inherits all three of width, style and
        // colour, where the token walk read the bare keyword as a width and
        // left the other two longhands unset. The longhands go out at their
        // per-side names, which the cascade's keyword gate answers.
        if (tokens.size() == 1) {
            std::string lowered;
            for (char c : tokens[0])
                lowered.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
            if (box_global_keyword(lowered)) {
                const std::string sides = prop == "border"
                                              ? "top right bottom left"
                                              : std::string(prop.substr(std::strlen("border-")));
                for (const auto& side : {"width", "style", "color"}) {
                    std::stringstream ss(sides);
                    std::string one;
                    while (ss >> one) out.emplace_back("border-" + one + "-" + side, lowered);
                }
                return true;
            }
        }
        // `<'line-width> || <'line-style'> || <color>` at most once each
        // (CSS Backgrounds 3 §3): a second width, a second style, a second
        // colour, or a token none of the three grammars reads invalidates the
        // declaration whole (CSS Syntax 3 §4.1.4) -- Chromium 158 paints no
        // border where this split used to take the last width and the last
        // colour, or to read an unclassifiable token as a width. A CSS-wide
        // keyword is the whole value, never one component beside another
        // (CSS Cascade 5 §2); on its own it stays valid and splits as it
        // always has. `return true` with an empty `out` drops the
        // declaration; the classify loop below then runs only for values
        // every token of which is one the grammar allows.
        {
            int widths = 0, styles = 0, colors = 0;
            bool saw_global = false;
            for (const auto& raw_token : tokens) {
                const std::string token(trim(raw_token));
                if (token.empty()) continue;
                std::string lowered;
                for (char c : token)
                    lowered.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
                if (box_global_keyword(lowered)) {
                    saw_global = true;
                    continue;
                }
                if (lowered == "none" || lowered == "hidden" || border_style_of(lowered).has_value()) {
                    if (++styles > 1) return true;
                } else if (lowered == "thin" || lowered == "medium" || lowered == "thick") {
                    if (++widths > 1) return true;
                } else if (is_color_token(token)) {
                    if (++colors > 1) return true;
                } else if (box_split_token_valid("border-width", token)) {
                    if (++widths > 1) return true;
                } else {
                    return true;
                }
            }
            if (saw_global && tokens.size() > 1) return true;
        }
        bool saw_none_or_hidden = false;
        bool saw_width = false;
        for (const auto& raw_token : tokens) {
            const std::string token(trim(raw_token));
            if (token.empty()) continue;
            std::string lowered;
            for (char c : token) lowered.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
            if (lowered == "none" || lowered == "hidden") {
                saw_none_or_hidden = true;
                out.emplace_back(prop == "border" ? "border-style" : prop + "-style", lowered);
                continue;
            }
            if (lowered == "solid" || lowered == "dashed" || lowered == "dotted" ||
                lowered == "double" || lowered == "groove" || lowered == "ridge" ||
                lowered == "inset" || lowered == "outset") {
                // A style with no width of its own is `medium` (CSS 2.1 8.5.1).
                // It used to be dropped outright, which is why `border: solid`
                // -- how the HTML rendering standard writes the dialog border
                // -- computed to no border at all. The style longhand travels
                // with it, so `border: 2px dashed red` paints dashes.
                if (lowered != "none" && lowered != "hidden" && !saw_width)
                    out.emplace_back(prop == "border" ? "border-width" : prop + "-width", "3px");
                out.emplace_back(prop == "border" ? "border-style" : prop + "-style", lowered);
                continue;
            }
            if (is_color_token(token)) {
                out.emplace_back(prop == "border" ? "border-color" : prop + "-color", token);
            } else if (lowered == "thin") {
                saw_width = true;
                out.emplace_back(prop == "border" ? "border-width" : prop + "-width", "1px");
            } else if (lowered == "medium") {
                saw_width = true;
                out.emplace_back(prop == "border" ? "border-width" : prop + "-width", "3px");
            } else if (lowered == "thick") {
                saw_width = true;
                out.emplace_back(prop == "border" ? "border-width" : prop + "-width", "5px");
            } else {
                saw_width = true;
                out.emplace_back(prop == "border" ? "border-width" : prop + "-width", token);
            }
        }
        if (saw_none_or_hidden && !saw_width) {
            out.emplace_back(prop == "border" ? "border-width" : prop + "-width", "0px");
        }
        return true;
    }

    // background shorthand (CSS Backgrounds 3 §3.10): extract color, image,
    // repeat and the size keywords (Phase 662). Position/size component pairs
    // in the shorthand stay the row's own item.
    if (prop == "background") {
        // CSS-wide `inherit` as the whole value is not expanded here: the
        // cascade copies the parent's group in one place (see the `background`
        // branch of the declaration reader).
        {
            std::string whole(trim(val));
            for (char& c : whole) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (whole == "inherit") return false;
        }
        // Layers first (CSS Backgrounds 3 §3.11): a comma piece is one <bg-layer>.
        // The final layer may carry the colour — a colour in a non-final layer
        // makes the whole declaration invalid. The repeat, size and box
        // keywords of any piece feed the shared single-value longhands, whose
        // one-entry lists repeat across the layers the image list names.
        std::string found_color;
        std::vector<std::string> found_images;
        std::vector<std::string> found_positions;  // one <bg-position> per piece, "" when omitted
        std::vector<std::string> found_sizes;      // one <bg-size> per piece, "" when omitted
        std::vector<std::string> found_repeats;    // one <repeat-style> per piece, "" when omitted
        std::vector<std::string> found_attachments;  // one attachment keyword per piece, "" when omitted
        bool colour_ok = true;
        bool any_position = false;
        bool any_size = false;
        bool any_repeat = false;
        bool any_attachment = false;
        std::string found_clip;
        std::vector<std::string> found_boxes;
        const std::vector<std::string> pieces = split_top_level_commas(trim(val));
        for (std::size_t p = 0; p < pieces.size() && colour_ok; ++p) {
            bool piece_image = false;
            std::string piece_position;
            std::string piece_size;
            std::string piece_repeat;
            std::string piece_attachment;
            bool after_slash = false;
            for (const auto& token : split_tokens(pieces[p])) {
                std::string lower(token);
                for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (lower == "none") {
                    if (piece_image) colour_ok = false;
                    found_images.push_back("none");
                    piece_image = true;
                    continue;
                }
                if (lower.rfind("linear-gradient(", 0) == 0 ||
                    lower.rfind("radial-gradient(", 0) == 0 ||
                    lower.rfind("conic-gradient(", 0) == 0 ||
                    lower.rfind("repeating-linear-gradient(", 0) == 0 ||
                    lower.rfind("repeating-radial-gradient(", 0) == 0 ||
                    lower.rfind("repeating-conic-gradient(", 0) == 0 ||
                    lower.rfind("url(", 0) == 0) {
                    if (piece_image) colour_ok = false;
                    found_images.push_back(token);
                    piece_image = true;
                    continue;
                }
                if (lower == "no-repeat" || lower == "repeat" || lower == "repeat-x" ||
                    lower == "repeat-y" || lower == "space" || lower == "round") {
                    // Two keywords make one <repeat-style> (`round round`,
                    // `space no-repeat`), so a second one is appended to the
                    // piece rather than replacing the first (Phase 952).
                    if (piece_repeat.empty()) piece_repeat = lower;
                    else if (piece_repeat.find(' ') == std::string::npos) piece_repeat += ' ' + lower;
                    continue;
                }
                if (lower == "cover" || lower == "contain") {
                    if (!piece_size.empty()) piece_size += ' ';
                    piece_size += lower;
                    continue;
                }
                if (lower == "fixed" || lower == "scroll" || lower == "local") {
                    piece_attachment = lower;
                    continue;
                }
                if (lower == "auto") {
                    continue;
                }
                // A piece's position comes before its `/`, its size after
                // (CSS Backgrounds 3 §3.11's <bg-position> [ / <bg-size> ]?).
                // The separator is the first slash OUTSIDE parentheses — a
                // colour like rgb(255 0 0 / 1) carries its own — and it is
                // handled after the image test above, so a data URI's slashes
                // stay part of its url() token too.
                std::size_t slash = std::string::npos;
                {
                    int depth = 0;
                    for (std::size_t k = 0; k < token.size(); ++k) {
                        const char ch = token[k];
                        if (ch == '(') ++depth;
                        else if (ch == ')' && depth > 0) --depth;
                        else if (ch == '/' && depth == 0) { slash = k; break; }
                    }
                }
                if (slash != std::string::npos) {
                    std::string low_left(token.substr(0, slash));
                    for (char& c : low_left) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    std::string low_right(token.substr(slash + 1));
                    for (char& c : low_right) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    if (!low_left.empty()) {
                        if (!piece_position.empty()) piece_position += ' ';
                        piece_position += low_left;
                    }
                    const bool right_size = !low_right.empty() &&
                        (low_right == "auto" || low_right == "cover" || low_right == "contain" ||
                         low_right.back() == '%' ||
                         low_right.size() > 2 &&
                             low_right.compare(low_right.size() - 2, 2, "px") == 0 ||
                         low_right.find_first_not_of("+-.0") == std::string::npos &&
                             low_right.find_first_of("0") != std::string::npos);
                    if (right_size) {
                        if (!piece_size.empty()) piece_size += ' ';
                        piece_size += low_right;
                    }
                    after_slash = true;
                    continue;
                }
                {
                    // A position word, or a <length-percentage> in a unit the
                    // resolver reads: px, a percentage, or the unitless zero.
                    // A length in any other unit (1em, 2rem) is left alone —
                    // the resolver has no value for it and the tile keeps its
                    // default position, as it did before the pair was read.
                    const bool is_position_word = lower == "left" || lower == "center" ||
                        lower == "right" || lower == "top" || lower == "bottom";
                    const bool is_length_like = !lower.empty() &&
                        (lower.back() == '%' ||
                         lower.size() > 2 && lower.compare(lower.size() - 2, 2, "px") == 0 ||
                         lower.find_first_not_of("+-.0") == std::string::npos &&
                             lower.find_first_of("0") != std::string::npos);
                    if (is_position_word || is_length_like) {
                        // Before the separator a length is the position;
                        // after it, the size.
                        std::string& bucket = after_slash ? piece_size : piece_position;
                        if (!bucket.empty()) bucket += ' ';
                        bucket += lower;
                        continue;
                    }
                }
                // The shorthand resets background-clip to its initial value unless a
                // box keyword is given (CSS Backgrounds 3 §3.11).
                // One box keyword sets both the origin and the clip; two set the origin, then the clip.
                // `text` (CSS Backgrounds 4 §2.2) is a clip value only: it never
                // sets the origin, so the origin skips it when it is first.
                if (lower == "border-box" || lower == "padding-box" || lower == "content-box" ||
                    lower == "text") {
                    found_boxes.push_back(lower);
                    continue;
                }
                if (found_color.empty() && is_color_token(token)) {
                    if (p + 1 != pieces.size()) colour_ok = false;
                    found_color = token;
                } else if (is_color_token(token)) {
                    // A second colour is no <bg-layer>: the declaration is
                    // refused, not silently dropped (`background: red blue`
                    // paints nothing, Chromium 158).
                    colour_ok = false;
                }
            }
            if (!piece_image) found_images.push_back("none");
            // The engine's position grammar is one or two components; a
            // piece with more (the 3- and 4-value forms) leaves the position
            // at its initial value, as it was before the pair was read.
            if (std::count(piece_position.begin(), piece_position.end(), ' ') > 1) {
                piece_position.clear();
            }
            found_positions.push_back(piece_position);
            found_sizes.push_back(piece_size);
            found_repeats.push_back(piece_repeat);
            found_attachments.push_back(piece_attachment);
            any_position = any_position || !piece_position.empty();
            any_size = any_size || !piece_size.empty();
            any_repeat = any_repeat || !piece_repeat.empty();
            any_attachment = any_attachment || !piece_attachment.empty();
        }
        if (!colour_ok) return false;
        // Every component the shorthand emits must parse as its longhand's
        // entry: a shorthand is all-or-nothing, so a piece with a component
        // the grammar refuses — a bare number where a position belongs —
        // drops the whole declaration, not just that longhand.
        for (const std::string& value : found_positions) {
            if (value.empty()) continue;
            BackgroundComponent x{}, y{};
            if (!parse_background_position(value, x, y)) return false;
        }
        for (const std::string& value : found_sizes) {
            if (value.empty()) continue;
            BackgroundSizeMode mode = BackgroundSizeMode::Auto;
            BackgroundComponent w{}, h{};
            if (!parse_background_size(value, mode, w, h)) return false;
        }
        for (const std::string& value : found_repeats) {
            if (value.empty()) continue;
            BackgroundRepeat repeat;
            BackgroundRepeatAxes axes{};
            // Both grammars, so that `space` and `round` are accepted by the
            // shorthand where the older four values already were (Phase 952).
            if (!parse_background_repeat(value, repeat) &&
                !parse_background_repeat_axes(value, axes)) return false;
        }
        for (const std::string& value : found_attachments) {
            if (value.empty()) continue;
            if (value != "fixed" && value != "scroll" && value != "local") return false;
        }
        out.emplace_back("background-color", found_color.empty() ? "transparent" : found_color);
        if (found_images.size() == 1) {
            out.emplace_back("background-image", found_images.front());
        } else {
            std::string joined;
            for (const std::string& image : found_images) {
                if (!joined.empty()) joined += ", ";
                joined += image;
            }
            out.emplace_back("background-image", joined);
        }
        // The per-layer lists: a piece that omitted a component keeps the
        // initial value, and the emitted list has one entry per layer.
        auto emit_layer_list = [&](const char* prop_name, const std::vector<std::string>& values,
                                   const char* initial) {
            if (values.empty()) return;
            std::string joined;
            for (const std::string& value : values) {
                if (!joined.empty()) joined += ", ";
                joined += value.empty() ? initial : value;
            }
            out.emplace_back(prop_name, joined);
        };
        if (any_position) emit_layer_list("background-position", found_positions, "0% 0%");
        if (any_size) emit_layer_list("background-size", found_sizes, "auto");
        if (any_repeat) emit_layer_list("background-repeat", found_repeats, "repeat");
        if (any_attachment) emit_layer_list("background-attachment", found_attachments, "scroll");
        if (!found_boxes.empty()) {
            found_clip = found_boxes.back();
            // `text` clips but does not originate: the origin is the first
            // box keyword that is a real origin value.
            std::string origin;
            for (const std::string& box : found_boxes) {
                if (box != "text") { origin = box; break; }
            }
            out.emplace_back("background-origin", origin.empty() ? "padding-box" : origin);
        } else {
            out.emplace_back("background-origin", "padding-box");
        }
        out.emplace_back("background-clip", found_clip.empty() ? "border-box" : found_clip);
        return true;
    }

    // font: weight, style, variant, size, optional /line-height, then the
    // family list -- which is the one component CSS puts last and the one this
    // used to drop on the floor: `font: 16px monospace` set a size and left the
    // family empty, so the element was laid out in the default face however
    // emphatically the shorthand had asked for something else.
    if (prop == "font") {
        std::string whole(trim(val));
        for (char& c : whole) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (whole == "inherit" || whole == "unset" || whole == "initial") {
            // Expand a CSS-wide value to each implemented font longhand. The
            // cascade handles `revert` separately because it needs the UA tier.
            for (const char* name : {"font-size", "line-height", "font-family", "font-weight",
                                     "font-style", "font-kerning", "font-variant-ligatures",
                                     "font-variant-caps", "font-stretch", "font-feature-settings"}) {
                out.emplace_back(name, whole);
            }
            return true;
        }
        std::string family;
        bool saw_size = false;
        // Whether a token named the slant. The shorthand resets `font-style`
        // to its initial value when it does not, so `font-style: oblique
        // 45deg; font: 20px serif` is upright -- and the angle goes with the
        // keyword it belongs to, which is why the reset is written as a value
        // of the longhand rather than as a field the loop forgets to clear
        // (Phase 1329).
        bool saw_style = false;
        // Likewise for the width keyword the shorthand may name before the
        // size (Phase 1322's `font-stretch`), which the loop below has to be
        // able to reset as well.
        bool saw_stretch = false;
        // The oblique angle is read from the token that follows the keyword,
        // so the loop counts tokens rather than ranging over them.
        const std::vector<std::string> tokens = split_tokens(trim(val));
        for (std::size_t t = 0; t < tokens.size(); ++t) {
            const std::string& token = tokens[t];
            std::string lowered;
            for (char c : token) lowered.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
            // The relative keywords are passed through as themselves: the
            // longhand knows what they mean and the shorthand does not, and
            // `font: bolder 16px serif` inside a 700 heading is 900.
            if (lowered == "bold" || lowered == "bolder" || lowered == "lighter") {
                out.emplace_back("font-weight", lowered);
            } else if (lowered == "normal") {
                out.emplace_back("font-weight", "400");
                out.emplace_back("font-style", "normal");
                saw_style = true;
            }
            // The shorthand used to throw this token away, so `font: italic
            // 16px serif` set a size and a family and no slant at all -- the
            // one property in the shorthand with no place to be kept. It is
            // kept now, in the same longhand the expanded form sets.
            else if (lowered == "italic") {
                out.emplace_back("font-style", "italic");
                saw_style = true;
            }
            else if (lowered == "oblique") {
                // `font: oblique 10deg 16px serif` names the angle in a token
                // of its own (CSS Fonts 4 §2.3). Before Phase 1329 the loop
                // took the word and left the angle behind, and the angle was
                // then read as neither a size nor a family and dropped.
                std::string style = "oblique";
                if (t + 1 < tokens.size()) {
                    double degrees = 0.0;
                    if (css_oblique_angle_degrees(css_trim_view(tokens[t + 1]), &degrees)) {
                        style += ' ';
                        style += tokens[t + 1];
                        ++t;
                    }
                }
                out.emplace_back("font-style", style);
                saw_style = true;
            }
            else if (lowered == "small-caps") continue;
            // CSS Fonts 4 §2.2's `font` shorthand may name a width keyword
            // before the size: `font: condensed 12px serif`. It reset
            // `font-stretch` to normal and could not set it, so the keyword
            // was read as the beginning of the family list and the element was
            // given a family called "condensed". `normal` is the initial value
            // of both weight and stretch, and the reset below covers it.
            else if (lowered == "ultra-condensed" || lowered == "extra-condensed" ||
                     lowered == "condensed" || lowered == "semi-condensed" ||
                     lowered == "semi-expanded" || lowered == "expanded" ||
                     lowered == "extra-expanded" || lowered == "ultra-expanded") {
                out.emplace_back("font-stretch", lowered);
                saw_stretch = true;
            }
            else {
                std::string size_part = token;
                std::string lh_part;
                auto slash = token.find('/');
                if (slash != std::string::npos) {
                    size_part = token.substr(0, slash);
                    lh_part = token.substr(slash + 1);
                }
                std::string size_low;
                for (char c : size_part) size_low.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
                if (!size_low.empty() && size_low.find_first_of("0123456789") != std::string::npos &&
                    (size_low.ends_with("px") || size_low.ends_with("em") || size_low.ends_with("rem") ||
                     size_low.ends_with("pt") || size_low.ends_with("%") || size_low.ends_with("vw") ||
                     size_low.ends_with("vh") || size_low.ends_with("dvh") || size_low.ends_with("dvw"))) {
                    out.emplace_back("font-size", size_part);
                    if (!lh_part.empty()) out.emplace_back("line-height", lh_part);
                    saw_size = true;
                } else if (saw_size) {
                    // Everything after the size is the family list. It is put
                    // back together with single spaces, which is not the same
                    // string that was written and is the same list: matching a
                    // family ignores that spacing anyway.
                    if (!family.empty()) family += ' ';
                    family += token;
                }
            }
        }
        if (!family.empty()) out.emplace_back("font-family", family);
        // CSS Fonts 4: the shorthand resets the font properties it does not
        // name to their initial values, and `font-kerning` is one of them. So
        // `font: 16px serif` on the child of a `font-kerning: none` paragraph
        // kerns again, which is what the specification says and not what
        // inheritance would do if the shorthand were only a bag of longhands.
        if (!saw_style) out.emplace_back("font-style", "normal");
        out.emplace_back("font-kerning", "auto");
        out.emplace_back("font-variant-ligatures", "normal");
        // `font-variant-caps` is reset by `font` as well (CSS Fonts 4 §6.1: the
        // shorthand resets every font property it does not name), so a child of
        // a `small-caps` paragraph is full size again under `font: 16px serif`.
        out.emplace_back("font-variant-caps", "normal");
        // ... and to `normal` only when the shorthand did not name a width
        // itself: the reset is emitted last, so a named keyword put before the
        // size has to keep the reset off.
        if (!saw_stretch) out.emplace_back("font-stretch", "normal");
        return true;
    }

    if (prop == "font-variant") {
        std::string lowered;
        for (char c : trim(val)) {
            lowered.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }
        if (lowered == "none") {
            out.emplace_back("font-variant-ligatures", "none");
            // CSS Fonts 4 §6.1: `none` asks for no alternates of any kind, so
            // the caps component is reset with the ligatures.
            out.emplace_back("font-variant-caps", "normal");
            return true;
        }
        if (lowered == "normal") {
            out.emplace_back("font-variant-ligatures", "normal");
            out.emplace_back("font-variant-caps", "normal");
            return true;
        }
        std::string lig_tokens;
        std::string caps_token;
        bool seen_common = false, seen_disc = false, seen_hist = false, seen_ctx = false;
        const auto tokens = split_tokens(lowered);
        if (tokens.empty()) return false;
        for (const auto& tok : tokens) {
            if (tok == "common-ligatures" || tok == "no-common-ligatures") {
                if (seen_common) return false;
                seen_common = true;
                if (!lig_tokens.empty()) lig_tokens += ' ';
                lig_tokens += tok;
            } else if (tok == "discretionary-ligatures" || tok == "no-discretionary-ligatures") {
                if (seen_disc) return false;
                seen_disc = true;
                if (!lig_tokens.empty()) lig_tokens += ' ';
                lig_tokens += tok;
            } else if (tok == "historical-ligatures" || tok == "no-historical-ligatures") {
                if (seen_hist) return false;
                seen_hist = true;
                if (!lig_tokens.empty()) lig_tokens += ' ';
                lig_tokens += tok;
            } else if (tok == "contextual" || tok == "no-contextual") {
                if (seen_ctx) return false;
                seen_ctx = true;
                if (!lig_tokens.empty()) lig_tokens += ' ';
                lig_tokens += tok;
            } else if (tok == "normal" || tok == "none") {
                return false;
            } else if (tok == "small-caps" || tok == "all-small-caps" || tok == "petite-caps" ||
                       tok == "all-petite-caps" || tok == "unicase" || tok == "titling-caps") {
                // §6.2: at most one caps keyword, and it is the longhand's own
                // value -- a shorthand may not name two of them.
                if (!caps_token.empty()) return false;
                caps_token = tok;
            } else if (tok == "historical-forms" || tok == "lining-nums" || tok == "oldstyle-nums" ||
                       tok == "proportional-nums" || tok == "tabular-nums" ||
                       tok == "diagonal-fractions" || tok == "stacked-fractions" ||
                       tok == "ordinal" || tok == "slashed-zero" || tok == "jis78" ||
                       tok == "jis83" || tok == "jis90" || tok == "jis04" ||
                       tok == "simplified" || tok == "traditional" || tok == "full-width" ||
                       tok == "proportional-width" || tok == "ruby" || tok == "sub" ||
                       tok == "super" || tok == "text" || tok == "emoji" || tok == "unicode" ||
                       tok.rfind("stylistic(", 0) == 0 || tok.rfind("styleset(", 0) == 0 ||
                       tok.rfind("character-variant(", 0) == 0 || tok.rfind("swash(", 0) == 0 ||
                       tok.rfind("ornaments(", 0) == 0 || tok.rfind("annotation(", 0) == 0) {
                continue;
            } else {
                return false;
            }
        }
        out.emplace_back("font-variant-ligatures", lig_tokens.empty() ? "normal" : lig_tokens);
        if (!caps_token.empty()) out.emplace_back("font-variant-caps", caps_token);
        return true;
    }

    if (prop == "flex-flow") {
        for (const auto& token : split_tokens(trim(val))) {
            const std::string lowered = [&] {
                std::string out_token;
                for (char c : token) out_token.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
                return out_token;
            }();
            if (lowered == "wrap" || lowered == "nowrap" || lowered == "wrap-reverse") {
                out.emplace_back("flex-wrap", lowered);
            } else if (lowered == "row" || lowered == "column") {
                out.emplace_back("flex-direction", lowered);
            } else if (lowered == "row-reverse" || lowered == "column-reverse") {
                out.emplace_back("flex-direction", lowered);
            }
        }
        return true;
    }

    return false;
}


/// CSS Syntax 3 §4.3.5: one quoted string, with the escapes the grammar
/// allows. Answers false for anything that is not exactly one string, so
/// `content: counter(x)` generates nothing rather than the literal text
/// "counter(x)" (Phase 215).
bool parse_content_string(const std::string& raw, std::string& out) {
    std::size_t i = 0;
    const std::size_t n = raw.size();
    while (i < n && std::isspace(static_cast<unsigned char>(raw[i]))) ++i;
    if (i >= n) return false;
    const char quote = raw[i];
    if (quote != '"' && quote != '\'') return false;
    ++i;
    std::string text;
    while (i < n) {
        const char c = raw[i];
        if (c == quote) {
            // Anything after the closing quote other than space means this was
            // not a single string.
            for (std::size_t j = i + 1; j < n; ++j) {
                if (!std::isspace(static_cast<unsigned char>(raw[j]))) return false;
            }
            out = std::move(text);
            return true;
        }
        if (c == '\\') {
            ++i;
            if (i >= n) return false;
            const char e = raw[i];
            if (e == '\n' || e == '\r' || e == '\f') {
                // An escaped newline is removed, and moves nothing.
                ++i;
                if (e == '\r' && i < n && raw[i] == '\n') ++i;
                continue;
            }
            switch (e) {
            case '"': text.push_back('"'); ++i; break;
            case '\'': text.push_back('\''); ++i; break;
            case '\\': text.push_back('\\'); ++i; break;
            default:
                if (std::isxdigit(static_cast<unsigned char>(e))) {
                    // Up to six hex digits, then one optional space.
                    std::uint32_t cp = 0;
                    int digits = 0;
                    while (i < n && digits < 6 && std::isxdigit(static_cast<unsigned char>(raw[i]))) {
                        const char h = raw[i];
                        cp = cp * 16u + static_cast<std::uint32_t>(
                             h >= '0' && h <= '9' ? h - '0'
                             : h >= 'a' && h <= 'f' ? h - 'a' + 10 : h - 'A' + 10);
                        ++i; ++digits;
                    }
                    if (i < n && (raw[i] == ' ' || raw[i] == '\t')) ++i;
                    if (cp == 0 || cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)) cp = 0xFFFDu;
                    // UTF-8, written here rather than reached for from the
                    // text-decoding module: this is CSS syntax, not decoding.
                    if (cp < 0x80u) {
                        text.push_back(static_cast<char>(cp));
                    } else if (cp < 0x800u) {
                        text.push_back(static_cast<char>(0xC0u | (cp >> 6)));
                        text.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
                    } else if (cp < 0x10000u) {
                        text.push_back(static_cast<char>(0xE0u | (cp >> 12)));
                        text.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
                        text.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
                    } else {
                        text.push_back(static_cast<char>(0xF0u | (cp >> 18)));
                        text.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
                        text.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
                        text.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
                    }
                } else {
                    text.push_back(e); ++i;
                }
                break;
            }
            continue;
        }
        text.push_back(c);
        ++i;
    }
    return false;  // unterminated
}

namespace {

static inline bool css_ident_start(char c) {
    return std::isalpha(static_cast<unsigned char>(c)) || c == '_' || c == '-' ||
           static_cast<unsigned char>(c) >= 0x80;
}

static inline bool css_ident_char(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-' ||
           static_cast<unsigned char>(c) >= 0x80;
}

static std::string css_to_lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

static std::string css_trim_copy(const std::string& s) {
    std::string t(s);
    css_trim(t);
    return t;
}

static bool css_decode_string_at(const std::string& raw, std::size_t& pos, std::string& out) {
    const std::size_t n = raw.size();
    if (pos >= n) return false;
    char quote = raw[pos];
    if (quote != '"' && quote != '\'') return false;
    ++pos;
    std::string text;
    while (pos < n) {
        char c = raw[pos];
        if (c == quote) { ++pos; out = std::move(text); return true; }
        if (c == '\\') {
            ++pos;
            if (pos >= n) return false;
            char e = raw[pos];
            if (e == '\n' || e == '\r' || e == '\f') {
                ++pos;
                if (e == '\r' && pos < n && raw[pos] == '\n') ++pos;
                continue;
            }
            if (e == '"' || e == '\'' || e == '\\') { text.push_back(e); ++pos; continue; }
            if (std::isxdigit(static_cast<unsigned char>(e))) {
                std::uint32_t cp = 0;
                int digits = 0;
                while (pos < n && digits < 6 && std::isxdigit(static_cast<unsigned char>(raw[pos]))) {
                    char h = raw[pos];
                    cp = cp * 16u + static_cast<std::uint32_t>(
                        h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : h - 'A' + 10);
                    ++pos; ++digits;
                }
                if (pos < n && (raw[pos] == ' ' || raw[pos] == '\t')) ++pos;
                if (cp == 0 || cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)) cp = 0xFFFDu;
                if (cp < 0x80u) text.push_back(static_cast<char>(cp));
                else if (cp < 0x800u) { text.push_back(static_cast<char>(0xC0u | (cp >> 6))); text.push_back(static_cast<char>(0x80u | (cp & 0x3Fu))); }
                else if (cp < 0x10000u) { text.push_back(static_cast<char>(0xE0u | (cp >> 12))); text.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu))); text.push_back(static_cast<char>(0x80u | (cp & 0x3Fu))); }
                else { text.push_back(static_cast<char>(0xF0u | (cp >> 18))); text.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu))); text.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu))); text.push_back(static_cast<char>(0x80u | (cp & 0x3Fu))); }
                continue;
            }
            text.push_back(e); ++pos; continue;
        }
        text.push_back(c); ++pos;
    }
    return false;
}

static std::string eval_attr_function(const std::string& inner, const Element* element) {
    if (!element) return std::string();
    std::string trimmed = css_trim_copy(inner);
    if (trimmed.empty()) return std::string();
    std::size_t comma = std::string::npos;
    int depth = 0;
    char quote = '\0';
    for (std::size_t i = 0; i < inner.size(); ++i) {
        char c = inner[i];
        if (quote) {
            if (c == '\\' && i + 1 < inner.size()) { ++i; continue; }
            if (c == quote) quote = '\0';
            continue;
        }
        if (c == '"' || c == '\'') { quote = c; continue; }
        if (c == '(') ++depth;
        else if (c == ')') --depth;
        else if (c == ',' && depth == 0) { comma = i; break; }
    }
    std::string before = (comma == std::string::npos) ? inner : inner.substr(0, comma);
    std::string after = (comma == std::string::npos) ? std::string() : inner.substr(comma + 1);
    before = css_trim_copy(before);
    after = css_trim_copy(after);
    if (before.empty()) return std::string();
    std::size_t p = 0;
    while (p < before.size() && std::isspace(static_cast<unsigned char>(before[p]))) ++p;
    std::size_t start = p;
    while (p < before.size() && css_ident_char(before[p])) ++p;
    std::string attr_name = before.substr(start, p - start);
    if (attr_name.empty()) return std::string();
    std::string lower_name = css_to_lower(attr_name);
    std::string value;
    bool has = false;
    if (element->has_attribute(lower_name)) { value = element->get_attribute(lower_name); has = true; }
    else if (element->has_attribute(attr_name)) { value = element->get_attribute(attr_name); has = true; }
    if (has) return value;
    if (after.empty()) return std::string();
    std::string fb = css_trim_copy(after);
    if (fb.empty()) return std::string();
    if (fb[0] == '"' || fb[0] == '\'') {
        std::size_t qpos = 0;
        std::string decoded;
        if (css_decode_string_at(fb, qpos, decoded)) return decoded;
        return fb;
    }
    return fb;
}

static std::vector<std::string> split_counter_args(const std::string& inner) {
    std::vector<std::string> out;
    std::string cur;
    char quote = '\0';
    int depth = 0;
    for (size_t idx = 0; idx < inner.size(); ++idx) {
        char c = inner[idx];
        if (quote) {
            cur.push_back(c);
            if (c == '\\' && idx + 1 < inner.size()) { cur.push_back(inner[++idx]); continue; }
            if (c == quote) quote = '\0';
            continue;
        }
        if (c == '"' || c == '\'') { quote = c; cur.push_back(c); continue; }
        if (c == '(') { depth++; cur.push_back(c); continue; }
        if (c == ')') { depth--; cur.push_back(c); continue; }
        if (c == ',' && depth == 0) { out.push_back(css_trim_copy(cur)); cur.clear(); continue; }
        cur.push_back(c);
    }
    if (!cur.empty() || !out.empty()) out.push_back(css_trim_copy(cur));
    // Remove empty trailing from empty inner
    if (out.size() == 1 && out[0].empty()) out.clear();
    return out;
}

static std::string decode_counter_string_arg(const std::string& s) {
    std::string t = css_trim_copy(s);
    if (t.empty()) return std::string();
    if (t[0] == '"' || t[0] == '\'') {
        size_t pos = 0;
        std::string decoded;
        if (css_decode_string_at(t, pos, decoded)) return decoded;
        return t;
    }
    return t;
}

static std::string format_counter_value(int v, const std::string& style) {
    std::string sl = css_to_lower(css_trim_copy(style));
    if (sl.empty() || sl == "decimal" || sl == "decimal-leading-zero") {
        return std::to_string(v);
    }
    if (sl == "lower-roman" || sl == "upper-roman") {
        if (v <= 0 || v > 3999) return std::to_string(v);
        static const std::pair<int, const char*> romans[] = {
            {1000, "M"}, {900, "CM"}, {500, "D"}, {400, "CD"},
            {100, "C"}, {90, "XC"}, {50, "L"}, {40, "XL"},
            {10, "X"}, {9, "IX"}, {5, "V"}, {4, "IV"}, {1, "I"}
        };
        std::string r;
        int n = v;
        for (auto [val, sym] : romans) {
            while (n >= val) { r += sym; n -= val; }
        }
        if (sl == "lower-roman") for (char& c : r) c = static_cast<char>(std::tolower((unsigned char)c));
        return r;
    }
    if (sl == "lower-alpha" || sl == "lower-latin" || sl == "upper-alpha" || sl == "upper-latin") {
        if (v <= 0) return std::to_string(v);
        std::string r;
        int n = v;
        while (n > 0) { n--; r.push_back(char('A' + (n % 26))); n /= 26; }
        std::reverse(r.begin(), r.end());
        if (sl.rfind("lower", 0) == 0) for (char& c : r) c = static_cast<char>(std::tolower((unsigned char)c));
        return r;
    }
    if (sl == "none") return std::string();
    // disc, circle, etc not numeric - fallback decimal
    return std::to_string(v);
}

static std::string eval_counter_function(const std::string& inner, const std::unordered_map<std::string, std::vector<int>>* counters) {
    if (!counters) return std::string();
    auto args = split_counter_args(inner);
    if (args.empty()) return std::string();
    std::string name = css_trim_copy(args[0]);
    // name is ident, take first token
    {
        size_t p=0; while(p<name.size() && std::isspace((unsigned char)name[p])) p++;
        size_t s=p; while(s<name.size() && css_ident_char(name[s])) s++;
        name = name.substr(p, s-p);
    }
    if (name.empty()) return std::string();
    std::string lname = css_to_lower(name);
    std::string style = args.size() >= 2 ? args[1] : std::string();
    // counter() second arg is style, not separator
    int val = 0;
    auto it = counters->find(lname);
    if (it == counters->end()) it = counters->find(name);
    if (it != counters->end() && !it->second.empty()) val = it->second.back();
    // If style is quoted string, it's not a style - but counter() shouldn't have quoted separator
    return format_counter_value(val, style);
}

static std::string eval_counters_function(const std::string& inner, const std::unordered_map<std::string, std::vector<int>>* counters) {
    if (!counters) return std::string();
    auto args = split_counter_args(inner);
    if (args.empty()) return std::string();
    std::string name = css_trim_copy(args[0]);
    {
        size_t p=0; while(p<name.size() && std::isspace((unsigned char)name[p])) p++;
        size_t s=p; while(s<name.size() && css_ident_char(name[s])) s++;
        name = name.substr(p, s-p);
    }
    if (name.empty()) return std::string();
    std::string lname = css_to_lower(name);
    std::string sep = args.size() >= 2 ? decode_counter_string_arg(args[1]) : std::string();
    std::string style = args.size() >= 3 ? args[2] : std::string();
    auto it = counters->find(lname);
    if (it == counters->end()) it = counters->find(name);
    // No counter of that name in scope: Chromium 158 renders the
    // nonexistent-counter value, formatted in the style asked, as
    // `counter()` does -- an inline-block generated box of the list is
    // one glyph wide there (9.64062px at 16px monospace) where an empty
    // list measures 0, and the block form takes a 12px line (Phase 1789).
    // With no scope at all (style resolution) nothing is evaluated, as
    // before: the layout is what hands a scope down, possibly empty.
    if (it == counters->end() || it->second.empty()) return format_counter_value(0, style);
    std::string out;
    for (size_t i=0;i<it->second.size();++i) {
        if (i) out += sep;
        out += format_counter_value(it->second[i], style);
    }
    return out;
}

} // namespace


std::string StyleResolver::evaluate_content(const std::string& raw_in,
                                            const Element* element,
                                            const std::unordered_map<std::string, std::string>& vars) const {
    return evaluate_content(raw_in, element, vars, nullptr);
}

std::string StyleResolver::evaluate_content(const std::string& raw_in,
                                            const Element* element,
                                            const std::unordered_map<std::string, std::string>& vars,
                                            const std::unordered_map<std::string, std::vector<int>>* counters,
                                            bool* plain,
                                            const ComputedStyle* quote_style,
                                            int* quote_depth) const {
    // The quote depth is the document's, carried in evaluation (layout)
    // order across generated boxes (CSS Generated Content 3 S2.4, Phase
    // 1751); a caller with no depth to share starts at 0 for this list.
    int local_quote_depth = 0;
    int& qdepth = quote_depth ? *quote_depth : local_quote_depth;
    const auto quote_text = [&](bool opening) -> std::string {
        if (quote_style && quote_style->quotes_none) return std::string();
        static const std::vector<std::pair<std::string, std::string>> k_auto_pairs{
            {"\u201C", "\u201D"}, {"\u2018", "\u2019"}};
        const auto& pairs = (quote_style && !quote_style->quotes.empty())
                                ? quote_style->quotes
                                : k_auto_pairs;
        const std::size_t index = std::min<std::size_t>(
            static_cast<std::size_t>(qdepth < 0 ? 0 : qdepth), pairs.size() - 1);
        return opening ? pairs[index].first : pairs[index].second;
    };
    if (plain) *plain = true;
    std::string raw = raw_in;
    if (css_holds_variable_call(raw) && !vars.empty()) {
        // A reference that is not set and has no fallback makes the
        // declaration invalid at computed-value time (CSS Variables 1 §3): the
        // text is evaluated as before, and a reader is told.
        bool invalid = false;
        raw = resolve_var_functions(raw, vars, 0, &invalid);
        if (invalid && plain) *plain = false;
    }
    std::string trimmed = css_trim_copy(raw);
    std::string lower = css_to_lower(trimmed);
    if (lower == "normal" || lower == "none" || lower == "inherit" || lower == "initial" || lower == "unset")
        return std::string();
    if (trimmed.empty()) return std::string();

    std::string result;
    const std::size_t n = raw.size();
    std::size_t i = 0;
    while (i < n) {
        while (i < n && std::isspace(static_cast<unsigned char>(raw[i]))) ++i;
        if (i >= n) break;
        char c = raw[i];
        if (c == '"' || c == '\'') {
            std::string text;
            if (css_decode_string_at(raw, i, text)) {
                result += text;
            } else {
                if (plain) *plain = false;
                ++i;
            }
            continue;
        }
        if (css_ident_start(c) || c == '-') {
            std::size_t start = i;
            while (i < n && css_ident_char(raw[i])) ++i;
            std::string ident = raw.substr(start, i - start);
            std::string lower_ident = css_to_lower(ident);
            std::size_t j = i;
            while (j < n && std::isspace(static_cast<unsigned char>(raw[j]))) ++j;
            if (j < n && raw[j] == '(') {
                int depth = 1;
                std::size_t k = j + 1;
                char q = '\0';
                while (k < n && depth > 0) {
                    char cc = raw[k];
                    if (q) {
                        if (cc == '\\' && k + 1 < n) { k += 2; continue; }
                        if (cc == q) q = '\0';
                        ++k; continue;
                    }
                    if (cc == '"' || cc == '\'') { q = cc; ++k; continue; }
                    if (cc == '(') ++depth;
                    else if (cc == ')') --depth;
                    ++k;
                }
                std::size_t inner_start = j + 1;
                std::size_t inner_end = (k > 0) ? k - 1 : k;
                std::string inner = (inner_end > inner_start) ? raw.substr(inner_start, inner_end - inner_start) : std::string();
                if (lower_ident == "attr") {
                    result += eval_attr_function(inner, element);
                } else if (lower_ident == "counter") {
                    result += eval_counter_function(inner, counters);
                } else if (lower_ident == "counters") {
                    result += eval_counters_function(inner, counters);
                } else if (lower_ident == "url") {
                    if (plain) *plain = false;
                } else if (lower_ident == "var") {
                    // A `var()` the substitution did not take out: there were
                    // no custom properties to substitute it with.
                    if (plain) *plain = false;
                } else {
                    if (plain) *plain = false;
                }
                i = k;
                continue;
            }
            if (lower_ident == "open-quote") {
                result += quote_text(true);
                ++qdepth;
            } else if (lower_ident == "close-quote") {
                // At depth 0 a close-quote inserts nothing (the depth
                // does not go negative): Chromium 158 paints no glyph
                // for a lone `close-quote` (Phase 1751).
                if (qdepth > 0) {
                    --qdepth;
                    result += quote_text(false);
                }
            } else if (lower_ident == "no-open-quote") {
                ++qdepth;
            } else if (lower_ident == "no-close-quote") {
                if (qdepth > 0) --qdepth;
            }
            else if (lower_ident == "normal" || lower_ident == "none") { }
            else {
                // An ident that is no component of a content list: the
                // declaration is not one (CSS Generated Content 3 §2).
                if (plain) *plain = false;
            }
            continue;
        }
        // A character that is no part of a component -- the `/` of an
        // alternative text, say, which this evaluator does not read.
        if (plain) *plain = false;
        ++i;
    }
    return result;
}

std::vector<CounterOp> StyleResolver::parse_counter_ops(const std::string& raw_in, int default_value) {
    std::string raw = css_trim_copy(raw_in);
    std::string lower = css_to_lower(raw);
    if (lower == "none" || lower.empty()) return {};
    std::vector<CounterOp> out;
    std::string cur;
    char quote = '\0';
    std::vector<std::string> tokens;
    std::string tok;
    for (size_t idx=0; idx<raw.size(); ++idx) {
        char c = raw[idx];
        if (quote) {
            tok.push_back(c);
            if (c == '\\' && idx+1 < raw.size()) { tok.push_back(raw[++idx]); continue; }
            if (c == quote) { quote='\0'; tokens.push_back(tok); tok.clear(); continue; }
            continue;
        }
        if (c=='"' || c=='\'') { if (!tok.empty()) { tokens.push_back(tok); tok.clear(); } quote=c; tok.push_back(c); continue; }
        if (std::isspace((unsigned char)c)) { if (!tok.empty()) { tokens.push_back(tok); tok.clear(); } continue; }
        tok.push_back(c);
    }
    if (!tok.empty()) tokens.push_back(tok);
    for (size_t i=0; i<tokens.size(); ) {
        std::string name = tokens[i];
        // Skip if name is quoted? shouldn't happen
        if (name.empty()) { ++i; continue; }
        // Normalize name to lower? Keep as given but also allow case-insensitive lookup later.
        int val = 0;
        bool has_val = false;
        if (i+1 < tokens.size()) {
            const std::string& nxt = tokens[i+1];
            // Check if nxt is integer
            bool is_int = true;
            size_t p=0;
            if (nxt[p]=='-'||nxt[p]=='+') p++;
            if (p>=nxt.size()) is_int=false;
            else for (;p<nxt.size();++p) if (!std::isdigit((unsigned char)nxt[p])) { is_int=false; break; }
            if (is_int) { val = std::stoi(nxt); has_val=true; }
        }
        out.push_back({name, has_val ? val : default_value});
        i += has_val ? 2 : 1;
        // Store whether value was explicit via special? Use value field, and caller knows default.
        // For now we store 0 if not explicit, but increment should default 1.
        // To distinguish, we can store sentinel: if not has_val, value remains 0 but we need to know.
        // We'll handle default in apply_longhand by checking if token was number.
        // Simpler: if not has_val, keep value=0 and let caller replace with default.
        (void)has_val;
    }
    return out;
}


bool StyleResolver::is_revert_value(const std::string& keyword) {
    return keyword == "revert" || keyword == "revert-layer";
}

const std::vector<std::string>& StyleResolver::all_longhands() {
    // Every longhand the cascade can apply, in one place so that a property
    // added to `apply_longhand` and forgotten here is a visible omission rather
    // than a silent hole in `all`. `direction` and `unicode-bidi` are
    // deliberately absent: CSS Cascade 5 §2 excludes them, because resetting
    // them mid-cascade would renumber every logical property below them.
    // Custom properties are not longhands of `all` either.
    static const std::vector<std::string> names = {
        "width", "height", "min-width", "min-height", "max-width", "max-height",
        "margin-top", "margin-right", "margin-bottom", "margin-left",
        "padding-top", "padding-right", "padding-bottom", "padding-left",
        "top", "right", "bottom", "left",
        "inset-block-start", "inset-block-end", "inset-inline-start", "inset-inline-end",
        "margin-block-start", "margin-block-end", "margin-inline-start", "margin-inline-end",
        "padding-block-start", "padding-block-end", "padding-inline-start", "padding-inline-end",
        "display", "position", "float", "clear", "visibility", "overflow",
        "writing-mode",
        "overflow-x", "overflow-y", "box-sizing", "aspect-ratio", "contain",
        "object-fit", "object-position", "isolation", "mix-blend-mode",
        "clip", "clip-path", "z-index", "order",
        "background-color", "background-image", "background-repeat",
        "background-position", "background-size", "background-origin",
        "background-clip", "background-attachment",
        "border-top-width", "border-right-width", "border-bottom-width", "border-left-width",
        "border-top-style", "border-right-style", "border-bottom-style", "border-left-style",
        "border-top-color", "border-right-color", "border-bottom-color", "border-left-color",
        "border-top-left-radius", "border-top-right-radius",
        "border-bottom-right-radius", "border-bottom-left-radius",
        "border-collapse", "border-spacing",
        "outline-width", "outline-style", "outline-color", "outline-offset",
        "box-shadow",
        "color", "font-family", "font-size", "font-weight", "font-style",
        "font-kerning", "font-variant", "font-variant-ligatures", "font-variant-caps",
        "font-stretch", "font-feature-settings",
        "line-height", "letter-spacing", "word-spacing", "text-align",
        "text-align-last", "text-decoration-line", "text-decoration-color",
        "text-decoration-style", "text-decoration-thickness",
        "text-underline-position", "text-underline-offset", "text-transform",
        "text-indent", "text-overflow", "text-shadow", "text-rendering",
        "text-wrap", "white-space", "word-break", "overflow-wrap", "hyphens",
        "vertical-align", "color-scheme", "quotes",
        "flex-direction", "flex-wrap", "flex-grow", "flex-shrink", "flex-basis",
        "justify-content", "justify-items", "justify-self", "align-content",
        "align-items", "align-self", "row-gap", "column-gap", "gap",
        "grid-template-columns", "grid-template-rows", "grid-template-areas",
        "grid-auto-columns", "grid-auto-rows", "grid-auto-flow",
        "grid-row-start", "grid-row-end", "grid-column-start", "grid-column-end",
        "grid-area", "place-items", "place-content", "place-self",
        "table-layout", "caption-side", "empty-cells",
        "list-style-type", "list-style-position", "list-style-image",
        "content", "counter-reset", "counter-increment", "cursor",
        "pointer-events", "user-select", "resize", "scroll-behavior", "appearance",
        "transition", "transform", "opacity", "filter", "backdrop-filter",
    };
    return names;
}

void StyleResolver::apply_declaration(ComputedStyle& style, const std::string& prop, const std::string& raw_val) const {
    if (prop.starts_with("--")) {
        style.custom_properties[prop] = raw_val;
        return;
    }
    // `-webkit-background-clip` is the name pages write for `background-clip`
    // (CSS Backgrounds 4; the Compatibility Standard lists it as an alias), and
    // every browser reads it as one property with the plain name. Read here,
    // before the shorthands and the cascade's order decide anything, so that a
    // prefixed and a plain declaration of the same element compete in one
    // property rather than the prefixed one being dropped as unknown -- which
    // is what left `-webkit-background-clip: text` filling the whole box while
    // the `color: transparent` beside it made the headline unreadable.
    static const std::string kPrefixedBackgroundClip = "-webkit-background-clip";
    static const std::string kBackgroundClip = "background-clip";
    static const std::string kAppearance = "appearance";
    const std::string& name = prop == kPrefixedBackgroundClip ? kBackgroundClip :
                               prop == "-webkit-appearance" ? kAppearance : prop;
    std::string resolved_val = raw_val;
    if (css_holds_variable_call(resolved_val)) {
        bool invalid = false;
        resolved_val = resolve_var_functions(resolved_val, style.custom_properties, 0,
                                              name == "appearance" ? &invalid : nullptr);
        if (name == "appearance" && (invalid || !css_keyword_value_is_valid(name, resolved_val))) {
            resolved_val = "initial";
        }
    }
    // CSS custom properties are not shorthands.
    std::vector<std::pair<std::string, std::string>> longhands;
    if (expand_shorthand(name, resolved_val, longhands)) {
        for (const auto& [longhand, longhand_value] : longhands) {
            apply_longhand(style, longhand, longhand_value);
        }
        return;
    }
    apply_longhand(style, name, resolved_val);
}

bool StyleResolver::parse_underline_offset(std::string_view val, UnderlineOffset& kind, float& value) const {
    const std::string_view t = css_trim_view(val);
    std::string low(t);
    for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (low == "auto") { kind = UnderlineOffset::Auto; value = 0.0f; return true; }

    // Unlike the thickness, an offset may be negative (inward). `20%` is 0.2 of
    // the element's font size, `0.1em` is 0.1 of it.
    const bool percent = !low.empty() && low.back() == '%';
    const bool em = low.size() > 2 && low.ends_with("em") && !low.ends_with("rem");
    if (percent || em) {
        const std::string number = low.substr(0, low.size() - (percent ? 1 : 2));
        try {
            std::size_t consumed = 0;
            const float parsed = std::stof(number, &consumed);
            if (consumed != number.size() || !std::isfinite(parsed)) return false;
            kind = UnderlineOffset::FontRelative;
            value = percent ? parsed / 100.0f : parsed;
            return true;
        } catch (...) {
            return false;
        }
    }

    // -1e30 is the "not a length" default; a real length is always finite.
    constexpr float kNotALength = -1.0e30f;
    const float px = parse_length(t, kNotALength);
    if (!std::isfinite(px) || px == kNotALength) return false;
    // A bare number is a length only when it is zero (CSS Values 4 §6.1). The
    // length parser reads a unitless number as pixels, so refuse it here.
    const bool unitless = !low.empty() && !std::isalpha(static_cast<unsigned char>(low.back())) && low.back() != '%';
    if (unitless && px != 0.0f) return false;
    kind = UnderlineOffset::Length;
    value = px;
    return true;
}

bool StyleResolver::parse_decoration_thickness(std::string_view val, TextDecorationThickness& kind,
                                              float& value) const {
    const std::string_view t = css_trim_view(val);
    std::string low(t);
    for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (low == "auto") { kind = TextDecorationThickness::Auto; value = 0.0f; return true; }
    if (low == "from-font") { kind = TextDecorationThickness::FromFont; value = 0.0f; return true; }

    // `50%` is half the font size, `0.1em` a tenth of it: both are kept as a
    // factor and multiplied by the element's font size when it is painted.
    const bool percent = !low.empty() && low.back() == '%';
    const bool em = low.size() > 2 && low.ends_with("em") && !low.ends_with("rem");
    if (percent || em) {
        const std::string number = low.substr(0, low.size() - (percent ? 1 : 2));
        try {
            std::size_t consumed = 0;
            const float parsed = std::stof(number, &consumed);
            if (consumed != number.size() || !std::isfinite(parsed) || parsed < 0.0f) return false;
            kind = TextDecorationThickness::FontRelative;
            value = percent ? parsed / 100.0f : parsed;
            return true;
        } catch (...) {
            return false;
        }
    }

    const float px = parse_length(t, -1.0f);
    if (!(px >= 0.0f)) return false;   // also rejects NaN; -1 is the "not a length" default
    kind = TextDecorationThickness::Length;
    value = px;
    return true;
}

bool StyleResolver::apply_text_decoration_shorthand(ComputedStyle& style, std::string_view val) const {
    const std::vector<std::string_view> words = split_decoration_words(css_trim_view(val));
    if (words.empty()) return false;

    TextDecoration lines = TextDecoration::None;
    bool any_line = false;
    std::optional<TextDecorationStyle> line_style;
    bool color_seen = false;   // a colour part, `currentcolor` included
    bool color_set = false;    // a colour other than `currentcolor`
    Color color{};
    std::optional<std::pair<TextDecorationThickness, float>> thickness;

    for (const std::string_view word : words) {
        std::string low(word);
        for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        TextDecoration bit = TextDecoration::None;
        if (low == "underline") bit = TextDecoration::Underline;
        else if (low == "overline") bit = TextDecoration::Overline;
        else if (low == "line-through") bit = TextDecoration::LineThrough;
        else if (low == "none") {
            // `none` is the whole line and goes with nothing else.
            if (words.size() != 1) return false;
            any_line = true;
            continue;
        } else if (low == "blink") {
            // Deprecated and drawn by no browser: accepted, and no line.
            any_line = true;
            continue;
        }
        if (bit != TextDecoration::None) {
            if ((static_cast<uint8_t>(lines) & static_cast<uint8_t>(bit)) != 0) return false;
            lines |= bit;
            any_line = true;
            continue;
        }

        TextDecorationStyle decoration_style;
        if (parse_text_decoration_style(low, decoration_style)) {
            if (line_style) return false;
            line_style = decoration_style;
            continue;
        }

        TextDecorationThickness kind;
        float value = 0.0f;
        if (parse_decoration_thickness(low, kind, value)) {
            if (thickness) return false;
            thickness = std::make_pair(kind, value);
            continue;
        }

        if (color_seen) return false;
        color_seen = true;
        if (low == "currentcolor") continue;
        Color parsed;
        if (!Color::try_parse(word, parsed, style.color, style.dark_color_scheme)) return false;
        color = parsed;
        color_set = true;
    }

    // Every part the value did not give is reset to its initial value.
    style.text_decoration = any_line ? lines : TextDecoration::None;
    style.text_decoration_style = line_style.value_or(TextDecorationStyle::Solid);
    style.text_decoration_color_set = color_set;
    style.text_decoration_color = color_set ? color : Color{};
    if (thickness) {
        style.text_decoration_thickness_kind = thickness->first;
        style.text_decoration_thickness = thickness->second;
    } else {
        style.text_decoration_thickness_kind = TextDecorationThickness::Auto;
        style.text_decoration_thickness = 0.0f;
    }
    return true;
}

// CSS Logical 1 §4 and CSS Writing Modes 3: the physical side a logical
// inset, margin or padding names, in the writing mode and direction on the
// style. The same side table as `margin_padding_partner` in the read path
// (DomStyleBindings.cpp), without the property prefix: `inset-block-start`
// answers `top` in a horizontal block and `right` in `vertical-rl`.
static std::string logical_physical_side(const std::string& logical,
                                         const std::string& writing_mode,
                                         bool rtl) {
    std::string mode = writing_mode;
    for (char& c : mode) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    // The legacy SVG keywords are the modern modes they were renamed to
    // (CSS Writing Modes 3 §3.1), as the read path reads them.
    const bool horizontal = mode == "horizontal-tb" || mode == "lr" || mode == "lr-tb" ||
                            mode == "rl" || mode == "rl-tb";
    const bool vertical_rl = mode == "vertical-rl" || mode == "sideways-rl" ||
                             mode == "tb" || mode == "tb-rl";
    const bool vertical_lr = mode == "vertical-lr" || mode == "sideways-lr";
    if (!horizontal && !vertical_rl && !vertical_lr) return std::string();
    const bool sideways_lr = mode == "sideways-lr";
    const std::string block_start = horizontal ? "top" : vertical_rl ? "right" : "left";
    const std::string block_end = horizontal ? "bottom" : vertical_rl ? "left" : "right";
    const bool inline_start_is_bottom = horizontal ? false : (sideways_lr != rtl);
    const std::string inline_start = horizontal ? (rtl ? "right" : "left")
                                                : (inline_start_is_bottom ? "bottom" : "top");
    const std::string inline_end = horizontal ? (rtl ? "left" : "right")
                                              : (inline_start_is_bottom ? "top" : "bottom");
    if (logical.ends_with("-block-start")) return block_start;
    if (logical.ends_with("-block-end")) return block_end;
    if (logical.ends_with("-inline-start")) return inline_start;
    if (logical.ends_with("-inline-end")) return inline_end;
    return std::string();
}

// CSS Logical 1 §4 and CSS Writing Modes 3 §6: the physical size a logical
// one names. The inline axis is horizontal in `horizontal-tb` (and the legacy
// SVG spellings the side table above takes) and vertical in every other mode,
// so `inline-size` is the width in one and the height in the other. The
// counterpart of `size_bound_partner` in the read path.
static std::string logical_size_physical(const std::string& logical, const std::string& writing_mode) {
    std::string mode = writing_mode;
    for (char& c : mode) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    const bool horizontal = mode.empty() || mode == "horizontal-tb" || mode == "lr" || mode == "lr-tb" ||
                            mode == "rl" || mode == "rl-tb";
    if (logical == "inline-size") return horizontal ? "width" : "height";
    if (logical == "block-size") return horizontal ? "height" : "width";
    if (logical == "min-inline-size") return horizontal ? "min-width" : "min-height";
    if (logical == "max-inline-size") return horizontal ? "max-width" : "max-height";
    if (logical == "min-block-size") return horizontal ? "min-height" : "min-width";
    if (logical == "max-block-size") return horizontal ? "max-height" : "max-width";
    return std::string();
}

/// Sets `m_cascade_writing_mode` for the length of one resolve and puts back
/// what was there, so a nested resolve (a pseudo-element's, a `var()`'s) does
/// not leave its own mode behind.
struct WritingModeScope {
    std::string& slot;
    std::string saved;
    WritingModeScope(std::string& target, std::string value) : slot(target), saved(std::move(target)) {
        slot = std::move(value);
    }
    ~WritingModeScope() { slot = std::move(saved); }
    WritingModeScope(const WritingModeScope&) = delete;
    WritingModeScope& operator=(const WritingModeScope&) = delete;
};

/// The writing mode an element's own declarations end with: the last
/// `writing-mode` among them that names a mode, or `fallback` when they name
/// none. Read before the cascade is replayed, because a logical size takes its
/// axis from the mode the element ends with, not from the order the two were
/// declared in.
template <typename Range>
static std::string last_writing_mode(const Range& declarations, const std::string& fallback) {
    static const std::unordered_set<std::string> kModes = {
        "horizontal-tb", "vertical-rl", "vertical-lr", "sideways-rl", "sideways-lr",
        "lr", "lr-tb", "rl", "rl-tb", "tb", "tb-rl"};
    std::string mode;
    for (const auto& declaration : declarations) {
        std::string value{css_trim_view(declaration->value)};
        for (char& c : value) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (declaration->property == "writing-mode" && kModes.count(value)) mode = value;
    }
    return mode.empty() ? fallback : mode;
}

void StyleResolver::apply_longhand(ComputedStyle& style, std::string prop, const std::string& raw_val) const {
    if (prop.starts_with("--")) {
        style.custom_properties[prop] = raw_val;
        return;
    }
    // A logical size is a spelling of the physical one on its axis (CSS
    // Logical 1 §4), so the box is sized by one property either way: the mode
    // is the one the element's own cascade ends with -- known before the
    // replay, so the order the two declarations were written in does not
    // decide it -- and a logical name outside a resolve takes the mode already
    // applied.
    if (const std::string physical = logical_size_physical(
            prop, m_cascade_writing_mode.empty() ? style.writing_mode : m_cascade_writing_mode);
        !physical.empty()) {
        prop = physical;
    }

    std::string val = raw_val;
    if (css_holds_variable_call(val)) {
        val = resolve_var_functions(val, style.custom_properties);
    }
    // A lone CSS-wide keyword is the whole declaration for a longhand too
    // (CSS Cascade 5 §2): `inherit` copies the parent's used value, and
    // `initial` and `unset` reset to the initial one. The branches below
    // read lengths and colours and would store the initial by failure —
    // which is exactly what made the paint diverge while `getComputedStyle`
    // agreed (the object model resolves the keyword; the cascade read the
    // raw text): `margin: inherit` under a parent with `margin: 11px` put
    // the box at (11, 11) where Chromium put (22, 11), `border-width:
    // inherit` under a parent with `7px` drew no ring where Chromium drew
    // one, `border-color: inherit` under a red ring drew `currentcolor`,
    // and `inset: inherit` laid the box at its static position.
    {
        std::string kw{css_trim_view(val)};
        for (char& c : kw) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        const bool inherit = kw == "inherit";
        const bool reset = kw == "initial" || kw == "unset";
        if (inherit || reset) {
            // The family the longhand belongs to, by its physical side: the
            // logical spellings name the side the element's own writing mode
            // and direction give them (CSS Logical 1 §4, as the branches
            // below do). `m_inherit_parent` is the parent's computed style
            // for the length of this cascade; with none, `inherit` falls
            // back to the initial value, as the standard's "be the same as
            // if the value had been the initial value" does at the root.
            const ComputedStyle* parent = inherit ? m_inherit_parent : nullptr;
            const ComputedStyle* source = parent ? parent : default_computed_style().get();
            const bool from_parent = parent != nullptr;
            std::string side = prop;
            static const std::unordered_set<std::string> kMarginProps = {
                "margin-top", "margin-right", "margin-bottom", "margin-left",
                "margin-block-start", "margin-block-end", "margin-inline-start", "margin-inline-end"};
            static const std::unordered_set<std::string> kPaddingProps = {
                "padding-top", "padding-right", "padding-bottom", "padding-left",
                "padding-block-start", "padding-block-end", "padding-inline-start", "padding-inline-end"};
            static const std::unordered_set<std::string> kInsetProps = {
                "top", "right", "bottom", "left",
                "inset-block-start", "inset-block-end", "inset-inline-start", "inset-inline-end"};
            static const std::unordered_set<std::string> kBorderWidthProps = {
                "border-top-width", "border-right-width", "border-bottom-width", "border-left-width"};
            static const std::unordered_set<std::string> kBorderStyleProps = {
                "border-top-style", "border-right-style", "border-bottom-style", "border-left-style"};
            static const std::unordered_set<std::string> kBorderColorProps = {
                "border-top-color", "border-right-color", "border-bottom-color", "border-left-color"};
            if (kMarginProps.count(prop)) {
                if (prop.starts_with("margin-block") || prop.starts_with("margin-inline")) {
                    side = "margin-" + logical_physical_side(prop, style.writing_mode,
                                                             style.direction == Direction::Rtl);
                    if (side == "margin-") return;
                }
                float* px = nullptr; float* pct = nullptr; float* calc = nullptr; bool* auto_flag = nullptr;
                const float* s_px = nullptr; const float* s_pct = nullptr; const float* s_calc = nullptr; const bool* s_auto = nullptr;
                if (side == "margin-top") {
                    px = &style.margin.top; pct = &style.margin_percent.top; calc = &style.calc_parts.margin.top; auto_flag = &style.margin_top_auto;
                    s_px = &source->margin.top; s_pct = &source->margin_percent.top; s_calc = &source->calc_parts.margin.top; s_auto = &source->margin_top_auto;
                } else if (side == "margin-right") {
                    px = &style.margin.right; pct = &style.margin_percent.right; calc = &style.calc_parts.margin.right; auto_flag = &style.margin_right_auto;
                    s_px = &source->margin.right; s_pct = &source->margin_percent.right; s_calc = &source->calc_parts.margin.right; s_auto = &source->margin_right_auto;
                } else if (side == "margin-bottom") {
                    px = &style.margin.bottom; pct = &style.margin_percent.bottom; calc = &style.calc_parts.margin.bottom; auto_flag = &style.margin_bottom_auto;
                    s_px = &source->margin.bottom; s_pct = &source->margin_percent.bottom; s_calc = &source->calc_parts.margin.bottom; s_auto = &source->margin_bottom_auto;
                } else {
                    px = &style.margin.left; pct = &style.margin_percent.left; calc = &style.calc_parts.margin.left; auto_flag = &style.margin_left_auto;
                    s_px = &source->margin.left; s_pct = &source->margin_percent.left; s_calc = &source->calc_parts.margin.left; s_auto = &source->margin_left_auto;
                }
                *auto_flag = from_parent ? *s_auto : false;
                *px = from_parent ? *s_px : 0.0f;
                *pct = from_parent ? *s_pct : kNoPercent;
                *calc = from_parent ? *s_calc : 0.0f;
                style.calc_parts.set_deferred(deferred_slot(side), std::string());
                return;
            }
            if (kPaddingProps.count(prop)) {
                if (prop.starts_with("padding-block") || prop.starts_with("padding-inline")) {
                    side = "padding-" + logical_physical_side(prop, style.writing_mode,
                                                              style.direction == Direction::Rtl);
                    if (side == "padding-") return;
                }
                float* px = nullptr; float* pct = nullptr; float* calc = nullptr;
                const float* s_px = nullptr; const float* s_pct = nullptr; const float* s_calc = nullptr;
                if (side == "padding-top") {
                    px = &style.padding.top; pct = &style.padding_percent.top; calc = &style.calc_parts.padding.top;
                    s_px = &source->padding.top; s_pct = &source->padding_percent.top; s_calc = &source->calc_parts.padding.top;
                } else if (side == "padding-right") {
                    px = &style.padding.right; pct = &style.padding_percent.right; calc = &style.calc_parts.padding.right;
                    s_px = &source->padding.right; s_pct = &source->padding_percent.right; s_calc = &source->calc_parts.padding.right;
                } else if (side == "padding-bottom") {
                    px = &style.padding.bottom; pct = &style.padding_percent.bottom; calc = &style.calc_parts.padding.bottom;
                    s_px = &source->padding.bottom; s_pct = &source->padding_percent.bottom; s_calc = &source->calc_parts.padding.bottom;
                } else {
                    px = &style.padding.left; pct = &style.padding_percent.left; calc = &style.calc_parts.padding.left;
                    s_px = &source->padding.left; s_pct = &source->padding_percent.left; s_calc = &source->calc_parts.padding.left;
                }
                // A padding has no negative: the branch below clamps, and so
                // does an inherited one (CSS 2.1 8.4).
                *px = std::max(0.0f, from_parent ? *s_px : 0.0f);
                *pct = from_parent ? *s_pct : kNoPercent;
                *calc = from_parent ? *s_calc : 0.0f;
                style.calc_parts.set_deferred(deferred_slot(side), std::string());
                return;
            }
            if (kInsetProps.count(prop)) {
                if (prop.starts_with("inset-")) {
                    side = logical_physical_side(prop, style.writing_mode,
                                                 style.direction == Direction::Rtl);
                    if (side.empty()) return;
                }
                float* px = nullptr; float* pct = nullptr; float* calc = nullptr; bool* has = nullptr;
                const float* s_px = nullptr; const float* s_pct = nullptr; const float* s_calc = nullptr; const bool* s_has = nullptr;
                if (side == "top") {
                    px = &style.top; pct = &style.inset_percent.top; calc = &style.calc_parts.inset.top; has = &style.has_top;
                    s_px = &source->top; s_pct = &source->inset_percent.top; s_calc = &source->calc_parts.inset.top; s_has = &source->has_top;
                } else if (side == "right") {
                    px = &style.right; pct = &style.inset_percent.right; calc = &style.calc_parts.inset.right; has = &style.has_right;
                    s_px = &source->right; s_pct = &source->inset_percent.right; s_calc = &source->calc_parts.inset.right; s_has = &source->has_right;
                } else if (side == "bottom") {
                    px = &style.bottom; pct = &style.inset_percent.bottom; calc = &style.calc_parts.inset.bottom; has = &style.has_bottom;
                    s_px = &source->bottom; s_pct = &source->inset_percent.bottom; s_calc = &source->calc_parts.inset.bottom; s_has = &source->has_bottom;
                } else {
                    px = &style.left; pct = &style.inset_percent.left; calc = &style.calc_parts.inset.left; has = &style.has_left;
                    s_px = &source->left; s_pct = &source->inset_percent.left; s_calc = &source->calc_parts.inset.left; s_has = &source->has_left;
                }
                // The initial inset is `auto`, and an inherited one is the
                // parent's set-or-auto answer (CSS 2.1 9.3.2).
                *has = from_parent ? *s_has : false;
                *px = from_parent ? *s_px : 0.0f;
                *pct = from_parent ? *s_pct : kNoPercent;
                *calc = from_parent ? *s_calc : 0.0f;
                style.calc_parts.set_deferred(deferred_slot(side), std::string());
                return;
            }
            if (kBorderWidthProps.count(prop)) {
                float* px = nullptr; const float* s_px = nullptr;
                if (prop == "border-top-width") { px = &style.border_width.top; s_px = &source->border_width.top; }
                else if (prop == "border-right-width") { px = &style.border_width.right; s_px = &source->border_width.right; }
                else if (prop == "border-bottom-width") { px = &style.border_width.bottom; s_px = &source->border_width.bottom; }
                else { px = &style.border_width.left; s_px = &source->border_width.left; }
                // The initial width is `medium`, which is 3px in the browsers
                // and in this engine's own thin/medium/thick mapping (CSS
                // Backgrounds 3 §2.1). The style's default is 0 — a border is
                // only painted where the style asks for one — so the initial
                // is the mapping's own medium, not the default style's 0.
                *px = from_parent ? *s_px : 3.0f;
                return;
            }
            if (kBorderStyleProps.count(prop)) {
                BorderStyle* edge = nullptr; const BorderStyle* s_edge = nullptr;
                if (prop == "border-top-style") { edge = &style.border_style.top; s_edge = &source->border_style.top; }
                else if (prop == "border-right-style") { edge = &style.border_style.right; s_edge = &source->border_style.right; }
                else if (prop == "border-bottom-style") { edge = &style.border_style.bottom; s_edge = &source->border_style.bottom; }
                else { edge = &style.border_style.left; s_edge = &source->border_style.left; }
                *edge = from_parent ? *s_edge : BorderStyle::None;
                return;
            }
            if (kBorderColorProps.count(prop)) {
                uint8_t bit = 0x0F;
                Color* edge = nullptr; const Color* s_edge = nullptr;
                uint8_t s_bits = 0;
                if (prop == "border-top-color") { bit = 0x01; edge = &style.border_color.top; s_edge = &source->border_color.top; }
                else if (prop == "border-right-color") { bit = 0x02; edge = &style.border_color.right; s_edge = &source->border_color.right; }
                else if (prop == "border-bottom-color") { bit = 0x04; edge = &style.border_color.bottom; s_edge = &source->border_color.bottom; }
                else if (prop == "border-left-color") { bit = 0x08; edge = &style.border_color.left; s_edge = &source->border_color.left; }
                s_bits = source->border_color_currentcolor;
                if (from_parent) {
                    *edge = *s_edge;
                    style.border_color_currentcolor = (style.border_color_currentcolor & static_cast<uint8_t>(~bit)) |
                                                      (s_bits & bit);
                } else {
                    // The initial colour is `currentcolor`: the keyword the
                    // branch below keeps as a bit, resolved in the final pass
                    // (finding 1302).
                    style.border_color_currentcolor |= bit;
                }
                return;
            }
        }
    }
    // A `calc()` in one of the properties whose percentage is a share of the
    // containing block keeps that percentage. The cascade is not told what the
    // block is, and answering with the viewport laid `width: calc(50% + 2px)`
    // out at half the page instead of half its block -- finding 199's open
    // half. The length part is kept apart from the share here and
    // `LayoutBox::resolve_percentages` adds the two when the block is named,
    // the way a bare percentage has always been carried.
    bool deferred = false;
    float deferred_pixels = 0.0f;
    float deferred_percent = -1.0f;
    std::string deferred_expr;
    if (val.find('(') != std::string::npos && defers_its_percentage(prop) &&
        split_calc_percentage(val, m_em_base, m_root_font_size, deferred_pixels, deferred_percent,
                              deferred_expr)) {
        deferred = true;
    }
    // A deferred `width`, `min-width` or `max-width` keeps the cascade's
    // viewport answer in the style as well as the expression: the table
    // algorithm reads a cell child's width to size its column *before* layout
    // resolves it, and an `auto` there collapses the column (a `<td>` with
    // `<div style="width:min(50%,400px)">` was 12 wide where Chromium makes
    // the column 400). Layout overwrites the field with the containing block's
    // answer, so the box is still measured against its block.
    const bool deferred_keeps_viewport =
        deferred && (prop == "width" || prop == "min-width" || prop == "max-width");
    // `aspect-ratio`'s sides are numbers, not lengths: `resolve_calc_functions`
    // would write `calc(8 * 2)` as `16.000000px`, which no number parse takes,
    // and the ratio would never reach layout (Junco's `syn_calc`, row 155).
    // `z-index` also evaluates its own integer math: the length substitution
    // would turn a number into px (and reject it when a quotient is typed),
    // losing the exact value and half-up rounding before its branch sees it.
    if ((!deferred || deferred_keeps_viewport) && val.find('(') != std::string::npos &&
        prop != "aspect-ratio" && prop != "z-index") {
        // A percentage inside a `calc()` is a share of whatever the property
        // is measured against, and only some properties have that in the
        // cascade. A `font-size` percentage is of the inherited font size and
        // a `line-height` percentage of the element's own -- both are known
        // right here, and both were being made a share of the viewport
        // instead: `font-size: calc(50% + 2px)` in a 20px paragraph computed
        // to 402px and laid out a 502px line box for one character.
        //
        // Every other property is measured against the containing block,
        // which is layout's to know and not the cascade's. Those that take a
        // percentage at all were kept out of the branch above and carry their
        // share to layout; what is left here is a `calc()` of a length, and
        // the comparisons -- `min()`, `max()`, `clamp()` -- whose operands
        // have to be the same kind before they can be compared, which needs
        // the basis first and has none. Those still get the viewport.
        // A math function is a box length's value only when it makes one, and
        // only when it is the whole value: `width: sign(-4em)`, `width:
        // calc(0)` and `width: abs(0)` are numbers and no declarations, and
        // `width: abs(-4em) + 4px` joins a length to text with an operator,
        // which is no length at all (CSS Values 4 §10.1; Chromium 158 refuses
        // all four, Phase 1477).
        if (defers_its_percentage(prop)) {
            litebird::CalcNode node;
            if (operator_beside_math_fn(val)) {
                val = "invalid";
            } else if (litebird::calc_parse(val, node)) {
                if ((litebird::calc_detail::type_mask(node) &
                     (litebird::calc_detail::kLength | litebird::calc_detail::kPercent)) == 0u) {
                    val = "invalid";
                }
            }
        }
        float basis = m_viewport_width;
        if (prop == "font-size") basis = m_em_base;
        else if (prop == "line-height") basis = style.font_size;
        val = resolve_calc_functions(val, basis);
    }
    css_trim(val);
    std::string val_lower = val;
    for (char& c : val_lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    if (prop == "display") {
        // `inherit` keeps the flag of the parent's copy; every other value sets
        // it below, so a later `display` does not keep an earlier `inline-flex`.
        if (val_lower != "inherit") style.inline_outside = false;
        // The CSS-wide keywords, before everything else. `display` does not
        // inherit, so `initial`, `unset`, `revert` and `revert-layer` are all
        // its initial value `inline`; `inherit` keeps what the copy of the
        // parent's style already holds. Without this an `all: unset` left a
        // `div` laid out as a block while `getComputedStyle` said `inline` --
        // the two resolvers disagreeing about one element (finding 817).
        if (val_lower == "initial" || val_lower == "unset") {
            style.display = Display::Inline;
        } else if (is_revert_value(val_lower)) {
            // `revert` is answered before this point, from the user-agent
            // sheet (a `div` is a block there); this is the fall-through for
            // a caller that reached here anyway, and `initial` is the safe
            // answer.
            style.display = Display::Inline;
        } else if (val_lower == "inherit") {
            // Nothing to do: the inherited copy is already in `style`.
        }
        // CSS Display 3 §2: the two-keyword form names the same box its legacy
        // one-keyword equivalent does, so `inline flex` is `inline-flex`.
        static const std::unordered_map<std::string, const char*> s_pair = {
            {"block flow", "block"}, {"inline flow", "inline"},
            {"block flow-root", "flow-root"}, {"inline flow-root", "inline-block"},
            {"block flex", "flex"}, {"inline flex", "inline-flex"},
            {"block grid", "grid"}, {"inline grid", "inline-grid"},
            {"block table", "table"}, {"inline table", "inline-table"},
            {"block list-item", "list-item"},
        };
        if (const auto pair = s_pair.find(val_lower); pair != s_pair.end()) val_lower = pair->second;
        // `flow-root` keeps its own display value: layout uses it as a block,
        // while the formatting-context predicate can tell it from a plain
        // block. Ruby and an inline `list-item` keep their outside keyword,
        // which is the half the layout acts on.
        if (val_lower == "initial" || val_lower == "unset" || val_lower == "revert" || val_lower == "revert-layer" ||
            val_lower == "inherit") {
            // answered above
        } else if (val_lower == "flow-root") {
            style.display = Display::FlowRoot;
        } else if (val_lower == "block ruby" || val_lower == "block list-item") {
            style.display = Display::Block;
        } else if (val_lower == "inline ruby" || val_lower == "inline list-item" || val_lower == "ruby") {
            style.display = Display::Inline;
        } else if (val_lower == "block") style.display = Display::Block;
        else if (val_lower == "list-item") style.display = Display::ListItem;
        else if (val_lower == "inline") style.display = Display::Inline;
        else if (val_lower == "flex") style.display = Display::Flex;
        else if (val_lower == "inline-flex") { style.display = Display::InlineFlex; style.inline_outside = true; }
        else if (val_lower == "grid") style.display = Display::Grid;
        else if (val_lower == "inline-grid") { style.display = Display::InlineGrid; style.inline_outside = true; }
        else if (val_lower == "none") style.display = Display::None;
        else if (val_lower == "inline-block") style.display = Display::InlineBlock;
        else if (val_lower == "table") style.display = Display::Table;
        else if (val_lower == "inline-table") { style.display = Display::InlineTable; style.inline_outside = true; }
        else if (val_lower == "table-row") style.display = Display::TableRow;
        else if (val_lower == "table-cell") style.display = Display::TableCell;
        else if (val_lower == "table-row-group" || val_lower == "table-header-group" ||
                 val_lower == "table-footer-group") style.display = Display::TableRowGroup;
        else if (val_lower == "table-caption") style.display = Display::TableCaption;
        else if (val_lower == "contents") style.display = Display::Contents;
        else if (val_lower == "table-column") style.display = Display::TableColumn;
        else if (val_lower == "table-column-group") style.display = Display::TableColumnGroup;
    } else if (prop == "visibility") {
        if (val_lower == "initial") {
            style.visibility = Visibility::Visible;
        } else if (val_lower != "inherit" && val_lower != "unset") {
            parse_visibility(val_lower, style.visibility);
        }
    } else if (prop == "content") {
        // Phase 364. `content` is a list: strings plus `attr()` (with optional
        // fallback), `open-quote` / `close-quote`, and ignored `url()` /
        // `counter()` items. A declaration that was only ignored items leaves
        // `content` empty and generates nothing, matching Phase 215 for
        // `normal` / `none` (Phase 364).
        style.content_raw = val;
        std::string text = evaluate_content(val, nullptr, style.custom_properties);
        style.content = std::move(text);
    } else if (prop == "counter-reset") {
        style.counter_reset = parse_counter_ops(val, 0);
    } else if (prop == "counter-increment") {
        style.counter_increment = parse_counter_ops(val, 1);
    } else if (prop == "counter-set") {
        style.counter_set = parse_counter_ops(val, 0);
    } else if (prop == "float") {
        if (val == "left") style.float_type = FloatType::Left;
        else if (val == "right") style.float_type = FloatType::Right;
        else style.float_type = FloatType::None;
    } else if (prop == "overflow" || prop == "overflow-x" || prop == "overflow-y") {
        if (val == "hidden") style.overflow = Overflow::Hidden;
        else if (val == "auto") style.overflow = Overflow::Auto;
        else if (val == "scroll") style.overflow = Overflow::Scroll;
        else style.overflow = Overflow::Visible;
    } else if (prop == "table-layout") {
        style.table_layout = (val == "fixed") ? TableLayout::Fixed : TableLayout::Auto;
    } else if (prop == "empty-cells") {
        style.empty_cells = (val == "hide") ? EmptyCells::Hide : EmptyCells::Show;
    } else if (prop == "caption-side") {
        style.caption_side = (val == "bottom") ? CaptionSide::Bottom : CaptionSide::Top;
    } else if (prop == "object-fit") {
        // CSS Images 3 §4.4. Neither this nor `object-position` is
        // inherited (§4.4/4.3 both list no inherited-ness, so the initial
        // value stands) — but `object-fit: inherit` takes the parent's
        // answer the way any `inherit` does, from the copy the cascade
        // keeps of it.
        if (val == "inherit") {
            if (m_inherit_parent) style.object_fit = m_inherit_parent->object_fit;
        } else if (val == "contain") style.object_fit = ObjectFit::Contain;
        else if (val == "cover") style.object_fit = ObjectFit::Cover;
        else if (val == "none") style.object_fit = ObjectFit::None;
        else if (val == "scale-down") style.object_fit = ObjectFit::ScaleDown;
        else style.object_fit = ObjectFit::Fill;
    } else if (prop == "object-position") {
        // CSS Images 3 §4.3: a `<position>`, the same grammar
        // `background-position` takes (one pair, no layers). The parser
        // refuses a value it cannot place; the declaration then stands
        // as the initial `50% 50%`, which is what a refused declaration
        // does everywhere else in this switch.
        BackgroundComponent x{50.0f, true, false}, y{50.0f, true, false};
        if (val == "inherit") {
            if (m_inherit_parent) {
                style.object_position_x = m_inherit_parent->object_position_x;
                style.object_position_y = m_inherit_parent->object_position_y;
            }
        } else if (val != "initial" && val != "unset" && !is_revert_value(val) &&
                   parse_background_position(val, x, y)) {
            style.object_position_x = x;
            style.object_position_y = y;
        } else if (val == "initial" || val == "unset") {
            style.object_position_x = BackgroundComponent{50.0f, true, false};
            style.object_position_y = BackgroundComponent{50.0f, true, false};
        }
    } else if (prop == "border-collapse") {
        style.border_collapse = (val == "collapse") ? BorderCollapse::Collapse : BorderCollapse::Separate;
    } else if (prop == "quotes") {
        // CSS Generated Content 3 §2.4 (Phase 1751): `auto` (the initial
        // value), `none`, or an even list of strings -- one opening and one
        // closing string per quote depth. `inherit` and `unset` keep the
        // inherited copy already in `style`, as the other inherited
        // keywords here do; `initial` resets to `auto`. A value that is
        // not pairs of strings is no declaration and keeps what stood.
        if (val_lower == "inherit" || val_lower == "unset") {
        } else if (val_lower == "initial" || val_lower == "auto") {
            style.quotes = {{"\u201C", "\u201D"}, {"\u2018", "\u2019"}};
            style.quotes_none = false;
        } else if (val_lower == "none") {
            style.quotes.clear();
            style.quotes_none = true;
        } else {
            std::vector<std::pair<std::string, std::string>> pairs;
            std::size_t pos = 0;
            bool ok = true;
            const auto skip_space = [&]() {
                while (pos < val.size() && std::isspace(static_cast<unsigned char>(val[pos]))) ++pos;
            };
            while (ok) {
                skip_space();
                if (pos >= val.size()) break;
                std::string opening_text, closing_text;
                if (!css_decode_string_at(val, pos, opening_text)) { ok = false; break; }
                skip_space();
                if (!css_decode_string_at(val, pos, closing_text)) { ok = false; break; }
                pairs.emplace_back(std::move(opening_text), std::move(closing_text));
            }
            if (ok && !pairs.empty()) {
                style.quotes = std::move(pairs);
                style.quotes_none = false;
            }
        }
    } else if (prop == "border-spacing") {
        std::stringstream ss(val);
        std::string first, second;
        if (ss >> first) {
            style.border_spacing_x = parse_length(first, 0.0f);
            style.border_spacing_y = style.border_spacing_x;
            if (ss >> second) style.border_spacing_y = parse_length(second, 0.0f);
        }
    } else if (prop == "clear") {
        if (val == "left") style.clear_type = ClearType::Left;
        else if (val == "right") style.clear_type = ClearType::Right;
        else if (val == "both") style.clear_type = ClearType::Both;
        else style.clear_type = ClearType::None;
    } else if (prop == "flex-direction") {
        if (val == "row") style.flex_direction = FlexDirection::Row;
        else if (val == "column") style.flex_direction = FlexDirection::Column;
        else if (val == "row-reverse") style.flex_direction = FlexDirection::RowReverse;
        else if (val == "column-reverse") style.flex_direction = FlexDirection::ColumnReverse;
    } else if (prop == "flex-wrap") {
        if (val == "wrap") style.flex_wrap = FlexWrap::Wrap;
        else if (val == "wrap-reverse") style.flex_wrap = FlexWrap::WrapReverse;
        else if (val == "nowrap") style.flex_wrap = FlexWrap::NoWrap;
    } else if (prop == "justify-content" || prop == "-webkit-justify-content" ||
               prop == "align-items" || prop == "-webkit-align-items" ||
               prop == "align-content" || prop == "-webkit-align-content" ||
               prop == "align-self" || prop == "-webkit-align-self" ||
               prop == "justify-items" || prop == "justify-self" ||
               prop == "place-items" || prop == "place-self" || prop == "place-content") {
        auto strip_overflow_pos = [](std::string s) {
            if (s.rfind("safe ", 0) == 0) s = s.substr(5);
            else if (s.rfind("unsafe ", 0) == 0) s = s.substr(7);
            while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(s.begin());
            return s;
        };
        auto parse_jc = [](const std::string& t, JustifyContent& out) {
            if (t == "normal") { out = JustifyContent::Normal; return true; }
            if (t == "flex-start" || t == "start" || t == "left") {
                out = JustifyContent::FlexStart; return true;
            }
            if (t == "flex-end" || t == "end" || t == "right") {
                out = JustifyContent::FlexEnd; return true;
            }
            if (t == "center") { out = JustifyContent::Center; return true; }
            if (t == "space-between") { out = JustifyContent::SpaceBetween; return true; }
            if (t == "space-around") { out = JustifyContent::SpaceAround; return true; }
            if (t == "space-evenly") { out = JustifyContent::SpaceEvenly; return true; }
            return false;
        };
        auto parse_ac = [](const std::string& t, AlignContent& out) {
            if (t == "stretch" || t == "normal") { out = AlignContent::Stretch; return true; }
            if (t == "flex-start" || t == "start" || t == "left") { out = AlignContent::FlexStart; return true; }
            if (t == "flex-end" || t == "end" || t == "right") { out = AlignContent::FlexEnd; return true; }
            if (t == "center") { out = AlignContent::Center; return true; }
            if (t == "space-between") { out = AlignContent::SpaceBetween; return true; }
            if (t == "space-around") { out = AlignContent::SpaceAround; return true; }
            if (t == "space-evenly") { out = AlignContent::SpaceEvenly; return true; }
            return false;
        };
        auto parse_ai = [](const std::string& t, AlignItems& out) {
            if (t == "stretch" || t == "normal") { out = AlignItems::Stretch; return true; }
            if (t == "flex-start" || t == "start" || t == "self-start" || t == "left") {
                out = AlignItems::FlexStart; return true;
            }
            if (t == "flex-end" || t == "end" || t == "self-end" || t == "right") {
                out = AlignItems::FlexEnd; return true;
            }
            if (t == "center") { out = AlignItems::Center; return true; }
            return false;
        };
        auto parse_as = [](const std::string& t, AlignSelf& out) {
            if (t == "auto") { out = AlignSelf::Auto; return true; }
            if (t == "stretch" || t == "normal") { out = AlignSelf::Stretch; return true; }
            if (t == "flex-start" || t == "start" || t == "self-start" || t == "left") {
                out = AlignSelf::FlexStart; return true;
            }
            if (t == "flex-end" || t == "end" || t == "self-end" || t == "right") {
                out = AlignSelf::FlexEnd; return true;
            }
            if (t == "center") { out = AlignSelf::Center; return true; }
            return false;
        };

        if (prop == "justify-content" || prop == "-webkit-justify-content") {
            parse_jc(strip_overflow_pos(val), style.justify_content);
        } else if (prop == "align-items" || prop == "-webkit-align-items") {
            parse_ai(strip_overflow_pos(val), style.align_items);
        } else if (prop == "align-content" || prop == "-webkit-align-content") {
            parse_ac(strip_overflow_pos(val), style.align_content);
        } else if (prop == "align-self" || prop == "-webkit-align-self") {
            // `baseline` is kept as a flag: layout places the item as before (Phase 1546).
            const std::string as_val = strip_overflow_pos(val);
            if (as_val == "baseline" || as_val == "first baseline") {
                style.align_self_baseline = true;
            } else if (parse_as(as_val, style.align_self)) {
                style.align_self_baseline = false;
            }
        } else if (prop == "justify-items") {
            parse_ai(strip_overflow_pos(val), style.justify_items);
        } else if (prop == "justify-self") {
            parse_as(strip_overflow_pos(val), style.justify_self);
        } else if (prop == "place-items") {
            std::stringstream ss(val);
            std::string first, second;
            if (ss >> first) {
                if (first == "safe" || first == "unsafe") ss >> first;
                parse_ai(first, style.align_items);
                if (ss >> second) {
                    if (second == "safe" || second == "unsafe") ss >> second;
                    parse_ai(second, style.justify_items);
                } else {
                    style.justify_items = style.align_items;
                }
            }
        } else if (prop == "place-self") {
            std::stringstream ss(val);
            std::string first, second;
            if (ss >> first) {
                if (first == "safe" || first == "unsafe") ss >> first;
                parse_as(first, style.align_self);
                if (ss >> second) {
                    if (second == "safe" || second == "unsafe") ss >> second;
                    parse_as(second, style.justify_self);
                } else {
                    style.justify_self = style.align_self;
                }
            }
        } else if (prop == "place-content") {
            std::stringstream ss(val);
            std::string first, second;
            if (ss >> first) {
                if (first == "safe" || first == "unsafe") ss >> first;
                parse_ac(first, style.align_content);
                if (ss >> second) {
                    if (second == "safe" || second == "unsafe") ss >> second;
                    parse_jc(second, style.justify_content);
                } else if (!parse_jc(first, style.justify_content)) {
                    style.justify_content = JustifyContent::Normal;
                }
            }
        }
    } else if (prop == "column-count") {
        // CSS Multi-column 1 §6. `auto` leaves the count to the width, which the
        // engine does not do.
        if (val == "auto") {
            style.column_count = 0;
        } else {
            // A math function is a count too, and a count is at least one
            // column: Chromium 158 reads `column-count: calc(0)` as one column
            // and `calc(1.5)` as two.
            double number = 0;
            char* end = nullptr;
            const long n = std::strtol(val.c_str(), &end, 10);
            if (litebird::calc_integer_round(val, number)) {
                style.column_count = static_cast<int>(std::max(number, 1.0));
            } else if (end && *end == '\0' && n > 0) {
                style.column_count = static_cast<int>(n);
            }
        }
    } else if (prop == "columns") {
        // CSS Multi-column 1 §7: `<count> || <width>`, in either order, either
        // omissible. It is a shorthand, so what it does not name is reset to
        // `auto` -- `column-count:2; columns:20px` is one column wide, not two
        // (Phase 1070; the landing session's `cols reset auto` and
        // `cols width only`). A value that is neither is a dropped
        // declaration and changes nothing.
        std::string token;
        int count = 0;
        float width = 0.0f;
        bool counted = false, measured = false, bad = false, all_auto = false;
        auto take = [&]() {
            if (token.empty()) return;
            if (token == "auto") {
                // `columns: auto` is both halves at once, and the shorthand
                // resets what it does not name: `column-count:2; columns:auto`
                // is an ordinary block again (the landing session's
                // `cols reset auto`).
                if (!counted && !measured && !all_auto) all_auto = true;
                else bad = true;
                token.clear();
                return;
            }
            char* end = nullptr;
            const long n = std::strtol(token.c_str(), &end, 10);
            if (end && *end == '\0') {
                if (n > 0 && !counted) { count = static_cast<int>(n); counted = true; }
                else bad = true;
            } else if (!measured && token.size() > 2 &&
                       (token.compare(token.size() - 2, 2, "px") == 0)) {
                // Only px: a length the engine can resolve without a font or a
                // containing block. `strtof` stops at the unit, so the number
                // is the prefix before it.
                std::string number = token.substr(0, token.size() - 2);
                char* num_end = nullptr;
                width = std::strtof(number.c_str(), &num_end);
                if (num_end && *num_end == '\0' && width > 0.0f) measured = true;
                else width = 0.0f;
            }
            token.clear();
        };
        for (char c : val) {
            if (c == ' ' || c == '\t') take(); else token.push_back(c);
        }
        take();
        if (!bad && (counted || measured || all_auto)) {
            style.column_count = counted ? count : 0;
            style.column_width = measured ? width : 0.0f;
        }
    } else if (prop == "column-width") {
        // A width alone makes a multicol container just as a count does: the
        // browser uses it to choose the count, and the container is one either
        // way (`cols width only`).
        if (val == "auto") {
            style.column_width = 0.0f;
        } else {
            std::string number = val;
            if (number.size() > 2 && number.compare(number.size() - 2, 2, "px") == 0) {
                number.resize(number.size() - 2);
                char* end = nullptr;
                const float w = std::strtof(number.c_str(), &end);
                if (end && *end == '\0' && w > 0.0f) style.column_width = w;
            }
        }
    } else if (prop == "grid-template-columns") {
        parse_grid_template(val, style.grid_template_columns, style.grid_col_track_defs,
                            style.grid_auto_fit_columns, style.grid_auto_fit_def);
    } else if (prop == "grid-auto-rows") {
        // An invalid list is a dropped declaration, as in the grammar: the
        // value it had stays. `initial` and `unset` restore `auto`.
        std::string_view trimmed = css_trim_view(val);
        if (trimmed == "initial" || trimmed == "unset") {
            style.grid_auto_rows.clear();
        } else {
            std::vector<ComputedStyle::GridAutoRowDef> rows;
            if (parse_grid_auto_rows(trimmed, rows)) style.grid_auto_rows = std::move(rows);
        }
    } else if (prop == "grid-auto-flow") {
        // CSS Grid §7.7: `row`, `column` or `dense`, and the two together. An
        // invalid value is a dropped declaration and keeps the one it had;
        // `initial` and `unset` restore `row`.
        std::string_view trimmed = css_trim_view(val);
        if (trimmed == "initial" || trimmed == "unset") {
            style.grid_auto_flow = 0;
        } else {
            std::string canonical;
            if (grid_auto_flow(trimmed, canonical)) {
                uint8_t bits = 0;
                if (canonical.find("column") != std::string::npos) bits |= ComputedStyle::kGridFlowColumn;
                if (canonical.find("dense") != std::string::npos) bits |= ComputedStyle::kGridFlowDense;
                style.grid_auto_flow = bits;
            }
        }
    } else if (prop == "grid-auto-columns") {
        // The columns' counterpart. An invalid list is a dropped declaration, as
        // in the grammar: the value it had stays. `initial` and `unset` restore
        // `auto`. Phase 783.
        std::string_view trimmed = css_trim_view(val);
        if (trimmed == "initial" || trimmed == "unset") {
            style.grid_auto_columns.clear();
        } else {
            std::vector<ComputedStyle::GridAutoRowDef> cols;
            if (parse_grid_auto_rows(trimmed, cols)) style.grid_auto_columns = std::move(cols);
        }
    } else if (prop == "grid-template-rows") {
        bool dummy_af = false;
        ComputedStyle::GridTrackDef dummy_def;
        parse_grid_template(val, style.grid_template_rows, style.grid_row_track_defs,
                            dummy_af, dummy_def);
    } else if (prop == "grid-gap" || prop == "gap") {
        std::stringstream ss(val);
        std::string part1, part2;
        ss >> part1;
        if (ss >> part2) {
            style.grid_row_gap = std::max(0.0f, parse_length(part1, 0.0f));
            style.grid_column_gap = std::max(0.0f, parse_length(part2, 0.0f));
            style.gap = style.grid_row_gap;
            style.grid_row_gap_percent = gap_percent_of(part1);
            style.grid_column_gap_percent = gap_percent_of(part2);
            style.gap_percent = style.grid_row_gap_percent;
        } else {
            style.gap = style.grid_column_gap = style.grid_row_gap = std::max(0.0f, parse_length(val, 0.0f));
            style.gap_percent = style.grid_column_gap_percent =
                style.grid_row_gap_percent = gap_percent_of(val);
        }
    } else if (prop == "column-gap" || prop == "grid-column-gap") {
        style.grid_column_gap = std::max(0.0f, parse_length(val, 0.0f));   // Snipe: no gap is negative
        style.grid_column_gap_percent = gap_percent_of(val);
    } else if (prop == "row-gap" || prop == "grid-row-gap") {
        style.grid_row_gap = std::max(0.0f, parse_length(val, 0.0f));   // Snipe: no gap is negative
        style.grid_row_gap_percent = gap_percent_of(val);
    } else if (prop == "order") {
        try { style.flex_order = std::stoi(val); } catch (...) {}
    } else if (prop == "flex-grow") {
        try { style.flex_grow = std::stof(val); } catch (...) {}
    } else if (prop == "flex-shrink") {
        try { style.flex_shrink = std::stof(val); } catch (...) {}
    } else if (prop == "flex-basis") {
        style.flex_basis = parse_length(val, -1.0f);
    } else if (prop == "flex") {
        std::stringstream ss(val);
        std::string p1, p2, p3;
        if (ss >> p1) {
            try { style.flex_grow = std::stof(p1); } catch (...) {}
            if (ss >> p2) {
                try { style.flex_shrink = std::stof(p2); } catch (...) {}
                if (ss >> p3) {
                    style.flex_basis = parse_length(p3, -1.0f);
                }
            }
        }
    } else if (prop == "color-scheme") {
        if (val_lower == "dark" || val_lower == "only dark") {
            style.dark_color_scheme = true;
        } else if (val_lower != "inherit") {
            style.dark_color_scheme = false;
        }
    } else if (prop == "color") {
        if (val_lower == "initial") {
            style.color = Color::black();
        } else if (val_lower != "inherit" && val_lower != "currentcolor" && val_lower != "unset") {
            Color parsed;
            if (Color::try_parse(val, parsed, style.color, style.dark_color_scheme)) {
                style.color = parsed;
            }
        }
    } else if (prop == "background" && val_lower == "inherit") {
        // The whole shorthand inherits: each group the shorthand sets takes the
        // parent's value (CSS Cascade 4 §7.3). The colour is the parent's
        // resolved colour: a parent colour that depends on `currentcolor` is
        // resolved in the parent here, a gap no reftest measures.
        if (background_inherit_parent()) {
            const ComputedStyle& parent = *background_inherit_parent();
            style.background_color = parent.background_color;
            style.has_background_image = parent.has_background_image;
            style.background_layers = parent.background_layers;
            style.background_image_layers = parent.background_image_layers;
            style.background_repeat_layers = parent.background_repeat_layers;
            style.background_repeat_axes_layers = parent.background_repeat_axes_layers;
            style.background_attachment_layers = parent.background_attachment_layers;
            style.background_position_x_layers = parent.background_position_x_layers;
            style.background_position_y_layers = parent.background_position_y_layers;
            style.background_size_layers = parent.background_size_layers;
            style.background_origin_layers = parent.background_origin_layers;
            style.background_clip_layers = parent.background_clip_layers;
        }
    } else if (prop == "background-color" || prop == "background") {
        // The `background` shorthand never reaches here as one value: the
        // shorthand expander above has already split it into these longhands.
        //
        // The CSS-wide keywords, which this branch had no answer for at all:
        // `initial`, `unset` and `revert` all fell into the colour parser,
        // which refused them, so an earlier `background-color` in the same
        // block survived an `all` written after it. `background-color` does
        // not inherit, so all three are `transparent` and `inherit` keeps the
        // copy from the parent, which is already in `style` (finding 893, the
        // landing session's third point -- it is not a `revert` fault:
        // `all: initial` was painting the same rectangle).
        if (val_lower == "initial" || val_lower == "unset" || is_revert_value(val_lower)) {
            style.background_color = Color(0, 0, 0, 0);
        } else if (val_lower == "inherit") {
            // Nothing to do: the inherited copy is already in `style`. An
            // explicit copy of the resolved colour is wrong here: a parent's
            // `currentcolor` is inherited as the keyword, and resolves in the child.
        } else {
            Color parsed;
            if (Color::try_parse(val, parsed, style.color, style.dark_color_scheme)) {
                style.background_color = parsed;
            }
        }
    } else if (prop == "background-image") {
        // One layer per comma-separated image (CSS Backgrounds 3 §3.3): each
        // piece is `none` (an empty layer), a `url()` bitmap, or one of the
        // three gradient forms. The list's first entry paints topmost. A piece
        // the grammar refuses makes the whole declaration invalid — accepted-
        // but-ignored layers are the failure finding 787 names — and the count
        // tells background-clip and background-origin which list entry each
        // layer repeats to.
        if (val_lower == "initial" || val_lower == "unset" || val_lower == "none") {
            style.has_background_image = false;
            style.background_layers.assign(1, BackgroundImageLayer{});
            style.background_image_layers = 1;
        } else if (val_lower == "inherit") {
            if (background_inherit_parent()) {
                style.has_background_image = background_inherit_parent()->has_background_image;
                style.background_layers = background_inherit_parent()->background_layers;
                style.background_image_layers = background_inherit_parent()->background_image_layers;
            }
        } else {
            // The pieces split from the value as written: a data URI's base64
            // payload is case-sensitive, so lowercasing the whole piece would
            // corrupt it (the keywords are matched on a lowered copy).
            bool ok = true;
            std::vector<BackgroundImageLayer> layers;
            for (const std::string& piece_raw : split_top_level_commas(css_trim_view(val))) {
                std::string lower(piece_raw);
                for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                BackgroundImageLayer layer;
                if (lower == "none") {
                    // An empty layer paints nothing; it still counts.
                } else if (lower.rfind("url(", 0) == 0 && lower.back() == ')') {
                    // A url() bitmap: resolved against the document and decoded
                    // at layout time (Phase 662); the painter tiles it.
                    layer.url = parse_css_url_value(piece_raw);
                    if (layer.url.empty()) ok = false;
                } else {
                    LinearGradient linear;
                    RadialGradient radial;
                    ConicGradient conic;
                    if (parse_linear_gradient(piece_raw, style.color, style.dark_color_scheme, linear)) {
                        layer.linear = std::move(linear);
                    } else if (parse_radial_gradient(piece_raw, style.color, style.dark_color_scheme, radial)) {
                        layer.radial = std::move(radial);
                    } else if (parse_conic_gradient(piece_raw, style.color, style.dark_color_scheme, conic)) {
                        layer.conic = std::move(conic);
                    } else {
                        ok = false;
                    }
                }
                if (!ok) break;
                layers.push_back(std::move(layer));
            }
            if (ok) {
                style.background_layers = std::move(layers);
                style.background_image_layers = style.background_layers.size();
                style.has_background_image = false;
                for (const BackgroundImageLayer& layer : style.background_layers) {
                    if (!layer.empty()) style.has_background_image = true;
                }
            } else {
                style.has_background_image = false;
                style.background_layers.clear();
                style.background_image_layers = 1;
            }
        }
    } else if (prop == "background-repeat") {
        // One entry per layer (Phase 826); the list repeats across the layer
        // count, and an entry the grammar refuses drops the whole declaration.
        if (val_lower == "initial" || val_lower == "unset") {
            style.background_repeat_layers.assign(1, BackgroundRepeat::Repeat);
            style.background_repeat_axes_layers.assign(1, BackgroundRepeatAxes{});
        } else if (val_lower == "inherit") {
            if (background_inherit_parent()) {
                style.background_repeat_layers = background_inherit_parent()->background_repeat_layers;
                style.background_repeat_axes_layers = background_inherit_parent()->background_repeat_axes_layers;
            }
        } else {
            bool valid = true;
            std::vector<BackgroundRepeat> layers;
            std::vector<BackgroundRepeatAxes> axes_layers;
            for (const auto& item : split_top_level_commas(val_lower)) {
                BackgroundRepeat repeat;
                BackgroundRepeatAxes axes{};
                // `space` and `round` have no single-axis spelling in the older
                // enum, so the pair is what is stored and the fold is a view
                // of it: parse the pair, then derive the collapse from it.
                if (!parse_background_repeat_axes(item, axes)) { valid = false; break; }
                repeat = collapse_repeat(axes);
                layers.push_back(repeat);
                axes_layers.push_back(axes);
            }
            // The two lists are matched up entry by entry and the shorter one
            // is cycled (CSS Backgrounds 3 §3.4), so a list is never a reason
            // to refuse the declaration and the stored list is kept whole: the
            // list of images may still be on its way. Trimming it here would
            // read the declarations out of order; CSSOM trims when the value is
            // read back, not when it is set (Chromium 158, by the landing
            // session on 8 December 2026).
            if (valid && !layers.empty()) {
                style.background_repeat_layers = std::move(layers);
                style.background_repeat_axes_layers = std::move(axes_layers);
            }
        }
    } else if (prop == "background-attachment") {
        // One entry per layer (Phase 832); the list repeats across the layer
        // count, and an entry the grammar refuses drops the whole declaration.
        if (val_lower == "initial" || val_lower == "unset") {
            style.background_attachment_layers.assign(1, BackgroundAttachment::Scroll);
        } else if (val_lower == "inherit") {
            if (background_inherit_parent()) style.background_attachment_layers = background_inherit_parent()->background_attachment_layers;
        } else {
            bool valid = true;
            std::vector<BackgroundAttachment> layers;
            for (const auto& item : split_top_level_commas(val_lower)) {
                if (item == "scroll") layers.push_back(BackgroundAttachment::Scroll);
                else if (item == "fixed") layers.push_back(BackgroundAttachment::Fixed);
                else if (item == "local") layers.push_back(BackgroundAttachment::Local);
                else { valid = false; break; }
            }
            if (valid && !layers.empty()) style.background_attachment_layers = std::move(layers);
        }
    } else if (prop == "background-origin") {
        // The same list grammar as background-clip. `inherit` takes the parent's
        // list, one entry per layer (CSS Cascade 4 §7.3), as text-decoration does.
        if (val_lower == "initial" || val_lower == "unset") {
            style.background_origin_layers = {BackgroundOrigin::PaddingBox};
        } else if (val_lower == "inherit") {
            if (auto* src = background_inherit_parent()) style.background_origin_layers = src->background_origin_layers;
        } else {
            std::vector<BackgroundOrigin> layers;
            bool valid = true;
            for (const auto& item : split_top_level_commas(val_lower)) {
                if (item == "border-box") layers.push_back(BackgroundOrigin::BorderBox);
                else if (item == "padding-box") layers.push_back(BackgroundOrigin::PaddingBox);
                else if (item == "content-box") layers.push_back(BackgroundOrigin::ContentBox);
                else { valid = false; break; }
            }
            if (valid && !layers.empty()) style.background_origin_layers = std::move(layers);
        }
    } else if (prop == "background-clip") {
        // A list is one entry per layer; any entry it cannot read drops the whole
        // declaration, as an invalid value does. `inherit` takes the parent's list.
        if (val_lower == "initial" || val_lower == "unset") {
            style.background_clip_layers = {BackgroundClip::BorderBox};
        } else if (val_lower == "inherit") {
            if (auto* src = background_inherit_parent()) style.background_clip_layers = src->background_clip_layers;
        } else {
            std::vector<BackgroundClip> layers;
            bool valid = true;
            for (const auto& item : split_top_level_commas(val_lower)) {
                const std::string& word = item;
                if (word == "border-box") layers.push_back(BackgroundClip::BorderBox);
                else if (word == "padding-box") layers.push_back(BackgroundClip::PaddingBox);
                else if (word == "content-box") layers.push_back(BackgroundClip::ContentBox);
                else if (word == "text") layers.push_back(BackgroundClip::Text);
                else { valid = false; break; }
            }
            if (valid && !layers.empty()) style.background_clip_layers = std::move(layers);
        }
    } else if (prop == "background-position") {
        // One x/y pair per layer (Phase 826); the lists repeat across the
        // layer count, and an entry the grammar refuses drops the whole
        // declaration.
        if (val_lower == "initial" || val_lower == "unset") {
            style.background_position_x_layers.assign(1, BackgroundComponent{0.0f, true, false});
            style.background_position_y_layers.assign(1, BackgroundComponent{0.0f, true, false});
        } else if (val_lower == "inherit") {
            if (background_inherit_parent()) {
                style.background_position_x_layers = background_inherit_parent()->background_position_x_layers;
                style.background_position_y_layers = background_inherit_parent()->background_position_y_layers;
            }
        } else {
            bool valid = true;
            std::vector<BackgroundComponent> xs, ys;
            for (const auto& item : split_top_level_commas(val_lower)) {
                BackgroundComponent x{}, y{};
                if (parse_background_position(item, x, y)) {
                    xs.push_back(x);
                    ys.push_back(y);
                } else {
                    valid = false;
                    break;
                }
            }
            if (valid && !xs.empty()) {
                style.background_position_x_layers = std::move(xs);
                style.background_position_y_layers = std::move(ys);
            }
        }
    } else if (prop == "background-size") {
        // One entry per layer, as the position above.
        if (val_lower == "initial" || val_lower == "unset") {
            style.background_size_layers.assign(1, BackgroundSizeLayer{});
        } else if (val_lower == "inherit") {
            if (background_inherit_parent()) style.background_size_layers = background_inherit_parent()->background_size_layers;
        } else {
            bool valid = true;
            std::vector<BackgroundSizeLayer> layers;
            for (const auto& item : split_top_level_commas(val_lower)) {
                BackgroundSizeLayer entry;
                if (parse_background_size(item, entry.mode, entry.w, entry.h)) {
                    layers.push_back(entry);
                } else {
                    valid = false;
                    break;
                }
            }
            if (valid && !layers.empty()) style.background_size_layers = std::move(layers);
        }
    } else if (prop == "width" || prop == "height" || prop == "min-width" ||
               prop == "max-width" || prop == "min-height" || prop == "max-height") {
        // A percentage is recorded as a percentage and left "auto" in pixels;
        // layout resolves it against the containing block. A `calc()` that
        // kept its percentage records both halves and layout adds them.
        float* pixels = &style.width;
        float* percent = &style.width_percent;
        float* calc_static = &style.calc_parts.width;
        if (prop == "height") { pixels = &style.height; percent = &style.height_percent; calc_static = &style.calc_parts.height; }
        else if (prop == "min-width") { pixels = &style.min_width; percent = &style.min_width_percent; calc_static = &style.calc_parts.min_width; }
        else if (prop == "max-width") { pixels = &style.max_width; percent = &style.max_width_percent; calc_static = &style.calc_parts.max_width; }
        else if (prop == "min-height") { pixels = &style.min_height; percent = &style.min_height_percent; calc_static = &style.calc_parts.min_height; }
        else if (prop == "max-height") { pixels = &style.max_height; percent = &style.max_height_percent; calc_static = &style.calc_parts.max_height; }
        if (deferred) {
            *pixels = -1.0f;
            *percent = deferred_percent;
            *calc_static = deferred_pixels;
            if (!deferred_expr.empty()) {
                // A `min()`/`max()`/`clamp()` of a percentage and a length:
                // the comparison is layout's, so the expression is kept whole
                // and no share is carried (CSS Values 4 §10.1). A width keeps
                // the viewport answer the cascade just computed as a fallback
                // for the intrinsic sizing that reads the style before layout;
                // `resolve_percentages` overwrites it with the block's answer.
                *percent = kNoPercent;
                if (deferred_keeps_viewport) *pixels = parse_length(val, -1.0f);
                style.calc_parts.set_deferred(deferred_slot(prop), std::move(deferred_expr));
            }
        } else {
            const bool pct = is_percentage_value(val);
            // Snipe: -1 is this stage's `auto`, and a `calc()` that makes a
            // negative width is not that: the browser lays the box out at the
            // zero it clamps to (`width: calc(1px - 3px)` was 800px wide here
            // and 0px wide in Chromium 158). The value is read against a
            // sentinel that no calculation makes, so `calc(-1 * 1px)` is not
            // mistaken for the keyword.
            constexpr float kAutoSentinel = -1.0e9f;
            const float probed = parse_length(val, kAutoSentinel);
            const float length = probed == kAutoSentinel ? -1.0f : std::max(0.0f, probed);
            if (pct) {
                *percent = non_negative_share(parse_length(val, 0.0f));
                *pixels = -1.0f;
            } else {
                *pixels = length;
                *percent = kNoPercent;
            }
        }
        // `width: fit-content` is a width the cascade cannot compute on its own;
        // record the keyword (CSS Sizing 3 §5.1) and let layout measure it.
        if (prop == "width" && val == "fit-content") style.width_fit_content = true;
        if (prop == "height" && val == "fit-content") style.height_fit_content = true;
        // A later declaration of the same property replaces the keyword, as
        // it replaces a length (CSS Cascading 4 §3): `max-width: 100px;
        // max-width: min-content` must not leave both in force.
        if (prop == "width") style.width_keyword = SizeKeyword::None;
        else if (prop == "height") style.height_keyword = SizeKeyword::None;
        else if (prop == "min-width") style.min_width_keyword = SizeKeyword::None;
        else if (prop == "max-width") style.max_width_keyword = SizeKeyword::None;
        // `min-content` and `max-content` are the same kind of size — the
        // cascade records the keyword, layout measures it (§5.1). Measured on
        // the probe page of this phase: a block with `width: min-content` is
        // as wide as its widest word (48.17 for "one two"), `width:
        // max-content` one line, `max-width: min-content` caps an 800px block
        // at the widest word, and `min-width: max-content` raises a 20px box
        // to its content's one line. The keyword replaces a length that an
        // earlier declaration of the property wrote, and on `width` and
        // `height` it answers its used size through the computed style, on
        // `min-width` and `max-width` the keyword itself.
        if (val == "min-content" || val == "max-content") {
            const SizeKeyword keyword = val == "min-content" ? SizeKeyword::MinContent
                                                             : SizeKeyword::MaxContent;
            if (prop == "width") {
                style.width_keyword = keyword;
                style.width = -1.0f;
                style.width_percent = kNoPercent;
                style.width_fit_content = false;
            } else if (prop == "height") {
                style.height_keyword = keyword;
                style.height = -1.0f;
                style.height_percent = kNoPercent;
                style.height_fit_content = false;
            } else if (prop == "min-width") {
                style.min_width_keyword = keyword;
                style.min_width = -1.0f;
                style.min_width_percent = kNoPercent;
            } else if (prop == "max-width") {
                style.max_width_keyword = keyword;
                style.max_width = -1.0f;
                style.max_width_percent = kNoPercent;
            }
        }
    } else if (prop == "box-sizing") {
        if (val == "border-box") style.box_sizing = BoxSizing::BorderBox;
        else if (val == "content-box") style.box_sizing = BoxSizing::ContentBox;
    } else if (prop == "aspect-ratio") {
        // CSS Sizing 4 §5.1: `auto || <ratio>`, either side, with a number
        // that may be a math function. Anything that does not parse leaves
        // the fields as they are — a declaration the grammar already refused
        // never reaches here, and one whose `var()` failed to resolve has no
        // ratio to give layout, which then keeps the behaviour it had before
        // the property was read at all (row 155).
        const std::string compact = [&] {
            std::string out;
            for (char ch : val) {
                if (!std::isspace(static_cast<unsigned char>(ch))) out.push_back(ch);
            }
            return out;
        }();
        if (compact == "initial" || compact == "unset" || compact == "revert" ||
            compact == "revert-layer") {
            style.aspect_ratio_num = 0.0f;
            style.aspect_ratio_den = 1.0f;
            style.aspect_ratio_set = false;
            style.aspect_ratio_auto = true;
        } else {
            std::string body = compact;
            bool saw_auto = false;
            auto take_auto = [&]() {
                const std::size_t at = body.find("auto");
                if (at == std::string::npos) return;
                body.erase(at, 4);
                saw_auto = true;
            };
            take_auto();
            take_auto();
            auto reset = [&] {
                style.aspect_ratio_num = 0.0f;
                style.aspect_ratio_den = 1.0f;
                style.aspect_ratio_set = false;
                style.aspect_ratio_auto = true;
            };
            if (body.empty()) {
                // `auto` is the initial value: no preferred ratio, whatever
                // an earlier declaration in the cascade set.
                if (saw_auto) reset();
            } else {
                // The first `/` outside any brackets: `calc(4/2)` is one
                // number, not a ratio of two halves that do not parse.
                std::size_t slash = std::string::npos;
                int depth = 0;
                for (std::size_t i = 0; i < body.size(); ++i) {
                    if (body[i] == '(') ++depth;
                    else if (body[i] == ')') --depth;
                    else if (body[i] == '/' && depth == 0) { slash = i; break; }
                }
                double num = 0.0;
                double den = 1.0;
                const std::string num_text = body.substr(0, slash);
                const std::string den_text =
                    slash == std::string::npos ? std::string() : body.substr(slash + 1);
                CalcContext ctx;
                const bool num_ok = calc_eval_number(num_text, ctx, num) && num >= 0.0;
                const bool den_ok = den_text.empty() || calc_eval_number(den_text, ctx, den);
                // A single number is a ratio over 1 (CSS Values 4 §2.1); an
                // `auto` may sit on either side of it.
                const bool one_number = slash == std::string::npos;
                if (num_ok && den_ok && den > 0.0 && (one_number || den_text.size() > 0)) {
                    style.aspect_ratio_num = static_cast<float>(num);
                    style.aspect_ratio_den = static_cast<float>(den);
                    style.aspect_ratio_set = true;
                    style.aspect_ratio_auto = saw_auto;
                }
            }
        }
    } else if (prop == "position") {
        if (val == "static") style.position = Position::Static;
        else if (val == "relative") style.position = Position::Relative;
        else if (val == "absolute") style.position = Position::Absolute;
        else if (val == "fixed") style.position = Position::Fixed;
        else if (val == "sticky") style.position = Position::Sticky;
    } else if (prop == "top" || prop == "right" || prop == "bottom" || prop == "left" ||
               prop == "inset-block-start" || prop == "inset-block-end" ||
               prop == "inset-inline-start" || prop == "inset-inline-end") {
        // A logical inset is a spelling of the physical side it names (CSS
        // Logical 1 §4): both spellings write the same fields here, in
        // cascade order, so whichever was written later wins and layout
        // reads one value either way. The side depends on the writing mode
        // and direction the element ends up with — `resolve_style` settles
        // both before the block is applied (finding 917).
        std::string side = prop;
        if (prop.starts_with("inset-")) {
            side = logical_physical_side(prop, style.writing_mode,
                                         style.direction == Direction::Rtl);
            if (side.empty()) return;
        }
        auto inset = [&](float& px, float& percent, bool& set, float& calc_static) {
            set = val != "auto";
            if (deferred) {
                // `top: calc(10% + 4px)`: the 4px is known here, the tenth is
                // of a containing block this does not have, and
                // `used_insets` adds the two where the box is placed.
                px = 0.0f;
                percent = deferred_percent;
                calc_static = deferred_pixels;
                if (!deferred_expr.empty()) {
                    // The comparison is layout's, so the expression is kept
                    // whole. `used_insets` adds `inset_percent` straight into
                    // the answer and has no `kNoPercent` case, so the share is
                    // zero here and the whole answer is the length part.
                    percent = 0.0f;
                    style.calc_parts.set_deferred(deferred_slot(side), deferred_expr);
                }
                return;
            }
            const float number = parse_length(val, 0.0f);
            const bool pct = is_percentage_value(val);
            px = pct ? 0.0f : number;
            percent = pct ? number : 0.0f;
        };
        if (side == "top") inset(style.top, style.inset_percent.top, style.has_top, style.calc_parts.inset.top);
        else if (side == "right") inset(style.right, style.inset_percent.right, style.has_right, style.calc_parts.inset.right);
        else if (side == "bottom") inset(style.bottom, style.inset_percent.bottom, style.has_bottom, style.calc_parts.inset.bottom);
        else inset(style.left, style.inset_percent.left, style.has_left, style.calc_parts.inset.left);
    } else if (prop == "z-index") {
        // CSS Values 4 §10.1: a math function stands where an `<integer>` may,
        // so `z-index: calc(1.5)` is a stack at 2 and `calc(2147483648)` is the
        // ceiling an `int` holds — Chromium 158 rounds half up and clamps. A
        // value that does not resolve (a `var()` still to substitute) leaves
        // the declaration as the integer parser found it: nothing.
        double number = 0;
        if (litebird::calc_integer_round(val, number)) {
            style.z_index = static_cast<int>(std::min(std::max(number, -2147483648.0), 2147483647.0));
            style.has_z_index = true;
        } else {
            try {
                style.z_index = std::stoi(val);
                style.has_z_index = true;
            } catch (...) {}
        }
    } else if (prop == "margin") {
        std::stringstream mss(val);
        std::vector<std::string> tokens;
        std::string tok;
        while (mss >> tok) tokens.push_back(tok);
        style.margin = parse_box_edges(val, &style.margin_percent);
        // The shorthand resets every side it names, and it names all four. The
        // `auto` flags are the margin's `auto` state, not a separate property,
        // so a later `margin:0` has to clear them: without this the user-agent
        // dialog's `margin:auto` outlived `style="margin:0"` and kept the box
        // centred (Phase 1070, the open dialog at Chromium's x=0).
        style.margin_top_auto = style.margin_right_auto = false;
        style.margin_bottom_auto = style.margin_left_auto = false;
        if (tokens.size() == 1 && tokens[0] == "auto") {
            style.margin_top_auto = style.margin_right_auto = style.margin_bottom_auto = style.margin_left_auto = true;
        } else if (tokens.size() == 2) {
            if (tokens[0] == "auto") style.margin_top_auto = style.margin_bottom_auto = true;
            if (tokens[1] == "auto") style.margin_left_auto = style.margin_right_auto = true;
        } else if (tokens.size() >= 4) {
            if (tokens[0] == "auto") style.margin_top_auto = true;
            if (tokens[1] == "auto") style.margin_right_auto = true;
            if (tokens[2] == "auto") style.margin_bottom_auto = true;
            if (tokens[3] == "auto") style.margin_left_auto = true;
        }
    } else if (prop == "margin-top" || prop == "margin-right" ||
               prop == "margin-bottom" || prop == "margin-left" ||
               prop == "margin-block-start" || prop == "margin-block-end" ||
               prop == "margin-inline-start" || prop == "margin-inline-end") {
        // A logical margin is a spelling of the physical side it names (CSS
        // Logical 1 §4), as the logical inset above: both spellings write the
        // same fields here, in cascade order, so whichever was written later
        // wins and layout reads one value either way. The side depends on
        // the writing mode and direction the element ends up with —
        // `resolve_style` settles both before the block is applied
        // (finding 917).
        std::string side = prop;
        if (prop.starts_with("margin-block") || prop.starts_with("margin-inline")) {
            side = "margin-" + logical_physical_side(prop, style.writing_mode,
                                                     style.direction == Direction::Rtl);
            if (side == "margin-") return;
        }
        bool* is_auto = nullptr;
        float* pixels = nullptr;
        float* percent = nullptr;
        float* calc_static = nullptr;
        if (side == "margin-top") { is_auto = &style.margin_top_auto; pixels = &style.margin.top; percent = &style.margin_percent.top; calc_static = &style.calc_parts.margin.top; }
        else if (side == "margin-right") { is_auto = &style.margin_right_auto; pixels = &style.margin.right; percent = &style.margin_percent.right; calc_static = &style.calc_parts.margin.right; }
        else if (side == "margin-bottom") { is_auto = &style.margin_bottom_auto; pixels = &style.margin.bottom; percent = &style.margin_percent.bottom; calc_static = &style.calc_parts.margin.bottom; }
        else { is_auto = &style.margin_left_auto; pixels = &style.margin.left; percent = &style.margin_percent.left; calc_static = &style.calc_parts.margin.left; }

        // A longhand is the whole answer for its side: a stated value clears an
        // `auto` the user-agent sheet left there, and `auto` clears a stated
        // one. Without the first half, `style="margin-left:0"` on the dialog
        // kept the sheet's `margin:auto` and the box stayed centred (Phase
        // 1070).
        if (val == "auto") {
            *is_auto = true;
        } else {
            *is_auto = false;
            if (deferred) {
                *percent = deferred_percent;   // the share is layout's
                *pixels = 0.0f;
                *calc_static = deferred_pixels;
                if (!deferred_expr.empty()) {
                    // The comparison is layout's, so the expression is kept
                    // whole and no share is carried (CSS Values 4 §10.1).
                    *percent = kNoPercent;
                    style.calc_parts.set_deferred(deferred_slot(side), deferred_expr);
                }
            } else if (is_percentage_value(val)) {
                *percent = parse_length(val, 0.0f);   // resolved by layout
                *pixels = 0.0f;
            } else {
                *pixels = parse_length(val, 0.0f);
                *percent = kNoPercent;
            }
        }
    } else if (prop == "padding") {
        style.padding = parse_box_edges(val, &style.padding_percent);
        // Snipe: a padding has no negative, and a `calc()` that makes one is
        // the zero the browser lays out (`padding-left: calc(1px - 3px)` was a
        // -2px edge here and a 0px one in Chromium 158).
        style.padding = EdgeSizes(std::max(0.0f, style.padding.top), std::max(0.0f, style.padding.right),
                                  std::max(0.0f, style.padding.bottom), std::max(0.0f, style.padding.left));
        style.padding_percent = EdgeSizes(non_negative_share(style.padding_percent.top),
                                          non_negative_share(style.padding_percent.right),
                                          non_negative_share(style.padding_percent.bottom),
                                          non_negative_share(style.padding_percent.left));
    } else if (prop == "padding-top" || prop == "padding-right" ||
               prop == "padding-bottom" || prop == "padding-left" ||
               prop == "padding-block-start" || prop == "padding-block-end" ||
               prop == "padding-inline-start" || prop == "padding-inline-end") {
        // A logical padding is a spelling of the physical side it names,
        // exactly as the logical margin above.
        std::string side = prop;
        if (prop.starts_with("padding-block") || prop.starts_with("padding-inline")) {
            side = "padding-" + logical_physical_side(prop, style.writing_mode,
                                                      style.direction == Direction::Rtl);
            if (side == "padding-") return;
        }
        float* pixels = nullptr;
        float* percent = nullptr;
        float* calc_static = nullptr;
        if (side == "padding-top") { pixels = &style.padding.top; percent = &style.padding_percent.top; calc_static = &style.calc_parts.padding.top; }
        else if (side == "padding-right") { pixels = &style.padding.right; percent = &style.padding_percent.right; calc_static = &style.calc_parts.padding.right; }
        else if (side == "padding-bottom") { pixels = &style.padding.bottom; percent = &style.padding_percent.bottom; calc_static = &style.calc_parts.padding.bottom; }
        else { pixels = &style.padding.left; percent = &style.padding_percent.left; calc_static = &style.calc_parts.padding.left; }

        if (deferred) {
            *percent = deferred_percent;   // the share is layout's
            *pixels = 0.0f;
            *calc_static = deferred_pixels;
            if (!deferred_expr.empty()) {
                // The comparison is layout's, so the expression is kept whole
                // and no share is carried (CSS Values 4 §10.1).
                *percent = kNoPercent;
                style.calc_parts.set_deferred(deferred_slot(side), deferred_expr);
            }
        } else if (is_percentage_value(val)) {
            *percent = non_negative_share(parse_length(val, 0.0f));   // resolved by layout
            *pixels = 0.0f;
        } else {
            // Snipe: the longhand's side has no negative either (see the
            // `padding` shorthand above).
            *pixels = std::max(0.0f, parse_length(val, 0.0f));
            *percent = kNoPercent;
        }
    } else if (prop == "border-radius") {
        if (is_percentage_value(val)) {
            style.border_radius_percent = parse_length(val, 0.0f);
            style.border_radius = 0.0f;
        } else {
            style.border_radius_percent = -1.0f;
            style.border_radius = parse_length(val, 0.0f);
        }
    } else if (prop == "box-shadow") {
        // Parenthesis-aware token split so `rgba(...)`, `oklch(...)`,
        // `color-mix(...)`, and relative colors stay intact as single tokens.
        std::vector<std::string> toks;
        {
            std::string cur;
            int depth = 0;
            for (char c : val) {
                if (c == '(') ++depth;
                else if (c == ')' && depth > 0) --depth;
                if (std::isspace(static_cast<unsigned char>(c)) && depth == 0) {
                    if (!cur.empty()) { toks.push_back(std::move(cur)); cur.clear(); }
                } else {
                    cur.push_back(c);
                }
            }
            if (!cur.empty()) toks.push_back(std::move(cur));
        }
        std::vector<float> lengths;
        Color shadow_color(0, 0, 0, 100);
        for (const auto& tok : toks) {
            std::string low;
            for (char c : tok) low.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
            if (low == "inset" || low == "none") continue;
            Color parsed;
            if (Color::looks_like_color(tok) &&
                Color::try_parse(tok, parsed, style.color, style.dark_color_scheme)) {
                shadow_color = parsed;
            } else {
                lengths.push_back(parse_length(tok, 0.0f));
            }
        }
        if (lengths.size() >= 2) {
            style.box_shadow.has_shadow = true;
            style.box_shadow.x_offset = lengths[0];
            style.box_shadow.y_offset = lengths[1];
            style.box_shadow.blur = lengths.size() >= 3 ? lengths[2] : 0.0f;
            style.box_shadow.color = shadow_color;
        }
    } else if (prop == "outline" || prop == "outline-width" || prop == "outline-style" ||
               prop == "outline-color" || prop == "outline-offset") {
        // `outline: 2px solid red`, or any of its longhands. The four longhands
        // are one ring around the border box: the style says whether there is
        // one (`none` draws nothing whatever the width says), the width how
        // thick, the colour which, and the offset how far outside the border
        // box it sits. Before this the cascade stored none of it -- the CSSOM
        // answered out of the declaration block and the painter had nothing to
        // read -- so an outline was reported and never drawn.
        // `auto` is accepted by the CSSOM (Firefox draws `auto` as a solid
        // ring); the enum has no `auto`, so it is stored as `solid`.
        auto outline_style_of = [](const std::string& lower) -> std::optional<BorderStyle> {
            if (lower == "auto") return BorderStyle::Solid;
            return border_style_of(lower);
        };
        if (prop == "outline-offset") {
            if (val_lower != "initial" && val_lower != "inherit" && val_lower != "unset") {
                style.outline_offset = parse_length(val, 0.0f);
            }
        } else if (prop == "outline-style") {
            if (val_lower == "initial" || val_lower == "unset") style.outline_style = BorderStyle::None;
            else if (val_lower != "inherit") {
                if (const std::optional<BorderStyle> o = outline_style_of(val_lower)) style.outline_style = *o;
            }
        } else if (prop == "outline-width") {
            if (val_lower == "initial" || val_lower == "unset") {
                style.outline_width = 3.0f;    // `medium`
            } else if (val_lower == "inherit") {
                // inherited from the parent's ring, which the copy above did
            } else if (val_lower == "thin") {
                style.outline_width = 1.0f;
            } else if (val_lower == "medium") {
                style.outline_width = 3.0f;
            } else if (val_lower == "thick") {
                style.outline_width = 5.0f;
            } else {
                style.outline_width = std::max(0.0f, parse_length(val, 3.0f));
            }
        } else if (prop == "outline-color") {
            if (val_lower == "initial" || val_lower == "unset" || val_lower == "currentcolor" ||
                val_lower == "inherit") {
                style.outline_color = style.color;
            } else {
                Color parsed;
                if (Color::try_parse(val, parsed, style.color, style.dark_color_scheme)) {
                    style.outline_color = parsed;
                }
            }
        } else {
            // The shorthand: the three parts in any order, each optional.
            std::string cur;
            int depth = 0;
            auto process_part = [&](const std::string& part) {
                if (part.empty()) return;
                std::string low;
                for (char c : part) low.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
                if (low == "none" || low == "hidden") {
                    style.outline_style = border_style_of(low).value_or(BorderStyle::None);
                } else if (const std::optional<BorderStyle> o = outline_style_of(low)) {
                    style.outline_style = *o;
                } else if (low == "thin") {
                    style.outline_width = 1.0f;
                } else if (low == "medium") {
                    style.outline_width = 3.0f;
                } else if (low == "thick") {
                    style.outline_width = 5.0f;
                } else if (low == "initial" || low == "unset" || low == "inherit") {
                    // handled above, for the whole declaration
                } else {
                    Color parsed;
                    if (Color::looks_like_color(part) &&
                        Color::try_parse(part, parsed, style.color, style.dark_color_scheme)) {
                        style.outline_color = parsed;
                    } else if (std::isdigit(static_cast<unsigned char>(part[0])) || part[0] == '.') {
                        style.outline_width = std::max(0.0f, parse_length(part, 3.0f));
                    }
                }
            };
            for (char c : val) {
                if (c == '(') ++depth;
                else if (c == ')' && depth > 0) --depth;
                if (std::isspace(static_cast<unsigned char>(c)) && depth == 0) {
                    process_part(cur);
                    cur.clear();
                } else {
                    cur.push_back(c);
                }
            }
            process_part(cur);
        }
    } else if (prop == "border") {
        // e.g. "1px solid black" or "2px solid oklch(0.6 0.2 30)"
        std::string cur;
        int depth = 0;
        auto process_part = [&](const std::string& part) {
            if (part.empty()) return;
            std::string low;
            for (char c : part) low.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
            if (low == "solid" || low == "none" || low == "dashed" || low == "dotted" ||
                low == "double" || low == "groove" || low == "ridge" ||
                low == "inset" || low == "outset" || low == "hidden") {
                return;
            }
            Color parsed;
            if (Color::looks_like_color(part) &&
                Color::try_parse(part, parsed, style.color, style.dark_color_scheme)) {
                style.border_color = EdgeColors(parsed);
            } else if (std::isdigit(static_cast<unsigned char>(part[0]))) {
                style.border_width = EdgeSizes(parse_length(part, 0.0f));
            }
        };
        for (char c : val) {
            if (c == '(') ++depth;
            else if (c == ')' && depth > 0) --depth;
            if (std::isspace(static_cast<unsigned char>(c)) && depth == 0) {
                process_part(cur);
                cur.clear();
            } else {
                cur.push_back(c);
            }
        }
        process_part(cur);
    } else if (prop == "border-width") {
        style.border_width = parse_box_edges(val);
    } else if (prop == "border-top-width") {
        style.border_width.top = line_width_px(val_lower, parse_length(val, 0.0f));
    } else if (prop == "border-right-width") {
        style.border_width.right = line_width_px(val_lower, parse_length(val, 0.0f));
    } else if (prop == "border-bottom-width") {
        style.border_width.bottom = line_width_px(val_lower, parse_length(val, 0.0f));
    } else if (prop == "border-left-width") {
        style.border_width.left = line_width_px(val_lower, parse_length(val, 0.0f));
    } else if (prop == "border-color" || prop == "border-top-color" || prop == "border-right-color" ||
               prop == "border-bottom-color" || prop == "border-left-color") {
        // `currentcolor` is the initial value of `border-color` (CSS
        // Backgrounds 3 §2.1), and `initial`/`unset` are that value too: the
        // keyword resolves against the cascade's final `color`, after every
        // declaration has been read, in whatever order — so it is kept here
        // as the keyword (a bit on `border_color_currentcolor`) and resolved
        // in `resolve_style`'s final pass, not against the `color` this
        // declaration happens to find. An edge no declaration coloured keeps
        // its bit from the initial state and paints the used colour, where
        // the engine painted the initial black (finding 1302).
        const bool keyword =
            val_lower == "currentcolor" || val_lower == "initial" || val_lower == "unset";
        Color parsed;
        if (keyword || Color::try_parse(val, parsed, style.color, style.dark_color_scheme)) {
            // One value for `border-color` (the one-to-four split reached the
            // longhands through expand_shorthand first); a longhand colours
            // its own edge and leaves the other three as they are.
            const bool all_four = prop == "border-color";
            uint8_t bit = 0x0F;
            if (prop == "border-top-color") bit = 0x01;
            else if (prop == "border-right-color") bit = 0x02;
            else if (prop == "border-bottom-color") bit = 0x04;
            else if (prop == "border-left-color") bit = 0x08;
            if (keyword) {
                if (all_four) style.border_color_currentcolor = 0x0F;
                else style.border_color_currentcolor |= bit;
            } else {
                style.border_color_currentcolor &= static_cast<uint8_t>(~bit);
                if (prop == "border-top-color") style.border_color.top = parsed;
                else if (prop == "border-right-color") style.border_color.right = parsed;
                else if (prop == "border-bottom-color") style.border_color.bottom = parsed;
                else if (prop == "border-left-color") style.border_color.left = parsed;
                else style.border_color = EdgeColors(parsed);
            }
        }
    } else if (prop == "border-style" || prop == "border-top-style" || prop == "border-right-style" ||
               prop == "border-bottom-style" || prop == "border-left-style") {
        // CSS 2.1 8.5.3: `none | hidden | dotted | dashed | solid | double |
        // groove | ridge | inset | outset`. The longhands take one keyword,
        // the shorthand one to four (top right bottom left). An invalid
        // keyword drops the declaration, as everywhere else in the cascade.
        if (prop == "border-style") {
            if (auto styles = border_styles_of(val)) style.border_style = *styles;
        } else {
            // `initial`/`unset` is the initial value, `none` (border-style is
            // not inherited); `inherit` keeps what the parent copy holds.
            const std::optional<BorderStyle> style_edge =
                (val_lower == "initial" || val_lower == "unset") ? std::optional<BorderStyle>(BorderStyle::None)
                                                                 : border_style_of(val_lower);
            if (style_edge) {
                if (prop.compare(7, 3, "top") == 0) style.border_style.top = *style_edge;
                else if (prop.compare(7, 5, "right") == 0) style.border_style.right = *style_edge;
                else if (prop.compare(7, 6, "bottom") == 0) style.border_style.bottom = *style_edge;
                else style.border_style.left = *style_edge;
            }
        }
    } else if (prop == "font-size") {
        if (val_lower == "inherit" || val_lower == "unset") {
            style.font_size = m_inherit_parent ? m_inherit_parent->font_size : 16.0f;
        } else if (val_lower == "initial" || val_lower == "medium") {
            style.font_size = 16.0f;
        } else if (val_lower == "xx-small") {
            style.font_size = 9.0f;
        } else if (val_lower == "x-small") {
            style.font_size = 10.0f;
        } else if (val_lower == "small") {
            style.font_size = 13.0f;
        } else if (val_lower == "large") {
            style.font_size = 18.0f;
        } else if (val_lower == "x-large") {
            style.font_size = 24.0f;
        } else if (val_lower == "xx-large") {
            style.font_size = 32.0f;
        } else if (val_lower == "xxx-large") {
            style.font_size = 48.0f;
        } else if (val_lower == "smaller") {
            style.font_size = m_em_base / 1.2f;
        } else if (val_lower == "larger") {
            style.font_size = m_em_base * 1.2f;
        } else if (is_percentage_value(val)) {
            float pct = parse_length(val, 100.0f);
            style.font_size = std::max(0.0f, m_em_base * (pct / 100.0f));
        } else {
            style.font_size = std::max(0.0f, parse_length(val, 16.0f));
        }
    } else if (prop == "line-height") {
        const std::string text{css_trim_view(val)};
        bool is_number = false;
        float multiplier = 0.0f;
        if (val_lower != "normal" && !is_percentage_value(text)) {
            std::size_t consumed = 0;
            try {
                multiplier = std::stof(text, &consumed);
                is_number = consumed == text.size();
            } catch (...) {}
        }
        if (val_lower == "inherit" || val_lower == "unset") {
            style.line_height = m_inherit_parent ? m_inherit_parent->line_height : -1.0f;
            style.line_height_number = m_inherit_parent ? m_inherit_parent->line_height_number : -1.0f;
        } else if (val_lower == "normal" || val_lower == "initial") {
            style.line_height = -1.0f;
            style.line_height_number = -1.0f;
        } else if (is_percentage_value(text)) {
            // A percentage is of the element's own font size.
            style.line_height = style.font_size * parse_length(text, 0.0f) / 100.0f;
            style.line_height_number = -1.0f;
        } else if (is_number) {
            if (multiplier >= 0.0f) {
                style.line_height_number = multiplier;
                style.line_height = -1.0f;
            } // a negative multiplier is not a legal line-height; drop the declaration
        } else {
            const float len = parse_length(text, -1.0f);
            if (len >= 0.0f) {
                style.line_height = len;
                style.line_height_number = -1.0f;
            } // negative lengths are not a legal line-height; drop the declaration
        }
    } else if (prop == "font-weight") {
        // `bolder` and `lighter` are relative to the inherited weight, which is
        // already in `style` when a declaration is applied: inheritance runs
        // first, so this is the parent's weight unless an earlier declaration
        // in the same rule has set it, which is the cascade working correctly.
        // They used to be synonyms for `bold` and `normal`, so `bolder` inside
        // a 300 caption was bold rather than regular.
        if (val_lower == "inherit" || val_lower == "unset")
            style.font_weight = m_inherit_parent ? m_inherit_parent->font_weight : 400;
        else if (val_lower == "bolder") style.font_weight = relative_font_weight(style.font_weight, true);
        else if (val_lower == "lighter") style.font_weight = relative_font_weight(style.font_weight, false);
        else if (val_lower == "bold") style.font_weight = 700;
        else if (val_lower == "normal" || val_lower == "initial") style.font_weight = 400;
        else {
            // CSS Fonts 4: the scale is 1..1000 and a number outside it is
            // clamped to it, not taken as written.
            try { style.font_weight = std::clamp(std::stoi(val), 1, 1000); } catch (...) {}
        }
    } else if (prop == "font-style") {
        // `oblique` is kept apart from `italic` because a face declares which
        // it is, and `@font-face { font-style: oblique }` has to find the
        // oblique face. When neither can be had the two are answered alike:
        // both are synthesised by the same shear -- by the angle's own shear
        // since Phase 1329, where the whole value used to be the keyword and
        // `oblique 10deg` was dropped as no value of this property.
        //
        // CSS Fonts 4 §2.3 makes the angle the computed value, on Chromium's
        // quarter-degree grid: `oblique 0.1deg` computes to `normal`, because
        // the grid truncates it to zero, and the paint follows the computed
        // value rather than the written one.
        const auto take_parent = [&]() {
            style.font_style = m_inherit_parent ? m_inherit_parent->font_style : FontStyle::Normal;
            const bool stated = m_inherit_parent && m_inherit_parent->font_style_oblique_stated;
            style.font_style_oblique_stated = stated;
            style.font_style_oblique_deg = stated ? m_inherit_parent->font_style_oblique_deg
                                                  : kObliqueDefaultDegrees;
        };
        if (val_lower == "inherit" || val_lower == "unset") {
            take_parent();
        } else if (val_lower == "italic") {
            style.font_style = FontStyle::Italic;
            style.font_style_oblique_stated = false;
            style.font_style_oblique_deg = kObliqueDefaultDegrees;
        } else if (val_lower.rfind("oblique", 0) == 0) {
            double degrees = 0.0;
            const bool stated = css_oblique_angle_degrees(
                css_trim_view(std::string_view(val_lower).substr(7)), &degrees);
            const double quarters = stated ? std::trunc(degrees * 4.0) / 4.0 : 0.0;
            if (stated && quarters == 0.0) {
                style.font_style = FontStyle::Normal;
                style.font_style_oblique_stated = false;
                style.font_style_oblique_deg = kObliqueDefaultDegrees;
            } else {
                style.font_style = FontStyle::Oblique;
                style.font_style_oblique_stated = stated;
                style.font_style_oblique_deg = stated ? static_cast<float>(quarters)
                                                      : kObliqueDefaultDegrees;
            }
        } else {
            style.font_style = FontStyle::Normal;
            style.font_style_oblique_stated = false;
            style.font_style_oblique_deg = kObliqueDefaultDegrees;
        }
    } else if (prop == "font-kerning") {
        // `auto` and `normal` both mean the pair adjustments happen here; only
        // `none` stops them. Anything else is not a value of this property and
        // leaves the inherited one alone, which is what dropping the
        // declaration amounts to.
        if (val_lower == "inherit" || val_lower == "unset")
            style.font_kerning = m_inherit_parent ? m_inherit_parent->font_kerning : FontKerning::Auto;
        else if (val_lower == "none") style.font_kerning = FontKerning::None;
        else if (val_lower == "normal") style.font_kerning = FontKerning::Normal;
        else if (val_lower == "auto" || val_lower == "initial") style.font_kerning = FontKerning::Auto;
    } else if (prop == "letter-spacing" || prop == "word-spacing") {
        // CSS Text 3 §3.1. `normal` is the initial value and adds nothing; a
        // length is resolved here, where the element's own font size is known,
        // because `em` is relative to it. A percentage is not a value of
        // either property and leaves the inherited one alone. Both inherit:
        // `letter-spacing` on a `<p>` spaces its `<span>`s too.
        float& value = prop == "letter-spacing" ? style.letter_spacing_px
                                                : style.word_spacing_px;
        if (val_lower == "initial" || val_lower == "unset") {
            value = 0.0f;
        } else if (val_lower != "inherit") {
            // A share is of the element's own font size, which is known here,
            // and it is resolved now: Chromium 158 lays `letter-spacing: 10%`
            // out at 2px a character under a 20px font, and `word-spacing:
            // 50%` at 10px, while `getComputedStyle` keeps answering the
            // share as written. `parse_length` leaves a percentage's number
            // behind, which is what this multiplies.
            if (val.find('%') != std::string::npos) {
                value = parse_length(val, 0.0f) * style.font_size / 100.0f;
            } else {
                value = parse_length(val, 0.0f);
            }
        }
    } else if (prop == "font-variant-ligatures") {
        if (val_lower == "inherit" || val_lower == "unset") {
            style.font_variant_ligatures = m_inherit_parent ? m_inherit_parent->font_variant_ligatures : FontVariantLigatures::Normal;
        } else if (val_lower == "initial") {
            style.font_variant_ligatures = FontVariantLigatures::Normal;
        } else {
            uint8_t parsed = FontVariantLigatures::Normal;
            if (parse_font_variant_ligatures(val_lower, parsed)) {
                style.font_variant_ligatures = parsed;
            }
        }
    } else if (prop == "font-variant-caps") {
        // CSS Fonts 4 §6.2: one of six keywords, and anything else is not a
        // declaration of this property at all -- the inherited value stands,
        // which is what dropping it amounts to.
        if (val_lower == "inherit" || val_lower == "unset") {
            style.font_variant_caps = m_inherit_parent ? m_inherit_parent->font_variant_caps : FontVariantCaps::Normal;
        } else if (val_lower == "initial") {
            style.font_variant_caps = FontVariantCaps::Normal;
        } else {
            FontVariantCaps parsed = FontVariantCaps::Normal;
            if (parse_font_variant_caps(val_lower, parsed)) style.font_variant_caps = parsed;
        }
    } else if (prop == "font-feature-settings") {
        if (val_lower == "inherit" || val_lower == "unset") {
            style.font_feature_lig_enable = m_inherit_parent ? m_inherit_parent->font_feature_lig_enable : 0u;
            style.font_feature_lig_disable = m_inherit_parent ? m_inherit_parent->font_feature_lig_disable : 0u;
            style.font_feature_caps_enable = m_inherit_parent ? m_inherit_parent->font_feature_caps_enable : 0u;
            style.font_feature_caps_disable = m_inherit_parent ? m_inherit_parent->font_feature_caps_disable : 0u;
        } else if (val_lower == "initial") {
            style.font_feature_lig_enable = 0u;
            style.font_feature_lig_disable = 0u;
            style.font_feature_caps_enable = 0u;
            style.font_feature_caps_disable = 0u;
        } else {
            uint8_t en = 0u, dis = 0u, caps_en = 0u, caps_dis = 0u;
            if (parse_font_feature_settings(val_lower, en, dis, caps_en, caps_dis)) {
                style.font_feature_lig_enable = en;
                style.font_feature_lig_disable = dis;
                style.font_feature_caps_enable = caps_en;
                style.font_feature_caps_disable = caps_dis;
            }
        }
    } else if (prop == "font-stretch") {
        // CSS Fonts 4 §2.2 and §2.4: nine keywords, or `<percentage [0,∞]>`
        // -- any non-negative percentage, not only the nine rungs' own values
        // and not only 50%..200%. Chromium 158 takes `0%` and `300%` and
        // reports them back as computed values; what they *select* is the end
        // of the ladder (rung 1 and rung 9, see `font_width_class`). Only a
        // negative percentage is outside the grammar, and a negative one
        // leaves the inherited value standing -- the landing session's trial
        // measured both halves of that on Chromium 158.0.8127.0.
        // Inherited, so `inherit` and `unset` are the parent's value; the
        // computed value is the percentage, which is what this keeps, and what
        // `font_width_class()` turns into the width class the font layer
        // matches on. Until Phase 1322 this property was on the list of known
        // properties with no branch here at all: accepted, inherited, answered
        // by `getComputedStyle`, and read by nothing -- every run of text was
        // measured and drawn at the normal width whatever the page asked for.
        static const std::unordered_map<std::string, float> s_stretch_percent = {
            {"ultra-condensed", 50.0f}, {"extra-condensed", 62.5f}, {"condensed", 75.0f},
            {"semi-condensed", 87.5f},  {"normal", 100.0f},         {"semi-expanded", 112.5f},
            {"expanded", 125.0f},       {"extra-expanded", 150.0f}, {"ultra-expanded", 200.0f},
        };
        if (val_lower == "inherit" || val_lower == "unset") {
            style.font_stretch = m_inherit_parent ? m_inherit_parent->font_stretch : 100.0f;
        } else if (val_lower == "initial") {
            style.font_stretch = 100.0f;
        } else if (const auto found = s_stretch_percent.find(val_lower); found != s_stretch_percent.end()) {
            style.font_stretch = found->second;
        } else if (val_lower.size() >= 2 && val_lower.ends_with('%')) {
            const std::string number = val_lower.substr(0, val_lower.size() - 1);
            char* end = nullptr;
            const double percent = std::strtod(number.c_str(), &end);
            // Out of the grammar is not a value the element can have: a
            // negative percentage is dropped and the inherited value stands,
            // as a browser does, rather than being clamped into looking valid.
            // `0%` and `300%` are in the grammar and are kept as computed.
            if (end != number.c_str() && *end == '\0' && std::isfinite(percent) && percent >= 0.0) {
                style.font_stretch = static_cast<float>(percent);
            }
        }
    } else if (prop == "font-family") {
        // Stored as written. `font-family` was on the list of known properties
        // for a long time and nothing ever read the value back — it is read
        // now, by FontRenderer, at the point a string is measured and drawn.
        // An explicit inherited value must override a lower cascade tier,
        // such as the user-agent family on a form control.
        if (val_lower == "inherit" || val_lower == "unset") {
            style.font_family = m_inherit_parent ? m_inherit_parent->font_family : std::string{};
        } else if (val_lower == "initial") {
            style.font_family.clear();
        } else {
            style.font_family = val;
        }
    } else if (prop == "text-align") {
        parse_text_align(val_lower, style.text_align);
    } else if (prop == "text-indent") {
        // CSS Text 3 §2.1: the first line of a block starts this far in.
        // Inherited, so `inherit` keeps the copy of the parent's style that is
        // already here; `initial` and `unset` are the initial value, 0.
        // A share of the containing block's width is layout's to resolve, and
        // a `calc()` that kept one is split above into the share and the
        // length beside it (the way `margin-left` carries its own). A share
        // below zero is kept raw: the line hangs out, and `non_negative_share`
        // is for the properties that cannot say that.
        if (val_lower == "initial" || val_lower == "unset") {
            style.text_indent = 0.0f;
            style.text_indent_percent = kNoPercent;
            style.text_indent_calc = 0.0f;
        } else if (val_lower != "inherit") {
            if (deferred) {
                style.text_indent = 0.0f;
                style.text_indent_percent = deferred_percent;
                style.text_indent_calc = deferred_pixels;
                if (!deferred_expr.empty()) {
                    // The comparison is layout's, so the expression is kept
                    // whole and no share is carried (CSS Values 4 §10.1).
                    style.text_indent_percent = kNoPercent;
                    style.calc_parts.set_deferred(deferred_slot("text-indent"), deferred_expr);
                }
            } else if (is_percentage_value(val)) {
                style.text_indent = 0.0f;
                style.text_indent_percent = parse_length(val, 0.0f);
                style.text_indent_calc = 0.0f;
            } else {
                style.text_indent = parse_length(val, 0.0f);
                style.text_indent_percent = kNoPercent;
                style.text_indent_calc = 0.0f;
            }
        }
    } else if (prop == "zoom") {
        // CSS Viewport 1 §5.3 (Phase 1310): the number this element's subtree
        // lays out at. `normal` and `initial` are 1, a percentage is its share,
        // and anything that is not a positive finite number lays out as 1 —
        // which is what a zoom of zero or less is (Phase 1259 wrote the rule
        // for the computed value; the grammar table already refuses a negative
        // one before it is a declaration at all). The declaration's text still
        // answers `getComputedStyle().zoom` as written; `style.zoom` is the
        // number the layout half scales by.
        if (val_lower == "inherit" || val_lower == "unset") {
            style.zoom = m_inherit_parent ? m_inherit_parent->zoom : 1.0f;
        } else if (val_lower == "initial" || val_lower == "normal") {
            style.zoom = 1.0f;
        } else {
            std::string value = val_lower;
            if (value.find("calc(") != std::string::npos || value.find("min(") != std::string::npos ||
                value.find("max(") != std::string::npos || value.find("clamp(") != std::string::npos) {
                // A calculation that folds to a number or a percentage is a
                // zoom (Phase 1259); one that will not fold is no zoom.
                value = resolve_calc_functions(value, m_viewport_width);
            }
            const char* text = value.c_str();
            char* end = nullptr;
            const double number = std::strtod(text, &end);
            const bool numeric_end =
                end != text && (*end == '\0' || std::isspace(static_cast<unsigned char>(*end)));
            const bool percent_end =
                end != text && *end == '%' && (end[1] == '\0' || std::isspace(static_cast<unsigned char>(end[1])));
            if (end == text) {
                // `bogus` and every other token that is not a number: not a
                // declaration this branch applies. CssParser does not filter
                // through the grammar table, so it reaches here, and writing
                // `1` over the zoom the cascade already holds would let an
                // invalid `zoom: -1` undo a valid `zoom: 0.5` before it
                // (Virel's trial of this pull request, 21 December 2026).
            } else if (number == 0.0 && (numeric_end || percent_end)) {
                // A zoom of zero lays out as one (Phase 1259).
                style.zoom = 1.0f;
            } else if (number < 0.0 || !std::isfinite(number)) {
                // A negative or unbounded number is no declaration either.
            } else if (percent_end) {
                style.zoom = static_cast<float>(number / 100.0);
            } else if (numeric_end) {
                style.zoom = static_cast<float>(number);
            }
            // A dimension (`10px`) or trailing junk is not a number, and the
            // zoom the cascade holds stands.
        }
    } else if (prop == "direction") {
        // Inherited, so `inherit`/`unset` need no branch: the value copied
        // from the parent is already here. `initial` is ltr (CSS Writing
        // Modes 3 §2.1).
        if (val_lower == "initial") style.direction = Direction::Ltr;
        else if (val_lower != "inherit" && val_lower != "unset") {
            parse_direction(val_lower, style.direction);
        }
    } else if (prop == "writing-mode") {
        // Inherited, so `inherit`/`unset` keep the value copied from the
        // parent; `initial` is `horizontal-tb` (CSS Writing Modes 3 §3.1).
        // Stored lowercased: layout lays every mode as horizontal, but the
        // side a logical inset names is read off this as the cascade applies
        // it (finding 917), so the declaration has to reach the style.
        if (val_lower == "initial") style.writing_mode = "horizontal-tb";
        else if (val_lower != "inherit" && val_lower != "unset") {
            static const std::unordered_set<std::string> kWritingModes = {
                "horizontal-tb", "vertical-rl", "vertical-lr", "sideways-rl",
                "sideways-lr", "lr", "lr-tb", "rl", "rl-tb", "tb", "tb-rl"};
            if (kWritingModes.count(val_lower)) style.writing_mode = val_lower;
        }
    } else if (prop == "unicode-bidi") {
        // Not inherited: `initial`/`unset`/`normal` all land on Normal, and
        // `inherit` keeps whatever is here — which, for a child of an
        // override element, is the seed `resolve_style` planted.
        if (val_lower == "initial" || val_lower == "unset") {
            style.unicode_bidi = UnicodeBidi::Normal;
        } else if (val_lower != "inherit") {
            parse_unicode_bidi(val_lower, style.unicode_bidi);
        }
    } else if (prop == "text-decoration") {
        // The shorthand resets every longhand it does not give, so `initial`
        // and `unset` reset them all. `inherit` takes every longhand from the
        // parent (CSS-wide keywords, CSS Cascade 4 §7.3).
        if (val_lower == "inherit") {
            if (m_inherit_parent) style.copy_text_decoration_from(*m_inherit_parent);
        } else if (val_lower == "initial" || val_lower == "unset") {
            style.text_decoration = TextDecoration::None;
            style.text_decoration_style = TextDecorationStyle::Solid;
            style.text_decoration_color_set = false;
            style.text_decoration_color = Color{};
            style.text_decoration_thickness_kind = TextDecorationThickness::Auto;
            style.text_decoration_thickness = 0.0f;
        } else if (val_lower != "inherit") {
            apply_text_decoration_shorthand(style, val);
        }
    } else if (prop == "text-decoration-line") {
        if (val_lower == "inherit") {
            if (m_inherit_parent) style.text_decoration = m_inherit_parent->text_decoration;
        } else if (val_lower == "initial" || val_lower == "unset") {
            style.text_decoration = TextDecoration::None;
        } else {
            parse_text_decoration(val_lower, style.text_decoration);
        }
    } else if (prop == "text-decoration-style") {
        if (val_lower == "inherit") {
            if (m_inherit_parent) style.text_decoration_style = m_inherit_parent->text_decoration_style;
        } else if (val_lower == "initial" || val_lower == "unset") {
            style.text_decoration_style = TextDecorationStyle::Solid;
        } else {
            parse_text_decoration_style(val_lower, style.text_decoration_style);
        }
    } else if (prop == "text-decoration-color") {
        if (val_lower == "inherit") {
            // The parent's colour, or its `currentcolor` (which resolves at paint time).
            if (m_inherit_parent) {
                style.text_decoration_color_set = m_inherit_parent->text_decoration_color_set;
                style.text_decoration_color = m_inherit_parent->text_decoration_color;
            }
        } else if (val_lower == "initial" || val_lower == "unset" || val_lower == "currentcolor") {
            style.text_decoration_color_set = false;
            style.text_decoration_color = Color{};
        } else {
            Color parsed;
            if (Color::try_parse(val, parsed, style.color, style.dark_color_scheme)) {
                style.text_decoration_color_set = true;
                style.text_decoration_color = parsed;
            }
        }
    } else if (prop == "text-decoration-thickness") {
        if (val_lower == "inherit") {
            if (m_inherit_parent) {
                style.text_decoration_thickness_kind = m_inherit_parent->text_decoration_thickness_kind;
                style.text_decoration_thickness = m_inherit_parent->text_decoration_thickness;
            }
        } else if (val_lower == "initial" || val_lower == "unset") {
            style.text_decoration_thickness_kind = TextDecorationThickness::Auto;
            style.text_decoration_thickness = 0.0f;
        } else {
            TextDecorationThickness kind;
            float value = 0.0f;
            if (parse_decoration_thickness(val, kind, value)) {
                style.text_decoration_thickness_kind = kind;
                style.text_decoration_thickness = value;
            }
        }
    } else if (prop == "text-decoration-skip-ink") {
        if (val_lower == "inherit" || val_lower == "unset") {
            if (m_inherit_parent) style.text_decoration_skip_ink = m_inherit_parent->text_decoration_skip_ink;
        } else if (val_lower == "initial") {
            style.text_decoration_skip_ink = SkipInk::Auto;
        } else if (val_lower == "auto") {
            style.text_decoration_skip_ink = SkipInk::Auto;
        } else if (val_lower == "none") {
            style.text_decoration_skip_ink = SkipInk::None;
        } else if (val_lower == "all") {
            style.text_decoration_skip_ink = SkipInk::All;
        }
    } else if (prop == "text-underline-position") {
        // Inherited: `unset` is `inherit`; `initial` is `auto`.
        if (val_lower == "inherit" || val_lower == "unset") {
            if (m_inherit_parent) style.text_underline_position = m_inherit_parent->text_underline_position;
        } else if (val_lower == "initial") {
            style.text_underline_position = UnderlinePosition::Auto;
        } else {
            UnderlinePosition position;
            if (parse_underline_position(val, position)) style.text_underline_position = position;
        }
    } else if (prop == "text-underline-offset") {
        if (val_lower == "inherit" || val_lower == "unset") {
            if (m_inherit_parent) {
                style.text_underline_offset_kind = m_inherit_parent->text_underline_offset_kind;
                style.text_underline_offset = m_inherit_parent->text_underline_offset;
            }
        } else if (val_lower == "initial") {
            style.text_underline_offset_kind = UnderlineOffset::Auto;
            style.text_underline_offset = 0.0f;
        } else {
            UnderlineOffset kind;
            float value = 0.0f;
            if (parse_underline_offset(val, kind, value)) {
                style.text_underline_offset_kind = kind;
                style.text_underline_offset = value;
            }
        }
    } else if (prop == "list-style-type") {
        if (val_lower == "inherit" || val_lower == "unset") {
            style.list_style_type =
                m_inherit_parent ? m_inherit_parent->list_style_type : ListStyleType::Disc;
        } else if (val_lower == "initial") {
            style.list_style_type = ListStyleType::Disc;
        } else if (val_lower == "disc") {
            style.list_style_type = ListStyleType::Disc;
        } else if (val_lower == "circle") {
            style.list_style_type = ListStyleType::Circle;
        } else if (val_lower == "square") {
            style.list_style_type = ListStyleType::Square;
        } else if (val_lower == "decimal") {
            style.list_style_type = ListStyleType::Decimal;
        } else if (val_lower == "none") {
            style.list_style_type = ListStyleType::None;
        } else {
            // A keyword whose glyph is its own text (the alphabets, the CJK
            // styles) is recognised by the computed style's sheet but is not
            // drawn here: this change covers the four the row names.
            style.list_style_type = ListStyleType::Other;
        }
    } else if (prop == "white-space") {
        if (val_lower == "initial") {
            style.white_space = WhiteSpace::Normal;
        } else if (val_lower != "inherit" && val_lower != "unset") {
            parse_white_space(val_lower, style.white_space);
        }
    } else if (prop == "word-break") {
        if (val_lower == "inherit" || val_lower == "unset") {
            style.word_break_all = m_inherit_parent && m_inherit_parent->word_break_all;
        } else if (val_lower == "initial" || val_lower == "normal" || val_lower == "keep-all") {
            style.word_break_all = false;
        } else if (val_lower == "break-all" || val_lower == "break-word") {
            style.word_break_all = true;
        }
    } else if (prop == "overflow-wrap" || prop == "word-wrap") {
        if (val_lower == "inherit" || val_lower == "unset") {
            style.overflow_wrap_anywhere = m_inherit_parent && m_inherit_parent->overflow_wrap_anywhere;
            style.overflow_wrap_break_word = m_inherit_parent && m_inherit_parent->overflow_wrap_break_word;
        } else if (val_lower == "initial" || val_lower == "normal") {
            style.overflow_wrap_anywhere = false;
            style.overflow_wrap_break_word = false;
        } else if (val_lower == "break-word") {
            // The value the row kept unstored: the same emergency as
            // `anywhere` once it is kept (CSS Text 4 §5.5), and no part of
            // the min-content sizing — Chromium 158 lays a zero-width float
            // holding `host` out 38.53 wide under it, the whole word, where
            // `anywhere` gives the 9.64 character.
            style.overflow_wrap_break_word = true;
            style.overflow_wrap_anywhere = false;
        } else if (val_lower == "anywhere") {
            style.overflow_wrap_anywhere = true;
            style.overflow_wrap_break_word = false;
        }
    } else if (prop == "vertical-align") {
        if (val_lower == "initial" || val_lower == "unset") {
            style.vertical_align = VerticalAlign::Baseline;
        } else if (val_lower != "inherit") {
            parse_vertical_align(val_lower, style.vertical_align);
        }
    } else if (prop == "appearance") {
        if (val_lower == "initial" || val_lower == "unset" || val_lower == "none" || is_revert_value(val_lower)) {
            style.appearance = Appearance::None;
        } else if (val_lower == "inherit") {
            style.appearance = m_inherit_parent ? m_inherit_parent->appearance : Appearance::None;
        } else if (val_lower == "auto") style.appearance = Appearance::Auto;
        else if (val_lower == "button") style.appearance = Appearance::Button;
        else if (val_lower == "textfield") style.appearance = Appearance::Textfield;
        else if (val_lower == "menulist") style.appearance = Appearance::Menulist;
        else if (val_lower == "checkbox") style.appearance = Appearance::Checkbox;
        else if (val_lower == "radio") style.appearance = Appearance::Radio;
        else if (val_lower == "searchfield") style.appearance = Appearance::Searchfield;
        else if (val_lower == "textarea") style.appearance = Appearance::Textarea;
        else if (val_lower == "listbox") style.appearance = Appearance::Listbox;
    } else if (prop == "opacity") {
        if (val_lower == "initial" || val_lower == "unset") {
            style.opacity = 1.0f;
        } else if (val_lower == "inherit") {
            style.opacity = m_inherit_parent ? m_inherit_parent->opacity : 1.0f;
        } else {
            try {
                std::size_t consumed = 0;
                const bool pct = !val.empty() && val.back() == '%';
                const std::string num = pct ? val.substr(0, val.size() - 1) : val;
                float parsed = std::stof(num, &consumed);
                if (consumed == num.size() && std::isfinite(parsed)) {
                    if (pct) parsed /= 100.0f;
                    style.opacity = std::clamp(parsed, 0.0f, 1.0f);
                }
            } catch (...) {}
        }
    } else if (prop == "animation-name") {
        style.animation_name = val;
    } else if (prop == "animation-duration") {
        auto parse_sec = [](std::string_view s) -> float {
            std::string str(css_trim_view(s));
            if (str.size() > 2 && str.substr(str.size() - 2) == "ms") {
                try { return std::stof(str.substr(0, str.size() - 2)) / 1000.0f; } catch (...) { return 0.0f; }
            } else if (!str.empty() && str.back() == 's') {
                try { return std::stof(str.substr(0, str.size() - 1)); } catch (...) { return 0.0f; }
            }
            try { return std::stof(str); } catch (...) { return 0.0f; }
        };
        style.animation_duration = parse_sec(val);
    } else if (prop == "animation-timing-function") {
        parse_timing_function(val_lower, style.animation_timing_function);
    } else if (prop == "animation-iteration-count") {
        if (val == "infinite") style.animation_iteration_count = -1.0f;
        else { try { style.animation_iteration_count = std::stof(val); } catch (...) {} }
    } else if (prop == "animation") {
        // e.g. "slidein 2s ease infinite" or "fade 1s"
        std::stringstream ss(val);
        std::string token;
        int idx = 0;
        while (ss >> token) {
            if (idx == 0) {
                style.animation_name = token;
            } else if (token.find('s') != std::string::npos || std::isdigit(token[0])) {
                std::string s = token;
                if (s.size() > 2 && s.substr(s.size() - 2) == "ms") {
                    try { style.animation_duration = std::stof(s.substr(0, s.size() - 2)) / 1000.0f; } catch (...) {}
                } else if (s.back() == 's') {
                    try { style.animation_duration = std::stof(s.substr(0, s.size() - 1)); } catch (...) {}
                }
            } else if (parse_timing_function(token, style.animation_timing_function)) {
                // parsed timing function
            } else if (token == "infinite") {
                style.animation_iteration_count = -1.0f;
            } else if (std::isdigit(token[0])) {
                try { style.animation_iteration_count = std::stof(token); } catch (...) {}
            }
            idx++;
        }
    } else if (prop == "transition-property") {
        style.transition_property = val;
    } else if (prop == "transition-duration") {
        auto parse_sec = [](std::string_view s) -> float {
            std::string str(css_trim_view(s));
            if (str.size() > 2 && str.substr(str.size() - 2) == "ms") {
                try { return std::stof(str.substr(0, str.size() - 2)) / 1000.0f; } catch (...) { return 0.0f; }
            } else if (!str.empty() && str.back() == 's') {
                try { return std::stof(str.substr(0, str.size() - 1)); } catch (...) { return 0.0f; }
            }
            try { return std::stof(str); } catch (...) { return 0.0f; }
        };
        style.transition_duration = parse_sec(val);
    } else if (prop == "transition-timing-function") {
        parse_timing_function(val_lower, style.transition_timing_function);
    } else if (prop == "transition") {
        // e.g. "opacity 0.5s ease"
        std::stringstream ss(val);
        std::string token;
        if (ss >> token) {
            style.transition_property = token;
            if (ss >> token) {
                if (token.size() > 2 && token.substr(token.size() - 2) == "ms") {
                    try { style.transition_duration = std::stof(token.substr(0, token.size() - 2)) / 1000.0f; } catch (...) {}
                } else if (!token.empty() && token.back() == 's') {
                    try { style.transition_duration = std::stof(token.substr(0, token.size() - 1)); } catch (...) {}
                }
                if (ss >> token) {
                    parse_timing_function(token, style.transition_timing_function);
                }
            }
        }
    } else if (prop == "transform") {
        style.transform_str = val;
        style.has_transform = true;
    } else if (prop == "transform-origin") {
        style.transform_origin = val;
    } else if (prop == "clip-path") {
        style.clip_path_str = val == "none" ? std::string() : val;
    } else if (prop == "clip") {
        style.clip_str = val == "auto" ? std::string() : val;
    } else if (prop == "translate" || prop == "rotate" || prop == "scale") {
        std::string& slot = prop == "translate" ? style.translate_str
                          : prop == "rotate"    ? style.rotate_str : style.scale_str;
        slot = val == "none" ? std::string() : val;
        if (!slot.empty()) style.has_transform = true;
    } else if (prop == "filter") {
        if (val == "none") {
            style.filters.clear();
        } else {
            style.filters = parse_css_filters(val);
        }
    } else if (prop == "backdrop-filter" || prop == "-webkit-backdrop-filter") {
        if (val == "none") {
            style.backdrop_filters.clear();
        } else {
            style.backdrop_filters = parse_css_filters(val);
        }
    } else if (prop == "grid-template-areas") {
        parse_grid_template_areas(val, style.grid_named_areas);
    } else if (prop == "grid-column" || prop == "grid-row" || prop == "grid-column-start" ||
               prop == "grid-column-end" || prop == "grid-row-start" || prop == "grid-row-end") {
        // Placement along one axis. A side is a positive integer line, `auto`,
        // or `span N`, which takes N tracks counted from the other side. A
        // span is kept as its own count, so the order of the longhands does not
        // matter. Named lines are not handled here.
        const bool column = prop.find("column") != std::string::npos;
        const bool shorthand = prop == "grid-column" || prop == "grid-row";
        const bool end_side = prop.size() > 4 && prop.compare(prop.size() - 4, 4, "-end") == 0;
        int& start = column ? style.grid_column_start : style.grid_row_start;
        int& end = column ? style.grid_column_end : style.grid_row_end;
        int& start_span = column ? style.grid_column_start_span : style.grid_row_start_span;
        int& end_span = column ? style.grid_column_end_span : style.grid_row_end_span;
        std::vector<std::string> parts;
        if (shorthand) {
            std::stringstream ss(val);
            std::string part;
            while (std::getline(ss, part, '/')) parts.push_back(part);
        } else {
            parts.push_back(val);
        }
        int line = 0;
        int count = 0;
        if (shorthand && parts.size() == 2) {
            int s_line = 0, s_count = 0, e_line = 0, e_count = 0;
            if (parse_grid_side(parts[0], s_line, s_count) && parse_grid_side(parts[1], e_line, e_count)) {
                start = s_line; start_span = s_count;
                end = e_line; end_span = e_count;
            }
        } else if (shorthand && parts.size() == 1) {
            // A lone value sets the start, and the end is auto.
            int s_line = 0, s_count = 0;
            if (parse_grid_side(parts[0], s_line, s_count)) {
                start = s_line; start_span = s_count;
                end = 0; end_span = 0;
            }
        } else if (!shorthand && parse_grid_side(parts[0], line, count)) {
            if (end_side) { end = line; end_span = count; }
            else { start = line; start_span = count; }
        }
    } else if (prop == "grid-area") {
        if (val.find('/') != std::string::npos) {
            // row-start / column-start / row-end / column-end; a side left out is auto.
            std::stringstream ss(val);
            std::string part;
            std::vector<std::string> sides;
            while (std::getline(ss, part, '/')) sides.push_back(part);
            if (sides.size() <= 4) {
                int v[4] = {0, 0, 0, 0};
                int c[4] = {0, 0, 0, 0};
                bool ok = true;
                for (size_t k = 0; k < sides.size() && ok; ++k) ok = parse_grid_side(sides[k], v[k], c[k]);
                if (ok) {
                    style.grid_row_start = v[0];        style.grid_row_start_span = c[0];
                    style.grid_column_start = v[1];     style.grid_column_start_span = c[1];
                    style.grid_row_end = v[2];          style.grid_row_end_span = c[2];
                    style.grid_column_end = v[3];       style.grid_column_end_span = c[3];
                }
            }
        } else {
            style.grid_area_name = val;
        }
    } else if (prop == "container-type") {
        std::string v = val_lower;
        if (v == "inline-size") style.container_type = ContainerType::InlineSize;
        else if (v == "size") style.container_type = ContainerType::Size;
        else if (v == "normal" || v == "none" || v == "initial" || v == "unset") style.container_type = ContainerType::Normal;
        else if (v.find("inline-size") != std::string::npos) style.container_type = ContainerType::InlineSize;
        else if (v.find("size") != std::string::npos) style.container_type = ContainerType::Size;
    } else if (prop == "container") {
        // Shorthand: container: <name> / <type>  ; we only care about type
        std::string v = val_lower;
        if (v.find("inline-size") != std::string::npos) style.container_type = ContainerType::InlineSize;
        else if (v.find("size") != std::string::npos) style.container_type = ContainerType::Size;
    } else if (prop == "contain") {
        // CSS Containment 3 §3: `none | strict | content | [ size || layout ||
        // style || paint || inline-size ]`. `strict` and `content` are whole
        // values and take no companion, `size` and `inline-size` name the same
        // two axes and cannot both appear, and no keyword repeats. A value the
        // grammar refuses drops the declaration, which is what Chromium 158
        // does: asked with `contain: paint bogus` on the root it left the
        // body's background on the canvas, where `contain: paint` took it off,
        // and `contain: inline-size size` read as `none`. The loop before this
        // took every keyword it knew and quietly dropped the rest, so one
        // unknown word narrowed the value instead of refusing it -- and it read
        // `val`, not `val_lower`, so `contain: PAINT` was ignored outright.
        std::vector<std::string> tokens;
        {
            std::stringstream ss(val_lower);
            std::string tok;
            while (ss >> tok) tokens.push_back(tok);
        }
        uint8_t flags = 0;
        bool valid = !tokens.empty();
        for (const std::string& tok : tokens) {
            if (tok == "none" || tok == "strict" || tok == "content") {
                if (tokens.size() != 1) { valid = false; break; }
                flags = tok == "none" ? 0
                     : tok == "strict" ? static_cast<uint8_t>(Containment::Strict)
                                       : static_cast<uint8_t>(Containment::Content);
                continue;
            }
            uint8_t bit = 0;
            if (tok == "layout") bit = static_cast<uint8_t>(Containment::Layout);
            else if (tok == "paint") bit = static_cast<uint8_t>(Containment::Paint);
            else if (tok == "style") bit = static_cast<uint8_t>(Containment::Style);
            else if (tok == "size") bit = static_cast<uint8_t>(Containment::Size);
            else if (tok == "inline-size") bit = static_cast<uint8_t>(Containment::InlineSize);
            else { valid = false; break; }
            if ((flags & bit) != 0) { valid = false; break; }   // a keyword twice
            if (((bit == static_cast<uint8_t>(Containment::Size)) &&
                 (flags & static_cast<uint8_t>(Containment::InlineSize)) != 0) ||
                ((bit == static_cast<uint8_t>(Containment::InlineSize)) &&
                 (flags & static_cast<uint8_t>(Containment::Size)) != 0)) {
                valid = false; break;                            // the two axes are one choice
            }
            flags |= bit;
        }
        // A refused value leaves the style as it was, the way a declaration
        // the parser drops never reaches the cascade.
        if (valid) style.containment = flags;
    }
}

static TransformMatrix2D parse_transform_matrix(const std::string& str) {
    TransformMatrix2D result = TransformMatrix2D::identity();
    size_t i = 0;
    while (i < str.size()) {
        while (i < str.size() && (std::isspace(str[i]) || str[i] == ',')) i++;
        if (i >= str.size()) break;

        size_t open_paren = str.find('(', i);
        if (open_paren == std::string::npos) break;
        std::string func = str.substr(i, open_paren - i);
        css_trim(func);

        size_t close_paren = str.find(')', open_paren);
        if (close_paren == std::string::npos) break;
        std::string args_str = str.substr(open_paren + 1, close_paren - open_paren - 1);
        i = close_paren + 1;

        std::vector<std::string> args;
        std::stringstream ss(args_str);
        std::string arg;
        while (std::getline(ss, arg, ',')) {
            css_trim(arg);
            if (!arg.empty()) args.push_back(arg);
        }
        if (args.empty()) {
            std::stringstream ss2(args_str);
            while (ss2 >> arg) args.push_back(arg);
        }

        auto parse_f = [](const std::string& s) -> float {
            try { return std::stof(s); } catch (...) { return 0.0f; }
        };

        auto parse_angle = [&](const std::string& s) -> float {
            float v = parse_f(s);
            if (s.find("deg") != std::string::npos) {
                return v * 3.14159265358979323846f / 180.0f;
            }
            if (s.find("rad") != std::string::npos) {
                return v;
            }
            return v * 3.14159265358979323846f / 180.0f;
        };

        TransformMatrix2D op = TransformMatrix2D::identity();
        if (func == "translate") {
            float tx = !args.empty() ? parse_f(args[0]) : 0.0f;
            float ty = args.size() > 1 ? parse_f(args[1]) : 0.0f;
            op = TransformMatrix2D::translation(tx, ty);
        } else if (func == "translateX") {
            float tx = !args.empty() ? parse_f(args[0]) : 0.0f;
            op = TransformMatrix2D::translation(tx, 0.0f);
        } else if (func == "translateY") {
            float ty = !args.empty() ? parse_f(args[0]) : 0.0f;
            op = TransformMatrix2D::translation(0.0f, ty);
        } else if (func == "scale") {
            float sx = !args.empty() ? parse_f(args[0]) : 1.0f;
            float sy = args.size() > 1 ? parse_f(args[1]) : sx;
            op = TransformMatrix2D::scale(sx, sy);
        } else if (func == "scaleX") {
            float sx = !args.empty() ? parse_f(args[0]) : 1.0f;
            op = TransformMatrix2D::scale(sx, 1.0f);
        } else if (func == "scaleY") {
            float sy = !args.empty() ? parse_f(args[0]) : 1.0f;
            op = TransformMatrix2D::scale(1.0f, sy);
        } else if (func == "rotate") {
            float rad = !args.empty() ? parse_angle(args[0]) : 0.0f;
            op = TransformMatrix2D::rotation(rad);
        } else if (func == "skew") {
            float ax = !args.empty() ? parse_angle(args[0]) : 0.0f;
            float ay = args.size() > 1 ? parse_angle(args[1]) : 0.0f;
            op = TransformMatrix2D::skew(ax, ay);
        } else if (func == "skewX") {
            float ax = !args.empty() ? parse_angle(args[0]) : 0.0f;
            op = TransformMatrix2D::skew(ax, 0.0f);
        } else if (func == "skewY") {
            float ay = !args.empty() ? parse_angle(args[0]) : 0.0f;
            op = TransformMatrix2D::skew(0.0f, ay);
        } else if (func == "matrix" && args.size() >= 6) {
            op = TransformMatrix2D(parse_f(args[0]), parse_f(args[1]), parse_f(args[2]),
                                  parse_f(args[3]), parse_f(args[4]), parse_f(args[5]));
        }

        result = result.multiply(op);
    }
    return result;
}

// CSS Transforms 2 §3: the individual properties apply before `transform`,
// translate, then rotate, then scale, then the transform list. Their values
// are written as the functions they stand for and parsed by the same reader.
// `translate: 10px 8px` and `scale: 2 3` write their arguments by space; the
// function reader takes a comma-separated list, so the spaces become commas.
static std::string space_args_as_commas(const std::string& v) {
    std::istringstream in(v);
    std::string out, t;
    while (in >> t) out += out.empty() ? t : ", " + t;
    return out;
}

static std::string transform_list_text(const ComputedStyle& s) {
    std::string text;
    if (!s.translate_str.empty()) text += "translate(" + space_args_as_commas(s.translate_str) + ") ";
    if (!s.rotate_str.empty()) text += "rotate(" + s.rotate_str + ") ";
    if (!s.scale_str.empty()) text += "scale(" + space_args_as_commas(s.scale_str) + ") ";
    text += s.transform_str;
    return text;
}

static void resolve_transform_matrix(ComputedStyle& style) {
    if (!style.has_transform) return;
    const std::string text = transform_list_text(style);
    if (text.find_first_not_of(" \t\n\r\f") != std::string::npos) {
        style.transform_matrix = parse_transform_matrix(text);
    }
}

std::string StyleResolver::resolve_var_functions(
    const std::string& value,
    const std::unordered_map<std::string, std::string>& custom_props,
    int depth, bool* invalid
) const {
    if (depth > 12) {
        if (invalid) *invalid = true;
        return "";
    }
    // A reference is a token, so the scan that finds one is the one the declaration
    // is read by: `CssParser::next_variable_call` answers whether the letters in
    // front of a `(` name a function, and which one — `foo\2d var(x)` is the
    // function `foo-var`, `@var(x)` an at-keyword and a block, `\76 ar(x)` the
    // reference `var(x)`. A substring was asked here before, and it substituted the
    // calls a value only looks like and missed the ones an escape spells.
    std::size_t call_name = 0;
    std::size_t call_open = 0;
    if (!css_variable_call_at(value, 0, call_name, call_open)) return value;

    // Where each "(" closes, found in one pass. Looking for the end of every
    // var( by scanning forward from it reads the rest of the value once per
    // var(: a value of 200,000 var( that are never closed took minutes.
    constexpr std::size_t kNotClosed = std::string::npos;
    std::vector<std::size_t> closes_at(value.size(), kNotClosed);
    {
        std::vector<std::size_t> open;
        for (std::size_t i = 0; i < value.size(); ++i) {
            if (value[i] == '(') {
                open.push_back(i);
            } else if (value[i] == ')' && !open.empty()) {
                closes_at[open.back()] = i;
                open.pop_back();
            }
        }
    }

    auto trimmed = [](const std::string& text, std::size_t from, std::size_t to) {
        while (from < to && std::isspace(static_cast<unsigned char>(text[from]))) ++from;
        while (to > from && std::isspace(static_cast<unsigned char>(text[to - 1]))) --to;
        return text.substr(from, to - from);
    };

    // The value is read once, left to right, and the result is built by
    // appending: text up to a var(, then what the var( stands for.
    std::string result;
    std::size_t pos = 0;
    std::size_t var_pos = call_name;
    std::size_t var_open = call_open;
    while (true) {
        result.append(value, pos, var_pos - pos);
        const std::size_t content_start = var_open + 1;
        std::size_t content_end = closes_at[var_open];
        // A `<declaration-value>` holds no top-level `!` (CSS Syntax 3 §5.4.6),
        // so a var-function whose name or fallback carries one is invalid:
        // `#t { width: var(--u, 3px !important` declares nothing, and the
        // layout must not read `--u` out of it.
        {
            char quote_in_var = '\0';
            for (std::size_t i = content_start; i < (content_end == kNotClosed ? value.size() : content_end); ++i) {
                const char d = value[i];
                if (quote_in_var) {
                    if (d == '\\' && i + 1 < value.size()) ++i;
                    else if (d == quote_in_var) quote_in_var = '\0';
                    continue;
                }
                if (d == '\'' || d == '"') { quote_in_var = d; continue; }
                if (d == '!') return std::string();
            }
        }
        if (content_end == kNotClosed) {
            // The end of the input closes it (CSS Syntax 3 §4.3.9): the name
            // and the fallback after a comma are read as written, so
            // `margin-left: var(--n` with no `--n` is invalid at computed-value
            // time (0px, Chromium 158's answer) and `var(--n, 5px` is 5px.
            // What a sheet leaves in it is no part of the value, though: a `}`
            // that nothing opens, or a `;`, ends the declaration, and a
            // var-function holding one is invalid (`#t { width: var(--u, 3px }`
            // declares nothing, as Chromium 158 has it).
            int braces = 0;
            for (std::size_t i = content_start; i < value.size(); ++i) {
                if (value[i] == '{') ++braces;
                else if (value[i] == '}') {
                    if (braces == 0) return std::string();
                    --braces;
                } else if (value[i] == ';') {
                    return std::string();
                }
            }
            content_end = value.size();
        }

        // The name ends at the first comma that is not inside parentheses;
        // the rest is the fallback.
        std::size_t comma = kNotClosed;
        for (std::size_t c = content_start; c < content_end; ++c) {
            if (value[c] == '(') {
                // Matched inside the var(, so it closes inside it too.
                c = closes_at[c] == kNotClosed ? c : closes_at[c];
            } else if (value[c] == ',') {
                comma = c;
                break;
            }
        }
        const bool has_fallback = comma != kNotClosed;
        // The name the reference gives, decoded: `var(--\79)` is the reference
        // `var(--y)` is, and a declaration is kept under the name it spells.
        const std::string var_name = css_decoded_ident(
            trimmed(value, content_start, has_fallback ? comma : content_end));

        auto it = custom_props.find(var_name);
        if (it != custom_props.end()) {
            bool nested_invalid = false;
            const std::string resolved = resolve_var_functions(it->second, custom_props, depth + 1,
                                                               invalid ? &nested_invalid : nullptr);
            if (nested_invalid && has_fallback) {
                result += resolve_var_functions(trimmed(value, comma + 1, content_end), custom_props, depth + 1, invalid);
            } else {
                result += resolved;
                if (invalid && nested_invalid) *invalid = true;
            }
        } else if (has_fallback) {
            result += resolve_var_functions(trimmed(value, comma + 1, content_end), custom_props, depth + 1, invalid);
        } else if (invalid) {
            *invalid = true;
        }
        // One past the close -- or the end, when the input closed it.
        pos = content_end + 1 <= value.size() ? content_end + 1 : value.size();
        if (!css_variable_call_at(value, pos, var_pos, var_open)) break;
    }
    result.append(value, pos, std::string::npos);
    return result;
}

namespace {

// How deeply a calc() expression may nest parentheses and calc() functions.
// The parser below calls itself once per level, so the nesting of the input
// must not decide how much native stack it uses. Blink has the same limit and
// the same number (kMaxExpressionDepth in css_math_expression_node.h); a
// deeper expression is invalid there, and here.
constexpr int kMaxCalcDepth = 100;

struct CalcLexer {
    std::string_view text;
    size_t pos{0};
    int depth{0};
    bool invalid{false};
    float em_base{16.0f};
    float root_font_size{16.0f};
    float viewport_w{800.0f};
    float viewport_h{600.0f};

    void skip_whitespace() {
        while (pos < text.size() && css_is_space(text[pos])) {
            pos++;
        }
    }

    bool has_more() {
        skip_whitespace();
        return pos < text.size();
    }

    char peek() {
        skip_whitespace();
        if (pos >= text.size()) return '\0';
        return text[pos];
    }

    char get() {
        skip_whitespace();
        if (pos >= text.size()) return '\0';
        return text[pos++];
    }

    // Gives up on the expression: nothing is left to read, so every loop in
    // the parser ends.
    void fail() {
        invalid = true;
        pos = text.size();
    }
};

static float parse_calc_primary(CalcLexer& lex, float ref_size);
static float parse_calc_term(CalcLexer& lex, float ref_size);
static float parse_calc_expr(CalcLexer& lex, float ref_size);

// `(` has been read: the expression inside, and the `)` if there is one. A
// parenthesis still open at the end of the value is closed by the end.
static float parse_calc_group(CalcLexer& lex, float ref_size) {
    if (lex.depth >= kMaxCalcDepth) {
        lex.fail();
        return 0.0f;
    }
    lex.depth++;
    float val = parse_calc_expr(lex, ref_size);
    lex.depth--;
    if (lex.peek() == ')') {
        lex.get(); // consume ')'
    }
    return val;
}

static float parse_calc_math_fn(CalcLexer& lex, float ref_size, const std::string& fn) {
    if (lex.depth >= kMaxCalcDepth) {
        lex.fail();
        return 0.0f;
    }
    lex.depth++;
    std::vector<float> args;
    for (;;) {
        args.push_back(parse_calc_expr(lex, ref_size));
        if (lex.invalid) break;
        if (lex.peek() == ',') {
            lex.get();
            continue;
        }
        if (lex.peek() == ')') {
            lex.get();
        }
        break;
    }
    lex.depth--;
    if (args.empty()) return 0.0f;
    if (fn == "min") {
        float m = args[0];
        for (size_t i = 1; i < args.size(); ++i) m = std::min(m, args[i]);
        return m;
    }
    if (fn == "max") {
        float m = args[0];
        for (size_t i = 1; i < args.size(); ++i) m = std::max(m, args[i]);
        return m;
    }
    if (fn == "clamp") {
        if (args.size() >= 3) {
            return std::max(args[0], std::min(args[1], args[2]));
        }
        return args[0];
    }
    if (fn == "abs") return std::fabs(args[0]);
    if (fn == "sign") return args[0] > 0.0f ? 1.0f : (args[0] < 0.0f ? -1.0f : 0.0f);
    return args[0];
}

static float parse_calc_primary(CalcLexer& lex, float ref_size) {
    // A run of signs is read in a loop. (It used to be one call per sign, so a
    // long enough run of `-` overflowed the stack.)
    bool negative = false;
    for (;;) {
        const char sign = lex.peek();
        if (sign == '+') {
            lex.get();
        } else if (sign == '-') {
            lex.get();
            negative = !negative;
        } else {
            break;
        }
    }
    if (!lex.has_more()) return 0.0f;

    float value = 0.0f;
    if (lex.peek() == '(') {
        lex.get(); // consume '('
        value = parse_calc_group(lex, ref_size);
        return negative ? -value : value;
    }

    size_t start = lex.pos;
    while (lex.pos < lex.text.size()) {
        char ch = lex.text[lex.pos];
        if (std::isdigit(static_cast<unsigned char>(ch)) || ch == '.' ||
            std::isalpha(static_cast<unsigned char>(ch)) || ch == '%') {
            lex.pos++;
        } else {
            break;
        }
    }

    std::string token(lex.text.substr(start, lex.pos - start));
    if (token.empty()) return 0.0f;
    std::string token_lower = token;
    for (char& c : token_lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    if (lex.pos < lex.text.size() && lex.text[lex.pos] == '(') {
        if (token_lower == "calc") {
            lex.pos++;
            value = parse_calc_group(lex, ref_size);
            return negative ? -value : value;
        }
        // `abs()` and `sign()` are math functions too (CSS Values 4 §10.9 and
        // §10.10), and a length's slot meets them: `width: abs(-4em)` is 64px
        // and `width: calc(sign(-4em) * 8px)` is the 0 the clamp makes of
        // -8px in Chromium 158 (Phase 1477).
        if (token_lower == "min" || token_lower == "max" || token_lower == "clamp" ||
            token_lower == "abs" || token_lower == "sign") {
            lex.pos++;
            value = parse_calc_math_fn(lex, ref_size, token_lower);
            return negative ? -value : value;
        }
    }

    try {
        std::size_t consumed = 0;
        const float num = std::stof(token_lower, &consumed);
        const std::string_view unit = std::string_view(token_lower).substr(consumed);
        if (unit.empty() || unit == "px") value = num;
        else if (unit == "%") value = (num / 100.0f) * ref_size;
        else if (unit == "em") value = num * lex.em_base;
        else if (unit == "rem") value = num * lex.root_font_size;
        else if (unit == "ex" || unit == "ch") value = num * lex.em_base * 0.5f;
        else if (unit == "pt") value = num * (96.0f / 72.0f);
        else if (unit == "pc") value = num * 16.0f;
        else if (unit == "in") value = num * 96.0f;
        else if (unit == "cm") value = num * (96.0f / 2.54f);
        else if (unit == "mm") value = num * (96.0f / 25.4f);
        else if (unit == "q") value = num * (96.0f / 101.6f);
        else if (unit == "vw" || unit == "dvw" || unit == "svw" || unit == "lvw") value = num * lex.viewport_w / 100.0f;
        else if (unit == "vh" || unit == "dvh" || unit == "svh" || unit == "lvh") value = num * lex.viewport_h / 100.0f;
        else if (unit == "vmin" || unit == "dvmin" || unit == "svmin" || unit == "lvmin") {
            value = num * std::min(lex.viewport_w, lex.viewport_h) / 100.0f;
        } else if (unit == "vmax" || unit == "dvmax" || unit == "svmax" || unit == "lvmax") {
            value = num * std::max(lex.viewport_w, lex.viewport_h) / 100.0f;
        } else {
            value = num;
        }
    } catch (...) {
        value = 0.0f;
    }
    return negative ? -value : value;
}

static float parse_calc_term(CalcLexer& lex, float ref_size) {
    float left = parse_calc_primary(lex, ref_size);
    while (lex.has_more()) {
        char op = lex.peek();
        if (op != '*' && op != '/') break;
        lex.get();
        float right = parse_calc_primary(lex, ref_size);
        if (op == '*') left *= right;
        else if (op == '/' && right != 0.0f) left /= right;
    }
    return left;
}

static float parse_calc_expr(CalcLexer& lex, float ref_size) {
    float left = parse_calc_term(lex, ref_size);
    while (lex.has_more()) {
        char op = lex.peek();
        if (op != '+' && op != '-') break;
        lex.get();
        float right = parse_calc_term(lex, ref_size);
        if (op == '+') left += right;
        else if (op == '-') left -= right;
    }
    return left;
}
} // namespace

float StyleResolver::evaluate_calc_expression(std::string_view expr, float reference_size, bool* valid) const {
    CalcLexer lex{expr, 0, 0, false, m_em_base, m_root_font_size, m_viewport_width, m_viewport_height};
    const float value = parse_calc_expr(lex, reference_size);
    if (valid) *valid = !lex.invalid;
    return lex.invalid ? 0.0f : value;
}

// Replaces each calc(...), min(...), max(...), clamp(...) in `value` by its result in px.
std::string StyleResolver::resolve_calc_functions(const std::string& value, float reference_size) const {
    auto is_ident_char = [](char c) {
        return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_';
    };
    auto find_math_fn = [&](size_t from, size_t& fn_len) -> size_t {
        static const char* const fns[] = {"calc(", "clamp(", "min(", "max(", "abs(", "sign("};
        size_t best = std::string::npos;
        size_t best_len = 0;
        for (size_t idx = from; idx < value.size(); ++idx) {
            if (idx > 0 && is_ident_char(value[idx - 1])) continue;
            for (const char* name : fns) {
                const size_t nlen = std::char_traits<char>::length(name);
                if (idx + nlen <= value.size()) {
                    bool match = true;
                    for (size_t k = 0; k < nlen; ++k) {
                        char vc = value[idx + k];
                        char fc = name[k];
                        if (fc != '(') vc = static_cast<char>(std::tolower(static_cast<unsigned char>(vc)));
                        if (vc != fc) { match = false; break; }
                    }
                    if (match) {
                        best = idx;
                        best_len = nlen;
                        fn_len = best_len;
                        return best;
                    }
                }
            }
        }
        return std::string::npos;
    };

    std::string result;
    size_t at = 0;
    for (;;) {
        size_t fn_len = 0;
        const size_t fn_pos = find_math_fn(at, fn_len);
        if (fn_pos == std::string::npos) {
            result.append(value, at, std::string::npos);
            break;
        }
        result.append(value, at, fn_pos - at);

        const size_t content_start = fn_pos + fn_len;
        int paren_depth = 1;
        size_t i = content_start;
        for (; i < value.size() && paren_depth > 0; ++i) {
            if (value[i] == '(') paren_depth++;
            else if (value[i] == ')') paren_depth--;
        }
        const bool closed = paren_depth == 0;
        const size_t content_end = closed ? i - 1 : value.size();

        bool valid = true;
        // For min(/max(/clamp(, evaluate the whole function call expression; for calc(, evaluate inside.
        std::string_view expr_slice = (fn_len == 5 && (value[fn_pos] | 0x20) == 'c')
                                          ? std::string_view(value).substr(content_start, content_end - content_start)
                                          : std::string_view(value).substr(fn_pos, (closed ? i : value.size()) - fn_pos);
        // Text joined to a math function by an operator is no value at all:
        // `width: calc(4em) + 4px` and `width: abs(-4em) + 4px` are no
        // declarations in Chromium 158 (CSS Values 4 §10.1), and the
        // substitution below would otherwise leave `64.000000px + 4px`, whose
        // first number a length parse reads and the rest it never sees. A `-`
        // is not counted: it signs a number in a list of values.
        if (closed) {
            std::size_t next_len = 0;
            const std::size_t next_fn = find_math_fn(i, next_len);
            const std::size_t span_end = next_fn == std::string::npos ? value.size() : next_fn;
            if (span_end > i &&
                value.substr(i, span_end - i).find_first_of("+*/") != std::string::npos) {
                return "invalid";
            }
        }
        // A calculation that divides one length-percentage by another makes a
        // **number**, not a length (CSS Values 4 §10.9): what this substitution
        // writes is a length in px, so a number is no length here and the
        // declaration is invalid -- `width: calc(4px / 2px)` keeps its initial
        // `auto` and `width: calc(1em / 1px)` is no declaration at all, as
        // Chromium 158 answers (Phase 1463).
        // A calculation that divides one length-percentage by another makes a
        // **number**, not a length (CSS Values 4 §10.9) -- unless a dimension
        // multiplies it back on, when it is a length again (`calc(2px / 1em *
        // 1px)` is `0.125px` in Chromium 158). What this substitution writes is
        // a length in px, so a value with no length part is no length here and
        // the declaration is invalid: `width: calc(4px / 2px)` and `width:
        // calc(1em / 1px)` keep their initial `auto` (Phase 1475).
        const std::string_view whole(value);
        const std::string call(whole.substr(fn_pos, (closed ? i : value.size()) - fn_pos));
        if (valid) {
            litebird::CalcNode node;
            if (litebird::calc_parse(call, node) &&
                (litebird::calc_detail::type_mask(node) &
                 (litebird::calc_detail::kLength | litebird::calc_detail::kPercent)) == 0u) {
                valid = false;
            }
        }
        float val = valid ? evaluate_calc_expression(expr_slice, reference_size, &valid) : 0.0f;
        if (!valid) {
            // The lexer above predates the calculator in `Calc.hpp` and refuses
            // shapes it can read -- a length multiplied by a length and divided
            // by a third (`calc(2px * 1px / 1em)`, `0.125px` in Chromium 158).
            // The typed evaluator is asked before the declaration is called no
            // length at all (Phase 1475).
            litebird::CalcContext ctx;
            ctx.em = m_em_base;
            ctx.rem = m_root_font_size;
            litebird::CalcTriple triple;
            if (litebird::calc_eval_text(call, ctx, triple) && triple.dimension && triple.percent == 0.0) {
                val = static_cast<float>(triple.px);
                valid = true;
            }
        }
        result += valid ? std::to_string(val) + "px" : std::string("invalid");
        at = closed ? i : value.size();
    }
    return result;
}

// The element is assigned to a slot of its parent's shadow tree, or is a child
// of `details` (its summary and its content are in the details' shadow tree):
// its parent for inheritance is then the slot (CSS Shadow DOM §3.2, the flat
// tree). A light child of any shadow host is taken to be assigned: the
// assignment itself is not read here.
static bool inherits_from_a_slot(const Element& el) {
    auto parent = std::dynamic_pointer_cast<Element>(el.parent());
    if (!parent) return false;
    if (parent->shadow_root()) return true;
    // A child of these is assigned to a slot of a shadow tree the browser makes
    // itself (`marquee` and `object` have one; `details` has one for its summary).
    const std::string& tag = parent->tag_name();
    return tag == "details" || tag == "marquee" || tag == "object";
}

// CSS Backgrounds 3 §2.1: `border-color`'s initial value is `currentcolor`,
// and `currentcolor` resolves against the element's used `color` — the
// cascade's final one, after every declaration has been read, in whatever
// order (finding 1302: an edge no declaration coloured painted the initial
// black where Chromium 158 painted the used colour). The cascade keeps the
// keyword as a bit per edge on `border_color_currentcolor`; this paints it
// against the final `color` and zeroes the mask, so a style the cascade has
// finished holds no keyword — every later reader (paint, the collapsed-border
// resolver, `getComputedStyle`) sees the resolved colour.
static void resolve_currentcolor_borders(ComputedStyle& style) {
    if (!style.border_color_currentcolor) return;
    const uint8_t mask = style.border_color_currentcolor;
    if (mask & 0x01) style.border_color.top = style.color;
    if (mask & 0x02) style.border_color.right = style.color;
    if (mask & 0x04) style.border_color.bottom = style.color;
    if (mask & 0x08) style.border_color.left = style.color;
    style.border_color_currentcolor = 0;
}

ComputedStyle StyleResolver::resolve_pseudo_element(const std::shared_ptr<Element>& element, int which,
                                                 const ComputedStyle& base,
                                                 const ComputedStyle* inherit_from) const {
    ComputedStyle style = base;
    // `inherit` on a generated box takes the element's own value, which is
    // `base` itself unless the caller passes a base that is only what the
    // element inherits.
    const ComputedStyle* saved_inherit_parent = m_inherit_parent;
    const bool saved_is_slot = m_inherit_parent_is_slot;
    const ComputedStyle* saved_flat_parent = m_flat_parent;
    m_inherit_parent = inherit_from ? inherit_from : &base;
    m_inherit_parent_is_slot = false;
    m_flat_parent = nullptr;
    struct RestoreInheritParent {
        const StyleResolver* self;
        const ComputedStyle* saved;
        bool saved_slot;
        const ComputedStyle* saved_flat;
        ~RestoreInheritParent() {
            self->m_inherit_parent = saved;
            self->m_inherit_parent_is_slot = saved_slot;
            self->m_flat_parent = saved_flat;
        }
    } restore_inherit_parent{this, saved_inherit_parent, saved_is_slot, saved_flat_parent};
    // The generated box inherits everything from the element it belongs to and
    // starts as an inline box with no content of its own. `content` is set only
    // by the rules that name this pseudo-element.
    style.display = Display::Inline;
    style.content.clear();
    ComputedStyle pseudo = cascade_pseudo_element(element, which, std::move(style), /*with_user_agent_sheet=*/false);
    // CSS 2.1 §9.7 (`position`) and §9.5.1 (`float`), CSS Display 3 §2.7: an
    // out-of-flow or floated box is **blockified**, and `inline` computes to
    // `block`. `resolve_style` does that for an element once its cascade is
    // over; a generated box's cascade ends here, so it is done here. Without
    // it a `::before` or `::after` with `position: absolute` or `float` stayed
    // `inline`, and an inline box with no text in it is not generated outside
    // a flex or grid container: such a box had none at all
    // (docs/tasks/1106-a-generated-box-with-no-text-that-is-positioned-or-floated-has-no-box.md).
    if (pseudo.is_out_of_flow() || pseudo.is_floated()) {
        if (pseudo.display == Display::Inline || pseudo.display == Display::InlineBlock) {
            pseudo.display = Display::Block;
        } else if (pseudo.display == Display::InlineFlex) {
            pseudo.display = Display::Flex;
        } else if (pseudo.display == Display::InlineGrid) {
            pseudo.display = Display::Grid;
        } else if (pseudo.display == Display::InlineTable) {
            pseudo.display = Display::Table;
        }
    }
    if ((pseudo.is_out_of_flow() || pseudo.is_floated()) && pseudo.inline_outside) pseudo.inline_outside = false;
    // CSS 2.1 §9.7: "if 'position' has the value 'absolute' or 'fixed', the
    // box is absolutely positioned, the computed value of 'float' is 'none'".
    // `resolve_style` does that for an element once its cascade is over; a
    // generated box's cascade ends here, so it is done here. Without it a
    // `::before` or `::after` with `position: absolute; float: left` kept its
    // float: the layout made a band of it and the word beside it moved over,
    // where Chromium 158 leaves the word where it was
    // (docs/tasks/1151-an-absolutely-positioned-box-keeps-its-float.md).
    if (pseudo.is_out_of_flow()) pseudo.float_type = FloatType::None;
    resolve_currentcolor_borders(pseudo);
    return pseudo;
}

ComputedStyle StyleResolver::resolve_backdrop(const std::shared_ptr<Element>& element) const {
    // CSS Positioned Layout 4 §7.2: "Each element rendered in the top layer
    // has a ::backdrop pseudo-element, for which it is the originating
    // element"; the Fullscreen Standard's definition, which Positioned Layout
    // 4 carries, says it "does not inherit from any element and is not
    // inherited from". So the style starts at the initial value of every
    // property, `inherit` has no parent to ask, and the UA sheet's own
    // `::backdrop` rules take part beside the author's.
    ComputedStyle style;
    if (!element) return style;
    const ComputedStyle* saved_inherit_parent = m_inherit_parent;
    const bool saved_is_slot = m_inherit_parent_is_slot;
    const ComputedStyle* saved_flat_parent = m_flat_parent;
    const float saved_em_base = m_em_base;
    m_inherit_parent = nullptr;
    m_inherit_parent_is_slot = false;
    m_flat_parent = nullptr;
    m_em_base = style.font_size;
    struct Restore {
        const StyleResolver* self;
        const ComputedStyle* saved_parent;
        float saved_em;
        bool saved_slot;
        const ComputedStyle* saved_flat;
        ~Restore() {
            self->m_inherit_parent = saved_parent;
            self->m_inherit_parent_is_slot = saved_slot;
            self->m_flat_parent = saved_flat;
            self->m_em_base = saved_em;
        }
    } restore{this, saved_inherit_parent, saved_em_base, saved_is_slot, saved_flat_parent};
    // The UA sheet's `::backdrop` rules are for the element that is in the
    // top layer: the document's modal dialog, the only top layer this engine
    // has. No other element has a backdrop, and `getComputedStyle` answers
    // for one as it answers here (its UA declarations are added for the
    // modal element alone).
    const auto document = element->owner_document();
    const bool in_top_layer = document && document->modal_dialog().get() == element.get();
    return cascade_pseudo_element(element, /*which=*/3, std::move(style), /*with_user_agent_sheet=*/in_top_layer);
}


bool StyleResolver::get_inline_property(const Element& el, const std::string& prop, std::string& out) const {
    std::string style = el.style_attribute_for_cascade();
    if (style.empty()) return false;
    bool found = false;
    std::string want = prop;
    for (char& c: want) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    size_t at = 0;
    while (at < style.size()) {
        size_t semi = style.find(';', at);
        std::string decl = style.substr(at, semi == std::string::npos ? std::string::npos : semi - at);
        size_t colon = decl.find(':');
        if (colon != std::string::npos) {
            std::string name = decl.substr(0, colon);
            std::string val = decl.substr(colon+1);
            // trim
            auto trim = [](std::string s){ size_t a=0; while(a<s.size()&&std::isspace((unsigned char)s[a])) ++a; size_t b=s.size(); while(b>a&&std::isspace((unsigned char)s[b-1])) --b; return s.substr(a,b-a); };
            name = trim(name);
            val = trim(val);
            for (char& c: name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (name == want) { out = val; found = true; }
        }
        if (semi == std::string::npos) break;
        at = semi + 1;
    }
    return found;
}

ContainerType StyleResolver::fast_container_type(const std::shared_ptr<Element>& el) const {
    // Inline style has highest priority (except !important which we ignore for container-type)
    std::string inline_val;
    ContainerType result = ContainerType::Normal;
    bool has_result = false;
    // Check author sheets in order, last wins (approximates cascade without layers/!important)
    // For first phase, container-type is not expected to be set inside a container query, so skipping is correct and breaks recursion.
    for (const auto& sheet : m_author_sheets) {
        for (const auto& rule : sheet.rules) {
            if (!rule.container_queries.empty()) continue;
            if (!rule.media_queries.empty()) {
                bool media_ok = true;
                for (const auto& mq : rule.media_queries) if (!mq.matches(m_viewport_width, m_viewport_height, "screen", device_width(), device_height())) { media_ok=false; break; }
                if (!media_ok) continue;
            }
            // Check if any declaration is container-type/container
            bool has_ct_decl = false;
            for (const auto& d : rule.declarations) if (d.property == "container-type" || d.property == "container") { has_ct_decl = true; break; }
            if (!has_ct_decl) continue;
            // Does the rule match el? A selector carrying the element's id is
            // the quick answer the #820 nest of fourteen `div`s was made fast
            // on; what that cannot say — a class, a type selector, any other
            // way of naming the container — the matcher says (finding 1275).
            for (const auto& sel : rule.selectors) {
                bool match = false;
                for (const auto& part : sel.parts) {
                    if (!part.id.empty() && part.id == el->get_attribute("id")) { match = true; break; }
                }
                if (!match) match = matches_selector(el, sel);
                if (!match) continue;
                // Consider it a match and apply its declarations
                for (const auto& d : rule.declarations) {
                    if (d.property == "container-type") {
                        std::string v = d.value;
                        for (char& c: v) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                        if (v.find("inline-size") != std::string::npos) { result = ContainerType::InlineSize; has_result = true; }
                        else if (v.find("size") != std::string::npos) { result = ContainerType::Size; has_result = true; }
                        else if (v.find("normal") != std::string::npos || v.find("none") != std::string::npos) { result = ContainerType::Normal; has_result = true; }
                    } else if (d.property == "container") {
                        std::string v = d.value;
                        for (char& c: v) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                        if (v.find("inline-size") != std::string::npos) { result = ContainerType::InlineSize; has_result = true; }
                        else if (v.find("size") != std::string::npos) { result = ContainerType::Size; has_result = true; }
                    }
                }
            }
        }
    }
    if (get_inline_property(*el, "container-type", inline_val)) {
        std::string v = inline_val;
        for (char& c: v) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (v.find("inline-size") != std::string::npos) return ContainerType::InlineSize;
        if (v.find("size") != std::string::npos) return ContainerType::Size;
        if (v.find("normal") != std::string::npos || v.find("none") != std::string::npos) return ContainerType::Normal;
        return ContainerType::Normal;
    }
    if (get_inline_property(*el, "container", inline_val)) {
        std::string v = inline_val;
        for (char& c: v) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (v.find("inline-size") != std::string::npos) return ContainerType::InlineSize;
        if (v.find("size") != std::string::npos) return ContainerType::Size;
    }
    if (has_result) return result;
    return ContainerType::Normal;
}

float StyleResolver::fast_width_px(const std::shared_ptr<Element>& el) const {
    // The width the box declares: its inline style first, then the last
    // author rule that names it and declares one.
    std::string declared;
    bool have = false;
    std::string inline_val;
    if (get_inline_property(*el, "width", inline_val)) {
        declared = inline_val;
        have = true;
    } else {
        // Author sheets: last matching width wins
        for (const auto& sheet : m_author_sheets) {
            for (const auto& rule : sheet.rules) {
                if (!rule.container_queries.empty()) continue;
                if (!rule.media_queries.empty()) {
                    bool ok=true; for(auto& mq: rule.media_queries) if(!mq.matches(m_viewport_width,m_viewport_height,"screen",device_width(),device_height())){ ok=false; break; } if(!ok) continue;
                }
                bool has_w=false; for(auto& d: rule.declarations) if(d.property=="width") has_w=true; if(!has_w) continue;
                for (const auto& sel : rule.selectors) {
                    // The id quick answer first, the matcher for what it
                    // cannot say — a class, a type selector, the rest
                    // (finding 1275).
                    bool match = false;
                    for (const auto& part : sel.parts) if(!part.id.empty() && part.id==el->get_attribute("id")) { match = true; break; }
                    if (!match) match = matches_selector(el, sel);
                    if (!match) continue;
                    for(auto& d: rule.declarations) if(d.property=="width"){ declared = d.value; have = true; }
                }
            }
        }
    }
    // A percentage and `auto` resolve against the containing block's own
    // inline size, itself read the same way up the tree, the initial
    // containing block being the viewport. `auto` is the containing block's
    // width: the box's own decoration is not subtracted from it — the row's
    // cases have none (finding 1275).
    const auto containing = [&]() -> float {
        std::shared_ptr<Node> up = el->parent();
        while (up && !up->is_element()) up = up->parent();
        if (!up) return m_viewport_width;
        return fast_width_px(std::dynamic_pointer_cast<Element>(up));
    };
    if (!have) return containing();
    std::string value = declared;
    for (char& c : value) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    value = std::string(css_trim_view(value));
    if (!value.empty() && value.back() == '%') {
        // A percentage of the containing block's width.
        try {
            const float pct = std::stof(value.substr(0, value.size() - 1));
            const float base = containing();
            return (base >= 0.0f) ? base * pct / 100.0f : -1.0f;
        } catch (...) { return -1.0f; }
    }
    if (value.empty() || value == "auto" || value == "normal" || value == "none") return containing();
    float w = parse_length(declared, -1.0f);
    if (w >= 0) return w;
    // try directly parsing px
    try { size_t pos=value.find("px"); if(pos!=std::string::npos){ return std::stof(value.substr(0,pos)); } } catch(...){}
    return -1.0f;
}

float StyleResolver::fast_height_px(const std::shared_ptr<Element>& el) const {
    // The block size the box declares: its inline style first, then the last
    // author rule that names it and declares one. The mirror of
    // `fast_width_px` on the block axis (task 876): a container query's
    // block-axis feature is read against this.
    std::string declared;
    bool have = false;
    std::string inline_val;
    if (get_inline_property(*el, "height", inline_val)) {
        declared = inline_val;
        have = true;
    } else {
        // Author sheets: last matching height wins
        for (const auto& sheet : m_author_sheets) {
            for (const auto& rule : sheet.rules) {
                if (!rule.container_queries.empty()) continue;
                if (!rule.media_queries.empty()) {
                    bool ok=true; for(auto& mq: rule.media_queries) if(!mq.matches(m_viewport_width,m_viewport_height,"screen",device_width(),device_height())){ ok=false; break; } if(!ok) continue;
                }
                bool has_h=false; for(auto& d: rule.declarations) if(d.property=="height") has_h=true; if(!has_h) continue;
                for (const auto& sel : rule.selectors) {
                    bool match = false;
                    for (const auto& part : sel.parts) if(!part.id.empty() && part.id==el->get_attribute("id")) { match = true; break; }
                    if (!match) match = matches_selector(el, sel);
                    if (!match) continue;
                    for(auto& d: rule.declarations) if(d.property=="height"){ declared = d.value; have = true; }
                }
            }
        }
    }
    // A percentage resolves against the containing block's own block size,
    // itself read the same way up the tree, the initial containing block
    // being the viewport -- the mirror of `fast_width_px`'s containing-block
    // walk.
    const auto containing = [&]() -> float {
        std::shared_ptr<Node> up = el->parent();
        while (up && !up->is_element()) up = up->parent();
        if (!up) return m_viewport_height;
        return fast_height_px(std::dynamic_pointer_cast<Element>(up));
    };
    // A block size is definite only when the box declares one. `height:
    // auto` (and what `parse_length` cannot read) leaves it indefinite, and a
    // size query against an indefinite size is one no query container is
    // selected for (CSS Containment 3 §4.2, CSS Conditional 5 §5.4). This
    // differs from `fast_width_px`: an inline size `auto` is the containing
    // block's width (definite for a block box); a block size `auto` is the
    // box's content (indefinite).
    if (!have) return -1.0f;
    std::string value = declared;
    for (char& c : value) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    value = std::string(css_trim_view(value));
    if (!value.empty() && value.back() == '%') {
        try {
            const float pct = std::stof(value.substr(0, value.size() - 1));
            const float base = containing();
            return (base >= 0.0f) ? base * pct / 100.0f : -1.0f;
        } catch (...) { return -1.0f; }
    }
    if (value.empty() || value == "auto" || value == "normal" || value == "none"
        || value == "min-content" || value == "max-content" || value == "fit-content") {
        return -1.0f;
    }
    float h = parse_length(declared, -1.0f);
    if (h >= 0) return h;
    // try directly parsing px
    try { size_t pos=value.find("px"); if(pos!=std::string::npos){ return std::stof(value.substr(0,pos)); } } catch(...){}
    return -1.0f;
}

std::vector<std::string> StyleResolver::fast_container_names(const std::shared_ptr<Element>& el) const {
    // The names of a query container, read the way `fast_container_type`
    // reads its type: the element's own `container-name` or `container`
    // shorthand first, then the author sheets, last match wins.
    const auto names_of = [](std::string_view value, bool shorthand) {
        std::vector<std::string> names;
        if (shorthand) {
            // `container: <name> / <type>`; without the slash it is a type alone.
            const size_t slash = value.find('/');
            if (slash == std::string_view::npos) return names;
            value = value.substr(0, slash);
        }
        for (size_t i = 0; i < value.size();) {
            while (i < value.size() && (css_is_space(value[i]) || value[i] == ',')) ++i;
            const size_t start = i;
            while (i < value.size() && !css_is_space(value[i]) && value[i] != ',') ++i;
            if (i == start) break;
            std::string name(value.substr(start, i - start));
            std::string lower = name;
            for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (lower != "none") names.push_back(std::move(name));
        }
        return names;
    };
    std::string inline_val;
    if (get_inline_property(*el, "container-name", inline_val)) return names_of(inline_val, false);
    if (get_inline_property(*el, "container", inline_val)) return names_of(inline_val, true);
    std::vector<std::string> result;
    for (const auto& sheet : m_author_sheets) {
        for (const auto& rule : sheet.rules) {
            if (!rule.container_queries.empty()) continue;
            if (!rule.media_queries.empty()) {
                bool media_ok = true;
                for (const auto& mq : rule.media_queries) if (!mq.matches(m_viewport_width, m_viewport_height, "screen", device_width(), device_height())) { media_ok = false; break; }
                if (!media_ok) continue;
            }
            bool has_name_decl = false;
            for (const auto& d : rule.declarations) {
                if (d.property == "container-name" || d.property == "container") { has_name_decl = true; break; }
            }
            if (!has_name_decl) continue;
            // The id quick answer, then the matcher — the same two steps
            // `fast_container_type` takes (finding 1275).
            for (const auto& sel : rule.selectors) {
                bool match = false;
                for (const auto& part : sel.parts) {
                    if (!part.id.empty() && part.id == el->get_attribute("id")) { match = true; break; }
                }
                if (!match) match = matches_selector(el, sel);
                if (!match) continue;
                for (const auto& d : rule.declarations) {
                    if (d.property == "container-name") result = names_of(d.value, false);
                    else if (d.property == "container") result = names_of(d.value, true);
                }
            }
        }
    }
    return result;
}

float StyleResolver::query_container_inline_size(const std::shared_ptr<Element>& element, const std::string& name) const {
    if (!element) return -1.0f;
    const Element* key = element.get();
    std::unordered_map<std::string, float>* named = nullptr;
    if (name.empty()) {
        auto it = m_container_inline_cache.find(key);
        if (it != m_container_inline_cache.end()) return it->second;
    } else {
        named = &m_named_container_inline_cache[key];
        auto it = named->find(name);
        if (it != named->end()) return it->second;
    }
    auto parent = element->parent();
    while (parent) {
        if (parent->is_element()) {
            auto raw = std::dynamic_pointer_cast<Element>(parent);
            ContainerType ct = fast_container_type(raw);
            if (ct == ContainerType::InlineSize || ct == ContainerType::Size) {
                // A name filters the query containers to those of that name
                // (CSS Containment 3 §4.4); an unnamed query takes the nearest.
                bool named_ok = name.empty();
                if (!named_ok) {
                    for (const auto& candidate : fast_container_names(raw)) {
                        if (candidate == name) { named_ok = true; break; }
                    }
                }
                if (named_ok) {
                    float w = fast_width_px(raw);
                    float res = (w >= 0 ? w : -1.0f);
                    if (named) (*named)[name] = res;
                    else m_container_inline_cache[key] = res;
                    return res;
                }
            }
        }
        parent = parent->parent();
    }
    if (named) (*named)[name] = -1.0f;
    else m_container_inline_cache[key] = -1.0f;
    return -1.0f;
}

void StyleResolver::query_container_sizes(const std::shared_ptr<Element>& element, const std::string& name,
                                          bool needs_block, float& inline_out, float& block_out) const {
    inline_out = -1.0f;
    block_out = -1.0f;
    if (!element) return;
    const Element* key = element.get();
    const std::string cache_key = name + (needs_block ? "\x01block" : "\x01inline");
    auto cit = m_container_size_cache.find(key);
    if (cit != m_container_size_cache.end()) {
        auto nit = cit->second.find(cache_key);
        if (nit != cit->second.end()) {
            inline_out = nit->second.first;
            block_out = nit->second.second;
            return;
        }
    }
    auto parent = element->parent();
    while (parent) {
        if (parent->is_element()) {
            auto raw = std::dynamic_pointer_cast<Element>(parent);
            ContainerType ct = fast_container_type(raw);
            // A query with a block feature is not answered by an `inline-size`
            // container: it is not a valid query container for it (CSS
            // Conditional 5 §5.4), so an outer `size` one is selected.
            const bool valid = (ct == ContainerType::Size) || (ct == ContainerType::InlineSize && !needs_block);
            if (valid) {
                bool named_ok = name.empty();
                if (!named_ok) {
                    for (const auto& candidate : fast_container_names(raw)) {
                        if (candidate == name) { named_ok = true; break; }
                    }
                }
                if (named_ok) {
                    const float w = fast_width_px(raw);
                    float b = -1.0f;
                    if (needs_block) b = fast_height_px(raw);
                    inline_out = (w >= 0 ? w : -1.0f);
                    block_out = b;
                    m_container_size_cache[key][cache_key] = {inline_out, block_out};
                    return;
                }
            }
        }
        parent = parent->parent();
    }
    m_container_size_cache[key][cache_key] = {-1.0f, -1.0f};
}

bool StyleResolver::has_named_container_ancestor(const std::shared_ptr<Element>& element, const std::string& name) const {
    if (!element || name.empty()) return false;
    auto parent = element->parent();
    while (parent) {
        if (parent->is_element()) {
            auto raw = std::dynamic_pointer_cast<Element>(parent);
            for (const auto& candidate : fast_container_names(raw)) {
                if (candidate == name) return true;
            }
        }
        parent = parent->parent();
    }
    return false;
}

bool StyleResolver::container_queries_match(const std::shared_ptr<Element>& element, const std::vector<ContainerPrelude>& queries) const {
    for (const auto& prelude : queries) {
        if (!prelude.valid) return false;
        bool any = false;
        for (const auto& q : prelude.conditions) {
            // A condition with no query is a name alone: any ancestor that
            // has the name answers it, whatever its `container-type`. One
            // with a query asks for a query container that is valid for every
            // feature in it: the nearest of that name, and none at all when
            // a feature is one this engine cannot evaluate. Either way what
            // is unknown is not true, and a `not` or an `or` does not make
            // it so (CSS Conditional 5 §5.4).
            if (!q.has_condition) {
                if (has_named_container_ancestor(element, q.name)) {
                    any = true;
                    break;
                }
                continue;
            }
            // Whether this condition asks for the block size decides both
            // the selection and what the reader has to read: a block feature
            // is unknown to a reader that has no query container's block size
            // (CSS Conditional 5 §5.4, §6.1).
            const bool needs_block = container_condition_has_block_axis(q.condition);
            if (!container_condition_known(q.condition, needs_block)) continue;
            // The nearest query container valid for every feature of the
            // condition decides it; no such container makes it unknown.
            float container_inline = -1.0f, container_block = -1.0f;
            query_container_sizes(element, q.name, needs_block, container_inline, container_block);
            if (container_inline < 0.0f) continue;
            if (container_condition_result(q.condition, container_inline, /*block_known=*/needs_block,
                                           container_block) == ContainerResult::True) {
                any = true;
                break;
            }
        }
        if (!any) return false;
    }
    return true;
}

// The cascade of one pseudo-element, `which` being 1 `::before`, 2 `::after`
// or 3 `::backdrop`: the rules that name it and match its originating
// element, in cascade order, applied to `style`.
//
// Tiers: 0 UA normal, 1 layered author normal, 2 unlayered author normal,
// 4 unlayered author `!important`, 5 layered author `!important`, 6 UA
// `!important` -- the order of CSS Cascade 5 §6.1 with no user sheet, where
// the UA sheet is asked only for `::backdrop`.
// Phase 1310, CSS Viewport 1 §5.3: every length of a style is stored in the
// pixels the page paints — the declared value times the element's effective
// zoom — so layout works in painted pixels without reading `zoom` anywhere.
// A negative sentinel (`auto`, `normal`, `fit-content`) keeps its sign, a
// percentage is a share and does not scale, `line_height_number` is a
// multiplier, and the translation half of a transform scales with the rest
// of the subtree while the rotation and scale halves do not change.
void scale_lengths(ComputedStyle& s, float factor) {
    if (factor == 1.0f) return;
    auto px = [factor](float& v) { if (v >= 0.0f) v *= factor; };
    auto edges = [&px](EdgeSizes& e) { px(e.top); px(e.right); px(e.bottom); px(e.left); };
    px(s.width); px(s.height);
    px(s.min_width); px(s.max_width); px(s.min_height); px(s.max_height);
    edges(s.margin); edges(s.padding); edges(s.border_width);
    px(s.outline_width); px(s.outline_offset);
    px(s.border_radius);
    px(s.font_size);
    px(s.line_height); // -1 is `normal`, a multiplier is `line_height_number`
    px(s.text_indent); px(s.text_indent_calc);
    px(s.text_decoration_thickness); px(s.text_underline_offset);
    px(s.border_spacing_x); px(s.border_spacing_y);
    px(s.top); px(s.right); px(s.bottom); px(s.left);
    px(s.gap); px(s.flex_basis); // -1 is `auto`
    px(s.column_width);
    px(s.grid_column_gap); px(s.grid_row_gap);
    px(s.calc_parts.width); px(s.calc_parts.height);
    px(s.calc_parts.min_width); px(s.calc_parts.max_width);
    px(s.calc_parts.min_height); px(s.calc_parts.max_height);
    edges(s.calc_parts.margin); edges(s.calc_parts.padding); edges(s.calc_parts.inset);
    px(s.box_shadow.x_offset); px(s.box_shadow.y_offset); px(s.box_shadow.blur);
    for (auto& c : s.background_position_x_layers) if (!c.percent) px(c.value);
    for (auto& c : s.background_position_y_layers) if (!c.percent) px(c.value);
    for (auto& l : s.background_size_layers) {
        if (!l.w.percent && !l.w.auto_size) px(l.w.value);
        if (!l.h.percent && !l.h.auto_size) px(l.h.value);
    }
    // The matrix is parsed from the declared text above this call, so its
    // translation is still in the element's own units (Transforms 1 §2.2).
    s.transform_matrix.e *= factor;
    s.transform_matrix.f *= factor;
}

ComputedStyle StyleResolver::cascade_pseudo_element(const std::shared_ptr<Element>& element, int which,
                                                    ComputedStyle style, bool with_user_agent_sheet) const {
    // Phase 1310: the style handed in is the originating element's, already
    // in painted pixels; a generated box's own declarations are in its own
    // units, so the copy comes back to declared units first and the whole
    // style goes back to painted pixels when the cascade is over, at the
    // originating element's effective zoom (`zoom` does not inherit, and a
    // declaration of it on a generated box is not a thing this engine
    // scales by).
    const float pseudo_effective_zoom = style.effective_zoom;
    if (pseudo_effective_zoom > 0.0f && pseudo_effective_zoom != 1.0f) {
        scale_lengths(style, 1.0f / pseudo_effective_zoom);
        style.effective_zoom = 1.0f;
    }
    struct Matched {
        int tier;
        int layer_key;
        Specificity spec;
        int order;
        const Declaration* decl;
    };
    std::vector<Matched> matched;
    int order = 0;
    // The specificity of `sel` for this element. One whose specificity is not
    // fixed has each of its functional pseudo-classes asked of its argument
    // list here, as `match_selector_impl` asks for the element's own rules.
    // Every pseudo-element is answered this way, `::before` and `::after`
    // beside `::backdrop` (Phase 799; before it they kept the parser's static
    // count, in which each of these is one class).
    //
    // Selectors 4 §17: "The specificity of an :is(), :not(), or :has()
    // pseudo-class is replaced by the specificity of the most specific complex
    // selector in its selector list argument" -- matched or not, so `:is(em,
    // #foo)` is (1,0,0) on an `em`. `:where()` is replaced by zero. CSS
    // Shadow 1 §3.1: "The specificity of :host() is that of a pseudo-class,
    // plus the specificity of its argument", which is the one that keeps the
    // class the static count gave it.
    auto specificity_of = [&](const Selector& sel) {
        bool any = sel.any_dynamic_specificity;
        for (const auto& part : sel.parts) {
            if (part.has_dynamic_specificity) any = true;
            for (const auto& pc : part.pseudo_classes) {
                if (pc.name == "host" && pc.compiled_arg) any = true;
            }
        }
        if (!any) return sel.specificity();
        Specificity total;
        for (const auto& part : sel.parts) {
            Specificity s = part.specificity();
            for (const auto& pc : part.pseudo_classes) {
                // `:where()` adds nothing, and the static count already says so.
                if (!pc.compiled_arg || pc.name == "where") continue;
                // `:host()`'s argument is in part.specificity() already (Shadow 1 §3.1).
                if (pc.name == "host") continue;
                const long packed = pc.compiled_arg->most_specific();
                if (packed < 0) continue;
                // The class the static count gave the pseudo-class goes for
                // `:is()`, `:not()` and `:has()`, and stays for `:host()`.
                if (pc.name != "host") --s.classes;
                s.ids += static_cast<int>(packed / 1000000L);
                s.classes += static_cast<int>((packed / 1000L) % 1000L);
                s.tags += static_cast<int>(packed % 1000L);
            }
            total.ids += s.ids;
            total.classes += s.classes;
            total.tags += s.tags;
        }
        return total;
    };
    auto take = [&](const StyleSheet& sheet, bool user_agent, bool document_sheet) {
        for (const auto& rule : sheet.rules) {
            bool media_matches = true;
            for (const auto& mq : rule.media_queries) {
                if (!mq.matches(m_viewport_width, m_viewport_height, "screen", device_width(), device_height())) { media_matches = false; break; }
            }
            if (!media_matches) continue;
            if (!container_queries_match(element, rule.container_queries)) continue;
            for (const auto& sel : rule.selectors) {
                // Only a selector that names this pseudo-element can style it,
                // and only the last part's pseudo-element counts: `a::before b`
                // is not a selector for `b`'s before box.
                if (document_sheet && has_top_level_host_pseudo(sel)) continue;
                if (!matches_selector_for_pseudo(element, sel, which)) continue;
                const int lrank = layer_rank(rule.layer_name);
                const Specificity spec = specificity_of(sel);
                for (const auto& decl : rule.declarations) {
                    int tier = 2, lkey = 0;
                    if (user_agent) {
                        tier = decl.important ? 6 : 0;
                    } else if (!decl.important) {
                        tier = (lrank >= 0) ? 1 : 2;
                        lkey = (lrank >= 0) ? lrank : 0;
                    } else {
                        tier = (lrank < 0) ? 4 : 5;
                        lkey = (lrank < 0) ? 0 : -lrank;
                    }
                    matched.push_back({tier, lkey, spec, order++, &decl});
                }
            }
        }
    };
    if (with_user_agent_sheet) take(m_ua_sheet, true, false);
    ShadowRoot* shadow_scope = nullptr;
    auto curr_p = element->parent();
    while (curr_p) {
        if (curr_p->is_document_fragment()) {
            shadow_scope = dynamic_cast<ShadowRoot*>(curr_p.get());
            if (shadow_scope) break;
        }
        curr_p = curr_p->parent();
    }
    if (shadow_scope) {
        for (const auto& sheet : shadow_scope->parsed_stylesheets()) take(sheet, false, false);
    } else {
        for (const auto& sheet : m_author_sheets) take(sheet, false, true);
    }

    std::stable_sort(matched.begin(), matched.end(), [](const Matched& a, const Matched& b) {
        if (a.tier != b.tier) return a.tier < b.tier;
        if (a.layer_key != b.layer_key) return a.layer_key < b.layer_key;
        if (a.spec.ids != b.spec.ids) return a.spec.ids < b.spec.ids;
        if (a.spec.classes != b.spec.classes) return a.spec.classes < b.spec.classes;
        if (a.spec.tags != b.spec.tags) return a.spec.tags < b.spec.tags;
        return a.order < b.order;
    });
    // The writing mode this pseudo's own declarations end with, known before
    // they are replayed: a logical size takes its axis from that whichever
    // order the two were declared in (`apply_longhand`).
    std::vector<const Declaration*> pseudo_declarations;
    pseudo_declarations.reserve(matched.size());
    for (const auto& m : matched) pseudo_declarations.push_back(m.decl);
    const WritingModeScope pseudo_writing_mode(m_cascade_writing_mode,
                                               last_writing_mode(pseudo_declarations, style.writing_mode));
    for (const auto& m : matched) {
        if (m.decl->property == "content") {
            // Pseudo elements need the originating element for `attr()` (Phase 364).
            style.content_raw = m.decl->value;
            style.content = evaluate_content(m.decl->value, element.get(), style.custom_properties);
        } else {
            apply_declaration(style, m.decl->property, m.decl->value);
        }
    }
    // CSS Transforms 1 §3: a transform other than `none` paints the box
    // transformed. `resolve_style` turns the declared `transform` into
    // `transform_matrix` once an element's cascade is over; a pseudo-element's
    // cascade ends here, and until it did the same here the painter found the
    // identity matrix on every generated box, so the box was painted where it
    // would stand without a transform and a block-level one painted no picture
    // (docs/tasks/1106-a-generated-box-that-has-a-transform-paints-no-picture.md).
    resolve_transform_matrix(style);
    resolve_currentcolor_borders(style);
    // Phase 1310: back to the originating element's painted pixels, with
    // this box's declarations scaled by them (the entry above divided).
    style.effective_zoom = pseudo_effective_zoom;
    scale_lengths(style, pseudo_effective_zoom);
    return style;
}

ComputedStyle StyleResolver::resolve_style(const std::shared_ptr<Element>& element, const ComputedStyle* parent_style,
                                           const ComputedStyle* flat_parent) const {
    if (!parent_style && element) {
        auto p = element->parent();
        if (p && p->is_element()) {
            std::vector<std::shared_ptr<Element>> ancestors;
            while (p && p->is_element()) {
                ancestors.push_back(std::static_pointer_cast<Element>(p));
                p = p->parent();
            }
            ComputedStyle inherited;
            for (std::size_t i = ancestors.size(); i > 0; --i) {
                inherited = resolve_style(ancestors[i - 1], i == ancestors.size() ? nullptr : &inherited);
            }
            return resolve_style(element, &inherited);
        }
        m_depth_cache.clear();
        m_desc_prefix_cache.clear();
        m_depth_cache[element.get()] = 0;
    } else if (parent_style && element) {
        auto p = element->parent();
        if (p && p->is_element()) {
            auto dit = m_depth_cache.find(static_cast<const Element*>(p.get()));
            if (dit != m_depth_cache.end()) {
                m_depth_cache[element.get()] = dit->second + 1;
            }
        }
    }

    // `inherit` takes its value from the parent. Restored on every return, since
    // the ancestor walk above recurses into this function.
    const ComputedStyle* saved_inherit_parent = m_inherit_parent;
    const bool saved_is_slot = m_inherit_parent_is_slot;
    const ComputedStyle* saved_flat_parent = m_flat_parent;
    m_inherit_parent = parent_style;
    m_inherit_parent_is_slot = element && inherits_from_a_slot(*element);
    m_flat_parent = flat_parent;
    struct RestoreInheritParent {
        const StyleResolver* self;
        const ComputedStyle* saved;
        bool saved_slot;
        const ComputedStyle* saved_flat;
        ~RestoreInheritParent() {
            self->m_inherit_parent = saved;
            self->m_inherit_parent_is_slot = saved_slot;
            self->m_flat_parent = saved_flat;
        }
    } restore_inherit_parent{this, saved_inherit_parent, saved_is_slot, saved_flat_parent};

    ComputedStyle style;
    // HTML's table-cell padding is a presentational hint, not a UA-origin
    // declaration: an author `revert` removes it. A table's legacy
    // `cellpadding` replaces the default; an empty attribute keeps 1px.
    if (element) {
        if (const auto padding = table_cell_padding_hint(*element)) style.padding = EdgeSizes(*padding);
    }
    // HTML rendering default, not an unconditional layout-tree exclusion:
    // author display declarations can override it, and an SVG element named
    // dialog is not an HTML dialog. Presence (even open="false") means open.
    if (element && !element->is_foreign() && element->tag_name() == "dialog") {
        style.display = element->has_attribute("open") ? Display::Block : Display::None;
    }
    // Relative (em/ex/ch) lengths resolve against the inherited font size.
    // Relative (em/ex/ch) lengths resolve against the inherited font size,
    // in this element's own units: the parent's style holds painted pixels
    // (Phase 1310), and the whole style is multiplied by the effective zoom
    // once the cascade is over, so the basis comes back to declared units
    // here first.
    m_em_base = parent_style && parent_style->effective_zoom > 0.0f
                    ? parent_style->font_size / parent_style->effective_zoom
                    : (parent_style ? parent_style->font_size : 16.0f);

    // Inherit properties from parent
    if (parent_style) {
        style.color = parent_style->color;
        style.dark_color_scheme = parent_style->dark_color_scheme;
        style.font_size = parent_style->font_size;
        style.font_weight = parent_style->font_weight;
        style.font_style = parent_style->font_style;
        // The angle of an `oblique` is part of the property and inherits with
        // it (CSS Fonts 4 §2.3): a `<span>` in an `oblique 30deg` box leans by
        // 30deg, and one that kept the 14deg default would lean differently
        // from the text on either side of it (Phase 1329).
        style.font_style_oblique_stated = parent_style->font_style_oblique_stated;
        style.font_style_oblique_deg = parent_style->font_style_oblique_deg;
        style.font_kerning = parent_style->font_kerning;
        style.letter_spacing_px = parent_style->letter_spacing_px;
        style.word_spacing_px = parent_style->word_spacing_px;
        style.font_stretch = parent_style->font_stretch;
        style.font_variant_ligatures = parent_style->font_variant_ligatures;
        style.font_variant_caps = parent_style->font_variant_caps;
        style.font_feature_lig_enable = parent_style->font_feature_lig_enable;
        style.font_feature_lig_disable = parent_style->font_feature_lig_disable;
        style.font_feature_caps_enable = parent_style->font_feature_caps_enable;
        style.font_feature_caps_disable = parent_style->font_feature_caps_disable;
        if (!parent_style->font_family.empty()) style.font_family = parent_style->font_family;
        // Guarded like `font_family` above: a string assignment on every
        // resolution for the usual empty language is work nothing reads.
        // `style` starts with no language, so an empty parent leaves it so.
        if (!parent_style->lang.empty()) style.lang = parent_style->lang;
        style.text_align = parent_style->text_align;
        // `list-style-type` inherits (CSS Lists 3): an `ol` carries `decimal`
        // from the sheet and its items carry it from the `ol`.
        style.list_style_type = parent_style->list_style_type;
        style.text_indent = parent_style->text_indent;
        style.text_indent_percent = parent_style->text_indent_percent;
        style.text_indent_calc = parent_style->text_indent_calc;
        style.text_underline_position = parent_style->text_underline_position;
        style.text_underline_offset_kind = parent_style->text_underline_offset_kind;
        style.text_underline_offset = parent_style->text_underline_offset;
        style.direction = parent_style->direction;
        style.writing_mode = parent_style->writing_mode;
        style.white_space = parent_style->white_space;
        style.word_break_all = parent_style->word_break_all;
        style.overflow_wrap_anywhere = parent_style->overflow_wrap_anywhere;
        style.overflow_wrap_break_word = parent_style->overflow_wrap_break_word;
        style.visibility = parent_style->visibility;
        if (!parent_style->custom_properties.empty()) style.custom_properties = parent_style->custom_properties;
        // empty-cells and caption-side inherit per CSS 2.1 17.5.1.2 and 17.4.1.
        style.empty_cells = parent_style->empty_cells;
        style.caption_side = parent_style->caption_side;
        // `quotes` inherits with its pairs (CSS Generated Content 3 S2.4,
        // Phase 1751): a descendant's generated content inserts the pairs
        // its ancestor declared unless it declares its own.
        style.quotes = parent_style->quotes;
        style.quotes_none = parent_style->quotes_none;
        if (parent_style->line_height_number >= 0.0f) {
            // A declared multiplier is inherited as a multiplier.
            style.line_height_number = parent_style->line_height_number;
        } else if (parent_style->line_height >= 0.0f) {
            // A declared length or percentage is inherited as a length.
            style.line_height = parent_style->line_height;
        }
        // `unicode-bidi` does not inherit, but an override does reach every
        // character of its subtree: rule X4 forced their direction when the
        // ancestor's RLO/LRO was seen, and no child can cancel it by declaring
        // `normal` — so the override is seeded here, before the matched rules
        // are applied, and a declaration on the child wins over the seed.
        // Only the override values seed: isolate and embed are about where the
        // *element's own* content is wrapped, which the fragment pass reads
        // off the element that declared them.
        if (parent_style->unicode_bidi == UnicodeBidi::BidiOverride ||
            parent_style->unicode_bidi == UnicodeBidi::IsolateOverride) {
            style.unicode_bidi = parent_style->unicode_bidi;
        }
        // Phase 1310: the copy above is in the parent's painted pixels, and
        // the declarations applied below are in this element's own units, so
        // the inherited lengths come back to declared units here. Everything
        // is multiplied by this element's effective zoom once the cascade is
        // over, which puts the inherited values back where the parent's
        // effective zoom left them and scales the declarations by this
        // element's own.
        if (parent_style->effective_zoom > 0.0f && parent_style->effective_zoom != 1.0f) {
            const float inv = 1.0f / parent_style->effective_zoom;
            style.font_size *= inv;
            style.text_indent *= inv;
            style.text_indent_calc *= inv;
            style.text_underline_offset *= inv;
            if (style.line_height >= 0.0f) style.line_height *= inv;
        }
    }

    struct MatchedRule {
        int tier;       // 0: UA, 1: layered normal, 2: unlayered normal, 4: unlayered !important, 5: layered !important
        int layer_key;  // normal: rank ascending; !important: -rank ascending (earlier layers win)
        Specificity spec;
        int order;
        const Declaration* decl;
        // True for a `:host` rule of the element's own shadow tree (CSS Scoping 1
        // §3.3): the tree context is compared before the tier and the layer.
        bool from_host_tree{false};
        // True for a `::part()` rule of the host's tree, an outer context to
        // the element's own (CSS Shadow Parts §3): for a normal declaration it
        // wins over the shadow's rules, for `!important` it loses to them.
        bool from_outer_tree{false};
    };
    std::vector<MatchedRule> matched;

    // 1. User Agent Stylesheet
    int order = 0;
    for (const auto& rule : m_ua_sheet.rules) {
        for (const auto& sel : rule.selectors) {
            if (matches_selector(element, sel)) {
                for (const auto& decl : rule.declarations) {
                    matched.push_back({0, 0, Specificity{0, 0, 0}, order++, &decl});
                }
            }
        }
    }

    // Presentational hints follow the UA sheet but precede even the first
    // author layer. Keep their declarations alive through the cascade.
    std::vector<Declaration> table_hints;
    for (const auto& [property, value] : table_legacy_hints(*element)) {
        table_hints.push_back({property, value, false});
    }
    for (const auto& hint : table_hints) {
        matched.push_back({1, std::numeric_limits<int>::min(), Specificity{0, 0, 0}, order++, &hint});
    }

    // 2. Author Stylesheets or Scoped Shadow Root Stylesheets
    ShadowRoot* shadow_scope = nullptr;
    auto curr_p = element->parent();
    while (curr_p) {
        if (curr_p->is_document_fragment()) {
            shadow_scope = dynamic_cast<ShadowRoot*>(curr_p.get());
            if (shadow_scope) break;
        }
        curr_p = curr_p->parent();
    }

    if (shadow_scope) {
        // Scoped styling: Only stylesheets defined within this ShadowRoot match
        for (const auto& sheet : shadow_scope->parsed_stylesheets()) {
            for (const auto& rule : sheet.rules) {
                bool media_matches = true;
                for (const auto& mq : rule.media_queries) {
                    if (!mq.matches(m_viewport_width, m_viewport_height, "screen", device_width(), device_height())) {
                        media_matches = false;
                        break;
                    }
                }
                if (!media_matches) continue;
                if (!container_queries_match(element, rule.container_queries)) continue;
                for (const auto& sel : rule.selectors) {
                    Specificity spec;
                    if (match_selector_impl(element, sel, &spec)) {
                        for (const auto& decl : rule.declarations) {
                            matched.push_back({decl.important ? 4 : 2, 0, spec, order++, &decl});
                        }
                    }
                }
            }
        }
    } else {
        // Light DOM: retrieve possible author selectors by their rightmost
        // simple selector, then run the full selector matcher on that smaller
        // candidate set. Candidate sorting preserves stylesheet source order.
        for (const auto& candidate : indexed_candidates(element)) {
            const auto& rule = m_author_sheets[candidate.sheet_index].rules[candidate.rule_index];
            bool media_matches = true;
            for (const auto& mq : rule.media_queries) {
                if (!mq.matches(m_viewport_width, m_viewport_height, "screen", device_width(), device_height())) {
                    media_matches = false;
                    break;
                }
            }
            if (!media_matches) continue;
            if (!container_queries_match(element, rule.container_queries)) continue;

            const auto& sel = rule.selectors[candidate.selector_index];
            if (has_top_level_host_pseudo(sel)) continue;
            Specificity spec;
            if (match_selector_impl(element, sel, &spec)) {
                const int rank = layer_rank(rule.layer_name);
                for (const auto& decl : rule.declarations) {
                    int tier = 0;
                    int lkey = 0;
                    if (!decl.important) {
                        tier = (rank >= 0) ? 1 : 2;
                        lkey = (rank >= 0) ? rank : 0;
                    } else {
                        tier = (rank < 0) ? 4 : 5;
                        lkey = (rank < 0) ? 0 : -rank;
                    }
                    matched.push_back({tier, lkey, spec, order++, &decl});
                }
            }
        }

        // Host element styling: If element has a shadow root, match :host rules from shadow stylesheets
        if (element->shadow_root()) {
            for (const auto& sheet : element->shadow_root()->parsed_stylesheets()) {
                for (const auto& rule : sheet.rules) {
                    bool media_matches = true;
                    for (const auto& mq : rule.media_queries) {
                        if (!mq.matches(m_viewport_width, m_viewport_height, "screen", device_width(), device_height())) {
                            media_matches = false;
                            break;
                        }
                    }
                    if (!media_matches) continue;
                    if (!container_queries_match(element, rule.container_queries)) continue;
                    for (const auto& sel : rule.selectors) {
                        Specificity spec;
                        if (match_selector_impl(element, sel, &spec)) {
                            for (const auto& decl : rule.declarations) {
                                matched.push_back({decl.important ? 4 : 2, 0, spec, order++, &decl, true});
                            }
                        }
                    }
                }
            }
        }
    }

    // `::part(name)` (CSS Shadow Parts §3): a rule of the host's own tree,
    // written `host::part(name)`, styles the element of this shadow tree
    // whose `part` names `name`, when the host matches what precedes the
    // `::part`. It is an outer context to the element's own rules: its
    // normal declarations beat them whatever their specificity, and its
    // `!important` ones lose to them (CSS Scoping 1 §3.3).
    if (shadow_scope && element->has_attribute("part")) {
        // One pass per level: the element's own names in its host's tree, then
        // the names `exportparts` gives them in each tree above (CSS Shadow
        // Parts §4). Every level is an outer context to the element.
        for (const ShadowPartLevel& level : shadow_part_levels(*element)) {
            const std::shared_ptr<Element>& host = level.host;
            if (host) {
                const std::vector<std::string>& wanted = level.names;
            // The host's tree decides which sheets speak: its shadow root,
            // or the document's sheets when the host is in the document.
            ShadowRoot* host_scope = nullptr;
            for (auto p = host->parent(); p && !host_scope; p = p->parent()) {
                if (p->is_document_fragment()) host_scope = dynamic_cast<ShadowRoot*>(p.get());
            }
            const std::vector<StyleSheet>& outer = host_scope ? host_scope->parsed_stylesheets() : m_author_sheets;
            for (const auto& sheet : outer) {
                for (const auto& rule : sheet.rules) {
                    bool media_matches = true;
                    for (const auto& mq : rule.media_queries) {
                        if (!mq.matches(m_viewport_width, m_viewport_height, "screen", device_width(), device_height())) {
                            media_matches = false;
                            break;
                        }
                    }
                    if (!media_matches) continue;
                    if (!container_queries_match(host, rule.container_queries)) continue;
                    for (const auto& sel : rule.selectors) {
                        std::string name;
                        if (!part_name_of(sel, name)) continue;
                        if (std::find(wanted.begin(), wanted.end(), name) == wanted.end()) continue;
                        Specificity spec;
                        if (!matches_part_of_host(host, sel, &spec)) continue;
                        const int rank = layer_rank(rule.layer_name);
                        for (const auto& decl : rule.declarations) {
                            int tier = 0;
                            int lkey = 0;
                            if (!decl.important) {
                                tier = (rank >= 0) ? 1 : 2;
                                lkey = (rank >= 0) ? rank : 0;
                            } else {
                                tier = (rank < 0) ? 4 : 5;
                                lkey = (rank < 0) ? 0 : -rank;
                            }
                            matched.push_back({tier, lkey, spec, order++, &decl, false, true});
                        }
                    }
                }
            }
        }
        }
    }

    // Stable sort by origin and importance, tree context, cascade tier (layer),
    // layer order, specificity, then source order. Context comes before the
    // layer and specificity (CSS Cascade 5 §6.1, CSS Scoping 1 §3.3): for normal
    // declarations the outer tree wins, for !important the inner tree wins. The
    // host rules are the only ones with from_host_tree set, so every other rule
    // compares as it always did.
    std::stable_sort(matched.begin(), matched.end(), [](const MatchedRule& a, const MatchedRule& b) {
        auto bucket = [](int tier) { return tier == 0 ? 0 : (tier >= 4 ? 2 : 1); };
        const int ba = bucket(a.tier), bb = bucket(b.tier);
        if (ba != bb) return ba < bb;
        // The tree context: a `:host` rule of the element's own tree ranks
        // below the element's own rules for a normal declaration and above
        // them for `!important`; a `::part()` rule of the host's tree ranks
        // the other way round.
        const bool important = ba == 2;
        const auto context = [important](const MatchedRule& m) {
            if (m.from_host_tree) return important ? 2 : 0;
            if (m.from_outer_tree) return important ? 0 : 2;
            return 1;
        };
        if (context(a) != context(b)) return context(a) < context(b);
        if (a.tier != b.tier) return a.tier < b.tier;
        if (a.layer_key != b.layer_key) return a.layer_key < b.layer_key;
        if (a.spec == b.spec) return a.order < b.order;
        return a.spec < b.spec;
    });

    std::vector<const Declaration*> normal_author;
    std::vector<const Declaration*> important_author;
    // Parallel to the two above: whether that declaration came from the
    // user-agent sheet. `matched` is already in origination order, and it is
    // the UA tier (0) that carries the sheet's defaults (Phase 1070).
    std::vector<bool> normal_author_from_ua;
    std::vector<bool> important_author_from_ua;
    for (const auto& m : matched) {
        if (m.decl->important) {
            important_author.push_back(m.decl);
            important_author_from_ua.push_back(m.tier == 0);
        } else {
            normal_author.push_back(m.decl);
            normal_author_from_ua.push_back(m.tier == 0);
        }
    }

    // 3. Inline style attribute
    std::vector<Declaration> inline_declarations;
    std::string inline_style = element->style_attribute_for_cascade();
    if (!inline_style.empty()) {
        std::string dummy_css = "* { " + inline_style + " }";
        auto sheet = CssParser::parse(dummy_css);
        for (const auto& r : sheet.rules) {
            for (const auto& d : r.declarations) inline_declarations.push_back(d);
        }
    }
    std::vector<const Declaration*> normal_inline;
    std::vector<const Declaration*> important_inline;
    for (const auto& d : inline_declarations) {
        (d.important ? important_inline : normal_inline).push_back(&d);
    }

    // CSS Cascade 5 §7.1: `revert` rolls the property back to the last
    // declaration for it in an *earlier origin* -- here, the user-agent sheet
    // -- and only to its initial value when that origin never mentioned it.
    // A `div` is a block because the user-agent sheet says so, not because
    // `display`'s initial value is a block, and `all: revert` is exactly what
    // a page writes to give a subtree back its default look. The landing
    // session caught the difference (finding 817).
    //
    // One value per covered property, the winning one, in the order the sheet
    // writes them, so a later UA rule still wins over an earlier one.
    // The sheet writes shorthands (`h1 { margin: 16px 0 }`), and `revert`
    // answers a *longhand*, so each shorthand is expanded here into the
    // longhands it sets. Without this a `margin-top` under `all: revert` found
    // nothing in the map and took the initial value, which is why the margins
    // read back and were not laid out (finding 893, the landing session's
    // first point).
    std::unordered_map<std::string, std::string> ua_values;
    std::vector<std::string> ua_order;
    auto remember = [&](const std::string& property, const std::string& value) {
        if (property.rfind("--", 0) == 0) return;
        if (ua_values.find(property) == ua_values.end()) ua_order.push_back(property);
        ua_values[property] = value;
    };
    for (const auto& m : matched) {
        if (m.tier != 0) continue;
        const std::string& property = m.decl->property;
        if (property.rfind("--", 0) == 0) continue;
        std::vector<std::pair<std::string, std::string>> parts;
        if (expand_shorthand(property, m.decl->value, parts) && !parts.empty()) {
            for (const auto& [longhand, longhand_value] : parts) remember(longhand, longhand_value);
            // The shorthand itself is kept too, for a `revert` asked of it.
            remember(property, m.decl->value);
        } else {
            remember(property, m.decl->value);
        }
    }

    std::vector<const Declaration*> cascade_order;
    cascade_order.insert(cascade_order.end(), normal_author.begin(), normal_author.end());
    cascade_order.insert(cascade_order.end(), normal_inline.begin(), normal_inline.end());
    cascade_order.insert(cascade_order.end(), important_author.begin(), important_author.end());
    cascade_order.insert(cascade_order.end(), important_inline.begin(), important_inline.end());

    // Whether the top margin the cascade will leave on the element is the
    // user-agent sheet's own default or a page's declaration. The last
    // declaration standing for the top margin wins, exactly as it does when
    // the block is replayed below; a shorthand that names the top edge counts
    // as naming it, and `revert` puts the sheet's value back, so it reads as
    // the sheet's again. The quirks-mode paragraph rule asks this instead of
    // scanning the `style` attribute, which missed a stylesheet, a space
    // before the colon, uppercase, and a nested child (Phase 1070).
    style.margin_top_from_user_agent = [&]() {
        bool from_ua = false;
        auto note = [&](const Declaration* declaration, bool user_agent) {
            const std::string& property = declaration->property;
            if (property == "margin-top" || property == "margin-block-start" ||
                property == "margin-block" || property == "margin") {
                from_ua = user_agent;
            }
        };
        for (size_t i = 0; i < normal_author.size(); ++i) note(normal_author[i], normal_author_from_ua[i]);
        for (const auto* declaration : normal_inline) note(declaration, false);
        for (size_t i = 0; i < important_author.size(); ++i) note(important_author[i], important_author_from_ua[i]);
        for (const auto* declaration : important_inline) note(declaration, false);
        return from_ua;
    }();

    // Whether an author ever mentioned `direction` or `unicode-bidi`. The `dir`
    // attribute hint below applies only when none did, so `direction: inherit`
    // — which `apply_longhand` answers by keeping the value already copied from
    // the parent, with no parent of its own to look up — still wins over the
    // element's own attribute, as an author declaration should.
    bool direction_declared = false;
    bool unicode_bidi_declared = false;
    for (const auto* declaration : cascade_order) {
        if (declaration->property == "direction") direction_declared = true;
        else if (declaration->property == "unicode-bidi") unicode_bidi_declared = true;
        if (direction_declared && unicode_bidi_declared) break;
    }

    // The writing mode this element's cascade ends with, known before it is
    // replayed: `inline-size: 50px; writing-mode: vertical-rl` and the reverse
    // order lay out the same, as Chromium 158 does (`apply_longhand`).
    const WritingModeScope writing_mode_scope(m_cascade_writing_mode,
                                              last_writing_mode(cascade_order, style.writing_mode));

    // Custom properties first so font-size: var(--...) works, then font-size
    // so em/ex/ch lengths elsewhere on the element resolve against its own
    // computed font size while font-size resolves against the inherited one.
    auto sets_font_size = [](const std::string& prop) {
        return prop == "font-size" || prop == "font";
    };
    std::vector<const Declaration*> scheme_decls;
    std::vector<const Declaration*> color_decls;
    std::vector<const Declaration*> font_decls;
    for (const auto* declaration : cascade_order) {
        if (declaration->property.rfind("--", 0) == 0) {
            apply_declaration(style, declaration->property, declaration->value);
        } else if (declaration->property == "color-scheme") {
            scheme_decls.push_back(declaration);
        } else if (declaration->property == "color") {
            color_decls.push_back(declaration);
        } else if (sets_font_size(declaration->property)) {
            font_decls.push_back(declaration);
        }
    }
    // Font size first — and *only* font size. `em`, `ex` and `ch` elsewhere on
    // the element resolve against its own computed size, so the size has to be
    // known before the rest of the block is applied; nothing else about the
    // `font` shorthand has to be.
    //
    // This used to apply the whole shorthand here, which put every longhand it
    // names ahead of the rest of the block: a `font-family` written after a
    // `font` lost to it, and the properties the shorthand resets to their
    // initial values — `font-kerning` is one — could not be set back by a
    // declaration written before it either. Source order is the cascade's
    // first rule after importance, so the block is replayed in order below and
    // the shorthand takes its turn in the sequence it was written in.
    // What the element inherits, taken before any of the passes below writes
    // to the style: `font_decls` applies the block's own `font-size` first, so
    // a copy taken after it is the block's value and not the parent's --
    // which is why `font-size: 30px; all: unset` kept its 30px (finding 893,
    // the landing session's third point).
    const Color inherited_color = style.color;
    const float inherited_font_size = style.font_size;
    const std::string inherited_font_family = style.font_family;
    const FontKerning inherited_font_kerning = style.font_kerning;
    const float inherited_letter_spacing = style.letter_spacing_px;
    const float inherited_word_spacing = style.word_spacing_px;
    const float inherited_font_stretch = style.font_stretch;
    const uint8_t inherited_font_variant_ligatures = style.font_variant_ligatures;
    const FontVariantCaps inherited_font_variant_caps = style.font_variant_caps;
    const uint8_t inherited_font_feature_lig_enable = style.font_feature_lig_enable;
    const uint8_t inherited_font_feature_lig_disable = style.font_feature_lig_disable;
    const uint8_t inherited_font_feature_caps_enable = style.font_feature_caps_enable;
    const uint8_t inherited_font_feature_caps_disable = style.font_feature_caps_disable;
    // Reverting an inherited font property with no UA declaration inherits
    // from the parent; `initial` would instead discard that inherited value.
    auto revert_font_longhand = [&](const char* name) {
        const auto found = ua_values.find(name);
        apply_longhand(style, name, found == ua_values.end() ? "inherit" : found->second);
    };
    auto is_font_revert = [](const std::string& raw) {
        std::string value(css_trim_view(raw));
        for (char& c : value) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return value == "revert";
    };
    auto resolve_font_value = [&](const std::string& raw) {
        if (!css_holds_variable_call(raw)) return raw;
        // A custom property's bare CSS-wide keyword is not literal text:
        // `initial` makes it guaranteed-invalid, while `inherit` and `unset`
        // select the parent's value. Treat author `revert` likewise when the
        // UA origin has no custom property. An invalid font at computed-value
        // time has the inherited value, even over a UA or earlier author font.
        auto properties = style.custom_properties;
        for (auto it = properties.begin(); it != properties.end();) {
            std::string keyword(css_trim_view(it->second));
            for (char& c : keyword) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (keyword == "initial") {
                it = properties.erase(it);
            } else if (keyword == "inherit" || keyword == "unset" || keyword == "revert") {
                const auto* p = m_inherit_parent;
                const auto found = p ? p->custom_properties.find(it->first) : properties.end();
                if (!p || found == p->custom_properties.end() || css_trim_view(found->second) == "initial")
                    it = properties.erase(it);
                else { it->second = found->second; ++it; }
            } else {
                ++it;
            }
        }
        bool invalid = false;
        std::string value = resolve_var_functions(raw, properties, 0, &invalid);
        return (invalid || css_trim_view(value).empty()) ? std::string("inherit") : value;
    };
    for (const auto* declaration : font_decls) {
        const std::string value = resolve_font_value(declaration->value);
        if (is_font_revert(value)) {
            revert_font_longhand("font-size");
            continue;
        }
        std::vector<std::pair<std::string, std::string>> longhands;
        if (expand_shorthand(declaration->property, value, longhands)) {
            for (const auto& [longhand, longhand_value] : longhands) {
                if (longhand == "font-size") apply_longhand(style, longhand, longhand_value);
            }
        } else if (declaration->property == "font-size") {
            apply_longhand(style, "font-size", value);
        }
    }
    if (element->tag_name() == "html") {
        m_root_font_size = style.font_size;
    }
    m_em_base = style.font_size;
    const bool inherited_dark_color_scheme = style.dark_color_scheme;
    // ...and then the block in source order, once, with the size left out of it
    // because it has just been settled above. Everything else about a `font`
    // shorthand travels with it, so the shorthand lands where it was written
    // rather than at the front of the block.
    // The declarations written after `at` that name `name`, applied in their
    // own order. `color`, `color-scheme` and `font-size` are settled *above*
    // the loop below, which then skips them, so a declaration in the loop
    // that resets them -- `all`, and the `font` shorthand for `font-size` --
    // has to put back the ones written after it. The ones before it have
    // already lost, which is the cascade's rule (finding 817).
    // `revert` (and `revert-layer`, which with one origin group lands in the
    // same place) answers with the user-agent sheet's declaration for the
    // property, or its initial value when that sheet has none.
    //
    // A logical margin or padding is a spelling of the physical side it
    // names (CSS Logical 1 §4), and the sheet writes `margin-top` and never
    // `margin-block-start`: a CSS-wide keyword asked of the logical name is
    // answered for the side, the same answer the keyword gets asked of the
    // physical longhand (the trial note 7762769115 in #1150: `all: revert`
    // kept a list's margins and its indent on both references and rolled
    // the logical name back to a property of its own here, whose 0 was
    // then written over the side).
    auto side_name = [&](const std::string& name) {
        if (name == "-webkit-appearance") return std::string("appearance");
        const bool logical = name.starts_with("margin-block") || name.starts_with("margin-inline") ||
                             name.starts_with("padding-block") || name.starts_with("padding-inline");
        if (!logical) return name;
        const std::string side = logical_physical_side(name, style.writing_mode,
                                                       style.direction == Direction::Rtl);
        if (side.empty()) return name;
        return (name.starts_with("margin-") ? std::string("margin-") : std::string("padding-")) + side;
    };
    auto apply_reverted = [&](const char* name) {
        const std::string mapped = side_name(name);
        const auto found = ua_values.find(mapped);
        const std::string_view property(mapped);
        // A border width's initial computed value is `medium` (3px), even
        // when its eventual used width is zero because its style is none.
        const bool hint_border_width = !table_hints.empty() && property.starts_with("border-") &&
                                       property.ends_with("-width");
        apply_longhand(style, mapped, found == ua_values.end()
            ? std::string(hint_border_width ? "3px" : "initial") : found->second);
        // `revert` answer a property with the user-agent sheet's value, so the
        // top margin it puts back *is* the sheet's own default again, and the
        // quirks-mode paragraph rule must ignore it (Phase 1070; the landing
        // session's `inline revert` and `sheet ignored override`).
        if (property == "margin-top" || property == "margin" || property == "margin-block" ||
            property == "margin-block-start") {
            style.margin_top_from_user_agent = found != ua_values.end();
        }
    };
    auto is_revert = [](const std::string& keyword) {
        return keyword == "revert" || keyword == "revert-layer";
    };
    // The bare CSS-wide keyword a declaration's value is, whitespace removed
    // and lowercased, or empty when it is anything else.
    auto keyword_of = [&](const std::string& raw) {
        std::string value = raw;
        if (css_holds_variable_call(value)) {
            value = resolve_var_functions(value, style.custom_properties);
        }
        std::string keyword;
        for (char ch : value) {
            if (!std::isspace(static_cast<unsigned char>(ch))) {
                keyword.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
            }
        }
        return keyword;
    };

    // `color` and `color-scheme` are settled before the block, so a `revert` or
    // a `revert-layer` written among them is answered here rather than in the
    // loop below: the keyword rolls the property back to the user-agent
    // sheet's answer, or to its initial value when that sheet has none — for
    // `color`, black, which is what Chromium 158 paints for a sheet that wrote
    // the colour and then reverted it (rows 8 and 9 of task 999's table).
    // Where each declaration stands in the cascade, so a `revert-layer` can tell
    // whether the value already applied came from below it: the tier the sort
    // above gave it (0 the user-agent sheet, 1 a layer, 2 no layer, 4 and 5 the
    // same two for `!important`) and its place in the layer order, reversed for
    // `!important`. A declaration of the style attribute is in no sheet — it is
    // a step of its own above every declaration of the sheets for normal, and
    // the highest of the author origin's for `!important` (CSS Cascade 5 §6.1) —
    // and no rule of a sheet takes those two numbers.
    constexpr int kInlineNormal = 3;
    constexpr int kInlineImportant = 6;
    std::unordered_map<const Declaration*, std::pair<int, int>> settled_rank;
    for (const auto& m : matched) settled_rank[m.decl] = {m.tier, m.layer_key};
    const auto rank_of = [&](const Declaration* declaration) {
        const auto found = settled_rank.find(declaration);
        if (found != settled_rank.end()) return found->second;
        return std::pair<int, int>{declaration->important ? kInlineImportant : kInlineNormal, 0};
    };
    // Whether `a` stands below `b` in the order the sort above put them in.
    const auto ranks_below = [](const std::pair<int, int>& a, const std::pair<int, int>& b) {
        return a.first < b.first || (a.first == b.first && a.second < b.second);
    };
    // The value the property has when a rollback leaves the author origin.
    // CSS Cascade 5 §7.3.1: where the earlier origin says nothing the property
    // is `unset`, and both of these are inherited, so it is the parent's value
    // -- which `apply_longhand`'s `inherit` no longer finds once a declaration
    // of this block has been applied over it (finding 893's trap, again: a
    // span under a parent whose colour is not the body's read black).
    const auto revert_settled = [&](const std::string& property) {
        const auto found = ua_values.find(property);
        if (found != ua_values.end()) {
            apply_declaration(style, property, found->second);
        } else if (property == "color") {
            style.color = inherited_color;
        } else if (property == "color-scheme") {
            style.dark_color_scheme = inherited_dark_color_scheme;
        }
    };
    const auto settle_settled = [&](const std::vector<const Declaration*>& declarations) {
        // What this pass has applied, in cascade order and one list per
        // importance, so that `revert-layer` can put back the value *below* it
        // rather than only look at the last one: `@layer b { #p { color: red }
        // #p { color: revert-layer } }` rolls the second rule back past the
        // first, to `@layer a`'s colour. An important declaration rolls back
        // among important declarations only; the normal ones it outranks are
        // not what it lands on.
        struct Applied {
            std::pair<int, int> rank;
            const Declaration* declaration;
        };
        std::vector<Applied> applied_normal, applied_important;
        for (const auto* declaration : declarations) {
            std::vector<Applied>& applied = declaration->important ? applied_important : applied_normal;
            const std::string keyword = keyword_of(declaration->value);
            if (keyword == "revert-layer") {
                // Everything at or above this declaration's own place rolls
                // back with it -- the keyword's layer, and its own tier -- and
                // what is left is the nearest value strictly below, if any.
                // Two rules of no layer at all leave nothing, and so does a
                // declaration with nothing under it: they roll past the author
                // origin to what the parent has.
                const auto here = rank_of(declaration);
                while (!applied.empty() && !ranks_below(applied.back().rank, here)) applied.pop_back();
                if (applied.empty()) {
                    revert_settled(declaration->property);
                } else {
                    const auto& below = *applied.back().declaration;
                    apply_declaration(style, below.property, below.value);
                }
                continue;
            }
            if (keyword == "revert") {
                revert_settled(declaration->property);
                applied.clear();
                continue;
            }
            apply_declaration(style, declaration->property, declaration->value);
            applied.push_back({rank_of(declaration), declaration});
        }
    };
    settle_settled(scheme_decls);
    settle_settled(color_decls);

    auto reapply_after = [&](const Declaration* at, const char* name) {
        bool seen = false;
        for (const auto* declaration : cascade_order) {
            if (declaration == at) {
                seen = true;
                continue;
            }
            if (!seen || declaration->property != name) continue;
            std::string value = declaration->value;
            if (css_holds_variable_call(value)) {
                value = resolve_var_functions(value, style.custom_properties);
            }
            std::string keyword;
            for (char ch : value) {
                if (!std::isspace(static_cast<unsigned char>(ch))) {
                    keyword.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
                }
            }
            if (is_revert(keyword)) {
                apply_reverted(name);
                continue;
            }
            apply_longhand(style, name, value);
        }
    };
    auto reapply_font_size_after = [&](const Declaration* at) {
        // Replaying a later font-size must use the parent's size for em and
        // percentage values, just as the initial font-size pass does. At this
        // point m_em_base normally holds the element's already-settled size.
        const float saved_em_base = m_em_base;
        m_em_base = m_inherit_parent ? m_inherit_parent->font_size : 16.0f;
        bool seen = false;
        for (const auto* declaration : cascade_order) {
            if (declaration == at) {
                seen = true;
                continue;
            }
            if (!seen) continue;
            const std::string& name = declaration->property;
            if (name != "font-size" && name != "font") continue;
            const std::string value = resolve_font_value(declaration->value);
            std::string keyword;
            for (char ch : value) {
                if (!std::isspace(static_cast<unsigned char>(ch))) {
                    keyword.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
                }
            }
            if (keyword == "revert") {
                revert_font_longhand("font-size");
                continue;
            }
            if (name == "font-size") {
                if (is_revert(keyword)) {
                    apply_reverted("font-size");
                } else {
                    apply_longhand(style, "font-size", value);
                }
                continue;
            }
            std::vector<std::pair<std::string, std::string>> longhands;
            if (expand_shorthand(name, value, longhands)) {
                for (const auto& [longhand, longhand_value] : longhands) {
                    if (longhand == "font-size") apply_longhand(style, longhand, longhand_value);
                }
            }
        }
        m_em_base = saved_em_base;
    };
    // `writing-mode` and `direction` are settled before the block is applied:
    // a logical inset is mapped to its physical side as the cascade applies
    // it, and the side it names is the mode and direction the element ends
    // up with, wherever in the block they were written (CSS Logical 1 §4;
    // finding 917). The loop below applies both again in order, so the
    // cascade's own answer is unchanged either way.
    auto settle_axis = [&](const char* target) {
        const bool covers_writing_mode = std::string_view(target) == "writing-mode";
        for (const auto* declaration : cascade_order) {
            const std::string& p = declaration->property;
            // `all` covers `writing-mode` and not `direction` (CSS Cascade 5
            // §2 excludes direction, unicode-bidi and custom properties).
            const bool is_all = covers_writing_mode && p == "all";
            if (p != target && !is_all) continue;
            std::string value = declaration->value;
            if (css_holds_variable_call(value)) {
                value = resolve_var_functions(value, style.custom_properties);
            }
            if (is_revert(keyword_of(value))) {
                apply_reverted(target);
                continue;
            }
            if (is_all) {
                std::string keyword;
                for (char ch : value) {
                    if (!std::isspace(static_cast<unsigned char>(ch))) {
                        keyword.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
                    }
                }
                if (keyword != "initial" && keyword != "unset" && keyword != "inherit" &&
                    keyword != "revert" && keyword != "revert-layer") {
                    continue;
                }
                apply_longhand(style, target, keyword);
                continue;
            }
            apply_declaration(style, p, value);
        }
    };
    // The `dir` attribute is a presentational hint: below every author
    // declaration (the `direction_declared` / `unicode_bidi_declared` guards
    // — a declared `direction`, `inherit` included, wins over the element's
    // own attribute), above plain inheritance (it beats the value copied from
    // the parent). Settling `style.direction` from `dir` here, before
    // `settle_axis("direction")` and the declaration loop below, ensures that
    // logical properties (`margin-inline-start`, `padding-inline-start`,
    // `inset-inline-start`, etc.) on `<div dir="rtl">` resolve using the
    // element's final direction (CSS Logical 1 §4).
    if (element && !element->is_foreign() && (!direction_declared || !unicode_bidi_declared)) {
        const std::string dir = element->get_attribute("dir");
        const bool is_ltr = ascii_iequals(dir, "ltr");
        const bool is_rtl = !is_ltr && ascii_iequals(dir, "rtl");
        const bool is_auto = !is_ltr && !is_rtl && ascii_iequals(dir, "auto");
        if (is_ltr || is_rtl || is_auto) {
            if (!direction_declared) {
                if (is_ltr) style.direction = Direction::Ltr;
                else if (is_rtl) style.direction = Direction::Rtl;
                else {
                    const int level = bidi_paragraph_utf8(element->text_content(), -1).base_level;
                    style.direction = level == 1 ? Direction::Rtl : Direction::Ltr;
                }
            }
            if (!unicode_bidi_declared && element->tag_name() != "bdo") {
                style.unicode_bidi = UnicodeBidi::Isolate;
            }
        }
    }
    // Phase 1350: the element's language, as HTML §3.2.5 has it. An element's
    // own attribute overrides the value inherited above; an empty attribute
    // is present-and-empty — the element declares its language unknown and
    // inheritance stops with it, where an absent one keeps the ancestor's.
    // The document language says which attribute carries it (Phase 735's
    // measurement: Chrome 158 ignores `xml:lang` in an HTML document), so
    // HTML reads `lang` alone and XML reads `xml:lang`. The value is BCP-47
    // as written; the font layer maps it to OpenType language-system tags.
    if (element) {
        // The send-back of 24 December 2026 on #1350 asked what this costs per
        // resolution. An element that declares no language — nearly every one
        // — used to take its owner document out of the weak reference and ask
        // it which kind of document it was before looking at an attribute; now
        // it pays two map lookups that miss and nothing else. An element that
        // does declare one still pays what it always paid. The answers are the
        // same in every case: an HTML document, or none, reads `lang`; an XML
        // document reads `xml:lang`, which is what a `lang` written in an XML
        // document is not (Phase 735's measurement: Chrome 158 ignores
        // `xml:lang` written in an HTML document, so the HTML branch must not
        // look at it either); and a `lang` present-and-empty still stops
        // inheritance, because it is a hit on the map.
        const std::string* own_lang = element->attribute("lang");
        const std::string* xml_lang = element->attribute("xml:lang");
        if (own_lang || xml_lang) {
            auto owner = element->owner_document();
            if (!owner || owner->is_html_document()) {
                if (own_lang) style.lang = *own_lang;
            } else if (xml_lang) {
                style.lang = *xml_lang;
            }
        }
    }
    settle_axis("writing-mode");
    settle_axis("direction");
    const auto cell_hint = element ? table_cell_padding_hint(*element) : std::nullopt;
    // Only an inline revert-layer (or a variable that may resolve to one)
    // needs a snapshot. Ordinary cells should not copy the whole style for
    // every inline declaration, nor scan a long list once per matched rule.
    const bool inline_may_revert_layer = (cell_hint || !table_hints.empty()) && std::any_of(inline_declarations.begin(), inline_declarations.end(),
        [](const Declaration& d) {
            std::string value = d.value;
            std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return std::tolower(c); });
            return value.find("revert-layer") != std::string::npos || css_holds_variable_call(value);
        });
    std::unordered_set<const Declaration*> normal_inline_set, important_inline_set;
    if (inline_may_revert_layer) {
        normal_inline_set.insert(normal_inline.begin(), normal_inline.end());
        important_inline_set.insert(important_inline.begin(), important_inline.end());
    }
    std::optional<ComputedStyle> before_normal_inline;
    std::optional<ComputedStyle> before_important_inline;
    for (const auto* declaration : cascade_order) {
        const bool normal_inline_decl = normal_inline_set.count(declaration) != 0;
        const bool important_inline_decl = important_inline_set.count(declaration) != 0;
        if (normal_inline_decl && !before_normal_inline) before_normal_inline = style;
        if (important_inline_decl && !before_important_inline) before_important_inline = style;
        const ComputedStyle* inline_base = normal_inline_decl ? &*before_normal_inline :
                                           important_inline_decl ? &*before_important_inline : nullptr;
        auto restore_inline_padding = [&](const std::string& name) {
            if (!inline_base) return;
            if (name == "padding" || name == "padding-top") {
                style.padding.top = inline_base->padding.top;
                style.padding_percent.top = inline_base->padding_percent.top;
            }
            if (name == "padding" || name == "padding-right") {
                style.padding.right = inline_base->padding.right;
                style.padding_percent.right = inline_base->padding_percent.right;
            }
            if (name == "padding" || name == "padding-bottom") {
                style.padding.bottom = inline_base->padding.bottom;
                style.padding_percent.bottom = inline_base->padding_percent.bottom;
            }
            if (name == "padding" || name == "padding-left") {
                style.padding.left = inline_base->padding.left;
                style.padding_percent.left = inline_base->padding_percent.left;
            }
        };
        const std::string& prop = declaration->property;
        if (prop.rfind("--", 0) == 0 || prop == "color" || prop == "color-scheme") continue;
        if (prop == "font-size") continue;
        // CSS Cascade 5 §2 `all`: it resets every longhand it covers to the
        // value it names, where it was written -- a declaration before it still
        // wins and one after it still loses. `apply_longhand` already answers
        // all four keywords property by property.
        if (prop == "all") {
            std::string value = declaration->value;
            if (css_holds_variable_call(value)) {
                value = resolve_var_functions(value, style.custom_properties);
            }
            std::string keyword;
            for (char ch : value) {
                if (!std::isspace(static_cast<unsigned char>(ch))) {
                    keyword.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
                }
            }
            // An invalid `all` is dropped, like any other invalid declaration.
            if (keyword != "initial" && keyword != "unset" && keyword != "inherit" && keyword != "revert" &&
                keyword != "revert-layer") {
                continue;
            }
            // `all` covers `font-size`, `color` and `color-scheme` too, and
            // those three are settled *above* this loop, which then skips
            // them -- so they must be answered here or the `all` would not
            // reach them at all. That was this phase's own defect: an `h1`
            // under `.r { all: revert }` kept the whole cascade's 28px and
            // its inherited colour, because the loop skipped them and
            // `reapply_after` only puts back declarations written *after*
            // the `all`, of which there were none (finding 893).
            // `unset` on an inherited property is `inherit`, on any other the
            // initial value; leaving the value alone is only right when nothing
            // earlier in the same block set it, and something earlier usually
            // did. `inherit` is answered by `apply_longhand` keeping the copy
            // taken from the parent, which is what the element must get back.
            auto inherited = [](const char* name) {
                static const std::unordered_set<std::string> s_inherited = {
                    "color", "font-size", "font-family", "font-weight", "font-style",
                    "font-kerning", "font-variant", "font-variant-ligatures",
                    "font-variant-caps", "font-feature-settings", "font-stretch", "line-height",
                    "letter-spacing",
                    "word-spacing", "text-align", "text-transform", "text-indent",
                    "white-space", "visibility", "cursor", "direction", "quotes",
                    "list-style-type", "list-style-position", "list-style-image",
                    "color-scheme", "text-rendering", "text-wrap", "word-break",
                    "overflow-wrap", "hyphens", "caption-side", "empty-cells",
                    "border-collapse", "border-spacing",
                };
                return s_inherited.count(name) != 0;
            };
            auto value_for = [&](const char* name) -> std::string {
                if (keyword == "revert-layer" && element &&
                    (std::string_view(name) == "padding-top" || std::string_view(name) == "padding-right" ||
                     std::string_view(name) == "padding-bottom" || std::string_view(name) == "padding-left")) {
                    if (const auto padding = table_cell_padding_hint(*element)) return std::to_string(*padding) + "px";
                }
                if (keyword == "unset") return inherited(name) ? "inherit" : "initial";
                if (!is_revert(keyword)) return keyword;
                // CSS Cascade 5 §7.3.1: `revert` rolls the property back to
                // the earlier origin's declaration, and **where that origin
                // says nothing it is `unset`** -- which for an inherited
                // property is the parent's value. Answering `initial` there
                // was a step back from `main`: a span under a parent that set
                // its colour read black instead of the parent's, and one under
                // `body` read black instead of `body`'s (finding 893, the
                // landing session's fourth point).
                const auto found = ua_values.find(side_name(name));
                if (found != ua_values.end()) return found->second;
                return inherited(name) ? "inherit" : "initial";
            };
            for (const auto& longhand : all_longhands()) {
                // `inherit` inside this loop means "put back what the element
                // inherits", and `apply_longhand` answers that by leaving the
                // value alone -- which by now is the block's own. `font-size`
                // and `color` are the two the loop carries that the element
                // inherits and that an earlier declaration can have set, so
                // they are restored from the copies taken above rather than
                // left (finding 893, the landing session's third point:
                // `font-size: 30px; all: unset` was still laid out at 30px).
                const std::string value = value_for(longhand.c_str());
                if (value == "inherit") {
                    if (longhand == "font-size") style.font_size = inherited_font_size;
                    else if (longhand == "color") style.color = inherited_color;
                    else if (longhand == "color-scheme") style.dark_color_scheme = inherited_dark_color_scheme;
                    else if (longhand == "font-family") style.font_family = inherited_font_family;
                    else if (longhand == "font-kerning") style.font_kerning = inherited_font_kerning;
                    else if (longhand == "letter-spacing") style.letter_spacing_px = inherited_letter_spacing;
                    else if (longhand == "word-spacing") style.word_spacing_px = inherited_word_spacing;
                    else if (longhand == "font-stretch") style.font_stretch = inherited_font_stretch;
                    else if (longhand == "font-variant-ligatures") style.font_variant_ligatures = inherited_font_variant_ligatures;
                    else if (longhand == "font-variant-caps") style.font_variant_caps = inherited_font_variant_caps;
                    else if (longhand == "font-feature-settings") {
                        style.font_feature_lig_enable = inherited_font_feature_lig_enable;
                        style.font_feature_lig_disable = inherited_font_feature_lig_disable;
                        style.font_feature_caps_enable = inherited_font_feature_caps_enable;
                        style.font_feature_caps_disable = inherited_font_feature_caps_disable;
                    }
                    else apply_longhand(style, longhand, value);
                    continue;
                }
                apply_longhand(style, longhand, value);
            }
            // The three the loop above skips are applied here, in the same
            // source-order position, then anything written after the `all`
            // is re-applied over them.
            const std::string font_size_value = value_for("font-size");
            const std::string color_value = value_for("color");
            const std::string scheme_value = value_for("color-scheme");
            if (font_size_value == "inherit") style.font_size = inherited_font_size;
            else apply_longhand(style, "font-size", font_size_value);
            if (color_value == "inherit") style.color = inherited_color;
            else apply_longhand(style, "color", color_value);
            if (scheme_value == "inherit") style.dark_color_scheme = inherited_dark_color_scheme;
            else apply_longhand(style, "color-scheme", scheme_value);
            if (keyword == "revert-layer" && inline_base && element && table_cell_padding_hint(*element)) {
                restore_inline_padding("padding");
            }
            if (keyword == "revert-layer" && !table_hints.empty()) {
                if (inline_base) {
                    style.border_spacing_x = inline_base->border_spacing_x;
                    style.border_spacing_y = inline_base->border_spacing_y;
                    style.border_width = inline_base->border_width;
                    style.border_style = inline_base->border_style;
                    style.border_color = inline_base->border_color;
                    // With it, which edges are still `currentcolor`: the
                    // restored colours are the base's resolved ones, and a
                    // bit left set would resolve them against this element's
                    // own `color` in the final pass (finding 1302).
                    style.border_color_currentcolor = inline_base->border_color_currentcolor;
                    style.border_collapse = inline_base->border_collapse;
                } else {
                    for (const auto& hint : table_hints) apply_declaration(style, hint.property, hint.value);
                }
            }
            reapply_after(declaration, "color");
            reapply_after(declaration, "color-scheme");
            reapply_font_size_after(declaration);
            continue;
        }
        if (prop == "font") {
            const std::string value = resolve_font_value(declaration->value);
            if (is_font_revert(value)) {
                for (const char* name : {"line-height", "font-family", "font-weight", "font-style",
                                         "font-kerning", "font-variant-ligatures", "font-variant-caps",
                                         "font-stretch", "font-feature-settings"}) {
                    revert_font_longhand(name);
                }
                reapply_font_size_after(declaration);
                continue;
            }
            std::vector<std::pair<std::string, std::string>> longhands;
            if (expand_shorthand(prop, value, longhands)) {
                for (const auto& [longhand, longhand_value] : longhands) {
                    if (longhand != "font-size") apply_longhand(style, longhand, longhand_value);
                }
                // The `font` shorthand resets `font-size` too, and `font-size`
                // is settled above this loop, so a `font-size` written after
                // the shorthand is re-applied here -- the same latent fault as
                // `all`, and it was already drawing such pages at 16px before
                // this phase (finding 817).
                reapply_font_size_after(declaration);
                continue;
            }
        }
        {
            const std::string keyword = keyword_of(declaration->value);
            if (keyword == "revert-layer" && element &&
                (prop == "padding" || prop == "padding-top" || prop == "padding-right" ||
                 prop == "padding-bottom" || prop == "padding-left")) {
                if (const auto padding = table_cell_padding_hint(*element)) {
                    if (inline_base) {
                        restore_inline_padding(prop);
                        continue;
                    }
                    apply_declaration(style, prop, std::to_string(*padding) + "px");
                    continue;
                }
            }
            if (keyword == "revert-layer" && prop == "border-spacing" && !table_hints.empty()) {
                if (inline_base) {
                    style.border_spacing_x = inline_base->border_spacing_x;
                    style.border_spacing_y = inline_base->border_spacing_y;
                    continue;
                }
                for (const auto& hint : table_hints) {
                    if (hint.property == prop) {
                        apply_declaration(style, prop, hint.value);
                        break;
                    }
                }
                continue;
            }
            if (keyword == "revert" && prop.starts_with("border") && prop != "border-spacing" &&
                prop != "border-collapse" && !table_hints.empty()) {
                const auto applies = [&](const std::string& name) {
                    if (prop == "border") return true;
                    if (prop == "border-width" || prop == "border-style" || prop == "border-color")
                        return name.ends_with(prop.substr(6));
                    if (prop == "border-top" || prop == "border-right" ||
                        prop == "border-bottom" || prop == "border-left")
                        return name.starts_with(prop + "-");
                    return name == prop;
                };
                for (const char* side : {"top", "right", "bottom", "left"}) {
                    for (const char* part : {"width", "style", "color"}) {
                        const std::string name = std::string("border-") + side + "-" + part;
                        if (applies(name)) apply_reverted(name.c_str());
                    }
                }
                continue;
            }
            if (keyword == "revert" &&
                (prop == "line-height" || prop == "font-family" || prop == "font-weight" ||
                 prop == "font-style" || prop == "font-kerning" || prop == "font-variant-ligatures" ||
                 prop == "font-variant-caps" || prop == "font-stretch" ||
                 prop == "font-feature-settings")) {
                revert_font_longhand(prop.c_str());
                continue;
            }
            if (is_revert(keyword)) {
                // `revert` on its own, outside `all`: roll the property back to
                // the user-agent sheet's declaration, or its initial value when
                // the sheet has none. On `display` that is the difference
                // between a `div` that stays a block and one that becomes
                // inline. A logical shorthand is the two longhands it expands
                // to (CSS Logical 1 §3): `margin-block: revert` reverts the
                // block sides the way `margin-top: revert` reverts the top
                // one, not a property of its own that no sheet declares.
                if (prop == "margin-block" || prop == "margin-inline" ||
                    prop == "padding-block" || prop == "padding-inline") {
                    apply_reverted((prop + "-start").c_str());
                    apply_reverted((prop + "-end").c_str());
                    continue;
                }
                apply_reverted(declaration->property.c_str());
                continue;
            }
        }
        std::string value = declaration->value;
        if (css_holds_variable_call(value)) {
            const bool appearance = prop == "appearance";
            const bool cell_padding = cell_hint &&
                (prop == "padding" || prop == "padding-top" || prop == "padding-right" ||
                 prop == "padding-bottom" || prop == "padding-left");
            bool invalid = false;
            const bool table_spacing = !table_hints.empty() && prop == "border-spacing";
            value = resolve_var_functions(value, style.custom_properties, 0,
                                          (cell_padding || table_spacing || appearance) ? &invalid : nullptr);
            if (appearance && (invalid || !css_keyword_value_is_valid(prop, value))) value = "initial";
            if (table_spacing && (invalid || css_trim_view(value).empty())) {
                style.border_spacing_x = parent_style ? parent_style->border_spacing_x : 0.0f;
                style.border_spacing_y = parent_style ? parent_style->border_spacing_y : 0.0f;
                continue;
            }
            // A winning declaration that is invalid at computed-value time
            // does not reveal the lower-priority HTML hint. Padding is not
            // inherited, so it instead takes its initial value, including for
            // a missing variable embedded in a multi-value shorthand.
            if (cell_padding && (invalid || css_trim_view(value).empty())) value = "initial";
        }
        apply_declaration(style, declaration->property, value);
    }

    // A none/hidden border has zero used width. Legacy border hints make
    // the distinction observable when an author reverts just the style.
    if (!table_hints.empty()) {
        const auto used = [](BorderStyle s, float width) {
            return (s == BorderStyle::None || s == BorderStyle::Hidden) ? 0.0f : width;
        };
        style.border_width.top = used(style.border_style.top, style.border_width.top);
        style.border_width.right = used(style.border_style.right, style.border_width.right);
        style.border_width.bottom = used(style.border_style.bottom, style.border_width.bottom);
        style.border_width.left = used(style.border_style.left, style.border_width.left);
    }

    // CSS 2.1 §9.7 (`position`) and §9.5.1 (`float`), CSS Display 3 §2.7:
    // an out-of-flow or floated box is **blockified**, and `inline` computes
    // to `block`. It runs after the whole cascade, when `display` and
    // `position` are both final, because the two declarations may come in
    // any order. Phase 1181 gives `inline-flex` and `inline-grid` their own
    // `Display` values; blockified they become `Flex` and `Grid` and the
    // `inline_outside` set with them is cleared, so the inline forms of box
    // are the ones that change here: without it a
    // `position: absolute` span stayed `Display::Inline`, `build_boxes`
    // made it an `InlineNode`, and a block child split the span out of the
    // tree -- Chromium 158 reports `display: block` and a real box for the
    // same element (finding 940).
    // What the blockification below erases is the box's outside level, and an
    // out-of-flow box's static position depends on it: an inline-level one
    // stood in a line (CSS 2.1 §10.3.7), a block-level one at the block-start
    // edge (§10.6.4). Keep it on the computed style before it is lost.
    style.out_of_flow_was_inline_level =
        style.is_out_of_flow() && style.display != Display::None && !style.is_block_level();
    if (style.is_out_of_flow() || style.is_floated()) {
        // CSS Display 3 §2.7: an inline-level box that is blockified becomes
        // its block-level counterpart -- `inline`/`inline-block` to `block`,
        // `inline flex` to `flex`, `inline grid` to `grid` (an absolutely
        // positioned or floated flex/grid container lays out as one).
        if (style.display == Display::Inline || style.display == Display::InlineBlock) {
            style.display = Display::Block;
        } else if (style.display == Display::InlineFlex) {
            style.display = Display::Flex;
        } else if (style.display == Display::InlineGrid) {
            style.display = Display::Grid;
        } else if (style.display == Display::InlineTable) {
            style.display = Display::Table;
        }
    }
    // Blockified: `inline-flex`, `inline-grid`, and `inline-table` become `flex`, `grid`, and `table`.
    if ((style.is_out_of_flow() || style.is_floated()) && style.inline_outside) {
        style.inline_outside = false;
    }
    // CSS 2.1 §9.7: "if 'position' has the value 'absolute' or 'fixed', the
    // box is absolutely positioned, the computed value of 'float' is 'none'".
    // It runs here, after the whole cascade, for the same reason as the
    // blockification above: `position` and `float` may come in any order.
    // Without it an absolutely positioned box that declares a float was laid
    // out as a float as well: the inline pass made a band of it and the text
    // beside it moved over, where Chromium 158 leaves the text where it was
    // (docs/tasks/1151-an-absolutely-positioned-box-keeps-its-float.md).
    if (style.is_out_of_flow()) style.float_type = FloatType::None;

    if (style.border_radius_percent >= 0.0f && style.width > 0.0f) {
        float ref = style.height > 0.0f ? std::min(style.width, style.height) : style.width;
        style.border_radius = ref * (style.border_radius_percent / 100.0f);
    }

    resolve_transform_matrix(style);

    resolve_currentcolor_borders(style);
    // Phase 1310, CSS Viewport 1 §5.3: the cascade is over, so the style is
    // in this element's own units — declarations as written, inherited
    // lengths back where the parent's zoom left them — and everything of a
    // length is now multiplied by the effective zoom of the element's
    // subtree, which is the pixels layout works in from here. The computed
    // style divides by the same number again (finding 1310).
    style.effective_zoom = (parent_style ? parent_style->effective_zoom : 1.0f) * style.zoom;
    if (!(style.effective_zoom > 0.0f)) style.effective_zoom = 1.0f;
    scale_lengths(style, style.effective_zoom);
    // The used-size reader, `offsetWidth` and `clientWidth` answer in the
    // element's own units, which is the painted pixels divided by this, and
    // they reach the element, not its style, so the number rides along here
    // (finding 1310).
    if (element) element->set_effective_zoom(style.effective_zoom);

    return style;
}

const KeyframesRule* StyleResolver::find_keyframes(const std::string& name) const {
    if (name.empty()) return nullptr;
    for (const auto& sheet : m_author_sheets) {
        for (const auto& kf : sheet.keyframes) {
            if (kf.name == name) return &kf;
        }
    }
    for (const auto& kf : m_ua_sheet.keyframes) {
        if (kf.name == name) return &kf;
    }
    return nullptr;
}

static float lerp_f(float a, float b, float t) {
    return a + (b - a) * t;
}

static Color lerp_color(const Color& a, const Color& b, float t) {
    uint8_t nr = static_cast<uint8_t>(std::clamp(std::round(lerp_f(a.r, b.r, t)), 0.0f, 255.0f));
    uint8_t ng = static_cast<uint8_t>(std::clamp(std::round(lerp_f(a.g, b.g, t)), 0.0f, 255.0f));
    uint8_t nb = static_cast<uint8_t>(std::clamp(std::round(lerp_f(a.b, b.b, t)), 0.0f, 255.0f));
    uint8_t na = static_cast<uint8_t>(std::clamp(std::round(lerp_f(a.a, b.a, t)), 0.0f, 255.0f));
    return Color(nr, ng, nb, na);
}

void StyleResolver::interpolate_styles(ComputedStyle& target, const ComputedStyle& from, const ComputedStyle& to, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    target = from;

    target.opacity = lerp_f(from.opacity, to.opacity, t);
    target.color = lerp_color(from.color, to.color, t);
    target.background_color = lerp_color(from.background_color, to.background_color, t);
    target.border_color = EdgeColors(lerp_color(from.border_color.top, to.border_color.top, t),
                                     lerp_color(from.border_color.right, to.border_color.right, t),
                                     lerp_color(from.border_color.bottom, to.border_color.bottom, t),
                                     lerp_color(from.border_color.left, to.border_color.left, t));

    if (from.width >= 0.0f && to.width >= 0.0f) target.width = lerp_f(from.width, to.width, t);
    if (from.height >= 0.0f && to.height >= 0.0f) target.height = lerp_f(from.height, to.height, t);
    if (from.font_size > 0.0f && to.font_size > 0.0f) target.font_size = lerp_f(from.font_size, to.font_size, t);

    target.margin.top = lerp_f(from.margin.top, to.margin.top, t);
    target.margin.right = lerp_f(from.margin.right, to.margin.right, t);
    target.margin.bottom = lerp_f(from.margin.bottom, to.margin.bottom, t);
    target.margin.left = lerp_f(from.margin.left, to.margin.left, t);

    target.padding.top = lerp_f(from.padding.top, to.padding.top, t);
    target.padding.right = lerp_f(from.padding.right, to.padding.right, t);
    target.padding.bottom = lerp_f(from.padding.bottom, to.padding.bottom, t);
    target.padding.left = lerp_f(from.padding.left, to.padding.left, t);

    target.border_width.top = lerp_f(from.border_width.top, to.border_width.top, t);
    target.border_width.right = lerp_f(from.border_width.right, to.border_width.right, t);
    target.border_width.bottom = lerp_f(from.border_width.bottom, to.border_width.bottom, t);
    target.border_width.left = lerp_f(from.border_width.left, to.border_width.left, t);

    if (from.has_top && to.has_top) {
        target.top = lerp_f(from.top, to.top, t);
        target.inset_percent.top = lerp_f(from.inset_percent.top, to.inset_percent.top, t);
    }
    if (from.has_left && to.has_left) {
        target.left = lerp_f(from.left, to.left, t);
        target.inset_percent.left = lerp_f(from.inset_percent.left, to.inset_percent.left, t);
    }
    if (from.has_right && to.has_right) {
        target.right = lerp_f(from.right, to.right, t);
        target.inset_percent.right = lerp_f(from.inset_percent.right, to.inset_percent.right, t);
    }
    if (from.has_bottom && to.has_bottom) {
        target.bottom = lerp_f(from.bottom, to.bottom, t);
        target.inset_percent.bottom = lerp_f(from.inset_percent.bottom, to.inset_percent.bottom, t);
    }
}

void StyleResolver::apply_animation(ComputedStyle& style, float elapsed_seconds) const {
    if (style.animation_name.empty() || style.animation_duration <= 0.0f) return;

    const KeyframesRule* kfr = find_keyframes(style.animation_name);
    if (!kfr || kfr->keyframes.empty()) return;

    float t = 0.0f;
    if (style.animation_iteration_count > 0.0f && elapsed_seconds >= style.animation_duration * style.animation_iteration_count) {
        t = 1.0f;
    } else {
        t = std::fmod(elapsed_seconds, style.animation_duration) / style.animation_duration;
    }

    // Apply timing function
    switch (style.animation_timing_function) {
        case TimingFunction::Ease:
        case TimingFunction::EaseInOut:
            t = t * t * (3.0f - 2.0f * t);
            break;
        case TimingFunction::EaseIn:
            t = t * t;
            break;
        case TimingFunction::EaseOut:
            t = t * (2.0f - t);
            break;
        case TimingFunction::StepStart:
            t = (t > 0.0f) ? 1.0f : 0.0f;
            break;
        case TimingFunction::StepEnd:
            t = (t >= 1.0f) ? 1.0f : 0.0f;
            break;
        case TimingFunction::Linear:
            break;
    }

    if (t <= kfr->keyframes.front().offset) {
        for (const auto& decl : kfr->keyframes.front().declarations) {
            apply_declaration(style, decl.property, decl.value);
        }
        return;
    }
    if (t >= kfr->keyframes.back().offset) {
        for (const auto& decl : kfr->keyframes.back().declarations) {
            apply_declaration(style, decl.property, decl.value);
        }
        return;
    }

    // Find bounding keyframes
    for (size_t i = 0; i + 1 < kfr->keyframes.size(); ++i) {
        const auto& k1 = kfr->keyframes[i];
        const auto& k2 = kfr->keyframes[i + 1];
        if (t >= k1.offset && t <= k2.offset) {
            float seg_range = k2.offset - k1.offset;
            float seg_t = (seg_range > 0.0001f) ? ((t - k1.offset) / seg_range) : 0.0f;

            ComputedStyle style1 = style;
            for (const auto& d : k1.declarations) apply_declaration(style1, d.property, d.value);

            ComputedStyle style2 = style;
            for (const auto& d : k2.declarations) apply_declaration(style2, d.property, d.value);

            interpolate_styles(style, style1, style2, seg_t);
            break;
        }
    }
}

} // namespace litebird
