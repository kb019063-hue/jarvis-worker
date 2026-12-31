# Finding 1678 — the notation was read and never answered

## What was asked

`docs/tasks/1311-the-rest-of-intl.md`'s "Still open" list, first item after the
date formats: "**Notation** (`scientific`, `engineering`, `compact`),
**significant digits** ... Every one is an option Phase 1311 reads and ignores."
The task file said so because Phase 1311's `apply_options` validated `style`,
`currency` and `currencyDisplay`, read `signDisplay` (Phase 1360 answered that
one), and otherwise formatted the value at a fixed fraction-digit rounding —
nothing in the formatter had a place for a digit string that is not a plain
fixed-point number.

## What the oracle said

Chromium 158.0.0, 10 December 2026, `tools/watch/chrome.sh`, and Node
v22.22.3 on the same script:

    {notation:'scientific'}.format(12345)       Chromium 1.235E4   engine 12,345
    {notation:'engineering'}.format(0.000123)   Chromium 123E-6    engine 0.000123
    {notation:'scientific'}.format(-0)          Chromium -0E0      engine -0
    {maximumSignificantDigits:3}.format(12345.678)  Chromium 12,300  engine 12,345.678
    {minimumSignificantDigits:3,maximumSignificantDigits:3}.format(1)  1.00   1
    {maximumSignificantDigits:3}.format(1e-7)    Chromium 0.0000001 engine 0.000000001
    {maximumSignificantDigits:22}                Chromium RangeError engine no error

## What the oracle found

Three rules, none of them about where a digit lands but about *which* digits
there are:

- **`notation` writes a mantissa and an exponent.** `scientific` keeps one
  integer digit and `engineering` one to three, and the exponent follows what is
  left — `12345` is `1.235E4` or `12.345E3` — and the fraction of the mantissa
  is rounded at the fraction digits the options asked for, not at the number's.
  That is why `9.9` at no fraction digits is `1E1` and not `10E0`: the carry
  moves the exponent. The exponent sign is ASCII `-` in every locale measured
  here, and grouping applies to the mantissa (which never has four integer
  digits, so it never shows).
- **significant digits are ECMA-402 1.5's ToRawPrecision.** `max_sig` digits,
  rounded half away from zero; the fraction is then *stripped* of its trailing
  zeros and padded so that `min_sig` significant digits are written — including
  the zeros between the point and the first digit, which is why
  `{min:3,max:3}` of `1e-7` is `0.000000100` and `{max:3}` of the same value is
  `0.0000001`. A value whose rounding carries past nine turns into the next
  magnitude instead of growing a digit: `{max:3}` of `999.9` is `1,000` and of
  `0.999999` is `1`.
- **a currency's own fraction digits are dropped under an exponential
  notation.** The browser resolves `{style:'currency',notation:'scientific'}`
  to `0`/`3` fraction digits, the decimal defaults, and writes `€1.235E4`; Node
  keeps the currency's `2`/`2` and writes `€1.23E4`. The spec text gives the
  currency's digits unconditionally, so this is the one line of the phase where
  the browser and Node disagree; the engine follows the browser.

## Why it happened

The formatter's only rounding took a *fixed-point text* and cut it at a number
of fraction digits (`round_fraction`), which cannot express "one digit and an
exponent" or "three significant digits" — both need to know where the digits
start, not where the point is. Phase 1311's limits list said as much in the
header of `src/js/BuiltinsIntl.cpp`, and nothing had gone back to it.

## What it cost

One structure (`RawDigits`) and four small functions beside the formatter:
`round_at`, `precision_split`, `exponent_split` and `split_text`; the plain
`decimal`/`percent`/`currency` path keeps `round_fraction` untouched, so no
existing answer moved. `notation` had to be read before the style, because the
currency branch's default fraction digits are the ones an exponential notation
drops — the one ordering change in `apply_options`. `resolvedOptions()` gained
`notation` and swaps the fraction pair for the significant pair, in Node's
order; the suite's 75 lines are the browser's own output, one assert.
