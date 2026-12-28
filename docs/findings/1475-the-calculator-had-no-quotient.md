# Finding 1475 — the calculator had no quotient of two lengths

CSS Values 4 §10.9 lets a math function divide one value by another, and when
the right operand is not a `<number>` the two must be of one type and the result
is a **`<number>`**. This engine's calculator had no such type: a product with a
dimensioned divisor was refused outright, so the declaration was no declaration,
and where the resolver's own lexer read it, it wrote the ratio out as a **length
in px**.

```
z-index: calc(2px / 1px)   here: ""             computed "auto"   Chromium 158: "calc(2px / 1px)"  computed 2
zoom:    calc(4px / 2px)   here: ""                               Chromium 158: "calc(4px / 2px)"   computed 2
zoom:    calc(2px / 1em)   here: ""                               Chromium 158: "calc(2px / 1em)"   computed 0.125
width:   calc(4px / 2px)   here: laid out 2px wide                Chromium 158: ""  (a number is no width)
width:   calc(1em / 1px)   here: laid out 16px wide               Chromium 158: ""
```

The last two lines are the half a value-only fix would have got wrong: the
resolver substituted `evaluate_calc_expression`'s answer as `"<n>px"` for **any**
property, so a ratio became a length wherever layout asked for one.

## What the browser does

75 writes over five pages (`/tmp/cq`: `q.js`, `r.js`, `s.js`, `u.js`, `v.js`,
each read as the declared text and the computed value), read whole in Chromium
158.0.0 and again in this engine after the change. The rules the 75 agree on:

- **A quotient is a ratio of magnitudes.** `calc(2px / 1em)` is `0.125` at a
  16px font, `calc(1em / 1px)` is `16`, `calc(3px / 2px)` is `1.5` and an
  `<integer>` slot rounds it half up (`z-index` computes `2`).
- **A percentage is a length-percentage too**, so a percentage divides with
  either: `calc(50% / 25%)` is `2` and `calc(50% / 1px)` is **`50`** — the ratio
  of the two magnitudes, not a refusal.
- **The type is a count, not a factor.** One more dimensioned factor in the
  numerator than in the divisors is a length: `calc(2px * 1em)` is no value, and
  `calc(2px * 1px / 1em)` is **`0.125px`** — two lengths multiplied, one
  cancelled. Two divisors (`calc(4px / 2px / 1px)`) and a bare `calc(2 / 1px)`
  are no value at all.
- **The division is a node of the text.** Chromium folds `calc(1 + 2)` to
  `calc(3)` and leaves every one of these as written: `calc(2px / 1em)`,
  `calc(10px / 2em)` for `line-height`, and `min(2px / 1px, 3)` whole.
- **A length's slot refuses the ratio**: `width`, `height`, `max-width` and
  `font-size` keep their initial value, and so does a `margin-top`.

## What changed

`include/litebird/css/Calc.hpp`:

- `calc_detail::type_mask`'s `Product` case is the type system now: three counts
  (`length-percentage`, time, angle), the divisors negative, and a value is of a
  type only when exactly one count is one and the rest are zero — otherwise a
  number when all are zero, otherwise no value. `calc_classify` asks it for a
  product rather than counting factors itself, so the two walks cannot disagree.
- The evaluator's `Product` case reads a dimensioned divisor as a magnitude,
  multiplies a second dimensioned numerator into the first, and asks
  `type_mask` whether the result is a length or a number. A quotient of zero
  makes the infinity the browser makes and is refused by `calc_eval`'s
  finiteness check — the one boundary below.
- `has_dimension_quotient` and `calc_keeps_dimension_quotient` name the shape
  whose text is kept, and `canonicalize_calc_folded` refuses to fold it.

`src/css/StyleResolver.cpp`: `resolve_calc_functions` refuses a calculation with
no length part in a length's place (`width: calc(4px / 2px)` keeps `auto`), and
falls back to the typed evaluator when its own lexer refuses a shape the
calculator can read (`width: calc(2px * 1px / 1em)`).

`src/js/DomStyleBindings.cpp`: the `Number`, `Zoom`, `Integer`, `TabSize` and
`LineHeight` slots keep the division as written and compute the ratio; the
`Integer` computed-value path reads a `min()`/`max()` that is not inside a
`calc()` (`z-index: min(2px / 1px, 3)` computes `2`); the `Number` slot refuses
a calculation that makes a length.

## The five lines that still differ

- `zoom: calc(2 * 4px / 2px)` — Chromium folds the number factor into the
  dimension (`calc(8px / 2px)`); this engine keeps `calc(2 * 4px / 2px)`. The
  computed value is `4` in both.
- `zoom: calc(2px / 1px + 1)` and `opacity: calc(1px / 1em + 0)` — the browser's
  serialiser puts the product in parentheses inside a sum
  (`calc((2px / 1px) + 1)`); kept as written, this engine has none. The computed
  values agree.
- `zoom: calc(1px / 0px)` — Chromium computes `infinity`; this engine's
  evaluator writes no such number, so the zoom takes its own floor of `1`.
- `z-index: calc(2px / 0px)` — Chromium clamps that infinity to `2147483647`;
  this engine keeps the text as the computed value.

A parenthesised product of two lengths divided by a third
(`calc((2px * 1px) / 1em)`) is refused here and read by the browser: the count
walks a product's own children, and a nested product's mask has no count left to
give.

## Where it is held

`tests/suites/1475-a-length-divided-by-a-length-is-a-number.cpp`, thirty-six
checks over six sections: the slots that take the quotient, the length slots
that refuse it, the shapes the types still refuse, the text kept as written, the
five boundaries above pinned, and `calc_classify`/`type_mask` asked directly.
