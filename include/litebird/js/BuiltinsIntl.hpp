#pragma once

namespace litebird {

class JsEnvironment;

/// `Intl`, a deliberately bounded subset (Phase 1311, extended by 1321, 1354,
/// 1360, 1364, 1384, 1391 and 1427).
///
/// Here: `Intl.getCanonicalLocales`, `Intl.NumberFormat` (`decimal`, `percent`,
/// `currency`, all five `signDisplay` modes), `Intl.DateTimeFormat`
/// (`dateStyle`/`timeStyle`, the component options, `formatToParts`),
/// `Intl.ListFormat`, `Intl.PluralRules` (cardinal and ordinal categories, and
/// ranges) and `Intl.Collator` (the five options and the `-u-kf-`/`-u-kn-`
/// keywords over the UCA 17.0 root collation), each with
/// `supportedLocalesOf` and `resolvedOptions`, over the four locale patterns
/// this engine carries (`en-US`, `en-GB`, `fr-FR`, `de-DE`). Not here, and
/// named as open in `docs/tasks/1311-the-rest-of-intl.md`: `Segmenter`,
/// `DisplayNames`, `RelativeTimeFormat`, `DurationFormat`, `formatRange` for
/// dates, notation, significant digits, `unit` and `currencySign`, locale
/// negotiation beyond an exact language match, and ICU's collation
/// tailorings. No CLDR data of its own is carried: the separators, the currency
/// placement, the four percent gaps, the date patterns and the plural rules
/// are the ones Node v22.22.3 answers for those four locales, pinned in the
/// suites.
void install_intl_builtins(JsEnvironment& global);

} // namespace litebird
