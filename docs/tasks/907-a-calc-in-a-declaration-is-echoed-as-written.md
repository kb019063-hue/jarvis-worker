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

## What is left

A canonicaliser for a `calc()` in the declaration echo: fold like terms and
numbers, write a subtraction as a sum of negatives, sort the sum's terms in
the order the two references use (measure more shapes first — `2%`, `vh`
against `em`, nested `calc()`, `min()`/`max()`/`clamp()`), and leave a
one-term `calc()` wrapped. Then the eight pins Phase 907's suite leaves out
(its header names this row) can be written.

## Described in

CSS Values 4 §10 (`calc()` and its serialisation),
[Phase 907](../phases/907-a-one-component-border-spacing-reads-back-one-component.md)
