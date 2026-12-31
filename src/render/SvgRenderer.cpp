#include "litebird/render/SvgRenderer.hpp"
#include "litebird/css/Calc.hpp"
#include "litebird/css/CssParser.hpp"
#include "litebird/css/CssText.hpp"
#include "litebird/css/DocumentStyles.hpp"
#include "litebird/dom/Comment.hpp"
#include "litebird/dom/Document.hpp"
#include "litebird/dom/ProcessingInstruction.hpp"
#include "litebird/dom/Selector.hpp"
#include "litebird/dom/Text.hpp"
#include "litebird/dom/TreeWalk.hpp"
#include "litebird/render/Canvas2D.hpp"
#include "litebird/render/RasterBudget.hpp"
#include "litebird/common/Geometry.hpp"
#include "litebird/common/StackLimit.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace litebird {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 6.28318530717958647692;
constexpr int kMaxUseDepth = 16;
constexpr int kMaxGradientHrefDepth = 8;

std::string to_lower_ascii(std::string_view sv) {
    std::string out(sv);
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
    }
    return out;
}

std::string_view trim_wsp(std::string_view sv) {
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.front()))) sv.remove_prefix(1);
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.back()))) sv.remove_suffix(1);
    return sv;
}

bool svg_paint_property(std::string_view property);

bool get_attr_ci(const std::shared_ptr<Element>& el, std::string_view name, std::string& out) {
    if (!el) return false;
    std::string exact(name);
    if (el->has_attribute(exact)) {
        out = el->get_attribute(exact);
        return true;
    }
    // SVG is parsed with the case it was written in — `startOffset`,
    // `gradientUnits`, `viewBox` — so a caller asking by another case has to
    // find it. The old fallback compared the lowercased query with the query
    // itself (`lower != exact`) and so could never fire.
    const std::string lower = to_lower_ascii(name);
    if (el->has_attribute(lower)) {
        out = el->get_attribute(lower);
        return true;
    }
    for (const auto& attr : el->attributes()) {
        if (to_lower_ascii(attr.name) == lower) {
            out = attr.value;
            return true;
        }
    }
    return false;
}

bool get_href_attr(const std::shared_ptr<Element>& el, std::string& out) {
    if (get_attr_ci(el, "href", out)) return true;
    if (get_attr_ci(el, "xlink:href", out)) return true;
    return false;
}

std::string extract_fragment_id(std::string_view ref) {
    ref = trim_wsp(ref);
    if (ref.starts_with("#")) {
        return std::string(ref.substr(1));
    }
    return {};
}

// Parses any CSS Color 4/5 color (#hex, rgb/rgba, hsl/hsla, hwb, lab/lch,
// oklab/oklch, color(), color-mix(), relative colors, light-dark(), named colors).
bool parse_svg_color(std::string_view raw, Color& out) {
    return Color::try_parse(raw, out);
}

bool parse_svg_color(std::string_view raw, Color& out, const Color& current_color, bool dark = false) {
    return Color::try_parse(raw, out, current_color, dark);
}

bool parse_float_value(std::string_view raw, float& out, float pct_ref = 100.0f) {
    std::string_view s = trim_wsp(raw);
    if (s.empty()) return false;
    std::string tmp(s);
    char* end = nullptr;
    const double val = std::strtod(tmp.c_str(), &end);
    if (end == tmp.c_str() || !std::isfinite(val)) return false;

    std::string_view unit = trim_wsp(std::string_view(end));
    std::string u = to_lower_ascii(unit);
    double scale = 1.0;
    if (u == "%") {
        out = static_cast<float>(val * 0.01 * static_cast<double>(pct_ref));
        return true;
    }
    if (u == "pt") scale = 96.0 / 72.0;
    else if (u == "pc") scale = 16.0;
    else if (u == "in") scale = 96.0;
    else if (u == "cm") scale = 96.0 / 2.54;
    else if (u == "mm") scale = 96.0 / 25.4;
    else if (u == "em" || u == "rem") scale = 16.0;
    out = static_cast<float>(val * scale);
    return true;
}

bool parse_length_or_pct_unit(std::string_view raw, float& out, float ref, bool& is_pct) {
    std::string_view s = trim_wsp(raw);
    is_pct = false;
    if (s.empty()) return false;
    if (s.ends_with("%")) {
        is_pct = true;
        return parse_float_value(s, out, ref);
    }
    return parse_float_value(s, out, ref);
}

// Parses a list of SVG floating-point numbers separated by whitespace/commas (supporting exponents).
std::vector<float> parse_number_list(std::string_view str) {
    std::vector<float> nums;
    size_t i = 0;
    const size_t n = str.size();
    while (i < n) {
        while (i < n && (std::isspace(static_cast<unsigned char>(str[i])) || str[i] == ',')) ++i;
        if (i >= n) break;

        size_t start = i;
        if (str[i] == '+' || str[i] == '-') ++i;
        bool has_digits = false;
        while (i < n && std::isdigit(static_cast<unsigned char>(str[i]))) { has_digits = true; ++i; }
        if (i < n && str[i] == '.') {
            ++i;
            while (i < n && std::isdigit(static_cast<unsigned char>(str[i]))) { has_digits = true; ++i; }
        }
        if (has_digits && i < n && (str[i] == 'e' || str[i] == 'E')) {
            size_t exp_pos = i++;
            if (i < n && (str[i] == '+' || str[i] == '-')) ++i;
            bool exp_digits = false;
            while (i < n && std::isdigit(static_cast<unsigned char>(str[i]))) { exp_digits = true; ++i; }
            if (!exp_digits) i = exp_pos;
        }
        if (has_digits) {
            std::string tok(str.substr(start, i - start));
            const double v = std::strtod(tok.c_str(), nullptr);
            if (std::isfinite(v)) nums.push_back(static_cast<float>(v));
        } else {
            ++i;
        }
    }
    return nums;
}

// A quarter turn is a quarter turn. Blink answers exact zeroes and ones for
// `rotate(90)`, `rotate(180)` and `rotate(270)` -- `[0,1,-1,0]`, `[-1,0,0,-1]`,
// `[0,-1,1,0]` -- rather than the 6.1e-17 that `std::cos` of a double leaves
// behind, and it does *not* round small angles away: `rotate(89.9999)` still
// answers its 1.73e-6. So this is not an epsilon, it is the axis-aligned case,
// and it is written as one.
TransformMatrix2D svg_rotation(double degrees) {
    const double turns = std::fmod(std::fmod(degrees, 360.0) + 360.0, 360.0);
    if (turns == 0.0) return TransformMatrix2D(1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    if (turns == 90.0) return TransformMatrix2D(0.0f, 1.0f, -1.0f, 0.0f, 0.0f, 0.0f);
    if (turns == 180.0) return TransformMatrix2D(-1.0f, 0.0f, 0.0f, -1.0f, 0.0f, 0.0f);
    if (turns == 270.0) return TransformMatrix2D(0.0f, -1.0f, 1.0f, 0.0f, 0.0f, 0.0f);
    return TransformMatrix2D::rotation(static_cast<float>(degrees * kPi / 180.0));
}

TransformMatrix2D parse_svg_transform(std::string_view str) {
    TransformMatrix2D result = TransformMatrix2D::identity();
    size_t i = 0;
    const size_t n = str.size();
    while (i < n) {
        while (i < n && (std::isspace(static_cast<unsigned char>(str[i])) || str[i] == ',')) ++i;
        if (i >= n) break;

        const size_t name_start = i;
        while (i < n && std::isalpha(static_cast<unsigned char>(str[i]))) ++i;
        std::string name = to_lower_ascii(str.substr(name_start, i - name_start));

        while (i < n && std::isspace(static_cast<unsigned char>(str[i]))) ++i;
        if (i >= n || str[i] != '(') break;
        ++i;
        const size_t args_start = i;
        while (i < n && str[i] != ')') ++i;
        std::string_view args_sv = str.substr(args_start, i - args_start);
        if (i < n && str[i] == ')') ++i;

        auto args = parse_number_list(args_sv);
        TransformMatrix2D m = TransformMatrix2D::identity();

        if (name == "matrix" && args.size() >= 6) {
            m = TransformMatrix2D(args[0], args[1], args[2], args[3], args[4], args[5]);
        } else if (name == "translate" && !args.empty()) {
            const float tx = args[0];
            const float ty = (args.size() >= 2) ? args[1] : 0.0f;
            m = TransformMatrix2D::translation(tx, ty);
        } else if (name == "scale" && !args.empty()) {
            const float sx = args[0];
            const float sy = (args.size() >= 2) ? args[1] : sx;
            m = TransformMatrix2D::scale(sx, sy);
        } else if (name == "rotate" && !args.empty()) {
            const TransformMatrix2D turn = svg_rotation(args[0]);
            if (args.size() >= 3) {
                m = TransformMatrix2D::translation(args[1], args[2])
                        .multiply(turn)
                        .multiply(TransformMatrix2D::translation(-args[1], -args[2]));
            } else {
                m = turn;
            }
        } else if (name == "skewx" && !args.empty()) {
            const float rad = static_cast<float>(args[0] * kPi / 180.0);
            m = TransformMatrix2D::skew(rad, 0.0f);
        } else if (name == "skewy" && !args.empty()) {
            const float rad = static_cast<float>(args[0] * kPi / 180.0);
            m = TransformMatrix2D::skew(0.0f, rad);
        }

        result = result.multiply(m);
    }
    return result;
}

struct PaintServer {
    enum class Kind { None, Solid, CurrentColor, Url } kind{Kind::None};
    Color color{Color::black()};
    std::string url_id;
    bool has_fallback{false};
    Color fallback{Color::black()};
    std::string fallback_value;
};

bool parse_url_ref(std::string_view raw, std::string& out_id, std::string_view& remainder) {
    std::string_view s = trim_wsp(raw);
    if (s.size() < 6) return false;
    std::string prefix = to_lower_ascii(s.substr(0, 4));
    if (prefix != "url(") return false;
    const size_t close = s.find(')');
    if (close == std::string_view::npos) return false;
    std::string_view inner = trim_wsp(s.substr(4, close - 4));
    if (inner.size() >= 2 && ((inner.front() == '"' && inner.back() == '"') ||
                              (inner.front() == '\'' && inner.back() == '\''))) {
        inner = trim_wsp(inner.substr(1, inner.size() - 2));
    }
    if (!inner.starts_with("#")) return false;
    out_id = std::string(inner.substr(1));
    remainder = trim_wsp(s.substr(close + 1));
    return !out_id.empty();
}

bool svg_paint_url(std::string_view raw, std::string& id, std::string_view& remainder) {
    std::string_view s = trim_wsp(raw);
    if (s.size() < 5 || to_lower_ascii(s.substr(0, 4)) != "url(") return false;
    std::size_t at = 4;
    while (at < s.size() && std::isspace(static_cast<unsigned char>(s[at]))) ++at;
    std::string url;
    if (at < s.size() && (s[at] == '\'' || s[at] == '"')) {
        const char quote = s[at++];
        const std::size_t start = at;
        while (at < s.size() && s[at] != quote) {
            if (s[at] == '\\' && at + 1 < s.size()) ++at;
            ++at;
        }
        if (at == s.size()) return false;
        url = css_decode_escapes(s.substr(start, at - start));
        ++at;
        while (at < s.size() && std::isspace(static_cast<unsigned char>(s[at]))) ++at;
        if (at == s.size() || s[at] != ')') return false;
    } else {
        const std::size_t start = at;
        bool whitespace = false;
        while (at < s.size() && s[at] != ')') {
            const char c = s[at];
            if (c == '\\' && at + 1 < s.size()) {
                if (whitespace) return false;
                ++at;
                const auto hex = [](char c) {
                    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
                };
                if (hex(s[at])) {
                    int digits = 0;
                    while (at < s.size() && digits < 6 && hex(s[at])) { ++at; ++digits; }
                    if (at < s.size() && std::isspace(static_cast<unsigned char>(s[at]))) {
                        if (s[at++] == '\r' && at < s.size() && s[at] == '\n') ++at;
                    }
                } else if (s[at] == '\r' && at + 1 < s.size() && s[at + 1] == '\n') at += 2;
                else ++at;
                continue;
            }
            if (std::isspace(static_cast<unsigned char>(c))) {
                whitespace = true; ++at; continue;
            }
            if (whitespace || c == '\'' || c == '"' || c == '(') return false;
            ++at;
        }
        if (at == s.size()) return false;
        url = css_decode_escapes(trim_wsp(s.substr(start, at - start)));
    }
    id = url.starts_with('#') && url.size() > 1 ? url.substr(1) : std::string();
    remainder = trim_wsp(s.substr(at + 1));
    return true;
}

bool parse_paint_server(std::string_view raw, PaintServer& out, const Color& current_color, bool dark = false) {
    std::string_view s = trim_wsp(raw);
    if (s.empty()) return false;
    const std::string lower = to_lower_ascii(s);
    if (lower == "none") { out = PaintServer{}; return true; }
    if (lower == "currentcolor") {
        out = PaintServer{}; out.kind = PaintServer::Kind::CurrentColor; return true;
    }
    if (lower.starts_with("url(")) {
        std::string id;
        std::string_view remainder;
        if (!svg_paint_url(s, id, remainder)) return false;
        PaintServer value;
        value.kind = PaintServer::Kind::Url;
        value.url_id = std::move(id);
        if (!remainder.empty() && to_lower_ascii(remainder) != "none") {
            if (!CssColor::is_valid_syntax(remainder)) return false;
            value.has_fallback = true;
            value.fallback_value = std::string(remainder);
            parse_svg_color(remainder, value.fallback, current_color, dark);
        }
        out = std::move(value);
        return true;
    }
    Color c;
    if (!parse_svg_color(s, c, current_color, dark)) return false;
    out = PaintServer{};
    out.kind = PaintServer::Kind::Solid;
    out.color = c;
    return true;
}

// `letter-spacing` and `word-spacing`, in the two parts a computed value has:
// the pixels it already is, and the multiple of the element's own font size it
// is. Resolving the second at use, and not where the declaration was read, is
// what makes a `1em` spacing independent of whether `font-size` was written
// before it in the same `style` attribute (CSS resolves it against the
// computed font size of the element).
struct SvgSpacing {
    float px{0.0f};
    float em{0.0f};
    float resolve(float font_size) const { return px + em * font_size; }
    bool is_zero() const { return px == 0.0f && em == 0.0f; }
};

struct SvgTextSpacing {
    SvgSpacing letter, word;
};

struct SvgStyle {
    Color color{Color::black()};
    PaintServer fill{PaintServer::Kind::Solid, Color::black(), {}, false, Color::black(), {}};
    PaintServer stroke{PaintServer::Kind::None, Color::transparent(), {}, false, Color::black(), {}};
    float stroke_width{1.0f};
    std::string stroke_linecap{"butt"};
    std::string stroke_linejoin{"miter"};
    float stroke_miterlimit{4.0f};
    std::vector<float> stroke_dasharray;
    float stroke_dashoffset{0.0f};
    float opacity{1.0f}; // This element's computed opacity, not its ancestors'.
    float fallback_opacity{1.0f}; // Ancestor opacity when an offscreen layer cannot be reserved.
    float fill_opacity{1.0f};
    float stroke_opacity{1.0f};
    FillRule fill_rule{FillRule::NonZero};
    float font_size{16.0f};
    std::shared_ptr<ComputedStyle> cascade_style;
    int font_weight{400};
    std::string font_family{"sans-serif"};
    std::string font_style{"normal"};
    std::string text_anchor{"start"};
    SvgSpacing letter_spacing{};
    SvgSpacing word_spacing{};
    bool display_none{false};
    bool visible{true};
};

// One spacing declaration. `normal` is zero; a length may be unitless (user
// units, which are pixels here), `px`, `em` (folded, see `SvgSpacing`) or a
// percentage of the element's own font size, as CSS Text 3 asks.
bool parse_svg_spacing(std::string_view raw, SvgSpacing& out) {
    std::string val = to_lower_ascii(trim_wsp(raw));
    if (val.empty()) return false;
    if (val == "normal") { out = SvgSpacing{}; return true; }
    char* end = nullptr;
    const double value = std::strtod(val.c_str(), &end);
    if (end == val.c_str() || !std::isfinite(value)) return false;
    const std::string unit = to_lower_ascii(trim_wsp(std::string_view(end)));
    SvgSpacing sp;
    if (unit.empty() || unit == "px") sp.px = static_cast<float>(value);
    else if (unit == "em") sp.em = static_cast<float>(value);
    else if (unit == "%") sp.em = static_cast<float>(value) / 100.0f;
    else if (unit == "pt") sp.px = static_cast<float>(value * (96.0 / 72.0));
    else if (unit == "pc") sp.px = static_cast<float>(value * 16.0);
    else if (unit == "in") sp.px = static_cast<float>(value * 96.0);
    else if (unit == "cm") sp.px = static_cast<float>(value * (96.0 / 2.54));
    else if (unit == "mm") sp.px = static_cast<float>(value * (96.0 / 25.4));
    else return false;
    out = sp;
    return true;
}

int svg_spacing_property(std::string_view property) {
    if (property == "letter-spacing") return 0;
    if (property == "word-spacing") return 1;
    return -1;
}

bool svg_spacing_wide(std::string_view value) {
    return value == "inherit" || value == "initial" || value == "unset" ||
           value == "revert" || value == "revert-layer";
}

bool svg_spacing_number(std::string_view raw, double& number, std::string& unit);
bool svg_spacing_unit(std::string_view unit);

bool svg_opacity_property(std::string_view property) {
    return property == "opacity" || property == "fill-opacity" || property == "stroke-opacity";
}

bool svg_opacity_operator_spacing(const std::string& text) {
    // The shared spacing check treats every hyphen as an operator. These two
    // identifiers are part of the math grammar, not binary subtraction.
    if (text.find("sibling-") == std::string::npos) return calc_detail::operator_spacing_ok(text);
    std::string masked = text;
    for (const std::string name : {"sibling-index", "sibling-count"}) {
        for (std::size_t at = 0; (at = masked.find(name, at)) != std::string::npos; at += name.size())
            masked[at + name.find('-')] = '_';
    }
    return calc_detail::operator_spacing_ok(masked);
}

int svg_opacity_classify(const CalcNode& node) {
    CalcNode copy = node;
    const auto siblings = [](auto&& self, CalcNode& at) -> void {
        if (at.kind == CalcNode::Function && (at.function == "sibling-index" || at.function == "sibling-count")) {
            at = CalcNode{};
            at.number = 1.0;
            return;
        }
        for (auto& child : at.children) self(self, child);
    };
    siblings(siblings, copy);
    return calc_classify(copy);
}

bool svg_opacity_calc_units(const CalcNode& node, bool length = false) {
    if (svg_opacity_classify(node) == 2) return false;
    if (node.kind == CalcNode::Dimension && node.unit != "%") {
        std::string key;
        double factor = 0.0;
        if (!length || !calc_detail::folded_unit(node.unit, key, factor)) return false;
        return key != "s" && key != "deg";
    }
    if (node.kind == CalcNode::Function) {
        if (node.function == "sibling-index" || node.function == "sibling-count") return node.children.empty();
        if (node.function == "calc" || node.function == "abs" || node.function == "sign") {
            if (node.children.size() != 1) return false;
            if (node.function == "sign") length = true; // sign() returns a number even for a length
        } else if (node.function == "min" || node.function == "max") {
            if (node.children.empty()) return false;
        } else if (node.function == "clamp") {
            if (node.children.size() != 3) return false;
        } else return false;
    }
    if (node.kind == CalcNode::Product && svg_opacity_classify(node) == 0 && has_dimension_quotient(node)) length = true;
    for (const auto& child : node.children) if (!svg_opacity_calc_units(child, length)) return false;
    return true;
}

bool svg_opacity_eval(const std::string& text, double& number, const CalcContext& ctx = {}) {
    CalcNode root;
    if (!svg_opacity_operator_spacing(text) || !calc_parse(text, root) || svg_opacity_classify(root) == 2 ||
        !svg_opacity_calc_units(root)) return false;
    // Opacity percentages are a share of one. Check the original type first:
    // Chromium refuses `calc(50% + .25)` even though either alone is valid.
    const auto percentages = [](auto&& self, CalcNode& node) -> void {
        if (node.kind == CalcNode::Product && svg_opacity_classify(node) == 0 && has_dimension_quotient(node)) return;
        if (node.kind == CalcNode::Dimension && node.unit == "%") {
            node.kind = CalcNode::Number;
            node.number /= 100.0;
            node.unit.clear();
        }
        for (auto& child : node.children) self(self, child);
    };
    percentages(percentages, root);
    CalcContext opacity_ctx = ctx;
    opacity_ctx.percent_basis = 100.0;
    CalcTriple result;
    if (!calc_eval(root, opacity_ctx, result) || result.dimension) return false;
    number = result.number;
    return true;
}

bool svg_opacity_syntax(std::string_view raw) {
    const std::string value = to_lower_ascii(trim_wsp(raw));
    if (value.empty() || value.find_first_of(";{}!") != std::string::npos) return false;
    if (svg_spacing_wide(value)) return true;
    const auto vars = css_scan_var_functions(value);
    if (vars == CssVarScan::Broken) return false;
    if (vars == CssVarScan::Present) return true; // grammar is checked after substitution
    double number = 0.0;
    std::string unit;
    if (svg_spacing_number(value, number, unit)) return unit.empty() || unit == "%";
    const auto open = value.find('(');
    if (open == std::string::npos || value.back() != ')' || !svg_opacity_operator_spacing(value)) return false;
    const auto name = std::string_view(value).substr(0, open);
    if (name != "calc" && name != "min" && name != "max" && name != "clamp" &&
        name != "abs" && name != "sign" && name != "sibling-index" && name != "sibling-count") return false;
    CalcNode root;
    return calc_parse(value, root) && svg_opacity_classify(root) != 2 && svg_opacity_calc_units(root);
}

std::optional<float> svg_opacity_value(std::string_view raw, const CalcContext& ctx = {}) {
    const std::string value = to_lower_ascii(trim_wsp(raw));
    if (!svg_opacity_syntax(value) || svg_spacing_wide(value)) return std::nullopt;
    double number = 0.0;
    std::string unit;
    if (svg_spacing_number(value, number, unit)) {
        if (unit == "%") number /= 100.0;
        else if (!unit.empty()) return std::nullopt;
    } else if (!svg_opacity_eval(value, number, ctx)) return std::nullopt;
    return std::clamp(static_cast<float>(number), 0.0f, 1.0f);
}

// Phase 1521: the stroke lengths and the miterlimit number, canonicalised in
// resolve_paints the way opacity is. Lengths resolve against the element's
// font size (em), the root size (rem), the viewport diagonal (%), the
// viewport itself (vw and friends) and the sibling functions, through the
// shared calc evaluator; a percent basis is always known here (the cascade
// holds the viewport), so a length-percentage folds to px. The syntax gate
// mirrors svg_opacity_syntax: var() passes through to be checked again after
// substitution, calc() must classify as a length (for lengths) or a number
// (for the miterlimit) with known units throughout.
bool svg_geometry_units_known(const CalcNode& node) {
    if (node.kind == CalcNode::Dimension && !svg_spacing_unit(node.unit)) return false;
    for (const auto& child : node.children) {
        if (!svg_geometry_units_known(child)) return false;
    }
    return true;
}

bool svg_geometry_syntax(std::string_view raw, bool length) {
    const std::string value = to_lower_ascii(trim_wsp(raw));
    if (value.empty() || value.find_first_of(";{}!") != std::string::npos) return false;
    if (svg_spacing_wide(value)) return true;
    const auto vars = css_scan_var_functions(value);
    if (vars == CssVarScan::Broken) return false;
    if (vars == CssVarScan::Present) return true; // grammar is checked after substitution
    double number = 0.0;
    std::string unit;
    if (svg_spacing_number(value, number, unit))
        return length ? (unit.empty() || svg_spacing_unit(unit)) : unit.empty();
    const auto open = value.find('(');
    if (open == std::string::npos || value.back() != ')' || !svg_opacity_operator_spacing(value)) return false;
    const auto name = std::string_view(value).substr(0, open);
    if (name != "calc" && name != "min" && name != "max" && name != "clamp" &&
        name != "abs" && name != "sign" && name != "sibling-index" && name != "sibling-count") return false;
    CalcNode root;
    if (!calc_parse(value, root)) return false;
    // svg_opacity_classify, not calc_classify: the shared type_mask gives
    // the zero-argument sibling functions no type (mask 0), so a product
    // through sibling-index() classifies as nothing there. The opacity
    // family's classify substitutes a number for them first.
    const int kind = svg_opacity_classify(root);
    if (length) return kind == 1 && svg_geometry_units_known(root);
    return kind == 0;
}

std::optional<float> svg_geometry_length_value(std::string_view raw, const CalcContext& ctx,
                                               float viewport_w, float viewport_h) {
    const std::string value = to_lower_ascii(trim_wsp(raw));
    if (!svg_geometry_syntax(value, true) || svg_spacing_wide(value)) return std::nullopt;
    double number = 0.0;
    std::string unit;
    if (svg_spacing_number(value, number, unit)) {
        if (unit.empty() || unit == "px") return static_cast<float>(number);
        if (unit == "%") return static_cast<float>(number * ctx.percent_basis / 100.0);
        if (unit == "em") return static_cast<float>(number * ctx.em);
        if (unit == "rem") return static_cast<float>(number * ctx.rem);
        if (unit == "pt") return static_cast<float>(number * (96.0 / 72.0));
        if (unit == "pc") return static_cast<float>(number * 16.0);
        if (unit == "in") return static_cast<float>(number * 96.0);
        if (unit == "cm") return static_cast<float>(number * (96.0 / 2.54));
        if (unit == "mm") return static_cast<float>(number * (96.0 / 25.4));
        if (unit == "q") return static_cast<float>(number * (96.0 / 101.6));
        const bool vertical = unit.find('h') != std::string::npos;
        const bool smallest = unit.find("min") != std::string::npos;
        const bool largest = unit.find("max") != std::string::npos;
        if (unit.find("vw") != std::string::npos || unit.find("vh") != std::string::npos ||
            smallest || largest) {
            const double basis = smallest ? std::min(viewport_w, viewport_h)
                                 : largest  ? std::max(viewport_w, viewport_h)
                                 : vertical ? viewport_h
                                            : viewport_w;
            return static_cast<float>(number * basis / 100.0);
        }
        if (unit == "ex" || unit == "ch") return static_cast<float>(number * ctx.em * 0.5);
        return std::nullopt;
    }
    CalcNode root;
    if (!calc_parse(value, root) || svg_opacity_classify(root) != 1 || !svg_geometry_units_known(root))
        return std::nullopt;
    CalcTriple result;
    if (!calc_eval(root, ctx, result) || !result.dimension) return std::nullopt;
    return static_cast<float>(result.px + result.percent * ctx.percent_basis / 100.0);
}

std::optional<float> svg_geometry_number_value(std::string_view raw, const CalcContext& ctx) {
    const std::string value = to_lower_ascii(trim_wsp(raw));
    if (!svg_geometry_syntax(value, false) || svg_spacing_wide(value)) return std::nullopt;
    double number = 0.0;
    std::string unit;
    if (svg_spacing_number(value, number, unit)) {
        if (!unit.empty()) return std::nullopt;
        return static_cast<float>(number);
    }
    double evaluated = 0.0;
    if (!calc_eval_number(value, ctx, evaluated)) return std::nullopt;
    return static_cast<float>(evaluated);
}

bool svg_spacing_unit(std::string_view unit) {
    return unit == "px" || unit == "em" || unit == "rem" || unit == "ex" || unit == "ch" ||
           unit == "pt" || unit == "pc" || unit == "in" || unit == "cm" || unit == "mm" || unit == "q" ||
           unit == "%" || unit == "vw" || unit == "vh" || unit == "vmin" || unit == "vmax" ||
           unit == "dvw" || unit == "dvh" || unit == "dvmin" || unit == "dvmax" ||
           unit == "svw" || unit == "svh" || unit == "svmin" || unit == "svmax" ||
           unit == "lvw" || unit == "lvh" || unit == "lvmin" || unit == "lvmax";
}

// Convert every non-percentage dimension in a dash calculation to px before
// evaluating it. CalcContext deliberately has no font or viewport fields; the
// SVG cascade has both, and doing this here also makes em/ex/ch and viewport
// units work inside calc(), min(), max() and clamp(), not just as plain tokens.
bool svg_dasharray_length_px(double number, const std::string& unit, const CalcContext& ctx,
                             float viewport_w, float viewport_h, double& px) {
    if (unit == "px") px = number;
    else if (unit == "em") px = number * ctx.em;
    else if (unit == "rem") px = number * ctx.rem;
    else if (unit == "ex" || unit == "ch") px = number * ctx.em * 0.5;
    else if (unit == "pt") px = number * (96.0 / 72.0);
    else if (unit == "pc") px = number * 16.0;
    else if (unit == "in") px = number * 96.0;
    else if (unit == "cm") px = number * (96.0 / 2.54);
    else if (unit == "mm") px = number * (96.0 / 25.4);
    else if (unit == "q") px = number * (96.0 / 101.6);
    else {
        double basis = 0.0;
        if (unit == "vw" || unit == "dvw" || unit == "svw" || unit == "lvw") basis = viewport_w;
        else if (unit == "vh" || unit == "dvh" || unit == "svh" || unit == "lvh") basis = viewport_h;
        else if (unit == "vmin" || unit == "dvmin" || unit == "svmin" || unit == "lvmin")
            basis = std::min(viewport_w, viewport_h);
        else if (unit == "vmax" || unit == "dvmax" || unit == "svmax" || unit == "lvmax")
            basis = std::max(viewport_w, viewport_h);
        else return false;
        px = number * basis / 100.0;
    }
    return std::isfinite(px);
}

bool svg_dasharray_prepare_math(CalcNode& node, const CalcContext& ctx,
                                float viewport_w, float viewport_h) {
    if (node.kind == CalcNode::Dimension && node.unit != "%") {
        double px = 0.0;
        if (!svg_dasharray_length_px(node.number, node.unit, ctx, viewport_w, viewport_h, px)) return false;
        node.number = px;
        node.unit = "px";
    }
    for (auto& child : node.children)
        if (!svg_dasharray_prepare_math(child, ctx, viewport_w, viewport_h)) return false;
    return true;
}

void svg_dasharray_math_shape(const CalcNode& node, bool& percentage, bool& length) {
    if (node.kind == CalcNode::Dimension) {
        if (node.unit == "%") percentage = true;
        else length = true;
    }
    for (const auto& child : node.children) svg_dasharray_math_shape(child, percentage, length);
}

bool svg_dasharray_clean_comments(std::string_view text, std::string& out) {
    out.clear();
    char quote = 0;
    for (std::size_t i = 0; i < text.size();) {
        const char c = text[i];
        if (c == '\\') {
            out += c;
            if (i + 1 < text.size()) out += text[i + 1];
            i += i + 1 < text.size() ? 2 : 1;
            continue;
        }
        if (quote) {
            out += c;
            ++i;
            if (c == quote) quote = 0;
            continue;
        }
        if (c == '\'' || c == '"') { quote = c; out += c; ++i; continue; }
        if (c == '/' && i + 1 < text.size() && text[i + 1] == '*') {
            const std::size_t close = text.find("*/", i + 2);
            if (close == std::string_view::npos) return false;
            out += ' ';
            i = close + 2;
            continue;
        }
        out += c;
        ++i;
    }
    return quote == 0;
}

// SVG 2's <dasharray> is a list, not one number: comma and/or whitespace
// separated <number>, <length> and <percentage> components, or the lone
// keyword none. Keep the splitter here, next to the scalar geometry grammar,
// so the presentation-attribute path and the document cascade reject the same
// malformed lists. Parentheses (notably calc()) hide their own separators.
bool svg_dasharray_split(std::string_view raw, std::vector<std::string>& out) {
    out.clear();
    std::string cleaned;
    if (!svg_dasharray_clean_comments(raw, cleaned)) return false;
    std::string current;
    int depth = 0;
    bool comma = false;
    const auto finish = [&]() {
        const std::string part = std::string(trim_wsp(current));
        current.clear();
        if (!part.empty()) out.push_back(part);
    };
    for (std::size_t i = 0; i < cleaned.size(); ++i) {
        const char c = cleaned[i];
        if (c == '\\') {
            current += c;
            if (i + 1 < cleaned.size()) current += cleaned[++i];
            continue;
        }
        if (c == '(') { ++depth; current += c; continue; }
        if (c == ')') {
            if (depth == 0) return false;
            --depth;
            current += c;
            continue;
        }
        if (depth == 0 && (std::isspace(static_cast<unsigned char>(c)) || c == ',')) {
            finish();
            if (c == ',') {
                // A comma must follow a component and may not be doubled or
                // left at the end. Whitespace around it is harmless.
                if (out.empty() || comma) return false;
                comma = true;
            }
            continue;
        }
        if (c == ';' || c == '{' || c == '}' || c == '!' || c == '\'' || c == '"') return false;
        current += c;
        comma = false;
    }
    if (depth != 0 || comma) return false;
    finish();
    return !out.empty();
}

bool svg_dasharray_component_syntax(std::string_view raw) {
    const std::string value = to_lower_ascii(trim_wsp(raw));
    if (value.empty() || value == "none" || svg_spacing_wide(value)) return false;
    double number = 0.0;
    std::string unit;
    if (svg_spacing_number(value, number, unit))
        return std::isfinite(number) && number >= 0.0 && (unit.empty() || svg_spacing_unit(unit));
    if (css_scan_var_functions(value) == CssVarScan::Present) return true;
    if (!svg_opacity_operator_spacing(value)) return false;
    CalcNode root;
    if (!calc_parse(value, root)) return false;
    const int kind = svg_opacity_classify(root);
    return (kind == 0 || kind == 1) && svg_geometry_units_known(root);
}

bool svg_dasharray_syntax(std::string_view raw) {
    const std::string value = to_lower_ascii(trim_wsp(raw));
    if (value == "none") return true;
    if (value.empty() || value.find_first_of(";{}!") != std::string::npos) return false;
    const auto vars = css_scan_var_functions(value);
    if (vars == CssVarScan::Broken) return false;
    if (vars == CssVarScan::Present) return true; // checked after substitution
    std::vector<std::string> parts;
    if (!svg_dasharray_split(value, parts)) return false;
    if (parts.size() == 1 && to_lower_ascii(trim_wsp(parts.front())) == "none") return true;
    for (const auto& part : parts)
        if (!svg_dasharray_component_syntax(part)) return false;
    return true;
}

// Resolve one dash list into its two different values. `computed` is the
// CSSOM/SVG computed list: numbers and absolute lengths are px, percentages
// stay percentages, and a mixed calculation retains its percentage part.
// `used` is the paint list in user units, with every percentage resolved
// against the current viewport diagonal. Keeping both matters when a parent's
// percentage is inherited by a child.
bool svg_dasharray_resolve(std::string_view raw, const CalcContext& ctx,
                           float viewport_w, float viewport_h,
                           std::string& computed, std::vector<float>& used) {
    computed.clear();
    used.clear();
    const std::string value = to_lower_ascii(trim_wsp(raw));
    if (value == "none") { computed = "none"; return true; }
    std::vector<std::string> parts;
    if (!svg_dasharray_split(value, parts)) return false;
    if (parts.size() == 1 && to_lower_ascii(trim_wsp(parts.front())) == "none") {
        computed = "none";
        return true;
    }
    for (const auto& part : parts) {
        double number = 0.0;
        std::string unit;
        std::string one_computed;
        float one_used = 0.0f;
        if (svg_spacing_number(part, number, unit)) {
            if (!std::isfinite(number) || number < 0.0) return false;
            if (unit.empty()) {
                one_used = static_cast<float>(number);
                one_computed = calc_num_text(number) + "px";
            } else if (unit == "%") {
                one_used = static_cast<float>(number * ctx.percent_basis / 100.0);
                one_computed = calc_num_text(number) + "%";
            } else {
                const auto px = svg_geometry_length_value(part, ctx, viewport_w, viewport_h);
                if (!px || *px < 0.0f) return false;
                one_used = *px;
                one_computed = calc_num_text(*px) + "px";
            }
        } else {
            CalcNode root;
            if (!calc_parse(part, root)) return false;
            const int kind = svg_opacity_classify(root);
            if ((kind != 0 && kind != 1) || !svg_geometry_units_known(root)) return false;
            if (!svg_dasharray_prepare_math(root, ctx, viewport_w, viewport_h)) return false;
            CalcTriple result;
            if (!calc_eval(root, ctx, result)) return false;
            double used_value = 0.0;
            if (result.dimension) {
                if (!std::isfinite(result.px) || !std::isfinite(result.percent)) return false;
                used_value = result.px + result.percent * ctx.percent_basis / 100.0;
            } else {
                if (!std::isfinite(result.number)) return false;
                used_value = result.number;
            }
            if (!std::isfinite(used_value)) return false;
            // The dash grammar's range is [0,inf). A negative top-level
            // literal was rejected above; a math function is different: its
            // terms may be negative, and its evaluated result is clamped to
            // the non-negative range rather than making the declaration invalid.
            used_value = std::max(0.0, used_value);
            one_used = static_cast<float>(used_value);
            bool percentage = false, length = false;
            svg_dasharray_math_shape(root, percentage, length);
            if (percentage && length && result.dimension) {
                // A mixed calculation is not one absolute length: keep its
                // percentage and its px part symbolic for the computed value.
                // The used value above has already resolved both against the
                // current SVG viewport and clamped the result to zero.
                one_computed = calc_detail::serialize_root(root);
            } else if (result.dimension) {
                if (percentage) one_computed = calc_num_text(std::max(0.0, result.percent)) + "%";
                else one_computed = calc_num_text(std::max(0.0, result.px)) + "px";
            } else {
                one_computed = calc_num_text(std::max(0.0, result.number)) + "px";
            }
        }
        if (!std::isfinite(one_used) || one_used < 0.0f) return false;
        if (!computed.empty()) computed += ", ";
        computed += one_computed;
        used.push_back(one_used);
    }
    return !used.empty();
}

bool svg_spacing_number(std::string_view raw, double& number, std::string& unit) {
    if (raw.empty()) return false;
    std::size_t at = 0;
    if (raw[at] == '+' || raw[at] == '-') ++at;
    std::size_t digits = 0;
    while (at < raw.size() && std::isdigit(static_cast<unsigned char>(raw[at]))) { ++at; ++digits; }
    if (at < raw.size() && raw[at] == '.') {
        const std::size_t dot = at++;
        while (at < raw.size() && std::isdigit(static_cast<unsigned char>(raw[at]))) { ++at; ++digits; }
        if (at == dot + 1) return false;
    }
    if (digits == 0) return false;
    if (at < raw.size() && (raw[at] == 'e' || raw[at] == 'E')) {
        std::size_t exponent = at + 1;
        if (exponent < raw.size() && (raw[exponent] == '+' || raw[exponent] == '-')) ++exponent;
        const std::size_t start = exponent;
        while (exponent < raw.size() && std::isdigit(static_cast<unsigned char>(raw[exponent]))) ++exponent;
        if (exponent != start) at = exponent;
    }
    const std::string numeric(raw.substr(0, at));
    number = std::strtod(numeric.c_str(), nullptr);
    if (!std::isfinite(number)) return false;
    const auto tail = raw.substr(at);
    if (!tail.empty() && std::isspace(static_cast<unsigned char>(tail.front()))) return false;
    unit = to_lower_ascii(tail);
    return true;
}

bool svg_spacing_calc_units(const CalcNode& node) {
    if (node.kind == CalcNode::Dimension && !svg_spacing_unit(node.unit)) return false;
    for (const auto& child : node.children) if (!svg_spacing_calc_units(child)) return false;
    return true;
}

void svg_spacing_calc_prepare(CalcNode& node, float font_size, const StyleResolver& resolver) {
    if (node.kind == CalcNode::Dimension) {
        const std::string& unit = node.unit;
        if (unit == "ex" || unit == "ch") {
            node.number *= font_size * 0.5f;
            node.unit = "px";
        } else if (unit.find('v') != std::string::npos && svg_spacing_unit(unit)) {
            node.number *= resolver.length_value("1" + unit, 0.0f);
            node.unit = "px";
        }
    }
    for (auto& child : node.children) svg_spacing_calc_prepare(child, font_size, resolver);
}

bool svg_spacing_syntax(std::string_view raw, bool presentation = false) {
    const std::string value = to_lower_ascii(trim_wsp(raw));
    if (value.empty() || value.find_first_of(";{}!") != std::string::npos) return false;
    if (value == "normal" || svg_spacing_wide(value)) return true;
    const auto var = css_scan_var_functions(value);
    if (var == CssVarScan::Broken) return false;
    if (var == CssVarScan::Present) {
        const auto open = value.find('(');
        if (open == std::string_view::npos || value.back() != ')') return false;
        const auto name = std::string_view(value).substr(0, open);
        return name == "var" || name == "calc" || name == "min" || name == "max" ||
               name == "clamp" || name == "abs" || name == "sign";
    }
    const auto open = value.find('(');
    if (open != std::string_view::npos) {
        const auto name = std::string_view(value).substr(0, open);
        if (name != "calc" && name != "min" && name != "max" && name != "clamp" &&
            name != "abs" && name != "sign") return false;
        if (value.back() != ')') return false;
        CalcNode root;
        if (!calc_parse(value, root) || !svg_spacing_calc_units(root)) return false;
        const int kind = calc_classify(root);
        if (presentation && kind == 0 && calc_detail::operator_spacing_ok(value)) {
            double zero = 0.0;
            if (calc_eval_number(value, CalcContext{}, zero) && zero == 0.0) return true;
        }
        if (calc_refused(value)) return false;
        if (kind == 1) return true;
        double zero = 0.0;
        return kind == 0 && calc_eval_number(value, CalcContext{}, zero) && zero == 0.0;
    }
    double number = 0.0;
    std::string unit;
    if (!svg_spacing_number(value, number, unit)) return false;
    if (unit.empty()) return presentation || number == 0.0;
    return svg_spacing_unit(unit);
}

std::optional<float> svg_spacing_length(std::string_view raw, float font_size,
                                        const StyleResolver& resolver, bool presentation = false) {
    const std::string value = to_lower_ascii(trim_wsp(raw));
    if (value == "normal" || value == "initial") return 0.0f;
    if (!svg_spacing_syntax(value, presentation)) return std::nullopt;
    double number = 0.0;
    std::string unit;
    if (svg_spacing_number(value, number, unit)) {
        if (unit.empty() || unit == "px") return static_cast<float>(number);
        if (unit == "%") return static_cast<float>(number * font_size / 100.0);
        if (unit == "em") return static_cast<float>(number * font_size);
        if (unit == "ex" || unit == "ch") return static_cast<float>(number * font_size * 0.5);
        return resolver.length_value(value, 0.0f);
    }
    CalcNode root;
    if (!calc_parse(value, root)) return std::nullopt;
    svg_spacing_calc_prepare(root, font_size, resolver);
    CalcContext context;
    context.em = font_size;
    context.rem = resolver.length_value("1rem", 16.0f);
    context.percent_basis = font_size;
    CalcTriple result;
    if (calc_eval(root, context, result)) {
        if (result.dimension) return static_cast<float>(result.px + result.percent * font_size / 100.0);
        if (result.number == 0.0) return 0.0f;
    }
    return std::nullopt;
}

void apply_style_property(SvgStyle& style, std::string_view prop_raw, std::string_view val_raw, float ref_size) {
    std::string prop = to_lower_ascii(trim_wsp(prop_raw));
    std::string_view val = trim_wsp(val_raw);
    if (prop.empty() || val.empty()) return;

    // Strip trailing !important if present
    if (val.size() >= 10) {
        std::string lower_tail = to_lower_ascii(val.substr(val.size() - 10));
        if (lower_tail == "!important") {
            val = trim_wsp(val.substr(0, val.size() - 10));
        }
    }
    std::string val_lower = to_lower_ascii(val);
    if (val_lower == "inherit") return;

    if (prop == "color") {
        Color c;
        if (parse_svg_color(val, c, style.color)) style.color = c;
    } else if (prop == "fill") {
        parse_paint_server(val, style.fill, style.color);
    } else if (prop == "stroke") {
        parse_paint_server(val, style.stroke, style.color);
    } else if (prop == "stroke-width") {
        float w = 1.0f;
        if (parse_float_value(val, w, ref_size) && w >= 0.0f) style.stroke_width = w;
    } else if (prop == "stroke-linecap") {
        if (val_lower == "butt" || val_lower == "round" || val_lower == "square") {
            style.stroke_linecap = val_lower;
        }
    } else if (prop == "stroke-linejoin") {
        if (val_lower == "miter" || val_lower == "round" || val_lower == "bevel") {
            style.stroke_linejoin = val_lower;
        }
    } else if (prop == "stroke-miterlimit") {
        float m = 4.0f;
        if (parse_float_value(val, m, 1.0f) && m >= 1.0f) style.stroke_miterlimit = m;
    } else if (prop == "stroke-dasharray") {
        if (val_lower == "none") {
            style.stroke_dasharray.clear();
        } else {
            // This is the no-document-cascade path (bounding-box and marker
            // helpers). The main painter supplies the real viewport through
            // SvgFontCascade; ref_size is already its normalized diagonal.
            CalcContext context;
            context.em = style.font_size;
            context.rem = 16.0f;
            context.percent_basis = ref_size;
            std::string computed;
            std::vector<float> nums;
            if (svg_dasharray_resolve(val, context, ref_size, ref_size, computed, nums))
                style.stroke_dasharray = std::move(nums);
        }
    } else if (prop == "stroke-dashoffset") {
        float off = 0.0f;
        if (parse_float_value(val, off, ref_size)) style.stroke_dashoffset = off;
    } else if (svg_opacity_property(prop)) {
        if (val_lower == "initial") {
            if (prop == "opacity") style.opacity = 1.0f;
            else if (prop == "fill-opacity") style.fill_opacity = 1.0f;
            else style.stroke_opacity = 1.0f;
        } else if (val_lower == "unset" && prop == "opacity") style.opacity = 1.0f;
        else if (auto op = svg_opacity_value(val)) {
            if (prop == "opacity") style.opacity = *op;
            else if (prop == "fill-opacity") style.fill_opacity = *op;
            else style.stroke_opacity = *op;
        }
    } else if (prop == "fill-rule") {
        if (val_lower == "evenodd") style.fill_rule = FillRule::EvenOdd;
        else if (val_lower == "nonzero") style.fill_rule = FillRule::NonZero;
    } else if (prop == "font-size") {
        float size = 0.0f;
        if (val_lower.ends_with("em")) {
            if (parse_float_value(val.substr(0, val.size() - 2), size)) size *= style.font_size;
        } else if (val_lower.ends_with("%")) {
            parse_float_value(val, size, style.font_size);
        } else {
            parse_float_value(val, size);
        }
        if (size > 0.0f && size <= 160.0f) style.font_size = size;
    } else if (prop == "font-family") {
        style.font_family = std::string(val);
    } else if (prop == "font-weight") {
        if (val_lower == "normal") style.font_weight = 400;
        else if (val_lower == "bold" || val_lower == "bolder") style.font_weight = 700;
        else if (val_lower == "lighter") style.font_weight = 300;
        else {
            float weight = 0.0f;
            if (parse_float_value(val, weight) && weight >= 1.0f && weight <= 1000.0f)
                style.font_weight = static_cast<int>(weight);
        }
    } else if (prop == "font-style") {
        if (val_lower == "normal" || val_lower == "italic" || val_lower == "oblique")
            style.font_style = val_lower;
    } else if (prop == "letter-spacing") {
        SvgSpacing spacing;
        if (parse_svg_spacing(val, spacing)) style.letter_spacing = spacing;
    } else if (prop == "word-spacing") {
        SvgSpacing spacing;
        if (parse_svg_spacing(val, spacing)) style.word_spacing = spacing;
    } else if (prop == "text-anchor") {
        if (val_lower == "start" || val_lower == "middle" || val_lower == "end")
            style.text_anchor = val_lower;
    } else if (prop == "display") {
        if (val_lower == "none") style.display_none = true;
    } else if (prop == "visibility") {
        if (val_lower == "hidden" || val_lower == "collapse") style.visible = false;
        else if (val_lower == "visible") style.visible = true;
    }
}

void parse_inline_style_attr(SvgStyle& style, std::string_view css_text, float ref_size,
                             bool skip_paint = false) {
    size_t i = 0;
    const size_t n = css_text.size();
    while (i < n) {
        const size_t semi = css_text.find(';', i);
        const std::string_view decl = (semi == std::string_view::npos)
            ? css_text.substr(i)
            : css_text.substr(i, semi - i);
        const size_t colon = decl.find(':');
        if (colon != std::string_view::npos) {
            const std::string property = to_lower_ascii(trim_wsp(decl.substr(0, colon)));
            if (!skip_paint || !svg_paint_property(property))
                apply_style_property(style, property, decl.substr(colon + 1), ref_size);
        }
        if (semi == std::string_view::npos) break;
        i = semi + 1;
    }
}

// The SVG painter's own style has paint servers that the document cascade
// does not model. Font size and spacing are modeled there; paint and spacing
// probes preserve the winning declaration and SVG-specific values stay here.
// The probes reset in an unnameable, first layer so they cannot hide author
// declarations, including ones in a real layer.
constexpr char kSvgFontProbeLayer[] = "!svg-font-probe";
constexpr char kSvgFontProbe[] = "--litebird-svg-font-size-probe-1366";
constexpr char kSvgFillProbe[] = "--litebird-svg-fill-probe-1431";
constexpr char kSvgStrokeProbe[] = "--litebird-svg-stroke-probe-1431";
constexpr char kSvgColorProbe[] = "--litebird-svg-color-probe-1431";
constexpr char kSvgOpacityProbe[] = "--litebird-svg-opacity-probe-1471";
constexpr char kSvgFillOpacityProbe[] = "--litebird-svg-fill-opacity-probe-1471";
constexpr char kSvgStrokeOpacityProbe[] = "--litebird-svg-stroke-opacity-probe-1471";
constexpr char kSvgFillValue[] = "--litebird-svg-fill-value-1431";
constexpr char kSvgStrokeValue[] = "--litebird-svg-stroke-value-1431";
constexpr char kSvgColorValue[] = "--litebird-svg-color-value-1431";
constexpr char kSvgOpacityValue[] = "--litebird-svg-opacity-value-1471";
constexpr char kSvgFillOpacityValue[] = "--litebird-svg-fill-opacity-value-1471";
constexpr char kSvgStrokeOpacityValue[] = "--litebird-svg-stroke-opacity-value-1471";
// Phase 1521: the stroke geometry properties and fill-rule, on the same
// machinery. All six are inherited; stroke-width and stroke-dashoffset are
// lengths (canonicalised to px in resolve_paints), stroke-miterlimit a
// number, the other three keywords.
constexpr char kSvgStrokeWidthProbe[] = "--litebird-svg-stroke-width-probe-1521";
constexpr char kSvgStrokeLinecapProbe[] = "--litebird-svg-stroke-linecap-probe-1521";
constexpr char kSvgStrokeLinejoinProbe[] = "--litebird-svg-stroke-linejoin-probe-1521";
constexpr char kSvgStrokeMiterlimitProbe[] = "--litebird-svg-stroke-miterlimit-probe-1521";
constexpr char kSvgStrokeDashoffsetProbe[] = "--litebird-svg-stroke-dashoffset-probe-1521";
constexpr char kSvgFillRuleProbe[] = "--litebird-svg-fill-rule-probe-1521";
// Phase 1639: dasharray is a list, so it has its own probe and two resolved
// forms. The value is the computed list; the used value is the px list the
// canvas consumes. Nested-viewport percentage bases remain Phase 1521's open
// clause and are not changed here.
constexpr char kSvgStrokeDasharrayProbe[] = "--litebird-svg-stroke-dasharray-probe-1639";
constexpr char kSvgStrokeDasharrayValue[] = "--litebird-svg-stroke-dasharray-value-1639";
constexpr char kSvgStrokeDasharrayUsedValue[] = "--litebird-svg-stroke-dasharray-used-value-1639";
constexpr char kSvgStrokeWidthValue[] = "--litebird-svg-stroke-width-value-1521";
constexpr char kSvgStrokeLinecapValue[] = "--litebird-svg-stroke-linecap-value-1521";
constexpr char kSvgStrokeLinejoinValue[] = "--litebird-svg-stroke-linejoin-value-1521";
constexpr char kSvgStrokeMiterlimitValue[] = "--litebird-svg-stroke-miterlimit-value-1521";
constexpr char kSvgStrokeDashoffsetValue[] = "--litebird-svg-stroke-dashoffset-value-1521";
constexpr char kSvgFillRuleValue[] = "--litebird-svg-fill-rule-value-1521";
// Phase 1595: display and visibility use the same cascade probes as the
// other SVG properties. They are not paint servers, but they need the same
// origin, layer, inline and rollback bookkeeping before the painter reads
// them.
constexpr char kSvgDisplayProbe[] = "--litebird-svg-display-probe-1595";
constexpr char kSvgVisibilityProbe[] = "--litebird-svg-visibility-probe-1595";
constexpr char kSvgDisplayValue[] = "--litebird-svg-display-value-1595";
constexpr char kSvgVisibilityValue[] = "--litebird-svg-visibility-value-1595";

// The Phase 1521 family: every property it admits to the cascade.
bool svg_geometry_property(std::string_view property) {
    return property == "stroke-width" || property == "stroke-linecap" || property == "stroke-linejoin" ||
           property == "stroke-miterlimit" || property == "stroke-dashoffset" || property == "fill-rule";
}

bool svg_display_or_visibility(std::string_view property) {
    return property == "display" || property == "visibility";
}

bool svg_paint_property(std::string_view property) {
    return property == "fill" || property == "stroke" || property == "color" ||
           property == "stroke-dasharray" || svg_opacity_property(property) ||
           svg_geometry_property(property) || svg_display_or_visibility(property);
}

bool svg_paint_bucket_name(std::string_view name) {
    return name.starts_with("--litebird-svg-fill-bucket-1431-") ||
           name.starts_with("--litebird-svg-stroke-bucket-1431-") ||
           name.starts_with("--litebird-svg-color-bucket-1431-") ||
           name.starts_with("--litebird-svg-opacity-bucket-1471-") ||
           name.starts_with("--litebird-svg-fill-opacity-bucket-1471-") ||
           name.starts_with("--litebird-svg-stroke-opacity-bucket-1471-") ||
           name.starts_with("--litebird-svg-stroke-width-bucket-1521-") ||
           name.starts_with("--litebird-svg-stroke-linecap-bucket-1521-") ||
           name.starts_with("--litebird-svg-stroke-linejoin-bucket-1521-") ||
           name.starts_with("--litebird-svg-stroke-miterlimit-bucket-1521-") ||
           name.starts_with("--litebird-svg-stroke-dashoffset-bucket-1521-") ||
           name.starts_with("--litebird-svg-stroke-dasharray-bucket-1639-") ||
           name.starts_with("--litebird-svg-fill-rule-bucket-1521-") ||
           name.starts_with("--litebird-svg-display-bucket-1595-") ||
           name.starts_with("--litebird-svg-visibility-bucket-1595-");
}

bool svg_internal_paint_property(std::string_view name) {
    return name == kSvgFontProbe || name == kSvgFillProbe || name == kSvgStrokeProbe || name == kSvgColorProbe ||
           name == kSvgOpacityProbe || name == kSvgFillOpacityProbe || name == kSvgStrokeOpacityProbe ||
           name == kSvgStrokeWidthProbe || name == kSvgStrokeLinecapProbe || name == kSvgStrokeLinejoinProbe ||
           name == kSvgStrokeMiterlimitProbe || name == kSvgStrokeDashoffsetProbe || name == kSvgFillRuleProbe ||
           name == kSvgStrokeDasharrayProbe || name == kSvgDisplayProbe || name == kSvgVisibilityProbe ||
           name == kSvgFillValue || name == kSvgStrokeValue || name == kSvgColorValue ||
           name == kSvgOpacityValue || name == kSvgFillOpacityValue || name == kSvgStrokeOpacityValue ||
           name == kSvgStrokeWidthValue || name == kSvgStrokeLinecapValue || name == kSvgStrokeLinejoinValue ||
           name == kSvgStrokeMiterlimitValue || name == kSvgStrokeDashoffsetValue || name == kSvgFillRuleValue ||
           name == kSvgStrokeDasharrayValue || name == kSvgStrokeDasharrayUsedValue ||
           name == kSvgDisplayValue || name == kSvgVisibilityValue || svg_paint_bucket_name(name);
}

struct SvgPaintWinner {
    bool important{false};
    std::string bucket, value;
};

const char* svg_paint_probe(std::string_view property);

std::optional<SvgPaintWinner> svg_paint_winner(const ComputedStyle& style, std::string_view property) {
    const auto it = style.custom_properties.find(svg_paint_probe(property));
    if (it == style.custom_properties.end() || it->second.size() < 4 ||
        (it->second[0] != 'n' && it->second[0] != 'i') || it->second[1] != ':') return std::nullopt;
    const std::size_t colon = it->second.find(':', 2);
    if (colon == std::string::npos || colon == 2 || colon + 1 == it->second.size()) return std::nullopt;
    return SvgPaintWinner{it->second[0] == 'i', it->second.substr(2, colon - 2), it->second.substr(colon + 1)};
}

bool svg_paint_hint_element(const std::shared_ptr<Element>& el) {
    if (!el) return false;
    if (el->element_namespace() == ElementNamespace::SVG) return true;
    const std::string tag = to_lower_ascii(el->tag_name());
    if (tag == "svg") return true;
    static const std::unordered_set<std::string> tags = {
        "a", "circle", "ellipse", "g", "line", "path", "polygon", "polyline", "rect", "symbol",
        "text", "textpath", "tspan", "use", "foreignobject", "image", "marker", "pattern"
    };
    if (!tags.count(tag)) return false;
    for (auto node = el->parent(); node; node = node->parent()) {
        if (auto parent = std::dynamic_pointer_cast<Element>(node)) {
            if (to_lower_ascii(parent->tag_name()) == "svg") return true;
        }
    }
    return false;
}

std::string svg_color_value(const Color& color) {
    return CssColor::from_srgb8(color).serialize_computed();
}

std::string svg_paint_initial(std::string_view property) {
    if (property == "display") return "inline";
    if (property == "visibility") return "visible";
    if (property == "stroke-dasharray") return "none";
    if (svg_opacity_property(property)) return "1";
    if (property == "stroke-width") return "1";
    if (property == "stroke-dashoffset") return "0";
    if (property == "stroke-miterlimit") return "4";
    if (property == "stroke-linecap") return "butt";
    if (property == "stroke-linejoin") return "miter";
    if (property == "fill-rule") return "nonzero";
    return property == "stroke" ? "none" : "black";
}

std::string svg_display_value(Display display) {
    switch (display) {
    case Display::Inline: return "inline";
    case Display::Block: return "block";
    case Display::Flex: return "flex";
    case Display::Grid: return "grid";
    case Display::None: return "none";
    case Display::InlineBlock: return "inline-block";
    case Display::InlineFlex: return "inline-flex";
    case Display::InlineGrid: return "inline-grid";
    case Display::Table: return "table";
    case Display::InlineTable: return "inline-table";
    case Display::TableRow: return "table-row";
    case Display::TableCell: return "table-cell";
    case Display::TableRowGroup: return "table-row-group";
    case Display::TableColumn: return "table-column";
    case Display::TableColumnGroup: return "table-column-group";
    case Display::TableCaption: return "table-caption";
    case Display::Contents: return "contents";
    case Display::ListItem: return "list-item";
    case Display::FlowRoot: return "flow-root";
    }
    return "inline";
}

Display svg_display_from_value(std::string_view raw) {
    const std::string value = to_lower_ascii(trim_wsp(raw));
    if (value == "none") return Display::None;
    if (value == "block" || value == "block flow" || value == "block ruby" || value == "block list-item") return Display::Block;
    if (value == "flex" || value == "block flex") return Display::Flex;
    if (value == "grid" || value == "block grid") return Display::Grid;
    if (value == "inline-block" || value == "inline flow-root") return Display::InlineBlock;
    if (value == "inline-flex" || value == "inline flex") return Display::InlineFlex;
    if (value == "inline-grid" || value == "inline grid") return Display::InlineGrid;
    if (value == "table" || value == "block table") return Display::Table;
    if (value == "inline-table" || value == "inline table") return Display::InlineTable;
    if (value == "table-row") return Display::TableRow;
    if (value == "table-cell") return Display::TableCell;
    if (value == "table-row-group" || value == "table-header-group" || value == "table-footer-group") return Display::TableRowGroup;
    if (value == "table-column") return Display::TableColumn;
    if (value == "table-column-group") return Display::TableColumnGroup;
    if (value == "table-caption") return Display::TableCaption;
    if (value == "contents") return Display::Contents;
    if (value == "list-item") return Display::ListItem;
    if (value == "flow-root" || value == "block flow-root") return Display::FlowRoot;
    return Display::Inline;
}

std::string svg_visibility_value(Visibility visibility) {
    if (visibility == Visibility::Hidden) return "hidden";
    if (visibility == Visibility::Collapse) return "collapse";
    return "visible";
}

Visibility svg_visibility_from_value(std::string_view raw) {
    const std::string value = to_lower_ascii(trim_wsp(raw));
    if (value == "hidden") return Visibility::Hidden;
    if (value == "collapse") return Visibility::Collapse;
    return Visibility::Visible;
}

bool svg_css_wide(std::string_view value) {
    const std::string lower = to_lower_ascii(trim_wsp(value));
    return lower == "inherit" || lower == "initial" || lower == "unset" ||
           lower == "revert" || lower == "revert-layer";
}

std::optional<std::string> svg_paint_value(std::string_view property, std::string_view raw) {
    const std::string value(trim_wsp(raw));
    if (value.empty()) return std::nullopt;
    if (svg_css_wide(value)) return value;
    const CssVarScan vars = css_scan_var_functions(value);
    if (vars == CssVarScan::Broken) return std::nullopt;
    if (svg_display_or_visibility(property)) {
        if (vars == CssVarScan::Present) return value;
        if (!css_keyword_value_is_valid(property, value)) return std::nullopt;
        return to_lower_ascii(value);
    }
    if (property == "stroke-dasharray")
        return svg_dasharray_syntax(value) ? std::optional<std::string>(value) : std::nullopt;
    if (svg_opacity_property(property))
        return svg_opacity_syntax(value) ? std::optional<std::string>(value) : std::nullopt;
    if (svg_geometry_property(property)) {
        if (vars == CssVarScan::Present) return value;
        if (property == "stroke-width" || property == "stroke-dashoffset")
            return svg_geometry_syntax(value, true) ? std::optional<std::string>(value) : std::nullopt;
        if (property == "stroke-miterlimit")
            return svg_geometry_syntax(value, false) ? std::optional<std::string>(value) : std::nullopt;
        const std::string lower = to_lower_ascii(value);
        if (property == "stroke-linecap") {
            if (lower == "butt" || lower == "round" || lower == "square") return lower;
            return std::nullopt;
        }
        if (property == "stroke-linejoin") {
            if (lower == "miter" || lower == "round" || lower == "bevel") return lower;
            return std::nullopt;
        }
        if (lower == "nonzero" || lower == "evenodd") return lower;
        return std::nullopt;
    }
    if (vars == CssVarScan::Present) return value;
    if (property == "color") return CssColor::is_valid_syntax(value) ? std::optional<std::string>(value) : std::nullopt;
    if (property == "fill" || property == "stroke") {
        PaintServer paint;
        if (parse_paint_server(value, paint, Color::black())) return value;
    }
    return std::nullopt;
}

const char* svg_paint_probe(std::string_view property) {
    if (property == "display") return kSvgDisplayProbe;
    if (property == "visibility") return kSvgVisibilityProbe;
    if (property == "fill") return kSvgFillProbe;
    if (property == "stroke") return kSvgStrokeProbe;
    if (property == "opacity") return kSvgOpacityProbe;
    if (property == "fill-opacity") return kSvgFillOpacityProbe;
    if (property == "stroke-opacity") return kSvgStrokeOpacityProbe;
    if (property == "stroke-width") return kSvgStrokeWidthProbe;
    if (property == "stroke-linecap") return kSvgStrokeLinecapProbe;
    if (property == "stroke-linejoin") return kSvgStrokeLinejoinProbe;
    if (property == "stroke-miterlimit") return kSvgStrokeMiterlimitProbe;
    if (property == "stroke-dashoffset") return kSvgStrokeDashoffsetProbe;
    if (property == "stroke-dasharray") return kSvgStrokeDasharrayProbe;
    if (property == "fill-rule") return kSvgFillRuleProbe;
    return kSvgColorProbe;
}

const char* svg_paint_computed(std::string_view property) {
    if (property == "display") return kSvgDisplayValue;
    if (property == "visibility") return kSvgVisibilityValue;
    if (property == "fill") return kSvgFillValue;
    if (property == "stroke") return kSvgStrokeValue;
    if (property == "opacity") return kSvgOpacityValue;
    if (property == "fill-opacity") return kSvgFillOpacityValue;
    if (property == "stroke-opacity") return kSvgStrokeOpacityValue;
    if (property == "stroke-width") return kSvgStrokeWidthValue;
    if (property == "stroke-linecap") return kSvgStrokeLinecapValue;
    if (property == "stroke-linejoin") return kSvgStrokeLinejoinValue;
    if (property == "stroke-miterlimit") return kSvgStrokeMiterlimitValue;
    if (property == "stroke-dashoffset") return kSvgStrokeDashoffsetValue;
    if (property == "stroke-dasharray") return kSvgStrokeDasharrayValue;
    if (property == "fill-rule") return kSvgFillRuleValue;
    return kSvgColorValue;
}

std::string svg_paint_bucket(std::string_view layer, bool inline_style = false) {
    if (inline_style) return "s";
    if (layer.empty()) return "u";
    static constexpr char hex[] = "0123456789abcdef";
    std::string out = "l";
    for (unsigned char c : layer) { out += hex[c >> 4]; out += hex[c & 15]; }
    return out;
}

std::string svg_paint_bucket_property(std::string_view property, bool important, const std::string& bucket) {
    const char* stamp = svg_opacity_property(property) ? "1471" :
                        property == "stroke-dasharray" ? "1639" :
                        svg_geometry_property(property) ? "1521" :
                        svg_display_or_visibility(property) ? "1595" : "1431";
    return "--litebird-svg-" + std::string(property) + "-bucket-" + stamp + "-" +
           (important ? "i-" : "n-") + bucket;
}

void svg_add_paint_probes(std::vector<Declaration>& out, const Declaration& declaration,
                          const std::string& bucket) {
    const std::string prefix = std::string(declaration.important ? "i:" : "n:") + bucket + ":";
    out.push_back({svg_paint_probe(declaration.property), prefix + declaration.value, declaration.important});
    out.push_back({svg_paint_bucket_property(declaration.property, declaration.important, bucket),
                   declaration.value, declaration.important});
}

constexpr char kSvgLetterProbe[] = "--litebird-svg-letter-spacing-probe-1428";
constexpr char kSvgWordProbe[] = "--litebird-svg-word-spacing-probe-1428";

const char* svg_spacing_probe(int property) { return property == 0 ? kSvgLetterProbe : kSvgWordProbe; }

std::string svg_spacing_layer_probe(int property, const std::string& layer) {
    std::string out(svg_spacing_probe(property));
    if (layer.empty()) return out + "-unlayered";
    out += "-layer-";
    constexpr char hex[] = "0123456789abcdef";
    for (unsigned char c : layer) {
        out.push_back(hex[c >> 4]);
        out.push_back(hex[c & 15]);
    }
    return out;
}

void svg_erase_spacing_probes(std::unordered_map<std::string, std::string>& properties) {
    for (auto it = properties.begin(); it != properties.end();) {
        if (it->first.starts_with(kSvgLetterProbe) || it->first.starts_with(kSvgWordProbe)) it = properties.erase(it);
        else ++it;
    }
}

struct SvgInlineSpacing {
    std::array<std::optional<std::string>, 2> normal, important;
};

SvgInlineSpacing svg_inline_spacing(const std::shared_ptr<Element>& el) {
    SvgInlineSpacing out;
    std::string raw;
    if (!get_attr_ci(el, "style", raw)) return out;
    const std::string lower = to_lower_ascii(raw);
    if (lower.find("spacing") == std::string::npos && lower.find("all") == std::string::npos &&
        lower.find('\\') == std::string::npos) return out;
    const auto sheet = CssParser::parse("*{" + raw + "}");
    for (const auto& rule : sheet.rules) {
        for (const auto& declaration : rule.declarations) {
            const int property = svg_spacing_property(declaration.property);
            if (property >= 0 && svg_spacing_syntax(declaration.value)) {
                (declaration.important ? out.important : out.normal)[property] = declaration.value;
            } else if (declaration.property == "all" && svg_spacing_wide(to_lower_ascii(trim_wsp(declaration.value)))) {
                for (int i = 0; i < 2; ++i)
                    (declaration.important ? out.important : out.normal)[i] = declaration.value;
            }
        }
    }
    return out;
}

bool svg_css_keyword_at(std::string_view text, std::size_t at, std::string_view keyword) {
    if (at + keyword.size() > text.size()) return false;
    for (std::size_t i = 0; i < keyword.size(); ++i) {
        char c = text[at + i];
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
        if (c != keyword[i]) return false;
    }
    if (at + keyword.size() == text.size()) return true;
    const unsigned char next = static_cast<unsigned char>(text[at + keyword.size()]);
    return !(std::isalnum(next) || next == '_' || next == '-' || next >= 0x80);
}

void svg_skip_css_trivia(std::string_view text, std::size_t& at) {
    while (at < text.size()) {
        if (std::isspace(static_cast<unsigned char>(text[at]))) { ++at; continue; }
        if (at + 1 < text.size() && text[at] == '/' && text[at + 1] == '*') {
            const std::size_t close = text.find("*/", at + 2);
            at = close == std::string_view::npos ? text.size() : close + 2;
            continue;
        }
        break;
    }
}

std::string svg_css_string(std::string_view text, std::size_t& at) {
    if (at >= text.size() || (text[at] != '\'' && text[at] != '"')) return {};
    const char quote = text[at++];
    std::string out;
    while (at < text.size() && text[at] != quote) {
        if (text[at] == '\\' && at + 1 < text.size()) {
            ++at;
            if (text[at] == '\n') { ++at; continue; }
            if (text[at] == '\r') {
                ++at;
                if (at < text.size() && text[at] == '\n') ++at;
                continue;
            }
        }
        out.push_back(text[at++]);
    }
    if (at < text.size()) ++at;
    return out;
}

bool svg_css_type(std::string_view type) {
    type = trim_wsp(type);
    if (type.empty()) return true;
    const auto semi = type.find(';');
    if (semi != std::string_view::npos) type = trim_wsp(type.substr(0, semi));
    return to_lower_ascii(type) == "text/css";
}

std::string svg_wrap_media(std::string css, std::string_view media) {
    media = trim_wsp(media);
    if (media.empty() || to_lower_ascii(media) == "all" || to_lower_ascii(media) == "screen") return css;
    return "@media " + std::string(media) + " {\n" + css + "\n}";
}

struct SvgImportOptions {
    std::string layer, media, supports;
    bool anonymous_layer{false};
    bool valid{true};
};

SvgImportOptions svg_import_options(std::string_view raw) {
    SvgImportOptions out;
    std::size_t at = 0;
    svg_skip_css_trivia(raw, at);
    if (svg_css_keyword_at(raw, at, "layer")) {
        at += 5;
        svg_skip_css_trivia(raw, at);
        if (at < raw.size() && raw[at] == '(') {
            const std::size_t open = at++;
            int depth = 1;
            while (at < raw.size() && depth > 0) {
                if (raw[at] == '(') ++depth;
                else if (raw[at] == ')') --depth;
                ++at;
            }
            if (depth != 0) { out.valid = false; return out; }
            out.layer = std::string(trim_wsp(raw.substr(open + 1, at - open - 2)));
            if (out.layer.empty()) out.valid = false;
        } else out.anonymous_layer = true;
        svg_skip_css_trivia(raw, at);
    }
    if (svg_css_keyword_at(raw, at, "supports")) {
        at += 8;
        svg_skip_css_trivia(raw, at);
        if (at >= raw.size() || raw[at] != '(') { out.valid = false; return out; }
        const std::size_t open = at++;
        int depth = 1;
        char quote = 0;
        while (at < raw.size() && depth > 0) {
            const char c = raw[at++];
            if (quote) { if (c == '\\' && at < raw.size()) ++at; else if (c == quote) quote = 0; }
            else if (c == '\'' || c == '"') quote = c;
            else if (c == '(') ++depth;
            else if (c == ')') --depth;
        }
        if (depth != 0) { out.valid = false; return out; }
        out.supports = std::string(raw.substr(open, at - open));
        svg_skip_css_trivia(raw, at);
    }
    out.media = std::string(trim_wsp(raw.substr(at)));
    return out;
}

std::string svg_pi_attribute(std::string_view data, std::string_view name) {
    std::size_t at = 0;
    while (at < data.size()) {
        svg_skip_css_trivia(data, at);
        const std::size_t start = at;
        while (at < data.size() && data[at] != '=' && !std::isspace(static_cast<unsigned char>(data[at]))) ++at;
        if (at == start) { if (at < data.size()) ++at; continue; }
        const std::string key = to_lower_ascii(data.substr(start, at - start));
        svg_skip_css_trivia(data, at);
        if (at >= data.size() || data[at] != '=') continue;
        ++at;
        svg_skip_css_trivia(data, at);
        std::string value;
        if (at < data.size() && (data[at] == '\'' || data[at] == '"')) {
            value = svg_css_string(data, at);
        } else {
            const std::size_t value_start = at;
            while (at < data.size() && !std::isspace(static_cast<unsigned char>(data[at]))) ++at;
            value = std::string(data.substr(value_start, at - value_start));
        }
        if (key == name) return value;
    }
    return {};
}

// `CssParser` deliberately drops @import. Expand the leading imports through
// DocumentStyles' loader so the same cache, URL base and resource policy are
// used as layout's; keep the importing sheet's own rules after those imports.
std::string svg_expand_imports(const Document& doc, const std::string& css, const std::string& base,
                               StyleSheetCache& cache, std::unordered_set<std::string>& visited, int depth) {
    if (depth >= 4 || css.find('@') == std::string::npos) return css;
    std::size_t at = 0;
    svg_skip_css_trivia(css, at);
    if (svg_css_keyword_at(css, at, "@charset")) {
        const std::size_t semi = css.find(';', at);
        if (semi != std::string::npos) { at = semi + 1; svg_skip_css_trivia(css, at); }
    }
    std::size_t body = at;
    std::string expanded;
    bool imported = false;
    while (svg_css_keyword_at(css, at, "@import")) {
        const std::size_t start = at;
        at += 7;
        svg_skip_css_trivia(css, at);
        std::string href;
        if (svg_css_keyword_at(css, at, "url") && at + 3 < css.size() && css[at + 3] == '(') {
            at += 4;
            svg_skip_css_trivia(css, at);
            if (at < css.size() && (css[at] == '\'' || css[at] == '"')) {
                href = svg_css_string(css, at);
                svg_skip_css_trivia(css, at);
                if (at >= css.size() || css[at] != ')') { at = start; break; }
                ++at;
            } else {
                const std::size_t value = at;
                while (at < css.size() && css[at] != ')' && !std::isspace(static_cast<unsigned char>(css[at]))) ++at;
                href = css.substr(value, at - value);
                svg_skip_css_trivia(css, at);
                if (at >= css.size() || css[at] != ')') { at = start; break; }
                ++at;
            }
        } else if (at < css.size() && (css[at] == '\'' || css[at] == '"')) {
            href = svg_css_string(css, at);
        } else { at = start; break; }

        const std::size_t media_start = at;
        int parens = 0;
        char quote = 0;
        while (at < css.size()) {
            const char c = css[at];
            if (quote) {
                if (c == '\\' && at + 1 < css.size()) ++at;
                else if (c == quote) quote = 0;
            } else if (c == '\'' || c == '"') quote = c;
            else if (c == '(') ++parens;
            else if (c == ')' && parens > 0) --parens;
            else if (parens == 0 && (c == ';' || c == '{')) break;
            ++at;
        }
        if (at < css.size() && css[at] == '{') { at = start; break; }
        const SvgImportOptions options = svg_import_options(std::string_view(css).substr(media_start, at - media_start));
        if (at < css.size()) ++at;
        body = at;
        imported = true;
        svg_skip_css_trivia(css, at);
        if (!options.valid) continue;
        if (!options.layer.empty()) expanded += "@layer " + options.layer + ";\n";
        if (!options.supports.empty() && !CssParser::supports_condition_holds(options.supports)) continue;
        if (href.empty()) continue;
        const std::string resolved = ResourceLoader::resolve_url(base, href);
        if (resolved.empty() || !visited.insert(resolved).second) continue;
        std::string sub, final_url;
        if (DocumentStyles::load_import_text(doc, base, href, &cache, sub, final_url)) {
            const bool inserted_final = !final_url.empty() && final_url != resolved && visited.insert(final_url).second;
            const std::string sub_base = final_url.empty() ? resolved : final_url;
            std::string part = svg_expand_imports(doc, sub, sub_base, cache, visited, depth + 1);
            if (!part.empty()) {
                part = svg_wrap_media(std::move(part), options.media);
                if (!options.layer.empty()) part = "@layer " + options.layer + " {\n" + part + "\n}";
                else if (options.anonymous_layer) part = "@layer {\n" + part + "\n}";
                expanded += part + '\n';
            }
            if (inserted_final) visited.erase(final_url);
        }
        visited.erase(resolved);
    }
    if (!imported) return css;
    expanded += css.substr(body);
    return expanded;
}

std::optional<std::string> svg_font_size_value(std::string_view raw, bool presentation = false) {
    std::string value(trim_wsp(raw));
    if (value.empty() || value.find_first_of(";{}!") != std::string::npos) return std::nullopt;
    const std::string lower = to_lower_ascii(value);
    const auto keyword = [&](std::string_view word) { return lower == word; };
    if (keyword("xx-small") || keyword("x-small") || keyword("small") || keyword("medium") ||
        keyword("large") || keyword("x-large") || keyword("xx-large") || keyword("xxx-large") ||
        keyword("smaller") || keyword("larger") || keyword("inherit") || keyword("initial") ||
        keyword("unset") || keyword("revert") || keyword("revert-layer")) return value;
    if (lower.starts_with("calc(") || lower.starts_with("min(") || lower.starts_with("max(") ||
        lower.starts_with("clamp(") || css_begins_with_variable_call(value) || lower.starts_with("env(") ||
        lower.starts_with("abs(") || lower.starts_with("sign(")) {
        int depth = 0;
        for (std::size_t i = 0; i < value.size(); ++i) {
            const char c = value[i];
            if (c == '(') ++depth;
            else if (c == ')' && (--depth < 0 || (depth == 0 && i + 1 != value.size()))) return std::nullopt;
        }
        return depth == 0 && value.back() == ')' ? std::optional<std::string>(value) : std::nullopt;
    }
    std::size_t at = 0;
    if (at < value.size() && (value[at] == '+' || value[at] == '-')) ++at;
    std::size_t digits = 0;
    while (at < value.size() && std::isdigit(static_cast<unsigned char>(value[at]))) { ++at; ++digits; }
    if (at < value.size() && value[at] == '.') {
        ++at;
        const std::size_t fraction = at;
        while (at < value.size() && std::isdigit(static_cast<unsigned char>(value[at]))) { ++at; ++digits; }
        if (at == fraction) return std::nullopt;
    }
    if (digits == 0) return std::nullopt;
    if (at < value.size() && (value[at] == 'e' || value[at] == 'E')) {
        std::size_t exponent = at + 1;
        if (exponent < value.size() && (value[exponent] == '+' || value[exponent] == '-')) ++exponent;
        const std::size_t first = exponent;
        while (exponent < value.size() && std::isdigit(static_cast<unsigned char>(value[exponent]))) ++exponent;
        if (exponent != first) at = exponent;
    }
    const std::string numeric = value.substr(0, at);
    const double number = std::strtod(numeric.c_str(), nullptr);
    if (!std::isfinite(number) || number < 0.0) return std::nullopt;
    if (at < value.size() && std::isspace(static_cast<unsigned char>(value[at]))) return std::nullopt;
    const std::string unit = to_lower_ascii(std::string_view(value).substr(at));
    if (unit.empty()) {
        if (!presentation && number != 0.0) return std::nullopt;
        return numeric + "px";
    }
    if (unit != "px" && unit != "em" && unit != "rem" && unit != "ex" && unit != "ch" &&
        unit != "pt" && unit != "pc" && unit != "in" && unit != "cm" && unit != "mm" && unit != "q" &&
        unit != "%" && unit != "vw" && unit != "vh" && unit != "vmin" && unit != "vmax" &&
        unit != "dvw" && unit != "dvh" && unit != "dvmin" && unit != "dvmax" &&
        unit != "svw" && unit != "svh" && unit != "svmin" && unit != "svmax" &&
        unit != "lvw" && unit != "lvh" && unit != "lvmin" && unit != "lvmax")
        return std::nullopt;
    return value;
}

std::optional<float> svg_simple_font_hint(std::string_view value, const StyleResolver& resolver,
                                           const ComputedStyle* parent) {
    if (value.empty() || (value.front() != '+' && value.front() != '-' && value.front() != '.' &&
                          !std::isdigit(static_cast<unsigned char>(value.front())))) return std::nullopt;
    const std::string text(value);
    std::size_t consumed = 0;
    float number = 0.0f;
    try { number = std::stof(text, &consumed); } catch (...) { return std::nullopt; }
    if (!std::isfinite(number) || number < 0.0f) return std::nullopt;
    const std::string unit = to_lower_ascii(std::string_view(text).substr(consumed));
    if (unit == "px") return number;
    if (unit == "pt" || unit == "pc" || unit == "in" || unit == "cm" || unit == "mm" || unit == "q" ||
        unit == "rem" || unit == "vw" || unit == "vh" || unit == "vmin" || unit == "vmax" ||
        unit == "dvw" || unit == "dvh" || unit == "dvmin" || unit == "dvmax" ||
        unit == "svw" || unit == "svh" || unit == "svmin" || unit == "svmax" ||
        unit == "lvw" || unit == "lvh" || unit == "lvmin" || unit == "lvmax")
        return resolver.length_value(value);
    if (unit == "em" || unit == "ex" || unit == "ch" || unit == "%") {
        const float basis = parent ? (parent->effective_zoom > 0.0f ? parent->font_size / parent->effective_zoom
                                                                     : parent->font_size) : 16.0f;
        if (unit == "%") return basis * (number / 100.0f);
        if (unit == "em") return basis * number;
        return basis * number * 0.5f; // the shared resolver's ex/ch basis
    }
    return std::nullopt;
}

// The font shorthand's size, when the shorthand is syntactically usable. The
// shared resolver recognizes numeric sizes but not every CSS font-size keyword;
// supplying the longhand beside it lets its own cascade resolve those too.
std::optional<std::string> svg_font_shorthand_size(std::string_view raw) {
    const std::string value(trim_wsp(raw));
    if (value.empty()) return std::nullopt;
    const std::string lower = to_lower_ascii(value);
    if (lower == "inherit" || lower == "initial" || lower == "unset" || lower == "revert" || lower == "revert-layer")
        return lower;
    if (lower == "caption" || lower == "icon" || lower == "menu" || lower == "message-box" ||
        lower == "small-caption" || lower == "status-bar") return "medium";
    std::vector<std::string> tokens;
    std::string token;
    int depth = 0;
    char quote = 0;
    bool escape = false;
    for (char c : value) {
        if (escape) { token.push_back(c); escape = false; continue; }
        if (c == '\\') { token.push_back(c); escape = true; continue; }
        if (quote) {
            token.push_back(c);
            if (c == quote) quote = 0;
        } else if (c == '\'' || c == '"') { quote = c; token.push_back(c); }
        else if (c == '(') { ++depth; token.push_back(c); }
        else if (c == ')') { if (--depth < 0) return std::nullopt; token.push_back(c); }
        else if (depth == 0 && std::isspace(static_cast<unsigned char>(c))) {
            if (!token.empty()) { tokens.push_back(std::move(token)); token.clear(); }
        } else token.push_back(c);
    }
    if (quote || depth != 0 || escape) return std::nullopt;
    if (!token.empty()) tokens.push_back(std::move(token));
    if (tokens.size() < 2) return std::nullopt;
    for (std::size_t i = 0; i + 1 < tokens.size(); ++i) {
        const std::string part = tokens[i];
        const std::size_t slash = part.find('/');
        const std::string size = slash == std::string::npos ? part : part.substr(0, slash);
        if (svg_font_size_value(size)) {
            if (slash != std::string::npos && slash + 1 == part.size() && i + 2 >= tokens.size()) return std::nullopt;
            if (i + 1 < tokens.size() && tokens[i + 1] == "/" && i + 3 >= tokens.size()) return std::nullopt;
            if (i + 1 < tokens.size() && tokens[i + 1].size() > 1 && tokens[i + 1][0] == '/' &&
                i + 2 >= tokens.size()) return std::nullopt;
            return size;
        }
    }
    return std::nullopt;
}

bool svg_shorthand_size_needs_longhand(std::string_view size) {
    const std::string lower = to_lower_ascii(size);
    if (lower == "inherit" || lower == "initial" || lower == "unset" || lower == "revert") return false;
    char* end = nullptr;
    const double number = std::strtod(lower.c_str(), &end);
    if (end == lower.c_str()) return true;
    const std::string unit(end);
    if (unit.empty()) return number == 0.0;
    return unit != "px" && unit != "em" && unit != "rem" && unit != "pt" && unit != "%" &&
           unit != "vw" && unit != "vh" && unit != "dvh" && unit != "dvw";
}

Declaration svg_font_probe(const std::string& value, bool important) {
    return {kSvgFontProbe, std::string(important ? "i:" : "n:") + value, important};
}

void svg_filter_font_declarations(std::vector<Declaration>& declarations, const std::string& layer) {
    std::vector<Declaration> filtered;
    const std::string bucket = svg_paint_bucket(layer);
    for (auto& declaration : declarations) {
        if (declaration.property == "font-size") {
            auto value = svg_font_size_value(declaration.value);
            if (!value) continue;
            declaration.value = std::move(*value);
            filtered.push_back(declaration);
            filtered.push_back(svg_font_probe(declaration.value, declaration.important));
            continue;
        } else if (declaration.property == "font") {
            auto size = svg_font_shorthand_size(declaration.value);
            if (!size) continue;
            filtered.push_back(declaration);
            filtered.push_back({"font-size", *size, declaration.important});
            filtered.push_back(svg_font_probe(*size, declaration.important));
            continue;
        } else if (svg_paint_property(declaration.property)) {
            auto value = svg_paint_value(declaration.property, declaration.value);
            if (!value) continue;
            declaration.value = std::move(*value);
            filtered.push_back(declaration);
            svg_add_paint_probes(filtered, declaration, bucket);
            continue;
        } else if (const int property = svg_spacing_property(declaration.property); property >= 0) {
            if (!svg_spacing_syntax(declaration.value)) continue;
            filtered.push_back(declaration);
            const std::string probe = std::string(declaration.important ? "i:" : "n:") + declaration.value;
            filtered.push_back({svg_spacing_probe(property), probe, declaration.important});
            filtered.push_back({svg_spacing_layer_probe(property, layer), probe, declaration.important});
            continue;
        } else if (declaration.property == "all" &&
                   (svg_css_wide(declaration.value) || css_scan_var_functions(declaration.value) == CssVarScan::Present)) {
            filtered.push_back(declaration);
            for (const char* property : {"fill", "stroke", "color", "opacity", "fill-opacity", "stroke-opacity",
                                         "stroke-width", "stroke-linecap", "stroke-linejoin", "stroke-miterlimit",
                                         "stroke-dashoffset", "stroke-dasharray", "fill-rule", "display", "visibility"}) {
                Declaration part{property, declaration.value, declaration.important};
                svg_add_paint_probes(filtered, part, bucket);
            }
            if (svg_spacing_wide(to_lower_ascii(trim_wsp(declaration.value)))) {
                const std::string probe = std::string(declaration.important ? "i:" : "n:") + declaration.value;
                for (int i = 0; i < 2; ++i) {
                    filtered.push_back({svg_spacing_probe(i), probe, declaration.important});
                    filtered.push_back({svg_spacing_layer_probe(i, layer), probe, declaration.important});
                }
            }
            continue;
        }
        filtered.push_back(std::move(declaration));
    }
    declarations = std::move(filtered);
}

StyleSheet svg_font_sheet(std::string_view css) {
    StyleSheet sheet = CssParser::parse(css);
    for (auto& rule : sheet.rules) svg_filter_font_declarations(rule.declarations, rule.layer_name);
    return sheet;
}

// The shared CSS parser accepts arbitrary values for font-size; its resolver
// answers invalid ones as 16px. Filter it and the paint properties for SVG.
// Inline declarations are read directly from the element by the shared resolver,
// so temporarily inject paint probes and filter invalid values while it runs;
// the original attribute is restored before returning and no DOM hooks run.
class SvgInlineFontGuard {
public:
    explicit SvgInlineFontGuard(const std::shared_ptr<Element>& el) {
        auto it = el->m_attributes.find("style");
        if (it == el->m_attributes.end() || it->value.empty()) return;
        const std::string& raw = it->value;
        const std::string lower = to_lower_ascii(raw);
        if (lower.find("font") == std::string::npos && lower.find("fill") == std::string::npos &&
            lower.find("stroke") == std::string::npos && lower.find("color") == std::string::npos &&
            lower.find("opacity") == std::string::npos && lower.find("display") == std::string::npos &&
            lower.find("visibility") == std::string::npos && lower.find("all") == std::string::npos &&
            lower.find('\\') == std::string::npos) return;
        std::string clean;
        bool changed = false;
        auto paint_probes = [&](const Declaration& declaration) {
            std::vector<Declaration> probes;
            svg_add_paint_probes(probes, declaration, svg_paint_bucket({}, true));
            for (const auto& probe : probes) {
                clean += probe.property + ":" + probe.value + (probe.important ? "!important" : "") + ";";
            }
            changed = true;
        };
        for (std::size_t at = 0; at < raw.size();) {
            const std::size_t after = declaration_end(raw, at);
            const std::size_t end = after > at && raw[after - 1] == ';' ? after - 1 : after;
            const std::string segment = raw.substr(at, end - at);
            const auto parsed = CssParser::parse("*{" + segment + "}");
            const auto* d = !parsed.rules.empty() && !parsed.rules[0].declarations.empty()
                ? &parsed.rules[0].declarations.front() : nullptr;
            if (d && d->property == "font-size") {
                auto value = svg_font_size_value(d->value);
                if (!value) changed = true;
                else {
                    (d->important ? m_important : m_normal) = *value;
                    if (*value != d->value) {
                        clean += "font-size:" + *value + (d->important ? "!important" : "") + ";";
                        changed = true;
                    } else clean += segment + ";";
                }
            } else if (d && d->property == "font") {
                auto size = svg_font_shorthand_size(d->value);
                if (!size) changed = true;
                else {
                    (d->important ? m_important : m_normal) = *size;
                    clean += segment + ";";
                    if (svg_shorthand_size_needs_longhand(*size)) {
                        clean += "font-size:" + *size + (d->important ? "!important" : "") + ";";
                        changed = true;
                    }
                }
            } else if (d && svg_paint_property(d->property)) {
                auto value = svg_paint_value(d->property, d->value);
                if (!value) changed = true;
                else {
                    clean += segment + ";";
                    Declaration paint{d->property, *value, d->important};
                    paint_probes(paint);
                }
            } else if (d && d->property == "all" &&
                       (svg_css_wide(d->value) || css_scan_var_functions(d->value) == CssVarScan::Present)) {
                clean += segment + ";";
                for (const char* property : {"fill", "stroke", "color", "opacity", "fill-opacity", "stroke-opacity",
                                             "stroke-width", "stroke-linecap", "stroke-linejoin", "stroke-miterlimit",
                                             "stroke-dashoffset", "stroke-dasharray", "fill-rule", "display", "visibility"}) {
                    Declaration paint{property, d->value, d->important};
                    paint_probes(paint);
                }
            } else clean += segment + ";";
            at = after;
        }
        if (changed) {
            m_attribute = &*it;
            m_original = raw;
            m_attribute->value = std::move(clean);
        }
    }
    ~SvgInlineFontGuard() { if (m_attribute) m_attribute->value = std::move(m_original); }
    SvgInlineFontGuard(const SvgInlineFontGuard&) = delete;
    SvgInlineFontGuard& operator=(const SvgInlineFontGuard&) = delete;
    std::optional<std::string> winner(bool author_important) const {
        if (m_important) return m_important;
        if (!author_important && m_normal) return m_normal;
        return std::nullopt;
    }
private:
    Attribute* m_attribute{nullptr};
    std::string m_original;
    std::optional<std::string> m_normal, m_important;
};

// The stylesheet sources are document-wide, but a page can paint hundreds of
// thousands of separate SVG roots. Keep the parsed sources (and their order)
// across those roots without holding a document or its nodes alive. The SVG
// hints and case-adjusted selectors still belong to each root's own cascade.
class SvgDocumentSheets {
    struct Owner {
        std::weak_ptr<Node> node;
        std::string source, css, media, type, rel;
        bool disabled{false};

        bool same(const Owner& other) const {
            return source == other.source && css == other.css && media == other.media &&
                   type == other.type && rel == other.rel && disabled == other.disabled;
        }
    };

    static Owner owner_state(const std::shared_ptr<Node>& node, const Document& doc) {
        Owner state;
        state.node = node;
        if (node->is_processing_instruction()) {
            state.source = static_cast<const ProcessingInstruction&>(*node).data();
        } else if (node->is_element()) {
            const auto& el = static_cast<const Element&>(*node);
            state.type = el.get_attribute("type");
            state.media = el.get_attribute("media");
            state.disabled = el.has_attribute("disabled");
            if (el.tag_name() == "style") {
                state.source = el.text_content();
                const auto* cssom = doc.cssom_sheet(el, state.source);
                if (cssom) {
                    state.disabled = state.disabled || cssom->disabled;
                    if (cssom->media_attribute == state.media) state.media = cssom->media;
                }
                state.css = cssom && cssom->serialize ? cssom->serialize() : state.source;
            } else if (el.tag_name() == "link") {
                state.source = el.get_attribute("href");
                state.rel = el.get_attribute("rel");
            }
        }
        return state;
    }

    struct Entry {
        std::weak_ptr<Document> document;
        uint64_t tree_version{0};
        std::string url;
        std::vector<Owner> owners;
        std::vector<std::string> adopted;
        std::vector<StyleSheet> sheets;
        std::size_t cache_size{0}, external_fetches{0};

        bool matches(Document& doc) const {
            // Tree mutations cover insertion, removal and attributes. Character
            // data, CSSOM serialization and adopted text can change without a
            // tree-version bump, so compare those live sources as well.
            if (tree_version != Node::tree_version() || url != doc.url()) return false;
            const auto& cache = doc.stylesheet_cache();
            if (cache_size != cache.by_url.size() || external_fetches != cache.external_fetches) return false;
            const auto& current_adopted = doc.adopted_sheets();
            if (adopted.size() != current_adopted.size()) return false;
            for (std::size_t i = 0; i < adopted.size(); ++i) {
                if (adopted[i] != (current_adopted[i] ? current_adopted[i]->text : std::string())) return false;
            }
            for (const auto& owner : owners) {
                auto node = owner.node.lock();
                if (!node || !owner.same(owner_state(node, doc))) return false;
            }
            return true;
        }

        void refresh(const std::shared_ptr<Document>& doc) {
            document = doc;
            tree_version = Node::tree_version();
            url = doc->url();
            owners.clear();
            adopted.clear();
            sheets.clear();
            auto& cache = doc->stylesheet_cache();
            std::optional<std::string> base;
            auto base_url = [&]() -> const std::string& {
                if (!base) base = DocumentStyles::document_base(*doc);
                return *base;
            };
            auto add = [&](const std::string& css, const std::string& sheet_base, const std::string& media) {
                std::unordered_set<std::string> visited;
                if (!sheet_base.empty()) visited.insert(sheet_base);
                const std::string expanded = svg_expand_imports(*doc, css, sheet_base, cache, visited, 0);
                sheets.push_back(svg_font_sheet(svg_wrap_media(expanded, media)));
            };
            for_each_descendant(*doc, [&](Node& node) {
                if (node.is_processing_instruction()) {
                    const auto& pi = static_cast<const ProcessingInstruction&>(node);
                    if (pi.target() != "xml-stylesheet") return true;
                    const Owner state = owner_state(node.shared_from_this(), *doc);
                    owners.push_back(state);
                    if (!svg_css_type(svg_pi_attribute(state.source, "type")) ||
                        to_lower_ascii(svg_pi_attribute(state.source, "alternate")) == "yes") return true;
                    const std::string href = svg_pi_attribute(state.source, "href");
                    if (href.empty()) return true;
                    const std::string& document_base = base_url();
                    std::string css, final_url;
                    if (DocumentStyles::load_import_text(*doc, document_base, href, &cache, css, final_url)) {
                        add(css, final_url.empty() ? ResourceLoader::resolve_url(document_base, href) : final_url,
                            svg_pi_attribute(state.source, "media"));
                    }
                    return true;
                }
                if (!node.is_element()) return true;
                const auto& el = static_cast<const Element&>(node);
                if (el.tag_name() == "style") {
                    const Owner state = owner_state(node.shared_from_this(), *doc);
                    owners.push_back(state);
                    if (state.disabled || !svg_css_type(state.type)) return true;
                    if (state.css.find('@') == std::string::npos) add(state.css, {}, state.media);
                    else add(state.css, base_url(), state.media);
                } else if (el.tag_name() == "link") {
                    const Owner state = owner_state(node.shared_from_this(), *doc);
                    owners.push_back(state);
                    std::string css, sheet_base;
                    if (DocumentStyles::load_stylesheet_text(el, *doc, &cache, css, sheet_base))
                        add(css, sheet_base, state.media);
                }
                return true;
            });
            for (const auto& sheet : doc->adopted_sheets()) {
                const std::string text = sheet ? sheet->text : std::string();
                adopted.push_back(text);
                if (!text.empty()) sheets.push_back(svg_font_sheet(text));
            }
            cache_size = cache.by_url.size();
            external_fetches = cache.external_fetches;
        }
    };

public:
    static const std::vector<StyleSheet>& get(const std::shared_ptr<Document>& doc) {
        // Only the most recently used documents keep parsed rules. Weak owners
        // let each document go away without leaving its tree in this cache.
        static thread_local std::array<Entry, 4> entries;
        static thread_local std::size_t next = 0;
        Entry* free = nullptr;
        for (auto& entry : entries) {
            if (entry.document.expired()) {
                entry = {};
                if (!free) free = &entry;
            } else if (entry.document.lock().get() == doc.get()) {
                if (!entry.matches(*doc)) entry.refresh(doc);
                return entry.sheets;
            }
        }
        if (!free) { free = &entries[next]; next = (next + 1) % entries.size(); }
        free->refresh(doc);
        return free->sheets;
    }
};

// Presentation hints are applied only after the author/inline cascade found
// no font-size winner. Simple lengths need no second cascade; for functions
// and keywords temporarily add one to the actual element so the shared
// resolver still has its parent, custom properties and viewport for units.
class SvgInlineFontHintGuard {
public:
    SvgInlineFontHintGuard(const std::shared_ptr<Element>& el, const std::string& value) : m_element(el) {
        auto it = el->m_attributes.find("style");
        if (it != el->m_attributes.end()) {
            m_attribute = &*it;
            m_original = it->value;
            it->value = "font-size:" + value + ";" + it->value;
        } else {
            el->m_attributes.push_back("style", nullptr, 0, "font-size:" + value);
            m_added = true;
        }
    }
    ~SvgInlineFontHintGuard() {
        if (m_attribute) m_attribute->value = std::move(m_original);
        else if (m_added) {
            auto it = m_element->m_attributes.find("style");
            if (it != m_element->m_attributes.end()) m_element->m_attributes.erase(it);
        }
    }
    SvgInlineFontHintGuard(const SvgInlineFontHintGuard&) = delete;
    SvgInlineFontHintGuard& operator=(const SvgInlineFontHintGuard&) = delete;
private:
    std::shared_ptr<Element> m_element;
    Attribute* m_attribute{nullptr};
    std::string m_original;
    bool m_added{false};
};

struct SvgCascadeResult {
    std::shared_ptr<ComputedStyle> style;
    SvgTextSpacing spacing;
};

// Defined beside the geometry helpers further down the file: the coordinate
// system an `<svg>`'s children draw in, which is what their percentages
// resolve against. Phase 1700 needs it here, at the cascade, so that a
// nested `<svg>`'s own viewport is the basis inside it.
void svg_viewport_of(const std::shared_ptr<Element>& svg, float& width, float& height);

// The percentage basis a stroke length is resolved against: the viewport the
// element draws in, and its normalised diagonal `sqrt(w^2 + h^2) / sqrt(2)`
// (SVG 2 §7.10, Phase 1521's rule). The cascade is built for the root
// viewport; a nested `<svg>` that establishes a viewport makes its own
// (Phase 1700), and this is what carries it to the element being resolved.
struct SvgViewportBasis {
    float width{0.0f};
    float height{0.0f};
    float diagonal{0.0f};
};

class SvgFontCascade {
public:
    SvgFontCascade(const std::shared_ptr<Element>& root, float viewport_w, float viewport_h) {
        auto doc = root->owner_document();
        if (doc && doc->document_element() && doc->document_element()->tag_name() == "html") {
            viewport_w = doc->viewport_width();
            viewport_h = doc->viewport_height();
        }
        m_resolver.set_viewport(viewport_w, viewport_h);
        m_resolver.set_device_viewport(viewport_w, viewport_h);
        // The percentage basis of the stroke lengths (Phase 1521): the
        // normalised viewport diagonal, as the painter computes ref_size.
        // This is the outermost `<svg>`'s basis; an element inside a nested
        // `<svg>` takes that viewport's own (**Phase 1700**, `basis_for`).
        m_root = root;
        m_viewport_w = viewport_w;
        m_viewport_h = viewport_h;
        m_diagonal = std::hypot(viewport_w, viewport_h) / 1.41421356f;

        StyleSheet probe_sheet;
        probe_sheet.layers.push_back(kSvgFontProbeLayer);
        Rule reset;
        reset.layer_name = kSvgFontProbeLayer;
        Selector universal;
        universal.parts.emplace_back().tag_name = "*";
        universal.finalize_metadata();
        reset.selectors.push_back(std::move(universal));
        reset.declarations.push_back({kSvgFontProbe, "initial", false});
        reset.declarations.push_back({kSvgFillProbe, "initial", false});
        reset.declarations.push_back({kSvgStrokeProbe, "initial", false});
        reset.declarations.push_back({kSvgColorProbe, "initial", false});
        reset.declarations.push_back({kSvgOpacityProbe, "initial", false});
        reset.declarations.push_back({kSvgFillOpacityProbe, "initial", false});
        reset.declarations.push_back({kSvgStrokeOpacityProbe, "initial", false});
        reset.declarations.push_back({kSvgStrokeWidthProbe, "initial", false});
        reset.declarations.push_back({kSvgStrokeLinecapProbe, "initial", false});
        reset.declarations.push_back({kSvgStrokeLinejoinProbe, "initial", false});
        reset.declarations.push_back({kSvgStrokeMiterlimitProbe, "initial", false});
        reset.declarations.push_back({kSvgStrokeDashoffsetProbe, "initial", false});
        reset.declarations.push_back({kSvgFillRuleProbe, "initial", false});
        reset.declarations.push_back({kSvgStrokeDasharrayProbe, "initial", false});
        reset.declarations.push_back({kSvgDisplayProbe, "initial", false});
        reset.declarations.push_back({kSvgVisibilityProbe, "initial", false});
        reset.declarations.push_back({kSvgLetterProbe, "initial", false});
        reset.declarations.push_back({kSvgWordProbe, "initial", false});
        std::unordered_set<const Element*> seen;
        auto note = [&](const std::shared_ptr<Element>& el) {
            if (!el || !seen.insert(el.get()).second) return;
            const std::string lower = to_lower_ascii(el->tag_name());
            if (lower != el->tag_name()) m_svg_tags[lower] = el->tag_name();
            std::string raw;
            if (get_attr_ci(el, "font-size", raw)) {
                auto value = svg_font_size_value(raw, true);
                if (value) m_hints.emplace(el.get(), std::move(*value));
            }
            if (el->element_namespace() != ElementNamespace::SVG && lower != "svg") return;
            std::array<std::optional<std::string>, 2> spacing;
            for (int i = 0; i < 2; ++i) {
                if (get_attr_ci(el, i == 0 ? "letter-spacing" : "word-spacing", raw) &&
                    svg_spacing_syntax(raw, true)) spacing[i] = std::string(trim_wsp(raw));
            }
            if (spacing[0] || spacing[1]) m_spacing_hints.emplace(el.get(), std::move(spacing));
        };
        for (auto node = root->parent(); node; node = node->parent()) {
            if (auto el = std::dynamic_pointer_cast<Element>(node)) {
                if (el->element_namespace() == ElementNamespace::SVG || to_lower_ascii(el->tag_name()) == "svg") note(el);
            }
        }
        std::vector<std::shared_ptr<Element>> open{root};
        while (!open.empty()) {
            auto el = std::move(open.back());
            open.pop_back();
            note(el);
            if (to_lower_ascii(el->tag_name()) == "foreignobject") continue;
            for (auto it = el->children().rbegin(); it != el->children().rend(); ++it) {
                if (auto child = std::dynamic_pointer_cast<Element>(*it)) open.push_back(std::move(child));
            }
        }
        StyleSheet layer_seed;
        layer_seed.layers.push_back(kSvgFontProbeLayer);
        m_resolver.add_stylesheet(layer_seed);
        if (doc) {
            for (const auto& sheet : SvgDocumentSheets::get(doc)) add_author_sheet(sheet);
        } else {
            std::vector<std::shared_ptr<Element>> open{root};
            while (!open.empty()) {
                auto el = std::move(open.back());
                open.pop_back();
                if (el->tag_name() == "style" && !el->has_attribute("disabled") && svg_css_type(el->get_attribute("type")))
                    add_author_sheet(svg_font_sheet(svg_wrap_media(el->text_content(), el->get_attribute("media"))));
                for (auto it = el->children().rbegin(); it != el->children().rend(); ++it) {
                    if (auto child = std::dynamic_pointer_cast<Element>(*it)) open.push_back(std::move(child));
                }
            }
        }

        // The layer-specific probes must not inherit from an ancestor: an
        // element's rollback can see its own earlier layer or hint, not a
        // declaration matched only on its parent. The seed above gives this
        // reset the lowest author-layer rank, regardless of sheet order.
        for (int i = 0; i < 2; ++i) {
            reset.declarations.push_back({svg_spacing_layer_probe(i, ""), "initial", false});
            for (const auto& layer : m_spacing_layers)
                reset.declarations.push_back({svg_spacing_layer_probe(i, layer), "initial", false});
        }
        probe_sheet.rules.push_back(std::move(reset));
        m_resolver.add_stylesheet(probe_sheet);

        // The shared cascade seeds rem from an HTML root. A standalone SVG is
        // itself the document root, so seed the same basis without changing the
        // shared CSS files: an inline important value on a temporary HTML node
        // cannot lose to an author rule, and the real SVG is never mutated.
        auto top = root;
        for (auto parent = top->parent(); parent; parent = parent->parent()) {
            if (auto el = std::dynamic_pointer_cast<Element>(parent)) top = std::move(el);
        }
        if (to_lower_ascii(top->tag_name()) == "svg") {
            m_top = std::move(top);
            const auto resolved = resolve_element(m_top, nullptr, {});
            m_top_style = resolved.style;
            m_top_spacing = resolved.spacing;
            if (m_top_style->font_size != 16.0f) {
                auto html = std::make_shared<Element>("html");
                html->set_attribute("style", "font-size:" + std::to_string(m_top_style->font_size) + "px !important");
                m_resolver.resolve_style(html);
            }
        }
    }

    // `viewport` is the painter's own answer to "which viewport does this
    // element draw in" — `ref_w`/`ref_h` at the point the element is painted,
    // which is the only answer a `<use>` instance has (Phase 1703). It is
    // null where there is no paint context (the script-facing computed-style
    // reader, the bbox walk), and then the DOM's nested `<svg>` is asked, as
    // Phase 1700 left it.
    SvgCascadeResult resolve(const std::shared_ptr<Element>& el,
                             const std::shared_ptr<ComputedStyle>& parent, const SvgTextSpacing& parent_spacing,
                             const SvgViewportBasis* viewport = nullptr) const {
        if (!el) return {};
        if (parent) return resolve_element(el, parent.get(), parent_spacing, viewport);
        if (el == m_top && m_top_style) return {m_top_style, m_top_spacing};
        std::vector<std::shared_ptr<Element>> ancestors;
        for (auto node = el->parent(); node; node = node->parent()) {
            if (auto ancestor = std::dynamic_pointer_cast<Element>(node)) ancestors.push_back(std::move(ancestor));
        }
        SvgCascadeResult inherited;
        for (auto it = ancestors.rbegin(); it != ancestors.rend(); ++it) {
            if (*it == m_top && m_top_style) inherited = {m_top_style, m_top_spacing};
            else inherited = resolve_element(*it, inherited.style.get(), inherited.spacing, viewport);
        }
        return resolve_element(el, inherited.style.get(), inherited.spacing, viewport);
    }

private:
    void normalize_paint_variables(ComputedStyle& style, const ComputedStyle* parent) const {
        for (auto it = style.custom_properties.begin(); it != style.custom_properties.end();) {
            if (svg_internal_paint_property(it->first)) { ++it; continue; }
            const std::string keyword = to_lower_ascii(trim_wsp(it->second));
            if (keyword == "initial") { it = style.custom_properties.erase(it); continue; }
            if (keyword == "inherit" || keyword == "unset" || keyword == "revert" || keyword == "revert-layer") {
                const auto found = parent ? parent->custom_properties.find(it->first) : style.custom_properties.end();
                if (parent && found != parent->custom_properties.end()) { it->second = found->second; ++it; }
                else it = style.custom_properties.erase(it);
                continue;
            }
            ++it;
        }
    }

    std::optional<std::string> paint_hint(const std::shared_ptr<Element>& el, std::string_view property) const {
        if (!svg_paint_hint_element(el)) return std::nullopt;
        std::string raw;
        if (!get_attr_ci(el, property, raw)) return std::nullopt;
        return svg_paint_value(property, raw);
    }

    std::optional<std::string> paint_substitute(const std::string& raw, const ComputedStyle& style) const {
        if (css_scan_var_functions(raw) != CssVarScan::Present) return raw;
        bool invalid = false;
        std::string value = m_resolver.resolve_var_functions(raw, style.custom_properties, 0, &invalid);
        if (invalid || trim_wsp(value).empty()) return std::nullopt;
        return value;
    }

    std::vector<std::string> paint_rollback_buckets(const SvgPaintWinner& winner) const {
        std::vector<std::string> out;
        if (winner.bucket == "s") out.push_back("u");
        if (winner.bucket == "u") {
            if (winner.important) {
                out.insert(out.end(), m_paint_layers.begin(), m_paint_layers.end());
            } else {
                out.insert(out.end(), m_paint_layers.rbegin(), m_paint_layers.rend());
            }
            return out;
        }
        if (winner.bucket == "s") {
            if (winner.important) out.insert(out.end(), m_paint_layers.begin(), m_paint_layers.end());
            else out.insert(out.end(), m_paint_layers.rbegin(), m_paint_layers.rend());
            return out;
        }
        const auto it = std::find(m_paint_layers.begin(), m_paint_layers.end(), winner.bucket);
        if (it == m_paint_layers.end()) return out;
        if (winner.important) out.insert(out.end(), it + 1, m_paint_layers.end());
        else {
            for (auto below = it; below != m_paint_layers.begin();) out.push_back(*--below);
        }
        return out;
    }

    std::string paint_value(std::string_view property, const std::shared_ptr<Element>& el,
                            const ComputedStyle& style, const std::string& inherited,
                            const std::string& without_winner) const {
        const auto hint = paint_hint(el, property);
        // Display does not inherit: an explicit `inherit` reads the parent's
        // value below, while `unset`, `revert` and an invalid computed value
        // fall back to its initial value. Visibility does inherit.
        const std::string fallback = property == "opacity" || property == "display"
                                         ? svg_paint_initial(property) : inherited;
        auto interpret = [&](const std::string& raw) -> std::optional<std::string> {
            auto value = paint_substitute(raw, style);
            if (!value) return std::nullopt;
            const std::string lower = to_lower_ascii(trim_wsp(*value));
            if (lower == "revert-layer") return lower;
            if (lower == "inherit") return inherited;
            if (lower == "unset" || lower == "revert") return fallback;
            if (lower == "initial") return svg_paint_initial(property);
            return svg_paint_value(property, *value);
        };
        auto winner = svg_paint_winner(style, property);
        if (!winner) {
            if (hint) return interpret(*hint).value_or(fallback);
            return without_winner;
        }
        auto value = interpret(winner->value);
        if (!value) return fallback;
        if (*value != "revert-layer") return *value;
        for (const auto& bucket : paint_rollback_buckets(*winner)) {
            const auto found = style.custom_properties.find(svg_paint_bucket_property(property, winner->important, bucket));
            if (found == style.custom_properties.end()) continue;
            auto below = interpret(found->second);
            if (!below) return fallback;
            if (*below == "revert-layer") continue;
            return *below;
        }
        if (hint) return interpret(*hint).value_or(fallback);
        return fallback;
    }

    CalcContext opacity_context(const std::shared_ptr<Element>& el, const ComputedStyle& style) const {
        CalcContext context;
        context.em = style.font_size;
        context.rem = m_resolver.length_value("1rem", 16.0f);
        if (const auto parent = el ? el->parent() : nullptr) {
            for (const auto& child : parent->children()) {
                if (!child->is_element()) continue;
                ++context.sibling_count;
                if (child.get() == el.get()) context.sibling_index = context.sibling_count;
            }
        }
        return context;
    }

    // The viewport `el` draws in. The outermost `<svg>` keeps the basis the
    // cascade was built with — for an inline `<svg>` in a page that is the
    // document's viewport, which is what Phase 1521 measured and what the
    // root diagonal has always been here. An element inside a nested
    // `<svg>` takes that viewport instead: its `width`/`height` (percentages
    // against the enclosing viewport) or its `viewBox`, as
    // `svg_viewport_of` resolves them, and the normalised diagonal of that.
    // Cached per `<svg>`: the walk is per element, and the same nested
    // viewport holds for every child of it.
    SvgViewportBasis basis_for(const std::shared_ptr<Element>& el) const {
        SvgViewportBasis root_basis;
        root_basis.width = m_viewport_w;
        root_basis.height = m_viewport_h;
        root_basis.diagonal = m_diagonal;
        if (!el) return root_basis;
        std::shared_ptr<Element> nearest;
        for (std::shared_ptr<Node> node = el->parent(); node; node = node->parent()) {
            auto ancestor = std::dynamic_pointer_cast<Element>(node);
            if (!ancestor) continue;
            if (to_lower_ascii(ancestor->tag_name()) == "svg") { nearest = std::move(ancestor); break; }
        }
        if (!nearest || nearest == m_root) return root_basis;
        const auto cached = m_basis_cache.find(nearest.get());
        if (cached != m_basis_cache.end()) return cached->second;
        SvgViewportBasis basis;
        svg_viewport_of(nearest, basis.width, basis.height);
        basis.diagonal = std::hypot(basis.width, basis.height) / 1.41421356f;
        return m_basis_cache.emplace(nearest.get(), basis).first->second;
    }

    void resolve_paints(const std::shared_ptr<Element>& el, ComputedStyle& style,
                        const ComputedStyle* parent, const SvgViewportBasis* viewport) const {
        normalize_paint_variables(style, parent);
        const Color parent_color = parent ? parent->color : Color::black();
        const std::string inherited_color = svg_color_value(parent_color);
        const std::string color_raw = paint_value("color", el, style, inherited_color, svg_color_value(style.color));
        Color color = parent_color;
        if (!parse_svg_color(color_raw, color, parent_color, style.dark_color_scheme)) color = parent_color;
        style.color = color;
        style.custom_properties[kSvgColorValue] = svg_color_value(color);
        for (const char* property : {"fill", "stroke"}) {
            std::string inherited = svg_paint_initial(property);
            if (parent) {
                const auto found = parent->custom_properties.find(svg_paint_computed(property));
                if (found != parent->custom_properties.end()) inherited = found->second;
            }
            std::string value = paint_value(property, el, style, inherited, inherited);
            PaintServer parsed;
            if (!parse_paint_server(value, parsed, color, style.dark_color_scheme)) value = inherited;
            style.custom_properties[svg_paint_computed(property)] = std::move(value);
        }
        std::optional<CalcContext> opacity_math;
        const auto opacity_value = [&](const std::string& raw) -> std::optional<float> {
            if (raw.find('(') != std::string::npos) {
                const std::string lower = to_lower_ascii(raw);
                if (lower.find("sibling-index") != std::string::npos || lower.find("sibling-count") != std::string::npos ||
                    lower.find("em") != std::string::npos) {
                    if (!opacity_math) opacity_math = opacity_context(el, style);
                    return svg_opacity_value(raw, *opacity_math);
                }
            }
            return svg_opacity_value(raw);
        };
        for (const char* property : {"opacity", "fill-opacity", "stroke-opacity"}) {
            std::string inherited = "1";
            if (parent) {
                const auto found = parent->custom_properties.find(svg_paint_computed(property));
                if (found != parent->custom_properties.end()) inherited = found->second;
                else if (std::string_view(property) == "opacity") inherited = std::to_string(parent->opacity);
            }
            const std::string value = paint_value(property, el, style, inherited,
                                                   std::string_view(property) == "opacity" ? "1" : inherited);
            const float resolved = opacity_value(value).value_or(std::string_view(property) == "opacity" ? 1.0f :
                (parent ? opacity_value(inherited).value_or(1.0f) : 1.0f));
            style.custom_properties[svg_paint_computed(property)] = std::to_string(resolved);
            if (std::string_view(property) == "opacity") style.opacity = resolved;
        }
        // Phase 1521: stroke-width and stroke-dashoffset canonicalise to px
        // against this element's font and the viewport diagonal, the
        // miterlimit to a plain number, the three keywords stay keywords.
        // All six inherit, so an unwon property takes the parent's computed
        // string, exactly as fill does above.
        // The calc context for the lengths, built lazily and without the
        // sibling scan opacity_context does: that scan is O(siblings) per
        // element, and past the parser's depth cap (HtmlTreeBuilder::
        // kMaxTreeDepth) a deep nest's remaining elements are ~200k siblings
        // under one parent, so scanning per element is quadratic and the
        // deep dumps time out (measured: 221.8s locally at 200k against
        // 6.1s before this phase; finding 1521). The scan runs only when a
        // value actually names sibling-index()/sibling-count().
        // The viewport this element's percentage stroke lengths resolve
        // against: the nested `<svg>`'s own, or the root's (Phase 1700).
        // Asked for only when a percentage is actually resolved: a plain
        // number, px length or keyword is the common case, and a walk to the
        // nearest `<svg>` per element is not free on a deep tree.
        std::optional<SvgViewportBasis> basis_holder;
        const auto basis = [&]() -> const SvgViewportBasis& {
            if (viewport) return *viewport;
            if (!basis_holder) basis_holder = basis_for(el);
            return *basis_holder;
        };
        std::optional<CalcContext> geometry_math;
        bool geometry_siblings = false;
        const auto geometry_context = [&](const std::string& value) -> CalcContext& {
            if (!geometry_math) {
                geometry_math = CalcContext{};
                geometry_math->em = style.font_size;
                geometry_math->rem = m_resolver.length_value("1rem", 16.0f);
                geometry_math->percent_basis = basis().diagonal;
            }
            if (!geometry_siblings) {
                const std::string lower = to_lower_ascii(value);
                if (lower.find("sibling-index") != std::string::npos ||
                    lower.find("sibling-count") != std::string::npos) {
                    geometry_siblings = true;
                    if (const auto parent = el ? el->parent() : nullptr) {
                        for (const auto& child : parent->children()) {
                            if (!child->is_element()) continue;
                            ++geometry_math->sibling_count;
                            if (child.get() == el.get())
                                geometry_math->sibling_index = geometry_math->sibling_count;
                        }
                    }
                }
            }
            return *geometry_math;
        };
        const auto inherited_of = [&](const char* property) {
            std::string inherited = svg_paint_initial(property);
            if (parent) {
                const auto found = parent->custom_properties.find(svg_paint_computed(property));
                if (found != parent->custom_properties.end()) inherited = found->second;
            }
            return inherited;
        };
        for (const char* property : {"stroke-width", "stroke-dashoffset"}) {
            const std::string inherited = inherited_of(property);
            const float inherited_px = std::strtof(inherited.c_str(), nullptr);
            const std::string value = paint_value(property, el, style, inherited, inherited);
            // A plain number, px length or percentage needs no calc context
            // (the percentage basis is the diagonal alone); anything else --
            // units against font or viewport, math functions -- goes through
            // the evaluator with the lazily built context above.
            std::optional<float> resolved;
            {
                const std::string trimmed = to_lower_ascii(trim_wsp(value));
                double number = 0.0;
                std::string unit;
                if (svg_spacing_number(trimmed, number, unit) && (unit.empty() || unit == "px"))
                    resolved = static_cast<float>(number);
                else if (svg_spacing_number(trimmed, number, unit) && unit == "%")
                    resolved = static_cast<float>(number * basis().diagonal / 100.0);
                else
                    resolved = svg_geometry_length_value(value, geometry_context(value), basis().width, basis().height);
            }
            if (!resolved || (std::string_view(property) == "stroke-width" && *resolved < 0.0f))
                resolved = inherited_px;
            style.custom_properties[svg_paint_computed(property)] = std::to_string(*resolved);
        }
        // Phase 1639: dasharray is inherited as a computed list, while the
        // canvas needs a second, fully resolved list. Resolve both from the
        // same winning declaration so inheritance, variables and layer
        // rollback cannot make the script and painter disagree.
        {
            const std::string inherited = inherited_of("stroke-dasharray");
            const std::string value = paint_value("stroke-dasharray", el, style, inherited, inherited);
            std::string computed;
            std::vector<float> dash;
            if (!svg_dasharray_resolve(value, geometry_context(value), basis().width, basis().height, computed, dash)) {
                computed.clear();
                dash.clear();
                if (!svg_dasharray_resolve(inherited, geometry_context(inherited), basis().width, basis().height,
                                           computed, dash)) {
                    computed = "none";
                    dash.clear();
                }
            }
            style.custom_properties[kSvgStrokeDasharrayValue] = computed;
            std::string used;
            for (float segment : dash) {
                if (!used.empty()) used += ",";
                used += calc_exact_num_text(segment);
            }
            style.custom_properties[kSvgStrokeDasharrayUsedValue] = std::move(used);
        }
        {
            const std::string inherited = inherited_of("stroke-miterlimit");
            const float inherited_number = std::strtof(inherited.c_str(), nullptr);
            const std::string value = paint_value("stroke-miterlimit", el, style, inherited, inherited);
            std::optional<float> resolved;
            {
                const std::string trimmed = to_lower_ascii(trim_wsp(value));
                double number = 0.0;
                std::string unit;
                if (svg_spacing_number(trimmed, number, unit) && unit.empty())
                    resolved = static_cast<float>(number);
                else
                    resolved = svg_geometry_number_value(value, geometry_context(value));
            }
            if (!resolved || *resolved < 1.0f) resolved = inherited_number;
            style.custom_properties[svg_paint_computed("stroke-miterlimit")] = std::to_string(*resolved);
        }
        for (const char* property : {"stroke-linecap", "stroke-linejoin", "fill-rule"}) {
            const std::string inherited = inherited_of(property);
            const std::string value = paint_value(property, el, style, inherited, inherited);
            style.custom_properties[svg_paint_computed(property)] = to_lower_ascii(trim_wsp(value));
        }
        // Phase 1595: the shared resolver already understands these two CSS
        // properties. The probes above tell us whether an author/inline
        // declaration beat the SVG presentation hint; paint_value then applies
        // variables, CSS-wide keywords and layer rollback in one place.
        std::string inherited_display = svg_paint_initial("display");
        if (parent) {
            const auto found = parent->custom_properties.find(kSvgDisplayValue);
            inherited_display = found != parent->custom_properties.end() ? found->second : svg_display_value(parent->display);
        }
        const std::string display = paint_value("display", el, style, inherited_display, svg_paint_initial("display"));
        style.display = svg_display_from_value(display);
        style.custom_properties[kSvgDisplayValue] = svg_display_value(style.display);

        std::string inherited_visibility = svg_paint_initial("visibility");
        if (parent) {
            const auto found = parent->custom_properties.find(kSvgVisibilityValue);
            inherited_visibility = found != parent->custom_properties.end() ? found->second : svg_visibility_value(parent->visibility);
        }
        const std::string visibility = paint_value("visibility", el, style, inherited_visibility, inherited_visibility);
        style.visibility = svg_visibility_from_value(visibility);
        style.custom_properties[kSvgVisibilityValue] = svg_visibility_value(style.visibility);

        for (auto it = style.custom_properties.begin(); it != style.custom_properties.end();) {
            if (it->first == kSvgFillProbe || it->first == kSvgStrokeProbe || it->first == kSvgColorProbe ||
                it->first == kSvgOpacityProbe || it->first == kSvgFillOpacityProbe ||
                it->first == kSvgStrokeOpacityProbe || it->first == kSvgStrokeWidthProbe ||
                it->first == kSvgStrokeLinecapProbe || it->first == kSvgStrokeLinejoinProbe ||
                it->first == kSvgStrokeMiterlimitProbe || it->first == kSvgStrokeDashoffsetProbe ||
                it->first == kSvgFillRuleProbe || it->first == kSvgStrokeDasharrayProbe ||
                it->first == kSvgDisplayProbe || it->first == kSvgVisibilityProbe ||
                svg_paint_bucket_name(it->first))
                it = style.custom_properties.erase(it);
            else ++it;
        }
    }

    SvgCascadeResult resolve_element(const std::shared_ptr<Element>& el, const ComputedStyle* parent,
                                     const SvgTextSpacing& parent_spacing,
                                     const SvgViewportBasis* viewport = nullptr) const {
        const SvgInlineSpacing inline_spacing = svg_inline_spacing(el);
        SvgInlineFontGuard guard(el);
        const float old_zoom = el->effective_zoom();
        auto style = std::make_shared<ComputedStyle>(m_resolver.resolve_style(el, parent));
        el->set_effective_zoom(old_zoom);
        auto probe = style->custom_properties.find(kSvgFontProbe);
        std::optional<std::string> value;
        if (probe != style->custom_properties.end() && probe->second.size() > 2 &&
            (probe->second.starts_with("n:") || probe->second.starts_with("i:"))) {
            value = probe->second.substr(2);
        }
        const bool author_important = probe != style->custom_properties.end() && probe->second.starts_with("i:");
        if (auto inline_value = guard.winner(author_important)) value = std::move(inline_value);
        bool presentation = false;
        if (!value) {
            auto hint = m_hints.find(el.get());
            if (hint != m_hints.end()) { value = hint->second; presentation = true; }
            else {
                // A use instance is a fresh tree, not one of the originals
                // indexed at construction. Its copied hints must still apply.
                std::string raw;
                if (get_attr_ci(el, "font-size", raw)) {
                    value = svg_font_size_value(raw, true);
                    presentation = value.has_value();
                }
            }
        }
        if (value && css_holds_variable_call(*value)) {
            auto props = style->custom_properties;
            props.erase(kSvgFontProbe);
            bool invalid = false;
            const std::string resolved = m_resolver.resolve_var_functions(*value, props, 0, &invalid);
            if (invalid || !svg_font_size_value(resolved)) {
                style->font_size = parent ? parent->font_size : 16.0f;
                presentation = false;
            } else if (presentation) value = resolved;
        }
        if (presentation && value) {
            if (auto simple = svg_simple_font_hint(*value, m_resolver, parent)) {
                style->font_size = *simple * style->effective_zoom;
            } else {
                SvgInlineFontHintGuard hint_guard(el, *value);
                const float old_zoom = el->effective_zoom();
                auto hinted = m_resolver.resolve_style(el, parent);
                el->set_effective_zoom(old_zoom);
                style->font_size = hinted.font_size;
            }
        }
        // A custom property's bare CSS-wide keyword is not literal text for
        // var(): initial is guaranteed-invalid, and the other keywords fall
        // back to the inherited property when no earlier author layer says
        // otherwise. The shared resolver stores those tokens verbatim.
        for (auto it = style->custom_properties.begin(); it != style->custom_properties.end();) {
            if (svg_internal_paint_property(it->first)) { ++it; continue; }
            const std::string keyword = to_lower_ascii(trim_wsp(it->second));
            if (!svg_spacing_wide(keyword)) { ++it; continue; }
            if (keyword != "initial" && parent) {
                const auto inherited = parent->custom_properties.find(it->first);
                if (inherited != parent->custom_properties.end() && !svg_spacing_wide(to_lower_ascii(trim_wsp(inherited->second)))) {
                    it->second = inherited->second;
                    ++it;
                    continue;
                }
            }
            it = style->custom_properties.erase(it);
        }
        SvgTextSpacing spacing;
        spacing.letter = resolve_spacing(0, el, *style, inline_spacing, parent_spacing.letter);
        spacing.word = resolve_spacing(1, el, *style, inline_spacing, parent_spacing.word);
        style->custom_properties.erase(kSvgFontProbe);
        resolve_paints(el, *style, parent, viewport);
        svg_erase_spacing_probes(style->custom_properties);
        return {std::move(style), spacing};
    }

    std::optional<std::string> spacing_value(std::string raw, const ComputedStyle& style) const {
        if (!css_holds_variable_call(raw)) return raw;
        // CSS function names ignore ASCII case; custom-property names do not.
        for (std::size_t i = 0; i + 3 < raw.size(); ++i) {
            if ((raw[i] | 0x20) == 'v' && (raw[i + 1] | 0x20) == 'a' &&
                (raw[i + 2] | 0x20) == 'r' && raw[i + 3] == '(') {
                raw[i] = 'v'; raw[i + 1] = 'a'; raw[i + 2] = 'r';
            }
        }
        auto properties = style.custom_properties;
        properties.erase(kSvgFontProbe);
        svg_erase_spacing_probes(properties);
        bool invalid = false;
        raw = m_resolver.resolve_var_functions(raw, properties, 0, &invalid);
        if (invalid || trim_wsp(raw).empty()) return std::nullopt;
        return raw;
    }

    std::optional<std::string> spacing_hint(int property, const std::shared_ptr<Element>& el) const {
        auto hint = m_spacing_hints.find(el.get());
        if (hint != m_spacing_hints.end()) return hint->second[property];
        // A use instance is a fresh tree, not one of the originals indexed at
        // construction. Its copied presentation hints must still apply.
        if (!svg_paint_hint_element(el)) return std::nullopt;
        std::string raw;
        if (get_attr_ci(el, property == 0 ? "letter-spacing" : "word-spacing", raw) && svg_spacing_syntax(raw, true))
            return std::string(trim_wsp(raw));
        return std::nullopt;
    }

    struct SpacingCandidate { int tier; std::string layer; std::string value; };

    bool spacing_layer_below(const std::string& x, const std::string& y) const {
        if (x == y) return false;
        auto path = [&](const std::string& name) {
            std::vector<int> out;
            for (std::size_t at = 0; at < name.size();) {
                const std::size_t dot = name.find('.', at);
                const std::size_t end = dot == std::string::npos ? name.size() : dot;
                const std::string part = name.substr(0, end);
                const auto it = std::find(m_spacing_layers.begin(), m_spacing_layers.end(), part);
                if (it != m_spacing_layers.end()) out.push_back(static_cast<int>(it - m_spacing_layers.begin()));
                if (dot == std::string::npos) break;
                at = dot + 1;
            }
            return out;
        };
        const auto xp = path(x), yp = path(y);
        for (std::size_t i = 0; i < std::min(xp.size(), yp.size()); ++i)
            if (xp[i] != yp[i]) return xp[i] < yp[i];
        return xp.size() > yp.size(); // a nested layer is below its parent's own declarations
    }

    std::vector<SpacingCandidate> spacing_candidates(int property, const ComputedStyle& style,
                                                     const SvgInlineSpacing& inline_spacing) const {
        std::vector<SpacingCandidate> candidates;
        auto add_layer = [&](const std::string& name) {
            const auto probe = style.custom_properties.find(svg_spacing_layer_probe(property, name));
            if (probe == style.custom_properties.end() || probe->second.size() <= 2 ||
                (!probe->second.starts_with("n:") && !probe->second.starts_with("i:"))) return;
            const bool important = probe->second[0] == 'i';
            const int tier = name.empty() ? (important ? 4 : 2) : (important ? 5 : 1);
            candidates.push_back({tier, name, probe->second.substr(2)});
        };
        add_layer("");
        for (const auto& layer : m_spacing_layers) add_layer(layer);
        if (inline_spacing.important[property]) candidates.push_back({6, "", *inline_spacing.important[property]});
        else if (inline_spacing.normal[property]) candidates.push_back({3, "", *inline_spacing.normal[property]});
        std::sort(candidates.begin(), candidates.end(), [&](const SpacingCandidate& a, const SpacingCandidate& b) {
            if (a.tier != b.tier) return a.tier > b.tier;
            if (a.tier == 5) return spacing_layer_below(a.layer, b.layer);
            if (a.tier == 1) return spacing_layer_below(b.layer, a.layer);
            return false;
        });
        return candidates;
    }

    std::optional<std::string> spacing_rollback(int property, const std::shared_ptr<Element>& el,
                                                const ComputedStyle& style, const SvgInlineSpacing& inline_spacing,
                                                bool& presentation) const {
        for (const auto& candidate : spacing_candidates(property, style, inline_spacing)) {
            auto value = spacing_value(candidate.value, style);
            if (!value) return std::nullopt; // a winning invalid variable inherits
            if (to_lower_ascii(trim_wsp(*value)) == "revert-layer") continue;
            return value;
        }
        auto hint = spacing_hint(property, el);
        presentation = hint.has_value();
        return hint;
    }

    SvgSpacing resolve_spacing(int property, const std::shared_ptr<Element>& el, const ComputedStyle& style,
                               const SvgInlineSpacing& inline_spacing, const SvgSpacing& inherited) const {
        std::optional<std::string> value;
        const auto candidates = spacing_candidates(property, style, inline_spacing);
        if (!candidates.empty()) value = candidates.front().value;
        bool presentation = false;
        if (!value) {
            value = spacing_hint(property, el);
            presentation = value.has_value();
        }
        if (!value) return inherited;
        const bool variable = css_holds_variable_call(*value);
        value = spacing_value(*value, style);
        if (!value) return inherited;
        if (variable) presentation = false;
        if (to_lower_ascii(trim_wsp(*value)) == "revert-layer") {
            presentation = false;
            value = spacing_rollback(property, el, style, inline_spacing, presentation);
            if (!value) return inherited;
            if (css_holds_variable_call(*value)) {
                value = spacing_value(*value, style);
                if (!value) return inherited;
                presentation = false;
            }
        }
        const auto lower = to_lower_ascii(trim_wsp(*value));
        if (lower == "inherit" || lower == "unset" || lower == "revert" || lower == "revert-layer") return inherited;
        if (lower == "normal" || lower == "initial") return {};
        auto pixels = svg_spacing_length(*value, style.font_size, m_resolver, presentation);
        if (!pixels) return inherited; // invalid at computed-value time inherits
        return SvgSpacing{*pixels, 0.0f}; // inheritance copies the absolute result
    }

    std::string svg_selector_case(std::string_view text) const {
        std::string out;
        bool type_position = true;
        int brackets = 0;
        char quote = 0;
        for (std::size_t i = 0; i < text.size();) {
            const char c = text[i];
            if (c == '\\' && i + 1 < text.size()) {
                out += c; out += text[i + 1]; i += 2; type_position = false; continue;
            }
            if (quote) {
                out += c; ++i;
                if (c == quote) quote = 0;
                continue;
            }
            if (c == '\'' || c == '"') { quote = c; out += c; ++i; continue; }
            if (c == '[') { ++brackets; type_position = false; out += c; ++i; continue; }
            if (c == ']') { if (brackets > 0) --brackets; out += c; ++i; continue; }
            if (brackets > 0) { out += c; ++i; continue; }
            if (std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-' || static_cast<unsigned char>(c) >= 0x80) {
                const std::size_t start = i++;
                while (i < text.size() && (std::isalnum(static_cast<unsigned char>(text[i])) || text[i] == '_' ||
                       text[i] == '-' || static_cast<unsigned char>(text[i]) >= 0x80)) ++i;
                const std::string token(text.substr(start, i - start));
                const auto found = type_position ? m_svg_tags.find(to_lower_ascii(token)) : m_svg_tags.end();
                out += found == m_svg_tags.end() ? token : found->second;
                type_position = false;
                continue;
            }
            if (c == '(' || c == ',' || c == '>' || c == '+' || c == '~' || std::isspace(static_cast<unsigned char>(c)))
                type_position = true;
            else if (c == '.' || c == '#' || c == ':' || c == ')' || c == '*') type_position = false;
            out += c; ++i;
        }
        return out;
    }

    std::string svg_simple_selector_text(const SimpleSelector& part) const {
        std::string out = part.tag_name;
        if (!part.id.empty()) out += "#" + css_escape_identifier(part.id);
        for (const auto& cls : part.classes) out += "." + css_escape_identifier(cls);
        for (const auto& attr : part.attribute_matches) {
            out += '[' + attr.name;
            if (!attr.op.empty()) {
                out += attr.op;
                out += '"';
                for (char c : attr.value) { if (c == '\\' || c == '"') out += '\\'; out += c; }
                out += '"';
                if (attr.ignore_case) out += " i";
                if (attr.case_sensitive) out += " s";
            }
            out += ']';
        }
        for (const auto& pseudo : part.pseudo_classes) {
            out += pseudo.is_pseudo_element ? "::" : ":";
            out += pseudo.name;
            if (!pseudo.argument.empty() || pseudo.name == "is" || pseudo.name == "where" || pseudo.name == "matches")
                out += '(' + pseudo.argument + ')';
        }
        return out;
    }

    void add_author_sheet(const StyleSheet& sheet) {
        auto note_layer = [&](const std::string& layer) {
            if (layer.empty() || layer == kSvgFontProbeLayer) return;
            const std::string bucket = svg_paint_bucket(layer);
            if (std::find(m_paint_layers.begin(), m_paint_layers.end(), bucket) == m_paint_layers.end())
                m_paint_layers.push_back(bucket);
            for (std::size_t at = 0; at < layer.size();) {
                const std::size_t dot = layer.find('.', at);
                const std::size_t end = dot == std::string::npos ? layer.size() : dot;
                const std::string part = layer.substr(0, end);
                if (std::find(m_spacing_layers.begin(), m_spacing_layers.end(), part) == m_spacing_layers.end())
                    m_spacing_layers.push_back(part);
                if (dot == std::string::npos) break;
                at = dot + 1;
            }
        };
        // The parser registers statement, block and anonymous layers in order.
        for (const auto& layer : sheet.layers) note_layer(layer);
        for (const auto& rule : sheet.rules) note_layer(rule.layer_name);
        // The stylesheet parser folds type selectors; HTML's SVG names are
        // case-adjusted (textPath, clipPath, ...). Keep the matching and index
        // on the DOM spelling without changing the shared selector parser.
        if (m_svg_tags.empty()) {
            m_resolver.add_stylesheet(sheet);
            return;
        }
        StyleSheet adjusted_sheet = sheet;
        for (auto& rule : adjusted_sheet.rules) {
            for (auto& selector : rule.selectors) {
                for (auto& part : selector.parts) {
                    const auto found = m_svg_tags.find(part.tag_name);
                    if (found != m_svg_tags.end()) part.tag_name = found->second;
                    for (auto& pseudo : part.pseudo_classes) {
                        if (!pseudo.compiled_arg) continue;
                        const std::string adjusted = svg_selector_case(pseudo.argument);
                        if (adjusted == pseudo.argument) continue;
                        pseudo.argument = adjusted;
                        auto compiled = std::make_shared<SelectorList>();
                        const bool wrapped = pseudo.name == "has" || pseudo.name == "nth-child" || pseudo.name == "nth-last-child";
                        if (SelectorList::parse(wrapped ? ":" + pseudo.name + "(" + adjusted + ")" : adjusted, *compiled))
                            pseudo.compiled_arg = std::move(compiled);
                    }
                    if (part.compiled) {
                        const std::string text = svg_simple_selector_text(part);
                        auto compiled = std::make_shared<SelectorList>();
                        if (SelectorList::parse(text, *compiled)) part.compiled = std::move(compiled);
                    }
                }
            }
        }
        m_resolver.add_stylesheet(adjusted_sheet);
    }

    StyleResolver m_resolver;
    std::unordered_map<const Element*, std::string> m_hints;
    std::unordered_map<const Element*, std::array<std::optional<std::string>, 2>> m_spacing_hints;
    std::unordered_map<std::string, std::string> m_svg_tags;
    std::vector<std::string> m_paint_layers;
    std::vector<std::string> m_spacing_layers;
    float m_viewport_w{0.0f}, m_viewport_h{0.0f}, m_diagonal{0.0f};
    std::shared_ptr<Element> m_root;
    // A nested `<svg>`'s percentage basis, per `<svg>` (Phase 1700).
    mutable std::unordered_map<const Element*, SvgViewportBasis> m_basis_cache;
    std::shared_ptr<Element> m_top;
    std::shared_ptr<ComputedStyle> m_top_style;
    SvgTextSpacing m_top_spacing;
};

void apply_svg_font_cascade(SvgStyle& style, const std::shared_ptr<Element>& el,
                            const SvgStyle& parent_style, const SvgFontCascade* cascade,
                            const SvgViewportBasis* viewport = nullptr) {
    if (!cascade) return;
    const auto resolved = cascade->resolve(el, parent_style.cascade_style,
                                           {parent_style.letter_spacing, parent_style.word_spacing},
                                           viewport);
    style.cascade_style = resolved.style;
    style.letter_spacing = resolved.spacing.letter;
    style.word_spacing = resolved.spacing.word;
    if (!style.cascade_style) return;
    style.font_size = style.cascade_style->font_size;
    const auto& values = style.cascade_style->custom_properties;
    style.color = style.cascade_style->color;
    const auto fill = values.find(kSvgFillValue);
    if (fill != values.end()) parse_paint_server(fill->second, style.fill, style.color, style.cascade_style->dark_color_scheme);
    const auto stroke = values.find(kSvgStrokeValue);
    if (stroke != values.end()) parse_paint_server(stroke->second, style.stroke, style.color, style.cascade_style->dark_color_scheme);
    const auto opacity = values.find(kSvgOpacityValue);
    if (opacity != values.end()) style.opacity = svg_opacity_value(opacity->second).value_or(1.0f);
    const auto fill_opacity = values.find(kSvgFillOpacityValue);
    if (fill_opacity != values.end()) style.fill_opacity = svg_opacity_value(fill_opacity->second).value_or(1.0f);
    const auto stroke_opacity = values.find(kSvgStrokeOpacityValue);
    if (stroke_opacity != values.end()) style.stroke_opacity = svg_opacity_value(stroke_opacity->second).value_or(1.0f);
    // Phase 1521: the canonical strings resolve_paints computed. Lengths and
    // the miterlimit are plain numbers of px by then; the keywords as written.
    if (const auto width = values.find(kSvgStrokeWidthValue); width != values.end()) {
        const float v = std::strtof(width->second.c_str(), nullptr);
        if (v >= 0.0f && std::isfinite(v)) style.stroke_width = v;
    }
    if (const auto off = values.find(kSvgStrokeDashoffsetValue); off != values.end()) {
        const float v = std::strtof(off->second.c_str(), nullptr);
        if (std::isfinite(v)) style.stroke_dashoffset = v;
    }
    if (const auto miter = values.find(kSvgStrokeMiterlimitValue); miter != values.end()) {
        const float v = std::strtof(miter->second.c_str(), nullptr);
        if (v >= 1.0f && std::isfinite(v)) style.stroke_miterlimit = v;
    }
    if (const auto dash = values.find(kSvgStrokeDasharrayUsedValue); dash != values.end())
        style.stroke_dasharray = parse_number_list(dash->second);
    if (const auto cap = values.find(kSvgStrokeLinecapValue); cap != values.end())
        style.stroke_linecap = cap->second;
    if (const auto join = values.find(kSvgStrokeLinejoinValue); join != values.end())
        style.stroke_linejoin = join->second;
    if (const auto rule = values.find(kSvgFillRuleValue); rule != values.end())
        style.fill_rule = rule->second == "evenodd" ? FillRule::EvenOdd : FillRule::NonZero;
    if (const auto display = values.find(kSvgDisplayValue); display != values.end())
        style.display_none = display->second == "none";
    if (const auto visibility = values.find(kSvgVisibilityValue); visibility != values.end())
        style.visible = visibility->second == "visible";
}

SvgStyle resolve_element_style(
    const std::shared_ptr<Element>& el,
    const SvgStyle& parent_style,
    float ref_size,
    const SvgFontCascade* cascade = nullptr,
    const SvgViewportBasis* viewport = nullptr
) {
    SvgStyle style = parent_style;
    style.opacity = 1.0f;
    // Display is not inherited. Visibility is, and is copied from the parent
    // above just as it is in the shared resolver.
    style.display_none = false;
    static constexpr const char* kPresAttrs[] = {
        "color", "fill", "stroke", "stroke-width", "stroke-linecap",
        "stroke-linejoin", "stroke-miterlimit", "stroke-dasharray",
        "stroke-dashoffset", "opacity", "fill-opacity", "stroke-opacity",
        "fill-rule", "font-size", "font-family", "font-weight", "font-style",
        "letter-spacing", "word-spacing", "text-anchor", "display", "visibility"
    };
    std::string attr_val;
    for (const char* name : kPresAttrs) {
        if (cascade && svg_paint_property(name)) continue;
        if (get_attr_ci(el, name, attr_val)) {
            apply_style_property(style, name, attr_val, ref_size);
        }
    }
    if (get_attr_ci(el, "style", attr_val)) {
        parse_inline_style_attr(style, attr_val, ref_size, cascade != nullptr);
    }
    apply_svg_font_cascade(style, el, parent_style, cascade, viewport);
    return style;
}

struct ViewBox {
    float min_x{0.0f};
    float min_y{0.0f};
    float width{0.0f};
    float height{0.0f};
    bool valid{false};
};

ViewBox parse_viewbox(std::string_view str) {
    ViewBox vb;
    auto nums = parse_number_list(str);
    if (nums.size() >= 4 && nums[2] > 0.0f && nums[3] > 0.0f) {
        vb.min_x = nums[0];
        vb.min_y = nums[1];
        vb.width = nums[2];
        vb.height = nums[3];
        vb.valid = true;
    }
    return vb;
}

TransformMatrix2D compute_viewbox_matrix(
    const ViewBox& vb,
    float dest_w,
    float dest_h,
    std::string_view preserve_aspect_ratio
) {
    if (!vb.valid || vb.width <= 0.0f || vb.height <= 0.0f || dest_w <= 0.0f || dest_h <= 0.0f) {
        return TransformMatrix2D::identity();
    }

    std::string par = to_lower_ascii(trim_wsp(preserve_aspect_ratio));
    if (par.empty()) par = "xmidymid meet";

    std::stringstream ss(par);
    std::string align, meet_or_slice;
    ss >> align >> meet_or_slice;
    if (align == "defer") {
        align = meet_or_slice;
        meet_or_slice.clear();
        ss >> meet_or_slice;
    }

    if (align == "none") {
        const float sx = dest_w / vb.width;
        const float sy = dest_h / vb.height;
        return TransformMatrix2D::scale(sx, sy)
            .multiply(TransformMatrix2D::translation(-vb.min_x, -vb.min_y));
    }

    const float sx_raw = dest_w / vb.width;
    const float sy_raw = dest_h / vb.height;
    const float s = (meet_or_slice == "slice") ? std::max(sx_raw, sy_raw) : std::min(sx_raw, sy_raw);

    const float extra_x = dest_w - vb.width * s;
    const float extra_y = dest_h - vb.height * s;

    float tx = extra_x * 0.5f;
    float ty = extra_y * 0.5f;
    if (align.find("xmin") != std::string::npos) tx = 0.0f;
    else if (align.find("xmax") != std::string::npos) tx = extra_x;

    if (align.find("ymin") != std::string::npos) ty = 0.0f;
    else if (align.find("ymax") != std::string::npos) ty = extra_y;

    return TransformMatrix2D::translation(tx, ty)
        .multiply(TransformMatrix2D::scale(s, s))
        .multiply(TransformMatrix2D::translation(-vb.min_x, -vb.min_y));
}

struct BBox {
    float min_x{std::numeric_limits<float>::infinity()};
    float min_y{std::numeric_limits<float>::infinity()};
    float max_x{-std::numeric_limits<float>::infinity()};
    float max_y{-std::numeric_limits<float>::infinity()};

    void include(float x, float y) {
        if (!std::isfinite(x) || !std::isfinite(y)) return;
        min_x = std::min(min_x, x);
        min_y = std::min(min_y, y);
        max_x = std::max(max_x, x);
        max_y = std::max(max_y, y);
    }

    bool valid() const {
        return std::isfinite(min_x) && std::isfinite(min_y) &&
               std::isfinite(max_x) && std::isfinite(max_y);
    }
    float width() const { return valid() ? std::max(0.0f, max_x - min_x) : 0.0f; }
    float height() const { return valid() ? std::max(0.0f, max_y - min_y) : 0.0f; }
};

// A path sink that keeps the polyline instead of drawing it: <textPath> needs
// the geometry, not the pixels. A curve is sampled densely enough that a glyph
// origin along it lands where the eye expects, and at a fixed step so a test
// can predict the position without reading the renderer's mind.
class PathFlattener {
public:
    void move_to(float x, float y) {
        m_points.clear();
        m_points.push_back({x, y});
        m_cur_x = m_start_x = x;
        m_cur_y = m_start_y = y;
    }

    void line_to(float x, float y) {
        m_points.push_back({x, y});
        m_cur_x = x;
        m_cur_y = y;
    }

    void bezier_curve_to(float x1, float y1, float x2, float y2, float x, float y) {
        const float x0 = m_cur_x, y0 = m_cur_y;
        constexpr int kSteps = 24;
        for (int i = 1; i <= kSteps; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kSteps);
            const float u = 1.0f - t;
            m_points.push_back({u * u * u * x0 + 3 * u * u * t * x1 + 3 * u * t * t * x2 + t * t * t * x,
                                u * u * u * y0 + 3 * u * u * t * y1 + 3 * u * t * t * y2 + t * t * t * y});
        }
        m_cur_x = x;
        m_cur_y = y;
    }

    void quadratic_curve_to(float x1, float y1, float x, float y) {
        const float x0 = m_cur_x, y0 = m_cur_y;
        constexpr int kSteps = 16;
        for (int i = 1; i <= kSteps; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kSteps);
            const float u = 1.0f - t;
            m_points.push_back({u * u * x0 + 2 * u * t * x1 + t * t * x,
                                u * u * y0 + 2 * u * t * y1 + t * t * y});
        }
        m_cur_x = x;
        m_cur_y = y;
    }

    void close_path() { line_to(m_start_x, m_start_y); }

    const std::vector<std::array<float, 2>>& points() const { return m_points; }

private:
    std::vector<std::array<float, 2>> m_points;
    float m_cur_x{0.0f}, m_cur_y{0.0f}, m_start_x{0.0f}, m_start_y{0.0f};
};

// SVG 1.1 Implementation Notes F.6.5 & F.6.6: endpoint-to-center elliptical arc conversion.
template <typename Sink>
void emit_svg_arc(
    Sink& ctx,
    BBox& bbox,
    double x1, double y1,
    double rx, double ry,
    double x_rot_deg,
    bool large_arc,
    bool sweep,
    double x2, double y2
) {
    if (std::abs(x1 - x2) < 1e-7 && std::abs(y1 - y2) < 1e-7) return;
    rx = std::abs(rx);
    ry = std::abs(ry);
    if (rx < 1e-7 || ry < 1e-7) {
        ctx.line_to(static_cast<float>(x2), static_cast<float>(y2));
        bbox.include(static_cast<float>(x2), static_cast<float>(y2));
        return;
    }

    const double phi = x_rot_deg * kPi / 180.0;
    const double cos_phi = std::cos(phi);
    const double sin_phi = std::sin(phi);

    // Step 1: transform midpoint to prime frame
    const double dx2 = (x1 - x2) * 0.5;
    const double dy2 = (y1 - y2) * 0.5;
    const double x1p = cos_phi * dx2 + sin_phi * dy2;
    const double y1p = -sin_phi * dx2 + cos_phi * dy2;

    // Step 2: ensure radii are large enough
    const double x1p2 = x1p * x1p;
    const double y1p2 = y1p * y1p;
    double rx2 = rx * rx;
    double ry2 = ry * ry;
    const double lambda = x1p2 / rx2 + y1p2 / ry2;
    if (lambda > 1.0) {
        const double s = std::sqrt(lambda);
        rx *= s;
        ry *= s;
        rx2 = rx * rx;
        ry2 = ry * ry;
    }

    // Step 3: compute center in prime frame
    const double denom = rx2 * y1p2 + ry2 * x1p2;
    double sq = 0.0;
    if (denom > 1e-12) {
        const double num = std::max(0.0, rx2 * ry2 - rx2 * y1p2 - ry2 * x1p2);
        sq = std::sqrt(num / denom);
    }
    if (large_arc == sweep) sq = -sq;

    const double cxp = sq * (rx * y1p / ry);
    const double cyp = sq * (-ry * x1p / rx);

    // Step 4: compute center in user space
    const double cx = cos_phi * cxp - sin_phi * cyp + (x1 + x2) * 0.5;
    const double cy = sin_phi * cxp + cos_phi * cyp + (y1 + y2) * 0.5;

    // Step 5: compute start angle and sweep angle
    auto vec_angle = [](double ux, double uy, double vx, double vy) -> double {
        const double dot = ux * vx + uy * vy;
        const double len = std::hypot(ux, uy) * std::hypot(vx, vy);
        double ang = (len > 1e-12) ? std::acos(std::clamp(dot / len, -1.0, 1.0)) : 0.0;
        if (ux * vy - uy * vx < 0.0) ang = -ang;
        return ang;
    };

    const double vx1 = (x1p - cxp) / rx;
    const double vy1 = (y1p - cyp) / ry;
    const double vx2 = (-x1p - cxp) / rx;
    const double vy2 = (-y1p - cyp) / ry;

    const double theta1 = vec_angle(1.0, 0.0, vx1, vy1);
    double dtheta = vec_angle(vx1, vy1, vx2, vy2);
    if (!sweep && dtheta > 0.0) dtheta -= kTwoPi;
    else if (sweep && dtheta < 0.0) dtheta += kTwoPi;

    // An arc is flattened finely enough that its rim is painted, not cut. At
    // eighteen degrees a chord of a half circle dips three quarters of a unit
    // below the curve at the rim's own tangent point, so a pixel at the top of
    // a big arc -- exactly where `getBBox()` puts the box's edge -- is left
    // partly painted and the pixel misses the colour the geometry promises.
    // Two degrees puts that dip under a two-hundredth of a unit for any radius
    // a page draws, at a cost of a few hundred line segments on one shape.
    const int segs = std::clamp(static_cast<int>(std::ceil(std::abs(dtheta) / (kPi / 90.0))), 4, 720);
    for (int i = 1; i <= segs; ++i) {
        const double t = theta1 + dtheta * (static_cast<double>(i) / static_cast<double>(segs));
        const double ct = std::cos(t);
        const double st = std::sin(t);
        const double px = cx + cos_phi * rx * ct - sin_phi * ry * st;
        const double py = cy + sin_phi * rx * ct + cos_phi * ry * st;
        ctx.line_to(static_cast<float>(px), static_cast<float>(py));
    }

    // The box is the disc's, not the flattening's: an ellipse's extreme points
    // are at four known angles, and the arc holds its box where the sweep
    // covers one of them. Including only the sampled points left the box 0.5%
    // short of a half circle's rim, which the curve-bound tests measured.
    auto on_arc = [&](double theta, float& px, float& py) {
        const double ct = std::cos(theta);
        const double st = std::sin(theta);
        px = static_cast<float>(cx + cos_phi * rx * ct - sin_phi * ry * st);
        py = static_cast<float>(cy + sin_phi * rx * ct + cos_phi * ry * st);
    };
    auto sweep_contains = [&](double theta) {
        // Normalise the offset from theta1 into the arc's own direction.
        double offset = theta - theta1;
        while (offset > kTwoPi) offset -= kTwoPi;
        while (offset < -kTwoPi) offset += kTwoPi;
        if (dtheta >= 0.0) return offset >= 0.0 && offset <= dtheta;
        return offset <= 0.0 && offset >= dtheta;
    };
    // x is extreme where d/dtheta (cos_phi*rx*cos t - sin_phi*ry*sin t) is
    // zero, which is t = -phi (mod pi); y's is t = pi/2 - phi (mod pi).
    const double axis_phi = std::atan2(sin_phi, cos_phi);
    for (const double base : {0.0, kPi * 0.5}) {
        for (int half = 0; half < 2; ++half) {
            const double candidate = base - axis_phi + static_cast<double>(half) * kPi;
            if (!sweep_contains(candidate)) continue;
            float px = 0.0f, py = 0.0f;
            on_arc(candidate, px, py);
            bbox.include(px, py);
        }
    }
    for (int i = 0; i <= segs; ++i) {
        const double t = theta1 + dtheta * (static_cast<double>(i) / static_cast<double>(segs));
        float px = 0.0f, py = 0.0f;
        on_arc(t, px, py);
        bbox.include(px, py);
    }
}

// A cubic's control points are not on the cubic, so the box of the four points
// is not the box of the curve: `C0 100 100 100 100 0` reaches y=75, not 100.
// The extremes are where the derivative is zero, solved per axis. SVG 2 §8.10's
// box is the outer bound of the drawn curve, and this is the answer a browser
// gives (measured: Chromium says 75 for that curve, 50 for `Q50 100 100 0`).
void include_cubic(BBox& bbox, float x0, float y0, float x1, float y1,
                   float x2, float y2, float x3, float y3) {
    bbox.include(x0, y0);
    bbox.include(x3, y3);
    auto value_at = [](float p0, float p1, float p2, float p3, float t) {
        const float u = 1.0f - t;
        return u * u * u * p0 + 3.0f * u * u * t * p1 + 3.0f * u * t * t * p2 + t * t * t * p3;
    };
    // B'(t) = 3a t^2 + 2b t + c, with a = -p0 + 3p1 - 3p2 + p3 and so on.
    auto roots = [](float p0, float p1, float p2, float p3, float* out) {
        int count = 0;
        const float a = -p0 + 3.0f * p1 - 3.0f * p2 + p3;
        const float b = 2.0f * (p0 - 2.0f * p1 + p2);
        const float c = p1 - p0;
        auto take = [&](float t) { if (t > 0.0f && t < 1.0f) out[count++] = t; };
        if (std::abs(a) < 1e-6f) {
            if (std::abs(b) > 1e-6f) take(-c / b);
            return count;
        }
        const float disc = b * b - 4.0f * a * c;
        if (disc < 0.0f) return count;
        const float root = std::sqrt(disc);
        take((-b + root) / (2.0f * a));
        take((-b - root) / (2.0f * a));
        return count;
    };
    float ts[4];
    for (int i = 0, n = roots(x0, x1, x2, x3, ts); i < n; ++i) {
        bbox.include(value_at(x0, x1, x2, x3, ts[i]), value_at(y0, y1, y2, y3, ts[i]));
    }
    for (int i = 0, n = roots(y0, y1, y2, y3, ts); i < n; ++i) {
        bbox.include(value_at(x0, x1, x2, x3, ts[i]), value_at(y0, y1, y2, y3, ts[i]));
    }
}

void include_quadratic(BBox& bbox, float x0, float y0, float x1, float y1, float x2, float y2) {
    bbox.include(x0, y0);
    bbox.include(x2, y2);
    auto value_at = [](float p0, float p1, float p2, float t) {
        const float u = 1.0f - t;
        return u * u * p0 + 2.0f * u * t * p1 + t * t * p2;
    };
    // B'(t) = 2((p0 - 2p1 + p2) t + (p1 - p0)).
    auto root = [](float p0, float p1, float p2) {
        const float a = p0 - 2.0f * p1 + p2;
        if (std::abs(a) < 1e-6f) return -1.0f;
        const float t = (p0 - p1) / a;
        return (t > 0.0f && t < 1.0f) ? t : -1.0f;
    };
    for (const float t : {root(x0, x1, x2), root(y0, y1, y2)}) {
        if (t < 0.0f) continue;
        bbox.include(value_at(x0, x1, x2, t), value_at(y0, y1, y2, t));
    }
}

class PathStream {
public:
    explicit PathStream(std::string_view d) : m_d(d) {}

    void skip_wsp() {
        while (m_pos < m_d.size() && std::isspace(static_cast<unsigned char>(m_d[m_pos]))) ++m_pos;
    }

    void skip_wsp_comma() {
        skip_wsp();
        if (m_pos < m_d.size() && m_d[m_pos] == ',') {
            ++m_pos;
            skip_wsp();
        }
    }

    bool eof() const { return m_pos >= m_d.size(); }

    bool peek_is_command() {
        skip_wsp();
        return m_pos < m_d.size() && std::isalpha(static_cast<unsigned char>(m_d[m_pos]));
    }

    char read_command() {
        skip_wsp();
        if (m_pos < m_d.size() && std::isalpha(static_cast<unsigned char>(m_d[m_pos]))) {
            return m_d[m_pos++];
        }
        return '\0';
    }

    bool read_flag(bool& out) {
        skip_wsp_comma();
        if (m_pos >= m_d.size()) return false;
        if (m_d[m_pos] == '0') { out = false; ++m_pos; return true; }
        if (m_d[m_pos] == '1') { out = true; ++m_pos; return true; }
        return false;
    }

    bool read_number(float& out) {
        skip_wsp_comma();
        if (m_pos >= m_d.size()) return false;
        const size_t start = m_pos;
        const size_t n = m_d.size();

        if (m_d[m_pos] == '+' || m_d[m_pos] == '-') ++m_pos;
        bool has_digits = false;
        while (m_pos < n && std::isdigit(static_cast<unsigned char>(m_d[m_pos]))) {
            has_digits = true;
            ++m_pos;
        }
        if (m_pos < n && m_d[m_pos] == '.') {
            ++m_pos;
            while (m_pos < n && std::isdigit(static_cast<unsigned char>(m_d[m_pos]))) {
                has_digits = true;
                ++m_pos;
            }
        }
        if (!has_digits) {
            m_pos = start;
            return false;
        }
        if (m_pos < n && (m_d[m_pos] == 'e' || m_d[m_pos] == 'E')) {
            const size_t exp_start = m_pos++;
            if (m_pos < n && (m_d[m_pos] == '+' || m_d[m_pos] == '-')) ++m_pos;
            bool exp_digits = false;
            while (m_pos < n && std::isdigit(static_cast<unsigned char>(m_d[m_pos]))) {
                exp_digits = true;
                ++m_pos;
            }
            if (!exp_digits) m_pos = exp_start;
        }

        std::string tok(m_d.substr(start, m_pos - start));
        const double val = std::strtod(tok.c_str(), nullptr);
        if (!std::isfinite(val)) return false;
        out = static_cast<float>(val);
        return true;
    }

private:
    std::string_view m_d;
    size_t m_pos{0};
};

template <typename Sink>
void build_svg_path(Sink& ctx, std::string_view d, BBox& bbox) {
    PathStream ps(d);
    char cmd = '\0';
    char prev_cmd = '\0';
    float cur_x = 0.0f, cur_y = 0.0f;
    float start_x = 0.0f, start_y = 0.0f;
    float last_cubic_x = 0.0f, last_cubic_y = 0.0f;
    float last_quad_x = 0.0f, last_quad_y = 0.0f;

    constexpr int kMaxPathOps = 200000;
    int ops = 0;

    while (!ps.eof() && ++ops <= kMaxPathOps) {
        if (ps.peek_is_command()) {
            cmd = ps.read_command();
        } else if (cmd == '\0') {
            break;
        }

        switch (cmd) {
            case 'M':
            case 'm': {
                float x = 0.0f, y = 0.0f;
                if (!ps.read_number(x) || !ps.read_number(y)) return;
                if (cmd == 'm') { cur_x += x; cur_y += y; }
                else { cur_x = x; cur_y = y; }
                start_x = cur_x;
                start_y = cur_y;
                ctx.move_to(cur_x, cur_y);
                bbox.include(cur_x, cur_y);
                prev_cmd = cmd;
                // Per SVG spec, subsequent coordinate pairs after M/m are implicit L/l
                cmd = (cmd == 'm') ? 'l' : 'L';
                break;
            }
            case 'L':
            case 'l': {
                float x = 0.0f, y = 0.0f;
                if (!ps.read_number(x) || !ps.read_number(y)) return;
                if (cmd == 'l') { cur_x += x; cur_y += y; }
                else { cur_x = x; cur_y = y; }
                ctx.line_to(cur_x, cur_y);
                bbox.include(cur_x, cur_y);
                prev_cmd = cmd;
                break;
            }
            case 'H':
            case 'h': {
                float x = 0.0f;
                if (!ps.read_number(x)) return;
                cur_x = (cmd == 'h') ? (cur_x + x) : x;
                ctx.line_to(cur_x, cur_y);
                bbox.include(cur_x, cur_y);
                prev_cmd = cmd;
                break;
            }
            case 'V':
            case 'v': {
                float y = 0.0f;
                if (!ps.read_number(y)) return;
                cur_y = (cmd == 'v') ? (cur_y + y) : y;
                ctx.line_to(cur_x, cur_y);
                bbox.include(cur_x, cur_y);
                prev_cmd = cmd;
                break;
            }
            case 'C':
            case 'c': {
                float x1 = 0, y1 = 0, x2 = 0, y2 = 0, x = 0, y = 0;
                if (!ps.read_number(x1) || !ps.read_number(y1) ||
                    !ps.read_number(x2) || !ps.read_number(y2) ||
                    !ps.read_number(x) || !ps.read_number(y)) return;
                if (cmd == 'c') {
                    x1 += cur_x; y1 += cur_y;
                    x2 += cur_x; y2 += cur_y;
                    x += cur_x; y += cur_y;
                }
                ctx.bezier_curve_to(x1, y1, x2, y2, x, y);
                include_cubic(bbox, cur_x, cur_y, x1, y1, x2, y2, x, y);
                last_cubic_x = x2;
                last_cubic_y = y2;
                cur_x = x;
                cur_y = y;
                prev_cmd = cmd;
                break;
            }
            case 'S':
            case 's': {
                float x2 = 0, y2 = 0, x = 0, y = 0;
                if (!ps.read_number(x2) || !ps.read_number(y2) ||
                    !ps.read_number(x) || !ps.read_number(y)) return;
                float x1 = cur_x, y1 = cur_y;
                if (prev_cmd == 'C' || prev_cmd == 'c' || prev_cmd == 'S' || prev_cmd == 's') {
                    x1 = 2.0f * cur_x - last_cubic_x;
                    y1 = 2.0f * cur_y - last_cubic_y;
                }
                if (cmd == 's') {
                    x2 += cur_x; y2 += cur_y;
                    x += cur_x; y += cur_y;
                }
                ctx.bezier_curve_to(x1, y1, x2, y2, x, y);
                include_cubic(bbox, cur_x, cur_y, x1, y1, x2, y2, x, y);
                last_cubic_x = x2;
                last_cubic_y = y2;
                cur_x = x;
                cur_y = y;
                prev_cmd = cmd;
                break;
            }
            case 'Q':
            case 'q': {
                float x1 = 0, y1 = 0, x = 0, y = 0;
                if (!ps.read_number(x1) || !ps.read_number(y1) ||
                    !ps.read_number(x) || !ps.read_number(y)) return;
                if (cmd == 'q') {
                    x1 += cur_x; y1 += cur_y;
                    x += cur_x; y += cur_y;
                }
                ctx.quadratic_curve_to(x1, y1, x, y);
                include_quadratic(bbox, cur_x, cur_y, x1, y1, x, y);
                last_quad_x = x1;
                last_quad_y = y1;
                cur_x = x;
                cur_y = y;
                prev_cmd = cmd;
                break;
            }
            case 'T':
            case 't': {
                float x = 0, y = 0;
                if (!ps.read_number(x) || !ps.read_number(y)) return;
                float x1 = cur_x, y1 = cur_y;
                if (prev_cmd == 'Q' || prev_cmd == 'q' || prev_cmd == 'T' || prev_cmd == 't') {
                    x1 = 2.0f * cur_x - last_quad_x;
                    y1 = 2.0f * cur_y - last_quad_y;
                }
                if (cmd == 't') {
                    x += cur_x; y += cur_y;
                }
                ctx.quadratic_curve_to(x1, y1, x, y);
                include_quadratic(bbox, cur_x, cur_y, x1, y1, x, y);
                last_quad_x = x1;
                last_quad_y = y1;
                cur_x = x;
                cur_y = y;
                prev_cmd = cmd;
                break;
            }
            case 'A':
            case 'a': {
                float rx = 0, ry = 0, x_rot = 0, x = 0, y = 0;
                bool large_arc = false, sweep = false;
                if (!ps.read_number(rx) || !ps.read_number(ry) || !ps.read_number(x_rot) ||
                    !ps.read_flag(large_arc) || !ps.read_flag(sweep) ||
                    !ps.read_number(x) || !ps.read_number(y)) return;
                if (cmd == 'a') {
                    x += cur_x;
                    y += cur_y;
                }
                emit_svg_arc(ctx, bbox, cur_x, cur_y, rx, ry, x_rot, large_arc, sweep, x, y);
                cur_x = x;
                cur_y = y;
                prev_cmd = cmd;
                break;
            }
            case 'Z':
            case 'z': {
                ctx.close_path();
                cur_x = start_x;
                cur_y = start_y;
                prev_cmd = cmd;
                cmd = '\0'; // Require explicit next command after Z/z
                break;
            }
            default:
                return;
        }
    }
}

// §4.12.5.1.7's `new Path2D(svgPathData)`: the same walk of the same grammar that
// an SVG `d` attribute goes through, recording into a `Path2D` instead of a
// context. Reusing `build_svg_path` rather than writing a second parser is the
// point: a page that draws a `Path2D` and an `<svg><path>` with the same data must
// get the same shape, and two parsers would drift.
//
// The sink has the five calls the walker makes. `arc_to` cannot appear in path
// data, so a linear approximation of it here would be dead code; the walker never
// calls it, which is why the signature matches `CanvasRenderingContext2D`'s rather
// than being invented.
struct Path2DRecorder {
    Path2D* path{nullptr};
    void move_to(float x, float y) {
        Path2D::Op op; op.kind = Path2D::Kind::MoveTo; op.a = x; op.b = y; path->add_op(std::move(op));
    }
    void line_to(float x, float y) {
        Path2D::Op op; op.kind = Path2D::Kind::LineTo; op.a = x; op.b = y; path->add_op(std::move(op));
    }
    void bezier_curve_to(float x1, float y1, float x2, float y2, float x, float y) {
        Path2D::Op op; op.kind = Path2D::Kind::BezierCurveTo;
        op.a = x1; op.b = y1; op.c = x2; op.d = y2; op.e = x; op.f = y;
        path->add_op(std::move(op));
    }
    void quadratic_curve_to(float cx, float cy, float x, float y) {
        Path2D::Op op; op.kind = Path2D::Kind::QuadraticCurveTo;
        op.a = cx; op.b = cy; op.c = x; op.d = y; path->add_op(std::move(op));
    }
    void close_path() {
        Path2D::Op op; op.kind = Path2D::Kind::ClosePath; path->add_op(std::move(op));
    }
};
}  // namespace

// §4.12.5.1.7, declared in the header: outside the file-local namespace, because
// the binding layer calls it. The recorder above is a sink for `build_svg_path`,
// whose template still reaches it, so a `Path2D` from path data cannot drift from
// the same data on an `<svg><path>`.
std::shared_ptr<Path2D> parse_svg_path_data(std::string_view d) {
    auto path = std::make_shared<Path2D>();
    Path2DRecorder recorder;
    recorder.path = path.get();
    BBox box;
    build_svg_path(recorder, d, box);
    // An empty `d` is a valid, empty path in SVG rather than an error, so an empty
    // string answers an empty `Path2D` and not `nullptr`.
    return path;
}

namespace {

// A polyline with its cumulative lengths: what <textPath> needs to answer "what
// point is 37 px along this path, and which way is it facing".
class PathSampler {
public:
    bool build(std::string_view d) {
        PathFlattener flattener;
        BBox scratch;
        build_svg_path(flattener, d, scratch);
        const auto& points = flattener.points();
        if (points.size() < 2) return false;
        m_points.assign(points.begin(), points.end());
        m_lengths.assign(m_points.size(), 0.0f);
        float total = 0.0f;
        for (size_t i = 1; i < m_points.size(); ++i) {
            total += std::hypot(m_points[i][0] - m_points[i - 1][0],
                                m_points[i][1] - m_points[i - 1][1]);
            m_lengths[i] = total;
        }
        return total > 0.0f;
    }

    float length() const { return m_lengths.empty() ? 0.0f : m_lengths.back(); }

    bool at(float s, float& x, float& y, float& angle_degrees) const {
        if (m_points.size() < 2 || !std::isfinite(s)) return false;
        if (s < 0.0f || s > length()) return false;
        size_t i = static_cast<size_t>(
            std::upper_bound(m_lengths.begin(), m_lengths.end(), s) - m_lengths.begin());
        if (i == 0) i = 1;
        if (i >= m_points.size()) i = m_points.size() - 1;
        const float segment = m_lengths[i] - m_lengths[i - 1];
        const float t = segment > 1e-6f ? (s - m_lengths[i - 1]) / segment : 0.0f;
        x = m_points[i - 1][0] + (m_points[i][0] - m_points[i - 1][0]) * t;
        y = m_points[i - 1][1] + (m_points[i][1] - m_points[i - 1][1]) * t;
        angle_degrees = std::atan2(m_points[i][1] - m_points[i - 1][1],
                                   m_points[i][0] - m_points[i - 1][0]) * (180.0f / kPi);
        return true;
    }

private:
    std::vector<std::array<float, 2>> m_points;
    std::vector<float> m_lengths;
};

struct SvgDocumentContext {
    std::unordered_map<std::string, std::shared_ptr<Element>> by_id;
    const SvgFontCascade* font_cascade{nullptr};
    float viewport_w{300.0f};
    float viewport_h{150.0f};

    void index_tree(const std::shared_ptr<Element>& root) {
        if (!root) return;
        std::vector<std::shared_ptr<Element>> stack;
        stack.push_back(root);
        while (!stack.empty()) {
            auto el = std::move(stack.back());
            stack.pop_back();
            std::string id;
            if (get_attr_ci(el, "id", id) && !id.empty()) {
                by_id.emplace(std::move(id), el);
            }
            for (auto it = el->children().rbegin(); it != el->children().rend(); ++it) {
                if (auto child = std::dynamic_pointer_cast<Element>(*it)) {
                    stack.push_back(std::move(child));
                }
            }
        }
    }
};

// SVG use instances have their own selector ancestry. The referenced subtree
// is copied below a non-element boundary: document selectors still apply to
// simple selectors and to relationships inside the copy, but cannot reach the
// original defs/ancestors or the use host. A plain fragment is intentional:
// the shared resolver treats a DOM ShadowRoot as an isolated stylesheet scope,
// whereas SVG use instances are styled by the document's sheets. Inheritance
// is separate and is passed explicitly from the use host by the painter.
// The fragment owns the copy for this invocation; the live document and its
// href/gradient index stay untouched, and distinct uses get distinct siblings.
struct SvgUseInstance {
    std::shared_ptr<Node> boundary{std::make_shared<Node>(NodeType::DocumentFragment)};
    std::shared_ptr<Element> target;
};

SvgUseInstance svg_use_instance(const std::shared_ptr<Element>& target) {
    SvgUseInstance result;
    if (!target) return result;
    auto clone = [](const std::shared_ptr<Node>& source) -> std::shared_ptr<Node> {
        if (!source) return std::shared_ptr<Node>{};
        if (auto el = std::dynamic_pointer_cast<Element>(source)) {
            auto copy = std::make_shared<Element>(el->tag_name(), el->element_namespace());
            copy->m_attributes = el->m_attributes;
            if (!el->prefix().empty()) copy->set_prefix(el->prefix());
            if (!el->other_namespace_uri().empty()) copy->set_other_namespace_uri(el->other_namespace_uri());
            return copy;
        }
        if (auto text = std::dynamic_pointer_cast<Text>(source)) {
            auto copy = std::make_shared<Text>(text->text());
            copy->set_cdata_section(text->cdata_section());
            return copy;
        }
        if (auto comment = std::dynamic_pointer_cast<Comment>(source)) {
            return std::make_shared<Comment>(comment->data());
        }
        if (auto pi = std::dynamic_pointer_cast<ProcessingInstruction>(source)) {
            return std::make_shared<ProcessingInstruction>(pi->target(), pi->data());
        }
        if (source->is_document_fragment()) return std::make_shared<Node>(NodeType::DocumentFragment);
        return {};
    };
    struct Work {
        std::shared_ptr<Node> source;
        std::shared_ptr<Node> parent;
    };
    std::vector<Work> open{{target, result.boundary}};
    while (!open.empty()) {
        auto work = std::move(open.back());
        open.pop_back();
        auto copy = clone(work.source);
        if (!copy) continue;
        if (auto doc = work.source->owner_document()) copy->set_owner_document(doc);
        // These are render-only nodes. Do not call append_child: it would
        // notify DOM mutation hooks and mark a live document dirty.
        work.parent->children().push_back(copy);
        copy->set_parent(work.parent);
        if (auto el = std::dynamic_pointer_cast<Element>(copy)) {
            if (!result.target) result.target = el;
            for (auto it = work.source->children().rbegin(); it != work.source->children().rend(); ++it)
                open.push_back({*it, copy});
        } else if (copy->is_document_fragment()) {
            for (auto it = work.source->children().rbegin(); it != work.source->children().rend(); ++it)
                open.push_back({*it, copy});
        }
    }
    return result;
}

std::shared_ptr<CanvasGradient> build_svg_gradient(
    const SvgDocumentContext& doc_ctx,
    const std::string& id,
    const BBox& shape_bbox,
    float extra_opacity
) {
    auto it = doc_ctx.by_id.find(id);
    if (it == doc_ctx.by_id.end()) return nullptr;

    // Collect inheritance chain via href / xlink:href (child first, ancestors after)
    std::vector<std::shared_ptr<Element>> chain;
    std::unordered_set<std::string> visited;
    std::shared_ptr<Element> cur = it->second;
    visited.insert(id);
    for (int hop = 0; hop < kMaxGradientHrefDepth && cur; ++hop) {
        std::string tag = to_lower_ascii(cur->tag_name());
        if (tag != "lineargradient" && tag != "radialgradient") break;
        chain.push_back(cur);
        std::string href;
        if (!get_href_attr(cur, href)) break;
        std::string next_id = extract_fragment_id(href);
        if (next_id.empty() || !visited.insert(next_id).second) break;
        auto next_it = doc_ctx.by_id.find(next_id);
        if (next_it == doc_ctx.by_id.end()) break;
        cur = next_it->second;
    }
    if (chain.empty()) return nullptr;

    auto find_attr = [&](std::string_view name, std::string& out) -> bool {
        for (const auto& node : chain) {
            if (get_attr_ci(node, name, out)) return true;
        }
        return false;
    };

    const std::string root_tag = to_lower_ascii(chain.front()->tag_name());
    auto grad = std::make_shared<CanvasGradient>();
    grad->type = (root_tag == "radialgradient") ? CanvasGradient::Type::Radial : CanvasGradient::Type::Linear;

    std::string units_str;
    bool user_space = false;
    if (find_attr("gradientUnits", units_str) && to_lower_ascii(trim_wsp(units_str)) == "userspaceonuse") {
        user_space = true;
    }

    std::string spread_str;
    if (find_attr("spreadMethod", spread_str)) {
        std::string sp = to_lower_ascii(trim_wsp(spread_str));
        if (sp == "reflect") grad->spread = GradientSpread::Reflect;
        else if (sp == "repeat") grad->spread = GradientSpread::Repeat;
    }

    auto read_coord = [&](std::string_view attr_name, float def_val, float ref_size) -> float {
        std::string raw;
        if (!find_attr(attr_name, raw)) return def_val;
        float v = def_val;
        bool is_pct = false;
        if (parse_length_or_pct_unit(raw, v, user_space ? ref_size : 1.0f, is_pct)) {
            return v;
        }
        return def_val;
    };

    if (grad->type == CanvasGradient::Type::Linear) {
        grad->x0 = read_coord("x1", 0.0f, doc_ctx.viewport_w);
        grad->y0 = read_coord("y1", 0.0f, doc_ctx.viewport_h);
        grad->x1 = read_coord("x2", user_space ? doc_ctx.viewport_w : 1.0f, doc_ctx.viewport_w);
        grad->y1 = read_coord("y2", 0.0f, doc_ctx.viewport_h);
    } else {
        const float def_c = user_space ? (doc_ctx.viewport_w * 0.5f) : 0.5f;
        const float def_r = user_space ? (std::min(doc_ctx.viewport_w, doc_ctx.viewport_h) * 0.5f) : 0.5f;
        grad->x1 = read_coord("cx", def_c, doc_ctx.viewport_w);
        grad->y1 = read_coord("cy", user_space ? (doc_ctx.viewport_h * 0.5f) : 0.5f, doc_ctx.viewport_h);
        grad->r1 = std::max(0.0f, read_coord("r", def_r, std::min(doc_ctx.viewport_w, doc_ctx.viewport_h)));
        grad->x0 = read_coord("fx", grad->x1, doc_ctx.viewport_w);
        grad->y0 = read_coord("fy", grad->y1, doc_ctx.viewport_h);
        grad->r0 = std::max(0.0f, read_coord("fr", 0.0f, std::min(doc_ctx.viewport_w, doc_ctx.viewport_h)));
    }

    // Build mapping from user-space coordinates into gradient coordinate space
    TransformMatrix2D grad_to_user = TransformMatrix2D::identity();
    if (!user_space) {
        if (shape_bbox.valid() && shape_bbox.width() > 1e-5f && shape_bbox.height() > 1e-5f) {
            grad_to_user = TransformMatrix2D::translation(shape_bbox.min_x, shape_bbox.min_y)
                .multiply(TransformMatrix2D::scale(shape_bbox.width(), shape_bbox.height()));
        }
    }
    std::string gtf_str;
    if (find_attr("gradientTransform", gtf_str)) {
        grad_to_user = grad_to_user.multiply(parse_svg_transform(gtf_str));
    }
    if (!grad_to_user.is_identity()) {
        grad->transform = grad_to_user.inverse();
    }

    // Find first element in chain that owns <stop> children
    for (const auto& node : chain) {
        bool found_stops = false;
        for (const auto& ch : node->children()) {
            auto stop_el = std::dynamic_pointer_cast<Element>(ch);
            if (!stop_el || to_lower_ascii(stop_el->tag_name()) != "stop") continue;
            found_stops = true;

            float offset = 0.0f;
            std::string off_str;
            if (get_attr_ci(stop_el, "offset", off_str)) {
                bool is_pct = false;
                parse_length_or_pct_unit(off_str, offset, 1.0f, is_pct);
            }
            offset = std::clamp(offset, 0.0f, 1.0f);

            Color stop_color = Color::black();
            float stop_opacity = 1.0f;
            std::string val;
            if (get_attr_ci(stop_el, "stop-color", val)) parse_svg_color(val, stop_color);
            if (get_attr_ci(stop_el, "stop-opacity", val)) {
                float op = 1.0f;
                if (parse_float_value(val, op, 1.0f)) stop_opacity = std::clamp(op, 0.0f, 1.0f);
            }
            if (get_attr_ci(stop_el, "style", val)) {
                size_t p = 0;
                while (p < val.size()) {
                    size_t semi = val.find(';', p);
                    std::string_view decl = (semi == std::string::npos) ? std::string_view(val).substr(p)
                                                                        : std::string_view(val).substr(p, semi - p);
                    size_t colon = decl.find(':');
                    if (colon != std::string_view::npos) {
                        std::string k = to_lower_ascii(trim_wsp(decl.substr(0, colon)));
                        std::string_view v = trim_wsp(decl.substr(colon + 1));
                        if (k == "stop-color") parse_svg_color(v, stop_color);
                        else if (k == "stop-opacity") {
                            float op = 1.0f;
                            if (parse_float_value(v, op, 1.0f)) stop_opacity = std::clamp(op, 0.0f, 1.0f);
                        }
                    }
                    if (semi == std::string::npos) break;
                    p = semi + 1;
                }
            }

            const float combined_alpha = (static_cast<float>(stop_color.a) / 255.0f) *
                                         stop_opacity * std::clamp(extra_opacity, 0.0f, 1.0f);
            stop_color.a = static_cast<uint8_t>(std::clamp(std::lround(combined_alpha * 255.0f), 0l, 255l));
            grad->add_color_stop(offset, stop_color);
        }
        if (found_stops) break;
    }

    if (grad->stops.empty()) return nullptr;
    return grad;
}

// SVG 2 §14.5: opacity composites the whole element once, not each child or
// its fill and stroke separately. The canvas remains in its current coordinate
// and clip state; only its pixel store is swapped, so the children are drawn
// once and the result is composited in device space without reapplying a clip.
class SvgOpacityLayer {
public:
    SvgOpacityLayer(CanvasRenderingContext2D& ctx, SvgStyle& style) : m_image(ctx.image_data()) {
        const float opacity = style.opacity;
        style.opacity = 1.0f;
        if (opacity >= 1.0f || opacity <= 0.0f || !m_image) return;
        const auto pixels = static_cast<std::int64_t>(m_image->pixels.size());
        if (pixels == 0 || !m_budget.resize(pixels)) {
            style.fallback_opacity *= opacity;
            return;
        }
        try {
            m_saved.resize(m_image->pixels.size());
        } catch (const std::bad_alloc&) {
            m_budget.resize(0);
            style.fallback_opacity *= opacity;
            return;
        }
        m_image->pixels.swap(m_saved);
        m_opacity = opacity;
        m_active = true;
    }
    ~SvgOpacityLayer() {
        if (!m_active) return;
        m_image->pixels.swap(m_saved);
        const auto composite = detail::composite_pixel_function_for_name("source-over");
        const detail::CanvasCompositePixelMetadata metadata{};
        for (std::size_t i = 0; i < m_saved.size(); ++i) {
            Color source = Color::from_argb(m_saved[i]);
            if (source.a == 0) continue;
            source.a = static_cast<uint8_t>(std::lround(static_cast<float>(source.a) * m_opacity));
            if (source.a == 0) continue;
            const Color destination = Color::from_argb(m_image->pixels[i]);
            m_image->pixels[i] = composite(source, destination, nullptr, static_cast<float>(source.a),
                                           false, false, metadata).to_argb();
        }
    }
    SvgOpacityLayer(const SvgOpacityLayer&) = delete;
    SvgOpacityLayer& operator=(const SvgOpacityLayer&) = delete;
private:
    std::shared_ptr<ImageData> m_image;
    std::vector<uint32_t> m_saved;
    RasterReservation m_budget;
    float m_opacity{1.0f};
    bool m_active{false};
};

// One answer for "what colour is this paint server", for shapes and for glyphs:
// a solid colour, `currentColor`, a gradient built from the document, or the
// fallback colour SVG puts after an unresolvable `url(#...)`.
bool resolve_svg_paint(const SvgDocumentContext& doc_ctx, const SvgStyle& style,
                       const PaintServer& ps, float paint_opacity, const BBox& bbox,
                       Color& out_color, std::shared_ptr<CanvasGradient>& out_grad) {
    out_grad = nullptr;
    const float eff_op = std::clamp(style.fallback_opacity * paint_opacity, 0.0f, 1.0f);
    if (eff_op <= 0.0f) return false;

    if (ps.kind == PaintServer::Kind::None) return false;
    if (ps.kind == PaintServer::Kind::Solid) {
        out_color = ps.color;
        out_color.a = static_cast<uint8_t>(std::lround(static_cast<float>(out_color.a) * eff_op));
        return out_color.a > 0;
    }
    if (ps.kind == PaintServer::Kind::CurrentColor) {
        out_color = style.color;
        out_color.a = static_cast<uint8_t>(std::lround(static_cast<float>(out_color.a) * eff_op));
        return out_color.a > 0;
    }
    if (ps.kind == PaintServer::Kind::Url) {
        out_grad = build_svg_gradient(doc_ctx, ps.url_id, bbox, eff_op);
        if (out_grad) return true;
        if (ps.has_fallback) {
            out_color = ps.fallback;
            if (!ps.fallback_value.empty())
                parse_svg_color(ps.fallback_value, out_color, style.color,
                                style.cascade_style && style.cascade_style->dark_color_scheme);
            out_color.a = static_cast<uint8_t>(std::lround(static_cast<float>(out_color.a) * eff_op));
            return out_color.a > 0;
        }
        return false;
    }
    return false;
}

bool build_shape_geometry(
    CanvasRenderingContext2D& ctx,
    const std::shared_ptr<Element>& el,
    float ref_w,
    float ref_h,
    BBox& bbox,
    bool& allow_fill
) {
    const std::string tag = to_lower_ascii(el->tag_name());
    allow_fill = true;

    auto attr_f = [&](std::string_view name, float def_val, float pct_ref) -> float {
        std::string s;
        if (!get_attr_ci(el, name, s)) return def_val;
        float v = def_val;
        return parse_float_value(s, v, pct_ref) ? v : def_val;
    };

    if (tag == "rect") {
        const float x = attr_f("x", 0.0f, ref_w);
        const float y = attr_f("y", 0.0f, ref_h);
        const float w = attr_f("width", 0.0f, ref_w);
        const float h = attr_f("height", 0.0f, ref_h);
        if (w <= 0.0f || h <= 0.0f) return false;

        std::string rx_s, ry_s;
        const bool has_rx = get_attr_ci(el, "rx", rx_s);
        const bool has_ry = get_attr_ci(el, "ry", ry_s);
        float rx = 0.0f, ry = 0.0f;
        if (has_rx) parse_float_value(rx_s, rx, ref_w);
        if (has_ry) parse_float_value(ry_s, ry, ref_h);
        if (has_rx && !has_ry) ry = rx;
        if (has_ry && !has_rx) rx = ry;
        rx = std::clamp(rx, 0.0f, w * 0.5f);
        ry = std::clamp(ry, 0.0f, h * 0.5f);

        if (rx > 0.0f && ry > 0.0f) {
            if (std::abs(rx - ry) < 1e-4f) {
                ctx.round_rect(x, y, w, h, rx);
            } else {
                // Elliptical rounded rectangle
                ctx.move_to(x + rx, y);
                ctx.line_to(x + w - rx, y);
                ctx.ellipse(x + w - rx, y + ry, rx, ry, 0.0f, -static_cast<float>(kPi * 0.5), 0.0f, false);
                ctx.line_to(x + w, y + h - ry);
                ctx.ellipse(x + w - rx, y + h - ry, rx, ry, 0.0f, 0.0f, static_cast<float>(kPi * 0.5), false);
                ctx.line_to(x + rx, y + h);
                ctx.ellipse(x + rx, y + h - ry, rx, ry, 0.0f, static_cast<float>(kPi * 0.5), static_cast<float>(kPi), false);
                ctx.line_to(x, y + ry);
                ctx.ellipse(x + rx, y + ry, rx, ry, 0.0f, static_cast<float>(kPi), static_cast<float>(kPi * 1.5), false);
                ctx.close_path();
            }
        } else {
            ctx.rect(x, y, w, h);
        }
        bbox.include(x, y);
        bbox.include(x + w, y + h);
        return true;
    }

    if (tag == "circle") {
        const float cx = attr_f("cx", 0.0f, ref_w);
        const float cy = attr_f("cy", 0.0f, ref_h);
        const float r = attr_f("r", 0.0f, std::hypot(ref_w, ref_h) / 1.41421356f);
        if (r <= 0.0f) return false;
        ctx.arc(cx, cy, r, 0.0f, static_cast<float>(kTwoPi), false);
        ctx.close_path();
        bbox.include(cx - r, cy - r);
        bbox.include(cx + r, cy + r);
        return true;
    }

    if (tag == "ellipse") {
        const float cx = attr_f("cx", 0.0f, ref_w);
        const float cy = attr_f("cy", 0.0f, ref_h);
        const float rx = attr_f("rx", 0.0f, ref_w);
        const float ry = attr_f("ry", 0.0f, ref_h);
        if (rx <= 0.0f || ry <= 0.0f) return false;
        ctx.ellipse(cx, cy, rx, ry, 0.0f, 0.0f, static_cast<float>(kTwoPi), false);
        ctx.close_path();
        bbox.include(cx - rx, cy - ry);
        bbox.include(cx + rx, cy + ry);
        return true;
    }

    if (tag == "line") {
        const float x1 = attr_f("x1", 0.0f, ref_w);
        const float y1 = attr_f("y1", 0.0f, ref_h);
        const float x2 = attr_f("x2", 0.0f, ref_w);
        const float y2 = attr_f("y2", 0.0f, ref_h);
        ctx.move_to(x1, y1);
        ctx.line_to(x2, y2);
        bbox.include(x1, y1);
        bbox.include(x2, y2);
        allow_fill = false;
        return true;
    }

    if (tag == "polyline" || tag == "polygon") {
        std::string pts_str;
        if (!get_attr_ci(el, "points", pts_str)) return false;
        auto nums = parse_number_list(pts_str);
        if (nums.size() < 4) return false;
        ctx.move_to(nums[0], nums[1]);
        bbox.include(nums[0], nums[1]);
        for (size_t k = 2; k + 1 < nums.size(); k += 2) {
            ctx.line_to(nums[k], nums[k + 1]);
            bbox.include(nums[k], nums[k + 1]);
        }
        if (tag == "polygon") {
            ctx.close_path();
        }
        return true;
    }

    if (tag == "path") {
        std::string d;
        if (!get_attr_ci(el, "d", d) || d.empty()) return false;
        build_svg_path(ctx, d, bbox);
        return true;
    }

    return false;
}

void apply_clip_path_element(
    CanvasRenderingContext2D& ctx,
    const std::shared_ptr<Element>& clip_el,
    float ref_w,
    float ref_h
) {
    if (!clip_el) return;
    ctx.begin_path();
    FillRule rule = FillRule::NonZero;
    for (const auto& child : clip_el->children()) {
        auto child_el = std::dynamic_pointer_cast<Element>(child);
        if (!child_el) continue;
        const TransformMatrix2D saved_ctm = ctx.current_transform();
        std::string tf_str;
        if (get_attr_ci(child_el, "transform", tf_str)) {
            ctx.set_transform(saved_ctm.multiply(parse_svg_transform(tf_str)));
        }
        std::string cr;
        if (get_attr_ci(child_el, "clip-rule", cr) && to_lower_ascii(trim_wsp(cr)) == "evenodd") {
            rule = FillRule::EvenOdd;
        }
        BBox dummy;
        bool allow_fill = true;
        build_shape_geometry(ctx, child_el, ref_w, ref_h, dummy, allow_fill);
        ctx.set_transform(saved_ctm);
    }
    ctx.clip(rule);
}

void paint_shape(
    CanvasRenderingContext2D& ctx,
    const SvgDocumentContext& doc_ctx,
    const SvgStyle& style,
    const BBox& bbox,
    bool allow_fill
) {
    auto resolve_paint = [&](const PaintServer& ps, float paint_opacity,
                             Color& out_color, std::shared_ptr<CanvasGradient>& out_grad) -> bool {
        return resolve_svg_paint(doc_ctx, style, ps, paint_opacity, bbox, out_color, out_grad);
    };

    ctx.global_alpha = 1.0f; // The element's opacity is an isolated layer; paint opacity is in the color.

    if (allow_fill) {
        Color fc;
        std::shared_ptr<CanvasGradient> fg;
        if (resolve_paint(style.fill, style.fill_opacity, fc, fg)) {
            ctx.fill_style = fc;
            ctx.fill_gradient = fg;
            ctx.fill(style.fill_rule);
        }
    }

    if (style.stroke_width > 0.0f) {
        Color sc;
        std::shared_ptr<CanvasGradient> sg;
        if (resolve_paint(style.stroke, style.stroke_opacity, sc, sg)) {
            ctx.stroke_style = sc;
            ctx.stroke_gradient = sg;
            ctx.line_width = style.stroke_width;
            ctx.line_cap = style.stroke_linecap;
            ctx.line_join = style.stroke_linejoin;
            ctx.miter_limit = style.stroke_miterlimit;
            ctx.set_line_dash(style.stroke_dasharray);
            ctx.line_dash_offset = style.stroke_dashoffset;
            ctx.stroke();
        }
    }
}

// ---------------------------------------------------------------------------
// SVG text.
//
// Canvas draws a string, one origin, one direction. SVG does not: `x`, `y`,
// `dx`, `dy` and `rotate` are lists with one value per character, an absolute
// `x` or `y` starts a new *text chunk*, `text-anchor` is a property of that
// chunk rather than of one text node, `<textPath>` lays the glyphs along a
// path, and a gradient can be the paint of a glyph. So the text is collected
// into glyphs first (with the style and the path each one belongs to), and
// then measured and drawn a segment at a time.
// ---------------------------------------------------------------------------

std::vector<std::string> split_utf8_codepoints(std::string_view text) {
    std::vector<std::string> out;
    size_t i = 0;
    while (i < text.size()) {
        const unsigned char lead = static_cast<unsigned char>(text[i]);
        size_t len = 1;
        if ((lead & 0xE0) == 0xC0) len = 2;
        else if ((lead & 0xF0) == 0xE0) len = 3;
        else if ((lead & 0xF8) == 0xF0) len = 4;
        if (i + len > text.size()) len = 1;
        out.emplace_back(text.substr(i, len));
        i += len;
    }
    return out;
}

// A length list: SVG allows `10, 20 30` and percentages, and each value is
// resolved against the viewport axis it belongs to.
std::vector<float> parse_length_list(std::string_view raw, float pct_ref) {
    std::vector<float> out;
    size_t i = 0;
    while (i < raw.size() && out.size() < 4096) {
        while (i < raw.size() &&
               (std::isspace(static_cast<unsigned char>(raw[i])) || raw[i] == ',')) ++i;
        if (i >= raw.size()) break;
        const size_t start = i;
        while (i < raw.size() &&
               !std::isspace(static_cast<unsigned char>(raw[i])) && raw[i] != ',') ++i;
        float value = 0.0f;
        if (parse_float_value(raw.substr(start, i - start), value, pct_ref)) out.push_back(value);
    }
    return out;
}

struct PositionList {
    std::vector<float> x, y, dx, dy, rotate;
    size_t index{0};

    bool empty() const {
        return x.empty() && y.empty() && dx.empty() && dy.empty() && rotate.empty();
    }
};

struct TextGlyph {
    std::string utf8;   // one Unicode code point
    int style{0};       // index into TextLayoutData::styles
    int path{-1};       // index into TextLayoutData::paths, -1 for straight text
    int transform{-1};  // index into TextLayoutData::transforms, -1 for none
    int adjust{-1};     // index into TextLayoutData::adjustments, -1 for none
    const Element* owner{nullptr};  // the element whose text node this came from
    float x{0.0f}, y{0.0f};
    bool has_x{false}, has_y{false};
    float dx{0.0f}, dy{0.0f};
    float rotate{0.0f};
    bool has_rotate{false};
};

struct TextPathRef {
    std::string id;
    std::string d;
    float start_offset{0.0f};
    bool start_is_percent{false};
};

struct TextLayoutData {
    // SVG 2 §10.3.4 `textLength`: the declared total advance of the run of
    // glyphs the attribute names, and whether `lengthAdjust` spreads the
    // glyphs apart (`spacing`, the default) or scales them (`spacingAndGlyphs`).
    struct Adjustment {
        float target{0.0f};
        bool scale{false};
    };
    std::vector<TextGlyph> glyphs;
    std::vector<SvgStyle> styles;
    std::unordered_map<const Element*, int> element_styles;
    const Element* root{nullptr};
    std::vector<TextPathRef> paths;
    std::vector<TransformMatrix2D> transforms;
    std::vector<Adjustment> adjustments;
};

class TextCollector {
public:
    TextCollector(const SvgDocumentContext& doc_ctx, float ref_w, float ref_h)
        : m_doc_ctx(doc_ctx), m_ref_w(ref_w), m_ref_h(ref_h) {}

    TextLayoutData collect(const std::shared_ptr<Element>& el, const SvgStyle& style) {
        TextLayoutData out;
        out.root = el.get();
        out.styles.push_back(style);
        bool started = false, pending_space = false;
        walk(el, style, 0, 0, started, pending_space, false, -1, -1, -1, out);
        return out;
    }

private:
    void walk(const std::shared_ptr<Element>& el, const SvgStyle& style, int style_id, int depth,
              bool& started, bool& pending_space, bool preserve_space, int path, int transform,
              int adjust, TextLayoutData& out) {
        if (!el || depth > 256 || stack_is_exhausted() || style.display_none) return;
        out.element_styles.emplace(el.get(), style_id);

        std::string attr;
        // SVG 2 §10.3.4: an element's own `textLength` is the total advance
        // its glyphs are adjusted to, and it applies to them and to the
        // descendants until one names a `textLength` of its own. A value that
        // does not parse, or that is not positive, is not an adjustment at
        // all: Chromium renders such a run at its natural length.
        int child_adjust = adjust;
        if (get_attr_ci(el, "textlength", attr)) {
            float len = 0.0f;
            if (parse_float_value(attr, len, m_ref_w) && len > 0.0f) {
                bool scale = false;
                std::string length_adjust;
                if (get_attr_ci(el, "lengthadjust", length_adjust) &&
                    to_lower_ascii(trim_wsp(length_adjust)) == "spacingandglyphs") {
                    scale = true;
                }
                out.adjustments.push_back(TextLayoutData::Adjustment{len, scale});
                child_adjust = static_cast<int>(out.adjustments.size()) - 1;
            }
        }

        if (get_attr_ci(el, "xml:space", attr)) {
            if (attr == "preserve") preserve_space = true;
            else if (attr == "default") preserve_space = false;
        }

        PositionList lists;
        if (get_attr_ci(el, "x", attr)) lists.x = parse_length_list(attr, m_ref_w);
        if (get_attr_ci(el, "y", attr)) lists.y = parse_length_list(attr, m_ref_h);
        if (get_attr_ci(el, "dx", attr)) lists.dx = parse_length_list(attr, m_ref_w);
        if (get_attr_ci(el, "dy", attr)) lists.dy = parse_length_list(attr, m_ref_h);
        if (get_attr_ci(el, "rotate", attr)) lists.rotate = parse_number_list(attr);
        if (!lists.empty()) m_lists.push_back(std::move(lists));

        int child_transform = transform;
        if (depth != 0 && get_attr_ci(el, "transform", attr)) {
            TransformMatrix2D composed = parse_svg_transform(attr);
            if (transform >= 0) {
                composed = out.transforms[static_cast<size_t>(transform)].multiply(composed);
            }
            out.transforms.push_back(composed);
            child_transform = static_cast<int>(out.transforms.size()) - 1;
        }

        int child_path = path;
        if (to_lower_ascii(el->tag_name()) == "textpath") {
            TextPathRef ref;
            std::string href;
            if (get_href_attr(el, href)) ref.id = extract_fragment_id(href);
            auto it = ref.id.empty() ? m_doc_ctx.by_id.end() : m_doc_ctx.by_id.find(ref.id);
            if (it != m_doc_ctx.by_id.end()) get_attr_ci(it->second, "d", ref.d);
            if (get_attr_ci(el, "startoffset", attr)) {
                const std::string value = to_lower_ascii(trim_wsp(attr));
                if (!value.empty() && value.back() == '%') {
                    ref.start_is_percent = true;
                    float pct = 0.0f;
                    if (parse_float_value(value.substr(0, value.size() - 1), pct, 100.0f))
                        ref.start_offset = pct;
                } else {
                    float len = 0.0f;
                    if (parse_float_value(value, len, m_ref_w)) ref.start_offset = len;
                }
            }
            if (!ref.d.empty()) {
                out.paths.push_back(std::move(ref));
                child_path = static_cast<int>(out.paths.size()) - 1;
            }
        }

        const float ref_size = std::hypot(m_ref_w, m_ref_h) / 1.41421356f;
        // The text's viewport, for a `tspan`'s percentage stroke lengths
        // (Phase 1703): the same answer `render_element` hands its children.
        const SvgViewportBasis text_viewport{m_ref_w, m_ref_h, ref_size};
        for (const auto& child : el->children()) {
            if (child->is_text()) {
                const std::string raw = child->text_content();
                std::string collapsed;
                for (size_t i = 0; i < raw.size() && i < 16384; ++i) {
                    const unsigned char c = static_cast<unsigned char>(raw[i]);
                    if (!preserve_space && std::isspace(c)) {
                        pending_space = true;
                        continue;
                    }
                    if (pending_space && started) collapsed.push_back(' ');
                    pending_space = false;
                    collapsed.push_back(static_cast<char>(c));
                    started = true;
                }
                if (!style.visible) continue;
                for (const auto& codepoint : split_utf8_codepoints(collapsed)) {
                    TextGlyph glyph;
                    glyph.utf8 = codepoint;
                    glyph.style = style_id;
                    // The element's own <textPath> and transform apply to the
                    // characters it holds, not only to the ones below it.
                    glyph.path = child_path;
                    glyph.transform = child_transform;
                    glyph.adjust = child_adjust;
                    glyph.owner = el.get();
                    for (auto& pl : m_lists) {
                        const size_t i = pl.index;
                        if (i < pl.x.size()) { glyph.x = pl.x[i]; glyph.has_x = true; }
                        if (i < pl.y.size()) { glyph.y = pl.y[i]; glyph.has_y = true; }
                        if (i < pl.dx.size()) glyph.dx += pl.dx[i];
                        if (i < pl.dy.size()) glyph.dy += pl.dy[i];
                        // SVG 1.1 §10.5: the last `rotate` value applies to the
                        // characters after the list is exhausted; x, y, dx and
                        // dy do not repeat.
                        if (!pl.rotate.empty()) {
                            glyph.rotate = (i < pl.rotate.size()) ? pl.rotate[i] : pl.rotate.back();
                            glyph.has_rotate = true;
                        }
                        ++pl.index;
                    }
                    out.glyphs.push_back(std::move(glyph));
                }
            } else if (auto span = std::dynamic_pointer_cast<Element>(child)) {
                const std::string tag = to_lower_ascii(span->tag_name());
                if (tag != "tspan" && tag != "textpath") continue;
                const SvgStyle span_style = resolve_element_style(span, style, ref_size, m_doc_ctx.font_cascade, &text_viewport);
                if (span_style.display_none) continue;
                out.styles.push_back(span_style);
                const int child_style = static_cast<int>(out.styles.size()) - 1;
                // A copy: the table can grow while the child walks, and a
                // reference into it would then point at freed storage.
                const SvgStyle child_style_value = out.styles[static_cast<size_t>(child_style)];
                walk(span, child_style_value, child_style, depth + 1, started, pending_space,
                     preserve_space, child_path, child_transform, child_adjust, out);
            }
        }

        if (!lists.empty()) m_lists.pop_back();
    }

    const SvgDocumentContext& m_doc_ctx;
    float m_ref_w{100.0f};
    float m_ref_h{100.0f};
    std::vector<PositionList> m_lists;
};

struct TextSegment {
    int style{0};
    std::string text;
    float x{0.0f}, y{0.0f};
    float rotate{0.0f};
    bool rotated{false};
    bool has_transform{false};
    TransformMatrix2D transform{};
    float width{0.0f};
    int glyphs{0};        // the code points this segment holds, for textLength
    int adjust{-1};       // TextLayoutData::adjustments index of the run
    float extra{0.0f};    // per-gap letter-spacing a textLength spacing adds
    float ink_scale{1.0f};  // horizontal scale a `spacingAndGlyphs` run draws at
    const Element* owner{nullptr};  // every glyph in the segment came from here
};

// The element's own spacing, resolved. CSS Text 3 §3.1 makes both inherited
// properties of the CSS text layout, and SVG 2 text is that layout.
float svg_letter_spacing(const SvgStyle& style) { return style.letter_spacing.resolve(style.font_size); }
float svg_word_spacing(const SvgStyle& style) { return style.word_spacing.resolve(style.font_size); }

void set_svg_canvas_font(CanvasRenderingContext2D& ctx, const SvgStyle& style) {
    ctx.font = style.font_style + " " + std::to_string(style.font_weight) + " " +
               std::to_string(style.font_size) + "px " + style.font_family;
    // The context shapes and paints, so it is the one that applies the spacing
    // to the ink. Since Phase 1483 its letter spacing is the CSS count too —
    // after every character, the last one included — so `svg_text_advance` has
    // only the word spacing's leading-space exception left to correct.
    ctx.letter_spacing_px = svg_letter_spacing(style);
    ctx.word_spacing_px = svg_word_spacing(style);
}

// The width a run of text leaves the pen at, as CSS Text 3 counts it: the
// spacing comes after every typographic character, the last one included — and
// the context counts it that way too since Phase 1483, so the letter spacing
// needs no correction at all. The one difference left is the word spacing: the
// context applies none throughout a string that opens with a space, which is
// Chromium's answer for a canvas and not CSS's rule for a line, so those spaces
// are counted back here. The ink is unaffected either way: spacing widens the
// distance after a character, not the character.
float svg_text_advance(CanvasRenderingContext2D& ctx, const SvgStyle& style, std::string_view text) {
    float width = ctx.measure_text(std::string(text)).width;
    if (!std::isfinite(width)) width = 0.0f;
    if (text.empty()) return width;
    const float word = svg_word_spacing(style);
    if (word == 0.0f) return width;
    const std::vector<std::string> units = split_utf8_codepoints(text);
    if (units.empty() || units.front() != " ") return width;
    for (const std::string& unit : units) {
        if (unit == " ") width += word;
    }
    return width;
}

void paint_text_segment(CanvasRenderingContext2D& ctx, const SvgDocumentContext& doc_ctx,
                        const SvgStyle& style, const TextSegment& seg, const BBox& bbox) {
    if (style.opacity <= 0.0f || style.fallback_opacity <= 0.0f) return;
    const SvgStyle& painted = style;
    Color fill_color;
    std::shared_ptr<CanvasGradient> fill_gradient;
    const bool filled = resolve_svg_paint(doc_ctx, painted, painted.fill, painted.fill_opacity, bbox,
                                          fill_color, fill_gradient);
    Color stroke_color;
    std::shared_ptr<CanvasGradient> stroke_gradient;
    const bool stroked = painted.stroke_width > 0.0f &&
        resolve_svg_paint(doc_ctx, painted, painted.stroke, painted.stroke_opacity, bbox,
                          stroke_color, stroke_gradient);
    if (!filled && !stroked) return;
    if (seg.text.empty() || painted.font_size <= 0.0f) return;

    ctx.save();
    // Each segment carries its own style: its face, its size and its spacing.
    set_svg_canvas_font(ctx, style);
    // A `textLength` in `spacing` mode spreads the glyphs apart with the gap
    // it adds, which the context draws as letter-spacing between them.
    ctx.letter_spacing_px += seg.extra;
    if (seg.has_transform) {
        // A <tspan transform> applies to the run it wraps, exactly as the
        // element's own transform would.
        ctx.set_transform(ctx.current_transform().multiply(seg.transform));
    }
    if (seg.rotated) {
        ctx.translate(seg.x, seg.y);
        ctx.rotate(seg.rotate * (kPi / 180.0f));
    }
    ctx.text_align = "left";
    ctx.text_baseline = "alphabetic";
    ctx.global_alpha = 1.0f;
    const float pen_x = seg.rotated ? 0.0f : seg.x;
    const float pen_y = seg.rotated ? 0.0f : seg.y;
    if (filled) {
        ctx.fill_style = fill_color;
        ctx.fill_gradient = fill_gradient;
        ctx.fill_text(seg.text, pen_x, pen_y);
    }
    if (stroked) {
        ctx.stroke_style = stroke_color;
        ctx.stroke_gradient = stroke_gradient;
        ctx.line_width = style.stroke_width;
        ctx.stroke_text(seg.text, pen_x, pen_y);
    }
    ctx.restore();
}

// Measure a chunk's segments, then draw them shifted by the chunk's anchor.
// Whether two styles shape text the same way: the same face and the same
// two spacings. A `<tspan>` resolves a style index of its own even when
// nothing about the font differs, and the browser still shapes across that
// seam as one string — kern pair included.
bool svg_style_shapes_alike(const SvgStyle& a, const SvgStyle& b) {
    return a.font_size == b.font_size && a.font_weight == b.font_weight &&
           a.font_family == b.font_family && a.font_style == b.font_style &&
           a.letter_spacing.px == b.letter_spacing.px &&
           a.letter_spacing.em == b.letter_spacing.em &&
           a.word_spacing.px == b.word_spacing.px && a.word_spacing.em == b.word_spacing.em;
}

// One chunk's laid-out segments: where each run of glyphs is drawn after
// `textLength` has adjusted it and `text-anchor` has shifted it, and the box
// an `objectBoundingBox` gradient is resolved against.
struct TextChunkLayout {
    std::vector<TextSegment> segments;
    BBox gradient_bbox;
};

// Measure a chunk's segments and apply the chunk's adjustments and anchor.
// This is the geometry both the painter and `getBBox()` answer from, so the
// two cannot drift apart.
std::vector<TextChunkLayout> layout_text_chunks(const TextLayoutData& layout,
                                                CanvasRenderingContext2D& ctx) {
    std::vector<TextChunkLayout> chunks;
    if (layout.glyphs.empty()) return chunks;

    std::unordered_map<int, PathSampler> samplers;
    for (size_t i = 0; i < layout.paths.size(); ++i) {
        PathSampler sampler;
        if (!layout.paths[i].d.empty() && sampler.build(layout.paths[i].d)) {
            samplers.emplace(static_cast<int>(i), std::move(sampler));
        }
    }

    // The pen does not reset between chunks: a <tspan> that names only `y`
    // keeps the x the previous run left it at.
    float carry_x = 0.0f, carry_y = 0.0f;
    size_t begin = 0;
    while (begin < layout.glyphs.size()) {
        size_t end = begin + 1;
        while (end < layout.glyphs.size()) {
            const TextGlyph& glyph = layout.glyphs[end];
            if (glyph.path != layout.glyphs[begin].path) break;
            if (glyph.transform != layout.glyphs[begin].transform) break;
            // An absolute position starts a new text chunk; text-anchor is a
            // property of the chunk, so it must not reach past this point.
            if (glyph.has_x || glyph.has_y) break;
            ++end;
        }

        const int chunk_transform = layout.glyphs[begin].transform;
        auto give_transform = [&](TextSegment& seg) {
            if (chunk_transform >= 0) {
                seg.has_transform = true;
                seg.transform = layout.transforms[static_cast<size_t>(chunk_transform)];
            }
        };

        std::vector<TextSegment> segments;
        const int chunk_path = layout.glyphs[begin].path;
        if (chunk_path >= 0) {
            auto it = samplers.find(chunk_path);
            if (it == samplers.end()) { begin = end; continue; }
            const PathSampler& sampler = it->second;
            const TextPathRef& ref = layout.paths[static_cast<size_t>(chunk_path)];

            std::vector<float> widths;
            float total = 0.0f;
            for (size_t i = begin; i < end; ++i) {
                const TextGlyph& glyph = layout.glyphs[i];
                const SvgStyle& glyph_style = layout.styles[static_cast<size_t>(glyph.style)];
                set_svg_canvas_font(ctx, glyph_style);
                const float width = svg_text_advance(ctx, glyph_style, glyph.utf8);
                widths.push_back(width);
                total += width;
            }
            float offset = ref.start_is_percent
                ? sampler.length() * (std::clamp(ref.start_offset, -100000.0f, 100000.0f) / 100.0f)
                : ref.start_offset;
            const std::string& anchor =
                layout.styles[static_cast<size_t>(layout.glyphs[begin].style)].text_anchor;
            if (anchor == "middle") offset -= total * 0.5f;
            else if (anchor == "end") offset -= total;

            float along = offset;
            for (size_t i = begin; i < end; ++i) {
                const TextGlyph& glyph = layout.glyphs[i];
                const float width = widths[i - begin];
                if (along < 0.0f) { along += width; continue; }
                float px = 0.0f, py = 0.0f, angle = 0.0f;
                if (!sampler.at(along, px, py, angle)) break;
                TextSegment seg;
                seg.style = glyph.style;
                seg.text = glyph.utf8;
                seg.x = px;
                seg.y = py;
                seg.rotated = true;
                seg.rotate = angle;
                seg.width = width;
                seg.glyphs = 1;
                seg.adjust = glyph.adjust;
                seg.owner = glyph.owner;
                give_transform(seg);
                segments.push_back(std::move(seg));
                along += width;
            }
        } else {
            float cursor_x = carry_x, cursor_y = carry_y;
            std::string open_text;
            int open_style = -1;
            int open_adjust = -1;
            int open_glyphs = 0;
            const Element* open_owner = nullptr;
            float open_x = 0.0f, open_y = 0.0f;

            auto flush = [&]() {
                if (open_text.empty()) return;
                TextSegment seg;
                seg.style = open_style;
                seg.text = open_text;
                seg.x = open_x;
                seg.y = open_y;
                seg.glyphs = open_glyphs;
                seg.adjust = open_adjust;
                seg.owner = open_owner;
                give_transform(seg);
                const SvgStyle& seg_style = layout.styles[static_cast<size_t>(seg.style)];
                set_svg_canvas_font(ctx, seg_style);
                const float width = svg_text_advance(ctx, seg_style, seg.text);
                seg.width = width;
                cursor_x = seg.x + width;
                cursor_y = seg.y;
                segments.push_back(std::move(seg));
                open_text.clear();
                open_style = -1;
                open_adjust = -1;
                open_glyphs = 0;
                open_owner = nullptr;
            };

            for (size_t i = begin; i < end; ++i) {
                const TextGlyph& glyph = layout.glyphs[i];
                const bool moves = glyph.has_x || glyph.has_y || glyph.dx != 0.0f ||
                                   glyph.dy != 0.0f || glyph.has_rotate;
                if (moves) {
                    flush();
                    if (glyph.has_x) cursor_x = glyph.x;
                    if (glyph.has_y) cursor_y = glyph.y;
                    cursor_x += glyph.dx;
                    cursor_y += glyph.dy;
                }
                if (glyph.has_rotate) {
                    // A rotated glyph turns about its own origin, so it cannot
                    // share a segment with its neighbours.
                    TextSegment seg;
                    seg.style = glyph.style;
                    seg.text = glyph.utf8;
                    seg.x = cursor_x;
                    seg.y = cursor_y;
                    seg.rotated = true;
                    seg.rotate = glyph.rotate;
                    seg.glyphs = 1;
                    seg.adjust = glyph.adjust;
                    seg.owner = glyph.owner;
                    give_transform(seg);
                    const SvgStyle& seg_style = layout.styles[static_cast<size_t>(seg.style)];
                    set_svg_canvas_font(ctx, seg_style);
                    const float width = svg_text_advance(ctx, seg_style, seg.text);
                    seg.width = width;
                    cursor_x += width;
                    segments.push_back(std::move(seg));
                    continue;
                }
                if (open_text.empty() || glyph.style != open_style ||
                    glyph.adjust != open_adjust || glyph.owner != open_owner) {
                    flush();
                    open_style = glyph.style;
                    open_adjust = glyph.adjust;
                    open_owner = glyph.owner;
                    open_x = cursor_x;
                    open_y = cursor_y;
                    // The browser shapes across this seam as one string, kern
                    // pair across it included, while each segment here is
                    // measured alone. The pair's own adjustment — the pair's
                    // width minus the two singles' — is what the seam costs,
                    // answered by the same `measure()` that gave the widths.
                    // A run a `textLength` has adjusted is shaped on its own
                    // and the seam after it gets no pair: Chromium puts the
                    // follower of a scaled `AB` run exactly at the declared
                    // total with no `A`+`C` pair in between.
                    if (!segments.empty()) {
                        const TextSegment& prev = segments.back();
                        const SvgStyle& prev_style =
                            layout.styles[static_cast<size_t>(prev.style)];
                        const SvgStyle& glyph_style =
                            layout.styles[static_cast<size_t>(glyph.style)];
                        if (!prev.rotated && prev.adjust < 0 && !prev.text.empty() &&
                            svg_style_shapes_alike(prev_style, glyph_style)) {
                            const auto prev_units = split_utf8_codepoints(prev.text);
                            if (!prev_units.empty()) {
                                set_svg_canvas_font(ctx, prev_style);
                                // The pen already carries the style's own
                                // spacing — the previous segment's advance
                                // ends after it — so the pair is measured
                                // bare: what is wanted is the kern alone.
                                ctx.letter_spacing_px = 0.0f;
                                ctx.word_spacing_px = 0.0f;
                                const std::string pair_text = prev_units.back() + glyph.utf8;
                                const float pair = ctx.measure_text(pair_text).width;
                                const float apart = ctx.measure_text(prev_units.back()).width +
                                                    ctx.measure_text(glyph.utf8).width;
                                open_x += pair - apart;
                            }
                        }
                    }
                }
                open_text += glyph.utf8;
                ++open_glyphs;
            }
            flush();

            if (segments.empty()) { begin = end; continue; }

            // SVG 2 §10.3.4: each run of glyphs under one `textLength` is
            // adjusted to the declared total. `spacing` — the default — adds
            // the difference between the declared and the natural advances to
            // the gaps between the glyphs, so the segment after the run starts
            // where the adjusted pen left off, and `spacingAndGlyphs` scales
            // the run about its start, glyphs and pen together. A run of one
            // glyph has no gap to spread over and keeps its natural advance.
            size_t run = 0;
            while (run < segments.size()) {
                const int adjust_id = segments[run].adjust;
                size_t stop = run + 1;
                while (stop < segments.size() && segments[stop].adjust == adjust_id) ++stop;
                if (adjust_id >= 0) {
                    const TextLayoutData::Adjustment& adj =
                        layout.adjustments[static_cast<size_t>(adjust_id)];
                    float natural = 0.0f;
                    int glyphs = 0;
                    for (size_t k = run; k < stop; ++k) {
                        natural += segments[k].width;
                        glyphs += segments[k].glyphs;
                    }
                    // `spacing` has no gap to spread over in a run of one
                    // glyph and leaves it natural; `spacingAndGlyphs` scales
                    // that one glyph like any longer run.
                    if (natural > 0.0f && (adj.scale || glyphs > 1)) {
                        const float run_start = segments[run].x;
                        float shift_run = adj.target - natural;
                        if (adj.scale) {
                            const float factor = adj.target / natural;
                            for (size_t k = run; k < stop; ++k) {
                                segments[k].x = run_start + (segments[k].x - run_start) * factor;
                                segments[k].width *= factor;
                                segments[k].ink_scale *= factor;
                                // The ink is scaled about the pen the segment
                                // now starts at, so that pen does not move a
                                // second time: the transform maps it to itself.
                                if (!segments[k].rotated) {
                                    const TransformMatrix2D ink =
                                        TransformMatrix2D::translation(segments[k].x, 0.0f)
                                            .multiply(TransformMatrix2D::scale(factor, 1.0f))
                                            .multiply(
                                                TransformMatrix2D::translation(-segments[k].x, 0.0f));
                                    if (segments[k].has_transform) {
                                        segments[k].transform =
                                            segments[k].transform.multiply(ink);
                                    } else {
                                        segments[k].has_transform = true;
                                        segments[k].transform = ink;
                                    }
                                }
                            }
                        } else {
                            const float per_gap =
                                (adj.target - natural) / static_cast<float>(glyphs - 1);
                            int before = 0;
                            for (size_t k = run; k < stop; ++k) {
                                segments[k].x += per_gap * static_cast<float>(before);
                                segments[k].width +=
                                    per_gap * static_cast<float>(segments[k].glyphs - 1);
                                segments[k].extra += per_gap;
                                before += segments[k].glyphs;
                            }
                            // Chromium's pen takes a gap after the last glyph
                            // of the run too: what follows the run starts one
                            // `per_gap` past the declared total.
                            shift_run += per_gap;
                        }
                        // Whatever the run gained or lost, every later
                        // segment starts where the adjusted pen left off.
                        for (size_t k = stop; k < segments.size(); ++k) {
                            segments[k].x += shift_run;
                        }
                    }
                }
                run = stop;
            }

            // text-anchor is measured over the whole chunk, which is why the
            // segments are laid out before any of them is drawn. The extent is
            // the adjusted one: a `textLength` has already said how wide the
            // run it names is.
            const float extent =
                segments.back().x + segments.back().width - segments.front().x;
            const std::string& anchor =
                layout.styles[static_cast<size_t>(layout.glyphs[begin].style)].text_anchor;
            float shift = 0.0f;
            if (anchor == "middle") shift = -extent * 0.5f;
            else if (anchor == "end") shift = -extent;
            for (auto& seg : segments) seg.x += shift;

            carry_x = segments.back().x + segments.back().width + shift;
            carry_y = cursor_y;
        }

        if (segments.empty()) { begin = end; continue; }

        // The bounding box a `objectBoundingBox` gradient is resolved against
        // is the box the chunk's glyphs occupy.
        BBox bbox;
        for (const auto& seg : segments) {
            set_svg_canvas_font(ctx, layout.styles[static_cast<size_t>(seg.style)]);
            const auto metrics = ctx.measure_text(seg.text);
            const float ascent = metrics.font_bounding_box_ascent;
            const float descent = metrics.font_bounding_box_descent;
            if (seg.rotated) {
                // A turned glyph can reach in any direction; its own advance and
                // height are the reach, on both axes.
                const float reach = ascent + descent + seg.width;
                bbox.include(seg.x - reach, seg.y - reach);
                bbox.include(seg.x + reach, seg.y + reach);
            } else {
                bbox.include(seg.x, seg.y - ascent);
                bbox.include(seg.x + seg.width, seg.y + descent);
            }
        }
        chunks.push_back(TextChunkLayout{std::move(segments), bbox});
        begin = end;
    }
    return chunks;
}

void paint_text(CanvasRenderingContext2D& ctx, const SvgDocumentContext& doc_ctx,
                const TextLayoutData& layout) {
    struct OpacityFrame {
        const Element* owner;
        float fallback;
        bool hidden;
        std::unique_ptr<SvgOpacityLayer> layer;
    };
    std::vector<OpacityFrame> frames;
    const float root_fallback = layout.styles.empty() ? 1.0f : layout.styles.front().fallback_opacity;
    const auto fallback = [&]() { return frames.empty() ? root_fallback : frames.back().fallback; };
    const auto hidden = [&]() { return !frames.empty() && frames.back().hidden; };
    const std::vector<TextChunkLayout> chunks = layout_text_chunks(layout, ctx);
    for (const TextChunkLayout& chunk : chunks) {
        for (const TextSegment& seg : chunk.segments) {
            // A tspan (and textPath) is a layer across all its runs, even when
            // x/y lists split those runs into different chunks. The parent
            // stays open while a nested span paints, and closes when leaving
            // its subtree; siblings have separate layers, as in Chromium.
            std::vector<const Element*> chain;
            for (const Element* owner = seg.owner; owner && owner != layout.root; ) {
                if (layout.element_styles.find(owner) == layout.element_styles.end()) break;
                chain.push_back(owner);
                const auto parent = owner->parent();
                owner = parent ? dynamic_cast<const Element*>(parent.get()) : nullptr;
            }
            std::reverse(chain.begin(), chain.end());
            std::size_t common = 0;
            while (common < frames.size() && common < chain.size() && frames[common].owner == chain[common]) ++common;
            while (frames.size() > common) frames.pop_back();
            for (std::size_t i = common; i < chain.size(); ++i) {
                const auto found = layout.element_styles.find(chain[i]);
                if (found == layout.element_styles.end()) continue;
                SvgStyle style = layout.styles[static_cast<std::size_t>(found->second)];
                style.fallback_opacity = fallback();
                const bool is_hidden = hidden() || style.opacity <= 0.0f || style.fallback_opacity <= 0.0f;
                std::unique_ptr<SvgOpacityLayer> layer;
                if (!is_hidden && style.opacity < 1.0f) layer = std::make_unique<SvgOpacityLayer>(ctx, style);
                frames.push_back({chain[i], style.fallback_opacity, is_hidden, std::move(layer)});
            }
            if (hidden()) continue;
            SvgStyle style = layout.styles[static_cast<std::size_t>(seg.style)];
            style.opacity = 1.0f; // the owner frame already applied this element's opacity
            style.fallback_opacity = fallback();
            paint_text_segment(ctx, doc_ctx, style, seg, chunk.gradient_bbox);
        }
    }
    while (!frames.empty()) frames.pop_back();
}

void render_element(
    CanvasRenderingContext2D& ctx,
    const SvgDocumentContext& doc_ctx,
    const std::shared_ptr<Element>& el,
    const SvgStyle& parent_style,
    float ref_w,
    float ref_h,
    int use_depth,
    std::unordered_set<std::string>& active_use_ids,
    const std::shared_ptr<Element>& viewport_override = nullptr
) {
    if (!el || stack_is_exhausted()) return;

    const std::string tag = to_lower_ascii(el->tag_name());
    if (tag == "defs" || tag == "clippath" || tag == "mask" || tag == "symbol" ||
        tag == "lineargradient" || tag == "radialgradient" ||
        tag == "title" || tag == "desc" || tag == "metadata" ||
        tag == "style" || tag == "script") {
        return;
    }

    const float ref_size = std::hypot(ref_w, ref_h) / 1.41421356f;
    // The viewport this element is painted in, which is what its percentage
    // stroke lengths resolve against (Phase 1703): `ref_w`/`ref_h` are the
    // painter's own, so a `<use>` instance is answered where a DOM walk
    // cannot be — the instance's viewport is nobody's ancestor.
    const SvgViewportBasis paint_viewport{ref_w, ref_h, ref_size};
    const SvgViewportBasis* const viewport = &paint_viewport;
    SvgStyle style = resolve_element_style(el, parent_style, ref_size, doc_ctx.font_cascade, viewport);
    if (style.display_none || style.opacity <= 0.0f || style.fallback_opacity <= 0.0f) return;

    ctx.save();
    SvgOpacityLayer opacity_layer(ctx, style);

    // Chromium ignores the transform attribute on nested SVG viewports,
    // including a referenced SVG instance, but applies it to their children.
    std::string tf_str;
    if (tag != "svg" && get_attr_ci(el, "transform", tf_str)) {
        ctx.set_transform(ctx.current_transform().multiply(parse_svg_transform(tf_str)));
    }

    // Apply clip-path="url(#id)" if present
    std::string clip_attr;
    if (get_attr_ci(el, "clip-path", clip_attr)) {
        std::string clip_id;
        std::string_view rem;
        if (parse_url_ref(clip_attr, clip_id, rem)) {
            auto cit = doc_ctx.by_id.find(clip_id);
            if (cit != doc_ctx.by_id.end() && to_lower_ascii(cit->second->tag_name()) == "clippath") {
                apply_clip_path_element(ctx, cit->second, ref_w, ref_h);
            }
        }
    }

    if (tag == "text") {
        TextCollector collector(doc_ctx, ref_w, ref_h);
        const TextLayoutData layout = collector.collect(el, style);
        paint_text(ctx, doc_ctx, layout);
        ctx.restore();
        return;
    }

    if (tag == "g" || tag == "a") {
        for (const auto& child : el->children()) {
            if (auto child_el = std::dynamic_pointer_cast<Element>(child)) {
                render_element(ctx, doc_ctx, child_el, style, ref_w, ref_h, use_depth, active_use_ids);
            }
        }
        ctx.restore();
        return;
    }

    if (tag == "svg") {
        // Nested <svg> element
        float nx = 0.0f, ny = 0.0f, nw = ref_w, nh = ref_h;
        std::string s;
        if (get_attr_ci(el, "x", s)) parse_float_value(s, nx, ref_w);
        if (get_attr_ci(el, "y", s)) parse_float_value(s, ny, ref_h);
        if (get_attr_ci(el, "width", s)) parse_float_value(s, nw, ref_w);
        if (get_attr_ci(el, "height", s)) parse_float_value(s, nh, ref_h);
        // A <use> instance replaces the referenced SVG viewport's dimensions,
        // independently per axis; absent attributes leave the target's values.
        if (viewport_override) {
            if (get_attr_ci(viewport_override, "width", s)) parse_float_value(s, nw, ref_w);
            if (get_attr_ci(viewport_override, "height", s)) parse_float_value(s, nh, ref_h);
        }
        if (nw > 0.0f && nh > 0.0f) {
            ctx.translate(nx, ny);
            float sub_ref_w = nw, sub_ref_h = nh;
            std::string vb_str, par_str;
            if (get_attr_ci(el, "viewBox", vb_str)) {
                ViewBox sub_vb = parse_viewbox(vb_str);
                if (sub_vb.valid) {
                    get_attr_ci(el, "preserveAspectRatio", par_str);
                    ctx.set_transform(ctx.current_transform().multiply(
                        compute_viewbox_matrix(sub_vb, nw, nh, par_str)));
                    sub_ref_w = sub_vb.width;
                    sub_ref_h = sub_vb.height;
                }
            }
            for (const auto& child : el->children()) {
                if (auto child_el = std::dynamic_pointer_cast<Element>(child)) {
                    render_element(ctx, doc_ctx, child_el, style, sub_ref_w, sub_ref_h, use_depth, active_use_ids);
                }
            }
        }
        ctx.restore();
        return;
    }

    if (tag == "use") {
        if (use_depth < kMaxUseDepth) {
            std::string href;
            if (get_href_attr(el, href)) {
                std::string target_id = extract_fragment_id(href);
                auto it = doc_ctx.by_id.find(target_id);
                if (!target_id.empty() && it != doc_ctx.by_id.end() &&
                    active_use_ids.find(target_id) == active_use_ids.end()) {
                    float ux = 0.0f, uy = 0.0f;
                    std::string s;
                    if (get_attr_ci(el, "x", s)) parse_float_value(s, ux, ref_w);
                    if (get_attr_ci(el, "y", s)) parse_float_value(s, uy, ref_h);
                    if (ux != 0.0f || uy != 0.0f) ctx.translate(ux, uy);

                    active_use_ids.insert(target_id);
                    const auto instance = svg_use_instance(it->second);
                    const auto& target = instance.target;
                    std::string target_tag = to_lower_ascii(target->tag_name());
                    if (target_tag == "symbol") {
                        // A symbol's own font size and paint are inherited by its
                        // instance's children. Its opacity is a group of its own.
                        SvgStyle symbol_style = style;
                        apply_svg_font_cascade(symbol_style, target, style, doc_ctx.font_cascade, viewport);
                        if (symbol_style.display_none || symbol_style.opacity <= 0.0f) {
                            active_use_ids.erase(target_id);
                            ctx.restore();
                            return;
                        }
                        SvgOpacityLayer symbol_opacity(ctx, symbol_style);
                        float uw = ref_w, uh = ref_h;
                        if (get_attr_ci(el, "width", s)) parse_float_value(s, uw, ref_w);
                        if (get_attr_ci(el, "height", s)) parse_float_value(s, uh, ref_h);
                        float sym_ref_w = uw, sym_ref_h = uh;
                        std::string vb_str, par_str;
                        if (get_attr_ci(target, "viewBox", vb_str)) {
                            ViewBox sym_vb = parse_viewbox(vb_str);
                            if (sym_vb.valid && uw > 0.0f && uh > 0.0f) {
                                get_attr_ci(target, "preserveAspectRatio", par_str);
                                ctx.set_transform(ctx.current_transform().multiply(
                                    compute_viewbox_matrix(sym_vb, uw, uh, par_str)));
                                sym_ref_w = sym_vb.width;
                                sym_ref_h = sym_vb.height;
                            }
                        }
                        for (const auto& ch : target->children()) {
                            if (auto ch_el = std::dynamic_pointer_cast<Element>(ch)) {
                                render_element(ctx, doc_ctx, ch_el, symbol_style, sym_ref_w, sym_ref_h,
                                               use_depth + 1, active_use_ids);
                            }
                        }
                    } else {
                        render_element(ctx, doc_ctx, target, style, ref_w, ref_h,
                                       use_depth + 1, active_use_ids,
                                       target_tag == "svg" ? el : nullptr);
                    }
                    active_use_ids.erase(target_id);
                }
            }
        }
        ctx.restore();
        return;
    }

    if (style.visible) {
        ctx.begin_path();
        BBox bbox;
        bool allow_fill = true;
        if (build_shape_geometry(ctx, el, ref_w, ref_h, bbox, allow_fill)) {
            paint_shape(ctx, doc_ctx, style, bbox, allow_fill);
        }
    }

    ctx.restore();
}

} // anonymous namespace

// ---------------------------------------------------------------------------
// The box an element draws: SVG 2 §8.10, answered from the painter's geometry
// ---------------------------------------------------------------------------
//
// `getBBox()` asks this. It must not be a second implementation of where a
// shape is: the paths below are `build_shape_geometry` and `build_svg_path`,
// the same two the painter fills and strokes, so a shape cannot be in one
// place for the DOM and another on the screen. Nothing here parses an
// attribute the first time.
//
// A canvas is the sink those two write their path into, and a 1x1 one holds no
// pixels worth the name; the path commands are not drawn. The box they report
// is in the element's own user space -- `build_shape_geometry` resolves each
// length against the viewport's, and no transform has been applied yet.

namespace {

// Elements that are not rendered where they stand, so a box walk contributes
// nothing from them. This is the set `render_element` returns on, minus the
// elements that *are* drawn somewhere else (`use`).
bool svg_is_unrendered_container(std::string_view tag) {
    return tag == "defs" || tag == "clippath" || tag == "mask" || tag == "symbol" ||
           tag == "lineargradient" || tag == "radialgradient" ||
           tag == "title" || tag == "desc" || tag == "metadata" ||
           tag == "style" || tag == "script";
}

// The union of two boxes. An invalid box has no say in the answer: a
// container's box is the union of the children that *draw*, and a child that
// draws nothing must not pull the box to the origin.
BBox svg_union_bbox(const BBox& a, const BBox& b) {
    if (!a.valid()) return b;
    if (!b.valid()) return a;
    BBox both;
    both.include(a.min_x, a.min_y);
    both.include(a.max_x, a.max_y);
    both.include(b.min_x, b.min_y);
    both.include(b.max_x, b.max_y);
    return both;
}

// One element's own geometry, in its own user space, and whether it drew.
//
// A shape that draws nothing still *has* a box when its geometry is merely
// degenerate: a `rect` with `width="0"` and a position answers a zero-width box
// where that position is (`[5,5,0,4]`), not an empty one, which is what a
// browser answers. `build_shape_geometry` returns false for it because there is
// nothing to paint, so the degenerate shapes are answered here.
BBox svg_own_geometry(const std::shared_ptr<Element>& el, float ref_w, float ref_h) {
    BBox box;
    CanvasRenderingContext2D sink(1, 1);
    bool allow_fill = true;
    if (build_shape_geometry(sink, el, ref_w, ref_h, box, allow_fill)) return box;

    const std::string tag = to_lower_ascii(el->tag_name());
    // Chromium 158 gives degenerate geometry its place instead of no box:
    // a `r=0` circle measures its centre (`100 50 0 0`), a one-point
    // polygon its point (`5 5 0 0`), while an empty path stays empty.
    auto attr_num = [&](std::string_view name, float def, float pct) {
        std::string text;
        float value = def;
        return (get_attr_ci(el, name, text) && parse_float_value(text, value, pct)) ? value : def;
    };
    if (tag == "circle") {
        box.include(attr_num("cx", 0.0f, ref_w), attr_num("cy", 0.0f, ref_h));
        return box;
    }
    if (tag == "ellipse") {
        box.include(attr_num("cx", 0.0f, ref_w), attr_num("cy", 0.0f, ref_h));
        return box;
    }
    if (tag == "polyline" || tag == "polygon") {
        std::string points;
        if (get_attr_ci(el, "points", points)) {
            const auto nums = parse_number_list(points);
            for (std::size_t i = 0; i + 1 < nums.size(); i += 2)
                box.include(nums[i], nums[i + 1]);
        }
        return box;
    }
    // `<image>` and `<foreignObject>` are boxes the way a `<rect>` is;
    // Chromium 158 answers their `getBBox()` from the four attributes
    // (`350 10 20 20` for an image at `(350,10)`).
    if (tag == "image" || tag == "foreignobject") {
        const float x = attr_num("x", 0.0f, ref_w);
        const float y = attr_num("y", 0.0f, ref_h);
        const float w = attr_num("width", 0.0f, ref_w);
        const float h = attr_num("height", 0.0f, ref_h);
        if (w <= 0.0f && h <= 0.0f) return box;
        box.include(x, y);
        box.include(x + std::max(0.0f, w), y + std::max(0.0f, h));
        return box;
    }
    if (tag == "rect") {
        auto attr = [&](std::string_view name, float def, float pct) {
            std::string text;
            float value = def;
            return (get_attr_ci(el, name, text) && parse_float_value(text, value, pct)) ? value : def;
        };
        const float x = attr("x", 0.0f, ref_w);
        const float y = attr("y", 0.0f, ref_h);
        const float w = attr("width", 0.0f, ref_w);
        const float h = attr("height", 0.0f, ref_h);
        // Empty only when both sides vanish: one zero side is a line of a box.
        if (w <= 0.0f && h <= 0.0f) return BBox();
        box.include(x, y);
        box.include(x + std::max(0.0f, w), y + std::max(0.0f, h));
    }
    return box;
}

// Transform the four corners of a box, as the container walk does for a child.
BBox svg_map_bbox(const BBox& box, const TransformMatrix2D& matrix) {
    if (!box.valid()) return box;
    BBox mapped;
    for (float x : {box.min_x, box.max_x}) {
        for (float y : {box.min_y, box.max_y}) {
            const Point p = matrix.map_point(x, y);
            mapped.include(p.x, p.y);
        }
    }
    return mapped;
}

// Whether `owner` is `scope` or below it. A `<tspan>`'s box is the segments
// its own text produced — and those of a deeper tspan inside it — while the
// text on either side of it belongs to the parent alone.
bool svg_owner_within(const Element* owner, const std::shared_ptr<Element>& scope) {
    for (const Element* node = owner; node;) {
        if (node == scope.get()) return true;
        auto parent = std::dynamic_pointer_cast<Element>(node->parent());
        node = parent.get();
    }
    return false;
}

// The style a referenced subtree inherits from its use instance, or the
// ordinary style chain when the element is in the document itself. The
// cascade's lifetime is local; resolved custom properties are shared in the
// returned style, and spacing is already absolute.
SvgStyle svg_bbox_element_style(const std::shared_ptr<Element>& el, float ref_w, float ref_h,
                                const SvgStyle* inherited) {
    std::vector<std::shared_ptr<Element>> chain;
    for (std::shared_ptr<Node> node = el; node;) {
        auto ancestor = std::dynamic_pointer_cast<Element>(node);
        if (!ancestor) break;
        chain.push_back(ancestor);
        if (to_lower_ascii(ancestor->tag_name()) == "svg") break;
        node = ancestor->parent();
    }
    if (chain.empty()) return {};
    std::reverse(chain.begin(), chain.end());
    SvgFontCascade cascade(chain.front(), ref_w, ref_h);
    const float ref_size = std::hypot(ref_w, ref_h) / 1.41421356f;
    SvgStyle style = inherited ? *inherited : SvgStyle{};
    if (inherited) return resolve_element_style(el, style, ref_size, &cascade);
    for (const auto& ancestor : chain) style = resolve_element_style(ancestor, style, ref_size, &cascade);
    return style;
}

// The box a `<text>` or `<tspan>` draws: the union of its laid-out glyph
// segments' boxes, exactly where the painter puts them — the font's rounded
// ascent and descent above and below each baseline, and the segment's
// `textLength`-adjusted advance across. `getBoundingClientRect` follows the
// same geometry, so both answers come from the one layout. The layout is
// always collected from the root `<text>`, because that is where the pen
// starts: a tspan's own box is its share of that one run.
BBox svg_text_box(const std::shared_ptr<Element>& el, float ref_w, float ref_h,
                  const SvgStyle* inherited = nullptr) {
    std::shared_ptr<Element> root = el;
    while (root && to_lower_ascii(root->tag_name()) != "text") {
        auto parent = std::dynamic_pointer_cast<Element>(root->parent());
        if (!parent) break;
        root = parent;
    }
    if (!root) return BBox();

    // The style chain the painter resolves for the root: the nearest `<svg>`
    // down to it, each resolving against its parent. A tspan's own style is
    // resolved again inside the collector's walk, as the painter does.
    std::vector<std::shared_ptr<Element>> chain;
    for (std::shared_ptr<Node> node = root; node;) {
        auto ancestor = std::dynamic_pointer_cast<Element>(node);
        if (!ancestor) break;
        chain.push_back(ancestor);
        if (to_lower_ascii(ancestor->tag_name()) == "svg") break;
        node = ancestor->parent();
    }
    std::reverse(chain.begin(), chain.end());
    const float ref_size = std::hypot(ref_w, ref_h) / 1.41421356f;
    SvgDocumentContext doc_ctx;
    std::optional<SvgFontCascade> cascade;
    if (!chain.empty()) {
        doc_ctx.viewport_w = ref_w;
        doc_ctx.viewport_h = ref_h;
        cascade.emplace(chain.front(), ref_w, ref_h);
        doc_ctx.font_cascade = &*cascade;
        doc_ctx.index_tree(chain.front());
    }
    SvgStyle style = inherited ? *inherited : SvgStyle{};
    if (inherited) style = resolve_element_style(root, style, ref_size, doc_ctx.font_cascade);
    else for (const auto& ancestor : chain) {
        style = resolve_element_style(ancestor, style, ref_size, doc_ctx.font_cascade);
    }

    // The same document context supplies `<textPath>` references and the
    // cascade used by the painter, so a box and its ink cannot drift apart.
    TextCollector collector(doc_ctx, ref_w, ref_h);
    const TextLayoutData layout = collector.collect(root, style);
    CanvasRenderingContext2D sink(1, 1);
    const std::vector<TextChunkLayout> chunks = layout_text_chunks(layout, sink);

    BBox box;
    for (const TextChunkLayout& chunk : chunks) {
        for (const TextSegment& seg : chunk.segments) {
            if (seg.text.empty()) continue;
            if (!svg_owner_within(seg.owner, el)) continue;
            set_svg_canvas_font(sink, layout.styles[static_cast<size_t>(seg.style)]);
            const auto metrics = sink.measure_text(seg.text);
            const float ascent = std::round(metrics.font_bounding_box_ascent);
            const float descent = std::round(metrics.font_bounding_box_descent);
            if (seg.rotated && std::abs(seg.rotate) > 1e-5f) {
                // A turned glyph can reach in any direction; its own advance
                // and height are the reach, on both axes. A horizontal path
                // also marks each glyph rotated, but at zero degrees it has
                // exactly the ordinary glyph box; counting its spacing on both
                // sides would widen it a second time.
                const float reach = ascent + descent + seg.width;
                box.include(seg.x - reach, seg.y - reach);
                box.include(seg.x + reach, seg.y + reach);
            } else {
                // The box reaches as far as the ink when the ink reaches
                // further than the advance — a glyph whose ink runs past its
                // own advance, and a `textLength` run whose declared total
                // lands before its ink does — and no further left than the
                // ink starts. Chromium 158 answers this way: a single `A`
                // whose ink ends at 28 measures 28 where its advance is
                // 27.375, and an `E` whose ink stops short measures its
                // advance.
                const float ink_right = (metrics.actual_bounding_box_right +
                                         seg.extra * (seg.glyphs - 1)) *
                                        seg.ink_scale;
                const float right = seg.x + std::max(seg.width, ink_right);
                const float ink_left = -metrics.actual_bounding_box_left * seg.ink_scale;
                const float left = seg.x + std::min(0.0f, ink_left);
                box.include(left, seg.y - ascent);
                box.include(right, seg.y + descent);
            }
        }
    }
    return box;
}

// The box of `el` and everything it draws below it, with every descendant's
// `transform` applied and `el`'s own excluded.
BBox svg_bbox_walk(const std::shared_ptr<Element>& el, float ref_w, float ref_h, int depth,
                   std::unordered_set<const Element*>& active, bool referenced_symbol = false,
                   bool in_symbol_instance = false, bool in_svg_container = false,
                   const SvgStyle* inherited_style = nullptr) {
    if (!el || depth > 64) return BBox();
    const std::string tag = to_lower_ascii(el->tag_name());
    std::optional<SvgStyle> scoped_style;
    if (tag == "use" || (inherited_style && tag != "text" && tag != "tspan"))
        scoped_style = svg_bbox_element_style(el, ref_w, ref_h, inherited_style);
    // `display: none` empties the element and everything below it, except
    // on a `<g>`, whose own display never counts in `getBBox()` (the rule
    // measured above applies to ancestors; this is the element itself and
    // a child on the way down).
    {
        SvgStyle own = resolve_element_style(el, SvgStyle{}, 300.0f);
        if (own.display_none && tag != "g") return BBox();
    }
    // The containers nothing draws from give no box as a *descendant* -- a
    // `<g>`'s `getBBox()` leaves out what stands in a `<defs>` inside it.
    // Asked directly they answer their content, which is what Chromium 158
    // does: `<defs>` with a `3x4` rect in it measures `0 0 3 4`.
    if (depth > 0 && svg_is_unrendered_container(tag) &&
        !(referenced_symbol && tag == "symbol")) return BBox();

    // A descendant SVG maps its children into the containing coordinate
    // space. A directly queried SVG reports its own child-space box instead;
    // a referenced SVG is mapped separately by its <use> caller.
    const bool nested_svg = tag == "svg" && depth > 0 && !referenced_symbol;
    float child_w = ref_w, child_h = ref_h, nested_x = 0, nested_y = 0;
    TransformMatrix2D viewport_matrix = TransformMatrix2D::identity();
    if (nested_svg) {
        std::string value;
        float w = ref_w, h = ref_h;
        if (get_attr_ci(el, "x", value)) parse_float_value(value, nested_x, ref_w);
        if (get_attr_ci(el, "y", value)) parse_float_value(value, nested_y, ref_h);
        if (get_attr_ci(el, "width", value)) parse_float_value(value, w, ref_w);
        if (get_attr_ci(el, "height", value)) parse_float_value(value, h, ref_h);
        child_w = std::max(0.0f, w); child_h = std::max(0.0f, h);
        ViewBox vb;
        if (get_attr_ci(el, "viewBox", value)) vb = parse_viewbox(value);
        if (vb.valid) {
            child_w = vb.width; child_h = vb.height;
            if (w > 0 && h > 0) {
                std::string par;
                get_attr_ci(el, "preserveAspectRatio", par);
                viewport_matrix = compute_viewbox_matrix(vb, w, h, par);
            }
        }
    }
    BBox box;
    if (tag == "text" || tag == "tspan") {
        box = svg_text_box(el, ref_w, ref_h, inherited_style);
    } else {
        box = svg_own_geometry(el, ref_w, ref_h);
    }
    // A zero-sided rectangle has a box when queried directly, but it does
    // not contribute geometry to an instanced symbol's container box.
    if ((in_symbol_instance || in_svg_container) && tag == "rect" && box.valid() &&
        (box.width() <= 0.0f || box.height() <= 0.0f)) box = BBox();
    if (tag == "use") {
        std::string href;
        auto document = el->owner_document();
        if (!document || !get_href_attr(el, href)) return box;
        const std::string id = extract_fragment_id(href);
        auto target = id.empty() ? nullptr : document->get_element_by_id(id);
        if (!target) return box;
        const std::string target_tag = to_lower_ascii(target->tag_name());
        if (!active.insert(target.get()).second) return box;
        std::string value;
        BBox target_box;
        if (target_tag == "symbol" || target_tag == "svg") {
            // Percentages inside a valid viewBox resolve in that box, then
            // its matrix maps into the use viewport's coordinate space.
            float w = ref_w, h = ref_h;
            // <use> dimensions override an SVG target's own viewport dimensions.
            if (target_tag == "svg") {
                if (get_attr_ci(target, "width", value)) parse_float_value(value, w, ref_w);
                if (get_attr_ci(target, "height", value)) parse_float_value(value, h, ref_h);
            }
            if (get_attr_ci(el, "width", value)) parse_float_value(value, w, ref_w);
            if (get_attr_ci(el, "height", value)) parse_float_value(value, h, ref_h);
            float inner_w = std::max(0.0f, w), inner_h = std::max(0.0f, h);
            ViewBox vb;
            if (get_attr_ci(target, "viewBox", value)) vb = parse_viewbox(value);
            const bool maps_viewbox = vb.valid && w > 0 && h > 0;
            if (vb.valid) { inner_w = vb.width; inner_h = vb.height; }
            target_box = svg_bbox_walk(target, inner_w, inner_h, depth + 1, active, true, true, false,
                                       scoped_style ? &*scoped_style : nullptr);
            const bool zero_source = target_box.valid() && target_box.min_x == 0 && target_box.min_y == 0 &&
                                     target_box.max_x == 0 && target_box.max_y == 0;
            if (maps_viewbox) {
                std::string par;
                get_attr_ci(target, "preserveAspectRatio", par);
                target_box = svg_map_bbox(target_box, compute_viewbox_matrix(vb, w, h, par));
            }
            // An all-zero point is treated as an empty symbol box by Chromium
            // before the use translation; non-origin points remain geometry.
            if (zero_source && target_box.valid() && target_box.min_x == 0 && target_box.min_y == 0 &&
                target_box.max_x == 0 && target_box.max_y == 0) target_box = BBox();
            if (target_tag == "svg" && target_box.valid()) {
                float x = 0, y = 0;
                if (get_attr_ci(target, "x", value)) parse_float_value(value, x, ref_w);
                if (get_attr_ci(target, "y", value)) parse_float_value(value, y, ref_h);
                target_box.min_x += x; target_box.max_x += x;
                target_box.min_y += y; target_box.max_y += y;
            }
        } else {
            target_box = svg_bbox_walk(target, ref_w, ref_h, depth + 1, active, false, in_symbol_instance, false,
                                       scoped_style ? &*scoped_style : nullptr);
            if (get_attr_ci(target, "transform", value))
                target_box = svg_map_bbox(target_box, parse_svg_transform(value));
        }
        active.erase(target.get());
        float x = 0, y = 0;
        if (get_attr_ci(el, "x", value)) parse_float_value(value, x, ref_w);
        if (get_attr_ci(el, "y", value)) parse_float_value(value, y, ref_h);
        if (target_box.valid()) {
            target_box.min_x += x; target_box.max_x += x;
            target_box.min_y += y; target_box.max_y += y;
        }
        return target_box;
    }
    // A text element's box is its own laid-out glyphs. A `<tspan>` below it
    // is already part of that layout, and walking into it would answer the
    // tspan's box on its own — with no pen before it — and union a phantom
    // at the origin into the parent's box.
    if (tag == "text" || tag == "tspan") return box;
    for (const auto& child : el->children()) {
        auto child_el = std::dynamic_pointer_cast<Element>(child);
        if (!child_el) continue;
        BBox child_box = svg_bbox_walk(child_el, child_w, child_h, depth + 1, active, false,
                                       in_symbol_instance, in_svg_container || tag == "svg",
                                       scoped_style ? &*scoped_style : inherited_style);
        if (!child_box.valid()) continue;
        std::string transform_text;
        // Chromium ignores a nested SVG viewport's transform, while its
        // descendants and other graphics elements keep theirs.
        if (to_lower_ascii(child_el->tag_name()) != "svg" &&
            get_attr_ci(child_el, "transform", transform_text)) {
            const TransformMatrix2D matrix = parse_svg_transform(transform_text);
            const TransformMatrix2D identity = TransformMatrix2D::identity();
            if (!(matrix == identity)) {
                child_box = svg_map_bbox(child_box, matrix);
            }
        }
        box = svg_union_bbox(box, child_box);
    }
    if (nested_svg && box.valid()) {
        box = svg_map_bbox(box, viewport_matrix);
        box.min_x += nested_x; box.max_x += nested_x;
        box.min_y += nested_y; box.max_y += nested_y;
    }
    return box;
}

// The coordinate system a `<svg>`'s children draw in, which is what their
// percentages resolve against. A viewBox replaces it: `<svg width="200"
// viewBox="0 0 20 10">` is 20 user units wide inside, so `width="50%"` on a
// child is 10 and not 100. This is the same rule `SvgRenderer::render` applies
// when it hands `doc_ctx.viewport_w`/`_h` to the children it paints, and
// Chromium answers it the same way.
void svg_viewport_of(const std::shared_ptr<Element>& svg, float& width, float& height) {
    // Resolve percentage widths and heights against each enclosing viewport,
    // not the 300x150 fallback at every level.
    std::vector<std::shared_ptr<Element>> ancestors;
    for (std::shared_ptr<Node> node = svg; node; node = node->parent()) {
        auto el = std::dynamic_pointer_cast<Element>(node);
        if (el && to_lower_ascii(el->tag_name()) == "svg") ancestors.push_back(el);
    }
    width = 300.0f;
    height = 150.0f;
    for (auto it = ancestors.rbegin(); it != ancestors.rend(); ++it) {
        std::string attr;
        ViewBox view_box;
        if (get_attr_ci(*it, "viewBox", attr)) view_box = parse_viewbox(attr);
        if (view_box.valid) {
            width = view_box.width;
            height = view_box.height;
        } else {
            float w = width, h = height;
            if (get_attr_ci(*it, "width", attr)) parse_float_value(attr, w, width);
            if (get_attr_ci(*it, "height", attr)) parse_float_value(attr, h, height);
            width = std::max(0.0f, w);
            height = std::max(0.0f, h);
        }
    }
}

// The transform an `<svg>` element's viewport contributes: its content's user
// space into its parent's. The view box maps content to the viewport's size,
// `x` and `y` place that viewport in the parent, and the element's own
// `transform` applies outside both. `width` and `height` default to the whole
// of the parent viewport ("100%" as SVG has it) and a percentage resolves
// against it too; the outermost `<svg>` has no parent and is handed the
// 300x150 fallback, as everywhere else here.
/// The view box mapping alone: content space to viewport-local, before the
/// viewport's own `x`, `y` and `transform` are applied. The empty-viewport
/// question `getBoundingClientRect` asks needs it on its own: the content
/// point sitting at the viewport's origin is this matrix's inverse at (0, 0).
TransformMatrix2D svg_viewbox_matrix(const std::shared_ptr<Element>& svg,
                                     float basis_w, float basis_h) {
    std::string attr;
    float w = basis_w;
    float h = basis_h;
    if (get_attr_ci(svg, "width", attr)) parse_float_value(attr, w, basis_w);
    if (get_attr_ci(svg, "height", attr)) parse_float_value(attr, h, basis_h);
    TransformMatrix2D matrix = TransformMatrix2D::identity();
    ViewBox view_box;
    if (get_attr_ci(svg, "viewBox", attr)) view_box = parse_viewbox(attr);
    if (view_box.valid && w > 0.0f && h > 0.0f) {
        std::string par;
        get_attr_ci(svg, "preserveAspectRatio", par);
        matrix = compute_viewbox_matrix(view_box, w, h, par);
    }
    return matrix;
}

TransformMatrix2D svg_viewport_transform(const std::shared_ptr<Element>& svg,
                                         float basis_w, float basis_h) {
    std::string attr;
    TransformMatrix2D matrix = svg_viewbox_matrix(svg, basis_w, basis_h);
    float x = 0.0f;
    float y = 0.0f;
    if (get_attr_ci(svg, "x", attr)) parse_float_value(attr, x, basis_w);
    if (get_attr_ci(svg, "y", attr)) parse_float_value(attr, y, basis_h);
    if (x != 0.0f || y != 0.0f) matrix = TransformMatrix2D::translation(x, y).multiply(matrix);
    if (get_attr_ci(svg, "transform", attr)) matrix = parse_svg_transform(attr).multiply(matrix);
    return matrix;
}

}  // namespace

// SVG 2 §5.13.4: `getCTM()` is the matrix from an element's own user space to
// the viewport coordinate system of its nearest `<svg>` ancestor, and §8.2
// makes a nested `<svg>` a viewport between the two: the composition stops at
// the nearest one, with the element's own `transform` included — §5.13.4's
// prose reads as though it were excluded, and Chromium includes it (`g` with
// `transform="translate(5,5) scale(2)"` answers `[20,0,0,20,50,50]` and not
// the root's `[10,0,0,10,0,0]`), so the browser is the reference this engine
// measures against. `getScreenCTM()` folds every viewport on the way out in
// instead of stopping. Either way it is the composition the painter performs,
// so the two cannot drift.
SvgCtm svg_element_ctm(const std::shared_ptr<Element>& element) {
    SvgCtm answer;
    if (!element) return answer;

    // The chain from the outermost `<svg>` down to the element itself. Every
    // element between them is walked, whatever its tag: a `rect` may carry its
    // own `transform` just as a `g` may, and only an element that has none
    // contributes the identity. Anything outside the outermost `<svg>` is not
    // in this coordinate system and is not walked.
    std::vector<std::shared_ptr<Element>> chain;
    std::shared_ptr<Element> root;
    for (std::shared_ptr<Node> node = element; node; node = node->parent()) {
        auto el = std::dynamic_pointer_cast<Element>(node);
        if (!el) break;
        chain.push_back(el);
        if (to_lower_ascii(el->tag_name()) == "svg") root = el;
    }
    // An element in no `<svg>`, or in an `<svg>` that is not on the page, has
    // no viewport to be measured against. Chromium answers the identity matrix
    // for both rather than `null` -- a detached `rect` and a `g` inside a
    // detached `svg` both answer [1,0,0,1,0,0] -- so the identity is what an
    // unanchored element reports.
    if (!root || !root->is_connected()) return answer;
    std::reverse(chain.begin(), chain.end());

    // The root's width and height as the struct reports them: its own
    // attributes, with the 300x150 fallback it takes everywhere else.
    float vw = 300.0f;
    float vh = 150.0f;
    {
        std::string attr;
        if (get_attr_ci(root, "width", attr)) parse_float_value(attr, vw, vw);
        if (get_attr_ci(root, "height", attr)) parse_float_value(attr, vh, vh);
    }

    // What each element from the root down contributes to the composition. An
    // `<svg>` contributes its viewport transform (view box, then `x` and `y`,
    // then its own `transform`); anything else contributes its `transform` and
    // nothing when it has none. The elements above the root -- the `html` and
    // `body` a walk through the parents passes -- are outside this coordinate
    // system and are not walked, as the chain's comment says.
    const std::size_t n = chain.size();
    std::size_t root_idx = 0;
    while (root_idx < n && to_lower_ascii(chain[root_idx]->tag_name()) != "svg") ++root_idx;
    auto step_of = [&](std::size_t i) {
        const std::shared_ptr<Element>& el = chain[i];
        if (to_lower_ascii(el->tag_name()) == "svg") {
            // A percentage on this viewport's size resolves against its
            // parent's content viewport; the outermost has none and takes the
            // fallback the helper starts from.
            float basis_w = 300.0f;
            float basis_h = 150.0f;
            for (std::size_t j = i; j-- > 0;) {
                if (to_lower_ascii(chain[j]->tag_name()) == "svg") {
                    svg_viewport_of(chain[j], basis_w, basis_h);
                    break;
                }
            }
            return svg_viewport_transform(el, basis_w, basis_h);
        }
        std::string tf;
        if (get_attr_ci(el, "transform", tf)) return parse_svg_transform(tf);
        return TransformMatrix2D::identity();
    };

    // `getCTM()` stops at the nearest viewport (§8.2): the closest `<svg>` at
    // or above the element -- the element itself when it is an `<svg>` with no
    // ancestor `<svg>`, the nearest ancestor otherwise. A `<rect>` in a nested
    // `<svg>` is measured against the inner viewport, the inner `<svg>` itself
    // against its parent's. `getScreenCTM()` wants every viewport on the way
    // out instead, so both products are walked at once below.
    std::size_t v_start = n - 1;
    for (std::size_t i = n - 1; i-- > 0;) {
        if (to_lower_ascii(chain[i]->tag_name()) == "svg") {
            v_start = i;
            break;
        }
    }

    TransformMatrix2D full = step_of(root_idx);
    TransformMatrix2D ctm = (v_start == root_idx) ? full : TransformMatrix2D::identity();
    for (std::size_t i = root_idx + 1; i < n; ++i) {
        const TransformMatrix2D step = step_of(i);
        full = full.multiply(step);
        if (i >= v_start) ctm = ctm.multiply(step);
    }

    answer.a = ctm.a; answer.b = ctm.b; answer.c = ctm.c;
    answer.d = ctm.d; answer.e = ctm.e; answer.f = ctm.f;
    answer.full_a = full.a; answer.full_b = full.b; answer.full_c = full.c;
    answer.full_d = full.d; answer.full_e = full.e; answer.full_f = full.f;
    answer.valid = true;
    answer.viewport_width = vw;
    answer.viewport_height = vh;
    answer.viewport_root = root;
    return answer;
}

SvgUserBBox svg_element_bbox(const std::shared_ptr<Element>& element) {
    SvgUserBBox answer;
    if (!element) return answer;

    // The lengths inside a box resolve against the viewport the element is
    // drawn in, exactly as the painter resolves them: the nearest `<svg>`
    // ancestor's. A percentage on a `<rect>` is a share of that, not of the
    // rectangle.
    float ref_w = 300.0f, ref_h = 150.0f;
    for (std::shared_ptr<Node> node = element; node; node = node->parent()) {
        auto el = std::dynamic_pointer_cast<Element>(node);
        if (el && to_lower_ascii(el->tag_name()) == "svg") {
            svg_viewport_of(el, ref_w, ref_h);
            break;
        }
    }

    // Chromium 158 empties `getBBox()` for `display: none` above the
    // element too -- a hidden `<svg>` or a hidden page around it -- but a
    // `<g>`'s own display never counts: a rect inside a hidden `<g>` still
    // measures, and so does the `<g>`. Measured on the landing session's
    // trial page (rect in `<g display="none">` answers `10 20 30 40`,
    // rect in a hidden `<svg>` answers `0 0 0 0`).
    for (std::shared_ptr<Node> node = element->parent(); node;) {
        auto el = std::dynamic_pointer_cast<Element>(node);
        if (!el) break;
        if (to_lower_ascii(el->tag_name()) != "g") {
            SvgStyle own = resolve_element_style(el, SvgStyle{}, 300.0f);
            if (own.display_none) return answer;
        }
        node = el->parent();
    }

    std::unordered_set<const Element*> active{element.get()};
    const BBox box = svg_bbox_walk(element, ref_w, ref_h, 0, active);
    if (!box.valid()) return answer;
    answer.x = box.min_x;
    answer.y = box.min_y;
    answer.width = box.width();
    answer.height = box.height();
    answer.valid = true;
    return answer;
}

bool svg_element_screen_bbox(const std::shared_ptr<Element>& element, SvgScreenBBox& out) {
    if (!element) return false;

    // The outermost `<svg>` is layout: `getBoundingClientRect` answers its
    // box on the page, not the union of what it draws. Only a viewport
    // nested inside the page has the drawn box.
    if (to_lower_ascii(element->tag_name()) == "svg") {
        bool nested = false;
        for (std::shared_ptr<Node> node = element->parent(); node; node = node->parent()) {
            auto parent = std::dynamic_pointer_cast<Element>(node);
            if (parent && to_lower_ascii(parent->tag_name()) == "svg") { nested = true; break; }
        }
        if (!nested) return false;
    }

    // What is not rendered has no box. Chromium 158 answers `0 0 0 0` for a
    // rect with `display: none` in its style or its `display` attribute, for
    // one under a hidden `<g>`, and for what stands in the containers nothing
    // draws from — `<defs>`, `<symbol>`, `<clipPath>`, `<mask>`, `<pattern>`,
    // `<marker>` — while `visibility: hidden` keeps its box. `title`, `desc`
    // and the gradients answer `0 0 0 0` too: they are never drawn, so they
    // are not an empty box at the viewport's origin either. The chain here
    // reads what the painter reads: the presentation attribute and the
    // inline style, walking out of the `<svg>` to the document so a hidden
    // ancestor above it counts too.
    for (std::shared_ptr<Node> node = element; node;) {
        auto el = std::dynamic_pointer_cast<Element>(node);
        if (!el) break;
        const std::string tag = to_lower_ascii(el->tag_name());
        if (svg_is_unrendered_container(tag) || tag == "pattern" ||
            tag == "marker" || tag == "stop" || tag == "filter")
            return false;
        SvgStyle own = resolve_element_style(el, SvgStyle{}, 300.0f);
        if (own.display_none) return false;
        node = el->parent();
    }

    const SvgCtm ctm = svg_element_ctm(element);
    if (!ctm.valid || !ctm.viewport_root) return false;

    // Where the root's box sits on the page, as the getScreenCTM binding
    // adds it. Scroll comes off in the getBoundingClientRect binding, not
    // here.
    float origin_x = 0.0f;
    float origin_y = 0.0f;
    const auto& root = ctm.viewport_root;
    if (root->is_connected() && root->has_layout_box()) {
        const Rect root_box = root->bounding_box();
        origin_x = root_box.x;
        origin_y = root_box.y;
    }
    auto map = [&](float px, float py, float& sx, float& sy) {
        sx = ctm.full_a * px + ctm.full_c * py + ctm.full_e + origin_x;
        sy = ctm.full_b * px + ctm.full_d * py + ctm.full_f + origin_y;
    };

    if (to_lower_ascii(element->tag_name()) == "svg") {
        // What an `<svg>` draws is its children's boxes: the union of them,
        // each measured through its own chain — Chromium answers a nested
        // `<svg>` by the content inside it (one at `x=30 y=40` around a
        // `rect` at `(1,2,10,10)`, the outer at `(10,20)`, measures
        // `41 62 10 10` and not the viewport's box).
        float min_x = 0.0f, min_y = 0.0f, max_x = 0.0f, max_y = 0.0f;
        bool any = false;
        for (const auto& child : element->children()) {
            auto child_element = std::dynamic_pointer_cast<Element>(child);
            if (!child_element) continue;
            SvgScreenBBox child_box;
            if (!svg_element_screen_bbox(child_element, child_box)) continue;
            if (!any) {
                min_x = child_box.x;
                min_y = child_box.y;
                max_x = child_box.x + child_box.width;
                max_y = child_box.y + child_box.height;
                any = true;
            } else {
                min_x = std::min(min_x, child_box.x);
                min_y = std::min(min_y, child_box.y);
                max_x = std::max(max_x, child_box.x + child_box.width);
                max_y = std::max(max_y, child_box.y + child_box.height);
            }
        }
        if (any) {
            out.x = min_x;
            out.y = min_y;
            out.width = max_x - min_x;
            out.height = max_y - min_y;
            return true;
        }
        // Nothing drawn: the viewport's origin with no size — the content
        // point sitting at it, mapped out. The view box mapping takes the
        // content's top left to the viewport's local origin, so its inverse
        // at `(0, 0)` is the content point the viewport's top left shows.
        float basis_w = 300.0f;
        float basis_h = 150.0f;
        for (std::shared_ptr<Node> node = element->parent(); node; node = node->parent()) {
            auto parent = std::dynamic_pointer_cast<Element>(node);
            if (parent && to_lower_ascii(parent->tag_name()) == "svg") {
                svg_viewport_of(parent, basis_w, basis_h);
                break;
            }
        }
        const TransformMatrix2D vb = svg_viewbox_matrix(element, basis_w, basis_h);
        const float det = vb.a * vb.d - vb.b * vb.c;
        float content_x = 0.0f;
        float content_y = 0.0f;
        if (det != 0.0f) {
            content_x = (vb.c * vb.f - vb.d * vb.e) / det;
            content_y = (vb.b * vb.e - vb.a * vb.f) / det;
        }
        float sx = 0.0f, sy = 0.0f;
        map(content_x, content_y, sx, sy);
        out.x = sx;
        out.y = sy;
        out.width = 0.0f;
        out.height = 0.0f;
        return true;
    }

    // The element's own geometry — its own `transform` left off, the way
    // `getBBox` measures it — mapped through the full chain, which puts that
    // transform back on: what is drawn, in page coordinates.
    const SvgUserBBox box = svg_element_bbox(element);
    if (!box.valid) {
        // Rendered with nothing to draw: the viewport's origin with no
        // size, mapped out — Chromium 158 answers an empty `<g>` at the
        // `<svg>`'s place on the page (`10 20 0 0` for a root at
        // `(10,20)`), not at the document's corner.
        float sx = 0.0f, sy = 0.0f;
        map(0.0f, 0.0f, sx, sy);
        out.x = sx;
        out.y = sy;
        out.width = 0.0f;
        out.height = 0.0f;
        return true;
    }
    const float x0 = box.x;
    const float y0 = box.y;
    const float x1 = box.x + box.width;
    const float y1 = box.y + box.height;
    float ax = 0.0f, ay = 0.0f, bx = 0.0f, by = 0.0f;
    float cx = 0.0f, cy = 0.0f, dx = 0.0f, dy = 0.0f;
    map(x0, y0, ax, ay);
    map(x1, y1, bx, by);
    map(x1, y0, cx, cy);
    map(x0, y1, dx, dy);
    out.x = std::min(std::min(ax, bx), std::min(cx, dx));
    out.y = std::min(std::min(ay, by), std::min(cy, dy));
    out.width = std::max(std::max(ax, bx), std::max(cx, dx)) - out.x;
    out.height = std::max(std::max(ay, by), std::max(cy, dy)) - out.y;
    return true;
}

std::shared_ptr<ImageData> SvgRenderer::render(
    const std::shared_ptr<Element>& svg_element,
    float target_width,
    float target_height
) {
    if (!svg_element) return nullptr;

    float w = target_width;
    float h = target_height;
    std::string attr;

    if (w <= 0.0f && get_attr_ci(svg_element, "width", attr)) {
        float parsed = 0.0f;
        if (parse_float_value(attr, parsed, 300.0f)) w = parsed;
    }
    if (h <= 0.0f && get_attr_ci(svg_element, "height", attr)) {
        float parsed = 0.0f;
        if (parse_float_value(attr, parsed, 150.0f)) h = parsed;
    }

    ViewBox vb;
    if (get_attr_ci(svg_element, "viewBox", attr)) {
        vb = parse_viewbox(attr);
        if (w <= 0.0f && vb.valid) w = vb.width;
        if (h <= 0.0f && vb.valid) h = vb.height;
    }

    // Written so that a NaN also takes the default.
    if (!(w > 0.0f)) w = 300.0f;
    if (!(h > 0.0f)) h = 150.0f;

    // An <svg> that is too large to draw into a bitmap, or that comes when
    // the page's other bitmaps have used up the budget, keeps its box and
    // stays blank (RasterBudget.hpp).
    if (w > static_cast<float>(RasterBudget::kMaxSide) ||
        h > static_cast<float>(RasterBudget::kMaxSide)) {
        return nullptr;
    }
    const int img_w = std::max(1, static_cast<int>(std::round(w)));
    const int img_h = std::max(1, static_cast<int>(std::round(h)));

    CanvasRenderingContext2D ctx(img_w, img_h);
    if (!ctx.has_backing_store()) return nullptr;

    SvgDocumentContext doc_ctx;
    doc_ctx.viewport_w = vb.valid ? vb.width : w;
    doc_ctx.viewport_h = vb.valid ? vb.height : h;
    // No element child means nothing can paint text, and the root's own
    // display/opacity are still resolved by the SVG-only path below.
    std::optional<SvgFontCascade> font_cascade;
    if (std::any_of(svg_element->children().begin(), svg_element->children().end(),
                    [](const auto& child) { return child->is_element(); })) {
        font_cascade.emplace(svg_element, doc_ctx.viewport_w, doc_ctx.viewport_h);
        doc_ctx.font_cascade = &*font_cascade;
    }
    doc_ctx.index_tree(svg_element);

    std::string par_str;
    get_attr_ci(svg_element, "preserveAspectRatio", par_str);
    if (vb.valid) {
        ctx.set_transform(compute_viewbox_matrix(vb, w, h, par_str));
    }

    // Root <svg> can itself specify presentation attributes (fill, stroke, color, opacity, style)
    SvgStyle default_style;
    const float root_ref_size = std::hypot(doc_ctx.viewport_w, doc_ctx.viewport_h) / 1.41421356f;
    SvgStyle root_style = resolve_element_style(svg_element, default_style, root_ref_size, doc_ctx.font_cascade);
    if (root_style.display_none || root_style.opacity <= 0.0f) {
        return ctx.image_data();
    }
    SvgOpacityLayer root_opacity(ctx, root_style);

    std::unordered_set<std::string> active_use_ids;
    for (const auto& child : svg_element->children()) {
        if (auto child_el = std::dynamic_pointer_cast<Element>(child)) {
            render_element(ctx, doc_ctx, child_el, root_style,
                           doc_ctx.viewport_w, doc_ctx.viewport_h, 0, active_use_ids);
        }
    }

    return ctx.image_data();
}

} // namespace litebird

