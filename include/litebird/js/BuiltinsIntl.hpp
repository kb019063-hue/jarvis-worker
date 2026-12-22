#pragma once

namespace litebird {

class JsEnvironment;

/// `Intl`, a deliberately bounded subset (Phase 1311).
///
/// `Intl.getCanonicalLocales`, `Intl.NumberFormat` with the `decimal`,
/// `percent` and `currency` styles for the four locale patterns this engine
/// carries (`en-US`, `en-GB`, `fr-FR`, `de-DE`), `supportedLocalesOf`,
/// `resolvedOptions` and `format`. Not here, and named as open in
/// `docs/tasks/1311-the-rest-of-intl.md`: `DateTimeFormat`, `Collator`,
/// `PluralRules`, `Segmenter`, `DisplayNames`, `ListFormat`, `RelativeTimeFormat`,
/// `formatToParts`, `formatRange`, notation, significant digits, `signDisplay`,
/// locale negotiation beyond an exact language match, and the Unicode extension
/// keywords. No CLDR data of its own is carried: the separators, the currency
/// placement and the four percent gaps below are the ones Node v22.22.3 answers
/// for those four locales, pinned in the suite.
void install_intl_builtins(JsEnvironment& global);

} // namespace litebird
