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
(`format_number`). Phase 1473 also uses `include/litebird/dom/Element.hpp`,
`src/dom/Node.cpp`, `src/js/DomNodeBindings.cpp` and `src/css/StyleResolver.cpp`
for the exact inline value.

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

### ~~A `<number>` property's computed value is the calculation's text~~

**Done in Phase 1361**
([phase](../phases/1361-a-number-property-computes-the-number-its-calculation-makes.md),
[finding](../findings/1361-the-calculation-s-text-was-its-computed-value.md),
suite `tests/suites/1361-a-number-property-computes-the-number-its-calculation-makes.cpp`):
`opacity` computes to its number, clamped to [0, 1] and with a percentage
written as the hundredth it is; `line-height` computes to the length a number
line-height makes of the element's own font size, at the subject's font size
because the number is inherited; `font-weight` computes to its number, clamped
to 1..1000 and taken down to a quarter step, and a plain number outside that
range is refused at parse time as the browser refuses it. 156 readings of
`/tmp/p128`, `/tmp/p128b` and `/tmp/p128d` read whole in Chromium 158.0.0: 102
differed on `main`, 27 differ with the phase, and none of the 27 is a reading
`main` had right — the twenty-seven are the length-over-length division, the
integer calculation above a million, `order`'s own serialisation, the browser's
two storage limits, the quarter step taken on the declaration's six digits, and
a length of a million or more written without an exponent. The eight of Phase
1284's readings are five `opacity` and three `line-height`, and `zoom` and the
two flex factors were already right.

### ~~An integer calculation above a million cannot hold both texts~~

**Done in Phase 1473**
([phase](../phases/1473-large-integer-calculations-keep-their-value.md),
[finding](../findings/1473-large-integer-calculations-keep-their-value.md),
suite `tests/suites/1473-large-integer-calculations-keep-their-value.cpp`).
`z-index: calc(1234567)` now reads `calc(1.23457e+06)` and computes `1234567`;
`calc(1234567.4)` and `calc(1234567.6)` share that public spelling but compute
`1234567` and `1234568`. The exact number is separate from the public text in
inline declarations, stylesheet rules, clones and the layout resolver. Plain
integer tokens still keep their own digits.

Originally measured 20 December 2026 by Phase 1284 on `main` `b449249` and on
its branch; Phase 1473 remeasured against Chromium 158.0.0 through
`tools/watch/chrome.sh`. No item remains open for this row. The separate
`order` computed serialization and browser storage limits for `column-count`
and `orphans` noted in Phase 1361 are not changed here.
