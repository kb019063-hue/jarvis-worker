// A typed evaluator and canonical serializer for CSS math functions
// (calc(), min(), max(), clamp(), abs(), sign(), sibling-index() and
// sibling-count()), CSS Values and Units Level 4 and 5.
//
// The rest of the engine decides what to *do* with a calc(); this header
// only parses one, evaluates it (given the few facts a calculation may need
// that no property grammar carries — the font size, the query container's
// inline size, and where an element sits among its siblings) and writes one
// back the way the specification says it serializes.
//
// Every entry point is total: a calc that cannot be parsed or resolved is
// reported as a failure, and callers keep the text as it was written.

#pragma once

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace litebird {

// What a calculation may not know by itself. `query_inline_px`, `sibling_index`
// and `sibling_count` of 0/-1 mean "not available"; container units and the
// sibling functions cannot be resolved without them.
struct CalcContext {
    double em = 16.0;
    double rem = 16.0;
    double query_inline_px = -1.0;   // the inline size of the query container, or -1
    double sibling_index = 0.0;      // 1-based position among element siblings, or 0
    double sibling_count = 0.0;      // number of element siblings, or 0
    // The inline size a percentage is a share of, when the caller knows it:
    // layout names the containing block, the cascade does not. A `min()`,
    // `max()` or `clamp()` comparing a percentage against a length isn't a
    // magnitude until it has one (CSS Values 4 §10.1), so with -1 -- the
    // default, and the cascade's -- that comparison is refused and the
    // expression is kept whole for a caller that does have the basis.
    double percent_basis = -1.0;
};

struct CalcNode {
    enum Kind {
        Number,     // a plain number
        Dimension,  // a magnitude and a unit; unit "%" is a percentage
        Sum,        // a + b - c (variadic, terms carry their signs)
        Product,    // a * b / c (variadic, divisors wrapped in Invert)
        Negate,     // negation of a non-constant operand
        Invert,     // 1 / operand (a non-constant divisor)
        Function,   // calc, sign, abs, sibling-index, sibling-count, min, max, clamp, ...
    } kind = Number;
    double number = 0.0;
    std::string unit;                    // Dimension only
    std::string function;                // Function only, lowercased
    std::vector<CalcNode> children;
};

struct CalcTriple {
    double px = 0.0;        // the length part, resolved against fonts and containers
    double percent = 0.0;   // the percentage part, still symbolic
    double number = 0.0;    // valid when !dimension
    bool dimension = false; // true when the result is a length-percentage
};

// A number, written the way CSSOM writes one: six significant digits, and an
// exponent once the value needs one (CSSOM "serialize a number"; Chromium 158
// writes `calc(1/3)` as `calc(0.333333)`, `calc(2/3)` as `calc(0.666667)`,
// `calc(33.33333333)` as `calc(33.3333)`, `calc(1234567)` as
// `calc(1.23457e+06)`, `calc(1000000)` as `calc(1e+06)` and `calc(0.000001)` as
// `calc(1e-06)`). The shortest text that round trips, which this was, printed
// `calc(0.3333333333333333)` — Phase 1284, finding 1284. A zero is written
// without its sign, as `%.6g` would keep the sign of a negative zero.
inline std::string calc_num_text(double value) {
    char buffer[40];
    std::snprintf(buffer, sizeof(buffer), "%.6g", value == 0.0 ? 0.0 : value);
    return buffer;
}

// The internal number of a calculation whose public CSSOM text is rounded.
// This shortest round-tripping spelling lets a later cascade read or a clone
// retain the value without exposing it in the declaration. It is not the
// public number writer above (Phase 1473).
inline std::string calc_exact_num_text(double value) {
    char buffer[64];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value == 0.0 ? 0.0 : value);
    if (result.ec == std::errc()) return std::string(buffer, result.ptr);
    std::snprintf(buffer, sizeof(buffer), "%.17g", value == 0.0 ? 0.0 : value);
    return buffer;
}

// An integer, written exactly: CSSOM serialises an <integer> as its digits, not
// with a number's six significant ones (Chromium 158 reads `z-index: 1234567`
// back as `1234567` and its computed value as `1234567`, where
// `tab-size: 1234567`, a `<number>`, reads `1.23457e+06`).
inline std::string calc_integer_text(double value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.0f", value == 0.0 ? 0.0 : value);
    return buffer;
}

namespace calc_detail {

inline bool is_space(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
}

inline bool css_number(const std::string& text, std::size_t& at, double& out) {
    const std::size_t start = at;
    std::size_t i = at;
    std::size_t digits = 0;
    while (i < text.size() && text[i] >= '0' && text[i] <= '9') { ++i; ++digits; }
    if (i < text.size() && text[i] == '.') {
        std::size_t fraction = 0;
        std::size_t j = i + 1;
        while (j < text.size() && text[j] >= '0' && text[j] <= '9') { ++j; ++fraction; }
        if (fraction) { i = j; digits += fraction; }
    }
    if (!digits) return false;
    if (i < text.size() && (text[i] == 'e' || text[i] == 'E')) {
        std::size_t j = i + 1;
        if (j < text.size() && (text[j] == '+' || text[j] == '-')) ++j;
        std::size_t exponent = 0;
        while (j < text.size() && text[j] >= '0' && text[j] <= '9') { ++j; ++exponent; }
        if (exponent) i = j;
    }
    out = std::strtod(text.substr(start, i - start).c_str(), nullptr);
    at = i;
    return true;
}

class Parser {
public:
    explicit Parser(const std::string& text) : m_text(text) {}

    // The depth past which a calculation is not parsed: its text is kept as
    // written, and calc_refused does not refuse it.
    static constexpr int kMaxDepth = 32;

    bool parse(CalcNode& out) {
        if (!sum(out, 0)) return false;
        skip();
        return m_at == m_text.size();
    }

private:
    void skip() {
        while (m_at < m_text.size() && is_space(m_text[m_at])) ++m_at;
    }
    bool eat(char c) {
        skip();
        if (m_at < m_text.size() && m_text[m_at] == c) { ++m_at; return true; }
        return false;
    }

    static CalcNode negate(CalcNode&& node) {
        if (node.kind == CalcNode::Number || node.kind == CalcNode::Dimension) {
            node.number = -node.number;
            return std::move(node);
        }
        CalcNode out;
        out.kind = CalcNode::Negate;
        out.children.push_back(std::move(node));
        return out;
    }

    static CalcNode invert(CalcNode&& node) {
        if (node.kind == CalcNode::Number && node.number != 0.0) {
            node.number = 1.0 / node.number;
            return std::move(node);
        }
        CalcNode out;
        out.kind = CalcNode::Invert;
        out.children.push_back(std::move(node));
        return out;
    }

    bool sum(CalcNode& out, int depth) {
        CalcNode left;
        if (!product(left, depth)) return false;
        std::vector<CalcNode> terms;
        terms.push_back(std::move(left));
        for (;;) {
            skip();
            if (m_at >= m_text.size() || (m_text[m_at] != '+' && m_text[m_at] != '-')) break;
            const char sign = m_text[m_at++];
            CalcNode right;
            if (!product(right, depth)) return false;
            if (sign == '-') right = negate(std::move(right));
            terms.push_back(std::move(right));
        }
        if (terms.size() == 1) {
            out = std::move(terms.front());
            return true;
        }
        out = CalcNode{};
        out.kind = CalcNode::Sum;
        out.children = std::move(terms);
        return true;
    }

    bool product(CalcNode& out, int depth) {
        CalcNode left;
        if (!factor(left, depth)) return false;
        std::vector<CalcNode> factors;
        factors.push_back(std::move(left));
        for (;;) {
            skip();
            if (m_at >= m_text.size() || (m_text[m_at] != '*' && m_text[m_at] != '/')) break;
            const bool times = m_text[m_at++] == '*';
            CalcNode right;
            if (!factor(right, depth)) return false;
            if (!times) right = invert(std::move(right));
            factors.push_back(std::move(right));
        }
        if (factors.size() == 1) {
            out = std::move(factors.front());
            return true;
        }
        out = CalcNode{};
        out.kind = CalcNode::Product;
        out.children = std::move(factors);
        return true;
    }

    bool factor(CalcNode& out, int depth) {
        if (depth > kMaxDepth) return false;
        // Signs are counted in a loop and not recursed into. One stack frame
        // per sign is a crash a declaration does not earn: `calc(` followed by
        // two hundred thousand `-` and a length is a value this parser is
        // asked about, and the length parser's own evaluator reads the signs
        // in a loop for the same reason. An odd number of `-` negates whatever
        // follows, which is the whole of what the recursion ever did.
        bool negated = false;
        for (;;) {
            skip();
            if (m_at >= m_text.size()) return false;
            if (m_text[m_at] == '+' || m_text[m_at] == '-') {
                if (m_text[m_at] == '-') negated = !negated;
                ++m_at;
                // A sign is part of the number after it, with no space between
                // (CSS Values 4 §10.1): `+1px` is a number, and `+ 1px` or
                // `- 2` is no term, so the declaration is invalid.
                if (m_at >= m_text.size() || is_space(m_text[m_at])) return false;
                continue;
            }
            break;
        }
        const char c = m_text[m_at];
        CalcNode value;
        if (c == '(') {
            ++m_at;
            if (!sum(value, depth + 1)) return false;
            if (!eat(')')) return false;
        } else if (std::isdigit(static_cast<unsigned char>(c)) || c == '.') {
            if (!number(value)) return false;
        } else {
            std::string ident;
            if (!identifier(ident)) return false;
            if (ident == "pi" || ident == "e" || ident == "infinity" || ident == "nan") {
                // The constants of CSS Values 4 section 12 (identifier() has
                // lowercased the text): pi and e are numbers the folded form
                // writes (`calc(1px * pi)` is `calc(3.14159px)`), infinity and
                // NaN are not numbers it writes, and their text is kept as it
                // was written (both references: `calc(infinity * 1px)`).
                value.kind = CalcNode::Number;
                value.number = ident == "pi"           ? 3.14159265358979323846
                             : ident == "e"            ? 2.71828182845904523536
                             : ident == "infinity"     ? INFINITY
                                                       : NAN;
            } else {
                if (!eat('(')) return false; // a bare identifier is not a value here
                value.kind = CalcNode::Function;
                value.function = ident;
                if (!eat(')')) {
                    for (;;) {
                        CalcNode arg;
                        if (!sum(arg, depth + 1)) return false;
                        value.children.push_back(std::move(arg));
                        if (eat(',')) continue;
                        if (!eat(')')) return false;
                        break;
                    }
                }
            }
        }
        out = negated ? negate(std::move(value)) : std::move(value);
        return true;
    }

    bool number(CalcNode& out) {
        skip();
        double value = 0.0;
        if (!css_number(m_text, m_at, value)) return false;
        const std::size_t start = m_at;
        if (m_at < m_text.size() && m_text[m_at] == '%') {
            ++m_at;
            out = CalcNode{};
            out.kind = CalcNode::Dimension;
            out.number = value;
            out.unit = "%";
            return true;
        }
        while (m_at < m_text.size()) {
            const unsigned char unitc = static_cast<unsigned char>(m_text[m_at]);
            if (std::isalpha(unitc)) ++m_at; else break;
        }
        const std::string unit = m_text.substr(start, m_at - start);
        out = CalcNode{};
        if (unit.empty()) {
            out.kind = CalcNode::Number;
            out.number = value;
            return true;
        }
        out.kind = CalcNode::Dimension;
        out.number = value;
        out.unit = unit;
        // Lowercase the unit; CSS units are case-insensitive.
        for (char& uc : out.unit) uc = static_cast<char>(std::tolower(static_cast<unsigned char>(uc)));
        return true;
    }

    bool identifier(std::string& out) {
        skip();
        const std::size_t start = m_at;
        if (m_at < m_text.size() && m_text[m_at] == '-') ++m_at;
        while (m_at < m_text.size()) {
            const unsigned char c = static_cast<unsigned char>(m_text[m_at]);
            const bool ok = std::isalnum(c) || c == '-' || c == '_' || c >= 0x80;
            if (!ok) break;
            ++m_at;
        }
        if (m_at == start) return false;
        out = m_text.substr(start, m_at - start);
        for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return true;
    }

    const std::string& m_text;
    std::size_t m_at = 0;
};

} // namespace calc_detail

// Every function inside a calc() must be one of the math functions the
// engine understands; otherwise the whole value is left alone.
inline bool calc_functions_known(const CalcNode& node) {
    if (node.kind == CalcNode::Function) {
        static const char* const kKnown[] = {"calc", "sign", "abs", "sibling-index", "sibling-count",
                                             "min",  "max",  "clamp"};
        bool found = false;
        for (const char* known : kKnown) {
            if (node.function == known) { found = true; break; }
        }
        if (!found) return false;
    }
    for (const auto& child : node.children) {
        if (!calc_functions_known(child)) return false;
    }
    return true;
}

inline bool calc_parse(const std::string& text, CalcNode& out) {
    if (text.empty()) return false;
    return calc_detail::Parser(text).parse(out);
}

// ---------------------------------------------------------------------------
// Evaluation
// ---------------------------------------------------------------------------

namespace calc_detail {

inline bool absolute_factor(const std::string& unit, double& factor) {
    struct Entry { const char* unit; double factor; };
    static const Entry kUnits[] = {
        {"px", 1.0},        {"pt", 96.0 / 72.0}, {"pc", 16.0},     {"in", 96.0},  {"cm", 96.0 / 2.54},
        {"mm", 96.0 / 25.4}, {"q", 96.0 / 25.4 / 4.0},
    };
    for (const auto& entry : kUnits) {
        if (unit == entry.unit) { factor = entry.factor; return true; }
    }
    return false;
}

// 0: number, 1: length-percentage. Failure via 2.
// Sign of the result, for sign(): 0 unknown/invalid, -1 negative, 1 positive, 2 zero.
inline bool sign_of(const CalcTriple& value, int& sign, double percent_basis = -1.0) {
    if (!value.dimension) {
        sign = value.number < 0 ? -1 : (value.number > 0 ? 1 : 2);
        return true;
    }
    // A percentage has no sign of its own until a caller gives its basis. A
    // number slot supplies 100: sign(50%) is 1 and sign(1px - 50%) is -1,
    // independent of the element's width (Chromium 158, Phase 1570).
    if (value.percent != 0.0 && percent_basis < 0.0) return false;
    const double magnitude = value.px + value.percent * (value.percent == 0.0 ? 0.0 : percent_basis / 100.0);
    sign = magnitude < 0 ? -1 : (magnitude > 0 ? 1 : 2);
    return true;
}

// Defined below, in the section that reads the families a value may hold; the
// evaluator asks it which kind a product makes (Phase 1475).
unsigned type_mask(const CalcNode& node);
inline bool folded_unit(const std::string& unit, std::string& key, double& factor);

// `sign()` can take an absolute time or angle although no number property
// takes one directly. Resolve just that argument in its own space; relative
// units and percentages are left to the typed evaluator and its context.
inline bool static_sign_argument(const CalcNode& node, double& value) {
    switch (node.kind) {
        case CalcNode::Number:
            value = node.number;
            return true;
        case CalcNode::Dimension: {
            std::string key;
            double factor = 0.0;
            if (!folded_unit(node.unit, key, factor) || (key != "px" && key != "s" && key != "deg")) return false;
            value = node.number * factor;
            return true;
        }
        case CalcNode::Negate:
            if (node.children.size() != 1 || !static_sign_argument(node.children.front(), value)) return false;
            value = -value;
            return true;
        case CalcNode::Invert:
            if (node.children.size() != 1 || !static_sign_argument(node.children.front(), value) || value == 0.0)
                return false;
            value = 1.0 / value;
            return true;
        case CalcNode::Sum:
            if (node.children.empty()) return false;
            value = 0.0;
            for (const auto& child : node.children) {
                double part = 0.0;
                if (!static_sign_argument(child, part)) return false;
                value += part;
            }
            return true;
        case CalcNode::Product:
            if (node.children.empty()) return false;
            value = 1.0;
            for (const auto& child : node.children) {
                double part = 0.0;
                if (!static_sign_argument(child, part)) return false;
                value *= part;
            }
            return true;
        case CalcNode::Function: {
            if (node.function == "calc" || node.function == "abs" || node.function == "sign") {
                if (node.children.size() != 1 || !static_sign_argument(node.children.front(), value)) return false;
                if (node.function == "abs") value = std::fabs(value);
                if (node.function == "sign") value = value < 0.0 ? -1.0 : (value > 0.0 ? 1.0 : 0.0);
                return true;
            }
            if (node.function == "min" || node.function == "max" || node.function == "clamp") {
                if (node.children.empty() || (node.function == "clamp" && node.children.size() != 3)) return false;
                if (!static_sign_argument(node.children.front(), value)) return false;
                if (node.function == "clamp") {
                    double middle = 0.0, hi = 0.0;
                    if (!static_sign_argument(node.children[1], middle) || !static_sign_argument(node.children[2], hi))
                        return false;
                    value = std::min(std::max(middle, value), hi);
                    return true;
                }
                for (std::size_t i = 1; i < node.children.size(); ++i) {
                    double part = 0.0;
                    if (!static_sign_argument(node.children[i], part)) return false;
                    value = node.function == "min" ? std::min(value, part) : std::max(value, part);
                }
                return true;
            }
            return false;
        }
    }
    return false;
}

inline bool eval(const CalcNode& node, const CalcContext& ctx, CalcTriple& out) {
    switch (node.kind) {
        case CalcNode::Number:
            out = CalcTriple{};
            out.number = node.number;
            return true;
        case CalcNode::Dimension: {
            const std::string& unit = node.unit;
            out = CalcTriple{};
            if (unit == "%") {
                out.dimension = true;
                out.percent = node.number;
                return true;
            }
            double factor = 0.0;
            if (absolute_factor(unit, factor)) {
                out.dimension = true;
                out.px = node.number * factor;
                return true;
            }
            if (unit == "em") { out.dimension = true; out.px = node.number * ctx.em; return true; }
            if (unit == "rem") { out.dimension = true; out.px = node.number * ctx.rem; return true; }
            if (unit == "cqw" || unit == "cqi") {
                if (ctx.query_inline_px < 0.0) return false;
                out.dimension = true;
                out.px = node.number * ctx.query_inline_px / 100.0;
                return true;
            }
            // The rest (viewport units, font metrics, ...) are unknown here.
            return false;
        }
        case CalcNode::Negate: {
            CalcTriple inner;
            if (!eval(node.children.front(), ctx, inner)) return false;
            out.px = -inner.px;
            out.percent = -inner.percent;
            out.number = -inner.number;
            out.dimension = inner.dimension;
            return true;
        }
        case CalcNode::Invert: {
            CalcTriple inner;
            if (!eval(node.children.front(), ctx, inner)) return false;
            if (inner.dimension || inner.number == 0.0) return false;
            if (!std::isfinite(inner.number)) return false;
            out = CalcTriple{};
            out.number = 1.0 / inner.number;
            return true;
        }
        case CalcNode::Sum: {
            double px = 0.0, percent = 0.0, number = 0.0;
            bool have_number = false, have_dim = false;
            for (const auto& child : node.children) {
                CalcTriple value;
                if (!eval(child, ctx, value)) return false;
                if (value.dimension) {
                    have_dim = true;
                    px += value.px;
                    percent += value.percent;
                } else {
                    have_number = true;
                    number += value.number;
                }
            }
            if (have_number && have_dim) return false;
            out = CalcTriple{};
            if (have_dim) {
                out.dimension = true;
                out.px = px;
                out.percent = percent;
            } else {
                out.number = number;
            }
            return true;
        }
        case CalcNode::Product: {
            double factor = 1.0;
            CalcTriple typed;
            bool have_typed = false;
            double divisor = 0.0;
            bool have_divisor = false;
            for (const auto& child : node.children) {
                // A dimensioned divisor is not a value this evaluator can write
                // down -- `1 / 1px` has no triple -- so it is read here as the
                // magnitude the quotient will divide the numerator by.
                if (child.kind == CalcNode::Invert && child.children.size() == 1u) {
                    CalcTriple value;
                    if (!eval(child.children.front(), ctx, value)) return false;
                    if (value.dimension) {
                        if (have_divisor) return false;
                        have_divisor = true;
                        divisor = value.px + value.percent;
                        continue;
                    }
                    if (value.number == 0.0) return false;
                    factor /= value.number;
                    continue;
                }
                CalcTriple value;
                if (!eval(child, ctx, value)) return false;
                if (value.dimension) {
                    if (!have_typed) {
                        have_typed = true;
                        typed = value;
                        continue;
                    }
                    // A second dimensioned factor is the product of two
                    // lengths, which is a length again only when a divisor
                    // cancels one of them -- `calc(2px * 1px / 1em)` is
                    // `0.125px` in Chromium 158. Two lengths of separate
                    // families (a length and a percentage) are not multiplied
                    // here; that is a value neither reference writes.
                    if (typed.percent != 0.0 || value.percent != 0.0) return false;
                    typed.px *= value.px;
                    continue;
                }
                factor *= value.number;
            }
            out = CalcTriple{};
            if (have_divisor) {
                // `a / b` of two `<length-percentage>`s is their ratio as a
                // number; a divisor with no numerator (`2 / 1px`) has no type,
                // and one that is zero makes the infinity the browser makes.
                // With one length still standing in the numerator the ratio is
                // a length again -- `calc(2px * 1px / 1em)` is `0.125px` in
                // Chromium 158 -- and which of the two it is, is the count
                // `type_mask` keeps (Phase 1475).
                if (!have_typed) return false;
                const double ratio = factor * ((typed.px + typed.percent) / divisor);
                if ((type_mask(node) & ~1u) != 0u) {   // 1 is `calc_detail::kNumber`
                    out.dimension = true;
                    out.px = ratio;
                    out.percent = 0.0;
                } else {
                    out.number = ratio;
                }
                return true;
            }
            if (have_typed) {
                out.dimension = true;
                out.px = typed.px * factor;
                out.percent = typed.percent * factor;
            } else {
                out.number = factor;
            }
            return true;
        }
        case CalcNode::Function: {
            const std::string& name = node.function;
            if (name == "calc") {
                if (node.children.size() != 1) return false;
                return eval(node.children.front(), ctx, out);
            }
            if (name == "sibling-index") {
                if (ctx.sibling_index == 0.0) return false;
                out = CalcTriple{};
                out.number = ctx.sibling_index;
                return true;
            }
            if (name == "sibling-count") {
                if (ctx.sibling_count == 0.0) return false;
                out = CalcTriple{};
                out.number = ctx.sibling_count;
                return true;
            }
            if (name == "sign") {
                if (node.children.size() != 1) return false;
                const CalcNode& child = node.children.front();
                double absolute = 0.0;
                if (type_mask(child) != 0 && static_sign_argument(child, absolute)) {
                    out = CalcTriple{};
                    out.number = absolute < 0.0 ? -1.0 : (absolute > 0.0 ? 1.0 : 0.0);
                    return true;
                }
                CalcTriple inner;
                if (!eval(child, ctx, inner)) return false;
                int sign = 0;
                if (!sign_of(inner, sign, ctx.percent_basis)) return false;
                out = CalcTriple{};
                out.number = sign == 2 ? 0.0 : static_cast<double>(sign);
                return true;
            }
            if (name == "abs") {
                if (node.children.size() != 1) return false;
                CalcTriple inner;
                if (!eval(node.children.front(), ctx, inner)) return false;
                // A length beside a percentage is no magnitude until a basis
                // makes the percentage one, and the sign waits on that; with a
                // basis the answer is the pixels it makes, which is what lets
                // `width: abs(50% - 10px)` be kept whole and answered against
                // its block (Phase 1477).
                if (inner.dimension && inner.px != 0.0 && inner.percent != 0.0) {
                    if (ctx.percent_basis < 0.0) return false;
                    inner.px += inner.percent * ctx.percent_basis / 100.0;
                    inner.percent = 0.0;
                }
                out = inner;
                out.px = std::fabs(out.px);
                out.percent = std::fabs(out.percent);
                out.number = std::fabs(out.number);
                return true;
            }
            if (name == "min" || name == "max") {
                if (node.children.size() < 1) return false;
                bool have_dim = false, have_number = false;
                CalcTriple best;
                bool first = true;
                for (const auto& child : node.children) {
                    CalcTriple value;
                    if (!eval(child, ctx, value)) return false;
                    if (value.dimension) have_dim = true; else have_number = true;
                    if (first) { best = value; first = false; continue; }
                    if (!value.dimension && !best.dimension) {
                        best.number = name == "min" ? std::min(best.number, value.number)
                                                    : std::max(best.number, value.number);
                        continue;
                    }
                    if (!value.dimension || !best.dimension) continue;   // a number beside a length: refused below
                    // The comparison is of magnitudes. A percentage is a share
                    // of a basis: with one the two are comparable and the winner
                    // keeps its own two halves, so `min(50%, 400px)` is the
                    // share where the basis is narrow and the length where it is
                    // wide. Without one the comparison cannot be made.
                    double a = best.px, b = value.px;
                    if (best.percent != 0.0 || value.percent != 0.0) {
                        if (ctx.percent_basis < 0.0) return false;
                        a += best.percent * ctx.percent_basis / 100.0;
                        b += value.percent * ctx.percent_basis / 100.0;
                    }
                    if ((name == "min" && b < a) || (name == "max" && b > a)) best = value;
                }
                if (have_dim && have_number) return false;
                out = best;
                return true;
            }
            if (name == "clamp") {
                if (node.children.size() != 3) return false;
                CalcTriple lo, value, hi;
                if (!eval(node.children[0], ctx, lo) || !eval(node.children[1], ctx, value) ||
                    !eval(node.children[2], ctx, hi)) return false;
                if (lo.dimension != value.dimension || value.dimension != hi.dimension) return false;
                if (!value.dimension) {
                    out = CalcTriple{};
                    out.number = std::min(std::max(value.number, lo.number), hi.number);
                    return true;
                }
                // `clamp(lo, v, hi)` is `min(max(v, lo), hi)`, and the answer is
                // whichever of the three wins, so it keeps that one's own
                // length and share. A share needs the basis, as in min()/max().
                if (lo.percent != 0.0 || value.percent != 0.0 || hi.percent != 0.0) {
                    if (ctx.percent_basis < 0.0) return false;
                }
                const auto magnitude = [&](const CalcTriple& t) {
                    return t.px + (t.percent == 0.0 ? 0.0 : t.percent * ctx.percent_basis / 100.0);
                };
                const double mlo = magnitude(lo), mvalue = magnitude(value), mhi = magnitude(hi);
                out = mvalue < mlo ? lo : (mvalue > mhi ? hi : value);
                return true;
            }
            return false;
        }
    }
    return false;
}

} // namespace calc_detail

inline bool calc_eval(const CalcNode& node, const CalcContext& ctx, CalcTriple& out) {
    return calc_detail::eval(node, ctx, out) && std::isfinite(out.px) && std::isfinite(out.percent) &&
           std::isfinite(out.number);
}

inline bool calc_eval_text(const std::string& text, const CalcContext& ctx, CalcTriple& out) {
    CalcNode root;
    if (!calc_parse(text, root)) return false;
    return calc_eval(root, ctx, out);
}

// A calculation that resolves to a plain number.
inline bool calc_eval_number(const std::string& text, const CalcContext& ctx, double& out) {
    CalcTriple value;
    if (!calc_eval_text(text, ctx, value)) return false;
    if (value.dimension) return false;
    out = value.number;
    return std::isfinite(out);
}

// The type of a calculation: 0 number, 1 length-percentage, 2 invalid.
inline int calc_classify(const CalcNode& node) {
    switch (node.kind) {
        case CalcNode::Number:
        case CalcNode::Invert:
            return 0;
        case CalcNode::Dimension:
            return 1;
        case CalcNode::Negate:
            return node.children.empty() ? 2 : calc_classify(node.children.front());
        case CalcNode::Sum: {
            bool have_number = false, have_dim = false;
            for (const auto& child : node.children) {
                const int child_class = calc_classify(child);
                if (child_class == 0) have_number = true;
                else if (child_class == 1) have_dim = true;
                else return 2;
            }
            if (have_number && have_dim) return 2;
            return have_dim ? 1 : 0;
        }
        case CalcNode::Product: {
            // A product's type is a count of dimensioned factors, the divisors
            // negative: one more in the numerator is that type, an equal count
            // is a **number** (CSS Values 4 §10.9's division by a value of the
            // same type), and anything else is no value. `type_mask` below is
            // the one place that count lives, and this asks it: `calc(2px /
            // 1em)` is a number, `calc(2px / 1em * 1px)` a length, `calc(1px *
            // 1em)` and `calc(2 / 1px)` no value (Phase 1475). `kNumber` is 1.
            const unsigned mask = calc_detail::type_mask(node);
            if (mask == 0u) return 2;
            return mask == 1u ? 0 : 1;
        }
        case CalcNode::Function: {
            const std::string& name = node.function;
            if (name == "sign" || name == "sibling-index" || name == "sibling-count") return 0;
            if (name == "calc" || name == "abs")
                return node.children.size() == 1 ? calc_classify(node.children.front()) : 2;
            if (name == "min" || name == "max") {
                bool have_number = false, have_dim = false;
                for (const auto& child : node.children) {
                    const int child_class = calc_classify(child);
                    if (child_class == 0) have_number = true;
                    else if (child_class == 1) have_dim = true;
                    else return 2;
                }
                if (have_number && have_dim) return 2;
                return have_dim ? 1 : 0;
            }
            if (name == "clamp") {
                if (node.children.size() != 3) return 2;
                const int lo = calc_classify(node.children[0]);
                const int value = calc_classify(node.children[1]);
                const int hi = calc_classify(node.children[2]);
                if (lo == 2 || value == 2 || hi == 2) return 2;
                if (lo != value || value != hi) return 2;
                return lo;
            }
            return 2;
        }
    }
    return 2;
}

// ---------------------------------------------------------------------------
// Canonical serialization (CSS Values 4, "serialize a calculation tree")
// ---------------------------------------------------------------------------

namespace calc_detail {

inline int sort_category(const CalcNode& node) {
    switch (node.kind) {
        case CalcNode::Number:
            return 0;
        case CalcNode::Dimension:
            return node.unit == "%" ? 1 : 2;
        default:
            return 3;
    }
}

inline void sort_children(std::vector<CalcNode>& children) {
    std::stable_sort(children.begin(), children.end(), [](const CalcNode& a, const CalcNode& b) {
        const int cat_a = sort_category(a), cat_b = sort_category(b);
        if (cat_a != cat_b) return cat_a < cat_b;
        if (cat_a == 2) {
            std::string unit_a = a.unit, unit_b = b.unit;
            for (char& c : unit_a) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            for (char& c : unit_b) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return unit_a < unit_b;
        }
        return false;
    });
}

inline bool negative_number(const CalcNode& node) {
    return (node.kind == CalcNode::Number || node.kind == CalcNode::Dimension) && node.number < 0.0;
}

inline CalcNode absolute_of(const CalcNode& node) {
    CalcNode copy = node;
    copy.number = std::fabs(copy.number);
    return copy;
}

inline std::string serialize_node(const CalcNode& node);

inline std::string serialize_sum(const CalcNode& node) {
    std::vector<CalcNode> children = node.children;
    sort_children(children);
    std::string out = "(";
    for (std::size_t i = 0; i < children.size(); ++i) {
        const CalcNode& child = children[i];
        if (i == 0) {
            out += serialize_node(child);
            continue;
        }
        if (child.kind == CalcNode::Negate) {
            out += " - " + serialize_node(child.children.front());
            continue;
        }
        if (negative_number(child)) {
            out += " - " + serialize_node(absolute_of(child));
            continue;
        }
        out += " + " + serialize_node(child);
    }
    out += ")";
    return out;
}

inline std::string serialize_product(const CalcNode& node) {
    std::vector<CalcNode> children = node.children;
    sort_children(children);
    std::string out = "(";
    for (std::size_t i = 0; i < children.size(); ++i) {
        const CalcNode& child = children[i];
        if (i == 0) {
            out += serialize_node(child);
            continue;
        }
        if (child.kind == CalcNode::Invert) {
            out += " / " + serialize_node(child.children.front());
            continue;
        }
        if (negative_number(child)) {
            // A negative factor folds its sign away, never " * -x".
            out += " * " + serialize_node(absolute_of(child));
            continue;
        }
        out += " * " + serialize_node(child);
    }
    out += ")";
    return out;
}

inline std::string serialize_function(const CalcNode& node) {
    if (node.function == "calc" && node.children.size() == 1) {
        // A nested calc() is not a node of the calculation tree; it is the
        // parenthesized child it wraps (a sum keeps precedence that way).
        return serialize_node(node.children.front());
    }
    std::string out = node.function + "(";
    for (std::size_t i = 0; i < node.children.size(); ++i) {
        if (i) out += ", ";
        std::string child = serialize_node(node.children[i]);
        // Children of a function drop one pair of outer parens.
        if (child.size() >= 2 && child.front() == '(' && child.back() == ')') {
            // Only strip balanced outer parens.
            int depth = 0;
            bool balanced = true;
            for (std::size_t j = 0; j < child.size(); ++j) {
                if (child[j] == '(') ++depth;
                else if (child[j] == ')') --depth;
                if (depth == 0 && j + 1 != child.size()) { balanced = false; break; }
            }
            if (balanced) child = child.substr(1, child.size() - 2);
        }
        out += child;
    }
    out += ")";
    return out;
}

inline std::string serialize_node(const CalcNode& node) {
    switch (node.kind) {
        case CalcNode::Number:
            return calc_num_text(node.number);
        case CalcNode::Dimension:
            return calc_num_text(node.number) + node.unit;
        case CalcNode::Sum:
            return serialize_sum(node);
        case CalcNode::Product:
            return serialize_product(node);
        case CalcNode::Negate:
            return "(-1 * " + serialize_node(node.children.front()) + ")";
        case CalcNode::Invert:
            return "(1 / " + serialize_node(node.children.front()) + ")";
        case CalcNode::Function:
            return serialize_function(node);
    }
    return std::string();
}

inline std::string serialize_root(const CalcNode& node) {
    if (node.kind == CalcNode::Sum || node.kind == CalcNode::Product || node.kind == CalcNode::Negate ||
        node.kind == CalcNode::Invert) {
        std::string inner = serialize_node(node);
        // The outermost parens of an operator root are the calc()'s own.
        if (inner.size() >= 2 && inner.front() == '(' && inner.back() == ')') {
            inner = inner.substr(1, inner.size() - 2);
        }
        return "calc(" + inner + ")";
    }
    if (node.kind == CalcNode::Number || node.kind == CalcNode::Dimension) {
        return "calc(" + serialize_node(node) + ")";
    }
    if (node.kind == CalcNode::Function && node.function == "calc" && node.children.size() == 1) {
        return serialize_root(node.children.front());
    }
    return serialize_node(node);
}

} // namespace calc_detail

// Rewrites a calc() the way the specification serializes it: terms sorted
// (numbers, percentages, dimensions by unit, then the rest in order),
// products with the number first, whitespace normalized. A value that does
// not parse, or uses a function the engine does not know, comes back
// unchanged.
// Every number in a tree is one serialize_root can write. Infinity and NaN
// are not: their text is kept as it was written (`calc(infinity * 1px)`),
// which is what the references read back.
inline bool all_numbers_finite(const CalcNode& node) {
    if (node.kind == CalcNode::Number && !std::isfinite(node.number)) return false;
    for (const auto& child : node.children) {
        if (!all_numbers_finite(child)) return false;
    }
    return true;
}

inline std::string canonicalize_calc(const std::string& text) {
    CalcNode root;
    if (!calc_parse(text, root)) return text;
    if (!calc_functions_known(root)) return text;
    if (!all_numbers_finite(root)) return text;
    return calc_detail::serialize_root(root);
}

// The folded canonical form of a calc() (or of a min(), max() or clamp() at
// the top of a declaration), what the declaration echo writes (Phase 932,
// measured in jsdom 31.0.0 and Chromium 158.0, which agree on every case the
// phase pins): like terms are folded (`2em + 2em` is `4em`), an absolute
// length is px (`1in` is `96px`), a product with a number is distributed
// (`2 * (1px + 2em)` is `4em + 2px`), a subtraction is a sum of negatives
// (`10px - 2em` is `-2em + 10px`), the terms are sorted by unit name with the
// plain number first and % before the letters (`10% + 1px`, `1px + 1vh`), a
// term that folds to zero stays where its unit puts it (`0em + 1px`), and a
// number is written to six significant digits.
//
// min(), max() and clamp() whose arguments are one absolute space fold to
// that value (`min(1px, 2px)` is `calc(1px)`, `min(1s, 500ms)` is
// `calc(1.5s)`); any other keeps its name and its arguments, each folded
// (`min(2px + 1px, 4em)` is `min(3px, 4em)`); on its own it is written
// without a calc() (`calc(min(10px, 2em))` is `min(10px, 2em)`), and beside
// plain terms it comes after them (`calc(1px + min(10px, 2em))`).
//
// A term that is a product of numbers and one comparison function is written
// with the folded scalar first, and as a term of a sum in parentheses
// (Phase 1142, measured in both references): `calc(min(10px, 2em) * 2 + 1px)`
// is `calc(1px + (2 * min(10px, 2em)))`, `calc(min(10px, 2em) / 2 + 1px)` is
// `calc(1px + (0.5 * min(10px, 2em)))`, and a sum that holds a function stays
// whole inside its product (`calc(2 * (1px + min(10px, 2em)) + 1rem)` is
// `calc(1rem + (2 * (1px + min(10px, 2em))))`). The functions and products of
// a sum keep the order they were written in; only the plain terms are sorted.
// A coefficient of one is no product (`calc(min(10px, 2em) * 1 + 1px)` is
// `calc(1px + min(10px, 2em))`).
//
// Not rewritten: `out` is left alone and the function returns false, so the
// caller keeps the text as it was written. That is: a value that uses var()
// or env(), a division by zero (Phase 1057), a number an exponent would
// write (`1e6px` — the references disagree, `1.23457e+06px` against
// `1000000px`), a min() of three arguments where jsdom drops the third and
// Chromium keeps it, and a function outside calc()/min()/max()/clamp().
// `abs()` and `sign()` fold in both references (measured: `calc(abs(1px))` is
// `calc(1px)`, `calc(sign(1px) * 2em)` is `calc(2em)`); they are not in this
// row's list and are left as written.
//
// `calc_refused` is the other side of the same measurement: a value both
// references drop, which the caller must refuse rather than keep.
namespace calc_detail {

// unit -> coefficient. "" is a plain number.
using Linear = std::map<std::string, double>;

inline bool folded_unit(const std::string& unit, std::string& key, double& factor) {
    if (unit == "%") { key = unit; factor = 1.0; return true; }
    if (absolute_factor(unit, factor)) { key = "px"; return true; }
    // A time folds in its own space, the way absolute lengths fold in px:
    // `calc(1s + 500ms)` is `calc(1.5s)`, and never mixes with a length. An
    // angle folds the same way in deg (`calc(1rad)` is `calc(57.2958deg)`).
    if (unit == "s") { key = "s"; factor = 1.0; return true; }
    if (unit == "ms") { key = "s"; factor = 0.001; return true; }
    if (unit == "deg") { key = "deg"; factor = 1.0; return true; }
    if (unit == "rad") { key = "deg"; factor = 180.0 / 3.14159265358979323846; return true; }
    if (unit == "grad") { key = "deg"; factor = 0.9; return true; }
    if (unit == "turn") { key = "deg"; factor = 360.0; return true; }
    // Snipe: the container units are lengths too (grid_length_unit knows
    // them), so a value holding one is kept, not called a type error.
    static const char* const kRelative[] = {"em", "rem", "ex", "ch", "lh", "vh", "vw", "vmin", "vmax",
                                            "dvh", "dvw", "svh", "svw", "lvh", "lvw",
                                            "cqw", "cqh", "cqi", "cqb", "cqmin", "cqmax"};
    for (const char* known : kRelative) {
        if (unit == known) { key = unit; factor = 1.0; return true; }
    }
    return false;
}

// A number to six significant digits, written the way both references write
// one in that range. Exponent form is refused (see the header).
inline bool folded_number(double value, std::string& out) {
    if (value == 0.0) { out = "0"; return true; }
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.6g", value);
    if (std::strchr(buffer, 'e') != nullptr) return false;
    out = buffer;
    return true;
}

// A term of a folded value that is not a plain number or length: a
// min(), max() or clamp() the form keeps, or a product of one and numbers.
// `text` is what the references write for it; a sum used as a factor carries
// its own parentheses in it.
struct Term {
    double coeff;
    std::string text;
};

// A folded value: the plain terms, which sort by unit, and the rest, which
// keep the order they were written in — Chromium 158 and jsdom 31.0.0 both
// sort only the plain terms (Phase 1142).
struct Folded {
    Linear plain;
    std::vector<Term> rest;
};

inline bool is_scalar(const Folded& value) {
    if (!value.rest.empty()) return false;
    for (const auto& term : value.plain) {
        if (!term.first.empty()) return false;
    }
    return true;
}

inline double scalar_of(const Folded& value) {
    const auto it = value.plain.find("");
    return it == value.plain.end() ? 0.0 : it->second;
}

// The families a value may hold. 0 is the refusal the types give: two
// lengths multiplied, a reciprocal length, a sum of a number and a length, a
// min() of a number and a length, a clamp that is not three arguments.
constexpr unsigned kNumber = 1;
constexpr unsigned kLength = 2;
constexpr unsigned kPercent = 4;
constexpr unsigned kTime = 8;
constexpr unsigned kAngle = 16;

inline unsigned type_mask(const CalcNode& node) {
    switch (node.kind) {
        case CalcNode::Number:
            return kNumber;
        case CalcNode::Dimension: {
            std::string key;
            double factor = 0.0;
            if (!folded_unit(node.unit, key, factor)) return 0;
            if (key.empty()) return kNumber;
            if (key == "%") return kPercent;
            if (key == "s") return kTime;
            if (key == "deg") return kAngle;
            return kLength;
        }
        case CalcNode::Negate:
            return node.children.empty() ? 0 : type_mask(node.children.front());
        case CalcNode::Invert:
            // 1 / x is a number only when x is one; a reciprocal of a length
            // is not a value, and 1 / 0 reaches the caller as written (1057).
            return node.children.size() == 1 && node.children.front().kind == CalcNode::Number
                       ? kNumber
                       : 0;
        case CalcNode::Sum:
        case CalcNode::Function: {
            if (node.kind == CalcNode::Sum) {
                if (node.children.empty()) return 0;
                unsigned mask = 0;
                for (const auto& child : node.children) {
                    const unsigned m = type_mask(child);
                    if (m == 0) return 0;
                    mask |= m;
                }
                if (mask == kNumber || mask == kTime || mask == kAngle) return mask;
                if (mask & ~(kLength | kPercent)) return 0;
                return mask;
            }
            const std::string& name = node.function;
            if (name == "calc") {
                return node.children.size() == 1 ? type_mask(node.children.front()) : 0;
            }
            if (name == "min" || name == "max") {
                if (node.children.empty()) return 0;
                unsigned mask = 0;
                for (const auto& child : node.children) {
                    const unsigned m = type_mask(child);
                    if (m == 0) return 0;
                    mask |= m;
                }
                if (mask == kNumber || mask == kTime || mask == kAngle) return mask;
                if (mask & ~(kLength | kPercent)) return 0;
                return mask;
            }
            if (name == "clamp") {
                if (node.children.size() != 3) return 0;
                unsigned mask = 0;
                for (const auto& child : node.children) {
                    const unsigned m = type_mask(child);
                    if (m == 0) return 0;
                    mask |= m;
                }
                if (mask == kNumber || mask == kTime || mask == kAngle) return mask;
                if (mask & ~(kLength | kPercent)) return 0;
                return mask;
            }
            // abs() keeps its argument's type and sign() is a number
            // (CSS Values 4 §10.9 and §10.10).
            if (name == "abs") {
                return node.children.size() == 1 ? type_mask(node.children.front()) : 0;
            }
            if (name == "sign") {
                return node.children.size() == 1 && type_mask(node.children.front()) != 0 ? kNumber : 0;
            }
            return 0;   // var(), env(), round(): filtered before this walk
        }
        case CalcNode::Product: {
            // A product's type is a **count** of dimensioned factors, the
            // divisors negative: one more in the numerator is that type, an
            // equal count is a number (CSS Values 4 §10.9's division by a value
            // of the same type), and anything else is no value at all. A length
            // and a percentage are one family here -- Chromium 158 reads
            // `calc(50% / 25%)` as `2` and `calc(50% / 1px)` as `50` -- so a
            // length-percentage of one count is written as both bits, which is
            // what a caller asking "may this be a length" reads.
            int length = 0;
            int time = 0;
            int angle = 0;
            unsigned numerator = 0;   // what the factors that survive were made of
            for (const auto& child : node.children) {
                const bool inverts = child.kind == CalcNode::Invert && child.children.size() == 1u;
                const unsigned m = type_mask(inverts ? child.children.front() : child);
                if (m == 0u) return 0;
                if (m == kNumber) continue;                 // a scalar, or 1 / 2
                const int step = inverts ? -1 : 1;
                if (!inverts) numerator |= m;
                if ((m & ~(kLength | kPercent)) == 0u) length += step;
                else if (m == kTime) time += step;
                else if (m == kAngle) angle += step;
                else return 0;                              // a min() of a time and a length
            }
            if (length < 0 || time < 0 || angle < 0) return 0;
            const int families = (length > 0 ? 1 : 0) + (time > 0 ? 1 : 0) + (angle > 0 ? 1 : 0);
            if (families > 1) return 0;
            if (length > 1 || time > 1 || angle > 1) return 0;
            if (time == 1) return kTime;
            if (angle == 1) return kAngle;
            // The bits a caller reads: a product of percentages is a
            // percentage (`zoom: calc(50% * 2)` is `calc(100%)`), a product of
            // lengths a length, and a length-percentage the two bits.
            if (length == 1) return numerator == 0u ? static_cast<unsigned>(kLength | kPercent) : numerator;
            return kNumber;
        }
    }
    return 0;
}

// A calc() whose parentheses close over the whole text (or none at all).
// A closed text that does not parse is a form both references refuse; an
// unclosed one is Phase 998's recovery, which keeps it.
inline bool parens_balanced(const std::string& text) {
    int depth = 0;
    for (const char c : text) {
        if (c == '(') ++depth;
        else if (c == ')') {
            if (--depth < 0) return false;
        }
    }
    return depth == 0;
}

// Parentheses deeper than the parser reaches (Parser::kMaxDepth). Such a
// text is kept as written: the parser cannot say what it is, and the echo
// gives back what it was given (the deep nest tests/suites pin).
inline bool over_parser_depth(const std::string& text) {
    int depth = 0;
    for (const char c : text) {
        if (c == '(') {
            if (++depth > Parser::kMaxDepth) return true;
        } else if (c == ')') {
            --depth;
        }
    }
    return false;
}

// The body of a folded sum (what sits inside calc()), or false when the value
// is not one the folded form covers (a number an exponent would write).
inline bool folded_body(const Folded& value, std::string& out) {
    if (value.plain.empty() && value.rest.empty()) return false;
    // A coefficient that is not a number this form writes: infinity and NaN
    // (the constants of CSS Values 4 section 12) keep their text as it was
    // written — `calc(infinity * 1px)` reads back as itself in both
    // references, and a folded `inf` would not.
    for (const auto& term : value.plain) {
        if (!std::isfinite(term.second)) return false;
    }
    for (const auto& term : value.rest) {
        if (!std::isfinite(term.coeff)) return false;
    }
    std::string body;
    bool first = true;
    for (const auto& term : value.plain) {
        const double coefficient = term.second == 0.0 ? 0.0 : term.second;   // no -0
        std::string magnitude;
        if (!folded_number(std::fabs(coefficient), magnitude)) return false;
        if (first) {
            if (coefficient < 0.0) body += "-";
        } else {
            body += coefficient < 0.0 ? " - " : " + ";
        }
        body += magnitude + term.first;
        first = false;
    }
    for (const auto& term : value.rest) {
        const double coefficient = term.coeff == 0.0 ? 0.0 : term.coeff;
        std::string magnitude;
        if (!folded_number(std::fabs(coefficient), magnitude)) return false;
        // Snipe: a kept `sign()` with a unit is a product (`5px * sign(1em)`),
        // and a product is a term of a sum in parentheses: Chromium 158 writes
        // `calc(10px + (5px * sign(1em)))`, not `calc(10px + 5px * sign(1em))`.
        const bool product_term = term.text.find(" * ") != std::string::npos;
        const bool lone = first && value.plain.empty() && value.rest.size() == 1;
        const bool bracketed = product_term && !lone;
        if (coefficient == 1.0) {
            if (!first) body += " + ";
            body += bracketed ? "(" + term.text + ")" : term.text;
        } else if (coefficient == -1.0) {
            // A leading minus on a function is refused before this (a unary
            // sign is followed by a number, not by a name); inside a sum the
            // term is written with ` - `.
            if (first) body += bracketed ? "-(" : "-";
            else body += bracketed ? " - (" : " - ";
            body += term.text;
            if (bracketed) body += ")";
        } else {
            // A product is a term of a sum in parentheses, and the whole
            // value without them: `1px + (2 * min(...))`, `2 * min(...)`,
            // `(2 * min(...)) + (3 * max(...))`.
            const std::string product = magnitude + " * " + term.text;
            if (first) {
                if (coefficient < 0.0) body += "-";
                body += lone ? product : "(" + product + ")";
            } else {
                body += coefficient < 0.0 ? " - (" : " + (";
                body += product + ")";
            }
        }
        first = false;
    }
    out = body;
    return true;
}

inline bool linearize(const CalcNode& node, Folded& out);

// A folded value an abs() or a sign() folds over: one whose terms are numbers
// or absolute spaces, so that its value — and therefore its sign — is known
// at declaration time. A relative unit (`4em`), a percentage and a kept
// function are not: Chromium 158 keeps `abs(4em)`, `abs(-50%)` and
// `sign(50%)` whole, and folds `abs(-1px)`, `abs(1px - 3px)` and
// `sign(0px)`.
inline bool is_absolute(const Folded& value) {
    if (!value.rest.empty() || value.plain.empty()) return false;
    for (const auto& term : value.plain) {
        if (!term.first.empty() && term.first != "px" && term.first != "s" && term.first != "deg") {
            return false;
        }
    }
    return true;
}

// abs() and sign() (CSS Values 4 §10.9, §10.10). An argument that is absolute
// folds into its value — abs() the magnitude, sign() the number -1, 0 or 1 —
// and any other stays whole, with its own argument folded.
inline bool abs_sign_term(const CalcNode& node, Folded& out) {
    if (node.children.size() != 1) return false;
    Folded inner;
    if (!linearize(node.children.front(), inner)) return false;
    if (is_absolute(inner)) {
        if (node.function == "abs") {
            for (auto& term : inner.plain) term.second = std::fabs(term.second);
            out = std::move(inner);
            return true;
        }
        // sign() is -1, 0 or 1; a sum of one space has folded into one term.
        const double value = inner.plain.begin()->second;
        out = Folded{Linear{{"", value > 0.0 ? 1.0 : (value < 0.0 ? -1.0 : 0.0)}}, {}};
        return true;
    }
    std::string text;
    if (!folded_body(inner, text)) return false;
    out = Folded{};
    out.rest.push_back({1.0, node.function + "(" + text + ")"});
    return true;
}

// min(), max() or clamp(). Every argument is folded first. When every
// argument is one absolute space, the function is that value; otherwise it
// is kept, with its arguments written in their folded form.
inline bool minmax_term(const CalcNode& node, Folded& out) {
    if (node.children.empty()) return false;
    if (node.function == "clamp" && node.children.size() != 3) return false;
    std::vector<Folded> args;
    std::string space;                 // the one absolute space every argument shares
    bool have_space = false;
    bool all_one = true;
    for (const auto& child : node.children) {
        Folded arg;
        if (!linearize(child, arg)) return false;
        if (all_one) {
            if (!arg.rest.empty() || arg.plain.size() != 1) {
                all_one = false;
            } else {
                const std::string& key = arg.plain.begin()->first;
                if (!key.empty() && key != "px" && key != "s" && key != "deg") {
                    all_one = false;
                } else if (!have_space) {
                    space = key;
                    have_space = true;
                } else if (space != key) {
                    all_one = false;
                }
            }
        }
        args.push_back(std::move(arg));
    }
    if (all_one) {
        auto at = [&space](const Folded& arg) {
            const auto it = arg.plain.find(space);
            return it == arg.plain.end() ? 0.0 : it->second;
        };
        double result = at(args.front());
        if (node.function == "clamp") {
            result = std::min(std::max(at(args[1]), at(args[0])), at(args[2]));
        } else {
            for (const auto& arg : args) {
                const double v = at(arg);
                result = node.function == "min" ? std::min(result, v) : std::max(result, v);
            }
        }
        out = Folded{Linear{{space, result}}, {}};
        return true;
    }
    std::string text = node.function + "(";
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (i) text += ", ";
        std::string arg_text;
        if (!folded_body(args[i], arg_text)) return false;
        text += arg_text;
    }
    text += ")";
    out = Folded{};
    out.rest.push_back({1.0, text});
    return true;
}

inline bool linearize(const CalcNode& node, Folded& out) {
    switch (node.kind) {
        case CalcNode::Number:
            out = Folded{Linear{{"", node.number}}, {}};
            return true;
        case CalcNode::Dimension: {
            std::string key;
            double factor = 0.0;
            if (!folded_unit(node.unit, key, factor)) return false;
            out = Folded{Linear{{key, node.number * factor}}, {}};
            return true;
        }
        case CalcNode::Sum: {
            out = Folded{};
            for (const auto& child : node.children) {
                Folded part;
                if (!linearize(child, part)) return false;
                for (const auto& term : part.plain) out.plain[term.first] += term.second;
                for (auto& term : part.rest) out.rest.push_back(term);
            }
            return true;
        }
        case CalcNode::Negate: {
            if (node.children.empty() || !linearize(node.children.front(), out)) return false;
            for (auto& term : out.plain) term.second = -term.second;
            for (auto& term : out.rest) term.coeff = -term.coeff;
            return true;
        }
        case CalcNode::Product: {
            // The numbers multiply into one coefficient. The one factor that
            // is not a number is either distributed over plain terms (a sum
            // of lengths) or kept whole as a term (a function, or a sum that
            // holds one). Two such factors are a type the references refuse.
            double scalar = 1.0;
            Folded factor;
            bool have_factor = false;
            // A kept sign() is a number (CSS Values 4 §10.10): it multiplies
            // the one length beside it, and the references write that product
            // with the length first — `2em * sign(2em + 1px)`.
            std::vector<std::string> signs;
            for (const auto& child : node.children) {
                if (child.kind == CalcNode::Invert) {
                    Folded inner;
                    if (child.children.size() != 1 ||
                        !linearize(child.children.front(), inner)) return false;
                    if (!is_scalar(inner)) return false;   // 1 / length: the types refuse it
                    const double divisor = scalar_of(inner);
                    if (divisor == 0.0) return false;      // Phase 1057 keeps it as written
                    scalar /= divisor;
                    continue;
                }
                Folded part;
                if (!linearize(child, part)) return false;
                if (is_scalar(part)) {
                    scalar *= scalar_of(part);
                    continue;
                }
                if (part.plain.empty() && part.rest.size() == 1 && part.rest[0].coeff == 1.0 &&
                    part.rest[0].text.compare(0, 5, "sign(") == 0) {
                    signs.push_back(part.rest[0].text);
                    continue;
                }
                if (have_factor) return false;             // two lengths: the types refuse it
                factor = std::move(part);
                have_factor = true;
            }
            if (!signs.empty()) {
                std::string sign_text;
                for (const auto& sign : signs) {
                    if (!sign_text.empty()) sign_text += " * ";
                    sign_text += sign;
                }
                if (!have_factor) {
                    out = Folded{};
                    out.rest.push_back({scalar, sign_text});
                    return true;
                }
                // One length times one sign(): `2em * sign(...)`, and a
                // scalar folds into the length's own coefficient, the way
                // Chromium folds `2 * (sign(1em) * 5px)` to `10px * sign(1em)`.
                if (signs.size() != 1 || !factor.rest.empty() || factor.plain.size() != 1) return false;
                std::string body;
                {
                    const auto& only = *factor.plain.begin();
                    std::string magnitude;
                    const double product = only.second * scalar;
                    if (product == 0.0) return false;
                    if (!folded_number(std::fabs(product), magnitude)) return false;
                    if (product < 0.0) magnitude.insert(magnitude.begin(), '-');
                    body = magnitude + only.first;
                }
                out = Folded{};
                out.rest.push_back({1.0, body + " * " + sign_text});
                return true;
            }
            if (!have_factor) {
                out = Folded{Linear{{"", scalar}}, {}};
                return true;
            }
            if (scalar == 1.0) {
                out = std::move(factor);                   // a coefficient of one is no product
                return true;
            }
            if (factor.rest.empty()) {
                for (auto& term : factor.plain) term.second *= scalar;
                out = std::move(factor);                   // distributed over the plain terms
                return true;
            }
            if (factor.plain.empty() && factor.rest.size() == 1) {
                out = Folded{};
                out.rest.push_back({scalar * factor.rest[0].coeff, factor.rest[0].text});
                return true;
            }
            std::string body;
            if (!folded_body(factor, body)) return false;
            out = Folded{};
            out.rest.push_back({scalar, "(" + body + ")"});
            return true;
        }
        case CalcNode::Invert:
            return false;   // a bare 1 / x: the types refuse it, 1057 keeps the zero
        case CalcNode::Function:
            if (node.function == "calc") {
                if (node.children.size() != 1) return false;
                return linearize(node.children.front(), out);
            }
            if (node.function == "min" || node.function == "max" || node.function == "clamp") {
                return minmax_term(node, out);
            }
            if (node.function == "abs" || node.function == "sign") {
                return abs_sign_term(node, out);
            }
            return false;
    }
    return false;
}

// The functions a folded value may contain: calc(), min(), max() and clamp().
inline bool only_math_functions(const CalcNode& node) {
    if (node.kind == CalcNode::Function && node.function != "calc" && node.function != "min" &&
        node.function != "max" && node.function != "clamp" && node.function != "abs" &&
        node.function != "sign") {
        return false;
    }
    for (const auto& child : node.children) {
        if (!only_math_functions(child)) return false;
    }
    return true;
}

// `+` and `-` are operators only between two values with a space on each
// side. A sign that starts a value is followed by a number, never by `(`.
// The exponent of a number (`1e-2px`) is not an operator.
inline bool operator_spacing_ok(const std::string& text) {
    auto space = [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f'; };
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c != '+' && c != '-') continue;
        if (i >= 2 && (text[i - 1] == 'e' || text[i - 1] == 'E') &&
            std::isdigit(static_cast<unsigned char>(text[i - 2])) && i + 1 < text.size() &&
            std::isdigit(static_cast<unsigned char>(text[i + 1]))) {
            continue;   // an exponent: 1e-2
        }
        std::size_t before = i;
        while (before > 0 && space(text[before - 1])) --before;
        std::size_t after = i + 1;
        while (after < text.size() && space(text[after])) ++after;
        const bool unary = before == 0 || std::strchr("(,*/+-", text[before - 1]) != nullptr;
        if (unary) {
            // A sign is part of the number that follows it, with no space
            // between: `+1px` is a number, and `+ 1px` or `- 2` is no term.
            // An identifier may follow it too — the constants of CSS Values 4
            // section 12 (`calc(-infinity * 1px)`); what is not a constant is
            // refused by the parser, which is where the verdict comes from.
            if (i + 1 >= text.size()) return false;
            const char next = text[i + 1];
            if (!std::isdigit(static_cast<unsigned char>(next)) && next != '.' &&
                !std::isalpha(static_cast<unsigned char>(next)) && next != '_') {
                return false;
            }
            continue;
        }
        if (!(before < i && after > i + 1)) return false;   // binary: a space each side
    }
    return true;
}

} // namespace calc_detail

// The computed value of a math function in an `<integer>` slot (CSS Values 4
// §10.1: a math function stands wherever a number or an integer may, and an
// `<integer>` is resolved at computed-value time). Chromium 158 rounds half up
// — `calc(2.5)` computes to 3, `calc(-0.5)` to 0, `calc(-2.5)` to -2 — and the
// property then clamps the number to its own range, which is the caller's.
// False when `text` is not a calculation this engine can read: one whose `+` or
// `-` has no spaces (Chromium 158 refuses `calc( 1+2 )`), one that makes a
// length, and one waiting on a `var()` or an `env()`.
inline bool calc_integer_round(const std::string& text, double& out) {
    if (!calc_detail::operator_spacing_ok(text)) return false;
    CalcTriple value;
    if (!calc_eval_text(text, CalcContext{}, value)) return false;
    if (value.dimension) return false;
    out = std::floor(value.number + 0.5);
    return std::isfinite(out);
}

// Whether a calculation divides one length-percentage by another. Such a
// declaration's *value* is the ratio as a number, but its *text* keeps the
// division: Chromium 158 reads `zoom: calc(2px / 1em)` back as written and
// computes `0.125`, and writes `calc(2px / 1px + 1)` with the product in
// parentheses, where a plain `calc(1 + 2)` is folded to `calc(3)` (Phase 1463).
// The callers that write a declaration back keep the text as written when this
// holds rather than folding the number the ratio makes.
inline bool has_dimension_quotient(const CalcNode& node) {
    if (node.kind == CalcNode::Product) {
        bool typed = false;
        bool divisor = false;
        for (const auto& child : node.children) {
            if (child.kind == CalcNode::Invert && child.children.size() == 1u &&
                calc_classify(child.children.front()) == 1) {
                divisor = true;
            } else if (calc_classify(child) == 1) {
                typed = true;
            }
        }
        if (typed && divisor) return true;
    }
    for (const auto& child : node.children) {
        if (has_dimension_quotient(child)) return true;
    }
    return false;
}

// The same question of a text: whether the calculation it holds divides one
// length-percentage by another. False for a text that does not parse.
inline bool calc_keeps_dimension_quotient(const std::string& text) {
    CalcNode root;
    return calc_parse(text, root) && has_dimension_quotient(root);
}

// The folded canonical form of `text` (a calc(), or a min(), max() or clamp()
// that is the whole value), when it is one the folded form covers; see the
// header above. Returns false, and leaves `out` alone, for anything else.
// `require_length` is for a caller that wants a length: a time, an angle or
// a number is refused there (`width: calc(1s)`), and the same value is
// written for a caller that wants a time.
// A body that is one function call and nothing else: `min(1px, 2em)`,
// `abs(4em)`, `sign(50%)`. Chromium 158 writes such a value without its
// calc(); a product that begins with a number or a length (`2 * abs(4em)`,
// `2em * sign(4em)`) it writes inside one.
inline bool single_call_body(const std::string& body) {
    if (body.size() < 3 || body.back() != ')') return false;
    const std::size_t open = body.find('(');
    if (open == std::string::npos || open == 0 || open + 1 >= body.size()) return false;
    for (std::size_t i = 0; i < open; ++i) {
        const char c = body[i];
        if (!std::isalpha(static_cast<unsigned char>(c)) && c != '-') return false;
    }
    int depth = 0;
    for (std::size_t i = open; i < body.size(); ++i) {
        if (body[i] == '(') ++depth;
        else if (body[i] == ')') {
            if (--depth == 0) return i + 1 == body.size();
        }
    }
    return false;
}

// `abs()` and `sign()` have a different declaration echo in a number slot:
// a static argument folds, a relative/percentage argument stays whole, and a
// top-level call loses its calc(). Unlike the length fold above, a bare
// scalar is valid here and is written inside calc(). The caller decides which
// result types its property accepts; this only serializes a well-typed tree.
inline bool canonicalize_number_abs_sign(const std::string& text, std::string& out) {
    CalcNode root;
    if (!calc_parse(text, root) || !calc_detail::only_math_functions(root) ||
        !calc_detail::operator_spacing_ok(text)) return false;
    const auto has_call = [](auto&& self, const CalcNode& node) -> bool {
        if (node.kind == CalcNode::Function && (node.function == "abs" || node.function == "sign")) return true;
        for (const auto& child : node.children) if (self(self, child)) return true;
        return false;
    };
    if (!has_call(has_call, root) || calc_detail::type_mask(root) == 0) return false;
    // A typed quotient stays in the text (Chromium 158); terms outside it
    // still serialize normally, e.g. calc(2 * sign(1s / 2s)).
    if (has_dimension_quotient(root)) {
        out = canonicalize_calc(text);
        return true;
    }
    calc_detail::Folded value;
    if (!calc_detail::linearize(root, value)) {
        out = canonicalize_calc(text);
        return true;
    }
    if (calc_detail::is_scalar(value)) {
        const double scalar = calc_detail::scalar_of(value);
        if (!std::isfinite(scalar)) return false;
        out = "calc(" + calc_num_text(scalar) + ")";
        return true;
    }
    std::string body;
    if (!calc_detail::folded_body(value, body)) {
        out = canonicalize_calc(text);
        return true;
    }
    if (value.plain.empty() && value.rest.size() == 1 && value.rest[0].coeff == 1.0 &&
        single_call_body(body)) out = body;
    else out = "calc(" + body + ")";
    return true;
}

inline bool canonicalize_calc_folded(const std::string& text, std::string& out,
                                     bool require_length = false) {
    CalcNode root;
    if (!calc_parse(text, root)) return false;
    const bool is_calc = root.kind == CalcNode::Function && root.function == "calc" && root.children.size() == 1;
    const bool is_minmax = root.kind == CalcNode::Function &&
                           (root.function == "min" || root.function == "max" || root.function == "clamp");
    if (!is_calc && !is_minmax) return false;      // one calc(), or one min()/max()/clamp()
    if (!calc_detail::only_math_functions(root)) return false;
    if (!calc_detail::operator_spacing_ok(text)) return false;
    const unsigned mask = calc_detail::type_mask(root);
    if (mask == 0) return false;
    if (require_length && (mask & ~(calc_detail::kLength | calc_detail::kPercent)) != 0) {
        return false;
    }
    // A division of one length-percentage by another is kept as written: the
    // folded form has no term for it, and the references do not fold it.
    if (has_dimension_quotient(root)) return false;
    calc_detail::Folded value;
    if (!calc_detail::linearize(root, value)) return false;
    if (value.rest.empty() && calc_detail::is_scalar(value)) return false;   // a bare number
    std::string body;
    if (!calc_detail::folded_body(value, body)) return false;
    // A value that is one function call is written without a calc():
    // `min(1px, 2em)`, `abs(4em)`, `sign(50%)`.
    if (value.plain.empty() && value.rest.size() == 1 && value.rest[0].coeff == 1.0 &&
        single_call_body(body)) {
        out = body;
    } else {
        out = "calc(" + body + ")";
    }
    return true;
}

// A calculation that divides one length by another: a number in both
// references. They refuse it where a length is wanted (`width: calc(10px /
// 2em)`) and keep it where a number is taken (`line-height: calc(10px /
// 2em)` reads back as written, measured in Chromium 158 and jsdom 31.0.0).
inline bool length_over_length(const CalcNode& node) {
    const auto is_length = [](const std::string& unit) {
        std::string key;
        double scale = 0.0;
        if (!calc_detail::folded_unit(unit, key, scale)) return false;
        return key != "%" && key != "s" && key != "deg";   // not a percentage, time or angle
    };
    if (node.kind == CalcNode::Function && node.function == "calc" && node.children.size() == 1) {
        return length_over_length(node.children.front());
    }
    if (node.kind != CalcNode::Product) return false;
    bool length = false;                                 // a length alongside
    bool divided = false;                                // 1 / a length
    for (const auto& factor : node.children) {
        if (factor.kind == CalcNode::Number) continue;    // a scalar alongside
        if (factor.kind == CalcNode::Dimension) {
            if (!is_length(factor.unit)) return false;
            length = true;
        } else if (factor.kind == CalcNode::Invert && factor.children.size() == 1 &&
                   factor.children.front().kind == CalcNode::Dimension &&
                   is_length(factor.children.front().unit)) {
            divided = true;
        } else {
            return false;
        }
    }
    return length && divided;
}

// A calc() both references refuse as a value of a length: closed but not
// parseable, or of a type a length may not have (a number, a time, an angle,
// two lengths multiplied, a min() of a number and a length). Anything else —
// var(), a division by zero, a number an exponent would write, abs() — is
// not this verdict, and the caller keeps the text.
inline bool calc_refused(const std::string& text) {
    if (!calc_detail::operator_spacing_ok(text)) return true;
    CalcNode root;
    if (!calc_parse(text, root)) {
        if (!calc_detail::parens_balanced(text)) return false;   // unclosed: 998 keeps it
        if (calc_detail::over_parser_depth(text)) return false;  // past the parser: kept as written
        return true;                                             // closed and unparsable
    }
    if (!calc_detail::only_math_functions(root)) return false;
    const unsigned mask = calc_detail::type_mask(root);
    if (mask == 0) return true;
    return (mask & ~(calc_detail::kLength | calc_detail::kPercent)) != 0;
}

} // namespace litebird
