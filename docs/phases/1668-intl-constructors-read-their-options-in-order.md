# Phase 1668: the Intl constructors read their options in order

([finding 1668](../findings/1668-the-intl-constructors-read-their-options-out-of-order.md))

## What was wrong

ECMA-402 gives every Intl constructor a fixed order for reading its
options object: `GetOptionsObject` first (the `localeMatcher` read),
then each remaining option with `GetOption` in a named sequence, each
read propagating its own abrupt completion before the next begins.
The order is observable — every read is a `[[Get]]` whose getter can
throw, log, or mutate — and each read validates its own value. In
`src/js/BuiltinsIntl.cpp` none of the five built constructors followed
its sequence. Measured on the claim base (`21b231cea`) with recording
getters:

- `NumberFormat` read `localeMatcher, style, useGrouping,
  minimumIntegerDigits, minimumFractionDigits, maximumFractionDigits,
  signDisplay` and stopped. `numberingSystem`, `currency`,
  `currencyDisplay`, `currencySign`, `unit`, `unitDisplay`,
  `notation`, both significant-digit options, all three rounding
  options, `trailingZeroDisplay` and `compactDisplay` were never read:
  their getters never fired, and `{maximumSignificantDigits: null}`
  was silently accepted where the standard throws RangeError.
- `PluralRules`, `RelativeTimeFormat` and `Segmenter` never read
  `localeMatcher` at all, so a throwing `localeMatcher` getter was not
  propagated (RelativeTimeFormat read `style` first, Segmenter read
  `granularity` first). PluralRules also read `maximumFractionDigits`
  twice (once to test presence, once to convert).
- `DateTimeFormat` read `hour12` where `calendar` and
  `numberingSystem` belong, and never read either.

Twelve pinned test262 files name exactly this mechanism (the
read-order and throwing-getters files of the five constructors, plus
`BigInt.prototype.toLocaleString/throws-same-exceptions-as-NumberFormat`
on the missing significant-digit validation), and all twelve failed.

## The fix

Each constructor's option reader now performs the standard's reads in
the standard's order, through three small helpers beside
`read_int_option` (`read_enum_option` for string options with value
lists, `read_locale_matcher_option` for the opening read, and
`read_numbering_system_option` with the well-formed grammar
`3*8alphanum *("-" 3*8alphanum)`), plus a value-based split of
`read_int_option` so PluralRules reads `maximumFractionDigits` once.

- **NumberFormat** reads all twenty-one options in sequence:
  `localeMatcher`, `numberingSystem` (validated), `style`, then the
  currency/unit block unconditionally as `SetNumberFormatUnitOptions`
  reads it (`currency` required only under style currency, as before;
  `currencyDisplay`/`currencySign` enum-validated), `notation`
  (standard, scientific, engineering, compact), the digit options
  (fractions as before; significant digits now range-checked 1..21,
  `roundingIncrement` read and coerced, `roundingMode`,
  `roundingPriority`, `trailingZeroDisplay` enum-validated), then
  `compactDisplay`, `useGrouping` (moved from third position to its
  standard one) and `signDisplay`.
- **PluralRules** gains the `localeMatcher` opening read and the
  `notation`/`compactDisplay` reads after `type`; its refusal of the
  six rounding options moves from the head of the reader to their
  standard positions after the fraction digits, refusal message
  unchanged.
- **RelativeTimeFormat** and **Segmenter** gain the `localeMatcher`
  read (Segmenter ahead of `granularity`; RelativeTimeFormat also
  gains the `numberingSystem` read, validated).
- **DateTimeFormat** reads `calendar` and `numberingSystem` between
  `localeMatcher` and everything else.

What the reads feed is unchanged: the values newly validated are
dropped after validation, formatting still runs on the fraction-digit
path, and no resolvedOptions shape moved. One file
(`src/js/BuiltinsIntl.cpp`), no other constructor's behaviour altered
except the order and reach of its reads.

## Evidence

- Suite `1668-intl-constructors-read-their-options-in-order.cpp` pins
  the four recorded sequences (NumberFormat's twenty-one,
  PluralRules' thirteen, DateTimeFormat's four, and the
  RelativeTimeFormat/Segmenter capture orders), localeMatcher
  propagation from all five constructors, and the new validations
  (significant-digit ranges, numbering-system grammar, rounding-mode
  and trailing-zero enums, localeMatcher enums), with the ordinary
  formatting answers as controls. Red on the base, green here.
- test262 at the pinned corpus, two-binary differential over
  `intl402` excluding Temporal (1,327 tests): **587 → 609 pass, 22
  gained, 0 lost**. The twelve claimed files flip, with ten more
  behind them (`options-numberingSystem-invalid` ×3,
  `options-localeMatcher-invalid` ×2, Segmenter's two abrupt-throws
  files, NumberFormat's roundingMode and trailingZeroDisplay
  invalid-value files, and Number's throws-same-exceptions twin). A
  second differential over `built-ins/Number`, `built-ins/BigInt` and
  `built-ins/Date` (1,027 tests) is unchanged in both directions.
- `make test`: all **1414 engine suites + 114 cross-origin checks**
  pass, taken in four stretches cut at the service-worker,
  module-worker and iframe suites (399 + 867 + 2 + 146) because a
  single-process run in this two-core sandbox aborts on
  timing-sensitive worker suites under load, as the base tree does at
  a different one (measured there; each stretch green, and both
  flaky-at-full-load suites green alone and at their stretches'
  heads).

## Still open

Deliberately not this slice, each its own mechanism under task 1311:
the rounding the significant-digit and rounding options ask for is
still not applied when formatting (values are validated, then the
fraction path formats); `roundingIncrement`'s value validation (the
allowed increments and its conflicts with significant digits and
fraction-digit ranges) is read-and-coerced only; `DateTimeFormat`'s
`calendar` is read and let go (no canonicalization or storage), and
its full read-order file still cannot pass while `dayPeriod` and
`fractionalSecondDigits` values are refused outright; PluralRules
still refuses the six rounding options by name, now at their standard
positions; and `notation`/`compactDisplay` are validated but do not
yet reach `resolvedOptions` or the formatter on the constructors that
newly read them.
