# The rest of `Intl`

`Intl` reached script in [Phase 1311](../phases/1311-intl-answers-a-number-the-way-the-browser-does.md)
as a namespace holding one constructor and one function: `Intl.NumberFormat`
for `decimal`, `percent` and `currency` over four locale patterns (`en-US`,
`en-GB`, `fr-FR`, `de-DE`), and `Intl.getCanonicalLocales`. That is the piece
whose answers Node v22.22.3 could grade one string at a time. It is not `Intl`.

**Still open:** all of the following, and each stands on its own:

- **`Intl.DateTimeFormat`** — the one a page asks for next, and the largest:
  CLDR date/time skeletons, `weekday`/`year`/`month`/`day`/`hour`/`minute`/
  `second`/`timeZoneName`, `dateStyle`/`timeStyle`, the time-zone database
  (this engine has only the C library's offsets, the same limit Phase 615
  names), and `formatToParts`. Node v22.22.3 is the oracle, as it was here.
- **`formatToParts` and `formatRange`** on the constructor this phase added.
- **Notation** (`scientific`, `engineering`, `compact`), **significant
  digits**, **`signDisplay`**, **`unit`** and **`currencySign`**, and
  **`roundingIncrement`/`roundingPriority`/`trailingZeroDisplay`**. Every one
  is an option this phase reads and ignores.
- **Locale negotiation** — `localeMatcher: "best fit"`, the lookup beyond a
  language's default, and the Unicode extension keywords (`-u-nu-…`,
  `-u-ca-…`) that this phase carries as text. A fifth locale's pattern is a
  measurement against the reference, not a table entry.
- **`Intl.Collator`**, **`Intl.PluralRules`**, **`Intl.Segmenter`**,
  **`Intl.DisplayNames`**, **`Intl.ListFormat`**,
  **`Intl.RelativeTimeFormat`**, **`Intl.DurationFormat`**.
- **`Number.prototype.toLocaleString`, `Date.prototype.toLocaleString` and
  `toLocaleDateString`** have their own English-shaped answers today; they
  should route through this namespace once `DateTimeFormat` exists.

## Files

`src/js/BuiltinsIntl.cpp`, `include/litebird/js/BuiltinsIntl.hpp`,
`tests/suites/1311-intl-numberformat.cpp`

## Described in

[Phase 1311](../phases/1311-intl-answers-a-number-the-way-the-browser-does.md),
[finding 1311](../findings/1311-intl-was-not-a-name-a-script-knew.md);
ECMA-402 §6.2 (canonicalization), §9 (`LookupMatcher`), §16 (`NumberFormat`);
`ROADMAP.md` Wave 2 row 10 (`Unicode / Intl`).

## Note

Start with `DateTimeFormat`, and start by recording: run a matrix of
`new Intl.DateTimeFormat(locale, options).format(date)` through Node v22.22.3
and write the answers into a suite before the implementation, the way
`tests/suites/1311-intl-numberformat.cpp` was written. The four number
patterns here were read that way, and two of them (`1.005` -> `1.01`, `US$`
in `en-GB`) are answers a reading of CLDR gets wrong.
