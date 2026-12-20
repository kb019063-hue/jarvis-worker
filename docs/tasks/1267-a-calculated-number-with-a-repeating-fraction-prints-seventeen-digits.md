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
