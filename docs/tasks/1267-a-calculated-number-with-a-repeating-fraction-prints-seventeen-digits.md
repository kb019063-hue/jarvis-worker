# A calculated number with a repeating fraction prints seventeen digits where Chromium prints six

Found by Phase 1267 while giving `aspect-ratio` its grammar
(`docs/tasks/1267-aspect-ratio-is-a-ratio-with-spaces.md`). It is not that
property's: it is every property whose `calc()` a number folds into, since
Phase 1237 taught the engine to do that.

`calc_num_text` in `include/litebird/css/Calc.hpp` writes the shortest text that
round trips; Chromium 158.0.0 writes six significant digits:

| declaration | this engine | Chromium 158 |
| --- | --- | --- |
| `z-index: calc(1/3)` | `calc(0.3333333333333333)` | `calc(0.333333)` |
| `zoom: calc(1/3)` | `calc(1/3)` (no rule yet; #1259) | `calc(0.333333)` |
| `aspect-ratio: calc(1/3)` | `calc(0.3333333333333333) / 1` | `calc(0.333333) / 1` |
| `aspect-ratio: calc(2/3)` | `calc(0.6666666666666666) / 1` | `calc(0.666667) / 1` |
| `aspect-ratio: calc(1/7)` | `calc(0.14285714285714285) / 1` | `calc(0.142857) / 1` |
| `aspect-ratio: calc(100/3)` | `calc(33.33333333333333) / 1` | `calc(33.3333) / 1` |

An exact result is exact in both (`calc(1/8)` is `0.125`, `calc(10/4)` is
`2.5`), so the difference is only in the digits after the sixth significant one.

**Measure first**: whether the rule is six significant digits (`%.6g`) or
something else in the browser — `calc(1/3 * 3px)` as a length, a number that
rounds up (`calc(2/3)`), one that is exact at 7 digits, and a computed style
that a script reads back — and whether every lane that folds a number uses
`calc_num_text` or its own formatter (`format_number` in
`src/js/DomStyleBindings.cpp` is the same rule today).

The fix is one function, but it is every graded answer that holds a calculated
number, so the diff lanes (`diff-computed`, `diff-style-api`,
`diff-declarations`) are the check that matters, not only a suite.

## Files

`include/litebird/css/Calc.hpp` (`calc_num_text`), `src/js/DomStyleBindings.cpp`
(`format_number`)

**Done in Phase 1284**
([phase](../phases/1284-six-significant-digits.md),
[finding](../findings/1284-a-number-was-the-shortest-text-that-round-trips.md),
suite `tests/suites/1284-a-calculated-number-prints-six-significant-digits.cpp`):
the rule is six significant digits with an exponent once the value needs one
(`%.6g`), and it is one rule for both writers — `calc_num_text` in
`include/litebird/css/Calc.hpp` and `format_number` in
`src/js/DomStyleBindings.cpp`. An `<integer>` is the exception: it keeps its own
digits, in the declaration and in what a calculation computes to
(`calc_integer_text` is new), so `z-index: 1234567` reads `1234567` and
`tab-size: 1234567` reads `1.23457e+06`. 74 readings over four pages read whole
in Chromium 158.0.0: 53 differed on `main`, 28 differ with the phase — nine the
browser's 1/64 px quantisation of a used length, eight a `<number>` property's
computed value still being the calculation's text (the first item of
`What is left` below), four
integer calculations above a million whose declaration and computed value a
folded text cannot both hold, and seven smaller answers, each named in the
phase.

## What is left

AGENTS.md has no room for a row of its own for either of these, so they are
written here, under the row that found them.

### A `<number>` property's computed value is the calculation's text

The digits are right since Phase 1284; the *shape* is not.

```
opacity: calc(1/3)      here computed "calc(0.333333)"   Chromium 158 "0.333333"
opacity: calc(1/7)      here computed "calc(0.142857)"               "0.142857"
opacity: calc(0.5)      here computed "calc(0.5)"                    "0.5"
opacity: calc(-1/3)     here computed "calc(-0.333333)"              "0"
line-height: calc(1/3)  here computed "calc(0.333333)"               "5.33333px"
```

`opacity`, `flex-grow`, `zoom` and `line-height` take a `<number>`, and a
calculation in one of them should compute to **the number it makes** (CSS Values
4 §10.1: a math function resolves at computed-value time). This engine keeps the
calculation's text, which a script reads back as the text — and `line-height`
is a second rule on top: a number `line-height` computes to a length
(`calc(1/3)` of 16px is `5.33333px`), so its text has to be resolved against the
font size as well. `zoom` is already right (Phase 1259 folded its computed
value), so the shape of the fix is there to copy: what the property's grammar
says, folded in `computed_longhand` (`src/js/DomStyleBindings.cpp`,
`ValueKind::Number` and `ValueKind::LineHeight`), and `line-height` taking the
number a length's own way. Eight of the seventy-four readings of `/tmp/nf` are
this one — five of `opacity` and three of `line-height`; the scripts are
`/tmp/nf/nf.js` and `/tmp/nf/nf4.js`, and the fifth and sixth blocks of
`tests/suites/1284-a-calculated-number-prints-six-significant-digits.cpp` hold
the readings as they are today.

### An integer calculation above a million cannot hold both texts

`z-index: calc(1234567)` reads `calc(1234567)` here and `calc(1.23457e+06)` in
the browser, while the computed value is `1234567` in both: the browser writes
six digits *and* computes the exact integer, a pair this engine's folded text
cannot hold, and the computed value is the one it keeps right. Four readings,
named in Phase 1284.

Measured 20 December 2026 by Phase 1284 on `main` `b449249` and on its branch,
against Chromium 158.0.0 through `tools/watch/chrome.sh`.
