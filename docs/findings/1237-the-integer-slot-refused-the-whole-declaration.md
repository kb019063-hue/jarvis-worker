# Finding 1237 — the declaration was refused, not unfolded

Row `docs/tasks/1237-a-calc-that-makes-an-integer.md`.

The `calc()` row (`docs/tasks/847-calc-terms-keep-their-written-order.md`, now
struck) had been read twice as a question about text: which order the terms keep, and where
in a value the fold reaches. This is the other half of the same row, and it is
not about the fold at all: for the three properties whose value is an
`<integer>` — `z-index`, `order` and `column-count` — a math function was **no
declaration**, so there was nothing to fold.

```
z-index: calc(1 + 2)
    Chromium 158:  element.style.zIndex   "calc(3)"   computed  "3"
    main 8e5b25a:  element.style.zIndex   ""          computed  "auto"
```

The grammar table in `src/js/DomStyleBindings.cpp` gives those three
`ValueKind::Integer`, whose normaliser took a plain integer and refused
everything else. `calc(1px)` and `calc(1 + 2)` were refused together, which is
why the hole never showed as a fold: a value with no declaration has no text.

## What the browser does

CSS Values 4 §10.1: a math function may stand wherever a `<number>` or an
`<integer>` may, and an `<integer>` is resolved at computed-value time. Chromium
158, 41 readings over four pages (`cz`, `cz2`, `cz4`, `cz5`), all read whole:

- **A static calculation is written back folded, inside `calc(...)`, even when
  it makes a whole number**: `calc(1 + 2)` is `calc(3)`, `calc(2 * 3)` is
  `calc(6)`, `calc(-1 - 2)` is `calc(-3)`. A `min()`, a `max()` and a `clamp()`
  are written the same way — `max(1, 2)` is `calc(2)` — so the declared text is
  a `calc()` whichever function was written.
- **A fraction keeps its text in the declaration and rounds in the computed
  value**: `calc(1.5)` is `calc(1.5)` declared and `2` computed, `calc(7 / 2)`
  is `calc(3.5)` and `4`.
- **The rounding is half up, not half away from zero**: `calc(2.5)` is 3 and
  `calc(-2.5)` is −2, `calc(1.5)` is 2 and `calc(-1.5)` is −1, `calc(-0.5)` is
  0. The three properties then clamp to their own range: `z-index` stops at
  2147483647, and `column-count` is at least one column, so `calc(0)` and
  `calc(-1)` both compute `1`.
- **A calculation that makes a length is no integer**: `calc(1px)` and
  `calc(1 + 2%)` are no declaration at all, and the property keeps its initial
  value.
- **A `+` or a `-` with no space on each side is no operator**: `calc( 1+2 )` is
  refused, and this engine's parser was willing to read it. The spacing rule
  (CSS Values 4 §10.1) is what `calc_detail::operator_spacing_ok` already
  enforces elsewhere in the tree; it is now asked on this path too.
- **A calculation waiting on a substitution keeps its text as written and
  computes the initial value**: `calc(1 + var(--x))` reads `calc(1 + var(--x))`
  declared and `auto` computed with no `--x`, and `3` computed with `--x: 2`.
  `calc(1 + env(x))` where the engine knows no `env()` behaves the same way.
- **A function name keeps its case**: `CALC(1 + 2)` is `calc(3)`.

## What the engine does now

- `ValueKind::Integer` takes a math function. A static one is evaluated and
  written back as `calc(<number>)`; one that makes a length is refused; one
  whose `+`/`-` is not spaced is refused; one that holds a `var()` or an `env()`
  is kept as written.
- `computed_longhand` rounds an integer property's `calc()` half up
  (`calc_integer_round` in `include/litebird/css/Calc.hpp`) and clamps it:
  `z-index` to the `int32` range, `column-count` to at least one. A calculation
  still holding an `env()` after the substitution read is invalid at
  computed-value time and answers the initial value.
- `StyleResolver` reads the same rule into the style it lays out with, so a box
  with `z-index: calc(3)` stacks at 3 and a `column-count: calc(1.5)` is two
  columns — what `getComputedStyle` says is what is painted.

## What is left

- **Above 2^31 the browser writes the number to seven significant digits**:
  `z-index: calc(2147483648)` reads `calc(2.14748e+09)` there and
  `calc(2147483648)` here. The computed value agrees (2147483647); the declared
  text is the browser's own number formatting, and not held to.
- `orphans`, `widows` and the other integer-valued properties this engine has
  no grammar entry for are not reached by this pass: they are not
  `ValueKind::Integer` here at all, so `orphans: calc(2 + 1)` reads back as
  written where Chromium folds it to `calc(3)`. That is a row of its own.
- `order` is not carried into the layout at all (no flex order in this engine),
  so only its declaration and its computed value are mended here.

Measured on `main` `8e5b25a` and with this change, against Chromium 158.0.0 in
the sandbox (`tools/watch/chrome.sh`); the four pages are `/tmp/cz/cz.js`,
`cz2.js`, `cz4.js` and `cz5.js`.
