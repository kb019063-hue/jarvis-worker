# Finding 1480 — the layout calculator knew four math functions

Status: **closed**. Phase 1480
(`docs/phases/1480-abs-and-sign-in-the-layout-calculator.md`) took the
math-function half of task
[907](../../docs/tasks/907-a-calc-in-a-declaration-is-echoed-as-written.md)
that Phase 1313's negative-length half had left open.

## What it was

`abs()` and `sign()` are math functions (CSS Values 4 §10.9, §10.10) and the
layout's own calculator — `StyleResolver::parse_calc_primary`, the one that
turns a length's calculation into pixels — knew `calc()`, `min()`, `max()` and
`clamp()` and neither of them. A declaration written through them was not a
length:

| declaration | this engine | Chromium 158.0.8127.0 |
| --- | --- | --- |
| `width: abs(-4em)` | `auto` — the 784px the body gave it | `64px` |
| `width: calc(abs(4em))` | `0px` | `64px` |
| `height: abs(-4em)` | `0px` | `64px` |
| `margin-left: abs(-1em)` | `0px` | `16px` |
| `width: clamp(1px, abs(-4em), 100px)` | `1px` | `64px` |
| `opacity: calc(sign(-4em) * 0.5)` | `0` | `0` |
| `width: calc(sign(-4em) * 8px)` | `0px` | `0px` |
| `width: abs(50% - 10px)` | the viewport's answer | the block's: `390px` in an 800px box |
| `width: abs(0px)` | `784px` | `0px` |
| `width: sign(-4em)` | `0px` | `''`, `auto` |
| `width: calc(0)` | `0px` | `''`, `auto` |
| `width: abs(0)` | `0px` | `''`, `auto` |
| `width: abs(-4em) + 4px` | `''`, but `auto` only by accident | `''`, `auto` |

The 12px gap after `abs(50% - 10px)` was not the function's: the cascade had no
basis for a comparison's operands and answered the percentage against the page
(784px, so 382) where Chromium answers against the containing block (800px, so
390).

## What closed it

The calculator takes both names; `Calc.hpp`'s typed `eval` folds a percentage
into the length it sits beside when it is given a basis, so the expression is
kept whole by the cascade and answered in layout; and a math function that
makes a number — `sign()`, `calc(0)`, `abs(0)` — or that has text joined to it
by an operator (`abs(-4em) + 4px`) is no declaration for a length property,
which is what both references say of it.

28 declarations are read in
`tests/suites/1480-abs-and-sign-in-the-layout-calculator.cpp`, in an 800 by
400 containing block; every one of them is Chromium 158.0.8127.0's answer.

## What it leaves

- **A length with text beside it.** `width: 4em + 4px` computes `4px` here and
  keeps `auto` in Chromium, and `width: abs(-4em) x` laid out 64px rather than
  `auto` for the same reason. The class is older than this phase and its own
  row.
- **The echo of a kept call in a number slot.** `opacity:
  calc(sign(-4em) * 0.5)` reads back `calc(-0.5)` where Chromium keeps
  `calc(0.5 * sign(-4em))`, and the computed values agree (`0`). Phase 1289's
  lane and row 907's.
- **`abs(0px)`'s canonical form**: `abs(0px)` here, `calc(0px)` in both
  references. Row 907's echo lane.
- **A computed margin's percentage**: `margin-left: abs(50% - 10px)` reads
  back `abs(50% - 10px)` here and `390px` in Chromium, though the used value is
  the same. The percentage-in-a-computed-length lane row 907 records below it.
