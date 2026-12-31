# Phase 1750 — the compact form of a number

Phase 1678 left one sentence in `docs/tasks/1311-the-rest-of-intl.md` about the
notation it had not finished: "**`compact` notation is read and answers standard
notation** (its three widths are CLDR patterns per locale, which this engine
does not carry)". The engine read the option, `resolvedOptions()` reported
`notation: "standard"`, and `12,345` was the answer to a page that had asked for
`12K` or `12 thousand`.

## What the oracle said

Chromium 158.0.0, 10 December 2026, through `tools/watch/chrome.sh`; Node
v22.22.3 answers every line of the phase's page the same, all 39 of them. "The
engine" is `main`'s answer before the change.

| asked | Chromium 158 | the engine |
| :--- | :--- | :--- |
| `en-US`, `{notation:'compact'}` of `12345` | `12K` | `12,345` |
| `en-US`, `{notation:'compact',compactDisplay:'long'}` of `1.2e6` | `1.2 million` | `1,200,000` |
| `en-GB`, `{notation:'compact'}` of `1234567890` | `1.2bn` | `1,234,567,890` |
| `fr-FR`, `{notation:'compact'}` of `1234567` | `1,2 Md` | `1 234 567` |
| `de-DE`, `{notation:'compact'}` of `1234` | `1234` | `1234` |
| `de-DE`, `{notation:'compact',compactDisplay:'long'}` of `1.2e6` | `1,2 Millionen` | `1.200.000` |
| `fr-FR`, `{notation:'compact',compactDisplay:'long'}` of `1000` | `mille` | `1 000` |
| `{notation:'compact'}` of `1e15` | `1000T` | `1,000,000,000,000,000` |
| `{notation:'compact'}` of `1e16` | `10,000T` | `10,000,000,000,000,000` |
| `{maximumSignificantDigits:2}` of `9.99` | `10` | `basic_string::_M_create` |

## What changed

`src/js/BuiltinsIntl.cpp`, in the number formatter and nowhere else.

- `Notation::Compact` and a `CompactDisplay` (`short`/`long`) in
  `NumberFormatState`; `compactDisplay` is read with `read_enum_option` where
  main already read it, so a value that is neither width is a `RangeError`
  under every notation, and it answers only under `compact`.
- CLDR's compact patterns for the four locales, as a 4 by 2 by 12 table whose
  entries are CLDR's own pattern strings (`0K`, `00 thousand`, `0 Mio.`): one
  row for each magnitude from 10^3 to 10^14, one table for `short` and one for
  `long`. The strings are UTF-8, and the German and French ones carry CLDR's
  `U+00A0`.
- `compact_text` walks those patterns: the magnitude comes from the value's own
  exponent, the value is divided by the pattern's power of ten (the one its
  digits imply), rounded, and the pattern's text written after the digits. A
  rounding that carries into the next magnitude asks for that magnitude's
  pattern instead, which is why `999999` is `1M` and not `1000K`; at the last
  pattern the carry stands, which is `1000T`.
- The rounding is ECMA-402 1.5's `morePrecision`, the type the browser reports
  (`roundingPriority: "morePrecision"`) for a compact formatter that is given no
  digit option: the fraction digits (none) and the significant digits (two) both
  round, and the answer that keeps the finer digit wins. That one rule is why
  `123456` is `123K` (a rounding at no fraction digits keeps `123`, where two
  significant digits would answer `120`) and `1234` is `1.2K` (there the two
  significant digits are the finer). A script that names a digit option takes
  the rounding over, as the option's own `roundingPriority: "auto"` does, and
  `{notation:'compact',minimumFractionDigits:2}` takes ECMA-402's
  `max(mnfd, 3)` for the maximum because the compact notation's own maximum is
  none at all.
- `useGrouping` grew the four values ECMA-402 1.5 names (`auto`, `always`,
  `min2`, `false`), and any other string is the `RangeError` Chromium raises.
  The compact notation asks for `min2` unless the script says otherwise, which
  is the difference between `1000T` at 10^15 and `10,000T` at 10^16.
- `resolvedOptions()` reports `notation: "compact"`, `compactDisplay` after it,
  both rounding pairs (the browser reports both under `morePrecision`), and
  `useGrouping` as `min2`.
- One crash went with it. `precision_split` (Phase 1678) wrote the integer of a
  number whose last significant digit had carried; the digit string was then one
  longer than the integer has places, the `std::string` length wrapped, and
  `basic_string::_M_create` was thrown where no script can catch it.
  `{maximumSignificantDigits: 2}.format(9.99)` was the line, and Chromium
  answers `10`.

## What is measured, and by what

`tests/suites/1750-compact-notation.cpp`: one assert holding 39 lines, every one
of them Chromium 158.0.0's own output for the page and script of the phase, and
the same 39 in Node v22.22.3.

    tools/watch/chrome.sh /tmp/c/empty.html /tmp/c/case9.js > chrome.txt
    ./build/litebird --run-script /tmp/c/case9.js /tmp/c/empty.html > engine.txt
    diff chrome.txt engine.txt        # nothing

The lines cover the four locales in both widths over nine magnitudes (10^3 to
10^16, so the carry, `min2` grouping and the last pattern are all in them), the
rounding grid of `en-US` (`0.4`, `0.4444`, `0.0001234`, `0.999`, `1.9999`,
`99.99`, `999.9`, `999.99`, `1250`, `1350`, `1999`, `99999`, `199999`, `999999`),
the four digit options, `minimumIntegerDigits`, percent, currency, `signDisplay`,
the three `useGrouping` values, `NaN`, `±∞`, `-0`, two BigInt values, the French
`mille` set, the German short forms that have none, three `RangeError`s, the
`9.99` line of the crash, and five `resolvedOptions()` projections (the keys this
engine carries, in Chromium's order).

    make suite SUITE=tests/suites/1750-compact-notation.cpp   # 1 suite passed, each alone
    make suite SUITE=tests/suites/1678-notation-and-significant-digits.cpp
    make suite SUITE=tests/suites/1311-intl-numberformat.cpp
    make suite SUITE=tests/suites/1360-intl-numberformat-sign-display.cpp
    make suite SUITE=tests/suites/1391-intl-pluralrules-answers-a-numbers-category.cpp
    make suite SUITE=tests/suites/1400-tolocalestring-routes-through-intl.cpp
    make suite SUITE=tests/suites/1668-intl-constructors-read-their-options-in-order.cpp

All pass after the change.

## What the patterns are, and where they came from

The table is read out of the browser's answers, not out of a CLDR release: for
each locale, width and magnitude the phase measured what Chromium 158 writes for
`1.23456789e+m`, `1e+m` and `9.999e+m`, and wrote down the pattern those three
answers imply. That mattered twice. CLDR 46 and CLDR 49 both give German's short
forms for 10^3 to 10^5 as `0`, and German answers `1234` there, not `1.234`: an
entry with no text after its digits is CLDR saying the magnitude has no short
form, and the number is written plainly with `min2` grouping (`1234`,
`12.345`). And French's long form for 10^3 has three patterns for one magnitude:
`0 millier` for a rounded number in the `one` category, `0 mille` for `other`,
and `mille` for the number 1 itself, which is why `1049` is `mille` and `1050`
is `1,1 millier`.

## Still open

- **The four 2023 rounding options** (`roundingIncrement`, `roundingMode`,
  `roundingPriority`, `trailingZeroDisplay`) are still refused by name, and are
  the four keys `resolvedOptions()` does not report. The compact notation uses
  `morePrecision`'s rule, not the option itself: `roundingPriority: "lessPrecision"`
  is read and does not change the answer.
- **`formatToParts`, `formatRange`, `unit` and `currencySign`** are untouched.
- **Above 10^14** the last pattern is reused (`1000T`, `10,000T`, and so on),
  which is what the browser does; the digits grow to whatever the value needs.
  A pattern table that went further would be a measurement of another CLDR
  release, not of this one.
- **The plural categories French and German long forms use are `one` and
  `other` only.** A rounded number in French's `many` category (a whole million)
  and a value that CLDR would write differently under `few`, `two` or `zero`
  cannot arise for a compact number in these two locales, and no case of the
  page finds one; `Intl.PluralRules` carries the full set (Phase 1391).
- **Two leftovers a fuzz of 3,300 lines found, both outside this task's code
  path**: `style: "percent"` multiplies by 100 as a `double`, so `1e308` is
  `∞%` where Chromium writes its 309 digits (this is main's, and the same line
  is wrong without the compact notation); and French's plural category for a
  whole million at 10^18 is `many` in this engine and `one` in Chromium
  (`Intl.PluralRules` says so without any formatter), which is the `billions`
  against `billion` at the end of a French long compact form above 10^14. Both
  are named in `docs/tasks/1311-the-rest-of-intl.md`.
- **`{useGrouping: true}` now resolves `"always"`**, which is what Chromium
  reports, where Phase 1311 resolved `"auto"`. The default is unchanged, and no
  existing suite line read it.
