# The rest of `Intl`

`Intl` reached script in [Phase 1311](../phases/1311-intl-answers-a-number-the-way-the-browser-does.md)
as a namespace holding one constructor and one function: `Intl.NumberFormat`
for `decimal`, `percent` and `currency` over four locale patterns (`en-US`,
`en-GB`, `fr-FR`, `de-DE`), and `Intl.getCanonicalLocales`. That is the piece
whose answers Node v22.22.3 could grade one string at a time. It is not `Intl`.
[Phase 1321](../phases/1321-intl-datetimeformat-answers-a-date-the-way-the-browser-does.md)
added `Intl.DateTimeFormat` with `dateStyle`/`timeStyle`, `formatToParts`,
`resolvedOptions` and `supportedLocalesOf` over the same four locales, and
[phase 1354](../phases/1354-intl-datetimeformat-at-the-ends-of-a-date-s-range.md)
took the three answers its trial left: the proleptic year, the clip bounds and
`en-GB`'s `Sept`, and
[phase 1364](../phases/1364-the-component-options-answer-their-own-patterns.md)
the component options — `weekday`, `era`, `year`, `month`, `day`, `hour`,
`minute`, `second` and `timeZoneName` — which 1321 refused.

**Still open:** all of the following, and each stands on its own:

- **The rest of the component options on `Intl.DateTimeFormat`** — done in
  [phase 1364](../phases/1364-the-component-options-answer-their-own-patterns.md)
  for `weekday`, `era`, `year`, `month` (all five widths), `day`, `hour`,
  `minute`, `second` and `timeZoneName` (`short`/`long`), over CLDR's available
  formats for the four locales. What that phase still refuses, each by name:
  `dayPeriod` (`in the morning`), `fractionalSecondDigits`, `hourCycle`, the
  `shortOffset`/`longOffset`/`shortGeneric`/`longGeneric` zone names,`hour12`
  against a `timeStyle`, and a field set it has no pattern for (its
  `RangeError` names the set). The `-u-fw-` first-day-of-week and a locale's
  other hour cycles are the work left here.
- **The time-zone database** — `DateTimeFormat` answers `UTC` and the process's
  own zone, and a `RangeError` for anything else, because this engine has only
  the C library's offsets (the same limit Phase 615 names). `America/New_York`
  on a January date needs IANA's rules, not an offset.
- **`hour12` where it disagrees with a `timeStyle`**, other calendars
  (`-u-ca-buddhist`, `japanese`, `islamic`), and a fifth locale's patterns.
- **What a date prints before year 1** — done in
  [phase 1354](../phases/1354-intl-datetimeformat-at-the-ends-of-a-date-s-range.md):
  the proleptic year (`1 - year` at and before year 0, so `-8.64e15` is
  `April 20, 271822`), the ±8.64e15 `TimeClip` bounds as a `RangeError`, and
  `en-GB`'s `Sept`. The era (`G`/`GGGG`, so that `1 BC` can be printed) landed
  with the component options in
  [phase 1364](../phases/1364-the-component-options-answer-their-own-patterns.md);
  no `dateStyle` pattern carries it.
- **`formatRange` and `formatRangeToParts`** — the last two names the
  prototype lacks. `formatToParts` landed in
  [phase 1795](../phases/1795-the-parts-a-number-is-written-in.md)
  ([finding 1795](../findings/1795-the-parts-were-all-there-and-the-list-was-not.md)):
  every part of a number the engine prints, named as ECMA-402 names it, over the
  four locales and all three notations, with the compact pattern's separator as
  its own `literal` and a compact percent sign typed `unit` because both
  references type it so; it had existed on `DateTimeFormat` since phase 1321.
- **Notation** (`scientific`, `engineering`, `compact`), **significant
  digits**, **`unit`** and **`currencySign`**, and the four 2023 rounding
  options **`roundingMode`/`roundingIncrement`/`roundingPriority`/
  `trailingZeroDisplay`** — the last four are done in
  [phase 1802](../phases/1802-the-four-rounding-options-round.md); `unit` and
  `currencySign` are still options Phase 1311 reads and ignores. **`signDisplay` is implemented
  in Phase 1360**, including negative zero after rounding and non-finite values.
  **`scientific` and `engineering` notation and the two significant-digit
  options are implemented in [phase 1678](../phases/1678-the-notation-a-number-names.md)**
  ([finding 1678](../findings/1678-the-notation-was-read-and-ignored.md)): the
  mantissa carries the fraction digits, the significant digits are ECMA-402
  1.5's ToRawPrecision, the BigInt door answers both, and `resolvedOptions()`
  reports `notation` and the significant pair. **`compact` notation landed in
  [phase 1750](../phases/1750-the-compact-form-of-a-number.md)**
  ([finding 1750](../findings/1750-compact-was-standard-under-another-name.md)):
  CLDR's short and long patterns for the four locales over the magnitudes 10^3
  to 10^14, ECMA-402 1.5's `morePrecision` rounding (fraction digits none,
  significant digits two, the finer kept), `min2` grouping (`1000T`, `10,000T`),
  `compactDisplay` and both rounding pairs in `resolvedOptions()`, and
  `useGrouping` in its four values. That phase also mended a crash Phase 1678
  left in `precision_split` (`{maximumSignificantDigits: 2}.format(9.99)`).
  What is left here: no compact pattern is carried above 10^14 (the last one is
  reused, as the browser reuses it). The four 2023 rounding options that phase
  left refused by name land in
  [phase 1802](../phases/1802-the-four-rounding-options-round.md), which also
  gives the compact form its `stripIfInteger`. One measured
  disagreement is written down there: Chromium 158 drops a currency's own
  fraction digits under an exponential notation (`€1.235E4`) where Node
  v22.22.3 keeps them (`€1.23E4`), and the engine follows the browser.
- **Locale negotiation** — `localeMatcher: "best fit"`, the lookup beyond a
  language's default, and the Unicode extension keywords (`-u-nu-…`,
  `-u-ca-…`) that this phase carries as text. A fifth locale's pattern is a
  measurement against the reference, not a table entry.
- **`Intl.Segmenter`**'s Han, Hiragana and Hangul *words* — the dictionary
  that joins them is data the engine does not carry, so they stay possible-word
  boundaries (`grapheme` is phase 1442's, `word` is phase 1551's, and
  `sentence` landed in [phase 1578](../phases/1578-intl-segmenter-segments-sentences.md)
  over Unicode's own `Sentence_Break` table: 512/512 of
  `SentenceBreakTest.txt`, 40/40 strings against Node's ICU) —
  **`Intl.RelativeTimeFormat`**, **`Intl.DurationFormat`**. (**`Intl.ListFormat`**
  landed in [phase 1384](../phases/1384-intl-listformat.md) over the same four
  locale patterns, and **`Intl.PluralRules`** in
  [phase 1391](../phases/1391-intl-pluralrules-answers-a-numbers-category.md):
  both types and the plural ranges, six number-rounding options refused by
  name, and CLDR's operands answered where ICU approximates past 18
  significant digits. **`Intl.Collator`** landed in
  [phase 1427](../phases/1427-intl-collator-compares-the-way-its-options-say.md),
  over the UCA 17.0 root collation Phase 60 landed: the five options, the
  requested tag's `-u-kf-` and `-u-kn-` keywords, `compare` as the accessor
  ECMA-402 makes it, and a `-u-co-` keyword refused by name because the engine
  carries no tailoring. **`Intl.DisplayNames`** landed in
  [phase 1486](../phases/1486-intl-displaynames-answers-a-code-in-words.md):
  the six types, the three styles (`narrow` as ICU redirects it), `fallback`
  and `languageDisplay`, over a 544-row table of names read out of Node.
  **`Intl.Segmenter`** landed in
  [phase 1442](../phases/1442-intl-segmenter.md) for `granularity:
  "grapheme"` and [phase 1551](../phases/1551-intl-segmenter-segments-words.md)
  added `"word"`; `"sentence"` still throws a RangeError.
  **`Intl.RelativeTimeFormat`** landed in
  [phase 1507](../phases/1507-intl-relativetimeformat.md) for `en` and
  `en-US` only: the three styles, numeric `auto`, and the rounding ICU
  uses for this pattern. `en-GB` followed in [phase 1568](../phases/1568-intl-relativetimeformat-en-gb.md),
  and `de` and `de-DE` in [phase 1600](../phases/1600-intl-relativetimeformat-de.md).
  `fr` and `fr-FR` landed in [phase 1628](../phases/1628-intl-relativetimeformat-fr.md),
  including French patterns, narrow signs, spacing and plural operands; `ja`
  and `ja-JP` landed in [phase 1730](../phases/1730-intl-relativetimeformat-ja.md),
  with Japanese unit words, the auto words (`今`, `1 分以内`, `一昨日`,
  `先週`, `前四半期`, `今年`), the narrow style's missing space and `前`/`後`
  suffixes. `supportedLocalesOf` remains open.
- **A number at the ends of the range**, found by Phase 1750's fuzz of the
  compact formatters and outside their path: `style: "percent"` scales by 100 as
  a `double`, so `1e308` is `∞%` where Chromium 158 writes its 309 digits, and
  `5e-324` loses the browser's last digit; and `Intl.PluralRules`'s French rule
  puts a whole million at 10^18 in `many` where Chromium puts it in `one`, which
  a French `compactDisplay: "long"` form above 10^14 shows as `billions` against
  `billion` ([phase 1750](../phases/1750-the-compact-form-of-a-number.md),
  [finding 1750](../findings/1750-compact-was-standard-under-another-name.md)).
- **One digit option named without its pair is refused**, found by phase 1795's
  fuzz and outside its code path: `{style: "percent", minimumFractionDigits: 2}`
  of `0.1234` is a `RangeError` here (`Value minimumFractionDigits is greater
  than maximumFractionDigits`) where Chromium 158 and Node v22.22.3 both accept
  it and answer `12,34 %`; so is `{style: "currency", maximumFractionDigits: 0}`
  of `1234` (`€1,234` in both) and `{minimumFractionDigits: 5}` of `1.5`
  (`1.50000` in both). ECMA-402 1.5's SetNumberFormatDigitOptions takes
  `max(mnfd, default maximum)` and `min(mxfd, default minimum)` when only one is
  named, and this engine compares the given one against the other's default.
- **A compact form under `style: "currency"` writes the long word** where both
  references write the short one: `{notation: "compact", compactDisplay: "long",
  style: "currency", currency: "EUR"}` of `1234` is `1,2 Tausend €` here and
  `1234 €` in Chromium 158 and Node v22.22.3 (`$1.2K` for `en-US`, where the
  engine writes `$1.2 thousand`). ICU builds its currency compact pattern from
  the short forms whatever `compactDisplay` says. 189 lines of phase 1795's fuzz
  are this one.
- **A compact value that rounds to zero keeps its minus under
  `signDisplay: "negative"`**: `{notation: "compact", maximumFractionDigits: 0}`
  of `-0.4` is `-0` here and `0` in both references, which read the sign off the
  rounded value. The standard notation already reads it that way; only the
  compact path decides it from the value before the rounding.
- **`Number.prototype.toLocaleString`, `BigInt.prototype.toLocaleString`,
  `Date.prototype.toLocale{,Date,Time}String`, and `Array` / `%TypedArray%`
  `toLocaleString` 2-arg forwarding** — done in
  [phase 1400](../phases/1400-tolocalestring-routes-through-intl.md) over the
  four locale patterns (with `Intl.NumberFormat` `ToNumeric` exact `BigInt`
  formatting and ECMA-402 §11.1.1 `ToDateTimeOptions`); remaining
  `intl402/Number` (1/7) and `intl402/BigInt` (3/11) failures require
  **significant digits** (`maximumSignificantDigits`), listed above.

## Files

`src/js/BuiltinsIntl.cpp`, `include/litebird/js/BuiltinsIntl.hpp`,
`src/js/BuiltinsNumber.cpp`, `src/js/BuiltinsBigInt.cpp`,
`src/js/BuiltinsDate.cpp`, `src/js/BuiltinsArray.cpp`, `src/js/TypedArray.cpp`,
`tests/suites/1311-intl-numberformat.cpp`,
`tests/suites/1321-intl-datetimeformat.cpp`,
`tests/suites/1354-intl-datetimeformat-bce-years-and-clip-bounds.cpp`,
`tests/suites/1364-component-options-answer-their-own-patterns.cpp`,
`tests/suites/1400-tolocalestring-routes-through-intl.cpp`

## Described in

[Phase 1311](../phases/1311-intl-answers-a-number-the-way-the-browser-does.md),
[finding 1311](../findings/1311-intl-was-not-a-name-a-script-knew.md),
[phase 1321](../phases/1321-intl-datetimeformat-answers-a-date-the-way-the-browser-does.md),
[finding 1321](../findings/1321-the-date-a-page-had-to-assemble-itself.md),
[phase 1354](../phases/1354-intl-datetimeformat-at-the-ends-of-a-date-s-range.md),
[finding 1354](../findings/1354-a-year-before-one-had-no-way-to-be-written.md),
[phase 1384](../phases/1384-intl-listformat.md),
[finding 1384](../findings/1384-intl-listformat.md),
[phase 1400](../phases/1400-tolocalestring-routes-through-intl.md),
[finding 1400](../findings/1400-tolocalestring-bypassed-intl.md);
ECMA-402 §6.2 (canonicalization), §9 (`LookupMatcher`), §11.1.1 (`ToDateTimeOptions`), §14 (`ListFormat`), §16 (`NumberFormat`), §19 (`toLocaleString`);
`ROADMAP.md` Wave 2 row 10 (`Unicode / Intl`).

## Note

Start with `DateTimeFormat`, and start by recording: run a matrix of
`new Intl.DateTimeFormat(locale, options).format(date)` through Node v22.22.3
and write the answers into a suite before the implementation, the way
`tests/suites/1311-intl-numberformat.cpp` was written. The four number
patterns here were read that way, and two of them (`1.005` -> `1.01`, `US$`
in `en-GB`) are answers a reading of CLDR gets wrong.

- **A requested locale is answered as it was asked** — since
  [phase 1677](../phases/1677-a-requested-locale-is-answered-as-it-was-asked.md)
  one `BestAvailableLocale` over the tags the engine carries serves every
  `Intl` object, so `en` is `en` and `en-ZZ` is `en` where both used to be
  `en-US`; `fr-CA` is answered as itself and formatted from `fr-FR`'s data,
  which is the one tag whose patterns are still missing.
