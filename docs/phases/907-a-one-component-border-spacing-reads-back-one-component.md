# Phase 907: a one-component `border-spacing` reads back one component

Row 33 (`docs/tasks/840-a-border-spacing-read-back-writes-two-components.md`),
found in Phase 840's zero-length measurements.

## What the references answer

Every value below was measured in jsdom 31.0.0 and Chromium 158.0; the two
agree on each one. The declaration's echo (`el.style.getPropertyValue`) and
the computed value (`getComputedStyle`) were asked of a `div` carrying the
declaration inline, through a style rule and `el.style.setProperty`, of a
`table` (whose UA sheet gives it `border-spacing: 2px 2px`), and of cells and
descendants (the property inherits).

| written | computed | declaration |
| --- | --- | --- |
| `5px` | `5px` | `5px` |
| `3px 3px` | `3px` | `3px` |
| `5px 3px` | `5px 3px` | `5px 3px` |
| `0`, `0 0`, `0px 0px`, `0 0px`, `0.0px 0px`, `-0px -0px` | `0px` | `0px` |
| `5px 0` | `5px 0px` | `5px 0px` |
| `0 3px` | `0px 3px` | `0px 3px` |
| `5em` | `80px` | `5em` |
| `5em 2em` | `80px 32px` | `5em 2em` |
| `5em 5em` | `80px` | `5em` |
| `1em 16px`, `16px 1em` | `16px` | both components |
| `5.0px 5px`, `5px 5.000px`, `+5px`, `5PX`, `  5px  ` | `5px` | `5px` |
| `0em 0px` | `0px` | `0em 0px` |
| `5px -0px` | `5px 0px` | `5px 0px` |
| `-0em` | `0px` | `0em` |
| `-5px`, `10`, `50%`, `red`, `medium`, `5px5px`, `5px 10`, `5px 3px 2px`, `2em 2em 2em`, `5px 5px 5px 5px`, `5px, 3px`, `calc(1px + 2%)` | `0px` | empty |
| `inherit`, `revert`, `initial`, `unset` | `0px` | as written |
| nothing declared | `0px` | — |
| a table (the UA sheet's `2px 2px`) | `2px` | — |
| `calc(10px + 2em)` | `42px` | `calc(2em + 10px)` (not pinned: the row below) |
| `calc(2em + 10px)`, `CALC(1px)`, `calc( 1px )`, `calc(1px) calc(1px)` | `42px`, `1px`, `1px`, `1px` | `calc(2em + 10px)`, `calc(1px)`, `calc(1px)`, `calc(1px)` |
| `calc(-5px)`, `calc(10px - 2em)`, `5px calc(10px - 2em)`, `calc(2em - 10px) calc(10px - 2em)`, `calc(-5px) calc(1px)` | `0px`, `0px`, `5px 0px`, `22px 0px`, `0px 1px` | `calc(-5px)`, `calc(-2em + 10px)`, … (the calc row's) |
| `var(--x)`, `env(…)`, `calc(var(--x))` | `0px` | as written |

## What the engine did, and what changed

The read-back's branch in `resolved()` doubled a single component ("two
lengths, also when one was written") and resolved each with `length_px`, which
refuses a bare `0` — so `0` and `0 0` were echoed as written and `5px` read
`5px 5px`. `border-spacing` had no rule in `property_rules()`, so no value was
ever refused and nothing was canonicalised.

- `src/js/DomStyleBindings.cpp`: the `border-spacing` branch of `resolved()`
  moved up, next to the value's own resolution; one component reads back one,
  two read back two, and the two read back one when they resolve to the same
  pixels (`1em 16px` is `16px`); a resolution below zero clamps to `0px`
  (both references answer that of a stored `calc(10px - 2em)`).
- `border-spacing` takes a `LengthPair` rule: `<length> <length>?`, each
  component canonicalised as a length, the pair written back as one when the
  two canonical texts agree (`3px 3px` is `3px`, `5.0px 5px` is `5px`, `0 0px`
  is `0px`, `0em 0px` stays two — the texts differ). A percentage, a bare
  number, a negative length or a third component refuses the declaration
  whole; a negative term inside a `calc()` does not.
- `normalize_length` writes a zero's sign away (`-0px` is `0px`), the line
  `px_text` already draws. This is every property's declaration echo, not
  only this one: `margin-top: -0px` reads `0px` in both references and read
  `-0px` here. Both references agree on every case above; the computed value
  already read `0px`.
- The initial value is one `0px` (it was `0px 0px`; both references read
  `0px`), and `tests/test_suite.cpp`'s
  `computed_style_answers_for_every_property` follows.

`tests/suites/907-a-one-component-border-spacing-reads-back-one-component.cpp`
pins the table: the component count, the collapse rules, the zero's unit, the
refusals, the clamps, the UA sheet, inheritance, and the three doors.

## What is left

Of this row: nothing. Two neighbouring things the measurements found are
other rows and are not pinned by this phase's suite (its header names both):

- the declaration's echo of a many-term `calc()` keeps the written order
  where both references write a canonical form — `docs/tasks/907-a-calc-in-a-declaration-is-echoed-as-written.md`;
- a `var()` or `env()` computes to the text that was written where both
  references fall back to the initial — the row "`var()` is answered as the
  text that was written". Their declarations are stored as written and this
  phase pins that much.

## Described in

CSS Backgrounds 3 §2.6 (`border-spacing`), CSS Table 1 §15 (its computed
value), CSS Values 4 §10 (`calc()`)
