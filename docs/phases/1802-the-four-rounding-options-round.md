# Phase 1802 — the four rounding options round

`Intl.NumberFormat`, finding 1802.

`ROADMAP.md`'s Wave 2 row 10 ("Unicode / `Intl`") named this piece as what
Phase 1750 left behind: "the four 2023 rounding options remain open". The task
file said the same in its own words — "`roundingIncrement`/`roundingPriority`/
`trailingZeroDisplay` … every one is an option Phase 1311 reads and ignores" —
and `src/js/BuiltinsIntl.cpp` said it a third time, over the block that read the
four options and dropped them: "the rounding they ask for is not implemented".

It is implemented.

## What the four options are

ECMA-402 1.5's `SetNumberFormatDigitOptions` and `RoundNumberToIncrement`:

| option | values | what it decides |
| --- | --- | --- |
| `roundingMode` | `ceil`, `floor`, `expand`, `trunc`, `halfCeil`, `halfFloor`, `halfExpand`, `halfTrunc`, `halfEven` | which way the last kept digit goes. Four are directed — up is away from zero for `expand`, toward it for `trunc`, up for a positive number for `ceil`, down for one for `floor` — and five answer a tie, the half being counted from zero. `halfExpand` is the default and was this engine's only rounding before this phase. |
| `roundingIncrement` | 1, 2, 5, 10, 20, 25, 50, 100, 200, 250, 500, 1000, 2000, 2500, 5000 | the kept digit is rounded to a multiple of this, in units of the last digit the rounding keeps: `25` at two fraction digits rounds a price to the nearest quarter of a unit. |
| `roundingPriority` | `auto`, `morePrecision`, `lessPrecision` | whether the fraction digits round (`auto`, the default), or both pairs round and the finer (`morePrecision`) or the coarser (`lessPrecision`) answer is written. `compact` notation defaults to `morePrecision`, which is why it already rounded two ways. |
| `trailingZeroDisplay` | `auto`, `stripIfInteger` | whether a rounded value that is an integer keeps its fraction zeros: `1.00` becomes `1`, `1.20` stays `1.20` because 1.2 is not an integer. |

## What the oracle said

Node v22.22.3 answered a probe script (`/tmp/oracle*.js`, run against
`Intl.NumberFormat('en-US', …)`), and every line of the suite below is one of
its answers. The rules it pinned, each of which this engine now follows:

- **The modes are applied to the sign, not the magnitude.** `ceil(-0.5)` is
  `-0` and `floor(0.5)` is `0` — the sign of a rounded zero is the sign the mode
  gives it, not the sign of the value.
- **A tie is the half of the increment.** `halfEven` at 0.5 goes to the even
  multiple (`2.5` → `2`, `3.5` → `4`), and at one fraction digit `1.25` → `1.2`.
- **`roundingIncrement` alone is refused.** With no digit option named the
  maximum is the decimal default of 3 and the minimum 0, so `10^3 mod 25 ≠ 0`
  and Node answers `RangeError: maximumFractionDigits value is out of range.`
  The increment only works where the minimum and the maximum fraction digits are
  the same (`{maximumFractionDigits: 2, minimumFractionDigits: 2,
  roundingIncrement: 25}` rounds to the quarter), or where both are 0.
- **The increment must be one of the ten**, and is checked before anything else:
  `roundingIncrement: 3` is `RangeError: roundingIncrement value is out of
  range.` even under significant digits.
- **Significant digits and a priority cannot count in an increment.** Those are
  `TypeError: RoundingType is not fractionDigits` — the rounding type is
  `fractionDigits` only when no significant digits are named and the priority is
  `auto`, the compact notation's own `morePrecision` counting as a priority.
- **A priority tie goes to the significant answer under `morePrecision` and to
  the fraction answer under `lessPrecision`.** `{roundingPriority:
  "morePrecision", minimumFractionDigits: 2, maximumSignificantDigits: 4}` on
  `1.5` is `1.5`; under `lessPrecision` the same format writes `1.50`.
- **`stripIfInteger` strips the minimum fraction digits too.** A format with
  `minimumFractionDigits: 2` writes `1` for `1`, and `1.20` for `1.2`.
- **`resolvedOptions()` reports all four**, and echoes what was asked.

## What changed

In `src/js/BuiltinsIntl.cpp`, and there only:

- `RoundingMode`, `RoundingPriority` and the ten-increment check live beside
  `NumberFormatState`, which now carries `rounding_mode`, `rounding_increment`,
  `rounding_priority` and `strip_if_integer` in place of the `more_precision`
  bit the compact notation used on its own.
- **One rounder, on the digits as written.** `round_fixed` takes a fixed-point
  text, the exponent of the digit the increment counts in (`0` the units digit,
  `-2` the hundredths), the increment, the mode and the sign, and answers the
  text rounded. It reads the digits kept and the digits dropped, takes the
  remainder modulo the increment (`digits_mod`), and compares the dropped part
  with the increment's half without ever leaving the digit string — the only
  case that needs the dropped digits is a remainder one short of half, where
  `tail_against_half` reads them. `digits_add` and `digits_subtract` carry in
  decimal, so a 300-digit number rounds as well as a three-digit one.
- `round_fraction` (the fraction digits) and `round_at` (ECMA-402's
  ToRawPrecision, the significant digits) both delegate to it, taking the format
  and the sign. Every caller threads them through: the standard path, the
  compact formatters, the scientific and engineering mantissa, and the BigInt
  door.
- **`roundingPriority` chooses between the two answers.** `either_precision`
  rounds the value both ways and keeps one, the position of their last digit
  deciding (`significant_answer_wins`); the exponent notations do the same on
  the mantissa, in `exponent_split`, which is why `123456` under `engineering`
  with one fraction digit and three significant ones is now `123.5E3` — the
  fraction rounding alone writes `123E3`.
- **`trailingZeroDisplay`** is one strip on the split before it is printed
  (`strip_integer_zeros`), and a BigInt — always an integer — keeps no zeros at
  all.
- **The validation is Node's, in Node's order**, inside the block that reads the
  four options in the standard's sequence (`roundingIncrement`, `roundingMode`,
  `roundingPriority`, `trailingZeroDisplay`, between the significant digits and
  `compactDisplay`, as suite 1668 pins it). The two sentences a script can meet
  are a `RangeError` about the increment's value or about the maximum fraction
  digits, and the `TypeError` about a rounding type that is not
  `fractionDigits`.
- `resolvedOptions()` reports the four as they were asked, and reports both
  digit pairs when a priority is in force.

## What is measured, and by what

- `tests/suites/1802-intl-numberformat-rounding-options.cpp`, 68 lines, every
  one of them Node v22.22.3's own output for the script in the file: the nine
  modes over three digit settings and both signs (27 lines), the ten increments
  at the units digit and `25` at the hundredths including a currency, the four
  refusals, `morePrecision`/`lessPrecision` under four digit settings with the
  tie cases (8 lines), the strip under three notations, the four
  `resolvedOptions()` values for four formats, and two control lines that hold
  the default rounding where it was. Green.
- **test262, `intl402`, before and after** — the same tree with `main`'s
  `BuiltinsIntl.cpp` built to `/tmp/litebird-main`, then this branch's build.
  `python3 tools/conformance/run_test262.py --binary before=… --binary
  now=build/litebird intl402`, measured again after `main` was merged in
  (itself 665 of the 3,394): **3,394 tests, 665 pass before, 695 after — 30
  pass in now and not in before, 0 pass in before and not in now.** The thirty
  are the rounding files, by name: the two `constructor-roundingIncrement` files,
  `constructor-trailingZeroDisplay`, the fifteen
  `prototype/format/format-rounding-increment-*` files, the eight
  `format-rounding-mode-*` files, the two `format-rounding-priority-*` files,
  `prototype/resolvedOptions/roundingMode.js` and the two
  `test-option-roundingPriority*` files.
- The 23 suites this engine carries for `Intl` and the number notation —
  including 1668 (the option read order), 1678 (notation and significant
  digits) and 1750 (the compact forms) — pass, each alone
  (`tools/ci/one_suite.py`).

## What the two builds answer

Before, from `/tmp/litebird-main`; after, from this branch:

| probe | before | after |
| --- | --- | --- |
| `{maximumFractionDigits: 0, roundingMode: m}.format(2.5)`, nine modes | `3 3 3 3 3 3 3 3 3` | `3 2 3 2 3 2 3 2 2` |
| `{maximumFractionDigits: 0, roundingIncrement: i}.format(123456)`, `i` = 1, 5, 25, 5000 | `123,456 123,456 123,456 123,456` | `123,456 123,455 123,450 125,000` |
| `{roundingPriority: "lessPrecision", maximumFractionDigits: 0, maximumSignificantDigits: 3}.format(1.2345678)` | `1.23` | `1` |
| `{maximumFractionDigits: 2, minimumFractionDigits: 2, trailingZeroDisplay: "stripIfInteger"}.format(1)` | `1.00` | `1` |
| `{maximumFractionDigits: 2, roundingIncrement: 3}.format(1)` | `1` | `RangeError` |
| `{maximumSignificantDigits: 2, roundingIncrement: 5}.format(1)` | `1` | `TypeError` |
| `resolvedOptions()` of `{}` | `,,,` (all four undefined) | `1,halfExpand,auto,auto` |

## Still open

- **`Intl.PluralRules` refuses the same four by name.** Its six number-rounding
  options are refused in the constructor's own loop, and that is still the right
  answer for it: it carries no rounding of its own (Phase 1391 wrote down why).
  The refusal list stays.
- **`roundingIncrement` under a notation that implies significant digits** is
  the `TypeError` Node answers, not a rounding; if a later phase gives compact a
  fraction-digit rounding type, this block is where it would say so.
- **No compact pattern above 10^14** (Phase 1750's remainder) and
  **`percent` at 1e308** (Phase 1750's finding) are untouched here.
- The increment's own `RangeError` for a value that is not one of the ten says
  "roundingIncrement value is out of range." A browser says the same; the
  sentence is the standard's, not this engine's.
