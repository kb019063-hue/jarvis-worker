// `Intl` — `getCanonicalLocales` and a bounded `NumberFormat`.
//
// There is no `Intl` in this engine at all before this file, and the row it
// answers is ROADMAP's Tier 2 ("`Proxy`, BigInt, `Intl`"). A full `Intl` is
// CLDR: ten constructors, a locale matcher, plural rules and every numbering
// system. That is a project, not a phase, so this file takes the piece that a
// script can measure with one oracle — Node v22.22.3 formats a number — and
// leaves the rest to `docs/tasks/1311-the-rest-of-intl.md`, in the same way the
// canvas filter subset is bounded by `ParseSvgFilterReference`.
//
// What is here:
//
//   Intl.getCanonicalLocales(locales)
//   Intl.NumberFormat(locales, options)          style: decimal | percent | currency;
//                                                notation: standard | scientific | engineering;
//                                                significant digits too (Phase 1678)
//   Intl.NumberFormat.supportedLocalesOf(locales)
//   new Intl.NumberFormat(...).format(number)    a getter, returning a bound function
//   ...resolvedOptions()                         locale, style, the digits, grouping, notation
//
// The four locale patterns are `en-US`, `en-GB`, `fr-FR` and `de-DE`. They are
// the answer four separate things: the group and decimal separators, whether the
// currency stands before or after the amount, and the two gaps (`U+00A0` between
// a code and a number, `U+202F` for French grouping, `U+00A0` before a French or
// German percent sign). Every one of those is pinned in
// `tests/suites/1311-intl-numberformat.cpp` against Node's own output, not
// against a reading of CLDR.
//
// The limits, said plainly:
//   - `notation: "compact"` answers CLDR's `short` and `long` patterns for the
//     four locales (Phase 1750), over magnitudes 10^3 to 10^14; no
//     `formatToParts`, no `formatRange`, no `unit`/`currencySign`, and none of
//     the 2023 rounding options (`roundingIncrement`, `roundingMode`,
//     `roundingPriority`, `trailingZeroDisplay`);
//   - locale matching is a lookup: an exact tag this engine knows, else the
//     language's default (`en` -> `en-US`), else `en-US`. `localeMatcher` and
//     `-u-` extension keywords are read as text and ignored;
//   - the rounding digit is read off the exact decimal expansion of the
//     `double` printed to 18 digits past the last wanted one, with ties away
//     from zero — which is ISO/CLDR `halfExpand`, and is what Node answers for
//     every case in the suite. A value within 1e-18 of a midpoint is the one
//     place a `double` cannot tell this apart from the reference, and no case
//     here is one.

#include "litebird/js/BuiltinsIntl.hpp"

#include "litebird/js/BigInt.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/JsBuiltins.hpp"
#include "litebird/js/JsInterpreter.hpp"
#include "litebird/js/JsString.hpp"
#include "litebird/render/GraphemeBounds.hpp"
#include "litebird/js/RegExpUnicodeTables.hpp"
#include "litebird/render/WordBounds.hpp"
#include "litebird/render/SentenceBounds.hpp"
#include "litebird/js/StringUnicodeTables.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <cstdio>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace litebird {

namespace {

using Args = const std::vector<JsValue>&;

struct ListWalkRoots {
    std::vector<const JsValue*> values;
    std::vector<std::vector<JsValue>*> lists;
    ListWalkRoots(std::initializer_list<const JsValue*> v,
                  std::initializer_list<std::vector<JsValue>*> l = {})
        : values(v), lists(l) {
        Heap::default_heap().add_root_provider(this, [this](std::vector<JsValue*>& roots) {
            for (const JsValue* value : values) {
                if (value) roots.push_back(const_cast<JsValue*>(value));
            }
            for (std::vector<JsValue>* list : lists) {
                if (!list) continue;
                for (JsValue& item : *list) roots.push_back(&item);
            }
        });
    }
    ~ListWalkRoots() { Heap::default_heap().remove_root_provider(this); }
    ListWalkRoots(const ListWalkRoots&) = delete;
    ListWalkRoots& operator=(const ListWalkRoots&) = delete;
};

// ---------------------------------------------------------------------------
// The four locale patterns
// ---------------------------------------------------------------------------

/// One locale's number pattern. Every string is UTF-8, because the gaps are
/// characters a page can see.
struct LocaleData {
    const char* name;
    const char* group;          ///< thousands separator
    const char* decimal;        ///< decimal separator
    bool currency_before;       ///< `$1,234.50` rather than `1 234,50 €`
    const char* currency_gap;   ///< between the amount and a *code* ("USD 1")
    const char* percent_gap;    ///< before `%`
};

constexpr LocaleData kLocales[] = {
    {"en-US", ",", ".", true, "\xC2\xA0", ""},
    {"en-GB", ",", ".", true, "\xC2\xA0", ""},
    {"fr-FR", "\xE2\x80\xAF", ",", false, "\xC2\xA0", "\xC2\xA0"},
    {"de-DE", ".", ",", false, "\xC2\xA0", "\xC2\xA0"},
};

const LocaleData& locale_data(const std::string& name) {
    for (const LocaleData& data : kLocales) {
        if (name == data.name) return data;
    }
    return kLocales[0];
}

/// The pattern data a resolved tag is formatted from (`en` -> `en-US`), defined
/// with the resolver below and read here by the symbol tables.
const char* locale_data_name(const std::string& tag);

/// The symbol a locale uses for a currency, or the code itself for
/// `currencyDisplay: "code"` and for a currency this table has no symbol for.
std::string currency_text(const std::string& tag, const std::string& code, bool as_code) {
    if (as_code) return code;
    // Phase 1677 answers `en` where it used to answer `en-US`; the symbol
    // table is keyed by the language's data, so the tag is read by its name.
    const std::string locale = locale_data_name(tag);
    if (code == "USD") return locale == "en-US" ? "$" : (locale == "fr-FR" ? "$US" : (locale == "en-GB" ? "US$" : "$"));
    if (code == "GBP") return locale == "fr-FR" ? "£GB" : "£";
    if (code == "EUR") return "€";
    if (code == "JPY") return locale == "en-US" || locale == "en-GB" ? "¥" : (locale == "de-DE" ? "¥" : "JPY");
    return code;
}

/// The fraction digits a currency's minor unit asks for, where CLDR's table has
/// an entry this engine uses: zero for the yen, two for the rest. Anything else
/// takes the two the standard's `currency` default gives it.
int currency_fraction_digits(const std::string& code) {
    if (code == "JPY" || code == "KRW" || code == "VND" || code == "CLP" || code == "ISK") return 0;
    return 2;
}

// ---------------------------------------------------------------------------
// Canonicalizing a language tag (ECMA-402 §6.2.2, the parts this file uses)
// ---------------------------------------------------------------------------

bool is_alpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool is_digit(char c) { return c >= '0' && c <= '9'; }
bool is_alnum(char c) { return is_alpha(c) || is_digit(c); }

char lower(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; }
char upper(char c) { return (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c; }

std::vector<std::string> split_tag(const std::string& tag) {
    std::vector<std::string> parts;
    std::string current;
    for (char c : tag) {
        if (c == '-') {
            parts.push_back(current);
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    parts.push_back(current);
    return parts;
}

/// `CanonicalizeUnicodeLocaleId`, bounded to the shape a number formatter is
/// asked about: language, script, region, variants and extensions, with the
/// case each subtag's grammar asks for. The empty string means invalid, which
/// the caller turns into the standard's `RangeError`.
std::string canonicalize_locale(const std::string& tag) {
    if (tag.empty() || tag.size() > 255) return {};
    const std::vector<std::string> parts = split_tag(tag);
    if (parts.empty() || parts[0].empty()) return {};

    std::string out;
    // language: 2-3 or 5-8 alpha; a 4-alpha subtag is reserved and refused.
    const std::string& language = parts[0];
    if (!std::all_of(language.begin(), language.end(), is_alpha)) return {};
    if (language.size() != 2 && language.size() != 3 && (language.size() < 5 || language.size() > 8)) return {};
    for (char c : language) out.push_back(lower(c));

    std::size_t i = 1;
    // script: 4 alpha, Titlecase.
    if (i < parts.size() && parts[i].size() == 4 && std::all_of(parts[i].begin(), parts[i].end(), is_alpha)) {
        out.push_back('-');
        for (std::size_t k = 0; k < 4; ++k) out.push_back(k == 0 ? upper(parts[i][k]) : lower(parts[i][k]));
        ++i;
    }
    // region: 2 alpha (upper) or 3 digits.
    if (i < parts.size() &&
        ((parts[i].size() == 2 && std::all_of(parts[i].begin(), parts[i].end(), is_alpha)) ||
         (parts[i].size() == 3 && std::all_of(parts[i].begin(), parts[i].end(), is_digit)))) {
        out.push_back('-');
        for (char c : parts[i]) out.push_back(parts[i].size() == 2 ? upper(c) : c);
        ++i;
    }
    // variants: 5-8 alnum, or 4 alnum whose first character is a digit.
    std::vector<std::string> seen_variants;
    while (i < parts.size()) {
        const std::string& part = parts[i];
        const bool variant = (part.size() >= 5 && part.size() <= 8 && std::all_of(part.begin(), part.end(), is_alnum)) ||
                             (part.size() == 4 && is_digit(part[0]) && std::all_of(part.begin(), part.end(), is_alnum));
        if (!variant) break;
        std::string lowered;
        for (char c : part) lowered.push_back(lower(c));
        if (std::find(seen_variants.begin(), seen_variants.end(), lowered) != seen_variants.end()) return {};
        seen_variants.push_back(lowered);
        out += "-" + lowered;
        ++i;
    }
    // extensions: a singleton then 2-8 alnum subtags (the `-u-` keywords are
    // carried as text and never read), then private use `x-...`.
    std::vector<char> seen_singletons;
    while (i < parts.size()) {
        const std::string& part = parts[i];
        if (part.empty() || part.size() > 8) return {};
        if (part.size() == 1) {
            const char singleton = lower(part[0]);
            if (!is_alnum(singleton)) return {};
            if (std::find(seen_singletons.begin(), seen_singletons.end(), singleton) != seen_singletons.end()) return {};
            seen_singletons.push_back(singleton);
            out += "-";
            out.push_back(singleton);
            ++i;
            if (singleton == 'x') {
                if (i >= parts.size()) return {};
                while (i < parts.size()) {
                    const std::string& sub = parts[i];
                    if (sub.empty() || sub.size() > 8 || !std::all_of(sub.begin(), sub.end(), is_alnum)) return {};
                    out += "-";
                    for (char c : sub) out.push_back(lower(c));
                    ++i;
                }
                break;
            }
            continue;
        }
        if (part.size() < 2 || !std::all_of(part.begin(), part.end(), is_alnum)) return {};
        out += "-";
        for (char c : part) out.push_back(lower(c));
        ++i;
    }
    return out;
}

/// The locales a script passed: a string, an array-like of strings, or nothing.
std::vector<std::string> locale_list(const JsValue& locales) {
    std::vector<std::string> out;
    if (locales.is_undefined()) return out;
    if (locales.type == JsType::Null) {
        js_throw_type_error("Cannot convert undefined or null to object");
    }
    if (locales.type == JsType::String) {
        out.push_back(locales.to_string());
        return out;
    }
    if (!locales.is_object_like()) {
        // Number / Boolean / Symbol / BigInt box to wrappers with no own length.
        return out;
    }
    JsValue loc_root = locales;
    ListWalkRoots roots({&loc_root});
    const double raw_len = js_to_number(loc_root.get_property("length"));
    const std::size_t length = (std::isnan(raw_len) || raw_len <= 0.0)
                                   ? 0
                                   : static_cast<std::size_t>(std::min(raw_len, 9007199254740991.0));
    for (std::size_t i = 0; i < length; ++i) {
        const std::string key = std::to_string(i);
        if (!loc_root.has_property(key)) continue;
        JsValue elem = loc_root.get_property(key);
        if (elem.type != JsType::String && !elem.is_object_like()) {
            js_throw_type_error("Language ID should be string or object.");
        }
        ListWalkRoots elem_root({&elem});
        out.push_back(js_to_string(elem));
    }
    return out;
}

/// Every requested tag canonicalized, or the standard's `RangeError`.
std::vector<std::string> canonical_locales(const JsValue& locales) {
    std::vector<std::string> out;
    for (const std::string& tag : locale_list(locales)) {
        const std::string canonical = canonicalize_locale(tag);
        if (canonical.empty()) {
            js_throw_range_error("Incorrect locale information provided");
        }
        if (std::find(out.begin(), out.end(), canonical) == out.end()) out.push_back(canonical);
    }
    return out;
}

bool locale_supported(const std::string& tag) {
    for (const LocaleData& data : kLocales) {
        if (tag == data.name) return true;
    }
    return false;
}

/// The tags this engine answers a requested locale with, and the pattern data
/// each one is formatted from. A bare language is a tag of its own -- Node
/// answers `new Intl.NumberFormat('en').resolvedOptions().locale` as `en`, not
/// `en-US` -- and its patterns are the language's default region's.
struct AvailableLocale {
    const char* tag;
    const char* data;
};

/// The tag without its extensions: `fr-CA-u-nu-latn` asks about `fr-CA`.
std::string base_tag(const std::string& tag) {
    for (const char* marker : {"-u-", "-x-", "-t-"}) {
        const std::size_t at = tag.find(marker);
        if (at != std::string::npos) return tag.substr(0, at);
    }
    return tag;
}

constexpr AvailableLocale kAvailableLocales[] = {
    {"en", "en-US"}, {"en-US", "en-US"}, {"en-GB", "en-GB"},
    {"fr", "fr-FR"}, {"fr-FR", "fr-FR"},
    // `fr-CA` is a tag Node answers as itself; the patterns it is formatted
    // from here are `fr-FR`'s, which is the one thing this set does not carry
    // for it (the number grouping differs in ICU's Canadian data).
    {"fr-CA", "fr-FR"},
    {"de", "de-DE"}, {"de-DE", "de-DE"},
};

const char* locale_data_name(const std::string& tag) {
    for (const AvailableLocale& available : kAvailableLocales) {
        if (tag == available.tag) return available.data;
    }
    return "en-US";
}

bool locale_available(const std::string& tag) {
    for (const AvailableLocale& available : kAvailableLocales) {
        if (tag == available.tag) return true;
    }
    return false;
}

/// §9.2.3 `BestAvailableLocale`: the requested tag if it is one this engine
/// answers, then the same tag with subtags cut from the right until one is,
/// then `en-US`. Phase 1677: before it, `resolve_locale` substituted a
/// language's default region *before* looking for a shorter tag, so `en` came
/// back as `en-US`, `de` as `de-DE` and `en-ZZ` as `en-US` -- three answers
/// Chromium gives as `en`, `de` and `en`. `fr-CA` is the one it still cannot
/// answer as Node does, because the patterns it would be formatted from are
/// `fr-FR`'s: it truncates to `fr`.
std::string resolve_locale(const std::vector<std::string>& requested) {
    for (const std::string& tag : requested) {
        std::string candidate = base_tag(tag);
        while (!candidate.empty()) {
            if (locale_available(candidate)) return candidate;
            const std::size_t dash = candidate.rfind('-');
            candidate = dash == std::string::npos ? std::string() : candidate.substr(0, dash);
        }
    }
    return "en-US";
}

// ---------------------------------------------------------------------------
// The formatter
// ---------------------------------------------------------------------------

enum class NumberStyle { Decimal, Percent, Currency };
enum class SignDisplay { Auto, Always, Never, ExceptZero, Negative };
/// How the magnitude is named: plainly, in CLDR's `compact` form (Phase 1750),
/// or in the two exponential notations, which write a mantissa and an `E`
/// exponent (ECMA-402 1.5, "ToRawPrecision").
enum class Notation { Standard, Scientific, Engineering, Compact };
/// CLDR's two widths of the compact patterns: `12K` and `12 thousand`.
enum class CompactDisplay { Short, Long };
/// CLDR's `minimumGroupingDigits` as ECMA-402 1.5 spells the option out: `auto`
/// leaves a locale's own rule, `always` separates every group, `min2` leaves
/// the separator out of a four digit number (`1234`, `12,345`) and `false`
/// writes none at all. The compact notation asks for `min2` unless told.
enum class Grouping { Auto, Always, Min2, Off };

const char* notation_name(Notation notation) {
    switch (notation) {
    case Notation::Scientific: return "scientific";
    case Notation::Engineering: return "engineering";
    case Notation::Compact: return "compact";
    case Notation::Standard: break;
    }
    return "standard";
}

const char* grouping_name(Grouping grouping) {
    switch (grouping) {
    case Grouping::Always: return "always";
    case Grouping::Min2: return "min2";
    case Grouping::Off: break;
    case Grouping::Auto: break;
    }
    return "auto";
}

const char* sign_display_name(SignDisplay sign) {
    switch (sign) {
    case SignDisplay::Auto: return "auto";
    case SignDisplay::Always: return "always";
    case SignDisplay::Never: return "never";
    case SignDisplay::ExceptZero: return "exceptZero";
    case SignDisplay::Negative: return "negative";
    }
    return "auto";
}

/// How a rounding decides the last digit it keeps (ECMA-402 1.5's
/// `roundingMode`): the four directed ones, and the five that answer a tie.
enum class RoundingMode { Ceil, Floor, Expand, Trunc, HalfCeil, HalfFloor, HalfExpand, HalfTrunc, HalfEven };

/// Which pair of digit options rounds (ECMA-402 1.5's `roundingPriority`): the
/// fraction digits, the significant digits, or both — the finer answer
/// (`morePrecision`) or the coarser one (`lessPrecision`) being kept.
enum class RoundingPriority { Auto, MorePrecision, LessPrecision };

/// The increments ECMA-402 1.5 allows: the multiples of a power of ten up to
/// 5000, which is what Node v22.22.3 accepts and all it accepts.
bool rounding_increment_allowed(int increment) {
    switch (increment) {
    case 1: case 2: case 5: case 10: case 20: case 25: case 50:
    case 100: case 200: case 250: case 500: case 1000: case 2000: case 2500: case 5000:
        return true;
    default:
        return false;
    }
}

/// The names a `resolvedOptions()` reports, as Node v22.22.3 spells them.
const char* rounding_mode_name(RoundingMode mode) {
    switch (mode) {
    case RoundingMode::Ceil: return "ceil";
    case RoundingMode::Floor: return "floor";
    case RoundingMode::Expand: return "expand";
    case RoundingMode::Trunc: return "trunc";
    case RoundingMode::HalfCeil: return "halfCeil";
    case RoundingMode::HalfFloor: return "halfFloor";
    case RoundingMode::HalfExpand: return "halfExpand";
    case RoundingMode::HalfTrunc: return "halfTrunc";
    case RoundingMode::HalfEven: return "halfEven";
    }
    return "halfExpand";
}

const char* rounding_priority_name(RoundingPriority priority) {
    switch (priority) {
    case RoundingPriority::MorePrecision: return "morePrecision";
    case RoundingPriority::LessPrecision: return "lessPrecision";
    case RoundingPriority::Auto: break;
    }
    return "auto";
}

struct NumberFormatState : JsExotic {
    std::string locale{"en-US"};
    NumberStyle style{NumberStyle::Decimal};
    SignDisplay sign_display{SignDisplay::Auto};
    std::string currency;
    bool currency_as_code{false};
    Grouping grouping{Grouping::Auto};
    int min_integer{1};
    int min_fraction{0};
    int max_fraction{3};
    Notation notation{Notation::Standard};
    CompactDisplay compact_display{CompactDisplay::Short};
    /// `roundingPriority`, which `morePrecision` names by default under the
    /// compact notation when no digit option is given: the fraction digits and
    /// the significant digits both round, and the finer of the two answers
    /// (ECMA-402 1.5).
    RoundingPriority rounding_priority{RoundingPriority::Auto};
    /// `roundingMode`, `halfExpand` out of the box, which is the rounding this
    /// engine answered every number with before Phase 1802.
    RoundingMode rounding_mode{RoundingMode::HalfExpand};
    /// `roundingIncrement`: the kept digit is a multiple of this, 1 to 5000 and
    /// one of the ten the standard allows.
    int rounding_increment{1};
    /// `trailingZeroDisplay: "stripIfInteger"`: a rounded value that is an
    /// integer keeps no fraction digits at all.
    bool strip_if_integer{false};
    /// The significant-digit options, when either was given: they take the
    /// rounding over from the fraction digits (ECMA-402 1.5, "SetNumberFormatDigitOptions").
    bool sig_digits{false};
    int min_sig{1};
    int max_sig{21};
};

template <typename T>
T* exotic_of(const JsValue& value) {
    if (value.type != JsType::Object || !value.object_val || !value.object_val->exotic) return nullptr;
    return dynamic_cast<T*>(value.object_val->exotic.get());
}

NumberFormatState* number_format_of(const char* what) {
    NumberFormatState* state = exotic_of<NumberFormatState>(JsValue::current_this());
    if (!state) {
        js_throw_type_error(std::string("Failed to execute '") + what +
                            "' on 'Intl.NumberFormat': Illegal invocation");
    }
    return state;
}

int read_int_option_value(const JsValue& value, const char* name, int fallback, int low, int high) {
    if (value.is_undefined()) return fallback;
    const double number = js_to_number(value);
    if (std::isnan(number)) {
        js_throw_range_error(std::string("Value ") + name + " is out of range");
    }
    const double truncated = std::trunc(number);
    if (truncated < low || truncated > high) {
        js_throw_range_error(std::string("Value ") + name + " is out of range");
    }
    return static_cast<int>(truncated);
}

int read_int_option(const JsValue& options, const char* name, int fallback, int low, int high) {
    return read_int_option_value(options.get_property(name), name, fallback, low, high);
}

/// ECMA-402 `GetOption` (string type, value list): one read, a `ToString`
/// when the value is present, a `RangeError` outside the list, and the empty
/// string when the option is absent. The constructors read their options in
/// the standard's fixed sequence because the sequence is observable — every
/// read is a `[[Get]]` a getter or proxy can see — so the mends that add a
/// missing read go through here rather than open-coding another copy.
std::string read_enum_option(const JsValue& options, const char* name,
                             std::initializer_list<const char*> values, const char* context) {
    const JsValue value = options.get_property(name);
    if (value.is_undefined()) return std::string();
    const std::string text = js_to_string(value);
    for (const char* allowed : values) {
        if (text == allowed) return text;
    }
    js_throw_range_error("Value " + text + " out of range for Intl." + context +
                         " options property " + name);
}

/// The `localeMatcher` read every constructor opens with (`GetOptionsObject`
/// then this `GetOption`): `lookup` or `best fit`, `RangeError` otherwise.
void read_locale_matcher_option(const JsValue& options, const char* context) {
    const JsValue matcher = options.get_property("localeMatcher");
    if (!matcher.is_undefined()) {
        const std::string text = js_to_string(matcher);
        if (text != "lookup" && text != "best fit") {
            js_throw_range_error("Value " + text + " out of range for Intl." + context +
                                 " options property localeMatcher");
        }
    }
}

/// A well-formed numbering system: three to eight alphanumerics, segments
/// joined by single dashes (`(3*8alphanum) *("-" (3*8alphanum))`).
bool numbering_system_well_formed(const std::string& text) {
    std::size_t segment = 0;
    for (std::size_t i = 0; i <= text.size(); ++i) {
        if (i == text.size() || text[i] == '-') {
            const std::size_t length = i - segment;
            if (length < 3 || length > 8) return false;
            segment = i + 1;
        } else if (!is_alnum(text[i])) {
            return false;
        }
    }
    return true;
}

/// The `numberingSystem` read, validated as the standard validates it.
std::string read_numbering_system_option(const JsValue& options) {
    const JsValue value = options.get_property("numberingSystem");
    if (value.is_undefined()) return std::string();
    const std::string text = js_to_string(value);
    if (!numbering_system_well_formed(text)) {
        js_throw_range_error("Invalid numbering system: " + text);
    }
    return text;
}

/// The decimal text of a non-negative `double`: the shortest string that reads
/// back as the same number, with any exponent spelled out.
///
/// Shortest, and not the exact binary value, because the reference formats the
/// shortest one: `1.005` is a hair *below* 1.005 as a `double`, and ICU still
/// answers `1.01` at two fraction digits, which is the number as written and
/// not the number as stored. `%.*f` prints the stored one, and with it `1.005`
/// at two digits is `1.00` where every browser says `1.01`. The French relative
/// formatter requests general format explicitly: the default to_chars overload
/// can choose fixed at 1e18 and expose binary tails ICU does not print.
std::string shortest_decimal(double value, bool general_format = false) {
    char buffer[64];
    const auto result = general_format ? std::to_chars(buffer, buffer + sizeof buffer, value, std::chars_format::general)
                                       : std::to_chars(buffer, buffer + sizeof buffer, value);
    std::string text(buffer, result.ptr);

    // `to_chars` may answer `1e+21`, `1.5e-07`: move the point and drop the
    // exponent, which the caller's rounding has no place for.
    const std::size_t e = text.find_first_of("eE");
    std::string mantissa = e == std::string::npos ? text : text.substr(0, e);
    int exponent = 0;
    if (e != std::string::npos) exponent = std::stoi(text.substr(e + 1));
    std::string digits;
    std::size_t point = mantissa.find('.');
    if (point == std::string::npos) point = mantissa.size();
    for (char c : mantissa) {
        if (c != '.') digits.push_back(c);
    }
    const long long integer_digits = static_cast<long long>(point) + exponent;

    std::string out;
    if (integer_digits <= 0) {
        out = "0.";
        for (long long i = 0; i < -integer_digits; ++i) out.push_back('0');
        out += digits;
    } else if (static_cast<std::size_t>(integer_digits) >= digits.size()) {
        out = digits;
        for (std::size_t i = digits.size(); i < static_cast<std::size_t>(integer_digits); ++i) out.push_back('0');
    } else {
        out = digits.substr(0, static_cast<std::size_t>(integer_digits)) + "." +
              digits.substr(static_cast<std::size_t>(integer_digits));
    }
    return out;
}

// ---------------------------------------------------------------------------
// The rounding a number format asks for
// ---------------------------------------------------------------------------
//
// `roundingMode`, `roundingIncrement` and `trailingZeroDisplay` are ECMA-402
// 1.5's, and the answers here are Node v22.22.3's: the nine modes all named and
// applied to the sign of the value, the increment the standard's ten multiples
// of a power of ten, and the strip that takes every fraction zero off a rounded
// integer. The mode this engine had before Phase 1802 is `halfExpand`, which is
// also the default.

/// The digits of a non-negative fixed-point text as one string, and how many of
/// them are left of the point.
void split_fixed(const std::string& text, std::string& digits, int& integer_digits) {
    digits.clear();
    integer_digits = 0;
    bool after_point = false;
    for (const char c : text) {
        if (c == '.') {
            after_point = true;
            continue;
        }
        if (!after_point) ++integer_digits;
        digits.push_back(c);
    }
}

/// The decimal string `digits`, with no point, modulo `m`.
int digits_mod(const std::string& digits, int m) {
    long long remainder = 0;
    for (const char c : digits) remainder = (remainder * 10 + (c - '0')) % m;
    return static_cast<int>(remainder);
}

/// `digits` minus `m`, in place: `m` is never more than the value.
void digits_subtract(std::string& digits, int m) {
    int borrow = m;
    for (int i = static_cast<int>(digits.size()) - 1; i >= 0 && borrow; --i) {
        int value = (digits[static_cast<std::size_t>(i)] - '0') - borrow % 10;
        borrow /= 10;
        if (value < 0) {
            value += 10;
            ++borrow;
        }
        digits[static_cast<std::size_t>(i)] = static_cast<char>('0' + value);
    }
    const std::size_t lead = digits.find_first_not_of('0');
    digits = lead == std::string::npos ? std::string("0") : digits.substr(lead);
}

/// `digits` plus `m`, in place.
void digits_add(std::string& digits, int m) {
    int carry = m;
    for (int i = static_cast<int>(digits.size()) - 1; i >= 0 && carry; --i) {
        const int value = (digits[static_cast<std::size_t>(i)] - '0') + carry % 10;
        carry /= 10;
        if (value >= 10) {
            digits[static_cast<std::size_t>(i)] = static_cast<char>('0' + value - 10);
            ++carry;
        } else {
            digits[static_cast<std::size_t>(i)] = static_cast<char>('0' + value);
        }
    }
    while (carry) {
        digits.insert(digits.begin(), static_cast<char>('0' + carry % 10));
        carry /= 10;
    }
}

/// `0.digits` against one half: -1, 0 or 1.
int tail_against_half(const std::string& tail) {
    if (tail.empty()) return -1;
    if (tail[0] < '5') return -1;
    if (tail[0] > '5') return 1;
    return tail.find_first_not_of('0', 1) == std::string::npos ? 0 : 1;
}

/// Rounds a non-negative fixed-point text to a multiple of `increment` at
/// `place` — the exponent of the digit the increment counts in, 0 being the
/// units digit and -2 the hundredths — the way `mode` says, `negative` naming
/// the value's side of zero, since a directed mode's up is away from it.
std::string round_fixed(const std::string& text, int place, int increment, RoundingMode mode, bool negative) {
    std::string digits;
    int integer_digits = 0;
    split_fixed(text, digits, integer_digits);
    // Where the digits kept end, in the same coordinates as `digits`: the
    // `place` digit is the last one kept, and the integer digits come first.
    const int cut = integer_digits - place;
    std::string kept;
    std::string tail;
    if (cut <= 0) {
        kept = "0";
        tail = std::string(static_cast<std::size_t>(-cut), '0') + digits;
    } else if (cut >= static_cast<int>(digits.size())) {
        // A value written with fewer fraction digits than the rounding keeps
        // has zeros there, which the kept digits carry all the same.
        kept = digits + std::string(static_cast<std::size_t>(cut) - digits.size(), '0');
    } else {
        kept = digits.substr(0, static_cast<std::size_t>(cut));
        tail = digits.substr(static_cast<std::size_t>(cut));
    }
    const int remainder = digits_mod(kept, increment);
    const bool tail_nonzero = tail.find_first_not_of('0') != std::string::npos;
    std::string down = kept;
    if (remainder != 0) digits_subtract(down, remainder);
    bool up = false;
    if (remainder != 0 || tail_nonzero) {
        switch (mode) {
        case RoundingMode::Trunc: up = false; break;
        case RoundingMode::Expand: up = true; break;
        case RoundingMode::Ceil: up = !negative; break;
        case RoundingMode::Floor: up = negative; break;
        default: {
            // The removed part against the increment's half. Twice the
            // remainder and the tail are compared with the increment: the
            // tail's own digits only settle it when the remainder is one
            // short of half, so that is the only case they are read in.
            const int twice = 2 * remainder;
            int compared = 0;
            if (twice > increment) {
                compared = 1;
            } else if (twice == increment) {
                compared = tail_nonzero ? 1 : 0;
            } else if (twice < increment - 1) {
                compared = -1;
            } else {
                compared = tail_against_half(tail);
            }
            if (compared != 0) {
                up = compared > 0;
                break;
            }
            switch (mode) {
            case RoundingMode::HalfCeil: up = !negative; break;
            case RoundingMode::HalfFloor: up = negative; break;
            case RoundingMode::HalfExpand: up = true; break;
            case RoundingMode::HalfTrunc: up = false; break;
            default:  // halfEven: an odd multiple goes up, to the even one.
                up = digits_mod(down, 2 * increment) == increment;
                break;
            }
            break;
        }
        }
    }
    std::string result = down;
    if (up) digits_add(result, increment);
    // The digits written where the point is: `place` counts zeros after an
    // integer result, or digits before the point for a negative one.
    if (place >= 0) {
        result += std::string(static_cast<std::size_t>(place), '0');
    } else {
        const std::size_t fraction_digits = static_cast<std::size_t>(-place);
        if (result.size() <= fraction_digits) {
            result = "0." + std::string(fraction_digits - result.size(), '0') + result;
        } else {
            result.insert(result.size() - fraction_digits, 1, '.');
        }
    }
    return result;
}

/// Which of the two roundings a priority keeps: the finer one under
/// `morePrecision` and the coarser one under `lessPrecision`, the position of
/// their last digit deciding. A tie — both round at the same digit — goes to
/// the significant one under `morePrecision` and to the fraction one under
/// `lessPrecision`, which is Node v22.22.3's answer.
bool significant_answer_wins(int sig_last, int fraction_last, RoundingPriority priority) {
    return priority == RoundingPriority::MorePrecision ? sig_last <= fraction_last : sig_last > fraction_last;
}

/// Rounds a fixed-point string to `keep` fraction digits the way the format's
/// `roundingMode` and `roundingIncrement` say — ties away from zero by default,
/// which is `halfExpand` — and then to at least `min_fraction` of them.
std::string round_fraction(const std::string& digits, int keep, int min_fraction, const NumberFormatState& state,
                           bool negative) {
    const std::string written =
        round_fixed(digits, -keep, state.rounding_increment, state.rounding_mode, negative);
    const std::size_t point = written.find('.');
    std::string integer = point == std::string::npos ? written : written.substr(0, point);
    std::string fraction = point == std::string::npos ? std::string() : written.substr(point + 1);
    while (static_cast<int>(fraction.size()) < min_fraction) fraction.push_back('0');
    while (static_cast<int>(fraction.size()) > min_fraction && fraction.back() == '0') fraction.pop_back();
    return fraction.empty() ? integer : integer + "." + fraction;
}

/// Inserts the group separator every three integer digits.
std::string group_integer(const std::string& integer, const char* separator) {
    std::string out;
    const std::size_t length = integer.size();
    for (std::size_t i = 0; i < length; ++i) {
        if (i > 0 && (length - i) % 3 == 0) out += separator;
        out.push_back(integer[i]);
    }
    return out;
}

/// The integer digits with the separators the grouping option asks for.
/// `min2` writes none in a four digit number (`1234`, `12,345`), which is
/// CLDR's `minimumGroupingDigits: 1` and what Chromium 158 does for the
/// compact notation; `auto` and `always` both separate from four digits up in
/// the four locales this engine carries.
std::string grouped_integer(const std::string& integer, const LocaleData& locale, Grouping grouping) {
    if (grouping == Grouping::Off) return integer;
    if (grouping == Grouping::Min2 && integer.size() <= 4) return integer;
    if (integer.size() <= 3) return integer;
    return group_integer(integer, locale.group);
}

/// A number's digits and where its point sits: the value is
/// `digits * 10^(exp - digits.size())`, with no leading zero in `digits` and
/// the sole digit `0` for zero. `exp` counts the digits to the left of the
/// point, so it is 0 or negative for a value below one.
struct RawDigits {
    std::string digits;
    int exp{1};
};

RawDigits raw_digits_of(const std::string& fixed) {
    std::string digits;
    std::size_t point = fixed.size();
    for (std::size_t i = 0; i < fixed.size(); ++i) {
        if (fixed[i] == '.') {
            point = i;
            continue;
        }
        digits.push_back(fixed[i]);
    }
    int exp = static_cast<int>(point);
    const std::size_t lead = digits.find_first_not_of('0');
    if (lead == std::string::npos) return RawDigits{"0", 1};
    digits.erase(0, lead);
    exp -= static_cast<int>(lead);
    return RawDigits{digits, exp};
}

int floor_div(int a, int b) {
    int q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) --q;
    return q;
}

/// Rounds to `keep` digits, half away from zero. A carry that makes the number
/// one digit longer moves the point instead of the value: 9.99 at one digit is
/// `10`, which is the digit `1` and an exponent one higher.
void round_at(RawDigits& raw, int keep, const NumberFormatState& state, bool negative) {
    if (keep < 1) keep = 1;
    // Without an increment to answer to, a number that already has no more
    // digits than it keeps has nothing to round.
    if (state.rounding_increment == 1 && static_cast<int>(raw.digits.size()) <= keep) return;
    std::string text;
    if (raw.exp >= static_cast<int>(raw.digits.size())) {
        text = raw.digits + std::string(static_cast<std::size_t>(raw.exp) - raw.digits.size(), '0');
    } else if (raw.exp > 0) {
        text = raw.digits.substr(0, static_cast<std::size_t>(raw.exp)) + "." +
               raw.digits.substr(static_cast<std::size_t>(raw.exp));
    } else {
        text = "0." + std::string(static_cast<std::size_t>(-raw.exp), '0') + raw.digits;
    }
    raw = raw_digits_of(
        round_fixed(text, raw.exp - keep, state.rounding_increment, state.rounding_mode, negative));
}

/// A number split where it prints: the integer digits and the fraction ones.
struct SplitText {
    std::string integer;
    std::string fraction;
};

/// One part of a formatted number, as ECMA-402's `formatToParts` answers it:
/// the type of the text and the text itself (`integer`, `group`, `decimal`,
/// `compact`, ...). `format()` is these parts written one after another.
struct NumberText {
    std::string type;
    std::string value;
};

std::string parts_text(const std::vector<NumberText>& parts) {
    std::string out;
    for (const NumberText& part : parts) out += part.value;
    return out;
}

/// The fraction as it reads: its trailing zeros dropped, then zeros added
/// until it is `min_keep` long. What the zeros meant is in the exponent.
std::string trim_fraction(std::string fraction, int min_keep) {
    while (!fraction.empty() && fraction.back() == '0') fraction.pop_back();
    while (static_cast<int>(fraction.size()) < min_keep) fraction.push_back('0');
    return fraction;
}

/// The digits written where the exponent puts them: `width` integer digits.
SplitText split_at_exponent(const RawDigits& raw, int width) {
    SplitText out;
    const std::size_t w = static_cast<std::size_t>(width < 1 ? 1 : width);
    if (w >= raw.digits.size()) {
        out.integer = raw.digits + std::string(w - raw.digits.size(), '0');
    } else {
        out.integer = raw.digits.substr(0, w);
        out.fraction = raw.digits.substr(w);
    }
    return out;
}

/// ECMA-402 1.5's ToRawPrecision: `max_sig` significant digits, the fraction
/// stripped of its trailing zeros and then padded so that `min_sig`
/// significant digits are written, which for a value below one is the zeros
/// between the point and the digits counted in.
SplitText precision_split(const std::string& fixed, int min_sig, int max_sig, const NumberFormatState& state,
                          bool negative) {
    RawDigits raw = raw_digits_of(fixed);
    round_at(raw, max_sig, state, negative);
    const int e = raw.exp - 1;
    SplitText out;
    if (e < 0) {
        out.integer = "0";
        out.fraction = std::string(static_cast<std::size_t>(-(e + 1)), '0') + raw.digits;
    } else if (e >= max_sig - 1) {
        // A carry at the last significant digit leaves one digit more than the
        // integer has places (`9.99` at two is `10`, the digits `100` with an
        // exponent of two), and the extra zero is not written. Before Phase
        // 1750 this subtraction wrapped and the string constructor threw
        // `basic_string::_M_create`, which no script can catch.
        std::string digits = raw.digits;
        if (digits.size() > static_cast<std::size_t>(e + 1)) {
            digits.resize(static_cast<std::size_t>(e + 1));
        }
        out.integer = digits + std::string(static_cast<std::size_t>(e + 1) - digits.size(), '0');
        return out;
    } else {
        out.integer = raw.digits.substr(0, static_cast<std::size_t>(e + 1));
        out.fraction = raw.digits.substr(static_cast<std::size_t>(e + 1));
    }
    out.fraction = trim_fraction(out.fraction, min_sig - (e + 1));
    return out;
}

/// The mantissa and the exponent of ECMA-402 1.5's `scientific` and
/// `engineering` notations: a mantissa of one significant digit (scientific)
/// or of one to three integer digits (engineering), rounded at the fraction
/// digits the options asked for, and the exponent written after an `E`.
SplitText exponent_split(const std::string& fixed, const NumberFormatState& state, int& exponent, bool negative) {
    const RawDigits raw = raw_digits_of(fixed);
    // The exponent the mantissa is written against: one digit before the point
    // for `scientific`, three for `engineering`.
    const auto exponent_of = [&state](const RawDigits& digits) {
        return state.notation == Notation::Scientific ? digits.exp - 1 : 3 * floor_div(digits.exp - 1, 3);
    };
    exponent = exponent_of(raw);
    RawDigits chosen = raw;
    bool by_sig = state.sig_digits;
    if (state.rounding_priority != RoundingPriority::Auto) {
        // Both pairs round the mantissa, and the priority keeps one of them:
        // the fraction rounding writes its last digit at `-max_fraction` of the
        // exponent, the significant one at `exp - max_sig`.
        RawDigits by_fraction = raw;
        RawDigits by_significant = raw;
        round_at(by_fraction, raw.exp - exponent + state.max_fraction, state, negative);
        round_at(by_significant, state.max_sig, state, negative);
        by_sig = significant_answer_wins(raw.exp - state.max_sig, exponent - state.max_fraction,
                                         state.rounding_priority);
        chosen = by_sig ? by_significant : by_fraction;
    } else {
        round_at(chosen, by_sig ? state.max_sig : raw.exp - exponent + state.max_fraction, state, negative);
    }
    // A carry moves the exponent, and with it the width the mantissa keeps.
    exponent = exponent_of(chosen);
    const int width = chosen.exp - exponent;
    SplitText out = split_at_exponent(chosen, width);
    out.fraction = trim_fraction(out.fraction, by_sig ? state.min_sig - width : state.min_fraction);
    return out;
}

/// The split as `formatToParts` reads it: the integer part padded to the
/// minimum and grouped, the integer digits in the groups the locale's
/// separator makes, then the locale's decimal point and the fraction. The
/// grouped text is split where `grouped_integer` put its separators, so the
/// parts and `format()` cannot disagree.
std::vector<NumberText> split_parts(const SplitText& split, int min_integer, const LocaleData& locale,
                                    Grouping grouping) {
    std::vector<NumberText> out;
    std::string integer = split.integer;
    while (static_cast<int>(integer.size()) < min_integer) integer.insert(integer.begin(), '0');
    const std::string grouped = grouped_integer(integer, locale, grouping);
    const std::string separator = locale.group;
    std::size_t start = 0;
    while (!grouped.empty()) {
        const std::size_t at = grouped.find(separator, start);
        if (at == std::string::npos) {
            out.push_back(NumberText{"integer", grouped.substr(start)});
            break;
        }
        out.push_back(NumberText{"integer", grouped.substr(start, at - start)});
        out.push_back(NumberText{"group", separator});
        start = at + separator.size();
    }
    if (!split.fraction.empty()) {
        out.push_back(NumberText{"decimal", locale.decimal});
        out.push_back(NumberText{"fraction", split.fraction});
    }
    return out;
}

/// The text of a split number, which is the parts above written one after
/// another.
std::string split_text(const SplitText& split, int min_integer, const LocaleData& locale, Grouping grouping) {
    return parts_text(split_parts(split, min_integer, locale, grouping));
}


/// The answer both digit pairs give, the finer one kept under `morePrecision`
/// and the coarser one under `lessPrecision` (ECMA-402 1.5): the fraction
/// rounding writes its last digit at `-max_fraction`, the significant one at
/// `exp - max_sig`, and the smaller of the two is the finer.
SplitText either_precision(const std::string& fixed, const NumberFormatState& state, bool negative) {
    const std::string text = round_fraction(fixed, state.max_fraction, state.min_fraction, state, negative);
    SplitText by_fraction;
    const std::size_t point = text.find('.');
    by_fraction.integer = point == std::string::npos ? text : text.substr(0, point);
    by_fraction.fraction = point == std::string::npos ? std::string() : text.substr(point + 1);
    const SplitText by_sig = precision_split(fixed, state.min_sig, state.max_sig, state, negative);
    const RawDigits raw = raw_digits_of(fixed);
    return significant_answer_wins(raw.exp - state.max_sig, -state.max_fraction, state.rounding_priority) ? by_sig
                                                                                                        : by_fraction;
}

/// `trailingZeroDisplay: "stripIfInteger"`: a rounded value that is an integer
/// keeps no fraction digits at all, the minimum ones included, which is what
/// Node v22.22.3 answers.
SplitText strip_integer_zeros(SplitText split, bool strip) {
    if (strip && split.fraction.find_first_not_of('0') == std::string::npos) split.fraction.clear();
    return split;
}

// ---------------------------------------------------------------------------
// The compact patterns
// ---------------------------------------------------------------------------
//
// CLDR's compact number patterns for the four locales, one entry for each
// magnitude from 10^3 to 10^14. A pattern is CLDR's own string: the digits it
// writes are `0`s, and what follows them is the text the number is named
// with (`0K`, `00 thousand`, `0\xC2\xA0Mio.`). Every answer here was measured
// against Chromium 158 and Node v22.22.3, which agree line for line
// (`tests/suites/1750-compact-notation.cpp`).
//
// Three shapes need a word of their own:
//   - an empty pattern is CLDR saying this magnitude has no short form. German
//     writes no short form below a million: 1234 is `1234`, and 12345 is
//     `12.345` grouped, which is the plain decimal with `min2` grouping;
//   - `one` is CLDR's pattern for a rounded number in the `one` category, which
//     French and German long forms differ in (`1,2 Millionen`, `1 million`);
//   - `exact_one` is CLDR's pattern for the number exactly 1, which French
//     writes with no digits at all: 1000 is `mille`.
struct CompactEntry {
    const char* other;
    const char* one{nullptr};
    const char* exact_one{nullptr};
};

struct CompactForms {
    const char* locale;
    CompactEntry short_forms[12];
    CompactEntry long_forms[12];
};

constexpr CompactForms kCompactForms[] = {
    {"en-US",
     {{"0K"}, {"00K"}, {"000K"}, {"0M"}, {"00M"}, {"000M"},
      {"0B"}, {"00B"}, {"000B"}, {"0T"}, {"00T"}, {"000T"}},
     {{"0 thousand"}, {"00 thousand"}, {"000 thousand"}, {"0 million"}, {"00 million"}, {"000 million"},
      {"0 billion"}, {"00 billion"}, {"000 billion"}, {"0 trillion"}, {"00 trillion"}, {"000 trillion"}}},
    {"en-GB",
     {{"0k"}, {"00k"}, {"000k"}, {"0m"}, {"00m"}, {"000m"},
      {"0bn"}, {"00bn"}, {"000bn"}, {"0tn"}, {"00tn"}, {"000tn"}},
     {{"0 thousand"}, {"00 thousand"}, {"000 thousand"}, {"0 million"}, {"00 million"}, {"000 million"},
      {"0 billion"}, {"00 billion"}, {"000 billion"}, {"0 trillion"}, {"00 trillion"}, {"000 trillion"}}},
    {"fr-FR",
     {{"0\xC2\xA0k"}, {"00\xC2\xA0k"}, {"000\xC2\xA0k"}, {"0\xC2\xA0M"}, {"00\xC2\xA0M"}, {"000\xC2\xA0M"},
      {"0\xC2\xA0Md"}, {"00\xC2\xA0Md"}, {"000\xC2\xA0Md"}, {"0\xC2\xA0" "Bn"}, {"00\xC2\xA0" "Bn"}, {"000\xC2\xA0" "Bn"}},
     {{{"0 mille"}, {"0 millier"}, {"mille"}},
      {"00 mille"}, {"000 mille"},
      {{"0 millions"}, {"0 million"}}, {"00 millions"}, {"000 millions"},
      {{"0 milliards"}, {"0 milliard"}}, {"00 milliards"}, {"000 milliards"},
      {{"0 billions"}, {"0 billion"}}, {"00 billions"}, {"000 billions"}}},
    {"de-DE",
     {{""}, {""}, {""}, {"0\xC2\xA0Mio."}, {"00\xC2\xA0Mio."}, {"000\xC2\xA0Mio."},
      {"0\xC2\xA0Mrd."}, {"00\xC2\xA0Mrd."}, {"000\xC2\xA0Mrd."},
      {"0\xC2\xA0" "Bio."}, {"00\xC2\xA0" "Bio."}, {"000\xC2\xA0" "Bio."}},
     {{"0 Tausend"}, {"00 Tausend"}, {"000 Tausend"},
      {{"0 Millionen"}, {"0 Million"}}, {"00 Millionen"}, {"000 Millionen"},
      {{"0 Milliarden"}, {"0 Milliarde"}}, {"00 Milliarden"}, {"000 Milliarden"},
      {{"0 Billionen"}, {"0 Billion"}}, {"00 Billionen"}, {"000 Billionen"}}},
};

const CompactEntry& compact_entry(const std::string& locale, CompactDisplay display, int magnitude) {
    const CompactForms* forms = &kCompactForms[0];
    for (const CompactForms& candidate : kCompactForms) {
        if (locale == candidate.locale) forms = &candidate;
    }
    const int index = magnitude < 3 ? 0 : (magnitude > 14 ? 11 : magnitude - 3);
    return display == CompactDisplay::Long ? forms->long_forms[index] : forms->short_forms[index];
}

/// How many digits a pattern writes, and the text after them.
struct CompactPattern {
    int digits{0};
    std::string suffix;
};

CompactPattern compact_pattern(const char* pattern) {
    CompactPattern out;
    if (!pattern) return out;
    std::string text(pattern);
    while (out.digits < static_cast<int>(text.size()) && text[static_cast<std::size_t>(out.digits)] == '0') {
        ++out.digits;
    }
    out.suffix = text.substr(static_cast<std::size_t>(out.digits));
    return out;
}

/// The decimal text of `raw` with its point after `exp` digits.
std::string digits_text(const RawDigits& raw, int exp) {
    if (raw.digits == "0") return "0";
    const int length = static_cast<int>(raw.digits.size());
    if (exp <= 0) return "0." + std::string(static_cast<std::size_t>(-exp), '0') + raw.digits;
    if (exp >= length) return raw.digits + std::string(static_cast<std::size_t>(exp - length), '0');
    return raw.digits.substr(0, static_cast<std::size_t>(exp)) + "." +
           raw.digits.substr(static_cast<std::size_t>(exp), length - exp);
}

/// The digits of a fixed-point text, split, with the exponent of the digit the
/// rounding wrote last (before any minimum pads it out).
struct CompactDigits {
    SplitText split;
    int last{-1};
};

/// ECMA-402 1.5's `morePrecision`: the fraction digits round one way and the
/// significant digits another, and the answer whose last digit is the finer of
/// the two is used (`123.456` keeps `123` from the fraction rounding, where two
/// significant digits would answer `120`; `1.5` keeps `1.5`, where no fraction
/// digit at all would answer `2`).
CompactDigits compact_round(const std::string& fixed, int min_fraction, int max_fraction, int min_sig, int max_sig,
                            const NumberFormatState& state, bool negative) {
    const RawDigits raw = raw_digits_of(fixed);
    CompactDigits by_fraction;
    const std::string text = round_fraction(fixed, max_fraction, 0, state, negative);
    const std::size_t point = text.find('.');
    by_fraction.split.integer = point == std::string::npos ? text : text.substr(0, point);
    by_fraction.split.fraction = point == std::string::npos ? std::string() : text.substr(point + 1);
    by_fraction.last = -max_fraction;
    // The fraction rounding pads its own minimum here; the significant one
    // pads its own inside `precision_split`.
    while (static_cast<int>(by_fraction.split.fraction.size()) < min_fraction) {
        by_fraction.split.fraction.push_back('0');
    }

    CompactDigits by_sig;
    by_sig.split = precision_split(fixed, min_sig, max_sig, state, negative);
    by_sig.last = raw.exp - max_sig;

    return significant_answer_wins(by_sig.last, by_fraction.last, state.rounding_priority) ? by_sig : by_fraction;
}

/// The `one` category of a rounded compact number, which French and German
/// long forms write differently: French counts 0 and 1 with a fraction (1,5
/// million), and English and German only an exact 1 (1 million, 1,2 Millionen).
bool compact_one(const std::string& locale, const SplitText& split) {
    if (locale.rfind("fr", 0) == 0) return split.integer == "0" || split.integer == "1";
    return split.integer == "1" && split.fraction.empty();
}

/// What the compact patterns decide for a value: the digits as they are
/// rounded, whether they are written plainly because CLDR carries no compact
/// form for this magnitude, and the pattern's own text after them, which is a
/// separator (a space, or a no-break space in the short forms) and a word.
struct CompactBuilt {
    SplitText split;
    bool plain{false};
    bool exact_one{false};
    std::string separator;
    std::string word;
    std::string exact;
};

/// How many bytes of a compact pattern's text are its separator.
std::size_t compact_separator_size(const std::string& text) {
    if (text.compare(0, 2, "\xC2\xA0") == 0) return 2;   // no-break space
    if (text.compare(0, 3, "\xE2\x80\xAF") == 0) return 3;  // narrow no-break space
    if (!text.empty() && text[0] == ' ') return 1;
    return 0;
}

/// The compact form of a finite, non-negative value: the pattern whose
/// magnitude the value falls in, the digits rounded the way the notation rounds
/// them, and the pattern's text after them.
CompactBuilt compact_build(const NumberFormatState& state, const std::string& fixed, bool negative) {
    CompactBuilt built;
    RawDigits raw = raw_digits_of(fixed);
    if (raw.digits == "0") {
        built.split.integer = "0";
        if (state.min_fraction > 0) {
            built.split.fraction = std::string(static_cast<std::size_t>(state.min_fraction), '0');
        }
        built.plain = true;
        return built;
    }

    int magnitude = raw.exp - 1;
    bool plain = magnitude < 3;
    CompactEntry entry = plain ? CompactEntry{""} : compact_entry(state.locale, state.compact_display, magnitude);
    CompactPattern pattern = compact_pattern(entry.other);
    // A pattern with no digits is CLDR saying there is no compact form here.
    plain = plain || pattern.digits == 0;
    int divisor = plain ? 0 : std::min(magnitude, 14) - (pattern.digits - 1);

    CompactDigits rounded;
    for (int attempt = 0; attempt < 3; ++attempt) {
        const std::string scaled = digits_text(raw, raw.exp - divisor);
        if (state.rounding_priority != RoundingPriority::Auto) {
            // Both pairs round, and the priority says which answer is kept.
            rounded = compact_round(scaled, state.min_fraction, state.max_fraction, state.min_sig, state.max_sig, state,
                                    negative);
        } else if (state.sig_digits) {
            rounded.split = precision_split(scaled, state.min_sig, state.max_sig, state, negative);
        } else {
            const std::string text = round_fraction(scaled, state.max_fraction, state.min_fraction, state, negative);
            const std::size_t point = text.find('.');
            rounded.split.integer = point == std::string::npos ? text : text.substr(0, point);
            rounded.split.fraction = point == std::string::npos ? std::string() : text.substr(point + 1);
        }
        std::string integer = rounded.split.integer;
        const std::size_t lead = integer.find_first_not_of('0');
        integer = lead == std::string::npos ? "0" : integer.substr(lead);
        // A rounding that carries the number into the next magnitude asks for
        // that magnitude's pattern instead: 999,999 is 1M, not 1000K. At the
        // last pattern the carry stands, which is 1000T.
        if (magnitude < 3) {
            if (static_cast<int>(integer.size()) < 4) break;
            magnitude = 3;
        } else if (!plain && magnitude < 14 && static_cast<int>(integer.size()) > pattern.digits) {
            ++magnitude;
        } else {
            break;
        }
        entry = compact_entry(state.locale, state.compact_display, magnitude);
        pattern = compact_pattern(entry.other);
        plain = pattern.digits == 0;
        divisor = plain ? 0 : std::min(magnitude, 14) - (pattern.digits - 1);
    }

    built.split = strip_integer_zeros(rounded.split, state.strip_if_integer);
    built.plain = plain;
    if (plain) return built;

    const bool one = compact_one(state.locale, rounded.split);
    const bool exact_one = entry.exact_one && rounded.split.integer == "1" && rounded.split.fraction.empty();
    if (exact_one) {
        // French writes `mille` for a thousand long, with no digits at all.
        built.exact_one = true;
        built.exact = entry.exact_one;
        return built;
    }
    const CompactPattern chosen = compact_pattern((one && entry.one) ? entry.one : entry.other);
    const std::size_t size = compact_separator_size(chosen.suffix);
    built.separator = chosen.suffix.substr(0, size);
    built.word = chosen.suffix.substr(size);
    return built;
}

/// The compact form as `formatToParts` reads it: the digits, the separator the
/// pattern writes as a `literal`, and the word it writes as the `compact` part.
/// A pattern that is one word (`mille`) is a single `compact` part.
std::vector<NumberText> compact_parts(const NumberFormatState& state, const LocaleData& locale,
                                      const std::string& fixed, bool negative) {
    const Grouping grouping = state.grouping == Grouping::Auto ? Grouping::Min2 : state.grouping;
    const CompactBuilt built = compact_build(state, fixed, negative);
    if (built.exact_one) return {NumberText{"compact", built.exact}};
    std::vector<NumberText> out = split_parts(built.split, state.min_integer, locale, grouping);
    if (built.plain) return out;
    if (!built.separator.empty()) out.push_back(NumberText{"literal", built.separator});
    out.push_back(NumberText{"compact", built.word});
    return out;
}

std::string compact_text(const NumberFormatState& state, const LocaleData& locale, const std::string& fixed,
                         bool negative) {
    return parts_text(compact_parts(state, locale, fixed, negative));
}

std::vector<NumberText> apply_number_affixes(const NumberFormatState& state, const LocaleData& locale,
                                            std::vector<NumberText> number, bool negative, bool zero, bool nan) {
    // NaN has no sign category even if its floating-point sign bit is set.
    // `always` still supplies a plus; `exceptZero` does not.
    std::vector<NumberText> out;
    switch (state.sign_display) {
    case SignDisplay::Auto:
        if (negative) out.push_back(NumberText{"minusSign", "-"});
        break;
    case SignDisplay::Always:
        out.push_back(negative ? NumberText{"minusSign", "-"} : NumberText{"plusSign", "+"});
        break;
    case SignDisplay::Never: break;
    case SignDisplay::ExceptZero:
        if (!zero && !nan) out.push_back(negative ? NumberText{"minusSign", "-"} : NumberText{"plusSign", "+"});
        break;
    case SignDisplay::Negative:
        if (negative && !zero) out.push_back(NumberText{"minusSign", "-"});
        break;
    }
    // A currency before the amount, and the gap its code is written with, come
    // first; one written after it is held back for the end.
    std::vector<NumberText> suffix;
    if (state.style == NumberStyle::Currency) {
        const std::string text = currency_text(state.locale, state.currency, state.currency_as_code);
        const char* gap = state.currency_as_code ? locale.currency_gap : "";
        if (locale.currency_before) {
            out.push_back(NumberText{"currency", text});
            if (*gap) out.push_back(NumberText{"literal", gap});
        } else {
            suffix.push_back(NumberText{"literal", locale.currency_gap});
            suffix.push_back(NumberText{"currency", text});
        }
    }
    out.insert(out.end(), number.begin(), number.end());
    out.insert(out.end(), suffix.begin(), suffix.end());
    if (state.style == NumberStyle::Percent) {
        // A compact pattern writes its percent sign as `unit` with a plain
        // space before it, where the four locales write `percentSign` after a
        // no-break space: Chromium 158 and Node v22.22.3 both answer
        // `{notation: "compact", style: "percent"}` so, and only there.
        const bool compact = state.notation == Notation::Compact;
        if (*locale.percent_gap) out.push_back(NumberText{"literal", compact ? " " : locale.percent_gap});
        out.push_back(NumberText{compact ? "unit" : "percentSign", "%"});
    }
    return out;
}

/// The exponent of a scientific or engineering mantissa, as `formatToParts`
/// names it: the `E`, a minus sign when the exponent is negative, and the
/// digits.
void append_exponent(std::vector<NumberText>& parts, int exponent) {
    parts.push_back(NumberText{"exponentSeparator", "E"});
    if (exponent < 0) parts.push_back(NumberText{"exponentMinusSign", "-"});
    parts.push_back(NumberText{"exponentInteger",
                               std::to_string(exponent < 0 ? -static_cast<long long>(exponent) : exponent)});
}

/// The parts of a formatted number, which `format()` writes one after another
/// and `formatToParts` answers as they are.
std::vector<NumberText> number_parts(const NumberFormatState& state, const JsValue& argument) {
    const LocaleData& locale = locale_data(state.locale);
    JsValue prim = argument.is_object_like() ? js_to_primitive(argument, JsPrimitiveHint::Number) : argument;
    if (prim.type == JsType::BigInt) {
        const BigIntData& data = *prim.big_int_value();
        const bool negative = data.negative;
        const bool zero = data.is_zero();
        std::string integer = bigint_to_string(data);
        if (negative) integer.erase(0, 1);
        if (state.style == NumberStyle::Percent && !zero) integer += "00";
        if (state.notation == Notation::Compact) {
            return apply_number_affixes(state, locale, compact_parts(state, locale, integer, negative), negative, zero,
                                        false);
        }
        if (!state.sig_digits && state.notation == Notation::Standard) {
            SplitText split;
            split.integer = integer;
            std::vector<NumberText> parts = split_parts(split, state.min_integer, locale, state.grouping);
            if (state.min_fraction > 0 && !state.strip_if_integer) {
                parts.push_back(NumberText{"decimal", locale.decimal});
                parts.push_back(
                    NumberText{"fraction", std::string(static_cast<std::size_t>(state.min_fraction), '0')});
            }
            return apply_number_affixes(state, locale, std::move(parts), negative, zero, false);
        }
        // A BigInt has no fraction, and the same two doors answer it: so many
        // significant digits (Node v22.22.3 rounds 123456789012345678901234567890n
        // at three to `123,000,000,000,000,000,000,000,000,000`), and the
        // exponential notations.
        std::vector<NumberText> parts;
        if (state.notation == Notation::Standard) {
            parts = split_parts(precision_split(integer, state.min_sig, state.max_sig, state, negative),
                                state.min_integer, locale, state.grouping);
        } else {
            int exponent = 0;
            const SplitText split = exponent_split(integer, state, exponent, negative);
            parts = split_parts(split, state.min_integer, locale, state.grouping);
            append_exponent(parts, exponent);
        }
        return apply_number_affixes(state, locale, std::move(parts), negative, zero, false);
    }

    double value = js_to_number(prim);
    const bool nan = std::isnan(value);
    const bool negative = !nan && std::signbit(value);
    const bool infinity = std::isinf(value);
    std::vector<NumberText> number;
    bool zero = false;
    if (nan) {
        number.push_back(NumberText{"nan", "NaN"});
    } else if (infinity) {
        number.push_back(NumberText{"infinity", "\xE2\x88\x9E"});
    } else {
        value = std::fabs(value);
        if (state.style == NumberStyle::Percent) value *= 100.0;

        // The digits, rounded where the options say, and written either as a
        // plain number or as a mantissa and an exponent (ECMA-402 1.5).
        if (state.notation == Notation::Compact) {
            zero = value == 0.0;
            return apply_number_affixes(state, locale, compact_parts(state, locale, shortest_decimal(value), negative),
                                        negative, zero, nan);
        }
        if (state.notation == Notation::Standard && state.rounding_priority != RoundingPriority::Auto) {
            const SplitText split = strip_integer_zeros(either_precision(shortest_decimal(value), state, negative),
                                                        state.strip_if_integer);
            const std::string all = split.integer + split.fraction;
            zero = all.find_first_not_of('0') == std::string::npos;
            number = split_parts(split, state.min_integer, locale, state.grouping);
        } else if (state.notation == Notation::Standard && !state.sig_digits) {
            // The plain path keeps the rounding it had: a fixed-point text
            // rounded at so many fraction digits and padded to the minimum.
            const std::string digits = round_fraction(shortest_decimal(value), state.max_fraction, state.min_fraction,
                                                      state, negative);
            zero = digits.find_first_not_of("0.") == std::string::npos;
            const std::size_t point = digits.find('.');
            SplitText split;
            split.integer = point == std::string::npos ? digits : digits.substr(0, point);
            split.fraction = point == std::string::npos ? std::string() : digits.substr(point + 1);
            number = split_parts(strip_integer_zeros(split, state.strip_if_integer), state.min_integer, locale,
                                 state.grouping);
        } else {
            SplitText split;
            int exponent = 0;
            if (state.notation == Notation::Standard) {
                split = precision_split(shortest_decimal(value), state.min_sig, state.max_sig, state, negative);
            } else {
                split = exponent_split(shortest_decimal(value), state, exponent, negative);
            }
            const SplitText written = strip_integer_zeros(split, state.strip_if_integer);
            const std::string all = written.integer + written.fraction;
            zero = all.find_first_not_of('0') == std::string::npos;
            number = split_parts(written, state.min_integer, locale, state.grouping);
            if (state.notation != Notation::Standard) append_exponent(number, exponent);
        }
    }
    return apply_number_affixes(state, locale, std::move(number), negative, zero, nan);
}

std::string format_number(const NumberFormatState& state, const JsValue& argument) {
    return parts_text(number_parts(state, argument));
}

// ---------------------------------------------------------------------------
// The objects
// ---------------------------------------------------------------------------

JsValue make_number_format(const NumberFormatState& state, JsObject* prototype) {
    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = prototype ? prototype : JsIntrinsics::get().object_proto;
    cell->exotic = std::make_shared<NumberFormatState>(state);
    return JsValue::make_object(cell);
}

/// Reads the options object into `state`, throwing where the standard throws.
void apply_options(const JsValue& options_in, NumberFormatState& state) {
    if (options_in.is_undefined()) return;
    if (options_in.type == JsType::Null) {
        js_throw_type_error("Cannot convert undefined or null to object");
    }
    JsValue options = options_in.is_object_like() ? options_in : js_to_object(options_in);
    ListWalkRoots roots({&options});

    const JsValue matcher = options.get_property("localeMatcher");
    if (!matcher.is_undefined()) {
        const std::string text = js_to_string(matcher);
        if (text != "lookup" && text != "best fit") {
            js_throw_range_error("Value " + text + " out of range for Intl.NumberFormat options property localeMatcher");
        }
    }

    (void)read_numbering_system_option(options);

    const JsValue style = options.get_property("style");
    if (!style.is_undefined()) {
        const std::string text = js_to_string(style);
        if (text == "decimal") {
            state.style = NumberStyle::Decimal;
        } else if (text == "percent") {
            state.style = NumberStyle::Percent;
        } else if (text == "currency") {
            state.style = NumberStyle::Currency;
        } else {
            js_throw_range_error("Value " + text + " out of range for Intl.NumberFormat options property style");
        }
    }

    // SetNumberFormatUnitOptions reads the currency and unit options in
    // this order whether or not the style uses them: `currency` is required
    // only under style currency, and the rest are validated here and used
    // only there (`unit` styles are refused at `style` above).
    const JsValue currency = options.get_property("currency");
    std::string currency_code;
    if (!currency.is_undefined()) currency_code = js_to_string(currency);
    std::string currency_display;
    {
        const JsValue display = options.get_property("currencyDisplay");
        if (!display.is_undefined()) {
            currency_display = js_to_string(display);
            if (currency_display != "code" && currency_display != "symbol" &&
                currency_display != "narrowSymbol" && currency_display != "name") {
                js_throw_range_error("Value " + currency_display +
                                     " out of range for Intl.NumberFormat options property currencyDisplay");
            }
        }
    }
    (void)read_enum_option(options, "currencySign", {"standard", "accounting"}, "NumberFormat");
    {
        const JsValue unit = options.get_property("unit");
        if (!unit.is_undefined()) (void)js_to_string(unit);
        const JsValue unit_display = options.get_property("unitDisplay");
        if (!unit_display.is_undefined()) (void)js_to_string(unit_display);
    }
    // `notation` is read here, in the standard's order, and all four of its
    // values are answered: the two exponential ones since Phase 1678, and
    // `compact` over CLDR's short and long patterns since Phase 1750.
    const std::string notation_text =
        read_enum_option(options, "notation", {"standard", "scientific", "engineering", "compact"},
                         "NumberFormat");
    if (notation_text == "scientific") state.notation = Notation::Scientific;
    else if (notation_text == "engineering") state.notation = Notation::Engineering;
    else if (notation_text == "compact") state.notation = Notation::Compact;
    if (state.notation == Notation::Compact) {
        // §SetNumberFormatDigitOptions for the compact notation: no fraction
        // digits and two significant digits, and while the script names no
        // digit option both pairs round and the finer wins (`123.456` is 123K,
        // `123456` is 123K, `1234` is 1.2K). The grouping is `min2` unless the
        // script says otherwise, which is 1000T and 10,000T.
        state.min_fraction = 0;
        state.max_fraction = 0;
        state.min_sig = 1;
        state.max_sig = 2;
        state.grouping = Grouping::Min2;
    }

    if (state.style == NumberStyle::Currency) {
        if (currency.is_undefined()) {
            js_throw_type_error("Currency code is required with currency style.");
        }
        if (currency_code.size() != 3 || !std::all_of(currency_code.begin(), currency_code.end(), is_alpha)) {
            js_throw_range_error("Invalid currency code : " + currency_code);
        }
        state.currency = currency_code;
        for (char& c : state.currency) c = upper(c);
        if (currency_display == "code") {
            state.currency_as_code = true;
        } else if (!currency_display.empty() && currency_display != "symbol") {
            js_throw_range_error("Value " + currency_display +
                                 " out of range for Intl.NumberFormat options property currencyDisplay");
        }
        // Chromium 158 answers a currency under `scientific`/`engineering`
        // with the decimal defaults (none and three fraction digits), not the
        // currency's own two: `€1.235E4` where Node v22.22.3 writes `€1.23E4`.
        // The browser is the reference this engine is held to (Phase 1678).
        const int minor = currency_fraction_digits(state.currency);
        if (state.notation == Notation::Standard) {
            state.min_fraction = minor;
            state.max_fraction = minor;
        }
    } else if (state.style == NumberStyle::Percent) {
        // §16.3's per-style defaults: a percent has no fraction digits unless
        // the script asks, where a decimal has three at most.
        state.min_fraction = 0;
        state.max_fraction = 0;
    }

    state.min_integer = read_int_option(options, "minimumIntegerDigits", state.min_integer, 1, 21);
    // The two fraction reads keep their values, because whether the script
    // named one decides the rounding type the compact notation reports.
    const JsValue min_fraction_value = options.get_property("minimumFractionDigits");
    const JsValue max_fraction_value = options.get_property("maximumFractionDigits");
    state.min_fraction = read_int_option_value(min_fraction_value, "minimumFractionDigits", state.min_fraction, 0, 100);
    state.max_fraction = read_int_option_value(max_fraction_value, "maximumFractionDigits", state.max_fraction, 0, 100);
    const bool fraction_named = !min_fraction_value.is_undefined() || !max_fraction_value.is_undefined();
    // The compact notation's own maximum is none at all, so a script that names
    // only a minimum takes ECMA-402 1.5's `max(mnfd, 3)` as the maximum:
    // Chromium 158 answers `1.234K` for `{notation: "compact",
    // minimumFractionDigits: 2}`.
    if (state.notation == Notation::Compact && !min_fraction_value.is_undefined() &&
        max_fraction_value.is_undefined()) {
        state.max_fraction = std::max(state.min_fraction, 3);
    }
    if (state.min_fraction > state.max_fraction) {
        js_throw_range_error(
            "Value minimumFractionDigits is greater than maximumFractionDigits");
    }

    // The significant-digit options take the rounding over from the fraction
    // digits when either is given (ECMA-402 1.5, SetNumberFormatDigitOptions);
    // the fraction digits above still format when they are not. Chromium 158's
    // two messages are the ones written here.
    const JsValue min_sig_value = options.get_property("minimumSignificantDigits");
    const JsValue max_sig_value = options.get_property("maximumSignificantDigits");
    if (!min_sig_value.is_undefined() || !max_sig_value.is_undefined()) {
        state.sig_digits = true;
        // The compact notation's two significant digits are a default, not a
        // cap: a script that names a minimum significant digits alone keeps
        // ECMA-402's own 21 for the maximum (Chromium 158 answers `1.234K`).
        if (state.notation == Notation::Compact && max_sig_value.is_undefined()) state.max_sig = 21;
        if (!min_sig_value.is_undefined()) {
            const double number = js_to_number(min_sig_value);
            if (!std::isnan(number) && std::trunc(number) >= 1 && std::trunc(number) <= 21) {
                state.min_sig = static_cast<int>(std::trunc(number));
            } else {
                js_throw_range_error("minimumSignificantDigits value is out of range.");
            }
        }
        if (!max_sig_value.is_undefined()) {
            const double number = js_to_number(max_sig_value);
            if (!std::isnan(number) && std::trunc(number) >= 1 && std::trunc(number) <= 21) {
                state.max_sig = static_cast<int>(std::trunc(number));
            } else {
                js_throw_range_error("maximumSignificantDigits value is out of range.");
            }
        }
        if (state.min_sig > state.max_sig) {
            js_throw_range_error("maximumSignificantDigits value is out of range.");
        }
    }
    // Under the compact notation both pairs round — the finer answer kept —
    // while the script names neither a digit option nor a priority: one named
    // pair takes the rounding over, which is ECMA-402 1.5's `roundingPriority:
    // "auto"`, and a script that asks for both keeps `morePrecision`.

    // The rounding options of 2023 (ECMA-402 1.5, SetNumberFormatDigitOptions):
    // the multiple the kept digit is a multiple of, how that digit is decided,
    // which pair of digit options rounds, and whether a rounded integer keeps
    // its fraction zeros. Read in the standard's order — after the digit
    // options they round, before `compactDisplay` — and refused the way Node
    // v22.22.3 refuses them.
    bool priority_named = false;
    {
        const JsValue increment_value = options.get_property("roundingIncrement");
        const std::string mode_text = read_enum_option(
            options, "roundingMode",
            {"ceil", "floor", "expand", "trunc", "halfCeil", "halfFloor", "halfExpand", "halfTrunc", "halfEven"},
            "NumberFormat");
        const std::string priority_text =
            read_enum_option(options, "roundingPriority", {"auto", "morePrecision", "lessPrecision"}, "NumberFormat");
        const std::string strip_text =
            read_enum_option(options, "trailingZeroDisplay", {"auto", "stripIfInteger"}, "NumberFormat");
        priority_named = !priority_text.empty();
        if (priority_text == "morePrecision") state.rounding_priority = RoundingPriority::MorePrecision;
        else if (priority_text == "lessPrecision") state.rounding_priority = RoundingPriority::LessPrecision;
        if (mode_text == "ceil") state.rounding_mode = RoundingMode::Ceil;
        else if (mode_text == "floor") state.rounding_mode = RoundingMode::Floor;
        else if (mode_text == "expand") state.rounding_mode = RoundingMode::Expand;
        else if (mode_text == "trunc") state.rounding_mode = RoundingMode::Trunc;
        else if (mode_text == "halfCeil") state.rounding_mode = RoundingMode::HalfCeil;
        else if (mode_text == "halfFloor") state.rounding_mode = RoundingMode::HalfFloor;
        else if (mode_text == "halfTrunc") state.rounding_mode = RoundingMode::HalfTrunc;
        else if (mode_text == "halfEven") state.rounding_mode = RoundingMode::HalfEven;
        if (strip_text == "stripIfInteger") state.strip_if_integer = true;
        if (!increment_value.is_undefined()) {
            const double number = js_to_number(increment_value);
            const double integer = std::isnan(number) ? 0.0 : std::trunc(number);
            if (!(integer >= 1 && integer <= 5000) || !rounding_increment_allowed(static_cast<int>(integer))) {
                js_throw_range_error("roundingIncrement value is out of range.");
            }
            state.rounding_increment = static_cast<int>(integer);
            if (state.rounding_increment != 1) {
                // A multiple of the increment counts in fraction digits only:
                // the rounding type is `fractionDigits` while the script names
                // no significant digits and asks for no priority — the compact
                // notation's own `morePrecision` counting as one, since it is
                // set when nothing is named.
                const bool compact_default = state.notation == Notation::Compact && !priority_named &&
                                             !state.sig_digits && !fraction_named;
                const bool type_is_fraction =
                    !state.sig_digits && state.rounding_priority == RoundingPriority::Auto && !compact_default;
                if (!type_is_fraction) {
                    js_throw_type_error(
                        "roundingIncrement value is not 1 with significant digits or a roundingPriority: "
                        "RoundingType is not fractionDigits");
                }
                if (state.min_fraction != state.max_fraction) {
                    js_throw_range_error("maximumFractionDigits value is out of range.");
                }
            }
        }
    }
    if (state.notation == Notation::Compact && !priority_named && !state.sig_digits && !fraction_named) {
        state.rounding_priority = RoundingPriority::MorePrecision;
    }
    // `compactDisplay` names the width of the compact patterns, and is read
    // whether or not the notation is compact (a bad value is a RangeError
    // either way); it answers only under `compact`.
    const std::string compact_display_text =
        read_enum_option(options, "compactDisplay", {"short", "long"}, "NumberFormat");
    if (compact_display_text == "long") state.compact_display = CompactDisplay::Long;

    // `useGrouping` asks for one of four behaviours (ECMA-402 1.5): the
    // locale's own rule, every group separated, no separator in a four digit
    // number, and none at all. Chromium 158 refuses any other string, and so
    // does this; the compact notation has already asked for `min2` when the
    // script named none.
    const JsValue grouping = options.get_property("useGrouping");
    if (!grouping.is_undefined()) {
        if (grouping.type == JsType::String) {
            const std::string text = js_to_string(grouping);
            if (text == "always") state.grouping = Grouping::Always;
            else if (text == "auto") state.grouping = Grouping::Auto;
            else if (text == "min2") state.grouping = Grouping::Min2;
            else js_throw_range_error("Value " + text +
                                      " out of range for Intl.NumberFormat options property useGrouping");
        } else {
            state.grouping = grouping.is_truthy() ? Grouping::Always : Grouping::Off;
        }
    }

    const JsValue sign = options.get_property("signDisplay");
    if (!sign.is_undefined()) {
        const std::string text = js_to_string(sign);
        if (text == "auto") state.sign_display = SignDisplay::Auto;
        else if (text == "always") state.sign_display = SignDisplay::Always;
        else if (text == "never") state.sign_display = SignDisplay::Never;
        else if (text == "exceptZero") state.sign_display = SignDisplay::ExceptZero;
        else if (text == "negative") state.sign_display = SignDisplay::Negative;
        else js_throw_range_error("Value " + text + " out of range for Intl.NumberFormat options property signDisplay");
    }
}

JsValue construct_number_format(Args args, JsObject* prototype) {
    NumberFormatState state;
    const std::vector<std::string> requested = canonical_locales(args.empty() ? JsValue::make_undefined() : args[0]);
    apply_options(args.size() > 1 ? args[1] : JsValue::make_undefined(), state);
    state.locale = resolve_locale(requested);
    return make_number_format(state, prototype);
}

/// `Intl.NumberFormat(...)` without `new` answers a formatter too, and it has
/// no `new.target` to read the prototype from: it takes the `fallback` the
/// install wrote, which is `Intl.NumberFormat.prototype`. The pointer is raw
/// and stays valid for as long as the realm does — the prototype is reachable
/// from the constructor, the constructor from `Intl`, and `Intl` from the
/// global object — which is the same lifetime every native function has.
JsValue construct_call(Args args, JsObject* fallback) {
    const JsValue* target = JsValue::current_new_target();
    JsObject* prototype = fallback;
    if (target && target->is_object_like()) {
        const JsValue candidate = target->get_property("prototype");
        if (candidate.is_object_like()) {
            prototype = candidate.object_val.get();
        } else if (JsIntrinsics* realm = target->function_realm()) {
            // §10.1.14 step 4: not an object, so the intrinsic comes from
            // newTarget's realm — this realm's NumberFormat.prototype when
            // the realms are the same object, the other's when they are not.
            if (realm->intl_numberformat_proto) prototype = realm->intl_numberformat_proto;
        }
    }
    return construct_number_format(args, prototype);
}

// ---------------------------------------------------------------------------
// DateTimeFormat
// ---------------------------------------------------------------------------
//
// Bounded on purpose: `dateStyle` and `timeStyle` (full, long, medium, short),
// either or both, over the same four locale patterns `NumberFormat` carries,
// in UTC or the process's own zone, with `formatToParts`. The component
// options (`weekday`, `year`, `month`, `day`, `hour`, ...) are **refused with
// a `RangeError` that says so**, rather than answered with a guess: a date
// printed in the wrong order is worse than a date that says it cannot be
// printed, and CLDR's field-combination patterns are a phase of their own.
//
// Every literal below — the `, ` after a weekday, the ` at ` / ` à ` / ` um `
// between a long date and its time, the `dd.MM.y` order of a German medium
// date, the lowercase `am` of `en-GB`'s twelve-hour clock — was read out of
// Node v22.22.3 one format at a time, as the number patterns were.

/// A real array of strings. `JsValue::make_array` sets `is_array`, which is
/// what `Array.isArray` and `JSON.stringify` read; an object with
/// `Array.prototype` for a prototype answers `{"0":...,"length":...}` instead.
JsValue string_array(const std::vector<std::string>& items) {
    std::vector<JsValue> elements;
    elements.reserve(items.size());
    for (const std::string& item : items) elements.push_back(JsValue::make_string(item));
    return JsValue::make_array(elements);
}

enum class DateStyle : int { Full = 0, Long = 1, Medium = 2, Short = 3 };
enum class TimeStyle : int { Full = 0, Long = 1, Medium = 2, Short = 3 };

struct DateLocale {
    const char* name;
    bool hour12;
    const char* months_long[12];
    const char* months_short[12];
    const char* months_narrow[12];
    const char* weekdays_long[7];   ///< Sunday first, as `tm_wday` is
    const char* weekdays_short[7];
    const char* weekdays_narrow[7];
    /// The two eras these patterns can print: the common one, then the one
    /// before it (`AD`/`BC`, `ap. J.-C.`/`av. J.-C.`, `n. Chr.`/`v. Chr.`).
    const char* era_ce_short;
    const char* era_bce_short;
    const char* era_ce_long;
    const char* era_bce_long;
    const char* am;
    const char* pm;
    const char* zone_short;
    const char* zone_long;
    /// Full, Long, Medium, Short.
    const char* date[4];
    const char* time[4];
    /// Between the date and the time: after a full or long date, after a
    /// medium one, and after a short one. Three strings, not two, because a
    /// French short date joins its time with a bare space (`02/01/2026 03:04`)
    /// where its medium date uses `, ` (`2 janv. 2026, 03:04`).
    const char* verbose_join;
    const char* compact_join;
    const char* short_join;
    /// CLDR keeps a stand-alone set of the short month and weekday names where
    /// they differ from the ones a date prints: German asks for `Jan` in
    /// `{month: "short"}` but `Jan.` inside `2. Jan. 2026`. `nullptr` means the
    /// two sets are the same, as they are in the other three locales here.
    const char* const* months_short_alone;
    const char* const* weekdays_short_alone;
    /// `{era: "narrow"}` is `A` and `B` in English and falls back to the
    /// abbreviated names in French and German, which have no narrow form.
    const char* era_ce_narrow;
    const char* era_bce_narrow;
};

/// The stand-alone German names: `{month: "short"}` answers `Jan` and
/// `{weekday: "short"}` answers `Fr`, where a date prints `Jan.` and `Fr.`.
constexpr const char* kDeMonthsShortAlone[12] = {"Jan", "Feb", "Mär", "Apr", "Mai", "Jun",
                                                 "Jul", "Aug", "Sep", "Okt", "Nov", "Dez"};
constexpr const char* kDeWeekdaysShortAlone[7] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};

constexpr DateLocale kDateLocales[] = {
    {"en-US", true,
     {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October",
      "November", "December"},
     {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"},
     {"J", "F", "M", "A", "M", "J", "J", "A", "S", "O", "N", "D"},
     {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"},
     {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"},
     {"S", "M", "T", "W", "T", "F", "S"},
     "AD", "BC", "Anno Domini", "Before Christ",
     "AM", "PM", "UTC", "Coordinated Universal Time",
     {"EEEE, MMMM d, y", "MMMM d, y", "MMM d, y", "M/d/yy"},
     {"h:mm:ss a ZZZZ", "h:mm:ss a Z", "h:mm:ss a", "h:mm a"},
     " at ", ", ", ", ", nullptr, nullptr, "A", "B"},
    {"en-GB", false,
     {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October",
      "November", "December"},
     {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sept", "Oct", "Nov", "Dec"},
     {"J", "F", "M", "A", "M", "J", "J", "A", "S", "O", "N", "D"},
     {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"},
     {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"},
     {"S", "M", "T", "W", "T", "F", "S"},
     "AD", "BC", "Anno Domini", "Before Christ",
     "am", "pm", "UTC", "Coordinated Universal Time",
     {"EEEE, d MMMM y", "d MMMM y", "d MMM y", "dd/MM/y"},
     {"HH:mm:ss ZZZZ", "HH:mm:ss Z", "HH:mm:ss", "HH:mm"},
     " at ", ", ", ", ", nullptr, nullptr, "A", "B"},
    {"fr-FR", false,
     {"janvier", "février", "mars", "avril", "mai", "juin", "juillet", "août", "septembre", "octobre",
      "novembre", "décembre"},
     {"janv.", "févr.", "mars", "avr.", "mai", "juin", "juil.", "août", "sept.", "oct.", "nov.", "déc."},
     {"J", "F", "M", "A", "M", "J", "J", "A", "S", "O", "N", "D"},
     {"dimanche", "lundi", "mardi", "mercredi", "jeudi", "vendredi", "samedi"},
     {"dim.", "lun.", "mar.", "mer.", "jeu.", "ven.", "sam."},
     {"D", "L", "M", "M", "J", "V", "S"},
     "ap. J.-C.", "av. J.-C.", "après Jésus-Christ", "avant Jésus-Christ",
     "AM", "PM", "UTC", "temps universel coordonné",
     {"EEEE d MMMM y", "d MMMM y", "d MMM y", "dd/MM/y"},
     {"HH:mm:ss ZZZZ", "HH:mm:ss Z", "HH:mm:ss", "HH:mm"},
     " à ", ", ", " ", nullptr, nullptr},
    {"de-DE", false,
     {"Januar", "Februar", "März", "April", "Mai", "Juni", "Juli", "August", "September", "Oktober",
      "November", "Dezember"},
     {"Jan.", "Feb.", "März", "Apr.", "Mai", "Juni", "Juli", "Aug.", "Sept.", "Okt.", "Nov.", "Dez."},
     {"J", "F", "M", "A", "M", "J", "J", "A", "S", "O", "N", "D"},
     {"Sonntag", "Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag"},
     {"So.", "Mo.", "Di.", "Mi.", "Do.", "Fr.", "Sa."},
     {"S", "M", "D", "M", "D", "F", "S"},
     "n. Chr.", "v. Chr.", "n. Chr.", "v. Chr.",
     "AM", "PM", "UTC", "Koordinierte Weltzeit",
     {"EEEE, d. MMMM y", "d. MMMM y", "dd.MM.y", "dd.MM.yy"},
     {"HH:mm:ss ZZZZ", "HH:mm:ss Z", "HH:mm:ss", "HH:mm"},
     " um ", ", ", ", ", kDeMonthsShortAlone, kDeWeekdaysShortAlone, nullptr, nullptr},
};

const DateLocale& date_locale(const std::string& name) {
    for (const DateLocale& data : kDateLocales) {
        if (name == data.name) return data;
    }
    return kDateLocales[0];
}

/// The numeric date a formatter made with no options answers, which is not one
/// of the four `dateStyle` patterns in any locale here: `short` carries a
/// two-digit year where this keeps four, and a German default is `2.1.2026`
/// where the German `short` and `medium` patterns zero-pad the day and month.
const char* kDefaultDate[4] = {"M/d/y", "dd/MM/y", "dd/MM/y", "d.M.y"};

struct DateFormatState : JsExotic {
    std::string locale{"en-US"};
    bool has_date{false};
    bool has_time{false};
    bool numeric_default{false};   ///< no options at all: the locale's `M/d/y`
    DateStyle date_style{DateStyle::Medium};
    TimeStyle time_style{TimeStyle::Medium};
    bool utc{false};
    std::string time_zone{"UTC"};

    // What the component options asked for, when any were given: two patterns
    // (a date one and a time one, either may be empty) and the widths, which
    // `resolvedOptions` echoes back exactly as read.
    bool component_date{false};
    bool component_time{false};
    bool text_month{false};
    bool clock12{true};
    std::string date_pattern;
    std::string time_pattern;
    std::string weekday_opt;
    std::string era_opt;
    std::string year_opt;
    std::string month_opt;
    std::string day_opt;
    std::string hour_opt;
    std::string minute_opt;
    std::string second_opt;
    std::string zone_name_opt;
};

/// The pieces a pattern is rendered from.
struct DateFields {
    int year{1970};
    int month{0};
    int day{1};
    int weekday{4};
    int hour{0};
    int minute{0};
    int second{0};
};

struct DateText {
    std::string type;
    std::string value;
};

/// The year a date prints: there is no year 0 in the calendar a browser uses,
/// so year 0 is 1 BC, year -1 is 2 BC, and the smallest date a `Date` can hold
/// (year -271821) is written `271822` — which is what Chromium 158 answers and
/// what this printed as `-271821` until phase 1354. No era is printed: none of
/// the patterns here carries `G`, and ICU prints none for these styles either.
int proleptic_year(int year) { return year <= 0 ? 1 - year : year; }

std::string two_digits(int value) {
    std::string out = std::to_string(value);
    if (out.size() < 2) out.insert(out.begin(), '0');
    return out;
}

int twelve_hour(int hour) {
    const int h = hour % 12;
    return h == 0 ? 12 : h;
}

/// Reads the clock: `ms` is the epoch milliseconds a script passed, and `utc`
/// says which of the two zones this formatter was made for.
bool fields_from_time(double ms, bool utc, DateFields& fields) {
    // `TimeClip`: a `Date` holds at most ±8,640,000,000,000,000 ms — the ends
    // are year 275760 and year -271821 — and one millisecond past either is
    // `NaN` to `Date`, so a `RangeError` here, as Chromium answers.
    if (!std::isfinite(ms) || std::fabs(ms) > 8.64e15) return false;
    const double seconds = std::floor(ms / 1000.0);
    if (std::fabs(seconds) > 8.64e12) return false;   // beyond `time_t`'s year range
    const auto as_time = static_cast<std::time_t>(seconds);
    std::tm broken{};
    const bool ok = utc ? ::gmtime_r(&as_time, &broken) != nullptr : ::localtime_r(&as_time, &broken) != nullptr;
    if (!ok) return false;
    fields.year = broken.tm_year + 1900;
    fields.month = broken.tm_mon;
    fields.day = broken.tm_mday;
    fields.weekday = broken.tm_wday;
    fields.hour = broken.tm_hour;
    fields.minute = broken.tm_min;
    fields.second = broken.tm_sec;
    return true;
}

/// The zone's short name as the C library spells it, for a local formatter.
std::string local_zone_name(const DateFormatState& state, const DateFields& fields) {
    if (state.utc) return {};
    std::tm broken{};
    broken.tm_year = fields.year - 1900;
    broken.tm_mon = fields.month;
    broken.tm_mday = fields.day;
    broken.tm_hour = fields.hour;
    broken.tm_min = fields.minute;
    broken.tm_sec = fields.second;
    broken.tm_isdst = -1;
    char buffer[32];
    buffer[0] = '\0';
    std::mktime(&broken);
    if (std::strftime(buffer, sizeof buffer, "%Z", &broken) == 0) return "UTC";
    return buffer;
}

/// One `{type, value}` piece of a formatted date. Adjacent literals merge, as
/// ICU's are: a pattern's `,` and the space that follows it are one literal.
void push_part(std::vector<DateText>* parts, const std::string& type, const std::string& value) {
    if (parts == nullptr) return;
    if (type == "literal" && !parts->empty() && parts->back().type == "literal") {
        parts->back().value += value;
        return;
    }
    parts->push_back(DateText{type, value});
}

/// Renders one CLDR-shaped pattern. The letters this subset knows are `y`
/// (`yy` two-digit), `M` (1..2 digits, `MMM` short, `MMMM` long), `d`, `E`
/// (weekday, long), `H`/`h` (24- and 12-hour), `m`, `s`, `a` (day period) and
/// `Z` (`ZZZZ` long zone name). `'` quotes a literal, as CLDR does.
std::string render_pattern(const DateLocale& locale, const std::string& pattern, const DateFields& fields,
                           const std::string& zone_short, const std::string& zone_long,
                           std::vector<DateText>* parts) {
    std::string out;
    // A pattern that is one field is CLDR's "stand-alone" form, whose short
    // names can differ from the ones a longer date prints: `{month: "short"}`
    // is `Jan` in German where `2. Jan. 2026` prints `Jan.`.
    const bool stand_alone = !pattern.empty() && pattern.find_first_not_of(pattern[0]) == std::string::npos;
    auto emit = [&](const std::string& type, const std::string& value) {
        out += value;
        push_part(parts, type, value);
    };
    for (std::size_t i = 0; i < pattern.size();) {
        const char c = pattern[i];
        if (c == '\'') {
            std::string literal;
            std::size_t j = i + 1;
            while (j < pattern.size() && pattern[j] != '\'') literal.push_back(pattern[j++]);
            emit("literal", literal);
            i = j < pattern.size() ? j + 1 : j;
            continue;
        }
        std::size_t run = 1;
        while (i + run < pattern.size() && pattern[i + run] == c) ++run;
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))) {
            emit("literal", std::string(run, c));
            i += run;
            continue;
        }
        switch (c) {
            case 'y': {
                const int printed = proleptic_year(fields.year);
                if (run >= 4 || run == 1) emit("year", std::to_string(printed));
                else emit("year", two_digits(printed % 100));
                break;
            }
            case 'M':
                if (run >= 5) emit("month", locale.months_narrow[fields.month]);
                else if (run == 4) emit("month", locale.months_long[fields.month]);
                else if (run == 3)
                    emit("month", stand_alone && locale.months_short_alone ? locale.months_short_alone[fields.month]
                                                                          : locale.months_short[fields.month]);
                else if (run == 2) emit("month", two_digits(fields.month + 1));
                else emit("month", std::to_string(fields.month + 1));
                break;
            case 'd':
                emit("day", run == 2 ? two_digits(fields.day) : std::to_string(fields.day));
                break;
            case 'E':
                if (run >= 5) emit("weekday", locale.weekdays_narrow[fields.weekday]);
                else if (run == 3)
                    emit("weekday", stand_alone && locale.weekdays_short_alone
                                        ? locale.weekdays_short_alone[fields.weekday]
                                        : locale.weekdays_short[fields.weekday]);
                else emit("weekday", locale.weekdays_long[fields.weekday]);
                break;
            case 'G': {
                const bool before = fields.year <= 0;
                const char* name = nullptr;
                if (run >= 5) {
                    // A narrow era with no name of its own falls back to the
                    // abbreviated one, not the long one: French answers
                    // `ap. J.-C.` where English answers `A`.
                    name = before ? locale.era_bce_narrow : locale.era_ce_narrow;
                    if (name == nullptr) name = before ? locale.era_bce_short : locale.era_ce_short;
                } else if (run >= 4) {
                    name = before ? locale.era_bce_long : locale.era_ce_long;
                } else {
                    name = before ? locale.era_bce_short : locale.era_ce_short;
                }
                emit("era", name);
                break;
            }
            case 'H':
                emit("hour", run == 2 ? two_digits(fields.hour) : std::to_string(fields.hour));
                break;
            case 'h':
                emit("hour", run == 2 ? two_digits(twelve_hour(fields.hour)) : std::to_string(twelve_hour(fields.hour)));
                break;
            case 'm':
                emit("minute", run == 2 ? two_digits(fields.minute) : std::to_string(fields.minute));
                break;
            case 's':
                emit("second", run == 2 ? two_digits(fields.second) : std::to_string(fields.second));
                break;
            case 'a':
                emit("dayPeriod", fields.hour < 12 ? locale.am : locale.pm);
                break;
            case 'Z':
                emit("timeZoneName", run >= 3 ? zone_long : zone_short);
                break;
            default:
                emit("literal", std::string(run, c));
                break;
        }
        i += run;
    }
    return out;
}


/// The patterns a formatter built from component options renders, one set per
/// locale: the date field sets first, then the time ones. They are CLDR's
/// "available formats" for these four locales, read out of Node v22.22.3 one
/// option set at a time and reduced to a single run per field — the width the
/// caller asked for widens the run (`M` to `MMMM`) and never narrows it, which
/// is why `en-GB`'s `{year, month, day}` keeps its two-digit day in `dd/MM/y`.
///
/// A field set that is not in the table is a `RangeError` naming it: a guessed
/// pattern prints a date in an order the browser would not, and the four sets
/// a page asks for most (`yMd`, `yMMMd`, `yMMMMd`, `Hm`) are here in both
/// classes of month width.
struct ComponentPattern {
    const char* key;
    const char* pattern;
};

/// `E` weekday, `G` era, `y` year, `n`/`t` month (numeric or text), `d` day.
constexpr ComponentPattern kDatePatterns[4][12] = {
    {{"y", "y"},
     {"n", "M"},
     {"d", "d"},
     {"E", "E"},
     {"yn", "M'/'y"},
     {"yt", "M' 'y"},
     {"nd", "M'/'d"},
     {"td", "M' 'd"},
     {"ynd", "M'/'d'/'y"},
     {"ytd", "M' 'd', 'y"},
     {"Eynd", "E', 'M'/'d'/'y"},
     {"Eytd", "E', 'M' 'd', 'y"}},
    {{"y", "y"},
     {"n", "M"},
     {"d", "d"},
     {"E", "E"},
     {"yn", "MM'/'y"},
     {"yt", "M' 'y"},
     {"nd", "dd'/'MM"},
     {"td", "d' 'M"},
     {"ynd", "dd'/'MM'/'y"},
     {"ytd", "d' 'M' 'y"},
     {"Eynd", "E', 'dd'/'MM'/'y"},
     {"Eytd", "E', 'd' 'M' 'y"}},
    {{"y", "y"},
     {"n", "M"},
     {"d", "d"},
     {"E", "E"},
     {"yn", "MM'/'y"},
     {"yt", "M' 'y"},
     {"nd", "dd'/'MM"},
     {"td", "d' 'M"},
     {"ynd", "dd'/'MM'/'y"},
     {"ytd", "d' 'M' 'y"},
     {"Eynd", "E' 'dd'/'MM'/'y"},
     {"Eytd", "E' 'd' 'M' 'y"}},
    {{"y", "y"},
     {"n", "M"},
     {"d", "d"},
     {"E", "E"},
     {"yn", "M'/'y"},
     {"yt", "M' 'y"},
     {"nd", "d'.'M'.'"},
     {"td", "d'. 'M"},
     {"ynd", "d'.'M'.'y"},
     {"ytd", "d'. 'M' 'y"},
     {"Eynd", "E', 'd'.'M'.'y"},
     {"Eytd", "E', 'd'. 'M' 'y"}},
};

/// `H`/`h` hour (24- or 12-hour clock), `m` minute, `s` second, `a` day period.
/// A German hour alone is `HH' Uhr'` and a French one `HH' h'`; a 24-hour
/// locale asked for `hour12` renders `h' 'a` like the rest.
constexpr ComponentPattern kTimePatterns[4][9] = {
    {{"h", "h' 'a"}, {"H", "H"}, {"m", "m"}, {"s", "s"}, {"hm", "h':'mm' 'a"}, {"Hm", "H':'mm"}, {"hms", "h':'mm':'ss' 'a"}, {"Hms", "H':'mm':'ss"},
     {"ms", "mm':'ss"}},
    {{"h", "h' 'a"}, {"H", "H"}, {"m", "m"}, {"s", "s"}, {"hm", "h':'mm' 'a"}, {"Hm", "H':'mm"}, {"hms", "h':'mm':'ss' 'a"}, {"Hms", "H':'mm':'ss"},
     {"ms", "mm':'ss"}},
    {{"h", "h' 'a"}, {"H", "H' h'"}, {"m", "m"}, {"s", "s"}, {"hm", "h':'mm' 'a"}, {"Hm", "H':'mm"}, {"hms", "h':'mm':'ss' 'a"}, {"Hms", "H':'mm':'ss"},
     {"ms", "mm':'ss"}},
    {{"h", "h' 'a"}, {"H", "H' Uhr'"}, {"m", "m"}, {"s", "s"}, {"hm", "h':'mm' 'a"}, {"Hm", "H':'mm"}, {"hms", "h':'mm':'ss' 'a"}, {"Hms", "H':'mm':'ss"},
     {"ms", "mm':'ss"}},
};

/// The era-bearing field sets ICU does not spell as "the rest, then the era":
/// a French or German month and day put the era first (`ap. J.-C. 02/01`), and
/// a German `G y M d` pads the day and month (`02.01.2026 n. Chr.`) where the
/// same set without an era is `2.1.2026`.
constexpr ComponentPattern kEraPatterns[6] = {
    {"en-GB|GEynd", "E', 'd'/'M'/'y' 'G"},
    {"fr-FR|Gnd", "G' 'dd'/'MM"},
    {"de-DE|G", "dd'.'MM'.'y' 'G"},
    {"de-DE|GEynd", "E', 'dd'.'MM'.'y' 'G"},
    {"de-DE|Gnd", "G' 'd'.'M'.'"},
    {"de-DE|Gynd", "dd'.'MM'.'y' 'G"},
};

const char* era_pattern(const std::string& locale, const std::string& key) {
    const std::string wanted = locale + "|" + key;
    for (const ComponentPattern& entry : kEraPatterns) {
        if (wanted == entry.key) return entry.pattern;
    }
    return nullptr;
}

int locale_index(const std::string& name) {
    for (int i = 0; i < 4; ++i) {
        if (name == kDateLocales[i].name) return i;
    }
    return 0;
}

const char* component_pattern(const ComponentPattern (&table)[12], const std::string& key) {
    for (const ComponentPattern& entry : table) {
        if (key == entry.key) return entry.pattern;
    }
    return nullptr;
}

const char* component_time_pattern(const ComponentPattern (&table)[9], const std::string& key) {
    for (const ComponentPattern& entry : table) {
        if (key == entry.key) return entry.pattern;
    }
    return nullptr;
}

/// The run a letter has in a finished pattern, which is the width
/// `resolvedOptions` reports back: `en-GB` asked for a numeric month answers
/// `2-digit`, because `02/01/2026` is what it prints.
int pattern_run(const std::string& pattern, char letter) {
    for (std::size_t i = 0; i < pattern.size();) {
        if (pattern[i] == '\'') {
            const std::size_t end = pattern.find('\'', i + 1);
            i = end == std::string::npos ? pattern.size() : end + 1;
            continue;
        }
        std::size_t run = 1;
        while (i + run < pattern.size() && pattern[i + run] == pattern[i]) ++run;
        if (pattern[i] == letter) return static_cast<int>(run);
        i += run;
    }
    return 0;
}

/// Widens each field's run in a pattern to what the caller asked for. A run
/// never shrinks: `en-GB`'s `dd/MM/y` prints `02/01/2026` for a request of
/// `{"numeric", "numeric", "numeric"}`, because that is what the browser prints.
std::string widen_pattern(const std::string& base, int month_run, int day_run, int year_run, int weekday_run,
                          int era_run, int hour_run, int minute_run, int second_run) {
    auto asked = [&](char c) -> int {
        switch (c) {
            case 'M': return month_run;
            case 'd': return day_run;
            case 'y': return year_run;
            case 'E': return weekday_run;
            case 'G': return era_run;
            case 'h':
            case 'H': return hour_run;
            case 'm': return minute_run;
            case 's': return second_run;
            default: return 0;
        }
    };
    std::string out;
    for (std::size_t i = 0; i < base.size();) {
        if (base[i] == '\'') {
            const std::size_t end = base.find('\'', i + 1);
            const std::size_t stop = end == std::string::npos ? base.size() : end + 1;
            out.append(base, i, stop - i);
            i = stop;
            continue;
        }
        const char c = base[i];
        std::size_t run = 1;
        while (i + run < base.size() && base[i + run] == c) ++run;
        // The widened run is what prints; the run the pattern had is what the
        // scan steps over, or a widened `M` would swallow what follows it.
        const std::size_t original = run;
        const int want = asked(c);
        if (want > 0 && static_cast<std::size_t>(want) > run) run = static_cast<std::size_t>(want);
        out.append(run, c);
        i += original;
    }
    return out;
}

/// The number a `DateTimeFormat` formats: a `TimeClip`ped epoch in
/// milliseconds, with the standard's `RangeError` for one out of range.
std::string format_date(const DateFormatState& state, const JsValue& argument, std::vector<DateText>* parts) {
    // `format()`, `format(undefined)` and `formatToParts(undefined)` mean the
    // current time: ECMA-402 step 3 substitutes `Date.now()`. Handing the
    // `NaN` of `ToNumber(undefined)` to the fields is a `RangeError` no browser
    // raises.
    const double ms = argument.is_undefined() ? js_current_time_ms() : js_to_number(argument);
    DateFields fields;
    if (!fields_from_time(ms, state.utc, fields)) {
        js_throw_range_error("Invalid time value");
    }
    const DateLocale& locale = date_locale(state.locale);
    const std::string local_zone = local_zone_name(state, fields);
    const std::string zone_short = state.utc ? locale.zone_short : (local_zone.empty() ? "UTC" : local_zone);
    const std::string zone_long = state.utc ? locale.zone_long : zone_short;

    std::string out;
    auto append = [&](const std::string& type, const std::string& text) {
        out += text;
        push_part(parts, type, text);
    };

    if (state.numeric_default) {
        const std::string pattern = kDefaultDate[locale_data_name(state.locale) == "en-US" ? 0
                                                 : locale_data_name(state.locale) == "de-DE" ? 3
                                                                           : 1];
        out += render_pattern(locale, pattern, fields, zone_short, zone_long, parts);
        if (state.component_time) {
            const bool french = locale_data_name(state.locale) == "fr-FR";
            append("literal", french ? locale.short_join : locale.compact_join);
            out += render_pattern(locale, state.time_pattern, fields, zone_short, zone_long, parts);
        }
        return out;
    }
    if (state.component_date) {
        out += render_pattern(locale, state.date_pattern, fields, zone_short, zone_long, parts);
    } else if (state.has_date) {
        out += render_pattern(locale, locale.date[static_cast<int>(state.date_style)], fields, zone_short, zone_long,
                              parts);
    }
    if ((state.component_date || state.has_date) && (state.component_time || state.has_time)) {
        // A component date is "textual" when its month is a name: `en-US` joins
        // that with ` at ` (`Friday, January 2, 2026 at 03:04`) and a numeric
        // one with `, `. A French numeric date joins with a bare space, as its
        // short `dateStyle` does. A date with no component keeps the join its
        // style asks for, even beside a component time.
        const bool verbose = state.component_date ? state.text_month
                                                  : state.date_style == DateStyle::Full || state.date_style == DateStyle::Long;
        const bool short_join = state.component_date ? locale_data_name(state.locale) == "fr-FR" : state.date_style == DateStyle::Short;
        append("literal", verbose ? locale.verbose_join : short_join ? locale.short_join : locale.compact_join);
    }
    if (state.component_time) {
        out += render_pattern(locale, state.time_pattern, fields, zone_short, zone_long, parts);
    } else if (state.has_time) {
        out += render_pattern(locale, locale.time[static_cast<int>(state.time_style)], fields, zone_short, zone_long,
                              parts);
    }
    return out;
}

int read_style_option(const JsValue& options, const char* name, int fallback) {
    const JsValue value = options.get_property(name);
    if (value.is_undefined()) return fallback;
    const std::string text = js_to_string(value);
    if (text == "full") return 0;
    if (text == "long") return 1;
    if (text == "medium") return 2;
    if (text == "short") return 3;
    js_throw_range_error("Value " + text + " out of range for Intl.DateTimeFormat options property " + name);
}

/// Reads one component option: the width as ECMA-402 spells it, or the empty
/// string when the caller did not ask for the field. A width outside the set
/// the spec allows is a `RangeError`, with the browser's wording.
std::string read_component(const JsValue& options, const char* name, std::initializer_list<const char*> allowed) {
    const JsValue value = options.get_property(name);
    if (value.is_undefined()) return {};
    const std::string text = js_to_string(value);
    std::string list;
    for (const char* candidate : allowed) {
        if (text == candidate) return text;
        if (!list.empty()) list += ", ";
        list += std::string("\"") + candidate + "\"";
    }
    js_throw_range_error(std::string("Value \"") + text +
                         "\" out of range for Intl.DateTimeFormat options property " + name +
                         "; must be one of: " + list);
    return {};
}

/// `timeZoneName`, whose two rendered widths are `short` and `long`. The
/// generic (`shortGeneric`, day-one text like `Los Angeles Time`) and offset
/// (`shortOffset`, `GMT+2`) spellings need data this engine has no table for,
/// and are refused by name rather than answered with a lie.
std::string read_zone_name(const JsValue& options) {
    const JsValue value = options.get_property("timeZoneName");
    if (value.is_undefined()) return {};
    const std::string text = js_to_string(value);
    if (text == "short" || text == "long") return text;
    if (text == "shortOffset" || text == "longOffset" || text == "shortGeneric" || text == "longGeneric") {
        js_throw_range_error("Intl.DateTimeFormat timeZoneName: \"" + text +
                             "\" is not implemented in this engine: use \"short\" or \"long\"");
    }
    js_throw_range_error("Value \"" + text +
                         "\" out of range for Intl.DateTimeFormat options property timeZoneName");
    return {};
}

void apply_date_options(const JsValue& options_in, DateFormatState& state) {
    if (!options_in.is_undefined() && options_in.type == JsType::Null) {
        js_throw_type_error("Cannot convert undefined or null to object");
    }
    const bool has_options = !options_in.is_undefined();
    JsValue options = has_options ? (options_in.is_object_like() ? options_in : js_to_object(options_in))
                                  : options_in;
    ListWalkRoots roots({&options});
    const bool object = options.is_object_like();

    if (object) {
        const JsValue matcher = options.get_property("localeMatcher");
        if (!matcher.is_undefined()) {
            const std::string text = js_to_string(matcher);
            if (text != "lookup" && text != "best fit") {
                js_throw_range_error(
                    "Value " + text + " out of range for Intl.DateTimeFormat options property localeMatcher");
            }
        }
    }

    if (object) {
        // `calendar` and `numberingSystem` are read here, between
        // `localeMatcher` and `hour12`, as CreateDateTimeFormat orders them:
        // their getters fire and their abrupt completions land at this
        // point. Applying either (canonicalising the calendar, numbering
        // from the system) is task 1311's remaining work, so the values are
        // read — and `numberingSystem` validated — and then let go.
        const JsValue calendar = options.get_property("calendar");
        if (!calendar.is_undefined()) (void)js_to_string(calendar);
        (void)read_numbering_system_option(options);
    }

    const JsValue zone = object ? options.get_property("timeZone") : JsValue::make_undefined();
    if (!zone.is_undefined()) {
        const std::string text = js_to_string(zone);
        if (text != "UTC") {
            js_throw_range_error("Invalid time zone specified: " + text);
        }
        state.utc = true;
        state.time_zone = "UTC";
    } else {
        const char* env = std::getenv("TZ");
        state.utc = env == nullptr || *env == '\0' || std::string(env) == "UTC";
        state.time_zone = state.utc ? "UTC" : std::string(env);
    }

    if (!object) {
        // `new Intl.DateTimeFormat()`, or with only a locale: the standard
        // fills in the locale's numeric year, month and day.
        state.has_date = true;
        state.numeric_default = true;
        return;
    }

    const DateLocale& locale = date_locale(state.locale);

    // The four shapes this engine cannot lay out yet, refused by name: a
    // `dayPeriod` and a `fractionalSecondDigits` need a pattern of their own,
    // an `hourCycle` a clock other than the locale's two, and the generic and
    // offset zone names spellings no time-zone table here carries.
    for (const char* component : {"dayPeriod", "fractionalSecondDigits", "hourCycle"}) {
        if (!options.get_property(component).is_undefined()) {
            js_throw_range_error(std::string("Intl.DateTimeFormat option ") + component +
                                 " is not implemented in this engine: see docs/tasks/1311-the-rest-of-intl.md");
        }
    }

    const std::string weekday = read_component(options, "weekday", {"long", "short", "narrow"});
    const std::string era = read_component(options, "era", {"long", "short", "narrow"});
    const std::string year = read_component(options, "year", {"numeric", "2-digit"});
    const std::string month = read_component(options, "month", {"numeric", "2-digit", "long", "short", "narrow"});
    const std::string day = read_component(options, "day", {"numeric", "2-digit"});
    const std::string hour = read_component(options, "hour", {"numeric", "2-digit"});
    const std::string minute = read_component(options, "minute", {"numeric", "2-digit"});
    const std::string second = read_component(options, "second", {"numeric", "2-digit"});
    const std::string zone_name = read_zone_name(options);

    const JsValue format_matcher = options.get_property("formatMatcher");
    if (!format_matcher.is_undefined()) {
        const std::string text = js_to_string(format_matcher);
        if (text != "basic" && text != "best fit") {
            js_throw_range_error(
                "Value " + text + " out of range for Intl.DateTimeFormat options property formatMatcher");
        }
    }

    const bool any_date = !weekday.empty() || !era.empty() || !year.empty() || !month.empty() || !day.empty();
    const bool any_time = !hour.empty() || !minute.empty() || !second.empty() || !zone_name.empty();

    const bool has_date_style = !options.get_property("dateStyle").is_undefined();
    const bool has_time_style = !options.get_property("timeStyle").is_undefined();
    if (has_date_style && any_date) {
        js_throw_range_error("Can't set option dateStyle when a date component is used");
    }
    if (has_time_style && any_time) {
        js_throw_range_error("Can't set option timeStyle when a time component is used");
    }

    // `hour12` picks the clock, as it does in a browser: it is not a request
    // the locale's own clock can refuse, so `en-GB` asked for `hour12: true`
    // renders `3:04 am` and `en-US` asked for `hour12: false` renders `03:04`.
    state.clock12 = locale.hour12;
    const JsValue hour12 = options.get_property("hour12");
    if (!hour12.is_undefined()) state.clock12 = hour12.is_truthy();

    const auto run_for = [](const std::string& width, int numeric_run, int two_digit_run, int short_run,
                             int long_run, int narrow_run) {
        if (width == "2-digit") return two_digit_run;
        if (width == "short") return short_run;
        if (width == "long") return long_run;
        if (width == "narrow") return narrow_run;
        return numeric_run;
    };

    if (any_date) {
        state.component_date = true;
        state.has_date = true;
        state.text_month = month == "long" || month == "short" || month == "narrow";
        std::string key;
        if (!weekday.empty()) key += "E";
        if (!year.empty()) key += "y";
        // A text month is its own field set only beside a year or a day
        // (`yMMMM`, `MMMMd`); on its own it is the same `M` pattern widened.
        if (!month.empty()) key += (state.text_month && (!year.empty() || !day.empty())) ? "t" : "n";
        if (!day.empty()) key += "d";
        const int locale_slot = locale_index(state.locale);
        const char* spelled = era.empty() ? nullptr : era_pattern(state.locale, "G" + key);
        std::string pattern;
        if (spelled != nullptr) {
            pattern = spelled;
        } else if (key.empty()) {
            pattern = kDefaultDate[locale_slot];
            if (!era.empty()) pattern += "' 'G";
        } else {
            const char* base = component_pattern(kDatePatterns[locale_slot], key);
            if (base == nullptr) {
                js_throw_range_error("Intl.DateTimeFormat has no pattern for the date fields " + key + " in " +
                                     state.locale + ": see docs/tasks/1311-the-rest-of-intl.md");
            }
            pattern = base;
            // The era is never an entry of its own: ICU puts it after whatever
            // the other fields printed (`2026 AD`, `1/2/2026 BC`).
            if (!era.empty()) pattern += "' 'G";
        }
        state.date_pattern = widen_pattern(pattern, run_for(month, 1, 2, 3, 4, 5), run_for(day, 1, 2, 0, 0, 0),
                                           run_for(year, 1, 2, 0, 0, 0), run_for(weekday, 0, 0, 3, 4, 5),
                                           run_for(era, 1, 0, 1, 4, 5), 0, 0, 0);
        state.weekday_opt = weekday;
        state.era_opt = era;
        state.year_opt = year;
        state.month_opt = month;
        state.day_opt = day;
    }

    if (any_time) {
        state.component_time = true;
        state.has_time = true;
        std::string key;
        if (!hour.empty()) key += state.clock12 ? "h" : "H";
        if (!minute.empty()) key += "m";
        if (!second.empty()) key += "s";
        const std::string zone = zone_name == "long" ? "ZZZZ" : "Z";
        if (key.empty()) {
            // A zone name on its own: no time at all beside it.
            state.time_pattern = zone;
        } else {
            const char* base = component_time_pattern(kTimePatterns[locale_index(state.locale)], key);
            if (base == nullptr) {
                js_throw_range_error("Intl.DateTimeFormat has no pattern for the time fields " + key + " in " +
                                     state.locale + ": see docs/tasks/1311-the-rest-of-intl.md");
            }
            // A 24-hour clock pads its hour (`03:04`), with one exception in
            // the non-US locales: when seconds AND a timeZoneName are present
            // (`2 January 2026 at 3:04:05 UTC`), ICU drops the leading zero;
            // without a timeZoneName (`02/01/2026, 03:04:05`), it stays `03`.
            const bool unpadded = !second.empty() && !zone_name.empty() && !state.clock12 && state.locale != "en-US";
            const int hour_run = state.clock12 || unpadded ? run_for(hour, 1, 2, 0, 0, 0) : 2;
            state.time_pattern = widen_pattern(base, 0, 0, 0, 0, 0, hour_run,
                                               run_for(minute, 1, 2, 0, 0, 0),
                                               run_for(second, 1, 2, 0, 0, 0));
            if (!zone_name.empty()) state.time_pattern += "' '" + zone;
        }
        state.hour_opt = hour;
        state.minute_opt = minute;
        state.second_opt = second;
        state.zone_name_opt = zone_name;
    }

    if (has_date_style) {
        state.has_date = true;
        state.date_style = static_cast<DateStyle>(read_style_option(options, "dateStyle", 2));
    }
    if (has_time_style) {
        state.has_time = true;
        state.time_style = static_cast<TimeStyle>(read_style_option(options, "timeStyle", 2));
        // A `timeStyle` is one fixed pattern per locale, and this engine has
        // no table for the same style on the other clock: `hour12` picks the
        // clock for a component time (phase 1364), and against a style it is
        // refused rather than ignored.
        if (!hour12.is_undefined() && state.clock12 != locale.hour12) {
            js_throw_range_error(std::string("hour12 must be ") + (locale.hour12 ? "true" : "false") +
                                 " for this engine's " + locale.name + " timeStyle patterns");
        }
    }
    if (!any_date && any_time && hour.empty() && minute.empty() && second.empty()) {
        // A zone name on its own still prints the date: `{timeZoneName:
        // "short"}` in a browser answers `1/2/2026, UTC`, the locale's
        // default numeric date and then the zone.
        state.has_date = true;
        state.numeric_default = true;
    }
    if (!has_date_style && !has_time_style && !any_date && !any_time) {
        // `new Intl.DateTimeFormat()` answers the locale's numeric date.
        state.has_date = true;
        state.numeric_default = true;
    }
}

JsValue make_date_format(const DateFormatState& state, JsObject* prototype) {
    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = prototype ? prototype : JsIntrinsics::get().object_proto;
    cell->exotic = std::make_shared<DateFormatState>(state);
    return JsValue::make_object(cell);
}

JsValue construct_date_format(Args args, JsObject* fallback) {
    DateFormatState state;
    const std::vector<std::string> requested = canonical_locales(args.empty() ? JsValue::make_undefined() : args[0]);
    state.locale = resolve_locale(requested);
    apply_date_options(args.size() > 1 ? args[1] : JsValue::make_undefined(), state);
    const JsValue* target = JsValue::current_new_target();
    JsObject* prototype = fallback;
    if (target && target->is_object_like()) {
        const JsValue candidate = target->get_property("prototype");
        if (candidate.is_object_like()) prototype = candidate.object_val.get();
    }
    return make_date_format(state, prototype);
}

DateFormatState* date_format_of(const char* what) {
    DateFormatState* state = exotic_of<DateFormatState>(JsValue::current_this());
    if (!state) {
        js_throw_type_error(std::string("Failed to execute '") + what +
                            "' on 'Intl.DateTimeFormat': Illegal invocation");
    }
    return state;
}

// ---------------------------------------------------------------------------
// ListFormat
// ---------------------------------------------------------------------------
//
// ECMA-402 §14 over the four locale patterns this engine carries (`en-US`,
// `en-GB`, `fr-FR`, `de-DE`): conjunction, disjunction and unit in long, short
// and narrow widths, with `format`, `formatToParts`, `resolvedOptions` and
// `supportedLocalesOf`. Every separator — Oxford comma in `en-US` vs none in
// `en-GB`, `&` in `en-US` short conjunction, `de-DE` `unit` keeping `, ` for
// pairs and ` und ` for three or more — was read out of Node v22.22.3.

enum class ListType : int { Conjunction = 0, Disjunction = 1, Unit = 2 };
enum class ListStyle : int { Long = 0, Short = 1, Narrow = 2 };

struct ListPattern {
    const char* pair;
    const char* start;
    const char* middle;
    const char* end;
};

constexpr ListPattern kListPatterns[4][3][3] = {
    // en-US
    {
        {
            {" and ", ", ", ", ", ", and "},
            {" & ", ", ", ", ", ", & "},
            {", ", ", ", ", ", ", "},
        },
        {
            {" or ", ", ", ", ", ", or "},
            {" or ", ", ", ", ", ", or "},
            {" or ", ", ", ", ", ", or "},
        },
        {
            {", ", ", ", ", ", ", "},
            {", ", ", ", ", ", ", "},
            {" ", " ", " ", " "},
        },
    },
    // en-GB
    {
        {
            {" and ", ", ", ", ", " and "},
            {" and ", ", ", ", ", " and "},
            {", ", ", ", ", ", ", "},
        },
        {
            {" or ", ", ", ", ", " or "},
            {" or ", ", ", ", ", " or "},
            {" or ", ", ", ", ", " or "},
        },
        {
            {", ", ", ", ", ", ", "},
            {", ", ", ", ", ", ", "},
            {" ", " ", " ", " "},
        },
    },
    // fr-FR
    {
        {
            {" et ", ", ", ", ", " et "},
            {" et ", ", ", ", ", " et "},
            {", ", ", ", ", ", ", "},
        },
        {
            {" ou ", ", ", ", ", " ou "},
            {" ou ", ", ", ", ", " ou "},
            {" ou ", ", ", ", ", " ou "},
        },
        {
            {" et ", ", ", ", ", " et "},
            {" et ", ", ", ", ", " et "},
            {" ", " ", " ", " "},
        },
    },
    // de-DE
    {
        {
            {" und ", ", ", ", ", " und "},
            {" und ", ", ", ", ", " und "},
            {" und ", ", ", ", ", " und "},
        },
        {
            {" oder ", ", ", ", ", " oder "},
            {" oder ", ", ", ", ", " oder "},
            {" oder ", ", ", ", ", " oder "},
        },
        {
            {", ", ", ", ", ", " und "},
            {", ", ", ", ", ", " und "},
            {", ", ", ", ", ", " und "},
        },
    },
};

struct ListFormatState : JsExotic {
    std::string locale{"en-US"};
    ListType type{ListType::Conjunction};
    ListStyle style{ListStyle::Long};
};

struct ListPart {
    const char* type;
    std::string value;
};

std::string canonicalize_list_locale(const std::string& tag) {
    const std::string canonical = canonicalize_locale(tag);
    if (canonical.empty()) return {};
    // Reject dangling or empty extension singletons (e.g. `en-u` or `en-u-x-a`)
    // and malformed `t` extensions that carry only a single 2-char tkey.
    const std::vector<std::string> parts = split_tag(canonical);
    for (std::size_t i = 1; i < parts.size(); ++i) {
        if (parts[i].size() == 1) {
            if (parts[i][0] == 'x') break;
            if (i + 1 >= parts.size() || parts[i + 1].size() == 1) return {};
            if (parts[i][0] == 't') {
                // `t` requires either a tlang (>=2 alpha/3 digit first subtag)
                // or at least one tkey (alpha+digit) followed by >=1 tvalue.
                std::size_t j = i + 1;
                while (j < parts.size() && parts[j].size() != 1) ++j;
                const std::size_t count = j - (i + 1);
                const std::string& first = parts[i + 1];
                const bool starts_tkey = first.size() == 2 && is_alpha(first[0]) && is_digit(first[1]);
                if (starts_tkey && count == 1) return {};
            }
        }
    }
    return canonical;
}

std::string strip_locale_extensions(const std::string& tag) {
    const std::vector<std::string> parts = split_tag(tag);
    std::string out;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i > 0 && parts[i].size() == 1) break;
        if (!out.empty()) out.push_back('-');
        out += parts[i];
    }
    return out;
}

std::vector<std::string> canonical_list_locales(const JsValue& locales) {
    std::vector<std::string> out;
    if (locales.is_undefined()) return out;
    if (locales.type == JsType::Null) {
        js_throw_type_error("Cannot convert undefined or null to object");
    }
    if (locales.type == JsType::String) {
        const std::string canonical = canonicalize_list_locale(locales.to_string());
        if (canonical.empty()) js_throw_range_error("Incorrect locale information provided");
        out.push_back(canonical);
        return out;
    }
    if (!locales.is_object_like()) {
        // `ToObject(primitive)` has no own `length` property -> empty list.
        return out;
    }
    const double raw_len = js_to_number(locales.get_property("length"));
    const std::size_t length = (std::isnan(raw_len) || raw_len <= 0.0)
                                   ? 0
                                   : static_cast<std::size_t>(std::min(raw_len, 9007199254740991.0));
    for (std::size_t i = 0; i < length; ++i) {
        const std::string key = std::to_string(i);
        if (!locales.has_property(key)) continue;
        const JsValue elem = locales.get_property(key);
        if (elem.type != JsType::String && !elem.is_object_like()) {
            js_throw_type_error("Language ID should be string or object.");
        }
        const std::string canonical = canonicalize_list_locale(js_to_string(elem));
        if (canonical.empty()) js_throw_range_error("Incorrect locale information provided");
        if (std::find(out.begin(), out.end(), canonical) == out.end()) out.push_back(canonical);
    }
    return out;
}

std::string resolve_list_locale(const std::vector<std::string>& requested) {
    // One resolver for every `Intl` object since phase 1677; the list and
    // display-name data is keyed by the language's default region, so the
    // index below reads `locale_data_name`.
    return resolve_locale(requested);
}

int list_locale_index(const std::string& locale) {
    const std::string data = locale_data_name(locale);
    if (data == "en-US") return 0;
    if (data == "en-GB") return 1;
    if (data == "fr-FR") return 2;
    if (data == "de-DE") return 3;
    return 0;
}

const ListPattern& list_pattern_for(const ListFormatState& state) {
    return kListPatterns[list_locale_index(state.locale)][static_cast<int>(state.type)]
                        [static_cast<int>(state.style)];
}

bool list_locale_supported(const std::string& tag) {
    const std::string base = strip_locale_extensions(tag);
    if (locale_supported(base)) return true;
    const std::string language = base.substr(0, base.find('-'));
    return language == "en" || language == "fr" || language == "de";
}

void read_list_matcher_option(const JsValue& options, const char* context, bool allow_primitive) {
    if (options.is_undefined()) return;
    JsValue obj = options;
    if (!obj.is_object_like()) {
        if (!allow_primitive) js_throw_type_error("Options must be an object");
        obj = js_to_object(obj);
    }
    ListWalkRoots roots({&obj});
    const JsValue matcher_val = obj.get_property("localeMatcher");
    if (!matcher_val.is_undefined()) {
        const std::string matcher = js_to_string(matcher_val);
        if (matcher != "lookup" && matcher != "best fit") {
            js_throw_range_error(std::string("Value ") + matcher + " out of range for " + context +
                                 " options property localeMatcher");
        }
    }
}

void apply_list_options(const JsValue& options, ListFormatState& state) {
    if (options.is_undefined()) return;
    read_list_matcher_option(options, "Intl.ListFormat", false);

    const JsValue type_val = options.get_property("type");
    if (!type_val.is_undefined()) {
        const std::string text = js_to_string(type_val);
        if (text == "conjunction") {
            state.type = ListType::Conjunction;
        } else if (text == "disjunction") {
            state.type = ListType::Disjunction;
        } else if (text == "unit") {
            state.type = ListType::Unit;
        } else {
            js_throw_range_error("Value " + text + " out of range for Intl.ListFormat options property type");
        }
    }

    const JsValue style_val = options.get_property("style");
    if (!style_val.is_undefined()) {
        const std::string text = js_to_string(style_val);
        if (text == "long") {
            state.style = ListStyle::Long;
        } else if (text == "short") {
            state.style = ListStyle::Short;
        } else if (text == "narrow") {
            state.style = ListStyle::Narrow;
        } else {
            js_throw_range_error("Value " + text + " out of range for Intl.ListFormat options property style");
        }
    }
}

JsValue construct_list_format(Args args, JsObject* fallback) {
    if (JsValue::current_requires_new()) {
        js_throw_type_error("Constructor Intl.ListFormat requires 'new'");
    }
    JsObject* prototype = fallback;
    if (const JsValue* derived = JsValue::current_derived_this()) {
        if (derived->is_object_like() && derived->object_val->prototype) {
            prototype = derived->object_val->prototype;
        }
    } else if (const JsValue* target = JsValue::current_new_target()) {
        if (JsIntrinsics* realm = target->function_realm()) {
            if (realm->intl_listformat_proto) prototype = realm->intl_listformat_proto;
        }
    }

    JsValue proto_root = JsValue::make_object(prototype);
    JsValue locales_arg = args.empty() ? JsValue::make_undefined() : args[0];
    JsValue options_arg = args.size() > 1 ? args[1] : JsValue::make_undefined();
    ListWalkRoots roots({&proto_root, &locales_arg, &options_arg});

    ListFormatState state;
    const std::vector<std::string> requested = canonical_list_locales(locales_arg);
    apply_list_options(options_arg, state);
    state.locale = resolve_list_locale(requested);

    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = proto_root.object_val ? proto_root.object_val.get() : JsIntrinsics::get().object_proto;
    cell->exotic = std::make_shared<ListFormatState>(state);
    return JsValue::make_object(cell);
}

ListFormatState* list_format_of(const char* what) {
    ListFormatState* state = exotic_of<ListFormatState>(JsValue::current_this());
    if (!state) {
        js_throw_type_error(std::string("Method Intl.ListFormat.prototype.") + what +
                            " called on incompatible receiver");
    }
    return state;
}

std::vector<std::string> string_list_from_iterable(const JsValue& list) {
    std::vector<std::string> items;
    if (list.is_undefined()) return items;
    js_iterate(list, [&](const JsValue& item) {
        if (item.type != JsType::String) {
            js_throw_type_error("Iterable yielded a non-string value");
        }
        items.push_back(item.to_string());
        return true;
    });
    return items;
}

void emit_list_part(std::vector<ListPart>& parts, const char* type, const std::string& value) {
    if (value.empty()) return;
    if (!parts.empty() && std::string(parts.back().type) == "literal" && std::string(type) == "literal") {
        parts.back().value += value;
        return;
    }
    parts.push_back({type, value});
}

std::string format_list_items(const ListFormatState& state, const std::vector<std::string>& items,
                              std::vector<ListPart>* parts) {
    const std::size_t n = items.size();
    if (n == 0) return {};
    if (n == 1) {
        if (parts) emit_list_part(*parts, "element", items[0]);
        return items[0];
    }
    const ListPattern& pat = list_pattern_for(state);
    if (n == 2) {
        if (parts) {
            emit_list_part(*parts, "element", items[0]);
            emit_list_part(*parts, "literal", pat.pair);
            emit_list_part(*parts, "element", items[1]);
        }
        return items[0] + pat.pair + items[1];
    }

    std::string out = items[0] + pat.start + items[1];
    if (parts) {
        emit_list_part(*parts, "element", items[0]);
        emit_list_part(*parts, "literal", pat.start);
        emit_list_part(*parts, "element", items[1]);
    }
    for (std::size_t i = 2; i + 1 < n; ++i) {
        out += pat.middle;
        out += items[i];
        if (parts) {
            emit_list_part(*parts, "literal", pat.middle);
            emit_list_part(*parts, "element", items[i]);
        }
    }
    out += pat.end;
    out += items[n - 1];
    if (parts) {
        emit_list_part(*parts, "literal", pat.end);
        emit_list_part(*parts, "element", items[n - 1]);
    }
    return out;
}

/// ECMA-402 §11.1.1 ToDateTimeOptions(options, required, defaults).
JsValue to_date_time_options(const JsValue& options, DateLocaleMode mode) {
    if (options.is_undefined()) {
        JsObject* out = Heap::default_heap().allocate_object();
        JsValue out_val = JsValue::make_object(out);
        if (mode == DateLocaleMode::AnyAll || mode == DateLocaleMode::DateOnly) {
            out_val.define_property("year", JsValue::make_string("numeric"), PropertyMap::Default);
            out_val.define_property("month", JsValue::make_string("numeric"), PropertyMap::Default);
            out_val.define_property("day", JsValue::make_string("numeric"), PropertyMap::Default);
        }
        if (mode == DateLocaleMode::AnyAll || mode == DateLocaleMode::TimeOnly) {
            out_val.define_property("hour", JsValue::make_string("numeric"), PropertyMap::Default);
            out_val.define_property("minute", JsValue::make_string("numeric"), PropertyMap::Default);
            out_val.define_property("second", JsValue::make_string("numeric"), PropertyMap::Default);
        }
        return out_val;
    }
    if (options.type == JsType::Null) {
        js_throw_type_error("Cannot convert undefined or null to object");
    }
    JsValue src = options.is_object_like() ? options : js_to_object(options);
    JsObject* out = Heap::default_heap().allocate_object();
    out->prototype = src.as_prototype();
    JsValue out_val = JsValue::make_object(out);
    ListWalkRoots roots({&src, &out_val});

    bool need_defaults = true;
    auto probe = [&](const char* name) {
        const JsValue v = src.get_property(name);
        out_val.define_property(name, v, PropertyMap::Default);
        if (!v.is_undefined()) need_defaults = false;
    };
    if (mode == DateLocaleMode::AnyAll || mode == DateLocaleMode::DateOnly) {
        for (const char* prop : {"weekday", "year", "month", "day"}) probe(prop);
    }
    if (mode == DateLocaleMode::AnyAll || mode == DateLocaleMode::TimeOnly) {
        for (const char* prop : {"dayPeriod", "hour", "minute", "second", "fractionalSecondDigits"}) probe(prop);
    }
    const JsValue date_style = src.get_property("dateStyle");
    out_val.define_property("dateStyle", date_style, PropertyMap::Default);
    const JsValue time_style = src.get_property("timeStyle");
    out_val.define_property("timeStyle", time_style, PropertyMap::Default);
    if (!date_style.is_undefined() || !time_style.is_undefined()) need_defaults = false;
    if (mode == DateLocaleMode::DateOnly && !time_style.is_undefined()) {
        js_throw_type_error("Invalid option : timeStyle");
    }
    if (mode == DateLocaleMode::TimeOnly && !date_style.is_undefined()) {
        js_throw_type_error("Invalid option : dateStyle");
    }
    if (need_defaults) {
        if (mode == DateLocaleMode::AnyAll || mode == DateLocaleMode::DateOnly) {
            for (const char* prop : {"year", "month", "day"}) {
                out_val.define_property(prop, JsValue::make_string("numeric"), PropertyMap::Default);
            }
        }
        if (mode == DateLocaleMode::AnyAll || mode == DateLocaleMode::TimeOnly) {
            for (const char* prop : {"hour", "minute", "second"}) {
                out_val.define_property(prop, JsValue::make_string("numeric"), PropertyMap::Default);
            }
        }
    }
    return out_val;
}

// ---------------------------------------------------------------------------
// PluralRules
// ---------------------------------------------------------------------------
//
// CLDR's cardinal and ordinal plural rules for the four locales this engine
// carries: which of a locale's plural categories a number falls in
// (`one`, `other`, and `two`/`few` for English ordinals, `many` for French
// cardinals), and which category a *range* of two numbers falls in.
//
// The operands are the number as it formats — rounded to
// `maximumFractionDigits`, padded to `minimumFractionDigits` — so the rule a
// number falls under is the rule of the text a page would print. That is why
// `{minimumFractionDigits: 1}` moves `select(1)` from `one` to `other`: the
// printed `1.0` has a fraction digit, and English's rule asks for none.
//
// Every rule below was read out of Node v22.22.3, one number at a time, and
// every one of the 306 rows of
// `tests/suites/1391-intl-pluralrules-answers-a-numbers-category.cpp` is its
// answer. The ranges are ICU's plural-range data, also measured.
//
// One divergence is deliberate and named in the phase document: ICU keeps 18
// significant digits, and past that it answers from an approximation
// (`Intl.PluralRules("fr-FR").select(1e18)` is `one` there). This engine
// evaluates the operands the standard defines, so it answers `many`. The suite
// pins numbers below 10^18, where the two agree.

enum class PluralType : int { Cardinal = 0, Ordinal = 1 };

struct PluralRulesState : JsExotic {
    /// What `resolvedOptions` answers: the locale's language (`en`, `fr`,
    /// `de`), or `en-US` for the default locale, which ICU keeps whole.
    std::string locale{"en-US"};
    PluralType type{PluralType::Cardinal};
    int min_integer{1};
    int min_fraction{0};
    int max_fraction{3};
};

PluralRulesState* plural_rules_of(const char* what) {
    PluralRulesState* state = exotic_of<PluralRulesState>(JsValue::current_this());
    if (!state) {
        js_throw_type_error(std::string("Failed to execute '") + what +
                            "' on 'Intl.PluralRules': Illegal invocation");
    }
    return state;
}

/// The operands a plural rule is evaluated over, read from the decimal text
/// the number formats to: `i` the integer part, `v` the number of fraction
/// digits the text carries, `f` those digits as an integer, and `n` the number.
struct PluralOperands {
    double n{0};
    double i{0};
    double f{0};
    int v{0};
};

PluralOperands plural_operands(double value, const PluralRulesState& state) {
    const NumberFormatState rounding_defaults;
    const std::string text = round_fraction(shortest_decimal(std::fabs(value)), state.max_fraction, state.min_fraction,
                                            rounding_defaults, false);
    const std::size_t point = text.find('.');
    const std::string integer = point == std::string::npos ? text : text.substr(0, point);
    const std::string fraction = point == std::string::npos ? std::string() : text.substr(point + 1);
    PluralOperands operands;
    operands.n = std::strtod(text.c_str(), nullptr);
    operands.i = std::strtod(integer.c_str(), nullptr);
    operands.f = fraction.empty() ? 0 : std::strtod(fraction.c_str(), nullptr);
    operands.v = static_cast<int>(fraction.size());
    return operands;
}

std::string plural_language(const PluralRulesState& state) {
    return state.locale.size() >= 2 ? state.locale.substr(0, 2) : state.locale;
}

/// The category a number falls in. A `NaN` and an infinity are `other`, as
/// Chromium answers: they match none of the rules, and none of the four
/// locales here names a category for them.
const char* plural_category(const PluralRulesState& state, double value) {
    if (!std::isfinite(value)) return "other";
    const PluralOperands operands = plural_operands(value, state);
    const std::string language = plural_language(state);
    if (state.type == PluralType::Ordinal) {
        if (language == "fr") return operands.n == 1 ? "one" : "other";
        if (language == "de") return "other";
        // English ordinals: 1st, 2nd, 3rd, 4th, and 11th, 12th, 13th, which are
        // the exceptions the hundred digit decides.
        const double tens = std::fmod(operands.n, 10);
        const double hundreds = std::fmod(operands.n, 100);
        if (tens == 1 && hundreds != 11) return "one";
        if (tens == 2 && hundreds != 12) return "two";
        if (tens == 3 && hundreds != 13) return "few";
        return "other";
    }
    if (language == "fr") {
        // `0` and `1` are `one` (and so are 0.5 and 1.5, whose integer part is
        // 0 and 1); a whole million and its multiples are `many`.
        if (operands.i == 0 || operands.i == 1) return "one";
        if (operands.i != 0 && std::fmod(operands.i, 1000000) == 0 && operands.v == 0) return "many";
        return "other";
    }
    // English and German: one and no fraction digits.
    if (operands.i == 1 && operands.v == 0) return "one";
    return "other";
}

/// The categories a locale's rules can answer, in CLDR's own order (ICU's
/// `resolvedOptions` enumeration answers a different order, which is its
/// hash set's and not the data's; the suite compares the set, and the phase
/// document names this).
std::vector<std::string> plural_categories(const PluralRulesState& state) {
    const std::string language = plural_language(state);
    if (state.type == PluralType::Ordinal) {
        if (language == "en") return {"one", "two", "few", "other"};
        if (language == "fr") return {"one", "other"};
        return {"other"};
    }
    if (language == "fr") return {"one", "many", "other"};
    return {"one", "other"};
}

/// Which category a pair of numbers falls in, from ICU's plural-range data:
/// English answers `other` for every pair; French only `one` and `one`; German
/// a French `one` on the right and anything on the left is `one`.
const char* plural_range(const PluralRulesState& state, const std::string& start, const std::string& end) {
    const std::string language = plural_language(state);
    if (state.type == PluralType::Ordinal) {
        return language == "fr" && start == "one" && end == "one" ? "one" : "other";
    }
    if (language == "fr") return start == "one" && end == "one" ? "one" : "other";
    if (language == "de") return start == "other" && end == "one" ? "one" : "other";
    return "other";
}

void apply_plural_options(const JsValue& options, PluralRulesState& state) {
    if (options.is_undefined()) return;
    // InitializePluralRules' read order: `localeMatcher`, `type`, `notation`,
    // `compactDisplay`, then the digit options. The notation pair is read
    // and validated here and let go — `resolvedOptions` does not carry them
    // yet — which is still another program than never reading them.
    read_locale_matcher_option(options, "PluralRules");
    const JsValue type = options.get_property("type");
    if (!type.is_undefined()) {
        const std::string text = js_to_string(type);
        if (text == "cardinal") {
            state.type = PluralType::Cardinal;
        } else if (text == "ordinal") {
            state.type = PluralType::Ordinal;
        } else {
            js_throw_range_error("Value " + text + " out of range for Intl.PluralRules options property type");
        }
    }
    (void)read_enum_option(options, "notation", {"standard", "compact"}, "PluralRules");
    (void)read_enum_option(options, "compactDisplay", {"short", "long"}, "PluralRules");

    state.min_integer = read_int_option(options, "minimumIntegerDigits", 1, 1, 21);
    state.min_fraction = read_int_option(options, "minimumFractionDigits", 0, 0, 100);
    const JsValue max_fraction_value = options.get_property("maximumFractionDigits");
    const bool has_max = !max_fraction_value.is_undefined();
    state.max_fraction = read_int_option_value(max_fraction_value, "maximumFractionDigits", 3, 0, 100);
    // A minimum widens the maximum unless the caller set one smaller, which the
    // standard calls out of range: `{minimumFractionDigits: 5}` reads back
    // `5, 5`, while `{5, 2}` is a `RangeError`.
    if (has_max && state.max_fraction < state.min_fraction) {
        js_throw_range_error("maximumFractionDigits value is out of range.");
    }
    if (!has_max && state.max_fraction < state.min_fraction) state.max_fraction = state.min_fraction;

    // The six rounding options of the number format this engine has no
    // machinery for are refused by name at their standard positions rather
    // than read and dropped: a category computed from a rounding the page
    // asked for and did not get is a wrong answer, and one that says it
    // cannot answer is not.
    for (const char* refused : {"minimumSignificantDigits", "maximumSignificantDigits", "roundingIncrement",
                                "roundingMode", "roundingPriority", "trailingZeroDisplay"}) {
        if (!options.get_property(refused).is_undefined()) {
            js_throw_range_error(std::string("Intl.PluralRules option ") + refused +
                                 " is not implemented in this engine: see docs/tasks/1311-the-rest-of-intl.md");
        }
    }
}

JsValue construct_plural_rules(Args args, JsObject* fallback) {
    if (JsValue::current_requires_new()) {
        js_throw_type_error("Constructor Intl.PluralRules requires 'new'");
    }
    JsObject* prototype = fallback;
    if (const JsValue* target = JsValue::current_new_target()) {
        if (target->is_object_like()) {
            const JsValue candidate = target->get_property("prototype");
            if (candidate.is_object_like()) {
                prototype = candidate.object_val.get();
            } else if (JsIntrinsics* realm = target->function_realm()) {
                if (realm->intl_pluralrules_proto) prototype = realm->intl_pluralrules_proto;
            }
        }
    }

    const bool asked = !args.empty() && !args[0].is_undefined();
    const std::vector<std::string> requested = canonical_locales(asked ? args[0] : JsValue::make_undefined());
    PluralRulesState state;
    apply_plural_options(args.size() > 1 ? args[1] : JsValue::make_undefined(), state);
    const std::string resolved = resolve_locale(requested);
    // ICU answers the language for a locale a page named (`en` for `en-US`),
    // and keeps the whole tag for the default locale a page did not. Phase
    // 1677: the fallback is `en-US` too, so the question is whether *any*
    // requested tag named a language the engine carries, not whether the
    // answer is `en-US` -- `new Intl.PluralRules('zz')` is `en-US` and
    // `new Intl.PluralRules('en-us')` is `en`.
    bool named_a_language = false;
    for (const std::string& tag : requested) {
        const std::string language = base_tag(tag).substr(0, base_tag(tag).find('-'));
        if (language == "en" || language == "fr" || language == "de") {
            named_a_language = true;
            break;
        }
    }
    state.locale = asked && named_a_language ? resolved.substr(0, resolved.find('-')) : resolved;

    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = prototype ? prototype : JsIntrinsics::get().object_proto;
    cell->exotic = std::make_shared<PluralRulesState>(state);
    return JsValue::make_object(cell);
}

// ---------------------------------------------------------------------------
// Collator
// ---------------------------------------------------------------------------
//
// ECMA-402 §10 over the UCA 17.0 root collation Phase 60 gave
// `String.prototype.localeCompare`: `usage`, `sensitivity`, `caseFirst`,
// `numeric` and `ignorePunctuation`, with a requested tag's `-u-kf-`, `-u-kn-`
// and `-u-ks-` keywords read into the same five, `compare` as the getter that
// answers a function, `resolvedOptions` and `supportedLocalesOf`. The
// fourteen locales' answers below were read out of Node v22.22.3; a `-u-co-`
// keyword that is not `default` is refused by name, because the engine carries
// the root collation and no tailoring, and Node would answer a `collation` it
// never applies.

struct CollatorState : JsExotic {
    std::string locale{"en-US"};
    bool search{false};
    unicode::CollationSensitivity sensitivity{unicode::CollationSensitivity::Variant};
    bool ignore_punctuation{false};
    bool numeric{false};
    uint8_t case_first{0};  // 0 = false, 1 = upper, 2 = lower
};

/// The `-u-` keywords this engine reads, as `key`/`value` pairs in written order.
std::vector<std::pair<std::string, std::string>> collator_keywords(const std::string& tag) {
    std::vector<std::pair<std::string, std::string>> out;
    const std::size_t ext = tag.find("-u-");
    if (ext == std::string::npos) return out;
    const std::vector<std::string> parts = split_tag(tag.substr(ext + 3));
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (parts[i].size() != 2) continue;  // a key is exactly two subtags long
        std::string value;
        if (i + 1 < parts.size() && parts[i + 1].size() != 2) value = parts[++i];
        out.emplace_back(parts[i - (value.empty() ? 0 : 1)], value);
    }
    return out;
}

/// What the resolved locale keeps of a requested tag's `-u-` extension: `kf`,
/// `kn` and `co`, and not `ks`, which the options already answer (Node v22.22.3
/// keeps `en-u-kf-upper` and `en-u-kn`, and drops `-u-ks-level1`).
std::string collator_kept_extension(const std::string& tag) {
    std::string out;
    for (const auto& keyword : collator_keywords(tag)) {
        if (keyword.first != "kf" && keyword.first != "kn" && keyword.first != "co") continue;
        if (!out.empty()) out.push_back('-');
        out += keyword.first;
        if (!keyword.second.empty()) {
            out.push_back('-');
            out += keyword.second;
        }
    }
    return out;
}

/// The keywords of the first tag the engine has a pattern for, read into the
/// state; an option the caller writes afterwards wins, as the standard's
/// `CoerceOptionsToObject` order says it does.
void apply_collator_keywords(const std::vector<std::string>& requested, CollatorState& state) {
    for (const std::string& tag : requested) {
        const std::string language = strip_locale_extensions(tag).substr(0, tag.find('-'));
        if (language != "en" && language != "fr" && language != "de") continue;
        for (const auto& keyword : collator_keywords(tag)) {
            if (keyword.first == "kf") {
                if (keyword.second == "upper") state.case_first = 1;
                else if (keyword.second == "lower") state.case_first = 2;
                else if (keyword.second == "false") state.case_first = 0;
            } else if (keyword.first == "kn") {
                state.numeric = keyword.second != "false";
            } else if (keyword.first == "co") {
                if (keyword.second != "default") {
                    js_throw_range_error("Unicode collation " + keyword.second +
                                         " is not supported: this engine carries the root collation");
                }
            }
        }
        return;
    }
}

std::string collator_locale_for(const std::vector<std::string>& requested) {
    for (const std::string& tag : requested) {
        const std::string base = strip_locale_extensions(tag);
        const std::string language = base.substr(0, base.find('-'));
        if (language != "en" && language != "fr" && language != "de") continue;
        // Node v22.22.3 answers `en-US` for that tag and the bare language for
        // the other three, and drops a region it does not carry.
        // Node keeps the two tags its collation carries whole and answers the
        // bare language for the rest: `en-US` and `fr-CA` are those two
        // (phase 1677 measured `fr-CA`, which used to come back as `fr`).
        std::string resolved = (base == "en-US" || base == "fr-CA") ? base : language;
        const std::string kept = collator_kept_extension(tag);
        if (!kept.empty()) resolved += "-u-" + kept;
        return resolved;
    }
    return "en-US";
}

void apply_collator_options(const JsValue& options_arg, CollatorState& state) {
    if (options_arg.is_undefined()) return;
    // `null` is the one argument Node v22.22.3 refuses outright; every other
    // primitive is wrapped, and an object made of a number has no options on it.
    if (options_arg.type == JsType::Null) js_throw_type_error("Intl.Collator called on null or undefined");
    const JsValue options = options_arg.is_object_like() ? options_arg : js_to_object(options_arg);
    read_list_matcher_option(options, "Intl.Collator", false);

    const JsValue usage_val = options.get_property("usage");
    if (!usage_val.is_undefined()) {
        const std::string text = js_to_string(usage_val);
        if (text == "sort") {
            state.search = false;
        } else if (text == "search") {
            state.search = true;
        } else {
            js_throw_range_error("Value " + text + " out of range for Intl.Collator options property usage");
        }
    }

    const JsValue collation_val = options.get_property("collation");
    if (!collation_val.is_undefined()) {
        const std::string text = js_to_string(collation_val);
        if (text != "default") {
            js_throw_range_error("Value " + text + " out of range for Intl.Collator options property collation");
        }
    }

    const JsValue numeric_val = options.get_property("numeric");
    if (!numeric_val.is_undefined()) state.numeric = numeric_val.is_truthy();

    const JsValue case_first_val = options.get_property("caseFirst");
    if (!case_first_val.is_undefined()) {
        const std::string text = js_to_string(case_first_val);
        if (text == "upper") state.case_first = 1;
        else if (text == "lower") state.case_first = 2;
        else if (text == "false") state.case_first = 0;
        else js_throw_range_error("Value " + text + " out of range for Intl.Collator options property caseFirst");
    }

    const JsValue sensitivity_val = options.get_property("sensitivity");
    if (!sensitivity_val.is_undefined()) {
        const std::string text = js_to_string(sensitivity_val);
        if (text == "base") state.sensitivity = unicode::CollationSensitivity::Base;
        else if (text == "accent") state.sensitivity = unicode::CollationSensitivity::Accent;
        else if (text == "case") state.sensitivity = unicode::CollationSensitivity::Case;
        else if (text == "variant") state.sensitivity = unicode::CollationSensitivity::Variant;
        else js_throw_range_error("Value " + text + " out of range for Intl.Collator options property sensitivity");
    }

    const JsValue ignore_val = options.get_property("ignorePunctuation");
    if (!ignore_val.is_undefined()) state.ignore_punctuation = ignore_val.is_truthy();
}

/// `Intl.Collator` may be called without `new`, and answers a collator then.
JsValue construct_collator(Args args, JsObject* fallback) {
    JsObject* prototype = fallback;
    if (const JsValue* derived = JsValue::current_derived_this()) {
        if (derived->is_object_like() && derived->object_val->prototype) {
            prototype = derived->object_val->prototype;
        }
    } else if (const JsValue* target = JsValue::current_new_target()) {
        if (JsIntrinsics* realm = target->function_realm()) {
            if (realm->intl_collator_proto) prototype = realm->intl_collator_proto;
        }
    }

    const JsValue locales_arg = args.empty() ? JsValue::make_undefined() : args[0];
    const JsValue options_arg = args.size() > 1 ? args[1] : JsValue::make_undefined();
    const std::vector<std::string> requested = canonical_locales(locales_arg);

    CollatorState state;
    apply_collator_keywords(requested, state);
    apply_collator_options(options_arg, state);
    state.locale = collator_locale_for(requested);

    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = prototype ? prototype : JsIntrinsics::get().object_proto;
    cell->exotic = std::make_shared<CollatorState>(state);
    return JsValue::make_object(cell);
}

CollatorState* collator_of(const char* what) {
    CollatorState* state = exotic_of<CollatorState>(JsValue::current_this());
    if (!state) {
        js_throw_type_error(std::string("Method Intl.Collator.prototype.") + what +
                            " called on incompatible receiver");
    }
    return state;
}

int compare_or_throw(const CollatorState& state, const JsValue& left, const JsValue& right) {
    // Both ends are read before either is compared: a `Symbol` at the second
    // argument is a `TypeError` even where the first already decides.
    const JsString a = js_to_js_string(left);
    const JsString b = js_to_js_string(right);
    if (a == b) return 0;
    unicode::CollationOptions opts;
    opts.sensitivity = state.sensitivity;
    opts.numeric = state.numeric;
    opts.case_first = state.case_first;
    opts.ignore_punctuation = state.ignore_punctuation;
    std::u16string ua = Utf16View(a).copy();
    std::u16string ub = Utf16View(b).copy();
    return unicode::locale_compare_utf16(ua.data(), ua.size(), ub.data(), ub.size(), opts);
}


// ---- Intl.Segmenter ----------------------------------------------------
// All three granularities: `grapheme` (the same UAX #29 walk that moves the
// caret, so segmentation and caret movement cannot disagree), `word`
// (`word_bounds`) and `sentence` (`sentence_bounds`, whose rules are checked
// against Unicode's own SentenceBreakTest.txt by `make sentence-conformance`).

struct SegmenterState : JsExotic {
    std::string locale{"en-US"};
    std::string granularity{"grapheme"};
};

// One call to segment(): the UTF-16 text and the boundaries of its grapheme
// clusters, 0 first and the text length last.
struct SegmentsState : JsExotic {
    JsString input;
    std::u16string text;
    std::vector<std::size_t> bounds;
    bool word{false};  // `granularity: "word"`: the data object carries `isWordLike`
};

std::string read_segmenter_granularity(const JsValue& options) {
    if (options.is_undefined()) return "grapheme";
    if (!options.is_object_like()) {
        js_throw_type_error("Intl.Segmenter options must be an object");
    }
    const JsValue granularity = options.get_property("granularity");
    if (granularity.is_undefined()) return "grapheme";
    const std::string text = js_to_string(granularity);
    if (text == "grapheme" || text == "word" || text == "sentence") return text;
    js_throw_range_error("Value " + text + " out of range for Intl.Segmenter options property granularity");
}

JsValue construct_segmenter(Args args, JsObject* fallback) {
    if (JsValue::current_requires_new()) {
        js_throw_type_error("Constructor Intl.Segmenter requires 'new'");
    }
    JsObject* prototype = fallback;
    if (const JsValue* derived = JsValue::current_derived_this()) {
        if (derived->is_object_like() && derived->object_val->prototype) {
            prototype = derived->object_val->prototype;
        }
    }

    JsValue proto_root = JsValue::make_object(prototype);
    JsValue locales_arg = args.empty() ? JsValue::make_undefined() : args[0];
    JsValue options_arg = args.size() > 1 ? args[1] : JsValue::make_undefined();
    ListWalkRoots roots({&proto_root, &locales_arg, &options_arg});

    SegmenterState state;
    const std::vector<std::string> requested = canonical_locales(locales_arg);
    if (options_arg.is_object_like()) {
        read_locale_matcher_option(options_arg, "Segmenter");
    }
    state.granularity = read_segmenter_granularity(options_arg);
    state.locale = resolve_locale(requested);

    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = proto_root.object_val ? proto_root.object_val.get() : JsIntrinsics::get().object_proto;
    cell->exotic = std::make_shared<SegmenterState>(state);
    return JsValue::make_object(cell);
}

SegmenterState* segmenter_of(const char* what) {
    SegmenterState* state = exotic_of<SegmenterState>(JsValue::current_this());
    if (!state) {
        js_throw_type_error(std::string("Method Intl.Segmenter.prototype.") + what +
                            " called on incompatible receiver");
    }
    return state;
}

// `isWordLike`'s question: is the code point Alphabetic, or a decimal digit?
// Node answers ICU's question, which is Alphabetic (`漢`, `ひ`, `ก`, `α`) or a
// decimal digit (`5`, `٣`) -- not `²` or `½`, which are Neither in
// General_Category, and not `_`, which is only an ExtendNumLet.
bool is_word_like_code_point(uint32_t cp) {
    const auto in = [cp](const char* name) {
        const auto prop = regexp_unicode::lookup_unicode_property("", name, false);
        for (std::size_t i = 0; i < prop.ranges.count; ++i) {
            if (cp < prop.ranges.data[i].lo) return false;
            if (cp <= prop.ranges.data[i].hi) return true;
        }
        return false;
    };
    return in("Alphabetic") || in("Nd");
}

// The segment data object for cluster `k`: { segment, index, input }.
JsValue make_segment_data(const SegmentsState& st, std::size_t k) {
    const std::size_t begin = st.bounds[k];
    const std::size_t end = st.bounds[k + 1];
    JsValue element = JsValue::make_object();
    ListWalkRoots roots({&element});
    element.define_property("segment",
                            JsValue::make_string(JsString::from_utf16(std::u16string_view(st.text).substr(begin, end - begin))),
                            PropertyMap::Default);
    element.define_property("index", JsValue::make_number(static_cast<double>(begin)), PropertyMap::Default);
    element.define_property("input", JsValue::make_string(st.input), PropertyMap::Default);
    if (st.word) {
        // ECMA-402 §19.1.2: `isWordLike` is on the data object for `word`
        // granularity and nowhere else. Node's answer is ICU's: a segment is
        // word-like when it holds a character that is Alphabetic or a digit --
        // `_` alone is not, `3.14` is, and a Han character is, which is why
        // this asks the property tables rather than the word classes.
        bool word_like = false;
        for (std::size_t i = begin; i < end;) {
            const char16_t c = st.text[i];
            uint32_t cp = c;
            std::size_t width = 1;
            if (c >= 0xD800 && c <= 0xDBFF && i + 1 < end && st.text[i + 1] >= 0xDC00 &&
                st.text[i + 1] <= 0xDFFF) {
                cp = 0x10000u + ((static_cast<uint32_t>(c) - 0xD800u) << 10) + (st.text[i + 1] - 0xDC00);
                width = 2;
            }
            if (is_word_like_code_point(cp)) {
                word_like = true;
                break;
            }
            i += width;
        }
        element.define_property("isWordLike", JsValue::make_boolean(word_like), PropertyMap::Default);
    }
    return element;
}
// ---------------------------------------------------------------------------
// DisplayNames
// ---------------------------------------------------------------------------
//
// ECMA-402 §12 over the four locales: `type` `language`, `region`, `script`,
// `currency`, `calendar` and `dateTimeField`, the three styles, `fallback`
// `code`/`none` and `languageDisplay` `dialect`/`standard`. The names are a
// table, not an algorithm: 544 rows read out of Node v22.22.3, one per
// (type, style, locale, code), and a code the table does not hold is answered
// as itself, which is what ICU's `fallback: "code"` does and what its `"none"`
// reverses. `narrow` is not a fourth set of names: Node gives the long form for
// `language`, `script`, `currency` and `calendar`, the short one for `region`,
// and has its own for `dateTimeField`, and the table follows.

struct DisplayNameRow {
    const char* type;
    const char* style;
    const char* locale;
    const char* code;
    const char* name;
};

constexpr DisplayNameRow kDisplayNames[] = {
    {"language", "long", "en-US", "en", "English"},
    {"language", "long", "en-US", "en-GB", "British English"},
    {"language", "long", "en-US", "en-US", "American English"},
    {"language", "long", "en-US", "fr", "French"},
    {"language", "long", "en-US", "fr-CA", "Canadian French"},
    {"language", "long", "en-US", "de", "German"},
    {"language", "long", "en-US", "de-AT", "Austrian German"},
    {"language", "long", "en-US", "es", "Spanish"},
    {"language", "long", "en-US", "ja", "Japanese"},
    {"language", "long", "en-US", "zh", "Chinese"},
    {"language", "long", "en-US", "ar", "Arabic"},
    {"language", "long", "en-US", "und", "root"},
    {"region", "long", "en-US", "US", "United States"},
    {"region", "long", "en-US", "GB", "United Kingdom"},
    {"region", "long", "en-US", "FR", "France"},
    {"region", "long", "en-US", "DE", "Germany"},
    {"region", "long", "en-US", "GH", "Ghana"},
    {"region", "long", "en-US", "NG", "Nigeria"},
    {"region", "long", "en-US", "JP", "Japan"},
    {"region", "long", "en-US", "CN", "China"},
    {"region", "long", "en-US", "IT", "Italy"},
    {"region", "long", "en-US", "ES", "Spain"},
    {"region", "long", "en-US", "AC", "Ascension Island"},
    {"region", "long", "en-US", "ZZ", "Unknown Region"},
    {"region", "long", "en-US", "001", "world"},
    {"region", "long", "en-US", "EU", "European Union"},
    {"region", "long", "en-US", "UN", "United Nations"},
    {"script", "long", "en-US", "Latn", "Latin"},
    {"script", "long", "en-US", "Cyrl", "Cyrillic"},
    {"script", "long", "en-US", "Arab", "Arabic"},
    {"script", "long", "en-US", "Hans", "Simplified"},
    {"script", "long", "en-US", "Hant", "Traditional"},
    {"script", "long", "en-US", "Grek", "Greek"},
    {"script", "long", "en-US", "Hebr", "Hebrew"},
    {"script", "long", "en-US", "Zzzz", "Unknown Script"},
    {"currency", "long", "en-US", "USD", "US Dollar"},
    {"currency", "long", "en-US", "EUR", "Euro"},
    {"currency", "long", "en-US", "GBP", "British Pound"},
    {"currency", "long", "en-US", "JPY", "Japanese Yen"},
    {"currency", "long", "en-US", "GHS", "Ghanaian Cedi"},
    {"currency", "long", "en-US", "NGN", "Nigerian Naira"},
    {"currency", "long", "en-US", "CHF", "Swiss Franc"},
    {"currency", "long", "en-US", "CAD", "Canadian Dollar"},
    {"currency", "long", "en-US", "XXX", "Unknown Currency"},
    {"currency", "long", "en-US", "XAU", "Gold"},
    {"dateTimeField", "long", "en-US", "year", "year"},
    {"dateTimeField", "long", "en-US", "month", "month"},
    {"dateTimeField", "long", "en-US", "day", "day"},
    {"dateTimeField", "long", "en-US", "hour", "hour"},
    {"dateTimeField", "long", "en-US", "minute", "minute"},
    {"dateTimeField", "long", "en-US", "second", "second"},
    {"dateTimeField", "long", "en-US", "weekday", "day of the week"},
    {"dateTimeField", "long", "en-US", "era", "era"},
    {"dateTimeField", "long", "en-US", "quarter", "quarter"},
    {"dateTimeField", "long", "en-US", "dayPeriod", "AM/PM"},
    {"dateTimeField", "long", "en-US", "timeZoneName", "time zone"},
    {"language", "short", "en-US", "en", "English"},
    {"language", "short", "en-US", "en-GB", "UK English"},
    {"language", "short", "en-US", "en-US", "US English"},
    {"language", "short", "en-US", "fr", "French"},
    {"language", "short", "en-US", "fr-CA", "Canadian French"},
    {"language", "short", "en-US", "de", "German"},
    {"language", "short", "en-US", "de-AT", "Austrian German"},
    {"language", "short", "en-US", "es", "Spanish"},
    {"language", "short", "en-US", "ja", "Japanese"},
    {"language", "short", "en-US", "zh", "Chinese"},
    {"language", "short", "en-US", "ar", "Arabic"},
    {"language", "short", "en-US", "und", "root"},
    {"region", "short", "en-US", "US", "US"},
    {"region", "short", "en-US", "GB", "UK"},
    {"region", "short", "en-US", "FR", "France"},
    {"region", "short", "en-US", "DE", "Germany"},
    {"region", "short", "en-US", "GH", "Ghana"},
    {"region", "short", "en-US", "NG", "Nigeria"},
    {"region", "short", "en-US", "JP", "Japan"},
    {"region", "short", "en-US", "CN", "China"},
    {"region", "short", "en-US", "IT", "Italy"},
    {"region", "short", "en-US", "ES", "Spain"},
    {"region", "short", "en-US", "AC", "Ascension Island"},
    {"region", "short", "en-US", "ZZ", "Unknown Region"},
    {"region", "short", "en-US", "001", "world"},
    {"region", "short", "en-US", "EU", "European Union"},
    {"region", "short", "en-US", "UN", "UN"},
    {"script", "short", "en-US", "Latn", "Latin"},
    {"script", "short", "en-US", "Cyrl", "Cyrillic"},
    {"script", "short", "en-US", "Arab", "Arabic"},
    {"script", "short", "en-US", "Hans", "Simplified"},
    {"script", "short", "en-US", "Hant", "Traditional"},
    {"script", "short", "en-US", "Grek", "Greek"},
    {"script", "short", "en-US", "Hebr", "Hebrew"},
    {"script", "short", "en-US", "Zzzz", "Unknown Script"},
    {"currency", "short", "en-US", "USD", "US Dollar"},
    {"currency", "short", "en-US", "EUR", "Euro"},
    {"currency", "short", "en-US", "GBP", "British Pound"},
    {"currency", "short", "en-US", "JPY", "Japanese Yen"},
    {"currency", "short", "en-US", "GHS", "Ghanaian Cedi"},
    {"currency", "short", "en-US", "NGN", "Nigerian Naira"},
    {"currency", "short", "en-US", "CHF", "Swiss Franc"},
    {"currency", "short", "en-US", "CAD", "Canadian Dollar"},
    {"currency", "short", "en-US", "XXX", "Unknown Currency"},
    {"currency", "short", "en-US", "XAU", "Gold"},
    {"dateTimeField", "short", "en-US", "year", "yr."},
    {"dateTimeField", "short", "en-US", "month", "mo."},
    {"dateTimeField", "short", "en-US", "day", "day"},
    {"dateTimeField", "short", "en-US", "hour", "hr."},
    {"dateTimeField", "short", "en-US", "minute", "min."},
    {"dateTimeField", "short", "en-US", "second", "sec."},
    {"dateTimeField", "short", "en-US", "weekday", "day of wk."},
    {"dateTimeField", "short", "en-US", "era", "era"},
    {"dateTimeField", "short", "en-US", "quarter", "qtr."},
    {"dateTimeField", "short", "en-US", "dayPeriod", "AM/PM"},
    {"dateTimeField", "short", "en-US", "timeZoneName", "zone"},
    {"calendar", "long", "en-US", "gregory", "Gregorian Calendar"},
    {"calendar", "long", "en-US", "buddhist", "Buddhist Calendar"},
    {"calendar", "long", "en-US", "japanese", "Japanese Calendar"},
    {"calendar", "long", "en-US", "islamic", "Hijri Calendar"},
    {"calendar", "long", "en-US", "chinese", "Chinese Calendar"},
    {"language", "standard", "en-US", "en-GB", "English (United Kingdom)"},
    {"language", "standard", "en-US", "en-US", "English (United States)"},
    {"language", "standard", "en-US", "fr-CA", "French (Canada)"},
    {"language", "standard", "en-US", "de-AT", "German (Austria)"},
    {"language", "dialect", "en-US", "en-GB", "British English"},
    {"language", "dialect", "en-US", "en-US", "American English"},
    {"language", "dialect", "en-US", "fr-CA", "Canadian French"},
    {"language", "dialect", "en-US", "de-AT", "Austrian German"},
    {"language", "long", "en-GB", "en", "English"},
    {"language", "long", "en-GB", "en-GB", "British English"},
    {"language", "long", "en-GB", "en-US", "American English"},
    {"language", "long", "en-GB", "fr", "French"},
    {"language", "long", "en-GB", "fr-CA", "Canadian French"},
    {"language", "long", "en-GB", "de", "German"},
    {"language", "long", "en-GB", "de-AT", "Austrian German"},
    {"language", "long", "en-GB", "es", "Spanish"},
    {"language", "long", "en-GB", "ja", "Japanese"},
    {"language", "long", "en-GB", "zh", "Chinese"},
    {"language", "long", "en-GB", "ar", "Arabic"},
    {"language", "long", "en-GB", "und", "root"},
    {"region", "long", "en-GB", "US", "United States"},
    {"region", "long", "en-GB", "GB", "United Kingdom"},
    {"region", "long", "en-GB", "FR", "France"},
    {"region", "long", "en-GB", "DE", "Germany"},
    {"region", "long", "en-GB", "GH", "Ghana"},
    {"region", "long", "en-GB", "NG", "Nigeria"},
    {"region", "long", "en-GB", "JP", "Japan"},
    {"region", "long", "en-GB", "CN", "China"},
    {"region", "long", "en-GB", "IT", "Italy"},
    {"region", "long", "en-GB", "ES", "Spain"},
    {"region", "long", "en-GB", "AC", "Ascension Island"},
    {"region", "long", "en-GB", "ZZ", "Unknown Region"},
    {"region", "long", "en-GB", "001", "world"},
    {"region", "long", "en-GB", "EU", "European Union"},
    {"region", "long", "en-GB", "UN", "United Nations"},
    {"script", "long", "en-GB", "Latn", "Latin"},
    {"script", "long", "en-GB", "Cyrl", "Cyrillic"},
    {"script", "long", "en-GB", "Arab", "Arabic"},
    {"script", "long", "en-GB", "Hans", "Simplified"},
    {"script", "long", "en-GB", "Hant", "Traditional"},
    {"script", "long", "en-GB", "Grek", "Greek"},
    {"script", "long", "en-GB", "Hebr", "Hebrew"},
    {"script", "long", "en-GB", "Zzzz", "Unknown Script"},
    {"currency", "long", "en-GB", "USD", "US Dollar"},
    {"currency", "long", "en-GB", "EUR", "Euro"},
    {"currency", "long", "en-GB", "GBP", "British Pound"},
    {"currency", "long", "en-GB", "JPY", "Japanese Yen"},
    {"currency", "long", "en-GB", "GHS", "Ghanaian Cedi"},
    {"currency", "long", "en-GB", "NGN", "Nigerian Naira"},
    {"currency", "long", "en-GB", "CHF", "Swiss Franc"},
    {"currency", "long", "en-GB", "CAD", "Canadian Dollar"},
    {"currency", "long", "en-GB", "XXX", "Unknown Currency"},
    {"currency", "long", "en-GB", "XAU", "Gold"},
    {"dateTimeField", "long", "en-GB", "year", "year"},
    {"dateTimeField", "long", "en-GB", "month", "month"},
    {"dateTimeField", "long", "en-GB", "day", "day"},
    {"dateTimeField", "long", "en-GB", "hour", "hour"},
    {"dateTimeField", "long", "en-GB", "minute", "minute"},
    {"dateTimeField", "long", "en-GB", "second", "second"},
    {"dateTimeField", "long", "en-GB", "weekday", "day of the week"},
    {"dateTimeField", "long", "en-GB", "era", "era"},
    {"dateTimeField", "long", "en-GB", "quarter", "quarter"},
    {"dateTimeField", "long", "en-GB", "dayPeriod", "am/pm"},
    {"dateTimeField", "long", "en-GB", "timeZoneName", "time zone"},
    {"language", "short", "en-GB", "en", "English"},
    {"language", "short", "en-GB", "en-GB", "UK English"},
    {"language", "short", "en-GB", "en-US", "US English"},
    {"language", "short", "en-GB", "fr", "French"},
    {"language", "short", "en-GB", "fr-CA", "Canadian French"},
    {"language", "short", "en-GB", "de", "German"},
    {"language", "short", "en-GB", "de-AT", "Austrian German"},
    {"language", "short", "en-GB", "es", "Spanish"},
    {"language", "short", "en-GB", "ja", "Japanese"},
    {"language", "short", "en-GB", "zh", "Chinese"},
    {"language", "short", "en-GB", "ar", "Arabic"},
    {"language", "short", "en-GB", "und", "root"},
    {"region", "short", "en-GB", "US", "US"},
    {"region", "short", "en-GB", "GB", "UK"},
    {"region", "short", "en-GB", "FR", "France"},
    {"region", "short", "en-GB", "DE", "Germany"},
    {"region", "short", "en-GB", "GH", "Ghana"},
    {"region", "short", "en-GB", "NG", "Nigeria"},
    {"region", "short", "en-GB", "JP", "Japan"},
    {"region", "short", "en-GB", "CN", "China"},
    {"region", "short", "en-GB", "IT", "Italy"},
    {"region", "short", "en-GB", "ES", "Spain"},
    {"region", "short", "en-GB", "AC", "Ascension Island"},
    {"region", "short", "en-GB", "ZZ", "Unknown Region"},
    {"region", "short", "en-GB", "001", "world"},
    {"region", "short", "en-GB", "EU", "European Union"},
    {"region", "short", "en-GB", "UN", "UN"},
    {"script", "short", "en-GB", "Latn", "Latin"},
    {"script", "short", "en-GB", "Cyrl", "Cyrillic"},
    {"script", "short", "en-GB", "Arab", "Arabic"},
    {"script", "short", "en-GB", "Hans", "Simplified"},
    {"script", "short", "en-GB", "Hant", "Traditional"},
    {"script", "short", "en-GB", "Grek", "Greek"},
    {"script", "short", "en-GB", "Hebr", "Hebrew"},
    {"script", "short", "en-GB", "Zzzz", "Unknown Script"},
    {"currency", "short", "en-GB", "USD", "US Dollar"},
    {"currency", "short", "en-GB", "EUR", "Euro"},
    {"currency", "short", "en-GB", "GBP", "British Pound"},
    {"currency", "short", "en-GB", "JPY", "Japanese Yen"},
    {"currency", "short", "en-GB", "GHS", "Ghanaian Cedi"},
    {"currency", "short", "en-GB", "NGN", "Nigerian Naira"},
    {"currency", "short", "en-GB", "CHF", "Swiss Franc"},
    {"currency", "short", "en-GB", "CAD", "Canadian Dollar"},
    {"currency", "short", "en-GB", "XXX", "Unknown Currency"},
    {"currency", "short", "en-GB", "XAU", "Gold"},
    {"dateTimeField", "short", "en-GB", "year", "yr"},
    {"dateTimeField", "short", "en-GB", "month", "mo"},
    {"dateTimeField", "short", "en-GB", "day", "day"},
    {"dateTimeField", "short", "en-GB", "hour", "hr"},
    {"dateTimeField", "short", "en-GB", "minute", "min"},
    {"dateTimeField", "short", "en-GB", "second", "sec"},
    {"dateTimeField", "short", "en-GB", "weekday", "day of wk"},
    {"dateTimeField", "short", "en-GB", "era", "era"},
    {"dateTimeField", "short", "en-GB", "quarter", "qtr"},
    {"dateTimeField", "short", "en-GB", "dayPeriod", "am/pm"},
    {"dateTimeField", "short", "en-GB", "timeZoneName", "zone"},
    {"calendar", "long", "en-GB", "gregory", "Gregorian Calendar"},
    {"calendar", "long", "en-GB", "buddhist", "Buddhist Calendar"},
    {"calendar", "long", "en-GB", "japanese", "Japanese Calendar"},
    {"calendar", "long", "en-GB", "islamic", "Hijri Calendar"},
    {"calendar", "long", "en-GB", "chinese", "Chinese Calendar"},
    {"language", "standard", "en-GB", "en-GB", "English (United Kingdom)"},
    {"language", "standard", "en-GB", "en-US", "English (United States)"},
    {"language", "standard", "en-GB", "fr-CA", "French (Canada)"},
    {"language", "standard", "en-GB", "de-AT", "German (Austria)"},
    {"language", "dialect", "en-GB", "en-GB", "British English"},
    {"language", "dialect", "en-GB", "en-US", "American English"},
    {"language", "dialect", "en-GB", "fr-CA", "Canadian French"},
    {"language", "dialect", "en-GB", "de-AT", "Austrian German"},
    {"language", "long", "fr-FR", "en", "anglais"},
    {"language", "long", "fr-FR", "en-GB", "anglais britannique"},
    {"language", "long", "fr-FR", "en-US", "anglais américain"},
    {"language", "long", "fr-FR", "fr", "français"},
    {"language", "long", "fr-FR", "fr-CA", "français canadien"},
    {"language", "long", "fr-FR", "de", "allemand"},
    {"language", "long", "fr-FR", "de-AT", "allemand autrichien"},
    {"language", "long", "fr-FR", "es", "espagnol"},
    {"language", "long", "fr-FR", "ja", "japonais"},
    {"language", "long", "fr-FR", "zh", "chinois"},
    {"language", "long", "fr-FR", "ar", "arabe"},
    {"language", "long", "fr-FR", "und", "root"},
    {"region", "long", "fr-FR", "US", "États-Unis"},
    {"region", "long", "fr-FR", "GB", "Royaume-Uni"},
    {"region", "long", "fr-FR", "FR", "France"},
    {"region", "long", "fr-FR", "DE", "Allemagne"},
    {"region", "long", "fr-FR", "GH", "Ghana"},
    {"region", "long", "fr-FR", "NG", "Nigeria"},
    {"region", "long", "fr-FR", "JP", "Japon"},
    {"region", "long", "fr-FR", "CN", "Chine"},
    {"region", "long", "fr-FR", "IT", "Italie"},
    {"region", "long", "fr-FR", "ES", "Espagne"},
    {"region", "long", "fr-FR", "AC", "Île de l’Ascension"},
    {"region", "long", "fr-FR", "ZZ", "région inconnue"},
    {"region", "long", "fr-FR", "001", "Monde"},
    {"region", "long", "fr-FR", "EU", "Union européenne"},
    {"region", "long", "fr-FR", "UN", "Nations Unies"},
    {"script", "long", "fr-FR", "Latn", "latin"},
    {"script", "long", "fr-FR", "Cyrl", "cyrillique"},
    {"script", "long", "fr-FR", "Arab", "arabe"},
    {"script", "long", "fr-FR", "Hans", "simplifié"},
    {"script", "long", "fr-FR", "Hant", "traditionnel"},
    {"script", "long", "fr-FR", "Grek", "grec"},
    {"script", "long", "fr-FR", "Hebr", "hébreu"},
    {"script", "long", "fr-FR", "Zzzz", "écriture inconnue"},
    {"currency", "long", "fr-FR", "USD", "dollar des États-Unis"},
    {"currency", "long", "fr-FR", "EUR", "euro"},
    {"currency", "long", "fr-FR", "GBP", "livre sterling"},
    {"currency", "long", "fr-FR", "JPY", "yen japonais"},
    {"currency", "long", "fr-FR", "GHS", "cédi ghanéen"},
    {"currency", "long", "fr-FR", "NGN", "naira nigérian"},
    {"currency", "long", "fr-FR", "CHF", "franc suisse"},
    {"currency", "long", "fr-FR", "CAD", "dollar canadien"},
    {"currency", "long", "fr-FR", "XXX", "devise inconnue ou non valide"},
    {"currency", "long", "fr-FR", "XAU", "or"},
    {"dateTimeField", "long", "fr-FR", "year", "année"},
    {"dateTimeField", "long", "fr-FR", "month", "mois"},
    {"dateTimeField", "long", "fr-FR", "day", "jour"},
    {"dateTimeField", "long", "fr-FR", "hour", "heure"},
    {"dateTimeField", "long", "fr-FR", "minute", "minute"},
    {"dateTimeField", "long", "fr-FR", "second", "seconde"},
    {"dateTimeField", "long", "fr-FR", "weekday", "jour de la semaine"},
    {"dateTimeField", "long", "fr-FR", "era", "ère"},
    {"dateTimeField", "long", "fr-FR", "quarter", "trimestre"},
    {"dateTimeField", "long", "fr-FR", "dayPeriod", "cadran"},
    {"dateTimeField", "long", "fr-FR", "timeZoneName", "fuseau horaire"},
    {"language", "short", "fr-FR", "en", "anglais"},
    {"language", "short", "fr-FR", "en-GB", "anglais britannique"},
    {"language", "short", "fr-FR", "en-US", "anglais américain"},
    {"language", "short", "fr-FR", "fr", "français"},
    {"language", "short", "fr-FR", "fr-CA", "français canadien"},
    {"language", "short", "fr-FR", "de", "allemand"},
    {"language", "short", "fr-FR", "de-AT", "allemand autrichien"},
    {"language", "short", "fr-FR", "es", "espagnol"},
    {"language", "short", "fr-FR", "ja", "japonais"},
    {"language", "short", "fr-FR", "zh", "chinois"},
    {"language", "short", "fr-FR", "ar", "arabe"},
    {"language", "short", "fr-FR", "und", "root"},
    {"region", "short", "fr-FR", "US", "É.-U."},
    {"region", "short", "fr-FR", "GB", "R.-U."},
    {"region", "short", "fr-FR", "FR", "France"},
    {"region", "short", "fr-FR", "DE", "Allemagne"},
    {"region", "short", "fr-FR", "GH", "Ghana"},
    {"region", "short", "fr-FR", "NG", "Nigeria"},
    {"region", "short", "fr-FR", "JP", "Japon"},
    {"region", "short", "fr-FR", "CN", "Chine"},
    {"region", "short", "fr-FR", "IT", "Italie"},
    {"region", "short", "fr-FR", "ES", "Espagne"},
    {"region", "short", "fr-FR", "AC", "Île de l’Ascension"},
    {"region", "short", "fr-FR", "ZZ", "région inconnue"},
    {"region", "short", "fr-FR", "001", "Monde"},
    {"region", "short", "fr-FR", "EU", "Union européenne"},
    {"region", "short", "fr-FR", "UN", "ONU"},
    {"script", "short", "fr-FR", "Latn", "latin"},
    {"script", "short", "fr-FR", "Cyrl", "cyrillique"},
    {"script", "short", "fr-FR", "Arab", "arabe"},
    {"script", "short", "fr-FR", "Hans", "simplifié"},
    {"script", "short", "fr-FR", "Hant", "traditionnel"},
    {"script", "short", "fr-FR", "Grek", "grec"},
    {"script", "short", "fr-FR", "Hebr", "hébreu"},
    {"script", "short", "fr-FR", "Zzzz", "écriture inconnue"},
    {"currency", "short", "fr-FR", "USD", "dollar des États-Unis"},
    {"currency", "short", "fr-FR", "EUR", "euro"},
    {"currency", "short", "fr-FR", "GBP", "livre sterling"},
    {"currency", "short", "fr-FR", "JPY", "yen japonais"},
    {"currency", "short", "fr-FR", "GHS", "cédi ghanéen"},
    {"currency", "short", "fr-FR", "NGN", "naira nigérian"},
    {"currency", "short", "fr-FR", "CHF", "franc suisse"},
    {"currency", "short", "fr-FR", "CAD", "dollar canadien"},
    {"currency", "short", "fr-FR", "XXX", "devise inconnue ou non valide"},
    {"currency", "short", "fr-FR", "XAU", "or"},
    {"dateTimeField", "short", "fr-FR", "year", "an"},
    {"dateTimeField", "short", "fr-FR", "month", "m."},
    {"dateTimeField", "short", "fr-FR", "day", "j"},
    {"dateTimeField", "short", "fr-FR", "hour", "h"},
    {"dateTimeField", "short", "fr-FR", "minute", "min"},
    {"dateTimeField", "short", "fr-FR", "second", "s"},
    {"dateTimeField", "short", "fr-FR", "weekday", "j (sem.)"},
    {"dateTimeField", "short", "fr-FR", "era", "ère"},
    {"dateTimeField", "short", "fr-FR", "quarter", "trim."},
    {"dateTimeField", "short", "fr-FR", "dayPeriod", "cadran"},
    {"dateTimeField", "short", "fr-FR", "timeZoneName", "fuseau horaire"},
    {"calendar", "long", "fr-FR", "gregory", "calendrier grégorien"},
    {"calendar", "long", "fr-FR", "buddhist", "calendrier bouddhiste"},
    {"calendar", "long", "fr-FR", "japanese", "calendrier japonais"},
    {"calendar", "long", "fr-FR", "islamic", "calendrier hégirien"},
    {"calendar", "long", "fr-FR", "chinese", "calendrier chinois"},
    {"language", "standard", "fr-FR", "en-GB", "anglais (Royaume-Uni)"},
    {"language", "standard", "fr-FR", "en-US", "anglais (États-Unis)"},
    {"language", "standard", "fr-FR", "fr-CA", "français (Canada)"},
    {"language", "standard", "fr-FR", "de-AT", "allemand (Autriche)"},
    {"language", "dialect", "fr-FR", "en-GB", "anglais britannique"},
    {"language", "dialect", "fr-FR", "en-US", "anglais américain"},
    {"language", "dialect", "fr-FR", "fr-CA", "français canadien"},
    {"language", "dialect", "fr-FR", "de-AT", "allemand autrichien"},
    {"language", "long", "de-DE", "en", "Englisch"},
    {"language", "long", "de-DE", "en-GB", "Englisch (Vereinigtes Königreich)"},
    {"language", "long", "de-DE", "en-US", "Englisch (Vereinigte Staaten)"},
    {"language", "long", "de-DE", "fr", "Französisch"},
    {"language", "long", "de-DE", "fr-CA", "Französisch (Kanada)"},
    {"language", "long", "de-DE", "de", "Deutsch"},
    {"language", "long", "de-DE", "de-AT", "Österreichisches Deutsch"},
    {"language", "long", "de-DE", "es", "Spanisch"},
    {"language", "long", "de-DE", "ja", "Japanisch"},
    {"language", "long", "de-DE", "zh", "Chinesisch"},
    {"language", "long", "de-DE", "ar", "Arabisch"},
    {"language", "long", "de-DE", "und", "root"},
    {"region", "long", "de-DE", "US", "Vereinigte Staaten"},
    {"region", "long", "de-DE", "GB", "Vereinigtes Königreich"},
    {"region", "long", "de-DE", "FR", "Frankreich"},
    {"region", "long", "de-DE", "DE", "Deutschland"},
    {"region", "long", "de-DE", "GH", "Ghana"},
    {"region", "long", "de-DE", "NG", "Nigeria"},
    {"region", "long", "de-DE", "JP", "Japan"},
    {"region", "long", "de-DE", "CN", "China"},
    {"region", "long", "de-DE", "IT", "Italien"},
    {"region", "long", "de-DE", "ES", "Spanien"},
    {"region", "long", "de-DE", "AC", "Ascension"},
    {"region", "long", "de-DE", "ZZ", "Unbekannte Region"},
    {"region", "long", "de-DE", "001", "Welt"},
    {"region", "long", "de-DE", "EU", "Europäische Union"},
    {"region", "long", "de-DE", "UN", "Vereinte Nationen"},
    {"script", "long", "de-DE", "Latn", "Lateinisch"},
    {"script", "long", "de-DE", "Cyrl", "Kyrillisch"},
    {"script", "long", "de-DE", "Arab", "Arabisch"},
    {"script", "long", "de-DE", "Hans", "Vereinfacht"},
    {"script", "long", "de-DE", "Hant", "Traditionell"},
    {"script", "long", "de-DE", "Grek", "Griechisch"},
    {"script", "long", "de-DE", "Hebr", "Hebräisch"},
    {"script", "long", "de-DE", "Zzzz", "Unbekannte Schrift"},
    {"currency", "long", "de-DE", "USD", "US-Dollar"},
    {"currency", "long", "de-DE", "EUR", "Euro"},
    {"currency", "long", "de-DE", "GBP", "Britisches Pfund"},
    {"currency", "long", "de-DE", "JPY", "Japanischer Yen"},
    {"currency", "long", "de-DE", "GHS", "Ghanaischer Cedi"},
    {"currency", "long", "de-DE", "NGN", "Nigerianischer Naira"},
    {"currency", "long", "de-DE", "CHF", "Schweizer Franken"},
    {"currency", "long", "de-DE", "CAD", "Kanadischer Dollar"},
    {"currency", "long", "de-DE", "XXX", "Unbekannte Währung"},
    {"currency", "long", "de-DE", "XAU", "Unze Gold"},
    {"dateTimeField", "long", "de-DE", "year", "Jahr"},
    {"dateTimeField", "long", "de-DE", "month", "Monat"},
    {"dateTimeField", "long", "de-DE", "day", "Tag"},
    {"dateTimeField", "long", "de-DE", "hour", "Stunde"},
    {"dateTimeField", "long", "de-DE", "minute", "Minute"},
    {"dateTimeField", "long", "de-DE", "second", "Sekunde"},
    {"dateTimeField", "long", "de-DE", "weekday", "Wochentag"},
    {"dateTimeField", "long", "de-DE", "era", "Epoche"},
    {"dateTimeField", "long", "de-DE", "quarter", "Quartal"},
    {"dateTimeField", "long", "de-DE", "dayPeriod", "Tageshälfte"},
    {"dateTimeField", "long", "de-DE", "timeZoneName", "Zeitzone"},
    {"language", "short", "de-DE", "en", "Englisch"},
    {"language", "short", "de-DE", "en-GB", "Englisch (GB)"},
    {"language", "short", "de-DE", "en-US", "Englisch (USA)"},
    {"language", "short", "de-DE", "fr", "Französisch"},
    {"language", "short", "de-DE", "fr-CA", "Französisch (Kanada)"},
    {"language", "short", "de-DE", "de", "Deutsch"},
    {"language", "short", "de-DE", "de-AT", "Österreichisches Deutsch"},
    {"language", "short", "de-DE", "es", "Spanisch"},
    {"language", "short", "de-DE", "ja", "Japanisch"},
    {"language", "short", "de-DE", "zh", "Chinesisch"},
    {"language", "short", "de-DE", "ar", "Arabisch"},
    {"language", "short", "de-DE", "und", "root"},
    {"region", "short", "de-DE", "US", "USA"},
    {"region", "short", "de-DE", "GB", "UK"},
    {"region", "short", "de-DE", "FR", "Frankreich"},
    {"region", "short", "de-DE", "DE", "Deutschland"},
    {"region", "short", "de-DE", "GH", "Ghana"},
    {"region", "short", "de-DE", "NG", "Nigeria"},
    {"region", "short", "de-DE", "JP", "Japan"},
    {"region", "short", "de-DE", "CN", "China"},
    {"region", "short", "de-DE", "IT", "Italien"},
    {"region", "short", "de-DE", "ES", "Spanien"},
    {"region", "short", "de-DE", "AC", "Ascension"},
    {"region", "short", "de-DE", "ZZ", "Unbekannte Region"},
    {"region", "short", "de-DE", "001", "Welt"},
    {"region", "short", "de-DE", "EU", "Europäische Union"},
    {"region", "short", "de-DE", "UN", "UN"},
    {"script", "short", "de-DE", "Latn", "Lateinisch"},
    {"script", "short", "de-DE", "Cyrl", "Kyrillisch"},
    {"script", "short", "de-DE", "Arab", "Arabisch"},
    {"script", "short", "de-DE", "Hans", "Vereinfacht"},
    {"script", "short", "de-DE", "Hant", "Traditionell"},
    {"script", "short", "de-DE", "Grek", "Griechisch"},
    {"script", "short", "de-DE", "Hebr", "Hebräisch"},
    {"script", "short", "de-DE", "Zzzz", "Unbekannte Schrift"},
    {"currency", "short", "de-DE", "USD", "US-Dollar"},
    {"currency", "short", "de-DE", "EUR", "Euro"},
    {"currency", "short", "de-DE", "GBP", "Britisches Pfund"},
    {"currency", "short", "de-DE", "JPY", "Japanischer Yen"},
    {"currency", "short", "de-DE", "GHS", "Ghanaischer Cedi"},
    {"currency", "short", "de-DE", "NGN", "Nigerianischer Naira"},
    {"currency", "short", "de-DE", "CHF", "Schweizer Franken"},
    {"currency", "short", "de-DE", "CAD", "Kanadischer Dollar"},
    {"currency", "short", "de-DE", "XXX", "Unbekannte Währung"},
    {"currency", "short", "de-DE", "XAU", "Unze Gold"},
    {"dateTimeField", "short", "de-DE", "year", "Jahr"},
    {"dateTimeField", "short", "de-DE", "month", "Mon."},
    {"dateTimeField", "short", "de-DE", "day", "Tag"},
    {"dateTimeField", "short", "de-DE", "hour", "Std."},
    {"dateTimeField", "short", "de-DE", "minute", "Min."},
    {"dateTimeField", "short", "de-DE", "second", "Sek."},
    {"dateTimeField", "short", "de-DE", "weekday", "Wochentag"},
    {"dateTimeField", "short", "de-DE", "era", "Ep."},
    {"dateTimeField", "short", "de-DE", "quarter", "Quart."},
    {"dateTimeField", "short", "de-DE", "dayPeriod", "Tageshälfte"},
    {"dateTimeField", "short", "de-DE", "timeZoneName", "Zeitzone"},
    {"calendar", "long", "de-DE", "gregory", "Gregorianischer Kalender"},
    {"calendar", "long", "de-DE", "buddhist", "Buddhistischer Kalender"},
    {"calendar", "long", "de-DE", "japanese", "Japanischer Kalender"},
    {"calendar", "long", "de-DE", "islamic", "Hidschra-Kalender"},
    {"calendar", "long", "de-DE", "chinese", "Chinesischer Kalender"},
    {"language", "standard", "de-DE", "en-GB", "Englisch (Vereinigtes Königreich)"},
    {"language", "standard", "de-DE", "en-US", "Englisch (Vereinigte Staaten)"},
    {"language", "standard", "de-DE", "fr-CA", "Französisch (Kanada)"},
    {"language", "standard", "de-DE", "de-AT", "Deutsch (Österreich)"},
    {"language", "dialect", "de-DE", "en-GB", "Englisch (Vereinigtes Königreich)"},
    {"language", "dialect", "de-DE", "en-US", "Englisch (Vereinigte Staaten)"},
    {"language", "dialect", "de-DE", "fr-CA", "Französisch (Kanada)"},
    {"language", "dialect", "de-DE", "de-AT", "Österreichisches Deutsch"},
    {"dateTimeField", "narrow", "en-US", "year", "yr"},
    {"dateTimeField", "narrow", "en-US", "month", "mo"},
    {"dateTimeField", "narrow", "en-US", "day", "day"},
    {"dateTimeField", "narrow", "en-US", "hour", "hr"},
    {"dateTimeField", "narrow", "en-US", "minute", "min"},
    {"dateTimeField", "narrow", "en-US", "second", "sec"},
    {"dateTimeField", "narrow", "en-US", "weekday", "day of wk."},
    {"dateTimeField", "narrow", "en-US", "era", "era"},
    {"dateTimeField", "narrow", "en-US", "quarter", "qtr"},
    {"dateTimeField", "narrow", "en-US", "dayPeriod", "AM/PM"},
    {"dateTimeField", "narrow", "en-US", "timeZoneName", "zone"},
    {"dateTimeField", "narrow", "en-GB", "year", "yr"},
    {"dateTimeField", "narrow", "en-GB", "month", "mo"},
    {"dateTimeField", "narrow", "en-GB", "day", "day"},
    {"dateTimeField", "narrow", "en-GB", "hour", "hr"},
    {"dateTimeField", "narrow", "en-GB", "minute", "min"},
    {"dateTimeField", "narrow", "en-GB", "second", "sec"},
    {"dateTimeField", "narrow", "en-GB", "weekday", "day of wk"},
    {"dateTimeField", "narrow", "en-GB", "era", "era"},
    {"dateTimeField", "narrow", "en-GB", "quarter", "qtr"},
    {"dateTimeField", "narrow", "en-GB", "dayPeriod", "am/pm"},
    {"dateTimeField", "narrow", "en-GB", "timeZoneName", "zone"},
    {"dateTimeField", "narrow", "fr-FR", "year", "a"},
    {"dateTimeField", "narrow", "fr-FR", "month", "m."},
    {"dateTimeField", "narrow", "fr-FR", "day", "j"},
    {"dateTimeField", "narrow", "fr-FR", "hour", "h"},
    {"dateTimeField", "narrow", "fr-FR", "minute", "min"},
    {"dateTimeField", "narrow", "fr-FR", "second", "s"},
    {"dateTimeField", "narrow", "fr-FR", "weekday", "j (sem.)"},
    {"dateTimeField", "narrow", "fr-FR", "era", "ère"},
    {"dateTimeField", "narrow", "fr-FR", "quarter", "trim."},
    {"dateTimeField", "narrow", "fr-FR", "dayPeriod", "cadran"},
    {"dateTimeField", "narrow", "fr-FR", "timeZoneName", "fuseau horaire"},
    {"dateTimeField", "narrow", "de-DE", "year", "J"},
    {"dateTimeField", "narrow", "de-DE", "month", "M"},
    {"dateTimeField", "narrow", "de-DE", "day", "Tag"},
    {"dateTimeField", "narrow", "de-DE", "hour", "Std."},
    {"dateTimeField", "narrow", "de-DE", "minute", "Min."},
    {"dateTimeField", "narrow", "de-DE", "second", "Sek."},
    {"dateTimeField", "narrow", "de-DE", "weekday", "Wochent."},
    {"dateTimeField", "narrow", "de-DE", "era", "E"},
    {"dateTimeField", "narrow", "de-DE", "quarter", "Q"},
    {"dateTimeField", "narrow", "de-DE", "dayPeriod", "Tagesh."},
    {"dateTimeField", "narrow", "de-DE", "timeZoneName", "Zeitz."},
};

struct DisplayNamesState : JsExotic {
    std::string locale{"en-US"};
    std::string type{"region"};
    std::string style{"long"};
    std::string fallback{"code"};
    std::string language_display{"dialect"};
};

bool display_alpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool display_digit(char c) { return c >= '0' && c <= '9'; }

bool display_all(const std::string& text, bool (*test)(char)) {
    if (text.empty()) return false;
    for (const char c : text) {
        if (!test(c)) return false;
    }
    return true;
}

std::string display_lower(const std::string& text) {
    std::string out = text;
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
    }
    return out;
}

std::string display_upper(const std::string& text) {
    std::string out = text;
    for (char& c : out) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
    }
    return out;
}

bool display_keyword(const char* const* keywords, std::size_t count, const std::string& code) {
    for (std::size_t i = 0; i < count; ++i) {
        if (code == keywords[i]) return true;
    }
    return false;
}

/// A language tag as §12.2.1 wants one: a language subtag, and at most one
/// region subtag after it.
bool display_language_code(const std::string& code) {
    const std::vector<std::string> parts = split_tag(code);
    if (parts.empty() || parts.size() > 2) return false;
    if (parts[0].size() < 2 || parts[0].size() > 3 || !display_all(parts[0], display_alpha)) return false;
    if (parts.size() == 1) return true;
    const std::string& region = parts[1];
    if (region.size() == 2 && display_all(region, display_alpha)) return true;
    return region.size() == 3 && display_all(region, display_digit);
}

const char* const kDisplayCalendars[] = {"gregory", "buddhist", "japanese", "islamic", "chinese"};
const char* const kDisplayFields[] = {"year", "month", "day", "hour", "minute", "second",
                                      "weekday", "era", "quarter", "dayPeriod", "timeZoneName"};

bool display_code_well_formed(const DisplayNamesState& state, const std::string& code) {
    if (state.type == "language") return display_language_code(code);
    if (state.type == "region") {
        return (code.size() == 2 && display_all(code, display_alpha)) ||
               (code.size() == 3 && display_all(code, display_digit));
    }
    if (state.type == "script") return code.size() == 4 && display_all(code, display_alpha);
    if (state.type == "currency") return code.size() == 3 && display_all(code, display_alpha);
    if (state.type == "calendar") return display_keyword(kDisplayCalendars, 5, code);
    return display_keyword(kDisplayFields, 11, code);
}

/// The code as the table spells it: ICU lowercases a language and uppercases a
/// currency, and reads a region, a script and a keyword as written.
std::string display_code_as_written(const DisplayNamesState& state, const std::string& code) {
    if (state.type == "language") {
        // A language subtag is lowercase and a region subtag uppercase, so
        // `EN-gb` reads as `en-GB` before the table is asked.
        const std::vector<std::string> parts = split_tag(code);
        if (parts.size() == 1) return display_lower(parts[0]);
        return display_lower(parts[0]) + "-" + display_upper(parts[1]);
    }
    if (state.type == "currency") return display_upper(code);
    return code;
}

/// `narrow` answers another style's names, per type, as Node's own does.
const char* display_style_key(const DisplayNamesState& state) {
    if (state.style != "narrow") return state.style.c_str();
    if (state.type == "region") return "short";
    if (state.type == "dateTimeField") return "narrow";
    return "long";
}

const char* display_name_for(const DisplayNamesState& state, const std::string& code) {
    const std::string style = display_style_key(state);
    const bool standard = state.type == "language" && state.language_display == "standard";
    for (const DisplayNameRow& row : kDisplayNames) {
        if (state.type != row.type) continue;
        if (standard != (std::string(row.style) == "standard")) continue;
        if (!standard && style != row.style) continue;
        if (state.locale != row.locale) continue;
        if (code == row.code) return row.name;
    }
    return nullptr;
}

void apply_display_options(const JsValue& options, DisplayNamesState& state) {
    if (options.is_undefined()) js_throw_type_error("invalid_argument");
    if (!options.is_object_like()) js_throw_type_error("invalid_argument");
    read_list_matcher_option(options, "Intl.DisplayNames", false);

    const JsValue type_val = options.get_property("type");
    if (type_val.is_undefined()) js_throw_type_error("invalid_argument");
    const std::string type = js_to_string(type_val);
    static const char* const types[] = {"language", "region", "script", "currency", "calendar",
                                        "dateTimeField"};
    if (!display_keyword(types, 6, type)) {
        js_throw_range_error("Value " + type + " out of range for Intl.DisplayNames options property type");
    }
    state.type = type;

    const JsValue style_val = options.get_property("style");
    if (!style_val.is_undefined()) {
        const std::string style = js_to_string(style_val);
        if (style != "long" && style != "short" && style != "narrow") {
            js_throw_range_error("Value " + style + " out of range for Intl.DisplayNames options property style");
        }
        state.style = style;
    }

    const JsValue fallback_val = options.get_property("fallback");
    if (!fallback_val.is_undefined()) {
        const std::string fallback = js_to_string(fallback_val);
        if (fallback != "code" && fallback != "none") {
            js_throw_range_error("Value " + fallback +
                                 " out of range for Intl.DisplayNames options property fallback");
        }
        state.fallback = fallback;
    }

    if (state.type == "language") {
        const JsValue display_val = options.get_property("languageDisplay");
        if (!display_val.is_undefined()) {
            const std::string display = js_to_string(display_val);
            if (display != "dialect" && display != "standard") {
                js_throw_range_error("Value " + display +
                                     " out of range for Intl.DisplayNames options property languageDisplay");
            }
            state.language_display = display;
        }
    }
}

JsValue construct_display_names(Args args, JsObject* fallback_proto) {
    if (JsValue::current_requires_new()) {
        js_throw_type_error("Constructor Intl.DisplayNames requires 'new'");
    }
    JsObject* prototype = fallback_proto;
    if (const JsValue* derived = JsValue::current_derived_this()) {
        if (derived->is_object_like() && derived->object_val->prototype) {
            prototype = derived->object_val->prototype;
        }
    } else if (const JsValue* target = JsValue::current_new_target()) {
        if (JsIntrinsics* realm = target->function_realm()) {
            if (realm->intl_displaynames_proto) prototype = realm->intl_displaynames_proto;
        }
    }

    const JsValue locales_arg = args.empty() ? JsValue::make_undefined() : args[0];
    const JsValue options_arg = args.size() > 1 ? args[1] : JsValue::make_undefined();
    const std::vector<std::string> requested = canonical_locales(locales_arg);

    DisplayNamesState state;
    apply_display_options(options_arg, state);
    state.locale = resolve_list_locale(requested);

    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = prototype ? prototype : JsIntrinsics::get().object_proto;
    cell->exotic = std::make_shared<DisplayNamesState>(state);
    return JsValue::make_object(cell);
}

DisplayNamesState* display_names_of(const char* what) {
    DisplayNamesState* state = exotic_of<DisplayNamesState>(JsValue::current_this());
    if (!state) {
        js_throw_type_error(std::string("Method Intl.DisplayNames.prototype.") + what +
                            " called on incompatible receiver");
    }
    return state;
}


// ---- Intl.RelativeTimeFormat -------------------------------------------
// English, German, French and Japanese exact tags; other locales are refused
// by name, not answered in English. `supportedLocalesOf` is not built: its
// answer depends on the locales that are, so it is absent rather than wrong.

enum class RtfStyle : int { Long = 0, Short = 1, Narrow = 2 };
enum class RtfNumeric : int { Always = 0, Auto = 1 };

constexpr const char* kRtfUnits[] = {"second", "minute", "hour", "day", "week", "month", "quarter", "year"};

struct RelativeTimeFormatState : JsExotic {
    std::string locale{"en-US"};
    RtfStyle style{RtfStyle::Long};
    RtfNumeric numeric{RtfNumeric::Always};
};

// One piece of an answer. `unit` is -1 for a literal.
struct RtfPart {
    const char* type;
    std::string value;
    int unit;
};

// The unit index of a name, singular or plural; -1 when it is neither.
int rtf_unit_index(const std::string& text) {
    for (int i = 0; i < 8; ++i) {
        const std::string name = kRtfUnits[i];
        if (text == name || text == name + "s") return i;
    }
    return -1;
}

// en-GB writes its abbreviations without periods, and its narrow style is its
// short style. Measured against Node v22.22.3.
bool rtf_british(const std::string& locale) { return locale == "en-GB"; }

// de and de-DE: German unit forms (Tag/Tagen, Quartal/Quartalen), the auto
// words with their grammatical endings (letzte Woche, letzten Monat), and the
// number's separators ("1.234,5"). Measured against Node v22.22.3.
bool rtf_german(const std::string& locale) { return locale == "de" || locale == "de-DE"; }

std::string rtf_unit_text_de(RtfStyle style, int unit, bool plural) {
    struct Forms { const char* one; const char* many; };
    static const Forms long_forms[] = {{"Sekunde", "Sekunden"}, {"Minute", "Minuten"}, {"Stunde", "Stunden"},
                                       {"Tag", "Tagen"}, {"Woche", "Wochen"}, {"Monat", "Monaten"},
                                       {"Quartal", "Quartalen"}, {"Jahr", "Jahren"}};
    static const Forms short_forms[] = {{"Sek.", "Sek."}, {"Min.", "Min."}, {"Std.", "Std."},
                                        {"Tag", "Tagen"}, {"Woche", "Wochen"}, {"Monat", "Monaten"},
                                        {"Quart.", "Quart."}, {"Jahr", "Jahren"}};
    static const Forms narrow_forms[] = {{"s", "s"}, {"m", "m"}, {"Std.", "Std."},
                                         {"Tag", "Tagen"}, {"Wo.", "Wo."}, {"Monat", "Monaten"},
                                         {"Q", "Q"}, {"Jahr", "Jahren"}};
    const Forms& f = style == RtfStyle::Long ? long_forms[unit]
                   : style == RtfStyle::Short ? short_forms[unit]
                   : narrow_forms[unit];
    return plural ? f.many : f.one;
}

// The auto word for German. `kind` is -2..2 for the rounded value, 3 for none.
std::string rtf_auto_word_de(int unit, int kind) {
    if (unit == 0) return kind == 0 ? "jetzt" : "";
    if (unit == 1) return kind == 0 ? "in dieser Minute" : "";
    if (unit == 2) return kind == 0 ? "in dieser Stunde" : "";
    if (unit == 3) {
        static const char* days[] = {"vorgestern", "gestern", "heute", "morgen", "übermorgen"};
        return kind >= -2 && kind <= 2 ? days[kind + 2] : "";
    }
    if (kind < -1 || kind > 1) return "";
    static const char* last[][3] = {
        {"letzte Woche", "diese Woche", "nächste Woche"},
        {"letzten Monat", "diesen Monat", "nächsten Monat"},
        {"letztes Quartal", "dieses Quartal", "nächstes Quartal"},
        {"letztes Jahr", "dieses Jahr", "nächstes Jahr"}};
    return last[unit - 4][kind + 1];
}

// fr and fr-FR share all data; the requested tag remains distinct in
// resolvedOptions. The short/narrow abbreviations are the same, but short
// uses U+00A0 between a number and s/min/h/j; narrow always uses ASCII space.
bool rtf_french(const std::string& locale) { return locale == "fr" || locale == "fr-FR"; }

std::string rtf_unit_text_fr(RtfStyle style, int unit, bool plural) {
    if (style == RtfStyle::Long) {
        static const char* one[] = {"seconde", "minute", "heure", "jour", "semaine", "mois", "trimestre", "an"};
        static const char* many[] = {"secondes", "minutes", "heures", "jours", "semaines", "mois", "trimestres", "ans"};
        return plural ? many[unit] : one[unit];
    }
    static const char* short_forms[] = {"s", "min", "h", "j", "sem.", "m.", "trim.", "a"};
    return short_forms[unit];
}

std::string rtf_auto_word_fr(RtfStyle style, int unit, int kind) {
    if (unit == 0) return kind == 0 ? "maintenant" : "";
    if (unit == 1) return kind == 0 ? "cette minute-ci" : "";
    if (unit == 2) return kind == 0 ? "cette heure-ci" : "";
    if (unit == 3) {
        static const char* days[] = {"avant-hier", "hier", "aujourd’hui", "demain", "après-demain"};
        return kind >= -2 && kind <= 2 ? days[kind + 2] : "";
    }
    if (kind < -1 || kind > 1) return "";
    static const char* last[][3] = {
        {"la semaine dernière", "cette semaine", "la semaine prochaine"},
        {"le mois dernier", "ce mois-ci", "le mois prochain"},
        {"le trimestre dernier", "ce trimestre", "le trimestre prochain"},
        {"l’année dernière", "cette année", "l’année prochaine"}};
    if (unit == 7 && style != RtfStyle::Long) {
        if (kind == -1) return "l’an dernier";
        if (kind == 1) return "l’an prochain";
    }
    return last[unit - 4][kind + 1];
}

// ja and ja-JP share all data; the requested tag remains distinct in
// resolvedOptions. One set of unit words serves all three styles; narrow only
// drops the ASCII space between the number and the unit, while the auto
// "within a minute/hour" words keep it in every style. Measured against
// Node v22.22.3.
bool rtf_japanese(const std::string& locale) { return locale == "ja" || locale == "ja-JP"; }

std::string rtf_unit_text_ja(int unit) {
    static const char* forms[] = {"秒", "分", "時間", "日", "週間", "か月", "四半期", "年"};
    return forms[unit];
}

std::string rtf_auto_word_ja(int unit, int kind) {
    if (unit == 0) return kind == 0 ? "今" : "";
    if (unit == 1) return kind == 0 ? "1 分以内" : "";
    if (unit == 2) return kind == 0 ? "1 時間以内" : "";
    if (unit == 3) {
        static const char* days[] = {"一昨日", "昨日", "今日", "明日", "明後日"};
        return kind >= -2 && kind <= 2 ? days[kind + 2] : "";
    }
    if (kind < -1 || kind > 1) return "";
    static const char* last[][3] = {
        {"先週", "今週", "来週"},
        {"先月", "今月", "来月"},
        {"前四半期", "今四半期", "翌四半期"},
        {"昨年", "今年", "来年"}};
    return last[unit - 4][kind + 1];
}

// French's plural operand is the rounded integer part: 0 and 1 use the
// singular, including fractions such as 1.5. ICU also returns `one` for an
// integer with 18 trailing zeroes (1e18, 2e18, ...): the plural quantity
// wraps to zero at 18 significant digits, whereas 1.1e18 and 1e18+128 are
// plural. The `many` and `other` forms are identical for relative time.
bool rtf_french_plural(const std::string& number) {
    std::string integer;
    for (char c : number) {
        if (c == ',') break;  // French decimal; grouping is U+202F
        if (c >= '0' && c <= '9') integer += c;
    }
    if (integer == "0" || integer == "1") return false;
    if (integer.size() > 18 && integer.find_first_not_of('0', integer.size() - 18) == std::string::npos) return false;
    return true;
}

// The unit as the numeric pattern writes it.
std::string rtf_unit_text(const std::string& locale, RtfStyle style, int unit, bool plural) {
    if (rtf_german(locale)) return rtf_unit_text_de(style, unit, plural);
    if (rtf_french(locale)) return rtf_unit_text_fr(style, unit, plural);
    if (rtf_japanese(locale)) return rtf_unit_text_ja(unit);
    if (style == RtfStyle::Long) return std::string(kRtfUnits[unit]) + (plural ? "s" : "");
    if (rtf_british(locale)) {
        static const char* british[] = {"sec", "min", "hr", "day", "wk", "mo", "qtr", "yr"};
        if (unit == 3) return plural ? "days" : "day";
        return british[unit];
    }
    if (style == RtfStyle::Narrow) {
        static const char* narrow[] = {"s", "m", "h", "d", "w", "mo", "q", "y"};
        return narrow[unit];
    }
    static const char* shorts[] = {"sec.", "min.", "hr.", "day", "wk.", "mo.", "qtr.", "yr."};
    if (unit == 3) return plural ? "days" : "day";
    if (unit == 6) return plural ? "qtrs." : "qtr.";
    return shorts[unit];
}

// The word numeric "auto" answers. `kind` is -1 for one in the past, 0 for
// zero, +1 for one in the future, and 2 for anything else (no word).
std::string rtf_auto_word(const std::string& locale, RtfStyle style, int unit, int kind) {
    if (kind == 3) return "";
    if (rtf_german(locale)) return rtf_auto_word_de(unit, kind);
    if (rtf_french(locale)) return rtf_auto_word_fr(style, unit, kind);
    if (rtf_japanese(locale)) return rtf_auto_word_ja(unit, kind);
    if (kind == 2 || kind == -2) return "";
    if (unit == 0) return kind == 0 ? "now" : "";
    if (unit == 1 || unit == 2) return kind == 0 ? std::string("this ") + kRtfUnits[unit] : "";
    if (unit == 3) {
        if (kind == -1) return "yesterday";
        if (kind == 0) return "today";
        return "tomorrow";
    }
    // week, month, quarter, year: last, this, next, abbreviated outside long.
    const char* which = kind < 0 ? "last " : kind == 0 ? "this " : "next ";
    if (style != RtfStyle::Long && rtf_british(locale)) {
        static const char* words[] = {"", "", "", "", "wk", "mo", "qtr.", "yr"};
        return std::string(which) + words[unit];
    }
    const RtfStyle word_style = style == RtfStyle::Long ? RtfStyle::Long : RtfStyle::Short;
    return std::string(which) + rtf_unit_text(locale, word_style, unit, false);
}

// The magnitude as the relative-time pattern writes it. ICU rounds it half to
// even at three fraction digits, on the number's shortest decimal form: 0.0025
// is 0.002 and 1.0005 is 1, where NumberFormat, which rounds half away from
// zero, writes 0.003 and 1.001. Measured against Node's answers. French and
// Japanese also use the general shortest form: fixed to_chars prints binary
// tails at large magnitudes (1e18+128 as ...128 instead of ICU's ...100),
// unlike general to_chars followed by expansion. Keep the existing
// English/German path.
std::string rtf_magnitude(double magnitude, bool general_shortest) {
    std::string digits;
    if (general_shortest) digits = shortest_decimal(magnitude, true);
    else {
        char buf[400];
        const auto end = std::to_chars(buf, buf + sizeof buf, magnitude, std::chars_format::fixed).ptr;
        digits.assign(buf, end);
    }
    const std::size_t dot = digits.find('.');
    std::string integer = dot == std::string::npos ? digits : digits.substr(0, dot);
    std::string fraction = dot == std::string::npos ? "" : digits.substr(dot + 1);
    fraction.resize(std::max<std::size_t>(fraction.size(), 3), '0');
    std::string all = integer + fraction.substr(0, 3);
    const std::string rest = fraction.substr(3);
    bool up = false;
    if (!rest.empty() && rest[0] > '5') {
        up = true;
    } else if (!rest.empty() && rest[0] == '5') {
        const bool beyond = rest.find_first_not_of('0', 1) != std::string::npos;
        up = beyond || ((all.back() - '0') % 2 == 1);
    }
    if (up) {
        int i = static_cast<int>(all.size()) - 1;
        while (i >= 0 && all[i] == '9') all[i--] = '0';
        if (i < 0) all.insert(all.begin(), '1');
        else all[i]++;
    }
    integer = all.substr(0, all.size() - 3);
    std::string kept = all.substr(all.size() - 3);
    while (!kept.empty() && kept.back() == '0') kept.pop_back();
    std::string grouped;
    for (std::size_t i = 0; i < integer.size(); ++i) {
        if (i > 0 && (integer.size() - i) % 3 == 0) grouped += ',';
        grouped += integer[i];
    }
    return kept.empty() ? grouped : grouped + "." + kept;
}

// Splits the formatted number into integer, group, decimal and fraction parts.
// The group is a complete UTF-8 string: French uses U+202F, not ASCII space.
void rtf_number_parts(const std::string& text, int unit, std::vector<RtfPart>& parts,
                      const std::string_view group, char decimal) {
    bool fraction = false;
    std::size_t i = 0;
    while (i < text.size()) {
        const char c = text[i];
        if (c == decimal) {
            fraction = true;
            parts.push_back({"decimal", std::string(1, decimal), unit});
            ++i;
        } else if (text.compare(i, group.size(), group) == 0) {
            parts.push_back({"group", std::string(group), unit});
            i += group.size();
        } else {
            std::size_t j = i;
            while (j < text.size() && text[j] >= '0' && text[j] <= '9') ++j;
            if (j == i) {
                ++i;  // not a digit, group or decimal point: never in localized output
                continue;
            }
            parts.push_back({fraction ? "fraction" : "integer", text.substr(i, j - i), unit});
            i = j;
        }
    }
}

// Which word the numeric "auto" pattern can use: 0 when the magnitude rounds to
// zero, 1 to one, 2 to two, and 3 for none. ICU rounds the magnitude to two
// fraction digits as the product of the double with 100, half up: 0.995 is one
// (99.5 rounds to 100), 1.005 is one (100.4999...), 2.005 is not two (200.5
// rounds to 201), and 0.005 is not zero. Matches Node on 20,000 values in both
// en and de.
int rtf_auto_class(double magnitude) {
    const double hundredths = std::floor(magnitude * 100.0 + 0.5);
    if (hundredths == 0.0) return 0;
    if (hundredths == 100.0) return 1;
    if (hundredths == 200.0) return 2;
    return 3;
}

std::vector<RtfPart> rtf_format_parts(const RelativeTimeFormatState& state, double value, int unit) {
    std::vector<RtfPart> parts;
    const bool past = std::signbit(value);  // -0 is past, as in the standard
    const bool german = rtf_german(state.locale);
    const bool french = rtf_french(state.locale);
    const bool japanese = rtf_japanese(state.locale);
    std::string number = rtf_magnitude(std::fabs(value), french || japanese);
    if (german) {  // the pattern is written with en's separators; swap them for de
        for (char& c : number) c = c == ',' ? '.' : c == '.' ? ',' : c;
    } else if (french) {
        std::string localized;
        for (char c : number) {
            if (c == ',') localized += "\xE2\x80\xAF";
            else if (c == '.') localized += ',';
            else localized += c;
        }
        number = std::move(localized);
    }
    if (state.numeric == RtfNumeric::Auto) {
        const int cls = rtf_auto_class(std::fabs(value));
        const int kind = cls == 0 ? 0 : cls == 1 ? (past ? -1 : 1) : cls == 2 ? (past ? -2 : 2) : 3;
        const std::string word = rtf_auto_word(state.locale, state.style, unit, kind);
        if (!word.empty()) {
            parts.push_back({"literal", word, -1});
            return parts;
        }
    }
    if (japanese) {
        rtf_number_parts(number, unit, parts, ",", '.');
        std::string tail = state.style == RtfStyle::Narrow ? "" : " ";
        tail += rtf_unit_text_ja(unit);
        tail += past ? "前" : "後";
        parts.push_back({"literal", tail, -1});
        return parts;
    }
    const bool plural = french ? rtf_french_plural(number) : number != "1";
    if (french) {
        parts.push_back({"literal", state.style == RtfStyle::Narrow ? (past ? "-" : "+")
                                    : (past ? "il y a " : "dans "), -1});
        rtf_number_parts(number, unit, parts, "\xE2\x80\xAF", ',');
        const bool nbsp = state.style == RtfStyle::Short && unit <= 3;
        parts.push_back({"literal", (nbsp ? std::string("\xC2\xA0") : std::string(" ")) +
                                    rtf_unit_text(state.locale, state.style, unit, plural), -1});
        return parts;
    }
    if (german) {  // "vor 2 Tagen" and "in 2 Tagen": the word comes first, nothing after the unit
        parts.push_back({"literal", past ? "vor " : "in ", -1});
        rtf_number_parts(number, unit, parts, ".", ',');
        // CLDR's past pattern for short "Monate" (plural) and narrow "Monat" (singular)
        // joins the number with a no-break space; every other form uses a plain one.
        const bool nbsp = past && unit == 5 &&
                          ((state.style == RtfStyle::Short && plural) || (state.style == RtfStyle::Narrow && !plural));
        parts.push_back({"literal", (nbsp ? std::string("\xC2\xA0") : std::string(" ")) +
                                    rtf_unit_text(state.locale, state.style, unit, plural), -1});
        return parts;
    }
    const bool spaced = state.style != RtfStyle::Narrow || rtf_british(state.locale);
    const std::string sep = spaced ? " " : "";
    if (!past) parts.push_back({"literal", "in ", -1});
    rtf_number_parts(number, unit, parts, ",", '.');
    std::string tail = sep + rtf_unit_text(state.locale, state.style, unit, plural);
    if (past) tail += " ago";
    parts.push_back({"literal", tail, -1});
    return parts;
}

std::string rtf_join(const std::vector<RtfPart>& parts) {
    std::string out;
    for (const RtfPart& part : parts) out += part.value;
    return out;
}

// The arguments of format and formatToParts: ToNumber(value), ToString(unit),
// then the RangeErrors the standard names.
std::vector<RtfPart> rtf_arguments_parts(const RelativeTimeFormatState& state, Args args) {
    const double value = js_to_number(args.empty() ? JsValue::make_undefined() : args[0]);
    const std::string unit_name = js_to_string(args.size() > 1 ? args[1] : JsValue::make_undefined());
    if (!std::isfinite(value)) js_throw_range_error("Invalid value: not a finite number");
    const int unit = rtf_unit_index(unit_name);
    if (unit < 0) js_throw_range_error("Invalid unit argument for format() '" + unit_name + "'");
    return rtf_format_parts(state, value, unit);
}

RelativeTimeFormatState rtf_state_of(const char* what) {
    RelativeTimeFormatState* state = exotic_of<RelativeTimeFormatState>(JsValue::current_this());
    if (!state) {
        js_throw_type_error(std::string("Method Intl.RelativeTimeFormat.prototype.") + what +
                            " called on incompatible receiver");
    }
    return *state;
}

// The locale the constructor takes: the first requested exact tag, or en-US
// when none is requested. French's two tags preserve their distinct spelling.
std::string rtf_locale(const std::vector<std::string>& requested) {
    if (requested.empty()) return "en-US";
    const std::string& first = requested.front();
    if (first == "en" || first == "en-US" || first == "en-GB" || first == "de" || first == "de-DE" ||
        rtf_french(first) || rtf_japanese(first)) return first;
    js_throw_range_error("Intl.RelativeTimeFormat: the locale \"" + first +
                         "\" is not built yet; only en, en-US, en-GB, de, de-DE, fr, fr-FR, ja and ja-JP are");
}

JsValue construct_relative_time_format(Args args, JsObject* fallback) {
    if (JsValue::current_requires_new()) {
        js_throw_type_error("Constructor Intl.RelativeTimeFormat requires 'new'");
    }
    JsObject* prototype = fallback;
    if (const JsValue* derived = JsValue::current_derived_this()) {
        if (derived->is_object_like() && derived->object_val->prototype) {
            prototype = derived->object_val->prototype;
        }
    }

    JsValue proto_root = JsValue::make_object(prototype);
    JsValue locales_arg = args.empty() ? JsValue::make_undefined() : args[0];
    JsValue options_arg = args.size() > 1 ? args[1] : JsValue::make_undefined();
    ListWalkRoots roots({&proto_root, &locales_arg, &options_arg});

    RelativeTimeFormatState state;
    state.locale = rtf_locale(canonical_locales(locales_arg));
    // undefined and other primitives read as no options (ToObject, then the
    // defaults); null is a TypeError, as in the standard and in Node.
    if (options_arg.type == JsType::Null) {
        js_throw_type_error("Intl.RelativeTimeFormat options must be an object");
    }
    if (options_arg.is_object_like()) {
        // InitializeRelativeTimeFormat reads `localeMatcher`, then
        // `numberingSystem`, ahead of `style` and `numeric`.
        read_locale_matcher_option(options_arg, "RelativeTimeFormat");
        (void)read_numbering_system_option(options_arg);
        const JsValue style = options_arg.get_property("style");
        if (!style.is_undefined()) {
            const std::string text = js_to_string(style);
            if (text == "long") state.style = RtfStyle::Long;
            else if (text == "short") state.style = RtfStyle::Short;
            else if (text == "narrow") state.style = RtfStyle::Narrow;
            else js_throw_range_error("Value " + text + " out of range for Intl.RelativeTimeFormat options property style");
        }
        const JsValue numeric = options_arg.get_property("numeric");
        if (!numeric.is_undefined()) {
            const std::string text = js_to_string(numeric);
            if (text == "always") state.numeric = RtfNumeric::Always;
            else if (text == "auto") state.numeric = RtfNumeric::Auto;
            else js_throw_range_error("Value " + text + " out of range for Intl.RelativeTimeFormat options property numeric");
        }
    }

    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = proto_root.object_val ? proto_root.object_val.get() : JsIntrinsics::get().object_proto;
    cell->exotic = std::make_shared<RelativeTimeFormatState>(state);
    return JsValue::make_object(cell);
}

} // namespace

JsValue intl_to_locale_string_number(const JsValue& value, const JsValue& locales, const JsValue& options) {
    JsValue val_root = value;
    JsValue loc_root = locales;
    JsValue opt_root = options;
    ListWalkRoots roots({&val_root, &loc_root, &opt_root});
    NumberFormatState state;
    const std::vector<std::string> requested = canonical_locales(loc_root);
    apply_options(opt_root, state);
    state.locale = resolve_locale(requested);
    return JsValue::make_string(format_number(state, val_root));
}

JsValue intl_to_locale_string_date(double time_ms, const JsValue& locales, const JsValue& options,
                                   DateLocaleMode mode) {
    JsValue loc_root = locales;
    JsValue opt_root = options;
    JsValue resolved_opts = JsValue::make_undefined();
    ListWalkRoots roots({&loc_root, &opt_root, &resolved_opts});
    DateFormatState state;
    const std::vector<std::string> requested = canonical_locales(loc_root);
    state.locale = resolve_locale(requested);
    resolved_opts = to_date_time_options(opt_root, mode);
    apply_date_options(resolved_opts, state);
    return JsValue::make_string(format_date(state, JsValue::make_number(time_ms), nullptr));
}

void install_intl_builtins(JsEnvironment& global) {
    JsIntrinsics& intrinsics = JsIntrinsics::get();

    // ---- Intl.NumberFormat -------------------------------------------------
    JsObject* proto = Heap::default_heap().allocate_object();
    proto->prototype = intrinsics.object_proto;
    // Recorded for GetPrototypeFromConstructor's fallback (construct_call):
    // a cross-realm newTarget without a usable `prototype` asks its own
    // realm for this object.
    intrinsics.intl_numberformat_proto = proto;
    JsValue constructor = js_make_native("NumberFormat", 0, [proto](Args args) {
        return construct_call(args, proto);
    });

    // The constructor is not [[Construct]]-only: `Intl.NumberFormat()` answers a
    // formatter too. It reaches its own prototype through `new.target` when
    // there is one, and through the constructor object itself when there is not.
    js_define_method(proto, "resolvedOptions", 0, [](Args) {
        NumberFormatState* state = number_format_of("resolvedOptions");
        JsValue out = JsValue::make_object();
        out.define_property("locale", JsValue::make_string(state->locale), PropertyMap::Default);
        out.define_property("numberingSystem", JsValue::make_string("latn"), PropertyMap::Default);
        const char* style = state->style == NumberStyle::Decimal ? "decimal"
                            : state->style == NumberStyle::Percent ? "percent"
                                                                   : "currency";
        out.define_property("style", JsValue::make_string(style), PropertyMap::Default);
        if (state->style == NumberStyle::Currency) {
            out.define_property("currency", JsValue::make_string(state->currency), PropertyMap::Default);
            out.define_property("currencyDisplay",
                                JsValue::make_string(state->currency_as_code ? "code" : "symbol"),
                                PropertyMap::Default);
        }
        out.define_property("minimumIntegerDigits", JsValue::make_number(state->min_integer), PropertyMap::Default);
        // The rounding options are reported as the pair that rounds, in the
        // order Node v22.22.3 reports them: the significant digits when they
        // were asked for, else the fraction digits.
        if (state->rounding_priority != RoundingPriority::Auto) {
            // Both pairs round under `morePrecision`, and both are reported, in
            // the order Node v22.22.3 and Chromium 158 report them.
            out.define_property("minimumFractionDigits", JsValue::make_number(state->min_fraction), PropertyMap::Default);
            out.define_property("maximumFractionDigits", JsValue::make_number(state->max_fraction), PropertyMap::Default);
            out.define_property("minimumSignificantDigits", JsValue::make_number(state->min_sig), PropertyMap::Default);
            out.define_property("maximumSignificantDigits", JsValue::make_number(state->max_sig), PropertyMap::Default);
        } else if (state->sig_digits) {
            out.define_property("minimumSignificantDigits", JsValue::make_number(state->min_sig), PropertyMap::Default);
            out.define_property("maximumSignificantDigits", JsValue::make_number(state->max_sig), PropertyMap::Default);
        } else {
            out.define_property("minimumFractionDigits", JsValue::make_number(state->min_fraction), PropertyMap::Default);
            out.define_property("maximumFractionDigits", JsValue::make_number(state->max_fraction), PropertyMap::Default);
        }
        // The resolved value is the option's own name, and `false` when
        // grouping is off, which is what Node v22.22.3 answers. `auto` is the
        // default and `min2` is the compact notation's own.
        out.define_property("useGrouping",
                            state->grouping == Grouping::Off
                                ? JsValue::make_boolean(false)
                                : JsValue::make_string(grouping_name(state->grouping)),
                            PropertyMap::Default);
        out.define_property("notation", JsValue::make_string(notation_name(state->notation)), PropertyMap::Default);
        if (state->notation == Notation::Compact) {
            out.define_property("compactDisplay",
                                JsValue::make_string(state->compact_display == CompactDisplay::Long ? "long" : "short"),
                                PropertyMap::Default);
        }
        out.define_property("signDisplay", JsValue::make_string(sign_display_name(state->sign_display)),
                            PropertyMap::Default);
        // The four rounding options of 2023, as they were asked for (ECMA-402
        // 1.5 reports each of them, and Node v22.22.3 in this order).
        if (state->rounding_priority != RoundingPriority::Auto) {
            out.define_property("roundingPriority", JsValue::make_string(rounding_priority_name(state->rounding_priority)),
                                PropertyMap::Default);
        } else {
            out.define_property("roundingPriority", JsValue::make_string("auto"), PropertyMap::Default);
        }
        out.define_property("roundingIncrement", JsValue::make_number(state->rounding_increment), PropertyMap::Default);
        out.define_property("roundingMode", JsValue::make_string(rounding_mode_name(state->rounding_mode)),
                            PropertyMap::Default);
        out.define_property("trailingZeroDisplay",
                            JsValue::make_string(state->strip_if_integer ? "stripIfInteger" : "auto"),
                            PropertyMap::Default);
        return out;
    });

    js_define_getter(proto, "format", [](Args) {
        const NumberFormatState state = *number_format_of("get format");
        return js_make_native("", 1, [state](Args args) {
            return JsValue::make_string(format_number(state, args.empty() ? JsValue::make_undefined() : args[0]));
        });
    });

    // `formatToParts(value)`: the parts `format` writes, as the standard names
    // them. ECMA-402 makes this a method of the prototype, not an accessor.
    js_define_method(proto, "formatToParts", 1, [](Args args) {
        const NumberFormatState state = *number_format_of("formatToParts");
        const std::vector<NumberText> parts =
            number_parts(state, args.empty() ? JsValue::make_undefined() : args[0]);
        std::vector<JsValue> elements;
        elements.reserve(parts.size());
        for (const NumberText& part : parts) {
            JsValue element = JsValue::make_object();
            element.define_property("type", JsValue::make_string(part.type), PropertyMap::Default);
            element.define_property("value", JsValue::make_string(part.value), PropertyMap::Default);
            elements.push_back(element);
        }
        return JsValue::make_array(elements);
    });

    proto->properties.entry("@@\x01toStringTag").second = JsValue::make_string("Intl.NumberFormat");
    proto->properties.entry("@@\x01toStringTag").flags = PropertyMap::Configurable;
    js_define_hidden(proto, "constructor", constructor);
    constructor.define_property("prototype", JsValue::make_object(proto), 0);

    // `Intl.NumberFormat.supportedLocalesOf(locales)`: the requested tags this
    // engine has a pattern for, canonicalized, in request order.
    js_define_method(constructor, "supportedLocalesOf", 1, [](Args args) {
        std::vector<std::string> supported;
        for (const std::string& tag : canonical_locales(args.empty() ? JsValue::make_undefined() : args[0])) {
            if (locale_supported(tag)) supported.push_back(tag);
        }
        return string_array(supported);
    });


    // ---- Intl.DateTimeFormat -----------------------------------------------
    JsObject* date_proto = Heap::default_heap().allocate_object();
    date_proto->prototype = intrinsics.object_proto;
    JsValue date_constructor = js_make_native("DateTimeFormat", 0, [date_proto](Args args) {
        return construct_date_format(args, date_proto);
    });

    js_define_method(date_proto, "resolvedOptions", 0, [](Args) {
        DateFormatState* state = date_format_of("resolvedOptions");
        static const char* styles[] = {"full", "long", "medium", "short"};
        JsValue out = JsValue::make_object();
        out.define_property("locale", JsValue::make_string(state->locale), PropertyMap::Default);
        out.define_property("calendar", JsValue::make_string("gregory"), PropertyMap::Default);
        out.define_property("numberingSystem", JsValue::make_string("latn"), PropertyMap::Default);
        out.define_property("timeZone", JsValue::make_string(state->time_zone), PropertyMap::Default);
        const bool clock_asked = state->component_time ? !state->hour_opt.empty() : state->has_time;
        if (clock_asked) {
            out.define_property("hourCycle", JsValue::make_string(state->clock12 ? "h12" : "h23"),
                                PropertyMap::Default);
            out.define_property("hour12", JsValue::make_boolean(state->clock12), PropertyMap::Default);
        }
        // A numeric width comes back as the width the pattern prints: `en-GB`
        // asked for a numeric month in `02/01/2026` resolves to `2-digit`.
        const auto printed = [state](const std::string& asked, char letter, const std::string& pattern) {
            if (asked.empty()) return std::string();
            if (asked != "numeric" && asked != "2-digit") return asked;
            return pattern_run(pattern, letter) >= 2 ? std::string("2-digit") : std::string("numeric");
        };
        if (state->component_date) {
            const std::pair<const char*, std::string> components[] = {
                {"weekday", printed(state->weekday_opt, 'E', state->date_pattern)},
                {"era", state->era_opt},
                {"year", printed(state->year_opt, 'y', state->date_pattern)},
                {"month", printed(state->month_opt, 'M', state->date_pattern)},
                {"day", printed(state->day_opt, 'd', state->date_pattern)},
            };
            for (const auto& [name, value] : components) {
                if (!value.empty()) out.define_property(name, JsValue::make_string(value), PropertyMap::Default);
            }
        } else if (state->has_date && !state->numeric_default) {
            out.define_property("dateStyle", JsValue::make_string(styles[static_cast<int>(state->date_style)]),
                                PropertyMap::Default);
        } else if (state->has_date) {
            // The widths the locale's default pattern actually prints: a
            // two-digit day and month in `en-GB` and `fr-FR`, one digit in
            // `en-US` and `de-DE`.
            const bool two = locale_data_name(state->locale) == "en-GB" || locale_data_name(state->locale) == "fr-FR";
            out.define_property("year", JsValue::make_string("numeric"), PropertyMap::Default);
            out.define_property("month", JsValue::make_string(two ? "2-digit" : "numeric"), PropertyMap::Default);
            out.define_property("day", JsValue::make_string(two ? "2-digit" : "numeric"), PropertyMap::Default);
        }
        if (state->component_time) {
            const std::pair<const char*, std::string> components[] = {
                {"hour", printed(state->hour_opt, state->clock12 ? 'h' : 'H', state->time_pattern)},
                {"minute", printed(state->minute_opt, 'm', state->time_pattern)},
                {"second", printed(state->second_opt, 's', state->time_pattern)},
                {"timeZoneName", state->zone_name_opt},
            };
            for (const auto& [name, value] : components) {
                if (!value.empty()) out.define_property(name, JsValue::make_string(value), PropertyMap::Default);
            }
        } else if (state->has_time) {
            out.define_property("timeStyle",
                                JsValue::make_string(styles[static_cast<int>(state->time_style)]),
                                PropertyMap::Default);
        }
        return out;
    });

    js_define_getter(date_proto, "format", [](Args) {
        const DateFormatState state = *date_format_of("get format");
        return js_make_native("", 1, [state](Args args) {
            return JsValue::make_string(format_date(state, args.empty() ? JsValue::make_undefined() : args[0], nullptr));
        });
    });

    js_define_method(date_proto, "formatToParts", 1, [](Args args) {
        const DateFormatState state = *date_format_of("formatToParts");
        std::vector<DateText> parts;
        format_date(state, args.empty() ? JsValue::make_undefined() : args[0], &parts);
        std::vector<JsValue> elements;
        elements.reserve(parts.size());
        for (const DateText& part : parts) {
            JsValue element = JsValue::make_object();
            element.define_property("type", JsValue::make_string(part.type), PropertyMap::Default);
            element.define_property("value", JsValue::make_string(part.value), PropertyMap::Default);
            elements.push_back(element);
        }
        return JsValue::make_array(elements);
    });

    date_proto->properties.entry("@@\x01toStringTag").second = JsValue::make_string("Intl.DateTimeFormat");
    date_proto->properties.entry("@@\x01toStringTag").flags = PropertyMap::Configurable;
    js_define_hidden(date_proto, "constructor", date_constructor);
    date_constructor.define_property("prototype", JsValue::make_object(date_proto), 0);

    js_define_method(date_constructor, "supportedLocalesOf", 1, [](Args args) {
        std::vector<std::string> supported;
        for (const std::string& tag : canonical_locales(args.empty() ? JsValue::make_undefined() : args[0])) {
            if (locale_supported(tag)) supported.push_back(tag);
        }
        return string_array(supported);
    });

    // ---- Intl.ListFormat ---------------------------------------------------
    JsObject* list_proto = Heap::default_heap().allocate_object();
    list_proto->prototype = intrinsics.object_proto;
    intrinsics.intl_listformat_proto = list_proto;
    JsValue list_constructor = js_make_native("ListFormat", 0, [list_proto](Args args) {
        return construct_list_format(args, list_proto);
    });

    js_define_method(list_proto, "resolvedOptions", 0, [](Args) {
        static const char* types[] = {"conjunction", "disjunction", "unit"};
        static const char* styles[] = {"long", "short", "narrow"};
        const ListFormatState* state = list_format_of("resolvedOptions");
        JsValue out = JsValue::make_object();
        out.define_property("locale", JsValue::make_string(state->locale), PropertyMap::Default);
        out.define_property("type", JsValue::make_string(types[static_cast<int>(state->type)]), PropertyMap::Default);
        out.define_property("style", JsValue::make_string(styles[static_cast<int>(state->style)]),
                            PropertyMap::Default);
        return out;
    });

    js_define_method(list_proto, "format", 1, [](Args args) {
        const ListFormatState state = *list_format_of("format");
        const std::vector<std::string> items =
            string_list_from_iterable(args.empty() ? JsValue::make_undefined() : args[0]);
        return JsValue::make_string(format_list_items(state, items, nullptr));
    });

    js_define_method(list_proto, "formatToParts", 1, [](Args args) {
        const ListFormatState state = *list_format_of("formatToParts");
        const std::vector<std::string> items =
            string_list_from_iterable(args.empty() ? JsValue::make_undefined() : args[0]);
        std::vector<ListPart> parts;
        format_list_items(state, items, &parts);
        std::vector<JsValue> elements;
        JsValue element = JsValue::make_undefined();
        ListWalkRoots roots({&element}, {&elements});
        elements.reserve(parts.size());
        for (const ListPart& part : parts) {
            element = JsValue::make_object();
            element.define_property("type", JsValue::make_string(part.type), PropertyMap::Default);
            element.define_property("value", JsValue::make_string(part.value), PropertyMap::Default);
            elements.push_back(element);
        }
        return JsValue::make_array(elements);
    });

    list_proto->properties.entry("@@\x01toStringTag").second = JsValue::make_string("Intl.ListFormat");
    list_proto->properties.entry("@@\x01toStringTag").flags = PropertyMap::Configurable;
    js_define_hidden(list_proto, "constructor", list_constructor);
    list_constructor.define_property("prototype", JsValue::make_object(list_proto), 0);

    js_define_method(list_constructor, "supportedLocalesOf", 1, [](Args args) {
        JsValue locales_arg = args.empty() ? JsValue::make_undefined() : args[0];
        JsValue options_arg = args.size() > 1 ? args[1] : JsValue::make_undefined();
        ListWalkRoots roots({&locales_arg, &options_arg});
        const std::vector<std::string> requested = canonical_list_locales(locales_arg);
        read_list_matcher_option(options_arg, "Intl.ListFormat.supportedLocalesOf", true);
        std::vector<std::string> supported;
        for (const std::string& tag : requested) {
            if (list_locale_supported(tag)) supported.push_back(tag);
        }
        return string_array(supported);
    });

    // ---- Intl.PluralRules --------------------------------------------------
    JsObject* plural_proto = Heap::default_heap().allocate_object();
    plural_proto->prototype = intrinsics.object_proto;
    intrinsics.intl_pluralrules_proto = plural_proto;
    JsValue plural_constructor = js_make_native("PluralRules", 0, [plural_proto](Args args) {
        return construct_plural_rules(args, plural_proto);
    });

    js_define_method(plural_proto, "select", 1, [](Args args) {
        const PluralRulesState state = *plural_rules_of("select");
        const double number = js_to_number(args.empty() ? JsValue::make_undefined() : args[0]);
        return JsValue::make_string(plural_category(state, number));
    });

    js_define_method(plural_proto, "selectRange", 2, [](Args args) {
        const PluralRulesState state = *plural_rules_of("selectRange");
        // A range needs two numbers, and its ends are read before either is
        // checked: `selectRange(1)` is a `TypeError` about the end it was not
        // given, as Chromium says.
        const JsValue start_value = args.empty() ? JsValue::make_undefined() : args[0];
        const JsValue end_value = args.size() > 1 ? args[1] : JsValue::make_undefined();
        if (start_value.is_undefined() || end_value.is_undefined()) {
            js_throw_type_error(std::string("Invalid ") + (start_value.is_undefined() ? "startRange" : "endRange") +
                                " : " + (start_value.is_undefined() ? "undefined" : "undefined"));
        }
        const double start = js_to_number(start_value);
        const double end = js_to_number(end_value);
        if (std::isnan(start)) js_throw_range_error("Invalid startRange : NaN");
        if (std::isnan(end)) js_throw_range_error("Invalid endRange : NaN");
        return JsValue::make_string(plural_range(state, plural_category(state, start), plural_category(state, end)));
    });

    js_define_method(plural_proto, "resolvedOptions", 0, [](Args) {
        static const char* types[] = {"cardinal", "ordinal"};
        const PluralRulesState* state = plural_rules_of("resolvedOptions");
        JsValue out = JsValue::make_object();
        out.define_property("locale", JsValue::make_string(state->locale), PropertyMap::Default);
        out.define_property("type", JsValue::make_string(types[static_cast<int>(state->type)]), PropertyMap::Default);
        out.define_property("minimumIntegerDigits", JsValue::make_number(state->min_integer), PropertyMap::Default);
        out.define_property("minimumFractionDigits", JsValue::make_number(state->min_fraction), PropertyMap::Default);
        out.define_property("maximumFractionDigits", JsValue::make_number(state->max_fraction), PropertyMap::Default);
        JsValue categories = JsValue::make_undefined();
        categories = string_array(plural_categories(*state));
        out.define_property("pluralCategories", categories, PropertyMap::Default);
        out.define_property("roundingIncrement", JsValue::make_number(1), PropertyMap::Default);
        out.define_property("roundingMode", JsValue::make_string("halfExpand"), PropertyMap::Default);
        out.define_property("roundingPriority", JsValue::make_string("auto"), PropertyMap::Default);
        out.define_property("trailingZeroDisplay", JsValue::make_string("auto"), PropertyMap::Default);
        return out;
    });

    plural_proto->properties.entry("@@\x01toStringTag").second = JsValue::make_string("Intl.PluralRules");
    plural_proto->properties.entry("@@\x01toStringTag").flags = PropertyMap::Configurable;
    js_define_hidden(plural_proto, "constructor", plural_constructor);
    plural_constructor.define_property("prototype", JsValue::make_object(plural_proto), 0);

    js_define_method(plural_constructor, "supportedLocalesOf", 1, [](Args args) {
        std::vector<std::string> supported;
        for (const std::string& tag : canonical_locales(args.empty() ? JsValue::make_undefined() : args[0])) {
            if (locale_supported(tag)) supported.push_back(tag);
        }
        return string_array(supported);
    });

    // ---- Intl.Collator ------------------------------------------------------
    JsObject* collator_proto = Heap::default_heap().allocate_object();
    collator_proto->prototype = intrinsics.object_proto;
    intrinsics.intl_collator_proto = collator_proto;
    JsValue collator_constructor = js_make_native("Collator", 0, [collator_proto](Args args) {
        return construct_collator(args, collator_proto);
    });

    js_define_hidden(collator_proto, "constructor", collator_constructor);
    collator_constructor.define_property("prototype", JsValue::make_object(collator_proto), 0);

    js_define_method(collator_proto, "resolvedOptions", 0, [](Args) {
        const CollatorState* state = collator_of("resolvedOptions");
        static const char* sensitivities[] = {"base", "accent", "case", "variant"};
        static const char* case_firsts[] = {"false", "upper", "lower"};
        JsValue out = JsValue::make_object();
        out.define_property("locale", JsValue::make_string(state->locale), PropertyMap::Default);
        out.define_property("usage", JsValue::make_string(state->search ? "search" : "sort"),
                            PropertyMap::Default);
        out.define_property("sensitivity",
                            JsValue::make_string(sensitivities[static_cast<int>(state->sensitivity)]),
                            PropertyMap::Default);
        out.define_property("ignorePunctuation", JsValue::make_boolean(state->ignore_punctuation),
                            PropertyMap::Default);
        out.define_property("collation", JsValue::make_string("default"), PropertyMap::Default);
        out.define_property("numeric", JsValue::make_boolean(state->numeric), PropertyMap::Default);
        out.define_property("caseFirst", JsValue::make_string(case_firsts[state->case_first]),
                            PropertyMap::Default);
        return out;
    });

    collator_proto->properties.entry("@@\x01toStringTag").second = JsValue::make_string("Intl.Collator");
    collator_proto->properties.entry("@@\x01toStringTag").flags = PropertyMap::Configurable;
    // `compare` is a getter, and answers a function of two arguments: Node
    // v22.22.3 gives `length` 2, the empty `name`, and `compare` last among the
    // prototype's own properties.
    js_define_getter(collator_proto, "compare", [](Args) {
        const CollatorState state = *collator_of("compare");
        return js_make_native("", 2, [state](Args args) {
            const JsValue left = args.empty() ? JsValue::make_undefined() : args[0];
            const JsValue right = args.size() > 1 ? args[1] : JsValue::make_undefined();
            return JsValue::make_number(compare_or_throw(state, left, right));
        });
    });


    js_define_method(collator_constructor, "supportedLocalesOf", 1, [](Args args) {
        read_list_matcher_option(args.size() > 1 ? args[1] : JsValue::make_undefined(),
                                 "Intl.Collator.supportedLocalesOf", true);
        std::vector<std::string> supported;
        for (const std::string& tag : canonical_locales(args.empty() ? JsValue::make_undefined() : args[0])) {
            if (list_locale_supported(tag)) supported.push_back(tag);
        }
        return string_array(supported);
    });

    // ---- Intl.Segmenter ----------------------------------------------------
    JsObject* segmenter_proto = Heap::default_heap().allocate_object();
    segmenter_proto->prototype = intrinsics.object_proto;
    JsObject* segments_proto = Heap::default_heap().allocate_object();
    segments_proto->prototype = intrinsics.object_proto;
    JsObject* segment_iter_proto = Heap::default_heap().allocate_object();
    segment_iter_proto->prototype = intrinsics.iterator_proto;
    js_install_iterator_prototype(segment_iter_proto, "Segmenter String Iterator");
    intrinsics.intl_roots.push_back(JsValue::make_object(segmenter_proto));
    intrinsics.intl_roots.push_back(JsValue::make_object(segments_proto));
    intrinsics.intl_roots.push_back(JsValue::make_object(segment_iter_proto));

    JsValue segmenter_constructor = js_make_native("Segmenter", 0, [segmenter_proto](Args args) {
        return construct_segmenter(args, segmenter_proto);
    });

    js_define_method(segmenter_proto, "segment", 1, [segments_proto](Args args) {
        const SegmenterState* state = segmenter_of("segment");
        auto st = std::make_shared<SegmentsState>();
        st->input = js_to_js_string(args.empty() ? JsValue::make_undefined() : args[0]);
        st->text = Utf16View(st->input).copy();
        st->word = state && state->granularity == "word";
        if (st->word) {
            word_bounds(st->text, st->bounds);
        } else if (state && state->granularity == "sentence") {
            sentence_bounds(st->text, st->bounds);
        } else {
            grapheme_bounds(st->text, st->bounds);
        }
        JsObject* cell = Heap::default_heap().allocate_object();
        cell->prototype = segments_proto;
        cell->exotic = st;
        return JsValue::make_object(cell);
    });

    js_define_method(segmenter_proto, "resolvedOptions", 0, [](Args) {
        const SegmenterState* state = segmenter_of("resolvedOptions");
        JsValue out = JsValue::make_object();
        out.define_property("locale", JsValue::make_string(state->locale), PropertyMap::Default);
        out.define_property("granularity", JsValue::make_string(state->granularity), PropertyMap::Default);
        return out;
    });

    segmenter_proto->properties.entry("@@\x01toStringTag").second = JsValue::make_string("Intl.Segmenter");
    segmenter_proto->properties.entry("@@\x01toStringTag").flags = PropertyMap::Configurable;
    js_define_hidden(segmenter_proto, "constructor", segmenter_constructor);
    segmenter_constructor.define_property("prototype", JsValue::make_object(segmenter_proto), 0);

    js_define_method(segments_proto, "containing", 1, [](Args args) {
        const SegmentsState* st = exotic_of<SegmentsState>(JsValue::current_this());
        if (!st) {
            js_throw_type_error("Method %Segments.prototype%.containing called on incompatible receiver");
        }
        const double index = js_to_integer(js_to_number(args.empty() ? JsValue::make_undefined() : args[0]));
        if (index < 0 || index >= static_cast<double>(st->text.size())) return JsValue::make_undefined();
        const std::size_t pos = static_cast<std::size_t>(index);
        // The cluster that contains `pos` starts at the last boundary <= pos.
        const auto after = std::upper_bound(st->bounds.begin(), st->bounds.end(), pos);
        return make_segment_data(*st, static_cast<std::size_t>(after - st->bounds.begin()) - 1);
    });

    JsValue segments_iterator = js_make_native("[Symbol.iterator]", 0, [segment_iter_proto](Args) {
        const JsValue self = JsValue::current_this();
        if (!exotic_of<SegmentsState>(self)) {
            js_throw_type_error("Method %Segments.prototype%[@@iterator] called on incompatible receiver");
        }
        // The step keeps the segmentation alive for as long as the iterator.
        const auto keep = std::static_pointer_cast<const SegmentsState>(self.object_val->exotic);
        return js_make_iterator(
            [keep, k = std::size_t{0}](const std::vector<JsValue>&, JsValue& value) mutable {
                if (k + 1 >= keep->bounds.size()) return false;
                value = make_segment_data(*keep, k);
                ++k;
                return true;
            },
            {}, segment_iter_proto);
    });
    segments_iterator.mark_not_constructor();
    js_define_hidden(segments_proto, kIteratorKey, segments_iterator);

    js_define_method(segmenter_constructor, "supportedLocalesOf", 1, [](Args args) {
        JsValue locales_arg = args.empty() ? JsValue::make_undefined() : args[0];
        JsValue options_arg = args.size() > 1 ? args[1] : JsValue::make_undefined();
        ListWalkRoots roots({&locales_arg, &options_arg});
        const std::vector<std::string> requested = canonical_locales(locales_arg);
        read_list_matcher_option(options_arg, "Intl.Segmenter.supportedLocalesOf", true);
        std::vector<std::string> supported;
        for (const std::string& tag : requested) {
            if (locale_supported(tag)) supported.push_back(tag);
        }
        return string_array(supported);
    });

    // ---- Intl.RelativeTimeFormat -------------------------------------------
    JsObject* rtf_proto = Heap::default_heap().allocate_object();
    rtf_proto->prototype = intrinsics.object_proto;
    intrinsics.intl_roots.push_back(JsValue::make_object(rtf_proto));
    JsValue rtf_constructor = js_make_native("RelativeTimeFormat", 0, [rtf_proto](Args args) {
        return construct_relative_time_format(args, rtf_proto);
    });

    js_define_method(rtf_proto, "format", 2, [](Args args) {
        const RelativeTimeFormatState state = rtf_state_of("format");
        return JsValue::make_string(rtf_join(rtf_arguments_parts(state, args)));
    });

    js_define_method(rtf_proto, "formatToParts", 2, [](Args args) {
        const RelativeTimeFormatState state = rtf_state_of("formatToParts");
        const std::vector<RtfPart> parts = rtf_arguments_parts(state, args);
        std::vector<JsValue> elements;
        JsValue element = JsValue::make_undefined();
        ListWalkRoots roots({&element}, {&elements});
        elements.reserve(parts.size());
        for (const RtfPart& part : parts) {
            element = JsValue::make_object();
            element.define_property("type", JsValue::make_string(part.type), PropertyMap::Default);
            element.define_property("value", JsValue::make_string(part.value), PropertyMap::Default);
            if (part.unit >= 0) {
                element.define_property("unit", JsValue::make_string(kRtfUnits[part.unit]), PropertyMap::Default);
            }
            elements.push_back(element);
        }
        return JsValue::make_array(elements);
    });

    js_define_method(rtf_proto, "resolvedOptions", 0, [](Args) {
        static const char* styles[] = {"long", "short", "narrow"};
        static const char* numerics[] = {"always", "auto"};
        const RelativeTimeFormatState state = rtf_state_of("resolvedOptions");
        JsValue out = JsValue::make_object();
        out.define_property("locale", JsValue::make_string(state.locale), PropertyMap::Default);
        out.define_property("style", JsValue::make_string(styles[static_cast<int>(state.style)]), PropertyMap::Default);
        out.define_property("numeric", JsValue::make_string(numerics[static_cast<int>(state.numeric)]), PropertyMap::Default);
        out.define_property("numberingSystem", JsValue::make_string("latn"), PropertyMap::Default);
        return out;
    });

    rtf_proto->properties.entry("@@\x01toStringTag").second = JsValue::make_string("Intl.RelativeTimeFormat");
    rtf_proto->properties.entry("@@\x01toStringTag").flags = PropertyMap::Configurable;
    js_define_hidden(rtf_proto, "constructor", rtf_constructor);
    rtf_constructor.define_property("prototype", JsValue::make_object(rtf_proto), 0);
    // ---- Intl.DisplayNames --------------------------------------------------
    JsObject* display_proto = Heap::default_heap().allocate_object();
    display_proto->prototype = intrinsics.object_proto;
    intrinsics.intl_displaynames_proto = display_proto;
    JsValue display_constructor = js_make_native("DisplayNames", 2, [display_proto](Args args) {
        return construct_display_names(args, display_proto);
    });

    js_define_hidden(display_proto, "constructor", display_constructor);
    display_constructor.define_property("prototype", JsValue::make_object(display_proto), 0);

    js_define_method(display_proto, "resolvedOptions", 0, [](Args) {
        const DisplayNamesState* state = display_names_of("resolvedOptions");
        JsValue out = JsValue::make_object();
        out.define_property("locale", JsValue::make_string(state->locale), PropertyMap::Default);
        out.define_property("style", JsValue::make_string(state->style), PropertyMap::Default);
        out.define_property("type", JsValue::make_string(state->type), PropertyMap::Default);
        out.define_property("fallback", JsValue::make_string(state->fallback), PropertyMap::Default);
        if (state->type == "language") {
            out.define_property("languageDisplay", JsValue::make_string(state->language_display),
                                PropertyMap::Default);
        }
        return out;
    });

    js_define_method(display_proto, "of", 1, [](Args args) {
        const DisplayNamesState state = *display_names_of("of");
        const JsValue arg = args.empty() ? JsValue::make_undefined() : args[0];
        if (arg.is_undefined()) js_throw_range_error("invalid_argument");
        const std::string written = js_to_string(arg);
        if (!display_code_well_formed(state, written)) js_throw_range_error("invalid_argument");
        const std::string code = display_code_as_written(state, written);
        if (const char* name = display_name_for(state, code)) return JsValue::make_string(name);
        if (state.fallback == "none") return JsValue::make_undefined();
        return JsValue::make_string(written);
    });

    display_proto->properties.entry("@@\x01toStringTag").second = JsValue::make_string("Intl.DisplayNames");
    display_proto->properties.entry("@@\x01toStringTag").flags = PropertyMap::Configurable;
    js_define_method(display_constructor, "supportedLocalesOf", 1, [](Args args) {
        read_list_matcher_option(args.size() > 1 ? args[1] : JsValue::make_undefined(),
                                 "Intl.DisplayNames.supportedLocalesOf", true);
        std::vector<std::string> supported;
        for (const std::string& tag : canonical_locales(args.empty() ? JsValue::make_undefined() : args[0])) {
            if (list_locale_supported(tag)) supported.push_back(tag);
        }
        return string_array(supported);
    });

    // ---- Intl --------------------------------------------------------------
    JsValue intl = JsValue::make_object(Heap::default_heap().allocate_object());
    intl.define_property("NumberFormat", constructor, PropertyMap::Default);
    intl.define_property("DateTimeFormat", date_constructor, PropertyMap::Default);
    intl.define_property("ListFormat", list_constructor, PropertyMap::Hidden);
    intl.define_property("Segmenter", segmenter_constructor, PropertyMap::Hidden);
    intl.define_property("RelativeTimeFormat", rtf_constructor, PropertyMap::Hidden);
    intl.define_property("PluralRules", plural_constructor, PropertyMap::Hidden);
    intl.define_property("Collator", collator_constructor, PropertyMap::Hidden);
    intl.define_property("DisplayNames", display_constructor, PropertyMap::Hidden);
    js_define_method(intl, "getCanonicalLocales", 1, [](Args args) {
        return string_array(canonical_locales(args.empty() ? JsValue::make_undefined() : args[0]));
    });
    intl.define_property("@@\x01toStringTag", JsValue::make_string("Intl"), PropertyMap::Configurable);
    global.define("Intl", intl);
}

} // namespace litebird
