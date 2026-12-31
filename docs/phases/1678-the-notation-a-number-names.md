# Phase 1678 — the notation a number names

`docs/tasks/1311-the-rest-of-intl.md` has carried the same sentence since Phase
1311: "**Notation** (`scientific`, `engineering`, `compact`), **significant
digits** ... Every one is an option Phase 1311 reads and ignores."
`Intl.NumberFormat` round-tripped those options through `resolvedOptions()` and
formatted the number as if they had not been given, so a page that asked for
`1.235E4`, `12.345E3` or `12,300` was answered `12,345`, `12,345`, `12,345`.

## What the oracle said

Chromium 158.0.0, 10 December 2026, through `tools/watch/chrome.sh`; Node
v22.22.3 answers every line below the same but one, named at the end. "The
engine" is `main`'s answer before the change.

| asked (`en-US`) | Chromium 158 | the engine |
| :--- | :--- | :--- |
| `{notation:'scientific'}.format(12345)` | `1.235E4` | `12,345` |
| `{notation:'scientific'}.format(0.000123)` | `1.23E-4` | `0.000123` |
| `{notation:'scientific'}.format(-0)` | `-0E0` | `-0` |
| `{notation:'engineering'}.format(12345)` | `12.345E3` | `12,345` |
| `{notation:'engineering'}.format(0.000123)` | `123E-6` | `0.000123` |
| `{notation:'scientific',maximumFractionDigits:0}.format(9.9)` | `1E1` | `10` |
| `{maximumSignificantDigits:3}.format(12345.678)` | `12,300` | `12,345.678` |
| `{maximumSignificantDigits:3}.format(0.999999)` | `1` | `1` |
| `{minimumSignificantDigits:3,maximumSignificantDigits:3}.format(1)` | `1.00` | `1` |
| `{maximumSignificantDigits:3}.format(1e-7)` | `0.0000001` | `0.000000001` |
| `{maximumSignificantDigits:22}` | `RangeError` | no error |

`resolvedOptions()` now names the notation in every case, and the significant
digits in place of the fraction digits when they were asked for — the same
keys, in the same order, as Chromium's, except the four 2023 rounding keys
(`roundingIncrement`, `roundingMode`, `roundingPriority`, `trailingZeroDisplay`)
this engine still does not report.

## What changed

`src/js/BuiltinsIntl.cpp`, in the number formatter and nowhere else:

- `Notation` (`standard`, `scientific`, `engineering`) and the significant-digit
  pair in `NumberFormatState`; `apply_options` answers `notation` where main already read it, ahead of
  the currency branch (that branch's default fraction digits depend on it),
  and reads
  `minimumSignificantDigits`/`maximumSignificantDigits` with the browser's two
  messages.
- The digits are one structure now (`RawDigits`: the digit string and where its
  point sits), and three functions on top of it: `round_at` (so many digits, half
  away from zero, a carry moving the point), `precision_split` (ECMA-402 1.5's
  **ToRawPrecision**, whose fraction is stripped of its trailing zeros and then
  padded so `min_sig` significant digits are written — which is why
  `{minimumSignificantDigits:3,maximumSignificantDigits:3}` of `1e-7` is
  `0.000000100`) and `exponent_split` (**scientific** keeps one integer digit,
  **engineering** one to three, and the exponent follows the mantissa).
- The BigInt door answers the same two options.
- `resolvedOptions()` reports `notation`, and the significant digits in place of
  the fraction pair when they round.

## What is measured, and by what

`tests/suites/1678-notation-and-significant-digits.cpp`: one assert holding 75
lines, every one of them Chromium 158.0.0's own output for the page and script
of the phase — 30 exponential cases (both notations, zero, `-0`, negative
exponents, `1e21`, the carry past nine, grouping, three locales, percent and
currency styles, `∞` and `NaN`), 37 significant-digit cases (the trailing zeros
of `min_sig`, the zeros of a value below one, `min_integer` padding over
significant digits, currency and percent, the three `RangeError`s), and the
`resolvedOptions()` keys of three formatters.

Before the phase the suite fails at its first line (`12,345`); after it,
`make suite SUITE=tests/suites/1678-notation-and-significant-digits.cpp` passes,
and so does `make test`.

## Where the browser and Node disagree

One line of the phase's page reads differently in the two references:
`{notation:'scientific', style:'currency', currency:'EUR'}.format(12345)` is
`€1.235E4` in Chromium 158 and `€1.23E4` in Node v22.22.3, and the resolved
options are `0`/`3` against the currency's `2`/`2`. ECMA-402 1.5 gives the
currency's digits; the browser does not, and the browser is the reference this
engine is held to, so `€1.235E4` is what this engine answers. The suite pins the
browser's line.

## Still open

- **`notation: "compact"`** is read and answers standard notation (`1,234` where
  the browser writes `1.2K`, or `1.2 thousand` with `compactDisplay: "long"`).
  Its three widths are CLDR patterns per locale, and this engine carries none of
  them; the task file keeps it.
- **The 2023 rounding options** (`roundingIncrement`, `roundingMode`,
  `roundingPriority`, `trailingZeroDisplay`) are still refused by name, and are
  the four keys `resolvedOptions()` does not report.
- `formatToParts`, `formatRange`, `unit` and `currencySign` are untouched.
