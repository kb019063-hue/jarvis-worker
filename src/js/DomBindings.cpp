// The core of the DOM bindings: realms, interface prototypes, the object of
// a node, DOMException and the conversions everything else uses. See
// DomBindings.hpp for the design.

#include "litebird/js/DomBindings.hpp"
#include "litebird/js/DomLive.hpp"
#include "litebird/dom/ProcessingInstruction.hpp"
#include "litebird/dom/TreeWalk.hpp"
#include "litebird/xml/XmlDom.hpp"
#include "litebird/dom/CustomElementRegistry.hpp"

#include <cmath>
#include <deque>
#include <limits>
#include <mutex>

namespace litebird {
namespace dom {

// Media Queries 4 §3, in one evaluator for every reader (Phase 857):
// `window.matchMedia` and the stylesheet's `media` list the cascade asks.
// The window it asks is the page's own — the realm's viewport, the
// start-up screen only where there is no realm (the landing watch's
// second matrix, 8 December 2026: Chromium answers the page's window, and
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
// feature the evaluator did not know matched).
bool evaluate_media_query(const std::string& query, const Document* doc, bool hover_is_none) {
    // The window the page asks about: the given document's (or active realm's)
    // viewport where there is one, the start-up screen where there is not.
    // The device size comes from the root ancestor viewport (the top-level
    // browsing context), so nested iframes see the screen rather than their own box.
    double window_w = 1024.0;
    double window_h = 768.0;
    double device_w = 1024.0;
    double device_h = 768.0;
    const Document* target_doc = doc;
    if (!target_doc) {
        Realm& realm = current_realm();
        if (realm.alive && realm.document) target_doc = realm.document.get();
    }
    if (target_doc) {
        window_w = target_doc->viewport_width();
        window_h = target_doc->viewport_height();
        device_w = target_doc->device_width();
        device_h = target_doc->device_height();
    }
    const double k_window_w = window_w;
    const double k_window_h = window_h;
    const double k_device_w = device_w;
    const double k_device_h = device_h;
    const double k_dppx = 1.0;                        // a 96 dpi screen
    const double k_ratio = (window_w == 0.0 && window_h == 0.0)
                               ? -1.0
                               : (window_h > 0.0 ? window_w / window_h : std::numeric_limits<double>::infinity());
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
        const std::string text = strip_ascii_space(raw);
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
        const std::string text = strip_ascii_space(raw);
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
        const std::string w_text = strip_ascii_space(text.substr(0, slash));
        const std::string h_text = strip_ascii_space(text.substr(slash + 1));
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
        const std::string text = strip_ascii_space(raw);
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
        const std::string text = strip_ascii_space(raw);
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
        std::string name = ascii_lower(strip_ascii_space(raw_name));
        // The -webkit device-pixel-ratio family: the prefix stands before
        // the min- and max- the bare name is read through.
        if (name.rfind("-webkit-", 0) == 0) name = name.substr(8);
        const std::string value = strip_ascii_space(raw_value);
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
        const std::string text = strip_ascii_space(inner);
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
                if (strip_ascii_space(value).empty()) return MediaAnswer::Unknown;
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
                    return MediaAnswer::Unknown;
                }
                less_than = (op == "<" || op == "<=");
                equality = (op == "=");
                inclusive = (op == "=" || op == "<=" || op == ">=");
                const std::string left = strip_ascii_space(text.substr(0, op_at));
                const std::string after = strip_ascii_space(text.substr(op_end));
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
                        return MediaAnswer::Unknown;
                    }
                    const bool less_than2 = (op2 == "<" || op2 == "<=");
                    const bool inclusive2 = (op2 == "<=" || op2 == ">=");
                    if (less_than != less_than2) return MediaAnswer::Unknown;
                    const std::string name = ascii_lower(strip_ascii_space(after.substr(0, op2_at)));
                    if (!range_value(name, actual)) return MediaAnswer::Unknown;
                    // One value on each side of the name, each operator its
                    // own direction and inclusiveness: the first operator
                    // has the name on its right, the second on its left.
                    const std::string high_side = strip_ascii_space(after.substr(op2_end));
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
            first = (type == "all" || type == "screen") ? MediaAnswer::True : MediaAnswer::False;
        } else {
            if (modifier_only) c.failed = true;   // `only (color)` is not a query
            first = eval_group_inner(read_group(c));
        }
        if (modifier_not && !type_form) first = negate(first);

        // The conjunctions: `and` groups first, then `or` groups — an `and`
        // after an `or` began does not parse, and nothing but those two may
        // follow.
        MediaAnswer acc = first;
        bool or_phase = false;
        std::vector<MediaAnswer> ors;
        while (!c.at_end()) {
            // An operand may carry its own `not`, before its group: `screen
            // and not (monochrome)` is screen and (not (monochrome)).
            auto operand = [&]() -> MediaAnswer {
                if (!c.peek('(') && c.keyword("not")) {
                    return negate(eval_group_inner(read_group(c)));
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
                ors.push_back(eval_group_inner(read_group(c)));
            } else {
                c.failed = true;
                break;
            }
        }
        for (const MediaAnswer o : ors) acc = combine_or(acc, o);
        if (modifier_not && type_form) acc = negate(acc);
        if (c.failed) return MediaAnswer::False;
        return acc;
    };

    // The comma list: any of its alternatives matching is the list matching
    // (an empty query matches everything; an empty alternative is `not all`).
    const std::string trimmed = strip_ascii_space(query);
    if (trimmed.empty()) return true;
    std::size_t start = 0;
    int depth = 0;
    bool any = false;
    for (std::size_t j = 0; j <= trimmed.size(); ++j) {
        if (j == trimmed.size() || (trimmed[j] == ',' && depth == 0)) {
            const std::string alternative = strip_ascii_space(trimmed.substr(start, j - start));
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
// The text of a media query list
// ---------------------------------------------------------------------------
//
// What a `MediaList` and a `MediaQueryList` read back: CSSOM §4.2's
// "serialize a media query list", which is the list the page gets when it asks
// for `mediaText`, `matchMedia(q).media` or a `@media` rule's prelude. The
// evaluator above answers whether a list matches; this answers what it says,
// and the two are asked of the same grammar so a query the engine cannot match
// does not read back as one it could — a query that does not parse is
// `not all` (Media Queries 4 §3.1), as is an empty alternative of a list.

namespace {

/// One token of a media query's text at the top level: a word (a media type,
/// or one of the keywords) or a group, whose text is what stood between its
/// parentheses. `open` is how many `(` the group's text left unclosed where
/// the text ended, which is a group a browser closes there rather than
/// refusing: `screen and (min-width: 100px` is that query.
struct MediaToken {
    bool group{false};
    std::string text;
    int open{0};
};

/// The tokens of one alternative, or `false` when the text holds something no
/// media query can: a `)` nothing opened, or a character outside a word (a
/// `@`, a `;`, a stray `:` at the top level). The comma list is split before
/// this; what is left here is one query.
bool media_query_tokens(const std::string& text, std::vector<MediaToken>& out) {
    std::size_t i = 0;
    const auto space = [](char c) {
        return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
    };
    while (i < text.size()) {
        if (space(text[i])) { ++i; continue; }
        if (text[i] == '(') {
            MediaToken token;
            token.group = true;
            int depth = 1;
            std::size_t j = i + 1;
            while (j < text.size()) {
                if (text[j] == '(') ++depth;
                else if (text[j] == ')') {
                    --depth;
                    if (depth == 0) break;
                }
                ++j;
            }
            token.text = text.substr(i + 1, j - i - 1);
            if (depth > 0) token.open = depth;      // the text ended inside it
            out.push_back(std::move(token));
            i = depth > 0 ? text.size() : j + 1;
            continue;
        }
        if (text[i] == ')') return false;           // a `)` nothing opened
        MediaToken token;
        std::size_t j = i;
        while (j < text.size() && !space(text[j]) && text[j] != '(' && text[j] != ')') {
            const char c = text[j];
            const bool word_char = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                                   (c >= '0' && c <= '9') || c == '-' || c == '_';
            if (!word_char) return false;
            ++j;
        }
        token.text = text.substr(i, j - i);
        out.push_back(std::move(token));
        i = j;
    }
    return true;
}

/// Whether one alternative is a media query the grammar takes (Media Queries 4
/// §3): a type — with `not` or `only` before it — and then any number of
/// `and <group>`; or a condition, which is `not` and a group, or a group and
/// then any number of `and`/`or` and groups. The type is a word the keywords
/// do not claim, and `only` must have one: `only (width)` is no query, which
/// Chromium 158 serialises `not all`.
bool media_query_parses(const std::vector<MediaToken>& tokens) {
    const auto keyword = [&](std::size_t i, const char* word) {
        return i < tokens.size() && !tokens[i].group && ascii_lower(tokens[i].text) == word;
    };
    const auto is_type = [&](std::size_t i) {
        if (i >= tokens.size() || tokens[i].group) return false;
        const std::string word = ascii_lower(tokens[i].text);
        return word != "not" && word != "only" && word != "and" && word != "or";
    };
    /// `not`? and a group: what may follow an `and`, an `or` or a type.
    const auto take_term = [&](std::size_t& i) {
        if (keyword(i, "not")) ++i;
        if (i >= tokens.size() || !tokens[i].group) return false;
        ++i;
        return true;
    };
    std::size_t i = 0;
    if (tokens.empty()) return false;
    if (keyword(0, "not") || keyword(0, "only")) {
        const bool negated = keyword(0, "not");
        ++i;
        // `not (width)` is a condition and not a negated type; everything else
        // must be a type.
        if (negated && i < tokens.size() && tokens[i].group) {
            ++i;
        } else {
            if (!is_type(i)) return false;
            ++i;
        }
    } else if (is_type(0)) {
        ++i;
    } else if (!tokens[0].group) {
        return false;                    // `and (width)`, `or ...`
    } else {
        ++i;
    }
    while (i < tokens.size()) {
        const bool join = keyword(i, "and") || keyword(i, "or");
        if (!join) return false;         // `screen screen`, `(a) (b)`
        ++i;
        if (!take_term(i)) return false; // `all and`, `screen and`
    }
    return true;
}

/// Whether `raw_name` is a media feature this engine evaluates. A group
/// holding anything else is `<general-enclosed>` to Chromium, and is read back
/// as the text it was written as (`(bogus)`, `(foo:"a:b")`, `( foo : x )`).
bool media_feature_known(const std::string& raw_name) {
    std::string name = ascii_lower(strip_ascii_space(raw_name));
    if (name.rfind("-webkit-", 0) == 0) name = name.substr(8);
    if (name.rfind("min-", 0) == 0 || name.rfind("max-", 0) == 0) name = name.substr(4);
    for (const char* known :
         {"any-hover", "any-pointer", "aspect-ratio", "block-size", "color", "color-gamut", "color-index",
          "device-aspect-ratio", "device-height", "device-pixel-ratio", "device-width", "display-mode",
          "dynamic-range", "environment-blending", "forced-colors", "grid", "height", "hover", "inline-size",
          "inverted-colors", "monochrome", "orientation", "overflow-block", "overflow-inline", "pointer",
          "prefers-color-scheme", "prefers-contrast", "prefers-reduced-motion",
          "prefers-reduced-transparency", "resolution", "scan", "scripting", "update", "video-dynamic-range",
          "width"}) {
        if (name == known) return true;
    }
    return false;
}

/// The text of a group Chromium holds as `<general-enclosed>`: one that opens
/// with a name this engine does not know as a feature.
bool media_group_general_enclosed(const std::string& text) {
    const std::string trimmed = strip_ascii_space(text);
    if (trimmed.empty() || trimmed.find('(') != std::string::npos) return false;
    const auto colon = trimmed.find(':');
    const std::string name = strip_ascii_space(colon == std::string::npos ? trimmed : trimmed.substr(0, colon));
    return !name.empty() && !media_feature_known(name);
}

/// Whether `text` writes a keyword as a function — `and(`, `or(`, `not(`,
/// `only(` with no space before the parenthesis. CSS holds that as one function
/// token and not the keyword, so the query around it is no query:
/// `(min-width:1px)and(max-width:9px)` is `not all` in Chromium 158, while a
/// group that holds one is `<general-enclosed>` and keeps its text. With
/// `top_level` only the text outside any group is looked at.
bool media_text_has_keyword_function(const std::string& text, bool top_level) {
    int depth = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '(') {
            ++depth;
            continue;
        }
        if (c == ')') {
            if (depth > 0) --depth;
            continue;
        }
        if (top_level && depth > 0) continue;
        if (i + 1 >= text.size() || text[i + 1] != '(') continue;
        std::size_t start = i;
        const auto word_char = [](char w) {
            return (w >= 'a' && w <= 'z') || (w >= 'A' && w <= 'Z') || (w >= '0' && w <= '9') || w == '-' || w == '_';
        };
        while (start > 0 && word_char(text[start - 1])) --start;
        const std::string word = ascii_lower(text.substr(start, i - start + 1));
        if (word == "and" || word == "or" || word == "not" || word == "only") return true;
    }
    return false;
}

/// `text` lowercased, with one space wherever whitespace stands and none at
/// either end.
std::string media_collapsed(const std::string& text) {
    std::string out;
    bool space = false;
    for (const char c : text) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f') {
            space = !out.empty();
            continue;
        }
        if (space) {
            out += ' ';
            space = false;
        }
        out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

/// Every colon a feature is written with is spaced on one side, nested groups'
/// included: `((min-width:100px) and (max-width:900px))` is
/// `((min-width: 100px) and (max-width: 900px))`. A colon inside a string is
/// the string's.
std::string media_space_colons(const std::string& text) {
    std::string out;
    char quote = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (quote) {
            out += c;
            if (c == quote) quote = 0;
            continue;
        }
        if (c == '"' || c == '\'') {
            quote = c;
            out += c;
            continue;
        }
        if (c != ':') {
            out += c;
            continue;
        }
        while (!out.empty() && out.back() == ' ') out.pop_back();
        out += ": ";
        while (i + 1 < text.size() && text[i + 1] == ' ') ++i;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

std::string media_group_content(const std::string& text);

/// One token as a browser writes it back.
std::string media_token_text(const MediaToken& token) {
    if (!token.group) return ascii_lower(token.text);
    return "(" + media_group_content(token.text) + ")";
}

/// What stands between a group's parentheses as a browser writes it back: a
/// feature, with its colon spaced; a condition, its groups read the same way
/// and one space between them; or, for a group Chromium cannot read, the text
/// as it was written.
std::string media_group_content(const std::string& text) {
    if (media_group_general_enclosed(text) || media_text_has_keyword_function(text, false)) return text;
    if (text.find('(') == std::string::npos) return media_space_colons(media_collapsed(text));
    std::vector<MediaToken> tokens;
    if (!media_query_tokens(text, tokens) || tokens.empty()) return media_space_colons(media_collapsed(text));
    std::string out;
    for (const MediaToken& token : tokens) {
        if (!out.empty()) out += ' ';
        out += media_token_text(token);
    }
    return out;
}

/// One alternative as a browser writes it back: lowercased, one space where
/// whitespace stands, a feature's colon written `feature: value` (Chromium 158
/// and jsdom 31 answer `  SCREEN ,  print and (orientation:landscape)  ` as
/// `screen, print and (orientation: landscape)`), a media type of `all` left
/// out when a condition follows it (`all and (min-width: 1px)` is
/// `(min-width: 1px)`), a group left open closed where the text ends
/// (`((width)` is `((width))`), and a query the grammar does not take written
/// `not all`.
std::string serialize_media_query_alternative(const std::string& raw) {
    std::vector<MediaToken> tokens;
    if (!media_query_tokens(raw, tokens) || !media_query_parses(tokens)) return "not all";
    if (media_text_has_keyword_function(raw, true)) return "not all";

    // `all` before a condition says nothing and is not written.
    std::size_t first = 0;
    if (tokens.size() > 1 && !tokens[0].group && ascii_lower(tokens[0].text) == "all" &&
        !tokens[1].group && ascii_lower(tokens[1].text) == "and") {
        first = 2;
    }
    std::string out;
    for (std::size_t i = first; i < tokens.size(); ++i) {
        if (!out.empty()) out += ' ';
        out += media_token_text(tokens[i]);
    }
    return out;
}

}  // namespace

std::vector<std::string> serialize_media_query_list_items(const std::string& raw) {
    std::vector<std::string> out;
    // A CSS comment is whitespace wherever whitespace stands and one the text
    // ends inside is whitespace to the end — the evaluator reads it so, and a
    // list that is only a comment is no list at all (`matchMedia('/*x*\/')`
    // answers `''` in Chromium 158). A string's own `/*` is the string's.
    std::string text;
    char quote = 0;
    for (std::size_t i = 0; i < raw.size();) {
        if (quote) {
            text += raw[i];
            if (raw[i] == quote) quote = 0;
            ++i;
            continue;
        }
        if (raw[i] == '"' || raw[i] == '\'') {
            quote = raw[i];
            text += raw[i++];
            continue;
        }
        if (raw[i] == '/' && i + 1 < raw.size() && raw[i + 1] == '*') {
            const std::size_t end = raw.find("*/", i + 2);
            text += ' ';
            i = end == std::string::npos ? raw.size() : end + 2;
            continue;
        }
        text += raw[i++];
    }
    // Nothing is no list at all: `mediaText = ''`, `' '` and `'/*x*\/'` all
    // read back `''` with a length of 0.
    if (strip_ascii_space(text).empty()) return out;
    // The alternatives are split on the commas at the top level only: a comma
    // inside a group is the group's own.
    std::vector<std::string> alternatives;
    std::string current;
    int depth = 0;
    for (const char c : text) {
        if (c == '(') ++depth;
        else if (c == ')' && depth > 0) --depth;
        if (c == ',' && depth == 0) {
            alternatives.push_back(current);
            current.clear();
            continue;
        }
        current += c;
    }
    alternatives.push_back(current);
    // A list written with two commas holds three: `,` is `not all, not all`,
    // and `screen,,print` is `screen, not all, print` (Chromium 158).
    for (const std::string& alternative : alternatives) out.push_back(serialize_media_query_alternative(alternative));
    return out;
}

std::string serialize_media_query_list(const std::string& text) {
    std::string out;
    for (const std::string& item : serialize_media_query_list_items(text)) {
        if (!out.empty()) out += ", ";
        out += item;
    }
    return out;
}

// ---------------------------------------------------------------------------
// The table of interfaces
// ---------------------------------------------------------------------------

namespace {

struct Registry {
    std::unordered_map<std::string, InterfaceDef> interfaces;
    std::unordered_map<std::string, std::string> aliases;
};

Registry& registry() {
    // A worker can make DOM interfaces while process teardown is joining other
    // workers. Keep this process-wide registry alive for the process lifetime,
    // as Heap::default_heap() does, instead of depending on static-destruction
    // order for its maps.
    static auto* s_registry = new Registry();
    return *s_registry;
}

void setup_dom_exception(Iface& I);
JsValue construct_dom_exception(Realm& realm, const InterfaceDef&, Args args, const JsValue* derived);

void ensure_registered() {
    static std::once_flag once;
    std::call_once(once, [] {
        register_interface({"DOMException", nullptr, setup_dom_exception, construct_dom_exception, 0, nullptr});
        register_event_interfaces();
        register_node_interfaces();
        register_collection_interfaces();
        register_element_interfaces();
        register_style_interfaces();
        register_document_interfaces();
        register_traversal_interfaces();
        register_html_interfaces();
        register_form_interfaces();
        register_file_interfaces();
        register_crypto_interfaces();
        register_url_interfaces();
        register_observer_interfaces();
        register_window_interfaces();
    });
}

} // namespace

void register_interface(const InterfaceDef& def) {
    registry().interfaces[def.name] = def;
    if (def.alias) registry().aliases[def.alias] = def.name;
}

const InterfaceDef* find_interface(const std::string& name) {
    ensure_registered();
    auto it = registry().interfaces.find(name);
    return it == registry().interfaces.end() ? nullptr : &it->second;
}

const InterfaceDef* find_interface_or_alias(const std::string& name) {
    if (const InterfaceDef* def = find_interface(name)) return def;
    auto it = registry().aliases.find(name);
    return it == registry().aliases.end() ? nullptr : find_interface(it->second);
}

// ---------------------------------------------------------------------------
// Realms
// ---------------------------------------------------------------------------

namespace {

// Realms are never freed. Every function made for a realm points at it, and
// such a function can outlive its interpreter (the heap is shared by the
// process and collected later). A realm that has ended is an empty shell.
struct RealmTable {
    std::mutex mutex;
    std::deque<std::unique_ptr<Realm>> all;
    std::unordered_map<uint64_t, Realm*> live;
    uint64_t next_id{1};
};

RealmTable& realm_table() {
    static RealmTable* s_table = new RealmTable();      // see Heap::default_heap: never destroyed
    return *s_table;
}

thread_local uint64_t t_last_realm_id = 0;
thread_local Realm* t_last_realm = nullptr;

void trace_wrapper(Heap& heap, JsObject& cell);
void release_wrapper(JsObject& cell);
void install_tree_hooks();

} // namespace

Realm& realm_of(JsIntrinsics& intrinsics) {
    if (intrinsics.dom_realm) return *static_cast<Realm*>(intrinsics.dom_realm);
    ensure_registered();
    RealmTable& table = realm_table();
    std::lock_guard<std::mutex> lock(table.mutex);
    auto realm = std::make_unique<Realm>();
    realm->id = table.next_id++;
    realm->intrinsics = &intrinsics;
    Realm* raw = realm.get();
    table.live[raw->id] = raw;
    table.all.push_back(std::move(realm));
    intrinsics.dom_realm = raw;
    if (!JsObject::trace_dom_node) {
        JsObject::trace_dom_node = &trace_wrapper;
        JsObject::release_dom_node = &release_wrapper;
        install_tree_hooks();
    }
    return *raw;
}

Realm& current_realm() {
    return realm_of(JsIntrinsics::get());
}

Realm* find_realm(uint64_t id) {
    if (id == 0) return nullptr;
    if (id == t_last_realm_id && t_last_realm && t_last_realm->alive) return t_last_realm;
    RealmTable& table = realm_table();
    std::lock_guard<std::mutex> lock(table.mutex);
    auto it = table.live.find(id);
    if (it == table.live.end()) return nullptr;
    t_last_realm_id = id;
    t_last_realm = it->second;
    return it->second;
}

std::vector<Realm*> live_realms() {
    RealmTable& table = realm_table();
    std::lock_guard<std::mutex> lock(table.mutex);
    std::vector<Realm*> out;
    out.reserve(table.live.size());
    for (const auto& entry : table.live) {
        if (entry.second && entry.second->alive) out.push_back(entry.second);
    }
    return out;
}

Realm* realm_if_any(const Node& node) {
    if (node.script_object()) {
        if (Realm* realm = find_realm(node.script_realm())) return realm;
    }
    if (node.is_document()) {
        return find_realm(static_cast<const Document&>(node).browsing_realm_id());
    }
    if (auto owner = node.owner_document()) {
        if (Realm* realm = find_realm(owner->browsing_realm_id())) return realm;
        if (owner->script_object()) return find_realm(owner->script_realm());
    }
    return nullptr;
}

Realm& realm_for_node(const Node& node) {
    if (Realm* realm = realm_if_any(node)) return *realm;
    return current_realm();
}

void shutdown_realm(JsIntrinsics& intrinsics) {
    if (!intrinsics.dom_realm) return;
    Realm* realm = static_cast<Realm*>(intrinsics.dom_realm);
    intrinsics.dom_realm = nullptr;
    {
        RealmTable& table = realm_table();
        std::lock_guard<std::mutex> lock(table.mutex);
        table.live.erase(realm->id);
    }
    if (t_last_realm == realm) {
        t_last_realm = nullptr;
        t_last_realm_id = 0;
    }
    realm->alive = false;
    if (realm->document) discard_canvas_document(*realm->document);
    // Everything the realm held is let go. The objects themselves are freed
    // by the next collection.
    auto parts = std::move(realm->parts);
    realm->parts.clear();
    parts.clear();
    auto protos = std::move(realm->protos);
    realm->protos.clear();
    auto ctors = std::move(realm->ctors);
    realm->ctors.clear();
    realm->window = JsValue();
    realm->document.reset();
    realm->global_scope.reset();
    realm->intrinsics = nullptr;
}

JsObject* Realm::proto(const std::string& name) {
    auto found = protos.find(name);
    if (found != protos.end()) return found->second.object_val;

    const InterfaceDef* def = find_interface(name);
    if (!def) js_throw_type_error("The DOM has no interface called " + name);

    JsObject* parent = nullptr;
    if (def->parent) parent = proto(def->parent);
    else if (name == "DOMException") parent = intrinsics->error_protos[static_cast<int>(JsErrorKind::Error)];
    else parent = intrinsics->object_proto;

    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = parent;
    JsValue proto_value = JsValue::make_object(cell);
    protos[name] = proto_value;

    Realm* realm = this;
    JsValue constructor = js_make_native(def->name, def->length, [realm, def](Args args) -> JsValue {
        if (!realm->alive) return JsValue::make_undefined();
        JsIntrinsics* prev_intrinsics = &JsIntrinsics::get();
        if (realm->intrinsics) JsIntrinsics::set_current(realm->intrinsics);
        struct RestoreIntrinsics {
            JsIntrinsics* prev;
            ~RestoreIntrinsics() { JsIntrinsics::set_current(prev); }
        } restore_intrinsics{prev_intrinsics};
        if (!JsValue::current_is_construct()) {
            js_throw_type_error(std::string("Class constructor ") + def->name + " cannot be invoked without 'new'");
        }
        if (!def->construct) js_throw_type_error("Illegal constructor");
        // Read before anything else is called: the call context belongs to
        // the call in progress.
        if (const JsValue* derived = JsValue::current_derived_this()) {
            const JsValue self = *derived;
            return def->construct(*realm, *def, args, &self);
        }
        return def->construct(*realm, *def, args, nullptr);
    });
    constructor.define_property("prototype", proto_value, 0);
    if (def->parent) {
        // The interface object of the parent is the prototype of this one, as
        // Web IDL has it: `Object.getPrototypeOf(HTMLElement) === Element`,
        // and statics are inherited (`HTMLElement.ELEMENT_NODE`).
        js_set_prototype(constructor.function_cell(), ctor(def->parent).as_prototype());
    }
    ctors[name] = constructor;

    auto& ctor_slot = cell->properties.entry("constructor");
    ctor_slot.second = constructor;
    ctor_slot.flags = PropertyMap::Hidden;
    auto& tag_slot = cell->properties.entry("@@toStringTag");
    tag_slot.second = JsValue::make_string(def->name);
    tag_slot.flags = PropertyMap::Configurable;

    Iface iface(*this, *def, cell, constructor);
    if (def->setup) def->setup(iface);
    if (name == "Window" && window.is_object() && !window.has_own_property("crypto")) {
        window.set_property("crypto", make("Crypto"));
    }
    return cell;
}

JsValue Realm::ctor(const std::string& name) {
    proto(name);
    return ctors[name];
}

JsValue Realm::make(const char* name, std::shared_ptr<JsExotic> state, const JsValue* derived) {
    JsObject* prototype = proto(name);
    JsValue object;
    if (derived && derived->type == JsType::Object && derived->object_val) {
        object = *derived;          // a subclass instance: it keeps the subclass's prototype
    } else {
        JsObject* cell = Heap::default_heap().allocate_object();
        cell->prototype = prototype;
        object = JsValue::make_object(cell);
    }
    if (state) object.object_val->exotic = std::move(state);
    return object;
}

// ---------------------------------------------------------------------------
// The object of a node
// ---------------------------------------------------------------------------

namespace {

JsObject* existing_object(const Node& node) {
    if (!node.script_object() || !find_realm(node.script_realm())) return nullptr;
    return static_cast<JsObject*>(node.script_object());
}

// The node whose object must exist before `node` gets one.
std::shared_ptr<Node> wrapping_parent(const Node& node) {
    if (auto parent = node.parent()) return parent;
    if (node.is_document_fragment()) {
        if (auto* shadow = dynamic_cast<const ShadowRoot*>(&node)) return shadow->host();
    }
    return nullptr;
}

JsObject* create_object(Realm& realm, const std::shared_ptr<Node>& node) {
    JsObject* prototype = nullptr;
    std::shared_ptr<JsExotic> exotic;
    if (node->is_element()) {
        auto& element = static_cast<Element&>(*node);
        if (element.custom_state() == CustomElementState::Custom) {
            prototype = custom_element_prototype(realm, element);
        } else if (element.custom_state() == CustomElementState::Failed && !element.is_foreign() &&
                   CustomElementRegistry::is_valid_custom_element_name(element.tag_name())) {
            // What createElement gives when the constructor threw.
            prototype = realm.proto("HTMLUnknownElement");
        }
        exotic = element_exotic(realm, element);
    } else if (node->is_document()) {
        exotic = document_exotic(realm, static_cast<Document&>(*node));
    }
    if (!prototype) prototype = realm.proto(interface_for(*node));

    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = prototype;
    cell->dom_node = node;
    cell->exotic = std::move(exotic);
    node->set_script_object(cell, realm.id);
    return cell;
}

void mark_object_of(Heap& heap, const Node* node) {
    if (node && node->script_object() && find_realm(node->script_realm())) {
        heap.mark_object(static_cast<JsObject*>(node->script_object()));
    }
}

// What the object of a node keeps alive: the objects of the nodes a script
// can walk to from it. Parent and children are enough to cover a tree,
// because a node that has an object, its parent has one (see DomBindings.hpp).
void trace_wrapper(Heap& heap, JsObject& cell) {
    Node* node = cell.dom_node.get();
    if (!node || node->script_object() != &cell) return;

    if (auto parent = node->parent()) mark_object_of(heap, parent.get());
    for (const auto& child : node->children()) mark_object_of(heap, child.get());

    switch (node->type()) {
        case NodeType::Element: {
            auto& element = static_cast<Element&>(*node);
            mark_object_of(heap, element.m_shadow_root.get());
            mark_object_of(heap, element.m_template_contents.get());
            break;
        }
        case NodeType::DocumentFragment:
            if (auto* shadow = dynamic_cast<ShadowRoot*>(node)) {
                if (auto host = shadow->host()) mark_object_of(heap, host.get());
            }
            break;
        case NodeType::Document:
            mark_object_of(heap, static_cast<Document&>(*node).existing_doctype_node());
            mark_object_of(heap, static_cast<Document&>(*node).existing_template_document());
            break;
        case NodeType::DocumentType:
            if (auto document = static_cast<DocumentTypeNode&>(*node).document()) {
                mark_object_of(heap, document.get());
            }
            break;
        default:
            break;
    }
    if (!node->is_document()) {
        if (auto owner = node->owner_document()) mark_object_of(heap, owner.get());
    }
}

void release_wrapper(JsObject& cell) {
    Node* node = cell.dom_node.get();
    if (node && node->script_object() == &cell) node->set_script_object(nullptr, 0);
}

// A node that has an object was put under a parent that has none.
void hook_wrapper_needs_parent(Node& parent, const Node& child) {
    Realm* realm = realm_if_any(parent);
    if (!realm) realm = find_realm(child.script_realm());
    if (realm) wrap(*realm, parent.shared_from_this());
}

void hook_children_changed(Node& parent, const NodeVector& added, const NodeVector& removed,
                           const std::shared_ptr<Node>& previous, const std::shared_ptr<Node>& next) {
    live_note_children_changed(parent, added, removed, previous, next);
    note_children_changed(parent, added, removed, previous, next);
}

void hook_attribute_changed(Element& element, const AttributeChange& change) {
    note_svg_view_box_changed(element, change);
    note_attribute_changed(element, change);
}

void hook_character_data_changed(Node& node, const std::string& old_value) {
    note_character_data_changed(node, old_value);
}

void discard_disconnected_frame_documents(Element& root) {
    if (!is_html_element(root, "iframe")) return;
    std::vector<std::shared_ptr<Document>> work;
    if (auto doc = root.content_document()) work.push_back(std::move(doc));
    while (!work.empty()) {
        std::shared_ptr<Document> doc = std::move(work.back());
        work.pop_back();
        discard_canvas_document(*doc);
        for_each_descendant(*doc, [&](Node& node) {
            if (is_html_element(node, "iframe")) {
                if (auto sub = static_cast<Element&>(node).content_document())
                    work.push_back(std::move(sub));
            }
            return true;
        });
    }
}

void hook_connected(Element& element, bool connected) {
    if (!connected) discard_disconnected_frame_documents(element);
    note_connected(element, connected);
}

bool hook_click(Element& element) {
    Realm* realm = realm_if_any(element);
    if (!realm || !realm->alive) return false;
    JsValue target = wrap(*realm, element.shared_from_this());
    JsValue event = make_event(*realm, "PointerEvent", "click", true, true,
                               {{"view", window_of(*realm)}, {"detail", num(1)}}, true);
    dispatch(*realm, target, event, true);
    return true;
}

bool hook_focus(Element& element, bool focus) {
    Realm* realm = realm_if_any(element);
    if (!realm || !realm->alive) return false;
    if (focus) {
        focus_element(*realm, &element);
    } else {
        auto document = element.owner_document();
        if (document && document->focused_element().get() == &element) focus_element(*realm, nullptr, document);
    }
    return true;
}

// Native code dispatched an event (the shell: a key, a click at a point).
// Script listeners must see it, so the bindings run the dispatch.
bool hook_dispatch(Node& target, const std::shared_ptr<Event>& event, bool& result) {
    Realm* realm = realm_if_any(target);
    if (!realm || !realm->alive) return false;
    const std::string& type = event->type();
    const char* iface = "Event";
    std::vector<EventField> fields;
    if (type == "click" || type == "dblclick" || type == "mousedown" || type == "mouseup" || type == "mousemove" ||
        type == "mouseover" || type == "mouseout" || type == "mouseenter" || type == "mouseleave" || type == "contextmenu") {
        iface = "MouseEvent";
    } else if (type == "keydown" || type == "keyup" || type == "keypress") {
        iface = "KeyboardEvent";
        fields.push_back({"key", str(event->key)});
        fields.push_back({"code", str(event->code)});
    } else if (type == "input" || type == "beforeinput") {
        iface = "InputEvent";
        fields.push_back({"data", event->data.empty() ? null() : str(event->data)});
    } else if (type == "focus" || type == "blur" || type == "focusin" || type == "focusout") {
        iface = "FocusEvent";
    }
    JsValue object = make_event(*realm, iface, type, event->bubbles(), event->cancelable(), std::move(fields));
    result = dispatch(*realm, wrap(*realm, target.shared_from_this()), object, true);
    if (!result) event->prevent_default();
    return true;
}

void install_tree_hooks() {
    DomHooks& hooks = Node::hooks();
    hooks.wrapper_needs_parent = &hook_wrapper_needs_parent;
    hooks.children_changed = &hook_children_changed;
    hooks.attribute_changed = &hook_attribute_changed;
    hooks.character_data_changed = &hook_character_data_changed;
    hooks.connected = &hook_connected;
    hooks.click = &hook_click;
    hooks.focus = &hook_focus;
    hooks.dispatch = &hook_dispatch;
}

} // namespace

JsValue wrap(Realm& realm, const std::shared_ptr<Node>& node) {
    if (!node) return JsValue::make_null();
    if (JsObject* cell = existing_object(*node)) return JsValue::make_object(cell);
    Realm* preferred = realm_if_any(*node);
    Realm& target = (preferred && preferred->alive) ? *preferred : realm;
    if (!target.alive) return JsValue::make_null();

    // The ancestors that have no object yet get theirs first, from the top
    // down. A loop, not recursion: a tree can be as deep as memory allows.
    std::vector<std::shared_ptr<Node>> chain;
    chain.push_back(node);
    for (auto up = wrapping_parent(*node); up && !existing_object(*up); up = wrapping_parent(*up)) {
        chain.push_back(up);
    }
    JsObject* cell = nullptr;
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        Realm* node_realm = realm_if_any(**it);
        Realm& r = (node_realm && node_realm->alive) ? *node_realm : target;
        cell = create_object(r, *it);
    }
    return JsValue::make_object(cell);
}

std::shared_ptr<Element> element_of(const JsValue& value) {
    auto node = node_of(value);
    return node && node->is_element() ? std::static_pointer_cast<Element>(node) : nullptr;
}

void trace_node(Heap& heap, const Node* node) {
    if (node && node->script_object()) heap.mark_object(static_cast<JsObject*>(node->script_object()));
}

std::shared_ptr<Document> document_of(Realm& realm, const Node& node) {
    if (node.is_document()) {
        return std::static_pointer_cast<Document>(const_cast<Node&>(node).shared_from_this());
    }
    if (auto owner = node.owner_document()) return owner;
    return realm.document;
}

// ---------------------------------------------------------------------------
// Which interface a node is an instance of
// ---------------------------------------------------------------------------

// SVG's graphics elements: the interfaces that inherit SVGGraphicsElement and
// so answer `getBBox()`. SVG 2 §1.4 defines the set; the tag names below are
// the rendered ones, since a `marker`, `pattern` or `symbol` is not rendered
// where it stands but is still a graphics element by its interface.
const char* svg_graphics_interface_for_tag(const std::string& tag) {
    static const std::unordered_map<std::string, const char*> s_table = {
        {"g", "SVGGElement"}, {"rect", "SVGRectElement"}, {"circle", "SVGCircleElement"},
        {"ellipse", "SVGEllipseElement"}, {"line", "SVGLineElement"}, {"path", "SVGPathElement"},
        {"polygon", "SVGPolygonElement"}, {"polyline", "SVGPolylineElement"},
        {"text", "SVGTextElement"}, {"tspan", "SVGTSpanElement"}, {"textPath", "SVGTextPathElement"},
        {"image", "SVGImageElement"}, {"foreignObject", "SVGForeignObjectElement"},
        {"use", "SVGUseElement"}, {"a", "SVGAElement"}, {"switch", "SVGSwitchElement"},
    };
    const auto found = s_table.find(tag);
    return found == s_table.end() ? nullptr : found->second;
}

// SVG elements that have an interface of their own but are not graphics
// elements, so they inherit SVGElement directly and have no `getBBox()`. SVG 2
// §5.13 names these; `defs`, `desc`, `metadata`, `style` and `script` are here
// so that `constructor.name` is the interface the standard gives them rather
// than a bare "SVGElement".
const char* svg_plain_interface_for_tag(const std::string& tag) {
    static const std::unordered_map<std::string, const char*> s_table = {
        {"defs", "SVGDefsElement"}, {"desc", "SVGDescElement"}, {"metadata", "SVGMetadataElement"},
        {"style", "SVGStyleElement"}, {"script", "SVGScriptElement"}, {"stop", "SVGStopElement"},
        {"linearGradient", "SVGLinearGradientElement"}, {"radialGradient", "SVGRadialGradientElement"},
        {"clipPath", "SVGClipPathElement"}, {"mask", "SVGMaskElement"}, {"filter", "SVGFilterElement"},
        {"feGaussianBlur", "SVGFEGaussianBlurElement"}, {"feOffset", "SVGFEOffsetElement"},
        {"feBlend", "SVGFEBlendElement"}, {"feColorMatrix", "SVGFEColorMatrixElement"},
        {"feFlood", "SVGFEFloodElement"}, {"feComposite", "SVGFECompositeElement"},
        {"feMerge", "SVGFEMergeElement"}, {"feImage", "SVGFEImageElement"},
        {"feTile", "SVGFETileElement"}, {"feTurbulence", "SVGFETurbulenceElement"},
        {"feDropShadow", "SVGFEDropShadowElement"}, {"animate", "SVGAnimateElement"},
        {"set", "SVGSetElement"}, {"animateTransform", "SVGAnimateTransformElement"},
    };
    const auto found = s_table.find(tag);
    return found == s_table.end() ? nullptr : found->second;
}

const char* html_interface_for_tag(const std::string& tag) {
    static const std::unordered_map<std::string, const char*> s_table = {
        {"a", "HTMLAnchorElement"}, {"area", "HTMLAreaElement"}, {"audio", "HTMLAudioElement"},
        {"base", "HTMLBaseElement"}, {"body", "HTMLBodyElement"}, {"br", "HTMLBRElement"},
        {"button", "HTMLButtonElement"}, {"canvas", "HTMLCanvasElement"}, {"caption", "HTMLTableCaptionElement"},
        {"col", "HTMLTableColElement"}, {"colgroup", "HTMLTableColElement"}, {"data", "HTMLDataElement"},
        {"datalist", "HTMLDataListElement"}, {"del", "HTMLModElement"}, {"ins", "HTMLModElement"},
        {"details", "HTMLDetailsElement"}, {"dialog", "HTMLDialogElement"}, {"dir", "HTMLDirectoryElement"},
        {"div", "HTMLDivElement"}, {"dl", "HTMLDListElement"}, {"embed", "HTMLEmbedElement"},
        {"fieldset", "HTMLFieldSetElement"}, {"font", "HTMLFontElement"}, {"form", "HTMLFormElement"},
        {"frame", "HTMLFrameElement"}, {"frameset", "HTMLFrameSetElement"},
        {"h1", "HTMLHeadingElement"}, {"h2", "HTMLHeadingElement"}, {"h3", "HTMLHeadingElement"},
        {"h4", "HTMLHeadingElement"}, {"h5", "HTMLHeadingElement"}, {"h6", "HTMLHeadingElement"},
        {"head", "HTMLHeadElement"}, {"hr", "HTMLHRElement"}, {"html", "HTMLHtmlElement"},
        {"iframe", "HTMLIFrameElement"}, {"img", "HTMLImageElement"}, {"input", "HTMLInputElement"},
        {"label", "HTMLLabelElement"}, {"legend", "HTMLLegendElement"}, {"li", "HTMLLIElement"},
        {"link", "HTMLLinkElement"}, {"map", "HTMLMapElement"}, {"marquee", "HTMLMarqueeElement"},
        {"menu", "HTMLMenuElement"}, {"meta", "HTMLMetaElement"}, {"meter", "HTMLMeterElement"},
        {"object", "HTMLObjectElement"}, {"ol", "HTMLOListElement"}, {"optgroup", "HTMLOptGroupElement"},
        {"option", "HTMLOptionElement"}, {"output", "HTMLOutputElement"}, {"p", "HTMLParagraphElement"},
        {"param", "HTMLParamElement"}, {"picture", "HTMLPictureElement"}, {"pre", "HTMLPreElement"},
        {"listing", "HTMLPreElement"}, {"xmp", "HTMLPreElement"}, {"progress", "HTMLProgressElement"},
        {"q", "HTMLQuoteElement"}, {"blockquote", "HTMLQuoteElement"}, {"script", "HTMLScriptElement"},
        {"select", "HTMLSelectElement"}, {"slot", "HTMLSlotElement"}, {"source", "HTMLSourceElement"},
        {"span", "HTMLSpanElement"}, {"style", "HTMLStyleElement"}, {"table", "HTMLTableElement"},
        {"tbody", "HTMLTableSectionElement"}, {"thead", "HTMLTableSectionElement"},
        {"tfoot", "HTMLTableSectionElement"}, {"td", "HTMLTableCellElement"}, {"th", "HTMLTableCellElement"},
        {"template", "HTMLTemplateElement"}, {"textarea", "HTMLTextAreaElement"}, {"time", "HTMLTimeElement"},
        {"title", "HTMLTitleElement"}, {"tr", "HTMLTableRowElement"}, {"track", "HTMLTrackElement"},
        {"ul", "HTMLUListElement"}, {"video", "HTMLVideoElement"},
    };
    // Elements that are HTMLElement and nothing more.
    static const std::unordered_map<std::string, bool> s_plain = [] {
        std::unordered_map<std::string, bool> out;
        for (const char* tag : {"abbr", "address", "article", "aside", "b", "bdi", "bdo", "cite", "code", "dd",
                                "dfn", "dt", "em", "figcaption", "figure", "footer", "header", "hgroup", "i",
                                "kbd", "main", "mark", "nav", "noscript", "rp", "rt", "ruby", "s", "samp",
                                "section", "small", "strong", "sub", "summary", "sup", "u", "var", "wbr",
                                "acronym", "basefont", "big", "center", "nobr", "noembed", "noframes",
                                "plaintext", "rb", "rtc", "strike", "tt", "search"}) {
            out[tag] = true;
        }
        return out;
    }();
    auto it = s_table.find(tag);
    if (it != s_table.end()) return it->second;
    if (s_plain.count(tag)) return "HTMLElement";
    if (CustomElementRegistry::is_valid_custom_element_name(tag)) return "HTMLElement";
    return "HTMLUnknownElement";
}

std::string namespace_uri_of(const Element& element) {
    return xml::element_namespace_uri(element);
}

bool in_html_document(const Node& node) {
    if (node.is_document()) return static_cast<const Document&>(node).is_html_document();
    auto owner = node.owner_document();
    return !owner || owner->is_html_document();
}

bool is_html_in_html_document(const Element& element) {
    return !element.is_foreign() && in_html_document(element);
}

void collect_by_qualified_name(Node& root, const std::string& name, NodeVector& out) {
    const bool all = name == "*";
    const bool html_document = in_html_document(root);
    const std::string lower = ascii_lower(name);
    for_each_descendant(root, [&](Node& node) {
        if (!node.is_element()) return true;
        const auto& element = static_cast<Element&>(node);
        if (all) {
            out.push_back(node.shared_from_this());
            return true;
        }
        const std::string& wanted = html_document && !element.is_foreign() ? lower : name;
        const bool matches = element.prefix().empty() ? element.tag_name() == wanted : qualified_name(element) == wanted;
        if (matches) out.push_back(node.shared_from_this());
        return true;
    });
}

std::string qualified_name(const Element& element) {
    if (element.prefix().empty()) return element.tag_name();
    return element.prefix() + ":" + element.tag_name();
}

std::string interface_for(const Node& node) {
    switch (node.type()) {
        case NodeType::Document:
            return static_cast<const Document&>(node).is_xml_document_object() ? "XMLDocument" : "Document";
        case NodeType::Element: {
            const auto& element = static_cast<const Element&>(node);
            switch (element.element_namespace()) {
                case ElementNamespace::HTML:
                    return html_interface_for_tag(element.tag_name());
                case ElementNamespace::SVG: {
                    // A symbol, marker, pattern and view have interfaces of
                    // their own in SVG 2 (§5.13.8, §12.13.1, §13.6.9, §17.4)
                    // and each includes SVGFitToViewBox, so their `constructor`
                    // and their prototype chain differ from a plain SVGElement.
                    const std::string& tag = element.tag_name();
                    if (tag == "svg") return "SVGSVGElement";
                    if (tag == "symbol") return "SVGSymbolElement";
                    if (tag == "marker") return "SVGMarkerElement";
                    if (tag == "pattern") return "SVGPatternElement";
                    if (tag == "view") return "SVGViewElement";
                    if (tag == "title") return "SVGTitleElement";
                    if (const char* graphics = svg_graphics_interface_for_tag(tag)) return graphics;
                    if (const char* plain = svg_plain_interface_for_tag(tag)) return plain;
                    return "SVGElement";
                }
                case ElementNamespace::MathML:
                case ElementNamespace::Other:
                    return "Element";
            }
            return "Element";
        }
        case NodeType::Text:
            return node.is_cdata_section() ? "CDATASection" : "Text";
        case NodeType::Comment:
            return "Comment";
        case NodeType::DocumentFragment:
            return dynamic_cast<const ShadowRoot*>(&node) ? "ShadowRoot" : "DocumentFragment";
        case NodeType::DocumentType:
            return "DocumentType";
        case NodeType::ProcessingInstruction:
            return "ProcessingInstruction";
    }
    return "Node";
}

// ---------------------------------------------------------------------------
// DOMException
// ---------------------------------------------------------------------------

namespace {

struct LegacyCode {
    const char* name;
    const char* constant;
    int code;
};

const LegacyCode kLegacyCodes[] = {
    {"IndexSizeError", "INDEX_SIZE_ERR", 1},
    {"DOMStringSizeError", "DOMSTRING_SIZE_ERR", 2},
    {"HierarchyRequestError", "HIERARCHY_REQUEST_ERR", 3},
    {"WrongDocumentError", "WRONG_DOCUMENT_ERR", 4},
    {"InvalidCharacterError", "INVALID_CHARACTER_ERR", 5},
    {"NoDataAllowedError", "NO_DATA_ALLOWED_ERR", 6},
    {"NoModificationAllowedError", "NO_MODIFICATION_ALLOWED_ERR", 7},
    {"NotFoundError", "NOT_FOUND_ERR", 8},
    {"NotSupportedError", "NOT_SUPPORTED_ERR", 9},
    {"InUseAttributeError", "INUSE_ATTRIBUTE_ERR", 10},
    {"InvalidStateError", "INVALID_STATE_ERR", 11},
    {"SyntaxError", "SYNTAX_ERR", 12},
    {"InvalidModificationError", "INVALID_MODIFICATION_ERR", 13},
    {"NamespaceError", "NAMESPACE_ERR", 14},
    {"InvalidAccessError", "INVALID_ACCESS_ERR", 15},
    {"ValidationError", "VALIDATION_ERR", 16},
    {"TypeMismatchError", "TYPE_MISMATCH_ERR", 17},
    {"SecurityError", "SECURITY_ERR", 18},
    {"NetworkError", "NETWORK_ERR", 19},
    {"AbortError", "ABORT_ERR", 20},
    {"URLMismatchError", "URL_MISMATCH_ERR", 21},
    {"QuotaExceededError", "QUOTA_EXCEEDED_ERR", 22},
    {"TimeoutError", "TIMEOUT_ERR", 23},
    {"InvalidNodeTypeError", "INVALID_NODE_TYPE_ERR", 24},
    {"DataCloneError", "DATA_CLONE_ERR", 25},
};

int legacy_code(const std::string& name) {
    for (const auto& entry : kLegacyCodes) {
        if (name == entry.name) return entry.code;
    }
    return 0;
}

void fill_dom_exception(JsValue& error, const std::string& name, const std::string& message) {
    error.object_val->klass = ObjectClass::DOMException;
    error.define_property("name", JsValue::make_string(name), PropertyMap::Hidden);
    error.define_property("message", JsValue::make_string(message), PropertyMap::Hidden);
    error.define_property("code", JsValue::make_number(legacy_code(name)), PropertyMap::Hidden);
    // No own `stack`. DOMException has its own [[DOMExceptionData]] slot
    // (klass DOMException) but shares the Error.prototype.stack accessor
    // shape — JsOps now answers it for both klasses.
}

void setup_dom_exception(Iface& I) {
    for (const auto& entry : kLegacyCodes) I.constant(entry.constant, entry.code);
}

JsValue construct_dom_exception(Realm& realm, const InterfaceDef&, Args args, const JsValue* derived) {
    JsValue error = realm.make("DOMException", nullptr, derived);
    const std::string message = js_arg(args, 0).is_undefined() ? std::string() : to_str(js_arg(args, 0));
    const std::string name = js_arg(args, 1).is_undefined() ? std::string("Error") : to_str(js_arg(args, 1));
    fill_dom_exception(error, name, message);
    return error;
}

} // namespace

JsValue make_dom_exception_with_prototype(JsObject* prototype, const std::string& name, const std::string& message) {
    JsValue error = JsValue::make_object();
    error.object_val->prototype = prototype;
    fill_dom_exception(error, name, message);
    return error;
}

JsValue make_dom_exception(Realm& realm, const std::string& name, const std::string& message) {
    Realm* owner = nullptr;
    if (const JsValue& self = JsValue::current_this(); self.is_object_like()) {
        if (JsObject* cell = self.object_val.get(); cell && cell->dom_node) {
            owner = realm_if_any(*cell->dom_node);
        }
    }
    if (!owner || !owner->alive) owner = &realm;
    JsValue error = owner->make("DOMException");
    fill_dom_exception(error, name, message);
    return error;
}

void throw_dom(Realm& realm, const char* name, const std::string& message) {
    js_throw(make_dom_exception(realm, name, message));
}

void throw_illegal_invocation(const char* /*iface*/) {
    // Chromium says the two words and nothing more (measured, 158; the row
    // of task 1076 that #1178 takes). The callers keep naming the interface
    // they wanted; it is not part of the sentence a page catches.
    js_throw_type_error("Illegal invocation");
}

void require_args(Args args, std::size_t count, const char* what) {
    if (args.size() >= count) return;
    // The browser's sentence names the operation and the interface that has
    // it — `Failed to execute 'initMessageEvent' on 'MessageEvent': 1 argument
    // required, but only 0 present.` — and a constructor says `Failed to
    // construct 'File': …` (measured, Chromium 158; task 1076's row, the
    // item #1178 takes). A dotted `what` is a method of its interface; a
    // bare one is a constructor that names itself.
    const std::string name(what);
    const std::string::size_type dot = name.rfind('.');
    std::string sentence;
    if (dot == std::string::npos) {
        sentence = "Failed to construct '" + name + "': ";
    } else {
        sentence = "Failed to execute '" + name.substr(dot + 1) + "' on '" + name.substr(0, dot) + "': ";
    }
    js_throw_type_error(sentence + std::to_string(count) +
                        " argument" + (count == 1 ? "" : "s") + " required, but only " +
                        std::to_string(args.size()) + " present.");
}

// ---------------------------------------------------------------------------
// Conversions
// ---------------------------------------------------------------------------

int32_t to_long(const JsValue& value) {
    return js_to_int32(js_to_number(value));
}

uint32_t to_ulong(const JsValue& value) {
    return js_to_uint32(js_to_number(value));
}

double to_double(const JsValue& value) {
    return js_to_number(value);
}

bool to_bool(const JsValue& value) {
    return value.is_truthy();
}

JsValue member(const JsValue& dict, const char* name) {
    if (!dict.is_object_like()) return JsValue::make_undefined();
    return dict.get_property(name);
}

bool parse_index(const std::string& name, std::size_t& out) {
    if (name.empty() || name.size() > 10) return false;
    if (name[0] == '0' && name.size() > 1) return false;
    std::size_t value = 0;
    for (char c : name) {
        if (c < '0' || c > '9') return false;
        value = value * 10 + static_cast<std::size_t>(c - '0');
    }
    if (value >= 4294967295u) return false;
    out = value;
    return true;
}

std::string ascii_lower(std::string text) {
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return text;
}

std::string ascii_upper(std::string text) {
    for (char& c : text) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    return text;
}

bool is_ascii_space(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
}

std::string strip_ascii_space(const std::string& text) {
    std::size_t start = 0, end = text.size();
    while (start < end && is_ascii_space(text[start])) ++start;
    while (end > start && is_ascii_space(text[end - 1])) --end;
    return text.substr(start, end - start);
}

std::vector<std::string> split_tokens(const std::string& text) {
    std::vector<std::string> out;
    std::size_t at = 0;
    while (at < text.size()) {
        while (at < text.size() && is_ascii_space(text[at])) ++at;
        const std::size_t start = at;
        while (at < text.size() && !is_ascii_space(text[at])) ++at;
        if (at > start) out.push_back(text.substr(start, at - start));
    }
    return out;
}

std::size_t utf16_length(const std::string& text) {
    return js_string_length(text);
}

bool parse_html_integer(const std::string& text, long& out) {
    std::size_t at = 0;
    while (at < text.size() && is_ascii_space(text[at])) ++at;
    bool negative = false;
    if (at < text.size() && (text[at] == '-' || text[at] == '+')) {
        negative = text[at] == '-';
        ++at;
    }
    if (at >= text.size() || text[at] < '0' || text[at] > '9') return false;
    double value = 0;
    while (at < text.size() && text[at] >= '0' && text[at] <= '9') {
        value = value * 10 + (text[at] - '0');
        if (value > 1e15) return false;
        ++at;
    }
    if (negative) value = -value;
    if (value < -2147483648.0 || value > 2147483647.0) return false;
    out = static_cast<long>(value);
    return true;
}

bool parse_html_non_negative_integer(const std::string& text, unsigned long& out) {
    long value = 0;
    if (!parse_html_integer(text, value) || value < 0) return false;
    out = static_cast<unsigned long>(value);
    return true;
}

bool document_base_url(Realm& realm, const Node& node, Url& out) {
    auto document = document_of(realm, node);
    std::string fallback = document ? document->url() : std::string("about:blank");
    if (document && (fallback == "about:srcdoc" || fallback == "about:blank") &&
        !document->fallback_base_url().empty()) {
        fallback = document->fallback_base_url();
    }
    if (!Url::parse(fallback, nullptr, out)) return false;
    // A <base href> changes what relative addresses are relative to. One
    // that is not a URL changes nothing.
    if (document) {
        if (auto head = document->head()) {
            for (const auto& child : head->children()) {
                if (!is_html_element(*child, "base")) continue;
                const std::string* href = static_cast<Element&>(*child).attribute("href");
                if (!href) continue;
                Url base;
                if (Url::parse(*href, &out, base)) out = std::move(base);
                break;
            }
        }
    }
    return true;
}

bool parse_url(Realm& realm, const Node& node, std::string_view reference, Url& out) {
    Url base;
    if (!document_base_url(realm, node, base)) return Url::parse(reference, nullptr, out);
    // HTML §"resolve a URL": an element's address is parsed with the
    // document's encoding as the override, and the override is what decides
    // the bytes a query's non-ASCII characters become — `?q=ä` in a
    // windows-1252 document is `?q=%E4`, not UTF-8's `%C3%A4`.
    std::string_view encoding_override;
    if (auto document = document_of(realm, node)) encoding_override = document->character_set();
    return Url::parse(reference, &base, out, encoding_override);
}

std::string resolve_url(Realm& realm, const Node& node, const std::string& reference) {
    Url url;
    return parse_url(realm, node, reference, url) ? url.href() : reference;
}

// ---------------------------------------------------------------------------
// Hidden slots
// ---------------------------------------------------------------------------

const JsValue* slot(const JsValue& owner, const std::string& name) {
    JsObject* cell = owner.property_cell();
    if (!cell) return nullptr;
    auto it = cell->slots.find(name);
    return it == cell->slots.end() ? nullptr : &it->second;
}

void set_slot(const JsValue& owner, const std::string& name, JsValue value) {
    JsObject* cell = owner.property_cell(true);
    if (!cell) return;
    cell->slots[name] = std::move(value);
}

void clear_slot(const JsValue& owner, const std::string& name) {
    if (JsObject* cell = owner.property_cell()) cell->slots.erase(name);
}

JsValue cached(const JsValue& owner, const std::string& name, const std::function<JsValue()>& make) {
    if (const JsValue* existing = slot(owner, name)) return *existing;
    JsValue made = make();
    set_slot(owner, name, made);
    return made;
}

// ---------------------------------------------------------------------------
// Prototype building
// ---------------------------------------------------------------------------

void define_method_value(JsObject* object, const char* name, JsValue function, uint8_t flags) {
    auto& entry = object->properties.entry(name);
    entry.second = std::move(function);
    entry.setter.reset();
    entry.flags = flags;
}

void define_accessor_value(JsObject* object, const char* name, const JsValue& getter, const JsValue& setter) {
    auto& entry = object->properties.entry(name);
    entry.second = getter;
    entry.setter = setter.is_function() ? std::make_shared<JsValue>(setter) : nullptr;
    entry.flags = PropertyMap::Enumerable | PropertyMap::Configurable | PropertyMap::Accessor;
    object->has_accessors = true;
}

void Iface::constant(const char* name, double value) {
    auto& entry = proto->properties.entry(name);
    entry.second = JsValue::make_number(value);
    entry.flags = PropertyMap::Enumerable;
    ctor.define_property(name, JsValue::make_number(value), PropertyMap::Enumerable);
}

void Iface::alias(const char* name, const char* existing) {
    auto it = proto->properties.find(existing);
    if (it == proto->properties.end()) return;
    const PropertyMap::Entry source = *it;
    auto& entry = proto->properties.entry(name);
    entry.second = source.second;
    entry.setter = source.setter;
    entry.flags = source.flags;
}

void Iface::hidden(const std::string& name, JsValue value) {
    auto& entry = proto->properties.entry(name);
    entry.second = std::move(value);
    entry.flags = PropertyMap::Hidden;
}

} // namespace dom
} // namespace litebird
