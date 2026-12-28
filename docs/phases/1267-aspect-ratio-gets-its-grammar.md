# Phase 1267: `aspect-ratio` gets its grammar, and a ratio its spaces

Row `docs/tasks/1267-aspect-ratio-is-a-ratio-with-spaces.md`, [finding 1267](../findings/1267-aspect-ratio-had-no-grammar.md).

## What was wrong

`aspect-ratio` is a longhand in `all_longhands()` with an initial value of
`auto`, and the grammar table in `src/js/DomStyleBindings.cpp` did not name it.
A property with no entry keeps whatever text it is given, so `aspect-ratio:
red`, `-1`, `16/`, `50%` and `16 / 9 / 1` were all declarations, `16/9` was
never written `16 / 9`, and a `calc()` in it was never folded. `CSS.supports`
read the same grammar and said yes to `red`.

## The measurements

Five pages, read whole in Chromium 158 through `tools/watch/chrome.sh` before
any code was written and again after; each line is the declared text and the
computed value.

| page | what it asks | readings | differ on `main` | differ with this |
| --- | --- | ---: | ---: | ---: |
| `ar` | the ratio's canonical text, `auto`, the refusals, a stylesheet's rule | 21 | 18 | 1 |
| `ar2` | `auto` on either side, a single number's `/ 1`, exponents, `auto/2` | 20 | 17 | 1 |
| `ar3` | `2 auto`, a math function's `calc(...)`, `calc(-1)`'s floor, `CSS.supports` | 15 | 13 | 0 |
| `ar4` | six readings of a repeating fraction | 9 | 9 | 7 |
| `ar5` | `auto calc(2)`, `03`, `auto 16/9 auto`, `var()`, a bare `calc()` | 9 | 7 | 0 |
| | | **74** | **64** | **9** |

The nine that differ with this are the number format's, not the grammar's: seven
are readings whose value is a repeating fraction (`calc(16/9)` is
`1.7777777777777777` here and `1.77778` in the browser), and two are `zoom` and
`z-index` on the same page, written to show that the digits differ everywhere
Phase 1237 taught the engine to fold a `calc()` into a number. Both are in the
finding's "What is left", the first as a row of its own.

## What changed

`src/js/DomStyleBindings.cpp`:

1. **`ValueKind::Ratio`** — `auto || <ratio>` (CSS Sizing 4 §5.1), with the
   comment that says what a side may be.
2. **`normalize_ratio`** — `auto` first or last and written first; a `<ratio>`
   of one number, which takes `/ 1`, or two with one `/` between them; each
   side a `<number>` or a math function. A static function is written back
   folded inside `calc(...)` (`min(16, 9)` reads `calc(9)`), one waiting on a
   `var()` is kept as written, one that makes a length or whose operator has no
   space is refused. Whitespace is collapsed: `auto  16  /  9` reads
   `auto 16 / 9`.
3. **`ratio_computed_text`** — the computed value resolves each `calc()` to the
   number it makes, floored at zero, so `calc(1.5) / calc(2)` computes
   `1.5 / 2` and `calc(-1)` computes `0 / 1`.

Because `CSS.supports` reads the same grammar, it answers `false` for `red` and
`-1` now, as the browser does.

## What is left

- **A calculated number with a repeating fraction prints 17 digits where
  Chromium prints six.** `calc_num_text` in `include/litebird/css/Calc.hpp`
  writes the shortest text that round trips; the browser writes six significant
  digits (`calc(1/3)` is `0.333333`, not `0.3333333333333333`). It is every
  property, so it is a row of its own.
- **The layout never reads `aspect-ratio`.** With the grammar in place the
  property still changes no box's size, since nothing outside the grammar names
  it. That row wants its own measurement: intrinsic sizing, `min-`/`max-`, a
  replaced element, and both sizes definite.

## Checks

- `make -j2 test` — **1122/1122** suites pass, the new one included
  (`tests/suites/1267-aspect-ratio-is-a-ratio-with-spaces.cpp`, seven blocks
  over the readings above).
- `make -j2 diff-computed`, `diff-style-api`, `diff-declarations` — 0
  disagreements each, ledgers empty.
- `make -j2 dom-conformance` — 678/678, unchanged.
