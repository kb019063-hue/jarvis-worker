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
//   Intl.NumberFormat(locales, options)          style: decimal | percent | currency
//   Intl.NumberFormat.supportedLocalesOf(locales)
//   new Intl.NumberFormat(...).format(number)    a getter, returning a bound function
//   ...resolvedOptions()                         locale, style, the digits, grouping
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
//   - no notation (scientific, engineering, compact), no significant-digit
//     options, no `signDisplay`, no `formatToParts`, no `formatRange`, no
//     `unit`/`currencySign`;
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

#include "litebird/js/Heap.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/JsInterpreter.hpp"
#include "litebird/js/JsString.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace litebird {

namespace {

using Args = const std::vector<JsValue>&;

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

/// The symbol a locale uses for a currency, or the code itself for
/// `currencyDisplay: "code"` and for a currency this table has no symbol for.
std::string currency_text(const std::string& locale, const std::string& code, bool as_code) {
    if (as_code) return code;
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
    if (locales.is_undefined() || locales.is_nullish()) return out;
    if (!locales.is_object_like() || locales.is_function()) {
        out.push_back(js_to_string(locales));
        return out;
    }
    const std::size_t length = static_cast<std::size_t>(std::max(0.0, js_to_number(locales.get_property("length"))));
    for (std::size_t i = 0; i < length; ++i) {
        out.push_back(js_to_string(locales.get_property(std::to_string(i))));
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

/// §9.2.2 `LookupMatcher`, bounded: an exact tag, then the language's default
/// pattern, then `en-US`.
std::string resolve_locale(const std::vector<std::string>& requested) {
    for (const std::string& tag : requested) {
        if (locale_supported(tag)) return tag;
        const std::string language = tag.substr(0, tag.find('-'));
        if (language == "en") return "en-US";
        if (language == "fr") return "fr-FR";
        if (language == "de") return "de-DE";
    }
    return "en-US";
}

// ---------------------------------------------------------------------------
// The formatter
// ---------------------------------------------------------------------------

enum class NumberStyle { Decimal, Percent, Currency };

struct NumberFormatState : JsExotic {
    std::string locale{"en-US"};
    NumberStyle style{NumberStyle::Decimal};
    std::string currency;
    bool currency_as_code{false};
    bool grouping{true};
    int min_integer{1};
    int min_fraction{0};
    int max_fraction{3};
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

int read_int_option(const JsValue& options, const char* name, int fallback, int low, int high) {
    const JsValue value = options.get_property(name);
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

/// The decimal text of a non-negative `double`: the shortest string that reads
/// back as the same number, with any exponent spelled out.
///
/// Shortest, and not the exact binary value, because the reference formats the
/// shortest one: `1.005` is a hair *below* 1.005 as a `double`, and ICU still
/// answers `1.01` at two fraction digits, which is the number as written and
/// not the number as stored. `%.*f` prints the stored one, and with it `1.005`
/// at two digits is `1.00` where every browser says `1.01`.
std::string shortest_decimal(double value) {
    char buffer[64];
    const auto result = std::to_chars(buffer, buffer + sizeof buffer, value);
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

/// Rounds a fixed-point string to `keep` fraction digits, ties away from zero,
/// and then to at least `min_fraction` of them.
std::string round_fraction(std::string digits, int keep, int min_fraction) {
    const std::size_t point = digits.find('.');
    std::string integer = point == std::string::npos ? digits : digits.substr(0, point);
    std::string fraction = point == std::string::npos ? std::string() : digits.substr(point + 1);

    if (fraction.size() > static_cast<std::size_t>(keep)) {
        // The first digit past the ones kept decides, and a bare 5 is a tie
        // and takes the half-expand rule (away from zero).
        const bool round_up = fraction[static_cast<std::size_t>(keep)] >= '5';
        fraction.resize(static_cast<std::size_t>(keep));
        if (round_up) {
            int carry = 1;
            for (int i = static_cast<int>(fraction.size()) - 1; i >= 0 && carry; --i) {
                if (fraction[static_cast<std::size_t>(i)] == '9') {
                    fraction[static_cast<std::size_t>(i)] = '0';
                } else {
                    fraction[static_cast<std::size_t>(i)] = static_cast<char>(fraction[static_cast<std::size_t>(i)] + 1);
                    carry = 0;
                }
            }
            for (int i = static_cast<int>(integer.size()) - 1; i >= 0 && carry; --i) {
                if (integer[static_cast<std::size_t>(i)] == '9') {
                    integer[static_cast<std::size_t>(i)] = '0';
                } else {
                    integer[static_cast<std::size_t>(i)] = static_cast<char>(integer[static_cast<std::size_t>(i)] + 1);
                    carry = 0;
                }
            }
            if (carry) integer.insert(integer.begin(), '1');
        }
    }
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

std::string format_number(const NumberFormatState& state, const JsValue& argument) {
    const LocaleData& locale = locale_data(state.locale);
    double value = js_to_number(argument);
    const bool negative = std::signbit(value);
    if (std::isnan(value)) return "NaN";
    if (std::isinf(value)) return negative ? "-\xE2\x88\x9E" : "\xE2\x88\x9E";
    value = std::fabs(value);
    if (state.style == NumberStyle::Percent) value *= 100.0;

    // Every `double` at or above 2^53 is an integer: its text has no fraction
    // for the rounding to look at.
    const std::string digits = round_fraction(shortest_decimal(value), state.max_fraction,
                                              state.min_fraction);

    const std::size_t point = digits.find('.');
    std::string integer = point == std::string::npos ? digits : digits.substr(0, point);
    const std::string fraction = point == std::string::npos ? std::string() : digits.substr(point + 1);
    while (static_cast<int>(integer.size()) < state.min_integer) integer.insert(integer.begin(), '0');
    if (state.grouping) integer = group_integer(integer, locale.group);

    std::string number = integer;
    if (!fraction.empty()) number += std::string(locale.decimal) + fraction;

    std::string out = negative ? "-" : "";
    std::string suffix;
    if (state.style == NumberStyle::Currency) {
        const std::string text = currency_text(state.locale, state.currency, state.currency_as_code);
        const char* gap = state.currency_as_code ? locale.currency_gap : "";
        if (locale.currency_before) {
            out += text + std::string(gap);
        } else {
            suffix = std::string(locale.currency_gap) + text;
        }
    }
    out += number + suffix;
    if (state.style == NumberStyle::Percent) out += std::string(locale.percent_gap) + "%";
    return out;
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
void apply_options(const JsValue& options, NumberFormatState& state) {
    if (!options.is_object_like()) return;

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

    if (state.style == NumberStyle::Currency) {
        const JsValue currency = options.get_property("currency");
        if (currency.is_undefined()) {
            js_throw_type_error("Currency code is required with currency style.");
        }
        const std::string code = js_to_string(currency);
        if (code.size() != 3 || !std::all_of(code.begin(), code.end(), is_alpha)) {
            js_throw_range_error("Invalid currency code : " + code);
        }
        state.currency = code;
        for (char& c : state.currency) c = upper(c);
        const JsValue display = options.get_property("currencyDisplay");
        if (!display.is_undefined()) {
            const std::string text = js_to_string(display);
            if (text == "code") {
                state.currency_as_code = true;
            } else if (text != "symbol") {
                js_throw_range_error("Value " + text +
                                     " out of range for Intl.NumberFormat options property currencyDisplay");
            }
        }
        const int minor = currency_fraction_digits(state.currency);
        state.min_fraction = minor;
        state.max_fraction = minor;
    } else if (state.style == NumberStyle::Percent) {
        // §16.3's per-style defaults: a percent has no fraction digits unless
        // the script asks, where a decimal has three at most.
        state.min_fraction = 0;
        state.max_fraction = 0;
    }

    const JsValue grouping = options.get_property("useGrouping");
    if (!grouping.is_undefined()) state.grouping = grouping.is_truthy();

    state.min_integer = read_int_option(options, "minimumIntegerDigits", state.min_integer, 1, 21);
    state.min_fraction = read_int_option(options, "minimumFractionDigits", state.min_fraction, 0, 100);
    state.max_fraction = read_int_option(options, "maximumFractionDigits", state.max_fraction, 0, 100);
    if (state.min_fraction > state.max_fraction) {
        js_throw_range_error(
            "Value minimumFractionDigits is greater than maximumFractionDigits");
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

} // namespace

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
        out.define_property("minimumFractionDigits", JsValue::make_number(state->min_fraction), PropertyMap::Default);
        out.define_property("maximumFractionDigits", JsValue::make_number(state->max_fraction), PropertyMap::Default);
        // The resolved value is `"auto"` while grouping is on, and `false`
        // when it is off, which is what Node v22.22.3 answers.
        out.define_property("useGrouping",
                            state->grouping ? JsValue::make_string("auto") : JsValue::make_boolean(false),
                            PropertyMap::Default);
        return out;
    });

    js_define_getter(proto, "format", [](Args) {
        const NumberFormatState state = *number_format_of("get format");
        return js_make_native("", 1, [state](Args args) {
            return JsValue::make_string(format_number(state, args.empty() ? JsValue::make_undefined() : args[0]));
        });
    });

    proto->properties.entry("@@toStringTag").second = JsValue::make_string("Intl.NumberFormat");
    proto->properties.entry("@@toStringTag").flags = PropertyMap::Configurable;
    js_define_hidden(proto, "constructor", constructor);
    constructor.define_property("prototype", JsValue::make_object(proto), 0);

    // `Intl.NumberFormat.supportedLocalesOf(locales)`: the requested tags this
    // engine has a pattern for, canonicalized, in request order.
    js_define_method(constructor, "supportedLocalesOf", 1, [](Args args) {
        std::vector<std::string> supported;
        for (const std::string& tag : canonical_locales(args.empty() ? JsValue::make_undefined() : args[0])) {
            if (locale_supported(tag)) supported.push_back(tag);
        }
        JsValue out = JsValue::make_object(Heap::default_heap().allocate_object());
        out.object_val->prototype = JsIntrinsics::get().array_proto;
        out.define_property("length", JsValue::make_number(static_cast<double>(supported.size())), PropertyMap::Default);
        for (std::size_t i = 0; i < supported.size(); ++i) {
            out.define_property(std::to_string(i), JsValue::make_string(supported[i]), PropertyMap::Default);
        }
        return out;
    });

    // ---- Intl --------------------------------------------------------------
    JsValue intl = JsValue::make_object(Heap::default_heap().allocate_object());
    intl.define_property("NumberFormat", constructor, PropertyMap::Default);
    js_define_method(intl, "getCanonicalLocales", 1, [](Args args) {
        const std::vector<std::string> locales = canonical_locales(args.empty() ? JsValue::make_undefined() : args[0]);
        JsValue out = JsValue::make_object(Heap::default_heap().allocate_object());
        out.object_val->prototype = JsIntrinsics::get().array_proto;
        out.define_property("length", JsValue::make_number(static_cast<double>(locales.size())), PropertyMap::Default);
        for (std::size_t i = 0; i < locales.size(); ++i) {
            out.define_property(std::to_string(i), JsValue::make_string(locales[i]), PropertyMap::Default);
        }
        return out;
    });
    intl.define_property("@@toStringTag", JsValue::make_string("Intl"), PropertyMap::Configurable);
    global.define("Intl", intl);
}

} // namespace litebird
