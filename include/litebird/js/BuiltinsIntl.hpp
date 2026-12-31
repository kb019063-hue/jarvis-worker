#pragma once

namespace litebird {

class JsEnvironment;
class JsValue;

enum class DateLocaleMode {
    AnyAll,
    DateOnly,
    TimeOnly,
};

/// `Intl`, a deliberately bounded subset (Phase 1311, extended by 1321, 1354,
/// 1360, 1364, 1384, 1391, 1400, 1427, 1486, 1507, 1568, 1600, 1628 and 1730).
///
/// Here: `Intl.getCanonicalLocales`, `Intl.NumberFormat` (`decimal`, `percent`,
/// `currency`, all five `signDisplay` modes, Number and BigInt),
/// `Intl.DateTimeFormat` (`dateStyle`/`timeStyle`, the component options,
/// `formatToParts`), `Intl.ListFormat`, `Intl.PluralRules` (cardinal and
/// ordinal categories, and ranges), `Intl.Collator` (the five options and
/// the `-u-kf-`/`-u-kn-` keywords over the UCA 17.0 root collation) and
/// `Intl.DisplayNames` (six types, three styles), each with
/// `supportedLocalesOf` and `resolvedOptions`, plus `toLocaleString` routing
/// for `Number`, `BigInt`, and `Date` over the four locale patterns this
/// engine carries (`en-US`, `en-GB`, `fr-FR`, `de-DE`). `Intl.Segmenter` is
/// here with all three granularities: `grapheme` (Phase 1442), `word` (Phase
/// 1551) and `sentence` (Phase 1578, over Unicode's own `Sentence_Break` table
/// and graded by `make sentence-conformance`). `Intl.RelativeTimeFormat` has
/// three styles, `auto` and `formatToParts` for `en`, `en-US`, `en-GB`, `de`,
/// `de-DE`, `fr`, `fr-FR`, `ja` and `ja-JP`; its `supportedLocalesOf` remains
/// absent. Not
/// here, and named as open in `docs/tasks/1311-the-rest-of-intl.md`:
/// `DurationFormat`, `formatRange` for dates, notation, significant digits,
/// `unit` and `currencySign`, locale negotiation beyond an exact language
/// match, and ICU's collation tailorings. No CLDR data of its own is carried:
/// the separators, the currency placement, the four percent gaps, the date
/// patterns and the plural rules are the ones Node v22.22.3 answers for those
/// four locales, pinned in the suites.
void install_intl_builtins(JsEnvironment& global);

/// Formats a Number or BigInt value via `Intl.NumberFormat(locales, options)`.
JsValue intl_to_locale_string_number(const JsValue& value, const JsValue& locales, const JsValue& options);

/// Formats a finite Date epoch millisecond timestamp via `ToDateTimeOptions`
/// and `Intl.DateTimeFormat(locales, options)`.
JsValue intl_to_locale_string_date(double time_ms, const JsValue& locales, const JsValue& options,
                                   DateLocaleMode mode);

} // namespace litebird
