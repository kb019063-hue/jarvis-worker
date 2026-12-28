# Phase 1480: `abs()` and `sign()` in the layout calculator

`abs()` and `sign()` are math functions like `min()` and `clamp()` (CSS Values 4
§10.9 and §10.10), and this engine's layout calculator knew four names —
`calc()`, `min()`, `max()`, `clamp()` — and neither of these. A length written
through them was not a length: `width: abs(-4em)` was laid out `auto` (the whole
784px the body gave it) and `width: calc(abs(4em))` computed `0px`, where
Chromium 158.0.8127.0 answers `64px` for both. A `sign()` did the same, and an
`abs()` that kept a percentage was answered against the viewport instead of the
block.

## What the two references answer

Measured in Chromium 158.0.8127.0 through `tools/watch/chrome.sh`, on a page
with an 800 by 400 box as the containing block, in `/tmp/ab/p6{,c}.js`; jsdom
31.0.0's echo of the same declarations was measured by Phase 1289 and agrees on
every kept form below.

| declaration | Chromium 158 | this engine before | this engine now |
| --- | --- | --- | --- |
| `width: abs(-4em)` | `abs(-4em)` / `64px` | `auto` / `784px` | `64px` |
| `width: calc(abs(4em))` | `abs(4em)` / `64px` | `abs(4em)` / `0px` | `64px` |
| `height: abs(-4em)` | `64px` | `0px` | `64px` |
| `margin-left: abs(-1em)` | `16px` | `0px` | `16px` |
| `padding-left`, `margin-top`, `text-indent` | `16px` | `0px` | `16px` |
| `width: min(abs(-4em), 100px)` | `64px` | `0px` | `64px` |
| `width: max(abs(-1em), 10px)` | `16px` | `0px` | `16px` |
| `width: clamp(1px, abs(-4em), 100px)` | `64px` | `1px` | `64px` |
| `width: calc(abs(4em) * 2)` | `calc(2 * abs(4em))` / `128px` | `0px` | `128px` |
| `width: calc(abs(-4em) - 4px)` | `calc(-4px + abs(-4em))` / `60px` | `0px` | `60px` |
| `width: calc(sign(-4em) * 8px)` | `0px` | `0px` | `0px` |
| `width: calc(sign(0em) * 8px)` | `0px` | `0px` | `0px` |
| `z-index: calc(abs(-3))` | `calc(3)` / `3` | `calc(3)` / `3` | `3` |
| `opacity: calc(sign(-4em) * 0.5)` | `0` | `0` | `0` |
| `width: abs(50% - 10px)` | `abs(50% - 10px)` / `390px` | viewport's answer | `390px` |
| `height: abs(25% - 4px)` | `96px` | viewport's answer | `96px` |
| `width: max(abs(50% - 10px), 100px)` | `390px` | `390px` (viewport) | `390px` |
| `width: clamp(1px, abs(50% - 10px), 100px)` | `100px` | `100px` | `100px` |
| `margin-left: abs(50% - 10px)` | used `390px` | used `390px` | used `390px` |
| `width: abs(0px)` | `calc(0px)` / `0px` | `abs(0px)` / `784px` | `abs(0px)` / `0px` |
| `width: sign(-4em)` | `''` / `auto` | `''` / `0px` | `''` / `auto` |
| `width: calc(0)` | `''` / `auto` | `''` / `0px` | `''` / `auto` |
| `width: abs(0)` | `''` / `auto` | `''` / `0px` | `''` / `auto` |
| `width: abs(-4em) + 4px` | `''` / `auto` | `''` / `auto` | `''` / `auto` |

The viewport column is why the percentage cases are this phase's: the cascade
had no basis for a comparison's operands, so `abs(50% - 10px)` was answered
against the 784px page and the box was 382 there, 390 against the 800px block
Chromium measures against.

## The change

Three pieces.

- **The calculator knows the two names.** `parse_calc_math_fn` and
  `parse_calc_primary` in `src/css/StyleResolver.cpp` take `abs()` and `sign()`
  beside `min()`, `max()` and `clamp()`, and the two whole-value scans that
  decide whether a value is a calculation at all (`calc(`/`min(`/`max(`/
  `clamp(`) name them too, so a value that is one `abs()` is a calculation and
  not a number with a unit on it.
- **A percentage inside `abs()` waits for its basis.** `eval` in
  `include/litebird/css/Calc.hpp` refused an `abs()` of a length beside a
  percentage outright, which sent `width: abs(50% - 10px)` down the path that
  answers against the viewport. Given a basis it now folds the percentage into
  the length before taking the magnitude, so the cascade keeps the expression
  whole (`CalcParts::Deferred`) and layout answers it against the containing
  block — the machinery `clamp(1px, 50% - 10px, 100px)` already used.
- **A math function that makes no length is no declaration.** A box length's
  slot asked only whether the text parsed: `sign(-4em)` and `calc(0)` made a
  number and `abs(0)` a number, and each laid out a 0px box. They are refused
  now, through `calc_detail::type_mask`, which says whether an expression makes
  a length or a percentage at all. Beside it, an operator outside the
  parentheses (`abs(-4em) + 4px`) makes no value: a substitution that read the
  first number and ignored the rest used to lay out 64px, and the whole
  declaration is refused now.

## What it does not do

Text beside a function with no operator between — `width: abs(-4em) x`,
`width: abs(-4em) 4px` — is still read as the function's length, and the same
is true of a plain length today (`width: 4em + 4px` computes `4px` on `main`,
where Chromium keeps `auto`). That class is older than this phase and wants its
own measurement.

Two echoes this phase does not touch, both already on the row: `opacity:
calc(sign(-4em) * 0.5)` computes `0` here and `0` in Chromium but reads back
`calc(-0.5)` where the browser keeps `calc(0.5 * sign(-4em))` (Phase 1289's
number path), and `abs(0px)` reads back `abs(0px)` where both references write
`calc(0px)` (Phase 907's canonical-form lane). A computed margin's percentage
(`margin-left: abs(50% - 10px)` reads `abs(50% - 10px)` here, `390px` in
Chromium, with the used value the same) is the lane below.

## Where it runs

`tests/suites/1480-abs-and-sign-in-the-layout-calculator.cpp`, which asks the
DOM for the 20 echoed declarations of the table and walks the layout tree for
the eight whose used length is the block's (an 800 by 400 box, the basis every
Chromium reading above was taken in).
