# `aspect-ratio` is a ratio written with spaces, and this engine keeps any text for it

Found by Phase 1267, the next of the properties Phase 1248's finding named
(`docs/tasks/1248-orphans-and-widows-are-integers-with-a-floor.md`: "the other
properties on this engine's initial-value list with no grammar entry … are the
same question one property at a time"). `zoom`, the first of them, went in
#1259.

`aspect-ratio` is a longhand in `all_longhands()` with an initial value of
`auto`, and the grammar table did not name it, so **every text was a
declaration**:

```
aspect-ratio: red          here "red"      Chromium 158 ""   (computed auto)
aspect-ratio: -1           here "-1"                  ""   (computed auto)
aspect-ratio: 16/            here "16/"                ""   (computed auto)
aspect-ratio: 50%          here "50%"                 ""   (computed auto)
aspect-ratio: 16/9         here "16/9"         "16 / 9"
aspect-ratio: calc(1 + 1)  here "calc(1 + 1)"  "calc(2) / 1"  (computed "2 / 1")
```

`CSS.supports('aspect-ratio', 'red')` said `true`, since it reads the same
grammar.

**Mended in Phase 1267** ([phase](../phases/1267-aspect-ratio-gets-its-grammar.md),
[finding](../findings/1267-aspect-ratio-had-no-grammar.md),
suite `tests/suites/1267-aspect-ratio-is-a-ratio-with-spaces.cpp`), from 74
readings over five pages, all read whole in Chromium 158.0.0 first:

- `aspect-ratio` is `auto || <ratio>` (CSS Sizing 4 §5.1). A `<ratio>` is one
  `<number>` — written back `"16 / 9"`, with a space on each side of the `/` —
  or two, and a single number takes a second side of its own: `1` reads
  `"1 / 1"`, `0` reads `"0 / 1"`, and `1 / 0` is a ratio.
- a number is the number it is: `2.0` reads `"2 / 1"`, `1e3` reads
  `"1000 / 1"`, `03` reads `"3 / 1"`, `AUTO` reads `auto`.
- `auto` is a component of its own, written first whichever side it stood on —
  `auto 16/9` and `16/9 auto` both read `"auto 16 / 9"` — and it stands apart
  by whitespace, so `auto/2` is no value.
- refused: a negative number, a missing side, a third side, `auto` twice, `auto`
  inside the ratio, a length, a percentage, a colour and a keyword.
- a side may be a math function: a static one is written back folded inside
  `calc(...)` (`min(16, 9)` reads `"calc(9) / 1"`) and resolved in the computed
  value (`calc(1.5) / calc(2)` computes `"1.5 / 2"`); one that makes a length,
  or whose operator has no space, is refused.
- a calculated side is kept whatever it makes and the computed value floors it
  at zero: `calc(-1)` reads `"calc(-1) / 1"` and computes `"0 / 1"` where a
  plain `-1` is no declaration.
- `CSS.supports` now agrees with the grammar: yes to `16/9` and `16/9 auto`, no
  to `red` and `-1`.

64 of the 74 readings differed on `main`; 9 differ with the phase, 7 of them
only in the digits of a repeating fraction and 2 in neighbouring properties.

**Still open:**

- **A calculated number with a repeating fraction prints 17 digits where
  Chromium prints six**: `calc(1/3)` reads `calc(0.3333333333333333)` here and
  `calc(0.333333)` there — in `aspect-ratio`, in `zoom`, in `z-index`, in every
  property Phase 1237 taught to fold a `calc()` into a number. `calc_num_text`
  in `include/litebird/css/Calc.hpp` asks for the shortest text that round
  trips where the browser writes six significant digits. A row of its own, and
  the one to write first, since it is what the digits of these readings differ
  by.
- **The layout never reads `aspect-ratio`**: nothing outside the grammar, the
  longhand list and the initial values names it, so a box with a definite width
  and `aspect-ratio: 16/9` takes no height from the ratio. That row wants its
  own measurement — intrinsic sizing, `min-`/`max-`, a replaced element, and
  both sizes definite — since a ratio's size is CSS Sizing 4 §5 and not a
  grammar question.

## Files

`src/js/DomStyleBindings.cpp` (`ValueKind::Ratio`, `property_rules()`,
`ratio_side`, `normalize_ratio`, `ratio_computed_text`, `computed_longhand`),
`tests/suites/1267-aspect-ratio-is-a-ratio-with-spaces.cpp`

## Described in

CSS Sizing 4 §5.1 (`aspect-ratio`), CSS Values 4 §10.1 (a math function's
operator spacing), CSS Sizing 4 §5 (a ratio's size, still open above);
Chromium 158.0.0 through `tools/watch/chrome.sh`.

## Note

The pages are `/tmp/ar/ar.js`, `ar2.js`, `ar3.js`, `ar4.js` and `ar5.js`. The
one that taught the most was `ar5`: nine writes showed that `auto calc(2)` and
`calc(2) auto` are the same declaration read two ways, that `03` is a number,
and that a bare `var()` is kept as written and computes the initial value.
