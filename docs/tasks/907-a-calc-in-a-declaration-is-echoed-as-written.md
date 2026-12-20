# A `calc()` in a declaration is echoed as written where the references write its canonical form

Found while measuring [Phase 907](../phases/907-a-one-component-border-spacing-reads-back-one-component.md)'s
`border-spacing` table (row 33): jsdom 31.0.0 and Chromium 158.0 both write a
**canonical form** of a `calc()` where this engine echoes the declaration's
text. The two references agree on every case below.

| written | both references read back | this engine reads back |
| --- | --- | --- |
| `calc(10px + 2em)` | `calc(2em + 10px)` | `calc(10px + 2em)` |
| `calc(10px + 2em + 3px)` | `calc(2em + 13px)` | `calc(10px + 2em + 3px)` |
| `calc(10px + 2em + 3vh)` | `calc(2em + 10px + 3vh)` | `calc(10px + 2em + 3vh)` |
| `calc(2em + 2em)` | `calc(4em)` | `calc(2em + 2em)` |
| `calc(10px * 2)` | `calc(20px)` | `calc(10px * 2)` |
| `calc(2em*2)` | `calc(4em)` | `calc(2em*2)` |
| `calc(0px - 5px)` | `calc(-5px)` | `calc(0px - 5px)` |
| `calc(10px - 2em)` | `calc(-2em + 10px)` | `calc(10px - 2em)` |

The shape of the rule the two agree on: like terms are folded, a product of a
number and a length is folded, a subtraction is written as the sum of a
negative (`10px - 2em` becomes `-2em + 10px`), and the sum's terms are sorted
(so far observed: `em` before `px` before `vh` — the order needs its own
measurement round before any fix). A one-term `calc()` is kept as `calc(…)`
(`calc(1px)` stays `calc(1px)`, `calc( 1px )` and `CALC(1px)` read `calc(1px)`),
and the engine already matches those and the as-written cases (`calc(2em +
10px)`, `calc(2em - 10px)`).

The declaration's echo is what this is about; the computed value already
resolves `calc()` to pixels (`42px`) and the engine agrees there. The echo
runs through `normalize_length`'s function branch and `canonicalize_css_value`
(`src/js/DomStyleBindings.cpp`), which keep the text as written.

## What Phase 1142 did

Phase 1142 ([phase](../../phases/1142-a-calc-sum-writes-its-products-as-parenthesized-terms.md),
[finding](../../findings/1142-a-product-term-was-not-parenthesized.md)) measured
every bullet below three ways (jsdom 31.0.0, Chromium 158.0, this engine) and
took the two that could be taken: **products with comparison functions inside a
sum** are now written as parenthesized terms with the folded scalar first,
after the plain terms and in their written order among themselves
(`calc(min(10px, 2em) * 2 + 1px)` is `calc(1px + (2 * min(10px, 2em)))`,
`calc(2 * (1px + min(10px, 2em)) + 1rem)` is `calc(1rem + (2 * (1px + min(10px,
2em))))`); and **the forms both references refuse** are dropped rather than
kept (`calc(2)`, `calc(1px + )`, `calc(1px * 2em)`, `calc(1s)`, `min(1, 2px)`,
`clamp(1px, 2px)` each read back as nothing, as in both references). **The full
unit order** is measured whole: `rem` against `px` and `dvh` against `vmin`
close the list, and the sort by unit name matches every pair. The suite is
`tests/suites/1142-a-calc-sum-writes-its-products-as-parenthesized-terms.cpp`.

## What is left

Phase 932 folds the echo: like terms, bare numbers, absolute units at 96px per
inch, subtraction as a sum of negatives, the sort by unit name, six significant
digits, a single term kept wrapped, nested `calc()` flattened, and
`min()`, `max()` and `clamp()` folded or kept with their arguments folded (see
its header in `include/litebird/css/Calc.hpp`). What is still open, each
measured against jsdom 31.0.0 and Chromium 158.0:

- **Exponent forms** (`calc(1234567px)`, `calc(1e6px + 1em)`, `calc(1e15px)`,
  `calc(1px * 0.00001)`, `calc(1px * 0.0000001)`). The references disagree
  about the form (`1234570px` against `1.23457e+06px`, and so on). They are
  left as written.
- **`min(1px, 2em, 3px)`**: jsdom writes `min(1px, 2em)`, Chromium writes
  `min(1px, 2em, 3px)`. Left as written.
- **Products of comparison functions:** Phase 1025 canonicalizes isolated
  products and quotients of `min()`, `max()` or `clamp()` and finite scalars,
  folding factors and writing them first, as both references do; Phase 1142
  does the same for those products as terms of a sum (parentheses, the scalar
  first, the plain terms sorted before them), and sums of comparison functions
  remain separate terms in their written order, as both references write them.
  See [phase 1025](../phases/1025-calc-comparison-products.md).
- **`calc(1px - min(10px, 2em))`, `calc(2 * min(10px, 2em))`,
  `calc(min(10px, 2em) + min(1px, 2em))`**: the references write them as
  written, and the engine does too. Negative and two-function sums are not
  reordered; their order is not measured.
- **The full unit order**. The measured pairs are `vmax` before `vmin`, `vh`
  before `vw`, `lvh` before `svh`, `lvw` before `vw`, `dvh` before `px`,
  `px` before `vh`, `em` before `rem`, and `ch` before `ex`, and — since
  Phase 1142, which measured them — `rem` after `px` and `dvh` before `vmin`.
  The engine sorts by unit name, which matches every measured pair. The list
  is closed.
- **Division by zero** (`calc(10px / 0)`, which the references write as
  `calc(infinity * 1px)`). Left as written. Phase 1057 measured the agreed forms
  (positive zero, NaN, `px` and `%`) and found that the echo cannot change alone: the
  stored text is laid out, and Chromium's layout of an infinite length (clamped to about
  2^25 px, NaN as 0) is not in the engine. See [phase 1057](../phases/1057-calc-division-by-zero-measured.md).
- **Forms both references refuse** (`calc(10px+2em)`, `calc(1px + )`,
  `calc(-(1px + 2em))`, `calc(1px + 2px) + 3px`) and `margin-left: calc(...)`
  with an unparseable value. Phase 1142 refuses each of them, and the type
  refusals beside them (`calc(2)`, `calc(1s)`, `calc(1px * 2em)`, `min(1,
  2px)`, `clamp(1px, 2px)`); nothing of that list is left.
- ~~**`abs()` and `sign()`** fold in both references — `calc(abs(1px))` is
  `calc(1px)`, `calc(abs(1px - 3px))` is `calc(2px)`, `calc(abs(4em))` is
  `abs(4em)`, `calc(sign(1px) * 2em)` is `calc(2em)`, and `calc(sign(-1) +
  1px)` is refused — measured in Phase 1142 and not in this row's list.~~
  **Done in Phase 1289** ([phase](../phases/1289-abs-and-sign-fold-in-a-calculation.md),
  [finding](../findings/1289-abs-and-sign-were-echoed-as-written.md)): a fold
  over an absolute value (`abs(1px)` is `calc(1px)`), a kept call at the top
  written without its `calc()` (`abs(4em)`, `sign(50%)`), a kept `sign()` as a
  factor written after the length (`calc(2em * sign(1em))`), the type errors
  refused, and `abs(`/`sign(` taken where a length stands (`margin-left:
  abs(-4em)`). Its 75 readings are in the finding; the 20 that still differ
  there are a percentage's, `width`/`height`'s, and the next bullet's.
- **A number-slot property echoes the folded number where the browser keeps
  the call.** `opacity: calc(sign(-4em))` reads `calc(-1)` here and
  `sign(-4em)` in Chromium 158, which computes `0`; `opacity:
  calc(sign(50%))` reads `sign(50%)` in both, but this engine computes the
  text where the browser computes `1`. The number path evaluates a `calc()`
  instead of folding it, so the two disagree on every kept `abs()`/`sign()`
  there — 7 of Phase 1289's readings. This row's question, still open.

Phase 932's suite pins the rest.

## Described in

CSS Values 4 §10 (`calc()` and its serialisation),
[Phase 907](../phases/907-a-one-component-border-spacing-reads-back-one-component.md)
