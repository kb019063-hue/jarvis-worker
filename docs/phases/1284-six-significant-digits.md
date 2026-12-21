# Phase 1284: a calculated number prints six significant digits

Row `docs/tasks/1267-a-calculated-number-with-a-repeating-fraction-prints-seventeen-digits.md`,
failing [finding 1284](../findings/1284-a-number-was-the-shortest-text-that-round-trips.md).

## What was wrong

`calc_num_text` (`include/litebird/css/Calc.hpp`) and `format_number`
(`src/js/DomStyleBindings.cpp`) wrote **the shortest text that round trips**,
which is a good rule for a program that writes a number for itself and a wrong
one for CSSOM, which writes a number to six significant digits:

```
calc(1/3)                here calc(0.3333333333333333)   Chromium 158 calc(0.333333)
calc(2/3)                here calc(0.6666666666666666)   calc(0.666667)
calc(100/3)              here calc(33.33333333333333)    calc(33.3333)
calc(1234567)            here calc(1234567)              calc(1.23457e+06)
calc(1000000)            here calc(1000000)              calc(1e+06)
opacity: 0.123456789     here 0.123456789                0.123457
width: 33.3333333px      here 33.3333333px               33.3333px
```

It is one rule, and it reaches every property a calculation folds into — the
row was found by the `aspect-ratio` phase and it was never only that property's.

## The measurements

Four scripts, read whole in Chromium 158.0.0 through `tools/watch/chrome.sh`
before any code was written and again after; every line is a pair, the declared
text and the computed value.

| page | what it asks | readings | differ on `main` | differ with this |
| --- | --- | ---: | ---: | ---: |
| `nf` | a calculation in an integer slot, `opacity`, `width`, `line-height`, `flex-grow`, `tab-size`, `aspect-ratio`, `zoom` | 39 | 34 | 13 |
| `nf2` | a plain fractional length and percentage, through the declaration and the computed value | 10 | 6 | 5 |
| `nf3` | an integer's own digits: `z-index`, `column-count`, `orphans`, `tab-size` at a million | 11 | 5 | 4 |
| `nf4` | an exponent's edge, a negative length, `-0px`, a calculation of a length that folds exactly | 14 | 8 | 5 |
| | | **74** | **53** | **28** |

`main` is `b449249` with this phase's build and without it; the page is
`/tmp/nf/page.html` and the scripts `nf.js`, `nf2.js`, `nf3.js`, `nf4.js`.

What the browser does, which is now what the engine does:

- **Six significant digits, and an exponent once the value needs one.**
  `0.123456789` reads `0.123457`, `1.23456789` reads `1.23457`, `0.00001` and
  `1e-7` read `1e-05` and `1e-07`, `0.0001` stays `0.0001` (four places, five
  would be `1e-04`), and `1234567` reads `1.23457e+06` where `123456` reads
  `123456`. The rounding is the sixth digit's: `123456.5` reads `123456` and
  `999999.5` reads `1e+06`.
- **A zero is written without its sign**: `margin-top: -0px` reads `0px`, and
  `calc(-0)` reads `calc(0)`.
- **An `<integer>` is not a number for this rule.** It keeps its own digits:
  `z-index: 1234567` reads `1234567` and computes `1234567`, and
  `z-index: 1000000` reads `1000000` where `tab-size: 1000000`, a `<number>`,
  reads `1e+06`.
- **A calculation in an integer slot** keeps a number's six digits and computes
  the integer it makes, rounded half up: `calc(1/3)` reads `calc(0.333333)` and
  computes `0`, `calc(2/3)` reads `calc(0.666667)` and computes `1`,
  `calc(10/4)` reads `calc(2.5)` and computes `3`, `calc(1/8)` reads
  `calc(0.125)` and computes `0`.
- **Everything else follows the number rule**: a length's digits
  (`calc(1px/3)` is `calc(0.333333px)`, `33.3333333px` is `33.3333px`), a
  percentage's (`0.1234567%` is `0.123457%`), a ratio's (`calc(1/3)` in
  `aspect-ratio` is `calc(0.333333) / 1`), and the computed value of a number
  (`zoom: calc(1/3)` computes `0.333333`, `zoom: calc(2147483648)` computes
  `2.14748e+09`).

## What changed

`include/litebird/css/Calc.hpp` and `src/js/DomStyleBindings.cpp`:

1. **`calc_num_text`** writes `%.6g`, with a negative zero written `0`.
2. **`format_number`**, the declaration path's writer, writes the same.
3. **`calc_integer_text`** is new: an integer's own digits (`%.0f`), used where
   the value is an `<integer>` — the integer token of a declaration and the
   integer a calculation computes to.
4. **The `<integer>` case's calculation** keeps a fraction's six digits and an
   integer's own digits, so that the computed value read back from the folded
   text is still the integer the calculation made.

## What is left

Twenty-eight of the seventy-four readings still answer differently, and each is
named here rather than mended in passing:

- **Nine computed lengths** differ because the browser quantises a used length
  to 1/64 px and this engine does not: `width: 33.3333333px` computes
  `33.3281px` there and `33.3333px` here, `0.1234567%` computes `0.953125px`
  there and `0.967903px` here. That is the layout's business, not the writer's.
- **One length above a million** loses its last half pixel to the round trip:
  `margin-top: 999999.5px` reads `1e+06px` in both, and the used value is
  `999999.5px` in the browser and `1000000px` here, because the declaration's
  six-digit text is what the layout reads back. This is the one reading this
  phase made worse; it is the folded-text design, as old as the fold.
- **Eight computed values are a calculation's text**: `opacity: calc(1/3)`
  computes `calc(0.333333)` here and `0.333333` in the browser, and
  `line-height: calc(1/3)` computes `calc(0.333333)` here and `5.33333px` there
  (a number `line-height` computes to a length). A `<number>` property's
  computed value should be the number, not the text it was declared with —
  the first item of the task file's `What is left`.
- **Four integer calculations above a million** keep their own digits in the
  declaration (`calc(1234567)` reads `calc(1234567)`) where the browser writes
  `calc(1.23457e+06)`: the browser writes six digits *and* computes the exact
  integer, a pair a folded text cannot hold, and this keeps the computed value
  right.
- **`z-index: 2147483648`** reads `2147483648` here and `2147483647` there: the
  browser clamps an integer token to its range at parse time, this engine only
  clamps the computed value.
- **Three computed values are the browser's own storage limits**, not the
  standard's: `column-count: 1234567` computes `65535` there (a `uint16`) and
  `orphans: 1234567` computes `32767` (an `int16`). Not copied.
- **`width: calc(-1px/3)`** computes `784px` here — the containing block's width
  — where a negative used width is zero. A layout defect, pre-existing.
- **One length calculation keeps its text**: `width: calc(1234567px)` reads
  `calc(1234567px)` here and `calc(1.23457e+06px)` there, because the folded
  form a sum is written in refuses a coefficient an exponent would write.

## Checks

- `make suite SUITE=tests/suites/1284-a-calculated-number-prints-six-significant-digits.cpp`
  — passes; the same suite on `main` (`b449249` with the two files as they
  stand there, built again) fails in its first block.
- `make -j2 test` — **1138/1138** suites pass, the new one included.
- `make diff-computed` — 200 cases, 2646 graded answers, **0 disagreements**,
  ledger empty.
- `make diff-declarations` — 200 cases, 5937 graded answers, **0
  disagreements**, ledger empty.
- `make diff-style-api` — 200 cases, 4340 graded answers, **0 disagreements**,
  ledger empty.
