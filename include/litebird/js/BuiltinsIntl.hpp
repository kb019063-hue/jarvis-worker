#pragma once

namespace litebird {

class JsEnvironment;
class JsValue;

enum class DateLocaleMode {
    AnyAll,
    DateOnly,
    TimeOnly,
};

/// `Intl`, a deliberately bounded subset (Phases 1311, 1321, 1354, 1360, 1364, 1384).
///
/// `Intl.getCanonicalLocales`, `Intl.NumberFormat` (decimal, percent, currency,
/// `signDisplay`, Number and BigInt), `Intl.DateTimeFormat` (`dateStyle`/`timeStyle`
/// and component options), and `Intl.ListFormat`, plus `toLocaleString` routing
/// for `Number`, `BigInt`, and `Date` over the four locale patterns (`en-US`,
/// `en-GB`, `fr-FR`, `de-DE`). See `docs/tasks/1311-the-rest-of-intl.md` for
/// remaining `Intl` items.
void install_intl_builtins(JsEnvironment& global);

/// Formats a Number or BigInt value via `Intl.NumberFormat(locales, options)`.
JsValue intl_to_locale_string_number(const JsValue& value, const JsValue& locales, const JsValue& options);

/// Formats a finite Date epoch millisecond timestamp via `ToDateTimeOptions`
/// and `Intl.DateTimeFormat(locales, options)`.
JsValue intl_to_locale_string_date(double time_ms, const JsValue& locales, const JsValue& options,
                                   DateLocaleMode mode);

} // namespace litebird
