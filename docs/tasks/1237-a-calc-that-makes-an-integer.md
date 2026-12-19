# A `calc()` in an `<integer>` slot is refused where the browser keeps it

Found by Phase 1237 while working the `calc()` row
([847](847-calc-terms-keep-their-written-order.md), struck in Phase 1219): the
three properties of this engine whose value is an `<integer>` took a plain
integer and nothing else, so a math function was **no declaration** there.

```
z-index: calc(1 + 2)
    Chromium 158:  element.style.zIndex   "calc(3)"   computed  "3"
    main 82135bd:  element.style.zIndex   ""          computed  "auto"
```

CSS Values 4 §10.1 lets a math function stand wherever a `<number>` or an
`<integer>` may, and resolves an `<integer>` at computed-value time.

**Mended in Phase 1237** ([phase](../phases/1237-a-calc-that-makes-an-integer.md),
[finding](../findings/1237-the-integer-slot-refused-the-whole-declaration.md),
suite `tests/suites/1237-a-calc-that-makes-an-integer.cpp`): what the browser
does, from 41 readings over four pages, all read whole in Chromium 158.0.0
before any code was written —

- a static calculation is written back folded, inside `calc(...)`, a whole
  number too (`calc(2 * 3)` is `calc(6)`), and a `min()`/`max()`/`clamp()` is
  written the same way (`max(1, 2)` is `calc(2)`);
- a fraction keeps its declared text and rounds in the computed value
  (`calc(7 / 2)` is `calc(3.5)` and `4`), and the rounding is **half up**:
  `calc(2.5)` is 3, `calc(-2.5)` is −2, `calc(-0.5)` is 0;
- each property clamps its own range: `z-index` at 2147483647,
  `column-count` at one column (`calc(0)` and `calc(-1)` compute `1`);
- a calculation that makes a length is no integer (`calc(1px)`,
  `calc(1 + 2%)`), and neither is one whose `+`/`-` has no space each side
  (`calc( 1+2 )`) or an empty one (`calc()`);
- one waiting on a `var()`/`env()` keeps its text as written and computes the
  initial value — and computes the number once the custom property is set.

34 of the 41 readings differed on `main`; none differ with the phase.

**Still open:**

- Chromium prints an integer above 2^31 to seven significant digits
  (`z-index: calc(2147483648)` reads `calc(2.14748e+09)`); this engine writes
  the number it folded (`calc(2147483648)`). The computed value agrees
  (2147483647). Nobody is held to the browser's number formatting here.
- `orphans`, `widows` and the other integer-valued properties this engine has
  no grammar entry for are not `ValueKind::Integer` at all, so
  `orphans: calc(2 + 1)` still reads back as written where Chromium folds it to
  `calc(3)` — a row of its own, and the place to start is the grammar table.
- `order` never reaches the layout (this engine has no flex order), so only its
  declaration and its computed value are mended; the stack a `z-index:
  calc(3)` makes is mended, because `StyleResolver` reads the same number.

## Files

`src/js/DomStyleBindings.cpp` (`ValueKind::Integer`, `computed_longhand`),
`include/litebird/css/Calc.hpp` (`calc_integer_round`),
`src/css/StyleResolver.cpp` (`z-index`, `column-count`),
`tests/suites/1237-a-calc-that-makes-an-integer.cpp`

## Described in

CSS Values 4 §10.1 (math functions, and the whitespace the `+` and `-`
operators need), CSSOM §6.7 (`z-index`'s computed value), CSS Multi-column 1 §6
(`column-count`), CSS Flexbox 1 §5.4 (`order`); Chromium 158.0.0 through
`tools/watch/chrome.sh`.

## Note

The lane's pages are `/tmp/cz/cz.js`, `cz2.js`, `cz4.js` and `cz5.js` — the
first two measured on `main` before the change, all four after. A page of this
kind is cheap: one write and two reads per line, and the reference browser
answers the whole set in a second.
