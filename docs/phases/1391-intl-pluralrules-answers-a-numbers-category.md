# Phase 1391: `Intl.PluralRules` answers a number's category

Row: this phase continues [`docs/tasks/1311-the-rest-of-intl.md`](../tasks/1311-the-rest-of-intl.md)
and Wave 2 row 10 of [`ROADMAP.md`](../../ROADMAP.md) (*Unicode / `Intl`*);
[finding 1391](../findings/1391-the-operands-are-the-number-as-printed.md).

## What was wrong

The engine had `Intl.NumberFormat`, `Intl.DateTimeFormat` and
`Intl.ListFormat`, and no `Intl.PluralRules`. A page asking the question every
`1 item` / `2 items` line asks — which plural category is *this* number in —
got `Intl.PluralRules is not a constructor` and nothing else. Nothing in the
engine knew a locale's plural categories at all: `NumberFormat` has no
`notation: "compact"` and no `unit`, so no internal caller needed them either.

## What changed

`src/js/BuiltinsIntl.cpp` carries CLDR's cardinal and ordinal plural rules for
the four locales, and ICU's plural-range data laid over them:

- **Cardinals.** English and German answer `one` for a bare `1` and `other` for
  everything else. French also answers `one` when the integer part is `0`
  (`0.5` is `one`), and `many` for a whole million and its multiples.
- **Ordinals.** English is `one`/`two`/`few` by the last digit — `21st`, `22nd`,
  `23rd` — except the teens `11`, `12`, `13`. French ordinals are `one` for a
  bare `1`. German has one category and it is `other`.
- **`selectRange`** answers the category a *pair* falls in: English `other` for
  every pair, French `one` only for (`one`, `one`), German `one` for any left
  end beside a `one` right end (`0..1` and `2..1` are `one`, `1..1` is not).
- **The digit options** (`minimumIntegerDigits`, `minimumFractionDigits`,
  `maximumFractionDigits`) are the ones the category is computed over, so
  `{minimumFractionDigits: 1}` moves `select(1)` from `one` to `other`, and a
  minimum widens the maximum unless a smaller one was given (a `RangeError`).
- **The object** is `[[Call]]`-less (`Constructor Intl.PluralRules requires
  'new'`), answers `[object Intl.PluralRules]`, refuses a receiver that is not
  one, refuses a `Symbol` as a number, and reports the locale's language
  (`en`, `fr`, `de`) from `resolvedOptions` — except for the default locale,
  which it keeps whole, as ICU does.

Six options are refused by name rather than read and dropped — a category
computed from a rounding the page asked for and did not get is a wrong answer:
`roundingIncrement`, `roundingMode`, `roundingPriority`, `trailingZeroDisplay`,
`minimumSignificantDigits` and `maximumSignificantDigits`.

## What it was measured with

Node v22.22.3 (ICU with CLDR data), as every `Intl` phase here has been:

- **280 rows**, one per (locale, type, number): four locales, both types, and
  thirty-five numbers — zero and its neighbours, the teens, a million and its
  multiples, fractions, negatives, `NaN`, both infinities, and the ends of the
  range a `double` holds. Every one agrees.
- **58 rows** for `selectRange`, every pair of representative numbers of every
  category in every locale and type. Every one agrees.
- The option rows, the resolved options, and the shape of the object.

`tests/suites/1391-intl-pluralrules-answers-a-numbers-category.cpp` holds all
of it. The full unit suite passes: `./build/test_suite` answers
`All 1219 engine test suites passed successfully!`

## One deliberate divergence

ICU keeps 18 significant digits, and past that it answers from an
approximation: `new Intl.PluralRules('fr-FR').select(1e18)` answers `one`
there, and `1.5e18` answers `many`, though CLDR's operands give `many` and
`many`. This engine evaluates the operands the standard defines, so it answers
`many` for both. The suite's rows stop at `10^17`, where the two agree, and the
three cases past it are asserted against CLDR with the reason written beside
them. `README.md`'s parity line and finding 1391 name it.

## What is still open

- `roundingIncrement`, `roundingMode`, `roundingPriority`, `trailingZeroDisplay`
  and the significant-digit options, which need the number format's rounding
  machinery.
- The order of `resolvedOptions().pluralCategories`: this engine answers CLDR's
  category order (`one`, `two`, `few`, `many`, `other`, filtered), where ICU
  answers its keyword enumeration's order, which is its hash set's and not the
  data's (`fr` cardinals come back `many, one, other` there). The set is the
  same; the suite compares the sorted set and the phase document names it.
- `Intl.Collator`, `Intl.Segmenter`, `Intl.DisplayNames`,
  `Intl.RelativeTimeFormat` and `Intl.DurationFormat`, still the rest of
  `docs/tasks/1311-the-rest-of-intl.md`.
- A fifth locale: the rules are a table of four, as the number and date
  patterns are.
